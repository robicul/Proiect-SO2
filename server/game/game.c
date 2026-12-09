#include <stdio.h>
#include <stdlib.h>
#include "game.h"

int opponent(int player)
{
    return 1 - player;
}

// scrie motivul in log si intoarce -1
int fail(GameState *g, const char *msg)
{
    snprintf(g->log, LOG_MAX, "%s", msg);
    return -1;
}

// din mana in decartate
int discard_from_hand(GameState *g, int player, CardType card)
{
    if (teanc_remove_type(&g->hands[player], card) != 0)
        return -1;
    return teanc_push(&g->discard, card);
}

// dintr-o mana in alta
int move_card(Teanc *from, Teanc *to, CardType card)
{
    if (teanc_remove_type(from, card) != 0)
        return -1;
    return teanc_push(to, card);
}

void end_one_turn(GameState *g)
{
    g->turns_left--;
    if (g->turns_left <= 0) {
        g->current = opponent(g->current);
        g->turns_left = 1;
        g->under_attack = 0;
    }
}

void game_init(GameState *g, unsigned int seed)
{
    g->seed = seed;
    deck_prepare(&g->deck, g->hands, &g->seed);
    teanc_init(&g->discard);

    g->current = rand_r(&g->seed) % NUM_PLAYERS;
    g->turns_left = 1;
    g->under_attack = 0;
    g->phase = PHASE_TURN;
    g->buffer_count = 0;
    g->nope_asked = -1;
    g->future_count = 0;
    g->future_player = -1;
    g->winner = -1;
    snprintf(g->log, LOG_MAX, "Meciul a inceput, incepe jucatorul %d", g->current + 1);
}

// ---------- efectele ----------

void apply_attack(GameState *g)
{
    // daca era atacat se aduna turele ramase
    int extra = g->under_attack ? g->turns_left : 0;
    g->current = opponent(g->current);
    g->turns_left = extra + 2;
    g->under_attack = 1;
    snprintf(g->log, LOG_MAX, "Attack: jucatorul %d are %d ture", g->current + 1, g->turns_left);
}

void apply_see_the_future(GameState *g, int player)
{
    g->future_count = 0;
    g->future_player = player;
    for (int i = 0; i < FUTURE_CARDS; i++) {
        if (teanc_peek(&g->deck, i, &g->future[i]) != 0)
            break;
        g->future_count++;
    }
    snprintf(g->log, LOG_MAX, "See the Future: jucatorul %d vede primele carti", player + 1);
}

void apply_favor(GameState *g, int player)
{
    if (g->hands[opponent(player)].size == 0) {
        snprintf(g->log, LOG_MAX, "Favor: adversarul nu are carti");
        return;
    }
    g->phase = PHASE_WAIT_FAVOR;
    snprintf(g->log, LOG_MAX, "Favor: jucatorul %d alege ce carte da", opponent(player) + 1);
}

void apply_pair(GameState *g, int player)
{
    Teanc *victim = &g->hands[opponent(player)];
    if (victim->size == 0) {
        snprintf(g->log, LOG_MAX, "Pereche: adversarul nu are carti");
        return;
    }
    int index = rand_r(&g->seed) % victim->size;
    CardType stolen;
    teanc_remove_at(victim, index, &stolen);
    teanc_push(&g->hands[player], stolen);
    snprintf(g->log, LOG_MAX, "Pereche: jucatorul %d a furat o carte", player + 1);
}

void apply_triple(GameState *g, int player, CardType named)
{
    if (move_card(&g->hands[opponent(player)], &g->hands[player], named) == 0)
        snprintf(g->log, LOG_MAX, "Triplu: jucatorul %d a primit %s", player + 1, card_name(named));
    else
        snprintf(g->log, LOG_MAX, "Triplu: adversarul nu are %s", card_name(named));
}

// ---------- bufferul ----------

void add_event(GameState *g, int player, CardType card, int count, CardType named)
{
    Event *e = &g->buffer[g->buffer_count];
    e->player = player;
    e->card = card;
    e->count = count;
    e->named = named;
    g->buffer_count++;
}

// nimeni nu mai pune nimic in buffer, aplicam sau anulam actiunea
void resolve_buffer(GameState *g)
{
    Event action = g->buffer[0];
    int nopes = g->buffer_count - 1;

    g->buffer_count = 0;
    g->nope_asked = -1;
    g->phase = PHASE_TURN;

    // impar = anulat
    if (nopes % 2 == 1) {
        snprintf(g->log, LOG_MAX, "%s a fost anulat cu Nope", card_name(action.card));
        return;
    }

    if (action.count == 2) {
        apply_pair(g, action.player);
    } else if (action.count == 3) {
        apply_triple(g, action.player, action.named);
    } else if (action.card == CARD_ATTACK) {
        apply_attack(g);
    } else if (action.card == CARD_SKIP) {
        end_one_turn(g);
        snprintf(g->log, LOG_MAX, "Skip: tura incheiata fara tragere");
    } else if (action.card == CARD_SHUFFLE) {
        teanc_shuffle(&g->deck, &g->seed);
        snprintf(g->log, LOG_MAX, "Shuffle: pachetul a fost amestecat");
    } else if (action.card == CARD_SEE_THE_FUTURE) {
        apply_see_the_future(g, action.player);
    } else if (action.card == CARD_FAVOR) {
        apply_favor(g, action.player);
    }
}

// intrebam jucatorul daca vrea sa dea nope
// daca nu are nope n-are ce pune in buffer, deci rezolvam direct
void ask_nope(GameState *g, int player)
{
    if (teanc_count(&g->hands[player], CARD_NOPE) == 0) {
        resolve_buffer(g);
        return;
    }
    g->nope_asked = player;
    g->phase = PHASE_WAIT_NOPE;
}

