/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY's sounds (owner, 2026-10-11): the 128 sounds the browser lists, the content of the patch slots that hold no saved patch.
 *
 * Format (build/gen/lrry_sounds.h, written by tools/gen_lrry_sounds.py from tools/lrry_sounds_128.py): a sound is a name
 * (<= 12 characters), its category (category.c CAT_*), flags, and a SPARSE list of (P_ id, value) pairs, two bytes
 * each, on top of INIT: every sound parameter at its default (params.c TP and XTP).
 * Arp settings and the trim are pairs like any other (ui.c sound_apply: a sound sets its TRIM, its loudness
 * (0.2.19: the PATCH TRIM; the player's mixer LEVEL is not a sound's), and an arp sound lends the arp: ds_arp).
 *
 * Identity: sound k is DS_SOUNDS[k] (k = its 'idx' in lrry_sounds_128.py); t->preset holds k, favourites (favorites.c) and the
 * End B seed (ds_seed) use it. The browse order is DS_LIST (category-major: PAD FX KEYS PLUCK LEAD BASS PERC OTHER, owner 2026-11-21, then name).
 *
 * End B of a sound loaded with no End B of its own (morph.c morph_rebase_part): B rolled from seed ds_seed(k) at AMOUNT ds_amount(k),
 * SMART (never WILD), PITCH and ARP off: the same B on every load. Both are the sound's own (lrry_sounds_128.py 'bseed', 'bamt': the
 * AMOUNT by category, the seed picked by tests/sound_audit.c SOUND_BSEED=1 so B sits within a few dB of A's loudness and its
 * brightness); a sound without a 'bseed' uses a hash of k. A saved patch keeps its saved B. */
typedef struct {
    uint8_t id;                  /* P_* */
    int8_t v;
} ds_pair_t;
typedef struct {
    const char *name;
    uint8_t cat, flags, np;      /* CAT_*, DSF_*, pairs */
    uint8_t bamt;                /* End B: the AMOUNT (%) */
    uint16_t at;                 /* its first pair in DS_PAIR */
    uint16_t bseed;              /* End B: the seed (0: the hash of its number) */
} ds_sound_t;
#define DSF_MONO 1u              /* (informative: the generator wrote VOICE LEG) */
#define DSF_ARP 2u               /* sets the arp (a pair in P_AMODE .. P_AORDER) */
#define DSF_KEYS 4u              /* sets the chord keys (a pair in P_CHRD, P_VOIC; never a scale: it is the instrument's, core.h): lent like the arp (ui.c ds_keys) */
#include "lrry_sounds.h"
_Static_assert(DS_N <= 255u, "lrry_sounds.h: DS_LIST bytes");

static uint32_t ds_count(void) { return DS_N; }
static const ds_sound_t *ds_get(uint32_t k) { return k < DS_N ? &DS_SOUNDS[k] : 0; }
static const char *ds_name(uint32_t k)
{
    const ds_sound_t *s = ds_get(k);
    return s ? s->name : "INIT";
}
static uint32_t ds_cat_of(uint32_t k)
{
    const ds_sound_t *s = ds_get(k);
    return s ? s->cat : 0u;      /* (none: the caller's default) */
}
/* sound k's effect settings (core.h FXP_ID; owner 2026-11-22) into b: 1, or 0 when there is no such sound (the caller takes the power-on settings) */
static int ds_fx(uint32_t k, uint8_t *b)
{
    if (k >= DS_N)
        return 0;
    memcpy(b, DS_FX[k], NFXP);
    return 1;
}
/* sound k's End B as exact values (owner 2026-10-29, DUELL's rule, for L/RRY 2026-11-24: "a pre-loaded patch carries its End B exactly like a saved patch"): the END B
 * section the generator packed as a saved patch packs it (up_xb.h; tools/gen_lrry_sounds.py 'bend') into e: 1; 0 = the sound has none (its End B is rolled from its seed) */
static int ds_endb(uint32_t k, xb_endb_t *e)
{
    uint32_t a, n;
    if (k >= DS_N)
        return 0;
    a = DS_ENDB_AT[k];
    n = (uint32_t)DS_ENDB_AT[k + 1u] - a;
    if (!n || !xb_endb_ok(DS_ENDB + a, n))
        return 0;
    xb_endb_clear(e);
    e->amt = DS_ENDB[a];
    memcpy(e->bm, DS_ENDB + a + 1u, XB_BM);
    e->n = (uint8_t)(n - 1u - XB_BM);
    memcpy(e->v, DS_ENDB + a + 1u + XB_BM, e->n);
    return 1;
}
static int ds_arp_id(uint32_t id) { return id >= P_AMODE && id <= P_AORDER; }
static int ds_key_id(uint32_t id) { return id == P_CHRD || id == P_VOIC; }
/* sound s's pairs into p (kind: 1 the arp's pairs only, 2 the scale / chord keys' only, 0 every other one) */
static void ds_put(const ds_sound_t *s, int16_t *p, int kind)
{
    uint32_t i;
    for (i = 0; i < s->np; i++) {
        const ds_pair_t *q = &DS_PAIR[s->at + i];
        if (q->id < P_COUNT && (ds_arp_id(q->id) ? 1 : ds_key_id(q->id) ? 2 : 0) == kind)
            p[q->id] = q->v;
        else if (q->id >= XW_BASE && q->id < XW_BASE + NX && !kind)   /* an extension slot (ext.h XV): a pair of wide id 128 + k */
            p[q->id] = q->v;
    }
}
static int32_t ds_value(const ds_sound_t *s, uint32_t id, int32_t def)   /* sound s's value of id, def if it has none */
{
    uint32_t i;
    for (i = 0; s && i < s->np; i++)
        if (DS_PAIR[s->at + i].id == id)
            return DS_PAIR[s->at + i].v;
    return def;
}

/* the browse list: DS_LIST */
static uint32_t ds_list_n(void) { return DS_N; }
static uint32_t ds_list_at(uint32_t n) { return n < DS_N ? DS_LIST[n] : 0u; }   /* entry n -> its sound */
static uint32_t ds_list_rank(uint32_t k)                /* sound k's entry, 0xFFFFFFFF none */
{
    uint32_t i;
    for (i = 0; i < DS_N; i++)
        if (DS_LIST[i] == k)
            return i;
    return 0xFFFFFFFFu;
}

/* the hash seed of sound k: 1..65535 (so neighbours roll unalike; the same numbers as before, when every sound was number k of the list's one source) */
static uint32_t ds_hash(uint32_t k)
{
    uint32_t x = 0x9E3779B1u ^ (k + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return 1u + x % 65535u;
}
/* the End B seed of sound k: 1..65535, fixed: its 'bseed', else the hash */
static uint32_t ds_seed(uint32_t k)
{
    const ds_sound_t *s = ds_get(k);
    return s && s->bseed ? s->bseed : ds_hash(k);
}
/* the End B AMOUNT of sound k (%) */
static uint32_t ds_amount(uint32_t k)
{
    const ds_sound_t *s = ds_get(k);
    return s && s->bamt ? s->bamt : 12u;
}
