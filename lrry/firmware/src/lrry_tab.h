/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LRRY_TAB_H
#define LRRY_TAB_H
#include "lrry_mac.h"
#include "lrry_tab_data.h"

#ifndef LRRY_BLEP_M
#define LRRY_BLEP_M 8
#endif
#if LRRY_BLEP_M == 8
#define LT_BLEP LT_BLEP8
#elif LRRY_BLEP_M == 4
#define LT_BLEP LT_BLEP4
#else
#error "LRRY_BLEP_M: 4 or 8 (the tables lrry_tab_data.h holds)"
#endif

static inline int32_t lt_clamp32(int64_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : (int32_t)v; }

static inline uint64_t lt_inv_n(uint32_t x, uint32_t n)
{
    uint32_t m, s = 0, y;
    uint64_t e;
    int i, sh;
    if (!x)
        return 0xFFFFFFFFFFFFFFFFull;
    while (!(x & 0x80000000u)) {
        x <<= 1;
        s++;
    }
    m = x;
    y = (uint32_t)(3031741621u - (uint32_t)(((uint64_t)2021161080u * m) >> 32));
    for (i = 0; i < 4; i++) {
        e = ((uint64_t)m * y) >> 32;
        y = (uint32_t)(((uint64_t)y * ((1ull << 31) - e)) >> 30);
    }
    sh = (int)s + (int)n - 62;
    return sh >= 0 ? (uint64_t)y << sh : (uint64_t)y >> -sh;
}
static inline uint64_t lt_inv56(uint32_t x) { return lt_inv_n(x, 56); }
static inline uint32_t lt_recip28(uint32_t x_q28) { return (uint32_t)lt_inv56(x_q28); }
static inline uint64_t lt_recip31(uint32_t x_q28) { return lt_inv_n(x_q28, 59); }

static inline uint32_t lt_g(int32_t pos_q8)
{
    uint32_t j, f, a, b;
    if (pos_q8 < 0)
        pos_q8 = 0;
    if (pos_q8 > (127 << 8))
        pos_q8 = 127 << 8;
    j = (uint32_t)pos_q8 >> 6;
    f = (uint32_t)pos_q8 & 63u;
    a = LT_TAN[j];
    b = LT_TAN[j + 1u];
    return a + (uint32_t)(((uint64_t)(b - a) * f) >> 6);
}
static inline void lt_lad_fix(int32_t pos_q8, int32_t res, int32_t *fg, int32_t *fk)
{
    int32_t p = pos_q8 < (32 << 8) ? 0 : pos_q8 > (127 << 8) ? 95 << 8 : pos_q8 - (32 << 8), a = p & 1023, b = res & 7, w00 = (1024 - a) * (8 - b), w01 = (1024 - a) * b, w10 = a * (8 - b), w11 = a * b;
    uint32_t i = (uint32_t)(p >> 10) * 17u + (uint32_t)(res >> 3);
    *fg = (w00 * LT_LADG[i] + w01 * LT_LADG[i + 1u] + w10 * LT_LADG[i + 17u] + w11 * LT_LADG[i + 18u]) >> 13;
    *fk = (w00 * LT_LADK[i] + w01 * LT_LADK[i + 1u] + w10 * LT_LADK[i + 17u] + w11 * LT_LADK[i + 18u]) >> 13;
}
static inline int32_t lt_k(int32_t res) { return (int32_t)LT_KRES[res < 0 ? 0 : res > 127 ? 127 : res]; }

static inline void lt_pan_lr(int32_t pan_q15, int32_t *gl, int32_t *gr)
{
    int32_t u = (pan_q15 < -32768 ? -32768 : pan_q15 > 32768 ? 32768 : pan_q15) + 32768;
    uint32_t i = (uint32_t)u >> 8, f = (uint32_t)u & 255u;
    int32_t a = LT_PANG[i], b = LT_PANG[i + (i < 256u ? 1u : 0u)], c = LT_PANG[256u - i], d = LT_PANG[256u - i - (i < 256u ? 1u : 0u)];
    *gl = a + (int32_t)(((int64_t)(b - a) * (int32_t)f) >> 8);
    *gr = c + (int32_t)(((int64_t)(d - c) * (int32_t)f) >> 8);
}

static inline int32_t lt_sin_pt(uint32_t n)
{
    uint32_t q = n >> 10, r = n & 1023u;
    int32_t v = (q & 1u) ? LT_SIN[1024u - r] : LT_SIN[r];
    return (q & 2u) ? -v : v;
}
static inline int32_t lt_sin(uint32_t p)
{
    uint32_t i = p >> 20, f = (p >> 4) & 0xFFFFu;
    int32_t a = lt_sin_pt(i), b = lt_sin_pt(i + 1u);
    return a + (((b - a) * (int32_t)f) >> 16);
}

static inline int32_t lt_softclip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, y;
    uint32_t pos = (uint32_t)a >> 14;
    if (pos >= 2048u)
        y = LT_TANH[2048];
    else
        y = LT_TANH[pos] + (((LT_TANH[pos + 1u] - LT_TANH[pos]) * (a & 16383)) >> 14);
    return x < 0 ? -y : y;
}

static inline uint32_t lt_pow2(int32_t x_q24)
{
    int32_t e = x_q24 >> 24;
    uint32_t f = (uint32_t)x_q24 & 0xFFFFFFu, j = f >> 16, r = f & 0xFFFFu, a = LT_P2[j], b = LT_P2[j + 1u], v = a + (uint32_t)(((uint64_t)(b - a) * r) >> 16);
    if (e > 3)
        e = 3;
    if (e < -4)
        e = -4;
    return e >= 0 ? v << e : v >> -e;
}
static inline uint32_t lt_scale_inc(uint32_t inc, uint32_t f_q28) { return (uint32_t)(((uint64_t)inc * f_q28) >> 28); }
#endif
