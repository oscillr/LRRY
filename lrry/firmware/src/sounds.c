/* SPDX-License-Identifier: GPL-3.0-only */
typedef struct {
    uint8_t id;
    int8_t v;
} ds_pair_t;
typedef struct {
    const char *name;
    uint8_t cat, flags, np;
    uint8_t bamt;
    uint16_t at;
    uint16_t bseed;
} ds_sound_t;
#define DSF_MONO 1u
#define DSF_ARP 2u
#define DSF_KEYS 4u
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
    return s ? s->cat : 0u;
}
static int ds_fx(uint32_t k, uint8_t *b)
{
    if (k >= DS_N)
        return 0;
    memcpy(b, DS_FX[k], NFXP);
    return 1;
}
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
static void ds_put(const ds_sound_t *s, int16_t *p, int kind)
{
    uint32_t i;
    for (i = 0; i < s->np; i++) {
        const ds_pair_t *q = &DS_PAIR[s->at + i];
        if (q->id < P_COUNT && (ds_arp_id(q->id) ? 1 : ds_key_id(q->id) ? 2 : 0) == kind)
            p[q->id] = q->v;
        else if (q->id >= XW_BASE && q->id < XW_BASE + NX && !kind)
            p[q->id] = q->v;
    }
}
static int32_t ds_value(const ds_sound_t *s, uint32_t id, int32_t def)
{
    uint32_t i;
    for (i = 0; s && i < s->np; i++)
        if (DS_PAIR[s->at + i].id == id)
            return DS_PAIR[s->at + i].v;
    return def;
}

static uint32_t ds_list_n(void) { return DS_N; }
static uint32_t ds_list_at(uint32_t n) { return n < DS_N ? DS_LIST[n] : 0u; }
static uint32_t ds_list_rank(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < DS_N; i++)
        if (DS_LIST[i] == k)
            return i;
    return 0xFFFFFFFFu;
}

static uint32_t ds_hash(uint32_t k)
{
    uint32_t x = 0x9E3779B1u ^ (k + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return 1u + x % 65535u;
}
static uint32_t ds_seed(uint32_t k)
{
    const ds_sound_t *s = ds_get(k);
    return s && s->bseed ? s->bseed : ds_hash(k);
}
static uint32_t ds_amount(uint32_t k)
{
    const ds_sound_t *s = ds_get(k);
    return s && s->bamt ? s->bamt : 12u;
}
