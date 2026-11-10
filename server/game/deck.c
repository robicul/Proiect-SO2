#include "deck.h"

void deck_fill_full(Teanc *deck)
{
    teanc_init(deck);
    for (int t = 0; t < CARD_TYPE_COUNT; t++) {
        const CardInfo *info = card_info(t);
        for (int k = 0; k < info->count; k++)
            teanc_push(deck, t);
    }
}

void deck_prepare(Teanc *deck, Teanc hands[NUM_PLAYERS], unsigned int *seed)
{
    /* 1. pachetul complet */
    deck_fill_full(deck);

    /* 2. scoatem toate Exploding Kitten si toate Defuse */
    while (teanc_remove_type(deck, CARD_EXPLODING_KITTEN) == 0)
        ;
    while (teanc_remove_type(deck, CARD_DEFUSE) == 0)
        ;

    /* 3. fiecare jucator primeste cate un Defuse */
    for (int i = 0; i < NUM_PLAYERS; i++) {
        teanc_init(&hands[i]);
        teanc_push(&hands[i], CARD_DEFUSE);
    }

    /* 4. la 2 jucatori se pun inapoi doar 2 Defuse */
    for (int i = 0; i < DEFUSE_BACK; i++)
        teanc_push(deck, CARD_DEFUSE);

    /* 5. amestecam si impartim cate 7 carti */
    teanc_shuffle(deck, seed);
    for (int k = 0; k < START_HAND; k++) {
        for (int i = 0; i < NUM_PLAYERS; i++) {
            CardType c;
            teanc_pop(deck, &c);
            teanc_push(&hands[i], c);
        }
    }

    /* 6. adaugam un singur Exploding Kitten (jucatori - 1) si amestecam din nou */
    teanc_push(deck, CARD_EXPLODING_KITTEN);
    teanc_shuffle(deck, seed);
}
