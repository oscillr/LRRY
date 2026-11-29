/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define LRRY_FAVORITES 1
/* FAV: a flag per patch slot (the PATCHES list). The record is part of the settings record (settings_persist.c) and keeps its shape: rows 14 and 15 of
 * snd[][] hold the MIDI map (midi_learn.c) and the settings bytes; rows 0..13 are unused (written 0) */
typedef struct {
    uint8_t snd[16][32]; /* rows 14, 15: the MIDI map, the settings bytes; 0..13 unused */
    uint32_t user, filter;   /* user: the slots 0..31 (bits); filter: the FAV list */
    uint32_t user_hi[3];     /* L/RRY: the slots 32..127 (the store has 128 slots); appended, so settings of before still read */
} favorites_t;
/* the word and bit of slot k */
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
