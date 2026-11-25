#include <stdio.h>
#include "game.h"

static int errors = 0;

static void check(const char *what, int ok)
{
    printf("  [%s] %s\n", ok ? "OK" : "EROARE", what);
    if (!ok)
        errors++;
}

// prima carte din lista e deasupra
static void set_teanc(Teanc *t, const CardType *cards, int n)
{
    teanc_init(t);
    for (int i = n - 1; i >= 0; i--)
        teanc_push(t, cards[i]);
}

// meci cu carti fixe ca testele sa iasa mereu la fel, incepe jucatorul 1
static void setup(GameState *g)
{
    CardType h0[] = { CARD_ATTACK, CARD_SKIP, CARD_FAVOR, CARD_SHUFFLE,
                      CARD_SEE_THE_FUTURE, CARD_NOPE, CARD_POTATO, CARD_POTATO,
                      CARD_BEARD, CARD_BEARD, CARD_BEARD, CARD_DEFUSE };
    CardType h1[] = { CARD_ATTACK, CARD_SKIP, CARD_NOPE, CARD_NOPE,
                      CARD_TACOCAT, CARD_DEFUSE };
    CardType d[]  = { CARD_RAINBOW, CARD_CATTERMELON, CARD_SKIP,
                      CARD_EXPLODING_KITTEN, CARD_TACOCAT };

    game_init(g, 12345);
    set_teanc(&g->hands[0], h0, 12);
    set_teanc(&g->hands[1], h1, 6);
    set_teanc(&g->deck, d, 5);
    g->current = 0;
}

