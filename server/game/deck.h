#ifndef DECK_H
#define DECK_H

#include "teanc.h"

#define NUM_PLAYERS  2
#define START_HAND   7
#define DEFUSE_BACK  2

void deck_fill_full(Teanc *deck);
void deck_prepare(Teanc *deck, Teanc hands[NUM_PLAYERS], unsigned int *seed);

#endif
