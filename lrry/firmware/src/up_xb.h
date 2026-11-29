/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The EXTENSION BLOCK of a patch record (docs/design/EXTENSION_BLOCK_PLAN.md section 3) and End B as saved. Pure data code: bytes in,
 * bytes out; no flash, no globals. Included by core.h after ext.h (NX); upreset.c and project.c use it.
 *
 * Wide id: one byte for every stored value. 0..126 the old parameter ids, 127 RESERVED (the motion escape, core.h MOTION_ESC),
 * 128..255 the extension slots (ext.h XWID(k): slot k = 128 + k; 128 + NX .. 255 are slots a newer firmware may have).
 * Values are stored as value + 64, a byte (-64 .. +127).
 *
 * The block, in a patch record when the flag PTF_XB is set (upreset.c):
 *   [L: 1 byte, the bytes after it][XV: version, 1][section]...         section: [tag][n: bytes of data][data]
 *   tag 1 (XB_T_EXT)   the extension values: n/2 pairs (wide id 128..255, value + 64), only the ones off their default. An id the
 *                      firmware has no slot for (>= 128 + NX, or below 128) is skipped. A slot the block does not name is its default.
 *   tag 3 (XB_T_DENSE) the extension values dense, n bytes (value + 64) for slots 0 .. n-1, instead of tag 1 when more than half are off
 *                      their default; tag 1 and 3 never both.
 *   tag 4 (XB_T_ENDB)  End B (2026-11-18): AMOUNT + 1 (1..101), a 24-byte bitmap of wide ids 0..191, then a byte (value + 64) for each set
 *                      bit in id order: every value where End B differs from the Original, absolute. At most XB_BV_MAX values.
 *   any other tag      skipped by its n. A tag twice, an odd n in tag 1, a section past the block's end, a value byte over 191, an END B
 *                      section whose bits and values do not agree (or with bit 127), a version other than XB_VER: the block is damaged and
 *                      the record is refused.
 * The project (autosave) holds the same two things densely (project.c). */
#ifndef LRRY_UP_XB_H
#define LRRY_UP_XB_H

/* END B (owner 2026-11-18: A and B are two patches; End B comes back exactly after a save, for any roll and any number of values set at the B end):
 * every value where End B differs from the Original, as an absolute value, and the part's AMOUNT knob. No list limit: the most values End B can
 * differ in is XB_BV_MAX, the wide ids the morph can move at all (morph.c morph_b_can: not the ids it never moves, as the mixer level, the
 * sequencer's and the retired ones). Values are stored as value + 64 (-64 .. +127), in wide id order. */
#define XB_BM 24u                                           /* a bit per wide id 0..191 (bit 127, the reserved id, is never set) */
#define XB_BV_MAX 156u                                      /* the wide ids End B can differ in (morph.c morph_b_can; tests/xb_test.c counts them) */
typedef struct {
    uint8_t amt;                                            /* the part's AMOUNT knob + 1; 0 = no End B stored (a load rolls one, as for a sound saved without it) */
    uint8_t n;                                              /* the values that follow */
    uint8_t bm[XB_BM];                                      /* which wide ids (n bits) */
    uint8_t v[XB_BV_MAX];                                   /* their values + 64, in wide id order */
} xb_endb_t;
#define XB_VER 1u                                           /* the block's version byte */
#define XB_T_EXT 1u
#define XB_T_DENSE 3u                                       /* L/RRY 4.3a: the extension values dense, one byte (value + 64) for each of the NX slots in order, written instead of tag 1 when more than half are off their default (a pair list then costs more): keeps the worst record at the size the patch store was made for (upreset.c PT_K) */
#define XB_T_ENDB 4u                                        /* End B: AMOUNT + 1, the 24-byte bitmap, a byte a value */
#define XB_BLOCK_MAX (1u + 1u + (2u + NX) + (2u + 1u + XB_BM + XB_BV_MAX))   /* the biggest block: L, XV, tag 1 with up to half the slots or tag 3 with all of them (NX bytes either way), tag 4 with every value End B can hold (251 with NX 64) */
_Static_assert(XB_BLOCK_MAX - 1u <= 255u && 1u + XB_BM + XB_BV_MAX <= 255u, "up_xb.h: the block's length and the END B section's fit their length bytes");

