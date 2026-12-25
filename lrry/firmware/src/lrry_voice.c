/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LRRY_VOICE_C
#define LRRY_VOICE_C
#include "lrry_tab.h"

enum { LM_SAW, LM_TRI, LM_SINE, LM_PULSE, LM_SYNC, LM_SUPER, LM_FM, LM_FOLD, LM_N };
enum { LS_O1, LS_O2, LS_NOISE, LS_RING, LS_N };
enum { LF_LP, LF_BP, LF_HP, LF_NOTCH };
enum { LB_OFF, LB_SVF, LB_LADDER, LB_COMB };
enum { LD_OFF, LD_SOFT, LD_HARD, LD_FOLD, LD_FUZZ, LD_CRUSH };
#define LRRY_SUPMAX 7

enum { LO_END, LO_FA, LO_FB, LO_DA, LO_DB, LO_ADD, LO_SET, LO_HALF, LO_THIRD };
enum { LY_DRIVEIN, LY_SANDWICH, LY_CROSS, LY_LANES, LY_FLTDIRT, LY_CHAIN, LY_3P1, LY_3FLT, LY_FOUR, LRRY_NLAYOUT };
static const uint8_t LRRY_ROUTING[LRRY_NLAYOUT][34] = {
    [LY_DRIVEIN]  = {LO_DA, 0, 0, LO_FA, 0, 0, LO_DB, 1, 1, LO_FB, 1, 1},
    [LY_SANDWICH] = {LO_DA, 0, 0, LO_FA, 0, 0, LO_ADD, 1, 0, LO_FB, 1, 1, LO_DB, 1, 1},
    [LY_CROSS]    = {LO_DA, 0, 0, LO_FA, 0, 0, LO_FB, 1, 1, LO_DB, 1, 1},
    [LY_LANES]    = {LO_FA, 0, 0, LO_DA, 0, 0, LO_FB, 1, 1, LO_DB, 1, 1},
    [LY_FLTDIRT]  = {LO_FA, 0, 0, LO_FB, 1, 1, LO_ADD, 0, 1, LO_DA, 0, 0, LO_DB, 0, 0},
    [LY_CHAIN]    = {LO_FA, 0, 0, LO_ADD, 1, 0, LO_FB, 1, 1, LO_DA, 1, 1, LO_DB, 1, 1},
    [LY_3P1]      = {LO_SET, 2, 0, LO_ADD, 2, 1, LO_FA, 0, 0, LO_DA, 2, 2, LO_FB, 2, 2,
                     LO_ADD, 0, 2, LO_HALF, 0, 0, LO_DB, 0, 0},
    [LY_3FLT]     = {LO_SET, 2, 0, LO_ADD, 2, 1, LO_DA, 0, 0, LO_DB, 1, 1, LO_FA, 2, 2,
                     LO_ADD, 2, 0, LO_ADD, 2, 1, LO_HALF, 2, 2, LO_FB, 2, 2},
    [LY_FOUR]     = {LO_SET, 2, 0, LO_ADD, 2, 1, LO_SET, 3, 2, LO_DA, 2, 2, LO_FA, 2, 2, LO_DB, 3, 3, LO_FB, 3, 3,
                     LO_SET, 0, 2, LO_ADD, 0, 3, LO_HALF, 0, 0},
};
static const uint8_t LRRY_LAYOUT_OUT[LRRY_NLAYOUT] = {4, 1, 4, 4, 0, 1, 0, 2, 0};

#ifndef LRRY_COMB_LEN
#define LRRY_COMB_LEN 268u
#endif
#define LRRY_COMB_SHIFT 9
static union {
    uint64_t align;
    int16_t s[NVOICE * 2u * LRRY_COMB_LEN];
} lrry_comb_mem __attribute__((section(".pool")));
#define LRRY_COMB_LINE(vi, ch) (lrry_comb_mem.s + (((uint32_t)(vi) * 2u + (uint32_t)(ch)) * LRRY_COMB_LEN))

static const int32_t LRRY_MGQ[8] = {Q28C(1.00), Q28C(0.97), Q28C(0.79), Q28C(0.57), Q28C(1.01), Q28C(1.0), Q28C(1.10), Q28C(1.27)};
#define LRRY_NGQ Q28C(0.97)
#define LRRY_SGQ Q28C(0.79)
#define LRRY_RGQ Q28C(1.33)
#define LRRY_VGQ Q28C(0.7324)
#define LRRY_ONE Q28C(1.0)

typedef struct { int32_t g; int32_t side; int32_t c; } lrry_pan_t;
typedef struct { int32_t a1, a2, a3, k; } lrry_svfc_t;
typedef struct { int32_t G, k; } lrry_ladc_t;
typedef struct { int32_t ic1, ic2; } lrry_svfs_t;

#define LRRY_NPAN 9
typedef struct {
    uint8_t model[2];
    int8_t coarse[2], fine[2];
    int32_t tg[LS_N][2][2];
    int32_t lvq[2][2];
    int32_t tg_off[LS_N][2][2];
    int32_t lvq_off[2][2];
    int32_t lvp[2][2][2], lvp_off[2][2][2];
    uint32_t pw[2];
    uint32_t ratio[2];
    int64_t fmidx[2];
    int32_t fold[2];
    uint8_t sup_n[2];
    uint32_t sup_mul[2][LRRY_SUPMAX];
    int32_t sup_pl[2][LRRY_SUPMAX], sup_pr[2][LRRY_SUPMAX];
    int32_t sub_g;
    int32_t sub_tg[2];
    int32_t sub_c;
    int32_t sub_ab[2];
    uint8_t nz_type;
    uint8_t sub_wave;
    uint8_t sub_shift;
    uint8_t fa_mode, fa_p24, fa_always;
    int32_t fa_res;
    uint8_t fb_kind, fb_mode;
    int32_t fb_res;
    int32_t fb_comb_fb, comb_damp;
    uint8_t f_serial, layout;
    lrry_pan_t pa, pb, pd[2];
    lrry_pan_t pa0, pb0, pd0[2];
    uint8_t d_type[2], d_bits[2];
    int32_t d_drive[2];
    int32_t d_lvl[2];
    int32_t d_dry[2], d_dry0[2];
    int32_t d_drive0[2], d_lvl0[2];
    uint8_t d_ramp;
    uint8_t any_dirt;
    uint8_t bguard;
    struct { int32_t identity; } ms;
    int32_t pan_now[LRRY_NPAN];
    uint8_t pan_live, pan_moving;
} lrry_pp_t;

typedef struct {
    uint32_t inc[2], incs;
    int32_t pos_a, pos_b;
    int32_t uc;
    int32_t comb_d;
    int32_t comb_f;
    uint32_t vi;
    uint8_t amask;
    int32_t ag;
} lrry_vc_t;

#define LK_NINV (2 + 2 + 2 * LRRY_SUPMAX + 1)
typedef struct {
    uint32_t ph[2], ph2[2], sub_ph, sup_ph[2][LRRY_SUPMAX], nst;
    int32_t nz_b[4];
    lrry_svfs_t fa1[2], fa2[2], fb[2];
    int16_t faw[3];
    uint8_t fa_t;
    int32_t lad[2][4], lad_y[2];
    int32_t comb_lp[2];
    int32_t comb_fb;
    uint8_t comb_fb_ok;
    uint32_t comb_w;
    uint8_t comb_on;
    uint8_t fb_k;
    int32_t gprev[LS_N][2][2];
    int32_t sub_gp[2];
    uint8_t sub_gp_ok;
    int32_t sub_lv;
    int32_t sub_bp[3];
    int32_t dcb[2][4];
    int32_t dry[2][CTL];
    int32_t bk[2];
    int32_t dfo[2][8];
    uint32_t ik[LK_NINV];
    uint64_t iv[LK_NINV];
    struct { int32_t kp, kk; lrry_svfc_t c; } mfa, mfb;
    struct { int32_t kp, kk; lrry_ladc_t c; } mlad;
#if defined(LRRY_BENCH) && LRRY_BENCH
#endif
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
    uint16_t m_age, m_last;
    uint32_t m_ema;
    uint8_t m_core, m_pad[3];
#endif
#if defined(LRRY_VAGE) && LRRY_VAGE
    uint16_t b_fm, b_im;
    uint32_t b_ts[4];
#endif
} lrry_vs_t;
#if defined(LRRY_VAGE) && LRRY_VAGE
#define LRRY_VP_MISS(V, f) ((V)->f++)
#else
#define LRRY_VP_MISS(V, f) ((void)0)
#endif
#if !defined(LRRY_FPROBE) && defined(LRRY_BENCH) && LRRY_BENCH
#define LRRY_FPROBE 1
#endif
#if defined(LRRY_FPROBE) && LRRY_FPROBE
typedef struct { int32_t pos, kk, a1, a2, a3, ck, t0, fax, flp, frun2, inmx, outmx, ic1, ic2, jc1, jc2; } lrry_fp_t;
lrry_fp_t lrry_fp[16];
volatile uint32_t lrry_fp_n, lrry_fp_arm;
const void *volatile lrry_fp_v;
#endif
#if defined(LRRY_VAGE) && LRRY_VAGE && defined(LRRY_TWOCORE) && LRRY_TWOCORE
#define LRRY_VST(V, k) ((V)->b_ts[k] = TC_TICKS())
#else
#define LRRY_VST(V, k) ((void)0)
#endif

static inline int32_t lrry_pan_far(int32_t pan_q15)
{
    int32_t gl, gr;
    if (pan_q15 >= 32767 || pan_q15 <= -32767)
        return 0;
    lt_pan_lr(pan_q15, &gl, &gr);
    return pan_q15 > 0 ? gl : gr;
}
static inline void lrry_pan_mono(int32_t pan_q15, int32_t *gl, int32_t *gr)
{
    lt_pan_lr(pan_q15, gl, gr);
    if (pan_q15 >= 32767)
        *gl = 0;
    else if (pan_q15 <= -32767)
        *gr = 0;
}
static inline void lrry_pan_set(lrry_pan_t *p, int32_t pan_q15)
{
    int32_t gl, gr;
    p->side = pan_q15 > 0 ? 1 : pan_q15 < 0 ? -1 : 0;
    if (!p->side) {
        p->g = p->c = LRRY_ONE;
        return;
    }
    lrry_pan_mono(pan_q15, &gl, &gr);
    p->g = pan_q15 > 0 ? gl : gr;
    p->c = pan_q15 > 0 ? gr : gl;
}
typedef struct { int64_t acc[4]; int32_t step[4]; uint8_t on[4], moving; } lrry_pr_t;
static inline void lrry_pan_mat(const lrry_pan_t *p, int32_t m[4])
{
    m[0] = m[3] = LRRY_ONE, m[1] = m[2] = 0;
    if (p->side > 0)
        m[0] = p->g, m[3] = p->c;
    else if (p->side < 0)
        m[3] = p->g, m[0] = p->c;
}
static inline void lrry_pr_init(lrry_pr_t *r, const lrry_pan_t *p0, const lrry_pan_t *p1)
{
    int32_t a[4], b[4];
    uint32_t k;
    r->moving = p0->side != p1->side || (p1->side && (p0->g != p1->g || p0->c != p1->c));
    if (!r->moving)
        return;
    lrry_pan_mat(p0, a);
    lrry_pan_mat(p1, b);
    for (k = 0; k < 4u; k++) {
        r->on[k] = a[k] != b[k] || (k == 0u || k == 3u ? a[k] != LRRY_ONE : a[k] != 0);
        r->acc[k] = (int64_t)a[k] << CTL_LOG2;
        r->step[k] = b[k] - a[k];
    }
}

