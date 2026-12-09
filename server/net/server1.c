#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include "../game/game.h"

#define PORT 8080
#define MAX_NAME 32
#define MAX_MSG 1024

typedef struct {
    int fd;
    char name[MAX_NAME];
} Player;

typedef struct {
    int id;
    Player p1;
    Player p2;
} Match;

Player *waiting_player = NULL;
int match_id = 1;


/* Citeste un mesaj pana la caracterul '\n' */
int read_line(int fd, char *buffer, int size)
{
    int i = 0;
    char c;

    while (i < size - 1) {
        int n = read(fd, &c, 1);

        if (n <= 0)
            return -1;

        if (c == '\n')
            break;

        if (c != '\r') {
            buffer[i] = c;
            i++;
        }
    }

    buffer[i] = '\0';

    return i;
}


/* Trimite un mesaj */
void send_message(int fd, char *message)
{
    char buffer[MAX_MSG + 2];

    snprintf(buffer, sizeof(buffer), "%s\n", message);

    write(fd, buffer, strlen(buffer));
}


/* Jucatorul 0 e p1, jucatorul 1 e p2 */
Player *get_player(Match *match, int index)
{
    if (index == 0)
        return &match->p1;
    return &match->p2;
}


/* Trimite acelasi mesaj la amandoi */
void send_both(Match *match, char *message)
{
    send_message(match->p1.fd, message);
    send_message(match->p2.fd, message);
}


/* In log apare "Jucatorul 1" sau "Jucatorul 2", punem numele in loc */
void put_names(Match *match, char *log, char *out, int size)
{
    int len = 0;
    char *p = log;

    while (*p && len < size - 1) {
        if (strncasecmp(p, "jucatorul ", 10) == 0 && (p[10] == '1' || p[10] == '2')) {
            len += snprintf(out + len, size - len, "%s", get_player(match, p[10] - '1')->name);
            p += 11;
        } else {
            out[len] = *p;
            len++;
            p++;
        }
    }

    out[len] = '\0';
}


/* Cine trebuie sa raspunda acum, in functie de faza jocului */
int who_acts(GameState *game)
{
    if (game->phase == PHASE_WAIT_NOPE)
        return game->nope_asked;

    if (game->phase == PHASE_WAIT_FAVOR)
        return 1 - game->current;

    return game->current;
}


/* Transforma comanda primita in apelul functiei din game.c */
int do_command(GameState *game, int player, char *message)
{
    char cmd[32] = "", a[32] = "", b[32] = "", c[32] = "";

    sscanf(message, "%31s %31s %31s %31s", cmd, a, b, c);

    if (strcmp(cmd, "DRAW") == 0)
        return game_draw(game, player);
    if (strcmp(cmd, "NOPE") == 0)
        return game_play_nope(game, player);
    if (strcmp(cmd, "PASS") == 0)
        return game_pass(game, player);
    if (strcmp(cmd, "DEFUSE") == 0)
        return game_defuse(game, player, atoi(a));

    int card = card_from_code(a);

    if (card < 0) {
        snprintf(game->log, LOG_MAX, "Comanda sau carte necunoscuta");
        return -1;
    }

    if (strcmp(cmd, "PLAY") == 0)
        return game_play_card(game, player, card);
    if (strcmp(cmd, "GIVE") == 0)
        return game_give_favor(game, player, card);

    if (strcmp(cmd, "COMBO") == 0) {
        /* COMBO TACOCAT 2  sau  COMBO TACOCAT 3 DEFUSE */
        int named = card;

        if (c[0] != '\0')
            named = card_from_code(c);

        if (named < 0) {
            snprintf(game->log, LOG_MAX, "Carte ceruta necunoscuta");
            return -1;
        }

        return game_play_combo(game, player, card, atoi(b), named);
    }

    snprintf(game->log, LOG_MAX, "Comanda necunoscuta");
    return -1;
}


/* Trimite fiecarui jucator starea jocului si mana lui */
void send_state(Match *match, GameState *game)
{
    char message[MAX_MSG];

    for (int i = 0; i < 2; i++) {
        Player *player = get_player(match, i);

        snprintf(message, sizeof(message), "STATE rand=%s ture=%d pachet=%d adversar=%d",
                 game->current == i ? "DA" : "NU",
                 game->turns_left,
                 game->deck.size,
                 game->hands[1 - i].size);
        send_message(player->fd, message);

        /* Mana o vede doar el */
        int len = snprintf(message, sizeof(message), "HAND");
        for (int k = 0; k < game->hands[i].size; k++)
            len += snprintf(message + len, sizeof(message) - len, " %s",
                            card_code(game->hands[i].cards[k]));
        send_message(player->fd, message);
    }

    /* Intrebarile merg doar la cine trebuie sa raspunda, celalalt asteapta */
    if (game->phase == PHASE_WAIT_NOPE) {
        snprintf(message, sizeof(message), "NOPE? %s", card_code(game->buffer[0].card));
        send_message(get_player(match, game->nope_asked)->fd, message);
        send_message(get_player(match, 1 - game->nope_asked)->fd,
                     "WAITING asteptam raspunsul adversarului la Nope");
    }

    if (game->phase == PHASE_WAIT_FAVOR) {
        send_message(get_player(match, 1 - game->current)->fd, "FAVOR? alege o carte cu GIVE");
        send_message(get_player(match, game->current)->fd, "WAITING asteptam cartea de la adversar");
    }

    if (game->phase == PHASE_WAIT_DEFUSE) {
        snprintf(message, sizeof(message), "DEFUSE? alege pozitia 0-%d", game->deck.size);
        send_message(get_player(match, game->current)->fd, message);
        send_message(get_player(match, 1 - game->current)->fd, "WAITING adversarul pune Kitten-ul inapoi");
    }

    /* See the future doar la cel care a jucat-o */
    if (game->future_player >= 0) {
        int len = snprintf(message, sizeof(message), "FUTURE");
        for (int k = 0; k < game->future_count; k++)
            len += snprintf(message + len, sizeof(message) - len, " %s", card_code(game->future[k]));
        send_message(get_player(match, game->future_player)->fd, message);
        game->future_player = -1;
    }
}


