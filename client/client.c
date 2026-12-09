#include <ncurses.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 8080
#define MAX_LOGS 7
#define MAX_CARTI 30
#define CARTI_PE_ECRAN 6

// datele jocului
char logs[MAX_LOGS][128];
int nr_logs = 0;

char nume_jucator[32];
char mana[MAX_CARTI][20];
int nr_carti = 0;
int carte_sel = 0;

int carti_adversar = 8;
char ultima_carte[12] = "-";
char randul_tau[8] = "-";

// 0 normal, 1 nope, 2 favor, 3 defuse
int mod_joc = 0;
int btn_sel = 0;
char pozitie[8] = "";

int sockfd = -1;
int conectat = 0;
int running = 1;

// ca sa nu deseneze doua thread-uri odata
pthread_mutex_t ecran_mutex = PTHREAD_MUTEX_INITIALIZER;


// culorile
void porneste_culori() {
    if (!has_colors()) return;
    start_color();

    init_pair(1, COLOR_CYAN, COLOR_BLACK);    // chenare
    init_pair(2, COLOR_GREEN, COLOR_BLACK);   // defuse, ok
    init_pair(3, COLOR_RED, COLOR_BLACK);     // attack, erori
    init_pair(4, COLOR_YELLOW, COLOR_BLACK);  // skip, titluri
    init_pair(5, COLOR_MAGENTA, COLOR_BLACK); // nope
    init_pair(6, COLOR_BLACK, COLOR_CYAN);    // buton selectat
    init_pair(7, COLOR_WHITE, COLOR_BLACK);   // text normal
    init_pair(8, COLOR_WHITE, COLOR_RED);     // buton la nope
}

// culoarea dupa carte
int culoare_carte(const char *nume) {
    if (strstr(nume, "DEFUSE")) return 2;
    if (strstr(nume, "ATTACK") || strstr(nume, "EXPLOD")) return 3;
    if (strstr(nume, "SKIP") || strstr(nume, "FAVOR")) return 4;
    if (strstr(nume, "NOPE") || strstr(nume, "SHUFFLE") || strstr(nume, "FUTURE")) return 5;
    return 1;
}

// scrie colorat
void scrie_colorat(int y, int x, int culoare, const char *text) {
    attron(COLOR_PAIR(culoare) | A_BOLD);
    mvprintw(y, x, "%s", text);
    attroff(COLOR_PAIR(culoare) | A_BOLD);
}

// chenar din + - |
void deseneaza_chenar(int y, int x, int inaltime, int latime, int culoare, const char *titlu) {
    attron(COLOR_PAIR(culoare));
    for (int i = 1; i < latime - 1; i++) {
        mvprintw(y, x + i, "-");
        mvprintw(y + inaltime - 1, x + i, "-");
    }
    for (int i = 1; i < inaltime - 1; i++) {
        mvprintw(y + i, x, "|");
        mvprintw(y + i, x + latime - 1, "|");
    }
    mvprintw(y, x, "+");
    mvprintw(y, x + latime - 1, "+");
    mvprintw(y + inaltime - 1, x, "+");
    mvprintw(y + inaltime - 1, x + latime - 1, "+");
    attroff(COLOR_PAIR(culoare));

    scrie_colorat(y, x + 2, culoare == 1 ? 4 : culoare, titlu);
}

// conectare la server
int conectare_server() {
    int sock = socket(AF_INET, SOCK_STREAM, 0); // tcp
    if (sock < 0) return -1;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(SERVER_PORT);
    addr.sin_addr.s_addr = inet_addr(SERVER_IP);

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(sock);
        return -1;
    }
    return sock;
}

// trimite la server
void trimite(const char *cmd) {
    if (!conectat) return;
    char buf[96];
    snprintf(buf, sizeof(buf), "%s\n", cmd);
    write(sockfd, buf, strlen(buf));
}

// adauga in istoric
void adauga_log(const char *text) {
    if (nr_logs == MAX_LOGS) {
        // mutam liniile in sus
        for (int i = 0; i < MAX_LOGS - 1; i++)
            strcpy(logs[i], logs[i + 1]);
        nr_logs--;
    }
    snprintf(logs[nr_logs], sizeof(logs[0]), "%s", text);
    nr_logs++;
}