#define LRRY_Q31MAX 2147483647u
static inline uint32_t lrry_q31(uint64_t v) { return v > LRRY_Q31MAX ? LRRY_Q31MAX : (uint32_t)v; }
static inline void lrry_svf_coef(lrry_svfc_t *c, int32_t pos_q8, int32_t k)
{
    uint32_t g = lt_g(pos_q8), den, a1, a2, a3;
    den = (1u << 28) + (uint32_t)(((uint64_t)g * (uint64_t)(g + (uint32_t)k)) >> 28);
    a1 = lrry_q31(lt_recip31(den));
    a2 = lrry_q31(((uint64_t)g * a1) >> 28);
    a3 = lrry_q31(((uint64_t)g * a2) >> 28);
    c->a1 = (int32_t)a1; c->a2 = (int32_t)a2; c->a3 = (int32_t)a3;
    c->k = k >= (1 << 29) ? (int32_t)LRRY_Q31MAX : k * 4;
}
static inline int32_t lrry_svf_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int mode)
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2, out;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lt_clamp32(2 * (int64_t)v1 - s->ic1, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    s->ic2 = lt_clamp32(2 * (int64_t)v2 - s->ic2, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    switch (mode) {
    case LF_BP: out = v1; break;
    case LF_HP: out = x - LRRY_MULH(v1, c->k) * 4 - v2; break;
    case LF_NOTCH: out = x - LRRY_MULH(v1, c->k) * 4; break;
    default: out = v2;
    }
    return out >> 3;
}
#ifndef UF_KZ
#define UF_KZ (4 << 8)
#endif
static inline void lrry_fa_weights(int32_t md, int32_t uc, int32_t *cx, int32_t *cb, int32_t *cl)
{
    int32_t wb = md <= 64 ? md << 4 : ((127 - md) * 65) >> 2, wl = md < 64 ? 1024 - wb : 0, wh = md > 64 ? 1024 - wb : 0;
    int32_t gl = uc < UF_KZ ? uc : UF_KZ, gt = (UF_STEPS << 8) - uc < UF_KZ ? (UF_STEPS << 8) - uc : UF_KZ;
    *cx = (wh * gt) >> 10;
    *cb = ((((wb * gl) >> 10) * gt) >> 10) - *cx;
    *cl = ((wl * gl) >> 10) - *cx;
}
static inline int32_t lrry_fa_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int lp, int32_t wx, int32_t wb, int32_t wl)
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lt_clamp32(2 * (int64_t)v1 - s->ic1, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    s->ic2 = lt_clamp32(2 * (int64_t)v2 - s->ic2, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    if (lp)
        return v2 >> 3;
    return (int32_t)(((int64_t)wx * x + (int64_t)wb * (LRRY_MULH(v1, c->k) * 4) + (int64_t)wl * v2) >> 10) >> 3;
}
static inline void lrry_lad_coef(lrry_ladc_t *c, int32_t pos_q8, int32_t res)
{
    uint32_t g = lt_g(pos_q8);
    int32_t fg, fk;
    lt_lad_fix(pos_q8, res, &fg, &fk);
    c->G = (int32_t)lrry_q31((lrry_q31(((uint64_t)g * lt_recip31((1u << 28) + g)) >> 28) * (uint64_t)fg) >> 14);
    c->k = (int32_t)(((int64_t)(res * 16401408) * fk) >> 14);
}
static inline int32_t lrry_lad_tick(const lrry_ladc_t *c, int32_t *st, int32_t *y4, int32_t in)
{
    int32_t u = lt_softclip((in * 8 - LRRY_MULH(*y4, c->k) * 8) >> 3) * 8, x = u, y = 0;
    int i;
    for (i = 0; i < 4; i++) {
        int32_t v = LRRY_MULH(x - st[i], c->G) * 2;
        y = st[i] + v;
        st[i] = lt_clamp32((int64_t)y + v, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
        x = y;
    }
    *y4 = y;
    return lt_softclip(y >> 3);
}
static inline int32_t lrry_comb_tick(const lrry_pp_t *P, int16_t *line, int32_t *lp, uint32_t w, uint32_t D, int32_t in)
{
    uint32_t rd = w >= D ? w - D : w + LRRY_COMB_LEN - D;
    int32_t d = (int32_t)line[rd] * (1 << (LRRY_COMB_SHIFT + 3)), out;
    *lp += LRRY_MULH(d - *lp, P->comb_damp) * 2;
    out = lt_clamp32((int64_t)in + (LRRY_MULH(*lp, P->fb_comb_fb) >> 2), -2 * LRRY_FS, 2 * LRRY_FS);
    line[w] = (int16_t)lt_clamp32(out >> LRRY_COMB_SHIFT, -32768, 32767);
    return lt_softclip(out);
}

#define LK_COMB_INL static inline __attribute__((always_inline))
#define LK_CIB (4 * LRRY_FS + 2)
LK_COMB_INL int32_t lk_comb_tick(int16_t rdv, int16_t *wr, int32_t *lp, int32_t damp, int32_t fbk, int32_t in)
{
    int32_t d = (int32_t)rdv * (1 << (LRRY_COMB_SHIFT + 3)), out, w, c;
    *lp += LRRY_MULH(d - *lp, damp) * 2;
    w = in < -LK_CIB ? -LK_CIB : in > LK_CIB ? LK_CIB : in;
    out = w + (LRRY_MULH(*lp, fbk) >> 2);
    out = out < -2 * LRRY_FS ? -2 * LRRY_FS : out > 2 * LRRY_FS ? 2 * LRRY_FS : out;
    c = out >> LRRY_COMB_SHIFT;
    *wr = (int16_t)(c > 32767 ? 32767 : c);
    return lt_softclip(out);
}

LK_COMB_INL int64_t lk_comb_side(const int16_t *r, const int16_t *q, int16_t *wr, uint32_t cf, int32_t *lp, int32_t damp, int32_t fbk, int64_t fa, int64_t fs, int ramp, uint32_t run, int32_t *X)
{
    int32_t l = *lp, c1 = (int32_t)cf, c0 = 256 - (int32_t)cf, *const e = X + run;
    for (; X != e; X++, r++, q++, wr++) {
        if (ramp) {
            fa += fs;
            fbk = (int32_t)(fa >> CTL_LOG2);
        }
        *X = lk_comb_tick((int16_t)(((int32_t)*r * c0 + (int32_t)*q * c1) >> 8), wr, &l, damp, fbk, *X);
    }
    *lp = l;
    return fa;
}

#define LK_BK_A 45893412
#define LK_BK_R0 16
#define LK_BK(lp, a, t) ((lp) += LRRY_MULH((t) - (lp), (a)) * 2)
#define LK_BK_DONE(lp) do { if ((lp) > -64 && (lp) < 64) (lp) = 0; } while (0)
static inline int32_t lk_bk_a(uint32_t g_q28)
{
    return g_q28 < (uint32_t)(LK_BK_A >> 2) ? (int32_t)(g_q28 << 2) : LK_BK_A;
}

static inline int32_t lrry_dirt_shape(int ty, int32_t v, int bits)
{
    switch (ty) {
    case LD_SOFT: return lt_softclip(v);
    case LD_HARD: return lt_clamp32(v, -24000 * 256, 24000 * 256);
    case LD_FOLD: {
        int32_t u = (int32_t)(((uint32_t)(v + 16384 * 256)) & 0xFFFFFFu) - 32768 * 256;
        u = 16384 * 256 - (u < 0 ? -u : u);
        return u + (u >> 1);
    }
    case LD_FUZZ: return v > 0 ? (v > 20000 * 256 ? 20000 * 256 : v) : lt_softclip(v) >> 1;
    case LD_CRUSH: {
        int32_t q, sh;
        if (bits >= 24)
            return v;
        if (bits < 1)
            bits = 1;
        sh = 24 - bits;
        q = v >= 0 ? (v + ((1 << sh) >> 1)) >> sh : -((-v + ((1 << sh) >> 1)) >> sh);
        return lt_clamp32((int64_t)q * (1 << sh), -LRRY_FS, LRRY_FS);
    }
    default: return v;
    }
}
static inline int32_t lrry_drive_in(int32_t x)
{
    return x > 4 * LRRY_FS - 1 ? 4 * LRRY_FS - 1 : x < -4 * LRRY_FS + 1 ? -4 * LRRY_FS + 1 : x;
}
static inline int32_t lrry_drive_mul(int32_t x, int32_t gq24)
{
    return lt_clamp32(MUL_Q24(lrry_drive_in(x), gq24), -4 * LRRY_FS, 4 * LRRY_FS);
}
static inline int32_t lrry_fold_F(int32_t x)
{
    int32_t u = (int32_t)(((uint32_t)(x + 16384)) & 0xFFFFu) - 32768;
    return 16384 * u - ((u * (u < 0 ? -u : u)) >> 1);
}
static inline int32_t lrry_fold_aa(int32_t v, int32_t *s, int32_t *p, int32_t ch)
{
    int32_t x = v >> 8, F = lrry_fold_F(x), x0 = s[0], d = x - x0, y;
    if (!(*p & ch)) {
        y = lrry_dirt_shape(LD_FOLD, v, 24);
    } else if (d > 1 || d < -1) {
        y = (F - s[1]) / d;
        y = (y + (y >> 1)) * 256;
    } else {
        y = lrry_dirt_shape(LD_FOLD, (x + x0) * 128, 24);
    }
    s[0] = x;
    s[1] = F;
    *p |= ch;
    return y;
}
static inline void lrry_dirt_pair(int ty, int32_t gq24, int bits, int32_t *l, int32_t *r)
{
    *l = lrry_dirt_shape(ty, lrry_drive_mul(*l, gq24), bits);
    *r = lrry_dirt_shape(ty, lrry_drive_mul(*r, gq24), bits);
}

static inline int32_t lrry_res(int64_t x)
{
    const int64_t lim = (int64_t)(LRRY_BLEP_M / 2) << 24;
    int64_t u;
    uint32_t idx, fr;
    int32_t v;
    if (x >= lim || x <= -lim)
        return 0;
    u = x + lim;
    idx = (uint32_t)(u >> 16);
    fr = (uint32_t)(u & 0xFFFF);
    v = LT_BLEP[idx] + (int32_t)(((int64_t)(LT_BLEP[idx + 1u] - LT_BLEP[idx]) * fr) >> 16);
    return x >= 0 ? v - (1 << 24) : v;
}
static inline int32_t lrry_blep(uint32_t p, uint32_t inc, uint64_t inv)
{
    uint32_t w = (uint32_t)(LRRY_BLEP_M / 2) * inc;
    if (inc > (1u << 29))
        return 0;
    if (p < w)
        return lrry_res((int64_t)(((uint64_t)p * inv) >> 32));
    if (p > (uint32_t)(0u - w))
        return lrry_res(-(int64_t)(((uint64_t)(0u - p) * inv) >> 32));
    return 0;
}
static inline int32_t lrry_saw(uint32_t p, uint32_t inc, uint64_t inv) { return (int32_t)(p + 0x80000000u) / 256 - lrry_blep(p, inc, inv); }
static inline int32_t lrry_pulse(uint32_t p, uint32_t inc, uint64_t inv, uint32_t pw) { return (p < pw ? LRRY_FS - 1 : -LRRY_FS) + lrry_blep(p, inc, inv) - lrry_blep(p - pw, inc, inv); }
static inline int32_t lrry_subw(uint32_t w, uint32_t p, uint32_t inc, uint64_t inv)
{
    if (w == 1u) { int32_t x = (int32_t)(p + 0x40000000u); x = x < 0 ? ~x : x; return (x >> 7) - LRRY_FS + 1; }
    if (w == 2u)
        return lrry_pulse(p + 0x80000000u, inc, inv, 0x80000000u);
    if (w == 3u)
        return (int32_t)(((int64_t)lrry_pulse(p + 0x40000000u, inc, inv, 0x40000000u) * 2) / 3) + LRRY_FS / 3;
    return lt_sin(p);
}
static inline int32_t lrry_tri(uint32_t p) { int32_t x = (int32_t)(p + 0x40000000u); x = x < 0 ? ~x : x; return (x >> 7) - LRRY_FS + 1; }

static inline void lrry_state_clear(lrry_vs_t *s, uint32_t note)
{
    typedef uint32_t __attribute__((may_alias)) word_t;
    uint32_t i;
    word_t *b = (word_t *)s;
    _Static_assert(sizeof(lrry_vs_t) % 4 == 0, "lrry_state_clear clears words");
    for (i = 0; i < sizeof *s / 4u; i++)
        b[i] = 0;
    s->nst = 0x9E3779B9u * (note + 1u);
}

#define NZ_LEAK(b, L) ((b) - (((b) * (L) + 32767) >> 15))
static inline int32_t lrry_nz_color(lrry_vs_t *V, int32_t nzv, uint32_t type)
{
    int32_t w = nzv >> 8, y;
    if (type == 1u) {
        V->nz_b[0] = NZ_LEAK(V->nz_b[0], 78) + ((w * 3245) >> 15);
        V->nz_b[1] = NZ_LEAK(V->nz_b[1], 1213) + ((w * 9716) >> 15);
        V->nz_b[2] = NZ_LEAK(V->nz_b[2], 14090) + ((w * 17247) >> 14);
        y = (V->nz_b[0] + V->nz_b[1] + V->nz_b[2] + ((w * 6055) >> 15)) >> 2;
        y += (y * 88) >> 8;
    } else {
        V->nz_b[3] = NZ_LEAK(V->nz_b[3], 188) + ((w * 3480) >> 15);
        y = V->nz_b[3];
    }
    return y << 8;
}
static inline uint32_t lrry_xs(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }

#define LK_INL static inline __attribute__((always_inline))

typedef struct { uint32_t inc, w, w1, wm; uint64_t inv; } lrry_bl_t;
LK_INL void lrry_bl_set(lrry_bl_t *b, uint32_t inc, uint64_t inv)
{
    b->inc = inc;
    b->inv = inv;
    if (inc > (1u << 29)) {
        b->w = 0;
        b->w1 = 0;
        b->wm = 0;
    } else {
        b->w = (uint32_t)(LRRY_BLEP_M / 2) * inc;
        b->w1 = b->w - 1u;
        b->wm = b->w ? 2u * b->w - 1u : 0xFFFFFFFFu;
    }
}
LK_INL int32_t lrry_blep_b(uint32_t p, const lrry_bl_t *b)
{
    if ((uint32_t)(p + b->w1) < b->wm) {
        if (p < b->w)
            return lrry_res((int64_t)(((uint64_t)p * b->inv) >> 32));
        return lrry_res(-(int64_t)(((uint64_t)(0u - p) * b->inv) >> 32));
    }
    return 0;
}
LK_INL int32_t lrry_saw_b(uint32_t p, const lrry_bl_t *b) { return (int32_t)(p + 0x80000000u) / 256 - lrry_blep_b(p, b); }

LK_INL void lrry_osc_saw(uint32_t *ph, const lrry_bl_t *b, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, i;
    for (i = 0; i < n; i++) {
        o[i] = MUL_Q28(lrry_saw_b(p, b), LRRY_MGQ[LM_SAW]);
        p += b->inc;
    }
    *ph = p;
}
LK_INL void lrry_osc_tri(uint32_t *ph, uint32_t inc, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, i;
    for (i = 0; i < n; i++) {
        o[i] = MUL_Q28(lrry_tri(p), LRRY_MGQ[LM_TRI]);
        p += inc;
    }
    *ph = p;
}
LK_INL void lrry_osc_sine(uint32_t *ph, uint32_t inc, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, i;
    for (i = 0; i < n; i++) {
        o[i] = MUL_Q28(lt_sin(p), LRRY_MGQ[LM_SINE]);
        p += inc;
    }
    *ph = p;
}
LK_INL void lrry_osc_pulse(uint32_t *ph, const lrry_bl_t *b, uint32_t pw, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, i;
    for (i = 0; i < n; i++) {
        o[i] = MUL_Q28((p < pw ? LRRY_FS - 1 : -LRRY_FS) + lrry_blep_b(p, b) - lrry_blep_b(p - pw, b), LRRY_MGQ[LM_PULSE]);
        p += b->inc;
    }
    *ph = p;
}
LK_INL void lrry_osc_sync(uint32_t *ph, uint32_t *ph2, uint32_t inc, const lrry_bl_t *bs, uint32_t ratio, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, s2 = *ph2, i;
    for (i = 0; i < n; i++) {
        uint32_t sp = s2, pn = p + inc;
        int32_t y = lrry_saw_b(sp, bs);
        if (pn < p)
            s2 = (uint32_t)(((uint64_t)pn * ratio) >> 16);
        else
            s2 = sp + bs->inc;
        o[i] = MUL_Q28(y, LRRY_MGQ[LM_SYNC]);
        p = pn;
    }
    *ph = p;
    *ph2 = s2;
}
LK_INL void lrry_osc_fm(uint32_t *ph, uint32_t *ph2, uint32_t inc, uint32_t sinc, int64_t fmidx, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, s2 = *ph2, i;
    for (i = 0; i < n; i++) {
        int32_t mod = lt_sin(s2);
        uint32_t pp = p + (uint32_t)(((int64_t)mod * fmidx) >> 23);
        o[i] = MUL_Q28(lt_sin(pp), LRRY_MGQ[LM_FM]);
        s2 += sinc;
        p += inc;
    }
    *ph = p;
    *ph2 = s2;
}
LK_INL void lrry_osc_fold(uint32_t *ph, uint32_t inc, int32_t fold, uint32_t n, int32_t *o)
{
    uint32_t p = *ph, i;
    for (i = 0; i < n; i++) {
        int32_t y = lrry_dirt_shape(LD_FOLD, MUL_Q24(lrry_tri(p), fold), 24);
        y = lt_clamp32(y, -LRRY_FS, LRRY_FS);
        o[i] = MUL_Q28(y, LRRY_MGQ[LM_FOLD]);
        p += inc;
    }
    *ph = p;
}
LK_INL void lrry_osc_super(const lrry_pp_t *P, lrry_vs_t *V, uint32_t s, const uint32_t *sinc, const uint64_t *sinv, uint32_t n, int32_t *oL, int32_t *oR)
{
    int32_t accL[CTL], accR[CTL];
    uint32_t i, k, nk = P->sup_n[s];
    int32_t invsq = LT_INVSQ[nk];
    if (!nk)
        for (i = 0; i < n; i++)
            accL[i] = accR[i] = 0;
    for (k = 0; k + 1u < nk; k += 2u) {
        lrry_bl_t b0, b1;
        uint32_t p0 = V->sup_ph[s][k], p1 = V->sup_ph[s][k + 1u];
        int32_t pl0 = P->sup_pl[s][k] * 4, pr0 = P->sup_pr[s][k] * 4, pl1 = P->sup_pl[s][k + 1u] * 4, pr1 = P->sup_pr[s][k + 1u] * 4;
        lrry_bl_set(&b0, sinc[k], sinv[k]);
        lrry_bl_set(&b1, sinc[k + 1u], sinv[k + 1u]);
        if (k)
            for (i = 0; i < n; i++) {
                int32_t w0 = lrry_saw_b(p0, &b0), w1 = lrry_saw_b(p1, &b1);
                p0 += b0.inc;
                p1 += b1.inc;
                accL[i] += LRRY_MULH(w0, pl0) + LRRY_MULH(w1, pl1);
                accR[i] += LRRY_MULH(w0, pr0) + LRRY_MULH(w1, pr1);
            }
        else
            for (i = 0; i < n; i++) {
                int32_t w0 = lrry_saw_b(p0, &b0), w1 = lrry_saw_b(p1, &b1);
                p0 += b0.inc;
                p1 += b1.inc;
                accL[i] = LRRY_MULH(w0, pl0) + LRRY_MULH(w1, pl1);
                accR[i] = LRRY_MULH(w0, pr0) + LRRY_MULH(w1, pr1);
            }
        V->sup_ph[s][k] = p0;
        V->sup_ph[s][k + 1u] = p1;
    }
    if (k < nk) {
        lrry_bl_t b;
        uint32_t p = V->sup_ph[s][k];
        int32_t pl = P->sup_pl[s][k] * 4, pr = P->sup_pr[s][k] * 4;
        lrry_bl_set(&b, sinc[k], sinv[k]);
        if (k)
            for (i = 0; i < n; i++) {
                int32_t w = lrry_saw_b(p, &b);
                p += b.inc;
                accL[i] += LRRY_MULH(w, pl);
                accR[i] += LRRY_MULH(w, pr);
            }
        else
            for (i = 0; i < n; i++) {
                int32_t w = lrry_saw_b(p, &b);
                p += b.inc;
                accL[i] = LRRY_MULH(w, pl);
                accR[i] = LRRY_MULH(w, pr);
            }
        V->sup_ph[s][k] = p;
    }
    for (i = 0; i < n; i++) {
        oR[i] = MUL_Q28(MUL_Q28(accR[i] * 4, invsq), LRRY_MGQ[LM_SUPER]);
        oL[i] = MUL_Q28(MUL_Q28(accL[i] * 4, invsq), LRRY_MGQ[LM_SUPER]);
    }
}

LK_INL void lrry_bus_add(int32_t *d, const int32_t *src, int64_t acc, int32_t step, uint32_t n, int has)
{
    uint32_t i;
    if (!step) {
        int32_t g = (int32_t)(acc >> CTL_LOG2);
        if (has)
            for (i = 0; i < n; i++)
                d[i] += MUL_Q28(src[i], g);
        else
            for (i = 0; i < n; i++)
                d[i] = MUL_Q28(src[i], g);
        return;
    }
    if (has)
        for (i = 0; i < n; i++) {
            acc += step;
            d[i] += MUL_Q28(src[i], (int32_t)(acc >> CTL_LOG2));
        }
    else
        for (i = 0; i < n; i++) {
            acc += step;
            d[i] = MUL_Q28(src[i], (int32_t)(acc >> CTL_LOG2));
        }
}

LK_INL void lrry_bus_pair(int32_t *dL, int32_t *dR, const int32_t *src, int32_t g0, int32_t step, uint32_t n, int has)
{
    uint32_t i;
    int64_t acc = (int64_t)g0 << CTL_LOG2;
    if (!step) {
        if (has)
            for (i = 0; i < n; i++) {
                int32_t v = MUL_Q28(src[i], g0);
                dL[i] += v;
                dR[i] += v;
            }
        else
            for (i = 0; i < n; i++) {
                int32_t v = MUL_Q28(src[i], g0);
                dL[i] = v;
                dR[i] = v;
            }
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t v;
        acc += step;
        v = MUL_Q28(src[i], (int32_t)(acc >> CTL_LOG2));
        if (has) {
            dL[i] += v;
            dR[i] += v;
        } else {
            dL[i] = v;
            dR[i] = v;
        }
    }
}
LK_INL void lrry_pan_pass(const lrry_pr_t *r, const lrry_pan_t *p1, int32_t *L, int32_t *R, uint32_t n)
{
    uint32_t i;
    if (!r->moving) {
        int32_t g = p1->g, c = p1->c, *F, *N;
        if (!p1->side)
            return;
        F = p1->side > 0 ? L : R, N = p1->side > 0 ? R : L;
        for (i = 0; i < n; i++) {
            F[i] = MUL_Q28(F[i], g);
            N[i] = MUL_Q28(N[i], c);
        }
        return;
    }
    {
        int64_t a0 = r->acc[0], a1 = r->acc[1], a2 = r->acc[2], a3 = r->acc[3];
        for (i = 0; i < n; i++) {
            int32_t l = L[i], rr = R[i], ol = l, or_ = rr;
            a0 += r->step[0], a1 += r->step[1], a2 += r->step[2], a3 += r->step[3];
            if (r->on[0])
                ol = MUL_Q28(l, (int32_t)(a0 >> CTL_LOG2));
            if (r->on[1])
                ol += MUL_Q28(rr, (int32_t)(a1 >> CTL_LOG2));
            if (r->on[3])
                or_ = MUL_Q28(rr, (int32_t)(a3 >> CTL_LOG2));
            if (r->on[2])
                or_ += MUL_Q28(l, (int32_t)(a2 >> CTL_LOG2));
            L[i] = ol, R[i] = or_;
        }
    }
}

#define LK_STB (8 * 8 * LRRY_FS)
LK_INL int32_t lk_stc(int32_t v, int32_t ic)
{
    int32_t w = v < -LK_STB ? -LK_STB : v > LK_STB ? LK_STB : v, t = 2 * w - ic;
    return t < -LK_STB ? -LK_STB : t > LK_STB ? LK_STB : t;
}
LK_INL int32_t lk_fa_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int lp, int32_t wx, int32_t wb, int32_t wl)
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lk_stc(v1, s->ic1);
    s->ic2 = lk_stc(v2, s->ic2);
    if (lp)
        return v2 >> 3;
    return (int32_t)(((int64_t)wx * x + (int64_t)wb * (LRRY_MULH(v1, c->k) * 4) + (int64_t)wl * v2) >> 10) >> 3;
}
LK_INL int32_t lk_svf_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int mode)
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2, out;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lk_stc(v1, s->ic1);
    s->ic2 = lk_stc(v2, s->ic2);
    switch (mode) {
    case LF_BP: out = v1; break;
    case LF_HP: out = x - LRRY_MULH(v1, c->k) * 4 - v2; break;
    case LF_NOTCH: out = x - LRRY_MULH(v1, c->k) * 4; break;
    default: out = v2;
    }
    return out >> 3;
}
LK_INL int32_t lk_lad_stage(int32_t *st, int32_t x, int32_t G)
{
    int32_t v = LRRY_MULH(x - *st, G) * 2, y = *st + v, t = y + v;
    *st = t < -LK_STB ? -LK_STB : t > LK_STB ? LK_STB : t;
    return y;
}
LK_INL int32_t lk_lad_tick(const lrry_ladc_t *c, int32_t *st, int32_t *y4, int32_t in)
{
    int32_t u = lt_softclip((in * 8 - LRRY_MULH(*y4, c->k) * 8) >> 3) * 8, y;
    y = lk_lad_stage(&st[0], u, c->G);
    y = lk_lad_stage(&st[1], y, c->G);
    y = lk_lad_stage(&st[2], y, c->G);
    y = lk_lad_stage(&st[3], y, c->G);
    *y4 = y;
    return lt_softclip(y >> 3);
}
#define LK_OUT(t) ((uint32_t)(t) + (uint32_t)LK_STB)
#define LK_IN(o) (((o) >> 30) == 0u)
enum { LK_LP, LK_BP, LK_HP, LK_NOTCH, LK_NX, LK_MODE, LK_RAMP };
LK_INL void lk_svf_side(const lrry_svfc_t *c, lrry_svfs_t *s, int kind, int32_t fax, int32_t fab, int32_t fal, int32_t fdx, int32_t fdb, int32_t fdl, uint32_t n, int32_t *X)
{
    const int32_t a1 = c->a1, a2 = c->a2, a3 = c->a3, ck = c->k;
    int32_t i1 = s->ic1, i2 = s->ic2, *const e = X + n;
    int32_t wx = fax >> 5, wb = fab >> 5, wl = fal >> 5;
    for (; X != e; X++) {
        int32_t x = *X * 8, v3 = x - i2, v1, v2, t1, t2, out;
        v1 = (LRRY_MULH(a1, i1) + LRRY_MULH(a2, v3)) * 2;
        v2 = i2 + (LRRY_MULH(a2, i1) + LRRY_MULH(a3, v3)) * 2;
        t1 = (int32_t)(2u * (uint32_t)v1 - (uint32_t)i1);
        t2 = (int32_t)(2u * (uint32_t)v2 - (uint32_t)i2);
        if (__builtin_expect(!LK_IN(LK_OUT(x) | LK_OUT(t1) | LK_OUT(t2)), 0))
            break;
        i1 = t1;
        i2 = t2;
        if (kind == LK_RAMP) {
            fax += fdx; fab += fdb; fal += fdl;
            wx = fax >> 5; wb = fab >> 5; wl = fal >> 5;
        }
        switch (kind) {
        case LK_LP: out = v2; break;
        case LK_BP: out = v1; break;
        case LK_HP: out = x - LRRY_MULH(v1, ck) * 4 - v2; break;
        case LK_NOTCH: out = x - LRRY_MULH(v1, ck) * 4; break;
        case LK_NX: out = (int32_t)(((int64_t)wb * (LRRY_MULH(v1, ck) * 4) + (int64_t)wl * v2) >> 10); break;
        default: out = (int32_t)(((int64_t)wx * x + (int64_t)wb * (LRRY_MULH(v1, ck) * 4) + (int64_t)wl * v2) >> 10);
        }
        *X = out >> 3;
    }
    s->ic1 = i1;
    s->ic2 = i2;
    for (; X != e; X++) {
        if (kind == LK_RAMP) {
            fax += fdx; fab += fdb; fal += fdl;
            wx = fax >> 5; wb = fab >> 5; wl = fal >> 5;
        }
        *X = kind == LK_LP ? lk_fa_tick(c, s, *X, 1, 0, 0, 0) : kind >= LK_NX ? lk_fa_tick(c, s, *X, 0, wx, wb, wl) : lk_svf_tick(c, s, *X, kind == LK_BP ? LF_BP : kind == LK_HP ? LF_HP : LF_NOTCH);
    }
}
LK_INL void lrry_fa_pass(const lrry_svfc_t *c, lrry_svfs_t *sL, lrry_svfs_t *sR, int lp, int32_t fax, int32_t fab, int32_t fal, int32_t fdx, int32_t fdb, int32_t fdl, uint32_t n, int32_t *L, int32_t *R)
{
    uint32_t d;
    for (d = 0; d < 2u; d++) {
        lrry_svfs_t *s = d ? sR : sL;
        int32_t *X = d ? R : L;
        if (lp)
            lk_svf_side(c, s, LK_LP, 0, 0, 0, 0, 0, 0, n, X);
        else if (fdx | fdb | fdl)
            lk_svf_side(c, s, LK_RAMP, fax, fab, fal, fdx, fdb, fdl, n, X);
        else if (fax >> 5)
            lk_svf_side(c, s, LK_MODE, fax, fab, fal, 0, 0, 0, n, X);
        else
            lk_svf_side(c, s, LK_NX, fax, fab, fal, 0, 0, 0, n, X);
    }
}
LK_INL void lrry_fb_svf(const lrry_svfc_t *c, lrry_svfs_t *sL, lrry_svfs_t *sR, int mode, uint32_t n, int32_t *L, int32_t *R)
{
    uint32_t d;
    for (d = 0; d < 2u; d++) {
        lrry_svfs_t *s = d ? sR : sL;
        int32_t *X = d ? R : L;
        switch (mode) {
        case LF_BP: lk_svf_side(c, s, LK_BP, 0, 0, 0, 0, 0, 0, n, X); break;
        case LF_HP: lk_svf_side(c, s, LK_HP, 0, 0, 0, 0, 0, 0, n, X); break;
        case LF_NOTCH: lk_svf_side(c, s, LK_NOTCH, 0, 0, 0, 0, 0, 0, n, X); break;
        default: lk_svf_side(c, s, LK_LP, 0, 0, 0, 0, 0, 0, n, X); break;
        }
    }
}
LK_INL void lk_lad_side(const lrry_ladc_t *c, int32_t *st, int32_t *y4, int bk, int32_t *bs, int32_t ba, int32_t amt, uint32_t n, int32_t *X)
{
    const int32_t G = c->G, ck = c->k;
    int32_t s0 = st[0], s1 = st[1], s2 = st[2], s3 = st[3], yl = *y4, bl = bk ? *bs : 0, *const e = X + n;
    for (; X != e; X++) {
        int32_t in = *X, y, v, t0, t1, t2, t3;
        y = lt_softclip((in * 8 - LRRY_MULH(yl, ck) * 8) >> 3) * 8;
        v = LRRY_MULH(y - s0, G) * 2; y = s0 + v; t0 = y + v;
        v = LRRY_MULH(y - s1, G) * 2; y = s1 + v; t1 = y + v;
        v = LRRY_MULH(y - s2, G) * 2; y = s2 + v; t2 = y + v;
        v = LRRY_MULH(y - s3, G) * 2; y = s3 + v; t3 = y + v;
        if (__builtin_expect(!LK_IN(LK_OUT(t0) | LK_OUT(t1) | LK_OUT(t2) | LK_OUT(t3)), 0))
            break;
        s0 = t0; s1 = t1; s2 = t2; s3 = t3;
        yl = y;
        y = lt_softclip(y >> 3);
        if (bk) {
            LK_BK(bl, ba, LRRY_MULH(in - y, amt) * 2);
            y += bl;
        }
        *X = y;
    }
    st[0] = s0; st[1] = s1; st[2] = s2; st[3] = s3;
    *y4 = yl;
    for (; X != e; X++) {
        int32_t in = *X, y = lk_lad_tick(c, st, y4, in);
        if (bk) {
            LK_BK(bl, ba, LRRY_MULH(in - y, amt) * 2);
            y += bl;
        }
        *X = y;
    }
    if (bk)
        *bs = bl;
}
#define LRRY_DCB_SH 9
LK_INL void lrry_dcb_tick(int32_t *st, int32_t *x)
{
    int32_t e = *x - st[0] + st[1], d = e >> LRRY_DCB_SH;
    st[1] = e - (d << LRRY_DCB_SH);
    st[0] += d;
    *x -= st[0];
}
LK_INL void lrry_dcb_pass(int32_t *st, uint32_t n, int32_t *L, int32_t *R)
{
    int32_t dl = st[0], el = st[1], dr = st[2], er = st[3];
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t e = L[i] - dl + el, d = e >> LRRY_DCB_SH;
        el = e - (d << LRRY_DCB_SH); dl += d; L[i] -= dl;
        e = R[i] - dr + er; d = e >> LRRY_DCB_SH;
        er = e - (d << LRRY_DCB_SH); dr += d; R[i] -= dr;
    }
    st[0] = dl; st[1] = el; st[2] = dr; st[3] = er;
}
LK_INL void lrry_dirt_pass(int ty, int32_t gq24, int bits, int32_t lvl, uint32_t n, int32_t *L, int32_t *R, int32_t *fo)
{
    uint32_t i;
    int32_t bl = fo[5], br = fo[6], bon = fo[7];
    const int bk = ty == LD_FOLD && (bon | bl | br);
    for (i = 0; i < n; i++) {
        int32_t l, r;
        if (ty == LD_FOLD) {
            l = lrry_fold_aa(lrry_drive_mul(L[i], gq24), fo, fo + 4, 1);
            r = lrry_fold_aa(lrry_drive_mul(R[i], gq24), fo + 2, fo + 4, 2);
            if (bk) {
                LK_BK(bl, LK_BK_A, bon ? L[i] - l : 0);
                LK_BK(br, LK_BK_A, bon ? R[i] - r : 0);
                l += bl;
                r += br;
            }
        } else if (ty == LD_SOFT || ty == LD_HARD || ty == LD_FUZZ) {
            l = lrry_dirt_shape(ty, MUL_Q24(lrry_drive_in(L[i]), gq24), bits);
            r = lrry_dirt_shape(ty, MUL_Q24(lrry_drive_in(R[i]), gq24), bits);
        } else {
            l = lrry_dirt_shape(ty, lrry_drive_mul(L[i], gq24), bits);
            r = lrry_dirt_shape(ty, lrry_drive_mul(R[i], gq24), bits);
        }
        L[i] = MUL_Q28(l, lvl);
        R[i] = MUL_Q28(r, lvl);
    }
    if (bk) {
        if (!bon) {
            LK_BK_DONE(bl);
            LK_BK_DONE(br);
        }
        fo[5] = bl;
        fo[6] = br;
    }
}
LK_INL void lrry_dirt_ramp_t(int ty, int32_t g0, int32_t g1, int bits, int32_t v0, int32_t v1, uint32_t n, int32_t *L, int32_t *R, int32_t *fo)
{
    int64_t ga = (int64_t)g0 << CTL_LOG2, va = (int64_t)v0 << CTL_LOG2;
    int32_t gs = g1 - g0, vs = v1 - v0;
    uint32_t i;
    int32_t bl = fo[5], br = fo[6], bon = fo[7];
    const int bk = ty == LD_FOLD && (bon | bl | br);
    for (i = 0; i < n; i++) {
        int32_t g, v, l, r;
        ga += gs; va += vs;
        g = (int32_t)(ga >> CTL_LOG2); v = (int32_t)(va >> CTL_LOG2);
        if (ty == LD_FOLD) {
            l = lrry_fold_aa(lrry_drive_mul(L[i], g), fo, fo + 4, 1);
            r = lrry_fold_aa(lrry_drive_mul(R[i], g), fo + 2, fo + 4, 2);
            if (bk) {
                LK_BK(bl, LK_BK_A, bon ? L[i] - l : 0);
                LK_BK(br, LK_BK_A, bon ? R[i] - r : 0);
                l += bl;
                r += br;
            }
        } else if (ty == LD_SOFT || ty == LD_HARD || ty == LD_FUZZ) {
            l = lrry_dirt_shape(ty, MUL_Q24(lrry_drive_in(L[i]), g), bits);
            r = lrry_dirt_shape(ty, MUL_Q24(lrry_drive_in(R[i]), g), bits);
        } else {
            l = lrry_dirt_shape(ty, lrry_drive_mul(L[i], g), bits);
            r = lrry_dirt_shape(ty, lrry_drive_mul(R[i], g), bits);
        }
        L[i] = MUL_Q28(l, v);
        R[i] = MUL_Q28(r, v);
    }
    if (bk) {
        if (!bon) {
            LK_BK_DONE(bl);
            LK_BK_DONE(br);
        }
        fo[5] = bl;
        fo[6] = br;
    }
}
static __attribute__((noinline)) void lrry_dirt_ramp(int ty, int32_t g0, int32_t g1, int bits, int32_t v0, int32_t v1, uint32_t n, int32_t *L, int32_t *R, int32_t *fo)
{
    switch (ty) {
    case LD_SOFT: lrry_dirt_ramp_t(LD_SOFT, g0, g1, bits, v0, v1, n, L, R, fo); break;
    case LD_HARD: lrry_dirt_ramp_t(LD_HARD, g0, g1, bits, v0, v1, n, L, R, fo); break;
    case LD_FOLD: lrry_dirt_ramp_t(LD_FOLD, g0, g1, bits, v0, v1, n, L, R, fo); break;
    case LD_FUZZ: lrry_dirt_ramp_t(LD_FUZZ, g0, g1, bits, v0, v1, n, L, R, fo); break;
    case LD_CRUSH: lrry_dirt_ramp_t(LD_CRUSH, g0, g1, bits, v0, v1, n, L, R, fo); break;
    default: lrry_dirt_ramp_t(0, g0, g1, bits, v0, v1, n, L, R, fo); break;
    }
}
static inline void lrry_dirt_unit(int ty, int32_t gq24, int bits, int32_t lvl, uint32_t n, int32_t *L, int32_t *R, int32_t *fo)
{
    switch (ty) {
    case LD_SOFT: lrry_dirt_pass(LD_SOFT, gq24, bits, lvl, n, L, R, fo); break;
    case LD_HARD: lrry_dirt_pass(LD_HARD, gq24, bits, lvl, n, L, R, fo); break;
    case LD_FOLD: lrry_dirt_pass(LD_FOLD, gq24, bits, lvl, n, L, R, fo); break;
    case LD_FUZZ: lrry_dirt_pass(LD_FUZZ, gq24, bits, lvl, n, L, R, fo); break;
    case LD_CRUSH: lrry_dirt_pass(LD_CRUSH, gq24, bits, lvl, n, L, R, fo); break;
    default: lrry_dirt_pass(0, gq24, bits, lvl, n, L, R, fo); break;
    }
}

