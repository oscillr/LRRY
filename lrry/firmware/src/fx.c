/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define DLY_LEN 65536u
#define DLY_HALF (DLY_LEN / 2u)
#define CHO_LEN 2048u
#define CHO_HALF (CHO_LEN / 2u)
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
#define REV_COMB_N (1116 + 1188 + 1277 + 1356)
static int16_t rev_comb[REV_COMB_N] __attribute__((section(".pool")));
typedef union {
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} revu_t;
static revu_t rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
#define REV_X_N 448u
static int16_t rev_x[REV_X_N] __attribute__((section(".pool")));
typedef struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp, dly_lpr;
    uint32_t dm_pl, dm_pr;
    int32_t dm_xl, dm_xr, dm_dev;
    int32_t cho_dq;
    uint8_t cho_on;
    int32_t cho_bl, cho_br, cho_lpl, cho_lpr;
    uint32_t cho_n;
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    int32_t lo_lp, lo_lpr, lo_k, lo_g;
    uint8_t rtype;
    uint16_t pl_w[10];
    int32_t pl_lp[2], pl_le[2];
    uint32_t pl_ph1, pl_ph2;
    uint16_t cho_z;
    uint8_t byp;
    uint8_t cho_zs;
} fxs_t;
static fxs_t fx;
static int32_t lo_buf[CTL], lo_bufr[CTL];
static uint8_t byp_blk;
static int32_t byp_cg = 32768;
static int32_t byp_dg = 32768;
#define SV_DFB (clamp(song.g[G_DFDBK] + mod_dfb, 0, 120) * 230)
static int32_t dfb_x;
static __attribute__((noinline)) int32_t dfb_glide(int32_t *st)
{
    int32_t tg = mulq15(SV_DFB, byp_dg), x = dfb_x, d = tg - x, s;
    if (d >= -(int32_t)CTL && d <= (int32_t)CTL) {
        *st = 0;
        return dfb_x = tg;
    }
    s = d >> (3 + CTL_LOG2);
    if (d < 0 ? s > -1 : s < 1)
        s = d < 0 ? -1 : 1;
    *st = s;
    dfb_x = x + s * (int32_t)CTL;
    return x;
}
#define SV_CDEP (clamp(song.g[G_CDEPTH], 0, 127) * 6)

#define HL_NL 8u
#define HL_NAP 2u
#define HL_NC (CTL / 2u)
#define HL_MOD 8
#define HL_LPM 0x69u
#define HL_KD(d) (32767 - (d) * 180)
#define HL_OUT 4
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / 2u &&
               131 + 307 <= sizeof rev_u.ap / 2u && 131 + 307 <= REV_X_N, "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
typedef struct {
    uint16_t i[HL_NL], d[HL_NAP], ds[HL_NAP];
    int32_t lp[HL_NL], le[HL_NL];
    int32_t x, m, s, hp, he;
    int32_t xs, hps, hes;
    int16_t g[HL_NL], sz;
    uint32_t ph;
    int32_t bx[HL_NC], bs[HL_NC], l[HL_NC], r[HL_NC];
    int16_t y[HL_NL][HL_NC];
} hall_t;
static hall_t hl __attribute__((section(".pool")));

#include "master_stage.c"

static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};
static const uint8_t DIV48[7] = {32, 64, 4, 144, 72, 36, 18};
static uint32_t midi_beat_samples;
static uint32_t beat_samples(void)
{
    return clock_src() && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter * DIV48[(div - 10u) % 7u] / 48u;
}

#include "click.c"

static uint32_t delay_samples(void)
{
    uint32_t s = div_samples((uint32_t)song.g[G_DTIME]);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}

static inline void hall_ap(int16_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + sh_tz(y * g, 14);
        q[i] = (int16_t)clamp(v, -32768, 32767);
        x[i] = y - ((v * g + 8192) >> 14);
    }
}
static inline void hall_end(const int16_t *b, int32_t f, int16_t *y, uint32_t n, int32_t g)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        y[i] = (int16_t)(((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g + 8192) >> 14);
}
static inline void hall_end_lp(const int16_t *b, int16_t *y, uint32_t n, int32_t g, int32_t *lp, int32_t *le, int32_t kd)
{
    uint32_t i;
    int32_t l = *lp, r = *le, e;
    for (i = 0; i < n; i++) {
        e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
        y[i] = (int16_t)((l * g + 8192) >> 14);
    }
    *lp = l;
    *le = r;
}
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))

/* * <https://github.com/CHOMPI-Club/CHOMPI>, firmware/chompi-tape/code/src/reverb.h and fx_engine.h), which is Emilie Gillet's plate reverb of
 * Mutable Instruments Rings / Clouds (MIT, Copyright 2014 Emilie Gillet; the Griesinger plate of Dattorro's paper): see LICENSING.md,
 * LICENSES/MIT-CHOMPI.txt and NOTICE.md. Rewritten here as integer code for L/RRY (Q15 coefficients, 16-bit lines, no float). */
#define PL_N 10u
#define PL_LEN_SUM (42 + 59 + 88 + 145 + 597 + 735 + 1230 + 690 + 601 + 1724)
static const uint16_t PL_LEN[PL_N] = {41, 58, 87, 144, 596, 734, 1229, 689, 600, 1723};
static const uint16_t PL_OFF[PL_N] = {0, 0, 59, 147, 42, 639, 1374, 292, 2604, 3205};
#define PL_ONB 0x8Eu
#define PL_KAP 13562
#define PL_IN 1548
#define PL_INC1 97397u
#define PL_INC2 58438u
#define PL_DEP1 2795
#define PL_DEP2 3494
#define PL_BASE1 ((1229 * 256) - PL_DEP1 - 256)
#define PL_BASE2 ((1723 * 256) - PL_DEP2 - 256)
_Static_assert(PL_LEN_SUM == 5911 && 42 + 597 + 735 + 1230 + 601 + 1724 <= sizeof rev_comb / 2u && 59 + 88 + 145 + 690 <= sizeof rev_u.ap / 2u,
               "PLATE in ROOM's buffers");
_Static_assert(CTL % 2u == 0u, "PLATE: half the rate");
#define PL_XOFF0 0u
#define PL_XOFF1 42u
#define PL_XOFF2 (42u + 59u)
#define PL_XOFF3 (42u + 59u + 88u)
_Static_assert(42 + 59 + 88 + 145 <= REV_X_N, "PLATE's right diffusers in rev_x");
#define PL_MQ(a, k) ((((a) * (k)) + 16384) >> 15)
static inline __attribute__((always_inline)) int32_t pl_c16(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static inline __attribute__((always_inline)) int32_t pl_rd(const int16_t *b, uint32_t w, uint32_t d, uint32_t len)
{
    return b[w >= d ? w - d : w + len + 1u - d];
}
static inline __attribute__((always_inline)) int32_t pl_ap(int16_t *b, uint32_t w, uint32_t len, int32_t acc, int32_t kr, int32_t kw)
{
    int32_t t = pl_rd(b, w, len - 1u, len);
    acc = pl_c16(acc + PL_MQ(t, kr));
    b[w] = (int16_t)acc;
    return PL_MQ(acc, kw) + t;
}
static inline __attribute__((always_inline)) int32_t pl_tap(const int16_t *b, uint32_t w, uint32_t q8, uint32_t len)
{
    uint32_t d = q8 >> 8;
    int32_t a = pl_rd(b, w, d, len), c = pl_rd(b, w, d + 1u, len);
    return a + sh_tz((c - a) * (int32_t)(q8 & 255u), 8);
}
static __attribute__((noinline)) int32_t plate_gain(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)clamp(s, 0, 160) * 1743u), g = exp2_neg((q * 8519u) >> 11);
    return (int32_t)(g > 29491u ? 29491u : g);
}
static int32_t plate_damp(int32_t d)
{
    d = clamp(d, 0, 127);
    return d <= 60 ? 32767 - d * 6099 / 60 : 26668 - (d - 60) * 16838 / 67;
}

