/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "lrry_param.c"
#if LRRY_BENCH
static uint32_t stg_acc[24], stg_mx[24], stg_last;
static uint32_t nt_last, nt_mx[8];
#define NT_RESET() (nt_last = TC_TICKS())
#define NT(i) do { uint32_t t_ = TC_TICKS(), d_ = (t_ - nt_last + 4u) >> 3; if (d_ > nt_mx[i]) nt_mx[i] = d_; nt_last = t_; } while (0)
#define STG_RESET() (stg_last = TC_TICKS())
#define STG(i) do { uint32_t t_ = TC_TICKS(), d_ = (t_ - stg_last + 4u) >> 3; stg_acc[i] += d_; if (d_ > stg_mx[i]) stg_mx[i] = d_; stg_last = t_; } while (0)
#else
#define NT_RESET() ((void)0)
#define NT(i) ((void)0)
#define STG_RESET() ((void)0)
#define STG(i) ((void)0)
#endif
#ifndef LRRY_NO_DECODE_CACHE
#define LRRY_NO_DECODE_CACHE 0
#endif
static int16_t lrry_key[EXT_P_LEN] __attribute__((aligned(4)));
static uint8_t lrry_key_ok;
_Static_assert(EXT_P_LEN % 8 == 0 && __builtin_offsetof(track_t, p) % 4 == 0, "lrry_same reads t->p in words, eight values a round");
static inline uint32_t lrry_same(const int16_t *a, const int16_t *b, uint32_t n)
{
    typedef uint32_t __attribute__((may_alias)) word_t;
    const word_t *x = (const word_t *)a, *y = (const word_t *)b;
    uint32_t i, d = 0;
    for (i = 0; i < n / 2u; i += 4)
        d |= (x[i] ^ y[i]) | (x[i + 1] ^ y[i + 1]) | (x[i + 2] ^ y[i + 2]) | (x[i + 3] ^ y[i + 3]);
    return d == 0u;
}
static inline void lrry_copy(int16_t *dst, const int16_t *src, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        dst[i] = src[i];
}
static lrry_pp_t lrry_pp;
#if LRRY_PIPELINE
static uint32_t lrry_pp_ver;
#endif
static lrry_vs_t lrry_vs[NVOICE] __attribute__((section(".pool")));
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
#ifndef LRRY_MCOST
#define LRRY_MCOST 1
#endif
#define LRRY_M_SETTLE 3u
#define LRRY_VMEAS(core, v_, a_, t_) do { uint32_t q_ = (t_) > 65535u ? 65535u : (t_); (v_)->m_last = (uint16_t)q_; (v_)->m_core = (uint8_t)(core); \
        if ((a_) >= LRRY_M_SETTLE) (v_)->m_ema = (v_)->m_ema ? (uint32_t)((int32_t)(v_)->m_ema + (((int32_t)(q_ * 16u) - (int32_t)(v_)->m_ema) >> 3)) : q_ * 16u; \
        if ((a_) < 65535u) (v_)->m_age = (uint16_t)((a_) + 1u); } while (0)
#if defined(LRRY_VAGE) && LRRY_VAGE
#define VP_NB 8u
static volatile uint32_t vp_n[2][VP_NB], vp_t[2][VP_NB], vp_mx[2][VP_NB], vp_fm[2][VP_NB], vp_im[2][VP_NB], vp_ps[2][VP_NB][5];
#define VP_BKT(a) ((a) < 4u ? (a) : (a) < 8u ? 4u : (a) < 16u ? 5u : (a) < 64u ? 6u : 7u)
#define LRRY_VCALL(core, V, call) do { lrry_vs_t *v_ = (V); uint32_t a_ = v_->m_age, b_ = VP_BKT(a_), t_; v_->b_fm = v_->b_im = 0; t_ = TC_TICKS(); call; t_ = TC_TICKS() - t_; \
        { uint32_t e_ = TC_TICKS(), p_; for (p_ = 0; p_ < 5u; p_++) vp_ps[core][b_][p_] += (p_ < 4u ? v_->b_ts[p_] : e_) - (p_ ? v_->b_ts[p_ - 1u] : e_ - t_); } \
        LRRY_VMEAS(core, v_, a_, t_); vp_n[core][b_]++; vp_t[core][b_] += t_; if (t_ > vp_mx[core][b_]) vp_mx[core][b_] = t_; vp_fm[core][b_] += v_->b_fm; vp_im[core][b_] += v_->b_im; } while (0)
#else
#define LRRY_VCALL(core, V, call) do { lrry_vs_t *v_ = (V); uint32_t a_ = v_->m_age, t_ = TC_TICKS(); call; t_ = TC_TICKS() - t_; LRRY_VMEAS(core, v_, a_, t_); } while (0)
#endif
#define LRRY_M_W(tk) (((tk) * 193u + 512u) >> 10)
#define LRRY_EMA(e, x, sh) ((e) = (e) ? (uint32_t)((int32_t)(e) + (((int32_t)((x) * 16u) - (int32_t)(e)) >> (sh))) : (x) * 16u)
static uint32_t lrry_m_first[2], lrry_m_second[2], lrry_m_set;
static uint32_t lrry_m_fix, lrry_m_fixk;
static uint32_t lrry_m_set_key;
#define LRRY_M_KEY() ((trk.preset | (uint32_t)trk.user << 8) ^ lrry_m_set_key << 9)
static uint32_t lrry_m_snd = 0xFFFFFFFFu;
static uint32_t lrry_m_col, lrry_m_own, lrry_m_t0;
#define LRRY_M_HYS 288u
static uint32_t lrry_h_first[2], lrry_h_second[2], lrry_h_set, lrry_h_fix, lrry_h_fixk;
static uint32_t lrry_m_hold(uint32_t h, uint32_t m16)
{
    uint32_t m = m16 / 16u;
    return !m16 ? 0u : (!h || m > h + LRRY_M_HYS || m + LRRY_M_HYS < h) ? (m ? m : 1u) : h;
}
static void lrry_meas_block(void)
{
    uint32_t i, s = 0, n = 0, key = LRRY_M_KEY();
    if (!LRRY_MCOST)
        return;
    if (key != lrry_m_snd) {
        lrry_m_snd = key;
        lrry_m_first[0] = lrry_m_first[1] = lrry_m_second[0] = lrry_m_second[1] = lrry_m_set = lrry_m_fix = 0;
        lrry_h_first[0] = lrry_h_first[1] = lrry_h_second[0] = lrry_h_second[1] = lrry_h_set = lrry_h_fix = 0;
    }
    for (i = 0; i < NVOICE; i++) {
        const lrry_vs_t *v = &lrry_vs[i];
        if (!trk.v[i].active)
            continue;
        if (v->m_age == 1u)
            LRRY_EMA(lrry_m_first[v->m_core & 1u], v->m_last, 2);
        else if (v->m_age == 2u)
            LRRY_EMA(lrry_m_second[v->m_core & 1u], v->m_last, 2);
        else if (v->m_age > LRRY_M_SETTLE && v->m_ema)
            s += v->m_ema, n++;
    }
    if (n)
        LRRY_EMA(lrry_m_set, s / n / 16u, 3);
    for (i = 0; i < 2u; i++) {
        lrry_h_first[i] = lrry_m_hold(lrry_h_first[i], lrry_m_first[i]);
        lrry_h_second[i] = lrry_m_hold(lrry_h_second[i], lrry_m_second[i]);
    }
    lrry_h_set = lrry_m_hold(lrry_h_set, lrry_m_set);
    {   uint32_t h = lrry_m_hold(lrry_h_fix, lrry_m_fix);
        if (h != lrry_h_fix)
            lrry_h_fix = h, lrry_h_fixk = lrry_m_fixk;
    }
}
#else
#define LRRY_VCALL(core, V, call) call
#endif

