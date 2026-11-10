#include <string.h>
#include "card.h"

static const CardInfo CARDS[CARD_TYPE_COUNT] = {
    [CARD_EXPLODING_KITTEN] = { "Exploding Kitten", "EXPLODING_KITTEN", 4, 0 },
    [CARD_DEFUSE]           = { "Defuse",           "DEFUSE",           6, 0 },
    [CARD_ATTACK]           = { "Attack",           "ATTACK",           4, 0 },
    [CARD_SKIP]             = { "Skip",             "SKIP",             4, 0 },
    [CARD_FAVOR]            = { "Favor",            "FAVOR",            4, 0 },
    [CARD_SHUFFLE]          = { "Shuffle",          "SHUFFLE",          4, 0 },
    [CARD_SEE_THE_FUTURE]   = { "See the Future",   "SEE_THE_FUTURE",   5, 0 },
    [CARD_NOPE]             = { "Nope",             "NOPE",             5, 0 },
    [CARD_TACOCAT]          = { "Tacocat",          "TACOCAT",          4, 1 },
    [CARD_CATTERMELON]      = { "Cattermelon",      "CATTERMELON",      4, 1 },
    [CARD_POTATO]           = { "Potato",           "POTATO",           4, 1 },
    [CARD_BEARD]            = { "Beard",            "BEARD",            4, 1 },
    [CARD_RAINBOW]          = { "Rainbow",          "RAINBOW",          4, 1 },
};

const CardInfo *card_info(CardType type)
{
    if ((int)type < 0 || type >= CARD_TYPE_COUNT)
        return NULL;
    return &CARDS[type];
}

const char *card_name(CardType type)
{
    const CardInfo *info = card_info(type);
    return info ? info->name : "???";
}

const char *card_code(CardType type)
{
    const CardInfo *info = card_info(type);
    return info ? info->code : "UNKNOWN";
}

int card_is_cat(CardType type)
{
    const CardInfo *info = card_info(type);
    return info ? info->is_cat : 0;
}

int card_from_code(const char *code)
{
    for (int i = 0; i < CARD_TYPE_COUNT; i++) {
        if (strcmp(CARDS[i].code, code) == 0)
            return i;
    }
    return -1;
}
