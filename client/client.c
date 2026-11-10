#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <ncurses.h>

// --- 1. CONECTAREA LA SERVER ---
int connect_to_server() {
    // 1. Cream socket-ul (capatul firului de comunicare)
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);

    // 2. Setam unde vrem sa ne conectam (IP si Port)
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    // 3. Apelam functia de conectare
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        return -1;
    }

    return sockfd;
}

// --- 2. INITIALIZAREA GRAFICII ---
void init_gui() {
    initscr();   // Preia controlul terminalului pentru a desena
    cbreak();    // Citeste tastele instant (nu asteapta sa apesi Enter)
    noecho();    // Nu afisa pe ecran literele cand jucatorul le tasteaza
    curs_set(0); // Ascunde cursorul (linia aia mica care clipeste)
}

// --- 3. MAIN PENTRU PREZENTARE ---
int main() {
    // 1. Pornim interfata ncurses
    init_gui();

    printw("Interfata grafica pornita!\n");
    printw("Incercam sa ne conectam la server...\n");
    refresh();

    // 2. Ne conectam
    int socket_server = connect_to_server();

    if (socket_server == -1) {
        printw("\n[EROARE] Serverul nu este pornit! Nu m-am putut conecta.");
    } else {
        printw("\n[SUCCES] Conectat la server cu succes!");
    }

    printw("\n\nApasa orice tasta pentru a iesi...");
    refresh();


    getch();

    if (socket_server != -1) close(socket_server);
    endwin();

    return 0;
}