#if NVOICE > 8
#define LRRY_C1_MAX 8u
#else
#define LRRY_C1_MAX 6u
#endif
#define LRRY_C1_MAX_DOC
typedef struct {
    lrry_vc_t vc[NVOICE];
    vmod_t m[NVOICE];
    uint32_t mask;
} lrry_job_t;
static lrry_job_t lrj;
#if LRRY_TWOCORE
#if LRRY_PIPELINE
static uint32_t tcr_pipe_fill(uint32_t ti, uint32_t c1set);
static void tcr_pipe_post(uint32_t n, uint32_t c1set);
static void tcr_pipe_collect(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n);
static uint32_t tcr_pending(void);
static uint32_t tcr_go_post(void);
#else
static uint32_t tcr_voices_post(uint32_t ti, uint32_t n, uint32_t c1set);
static void tcr_voices_collect(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n);
#endif
static uint32_t tcr_open_set(void);
static uint32_t tcr_go_now(void);
#endif
static vmask_t lrry_pend; static uint8_t lrry_pend_note[NVOICE];
static void lrry_state_new(uint32_t vi, uint32_t note)
{
#if LRRY_TWOCORE
    if ((tcr_open_set() >> vi) & 1u) {
        lrry_pend |= (vmask_t)(1u << vi);
        lrry_pend_note[vi] = (uint8_t)note;
        return;
    }
#endif
    lrry_pend &= (vmask_t)~(1u << vi);
    lrry_state_clear(&lrry_vs[vi], note);
}

typedef struct {
    uint16_t base, osc2, noise, ring, sub, ms, dirt, super_saw, model_x[8];
    uint16_t fa12, fa24, fb_svf, fb_lad, fb_comb;
    uint16_t ho0, ho1, stick;
#if LRRY_PIPELINE
    uint16_t fix, fixk;
#endif
    uint8_t max1, min_total;
} lrry_sp_t;
static volatile uint16_t lrry_sp_gx;
static lrry_sp_t LRRY_SP = {
    65, 43, 24, 29, 42, 9, 83, 36, {0, 0, 2, 6, 14, 0, 28, 0},
    110, 183, 116, 158, 117,
    235, 5, 0,
#if LRRY_PIPELINE
    794, 38,
#endif
    LRRY_C1_MAX, 1,
};
static int16_t lrry_w1d[NVOICE];
static void lrry_weights(const lrry_pp_t *P, const lrry_job_t *J, uint16_t *w)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t com = S->base, i, o;
    for (o = 0; o < 2u; o++) {
        uint32_t k, c, on = o == 0u;
        for (k = 0; k < 2u; k++)
            for (c = 0; c < 2u; c++)
                on |= o == 1u && P->tg[LS_O2][k][c] != 0;
        if (o == 1u)
            on |= P->lvq[1][0] != 0 || P->lvq[1][1] != 0;
        if (!on)
            continue;
        com += o ? S->osc2 : 0u;
        com += P->model[o] == LM_SUPER ? (uint32_t)P->sup_n[o] * S->super_saw : S->model_x[P->model[o] & 7u];
    }
    if (P->tg[LS_NOISE][0][0] | P->tg[LS_NOISE][0][1] | P->tg[LS_NOISE][1][0] | P->tg[LS_NOISE][1][1])
        com += S->noise;
    if (P->tg[LS_RING][0][0] | P->tg[LS_RING][0][1] | P->tg[LS_RING][1][0] | P->tg[LS_RING][1][1])
        com += S->ring;
    com += P->sub_g ? S->sub : 0u;
    com += (P->d_type[0] ? S->dirt : 0u) + (P->d_type[1] ? S->dirt : 0u);
    com += P->ms.identity ? 0u : S->ms;
    for (i = 0; i < NVOICE; i++) {
        uint32_t c = com;
        if (!((J->mask >> i) & 1u))
            continue;
        if (J->vc[i].pos_a >= 0)
            c += P->fa_p24 ? S->fa24 : S->fa12;
        if (P->fb_kind != LB_OFF && J->vc[i].pos_b >= 0 && (P->fb_kind != LB_COMB || J->vc[i].comb_d > 0))
            c += P->fb_kind == LB_LADDER ? S->fb_lad : P->fb_kind == LB_COMB ? S->fb_comb : S->fb_svf;
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
        {
            const lrry_vs_t *v = &lrry_vs[i];
            uint32_t a = v->m_age, m0, m1;
            if (a == 0u)
                m0 = lrry_h_first[0], m1 = lrry_h_first[1];
            else if (a == 1u)
                m0 = lrry_h_second[0], m1 = lrry_h_second[1];
            else
                m0 = m1 = lrry_h_set;
            if (!m0)
                m0 = m1 ? m1 : lrry_h_set;
            if (!m1)
                m1 = m0;
            if (m0) {
                c = LRRY_M_W(m0);
                lrry_w1d[i] = (int16_t)clamp((int32_t)LRRY_M_W(m1) - (int32_t)c, -30000, 30000);
            } else
                lrry_w1d[i] = 0;
        }
#endif
        w[i] = (uint16_t)(c > 65535u ? 65535u : c);
    }
}
static uint32_t lrry_fix0(uint32_t k)
{
#if !LRRY_PIPELINE
    (void)k;
    return 0;
#else
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t m = S->fix + lrry_sp_gx + S->fixk * k;
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
    if (lrry_h_fix) {
        int32_t f = (int32_t)LRRY_M_W(lrry_h_fix) + ((int32_t)k - (int32_t)lrry_h_fixk) * (int32_t)S->fixk;
        if (f > 0)
            m = (uint32_t)f;
    }
#endif
    return m;
#endif
}
static uint32_t lrry_load(uint32_t mask, uint32_t c1, const uint16_t *w, uint32_t *l0, uint32_t *l1)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t i, a = 0, b = 0;
    for (i = 0; i < NVOICE; i++)
        if ((mask >> i) & 1u) {
            if ((c1 >> i) & 1u)
                b += (uint32_t)((int32_t)w[i] + lrry_w1d[i] > 0 ? (int32_t)w[i] + lrry_w1d[i] : 0);
            else
                a += w[i];
        }
