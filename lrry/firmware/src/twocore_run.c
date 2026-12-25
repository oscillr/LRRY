/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (L/RRY). Part of L/RRY, a modified version of Felucca. */

#define TCR_FRAME_TICKS 544u
#define TCR_BLOCK_TICKS (CTL * TCR_FRAME_TICKS)
#define TCR_HALF_TICKS (HALF_FRAMES * TCR_FRAME_TICKS)
#define TCR_BLOCKS (HALF_FRAMES / CTL)
#define TCR_SLACK_TICKS (TCR_HALF_TICKS / 20u)
#define TCR_NEED_MAX 200000u
#define TCR_ANSWER_US 100u
#define TCR_ANSWER_TICKS (TCR_ANSWER_US * TC_TICKS_PER_US)
#define TCR_LATE_RUN 4u
#define TCR_VLATE_RUN 0u
#define TCR_VWIN_K 0u
#define TCR_VWIN_MS 2000u
#define TCR_VWIN_TICKS (TCR_VWIN_MS * TC_TICKS_PER_US * 1000u)
#define TCR_VWIN_MAX 16u
#define TCR_FLOOR_BLOCKS 128u
#define TCR_CALM_MS 10000u
#define TCR_CALM_TICKS (TCR_CALM_MS * 1000u * TC_TICKS_PER_US)

#if TC_MEAS
typedef struct { uint32_t slack, calm_ticks, lrun, vrun, vwin_k, vwin_ticks, floor, nocore1; } tcm_cfg_t;
static tcm_cfg_t tcm_cfg = { TCR_SLACK_TICKS, TCR_CALM_TICKS, TCR_LATE_RUN, TCR_VLATE_RUN, TCR_VWIN_K, TCR_VWIN_TICKS, 0u, 0u };
#define TCR_SLACK_NOW tcm_cfg.slack
#define TCR_CALM_NOW tcm_cfg.calm_ticks
#define TCR_LATE_NOW tcm_cfg.lrun
#define TCR_VLATE_NOW tcm_cfg.vrun
#define TCR_VWINK_NOW tcm_cfg.vwin_k
#define TCR_VWINT_NOW tcm_cfg.vwin_ticks
#define TCR_FLOOR_NOW tcm_cfg.floor
#define TCR_NOCORE1_NOW tcm_cfg.nocore1
#define TCR_OR_NOCORE1 || tcm_cfg.nocore1
#define TCR_AND_NOT_NOCORE1 && !tcm_cfg.nocore1
#else
#define TCR_SLACK_NOW TCR_SLACK_TICKS
#define TCR_CALM_NOW TCR_CALM_TICKS
#define TCR_LATE_NOW TCR_LATE_RUN
#define TCR_VLATE_NOW TCR_VLATE_RUN
#define TCR_VWINK_NOW TCR_VWIN_K
#define TCR_VWINT_NOW TCR_VWIN_TICKS
#define TCR_FLOOR_NOW 0u
#define TCR_OR_NOCORE1
#define TCR_AND_NOT_NOCORE1
#endif
_Static_assert(TCR_VWIN_K <= TCR_VWIN_MAX && (TCR_VWIN_MAX & (TCR_VWIN_MAX - 1u)) == 0, "twocore_run.c: the window's ring");

_Static_assert(HALF_FRAMES % CTL == 0 && TCR_BLOCKS >= 1, "twocore_run.c: a half is whole blocks");
_Static_assert((NVOICE == 8 || NVOICE == 12 || NVOICE == 16) && LRRY_C1_MAX <= 8u && LRRY_C1_MAX <= NVOICE, "twocore_run.c: one part, 8 voices (12 in the bench build), a job carries at most LRRY_C1_MAX of them");

#include "budget.h"

typedef struct {
    uint32_t blocks;
    uint32_t in_time;
    uint32_t late;
    uint32_t vlate;
    uint32_t silent;
    uint32_t wait;
    uint32_t own;
    uint32_t refused;
    uint32_t noanswer;
    uint32_t pause_g21;
    uint32_t pauses, resumes;
    uint32_t trims;
    uint32_t vlate_ok;
    uint32_t pause_fault, pause_run, pause_win, pause_late;
} tc_stat_t;
static tc_stat_t tcs TC_BSS;

typedef struct {
    uint32_t t0;
    uint32_t dl;
    uint32_t lim;
    uint32_t job;
    uint32_t open;
    uint32_t pause_t;
    uint32_t c1f, c1v, g;
    uint32_t t1f, t1v, tg;
    uint8_t blk;
    uint8_t t0_ok, cost_ok;
    uint8_t skip2;
    uint8_t go;
    uint8_t a_lo, a_hi;
    vmask_t c1set;
    vmask_t open_set;
    vmask_t fade_mask;
    vmask_t sil;
    uint8_t got;
    uint8_t paused;
    uint16_t late_run, vlate_run;
    uint8_t vw_i, vw_n;
    uint32_t vw_t[TCR_VWIN_MAX];
    uint8_t fade2;
    uint8_t trim;
    uint8_t trim_on;
    uint8_t two;
    uint8_t nott;
#if LRRY_PIPELINE
    uint8_t pbuf;
    uint32_t pj;
    vmask_t pset;
    uint32_t cj;
    vmask_t psil;
    volatile uint32_t dl_job;
    uint32_t fill_arg;
    uint32_t fill_dl, fill_lim;
    uint32_t pdl, plim;
    uint8_t fill_nott, pnott;
    uint8_t pp_ok[2];
    uint32_t pp_ver[2], pp_hash[2];
    uint32_t pp_copies;
#endif
#if TC_MEAS
    uint8_t own_why;
    uint16_t fl_n;
    uint32_t cap;
    uint32_t fl_cur, fl_prev;
#endif
} tcr_t;
static tcr_t tcr TC_BSS;