static void xb_endb_clear(xb_endb_t *e) { memset(e, 0, sizeof *e); }
static uint32_t xb_endb_has(const xb_endb_t *e, uint32_t wid) { return wid < 8u * XB_BM && (e->bm[wid >> 3] >> (wid & 7u) & 1u); }
/* wide id wid's End B value into *val: 1, or 0 when End B equals the Original there */
static uint32_t xb_endb_get(const xb_endb_t *e, uint32_t wid, int16_t *val)
{
    uint32_t w, i = 0;
    if (!xb_endb_has(e, wid))
        return 0;
    for (w = 0; w < wid; w++)
        i += xb_endb_has(e, w);
    if (i >= e->n || i >= XB_BV_MAX)
        return 0;
    *val = (int16_t)((int32_t)e->v[i] - 64);
    return 1;
}
/* append wid's value (the caller goes up by wide id); 0 = no room (more than XB_BV_MAX values: cannot happen with the morph's ids) */
static uint32_t xb_endb_add(xb_endb_t *e, uint32_t wid, int32_t val)
{
    if (e->n >= XB_BV_MAX || wid >= 8u * XB_BM || wid == 127u)
        return 0;
    val = val < -64 ? -64 : val > 127 ? 127 : val;
    e->bm[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    e->v[e->n++] = (uint8_t)(val + 64);
    return 1;
}
/* the END B section's data (n bytes at d) well formed: AMOUNT + 1 at most 101 and not 0, as many values as bits, at most XB_BV_MAX, no bit 127, values at most 191 */
static int xb_endb_ok(const uint8_t *d, uint32_t n)
{
    uint32_t i, c = 0;
    if (n < 1u + XB_BM || !d[0] || d[0] > 101u || (d[1u + 127u / 8u] >> (127u & 7u) & 1u))
        return 0;
    for (i = 0; i < XB_BM; i++)
        c += (uint32_t)__builtin_popcount(d[1u + i]);
    if (c != n - 1u - XB_BM || c > XB_BV_MAX)
        return 0;
    for (i = 1u + XB_BM; i < n; i++)
        if (d[i] > 191u)
            return 0;
    return 1;
}

/*Job B: keep this equal to the
 * descriptors' defaults of the slots (TWIN LINK is ON and SUB OCTAVE is -1 = stored 1 by EXTENSION_BLOCK_PLAN 2A; CYCLE RISE / FALL are
 * "open" there; job B picked ENV 2's: RISE 10, FALL 70, stored 74 and 134; the store only needs the table to be the same on the way in and out) */
#define XB_DEFS {64u, 65u, 64u, 64u, 64u, 64u, 64u, 65u, 64u, 64u, 64u, 74u, 134u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 191u, 191u, 64u, 64u, 64u, 64u, 128u, 64u, 64u, 128u, 128u, 128u, 64u, 64u, 64u, 64u, 64u, 64u, 128u, 128u, 128u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 191u, 64u, 64u, 64u, 191u, 64u, 128u, 128u}   /* (L/RRY 1.1: X15..X24 depths 0, X25 / X26 the LFO LEVELs 127 = stored 191, X27 STRUM 0 (OFF) = stored 64, item 144; L/RRY X28..X63 (ext.h): O1 MODEL COARSE FINE LVL(64) PAN BAL P1 P2 P3 (64 each), O2 the same with LVL 0, NOISE and RING LVL 0 PAN BAL, FA PAN, FB PAN, DA TYPE PAN LVL(127), DB TYPE DRV PAN LVL(127), DSER, MID SIDE (64 = unity)) */
_Static_assert(NX == 64, "up_xb.h: XB_DEFS lists the 64 slots");
static uint8_t xb_def(uint32_t k) { static const uint8_t D[NX] = XB_DEFS; return D[k]; }   /* slot k's default, value + 64 */
static void xb_defaults(uint8_t *xv)                        /* xv: NX bytes, value + 64 */
{
    uint32_t k;
    for (k = 0; k < NX; k++)
        xv[k] = xb_def(k);
}

/* the extension values xv (NX bytes, value + 64) and End B eb (0 or amt 0: none) -> out (XB_BLOCK_MAX bytes) as a block; its length (0: nothing to
 * store, no block: every slot at its default and no End B) */
static uint32_t xb_block_build(const uint8_t *xv, const xb_endb_t *eb, uint8_t *out)
{
    uint32_t k, at = 2u, n1 = 0;
    out[1] = (uint8_t)XB_VER;
    for (k = 0; k < NX; k++)
        n1 += xv[k] != xb_def(k);
    if (n1 && 2u * n1 > NX) {                           /* more than half off their default: the dense tag (NX bytes) is smaller than the pairs */
        out[at++] = (uint8_t)XB_T_DENSE;
        out[at++] = (uint8_t)NX;
        for (k = 0; k < NX; k++)
            out[at++] = xv[k];
    } else if (n1) {
        out[at++] = (uint8_t)XB_T_EXT;
        out[at++] = (uint8_t)(2u * n1);
        for (k = 0; k < NX; k++)
            if (xv[k] != xb_def(k)) {
                out[at++] = (uint8_t)XWID(k);
                out[at++] = xv[k];
            }
    }
    if (eb && eb->amt) {
        uint32_t nv = eb->n < XB_BV_MAX ? eb->n : XB_BV_MAX;
        out[at++] = (uint8_t)XB_T_ENDB;
        out[at++] = (uint8_t)(1u + XB_BM + nv);
        out[at++] = eb->amt;
        for (k = 0; k < XB_BM; k++)
            out[at++] = eb->bm[k];
        for (k = 0; k < nv; k++)
            out[at++] = eb->v[k];
    }
    if (at == 2u)
        return 0;
    out[0] = (uint8_t)(at - 1u);
    return at;
}
/* a block at b (avail bytes there): its length (1 + L), or 0 if it is damaged (see the top) */
static uint32_t xb_block_ok(const uint8_t *b, uint32_t avail)
{
    uint32_t end, at = 2u, seen = 0;
    if (avail < 2u || b[0] < 1u || 1u + (uint32_t)b[0] > avail || b[1] != XB_VER)
        return 0;
    end = 1u + b[0];
    while (at < end) {
        uint32_t tag, n;
        if (at + 2u > end)
            return 0;
        tag = b[at];
        n = b[at + 1u];
        at += 2u;
        if (at + n > end)
            return 0;
        if (tag == XB_T_EXT || tag == XB_T_ENDB || tag == XB_T_DENSE) {
            uint32_t i;
            if ((seen >> tag & 1u) || (tag == XB_T_EXT && (n & 1u)) || (tag == XB_T_DENSE && (seen >> XB_T_EXT & 1u)) || (tag == XB_T_EXT && (seen >> XB_T_DENSE & 1u)))
                return 0;
            seen |= 1u << tag;
            if (tag == XB_T_ENDB) {
                if (!xb_endb_ok(b + at, n))
                    return 0;
            } else if (tag == XB_T_DENSE) {
                for (i = 0; i < n; i++)
                    if (b[at + i] > 191u)
                        return 0;
            } else {
                for (i = 0; i < n / 2u; i++)
                    if (b[at + 2u * i + 1u] > 191u)
                        return 0;
            }
        }
        at += n;
    }
    return end;
}
/* a block that xb_block_ok took -> xv (NX bytes, set to the defaults first by the caller, then the slots the block names) and End B eb
 * (cleared here: amt 0 when the block has none) */
static void xb_block_read(const uint8_t *b, uint8_t *xv, xb_endb_t *eb)
{
    uint32_t end = 1u + b[0], at = 2u;
    xb_endb_clear(eb);
    while (at + 2u <= end) {
        uint32_t tag = b[at], n = b[at + 1u], i;
        at += 2u;
        if (tag == XB_T_EXT)
            for (i = 0; i < n / 2u; i++) {
                uint32_t w = b[at + 2u * i];
                if (w >= XW_BASE && w < XW_BASE + NX)
                    xv[w - XW_BASE] = b[at + 2u * i + 1u];
            }
        else if (tag == XB_T_DENSE)
            for (i = 0; i < n && i < NX; i++)           /* (a longer list's extra bytes are slots a newer firmware has) */
                xv[i] = b[at + i];
        else if (tag == XB_T_ENDB) {
            eb->amt = b[at];
            memcpy(eb->bm, b + at + 1u, XB_BM);
            eb->n = (uint8_t)(n - 1u - XB_BM);
            memcpy(eb->v, b + at + 1u + XB_BM, eb->n);
        }
        at += n;
    }
}
#endif /* LRRY_UP_XB_H */