// sus: status si mana
void deseneaza_tabla() {
    char text[96];
    snprintf(text, sizeof(text), " EXPLODING KITTENS - %s ", nume_jucator);
    deseneaza_chenar(0, 1, 10, 78, 1, text);

    mvprintw(1, 3, "Adversar: ");
    snprintf(text, sizeof(text), "%d carti", carti_adversar);
    scrie_colorat(1, 13, 4, text);

    mvprintw(1, 24, "|  Ultima carte: ");
    scrie_colorat(1, 41, 5, ultima_carte);

    mvprintw(1, 54, "|  Randul tau: ");
    scrie_colorat(1, 69, strcmp(randul_tau, "DA") == 0 ? 2 : 3, randul_tau);

    // 6 carti pe pagina
    int prima = (carte_sel / CARTI_PE_ECRAN) * CARTI_PE_ECRAN;
    int pe_ecran = nr_carti - prima;
    if (pe_ecran > CARTI_PE_ECRAN) pe_ecran = CARTI_PE_ECRAN;

    mvprintw(2, 3, "Mana ta, %d carti (apasa 1-%d sau Tab ca sa alegi o carte):",
             nr_carti, pe_ecran > 0 ? pe_ecran : 1);

    if (nr_carti == 0) {
        mvprintw(5, 3, "(Nu ai carti in mana)");
    } else {
        for (int i = prima; i < prima + pe_ecran; i++) {
            int x = 3 + (i - prima) * 12;
            int y = (i == carte_sel) ? 3 : 4; // cea selectata e mai sus
            int col = culoare_carte(mana[i]);

            char r1[24], r2[24];
            snprintf(r1, sizeof(r1), "| [%d]     |", i - prima + 1);
            snprintf(r2, sizeof(r2), "| %-7.7s |", mana[i]);

            scrie_colorat(y,     x, col, ".---------.");
            scrie_colorat(y + 1, x, col, r1);
            scrie_colorat(y + 2, x, col, r2);
            scrie_colorat(y + 3, x, col, "'---------'");
        }
    }

    if (nr_carti > CARTI_PE_ECRAN)
        mvprintw(8, 3, "pagina %d/%d (Tab trece mai departe)",
                 prima / CARTI_PE_ECRAN + 1, (nr_carti + CARTI_PE_ECRAN - 1) / CARTI_PE_ECRAN);
}

// mijloc: istoric
void deseneaza_log() {
    deseneaza_chenar(10, 1, 9, 78, 1, " ISTORIC MECI ");

    for (int i = 0; i < nr_logs; i++) {
        int col = 7;
        if (strstr(logs[i], "[OK]")) col = 2;
        else if (strstr(logs[i], "[ERR]") || strstr(logs[i], "[!]") || strstr(logs[i], "ERROR")) col = 3;
        else if (strstr(logs[i], "Server:")) col = 4;
        else if (strstr(logs[i], "Tu:")) col = 1;

        attron(COLOR_PAIR(col));
        mvprintw(11 + i, 3, "%.74s", logs[i]);
        attroff(COLOR_PAIR(col));
    }
}

// jos: butoane
void deseneaza_meniu() {
    char text[64];

    if (mod_joc == 1) {
        deseneaza_chenar(19, 1, 5, 78, 3, " REACTIE! Dai NOPE sau PASS? (Stanga/Dreapta + Enter) ");
        const char *optiuni[] = {"NOPE", "PASS"};
        for (int i = 0; i < 2; i++) {
            int x = 18 + i * 22;
            if (i == btn_sel) {
                snprintf(text, sizeof(text), " >> %s << ", optiuni[i]);
                scrie_colorat(21, x, 8, text);
            } else {
                snprintf(text, sizeof(text), "  [ %s ]  ", optiuni[i]);
                scrie_colorat(21, x, (i == 0) ? 5 : 2, text);
            }
        }
    } else if (mod_joc == 2) {
        deseneaza_chenar(19, 1, 5, 78, 4, " FAVOR! Alege cartea cu Tab sau 1-6 ");
        scrie_colorat(21, 18, 8, " >> DA CARTEA SELECTATA (Enter) << ");
    } else if (mod_joc == 3) {
        deseneaza_chenar(19, 1, 5, 78, 3, " AI TRAS EXPLODING KITTEN! Ai folosit Defuse ");
        mvprintw(21, 4, "Unde pui Kitten-ul? (0 = deasupra) scrie cifrele si Enter: ");
        scrie_colorat(21, 64, 2, pozitie);
    } else {
        deseneaza_chenar(19, 1, 5, 78, 1, " ACTIUNI (Sageti Stanga/Dreapta + Enter, P = pereche) ");
        const char *butoane[] = {"PLAY", "DRAW", "NOPE", "EXIT"};
        int x = 5;
        for (int i = 0; i < 4; i++) {
            if (i == btn_sel) {
                snprintf(text, sizeof(text), " > %s < ", butoane[i]);
                scrie_colorat(21, x, 6, text);
            } else {
                snprintf(text, sizeof(text), " [ %s ] ", butoane[i]);
                scrie_colorat(21, x, (i == 3) ? 3 : 1, text);
            }
            x += strlen(butoane[i]) + 11;
        }
    }
}