int main(void)
{
    GameState g;

    printf("TEST 1: initializare\n");
    game_init(&g, 42);
    check("pachet 35, maini de 8", g.deck.size == 35 && g.hands[0].size == 8 && g.hands[1].size == 8);
    check("faza TURN, 1 tura, fara castigator", g.phase == PHASE_TURN && g.turns_left == 1 && g.winner == -1);

    printf("\nTEST 2: Skip\n");
    setup(&g);
    game_play_card(&g, 0, CARD_SKIP);
    check("dupa Skip efectul asteapta fereastra de Nope", g.phase == PHASE_NOPE_WINDOW && g.current == 0);
    game_resolve(&g);
    check("dupa rezolvare randul trece la jucatorul 2", g.current == 1 && g.turns_left == 1);

    printf("\nTEST 3: Attack si Skip sub Attack\n");
    setup(&g);
    game_play_card(&g, 0, CARD_ATTACK);
    game_resolve(&g);
    check("jucatorul 2 are 2 ture", g.current == 1 && g.turns_left == 2);
    game_play_card(&g, 1, CARD_SKIP);
    game_resolve(&g);
    check("Skip anuleaza o tura, ramane 1", g.current == 1 && g.turns_left == 1);
    game_draw(&g, 1);
    check("dupa tragere randul trece la jucatorul 1", g.current == 0 && g.turns_left == 1);

    printf("\nTEST 4: Attack cumulat\n");
    setup(&g);
    game_play_card(&g, 0, CARD_ATTACK);
    game_resolve(&g);
    game_play_card(&g, 1, CARD_ATTACK);
    game_resolve(&g);
    check("jucatorul 1 are 2 + 2 = 4 ture", g.current == 0 && g.turns_left == 4);

    printf("\nTEST 5: Nope si buffer de evenimente\n");
    setup(&g);
    game_play_card(&g, 0, CARD_SKIP);
    game_play_nope(&g, 1);
    check("in buffer: actiunea + 1 Nope", g.pending.count == 2);
    game_resolve(&g);
    check("1 Nope (impar): Skip anulat, jucatorul 1 ramane la rand", g.current == 0 && g.phase == PHASE_TURN);
    game_play_card(&g, 0, CARD_ATTACK);
    game_play_nope(&g, 1);
    game_play_nope(&g, 0);
    check("in buffer: actiunea + 2 Nope", g.pending.count == 3);
    game_resolve(&g);
    check("2 Nope (par): Attack se aplica", g.current == 1 && g.turns_left == 2);
    check("Nope fara actiune in buffer e refuzat", game_play_nope(&g, 1) == RES_WRONG_PHASE);

    printf("\nTEST 6: Favor\n");
    setup(&g);
    game_play_card(&g, 0, CARD_FAVOR);
    game_resolve(&g);
    check("se asteapta raspunsul adversarului", g.phase == PHASE_WAIT_FAVOR);
    check("jucatorul 1 nu poate raspunde in locul adversarului",
          game_give_favor(&g, 0, CARD_TACOCAT) == RES_NOT_YOUR_TURN);
    int before = g.hands[0].size;
    game_give_favor(&g, 1, CARD_TACOCAT);
    check("jucatorul 1 a primit Tacocat", g.hands[0].size == before + 1 &&
          teanc_count(&g.hands[0], CARD_TACOCAT) == 1 && g.phase == PHASE_TURN);

    printf("\nTEST 7: See the Future\n");
    setup(&g);
    game_play_card(&g, 0, CARD_SEE_THE_FUTURE);
    game_resolve(&g);
    check("vede Rainbow, Cattermelon, Skip", g.future_count == 3 &&
          g.future[0] == CARD_RAINBOW && g.future[1] == CARD_CATTERMELON && g.future[2] == CARD_SKIP);
    check("pachetul nu s-a schimbat", g.deck.size == 5);

    printf("\nTEST 8: Shuffle\n");
    setup(&g);
    game_play_card(&g, 0, CARD_SHUFFLE);
    game_resolve(&g);
    check("pachetul are tot 5 carti", g.deck.size == 5 && teanc_count(&g.deck, CARD_EXPLODING_KITTEN) == 1);

    printf("\nTEST 9: combinatii\n");
    setup(&g);
    int h0 = g.hands[0].size, h1 = g.hands[1].size;
    game_play_combo(&g, 0, CARD_POTATO, 2, CARD_POTATO);
    game_resolve(&g);
    check("pereche: furt la intamplare", g.hands[0].size == h0 - 2 + 1 && g.hands[1].size == h1 - 1);
    setup(&g);
    game_play_combo(&g, 0, CARD_BEARD, 3, CARD_DEFUSE);
    game_resolve(&g);
    check("triplu: a cerut Defuse si l-a primit", teanc_count(&g.hands[0], CARD_DEFUSE) == 2 &&
          teanc_count(&g.hands[1], CARD_DEFUSE) == 0);
    game_play_combo(&g, 0, CARD_POTATO, 3, CARD_SKIP);
    check("triplu cu doar 2 carti e refuzat", g.phase == PHASE_TURN);
    check("pisica singura nu se poate juca", game_play_card(&g, 0, CARD_TACOCAT) == RES_INVALID);

    printf("\nTEST 10: Exploding Kitten si Defuse\n");
    setup(&g);
    for (int i = 0; i < 3; i++) {      // rainbow, cattermelon, skip
        game_draw(&g, g.current);
    }
    check("jucatorul 2 e la rand, urmeaza Kitten", g.current == 1);
    game_draw(&g, 1);
    check("a avut Defuse, alege pozitia", g.phase == PHASE_WAIT_DEFUSE && teanc_count(&g.hands[1], CARD_DEFUSE) == 0);
    game_defuse(&g, 1, 0);
    CardType top;
    teanc_peek(&g.deck, 0, &top);
    check("Kitten pus deasupra, randul trece la jucatorul 1", top == CARD_EXPLODING_KITTEN && g.current == 0);
    teanc_remove_type(&g.hands[0], CARD_DEFUSE);   // ii luam defuse-ul
    game_draw(&g, 0);
    check("fara Defuse: jucatorul 1 explodeaza, castiga 2", g.phase == PHASE_OVER && g.winner == 1);
    check("mana lui a ajuns in decartate", g.hands[0].size == 0);

    printf("\nTEST 11: mutari refuzate\n");
    setup(&g);
    check("jucatorul 2 nu poate juca in tura lui 1", game_play_card(&g, 1, CARD_SKIP) == RES_NOT_YOUR_TURN);
    check("nu poti juca o carte pe care n-o ai", game_play_card(&g, 0, CARD_TACOCAT) != RES_OK);
    game_play_card(&g, 0, CARD_SKIP);
    check("nu poti trage cat timp e fereastra de Nope", game_draw(&g, 0) == RES_WRONG_PHASE);

    if (errors == 0)
        printf("\nToate testele au trecut.\n");
    else
        printf("\n%d teste au esuat.\n", errors);
    return errors;
}
