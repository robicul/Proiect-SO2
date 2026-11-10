#ifndef TEANC_H
#define TEANC_H

#include "card.h"

#define TEANC_MAX 56

typedef struct {
    CardType cards[TEANC_MAX];
    int size;
} Teanc;

void teanc_init(Teanc *p);
int  teanc_push(Teanc *p, CardType c);
int  teanc_pop(Teanc *p, CardType *out);
int  teanc_peek(const Teanc *p, int pos_from_top, CardType *out);
int  teanc_insert_at(Teanc *p, int pos_from_top, CardType c);
int  teanc_remove_at(Teanc *p, int index, CardType *out);
int  teanc_remove_type(Teanc *p, CardType c);
int  teanc_find(const Teanc *p, CardType c);
int  teanc_count(const Teanc *p, CardType c);
void teanc_shuffle(Teanc *p, unsigned int *seed);
void teanc_print(const Teanc *p, const char *label);

#endif