// redeseneaza tot
void deseneaza_tot() {
    erase();
    deseneaza_tabla();
    deseneaza_log();
    deseneaza_meniu();
    refresh();
}


void proceseaza_mesaj(char *msg) {
    // state, hand si last nu le punem in istoric
    if (strncmp(msg, "STATE", 5) != 0 && strncmp(msg, "HAND", 4) != 0 && strncmp(msg, "LAST", 4) != 0) {
        char text[160];
        snprintf(text, sizeof(text), "Server: %.140s", strncmp(msg, "LOG ", 4) == 0 ? msg + 4 : msg);
        adauga_log(text);
    }

    if (strncmp(msg, "NOPE?", 5) == 0) {
        mod_joc = 1;
        btn_sel = 0;
        adauga_log("[!] Adversarul a jucat o carte! Alege NOPE sau PASS.");
    } else if (strncmp(msg, "FAVOR?", 6) == 0) {
        mod_joc = 2;
        adauga_log("[!] Favor! Alege ce carte ii dai si apasa Enter.");
    } else if (strncmp(msg, "DEFUSE?", 7) == 0) {
        mod_joc = 3;
        pozitie[0] = '\0';
    } else if (strncmp(msg, "HAND", 4) == 0) {
        // HAND DEFUSE ATTACK SKIP
        nr_carti = 0;
        char *p = msg + 4;
        while (*p != '\0' && nr_carti < MAX_CARTI) {
            while (*p == ' ') p++;
            if (*p == '\0') break;
            int n = 0;
            while (p[n] != ' ' && p[n] != '\0' && n < 19) {
                mana[nr_carti][n] = p[n];
                n++;
            }
            mana[nr_carti][n] = '\0';
            nr_carti++;
            p += n;
            while (*p != ' ' && *p != '\0') p++;
        }
        if (carte_sel >= nr_carti) carte_sel = 0;
    } else if (strncmp(msg, "STATE ", 6) == 0) {
        // STATE rand=DA ture=1 pachet=35 adversar=8
        int ture = 0, pachet = 0;
        sscanf(msg, "STATE rand=%7s ture=%d pachet=%d adversar=%d", randul_tau, &ture, &pachet, &carti_adversar);
        mod_joc = 0;
        btn_sel = 0;
    } else if (strncmp(msg, "LAST ", 5) == 0) {
        snprintf(ultima_carte, sizeof(ultima_carte), "%s", msg + 5);
    }
}

// thread care citeste de la server
void *receptie(void *arg) {
    (void)arg;
    char rest[4096];
    int len_rest = 0;

    while (1) {
        int n = read(sockfd, rest + len_rest, sizeof(rest) - len_rest - 1);

        pthread_mutex_lock(&ecran_mutex);
        if (!running) {
            pthread_mutex_unlock(&ecran_mutex);
            return NULL;
        }

        if (n <= 0) {
            conectat = 0;
            adauga_log("[ERR] Serverul a inchis conexiunea.");
            deseneaza_tot();
            pthread_mutex_unlock(&ecran_mutex);
            return NULL;
        }

        len_rest += n;
        rest[len_rest] = '\0';

        // luam linie cu linie
        char *linie = rest;
        char *capat;
        while ((capat = strchr(linie, '\n')) != NULL) {
            *capat = '\0';
            if (capat > linie && capat[-1] == '\r') capat[-1] = '\0';
            proceseaza_mesaj(linie);
            linie = capat + 1;
        }

        // ce a ramas mutam la inceput
        len_rest = strlen(linie);
        memmove(rest, linie, len_rest + 1);

        deseneaza_tot();
        pthread_mutex_unlock(&ecran_mutex);
    }
}