#if TC_MEAS
enum { TCM_OWN_DOWN, TCM_OWN_PARK, TCM_OWN_PAUSE, TCM_OWN_DL, TCM_OWN_FL, TCM_OWN_NOV, TCM_OWN_N };
#define TCM_NB 8u
#define TCM_NEV 16u
typedef struct { uint32_t blk, at, a1, a2; int32_t sd, rt, mg; } tcm_ev_t;
typedef struct {
    uint32_t clr;
    uint32_t b0;
    uint32_t posted, own[TCM_OWN_N];
    uint32_t n, badclk;
    uint32_t sd_max, rt_max;
    int32_t mg_min;
    uint64_t sd_sum, rt_sum;
    int64_t mg_sum;
    uint32_t hsd[TCM_NB], hrt[TCM_NB], hmg[TCM_NB];
    uint32_t nv, vsd_max, vrt_max, vblk[TCR_BLOCKS];
    uint64_t vrt_sum;
    uint64_t st_sum[TCR_BLOCKS], dl_sum[TCR_BLOCKS];
    uint32_t nb[TCR_BLOCKS], st_max;
    uint32_t hacc, hpk;
    uint32_t ev_n;
    tcm_ev_t ev[TCM_NEV];
} tcm_t;
static tcm_t tcm TC_BSS;
static struct { uint32_t t_post, t0, blk, at, a1, a2; uint8_t vl; } tcj TC_BSS;
static const int32_t TCM_E_SD[TCM_NB - 1u] = { 2 * 24, 5 * 24, 10 * 24, 25 * 24, 50 * 24, 100 * 24, 250 * 24 };
static const int32_t TCM_E_RT[TCM_NB - 1u] = { 100 * 24, 150 * 24, 200 * 24, 300 * 24, 400 * 24, 600 * 24, 900 * 24 };
static const int32_t TCM_E_MG[TCM_NB - 1u] = { -500 * 24, -100 * 24, 0, 100 * 24, 250 * 24, 500 * 24, 1000 * 24 };
static uint32_t tcm_bin(int32_t v, const int32_t *e)
{
    uint32_t i = 0;
    while (i < TCM_NB - 1u && v >= e[i])
        i++;
    return i;
}
static void tcm_half(void)
{
    if (tcm.hacc > tcm.hpk)
        tcm.hpk = tcm.hacc;
    tcm.hacc = 0;
}
static void tcm_collect(uint32_t j)
{
    int32_t sd, rt, mg;
    uint32_t ts, te;
    if (TC_LD(&tc_mb.mj) != j || TC_LD(&tc_mb.bad_job) == j)
        return;
    ts = TC_LD(&tc_mb.t_seen);
    te = TC_LD(&tc_mb.t_end);
    sd = (int32_t)(ts - tcj.t_post);
    rt = (int32_t)(te - ts);
    mg = (int32_t)(tcr.dl - te);
    if (sd < 0 || rt < 0 || sd > (int32_t)(4u * TCR_HALF_TICKS) || rt > (int32_t)(4u * TCR_HALF_TICKS)) {
        tcm.badclk++;
        return;
    }
    tcm.n++;
    {
        uint32_t b = tcj.blk % TCR_BLOCKS, st = ts - tcj.t0;
        tcm.nb[b]++;
        tcm.st_sum[b] += st;
        tcm.dl_sum[b] += tcr.dl - tcj.t0;
        if (st > tcm.st_max && st < 4u * TCR_HALF_TICKS)
            tcm.st_max = st;
    }
    tcm.hsd[tcm_bin(sd, TCM_E_SD)]++;
    tcm.hrt[tcm_bin(rt, TCM_E_RT)]++;
    tcm.hmg[tcm_bin(mg, TCM_E_MG)]++;
    if ((uint32_t)sd > tcm.sd_max)
        tcm.sd_max = (uint32_t)sd;
    if ((uint32_t)rt > tcm.rt_max)
        tcm.rt_max = (uint32_t)rt;
    if (tcm.n == 1u || mg < tcm.mg_min)
        tcm.mg_min = mg;
    tcm.sd_sum += (uint32_t)sd;
    tcm.rt_sum += (uint32_t)rt;
    tcm.mg_sum += mg;
    tcm.hacc += (uint32_t)rt;
    if ((uint32_t)rt > tcr.fl_cur)
        tcr.fl_cur = (uint32_t)rt;
    if (tcj.vl) {
        tcm_ev_t *e = &tcm.ev[tcm.ev_n++ % TCM_NEV];
        tcm.nv++;
        tcm.vblk[tcj.blk % TCR_BLOCKS]++;
        tcm.vrt_sum += (uint32_t)rt;
        if ((uint32_t)rt > tcm.vrt_max)
            tcm.vrt_max = (uint32_t)rt;
        if ((uint32_t)sd > tcm.vsd_max)
            tcm.vsd_max = (uint32_t)sd;
        e->blk = tcj.blk, e->at = tcj.at - tcm.b0, e->a1 = tcj.a1, e->a2 = tcj.a2, e->sd = sd, e->rt = rt, e->mg = mg;
    }
}
static void tcm_clear(void)
{
    uint32_t b0 = tcs.blocks - 1u;
    memset(&tcm, 0, sizeof tcm);
    tcm.b0 = b0;
    tcr.fl_n = 0, tcr.fl_cur = tcr.fl_prev = 0;
}
#endif

