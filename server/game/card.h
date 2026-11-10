#ifndef CARD_H
#define CARD_H

typedef enum {
    CARD_EXPLODING_KITTEN = 0,
    CARD_DEFUSE,
    CARD_ATTACK,
    CARD_SKIP,
    CARD_FAVOR,
    CARD_SHUFFLE,
    CARD_SEE_THE_FUTURE,
    CARD_NOPE,
    CARD_TACOCAT,
    CARD_CATTERMELON,
    CARD_POTATO,
    CARD_BEARD,
    CARD_RAINBOW,
    CARD_TYPE_COUNT
} CardType;

typedef struct {
    const char *name;
    const char *code;
    int count;
    int is_cat;
} CardInfo;

const CardInfo *card_info(CardType type);
const char *card_name(CardType type);
const char *card_code(CardType type);
int card_is_cat(CardType type);
int card_from_code(const char *code);

#endif