#if LRRY_PIPELINE
    {
        uint32_t k = (uint32_t)__builtin_popcount(mask);
        a += lrry_fix0(k) - (c1 ? 0u : (uint32_t)S->ho0);
    }
    if (c1)
        b += S->ho1;
#else
    if (c1)
        b += S->ho1;
#endif
    *l0 = a;
    *l1 = b;
    return a > b ? a : b;
}
static uint32_t lrry_cost(uint32_t mask, uint32_t c1, const uint16_t *w)
{
    uint32_t l0, l1, t = lrry_load(mask, c1, w, &l0, &l1);
#if LRRY_PIPELINE
    return t;
#else
    return c1 ? t + LRRY_SP.ho0 : t;
#endif
}
static uint32_t lrry_split_improve(uint32_t mask, const uint16_t *w, uint32_t c1)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t it, i, j, l0, l1;
    for (it = 0; it < 16u; it++) {
        uint32_t best = lrry_load(mask, c1, w, &l0, &l1), bset = c1, cand, v, cur = best;
        for (i = 0; i < NVOICE; i++) {
            if (!((mask >> i) & 1u))
                continue;
            cand = c1 ^ (1u << i);
            if ((uint32_t)__builtin_popcount(cand) <= S->max1) {
                v = lrry_load(mask, cand, w, &l0, &l1);
                if (v < best) { best = v; bset = cand; }
            }
            for (j = i + 1u; j < NVOICE; j++) {
                if (!((mask >> j) & 1u) || (((c1 >> i) ^ (c1 >> j)) & 1u) == 0u)
                    continue;
                cand = c1 ^ (1u << i) ^ (1u << j);
                v = lrry_load(mask, cand, w, &l0, &l1);
                if (v < best) { best = v; bset = cand; }
            }
        }
        if (bset == c1 || cur - best <= S->stick)
            break;
        c1 = bset;
    }
    return c1;
}
#define LRRY_SPLIT_ALL 10u
static uint32_t lrry_split_all(uint32_t mask, const uint16_t *w, uint32_t prev)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t id[NVOICE], w0[NVOICE], w1[NVOICE], n = 0, i, g, set = 0, cnt = 0, a = 0, b = 0, fix = 0, best, bset = 0, c1, l0, l1;
    for (i = 0; i < NVOICE; i++)
        if ((mask >> i) & 1u) {
            id[n] = i;
            w0[n] = w[i];
            w1[n] = (uint32_t)((int32_t)w[i] + lrry_w1d[i] > 0 ? (int32_t)w[i] + lrry_w1d[i] : 0);
            a += w[i];
            n++;
        }
#if LRRY_PIPELINE
    fix = lrry_fix0(n);
#define LRRY_SA_LOAD(x, y, s) ((x) + fix - ((s) ? 0u : (uint32_t)S->ho0) > (y) + ((s) ? (uint32_t)S->ho1 : 0u) ? (x) + fix - ((s) ? 0u : (uint32_t)S->ho0) : (y) + ((s) ? (uint32_t)S->ho1 : 0u))
#else
#define LRRY_SA_LOAD(x, y, s) ((x) > (y) + ((s) ? (uint32_t)S->ho1 : 0u) ? (x) : (y) + ((s) ? (uint32_t)S->ho1 : 0u))
#endif
    (void)fix;
    best = LRRY_SA_LOAD(a, b, 0u);
    for (g = 1; g < (1u << n); g++) {
        uint32_t j = (uint32_t)__builtin_ctz(g);
        set ^= 1u << j;
        if ((set >> j) & 1u)
            a -= w0[j], b += w1[j], cnt++;
        else
            a += w0[j], b -= w1[j], cnt--;
        if (cnt <= S->max1) {
            uint32_t v = LRRY_SA_LOAD(a, b, set);
            if (v < best) {
                best = v;
                bset = set;
            }
        }
    }
#undef LRRY_SA_LOAD
    for (c1 = 0, i = 0; i < n; i++)
        if ((bset >> i) & 1u)
            c1 |= 1u << id[i];
    prev &= mask;
    if ((uint32_t)__builtin_popcount(prev) <= S->max1 && lrry_load(mask, prev, w, &l0, &l1) <= best + S->stick)
        c1 = prev;
    if (c1 && lrry_cost(mask, c1, w) >= lrry_cost(mask, 0, w))
        c1 = 0;
    return c1;
}
static uint32_t lrry_split_choose(uint32_t mask, const uint16_t *w, uint32_t prev)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t c1, lpt = 0, l0, l1, all0, a, b, k, o[NVOICE], n = 0, i;
    if ((uint32_t)__builtin_popcount(mask) < S->min_total)
        return 0;
    if ((uint32_t)__builtin_popcount(mask) <= LRRY_SPLIT_ALL)
        return lrry_split_all(mask, w, prev);
    c1 = lrry_split_improve(mask, w, prev & mask);
    for (i = 0; i < NVOICE; i++)
        if ((mask >> i) & 1u) {
            for (k = n++; k > 0 && w[o[k - 1u]] < w[i]; k--)
                o[k] = o[k - 1u];
            o[k] = i;
        }
