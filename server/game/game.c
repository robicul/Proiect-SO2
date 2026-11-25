#include <stdio.h>
#include <stdlib.h>
#include "game.h"

static int opponent(int player)
{
    return 1 - player;
}

// din mana in decartate
static int discard_from_hand(GameState *g, int player, CardType card)
{
    if (teanc_remove_type(&g->hands[player], card) != 0)
        return -1;
    teanc_push(&g->discard, card);
    return 0;
}

// dintr-o mana in alta
static int move_card(Teanc *from, Teanc *to, CardType card)
{
    if (teanc_remove_type(from, card) != 0)
        return -1;
    return teanc_push(to, card);
}

static void end_one_turn(GameState *g)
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
    g->pending.count = 0;
    g->future_count = 0;
    g->future_player = -1;
    g->winner = -1;
    snprintf(g->log, LOG_MAX, "Meciul a inceput, incepe jucatorul %d", g->current + 1);
}

GameResult game_play_card(GameState *g, int player, CardType card)
{
    if (g->phase != PHASE_TURN)
        return RES_WRONG_PHASE;
    if (player != g->current)
        return RES_NOT_YOUR_TURN;

    // kitten, defuse si nope nu merg aici, pisicile doar in combinatii
    if (card == CARD_EXPLODING_KITTEN || card == CARD_DEFUSE ||
        card == CARD_NOPE || card_is_cat(card))
        return RES_INVALID;

    if (discard_from_hand(g, player, card) != 0)
        return RES_NO_SUCH_CARD;

    // nu aplicam efectul acum, intai asteptam nope
    g->pending.count = 1;
    g->pending.events[0].type = EV_CARD;
    g->pending.events[0].player = player;
    g->pending.events[0].card = card;
    g->phase = PHASE_NOPE_WINDOW;

    snprintf(g->log, LOG_MAX, "Jucatorul %d a jucat %s", player + 1, card_name(card));
    return RES_OK;
}

GameResult game_play_combo(GameState *g, int player, CardType card, int count, CardType named)
{
    if (g->phase != PHASE_TURN)
        return RES_WRONG_PHASE;
    if (player != g->current)
        return RES_NOT_YOUR_TURN;
    if (count != 2 && count != 3)
        return RES_INVALID;
    if (card == CARD_EXPLODING_KITTEN)
        return RES_INVALID;
    if (count == 3 && card_info(named) == NULL)
        return RES_INVALID;
    if (teanc_count(&g->hands[player], card) < count)
        return RES_NO_SUCH_CARD;

    for (int i = 0; i < count; i++)
        discard_from_hand(g, player, card);

    g->pending.count = 1;
    g->pending.events[0].type = (count == 2) ? EV_PAIR : EV_TRIPLE;
    g->pending.events[0].player = player;
    g->pending.events[0].card = card;
    g->pending.events[0].named = named;
    g->phase = PHASE_NOPE_WINDOW;

    snprintf(g->log, LOG_MAX, "Jucatorul %d a jucat %d x %s", player + 1, count, card_name(card));
    return RES_OK;
}

GameResult game_play_nope(GameState *g, int player)
{
    // merge doar daca e ceva in buffer, poate da oricine
    if (g->phase != PHASE_NOPE_WINDOW)
        return RES_WRONG_PHASE;
    if (g->pending.count >= EVENT_BUFFER_MAX)
        return RES_INVALID;
    if (discard_from_hand(g, player, CARD_NOPE) != 0)
        return RES_NO_SUCH_CARD;

    Event *e = &g->pending.events[g->pending.count++];
    e->type = EV_NOPE;
    e->player = player;
    e->card = CARD_NOPE;

    snprintf(g->log, LOG_MAX, "Jucatorul %d a jucat Nope (%d in total)",
             player + 1, g->pending.count - 1);
    return RES_OK;
}

static void apply_attack(GameState *g)
{
    // daca era atacat se aduna turele ramase
    int extra = g->under_attack ? g->turns_left : 0;
    g->current = opponent(g->current);
    g->turns_left = extra + 2;
    g->under_attack = 1;
    snprintf(g->log, LOG_MAX, "Attack: jucatorul %d are de facut %d ture",
             g->current + 1, g->turns_left);
}

static void apply_skip(GameState *g)
{
    end_one_turn(g);
    snprintf(g->log, LOG_MAX, "Skip: o tura incheiata fara tragere");
}

static void apply_shuffle(GameState *g)
{
    teanc_shuffle(&g->deck, &g->seed);
    snprintf(g->log, LOG_MAX, "Shuffle: pachetul a fost amestecat");
}

static void apply_see_the_future(GameState *g, int player)
{
    g->future_count = 0;
    g->future_player = player;
    for (int i = 0; i < FUTURE_CARDS; i++) {
        if (teanc_peek(&g->deck, i, &g->future[i]) != 0)
            break;
        g->future_count++;
    }
    snprintf(g->log, LOG_MAX, "See the Future: jucatorul %d vede primele %d carti",
             player + 1, g->future_count);
}

