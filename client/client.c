#include <ncurses.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 8080
#define MAX_LOGS 8

// buffer pentru ultimele mesaje din log
char log_lines[MAX_LOGS][128];
int log_count = 0;

// conectare la server prin TCP
int connect_to_server() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        return -1;
    }

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return -1;
    }

    return sock;
}

// ecran de start unde jucatorul isi scrie numele
void get_player_name(char *name, int max_len) {
    WINDOW *win_login = newwin(7, 50, 5, 10);
    box(win_login, 0, 0);
    mvwprintw(win_login, 0, 2, " EXPLODING KITTENS - LOGIN ");
    mvwprintw(win_login, 2, 3, "Introdu numele tau:");
    mvwprintw(win_login, 4, 3, "> ");
    wrefresh(win_login);

    // activam echo si cursorul cat timp scrie numele
    echo();
    curs_set(1);
    mvwgetnstr(win_login, 4, 5, name, max_len - 1);
    noecho();
    curs_set(0);

    // daca nu a scris nimic, punem un nume default
    if (strlen(name) == 0) {
        strcpy(name, "Jucator");
    }

    // stergem fereastra de login
    werase(win_login);
    wrefresh(win_login);
    delwin(win_login);
}

// adauga un mesaj nou in chenarul de log
void add_log(WINDOW *win_log, const char *msg) {
    if (log_count < MAX_LOGS) {
        strncpy(log_lines[log_count++], msg, 127);
        log_lines[log_count - 1][127] = '\0';
    } else {
        // mutam liniile mai sus ca sa facem loc jos
        for (int i = 0; i < MAX_LOGS - 1; i++) {
            strcpy(log_lines[i], log_lines[i + 1]);
        }
        strncpy(log_lines[MAX_LOGS - 1], msg, 127);
        log_lines[MAX_LOGS - 1][127] = '\0';
    }

    // redesenam fereastra de log
    werase(win_log);
    box(win_log, 0, 0);
    mvwprintw(win_log, 0, 2, " LOG JOC ");
    for (int i = 0; i < log_count; i++) {
        mvwprintw(win_log, i + 1, 2, "%s", log_lines[i]);
    }
    wrefresh(win_log);
}

// deseneaza butoanele si il scoate in evidenta pe cel selectat
void draw_buttons(WINDOW *win_menu, const char *buttons[], int num_buttons, int selected) {
    werase(win_menu);
    box(win_menu, 0, 0);
    mvwprintw(win_menu, 0, 2, " ACTIUNI (Sageti Stanga/Dreapta + Enter) ");

    int x = 3;
    for (int i = 0; i < num_buttons; i++) {
        if (i == selected) {
            wattron(win_menu, A_REVERSE | A_BOLD);
        }
        mvwprintw(win_menu, 2, x, " [ %s ] ", buttons[i]);
        if (i == selected) {
            wattroff(win_menu, A_REVERSE | A_BOLD);
        }
        x += strlen(buttons[i]) + 8;
    }
    wrefresh(win_menu);
}

int main() {
    // initializare ncurses
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    refresh();

    // cerem numele jucatorului inainte sa intram in joc
    char player_name[32];
    get_player_name(player_name, sizeof(player_name));

    // cele 3 chenare (inaltime, latime, y, x)
    WINDOW *win_board = newwin(6, 70, 1, 2);   // sus - tabla si cartile
    WINDOW *win_log   = newwin(10, 70, 7, 2);  // mijloc - log
    WINDOW *win_menu  = newwin(5, 70, 17, 2);  // jos - butoane

    // desenam tabla de start cu numele jucatorului
    box(win_board, 0, 0);
    mvwprintw(win_board, 0, 2, " EXPLODING KITTENS - %s ", player_name);
    mvwprintw(win_board, 2, 2, "Adversar: 8 carti | Ultima carte: - | Randul tau: DA");
    mvwprintw(win_board, 4, 2, "Mana ta: [1] Defuse  [2] Attack  [3] Skip  [4] Nope");
    wrefresh(win_board);

    const char *buttons[] = {"PLAY", "DRAW", "NOPE", "EXIT"};
    int num_buttons = 4;
    int selected = 0;
    draw_buttons(win_menu, buttons, num_buttons, selected);

    // incercam conectarea la server
    int sockfd = connect_to_server();
    if (sockfd < 0) {
        add_log(win_log, "[EROARE] Nu m-am putut conecta la server (offline).");
    } else {
        add_log(win_log, "[SUCCES] Conectat la server pe 127.0.0.1:8080.");
        // trimitem numele jucatorului catre server
        char name_cmd[64];
        snprintf(name_cmd, sizeof(name_cmd), "NAME %s\n", player_name);
        send(sockfd, name_cmd, strlen(name_cmd), 0);
    }

    // bucla principala cu select() pentru tastatura si socket
    int running = 1;
    while (running) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(STDIN_FILENO, &read_fds);

        int max_fd = STDIN_FILENO;
        if (sockfd >= 0) {
            FD_SET(sockfd, &read_fds);
            if (sockfd > max_fd) {
                max_fd = sockfd;
            }
        }

        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) < 0) {
            break;
        }

        // 1. verificam daca a venit ceva de la server
        if (sockfd >= 0 && FD_ISSET(sockfd, &read_fds)) {
            char buf[256];
            int n = recv(sockfd, buf, sizeof(buf) - 1, 0);
            if (n <= 0) {
                add_log(win_log, "Serverul a inchis conexiunea.");
                close(sockfd);
                sockfd = -1;
            } else {
                buf[n] = '\0';
                buf[strcspn(buf, "\r\n")] = '\0';
                char msg[300];
                snprintf(msg, sizeof(msg), "Server: %s", buf);
                add_log(win_log, msg);
            }
        }

        // 2. verificam daca a apasat utilizatorul o tasta
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            int ch = getch();
            switch (ch) {
                case KEY_LEFT:
                    selected = (selected - 1 + num_buttons) % num_buttons;
                    draw_buttons(win_menu, buttons, num_buttons, selected);
                    break;

                case KEY_RIGHT:
                    selected = (selected + 1) % num_buttons;
                    draw_buttons(win_menu, buttons, num_buttons, selected);
                    break;

                case '\n': // enter
                    if (selected == 3) {
                        running = 0; // EXIT
                    } else {
                        char cmd[32];
                        snprintf(cmd, sizeof(cmd), "%s\n", buttons[selected]);

                        if (sockfd >= 0) {
                            send(sockfd, cmd, strlen(cmd), 0);
                            char log_msg[64];
                            snprintf(log_msg, sizeof(log_msg), "Trimis la server: %s", buttons[selected]);
                            add_log(win_log, log_msg);
                        } else {
                            add_log(win_log, "Nu esti conectat la server!");
                        }
                    }
                    break;
            }
        }
    }

    // curatenie la iesire
    if (sockfd >= 0) {
        close(sockfd);
    }
    delwin(win_board);
    delwin(win_log);
    delwin(win_menu);
    endwin();
    return 0;
}