#if LRRY_PIPELINE
    a = lrry_fix0(n);
#else
    a = 0;
#endif
    b = S->ho1;
    for (k = 0; k < n; k++) {
        if (a <= b || (uint32_t)__builtin_popcount(lpt) >= S->max1)
            a += w[o[k]];
        else {
            lpt |= 1u << o[k];
            b += (uint32_t)((int32_t)w[o[k]] + lrry_w1d[o[k]] > 0 ? (int32_t)w[o[k]] + lrry_w1d[o[k]] : 0);
        }
    }
    lpt = lrry_split_improve(mask, w, lpt);
    if (lrry_load(mask, lpt, w, &l0, &l1) + S->stick < lrry_load(mask, c1, w, &l0, &l1))
        c1 = lpt;
    all0 = lrry_cost(mask, 0, w);
    if (c1 && lrry_cost(mask, c1, w) >= all0)
        c1 = 0;
    return c1;
}
static uint32_t lrry_prev_c1;
static uint32_t lrry_pick(uint32_t mask, const uint16_t *w)
{
    static uint32_t cmask = 0xFFFFFFFFu;
    static uint16_t cw[NVOICE], cgx;
    static int16_t cd[NVOICE];
    static uint32_t cfx;
    uint32_t i, fx = lrry_fix0((uint32_t)__builtin_popcount(mask)), same = mask == cmask && cgx == lrry_sp_gx && cfx == fx;
    for (i = 0; i < NVOICE && same; i++)
        same = !((mask >> i) & 1u) || (cw[i] == w[i] && cd[i] == lrry_w1d[i]);
    if (!same) {
        lrry_prev_c1 = lrry_split_choose(mask, w, lrry_prev_c1);
        cmask = mask;
        cgx = lrry_sp_gx;
        cfx = fx;
        for (i = 0; i < NVOICE; i++) {
            cw[i] = ((mask >> i) & 1u) ? w[i] : 0u;
            cd[i] = ((mask >> i) & 1u) ? lrry_w1d[i] : 0;
        }
    }
    return lrry_prev_c1;
}

static uint32_t vage;
static int32_t lfo_wave_of(int32_t wave, uint32_t rnd, uint32_t ph)
{
    switch (wave) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

static uint32_t lfo_rand(track_t *t)
{
    return part_rand(t, &t->lfo_rnd);
}

static uint32_t div_samples(uint32_t div);
static __attribute__((noinline)) uint32_t lfo_sync_inc(uint32_t sync)
{
    uint32_t cyc, q, r;
    cyc = div_samples(LSYNC_DIV[sync % NELEM(LSYNC_DIV)]);
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

static uint32_t lfo2_rand(uint32_t s)
{
    s = s ? s : 0x7F4A7C15u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

static void lfo_value(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1);
static void lfo_tick(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1)
{
    const int16_t *p = t->p;
    uint32_t old = l->ph;
    l->ph += p[s] ? lfo_sync_inc((uint32_t)p[s]) : LFO_INC[p[r] & 127];
    if (l->ph < old) {
        l->prev = (int16_t)(l->rnd ? (int32_t)(l->rnd >> 16) - 32768 : 0);
        l->rnd = lfo1 ? lfo_rand(t) : lfo2_rand(l->rnd);
    }
    lfo_value(t, l, r, s, lfo1);
    if (l->fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[p[r + 3u] & 127] >> 9);
        l->fade = p[r + 3u] ? clamp(l->fade + (step ? step : 1), 0, 32767) : 32767;
    }
}
static void lfo_value(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1)
{
    const int16_t *p = t->p;
    l->val = lfo_wave_of(p[r + 1u], l->rnd, l->ph);
    if (MXF(t).on && MXF(t).w[lfo1 ? MX_LWAVE : MX_L2WAVE]) {
        uint32_t x = lfo1 ? MX_LWAVE : MX_L2WAVE;
        l->val += ((lfo_wave_of(MXF(t).b[x], l->rnd, l->ph) - l->val) * (int32_t)MXF(t).w[x]) >> 15;
    }
    if (p[s + 2u])
        l->val = (l->val + 32768) >> 1;
    {
        int32_t lv = XV(t, lfo1 ? X_LFO1LVL : X_LFO2LVL);
        if (lv < 127)
            l->val = mulq15(l->val, lv < 0 ? 0 : lv * 258);
    }
    if (BYP(t, lfo1 ? BY_LFO1 : BY_LFO2))
        l->val = 0;
}
static void track_lfo_tick(track_t *t) { lfo_tick(t, &t->lfo1, P_LRATE, P_LSYNC, 1); }

static uint8_t bnotes;
static uint8_t bnotes1;
static volatile uint8_t bd_one_now;
#define VPOOL NVOICE
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t b = bd_one_now ? bnotes1 : bnotes;
#if LRRY_NOLIMIT
    (void)b;
    return NVOICE;
#endif
    return b && b < NVOICE ? b : NVOICE;
}
static uint32_t trk_nvoice_shown(const track_t *t)
{
    uint32_t b = bd_one_now ? bnotes1 : bnotes;
    return b && b < NVOICE ? b : NVOICE;
}

static uint32_t trk_vmode(const track_t *t)
{
    return (uint32_t)t->p[P_VOICE];
}

static uint32_t voices_busy(void)
{
    uint32_t i, n = 0;
    {
for (i = 0; i < NVOICE; i++)
            n += trk.v[i].active && trk.v[i].stage != 4u;
}
    return n;
}

static uint32_t lowest_held(const track_t *t)
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t i, best = NVOICE, cat = 4;
    {
        track_t *t = &trk;
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE;
        if (!(soft && t == self)) {
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u)
                continue;
            if (!v->gate)
                c = 1;
            else if (mode != V_POLY && i > 0)
                c = 2;
            else if (!soft && mode == V_POLY && i != low)
                c = 3;
            else
                continue;
            if (c < cat || (c == cat && v->age < (*pp)->v[best].age)) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
        }
    }
    return best;
}

static uint32_t voice_kills;
static void voice_kill(voice_t *v)
{
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
}

static void voice_trim(track_t *t)
{
    uint32_t i, np;
    if (!bnotes)
        return;
    np = trk_nvoice(t);
    for (i = np; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u)
            voice_kill(&t->v[i]);
}