// alege cartea cu 1-6 sau tab
void alege_carte(int ch) {
    if (ch >= '1' && ch <= '6') {
        int i = (carte_sel / CARTI_PE_ECRAN) * CARTI_PE_ECRAN + (ch - '1');
        if (i < nr_carti) carte_sel = i;
    } else if (ch == '\t' && nr_carti > 0) {
        carte_sel = (carte_sel + 1) % nr_carti;
    }
}

void trimite_si_scrie(const char *cmd) {
    char text[96];
    trimite(cmd);
    snprintf(text, sizeof(text), "Tu: %s", cmd);
    adauga_log(text);
}

void proceseaza_tasta(int ch) {
    char cmd[64];

    if (mod_joc == 3) {
        // defuse, scriem pozitia
        int len = strlen(pozitie);
        if (ch >= '0' && ch <= '9' && len < 3) {
            pozitie[len] = ch;
            pozitie[len + 1] = '\0';
        } else if ((ch == KEY_BACKSPACE || ch == 127) && len > 0) {
            pozitie[len - 1] = '\0';
        } else if (ch == '\n' && len > 0) {
            snprintf(cmd, sizeof(cmd), "DEFUSE %d", atoi(pozitie));
            trimite_si_scrie(cmd);
            mod_joc = 0;
        }
    } else if (mod_joc == 2) {
        // favor
        if (ch == '\n' && nr_carti > 0) {
            snprintf(cmd, sizeof(cmd), "GIVE %s", mana[carte_sel]);
            trimite_si_scrie(cmd);
            mod_joc = 0;
        } else {
            alege_carte(ch);
        }
    } else if (mod_joc == 1) {
        // nope sau pass
        if (ch == KEY_LEFT || ch == KEY_RIGHT || ch == '\t') {
            btn_sel = (btn_sel + 1) % 2;
        } else if (ch == '\n') {
            trimite_si_scrie(btn_sel == 0 ? "NOPE" : "PASS");
            mod_joc = 0;
            btn_sel = 0;
        }
    } else {
        // normal
        if (ch == KEY_LEFT) {
            btn_sel = (btn_sel + 3) % 4;
        } else if (ch == KEY_RIGHT) {
            btn_sel = (btn_sel + 1) % 4;
        } else if ((ch == 'p' || ch == 'P') && nr_carti > 0) {
            snprintf(cmd, sizeof(cmd), "COMBO %s 2", mana[carte_sel]);
            trimite_si_scrie(cmd);
        } else if (ch == '\n') {
            if (btn_sel == 3) {
                running = 0; // exit
            } else if (!conectat) {
                adauga_log("[ERR] Nu esti conectat la server!");
            } else if (btn_sel == 0 && nr_carti > 0) {
                snprintf(cmd, sizeof(cmd), "PLAY %s", mana[carte_sel]);
                trimite_si_scrie(cmd);
            } else if (btn_sel == 1) {
                trimite_si_scrie("DRAW");
            } else if (btn_sel == 2) {
                trimite_si_scrie("NOPE");
            }
        } else {
            alege_carte(ch);
        }
    }
}


int main() {
    // pornim ncurses
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE); // sagetile
    curs_set(0);
    porneste_culori();

    // login
    deseneaza_chenar(5, 12, 8, 52, 1, " EXPLODING KITTENS ");
    scrie_colorat(7, 26, 3, "CONECTARE JUCATOR");
    mvprintw(9, 16, "Numele tau:");
    scrie_colorat(10, 16, 2, "> ");
    refresh();

    echo();
    curs_set(1);
    mvgetnstr(10, 18, nume_jucator, 30);
    noecho();
    curs_set(0);
    if (strlen(nume_jucator) == 0) strcpy(nume_jucator, "Jucator");

    // conectare si trimitem numele
    sockfd = conectare_server();
    if (sockfd < 0) {
        adauga_log("[ERR] Server offline (127.0.0.1:8080).");
    } else {
        conectat = 1;
        adauga_log("[OK] Conectat la server.");
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "NAME %s", nume_jucator);
        trimite(cmd);
    }
    deseneaza_tot();

    // thread pt receptie
    pthread_t t;
    if (conectat)
        pthread_create(&t, NULL, receptie, NULL);

    // main citeste tastatura
    while (running) {
        int ch = getch();

        pthread_mutex_lock(&ecran_mutex);
        proceseaza_tasta(ch);
        if (running)
            deseneaza_tot();
        pthread_mutex_unlock(&ecran_mutex);
    }

    // inchidem
    if (sockfd >= 0) close(sockfd);
    endwin();
    return 0;
}
