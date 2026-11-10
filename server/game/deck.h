#ifndef DECK_H
#define DECK_H

#include "teanc.h"

#define MIN_PLAYERS 2
#define MAX_PLAYERS 5
#define START_HAND  7

void deck_fill_full(Teanc *deck);
int  deck_prepare(Teanc *deck, Teanc hands[], int nplayers, unsigned int *seed);

#endif
