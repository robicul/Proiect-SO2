#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "deck.h"

int main(void)
{
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();
    Teanc deck;
    Teanc hands[NUM_PLAYERS];

    /* Test 1: pachetul complet */
    deck_fill_full(&deck);
    printf("TEST 1: pachet complet = %d carti (trebuie 56)\n", deck.size);
    for (int t = 0; t < CARD_TYPE_COUNT; t++)
        printf("  %-18s %d\n", card_name(t), teanc_count(&deck, t));

    /* Test 2: amestecarea */
    teanc_shuffle(&deck, &seed);
    printf("\nTEST 2: primele 5 carti dupa amestecare:\n");
    for (int i = 0; i < 5; i++) {
        CardType c;
        teanc_peek(&deck, i, &c);
        printf("  %d. %s\n", i + 1, card_name(c));
    }

    /* Test 3: tragem o carte, apoi o inseram pe pozitia 2 (ca la Defuse) */
    CardType drawn;
    teanc_pop(&deck, &drawn);
    printf("\nTEST 3: am tras %s, au ramas %d carti\n", card_name(drawn), deck.size);
    if (teanc_insert_at(&deck, 2, CARD_EXPLODING_KITTEN) != 0)
        printf("  EROARE la inserare!\n");
    printf("  am pus Exploding Kitten pe pozitia 2 de sus (a 3-a carte):\n");
    for (int i = 0; i < 4; i++) {
        CardType c;
        teanc_peek(&deck, i, &c);
        printf("  %d. %s\n", i + 1, card_name(c));
    }

    /* Test 4: pregatirea pentru 2 jucatori */
    deck_prepare(&deck, hands, &seed);
    printf("\nTEST 4: pregatire pentru 2 jucatori\n");
    printf("  pachet: %d carti (trebuie 35)\n", deck.size);
    printf("  Exploding Kitten in pachet: %d (trebuie 1)\n",
           teanc_count(&deck, CARD_EXPLODING_KITTEN));
    int defuse_total = teanc_count(&deck, CARD_DEFUSE)
                     + teanc_count(&hands[0], CARD_DEFUSE)
                     + teanc_count(&hands[1], CARD_DEFUSE);
    printf("  Defuse in joc: %d (trebuie 4)\n", defuse_total);
    for (int i = 0; i < 2; i++) {
        printf("  Jucator %d: %d carti (trebuie 8)\n", i + 1, hands[i].size);
        teanc_print(&hands[i], "    mana");
    }

    printf("\ncard_from_code(\"NOPE\") = %d (trebuie %d)\n",
           card_from_code("NOPE"), CARD_NOPE);
    return 0;
}