#if LRRY_TWOCORE
static uint32_t voice_trim_now(track_t *t)
{
    uint32_t i, np, n = 0, k = 0;
    if (!bnotes)
        return 0;
    np = trk_nvoice(t);
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].stage != 4u;
    for (; n > np; n--, k++) {
        voice_t *best = 0;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &t->v[i];
            if (v->active && v->stage != 4u && (!best || (!v->gate && best->gate) || (!v->gate == !best->gate && v->age < best->age)))
                best = v;
        }
        if (!best)
            break;
        voice_kill(best);
    }
    return k;
}
#endif

static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    if (voices_busy() < VPOOL)
        return 1;
    k = voice_victim(t, soft, &vp);
    if (k == NVOICE)
        return !soft;
    voice_kill(&vp->v[k]);
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);
    return v;
}

static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    NT(2);
    voice_trim(t);
    NT(2);
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note)
            return voice_reuse(t, &t->v[i]);
        nfree += !t->v[i].active;
    }
    NT(2);
    if (nfree && voices_busy() >= VPOOL) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t)
            return &t->v[k];
        if (k < NVOICE)
            voice_kill(&vp->v[k]);
    }
    if (t->p[P_GLIDE]) {
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)
        if (!t->v[i].gate && t->v[i].stage != 4u && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    if (best == np)
        for (i = 0; i < np; i++)
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = d < 0 ? -d : d;
        v->gstep = d / ticks > 0 ? d / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

static void cycle_start(track_t *t, voice_t *v, int sounding);
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    int sounding = v->active && v->stage != 0;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, glide);
    v->apitch = t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch16;
    v->again = v->again1 = t->atg_vel * 258;
    v->stage2 = 1;
    NT(3);
    cycle_start(t, v, sounding);
    NT(4);
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->env2 = 0;
        v->vg_out = accent_gain(v->vel);
    }
    v->lraw = (uint8_t)!sounding;
    NT(5);
    if (!sounding)
        lrry_state_new((uint32_t)(v - t->v), note);
}

static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;
    voice_trim(t);
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;
            voice_start(t, v, note, nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
        } else {
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
    }
    t->mono_note = (uint8_t)note;
}

static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

static void trk_note_on_x(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = trk_vmode(t);
    if (t->p[P_MUTE])
        return;
    mod_note(t, note, vel);
    NT(1);
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any && !t->arp_ph) {
        if (!t->p[P_LTRIG])
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        t->lfo_fade = t->p[P_LFADE] ? 0 : 32767;
        if (!t->p[P_LTRIG])
            lfo_value(t, &t->lfo1, P_LRATE, P_LSYNC, 1);
        if (!t->p[P_L2TRIG])
            t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25;
        t->lfo2.fade = 0;
    }
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        NT(2);
        t->nmono = 0;
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;
        if (mode == V_MONO)
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

static void trk_note_on_now(track_t *t, uint32_t note, uint32_t vel)
{
    int mo;
    NT_RESET();
    mo = morph_begin(t, 0);
    NT(0);
    trk_note_on_x(t, note, vel);
    NT(6);
    if (mo)
        morph_end(t);
    NT(7);
}

#ifndef VS_MAX
#define VS_MAX 1u
#endif
#define VS_QN 16u
typedef struct { uint8_t note, vel; } vs_ent_t;
static vs_ent_t vs_q[VS_QN];
static uint8_t vs_qn, vs_n;
static uint32_t vs_held;
static int vs_sounding(const track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t);
    for (i = 0; i < np; i++)
        if (t->v[i].active && t->v[i].stage != 4u && t->v[i].note == note)
            return 1;
    return 0;
}
static void trk_note_on_1(track_t *t, uint32_t note, uint32_t vel)
{
    if (!t->p[P_MUTE] && !(trk_vmode(t) == V_POLY && vs_sounding(t, note))) {
        if (trk_vmode(t) == V_POLY && (vs_qn || vs_n >= VS_MAX) && vs_qn < VS_QN) {
            vs_ent_t *e = &vs_q[vs_qn++];
            e->note = (uint8_t)note;
            e->vel = (uint8_t)vel;
            vs_held++;
            return;
        }
        vs_n = (uint8_t)(vs_n + (trk_vmode(t) == V_UNISON ? trk_nvoice(t) : 1u));
    }
    trk_note_on_now(t, note, vel);
}
static __attribute__((noinline)) void vs_block(void)
{
    uint32_t i, k;
    {
        track_t *t = &trk;
        vs_n = 0;
        for (k = 0; k < vs_qn && vs_n < VS_MAX; k++) {
            vs_n++;
            trk_note_on_now(t, vs_q[k].note, vs_q[k].vel);
        }
        for (i = 0; k + i < vs_qn; i++)
            vs_q[i] = vs_q[k + i];
        vs_qn = (uint8_t)i;
    }
}
static void vs_cancel(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < vs_qn; i++)
        if (vs_q[i].note != note)
            vs_q[k++] = vs_q[i];
    vs_qn = (uint8_t)k;
}

#define trk_note_on trk_note_on_1
static void trk_note_off_1(track_t *t, uint32_t note);
#define trk_note_off trk_note_off_1

static void trk_note_off_1(track_t *t, uint32_t note)
{
    uint32_t i, mode = trk_vmode(t);
    vs_cancel(t, note);
    mono_remove(t, note);
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].note == note && t->v[i].gate) {
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
}

static void trk_all_off_1(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = !t->v[i].active ? 0 : t->v[i].stage == 4u ? 4 : 3;
    }
    t->nmono = 0;
    t->mono_note = 0;
    vs_qn = 0;
}
#define trk_all_off trk_all_off_1

static uint32_t beat_samples(void);
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;
    if (x > 49152u)
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
static void esync_coefs(const track_t *t, uint32_t a, uint32_t d, uint32_t r, uint32_t *k)
{
    const int16_t *p = t->p;
    if (p[P_ESYNC]) {
        uint32_t q = beat_samples();
        k[0] = esync_one(q, p[a], 0);
        k[1] = esync_one(q, p[d], 1);
        k[2] = esync_one(q, p[r], 2);
    } else {
        k[0] = ENV_LIN[p[a] & 127];
        k[1] = ENV_EXP[p[d] & 127];
        k[2] = ENV_EXP[p[r] & 127];
    }
}
static __attribute__((noinline)) void esync_coef(const track_t *t)
{
    esync_coefs(t, P_ATK, P_DEC, P_REL, ((track_t *)t)->esk);
}
static __attribute__((noinline)) void esync2_coef(const track_t *t)
{
    esync_coefs(t, P_FE_ATK, P_FE_DEC, P_FE_REL, ((track_t *)t)->esk2);
}

