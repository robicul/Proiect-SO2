#ifndef GAME_H
#define GAME_H

#include "deck.h"

#define BUFFER_MAX   16
#define FUTURE_CARDS 3
#define LOG_MAX      128

// starea meciului
typedef enum {
    PHASE_TURN,          // joaca sau trage
    PHASE_WAIT_NOPE,     // intrebam un jucator daca da nope
    PHASE_WAIT_FAVOR,    // asteptam cartea de la adversar
    PHASE_WAIT_DEFUSE,   // alege unde pune kitten-ul
    PHASE_OVER
} GamePhase;

// o intrare din buffer
typedef struct {
    int player;
    CardType card;
    int count;        // 1 = o carte, 2 = pereche, 3 = triplu
    CardType named;   // cartea ceruta la triplu
} Event;

typedef struct {
    Teanc deck;
    Teanc discard;
    Teanc hands[NUM_PLAYERS];

    int current;        // 0 sau 1
    int turns_left;
    int under_attack;   // 1 daca a primit attack
    GamePhase phase;

    Event buffer[BUFFER_MAX];   // buffer[0] e actiunea, restul sunt nope-uri
    int buffer_count;
    int nope_asked;             // cine e intrebat acum daca da nope

    CardType future[FUTURE_CARDS];   // pt see the future
    int future_count;
    int future_player;

    int winner;          // -1 cat timp se joaca
    unsigned int seed;
    char log[LOG_MAX];   // mesaj pt clienti
} GameState;

// toate intorc 0 daca e ok si -1 daca mutarea nu e voie (motivul e in log)
void game_init(GameState *g, unsigned int seed);
int  game_play_card(GameState *g, int player, CardType card);
int  game_play_combo(GameState *g, int player, CardType card, int count, CardType named);
int  game_play_nope(GameState *g, int player);
int  game_pass(GameState *g, int player);
int  game_draw(GameState *g, int player);
int  game_defuse(GameState *g, int player, int pos_from_top);
int  game_give_favor(GameState *g, int player, CardType card);

#endif