#ifndef TC_CTX_SECT
#define TC_CTX_SECT
#endif
typedef struct {
    lrry_pp_t pp;
    uint32_t mask;
    uint32_t n;
    uint32_t id[LRRY_C1_MAX];
    lrry_vc_t vc[LRRY_C1_MAX];
    vmod_t m[LRRY_C1_MAX];
} __attribute__((aligned(64))) tc_ctx_t;
#if LRRY_PIPELINE
static tc_ctx_t tc_ctxs[2] TC_CTX_SECT;
#define TC_CTXJ(j) (tc_ctxs[(j) & 1u])
#else
static tc_ctx_t tc_ctx TC_CTX_SECT;
#define TC_CTXJ(j) (tc_ctx)
#endif
static int32_t tc_acc[2][CTL] __attribute__((aligned(64)));

static uint32_t tc_ctx_hash(const tc_ctx_t *c)
{
    const uint32_t *w = (const uint32_t *)c;
    uint32_t i, h = 0x811C9DC5u, n = c->n < LRRY_C1_MAX ? c->n : LRRY_C1_MAX;
    for (i = 0; i < __builtin_offsetof(tc_ctx_t, vc) / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    w = (const uint32_t *)c->vc;
    for (i = 0; i < n * sizeof c->vc[0] / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    w = (const uint32_t *)c->m;
    for (i = 0; i < n * sizeof c->m[0] / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    return (h ^ h >> 16) & 0xFFFFu;
}

static void tc_job_refuse(void)
{
    TC_ST(&tc_mb.bad_job, TC_LD(&tc_mb.job));
    TC_SYNC();
    TC_ST(&tc_mb.bad, TC_LD(&tc_mb.bad) + 1u);
}

#if LRRY_PIPELINE
static void tc_job_run(uint32_t arg)
{
    uint32_t n = arg & 0xFFu, i;
    tc_ctx_t *c = &tc_ctxs[(arg >> 8) & 1u];
    TC_PROBE(2);
    if (tc_ctx_hash(c) != arg >> 16 || n != CTL) {
        tc_job_refuse();
        return;
    }
    TC_PROBE(3);
    for (i = 0; i < CTL; i++)
        tc_acc[0][i] = tc_acc[1][i] = 0;
    for (i = 0; i < c->n && i < LRRY_C1_MAX; i++)
        if (c->id[i] < NVOICE) {
#if TC_MEAS
            tc_probe[2] = i;
#endif
            TC_PROBE(4);
            LRRY_VCALL(1, &lrry_vs[c->id[i]], lrry_voice(&c->pp, &c->vc[i], &lrry_vs[c->id[i]], &c->m[i], tc_acc[0], tc_acc[1], CTL));
            TC_PROBE(5);
        }
    TC_PROBE(6);
}
#else
static void tc_job_run(uint32_t arg)
{
    uint32_t n = arg & 0xFFFFu, i;
    if (tc_ctx_hash(&tc_ctx) != arg >> 16 || n != CTL) {
        tc_job_refuse();
        return;
    }
    for (i = 0; i < CTL; i++)
        tc_acc[0][i] = tc_acc[1][i] = 0;
    for (i = 0; i < tc_ctx.n && i < LRRY_C1_MAX; i++)
        if (tc_ctx.id[i] < NVOICE)
            LRRY_VCALL(1, &lrry_vs[tc_ctx.id[i]], lrry_voice(&tc_ctx.pp, &tc_ctx.vc[i], &lrry_vs[tc_ctx.id[i]], &tc_ctx.m[i], tc_acc[0], tc_acc[1], CTL));
}
#endif

#define TCR_TRUE(x) (((x) * 100u + BUDGET_DL_MARGIN - 1u) / BUDGET_DL_MARGIN)
static uint32_t tcr_deadline(uint32_t now, int *nofit)
{
    uint32_t k = tcr.blk, c1, c2, need, dl, cap, a1 = tcr.a_lo, a2 = tcr.a_hi;
    if (k == 0 || !tcr.cost_ok) {
        part_dl(&trk, &tcr.c1f, &tcr.c1v);
        tcr.g = global_cost_dl();
        tcr.two = (uint8_t)bd_two_now();
        tcr.t1f = TCR_TRUE(tcr.c1f), tcr.t1v = TCR_TRUE(tcr.c1v), tcr.tg = TCR_TRUE(tcr.g);
        tcr.cost_ok = 1;
    }
#if TC_MEAS
    tcj.a1 = a1, tcj.a2 = a2;
#endif
    c1 = tcr.c1f + a1 * tcr.c1v;
    c2 = a2 * tcr.c1v;
    need = c2 + tcr.g + (TCR_BLOCKS - 1u - k) * (tcr.two ? c1 + tcr.g : c1 + c2 + tcr.g);
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
    dl = cap - TCR_SLACK_NOW;
    {
        uint32_t rest = need > c2 ? need - c2 : 0u, rt, c1t = tcr.t1f + a1 * tcr.t1v, c2t = a2 * tcr.t1v;
        int32_t lo, lt;
        rt = tcr.tg + (TCR_BLOCKS - 1u - k) * (tcr.two ? c1t + tcr.tg : c1t + c2t + tcr.tg);
        rt = rt > TCR_NEED_MAX ? TCR_NEED_MAX : rt;
        lo = (int32_t)TCR_HALF_TICKS - (int32_t)(rest * TCR_BLOCK_TICKS / 10000u);
        lt = (int32_t)TCR_HALF_TICKS - (int32_t)(rt * TCR_BLOCK_TICKS / 10000u) - (int32_t)TCR_SLACK_NOW;
        lo = lt > lo ? lt : lo;
        lo = lo < (int32_t)TCR_HALF_TICKS ? lo : (int32_t)TCR_HALF_TICKS;
        tcr.lim = tcr.t0 + (uint32_t)lo;
    }
    *nofit = 0;
#if TC_MEAS
    tcr.cap = cap;
    if (TCR_FLOOR_NOW) {
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev;
        if (rm && (int32_t)(dl - now) > 0) {
            uint32_t tgt = now + rm + TCR_SLACK_NOW;
            if ((int32_t)(now + rm - cap) > 0)
                *nofit = 1;
            else if ((int32_t)(tgt - dl) > 0)
                dl = (int32_t)(tgt - cap) > 0 ? cap : tgt;
        }
    }
#else
    (void)now;
#endif
    return dl;
}

static uint32_t tcr_deadline_true(uint32_t now, uint32_t dl)
{
    uint32_t k = tcr.blk, c1, c2, need, cap, dt;
    c1 = tcr.t1f + tcr.a_lo * tcr.t1v;
    c2 = tcr.a_hi * tcr.t1v;
    need = c2 + tcr.tg + (TCR_BLOCKS - 1u - k) * (c1 + tcr.tg);
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
    dt = cap - TCR_SLACK_NOW;
#if TC_MEAS
    if (TCR_FLOOR_NOW) {
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev;
        if (rm) {
            if ((int32_t)(now + rm - cap) > 0)
                return dl;
            if ((int32_t)(now + rm + TCR_SLACK_NOW - dt) > 0)
                dt = (int32_t)(now + rm + TCR_SLACK_NOW - cap) > 0 ? cap : now + rm + TCR_SLACK_NOW;
        }
    }
#endif
    if ((int32_t)(dt - now) > 0 && (int32_t)(dt - tcr.lim) < 0)
        return dt;
    return dl;
}
static uint32_t tcr_post_deadline(uint32_t now, int *nofit)
{
    uint32_t dl = tcr_deadline(now, nofit);
    if (tcr.two && (int32_t)(dl - now) <= 0 && !*nofit)
        dl = tcr_deadline_true(now, dl);
    return dl;
}

static void tc_half_begin(uint32_t t0)
{
    tcr.t0 = t0;
    tcr.t0_ok = 1;
    tcr.blk = 0;
#if TC_MEAS
    tcm_half();
#endif
}

static uint8_t tc_say;
static uint8_t tc_boot_looked;
static void tc_trim_poll(void)
{
    uint8_t on = tcr.paused || tc.failed;
    if (on && !tcr.trim_on) {
        tcr.trim = 1u;
        tc_say = 1;
    }
    tcr.trim_on = on;
    if (!tc_boot_looked) {
        tc_boot_looked = 1;
        if (TC_AUTO_ARM && !tc.up && !tc.failed)
            tc_say = 1;
    }
}

enum { TCR_PW_FAULT, TCR_PW_RUN, TCR_PW_WIN, TCR_PW_LATE };
static void tcr_pause(uint32_t now, uint32_t why)
{
    if (!tcr.paused) {
        tcr.paused = 1;
        tcr.pause_t = now;
        tcs.pauses++;
        if (why == TCR_PW_FAULT)
            tcs.pause_fault++;
        else if (why == TCR_PW_RUN)
            tcs.pause_run++;
        else if (why == TCR_PW_WIN)
            tcs.pause_win++;
        else
            tcs.pause_late++;
    }
}

static void tcr_vlate_done(uint32_t now)
{
    uint32_t k = TCR_VWINK_NOW, win = 0;
    if (k > TCR_VWIN_MAX)
        k = TCR_VWIN_MAX;
    if (k) {
        if (tcr.vw_n && (uint32_t)(now - tcr.vw_t[(tcr.vw_i - 1u) % TCR_VWIN_MAX]) > TCR_VWINT_NOW)
            tcr.vw_n = 0;
        tcr.vw_t[tcr.vw_i % TCR_VWIN_MAX] = now;
        tcr.vw_i = (uint8_t)((tcr.vw_i + 1u) % TCR_VWIN_MAX);
        if (tcr.vw_n < TCR_VWIN_MAX)
            tcr.vw_n++;
        win = tcr.vw_n >= k && (uint32_t)(now - tcr.vw_t[(tcr.vw_i - k) % TCR_VWIN_MAX]) <= TCR_VWINT_NOW;
    }
    if (TCR_VLATE_NOW && ++tcr.vlate_run >= TCR_VLATE_NOW)
        tcr_pause(now, TCR_PW_RUN);
    else if (win)
        tcr_pause(now, TCR_PW_WIN);
    else
        tcs.vlate_ok++;
}

static void tcr_settle(void)
{
    if (!tcr.open)
        return;
#if LRRY_PIPELINE
    if (tcr.open == tcr.pj)
        return;
#endif
    if (!tc.up) {
        uint32_t a = tc_answer(tcr.open);
        if (a == TCA_CLAIMED || a == TCA_BAD) {
            tcr.fade2 = 1;
            tcr.fade_mask = tcr.open_set;
        }
        tcr.open = 0;
        tcr.open_set = 0;
    } else if (tc_closed()) {
#if TC_MEAS
        tcm_collect(tcr.open);
#endif
        tcr.open = 0;
        tcr.open_set = 0;
    }
}

static void tcr_play_hi(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n)
{
    lrry_render_set(ti, tcr.c1set, out, outR, n);
}
static uint32_t tcr_open_set(void) { return tcr.open ? tcr.open_set : 0u; }
static uint32_t tcr_go_now(void) { return tcr.go; }
static uint32_t tcr_open_now(void) { return tcr.open != 0u; }

static void tcr_begin(uint32_t n)
{
    uint32_t now = TC_TICKS(), i;
    (void)n;
    tcs.blocks++;
    tcr.job = 0;
    tcr.skip2 = 0;
    tcr.got = 0;
    tcr.a_lo = tcr.a_hi = 0;
    tcr.c1set = 0;
    tcr.sil = 0;
#if TC_MEAS
    if (tcm.clr)
        tcm_clear();
#endif
    if (!tcr.t0_ok) {
        tcr.t0 = now;
        tcr.t0_ok = 1;
    }
#if TC_MEAS
    if (++tcr.fl_n >= TCR_FLOOR_BLOCKS)
        tcr.fl_n = 0, tcr.fl_prev = tcr.fl_cur, tcr.fl_cur = 0;
#endif
    tcr_settle();
    if (tcr.fade2) {
        tcr.fade2 = 0;
        for (i = 0; i < NVOICE; i++)
            if (((tcr.fade_mask >> i) & 1u) && trk.v[i].active && trk.v[i].stage != 4u)
                voice_kill(&trk.v[i]);
    }
    {
        uint8_t one = (uint8_t)(!tc.up || tc.park || tcr.paused TCR_OR_NOCORE1);
        if (one && !bd_one_now)
            tcr.trim = 1u;
        bd_one_now = one;
    }
    if (tcr.trim & 1u) {
        tcr.trim &= (uint8_t)~1u;
        tcs.trims += voice_trim_now(&trk);
    }
    if (tcr.paused && (int32_t)(now - tcr.pause_t - TCR_CALM_NOW) >= 0) {
        tcr.paused = 0;
        tcr.late_run = tcr.vlate_run = 0;
        tcr.vw_n = 0;
        tcs.resumes++;
    }
#if LRRY_PIPELINE
    tcr.cj = 0;
    tcr.psil = 0;
    tcr.go = (uint8_t)(tc.up && !tc.park && !tcr.paused TCR_AND_NOT_NOCORE1);
#else
    tcr.go = (uint8_t)(tc.up && !tc.park && !tcr.paused && !tcr.open TCR_AND_NOT_NOCORE1);
#endif
#if TC_MEAS
    tcr.own_why = !tc.up || TCR_NOCORE1_NOW ? TCM_OWN_DOWN : tc.park ? TCM_OWN_PARK : tcr.paused ? TCM_OWN_PAUSE : TCM_OWN_DL;
#endif
}

#if !LRRY_PIPELINE
static uint32_t tcr_voices_post(uint32_t ti, uint32_t n, uint32_t c1set)
{
    uint32_t now, dl, k, i;
    int nofit;
    tcr.a_hi = (uint8_t)__builtin_popcount(c1set);
    tcr.a_lo = (uint8_t)__builtin_popcount(lrj.mask & ~c1set);
    if (!c1set || !tcr.go || tcr.a_hi > LRRY_C1_MAX) {
        tcr.a_hi = 0;
        tcr.a_lo = (uint8_t)__builtin_popcount(lrj.mask);
        return 0;
    }
    now = TC_TICKS();
    dl = tcr_post_deadline(now, &nofit);
    tcr.nott = 0;
#if LRRY_NOLIMIT
    dl = tcr.lim = tcr.t0 + TCR_HALF_TICKS;
    tcr.nott = 1;
    nofit = 0;
#else
    if (tcr.two && ((int32_t)(dl - now) <= 0 || nofit)) {
        tcr.nott = 1;
        dl = tcr.lim;
        nofit = 0;
    }
#endif
    if ((int32_t)(dl - now) <= 0 || nofit) {
#if TC_MEAS
        tcr.own_why = TCM_OWN_DL;
        if (nofit)
            tcr.own_why = TCM_OWN_FL;
#endif
        tcr.a_hi = 0;
        tcr.a_lo = (uint8_t)__builtin_popcount(lrj.mask);
        return 0;
    }
    tc_ctx.pp = lrry_pp;
    tc_ctx.mask = c1set;
    tc_ctx.n = tcr.a_hi;
    for (k = 0, i = 0; i < NVOICE; i++)
        if ((c1set >> i) & 1u) {
            tc_ctx.id[k] = i;
            tc_ctx.vc[k] = lrj.vc[i];
            tc_ctx.m[k] = lrj.m[i];
            k++;
        }
    tcr.dl = dl;
#if TC_MEAS
    tcj.t_post = TC_TICKS();
    tcj.blk = tcr.blk;
    tcj.t0 = tcr.t0;
    tcj.at = tcs.blocks;
    tcj.vl = 0;
    tcm.posted++;
#endif
    tcr.job = tc_post(n | (uint32_t)tc_ctx_hash(&tc_ctx) << 16);
    tcr.open = tcr.job;
    tcr.open_set = (vmask_t)c1set;
    tcr.c1set = (vmask_t)c1set;
    return tcr.job;
}
#endif

static void tcr_fault(uint32_t why, uint32_t ti, int32_t *out, int32_t *outR, uint32_t n)
{
    tc_fail(why);
    tcs.refused++;
    tcr_settle();
    tcr_play_hi(ti, out, outR, n);
}
static void tcr_add_acc(int32_t *out, int32_t *outR, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        out[i] += tc_acc[0][i];
        outR[i] += tc_acc[1][i];
    }
}
static void tcr_end(void)
{
    if (!tcr.got) {
        if (tcr.open)
            tcs.wait++;
        else {
            tcs.own++;
#if TC_MEAS
            tcm.own[tcr.own_why]++;
#endif
        }
    }
    if (tcr.blk < TCR_BLOCKS - 1u)
        tcr.blk++;
}

static void tcr_voices_collect(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n)
{
    uint32_t j = tcr.job, a, lim = tcr.lim, t1;
    int vl = 0;
    int noans = 0;
    tcr.got = 1;
    if (!j) {
        if (tcr.open) {
            tcs.wait++;
            if (lrj.mask & tcr.open_set) {
                tcs.silent++;
                tcr.skip2 = 1;
                tcr.sil = (vmask_t)(lrj.mask & tcr.open_set);
            }
        } else {
            tcs.own++;
#if TC_MEAS
            tcm.own[tcr.own_why]++;
#endif
            tcr_play_hi(ti, out, outR, n);
        }
        return;
    }
    while ((a = tc_answer(j)) == TCA_NONE || a == TCA_CLAIMED)
        if ((int32_t)(TC_TICKS() - tcr.dl) >= 0)
            break;
    if (a == TCA_NONE || a == TCA_CLAIMED) {
        tc_take(j);
        t1 = TC_TICKS() + TCR_ANSWER_TICKS;
        if ((int32_t)(t1 - lim) > 0)
            t1 = lim;
        while ((a = tc_answer(j)) == TCA_NONE && (int32_t)(TC_TICKS() - t1) < 0)
            ;
        if (a == TCA_YIELD && tcr.nott) {
            tcs.late++;
            tcs.silent++;
            tcr.open = 0;
            tcr.open_set = 0;
            tcr.skip2 = 1;
            tcr.sil = tcr.c1set;
            tcs.pause_g21++;
            return;
        }
        if (a == TCA_YIELD) {
            tcs.late++;
            tcr.open = 0;
            tcr.open_set = 0;
            tcr.vlate_run = 0;
            if (++tcr.late_run >= TCR_LATE_NOW)
                tcs.pause_g21++, tcr.late_run = 0;
            tcr_play_hi(ti, out, outR, n);
            return;
        }
        if (a == TCA_CLAIMED || a == TCA_NONE) {
            if (a == TCA_NONE)
                tcs.noanswer++, noans = 1;
            while ((a = tc_answer(j)) == TCA_CLAIMED || a == TCA_NONE)
                if ((int32_t)(TC_TICKS() - lim) >= 0)
                    break;
            vl = 1;
            tcs.vlate++;
#if TC_MEAS
            tcj.vl = 1;
#endif
            tcr.late_run = 0;
            if (a == TCA_YIELD) {
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                tcr.open = 0;
                tcr.open_set = 0;
                tcr_play_hi(ti, out, outR, n);
                return;
            }
            if (a == TCA_CLAIMED || a == TCA_NONE) {
                if (a == TCA_NONE)
                    tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                else
                    tcs.pause_g21++;
                tcs.silent++;
                tcr.skip2 = 1;
                tcr.sil = tcr.c1set;
                return;
            }
            if (noans || a != TCA_DONE || TC_LD(&tc_mb.bad))
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
            else
                tcr_vlate_done(TC_TICKS());
        }
    }
    if (a == TCA_DONE && !TC_LD(&tc_mb.bad)) {
        if (!vl) {
            tcs.in_time++;
            tcr.late_run = tcr.vlate_run = 0;
        }
#if TC_MEAS
        tcm_collect(j);
#endif
        tcr.open = 0;
        tcr.open_set = 0;
        tcr_add_acc(out, outR, n);
        return;
    }
    if (vl)
        tcs.vlate--;
    tcr_fault(a == TCA_BAD ? TCR_BADWORD : TCR_BADJOB, ti, out, outR, n);
}

#if LRRY_PIPELINE
static uint32_t tcr_pending(void) { return tcr.pj; }
static uint32_t tcr_go_post(void) { return tc.up && !tc.park && !tcr.paused && !tcr.open TCR_AND_NOT_NOCORE1; }

#define TCR_FNV(h, w) (((h) ^ (w)) * 0x01000193u)
static uint32_t tcr_hash_pp(const tc_ctx_t *c)
{
    const uint32_t *w = (const uint32_t *)c;
    uint32_t i, h = 0x811C9DC5u;
    for (i = 0; i < sizeof c->pp / 4u; i++)
        h = TCR_FNV(h, w[i]);
    return h;
}
static uint32_t tcr_hash_rest(const tc_ctx_t *c, uint32_t h)
{
    const uint32_t *w = (const uint32_t *)c;
    uint32_t i, n = c->n < LRRY_C1_MAX ? c->n : LRRY_C1_MAX;
    for (i = sizeof c->pp / 4u; i < __builtin_offsetof(tc_ctx_t, vc) / 4u; i++)
        h = TCR_FNV(h, w[i]);
    w = (const uint32_t *)c->vc;
    for (i = 0; i < n * sizeof c->vc[0] / 4u; i++)
        h = TCR_FNV(h, w[i]);
    w = (const uint32_t *)c->m;
    for (i = 0; i < n * sizeof c->m[0] / 4u; i++)
        h = TCR_FNV(h, w[i]);
    return (h ^ h >> 16) & 0xFFFFu;
}
static uint32_t tcr_pipe_fill(uint32_t ti, uint32_t c1set)
{
    uint32_t j = tc.job + 1u, k, i;
    tc_ctx_t *c = &TC_CTXJ(j);
    if ((uint32_t)__builtin_popcount(c1set) > LRRY_C1_MAX)
        return 0;
    {
        int nofit;
        uint32_t now = TC_TICKS(), dl, sb = tcr.blk, st0 = tcr.t0;
        tcr.a_hi = (uint8_t)__builtin_popcount(c1set);
        tcr.a_lo = (uint8_t)__builtin_popcount(lrj.mask & ~c1set);
        if (sb + 1u >= TCR_BLOCKS) {
            tcr.blk = 0, tcr.t0 = st0 + TCR_HALF_TICKS;
            if ((int32_t)(now - tcr.t0) < 0)
                now = tcr.t0;
        } else
            tcr.blk = (uint8_t)(sb + 1u);
        dl = tcr_post_deadline(now, &nofit);
        tcr.fill_nott = 0;
#if LRRY_NOLIMIT
        dl = tcr.lim = tcr.t0 + TCR_HALF_TICKS;
        tcr.fill_nott = 1;
        nofit = 0;
#else
        if (tcr.two && ((int32_t)(dl - now) <= 0 || nofit)) {
            dl = tcr.lim;
            tcr.fill_nott = 1;
            nofit = 0;
        }
#endif
        tcr.fill_dl = dl;
        tcr.fill_lim = tcr.lim;
        tcr.blk = (uint8_t)sb;
        tcr.t0 = st0;
        if ((int32_t)(dl - now) <= 0 || nofit) {
#if TC_MEAS
            tcr.own_why = nofit ? TCM_OWN_FL : TCM_OWN_DL;
#endif
            return 0;
        }
    }
    if (!tcr.pp_ok[j & 1u] || tcr.pp_ver[j & 1u] != lrry_pp_ver) {
        c->pp = lrry_pp;
        tcr.pp_ver[j & 1u] = lrry_pp_ver;
        tcr.pp_hash[j & 1u] = tcr_hash_pp(c);
        tcr.pp_ok[j & 1u] = 1;
        tcr.pp_copies++;
    }
    c->mask = c1set;
    c->n = (uint32_t)__builtin_popcount(c1set);
    for (k = 0, i = 0; i < NVOICE; i++)
        if ((c1set >> i) & 1u) {
            c->id[k] = i;
            c->vc[k] = lrj.vc[i];
            c->m[k] = lrj.m[i];
            k++;
        }
    tcr.fill_arg = CTL | (j & 1u) << 8 | tcr_hash_rest(c, tcr.pp_hash[j & 1u]) << 16;
    return 1;
}
static void tcr_pipe_post(uint32_t n, uint32_t c1set)
{
    (void)n;
#if TC_MEAS
    tcj.t_post = TC_TICKS();
    tcj.blk = tcr.blk;
    tcj.t0 = tcr.t0;
    tcj.at = tcs.blocks;
    tcj.vl = 0;
    tcm.posted++;
#endif
    tcr.job = tc_post(tcr.fill_arg);
    tcr.open = tcr.job;
    tcr.open_set = (vmask_t)c1set;
    tcr.c1set = (vmask_t)c1set;
    tcr.pj = tcr.job;
    tcr.pset = (vmask_t)c1set;
    tcr.pbuf = (uint8_t)(tcr.job & 1u);
    tcr.pdl = tcr.fill_dl;
    tcr.plim = tcr.fill_lim;
    tcr.pnott = tcr.fill_nott;
}
static void tcr_play_ctx(uint32_t buf, int32_t *out, int32_t *outR, uint32_t n)
{
    tc_ctx_t *c = &tc_ctxs[buf & 1u];
    uint32_t i;
    for (i = 0; i < c->n && i < LRRY_C1_MAX; i++)
        if (c->id[i] < NVOICE)
            LRRY_VCALL(0, &lrry_vs[c->id[i]], lrry_voice(&c->pp, &c->vc[i], &lrry_vs[c->id[i]], &c->m[i], out, outR, n));
}
static void tcr_fault_p(uint32_t why, uint32_t buf, int32_t *out, int32_t *outR, uint32_t n)
{
    tc_fail(why);
    tcs.refused++;
    tcr_settle();
    tcr_play_ctx(buf, out, outR, n);
}

static void tcr_pipe_collect(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n)
{
    uint32_t j = tcr.pj, buf = tcr.pbuf, a, lim, t1;
    int vl = 0, noans = 0;
    (void)ti;
    if (!j && !tcr.open)
        return;
    tcr.got = 1;
    if (!j) {
        tcs.wait++;
        if (lrj.mask & tcr.open_set) {
            tcs.silent++;
            tcr.sil = (vmask_t)(lrj.mask & tcr.open_set);
        }
        return;
    }
    tcr.cj = j;
    tcr.pj = 0;
    tcr.nott = tcr.pnott;
    tcr.dl = tcr.pdl;
    tcr.lim = tcr.plim;
    if (!tc.up) {
        a = tc_answer(j);
        tcr.dl_job = j;
        if (a == TCA_DONE && !TC_LD(&tc_mb.bad)) {
            tcs.in_time++;
            tcr.open = 0;
            tcr.open_set = 0;
            tcr_add_acc(out, outR, n);
        } else if (a == TCA_CLAIMED || a == TCA_BAD) {
            tcs.vlate++;
            tcs.silent++;
            tcr.psil = tcr.pset;
        } else {
            if (a == TCA_DONE || a == TCA_REFUSED)
                tcs.refused++;
            else
                tcs.late++;
            tcr.open = 0;
            tcr.open_set = 0;
            tcr_play_ctx(buf, out, outR, n);
        }
        goto leave;
    }
    tcr.dl_job = j;
    lim = tcr.lim;
    while ((a = tc_answer(j)) == TCA_NONE || a == TCA_CLAIMED)
        if ((int32_t)(TC_TICKS() - tcr.dl) >= 0)
            break;
    if (a == TCA_NONE || a == TCA_CLAIMED) {
        tc_take(j);
        t1 = TC_TICKS() + TCR_ANSWER_TICKS;
        if ((int32_t)(t1 - lim) > 0)
            t1 = lim;
        while ((a = tc_answer(j)) == TCA_NONE && (int32_t)(TC_TICKS() - t1) < 0)
            ;
        if (a == TCA_YIELD && tcr.nott) {
            tcs.late++;
            tcs.silent++;
            tcr.open = 0;
            tcr.open_set = 0;
            tcr.psil = tcr.pset;
            tcs.pause_g21++;
            goto leave;
        }
        if (a == TCA_YIELD) {
            tcs.late++;
            tcr.open = 0;
            tcr.open_set = 0;
            tcr.vlate_run = 0;
            if (++tcr.late_run >= TCR_LATE_NOW)
                tcs.pause_g21++, tcr.late_run = 0;
            tcr_play_ctx(buf, out, outR, n);
            goto leave;
        }
        if (a == TCA_CLAIMED || a == TCA_NONE) {
            if (a == TCA_NONE)
                tcs.noanswer++, noans = 1;
            while ((a = tc_answer(j)) == TCA_CLAIMED || a == TCA_NONE)
                if ((int32_t)(TC_TICKS() - lim) >= 0)
                    break;
            vl = 1;
            tcs.vlate++;
#ifdef TCR_DBG
            fprintf(stderr, "DBG VLATE job %u a %u now-t0 %d dl-t0 %d lim-t0 %d a_hi %u mask %x\n", j, a, (int)(TC_TICKS() - tcr.t0), (int)(tcr.dl - tcr.t0), (int)(lim - tcr.t0), (unsigned)__builtin_popcount(tcr.pset), (unsigned)tcr.pset);
#endif
#if TC_MEAS
            tcj.vl = 1;
#endif
            tcr.late_run = 0;
            if (a == TCA_YIELD) {
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                tcr.open = 0;
                tcr.open_set = 0;
                tcr_play_ctx(buf, out, outR, n);
                goto leave;
            }
            if (a == TCA_CLAIMED || a == TCA_NONE) {
                if (a == TCA_NONE)
                    tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                else
                    tcs.pause_g21++;
                tcs.silent++;
                tcr.psil = tcr.pset;
                goto leave;
            }
            if (noans || a != TCA_DONE || TC_LD(&tc_mb.bad))
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
            else
                tcr_vlate_done(TC_TICKS());
        }
    }
    if (a == TCA_DONE && !TC_LD(&tc_mb.bad)) {
        if (!vl) {
            tcs.in_time++;
            tcr.late_run = tcr.vlate_run = 0;
        }
#if TC_MEAS
        tcm_collect(j);
#endif
        tcr.open = 0;
        tcr.open_set = 0;
        tcr_add_acc(out, outR, n);
        goto leave;
    }
    if (vl)
        tcs.vlate--;
    tcr_fault_p(a == TCA_BAD ? TCR_BADWORD : TCR_BADJOB, buf, out, outR, n);
leave:
    if (tcr.open && (lrj.mask & tcr.open_set)) {
        tcs.silent++;
        tcr.sil = (vmask_t)(lrj.mask & tcr.open_set);
    }
}
#endif