#include "cycle.c"
static void env2_tick(const track_t *t, voice_t *v)
{
    int32_t sus = (int32_t)t->p[P_FE_SUS] << 17;
    if (!v->gate && v->stage2 && v->stage2 < 3u)
        v->stage2 = 3;
    switch (v->stage2) {
    case 1:
        v->env2 += (int32_t)t->esk2[0];
        if (v->env2 >= (1 << 24)) {
            v->env2 = 1 << 24;
            v->stage2 = 2;
        }
        break;
    case 2:
        v->env2 += mulq16(sus - v->env2, t->esk2[1]);
        break;
    case 3:
        v->env2 -= mulq16(v->env2, t->esk2[2]);
        if (v->env2 < (1 << 12)) {
            v->env2 = 0;
            v->stage2 = 0;
        }
        break;
    default:
        v->env2 = 0;
        break;
    }
}

static uint32_t drift_clk;
static inline uint32_t dr_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
static inline int32_t dr_s(uint32_t x) { return (int32_t)(dr_hash(x) >> 16) - 32768; }
static inline uint32_t dr_sc(uint32_t a, uint32_t k) { return (a >> 12) * k + (((a & 4095u) * k) >> 12); }
static __attribute__((noinline)) void drift_voice(const voice_t *v, uint32_t slot, int32_t amt, int32_t *fine, int32_t *cut, int32_t *ef)
{
    uint32_t s = ((uint32_t)(uint16_t)v->mrnd << 8 | slot << 1) * 0x9E3779B9u, vs = slot * 2u;
    uint32_t len = 1024u + (dr_hash(vs + 7u) & 511u), tt = drift_clk + (dr_hash(vs + 101u) & 1023u);
    uint32_t k = tt / len, x = ((tt - k * len) << 12) / len, sm = (((x * x) >> 12) * (3u * 4096u - 2u * x)) >> 12;
    int32_t a = dr_s(vs * 0x85EBCA6Bu + k * 0xC2B2AE35u), b = dr_s(vs * 0x85EBCA6Bu + (k + 1u) * 0xC2B2AE35u);
    int32_t w = a + (((b - a) * (int32_t)sm) >> 12);
    *fine = (dr_s(s + 1u) + w) * amt * 14 / 4161536;
    *cut = dr_s(s + 2u) * amt * 320 / 4161536;
    *ef = 4096 + (dr_s(s + 3u) >> 2) * amt * 655 / 1040384;
}

static int32_t env_tick(track_t *t, voice_t *v, int32_t ef)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17;
    switch (v->stage) {
    case 1:
        v->env += (int32_t)(ef == 4096 ? t->esk[0] : dr_sc(t->esk[0], (uint32_t)(8192 - ef)));
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, ef == 4096 ? t->esk[1] : dr_sc(t->esk[1], (uint32_t)(8192 - ef)));
        break;
    case 3:
        v->env -= mulq16(v->env, ef == 4096 ? t->esk[2] : dr_sc(t->esk[2], (uint32_t)(8192 - ef)));
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:
        v->env = 0;
        v->stage = 0;
        v->active = 0;
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

static __attribute__((noinline)) void atg_voice(const track_t *t, voice_t *v, vmod_t *m)
{
    int32_t want = t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch_cur, d = want - v->apitch, g;
    if (d && !t->p[P_GLIDE]) {
        v->apitch = want;
    } else if (d) {
        int32_t st = (int32_t)(ENV_LIN[t->p[P_GLIDE] & 127] >> 14);
        if (st < 1)
            st = 1;
        v->apitch += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
    }
    m->adelta = v->apitch - v->pitch_cur;
    g = t->atg_vel * 258 - v->again1;
    v->again1 += g > -4 && g < 4 ? g : g / 4;
    g = v->again1 - v->again;
    v->again += g > -4 && g < 4 ? g : g / 4;
    m->again = v->again;
}

#define UF_TOP (UF_STEPS << 8)
#define UF_KZ (4 << 8)
#define UF_K(res) (8192 - (res) * 7600 / 127)
#define UF_K24A 7568
#define UF_K24B(res) (3135 - (((res) * 2731) >> 7))
static int16_t tune_key = TUNE_DEF;
static int16_t tune_u, tune_f;
static void tune_get(int32_t *u, int32_t *f)
{
    int32_t g = song.g[G_TUNE];
    if (g != tune_key) {
        int32_t su = 0, sf = 0;
        if (g >= TUNE_MIN && g <= TUNE_MAX && g != TUNE_DEF) {
            uint64_t x = ((uint64_t)(g > TUNE_DEF ? g : TUNE_DEF) << 30) / (uint64_t)(g > TUNE_DEF ? TUNE_DEF : g);
            uint32_t l = 0, i, w, r;
            for (i = 0; i < 24u; i++) {
                x = (x * x) >> 30;
                l <<= 1;
                if (x >= (2ull << 30)) {
                    x >>= 1;
                    l |= 1u;
                }
            }
            w = l * 192u;
            r = (uint32_t)((((uint64_t)(w & 0xFFFFFFu)) * 14794u / 1000u + (1u << 23)) >> 24);
            su = (int32_t)(w >> 24);
            sf = (int32_t)r;
            if (g < TUNE_DEF)
                su = -su, sf = -sf;
        }
        tune_key = (int16_t)g;
        tune_u = (int16_t)su;
        tune_f = (int16_t)sf;
    }
    *u = tune_u;
    *f = tune_f;
}

