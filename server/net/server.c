#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>

#define PORT 8080
#define NAME_MAX_LEN 32
#define LINE_MAX_LEN 256

typedef struct {
    int fd;
    char name[NAME_MAX_LEN];
} Player;

typedef struct {
    int id;
    Player p[2];
} Match;

// lobby: jucatorul care asteapta adversar
Player *waiting = NULL;
int match_count = 0;
pthread_mutex_t lobby_lock = PTHREAD_MUTEX_INITIALIZER;

// citeste o linie de la client, fara \n
// intoarce lungimea sau -1 daca s-a deconectat
int read_line(int fd, char *buf, int max)
{
    int n = 0;
    char c;
    while (n < max - 1) {
        int r = recv(fd, &c, 1, 0);
        if (r <= 0)
            return -1;
        if (c == '\n')
            break;
        if (c != '\r')
            buf[n++] = c;
    }
    buf[n] = '\0';
    return n;
}

void send_line(int fd, const char *msg)
{
    char buf[LINE_MAX_LEN + 64];
    int len = snprintf(buf, sizeof(buf), "%s\n", msg);
    send(fd, buf, len, 0);
}

// thread-ul unui meci
void *match_thread(void *arg)
{
    Match *m = arg;
    char msg[LINE_MAX_LEN + 32];

    printf("meciul %d: %s vs %s\n", m->id, m->p[0].name, m->p[1].name);

    for (int i = 0; i < 2; i++) {
        snprintf(msg, sizeof(msg), "START %s", m->p[1 - i].name);
        send_line(m->p[i].fd, msg);
    }

    // ascultam ambii jucatori
    while (1) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(m->p[0].fd, &fds);
        FD_SET(m->p[1].fd, &fds);
        int max_fd = m->p[0].fd > m->p[1].fd ? m->p[0].fd : m->p[1].fd;

        if (select(max_fd + 1, &fds, NULL, NULL, NULL) < 0)
            break;

        int gone = -1;
        for (int i = 0; i < 2; i++) {
            if (!FD_ISSET(m->p[i].fd, &fds))
                continue;

            char line[LINE_MAX_LEN];
            if (read_line(m->p[i].fd, line, sizeof(line)) < 0) {
                gone = i;
                break;
            }

            // deocamdata doar confirmam comanda
            // logica jocului se leaga aici in etapa urmatoare
            printf("meciul %d: %s -> %s\n", m->id, m->p[i].name, line);
            snprintf(msg, sizeof(msg), "OK %s", line);
            send_line(m->p[i].fd, msg);
        }

        if (gone >= 0) {
            printf("meciul %d: %s s-a deconectat\n", m->id, m->p[gone].name);
            send_line(m->p[1 - gone].fd, "GAME_OVER adversarul a iesit");
            break;
        }
    }

    close(m->p[0].fd);
    close(m->p[1].fd);
    printf("meciul %d s-a terminat\n", m->id);
    free(m);
    return NULL;
}

// thread pentru un client nou: citeste numele si il baga in lobby
void *login_thread(void *arg)
{
    Player *pl = arg;
    char line[LINE_MAX_LEN];

    if (read_line(pl->fd, line, sizeof(line)) < 0 || strncmp(line, "NAME ", 5) != 0) {
        send_line(pl->fd, "ERROR trebuie trimis NAME");
        close(pl->fd);
        free(pl);
        return NULL;
    }
    snprintf(pl->name, NAME_MAX_LEN, "%s", line + 5);
    printf("conectat: %s\n", pl->name);

    pthread_mutex_lock(&lobby_lock);
    if (waiting == NULL) {
        waiting = pl;
        pthread_mutex_unlock(&lobby_lock);
        send_line(pl->fd, "WAIT asteptam un adversar");
        return NULL;
    }

    // avem doi jucatori, facem meciul
    Match *m = malloc(sizeof(Match));
    m->id = ++match_count;
    m->p[0] = *waiting;
    m->p[1] = *pl;
    free(waiting);
    free(pl);
    waiting = NULL;
    pthread_mutex_unlock(&lobby_lock);

    pthread_t t;
    pthread_create(&t, NULL, match_thread, m);
    pthread_detach(t);
    return NULL;
}

int main(void)
{
    // ca sa nu se opreasca serverul daca un client iese
    signal(SIGPIPE, SIG_IGN);

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        return 1;
    }
    if (listen(server_fd, 10) < 0) {
        perror("listen");
        return 1;
    }

    printf("serverul asculta pe portul %d\n", PORT);

    while (1) {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd < 0) {
            perror("accept");
            continue;
        }

        Player *pl = malloc(sizeof(Player));
        pl->fd = client_fd;
        pl->name[0] = '\0';

        pthread_t t;
        pthread_create(&t, NULL, login_thread, pl);
        pthread_detach(t);
    }

    close(server_fd);
    return 0;
}