static inline int32_t dly_tap(const int16_t *b, uint32_t m, uint32_t p)
{
    uint32_t i = p >> 16;
    int32_t c0 = b[i & m], c1 = b[(i + 1u) & m];
    return c0 + (((c1 - c0) * (int32_t)((p >> 8) & 255u)) >> 8);
}
static uint8_t ovl_lite;
static uint16_t ovl_calm;
static uint32_t ovl_count;
#define OVL_CALM_Q8 179u
#define OVL_CALM_HALVES ((3u * FS + HALF_FRAMES / 2u) / HALF_FRAMES)
static __attribute__((noinline)) void ovl_step(uint32_t over, uint32_t q8)
{
    if (over) {
        ovl_count += !ovl_lite;
        ovl_lite = 1;
        ovl_calm = 0;
        return;
    }
    if (!ovl_lite)
        return;
    ovl_calm = q8 < OVL_CALM_Q8 ? (uint16_t)(ovl_calm + 1u) : 0u;
    if (ovl_calm >= OVL_CALM_HALVES)
        ovl_lite = 0, ovl_calm = 0;
}
static struct { int32_t r[CTL], l[CTL]; } mixlr HOTG_BSS;
#define mix_r (mixlr.r)
#define mix_l (mixlr.l)

static int32_t ch_dd = 32768, ch_wd;
static int32_t ch_ddl = 32768, ch_mx;
static int32_t ch_dm;
#define CH_G(a, g) ((int32_t)(((int64_t)(a) * (g)) >> 15))
static inline int32_t ch_w(int32_t v) { v = clamp(v, 0, 127) * 516; return v > 32768 ? 32768 : v; }
static inline int32_t ch_d(int32_t v) { v = (127 - clamp(v, 0, 127)) * 516; return v > 32768 ? 32768 : v; }

#define BUS_FX fx
#define BUS_HL hl
#define BUS_COMB rev_comb
#define BUS_U rev_u
#define BUS_X rev_x
#define BUS_CHO cho_buf
#define BUS_DLY dly_buf
#define BUS_FN(f) f
#include "fx_bus.c"
#undef BUS_FX
#undef BUS_HL
#undef BUS_X
#undef BUS_COMB
#undef BUS_U
#undef BUS_CHO
#undef BUS_DLY
#undef BUS_FN

static uint32_t delay_split(void);
static uint32_t dly_mode_run(void)
{
    return song.g[G_DMODE] >= DMD_PING ? (uint32_t)DMD_PING : (uint32_t)DMD_DIGITAL;
}
#define DLY_CLR 4096u
#define DLY_QUIET 4
static uint8_t dly_idle;
static uint32_t dly_clr;
static uint32_t dly_qn;
static void fx_chain(const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr, uint32_t n)
{
    uint32_t pp = dly_mode_run() == DMD_PING;
    uint32_t off = !ch_dm && !mulq15(ch_wd, byp_dg), w0 = fx.dly_w, i;
    cho_zrun(chl, chr, n);
    if (off && dly_idle) {
        if (dly_clr < DLY_LEN) {
            uint32_t k = DLY_LEN - dly_clr < DLY_CLR ? DLY_LEN - dly_clr : DLY_CLR;
            memset(dly_buf + dly_clr, 0, k * sizeof dly_buf[0]);
            dly_clr += k;
        }
        cho_only(chl, chr, n);
        if (song.g[G_DMDEP] > 0 || fx.dm_dev)
            dly_mod_skip(delay_split(), n);
        fx.dly_w += n;
        fx.dly_lp = fx.dly_lpr = 0;
        return;
    }
    if (!off) {
        if (dly_idle && dly_clr < DLY_LEN)
            memset(dly_buf + dly_clr, 0, (DLY_LEN - dly_clr) * sizeof dly_buf[0]);
        dly_idle = 0;
        dly_qn = 0;
    }
    if (song.g[G_DMDEP] > 0 || fx.dm_dev)
        fx_buses_mod(delay_split(), chl, chr, dyl, dyr, n, pp);
    else
        fx_buses_m(delay_split(), chl, chr, dyl, dyr, n, pp);
    fx.cho_zs = 0;
    if (off) {
        int32_t pk = 0;
        for (i = 0; i < n; i++) {
            int32_t a = dly_buf[(w0 + i) & (DLY_HALF - 1u)], b = dly_buf[DLY_HALF + ((w0 + i) & (DLY_HALF - 1u))];
            a = a < 0 ? -a : a, b = b < 0 ? -b : b;
            pk = a > pk ? a : pk;
            pk = b > pk ? b : pk;
        }
        dly_qn = pk <= DLY_QUIET ? dly_qn + n : 0u;
        if (dly_qn >= DLY_HALF)
            dly_idle = 1, dly_clr = 0;
    }
}

static int32_t rev_side[CTL];
static uint8_t hl_side_t;
static __attribute__((unused)) void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet_out, uint32_t n)
{
    static const int32_t zero[CTL];
    uint32_t i;
    memset(mix_l, 0, n * sizeof mix_l[0]);
    memset(mix_r, 0, n * sizeof mix_r[0]);
    fx_chain(cho_in, cho_in, dly_in ? dly_in : zero, dly_in ? dly_in : zero, n);
    if (rev_in)
        rev_stage(rev_in, rev_in, mix_l, mix_r, n);
    for (i = 0; i < n; i++) {
        wet_out[i] = (mix_l[i] + mix_r[i]) >> 1;
        rev_side[i] = (mix_l[i] - mix_r[i]) >> 1;
    }
    hl_side_t = 1;
}

typedef struct {
    uint8_t snd_st, mods_off;
} blockstate_t;

enum { SND_ON, SND_FADE, SND_OFF };
static uint8_t snd_st;
static uint8_t snd_clr;
static int32_t snd_x;
static int32_t snd_dl[CTL], snd_dr[CTL];
static uint8_t snd_panic;
static uint32_t snd_off(void) { return ((mods_off & MODS_SENDS) != 0u) || snd_panic; }

static __attribute__((noinline)) void events_block(uint32_t n);
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL];
static int32_t send_cr[CTL], send_dr[CTL], send_rr[CTL];
typedef struct {
    int32_t l[CTL], r[CTL];
    int32_t sc[CTL], sd[CTL], sr[CTL];
} part_acc_t;
_Static_assert(sizeof(part_acc_t) == 5u * CTL * sizeof(int32_t), "part_acc_t is five arrays of CTL");
static part_acc_t pacc;
static uint8_t pacc_on;

static uint32_t sw_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}

#define BM_SH 10
#define BM_XMAX (1 << 18)
#define BM_K 1518500250
#define BM_FADE 32
static const int32_t BM_C[BM_N][3] = {
    {1069423538, 3047349, 8683},      {1068346683, 3805356, 13554},     {1066948392, 4788485, 21491},
    {1065122619, 6070236, 34595},     {1062978650, 7572568, 53946},     {1060304755, 9441989, 84081},
    {1056572595, 12043408, 137278},   {1052323346, 14994082, 213644},   {1047035795, 18649137, 332167},
    {1040201639, 23345989, 523971},   {1031331827, 29395934, 837869},
};
static volatile uint8_t bm_sel;
static struct { int32_t c[3], z0, z1, a; } bm;
#define BM_STEP v3 = x - z1;                                                                    \
                v1 = (int32_t)(((int64_t)a1 * z0 + (int64_t)a2 * v3 + (1 << 29)) >> 30);        \
                v2 = z1 + (int32_t)(((int64_t)a2 * z0 + (int64_t)a3 * v3 + (1 << 29)) >> 30);   \
                z0 = 2 * v1 - z0;                                                               \
                z1 = 2 * v2 - z1;                                                               \
                low = (int32_t)(((int64_t)BM_K * v1) >> 30) + v2;                               \
                low = (low + (1 << (BM_SH - 1))) >> BM_SH
