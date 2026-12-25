/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef LRRY_UP_XB_H
#define LRRY_UP_XB_H

#define XB_BM 24u
#define XB_BV_MAX 156u
typedef struct {
    uint8_t amt;
    uint8_t n;
    uint8_t bm[XB_BM];
    uint8_t v[XB_BV_MAX];
} xb_endb_t;
#define XB_VER 1u
#define XB_T_EXT 1u
#define XB_T_DENSE 3u
#define XB_T_ENDB 4u
#define XB_BLOCK_MAX (1u + 1u + (2u + NX) + (2u + 1u + XB_BM + XB_BV_MAX))
_Static_assert(XB_BLOCK_MAX - 1u <= 255u && 1u + XB_BM + XB_BV_MAX <= 255u, "up_xb.h: the block's length and the END B section's fit their length bytes");

static void xb_endb_clear(xb_endb_t *e) { memset(e, 0, sizeof *e); }
static uint32_t xb_endb_has(const xb_endb_t *e, uint32_t wid) { return wid < 8u * XB_BM && (e->bm[wid >> 3] >> (wid & 7u) & 1u); }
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
static uint32_t xb_endb_add(xb_endb_t *e, uint32_t wid, int32_t val)
{
    if (e->n >= XB_BV_MAX || wid >= 8u * XB_BM || wid == 127u)
        return 0;
    val = val < -64 ? -64 : val > 127 ? 127 : val;
    e->bm[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    e->v[e->n++] = (uint8_t)(val + 64);
    return 1;
}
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

#define XB_DEFS {64u, 65u, 64u, 64u, 64u, 64u, 64u, 65u, 64u, 64u, 64u, 74u, 134u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 191u, 191u, 64u, 64u, 64u, 64u, 128u, 64u, 64u, 128u, 128u, 128u, 64u, 64u, 64u, 64u, 64u, 64u, 128u, 128u, 128u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 191u, 64u, 64u, 64u, 191u, 64u, 128u, 128u}
_Static_assert(NX == 64, "up_xb.h: XB_DEFS lists the 64 slots");
static uint8_t xb_def(uint32_t k) { static const uint8_t D[NX] = XB_DEFS; return D[k]; }
static void xb_defaults(uint8_t *xv)
{
    uint32_t k;
    for (k = 0; k < NX; k++)
        xv[k] = xb_def(k);
}

static uint32_t xb_block_build(const uint8_t *xv, const xb_endb_t *eb, uint8_t *out)
{
    uint32_t k, at = 2u, n1 = 0;
    out[1] = (uint8_t)XB_VER;
    for (k = 0; k < NX; k++)
        n1 += xv[k] != xb_def(k);
    if (n1 && 2u * n1 > NX) {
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
            for (i = 0; i < n && i < NX; i++)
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
#endif
