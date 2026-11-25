#ifndef GAME_H
#define GAME_H

#include "deck.h"

#define EVENT_BUFFER_MAX 16   // actiunea + nope-urile
#define FUTURE_CARDS     3
#define LOG_MAX          128

// starea meciului
typedef enum {
    PHASE_TURN,          // joaca sau trage
    PHASE_NOPE_WINDOW,   // se poate da nope
    PHASE_WAIT_FAVOR,    // asteptam cartea de la adversar
    PHASE_WAIT_DEFUSE,   // alege unde pune kitten-ul
    PHASE_OVER
} GamePhase;

typedef enum {
    EV_CARD,     // o carte singura
    EV_PAIR,     // 2 la fel
    EV_TRIPLE,   // 3 la fel
    EV_NOPE
} EventType;

typedef struct {
    EventType type;
    int player;
    CardType card;
    CardType named;   // cartea ceruta la triplu
} Event;

// bufferul pt nope: events[0] e actiunea, restul sunt nope-uri
typedef struct {
    Event events[EVENT_BUFFER_MAX];
    int count;
} EventBuffer;

typedef enum {
    RES_OK = 0,
    RES_NOT_YOUR_TURN,
    RES_WRONG_PHASE,
    RES_NO_SUCH_CARD,
    RES_INVALID
} GameResult;

typedef struct {
    Teanc deck;
    Teanc discard;
    Teanc hands[NUM_PLAYERS];

    int current;        // 0 sau 1
    int turns_left;
    int under_attack;   // 1 daca a primit attack
    GamePhase phase;

    EventBuffer pending;

    CardType future[FUTURE_CARDS];   // pt see the future
    int future_count;
    int future_player;

    int winner;          // -1 cat timp se joaca
    unsigned int seed;
    char log[LOG_MAX];   // mesaj pt clienti
} GameState;

void game_init(GameState *g, unsigned int seed);

GameResult game_play_card(GameState *g, int player, CardType card);
GameResult game_play_combo(GameState *g, int player, CardType card, int count, CardType named);
GameResult game_play_nope(GameState *g, int player);
void       game_resolve(GameState *g);

GameResult game_draw(GameState *g, int player);
GameResult game_defuse(GameState *g, int player, int pos_from_top);
GameResult game_give_favor(GameState *g, int player, CardType card);

const char *game_result_text(GameResult r);

#endif