static __attribute__((noinline)) void bass_mono(uint32_t n)
{
    uint32_t i, sel = bm_sel;
    int32_t a = bm.a, at = sel ? 32768 : 0, a1 = bm.c[0], a2 = bm.c[1], a3 = bm.c[2], z0 = bm.z0, z1 = bm.z1;
    int32_t d1 = 0, d2 = 0, d3 = 0, x, v1, v2, v3, low;
    if (sel) {
        const int32_t *ct = BM_C[(sel - 1u) % BM_N];
        int32_t df[3], j;
        if (!a)
            a1 = ct[0], a2 = ct[1], a3 = ct[2], z0 = z1 = 0;
        df[0] = ct[0] - a1, df[1] = ct[1] - a2, df[2] = ct[2] - a3;
        for (j = 0; j < 3; j++)
            df[j] = df[j] > -16 && df[j] < 16 ? df[j] : df[j] >> 4;
        if (df[0] > -32 && df[0] < 32 && df[1] > -32 && df[1] < 32 && df[2] > -32 && df[2] < 32) {
            a1 += df[0], a2 += df[1], a3 += df[2];
        } else {
            d1 = n == CTL ? df[0] >> CTL_LOG2 : df[0] / (int32_t)n;
            d2 = n == CTL ? df[1] >> CTL_LOG2 : df[1] / (int32_t)n;
            d3 = n == CTL ? df[2] >> CTL_LOG2 : df[2] / (int32_t)n;
        }
    }
    if (a == 32768 && at == 32768 && !(d1 | d2 | d3)) {
        for (i = 0; i < n; i++) {
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            low >>= 1;
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    } else {
        for (i = 0; i < n; i++) {
            a1 += d1, a2 += d2, a3 += d3;
            a += clamp(at - a, -BM_FADE, BM_FADE);
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            low = mulq16(low, (uint32_t)a);
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    }
    bm.c[0] = a1, bm.c[1] = a2, bm.c[2] = a3;
    bm.a = a;
    bm.z0 = a || sel ? z0 : 0;
    bm.z1 = a || sel ? z1 : 0;
}
#define WD_XO 5u
#define WD_GLIDE 32
static volatile uint8_t wd_sel = 100;
static struct { int32_t k, z0, z1; } wdn;
static __attribute__((noinline)) void width_stage(uint32_t n)
{
    uint32_t i, w = wd_sel <= 200u ? wd_sel : 100u;
    int32_t kt = ((int32_t)w - 100) * 32768 / 100, k = wdn.k, z0 = wdn.z0, z1 = wdn.z1, s, x, v1, v2, v3, low, d;
    const int32_t a1 = BM_C[WD_XO][0], a2 = BM_C[WD_XO][1], a3 = BM_C[WD_XO][2];
    if (k == kt && k < 0) {
        for (i = 0; i < n; i++) {
            d = (int32_t)(((int64_t)(mix_l[i] - mix_r[i]) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
        z0 = z1 = 0;
    } else if (k == kt) {
        for (i = 0; i < n; i++) {
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            d = (int32_t)(((int64_t)(s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    } else {
        for (i = 0; i < n; i++) {
            k += clamp(kt - k, -WD_GLIDE, WD_GLIDE);
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            d = (int32_t)(((int64_t)(k < 0 ? s : s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    }
    wdn.k = k;
    wdn.z0 = k ? z0 : 0;
    wdn.z1 = k ? z1 : 0;
}
#undef BM_STEP

static const uint8_t LOG2_TAB[128] = {
    1, 4, 7, 10, 13, 16, 18, 21, 24, 26, 29, 32, 34, 37, 40, 42,
    45, 47, 50, 52, 55, 57, 60, 62, 65, 67, 69, 72, 74, 77, 79, 81,
    84, 86, 88, 90, 93, 95, 97, 99, 102, 104, 106, 108, 110, 112, 114, 117,
    119, 121, 123, 125, 127, 129, 131, 133, 135, 137, 139, 141, 143, 145, 147, 149,
    151, 153, 155, 156, 158, 160, 162, 164, 166, 168, 169, 171, 173, 175, 177, 178,
    180, 182, 184, 185, 187, 189, 191, 192, 194, 196, 198, 199, 201, 203, 204, 206,
    208, 209, 211, 212, 214, 216, 217, 219, 220, 222, 224, 225, 227, 228, 230, 231,
    233, 234, 236, 238, 239, 241, 242, 244, 245, 247, 248, 249, 251, 252, 254, 255,
};
static const uint16_t EXP2_TAB[129] = {
    32768, 32591, 32415, 32240, 32066, 31893, 31720, 31549, 31379, 31209, 31041, 30873,
    30706, 30541, 30376, 30212, 30048, 29886, 29725, 29564, 29405, 29246, 29088, 28931,
    28774, 28619, 28464, 28311, 28158, 28006, 27855, 27704, 27554, 27406, 27258, 27110,
    26964, 26818, 26674, 26530, 26386, 26244, 26102, 25961, 25821, 25681, 25543, 25405,
    25268, 25131, 24995, 24860, 24726, 24593, 24460, 24328, 24196, 24066, 23936, 23806,
    23678, 23550, 23423, 23296, 23170, 23045, 22921, 22797, 22674, 22552, 22430, 22309,
    22188, 22068, 21949, 21831, 21713, 21595, 21479, 21363, 21247, 21133, 21019, 20905,
    20792, 20680, 20568, 20457, 20347, 20237, 20127, 20019, 19911, 19803, 19696, 19590,
    19484, 19379, 19274, 19170, 19066, 18963, 18861, 18759, 18658, 18557, 18457, 18357,
    18258, 18160, 18061, 17964, 17867, 17770, 17674, 17579, 17484, 17390, 17296, 17202,
    17109, 17017, 16925, 16834, 16743, 16652, 16562, 16473, 16384,
};
static inline int32_t q8_log2(uint32_t a)
{
    uint32_t n = 31u - (uint32_t)__builtin_clz(a);
    uint32_t f = n >= 7u ? (a >> (n - 7u)) & 127u : (a << (7u - n)) & 127u;
    return (int32_t)(n << 8) + LOG2_TAB[f];
}
static inline int32_t q8_exp2(int32_t e)
{
    int32_t n = e >> 8, f = e & 255, i = f >> 1, y = EXP2_TAB[i];
    y -= ((y - (int32_t)EXP2_TAB[i + 1]) * (f & 1)) >> 1;
    return n >= 0 ? (n > 16 ? 0 : (y << 1) >> n) : (y << 1) << -n;
}

#define DM_CHUNK 8192u

static uint32_t delay_split(void)
{
    uint32_t s = delay_samples();
    while (s >= DLY_HALF)
        s >>= 1;
    return s;
}

#define MF_STEP 33
static __attribute__((noinline)) void snd_lines_clear(void)
{
    memset(cho_buf, 0, sizeof cho_buf);
    rev_clear();
    fx.dly_lp = fx.dly_lpr = 0;
    fx.lo_lp = fx.lo_lpr = fx.lo_k = fx.lo_g = 0;
    fx.cho_bl = fx.cho_br = fx.cho_lpl = fx.cho_lpr = 0;
}
static __attribute__((noinline)) void snd_step(void)
{
    uint32_t off = snd_off();
    if (snd_st == SND_ON) {
        if (off) {
            snd_st = SND_FADE;
            snd_x = 0;
        }
        return;
    }
    if (snd_st == SND_FADE) {
        if (!off && !snd_x)
            snd_st = SND_ON;
        else if (off && snd_x >= 32768) {
            snd_st = SND_OFF;
            snd_clr = 0;
        }
        return;
    }
    if (snd_clr <= DLY_LEN / DM_CHUNK) {
        if (snd_clr < DLY_LEN / DM_CHUNK)
            memset(dly_buf + (uint32_t)snd_clr * DM_CHUNK, 0, DM_CHUNK * sizeof dly_buf[0]);
        else
            snd_lines_clear();
        snd_clr++;
        return;
    }
    snd_panic = 0;
    off = (mods_off & MODS_SENDS) != 0u;
    if (!off) {
        snd_st = SND_FADE;
        snd_x = 32768;
    }
}
static __attribute__((noinline)) void snd_fade(uint32_t n)
{
    uint32_t i;
    int32_t x = snd_x, st = snd_off() ? MF_STEP : -MF_STEP;
    for (i = 0; i < n; i++) {
        uint32_t g;
        x = clamp(x + st, 0, 32768);
        g = (uint32_t)(32768 - x) << 1;
        mix_l[i] = snd_dl[i] + mulq16(mix_l[i] + wet[i] - snd_dl[i], g);
        mix_r[i] = snd_dr[i] + mulq16(mix_r[i] + wet[i] - snd_dr[i], g);
        wet[i] = 0;
    }
    snd_x = x;
}

static inline int32_t lvl_of(int32_t trim, int32_t level)
{
    int32_t g = ((int32_t)LEVEL_Q12[trim & 127] * (int32_t)LEVEL_Q12[level & 127]) >> 12;
    return g > (int32_t)LEVEL_Q12[127] ? (int32_t)LEVEL_Q12[127] : g;
}
static __attribute__((noinline)) int32_t part_lvl(const track_t *t) { return lvl_of(t->p[P_PATCH_LEVEL], 112); }
static int32_t pan_x;
static int32_t pan_g[2];
static uint8_t pan_gv;
static __attribute__((noinline)) int32_t pan_follow(int32_t stored, int silent)
{
    int32_t tg = stored << 8, d = tg - pan_x;
    if (silent || (d > -16 && d < 16)) {
        pan_x = tg;
        return 0;
    }
    pan_x += (d * 5) >> 4;
    return 1;
}
typedef struct {
    track_t *t;
    int32_t *b;
    part_acc_t *acc;
    part_scr_t *scr;
    const blockstate_t *bs;
    uint32_t n;
    int32_t pan_st, pan_mv, pq;
} mixpart_t;

static int32_t mx_lv MXR_BSS, mx_sd[3] MXR_BSS;
static uint8_t mx_ok MXR_BSS;

static __attribute__((noinline)) int part_voice(mixpart_t *m, track_t *t, uint32_t n, const blockstate_t *bs)
{
    int32_t *b = pscr.buf;
    m->t = t;
    m->n = n;
    m->b = b;
    m->acc = &pacc;
    m->scr = &pscr;
    m->bs = bs;
    pacc_on = 0;
    m->pan_st = t->p[P_PAN];
    mod_begin(t);
    return track_render(t, b, n) != 0;
}

static __attribute__((noinline)) void part_rest(mixpart_t *m)
{
    track_t *t = m->t;
    int32_t pan_st = m->pan_st;
    pan_follow(pan_st, 1);
    pan_gv = 0;
    mx_ok = 0;
    if (MODW(t).on)
        mod_end(t);
}

static __attribute__((noinline)) void part_fx(mixpart_t *m)
{
    track_t *t = m->t;
    int32_t pan_mv, pq;
    pan_mv = pan_follow(m->pan_st, 0);
    pq = pan_x + ((t->p[P_PAN] - m->pan_st) << 8);
    m->pan_mv = pan_mv;
    m->pq = pq;
}

#if LRRY_FX_SENDS
static int16_t ch_v[3];
static uint8_t ch_on;
static uint8_t ch_fresh = 1;
#endif
static __attribute__((noinline)) void part_mix_st(const mixpart_t *m)
{
    track_t *t = m->t;
    const int32_t *bl = m->b, *br = pscr.bufR;
    part_acc_t *ac = m->acc;
    uint32_t n = m->n, i;
    int32_t pq = m->pq, lvl = part_lvl(t), pk = t->peak, ni = (int32_t)n;
    int32_t gl = 4096 - (pq > 0 ? pq >> 2 : 0), gr = 4096 + (pq < 0 ? pq >> 2 : 0);
    int32_t gl0 = pan_gv ? pan_g[0] : gl, gr0 = pan_gv ? pan_g[1] : gr, lv0 = mx_ok ? mx_lv : lvl;
    int32_t glq = gl0 * 65536, grq = gr0 * 65536, dgl = ((gl - gl0) * 65536) / ni, dgr = ((gr - gr0) * 65536) / ni;
    int32_t lq = lv0 * 256, dl = ((lvl - lv0) * 256) / ni;
#if LRRY_FX_SENDS
    ch_v[0] = (int16_t)t->p[P_CHOR], ch_v[1] = (int16_t)t->p[P_DLY], ch_v[2] = (int16_t)t->p[P_REV];
    ch_on = (uint8_t)(m->bs->snd_st != SND_OFF && !(byp_m & BY_SEND));
    ch_fresh |= (uint8_t)!mx_ok;
#endif
    pacc_on = 1u;
    for (i = 0; i < n; i++) {
        int32_t l, gli, gri, xl, xr, a;
        lq += dl; glq += dgl; grq += dgr;
        if (i + 1u == n) {
            l = lvl, gli = gl, gri = gr;
        } else {
            l = lq >> 8, gli = glq >> 16, gri = grq >> 16;
        }
        xl = LRRY_MULH(bl[i] * 16, LV4(l) << 18);
        xr = LRRY_MULH(br[i] * 16, LV4(l) << 18);
        a = xl < 0 ? -xl : xl;
        if (a > pk)
            pk = a;
        a = xr < 0 ? -xr : xr;
        if (a > pk)
            pk = a;
        ac->l[i] = LRRY_MULH(xl * 4, gli << 18);
        ac->r[i] = LRRY_MULH(xr * 4, gri << 18);
    }
    pan_g[0] = gl;
    pan_g[1] = gr;
    pan_gv = 1;
    mx_lv = lvl;
    mx_ok = 1;
    t->peak = pk;
}
static __attribute__((noinline)) void part_mix(const mixpart_t *m)
{
    part_mix_st(m);
}

static inline void part_end(const mixpart_t *m)
{
    if (MODW(m->t).on)
        mod_end(m->t);
}

static void mix_part(track_t *t, uint32_t n, const blockstate_t *bs)
{
    mixpart_t m;
    if (!part_voice(&m, t, n, bs)) {
        part_rest(&m);
        return;
    }
    STG(5);
    part_fx(&m);
    STG(6);
    part_mix(&m);
    part_end(&m);
    STG(7);
}

#if LRRY_TWOCORE
#include "twocore_run.c"
#endif

static __attribute__((noinline)) void mix_gather(uint32_t n, const blockstate_t *bs)
{
    const part_acc_t *a = &pacc;
    uint32_t i, on = pacc_on;
    for (i = 0; i < n; i++) {
        mix_l[i] = on ? a->l[i] : 0;
        mix_r[i] = on ? a->r[i] : 0;
        send_c[i] = (on & 2u) ? a->sc[i] : 0;
        send_d[i] = (on & 4u) ? a->sd[i] : 0;
        send_r[i] = (on & 8u) ? a->sr[i] : 0;
    }
}

#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static int16_t scope_buf_r[SCOPE_N];
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)
    {
        uint32_t sw = scope_w++ & (SCOPE_N - 1u);
        scope_buf[sw] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
        scope_buf_r[sw] = (int16_t)clamp(mix_r[i] + wet[i], -32767, 32767);
    }
}

#define LOUD_BLK 43u
static volatile uint8_t loud_on;
static volatile uint32_t loud_ms;
static struct {
    int32_t hx[2], hy[2], ly[2];
    uint32_t acc, sum, ring[16];
    uint8_t blk, pos, run;
} loud;
static __attribute__((noinline)) void loud_take(uint32_t n)
{
    uint32_t i, c, m;
    uint64_t e = 0;
    if (!loud_on) {
        if (loud.run) {
            memset(&loud, 0, sizeof loud);
            loud_ms = 0;
        }
        return;
    }
    loud.run = 1;
    for (c = 0; c < 2u; c++) {
        const int32_t *b = c ? mix_r : mix_l;
        int32_t hx = loud.hx[c], hy = loud.hy[c], ly = loud.ly[c];
        for (i = 0; i < n; i++) {
            int32_t x = clamp(b[i] + wet[i], -131071, 131071) * 16, s;
            hy = mulq16(hy + x - hx, 64615u);
            hx = x;
            ly += mulq16(hy - ly, 37660u);
            s = ly >> 4;
            e += (uint64_t)((int64_t)s * s);
        }
        loud.hx[c] = hx;
        loud.hy[c] = hy;
        loud.ly[c] = ly;
    }
    e >>= CTL_LOG2 + 1u + 4u;
    loud.acc += e > 1u << 26 ? 1u << 26 : (uint32_t)e;
    if (++loud.blk < LOUD_BLK)
        return;
    m = loud.acc / LOUD_BLK;
    loud.sum += m - loud.ring[loud.pos];
    loud.ring[loud.pos] = m;
    loud.pos = (loud.pos + 1u) & 15u;
    loud.acc = 0;
    loud.blk = 0;
    loud_ms = loud.sum;
}
#define LOUD_STEPS 120u
#define LOUD_MARK 84u
static uint32_t loud_steps(void)
{
    uint32_t v = loud_ms, lg = 0;
    if (v < 256u)
        return 0;
    while (v >> lg > 1u)
        lg++;
    v = lg * 256u + ((v >> (lg - 8u)) & 255u);
    return (uint32_t)clamp((int32_t)LOUD_STEPS + (((int32_t)v - 30 * 256) * 1541 + 32768) / 65536, 0, (int32_t)LOUD_STEPS);
}

static __attribute__((noinline)) void mix_events(uint32_t n)
{
    events_block(n);
#if LRRY_FX_SENDS
    if (snd_st != SND_ON || (mods_off & MODS_SENDS) || snd_panic)
        snd_step();
#endif
}

static __attribute__((noinline)) void byp_scale(int32_t *x, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        x[i] = mulq16(x[i], (uint32_t)(g0 + (g1 - g0) * (int32_t)(i + 1u) / (int32_t)n) << 1);
}
static int32_t ch_g[5] = {0, 32768, 32768, 0, 32768};
static int32_t ch_rg = 32768;
static __attribute__((noinline)) void ch_take(int32_t *x, const int32_t *s, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    int32_t q = g0 << 8, dq = ((g1 - g0) << 8) / (int32_t)n;
    if (!(g0 | g1)) {
        memset(x, 0, n * sizeof x[0]);
        return;
    }
    for (i = 0; i < n; i++) {
        q += dq;
        x[i] = CH_G(s[i], i + 1u == n ? g1 : q >> 8);
    }
}
static __attribute__((noinline)) void ch_scale(int32_t *x, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    int32_t q = g0 << 8, dq = ((g1 - g0) << 8) / (int32_t)n;
    if (g0 == 32768 && g1 == 32768)
        return;
    for (i = 0; i < n; i++) {
        q += dq;
        x[i] = CH_G(x[i], i + 1u == n ? g1 : q >> 8);
    }
}
#define REV_QUIET 8
#define REV_QBLK 128u
static uint8_t rev_idle;
static uint16_t rev_quiet;
static uint32_t rev_resting(void) { return rev_idle || fx.byp; }
static int32_t rev_tl[CTL], rev_tr[CTL];
static __attribute__((noinline)) void rev_tail(uint32_t n)
{
    int32_t *tl = rev_tl, *tr = rev_tr, pk = 0;
    uint32_t i;
    memset(tl, 0, n * sizeof tl[0]);
    memset(tr, 0, n * sizeof tr[0]);
    rev_stage(send_r, send_rr, tl, tr, n);
    for (i = 0; i < n; i++) {
        int32_t a = tl[i] < 0 ? -tl[i] : tl[i], b = tr[i] < 0 ? -tr[i] : tr[i];
        mix_l[i] += tl[i];
        mix_r[i] += tr[i];
        pk = a > pk ? a : pk;
        pk = b > pk ? b : pk;
    }
    rev_quiet = pk <= REV_QUIET ? (uint16_t)(rev_quiet + 1u) : 0u;
    if (rev_quiet >= REV_QBLK) {
        rev_clear();
        rev_idle = 1;
    }
}
static __attribute__((noinline)) void mix_sends(uint32_t n)
{
#if LRRY_FX_SENDS
    int32_t g[5];
    if (snd_st == SND_FADE) {
        memcpy(snd_dl, mix_l, n * sizeof mix_l[0]);
        memcpy(snd_dr, mix_r, n * sizeof mix_r[0]);
    }
    byp_blk = byp_sh;
    {
        int32_t cg = byp_cg, dg = byp_dg, ct = (byp_blk & BYS_CHO) ? 0 : 32768, dt = (byp_blk & BYS_DLY) ? 0 : 32768, rt = (byp_blk & BYS_REV) ? 0 : 32768;
        cg += clamp(ct - cg, -4096, 4096);
        byp_dg = dg + clamp(dt - dg, -4096, 4096);
        ch_rg += clamp(rt - ch_rg, -4096, 4096);
        byp_cg = cg;
    }
    if (snd_st == SND_OFF) {
        ch_g[0] = ch_g[3] = 0, ch_g[1] = ch_g[2] = ch_g[4] = 32768;
        return;
    }
    {
        int32_t vc = ch_on ? ch_v[0] : 0, vd = ch_on ? ch_v[1] : 0, vr = ch_on ? ch_v[2] : 0, dc, dd, dr;
        dc = 32768 - CH_G(32768 - ch_d(vc), byp_cg);
        dd = 32768 - CH_G(32768 - ch_d(vd), byp_dg);
        dr = 32768 - CH_G(32768 - ch_d(vr), ch_rg);
        g[0] = CH_G(ch_w(vc), byp_cg), g[1] = dc, g[2] = CH_G(dc, dd), g[3] = ch_w(vr), g[4] = dr;
        {
            int32_t wt = ch_w(vd), e;
            if (ch_fresh)
                ch_dd = ch_ddl = dd, ch_wd = wt, ch_mx = mulq15(wt, byp_dg);
            e = dd - ch_dd;
            ch_dd += e > 0 ? (e < 4 ? e : (e + 3) / 4) : (e > -4 ? e : (e - 3) / 4);
            e = wt - ch_wd;
            ch_wd += e > 0 ? (e < 4 ? e : (e + 3) / 4) : (e > -4 ? e : (e - 3) / 4);
            ch_dm = CH_G(wt, byp_dg) > 0 || CH_G(ch_wd, byp_dg) > 0 ? -1 : 0;
        }
    }
    if (ch_fresh)
        memcpy(ch_g, g, sizeof g), ch_fresh = 0;
    ch_take(send_c, mix_l, n, ch_g[0], g[0]);
    ch_take(send_cr, mix_r, n, ch_g[0], g[0]);
    if (ch_dm) {
        ch_take(send_d, mix_l, n, ch_g[1], g[1]);
        ch_take(send_dr, mix_r, n, ch_g[1], g[1]);
    } else {
        memset(send_d, 0, n * sizeof send_d[0]);
        memset(send_dr, 0, n * sizeof send_dr[0]);
    }
    ch_scale(mix_l, n, ch_g[2], g[2]);
    ch_scale(mix_r, n, ch_g[2], g[2]);
    fx_chain(send_c, send_cr, send_d, send_dr, n);
    ch_take(send_r, mix_l, n, ch_g[3], g[3]);
    ch_take(send_rr, mix_r, n, ch_g[3], g[3]);
    ch_scale(mix_l, n, ch_g[4], g[4]);
    ch_scale(mix_r, n, ch_g[4], g[4]);
    if (ch_g[3] | g[3]) {
        rev_idle = 0, rev_quiet = 0;
        rev_stage(send_r, send_rr, mix_l, mix_r, n);
    } else if (!rev_idle)
        rev_tail(n);
    memcpy(ch_g, g, sizeof g);
    if (snd_st == SND_FADE)
        snd_fade(n);
#else
    (void)n;
#endif
}

static uint8_t aw_sel = AW_DEF;
typedef struct { int32_t g, ginv, bias, s0, sh, c, k; } warm_nv_t;
static struct { int32_t a, lp[2], top[2], dx[2], dy[2], pk; warm_nv_t v; } aw = {AW_DEF << 8};    
static inline __attribute__((always_inline)) int32_t warm_sat(int32_t v)
{
    int32_t a = v < 0 ? -v : v, i = a >> 12, y;
    y = i >= 256 ? TANH_Q15[256] * 16 : TANH_Q15[i] * 16 + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 4095)) >> 8);
    return v < 0 ? -y : y;
}
#define WM_C0 8192
#define WM_C1 8192
static __attribute__((noinline)) void warm_nums(int32_t a, warm_nv_t *o)
{
    o->bias = ((a * 79 >> 8) * (4096 + a * 5734 / 25600)) >> 8;
    o->s0 = warm_sat(o->bias);
    o->sh = a * 17039 / 25600;
    o->c = 32768 - a * 7864 / 25600;
    o->k = a >= 2560 ? 32768 : a * 32768 / 2560;
}
static inline __attribute__((always_inline)) void warm_gain(int32_t a, warm_nv_t *o)
{
    int32_t cap = (WM_C0 + (a * (WM_C1 / 100) >> 8)) * 4096 / (aw.pk + 1);
    o->g = 4096 + a * 5734 / 25600;
    if (o->g > cap)
        o->g = cap;
    o->ginv = 16777216 / o->g;
}
#define WM_MUL(x, g, sh) ((((x) >> 4) * (g) + ((((x) & 15) * (g)) >> 4)) >> ((sh) - 4))
#define WM_DRV(u, g8) (((u) * ((g8) >> 8) + (((u) * ((g8) & 255)) >> 8)) >> 8)
static struct { int32_t g[CTL], v[CTL], b[CTL], s[CTL], h[CTL], c[CTL], k[CTL]; } warm_w;
static inline __attribute__((always_inline)) void warm_run(uint32_t n, const warm_nv_t *p, const warm_nv_t *q, uint32_t mv)
{
    uint32_t i, ch;
    int32_t g = q->g, ginv = q->ginv, bias = q->bias, s0 = q->s0, sh = q->sh, c = q->c, k = q->k;
    const int32_t dg = mv ? 0 : (q->g - p->g) * 256 / (int32_t)n, dv = mv ? 0 : (q->ginv - p->ginv) * 256 / (int32_t)n;
    for (ch = 0; ch < 2u; ch++) {
        int32_t *b = ch ? mix_r : mix_l, lp = aw.lp[ch], top = aw.top[ch], dx = aw.dx[ch], dy = aw.dy[ch], g8 = p->g << 8, v8 = p->ginv << 8;
        for (i = 0; i < n; i++) {
            int32_t x = b[i], u, y, d;
            if (!mv)
                g8 += dg, v8 += dv, ginv = v8 >> 8;
            else
                g = warm_w.g[i], ginv = warm_w.v[i], bias = warm_w.b[i], s0 = warm_w.s[i], sh = warm_w.h[i], c = warm_w.c[i], k = warm_w.k[i];
            d = (x << 8) - lp;
            lp += (d >> 6) - (d >> 9);
            u = clamp(x + (((clamp(lp >> 8, -200000, 200000) >> 1) * sh) >> 14), -200000, 200000);
            y = WM_MUL(warm_sat((mv ? (u * g) >> 8 : WM_DRV(u, g8)) + bias) - s0, ginv, 16);
            top += WM_MUL(y - top, c, 15);
            dy += ((top - dx) << 10) - (dy >> 10);
            y = dy >> 10;
            dx = top;
            b[i] = k == 32768 ? y : x + (int32_t)(((int64_t)(y - x) * k + 16384) >> 15);
        }
        aw.lp[ch] = lp, aw.top[ch] = top, aw.dx[ch] = dx, aw.dy[ch] = dy;
    }
}
static __attribute__((noinline)) void warm_lines(uint32_t n, const warm_nv_t *p, const warm_nv_t *q)
{
    const int32_t m = (int32_t)n;
    int32_t g8 = p->g << 8, dg = (q->g - p->g) * 256 / m, g = 0, v = 0;
    int32_t b8 = p->bias << 8, h8 = p->sh << 8, c8 = p->c << 8, k8 = p->k << 8, s0 = q->s0;
    const int32_t db = (q->bias - p->bias) * 256 / m, dh = (q->sh - p->sh) * 256 / m, dc = (q->c - p->c) * 256 / m, dk = (q->k - p->k) * 256 / m;
    uint32_t i;
    for (i = 0; i < n; i++) {
        g8 += dg;
        if (g != g8 >> 8)
            g = g8 >> 8, v = 16777216 / g;
        warm_w.g[i] = g, warm_w.v[i] = v;
    }
    for (i = 0; i < n; i++) {
        b8 += db, h8 += dh, c8 += dc, k8 += dk;
        if (db)
            s0 = warm_sat(b8 >> 8);
        warm_w.b[i] = b8 >> 8, warm_w.s[i] = s0, warm_w.h[i] = h8 >> 8, warm_w.c[i] = c8 >> 8, warm_w.k[i] = k8 >> 8;
    }
}
static __attribute__((noinline)) void warm_move(uint32_t n, const warm_nv_t *p, const warm_nv_t *q)
{
    warm_lines(n, p, q);
    warm_run(n, p, q, 1u);
}
static __attribute__((noinline)) void warm_drive(uint32_t n, const warm_nv_t *p, const warm_nv_t *q)
{
    warm_run(n, p, q, 0);
}
static __attribute__((noinline)) void warm_stage(uint32_t n)
{
    int32_t tgt = (aw_sel <= 100u ? (int32_t)aw_sel : 0) << 8, a0 = aw.a, pk = 0, x;
    uint32_t i;
    warm_nv_t p, q;
    aw.a += clamp(tgt - a0, -64, 64);
    if (!(a0 | aw.a)) {
        memset(&aw, 0, sizeof aw);
        return;
    }
    if (!aw.v.g)
        warm_nums(a0, &aw.v), warm_gain(a0, &aw.v);
    p = q = aw.v;
    for (i = 0; i < n; i++) {
        x = mix_l[i], pk = x > pk ? x : -x > pk ? -x : pk;
        x = mix_r[i], pk = x > pk ? x : -x > pk ? -x : pk;
    }
    pk = pk < 130000 ? pk + ((pk * (p.sh >> 3)) >> 12) : 200000;
    aw.pk -= aw.pk >> 8;
    if (pk > aw.pk)
        aw.pk = pk < 200000 ? pk : 200000;
    if (a0 != aw.a)
        warm_nums(aw.a, &q);
    warm_gain(aw.a, &q);
    aw.v = q;
    x = q.g - p.g;
    if (a0 != aw.a || (x < 0 ? -x : x) > p.g >> 5)
        warm_move(n, &p, &q);
    else
        warm_drive(n, &p, &q);
    if (!aw.a)
        memset(&aw, 0, sizeof aw);
}

static const uint16_t DJ_LP[101] = {
    60493, 59647, 58723, 57723, 56651, 55510, 54304, 53040, 51722, 50358, 48955, 47518, 46054, 44571, 43075, 41572, 40069,
    38571, 37083, 35610, 34158, 32728, 31326, 29955, 28616, 27312, 26045, 24817, 23628, 22479, 21371, 20304, 19278, 18294,
    17349, 16445, 15579, 14752, 13963, 13210, 12493, 11810, 11161, 10543, 9957, 9400, 8872, 8371, 7897, 7448, 7022,
    6620, 6239, 5879, 5539, 5218, 4915, 4628, 4358, 4103, 3862, 3635, 3421, 3219, 3029, 2850, 2681, 2522,
    2373, 2231, 2099, 1974, 1856, 1745, 1641, 1543, 1451, 1364, 1282, 1205, 1133, 1065, 1001, 941, 885,
    831, 781, 734, 690, 649, 610, 573, 538, 506, 476, 447, 420, 395, 371, 348, 327};
static const uint16_t DJ_HP[101] = {
    186, 197, 209, 221, 234, 248, 262, 277, 294, 311, 329, 348, 368, 390, 413, 437, 462,
    489, 517, 548, 579, 613, 649, 687, 727, 769, 813, 861, 911, 964, 1019, 1079, 1141, 1207,
    1277, 1351, 1429, 1512, 1599, 1692, 1789, 1892, 2001, 2116, 2238, 2366, 2502, 2645, 2797, 2957, 3125,
    3304, 3491, 3690, 3899, 4120, 4353, 4598, 4857, 5129, 5417, 5719, 6038, 6373, 6726, 7097, 7488, 7898,
    8329, 8782, 9258, 9757, 10280, 10829, 11404, 12006, 12635, 13294, 13982, 14701, 15450, 16232, 17045, 17892, 18772,
    19686, 20634, 21616, 22633, 23682, 24766, 25882, 27030, 28209, 29418, 30655, 31918, 33205, 34514, 35842, 37185};
static int8_t lrry_sweep_now;
#ifndef LRRY_DJ_AMT
#define LRRY_DJ_AMT() ((int32_t)lrry_sweep_now)
#endif
static int32_t dj_st[2][2];
static int8_t dj_was;
static int32_t dj_k;
#define DJ_ONE 32768
#ifndef DJ_GLIDE
#define DJ_GLIDE 74
#endif
static void dj_stage(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t a = clamp(LRRY_DJ_AMT(), -100, 100), g, ch, i, k0 = dj_k, k = k0, to;
    if (!a && !dj_was)
        return;
    if (a && dj_was && (a < 0) != (dj_was < 0))
        a = 0;
    if (a && !dj_was) {
        for (ch = 0; ch < 2; ch++)
            dj_st[ch][0] = dj_st[ch][1] = a < 0 ? (ch ? r[0] : l[0]) << 8 : 0;
        k0 = k = 0;
    }
    if (a)
        dj_was = (int8_t)a;
    to = a ? DJ_ONE : 0;
    g = dj_was < 0 ? DJ_LP[-dj_was] : DJ_HP[dj_was];
    for (ch = 0; ch < 2; ch++) {
        int32_t *b = ch ? r : l, s0 = dj_st[ch][0], s1 = dj_st[ch][1];
        k = k0;
        for (i = 0; i < (int32_t)n; i++) {
            int32_t x = b[i] << 8, y;
            s0 += (int32_t)(((int64_t)(x - s0) * g) >> 16);
            if (dj_was < 0) {
                s1 += (int32_t)(((int64_t)(s0 - s1) * g) >> 16);
                y = s1;
            } else {
                y = x - s0;
                s1 += (int32_t)(((int64_t)(y - s1) * g) >> 16);
                y -= s1;
            }
            k = k < to ? (k + DJ_GLIDE > to ? to : k + DJ_GLIDE) : (k - DJ_GLIDE < to ? to : k - DJ_GLIDE);
            b[i] = k == DJ_ONE ? y >> 8 : b[i] + (int32_t)(((int64_t)((y >> 8) - b[i]) * k) >> 15);
        }
        dj_st[ch][0] = s0, dj_st[ch][1] = s1;
    }
    dj_k = k;
    if (!a && !k)
        dj_was = 0;
}

#ifndef LRRY_MACRO_WIDTH
#ifdef LRRY_MACRO_ON
#define LRRY_MACRO_WIDTH(wd) (wd)
#else
static uint32_t macro_width(uint32_t wd);
#define LRRY_MACRO_WIDTH(wd) macro_width(wd)
#endif
#endif
static __attribute__((noinline)) void mix_master(int32_t *out, uint32_t n, int32_t mg)
{
    uint32_t i;
    uint32_t wds = wd_sel, bms = bm_sel, aws;
    const int32_t og = OUT4(mg);
    aw_sel = (uint8_t)clamp(mod_aw >= 0 ? mod_aw : trk.p[P_WARMTH], 0, 100);
    aws = aw_sel;
    wd_sel = (uint8_t)LRRY_MACRO_WIDTH(wds);
    if (byp_sh & BYS_MST) {
        wd_sel = 100;
        bm_sel = 0;
    }
    if (wd_sel != 100u || wdn.k)
        width_stage(n);
    if (bm_sel || bm.a)
        bass_mono(n);
    if (aw_sel || aw.a)
        warm_stage(n);
    wd_sel = (uint8_t)wds;
    bm_sel = (uint8_t)bms;
    aw_sel = (uint8_t)aws;
    loud_take(n);
    if (LRRY_DJ_AMT() || dj_was) {
        for (i = 0; i < n; i++) {
            mix_l[i] += wet[i];
            mix_r[i] += wet[i];
            wet[i] = 0;
        }
        dj_stage(mix_l, mix_r, n);
    }
    for (i = 0; i < n; i++) {
        int32_t l = ((mix_l[i] + wet[i]) * og) >> 10;
        int32_t r = ((mix_r[i] + wet[i]) * og) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

static __attribute__((noinline)) void blk_snap(blockstate_t *bs)
{
    bs->snd_st = snd_st;
    bs->mods_off = mods_off;
}

enum { MACRO_WIDTH, MACRO_RES_DRIVE, MACRO_PAN, MACRO_FILTER_SWEEP, MACRO_OSC_MIX, MACRO_MOVEMENT, MACRO_N };
static volatile int8_t lrry_macro[MACRO_N];
#define lrry_sweep lrry_macro[MACRO_FILTER_SWEEP]
volatile uint8_t lrry_sweep_snap;
static int32_t lrry_mca;
#ifndef LRRY_MC_GLIDE
#define LRRY_MC_GLIDE 384
#endif
static int16_t lrry_mcs[2];
static uint8_t lrry_mcon;
static void lrry_sweep_on(track_t *t)
{
    static const uint8_t id[2] = {P_MF_CUTOFF, P_TW_CUTOFF};
    int32_t a, k, v, to = (int32_t)lrry_sweep * 256;
    if (lrry_sweep_snap) {
        lrry_sweep_snap = 0;
        lrry_mca = to;
    }
    lrry_mca = lrry_mca < to ? (lrry_mca + LRRY_MC_GLIDE > to ? to : lrry_mca + LRRY_MC_GLIDE) : (lrry_mca - LRRY_MC_GLIDE < to ? to : lrry_mca - LRRY_MC_GLIDE);
    lrry_sweep_now = (int8_t)(lrry_mca / 256);
    a = lrry_mca;
    lrry_mcon = a != 0;
    if (!lrry_mcon)
        return;
    for (k = 0; k < 2; k++) {
        const param_desc_t *d = track_desc(t, id[k]);
        lrry_mcs[k] = t->p[id[k]];
        if (!d || (k && (t->p[XW_BASE + X_LINK] || t->p[P_TWTYPE] == 6)))
            continue;
        v = clamp(t->p[id[k]], d->min, d->max);
        v += ((a > 0 ? d->max : d->min) - v) * (a < 0 ? -a : a) / 25600;
        t->p[id[k]] = (int16_t)clamp(v, d->min, d->max);
    }
}
static void lrry_sweep_off(track_t *t)
{
    if (!lrry_mcon)
        return;
    t->p[P_MF_CUTOFF] = lrry_mcs[0];
    t->p[P_TW_CUTOFF] = lrry_mcs[1];
    lrry_mcon = 0;
}
#ifndef LRRY_MACRO_ON
enum { MT_PAN, MT_END, MT_LEVEL, MT_ADD, MT_DEPTH };
static const struct { uint8_t id, macro, how; int8_t amt; } MACRO_T[] = {
    {XW_BASE + X_O1PAN, MACRO_PAN, MT_PAN, -1}, {XW_BASE + X_O2PAN, MACRO_PAN, MT_PAN, 1}, {XW_BASE + X_SUBPAN, MACRO_PAN, MT_PAN, 0},
    {XW_BASE + X_NZPAN, MACRO_PAN, MT_PAN, 0}, {XW_BASE + X_RGPAN, MACRO_PAN, MT_PAN, 0}, {XW_BASE + X_MF_PAN, MACRO_PAN, MT_PAN, -1},
    {XW_BASE + X_TW_PAN, MACRO_PAN, MT_PAN, 1}, {XW_BASE + X_DAPAN, MACRO_PAN, MT_PAN, -1}, {XW_BASE + X_DBPAN, MACRO_PAN, MT_PAN, 1},
    {P_MF_RES, MACRO_RES_DRIVE, MT_END, 1}, {P_TW_RES, MACRO_RES_DRIVE, MT_END, 1}, {P_DA_DRIVE, MACRO_RES_DRIVE, MT_END, 1}, {XW_BASE + X_DBDRV, MACRO_RES_DRIVE, MT_END, 1},
    {P_DADRY, MACRO_RES_DRIVE, MT_END, -1}, {P_DBDRY, MACRO_RES_DRIVE, MT_END, -1},
    {XW_BASE + X_DALVL, MACRO_RES_DRIVE, MT_ADD, 30}, {XW_BASE + X_DBLVL, MACRO_RES_DRIVE, MT_ADD, 30},
    {XW_BASE + X_O1LVL, MACRO_OSC_MIX, MT_LEVEL, 0}, {XW_BASE + X_O2LVL, MACRO_OSC_MIX, MT_LEVEL, 0},
    {P_LRATE, MACRO_MOVEMENT, MT_ADD, 60}, {P_L2RATE, MACRO_MOVEMENT, MT_ADD, 60}, {XW_BASE + X_LFO1LVL, MACRO_MOVEMENT, MT_ADD, 100}, {XW_BASE + X_LFO2LVL, MACRO_MOVEMENT, MT_ADD, 100},
    {P_LD_FLT, MACRO_MOVEMENT, MT_DEPTH, 0}, {P_L2FLT, MACRO_MOVEMENT, MT_DEPTH, 0}, {XW_BASE + X_TW_LFO1, MACRO_MOVEMENT, MT_DEPTH, 0}, {XW_BASE + X_TW_LFO2, MACRO_MOVEMENT, MT_DEPTH, 0},
    {P_LD_TIMBRE, MACRO_MOVEMENT, MT_DEPTH, 0}, {P_LD_AMP, MACRO_MOVEMENT, MT_DEPTH, 0}, {XW_BASE + X_L2_TW_RES, MACRO_MOVEMENT, MT_DEPTH, 0},
    {XW_BASE + X_L2_MF_PAN, MACRO_MOVEMENT, MT_DEPTH, 0}, {XW_BASE + X_L2_BLEND, MACRO_MOVEMENT, MT_DEPTH, 0},
};
static int32_t macro_now[MACRO_N];
static int16_t macro_was[NELEM(MACRO_T)];
static uint8_t macro_is_on;
static int32_t macro_to(int32_t v, int32_t end, int32_t a) { return v + (end - v) * (a < 0 ? -a : a) / 25600; }
static void macro_move(const track_t *t, int16_t *p, const int32_t *a)
{
    const int32_t w = a[MACRO_WIDTH];
    uint32_t k;
    for (k = 0; k < NELEM(MACRO_T); k++) {
        const uint32_t id = MACRO_T[k].id, how = MACRO_T[k].how;
        const int32_t m = a[MACRO_T[k].macro], amt = MACRO_T[k].amt;
        const param_desc_t *d;
        int32_t v, lo, hi;
        if (how == MT_LEVEL || (!m && !(how == MT_PAN && w)))
            continue;
        if ((id == P_DA_DRIVE && p[XW_BASE + X_DATYPE] == 5) || (id == XW_BASE + X_DBDRV && p[XW_BASE + X_DBTYPE] == 5))
            continue;
        d = track_desc(t, id);
        lo = d->min, hi = d->max;
        v = clamp(p[id], lo, hi);
        if (how == MT_PAN) {
            if (w < 0)
                v = v * (25600 + w) / 25600;
            else if (w && v)
                v = macro_to(v, v < 0 ? lo : hi, w);
            if (m && amt)
                v = macro_to(v, (amt < 0) == (m > 0) ? lo : hi, m);
        } else if (how == MT_END)
            v = macro_to(v, (amt > 0) == (m > 0) ? hi : lo, m);
        else if (how == MT_ADD)
            v += (hi - lo) * amt / 10 * (m / 16) / 16000;
        else
            v = v * (25600 + m) / 25600;
        p[id] = (int16_t)clamp(v, lo, hi);
    }
    if (a[MACRO_OSC_MIX]) {
        const int32_t m = a[MACRO_OSC_MIX];
        int16_t *from = &p[XW_BASE + (m > 0 ? X_O1LVL : X_O2LVL)], *to = &p[XW_BASE + (m > 0 ? X_O2LVL : X_O1LVL)];
        const int32_t mv = *from * (m < 0 ? -m : m) / 25600;
        *from = (int16_t)(*from - mv);
        *to = (int16_t)clamp(*to + mv, 0, 127);
    }
}
static uint32_t macro_width(uint32_t wd)
{
    const int32_t a = macro_now[MACRO_WIDTH];
    return a ? (uint32_t)clamp(a > 0 ? macro_to((int32_t)wd, 200, a) : macro_to((int32_t)wd, 0, a), 0, 200) : wd;
}
static void macro_on(track_t *t)
{
    const int snap = lrry_sweep_snap;
    int32_t any = 0;
    uint32_t k;
    lrry_sweep_on(t);
    for (k = 0; k < MACRO_N; k++)
        if (k != MACRO_FILTER_SWEEP) {
            const int32_t to = (int32_t)lrry_macro[k] * 256;
            macro_now[k] = snap ? to : macro_now[k] + clamp(to - macro_now[k], -LRRY_MC_GLIDE, LRRY_MC_GLIDE);
            any |= macro_now[k];
        }
    macro_is_on = any != 0;
    if (!macro_is_on)
        return;
    for (k = 0; k < NELEM(MACRO_T); k++)
        macro_was[k] = t->p[MACRO_T[k].id];
    macro_move(t, t->p, macro_now);
}
static void macro_off(track_t *t)
{
    uint32_t k;
    if (macro_is_on)
        for (k = 0; k < NELEM(MACRO_T); k++)
            t->p[MACRO_T[k].id] = macro_was[k];
    macro_is_on = 0;
    lrry_sweep_off(t);
}
static const int16_t *macro_costs(const track_t *t, const int16_t *p, int16_t *q)
{
    int32_t a[MACRO_N] = {0}, any = 0;
    uint32_t k;
    for (k = 0; k < MACRO_N; k++)
        if (k != MACRO_FILTER_SWEEP)
            any |= a[k] = lrry_macro[k] ? (int32_t)lrry_macro[k] * 256 : macro_now[k];
    if (!any)
        return p;
    memcpy(q, p, EXT_P_LEN * sizeof *q);
    macro_move(t, q, a);
    return q;
}
#define LRRY_MACRO_ON(t) macro_on(t)
#define LRRY_MACRO_OFF(t) macro_off(t)
#define LRRY_MACRO_COSTS(t, p, q) macro_costs(t, p, q)
#endif
#ifndef LRRY_MACRO_COSTS
#define LRRY_MACRO_COSTS(t, p, q) (p)
#endif

static void mix_block(int32_t *out, uint32_t n)
{
#if !LRRY_TWOCORE
    uint32_t i;
#endif
    blockstate_t bs;
    int32_t mg = MIX_MG();
    STG_RESET();
#if LRRY_PIPELINE
    lrry_m_t0 = TC_TICKS();
    lrry_m_col = lrry_m_own = 0;
#endif
    mix_events(n);
    blk_snap(&bs);
#if LRRY_TWOCORE
    tcr_begin(n);
    STG(0);
    {
        int mo = morph_begin(&trk, 1);
        LRRY_MACRO_ON(&trk);
        mix_part(&trk, n, &bs);
        LRRY_MACRO_OFF(&trk);
        if (mo)
            morph_end(&trk);
    }
    tcr_end();
#else
    {
        int mo = morph_begin(&trk, 1);
        LRRY_MACRO_ON(&trk);
        mix_part(&trk, n, &bs);
        LRRY_MACRO_OFF(&trk);
        if (mo)
            morph_end(&trk);
    }
#endif
    mix_gather(n, &bs);
    STG(8);
    mix_sends(n);
    STG(9);
    if (scope_mix)
        scope_take_mix(n);
    mix_master(out, n, mg);
    STG(10);
#if LRRY_BENCH
    stg_acc[11]++;
#endif
}
