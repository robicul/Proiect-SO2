#include <stdio.h>
#include <stdlib.h>
#include "teanc.h"

void teanc_init(Teanc *p)
{
    p->size = 0;
}

int teanc_push(Teanc *p, CardType c)
{
    if (p->size >= TEANC_MAX)
        return -1;
    p->cards[p->size] = c;
    p->size++;
    return 0;
}

int teanc_pop(Teanc *p, CardType *out)
{
    if (p->size == 0)
        return -1;
    p->size--;
    *out = p->cards[p->size];
    return 0;
}

int teanc_peek(const Teanc *p, int pos_from_top, CardType *out)
{
    if (pos_from_top < 0 || pos_from_top >= p->size)
        return -1;
    *out = p->cards[p->size - 1 - pos_from_top];
    return 0;
}

int teanc_insert_at(Teanc *p, int pos_from_top, CardType c)
{
    if (p->size >= TEANC_MAX || pos_from_top < 0 || pos_from_top > p->size)
        return -1;

    int index = p->size - pos_from_top;

    for (int i = p->size; i > index; i--)
        p->cards[i] = p->cards[i - 1];

    p->cards[index] = c;
    p->size++;
    return 0;
}

int teanc_remove_at(Teanc *p, int index, CardType *out)
{
    if (index < 0 || index >= p->size)
        return -1;

    *out = p->cards[index];

    for (int i = index; i < p->size - 1; i++)
        p->cards[i] = p->cards[i + 1];

    p->size--;
    return 0;
}

int teanc_remove_type(Teanc *p, CardType c)
{
    int index = teanc_find(p, c);
    if (index < 0)
        return -1;
    CardType removed;
    return teanc_remove_at(p, index, &removed);
}

int teanc_find(const Teanc *p, CardType c)
{
    for (int i = 0; i < p->size; i++)
        if (p->cards[i] == c)
            return i;
    return -1;
}

int teanc_count(const Teanc *p, CardType c)
{
    int n = 0;
    for (int i = 0; i < p->size; i++)
        if (p->cards[i] == c)
            n++;
    return n;
}

void teanc_shuffle(Teanc *p, unsigned int *seed)
{
    for (int i = p->size - 1; i > 0; i--) {
        int j = rand_r(seed) % (i + 1);
        CardType tmp = p->cards[i];
        p->cards[i] = p->cards[j];
        p->cards[j] = tmp;
    }
}

void teanc_print(const Teanc *p, const char *label)
{
    printf("%s (%d carti), de sus in jos:\n", label, p->size);
    for (int i = p->size - 1; i >= 0; i--)
        printf("  %2d. %s\n", p->size - i, card_name(p->cards[i]));
}