// ---------- ce poate face un jucator ----------

int game_play_card(GameState *g, int player, CardType card)
{
    if (g->phase != PHASE_TURN)
        return fail(g, "Nu se poate acum");
    if (player != g->current)
        return fail(g, "Nu e randul tau");
    // kitten, defuse si nope nu merg aici, pisicile doar in combinatii
    if (card == CARD_EXPLODING_KITTEN || card == CARD_DEFUSE ||
        card == CARD_NOPE || card_is_cat(card))
        return fail(g, "Cartea asta nu se joaca asa");
    if (discard_from_hand(g, player, card) != 0)
        return fail(g, "Nu ai cartea");

    g->buffer_count = 0;
    add_event(g, player, card, 1, card);
    snprintf(g->log, LOG_MAX, "Jucatorul %d a jucat %s", player + 1, card_name(card));
    ask_nope(g, opponent(player));
    return 0;
}

int game_play_combo(GameState *g, int player, CardType card, int count, CardType named)
{
    if (g->phase != PHASE_TURN)
        return fail(g, "Nu se poate acum");
    if (player != g->current)
        return fail(g, "Nu e randul tau");
    if (count != 2 && count != 3)
        return fail(g, "Combinatia e de 2 sau 3 carti");
    if (card == CARD_EXPLODING_KITTEN || card_info(named) == NULL)
        return fail(g, "Combinatie invalida");
    if (teanc_count(&g->hands[player], card) < count)
        return fail(g, "Nu ai destule carti");

    for (int i = 0; i < count; i++)
        discard_from_hand(g, player, card);

    g->buffer_count = 0;
    add_event(g, player, card, count, named);
    snprintf(g->log, LOG_MAX, "Jucatorul %d a jucat %d x %s", player + 1, count, card_name(card));
    ask_nope(g, opponent(player));
    return 0;
}

int game_play_nope(GameState *g, int player)
{
    if (g->phase != PHASE_WAIT_NOPE)
        return fail(g, "Nu ai ce anula");
    if (player != g->nope_asked)
        return fail(g, "Nu esti intrebat acum");
    if (g->buffer_count >= BUFFER_MAX)
        return fail(g, "Bufferul e plin");
    if (discard_from_hand(g, player, CARD_NOPE) != 0)
        return fail(g, "Nu ai Nope");

    add_event(g, player, CARD_NOPE, 1, CARD_NOPE);
    snprintf(g->log, LOG_MAX, "Jucatorul %d a dat Nope", player + 1);

    // acum il intrebam pe celalalt daca raspunde cu nope
    ask_nope(g, opponent(player));
    return 0;
}

// jucatorul intrebat nu vrea sa dea nope
int game_pass(GameState *g, int player)
{
    if (g->phase != PHASE_WAIT_NOPE)
        return fail(g, "Nu se poate acum");
    if (player != g->nope_asked)
        return fail(g, "Nu esti intrebat acum");

    resolve_buffer(g);
    return 0;
}

int game_draw(GameState *g, int player)
{
    if (g->phase != PHASE_TURN)
        return fail(g, "Nu se poate acum");
    if (player != g->current)
        return fail(g, "Nu e randul tau");

    CardType card;
    if (teanc_pop(&g->deck, &card) != 0)
        return fail(g, "Pachetul e gol");

    if (card != CARD_EXPLODING_KITTEN) {
        teanc_push(&g->hands[player], card);
        snprintf(g->log, LOG_MAX, "Jucatorul %d a tras o carte", player + 1);
        end_one_turn(g);
        return 0;
    }

    // a tras kitten si are defuse
    if (discard_from_hand(g, player, CARD_DEFUSE) == 0) {
        g->phase = PHASE_WAIT_DEFUSE;
        snprintf(g->log, LOG_MAX, "Jucatorul %d a tras Exploding Kitten si a folosit Defuse", player + 1);
        return 0;
    }

    // n-are defuse, a pierdut
    teanc_push(&g->discard, CARD_EXPLODING_KITTEN);
    CardType c;
    while (teanc_pop(&g->hands[player], &c) == 0)
        teanc_push(&g->discard, c);

    g->winner = opponent(player);
    g->phase = PHASE_OVER;
    snprintf(g->log, LOG_MAX, "Jucatorul %d a explodat! Castiga jucatorul %d", player + 1, g->winner + 1);
    return 0;
}

int game_defuse(GameState *g, int player, int pos_from_top)
{
    if (g->phase != PHASE_WAIT_DEFUSE)
        return fail(g, "Nu se poate acum");
    if (player != g->current)
        return fail(g, "Nu e randul tau");
    if (teanc_insert_at(&g->deck, pos_from_top, CARD_EXPLODING_KITTEN) != 0)
        return fail(g, "Pozitie gresita");

    g->phase = PHASE_TURN;
    // nu scriem pozitia, e secreta
    snprintf(g->log, LOG_MAX, "Jucatorul %d a pus Kitten-ul inapoi in pachet", player + 1);
    end_one_turn(g);
    return 0;
}

int game_give_favor(GameState *g, int player, CardType card)
{
    if (g->phase != PHASE_WAIT_FAVOR)
        return fail(g, "Nu se poate acum");
    if (player != opponent(g->current))
        return fail(g, "Nu tu trebuie sa dai cartea");
    if (move_card(&g->hands[player], &g->hands[g->current], card) != 0)
        return fail(g, "Nu ai cartea");

    g->phase = PHASE_TURN;
    snprintf(g->log, LOG_MAX, "Jucatorul %d a dat o carte", player + 1);
    return 0;
}
