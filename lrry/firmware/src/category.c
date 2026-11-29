/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Sound categories (1.2, Discussion #90): every sound in the PATCHES list belongs to one, so KNOB 2 (TYPE) can show
 * only the basses, the pads, .. (ui.c list_mode). L/RRY's sounds: their own (sounds.c); a saved patch: a byte of its record (upreset.c up_cat,
 * set on the NAME screen when saving or renaming, ui_name.c). Included by ui.c and upreset.c (the host build of the patch store needs the numbers only).
 * The numbers are stored (a patch record, the editor's UP_LIST / UP_GET / UP_PUT): append-only. CAT_NONE: a record without one, listed as OTHER */
#ifndef LRRY_CATEGORY
#define LRRY_CATEGORY 1
enum { CAT_NONE, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_PLUCK, CAT_KEYS, CAT_PERC, CAT_FX, CAT_OTHER, CAT_ARP, CAT_N };   /* (ARP: owner 2026-11-24, appended: the numbers are stored) */
static const char *const CAT_NAME[CAT_N] = {"-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"};
/* the category of sound k (sounds.c); one without: OTHER. A hint for browsing: nothing else reads it */
#ifndef UP_HOST
static uint32_t preset_cat(uint32_t k)
{
    uint32_t c = ds_cat_of(k);
    return c && c < CAT_N ? c : CAT_OTHER;
}
#endif
#endif
