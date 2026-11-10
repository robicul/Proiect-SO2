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

int deck_prepare(Teanc *deck, Teanc hands[], int nplayers, unsigned int *seed)
{
    if (nplayers < MIN_PLAYERS || nplayers > MAX_PLAYERS)
        return -1;

    /* 1. pachetul complet */
    deck_fill_full(deck);

    /* 2. scoatem toate Exploding Kitten si toate Defuse */
    int kittens = 0, defuses = 0;
    while (teanc_remove_type(deck, CARD_EXPLODING_KITTEN) == 0)
        kittens++;
    while (teanc_remove_type(deck, CARD_DEFUSE) == 0)
        defuses++;

    /* 3. fiecare jucator primeste cate un Defuse */
    for (int i = 0; i < nplayers; i++) {
        teanc_init(&hands[i]);
        teanc_push(&hands[i], CARD_DEFUSE);
        defuses--;
    }

    /* 4. la 2-3 jucatori se pun inapoi doar 2 Defuse, altfel toate ramase */
    int back = (nplayers <= 3) ? 2 : defuses;
    for (int i = 0; i < back; i++)
        teanc_push(deck, CARD_DEFUSE);

    /* 5. amestecam si impartim cate 7 carti */
    teanc_shuffle(deck, seed);
    for (int k = 0; k < START_HAND; k++) {
        for (int i = 0; i < nplayers; i++) {
            CardType c;
            teanc_pop(deck, &c);
            teanc_push(&hands[i], c);
        }
    }

    /* 6. adaugam nplayers - 1 Exploding Kitten si amestecam din nou */
    for (int i = 0; i < nplayers - 1 && i < kittens; i++)
        teanc_push(deck, CARD_EXPLODING_KITTEN);
    teanc_shuffle(deck, seed);

    return 0;
}
