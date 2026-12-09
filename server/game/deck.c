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
    // pachetul complet
    deck_fill_full(deck);

    // scoatem kitten-urile si defuse-urile
    while (teanc_remove_type(deck, CARD_EXPLODING_KITTEN) == 0)
        ;
    while (teanc_remove_type(deck, CARD_DEFUSE) == 0)
        ;

    // fiecare primeste un defuse
    for (int i = 0; i < NUM_PLAYERS; i++) {
        teanc_init(&hands[i]);
        teanc_push(&hands[i], CARD_DEFUSE);
    }

    // la 2 jucatori se pun inapoi doar 2 defuse
    for (int i = 0; i < DEFUSE_BACK; i++)
        teanc_push(deck, CARD_DEFUSE);

    // amestecam si dam cate 7 carti
    teanc_shuffle(deck, seed);
    for (int k = 0; k < START_HAND; k++) {
        for (int i = 0; i < NUM_PLAYERS; i++) {
            CardType c;
            teanc_pop(deck, &c);
            teanc_push(&hands[i], c);
        }
    }

    // un singur kitten la 2 jucatori, apoi amestecam iar
    teanc_push(deck, CARD_EXPLODING_KITTEN);
    teanc_shuffle(deck, seed);
}