/* Thread-ul care gestioneaza un meci */
void *match_thread(void *arg)
{
    Match *match = (Match *)arg;

    char message[MAX_MSG];
    char text[LOG_MAX * 2];
    GameState game;

    printf("Meciul %d a inceput: %s vs %s\n",
           match->id,
           match->p1.name,
           match->p2.name);

    game_init(&game, (unsigned int)time(NULL) ^ (unsigned int)match->id);

    snprintf(message, sizeof(message), "START %s", match->p2.name);
    send_message(match->p1.fd, message);
    snprintf(message, sizeof(message), "START %s", match->p1.name);
    send_message(match->p2.fd, message);

    put_names(match, game.log, text, sizeof(text));
    snprintf(message, sizeof(message), "LOG %s", text);
    send_both(match, message);
    send_state(match, &game);

    while (game.phase != PHASE_OVER) {

        /* Citim doar de la jucatorul care trebuie sa raspunda */
        int index = who_acts(&game);
        Player *active = get_player(match, index);
        Player *opponent = get_player(match, 1 - index);

        int n = read_line(active->fd, message, MAX_MSG);

        if (n < 0 || strcmp(message, "QUIT") == 0) {
            printf("Meciul %d: %s a iesit\n", match->id, active->name);
            send_message(opponent->fd, "GAME_OVER adversarul a iesit");
            break;
        }

        printf("Meciul %d: %s -> %s\n", match->id, active->name, message);

        /* Mutare gresita, ii spunem doar lui de ce */
        if (do_command(&game, index, message) < 0) {
            snprintf(text, sizeof(text), "ERROR %s", game.log);
            send_message(active->fd, text);
            continue;
        }

        /* Mutare buna, o vad amandoi */
        put_names(match, game.log, text, sizeof(text));
        snprintf(message, sizeof(message), "LOG %s", text);
        send_both(match, message);
        send_state(match, &game);

        if (game.phase == PHASE_OVER) {
            send_message(get_player(match, game.winner)->fd, "GAME_OVER WIN");
            send_message(get_player(match, 1 - game.winner)->fd, "GAME_OVER LOSE");
        }
    }

    close(match->p1.fd);
    close(match->p2.fd);

    printf("Meciul %d s-a terminat.\n", match->id);

    free(match);

    return NULL;
}


/* Programul principal */
int main()
{
    int server_fd;
    int client_fd;

    struct sockaddr_in server_addr;

    pthread_t thread;

    /* Serverul nu se opreste daca un client iese brusc */
    signal(SIGPIPE, SIG_IGN);

    /* Cream socket-ul serverului */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        printf("Eroare la socket!\n");
        return 1;
    }

    /* Putem reporni serverul imediat pe acelasi port */
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    /* Pregatim adresa serverului */
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    /* Asociem socket-ul cu adresa */
    if (bind(server_fd,
             (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {

        printf("Eroare la bind!\n");
        close(server_fd);
        return 1;
    }

    /* Serverul incepe sa asculte conexiuni */
    if (listen(server_fd, 10) < 0) {
        printf("Eroare la listen!\n");
        close(server_fd);
        return 1;
    }

    printf("Serverul asteapta jucatori pe portul %d...\n", PORT);

    while (1) {

        /* Asteptam un client */
        client_fd = accept(server_fd, NULL, NULL);

        if (client_fd < 0) {
            printf("Eroare la accept!\n");
            continue;
        }

        /* Alocam memorie pentru jucator */
        Player *player = malloc(sizeof(Player));

        if (player == NULL) {
            close(client_fd);
            continue;
        }

        player->fd = client_fd;

        /* Primim numele jucatorului */
        char message[MAX_MSG];

        int n = read_line(client_fd, message, MAX_MSG);

        if (n <= 5 || strncmp(message, "NAME ", 5) != 0) {
            send_message(client_fd, "INVALID_NAME");
            close(client_fd);
            free(player);
            continue;
        }

        if (strlen(message + 5) >= MAX_NAME) {
            send_message(client_fd, "NAME_TOO_LONG");
            close(client_fd);
            free(player);
            continue;
        }

        strcpy(player->name, message + 5);

        printf("Jucator conectat: %s\n", player->name);

        /* Daca nu avem un jucator in asteptare */
        if (waiting_player == NULL) {

            waiting_player = player;

            send_message(client_fd, "WAIT asteptam un adversar");

            printf("%s asteapta un adversar.\n", player->name);
        }

        /* Daca avem deja un jucator, formam un meci */
        else {

            Match *match = malloc(sizeof(Match));

            if (match == NULL) {
                send_message(client_fd, "SERVER_ERROR");
                close(client_fd);
                free(player);
                continue;
            }

            match->id = match_id++;

            match->p1 = *waiting_player;
            match->p2 = *player;

            free(waiting_player);
            free(player);

            waiting_player = NULL;

            /* Cream thread-ul pentru meci */
            if (pthread_create(&thread, NULL, match_thread, match) != 0) {

                printf("Eroare la crearea thread-ului!\n");

                close(match->p1.fd);
                close(match->p2.fd);

                free(match);
                continue;
            }

            /* Thread-ul va fi detached */
            pthread_detach(thread);
        }
    }

    close(server_fd);

    return 0;
}
