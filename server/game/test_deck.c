#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "deck.h"

static int errors = 0;

static void check(const char *what, int got, int expected)
{
    if (got == expected) {
        printf("  [OK]     %s: %d\n", what, got);
    } else {
        printf("  [EROARE] %s: %d, asteptat %d\n", what, got, expected);
        errors++;
    }
}

int main(void)
{
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();
    Teanc deck;
    Teanc hands[NUM_PLAYERS];
    CardType c;

    printf("TEST 1: pachetul complet\n");
    deck_fill_full(&deck);
    check("Total carti", deck.size, 56);
    for (int t = 0; t < CARD_TYPE_COUNT; t++)
        check(card_name(t), teanc_count(&deck, t), card_info(t)->count);

    printf("\nTEST 2: amestecarea\n");
    teanc_shuffle(&deck, &seed);
    check("Carti dupa amestecare", deck.size, 56);
    printf("  Primele 5 carti:");
    for (int i = 0; i < 5; i++) {
        teanc_peek(&deck, i, &c);
        printf(" %s%s", card_name(c), i < 4 ? "," : "\n");
    }

    printf("\nTEST 3: inserare pe pozitia 2 (ca la Defuse)\n");
    teanc_pop(&deck, &c);
    teanc_insert_at(&deck, 2, CARD_EXPLODING_KITTEN);
    teanc_peek(&deck, 2, &c);
    check("A treia carte de sus e Exploding Kitten", c == CARD_EXPLODING_KITTEN, 1);

    printf("\nTEST 4: pregatirea pentru 2 jucatori\n");
    deck_prepare(&deck, hands, &seed);
    check("Carti in pachet", deck.size, 35);
    check("Exploding Kitten in pachet", teanc_count(&deck, CARD_EXPLODING_KITTEN), 1);
    check("Defuse in joc", teanc_count(&deck, CARD_DEFUSE)
                         + teanc_count(&hands[0], CARD_DEFUSE)
                         + teanc_count(&hands[1], CARD_DEFUSE), 4);
    for (int i = 0; i < NUM_PLAYERS; i++) {
        char what[40];
        snprintf(what, sizeof(what), "Carti in mana jucatorului %d", i + 1);
        check(what, hands[i].size, 8);
    }

    printf("\nTEST 5: coduri de protocol\n");
    check("card_from_code(\"NOPE\")", card_from_code("NOPE"), CARD_NOPE);
    check("card_from_code(\"ABC\")", card_from_code("ABC"), -1);

    printf("\nMainile jucatorilor:\n");
    teanc_print(&hands[0], "Jucator 1");
    teanc_print(&hands[1], "Jucator 2");

    if (errors == 0)
        printf("\nToate testele au trecut.\n");
    else
        printf("\n%d teste au esuat.\n", errors);
    return errors;
}
