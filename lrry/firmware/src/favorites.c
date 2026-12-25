/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define LRRY_FAVORITES 1
typedef struct {
    uint8_t snd[16][32];
    uint32_t user, filter;
    uint32_t user_hi[3];
} favorites_t;
#define FAV_USER_WORD(k) ((k) < 32u ? &favorites.user : &favorites.user_hi[(k) / 32u - 1u])
static favorites_t favorites __attribute__((section(".pool")));
static int favorite_has(uint32_t k)
{
    return k < UP_SLOTS && ((*FAV_USER_WORD(k) >> (k % 32u)) & 1u);
}
static int favorite_set(uint32_t k, int on)
{
    uint32_t *w;
    if (k >= UP_SLOTS || favorite_has(k) == !!on)
        return 0;
    w = FAV_USER_WORD(k);
    if (on) *w |= 1u << (k % 32u);
    else *w &= ~(1u << (k % 32u));
    return 1;
}