static void apply_favor(GameState *g, int player)
{
    int opp = opponent(player);
    if (g->hands[opp].size == 0) {
        snprintf(g->log, LOG_MAX, "Favor: adversarul nu are carti");
        return;
    }
    g->phase = PHASE_WAIT_FAVOR;
    snprintf(g->log, LOG_MAX, "Favor: jucatorul %d trebuie sa aleaga o carte", opp + 1);
}

static void apply_pair(GameState *g, int player)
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
    snprintf(g->log, LOG_MAX, "Pereche: jucatorul %d a furat %s", player + 1, card_name(stolen));
}

static void apply_triple(GameState *g, int player, CardType named)
{
    Teanc *victim = &g->hands[opponent(player)];
    if (move_card(victim, &g->hands[player], named) == 0)
        snprintf(g->log, LOG_MAX, "Triplu: jucatorul %d a primit %s", player + 1, card_name(named));
    else
        snprintf(g->log, LOG_MAX, "Triplu: adversarul nu are %s", card_name(named));
}

// cand se termina timpul pt nope
void game_resolve(GameState *g)
{
    if (g->phase != PHASE_NOPE_WINDOW || g->pending.count == 0)
        return;

    Event action = g->pending.events[0];
    int nopes = g->pending.count - 1;
    g->pending.count = 0;
    g->phase = PHASE_TURN;

    // impar = anulat
    if (nopes % 2 == 1) {
        snprintf(g->log, LOG_MAX, "%s a fost anulat de Nope", card_name(action.card));
        return;
    }

    switch (action.type) {
    case EV_PAIR:
        apply_pair(g, action.player);
        break;
    case EV_TRIPLE:
        apply_triple(g, action.player, action.named);
        break;
    case EV_CARD:
        switch (action.card) {
        case CARD_ATTACK:         apply_attack(g); break;
        case CARD_SKIP:           apply_skip(g); break;
        case CARD_SHUFFLE:        apply_shuffle(g); break;
        case CARD_SEE_THE_FUTURE: apply_see_the_future(g, action.player); break;
        case CARD_FAVOR:          apply_favor(g, action.player); break;
        default: break;
        }
        break;
    default:
        break;
    }
}

GameResult game_draw(GameState *g, int player)
{
    if (g->phase != PHASE_TURN)
        return RES_WRONG_PHASE;
    if (player != g->current)
        return RES_NOT_YOUR_TURN;

    CardType card;
    if (teanc_pop(&g->deck, &card) != 0)
        return RES_INVALID;

    if (card != CARD_EXPLODING_KITTEN) {
        teanc_push(&g->hands[player], card);
        snprintf(g->log, LOG_MAX, "Jucatorul %d a tras o carte", player + 1);
        end_one_turn(g);
        return RES_OK;
    }

    // a tras kitten
    if (discard_from_hand(g, player, CARD_DEFUSE) == 0) {
        g->phase = PHASE_WAIT_DEFUSE;
        snprintf(g->log, LOG_MAX, "Jucatorul %d a tras Exploding Kitten si a folosit Defuse",
                 player + 1);
        return RES_OK;
    }

    // n-are defuse, a pierdut
    teanc_push(&g->discard, CARD_EXPLODING_KITTEN);
    CardType c;
    while (teanc_pop(&g->hands[player], &c) == 0)
        teanc_push(&g->discard, c);

    g->winner = opponent(player);
    g->phase = PHASE_OVER;
    snprintf(g->log, LOG_MAX, "Jucatorul %d a explodat! Castiga jucatorul %d",
             player + 1, g->winner + 1);
    return RES_OK;
}

GameResult game_defuse(GameState *g, int player, int pos_from_top)
{
    if (g->phase != PHASE_WAIT_DEFUSE)
        return RES_WRONG_PHASE;
    if (player != g->current)
        return RES_NOT_YOUR_TURN;
    if (teanc_insert_at(&g->deck, pos_from_top, CARD_EXPLODING_KITTEN) != 0)
        return RES_INVALID;

    g->phase = PHASE_TURN;
    // nu scriem pozitia, e secreta
    snprintf(g->log, LOG_MAX, "Jucatorul %d a pus Kitten-ul inapoi in pachet", player + 1);
    end_one_turn(g);
    return RES_OK;
}

GameResult game_give_favor(GameState *g, int player, CardType card)
{
    if (g->phase != PHASE_WAIT_FAVOR)
        return RES_WRONG_PHASE;
    if (player != opponent(g->current))
        return RES_NOT_YOUR_TURN;
    if (move_card(&g->hands[player], &g->hands[g->current], card) != 0)
        return RES_NO_SUCH_CARD;

    g->phase = PHASE_TURN;
    snprintf(g->log, LOG_MAX, "Jucatorul %d a dat %s", player + 1, card_name(card));
    return RES_OK;
}

const char *game_result_text(GameResult r)
{
    switch (r) {
    case RES_OK:            return "OK";
    case RES_NOT_YOUR_TURN: return "Nu e randul tau";
    case RES_WRONG_PHASE:   return "Nu se poate acum";
    case RES_NO_SUCH_CARD:  return "Nu ai cartea";
    case RES_INVALID:       return "Mutare invalida";
    }
    return "?";
}