static void lrry_render_set(uint32_t ti, uint32_t set, int32_t *out, int32_t *outR, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (((lrj.mask & set) >> i) & 1u)
            LRRY_VCALL(0, &lrry_vs[i], lrry_voice(&lrry_pp, &lrj.vc[i], &lrry_vs[i], &lrj.m[i], out, outR, n));
}
#if LRRY_PIPELINE
static int32_t lrry_pl[2][2][CTL];
static void lrry_pp_ramps(lrry_pp_t *pp, uint32_t ti)
{
    if (pp->pa0.g != pp->pa.g || pp->pa0.side != pp->pa.side || pp->pa0.c != pp->pa.c || pp->pb0.g != pp->pb.g || pp->pb0.side != pp->pb.side || pp->pb0.c != pp->pb.c ||
        pp->pd0[0].g != pp->pd[0].g || pp->pd0[0].side != pp->pd[0].side || pp->pd0[0].c != pp->pd[0].c || pp->pd0[1].g != pp->pd[1].g || pp->pd0[1].side != pp->pd[1].side ||
        pp->pd0[1].c != pp->pd[1].c || pp->d_ramp || pp->d_dry0[0] != pp->d_dry[0] || pp->d_dry0[1] != pp->d_dry[1])
        lrry_pp_ver++;
    pp->pa0 = pp->pa; pp->pb0 = pp->pb; pp->pd0[0] = pp->pd[0]; pp->pd0[1] = pp->pd[1]; pp->d_ramp = 0;
    pp->d_dry0[0] = pp->d_dry[0]; pp->d_dry0[1] = pp->d_dry[1];
}
static uint32_t lrry_pl_nr[2];
static uint32_t lrry_pl_cur;
static uint32_t lrry_render_stage(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n, uint32_t nr)
{
    int32_t *cl = lrry_pl[lrry_pl_cur][0], *cr = lrry_pl[lrry_pl_cur][1], *pl = lrry_pl[lrry_pl_cur ^ 1u][0], *pr = lrry_pl[lrry_pl_cur ^ 1u][1];
    uint32_t open, c1 = 0, c1pre = 0, prep = 0, i, ret;
#ifdef LRRY_MASK_HOOK
    LRRY_MASK_HOOK(ti, &lrj.mask);
#endif
#ifdef LRRY_STAGE_HOOK
    LRRY_STAGE_HOOK(0);
#endif
    if (!nr && !lrj.mask && !lrry_pl_nr[lrry_pl_cur ^ 1u] && !tcr_open_set() && !tcr_pending()) {
        lrry_pl_nr[lrry_pl_cur] = 0;
        lrry_pl_cur ^= 1u;
        return 0;
    }
    STG(1);
    if (lrj.mask && tcr_go_now()) {
        uint16_t w[NVOICE];
        lrry_weights(&lrry_pp, &lrj, w);
        c1pre = lrry_pick(lrj.mask, w);
#ifdef LRRY_SPLIT_PROBE
        LRRY_SPLIT_PROBE(ti, lrj.mask, w, c1pre);
#endif
        if (c1pre)
            prep = tcr_pipe_fill(ti, c1pre);
    }
    STG(2);
    {   uint32_t t_ = TC_TICKS();
        tcr_pipe_collect(ti, pl, pr, n);
        lrry_m_col = TC_TICKS() - t_;
    }
    lrry_meas_block();
    STG(3);
#ifdef LRRY_STAGE_HOOK
    LRRY_STAGE_HOOK(1);
#endif
    open = tcr_open_set();
    if (lrry_pend & ~open)
        for (i = 0; i < NVOICE; i++)
            if (((lrry_pend & ~open) >> i) & 1u) {
                lrry_pend &= (vmask_t)~(1u << i);
                lrry_state_clear(&lrry_vs[i], lrry_pend_note[i]);
            }
    if (prep && tcr_go_post() && !open) {
        c1 = c1pre;
        tcr_pipe_post(n, c1);
    }
#ifdef LRRY_STAGE_HOOK
    LRRY_STAGE_HOOK(2);
#endif
    for (i = 0; i < CTL; i++)
        cl[i] = cr[i] = 0;
    {   uint32_t t_ = TC_TICKS();
        lrry_render_set(ti, ~(c1 | open), cl, cr, n);
        lrry_m_own = TC_TICKS() - t_;
    }
    STG(4);
    for (i = 0; i < n; i++) {
        out[i] = pl[i];
        outR[i] = pr[i];
    }
    ret = lrry_pl_nr[lrry_pl_cur ^ 1u];
    lrry_pl_nr[lrry_pl_cur] = nr;
    lrry_pl_cur ^= 1u;
    return ret;
}
#else
static void lrry_render_stage(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n)
{
#ifdef LRRY_MASK_HOOK
    LRRY_MASK_HOOK(ti, &lrj.mask);
#endif
    STG(1);
#if LRRY_TWOCORE
    uint32_t open = tcr_open_set(), c1 = 0, i;
    if (lrry_pend & ~open)
        for (i = 0; i < NVOICE; i++)
            if (((lrry_pend & ~open) >> i) & 1u) {
                lrry_pend &= (vmask_t)~(1u << i);
                lrry_state_clear(&lrry_vs[i], lrry_pend_note[i]);
            }
    if (tcr_go_now()) {
        uint16_t w[NVOICE];
        lrry_weights(&lrry_pp, &lrj, w);
        c1 = lrry_pick(lrj.mask, w);
#ifdef LRRY_SPLIT_PROBE
        LRRY_SPLIT_PROBE(ti, lrj.mask, w, c1);
#endif
        if (c1 && !tcr_voices_post(ti, n, c1))
            c1 = 0;
    }
    STG(2);
    lrry_render_set(ti, ~(c1 | open), out, outR, n);
    STG(3);
    tcr_voices_collect(ti, out, outR, n);
    STG(4);
#else
#ifdef LRRY_SPLIT_PROBE
    {
        uint16_t w[NVOICE];
        uint32_t c1;
        lrry_weights(&lrry_pp, &lrj, w);
        c1 = lrry_pick(lrj.mask, w);
        LRRY_SPLIT_PROBE(ti, lrj.mask, w, c1);
    }
#endif
    lrry_render_set(ti, ~0u, out, outR, n);
#endif
}
#endif
static uint8_t lrry_ran;
static int32_t midi_bend_q8, midi_bend_target;
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const int16_t *p = t->p;
    uint32_t i;
    const mod_win_t *mod = &MODW(t);
    const part_scr_t *scr = &pscr;
    int32_t *outR = (int32_t *)scr->bufR;
    uint32_t lrry_dec = 0;
    const int32_t damt = clamp(p[P_DRIFT], 0, 127);
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    uint32_t e2on = (mod->on && mod->e2) || p[P_FE_FLT] || XV(t, X_FE_PIT) || (p[P_TWTYPE] && XV(t, X_TW_FE));    
    uint32_t l2on = (mod->on && mod->l2) || (p[P_TWTYPE] && XV(t, X_TW_LFO2)) || p[P_L2FLT];    
    int32_t tune, tune_fine;
    int32_t bend, bend16, bend_fine;
    tune_get(&tune, &tune_fine);
    uint32_t lrry_ran0 = lrry_ran;
    lrry_ran = 0;
    lrry_dial_tick(p, !lrry_ran0);
    {
        int32_t d = midi_bend_target - midi_bend_q8;
        midi_bend_q8 += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8;
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    STG(12);
    uint32_t nr = 0, abits = atgt_bits(t);
    for (i = 0; i < n; i++)
        out[i] = outR[i] = 0;
    lrj.mask = 0;
    if (mod->on && mod->ldep < 32767)
        lfo = mulq15(lfo, mod->ldep);
    int32_t lfo_raw = lfo;
    lfo = mx_slew(t, NMSLOT, lfo);
    track_lfo_tick(t);
    lrry_lf1 = lfo;
    const int32_t lfo_s = lfo;
    if (l2on) {
        int32_t l2;
        lfo_tick(t, &t->lfo2, P_L2RATE, P_L2SYNC, 0);
        l2 = mulq15(t->lfo2.val, t->lfo2.fade);
        if (mod->on && mod->ldep2 < 32767)
            l2 = mulq15(l2, mod->ldep2);
        lrry_lf2 = mx_slew(t, NMSLOT + 1u, l2);
    }
    esync_coef(t);
    if (damt)
        drift_clk++;
    if (e2on)
        esync2_coef(t);
    STG(13);
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch, dfine = 0, dcut = 0, def = 4096, lfo = lfo_s;
        if (!v->active)
            continue;
        if (v->lraw) {
            if (lfo_raw == lfo_s)
                v->lraw = 0;
            lfo = lfo_raw;
        }
        {
            if (damt)
                drift_voice(v, i, damt, &dfine, &dcut, &def);
            env = env_tick(t, v, def);
            if (e2on)
                env2_tick(t, v);
            if (t->cy)
                cycle_tick(t, v);
            m.envq15 = env;
            m.amp1 = mulq15(env, v->vel * 258);
            if (p[P_LD_AMP] && !BYP(t, BY_LFO1))
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16) {
            int32_t d = v->pitch16 - v->pitch_cur;
            int32_t st = v->gstep ? v->gstep : (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] >> 14);
            if (st < 1)
                st = 1;
            v->pitch_cur += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
        }
        if (!env && !m.amp0 && v->stage == 2)
            continue;
        pitch = v->pitch_cur + tune + bend16 + ((lfo * DEP_AMT(p[P_LD_PIT]) * 3) >> 15) + ((m.envq15 * DEP_AMT(p[P_ED_PIT]) * 3) >> 15) +
                (XV(t, X_FE_PIT) ? (E2Q(t, v) * DEP_AMT(XV(t, X_FE_PIT)) * 3) >> 15 : 0);
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = pitch_inc(m.pitch16);
        m.fine = v->fine + tune_fine + bend_fine + dfine;
        if (m.fine)
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        m.cutoff = ((lfo * DEP_AMT(p[P_LD_FLT])) >> 7) + (p[P_L2FLT] ? (lrry_lf2 * DEP_AMT(p[P_L2FLT])) >> 7 : 0) +
                   (((E2Q(t, v)) * DEP_AMT(p[P_FE_FLT])) >> 7);
        m.acc1 = 0;
        m.vg = accent_gain(v->vel);
        m.vg0 = v->vg_out;
        v->vg_out = m.vg;
        m.cutoff += dcut;
        m.shape = (64 << 8) + ((lfo * DEP_AMT(p[P_LD_TIMBRE])) >> 7) + ((m.envq15 * DEP_AMT(p[P_ED_TIMBRE])) >> 7);
        m.amask = abits;
        if (abits)
            atg_voice(t, v, &m);
        STG(17);
        if (mod->on) {
            mod_voice(t, v, &m, m.fine);
            if (t->cy)
                mod_cycle_voice(t, v, &m, m.fine);
            t->venv = m.envq15;
        }
        STG(15);
        m.ucut = m.ucn = UF_TOP;
        {
            lrry_vc_t lc;
            if (!lrry_dec) {
                lrry_pp_t *pp = &lrry_pp;
                if (!LRRY_NO_DECODE_CACHE && lrry_key_ok && !pp->pan_moving && lrry_same(t->p, lrry_key, EXT_P_LEN)) {
#if LRRY_PIPELINE
                    lrry_pp_ramps(pp, 0u);
#else
                    pp->pa0 = pp->pa; pp->pb0 = pp->pb; pp->pd0[0] = pp->pd[0]; pp->pd0[1] = pp->pd[1]; pp->d_ramp = 0;
                    pp->d_dry0[0] = pp->d_dry[0]; pp->d_dry0[1] = pp->d_dry[1];
#endif
                } else {
#if LRRY_PIPELINE
                    lrry_pp_ver++;
#endif
                    lrry_decode(t, pp);
                    lrry_copy(lrry_key, t->p, EXT_P_LEN);
                    lrry_key_ok = 1;
                }
                if (!lrry_ran0) {
#if LRRY_PIPELINE
                    lrry_pp_ramps(pp, 0u);
#else
                    pp->pa0 = pp->pa; pp->pb0 = pp->pb; pp->pd0[0] = pp->pd[0]; pp->pd0[1] = pp->pd[1]; pp->d_ramp = 0;
                    pp->d_dry0[0] = pp->d_dry[0]; pp->d_dry0[1] = pp->d_dry[1];
#endif
                }
                lrry_ran = 1;
                lrry_dec = 1;
                STG(14);
            }
            lrry_voice_ctl(t, v, &m, &lrry_pp, lrry_dial[0], i, &lc);
            STG(16);
            lrj.vc[i] = lc;
            lrj.m[i] = m;
            lrj.mask |= 1u << i;
            nr++;
            continue;
        }
    }
#if LRRY_PIPELINE
    nr = lrry_render_stage(0u, out, outR, n, nr);
#else
    if (lrj.mask)
        lrry_render_stage(0u, out, outR, n);
#endif
    return nr;
}
