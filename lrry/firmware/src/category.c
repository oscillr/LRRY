/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef LRRY_CATEGORY
#define LRRY_CATEGORY 1
enum { CAT_NONE, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_PLUCK, CAT_KEYS, CAT_PERC, CAT_FX, CAT_OTHER, CAT_ARP, CAT_N };
static const char *const CAT_NAME[CAT_N] = {"-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"};
#ifndef UP_HOST
static uint32_t preset_cat(uint32_t k)
{
    uint32_t c = ds_cat_of(k);
    return c && c < CAT_N ? c : CAT_OTHER;
}
#endif
#endif