LK_INL uint64_t lk_inv(lrry_vs_t *V, uint32_t slot, uint32_t x)
{
    if (V->ik[slot] != x) {
        LRRY_VP_MISS(V, b_im);
        V->iv[slot] = lt_inv56(x);
        V->ik[slot] = x;
    }
    return V->iv[slot];
}

static __attribute__((noinline)) void lrry_sub_pass(const lrry_pp_t *P, lrry_vs_t *V, int32_t sub_g, uint32_t incs, uint64_t sub_inv, int32_t sub_on, int64_t *sacc, const int32_t *sstep, uint32_t n, int32_t *aL, int32_t *aR, int32_t *bL, int32_t *bR)
{
    int32_t ga = V->sub_bp[0], gb = V->sub_bp[1], gc = V->sub_bp[2];
    const int32_t da = (P->sub_ab[0] - ga) >> CTL_LOG2, db = (P->sub_ab[1] - gb) >> CTL_LOG2, dc = (P->sub_c - gc) >> CTL_LOG2;
    const int32_t c_on = (P->sub_c | gc) != 0, two = (P->sub_ab[1] | gb) != 0 || c_on;
    V->sub_bp[0] = P->sub_ab[0]; V->sub_bp[1] = P->sub_ab[1]; V->sub_bp[2] = P->sub_c;
    int32_t *cL = V->dry[0], *cR = V->dry[1];
    uint32_t ph = V->sub_ph, i;
    int32_t v, gr[CTL];
    {
        int64_t ga = (int64_t)V->sub_lv << CTL_LOG2;
        int32_t gs = sub_g - V->sub_lv;
        for (i = 0; i < n; i++) {
            ga += gs;
            gr[i] = gs ? (int32_t)(ga >> CTL_LOG2) : sub_g;
        }
        V->sub_lv = sub_g;
    }
    int64_t acc0 = sacc[0], acc1 = sacc[1];
    int32_t st0 = sstep[0], st1 = sstep[1];
    lrry_bl_t bb;
    if (P->sub_wave >= 2u)
        lrry_bl_set(&bb, incs, sub_inv);
    else
        bb.inc = bb.w = bb.w1 = bb.wm = 0, bb.inv = 0;
#define LK_SUB_LOOP(WAVE_EXPR) \
    if (sub_on) \
        for (i = 0; i < n; i++) { \
            v = (WAVE_EXPR); \
            v = MUL_Q28(MUL_Q28(v, gr[i]), LRRY_SGQ); \
            ph += incs; \
            acc0 += st0; \
            acc1 += st1; \
            { int32_t sl = MUL_Q28(v, (int32_t)(acc0 >> CTL_LOG2)), sr = MUL_Q28(v, (int32_t)(acc1 >> CTL_LOG2)); \
              if (two) { ga += da; gb += db; gc += dc; aL[i] += MUL_Q28(sl, ga); aR[i] += MUL_Q28(sr, ga); bL[i] += MUL_Q28(sl, gb); bR[i] += MUL_Q28(sr, gb); \
                         if (c_on) { cL[i] = MUL_Q28(sl, gc); cR[i] = MUL_Q28(sr, gc); } } \
              else { aL[i] += sl; aR[i] += sr; } } \
        } \
    else \
        for (i = 0; i < n; i++) { \
            v = (WAVE_EXPR); \
            v = MUL_Q28(MUL_Q28(v, gr[i]), LRRY_SGQ); \
            ph += incs; \
            if (two) { ga += da; gb += db; gc += dc; int32_t va = MUL_Q28(v, ga), vb = MUL_Q28(v, gb); aL[i] += va; aR[i] += va; bL[i] += vb; bR[i] += vb; \
                       if (c_on) cL[i] = cR[i] = MUL_Q28(v, gc); } \
            else { aL[i] += v; aR[i] += v; } \
        }
#define LK_PULSEB(p, pw) (((p) < (pw) ? LRRY_FS - 1 : -LRRY_FS) + lrry_blep_b((p), &bb) - lrry_blep_b((p) - (pw), &bb))
    switch (P->sub_wave) {
    case 1: LK_SUB_LOOP(lrry_tri(ph)) break;
    case 2: LK_SUB_LOOP(LK_PULSEB(ph + 0x80000000u, 0x80000000u)) break;
    case 3: LK_SUB_LOOP((int32_t)(((int32_t)LK_PULSEB(ph + 0x40000000u, 0x40000000u) * 2) / 3) + LRRY_FS / 3) break;
    default: LK_SUB_LOOP(lt_sin(ph))
    }
    sacc[0] = acc0; sacc[1] = acc1;
    V->sub_ph = ph;
}
static __attribute__((noinline)) void lrry_voice(const lrry_pp_t *P, const lrry_vc_t *C, lrry_vs_t *V, const vmod_t *m, int32_t *outL, int32_t *outR, uint32_t n)
{
    uint32_t i, s, k;
    uint64_t inv[2], sl_inv[2], sup_inv[2][LRRY_SUPMAX], sub_inv = 0;
    uint32_t sup_inc[2][LRRY_SUPMAX], slave_inc[2];
    lrry_svfc_t ca, cb;
    lrry_ladc_t lc;
    int32_t fcx = 0, fcb = 0, fcl = 1024, fax = 0, fab = 0, fal = 0, fdx = 0, fdb = 0, fdl = 0, ffd = 0, fxg = 32;
    int flp = 1, frun2 = 0;
    int fa_on = C->pos_a >= 0, fb_on = P->fb_kind != LB_OFF && C->pos_b >= 0 && (P->fb_kind != LB_COMB || C->comb_d > 0);
    int fa_x = 0;
    if (V->sub_gp_ok) {
        if (fa_on && !V->fa_t)
            fa_x = 1;
        else if (!fa_on && V->fa_t) {
            fa_on = 1;
            fa_x = -1;
        }
    }
#if defined(LRRY_FPROBE) && LRRY_FPROBE
    lrry_fp_t *fpr = 0;
    if (fa_on && !V->fa_t && lrry_fp_arm && !lrry_fp_v) {
        lrry_fp_v = V; lrry_fp_n = 0; lrry_fp_arm = 0;
    }
    if (lrry_fp_v == V && lrry_fp_n < 16u) {
        fpr = &lrry_fp[lrry_fp_n];
        fpr->t0 = V->fa_t; fpr->fax = fa_x; fpr->inmx = fpr->outmx = 0;
    }
#endif
    int16_t *line[2] = {0, 0};
    uint8_t act[LS_N][2], use_osc[2], nz_on, ring_on;
    int64_t sacc[2];
    lrry_pr_t pra, prb, prd[2];
    int32_t sstep[2], sub_on;
    int any_f, a_init = 0, b_init = 0, b_live;
    if (n > CTL)
        n = CTL;
    any_f = fa_on || P->fb_kind != LB_OFF;
    const int32_t (*tg)[2][2] = any_f ? P->tg : P->tg_off;
    const int32_t (*lvq)[2][2] = any_f ? P->lvp : P->lvp_off;
    int32_t tga[LS_N][2][2], lva[2][2][2];
    static const uint8_t ATG_SRC[LS_N] = {ATG_O1, ATG_O2, ATG_NOISE, ATG_RING};
    int32_t sub_g = C->amask & ATG_SUB ? (int32_t)(((int64_t)P->sub_g * C->ag) >> 15) : P->sub_g;
    if (C->amask & (ATG_O1 | ATG_O2 | ATG_NOISE | ATG_RING)) {
        uint32_t s0, k0, c0;
        for (s0 = 0; s0 < LS_N; s0++)
            for (k0 = 0; k0 < 2u; k0++)
                for (c0 = 0; c0 < 2u; c0++) {
                    int32_t g0 = C->amask & ATG_SRC[s0] ? C->ag : 32768;
                    tga[s0][k0][c0] = (int32_t)(((int64_t)tg[s0][k0][c0] * g0) >> 15);
                    if (s0 < 2u)
                        lva[s0][k0][c0] = (int32_t)(((int64_t)lvq[s0][k0][c0] * g0) >> 15);
                }
        tg = (const int32_t (*)[2][2])tga;
        lvq = (const int32_t (*)[2][2])lva;
    }
    int fresh = !V->sub_gp_ok;
    if (!V->sub_gp_ok) {
        V->sub_gp[0] = P->sub_tg[0];
        V->sub_gp[1] = P->sub_tg[1];
        V->sub_lv = sub_g;
        V->sub_bp[0] = P->sub_ab[0]; V->sub_bp[1] = P->sub_ab[1]; V->sub_bp[2] = P->sub_c;
        V->sub_gp_ok = 1;
    }
    sub_on = (P->sub_tg[0] ^ LRRY_ONE) | (P->sub_tg[1] ^ LRRY_ONE) | (V->sub_gp[0] ^ LRRY_ONE) | (V->sub_gp[1] ^ LRRY_ONE);
    sacc[0] = (int64_t)V->sub_gp[0] << CTL_LOG2;
    sacc[1] = (int64_t)V->sub_gp[1] << CTL_LOG2;
    sstep[0] = P->sub_tg[0] - V->sub_gp[0];
    sstep[1] = P->sub_tg[1] - V->sub_gp[1];
    lrry_pr_init(&pra, &P->pa0, &P->pa);
    lrry_pr_init(&prb, &P->pb0, &P->pb);
    lrry_pr_init(&prd[0], &P->pd0[0], &P->pd[0]);
    lrry_pr_init(&prd[1], &P->pd0[1], &P->pd[1]);
    {
        const int32_t *tgf = &tg[0][0][0], *lvf = &lvq[0][0][0], *gpf = &V->gprev[0][0][0];
        for (k = 0; k < 2u * LS_N; k++) {
            int32_t t0 = tgf[2 * k], t1 = tgf[2 * k + 1], g0l = gpf[2 * k], g0r = gpf[2 * k + 1];
            if (k < 4u && P->model[k >> 1] == LM_SUPER) {
                t0 = lvf[2 * k]; t1 = lvf[2 * k + 1];
                if (fresh) { g0l = t0; g0r = t1; }
            }
            act[k >> 1][k & 1u] = (t0 | t1 | g0l | g0r) != 0;
        }
    }
    b_live = fb_on || P->f_serial || ((P->sub_ab[1] | V->sub_bp[1]) && P->sub_g);    
    for (s = 0; s < LS_N; s++)
        b_live |= act[s][1];
    ring_on = act[LS_RING][0] | act[LS_RING][1];
    nz_on = act[LS_NOISE][0] | act[LS_NOISE][1];
    use_osc[0] = act[LS_O1][0] | act[LS_O1][1] | ring_on;
    use_osc[1] = act[LS_O2][0] | act[LS_O2][1] | ring_on;
    if ((sub_g | V->sub_lv) && P->sub_wave >= 2u)
        sub_inv = lk_inv(V, 18, C->incs ? C->incs : 1u);
    for (s = 0; s < 2; s++) {
        uint32_t mo = P->model[s];
        inv[s] = use_osc[s] && (mo == LM_SAW || mo == LM_PULSE) ? lk_inv(V, s, C->inc[s] ? C->inc[s] : 1u) : 0;
        slave_inc[s] = (uint32_t)(((uint64_t)C->inc[s] * P->ratio[s]) >> 16);
        sl_inv[s] = use_osc[s] && mo == LM_SYNC ? lk_inv(V, 2 + s, slave_inc[s] ? slave_inc[s] : 1u) : 0;
        if (mo == LM_SUPER)
            for (k = 0; k < P->sup_n[s]; k++) {
                sup_inc[s][k] = lt_scale_inc(C->inc[s], P->sup_mul[s][k]);
                sup_inv[s][k] = use_osc[s] ? lk_inv(V, 4 + LRRY_SUPMAX * s + k, sup_inc[s][k] ? sup_inc[s][k] : 1u) : 0;
            }
    }
    for (s = 0; s < 2; s++)
        if (!use_osc[s]) {
            V->ph[s] += C->inc[s] * n;
            V->ph2[s] += slave_inc[s] * n;
            if (P->model[s] == LM_SUPER)
                for (k = 0; k < P->sup_n[s]; k++)
                    V->sup_ph[s][k] += sup_inc[s][k] * n;
        }
    if (fa_on) {
        uint32_t s24 = P->fa_p24, t0 = V->fa_t;
        {
            int32_t kk = lt_k(P->fa_res);
            if (C->pos_a >= 0 && (V->mfa.kp != C->pos_a || V->mfa.kk != kk)) {
                LRRY_VP_MISS(V, b_fm);
                lrry_svf_coef(&V->mfa.c, C->pos_a, kk);
                V->mfa.kp = C->pos_a; V->mfa.kk = kk;
            }
            ca = V->mfa.c;
        }
        lrry_fa_weights(P->fa_mode, C->uc, &fcx, &fcb, &fcl);
        if (!t0) {
            V->faw[0] = (int16_t)fcx; V->faw[1] = (int16_t)fcb; V->faw[2] = (int16_t)fcl;
        }
        fax = V->faw[0] << 5; fab = V->faw[1] << 5; fal = V->faw[2] << 5;
        fdx = fcx - V->faw[0]; fdb = fcb - V->faw[1]; fdl = fcl - V->faw[2];
        flp = !(fdx | fdb | fdl | fcx | fcb) && fcl == 1024;
        if (s24 && t0 != 2u)
            for (k = 0; k < 2; k++) {
                V->fa2[k].ic1 = 0;
                V->fa2[k].ic2 = V->fa1[k].ic2;
            }
        if (t0 && t0 != 1u + s24)
            ffd = s24 ? 1 : -1;
        fxg = ffd > 0 ? 0 : 32;
        frun2 = s24 || ffd;
    } else {
        V->fa_t = 0;
    }
    if (fb_on) {
        if (V->fb_k != P->fb_kind + 1u) {
            if (V->fb_k) {
                if (P->fb_kind == LB_SVF)
                    V->fb[0].ic1 = V->fb[0].ic2 = V->fb[1].ic1 = V->fb[1].ic2 = 0;
                else if (P->fb_kind == LB_LADDER) {
                    for (i = 0; i < 4u; i++)
                        V->lad[0][i] = V->lad[1][i] = 0;
                    V->lad_y[0] = V->lad_y[1] = 0;
                } else
                    V->comb_on = 0;
                V->bk[0] = V->bk[1] = 0;
            }
            V->fb_k = (uint8_t)(P->fb_kind + 1u);
        }
        if (P->fb_kind == LB_SVF) {
            int32_t kk = lt_k(P->fb_res);
            if (V->mfb.kp != C->pos_b || V->mfb.kk != kk) {
                LRRY_VP_MISS(V, b_fm);
                lrry_svf_coef(&V->mfb.c, C->pos_b, kk);
                V->mfb.kp = C->pos_b; V->mfb.kk = kk;
            }
            cb = V->mfb.c;
        } else if (P->fb_kind == LB_LADDER) {
            if (V->mlad.kp != C->pos_b || V->mlad.kk != P->fb_res + 1) {
                LRRY_VP_MISS(V, b_fm);
                lrry_lad_coef(&V->mlad.c, C->pos_b, P->fb_res);
                V->mlad.kp = C->pos_b; V->mlad.kk = P->fb_res + 1;
            }
            lc = V->mlad.c;
        }
        else {
            line[0] = LRRY_COMB_LINE(C->vi, 0);
            line[1] = LRRY_COMB_LINE(C->vi, 1);
            if (!V->comb_on) {
                typedef uint32_t __attribute__((may_alias)) word_t;
                if (LRRY_COMB_LEN % 2u == 0u)
                    for (i = 0; i < LRRY_COMB_LEN / 2u; i++)
                        ((word_t *)line[0])[i] = ((word_t *)line[1])[i] = 0;
                else
                    for (i = 0; i < LRRY_COMB_LEN; i++)
                        line[0][i] = line[1][i] = 0;
                V->comb_lp[0] = V->comb_lp[1] = 0;
                V->comb_w = 0;
                V->comb_on = 1;
            }
        }
    }
    LRRY_VST(V, 0);
    {
    int32_t aL[CTL], aR[CTL], bL[CTL], bR[CTL];
    int32_t os[2][CTL], orr[2][CTL], nzs[CTL], rgs[CTL];
    const int32_t *srcL[LS_N], *srcR[LS_N];

    for (s = 0; s < 2; s++) {
        uint32_t inc = C->inc[s];
        lrry_bl_t b, bs;
        if (!use_osc[s])
            continue;
        lrry_bl_set(&b, inc, inv[s]);
        switch (P->model[s]) {
        case LM_SAW: lrry_osc_saw(&V->ph[s], &b, n, os[s]); break;
        case LM_TRI: lrry_osc_tri(&V->ph[s], inc, n, os[s]); break;
        case LM_SINE: lrry_osc_sine(&V->ph[s], inc, n, os[s]); break;
        case LM_PULSE: lrry_osc_pulse(&V->ph[s], &b, P->pw[s], n, os[s]); break;
        case LM_SYNC:
            lrry_bl_set(&bs, slave_inc[s], sl_inv[s]);
            lrry_osc_sync(&V->ph[s], &V->ph2[s], inc, &bs, P->ratio[s], n, os[s]);
            break;
        case LM_FM: lrry_osc_fm(&V->ph[s], &V->ph2[s], inc, slave_inc[s], P->fmidx[s], n, os[s]); break;
        case LM_FOLD: lrry_osc_fold(&V->ph[s], inc, P->fold[s], n, os[s]); break;
        case LM_SUPER: {
            lrry_osc_super(P, V, s, sup_inc[s], sup_inv[s], n, os[s], orr[s]);
            V->ph[s] += inc * n;
            break; }
        }
        srcL[s] = os[s];
        srcR[s] = P->model[s] == LM_SUPER ? orr[s] : os[s];
    }
    if (nz_on) {
        uint32_t x = V->nst;
        if (P->nz_type == 1u) {
            int32_t b0 = V->nz_b[0], b1 = V->nz_b[1], b2 = V->nz_b[2];
            for (i = 0; i < n; i++) {
                int32_t w, y;
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                w = ((int32_t)x >> 8) >> 8;
                b0 = NZ_LEAK(b0, 78) + ((w * 3245) >> 15);
                b1 = NZ_LEAK(b1, 1213) + ((w * 9716) >> 15);
                b2 = NZ_LEAK(b2, 14090) + ((w * 17247) >> 14);
                y = (b0 + b1 + b2 + ((w * 6055) >> 15)) >> 2;
                y += (y * 88) >> 8;
                nzs[i] = MUL_Q28(y << 8, LRRY_NGQ);
            }
            V->nz_b[0] = b0; V->nz_b[1] = b1; V->nz_b[2] = b2;
        } else if (P->nz_type) {
            int32_t b3 = V->nz_b[3];
            for (i = 0; i < n; i++) {
                int32_t w;
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                w = ((int32_t)x >> 8) >> 8;
                b3 = NZ_LEAK(b3, 188) + ((w * 3480) >> 15);
                nzs[i] = MUL_Q28(b3 << 8, LRRY_NGQ);
            }
            V->nz_b[3] = b3;
        } else
            for (i = 0; i < n; i++) {
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                nzs[i] = MUL_Q28((int32_t)x >> 8, LRRY_NGQ);
            }
        V->nst = x;
        srcL[LS_NOISE] = srcR[LS_NOISE] = nzs;
    }
    if (ring_on) {
        for (i = 0; i < n; i++)
            rgs[i] = MUL_Q28(MUL_Q23(os[0][i], os[1][i]), LRRY_RGQ);
        srcL[LS_RING] = srcR[LS_RING] = rgs;
    }

    LRRY_VST(V, 1);
    for (s = 0; s < LS_N; s++)
        for (k = 0; k < 2; k++) {
            int sup = s < 2u && P->model[s] == LM_SUPER;
            uint32_t c;
            if (!act[s][k])
                continue;
            int32_t t[2], g[2];
            for (c = 0; c < 2u; c++) {
                t[c] = sup ? lvq[s][k][c] : tg[s][k][c];
                g[c] = sup && fresh ? t[c] : V->gprev[s][k][c];
            }
            if (!sup && t[0] == t[1] && g[0] == g[1])
                lrry_bus_pair(k ? bL : aL, k ? bR : aR, srcL[s], g[0], t[0] - g[0], n, k ? b_init : a_init);
            else
                for (c = 0; c < 2u; c++)
                    lrry_bus_add(c ? (k ? bR : aR) : (k ? bL : aL), c ? srcR[s] : srcL[s], (int64_t)g[c] << CTL_LOG2, t[c] - g[c], n, k ? b_init : a_init);
            if (k)
                b_init = 1;
            else
                a_init = 1;
        }
    if (!a_init) {
        for (i = 0; i < n; i++)
            aL[i] = aR[i] = 0;
        a_init = 1;
    }
    if (!b_init && b_live && !P->f_serial) {
        for (i = 0; i < n; i++)
            bL[i] = bR[i] = 0;
        b_init = 1;
    }
    if ((sub_g | V->sub_lv) && (P->sub_ab[1] | V->sub_bp[1]) && !b_init) {
        for (i = 0; i < n; i++)
            bL[i] = bR[i] = 0;
        b_init = 1;
    }
    const int sub_cl = (sub_g | V->sub_lv) && (P->sub_c | V->sub_bp[2]);
    if (sub_g | V->sub_lv)
        lrry_sub_pass(P, V, sub_g, C->incs, sub_inv, sub_on, sacc, sstep, n, aL, aR, bL, bR);
    if (sub_cl)
        for (i = 0; i < n; i++)
            nzs[i] = V->dry[0][i], rgs[i] = V->dry[1][i];

    LRRY_VST(V, 2);
    {
    int32_t *pL = aL, *pR = aR, *qL = 0, *qR = 0;
    int half = 0;
    {
        int32_t *BL[4] = {aL, bL, os[0], os[1]}, *BR[4] = {aR, bR, orr[0], orr[1]};
        uint8_t live[4] = {1, (uint8_t)b_init, 0, 0};
        const uint8_t *op = LRRY_ROUTING[P->layout < LRRY_NLAYOUT ? P->layout : 0];
        uint32_t d, sr;
        for (; *op; op += 3) {
            d = op[1]; sr = op[2];
            int32_t *XL = BL[d], *XR = BR[d];
            switch (op[0]) {
            case LO_FA:

                if (fa_on) {
                    int32_t uL[CTL], uR[CTL], dL[CTL], dR[CTL];
                    if (fa_x)
                        for (i = 0; i < n; i++) {
                            dL[i] = XL[i];
                            dR[i] = XR[i];
                        }
#if defined(LRRY_FPROBE) && LRRY_FPROBE
                    if (fpr)
                        for (i = 0; i < n; i++) {
                            int32_t a = XL[i] < 0 ? -XL[i] : XL[i];
                            if (a > fpr->inmx) fpr->inmx = a;
                        }
#endif
                    for (k = 0; k < 1u + (uint32_t)frun2; k++) {
                        int32_t *xL = XL, *xR = XR;
                        if (k && ffd) {
                            for (i = 0; i < n; i++) {
                                uL[i] = XL[i];
                                uR[i] = XR[i];
                            }
                            xL = uL; xR = uR;
                        }
                        lrry_fa_pass(&ca, k ? &V->fa2[0] : &V->fa1[0], k ? &V->fa2[1] : &V->fa1[1], flp, fax, fab, fal, fdx, fdb, fdl, n, xL, xR);
                    }
                    if (frun2 && ffd)
                        for (i = 0; i < n; i++) {
                            fxg += ffd;
                            XL[i] = XL[i] + (((uL[i] - XL[i]) * fxg) >> 5);
                            XR[i] = XR[i] + (((uR[i] - XR[i]) * fxg) >> 5);
                        }
#if defined(LRRY_FPROBE) && LRRY_FPROBE
                    if (fpr) {
                        for (i = 0; i < n; i++) {
                            int32_t a = XL[i] < 0 ? -XL[i] : XL[i];
                            if (a > fpr->outmx) fpr->outmx = a;
                        }
                        fpr->pos = C->pos_a; fpr->kk = V->mfa.kk; fpr->a1 = ca.a1; fpr->a2 = ca.a2; fpr->a3 = ca.a3; fpr->ck = ca.k;
                        fpr->flp = flp; fpr->frun2 = frun2;
                        fpr->ic1 = V->fa1[0].ic1; fpr->ic2 = V->fa1[0].ic2; fpr->jc1 = V->fa2[0].ic1; fpr->jc2 = V->fa2[0].ic2;
                    }
#endif
                    lrry_pan_pass(&pra, &P->pa, XL, XR, n);
                    if (fa_x)
                        for (i = 0; i < n; i++) {
                            int64_t w = fa_x > 0 ? (int64_t)i + 1 : (int64_t)(n - 1u - i);
                            XL[i] = dL[i] + (int32_t)(((int64_t)(XL[i] - dL[i]) * w) / (int64_t)n);
                            XR[i] = dR[i] + (int32_t)(((int64_t)(XR[i] - dR[i]) * w) / (int64_t)n);
                        }
                }
                break;
            case LO_FB:
                if (fb_on && !live[d]) {
                    for (i = 0; i < n; i++)
                        XL[i] = XR[i] = 0;
                    live[d] = 1;
                }
                if (fb_on) {
                    if (P->fb_kind == LB_SVF) {
                        lrry_fb_svf(&cb, &V->fb[0], &V->fb[1], P->fb_mode, n, XL, XR);
                    } else if (P->fb_kind == LB_LADDER) {
                        int32_t ba = P->bguard && lc.k ? lk_bk_a(lt_g(C->pos_b)) : 0;
                        int32_t a = ba ? ba : LK_BK_A, amt = !ba ? 0 : P->fb_res >= LK_BK_R0 ? 0x7FFFFFFF : P->fb_res * (int32_t)(0x80000000u / LK_BK_R0);
                        const int bk = ba | V->bk[0] | V->bk[1];
                        for (k = 0; k < 2u; k++) {
                            if (bk)
                                lk_lad_side(&lc, V->lad[k], &V->lad_y[k], 1, &V->bk[k], a, amt, n, k ? XR : XL);
                            else
                                lk_lad_side(&lc, V->lad[k], &V->lad_y[k], 0, 0, 0, 0, n, k ? XR : XL);
                            if (bk && !ba)
                                LK_BK_DONE(V->bk[k]);
                        }
                    } else {
                        uint32_t w = V->comb_w, D = (uint32_t)C->comb_d, cf = (uint32_t)C->comb_f & 255u;
                        int32_t lp0 = V->comb_lp[0], lp1 = V->comb_lp[1], damp = P->comb_damp, fbk = V->comb_fb_ok ? V->comb_fb : P->fb_comb_fb;
                        int64_t fa = (int64_t)fbk << CTL_LOG2, fs = n ? (((int64_t)P->fb_comb_fb - fbk) << CTL_LOG2) / (int64_t)n : 0;
                        int32_t bl = V->bk[0], br = V->bk[1], bon = P->bguard && P->fb_comb_fb < 0, bc = bon ? -P->fb_comb_fb : 0;
                        const int bk = bon | bl | br;
                        for (i = 0; i < n;) {
                            uint32_t rd = w >= D ? w - D : w + LRRY_COMB_LEN - D, run = n - i, t = LRRY_COMB_LEN - w;
                            int16_t *w0 = line[0] + w, *w1 = line[1] + w, *r0 = line[0] + rd, *r1 = line[1] + rd;
                            const int16_t *q0 = r0 + 1, *q1 = r1 + 1;
                            if (t < run) run = t;
                            t = LRRY_COMB_LEN - rd;
                            if (t > 1u) {
                                if (t - 1u < run) run = t - 1u;
                            } else {
                                run = 1u;
                                q0 = line[0];
                                q1 = line[1];
                            }
                            if (fs) {
                                (void)lk_comb_side(r0, q0, w0, cf, &lp0, damp, fbk, fa, fs, 1, run, XL + i);
                                fa = lk_comb_side(r1, q1, w1, cf, &lp1, damp, fbk, fa, fs, 1, run, XR + i);
                            } else {
                                (void)lk_comb_side(r0, q0, w0, cf, &lp0, damp, fbk, 0, 0, 0, run, XL + i);
                                (void)lk_comb_side(r1, q1, w1, cf, &lp1, damp, fbk, 0, 0, 0, run, XR + i);
                            }
                            i += run;
                            w += run;
                            if (w >= LRRY_COMB_LEN)
                                w = 0u;
                        }
                        if (bk) {
                            for (i = 0; i < n; i++) {
                                LK_BK(bl, LK_BK_A, LRRY_MULH(XL[i], bc) * 2);
                                LK_BK(br, LK_BK_A, LRRY_MULH(XR[i], bc) * 2);
                                XL[i] += bl;
                                XR[i] += br;
                            }
                            if (!bon) {
                                LK_BK_DONE(bl);
                                LK_BK_DONE(br);
                            }
                            V->bk[0] = bl;
                            V->bk[1] = br;
                        }
                        V->comb_lp[0] = lp0;
                        V->comb_lp[1] = lp1;
                        V->comb_w = w;
                        V->comb_fb = P->fb_comb_fb;
                        V->comb_fb_ok = 1;
                    }
                    lrry_pan_pass(&prb, &P->pb, XL, XR, n);
                }
                break;
            case LO_DA:
            case LO_DB:
                k = op[0] == LO_DB;
                if (P->d_type[k] && live[d]) {
                    int32_t *cL = V->dry[0], *cR = V->dry[1], dg = P->d_dry0[k], dstep = (P->d_dry[k] - P->d_dry0[k]) / (int32_t)n;
                    int dry = P->d_dry[k] || P->d_dry0[k];
                    if (dry)
                        for (i = 0; i < n; i++) {
                            cL[i] = XL[i];
                            cR[i] = XR[i];
                        }
                    V->dfo[k][7] = P->bguard && P->d_type[k] == LD_FOLD;
                    if (!V->dfo[k][7] && P->d_type[k] != LD_FOLD)
                        V->dfo[k][5] = V->dfo[k][6] = 0;
                    if (P->d_ramp && (P->d_drive0[k] != P->d_drive[k] || P->d_lvl0[k] != P->d_lvl[k]))
                        lrry_dirt_ramp(P->d_type[k], P->d_drive0[k], P->d_drive[k], P->d_bits[k], P->d_lvl0[k], P->d_lvl[k], n, XL, XR, V->dfo[k]);
                    else
                        lrry_dirt_unit(P->d_type[k], P->d_drive[k], P->d_bits[k], P->d_lvl[k], n, XL, XR, V->dfo[k]);
                    lrry_dcb_pass(V->dcb[k], n, XL, XR);
                    lrry_pan_pass(&prd[k], &P->pd[k], XL, XR, n);
                    if (dry)
                        for (i = 0; i < n; i++, dg += dstep) {
                            XL[i] += MUL_Q28(cL[i] - XL[i], dg);
                            XR[i] += MUL_Q28(cR[i] - XR[i], dg);
                        }
                } else {
                    V->dcb[k][0] = V->dcb[k][1] = V->dcb[k][2] = V->dcb[k][3] = 0;
                    V->dfo[k][4] = 0;
                    V->dfo[k][5] = V->dfo[k][6] = 0;
                }
                break;
            case LO_ADD:
                if (!live[sr])
                    break;
                if (live[d])
                    for (i = 0; i < n; i++) {
                        XL[i] += BL[sr][i];
                        XR[i] += BR[sr][i];
                    }
                else
                    for (i = 0; i < n; i++) {
                        XL[i] = BL[sr][i];
                        XR[i] = BR[sr][i];
                    }
                live[d] = 1;
                break;
            case LO_SET:
                if (live[sr])
                    for (i = 0; i < n; i++) {
                        XL[i] = BL[sr][i];
                        XR[i] = BR[sr][i];
                    }
                live[d] = live[sr];
                break;
            case LO_HALF:
                if (live[d])
                    for (i = 0; i < n; i++) {
                        XL[i] >>= 1;
                        XR[i] >>= 1;
                    }
                break;
            default:
                if (live[d])
                    for (i = 0; i < n; i++) {
                        XL[i] = (int32_t)(((int64_t)XL[i] * 21845) >> 16);
                        XR[i] = (int32_t)(((int64_t)XR[i] * 21845) >> 16);
                    }
                break;
            }
        }
        d = LRRY_LAYOUT_OUT[P->layout < LRRY_NLAYOUT ? P->layout : 0];
        if (d == 4u) {
            if (live[1]) {
                qL = bL; qR = bR;
            }
        } else {
            pL = BL[d]; pR = BR[d];
            if (!live[d])
                for (i = 0; i < n; i++)
                    pL[i] = pR[i] = 0;
        }
    }
    if (sub_cl) {
        const int sh = qL && half;
        for (i = 0; i < n; i++) {
            pL[i] += sh ? nzs[i] << 1 : nzs[i];
            pR[i] += sh ? rgs[i] << 1 : rgs[i];
        }
    }

    LRRY_VST(V, 3);
#if !defined(LRRY_PASS6_ONEGAIN) && !defined(LRRY_PASS6_LEGACY)
#define LRRY_PASS6_ONEGAIN 1
#endif
#ifndef LRRY_PASS6_ONEGAIN
#define LK_P6(x, a) (LRRY_MULH(MUL_Q15((x), (a)), lk_vg) >> 6)
#else
#define LK_P6(x, a) (LRRY_MULH((x), (a)) >> 5)
#define LK_P6G(a) LRRY_MULH((a) * 65536, lk_vg)
#endif
#ifndef LRRY_PASS6_ONEGAIN
#define LK_AG(a) (a)
#else
#define LK_AG(a) LK_P6G(a)
#endif
    {
        const int32_t lk_vg = m->vg ? (int32_t)(((int64_t)(LRRY_VGQ * 4) * m->vg) >> 16) : LRRY_VGQ * 4;
        int32_t d = m->amp1 - m->amp0, xr = 0;
#define LK_AMPI (m->amp0 + ((xr + ((xr >> 31) & (CTL - 1))) >> CTL_LOG2))
    if (m->vg0 != m->vg) {
        const int32_t g0 = m->vg0 ? (int32_t)(((int64_t)(LRRY_VGQ * 4) * m->vg0) >> 16) : LRRY_VGQ * 4, dg = lk_vg - g0;
        int32_t xg = 0;
        for (i = 0; i < n; i++) {
            const int32_t gi = g0 + ((xg + ((xg >> 31) & (CTL - 1))) >> CTL_LOG2);
            const int32_t a = LRRY_MULH(LK_AMPI * 65536, gi);
            const int32_t sl = !qL ? pL[i] : half ? (pL[i] + qL[i]) >> 1 : pL[i] + qL[i], sr = !qL ? pR[i] : half ? (pR[i] + qR[i]) >> 1 : pR[i] + qR[i];
            xr += d;
            xg += dg;
            outL[i] += LK_P6(sl, a);
            outR[i] += LK_P6(sr, a);
        }
    } else if (!qL) {
        if (!d) {
            int32_t a = LK_AG(m->amp0);
            for (i = 0; i < n; i++) {
                outL[i] += LK_P6(pL[i], a);
                outR[i] += LK_P6(pR[i], a);
            }
        } else
            for (i = 0; i < n; i++) {
                int32_t a = LK_AG(LK_AMPI);
                xr += d;
                outL[i] += LK_P6(pL[i], a);
                outR[i] += LK_P6(pR[i], a);
            }
    } else if (half) {
        for (i = 0; i < n; i++) {
            int32_t a = LK_AG(LK_AMPI);
            xr += d;
            outL[i] += LK_P6((pL[i] + qL[i]) >> 1, a);
            outR[i] += LK_P6((pR[i] + qR[i]) >> 1, a);
        }
    } else {
        for (i = 0; i < n; i++) {
            int32_t a = LK_AG(LK_AMPI);
            xr += d;
            outL[i] += LK_P6(pL[i] + qL[i], a);
            outR[i] += LK_P6(pR[i] + qR[i], a);
        }
    }
    }
    }
    }
    {
        const int32_t *tgf = &tg[0][0][0], *lvf = &lvq[0][0][0];
        int32_t *gpf = &V->gprev[0][0][0];
        for (k = 0; k < 4u * LS_N; k++)
            gpf[k] = tgf[k];
        for (s = 0; s < 2u; s++)
            if (P->model[s] == LM_SUPER)
                for (k = 4u * s; k < 4u * s + 4u; k++)
                    gpf[k] = lvf[k];
    }
    V->sub_gp[0] = P->sub_tg[0];
    V->sub_gp[1] = P->sub_tg[1];
#if defined(LRRY_FPROBE) && LRRY_FPROBE
    if (fpr)
        lrry_fp_n++;
#endif
    if (fa_on && fa_x >= 0) {
        V->faw[0] = (int16_t)fcx; V->faw[1] = (int16_t)fcb; V->faw[2] = (int16_t)fcl;
        V->fa_t = (uint8_t)(1u + P->fa_p24);
    } else if (fa_x < 0) {
        V->fa_t = 0;
    }
}

#endif
