/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (L/RRY). Part of L/RRY, a modified version of Felucca. */

#ifndef BENCH_FN
#define BENCH_FN
#define BENCH_RO
#define BENCH_BSS
#endif
#include "bench_model.h"
#ifndef BENCH_TAG
#define BENCH_TAG "DEV"
#endif
#ifndef BENCH_BOOTS
#define BENCH_BOOTS lrry_dbg.boots
#endif

enum { BG_IDLE, BG_VOICE, BG_FILT, BG_BUS, BG_MASTER, BG_SCENE, BG_C1, BG_STRESS, BG_N };
static const char *const BG_NAME[BG_N] BENCH_RO = {"IDLE", "VOICE", "FILTER", "BUS", "MASTER", "SCENE", "CORE1", "STRESS"};
typedef struct {
    const char *name;
    const char *ref;
    const char *base;
    uint8_t grp;
    uint8_t e[1];
    uint8_t n[1];
    uint8_t cho, dly, rev;
    uint8_t dmode, rtype, shp;
    uint8_t shm;
    uint8_t width, bm;
    uint8_t flt;
    uint8_t sendsoff;
    uint16_t secs;
} bench_scn_t;

#define E_ON 1u
#define VX(nm, k, bs) {.name = nm, .ref = "IDLE ST", .base = bs, .grp = BG_VOICE, .e = {E_ON}, .n = {k}}
#define BS(nm, rf, bs, ...) {.name = nm, .ref = rf, .base = bs, .grp = BG_BUS, .e = {E_ON}, .n = {1}, __VA_ARGS__}
#define MS(nm, bs, ...) {.name = nm, .ref = "BUS ON ST", .base = bs, .grp = BG_MASTER, .e = {E_ON}, .n = {1}, __VA_ARGS__}
#define TYP .e = {E_ON}, .cho = 100, .dly = 100, .rev = 100, .dmode = DMD_DIGITAL + 1, .rtype = 3
#define HVY .e = {E_ON}, .cho = 100, .dly = 100, .rev = 100, .dmode = DMD_PING + 1, .rtype = 6, .width = 150, .bm = 5
#define SC(nm, k, ...) {.name = nm, .grp = BG_SCENE, .n = {k}, __VA_ARGS__}
static const bench_scn_t BENCH_SCN[] BENCH_RO = {
    {.name = "IDLE ST", .base = "idle", .grp = BG_IDLE},
    {.name = "NO FX ST", .ref = "IDLE ST", .grp = BG_IDLE, .sendsoff = 1},
    VX("VOICE 1", 1, "voice/LRRY"), VX("VOICE 4", 4, 0),
    {.name = "FLT OPEN", .grp = BG_FILT, .e = {E_ON}, .n = {4}, .flt = 1},
    {.name = "FLT 12DB", .ref = "FLT OPEN", .grp = BG_FILT, .e = {E_ON}, .n = {4}, .flt = 12},
    {.name = "FLT 24DB", .ref = "FLT OPEN", .grp = BG_FILT, .e = {E_ON}, .n = {4}, .flt = 24},
    BS("BUS OFF ST", 0, 0, .sendsoff = 1),
    BS("BUS ON ST", "BUS OFF ST", "bus/STEREO/nothing_fed_(HALL,_DIGITAL:_pow"),
    BS("CHORUS ST", "BUS OFF ST", "bus/STEREO/CHORUS_(STEREO:_the_stereo_chor", .cho = 100),
    BS("DL DIGI ST", "BUS OFF ST", "bus/STEREO/DIGITAL", .dly = 100, .dmode = DMD_DIGITAL + 1),
    BS("DL PING ST", "BUS OFF ST", "bus/STEREO/PING-PONG", .dly = 100, .dmode = DMD_PING + 1),
    BS("RV ROOM ST", "BUS OFF ST", "bus/STEREO/ROOM", .rev = 100, .rtype = 1, .shp = SHP_UP + 1),
    BS("RV HALL ST", "BUS OFF ST", "bus/STEREO/HALL", .rev = 100, .rtype = 3, .shp = SHP_UP + 1),
    BS("RV PLATE ST", "BUS OFF ST", "bus/STEREO/PLATE", .rev = 100, .rtype = 6, .shp = SHP_UP + 1),
    MS("WIDTH 150", "master/WIDTH", .width = 150), MS("BASS MONO", "master/BASSMONO", .bm = 5),
    SC("TYP ST 4", 4, TYP), SC("TYP ST 8", 8, TYP), SC("HVY ST 4", 4, HVY), SC("HVY ST 8", 8, HVY),
    {.name = "STRESS 10M", .ref = "HVY ST 8", .grp = BG_STRESS, .n = {8}, HVY, .secs = 600},
};
#define BENCH_NSCN (sizeof BENCH_SCN / sizeof BENCH_SCN[0])
#define BENCH_NAUTO (BENCH_NSCN - 1u)
#define BR_NONE 0xFFu

enum { RF_DONE = 1, RF_SKIP = 2, RF_C1 = 4, RF_C1FAIL = 8, RF_ABORT = 16 };
typedef struct {
    uint16_t avg, pk;
    uint16_t miss, shed;
    uint16_t vox;
    uint8_t lfx;
    uint8_t flags;
    uint16_t c1, c1pk;
    uint16_t late;
    uint16_t over;
    uint32_t c1units;
    uint16_t c1holds;
    uint8_t bn, bw;
    uint8_t bopen;
    uint8_t rp;
} bench_res_t;
static bench_res_t bench_res[BENCH_NSCN] BENCH_BSS;
static uint8_t bench_refi[BENCH_NSCN] BENCH_BSS;

enum { BS_IDLE, BS_STOP, BS_SET, BS_SETTLE, BS_ATTACK, BS_MEASURE, BS_END, BS_DONE };
static struct {
    uint8_t on;
    uint8_t holds;
    uint8_t phase;
    uint8_t row, last, first;
    uint8_t page;
    uint8_t aborted, model_ok, done_once, dear_ok, persist;
    uint32_t t, t_run;
    uint32_t n0, s0, m0, shed0;
    uint32_t vsum, vn, lfn;
    uint8_t notes[16], nnotes, nsent, nch[16];
    uint32_t sig;
    uint32_t drawn;
} bench BENCH_BSS;
static project_t bench_saved __attribute__((section(".pool.zbench")));
static struct {
    uint32_t cmp;
    uint8_t wd, bm, mods;
    int8_t space;
} bench_keep BENCH_BSS;

static BENCH_FN int32_t bench_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static BENCH_FN void bench_tl_tick(void);
static BENCH_FN void bench_sess_end(void);
static BENCH_FN uint32_t bench_secs(const bench_scn_t *s) { return s->secs ? s->secs : 3u; }
static BENCH_FN uint32_t bench_sig_n(uint32_t n)
{
    uint32_t i, h = 2166136261u;
    const char *c;
    for (i = 0; i < n && i < BENCH_NSCN; i++)
        for (c = BENCH_SCN[i].name; ; c++) {
            h = (h ^ (uint8_t)*c) * 16777619u;
            if (!*c)
                break;
        }
    return h;
}
static BENCH_FN uint32_t bench_find(const char *name)
{
    uint32_t i;
    for (i = 0; name && i < BENCH_NSCN; i++)
        if (str_eq(BENCH_SCN[i].name, name))
            return i;
    return BR_NONE;
}
static BENCH_FN void bench_resolve(void)
{
    uint32_t i;
    for (i = 0; i < BENCH_NSCN; i++)
        bench_refi[i] = (uint8_t)bench_find(BENCH_SCN[i].ref);
    bench.model_ok = (BENCH_NSCN == BENCH_MODEL_N && bench_sig_n(BENCH_NSCN) == BENCH_MODEL_SIG) ||
                     (BENCH_NSCN == BENCH_MODEL_NA && bench_sig_n(BENCH_NSCN) == BENCH_MODEL_SIGA);
}
static BENCH_FN uint32_t bench_model(uint32_t i) { return bench.model_ok && i < BENCH_MODEL_N ? BENCH_MODEL_AVG[i] : 0u; }

#ifndef BENCH_OUT
#if LRRY_CDC
#define BENCH_OUT(s) do { if (cdc.dtr) { con.stalled = 0; con_puts(s); } } while (0)
#else
#define BENCH_OUT(s) ((void)0)
#endif
#endif
#ifndef BENCH_REPLY
#if LRRY_CDC
#define BENCH_REPLY(s) con_puts(s)
#else
#define BENCH_REPLY(s) ((void)0)
#endif
#endif
static BENCH_FN char *bench_put(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}
static BENCH_FN char *bench_num(char *d, int32_t v)
{
    fmt_int(d, v);
    return d + str_len(d);
}
static BENCH_FN char *bench_fixn(char *d, int32_t v, uint32_t dec)
{
    uint32_t p = dec == 2u ? 100u : 10u, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *d++ = '-';
    d = bench_num(d, (int32_t)(u / p));
    *d++ = '.';
    if (dec == 2u)
        *d++ = (char)('0' + u / 10u % 10u);
    *d++ = (char)('0' + u % 10u);
    *d = 0;
    return d;
}
static BENCH_FN char *bench_x10(char *d, int32_t v) { return bench_fixn(d, v, 1u); }
static const char *const BENCH_NR[NR_N] BENCH_RO = {"-", "ENGINE", "FILTER", "INSERT", "SAT", "EQ", "FX", "MISC"};
static BENCH_FN uint32_t bench_rp_now(void)
{
#if LRRY_RAMPLACE
    rp_state = (uint8_t)ramplace_check();
    return rp_state;
#else
    return 0xFFu;
#endif
}
static BENCH_FN const char *bench_rp_word(uint32_t rp)
{
    return rp == 0xFFu ? "-" : !rp ? "OK" : rp == 1u ? "FAIL X" : rp == 2u ? "FAIL Z" : "FAIL X Z";
}
static BENCH_FN void bench_line_head(char *b)
{
    char *d = bench_put(b, "BENCH,#,name,group,notes,avg,peak,miss,shed,lfx,vox,model,ratio,ref,delta,model_delta,base,c1,c1pk,c1late,c1over,c1units,c1holds,busier,clean,notes_now,why,budget,ramcode,boots\r\n");
    (void)d;
}
static BENCH_FN void bench_line(char *b, uint32_t i)
{
    const bench_scn_t *s = &BENCH_SCN[i];
    const bench_res_t *r = &bench_res[i];
    uint32_t ri = bench_refi[i], m = bench_model(i), clean;
    char *d = b;
    d = bench_put(d, "BENCH,");
    d = bench_num(d, (int32_t)i + 1);
    d = bench_put(d, ",");
    d = bench_put(d, s->name);
    d = bench_put(d, ",");
    d = bench_put(d, BG_NAME[s->grp]);
    d = bench_put(d, ",");
    d = bench_num(d, s->n[0]);
    d = bench_put(d, ",");
    if (!(r->flags & RF_DONE)) {
        d = bench_put(d, r->flags & RF_SKIP ? "SKIPPED" : "NOT RUN");
        d = bench_put(d, ",,,,,,");
    } else {
        d = bench_x10(d, r->avg);
        d = bench_put(d, ",");
        d = bench_x10(d, r->pk);
        d = bench_put(d, ",");
        d = bench_num(d, r->miss);
        d = bench_put(d, ",");
        d = bench_num(d, r->shed);
        d = bench_put(d, ",");
        d = bench_num(d, r->lfx);
        d = bench_put(d, ",");
        d = bench_x10(d, r->vox);
        d = bench_put(d, ",");
    }
    if (m)
        d = bench_x10(d, (int32_t)m);
    d = bench_put(d, ",");
    if (m && (r->flags & RF_DONE)) {
        d = bench_fixn(d, (int32_t)((r->avg * 100u + m / 2u) / m), 2u);
    }
    d = bench_put(d, ",");
    if (ri != BR_NONE) {
        d = bench_put(d, BENCH_SCN[ri].name);
        d = bench_put(d, ",");
        if ((r->flags & RF_DONE) && (bench_res[ri].flags & RF_DONE))
            d = bench_x10(d, (int32_t)r->avg - (int32_t)bench_res[ri].avg);
        d = bench_put(d, ",");
        if (m && bench_model(ri))
            d = bench_x10(d, (int32_t)m - (int32_t)bench_model(ri));
    } else
        d = bench_put(d, ",,");
    d = bench_put(d, ",");
    if (s->base) {
        const char *c;
        for (c = s->base; *c; c++)
            *d++ = *c == ',' ? ';' : *c;
        *d = 0;
    }
    d = bench_put(d, ",");
    if (r->flags & RF_C1) {
        d = bench_x10(d, r->c1);
        d = bench_put(d, ",");
        d = bench_x10(d, r->c1pk);
        d = bench_put(d, ",");
        d = bench_num(d, r->late);
        d = bench_put(d, ",");
        d = bench_num(d, r->over);
        d = bench_put(d, ",");
        d = bench_num(d, (int32_t)r->c1units);
        d = bench_put(d, ",");
        d = bench_num(d, r->c1holds);
        d = bench_put(d, ",");
        d = bench_x10(d, r->c1 > r->avg ? r->c1 : r->avg);
    } else
        d = bench_put(d, ",,,,,,");
    clean = (r->flags & RF_DONE) && !r->miss && !(r->flags & RF_C1FAIL);
    d = bench_put(d, ",");
    d = bench_put(d, !(r->flags & RF_DONE) ? "" : clean ? "CLEAN" : (r->flags & RF_C1FAIL) ? "C1 FAILED" : "MISSED");
    if (r->flags & RF_DONE) {
        d = bench_put(d, ",");
        d = bench_num(d, r->bn);
        d = bench_put(d, ",");
        d = bench_put(d, BENCH_NR[r->bw % NR_N]);
        d = bench_put(d, r->bopen ? ",OPEN," : ",ON,");
        d = bench_put(d, bench_rp_word(r->rp));
    } else
        d = bench_put(d, ",,,,");
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)BENCH_BOOTS);
    bench_put(d, "\r\n");
}
#if !LRRY_TWOCORE
#include "twocore_reasons.h"
#endif
enum { BTC_BLOCKS, BTC_INTIME, BTC_LATE, BTC_VLATE, BTC_SILENT, BTC_WAIT, BTC_OWN, BTC_REFUSED, BTC_NOANS, BTC_PAUSES, BTC_RESUMES, BTC_TRIMS, BTC_PARKS, BTC_VLOK, BTC_PFAULT, BTC_PRUN, BTC_PWIN, BTC_PLATE, BTC_N };
typedef struct { uint32_t c[BTC_N]; uint32_t stack; uint8_t up, failed, armed, boot_last, nocore1; } bench_tcv_t;
#if LRRY_TWOCORE
#define BENCH_TC 1
static BENCH_FN void bench_tc_get(bench_tcv_t *v)
{
    v->c[BTC_BLOCKS] = tcs.blocks, v->c[BTC_INTIME] = tcs.in_time, v->c[BTC_LATE] = tcs.late, v->c[BTC_VLATE] = tcs.vlate;
    v->c[BTC_SILENT] = tcs.silent, v->c[BTC_WAIT] = tcs.wait, v->c[BTC_OWN] = tcs.own, v->c[BTC_REFUSED] = tcs.refused;
    v->c[BTC_NOANS] = tcs.noanswer, v->c[BTC_PAUSES] = tcs.pauses, v->c[BTC_RESUMES] = tcs.resumes, v->c[BTC_TRIMS] = tcs.trims;
    v->c[BTC_PARKS] = tc.parks;
    v->c[BTC_VLOK] = tcs.vlate_ok, v->c[BTC_PFAULT] = tcs.pause_fault, v->c[BTC_PRUN] = tcs.pause_run, v->c[BTC_PWIN] = tcs.pause_win, v->c[BTC_PLATE] = tcs.pause_late;
    v->stack = tc_stack_peak(fm1_c1_stack, FM1_C1_STACK_WORDS + 64u);
    v->up = tc.up, v->failed = tc.failed, v->armed = tc.armed, v->boot_last = tc.boot_last;
#if TC_MEAS
    v->nocore1 = (uint8_t)(tcm_cfg.nocore1 != 0u);
#endif
}
#elif defined(BENCH_TC_SIM)
#define BENCH_TC 1
static void bench_tc_get(bench_tcv_t *v);
#else
#define BENCH_TC 0
#endif
#define BTM_NB 8
#define BTM_NEV 16u
typedef struct {
    uint32_t posted, own[5], n, badclk;
    int32_t sd_max, sd_mean, rt_max, rt_mean, mg_min, mg_mean;
    uint32_t nv, vrt_max, vrt_mean, vsd_max, vblk[4];
    uint32_t hsd[BTM_NB], hrt[BTM_NB], hmg[BTM_NB];
    uint32_t st_max, st_mean[4], dl_mean[4];
    uint32_t c1x10, c1pkx10;
    uint32_t slack, calm_ms, lrun, vrun;
    uint32_t nocore1;
    uint32_t vwin_k, vwin_ms, floor;
    uint32_t ev_n, ev_k;
    struct { uint32_t blk, at_ms, a1, a2; int32_t sd, rt, mg; } ev[BTM_NEV];
} bench_tmv_t;
#if LRRY_TWOCORE && TC_MEAS
#define BENCH_TM 1
_Static_assert(BTM_NEV == TCM_NEV, "bench.c: the ring of very late jobs");
static BENCH_FN void bench_tm_get(bench_tmv_t *v)
{
    uint32_t n = tcm.n, i, blocks = tcs.blocks - tcm.b0, k = tcm.ev_n < BTM_NEV ? tcm.ev_n : BTM_NEV;
    memset(v, 0, sizeof *v);
    v->posted = tcm.posted, v->n = n, v->badclk = tcm.badclk;
    for (i = 0; i < 5u; i++)
        v->own[i] = tcm.own[i];
    for (i = 0; i < 4u; i++)
        v->vblk[i] = tcm.vblk[i];
    if (n) {
        v->sd_max = (int32_t)(tcm.sd_max / 24u), v->sd_mean = (int32_t)(tcm.sd_sum / n / 24u);
        v->rt_max = (int32_t)(tcm.rt_max / 24u), v->rt_mean = (int32_t)(tcm.rt_sum / n / 24u);
        v->mg_min = tcm.mg_min / 24, v->mg_mean = (int32_t)(tcm.mg_sum / (int64_t)n / 24);
    }
    v->st_max = tcm.st_max / 24u;
    for (i = 0; i < 4u; i++)
        if (tcm.nb[i])
            v->st_mean[i] = (uint32_t)(tcm.st_sum[i] / tcm.nb[i] / 24u), v->dl_mean[i] = (uint32_t)(tcm.dl_sum[i] / tcm.nb[i] / 24u);
    v->nv = tcm.nv, v->vrt_max = tcm.vrt_max / 24u, v->vsd_max = tcm.vsd_max / 24u;
    v->vrt_mean = tcm.nv ? (uint32_t)(tcm.vrt_sum / tcm.nv / 24u) : 0u;
    for (i = 0; i < 8u; i++)
        v->hsd[i] = tcm.hsd[i], v->hrt[i] = tcm.hrt[i], v->hmg[i] = tcm.hmg[i];
    if (blocks) {
        v->c1x10 = (uint32_t)(tcm.rt_sum * 1000u / ((uint64_t)blocks * TCR_BLOCK_TICKS));
        v->c1pkx10 = tcm.hpk * 1000u / TCR_HALF_TICKS;
    }
    v->slack = tcm_cfg.slack, v->calm_ms = tcm_cfg.calm_ticks / (1000u * TC_TICKS_PER_US), v->lrun = tcm_cfg.lrun, v->vrun = tcm_cfg.vrun;
    v->vwin_k = tcm_cfg.vwin_k, v->vwin_ms = tcm_cfg.vwin_ticks / (1000u * TC_TICKS_PER_US), v->floor = tcm_cfg.floor, v->nocore1 = tcm_cfg.nocore1;
    v->ev_n = tcm.ev_n, v->ev_k = k;
    for (i = 0; i < k; i++) {
        const tcm_ev_t *e = &tcm.ev[(tcm.ev_n - k + i) % BTM_NEV];
        v->ev[i].blk = e->blk, v->ev[i].at_ms = (uint32_t)((uint64_t)e->at * TCR_BLOCK_TICKS / (1000u * TC_TICKS_PER_US));
        v->ev[i].a1 = e->a1, v->ev[i].a2 = e->a2, v->ev[i].sd = e->sd / 24, v->ev[i].rt = e->rt / 24, v->ev[i].mg = e->mg / 24;
    }
}
static BENCH_FN void bench_tm_clear(void) { tcm.clr = 1; }
static BENCH_FN void bench_tm_set(uint32_t what, uint32_t val)
{
    uint32_t d = val == 0xFFFFFFFFu;
    if (what == 0)
        tcm_cfg.slack = d ? TCR_SLACK_TICKS : val;
    else if (what == 1)
        tcm_cfg.calm_ticks = d ? TCR_CALM_TICKS : val * 1000u * TC_TICKS_PER_US;
    else if (what == 2)
        tcm_cfg.lrun = d ? TCR_LATE_RUN : val;
    else if (what == 3)
        tcm_cfg.vrun = d ? TCR_VLATE_RUN : val;
    else if (what == 4)
        tcm_cfg.vwin_k = d ? TCR_VWIN_K : val;
    else if (what == 5)
        tcm_cfg.vwin_ticks = d ? TCR_VWIN_TICKS : val * 1000u * TC_TICKS_PER_US;
    else if (what == 6)
        tcm_cfg.floor = d ? 0u : val;
    else
        tcm_cfg.nocore1 = d ? 0u : val;
}
#elif defined(BENCH_TC_SIM)
#define BENCH_TM 1
static void bench_tm_get(bench_tmv_t *v);
static void bench_tm_clear(void);
static void bench_tm_set(uint32_t what, uint32_t val);
#else
#define BENCH_TM 0
#endif

static BENCH_FN char *bench_tc_why(char *d, const bench_tcv_t *v)
{
    static const char *const nm[] = TCR_NAMES;
    uint32_t r;
#if BENCH_TC
    if (v->nocore1)
        return bench_put(d, "CORE1OFF");
    if (v->up && !v->failed)
        return bench_put(d, "OK");
    if (v->failed == TCR_NOANSWER)
        return bench_put(d, "NOANSWER");
    if (v->failed)
        return bench_put(bench_put(d, "FAIL-"), nm[v->failed % TCR_N]);
    r = v->boot_last;
    if (r == TCR_SKIPBOOT)
        return bench_put(d, "SKIPBOOT");
    if (tc_is_strike(r))
        return bench_put(bench_put(d, "PREV-"), nm[r % TCR_N]);
    return bench_put(d, "NOTARMED");
#else
    (void)nm, (void)r, (void)v;
    return bench_put(d, "NOTBUILT");
#endif
}
static BENCH_FN char *bench_tc_mode(char *d, const bench_tcv_t *v)
{
#if BENCH_TC
    return bench_put(d, v->up && !v->failed && !v->nocore1 ? "2" : "1");
#else
    (void)v;
    return bench_put(d, "-");
#endif
}
static BENCH_FN uint32_t c0_stack_peak(const uint32_t *lo, const uint32_t *top)
{
    while (lo < top && *lo == C0_STK_FILL)
        lo++;
    return (uint32_t)(((uintptr_t)top - (uintptr_t)lo));
}
static BENCH_FN void bench_line_info(char *b)
{
    char *d = bench_put(b, "BENCH,INFO,");
    d = bench_put(d, LRRY_VERSION_SHOWN);
    d = bench_put(d, ",tag ");
    d = bench_put(d, BENCH_TAG);
    d = bench_put(d, ",model ");
    d = bench_put(d, bench.model_ok ? "ok" : "stale");
    d = bench_put(d, ",half_us ");
    d = bench_num(d, (int32_t)CPU_BUDGET_US);
    d = bench_put(d, ",ramcode ");
    d = bench_put(d, bench_rp_word(bench_rp_now()));
#if LRRY_RAMPLACE
    d = bench_put(d, " ");
    d = bench_num(d, (int32_t)((ramplace_bytes() + 512u) / 1024u));
    d = bench_put(d, " KB");
#endif
    d = bench_put(d, ",boots ");
    d = bench_num(d, (int32_t)BENCH_BOOTS);
    d = bench_put(d, ",c0stack ");
    {
        uint32_t *sb[4];
        c0_stack_bounds(sb);
        d = bench_num(d, (int32_t)c0_stack_peak(sb[0], sb[1]));
        d = bench_put(d, "/");
        d = bench_num(d, (int32_t)c0_stack_peak(sb[2], sb[3]));
    }
    {
        bench_tcv_t v;
        memset(&v, 0, sizeof v);
#if BENCH_TC
        bench_tc_get(&v);
#endif
        d = bench_put(d, ",cores ");
        d = bench_tc_mode(d, &v);
        d = bench_put(d, ",why ");
        d = bench_tc_why(d, &v);
    }
#if BENCH_TM
    {
        bench_tmv_t m;
        bench_tm_get(&m);
        d = bench_put(d, ",slack ");
        d = bench_num(d, (int32_t)m.slack);
        d = bench_put(d, ",calm ");
        d = bench_num(d, (int32_t)m.calm_ms);
        d = bench_put(d, ",lrun ");
        d = bench_num(d, (int32_t)m.lrun);
        d = bench_put(d, ",vrun ");
        d = bench_num(d, (int32_t)m.vrun);
        d = bench_put(d, ",vwin ");
        d = bench_num(d, (int32_t)m.vwin_k);
        d = bench_put(d, "/");
        d = bench_num(d, (int32_t)m.vwin_ms);
        d = bench_put(d, ",floor ");
        d = bench_num(d, (int32_t)m.floor);
        d = bench_put(d, ",core1 ");
        d = bench_put(d, m.nocore1 ? "off" : "on");
    }
#endif
    bench_put(d, "\r\n");
}
static BENCH_FN void bench_line_end(char *b)
{
    char *d = bench_put(b, "BENCH,END,");
    d = bench_num(d, bench.last + 1);
    d = bench_put(d, " rows,");
    d = bench_num(d, (int32_t)((fm1_ms - bench.t_run) / 1000u));
    d = bench_put(d, " s,");
    bench_put(d, bench.aborted ? "STOPPED\r\n" : "DONE\r\n");
}
static BENCH_FN void bench_con_dump(void)
{
    char b[256];
    uint32_t i;
    bench_resolve();
    bench_line_info(b);
    BENCH_OUT(b);
    bench_line_head(b);
    BENCH_OUT(b);
    for (i = 0; i < BENCH_NSCN; i++) {
        bench_line(b, i);
        BENCH_OUT(b);
    }
    bench_put(b, "BENCH,END\r\n");
    BENCH_OUT(b);
}

static BENCH_FN void bench_note(uint32_t ch, uint32_t note, uint32_t on)
{
    uint32_t pkt = (on ? 0x09u : 0x08u) | ((on ? 0x90u : 0x80u) | (ch & 15u)) << 8 | (note & 127u) << 16 | (on ? 64u : 0u) << 24;
    (void)midi_enqueue(pkt, 1u);
}
static const uint8_t BENCH_N8[8] BENCH_RO = {48, 52, 55, 59, 62, 65, 69, 72};
static BENCH_FN void bench_part(uint32_t p, const bench_scn_t *s)
{
    track_t *t = &trk;
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = param_desc_of(i)->def;
    init_sound_of(t);
    apply_preset_to(t, s->e[p] ? BENCH_DEAR : 0u);
    t->p[P_LEVEL] = TP[P_LEVEL].def;
    t->p[P_PAN] = TP[P_PAN].def;
    t->p[P_MUTE] = 0;
    if (!s->e[p])
        return;
    t->p[P_SUS] = 127;
    t->p[P_CHRD] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = 0;
    t->p[P_CHOR] = s->cho, t->p[P_DLY] = s->dly, t->p[P_REV] = s->rev;
    if (p == 0u && s->flt == 1u)
        t->p[P_MF_CUTOFF] = UF_STEPS, t->p[P_MF_MODE] = 0, t->p[P_KTRK] = 0;
    else if (p == 0u && (s->flt == 12u || s->flt == 24u))
        t->p[P_MF_CUTOFF] = 41, t->p[P_MF_RES] = 40, t->p[P_MF_MODE] = 0, t->p[P_KTRK] = 0, t->p[P_MF_SLOPE] = s->flt == 24u ? 2 : 1;
}
static BENCH_FN void bench_set(const bench_scn_t *s)
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_RLOCUT] = 0;
    bench_bopen = 1;
    mods_off = (uint8_t)(s->sendsoff ? MODS_SENDS : 0u);
    { i = 0;
bench_part(i, s);
}
    if (s->dmode) song.g[G_DMODE] = (int16_t)(s->dmode - 1u);
    if (s->rtype) song.g[G_RTYPE] = (int16_t)(s->rtype - 1u);
    if (s->shp) song.g[G_SHPITCH] = (int16_t)(s->shp - 1u);
    song.g[G_SHMOD] = (int16_t)s->shm;
    wd_sel = (uint8_t)(s->width ? s->width : 100u);
    bm_sel = s->bm;
    ui.force = 1;
}
static BENCH_FN void bench_notes_on(const bench_scn_t *s)
{
    uint32_t p, i;
    bench.nnotes = 0;
    { p = 0;
        if (!(!s->e[p])) {
        for (i = 0; i < s->n[p] && i < 8u; i++)
            bench.notes[bench.nnotes] = BENCH_N8[i], bench.nch[bench.nnotes++] = midi_pch;
        }
    }
    for (i = 0; i < bench.nnotes; i++)
        bench_note(bench.nch[i], bench.notes[i], 1u);
}
static BENCH_FN void bench_notes_off(void)
{
    uint32_t i;
    for (i = 0; i < bench.nnotes; i++)
        bench_note(bench.nch[i], bench.notes[i], 0u);
    bench.nnotes = 0;
}

static struct { uint8_t mods, ks; int16_t ms0, bm; } bench_xk BENCH_BSS;
static BENCH_FN void bench_extras_keep(void)
{
    bench_xk.mods = (uint8_t)mods_get();
    bench_xk.ms0 = song.ms[0], bench_xk.bm = song.bm;
#if LRRY_VELO
    bench_xk.ks = (uint8_t)(ui_idle & (KEYVEL_ON_BIT | AFTERT_OFF_BIT));
#endif
}
static BENCH_FN void bench_extras_back(void)
{
    uint32_t b;
    for (b = 0; b < 4u; b++)
        mods_put(1u << b, (uint32_t)(bench_xk.mods >> b) & 1u);
    song.ms[0] = bench_xk.ms0, song.bm = bench_xk.bm;
    byp_m = 0;
    byp_sh = 0;
#if LRRY_VELO
    ui_idle = (uint8_t)((ui_idle & ~(KEYVEL_ON_BIT | AFTERT_OFF_BIT)) | bench_xk.ks);
#endif
}
static BENCH_FN void bench_keep_session(void)
{
    project_capture(&proj_scratch);
    memcpy(&bench_saved, &proj_scratch, sizeof bench_saved);
    bench_keep.wd = wd_sel, bench_keep.bm = bm_sel, bench_keep.mods = mods_off;
    bench_extras_keep();
}
static BENCH_FN void bench_restore_session(void)
{
    transport_req = 4;
    memcpy(&proj_scratch, &bench_saved, sizeof proj_scratch);
    (void)project_restore_runtime(&proj_scratch);
    wd_sel = bench_keep.wd, bm_sel = bench_keep.bm, mods_off = bench_keep.mods;
    bench_extras_back();
    bench_bopen = 0;
    ui.force = 1;
}
static BENCH_FN void bench_start(uint32_t first, uint32_t last)
{
    uint32_t i;
    bench_sess_end();
    bench_resolve();
    for (i = first; i <= last; i++)
        memset(&bench_res[i], 0, sizeof bench_res[i]);
    if (!bench.holds)
        bench_keep_session();
    bench.on = bench.holds = 1;
    bench.first = bench.row = (uint8_t)first;
    bench.last = (uint8_t)last;
    bench.aborted = 0;
    bench.phase = BS_STOP;
    bench.t = bench.t_run = fm1_ms;
    bench.page = 0;
    transport_req = 4;
    {
        char b[256];
        bench_line_info(b);
        BENCH_OUT(b);
        bench_line_head(b);
        BENCH_OUT(b);
    }
    ui.force = 1;
}
static BENCH_FN void bench_finish(void)
{
    char b[256];
    bench_notes_off();
    bench_restore_session();
    bench.on = 0;
    bench.holds = 0;
    bench.phase = BS_DONE;
    kb_boot_hold = 0;
    if (bench.persist) {
        persist_pending = 1;
        bench.persist = 0;
    }
    bench.done_once = 1;
    bench_line_end(b);
    BENCH_OUT(b);
    ui_message(bench.aborted ? "BENCH STOPPED" : "BENCH DONE");
    ui.force = 1;
}
static BENCH_FN int bench_skip(const bench_scn_t *s)
{
    (void)s;
    return 0;
}
static BENCH_FN uint32_t bench_voices(void)
{
    uint32_t i, n = 0;
    {
for (i = 0; i < NVOICE; i++)
            n += trk.v[i].active != 0;
}
    return n;
}
static BENCH_FN void bench_measure_begin(void)
{
    do {
        bench.n0 = cpu_n;
        bench.s0 = cpu_sum;
    } while (bench.n0 != cpu_n);
    bench.m0 = cpu_miss;
    bench.shed0 = shed_count;
    cpu_pk = 0;
    bench.vsum = bench.vn = bench.lfn = 0;
}
static BENCH_FN void bench_measure_end(bench_res_t *r)
{
    uint32_t n, sum;
    do {
        n = cpu_n;
        sum = cpu_sum;
    } while (n != cpu_n);
    n -= bench.n0;
    sum -= bench.s0;
    r->avg = (uint16_t)(n ? bench_clamp((int32_t)((uint64_t)sum * 1000u / ((uint64_t)n * CPU_BUDGET_US)), 0, 9999) : 0);
    r->pk = (uint16_t)bench_clamp((int32_t)((uint64_t)cpu_pk * 1000u / CPU_BUDGET_US), 0, 9999);
    r->miss = (uint16_t)bench_clamp((int32_t)(cpu_miss - bench.m0), 0, 65535);
    r->shed = (uint16_t)bench_clamp((int32_t)(shed_count - bench.shed0), 0, 65535);
    r->vox = (uint16_t)(bench.vn ? bench.vsum * 10u / bench.vn : 0u);
    r->lfx = (uint8_t)(bench.vn ? bench.lfn * 100u / bench.vn : 0u);
    r->bn = part_notes_shown();
    r->bw = part_notes_reason();
    r->bopen = bench_bopen;
    r->rp = (uint8_t)bench_rp_now();
    r->flags |= RF_DONE;
}
static BENCH_FN int bench_main_tick(void)
{
    const bench_scn_t *s;
    uint32_t dt;
    if (!bench.on) {
        bench_tl_tick();
        return bench.holds;
    }
    s = &BENCH_SCN[bench.row];
    dt = fm1_ms - bench.t;
    kb_boot_hold = 1;
    scrn.idle = fm1_ms;
    ui.mset_dirty = 0;
    as.t = fm1_ms;
    if (persist_pending == 1u) {
        bench.persist = 1;
        persist_pending = 0;
    }
    switch (bench.phase) {
    case BS_STOP:
        if (dt >= 150u) {
            if (bench_skip(s)) {
                bench_res[bench.row].flags |= RF_SKIP;
                bench.phase = BS_END;
            } else {
                bench_set(s);
                bench.phase = BS_SETTLE;
            }
            bench.t = fm1_ms;
        }
        break;
    case BS_SETTLE:
        if (dt >= 700u) {
            bench_notes_on(s);
            bench.phase = BS_ATTACK;
            bench.t = fm1_ms;
        }
        break;
    case BS_ATTACK:
        if (dt >= 500u) {
            bench_measure_begin();
            bench.phase = BS_MEASURE;
            bench.t = fm1_ms;
        }
        break;
    case BS_MEASURE:
        bench.vsum += bench_voices();
        bench.vn++;
        bench.lfn += ovl_lite != 0u;
        if (dt >= bench_secs(s) * 1000u) {
            bench_measure_end(&bench_res[bench.row]);
            bench.phase = BS_END;
            bench.t = fm1_ms;
        }
        break;
    case BS_END:
        {
            char b[256];
            bench_line(b, bench.row);
            BENCH_OUT(b);
        }
        bench_notes_off();
        if (bench.row >= bench.last) {
            bench_finish();
            break;
        }
        bench.row++;
        transport_req = 4;
        bench.phase = BS_STOP;
        bench.t = fm1_ms;
        break;
    default:
        break;
    }
    return 1;
}

#define BENCH_ROWS 13u
static BENCH_FN uint32_t bench_pages(void) { return 1u + (BENCH_NSCN + BENCH_ROWS - 1u) / BENCH_ROWS; }
static BENCH_FN void bench_open(void)
{
    bench_resolve();
    bench.page = 0;
    bench.sig = 0;
}
static BENCH_FN void bench_pct(char *b, uint32_t x10, int dec)
{
    if (dec)
        bench_fixn(b, (int32_t)x10, 1u);
    else
        fmt_int(b, (int32_t)((x10 + 5u) / 10u));
}
static BENCH_FN const char *bench_state(char *b)
{
    char *d;
    if (bench.on) {
        d = bench_put(b, "RUN ");
        d = bench_num(d, bench.row + 1);
        d = bench_put(d, "/");
        bench_num(d, bench.last + 1);
    } else
        bench_put(b, bench.done_once ? (bench.aborted ? "STOPPED" : "DONE") : "READY");
    return b;
}
static BENCH_FN void bench_draw_state(int32_t y0)
{
    char b[48], v[16];
    const bench_scn_t *s = &BENCH_SCN[bench.row];
    uint32_t done = 0, i, left;
    int32_t y = 22 - y0;
    for (i = 0; i < BENCH_NAUTO; i++)
        done += (bench_res[i].flags & (RF_DONE | RF_SKIP)) != 0u;
    cv_text_on(10, y, &AF_S, "DEVELOPER BENCH BUILD", T_REC, T_BG);
    y += 15;
    cv_text_on(10, y, &AF_S, LRRY_VERSION_SHOWN, T_MID, T_BG);
    y += 18;
    cv_text_on(10, y, &AF_M, bench_state(b), bench.on ? T_ACCENT : T_TEXT, T_BG);
    y += 22;
    cv_rect(10, y, 220, 6, T_RAISE);
    cv_rect(10, y, (int32_t)(220u * done / BENCH_NAUTO), 6, T_THEME);
    y += 12;
    if (bench.on) {
        cv_text_on(10, y, &AF_S, s->name, T_TEXT, T_BG);
        left = 0;
        for (i = bench.row; i <= bench.last; i++)
            left += 1350u + bench_secs(&BENCH_SCN[i]) * 1000u;
        bench_put(v, "~");
        bench_num(v + 1, (int32_t)(left / 60000u + 1u));
        bench_put(v + str_len(v), " MIN LEFT");
        cv_text_r(230, y, &AF_S, v, T_MID, T_BG);
        y += 15;
        bench_put(b, "NOW ");
        bench_pct(b + 4, (uint32_t)(song.cpu_q8 * 1000u / 256u), 0);
        bench_put(b + str_len(b), " %");
        cv_text_on(10, y, &AF_S, b, T_MID, T_BG);
        y += 15;
    } else {
        cv_text_on(10, y, &AF_S, bench.done_once ? "K1: THE TABLE. K4 OR OCT +: AGAIN" : "K4 OR OCT +: START (ABOUT 7 MIN)", T_TEXT, T_BG);
        y += 15;
        cv_text_on(10, y, &AF_S, "TURN MASTER LOW FIRST. HANDS OFF", T_MID, T_BG);
        y += 15;
        cv_text_on(10, y, &AF_S, "K2: SEND THE LOG (USB SERIAL)", T_MID, T_BG);
        y += 15;
        cv_text_on(10, y, &AF_S, "K3: STRESS 10 MIN (HEAVY 8)", T_MID, T_BG);
        y += 15;
    }
    cv_text_on(10, y, &AF_S, bench.model_ok ? "MODEL: HOST, SAME ROWS" : "MODEL: STALE (NOT SHOWN)", bench.model_ok ? T_MID : T_REC, T_BG);
    y += 15;
#if BENCH_TC
    {
        bench_tcv_t tv;
        volatile uint8_t *tz = (volatile uint8_t *)&tv;
        uint32_t zi;
        for (zi = 0; zi < sizeof tv; zi++)
            tz[zi] = 0;
        bench_tc_get(&tv);
        bench_put(b, tv.up && !tv.failed ? "TWO CORES: VOICES SHARED" : "ONE CORE: ");
        if (!(tv.up && !tv.failed))
            bench_tc_why(b + str_len(b), &tv);
        cv_text_on(10, y, &AF_S, b, tv.up && !tv.failed ? T_ACCENT : T_REC, T_BG);
        y += 15;
    }
#endif
}
static BENCH_FN int bench_is_c1_page(uint32_t first)
{
    return first < BENCH_NSCN && BENCH_SCN[first].grp == BG_C1;
}
static BENCH_FN void bench_draw_table(uint32_t pg, int32_t y0)
{
    char v[16];
    uint32_t first = (pg - 1u) * BENCH_ROWS, i, c1p = 0;
    int32_t y = 20 - y0;
    for (i = first; i < first + BENCH_ROWS && i < BENCH_NSCN; i++)
        c1p |= bench_is_c1_page(i);
    cv_text_on(4, y, &AF_S, "ROW", T_MID, T_BG);
    cv_text_r(126, y, &AF_S, c1p ? "C0" : "AVG", T_MID, T_BG);
    cv_text_r(156, y, &AF_S, "PEAK", T_MID, T_BG);
    cv_text_r(184, y, &AF_S, "MISS", T_MID, T_BG);
    cv_text_r(210, y, &AF_S, c1p ? "C1" : "MDL", T_MID, T_BG);
    cv_text_r(238, y, &AF_S, c1p ? "LATE" : "X", T_MID, T_BG);
    y += 14;
    for (i = first; i < first + BENCH_ROWS && i < BENCH_NSCN; i++, y += 14) {
        const bench_res_t *r = &bench_res[i];
        uint32_t m = bench_model(i), c1r = BENCH_SCN[i].grp == BG_C1;
        uint16_t nc = !(r->flags & RF_DONE) ? T_DIM : (r->flags & RF_C1FAIL) || r->miss ? T_REC : (r->shed || r->lfx) ? cpu_col(1u, T_BG) : T_TEXT;
        if (bench.on && i == bench.row)
            cv_rect(0, y - 1, 240, 14, T_RAISE);
        cv_text_on(4, y, &AF_S, BENCH_SCN[i].name, nc, bench.on && i == bench.row ? T_RAISE : T_BG);
        if (!(r->flags & RF_DONE)) {
            cv_text_r(238, y, &AF_S, r->flags & RF_SKIP ? "SKIP" : "--", T_DIM, T_BG);
            continue;
        }
        bench_pct(v, r->avg, r->avg < 100u);
        cv_text_r(126, y, &AF_S, v, T_TEXT, T_BG);
        bench_pct(v, r->pk, 0);
        cv_text_r(156, y, &AF_S, v, r->pk >= 1000u ? T_REC : T_TEXT, T_BG);
        fmt_int(v, r->miss > 9999u ? 9999 : (int32_t)r->miss);
        cv_text_r(184, y, &AF_S, v, r->miss ? T_REC : T_MID, T_BG);
        if (c1r) {
            if (r->flags & RF_C1) {
                bench_pct(v, r->c1, 0);
                cv_text_r(210, y, &AF_S, v, T_TEXT, T_BG);
                fmt_int(v, r->late > 9999u ? 9999 : (int32_t)r->late);
                cv_text_r(238, y, &AF_S, v, r->late ? T_REC : T_MID, T_BG);
            }
        } else if (m) {
            bench_pct(v, m, m < 100u);
            cv_text_r(210, y, &AF_S, v, T_MID, T_BG);
            bench_fixn(v, (int32_t)((r->avg * 100u + m / 2u) / m), 2u);
            cv_text_r(238, y, &AF_S, v, T_TEXT, T_BG);
        }
    }
}
static BENCH_FN uint32_t bench_screen_sig(void)
{
    uint32_t h = 2166136261u, i;
    h = (h ^ bench.page) * 16777619u;
    h = (h ^ (bench.on * 7u + bench.phase * 131u + bench.row * 4099u + bench.done_once * 3u + bench.aborted * 5u)) * 16777619u;
    for (i = 0; i < BENCH_NSCN; i++)
        h = (h ^ (bench_res[i].flags + bench_res[i].avg * 3u)) * 16777619u;
    if (bench.on && bench.page == 0u)
        h = (h ^ (fm1_ms / 500u)) * 16777619u;
    return h;
}
static BENCH_FN void bench_draw(void)
{
    char t[24];
    uint32_t sig = bench_screen_sig(), band;
    if (!ui.force && sig == bench.sig)
        return;
    if (bench.on && !ui.force && fm1_ms - bench.drawn < 250u)
        return;
    bench.sig = sig;
    bench.drawn = fm1_ms;
    ui.force = 0;
    for (band = 0; band < 2u; band++) {
        int32_t y0 = (int32_t)band * 120;
        cv_begin(240, 120, T_BG);
        if (band == 0u) {
            cv_text_on(4, 2, &AF_S, "BENCH " BENCH_TAG, T_THEME, T_BG);
            bench_put(t, "PAGE ");
            bench_num(t + 5, bench.page + 1);
            bench_put(t + str_len(t), "/");
            bench_num(t + str_len(t), (int32_t)bench_pages());
            cv_text_r(236, 2, &AF_S, t, T_MID, T_BG);
            cv_rect(0, 17, 240, 1, T_RAISE);
        }
        if (bench.page == 0u)
            bench_draw_state(y0);
        else
            bench_draw_table(bench.page, y0);
        if (band == 1u)
            cv_text_on(4, 224 - y0, &AF_S, bench.on ? "K1 PAGE   OCT - STOP" : "K1 PAGE   K4/OCT + START   OCT - BACK", T_DIM, T_BG);
        cv_blit(0, (uint32_t)y0);
    }
}

static BENCH_FN void bench_page_step(int32_t s)
{
    int32_t p = (int32_t)bench.page + (s > 0 ? 1 : -1);
    uint32_t n = bench_pages();
    bench.page = (uint8_t)(p < 0 ? 0 : p >= (int32_t)n ? (int32_t)n - 1 : p);
    ui.force = 1;
}
static BENCH_FN int bench_input(uint32_t pressed, uint32_t notes)
{
    int32_t s;
    uint32_t up = (pressed >> panel.btn[B_OCTUP]) & 1u, dn = (pressed >> panel.btn[B_OCTDN]) & 1u;
    (void)notes;
    bench_main_tick();
    if (ui.menu != 5u)
        return 0;
    scrn.idle = fm1_ms;
    if ((s = panel_enc(EN_K1)) != 0)
        bench_page_step(s);
    if (bench.on) {
        if (dn) {
            bench.aborted = 1;
            bench_res[bench.row].flags |= RF_ABORT;
            bench_finish();
        }
    } else if (dn) {
        ui.menu = 1, ui.force = 1;
    } else if (up || panel_enc(EN_K4) > 0) {
        bench_start(0, BENCH_NAUTO - 1u);
    } else if (panel_enc(EN_K2) > 0) {
        bench_con_dump();
        ui_message(cdc.dtr ? "LOG SENT" : "NO SERIAL CONSOLE OPEN");
    } else if (panel_enc(EN_K3) > 0) {
        bench_start(BENCH_NSCN - 1u, BENCH_NSCN - 1u);
    }
    enc_drop();
    return 1;
}

#ifdef BENCH_HOST
static uint8_t bench_noreset;
#endif
#define TL_N 256u
#define TL_RAMPS 8u
enum { TK_NONE, TK_ON, TK_OFF, TK_AT, TK_CC, TK_RAMP, TK_FLASH };
enum { TS_IDLE, TS_ARMED, TS_RUN, TS_DONE, TS_STOP };
typedef struct {
    uint32_t h;
    uint16_t len;
    uint8_t kind, ch, a, b, c, d;
} tl_ev_t;
typedef struct { uint32_t h0; uint16_t len; uint8_t ch, cc, from, to, last, on; } tl_ramp_t;
static struct {
    tl_ev_t ev[TL_N];
    volatile uint32_t w, r;
    tl_ramp_t rp[TL_RAMPS];
    uint32_t last_h;
    volatile uint8_t state;
    uint8_t sess, win, flash_req, reported, flashes, rsv;
    uint16_t lost;
    uint32_t h, dur, m0, m1;
    uint32_t n0, s0, c0, d0;
    uint32_t n1, s1, c1, d1, pk1, vsum, vn, lfn;
    uint32_t last_cmd;
    uint32_t ms0, ms1;
    char name[20];
    bench_tcv_t tc0;
} btl BENCH_BSS;

static BENCH_FN uint32_t bench_ms_to_h(uint32_t ms) { return (ms * 441u * 2u + 1280u) / 2560u; }

#define BENCH_RESET_BUS(f, h)                                                                                  \
    do {                                                                                                       \
        uint32_t k_;                                                                                           \
        (f).dly_w = (f).cho_w = (f).cho_ph = 0;                                                                \
        (f).dm_pl = (f).dm_pr = 0, (f).dm_xl = (f).dm_xr = (f).dm_dev = 0;                                     \
        (f).pl_ph1 = (f).pl_ph2 = 0;                                                                           \
        (h).ph = 0;                                                                                            \
        for (k_ = 0; k_ < 4u; k_++)   \
            (f).comb_i[k_] = 0;                                                                                \
        (f).ap_i[0] = (f).ap_i[1] = 0;                                                                         \
        for (k_ = 0; k_ < 10u; k_++)                                                                           \
            (f).pl_w[k_] = 0;                                                                                  \
        for (k_ = 0; k_ < HL_NL; k_++)                                                                         \
            (h).i[k_] = 0;                                                                                     \
        (h).d[0] = (h).d[1] = (h).ds[0] = (h).ds[1] = 0;                                                       \
    } while (0)
static BENCH_FN void bench_reset_phases(void)
{
    uint32_t i;
#ifndef BENCH_HOST
    shp_h0 = audio_halves;
    shp_n = 0;
#endif
    rng_state = 0x1234567u;
    mod_seed = 0x2545F491u;
    {
        track_t *t = &trk;
        memset(&t->lfo1, 0, sizeof t->lfo1);
        memset(&t->lfo2, 0, sizeof t->lfo2);
        t->rngs = 0;
        t->rr = 0;
        t->sp_alt = 0;
        t->m_rnd = 0;
        t->m_env = t->m_env2 = 0;
        t->mw = t->at = t->ex_off = 0;
        t->m_vel = t->m_key = 0;
        for (i = 0; i < NVOICE; i++)
            if (!t->v[i].active)
                memset(&t->v[i], 0, sizeof t->v[i]);
    }
    {
        uint32_t on = 0;
        for (i = 0; i < NVOICE; i++)
            if (!trk.v[i].active)
                memset(&lrry_vs[i], 0, sizeof lrry_vs[i]);
            else
                on = 1;
        if (!on)
            memset(&lrry_pp, 0, sizeof lrry_pp), lrry_key_ok = 0, lrry_ran = 0;
    }
    memset(&cy_lin, 0, sizeof cy_lin);
    memset(&cy_y, 0, sizeof cy_y);
    memset(&cy_st, 0, sizeof cy_st);
    memset(&cy_memo, 0, sizeof cy_memo);
    memset(&mx_sl, 0, sizeof mx_sl);
    memset(&mod_mixmv, 0, sizeof mod_mixmv);
    memset(&mx_ok, 0, sizeof mx_ok);
    memset(&mx_lv, 0, sizeof mx_lv);
    memset(&mx_sd, 0, sizeof mx_sd);
    BENCH_RESET_BUS(fx, hl);
    fx.lo_lp = fx.lo_lpr = fx.lo_k = fx.lo_g = 0;
    lim_env = lim_env_r = LIM_T;
    memset(&bm, 0, sizeof bm);
    memset(&wdn, 0, sizeof wdn);
    memset(aw.lp, 0, sizeof aw - sizeof aw.a);
    dc_l = dc_r = dce_l = dce_r = 0;
    for (i = 0; i < 16u; i++) {
        midi_channel_t *c = midi_channel(i);
        c->bend = 0, c->wheel = 0, c->pedal = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_morph_fired[i] = 0;
        midi_expression_channel(i);
    }
    vage = 0;
    drift_clk = 0;
}

static BENCH_FN void bench_emit(uint32_t kind, uint32_t ch, uint32_t a, uint32_t b)
{
    uint32_t pkt;
    ch &= 15u;
    if (kind == TK_ON)
        pkt = 0x09u | (0x90u | ch) << 8 | (a & 127u) << 16 | (b & 127u) << 24;
    else if (kind == TK_OFF)
        pkt = 0x08u | (0x80u | ch) << 8 | (a & 127u) << 16;
    else if (kind == TK_AT)
        pkt = 0x0Du | (0xD0u | ch) << 8 | (a & 127u) << 16;
    else
        pkt = 0x0Bu | (0xB0u | ch) << 8 | (a & 127u) << 16 | (b & 127u) << 24;
    if (!midi_enqueue(pkt, 1u) && btl.lost < 65535u)
        btl.lost++;
}
static BENCH_FN void bench_half(void)
{
    uint32_t h, i;
    if (btl.state == TS_ARMED) {
#ifdef BENCH_HOST
        if (!bench_noreset)
#endif
            bench_reset_phases();
        btl.h = 0;
        btl.state = TS_RUN;
    } else
        btl.h++;
    h = btl.h;
    if (h == btl.m0) {
        btl.n0 = cpu_n, btl.s0 = cpu_sum, btl.c0 = cpu_miss, btl.d0 = shed_count;
        cpu_pk = 0;
        btl.vsum = btl.vn = btl.lfn = 0;
        btl.win = 1;
    }
    fm1_irq_off();
    while (btl.r != btl.w && btl.ev[btl.r % TL_N].h <= h) {
        const tl_ev_t *e = &btl.ev[btl.r % TL_N];
        if (e->kind == TK_RAMP) {
            for (i = 0; i < TL_RAMPS && btl.rp[i].on; i++)
                ;
            if (i == TL_RAMPS) {
                btl.lost++;
            } else {
                tl_ramp_t *q = &btl.rp[i];
                q->h0 = e->h, q->len = e->len ? e->len : 1u, q->ch = e->ch, q->cc = e->a, q->from = e->b, q->to = e->c, q->on = 1;
                q->last = 255;
            }
        } else if (e->kind == TK_FLASH)
            btl.flash_req = 1;
        else
            bench_emit(e->kind, e->ch, e->a, e->b);
        RING_PUBLISH();
        btl.r++;
    }
    for (i = 0; i < TL_RAMPS; i++) {
        tl_ramp_t *q = &btl.rp[i];
        uint32_t k;
        int32_t v;
        if (!q->on)
            continue;
        k = h - q->h0;
        v = k >= q->len ? (int32_t)q->to : (int32_t)q->from + ((int32_t)q->to - (int32_t)q->from) * (int32_t)k / (int32_t)q->len;
        if ((uint8_t)v != q->last) {
            q->last = (uint8_t)v;
            if (q->cc & 0x80u)
                bench_emit(TK_AT, q->ch, (uint32_t)v, 0);
            else
                bench_emit(TK_CC, q->ch, q->cc, (uint32_t)v);
        }
        if (k >= q->len)
            q->on = 0;
    }
    fm1_irq_on();
    if (btl.win) {
        btl.vsum += bench_voices();
        btl.vn++;
        btl.lfn += ovl_lite != 0u;
    }
    if (btl.win && (h >= btl.m1 || h >= btl.dur)) {
        btl.n1 = cpu_n, btl.s1 = cpu_sum, btl.c1 = cpu_miss, btl.d1 = shed_count, btl.pk1 = cpu_pk;
        btl.win = 0;
    }
    if (h >= btl.dur) {
        btl.state = TS_DONE;
        bench_tl_on = 0;
    }
}

static BENCH_FN uint32_t bench_uac(uint32_t k)
{
#if defined(LRRY_UAC) && LRRY_UAC && !defined(BENCH_HOST)
    return k == 0u ? (uac.r48 ? 48000u : 44100u) : k == 1u ? uac.underruns : k == 2u ? uac.overruns : k == 3u ? uac.missed : uac.stalls;
#else
    return k == 0u ? 44100u : 0u;
#endif
}
static BENCH_FN void bench_result(void)
{
    char b[1024], *d;
    bench_tcv_t tv;
    bench_tmv_t tm;
    uint32_t n = btl.n1 - btl.n0, sum = btl.s1 - btl.s0, rp = bench_rp_now(), p;
    uint32_t avg = n ? (uint32_t)bench_clamp((int32_t)((uint64_t)sum * 1000u / ((uint64_t)n * CPU_BUDGET_US)), 0, 9999) : 0u;
    uint32_t pk = (uint32_t)bench_clamp((int32_t)((uint64_t)btl.pk1 * 1000u / CPU_BUDGET_US), 0, 9999);
    d = bench_put(b, "BTH,name,status,avg,peak,miss,shed,lfx,vox,halves,notes,why,budget,ramcode,boots,lost,flashes,uac_hz,uac_under,uac_over,uac_missed,uac_stalls,erase_max_us,c1,c1pk,c1late,c1over,c1units,c1holds,tc,tcwhy,tcblocks,tcintime,tclate,tcvlate,tcsilent,tcwait,tcown,tcrefused,tcnoans,tcpauses,tcresumes,tctrims,tcparks,tcvlok,tcpfault,tcprun,tcpwin,tcplate,c1stack,tmjobs,tmposted,tmowndown,tmownpark,tmownpause,tmowndl,tmbadclk,tmsdmax,tmsdmean,tmrtmax,tmrtmean,tmmgmin,tmmgmean,tmvn,tmvrtmax,tmvrtmean,tmvsdmax,tmvblk0,tmvblk1,tmvblk2,tmvblk3,hsd0,hsd1,hsd2,hsd3,hsd4,hsd5,hsd6,hsd7,hrt0,hrt1,hrt2,hrt3,hrt4,hrt5,hrt6,hrt7,hmg0,hmg1,hmg2,hmg3,hmg4,hmg5,hmg6,hmg7,tmstmax,tmst0,tmst1,tmst2,tmst3,tmdl0,tmdl1,tmdl2,tmdl3,tmslack,tmcalm,tmlrun,tmvrun,tmownfl,tmvwink,tmvwinms,tmfloor\r\n");
    (void)d;
    BENCH_OUT(b);
    d = bench_put(b, "BT,");
    d = bench_put(d, btl.name);
    d = bench_put(d, btl.state == TS_STOP ? ",STOPPED," : ",DONE,");
    d = bench_x10(d, (int32_t)avg);
    d = bench_put(d, ",");
    d = bench_x10(d, (int32_t)pk);
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)bench_clamp((int32_t)(btl.c1 - btl.c0), 0, 65535));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)bench_clamp((int32_t)(btl.d1 - btl.d0), 0, 65535));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)(btl.vn ? btl.lfn * 100u / btl.vn : 0u));
    d = bench_put(d, ",");
    d = bench_x10(d, (int32_t)(btl.vn ? btl.vsum * 10u / btl.vn : 0u));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)n);
    d = bench_put(d, ",");
    d = bench_num(d, part_notes_shown());
    d = bench_put(d, ",");
    d = bench_put(d, BENCH_NR[part_notes_reason() % NR_N]);
    d = bench_put(d, bench_bopen ? ",OPEN," : ",ON,");
    d = bench_put(d, bench_rp_word(rp));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)BENCH_BOOTS);
    d = bench_put(d, ",");
    d = bench_num(d, btl.lost);
    d = bench_put(d, ",");
    d = bench_num(d, btl.flashes);
    for (p = 0; p < 5u; p++) {
        d = bench_put(d, ",");
        d = bench_num(d, (int32_t)bench_uac(p));
    }
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)lrry_dbg.erase_max_us);
    memset(&tv, 0, sizeof tv);
    memset(&tm, 0, sizeof tm);
#if BENCH_TM
    bench_tm_get(&tm);
#endif
#if BENCH_TC
    bench_tc_get(&tv);
    for (p = 0; p < BTC_N; p++)
        tv.c[p] -= btl.tc0.c[p];
    d = bench_put(d, ",");
    if (BENCH_TM)
        d = bench_x10(d, (int32_t)tm.c1x10);
    d = bench_put(d, ",");
    if (BENCH_TM)
        d = bench_x10(d, (int32_t)tm.c1pkx10);
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)tv.c[BTC_LATE]);
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)tv.c[BTC_VLATE]);
    d = bench_put(d, ",,");
    d = bench_num(d, (int32_t)tv.c[BTC_PARKS]);
#else
    d = bench_put(d, ",,,,,,");
#endif
    d = bench_put(d, ",");
    d = bench_tc_mode(d, &tv);
    d = bench_put(d, ",");
    d = bench_tc_why(d, &tv);
    for (p = 0; p < BTC_N; p++) {
        d = bench_put(d, ",");
        if (BENCH_TC)
            d = bench_num(d, (int32_t)tv.c[p]);
    }
    d = bench_put(d, ",");
    if (BENCH_TC)
        d = bench_num(d, (int32_t)tv.stack);
    {
        int32_t f[17];
        uint32_t q;
        f[0] = (int32_t)tm.n, f[1] = (int32_t)tm.posted, f[2] = (int32_t)tm.own[0], f[3] = (int32_t)tm.own[1], f[4] = (int32_t)tm.own[2], f[5] = (int32_t)tm.own[3];
        f[6] = (int32_t)tm.badclk, f[7] = tm.sd_max, f[8] = tm.sd_mean, f[9] = tm.rt_max, f[10] = tm.rt_mean, f[11] = tm.mg_min, f[12] = tm.mg_mean;
        f[13] = (int32_t)tm.nv, f[14] = (int32_t)tm.vrt_max, f[15] = (int32_t)tm.vrt_mean, f[16] = (int32_t)tm.vsd_max;
        for (q = 0; q < 17u; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, f[q]);
        }
        for (q = 0; q < 4u + 3u * BTM_NB; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, (int32_t)(q < 4u ? tm.vblk[q] : q < 12u ? tm.hsd[q - 4u] : q < 20u ? tm.hrt[q - 12u] : tm.hmg[q - 20u]));
        }
        for (q = 0; q < 9u; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, (int32_t)(q == 0 ? tm.st_max : q < 5u ? tm.st_mean[q - 1u] : tm.dl_mean[q - 5u]));
        }
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.slack);
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.calm_ms);
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.lrun);
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.vrun);
        for (q = 0; q < 4u; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, (int32_t)(q == 0 ? tm.own[4] : q == 1 ? tm.vwin_k : q == 2 ? tm.vwin_ms : tm.floor));
        }
    }
    bench_put(d, "\r\n");
    BENCH_OUT(b);
}

static BENCH_FN void bench_flash_write(void)
{
#if LRRY_FLASH
    persist_t p;
    if (!flash_ok)
        return;
    if (st_load(OBJ_SETTINGS, &p, sizeof p) != (int)sizeof p) {
        persist_base(&p);
        settings_export(&p);
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0 && btl.flashes < 255u)
        btl.flashes++;
#endif
}
static BENCH_FN void bench_sess_begin(void)
{
    if (btl.sess)
        return;
    if (!bench.holds)
        bench_keep_session();
    bench.holds = 1;
    btl.sess = 1;
}
static BENCH_FN void bench_sess_end(void)
{
    if (!btl.sess)
        return;
    bench_tl_on = 0;
    btl.state = TS_IDLE;
    btl.r = btl.w;
    bench_restore_session();
    btl.sess = 0;
    bench.holds = 0;
    kb_boot_hold = 0;
    if (bench.persist) {
        persist_pending = 1;
        bench.persist = 0;
    }
}
static BENCH_FN void bench_tl_tick(void)
{
    if (!btl.sess)
        return;
    kb_boot_hold = 1;
    scrn.idle = fm1_ms;
    ui.mset_dirty = 0;
    as.t = fm1_ms;
    if (persist_pending == 1u) {
        bench.persist = 1;
        persist_pending = 0;
    }
    if ((btl.state == TS_DONE || btl.state == TS_STOP) && !btl.reported) {
        btl.reported = 1;
        bench_result();
    }
    if (btl.flash_req) {
        btl.flash_req = 0;
        bench_flash_write();
    }
    if (btl.state != TS_RUN && btl.state != TS_ARMED && fm1_ms - btl.last_cmd > 180000u)
        bench_sess_end();
}

static BENCH_FN int bench_tok(const char **pp, char *out, uint32_t max)
{
    const char *s = *pp;
    uint32_t n = 0;
    while (*s == ' ')
        s++;
    if (!*s)
        return 0;
    while (*s && *s != ' ') {
        if (n + 1u < max)
            out[n++] = *s;
        s++;
    }
    out[n] = 0;
    *pp = s;
    return 1;
}
static BENCH_FN int bench_int(const char *s, int32_t *v)
{
    int32_t x = 0, neg = 0;
    if (*s == '-')
        neg = 1, s++;
    if (*s < '0' || *s > '9')
        return 0;
    for (; *s >= '0' && *s <= '9'; s++)
        x = x * 10 + (*s - '0');
    if (*s)
        return 0;
    *v = neg ? -x : x;
    return 1;
}
static BENCH_FN int bench_arg(const char **pp, int32_t *v)
{
    char w[16];
    return bench_tok(pp, w, sizeof w) && bench_int(w, v);
}
static BENCH_FN int bench_ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'a' && *a <= 'z' ? (char)(*a - 32) : *a, y = *b >= 'a' && *b <= 'z' ? (char)(*b - 32) : *b;
        if (x != y)
            return 0;
    }
    return !*a && !*b;
}
static BENCH_FN void bench_say(const char *a, const char *b, const char *c)
{
    BENCH_REPLY(a);
    if (b) {
        BENCH_REPLY(" ");
        BENCH_REPLY(b);
    }
    if (c) {
        BENCH_REPLY(" ");
        BENCH_REPLY(c);
    }
    BENCH_REPLY("\r\n");
}
static BENCH_FN void bench_err(const char *why) { bench_say("ERR", why, 0); }
static BENCH_FN int bench_val(const param_desc_t *d, const char *w, int32_t *v)
{
    uint32_t i;
    if (bench_int(w, v))
        return 1;
    if (d->fmt == F_ENUM && d->names)
        for (i = 0; i <= (uint32_t)d->max; i++)
            if (bench_ieq(d->names[i], w)) {
                *v = (int32_t)i;
                return 1;
            }
    return 0;
}
static BENCH_FN void bench_con_set(const char *p)
{
    char w[24], x[24];
    int32_t id = -1, v = 0, part = 0;
    const param_desc_t *d = 0;
    uint32_t i;
    if (!bench_tok(&p, w, sizeof w) || !bench_tok(&p, x, sizeof x)) {
        bench_err("usage: set PART|g NAME VALUE");
        return;
    }
    if (w[0] == 'g' && !w[1]) {
        if (!bench_int(x, &id))
            for (i = 0; i < G_COUNT; i++)
                if (GP[i].label && bench_ieq(GP[i].label, x)) {
                    id = (int32_t)i;
                    break;
                }
        if (id < 0 || id >= (int32_t)G_COUNT) {
            bench_err("no such global value");
            return;
        }
        d = &GP[id];
    } else {
        if (!bench_int(w, &part) || part < 1 || part > 1) {
            bench_err("PART is 1, or g");
            return;
        }
        if (!bench_int(x, &id))
            for (i = 0; i < P_E0; i++)
                if (TP[i].label && TP[i].label[0] && bench_ieq(TP[i].label, x)) {
                    id = (int32_t)i;
                    break;
                }
        if (id < 0 || id >= (int32_t)EXT_P_LEN || (id >= (int32_t)P_COUNT && id < (int32_t)XW_BASE)) {
            bench_err("no such value");
            return;
        }
        d = param_desc_of((uint32_t)id);
    }
    if (!bench_tok(&p, w, sizeof w) || !bench_val(d, w, &v)) {
        bench_err("no such value to set");
        return;
    }
    if (d->max > d->min)
        v = bench_clamp(v, d->min, d->max);
    if (part)
        trk.p[id] = (int16_t)v;
    else
        song.g[id] = (int16_t)v;
    ui.force = 1;
    bench_say("OK set", 0, 0);
}
static BENCH_FN void bench_con_ev(const char *p)
{
    char k[12], w[12];
    int32_t t, ch = 1, a = 0, b = 0, c = 0, ms = 0;
    tl_ev_t *e;
    uint32_t h;
    if (!bench_tok(&p, k, sizeof k)) {
        bench_err("usage: ev T KIND ..");
        return;
    }
    if (bench_ieq(k, "clear")) {
        if (btl.state == TS_RUN || btl.state == TS_ARMED) {
            bench_err("running");
            return;
        }
        btl.r = btl.w;
        btl.last_h = 0;
        bench_say("OK clear", 0, 0);
        return;
    }
    if (!bench_int(k, &t) || t < 0 || t > 3600000 || !bench_tok(&p, k, sizeof k)) {
        bench_err("usage: ev T KIND ..");
        return;
    }
    h = bench_ms_to_h((uint32_t)t);
    if (btl.w - btl.r >= TL_N) {
        bench_err("full");
        return;
    }
    if (h < btl.last_h) {
        bench_err("order");
        return;
    }
    e = &btl.ev[btl.w % TL_N];
    memset(e, 0, sizeof *e);
    e->h = h;
    if (bench_ieq(k, "flash"))
        e->kind = TK_FLASH;
    else {
        if (!bench_arg(&p, &ch) || ch < 1 || ch > 16) {
            bench_err("CH is 1..16");
            return;
        }
        if (bench_ieq(k, "on")) {
            if (!bench_arg(&p, &a) || !bench_arg(&p, &b) || a < 0 || a > 127 || b < 1 || b > 127) {
                bench_err("usage: ev T on CH NOTE VEL");
                return;
            }
            e->kind = TK_ON, e->a = (uint8_t)a, e->b = (uint8_t)b;
        } else if (bench_ieq(k, "off")) {
            if (!bench_arg(&p, &a) || a < 0 || a > 127) {
                bench_err("usage: ev T off CH NOTE");
                return;
            }
            e->kind = TK_OFF, e->a = (uint8_t)a;
        } else if (bench_ieq(k, "at")) {
            if (!bench_arg(&p, &a) || a < 0 || a > 127) {
                bench_err("usage: ev T at CH VAL");
                return;
            }
            e->kind = TK_AT, e->a = (uint8_t)a;
        } else if (bench_ieq(k, "cc")) {
            if (!bench_arg(&p, &a) || !bench_arg(&p, &b) || a < 0 || a > 127 || b < 0 || b > 127) {
                bench_err("usage: ev T cc CH CC VAL");
                return;
            }
            e->kind = TK_CC, e->a = (uint8_t)a, e->b = (uint8_t)b;
        } else if (bench_ieq(k, "ramp")) {
            if (!bench_tok(&p, w, sizeof w) || !bench_arg(&p, &b) || !bench_arg(&p, &c) || !bench_arg(&p, &ms) || b < 0 || b > 127 || c < 0 || c > 127 ||
                ms < 1 || ms > 180000 || (!bench_ieq(w, "AT") && (!bench_int(w, &a) || a < 0 || a > 127))) {
                bench_err("usage: ev T ramp CH CC|AT A B MS");
                return;
            }
            e->kind = TK_RAMP, e->a = bench_ieq(w, "AT") ? 0x80u : (uint8_t)a, e->b = (uint8_t)b, e->c = (uint8_t)c;
            e->len = (uint16_t)(bench_ms_to_h((uint32_t)ms) ? bench_ms_to_h((uint32_t)ms) : 1u);
        } else {
            bench_err("KIND: on off at cc ramp flash clear");
            return;
        }
        e->ch = (uint8_t)(ch - 1);
    }
    btl.last_h = h;
    RING_PUBLISH();
    btl.w++;
    {
        char n[12];
        fmt_int(n, (int32_t)(TL_N - (btl.w - btl.r)));
        bench_say("OK", n, 0);
    }
}
static const char *const BC_MODS[3] BENCH_RO = {"ARP", "SEQ", "SENDS"};
static const char *const BC_BYM[11] BENCH_RO = {"MULTI", "TWIN", "LFO1", "LFO2", "ENV2", "CYC", "", "", "", "", "SEND"};
static const char *const BC_BYS[5] BENCH_RO = {"CHO", "DLY", "REV", "MST", ""};
static BENCH_FN uint32_t bench_word(const char *x, const char *const *names, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (bench_ieq(x, names[i]))
            return i;
    return n;
}
static BENCH_FN void bench_morph_flat(void)
{
    morph_part_t *mp;
    morph_rebase_part();
    mp = &mph;
    MORPH_LOCK();
    memcpy(mp->h[1][mp->top[1]], mp->base, P_COUNT);
    memcpy(mp->hx[1][mp->top[1] % XH], mp->base + XW_BASE, NX);
    mp->seed[1][mp->top[1]] = 0;
    memset(mp->pin, 0, sizeof mp->pin);
    morph_build(mp);
    MORPH_UNLOCK();
}
static BENCH_FN void bench_con_sound(const char *p)
{
    char x[16];
    int32_t part = 0, k = 0;
    uint32_t i, n = ds_count();
    track_t *t;
    if (!bench_arg(&p, &part) || part < 1 || part > 1 || !bench_tok(&p, x, sizeof x)) {
        bench_err("usage: sound PART DEAR|N");
        return;
    }
    if (!bench_ieq(x, "DEAR") && (!bench_int(x, &k) || k < 0)) {
        bench_err("no such sound number");
        return;
    }
    if (bench_ieq(x, "DEAR"))
        k = (int32_t)BENCH_DEAR;
    k = n ? (int32_t)((uint32_t)k % n) : 0;
    t = &trk;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = param_desc_of(i)->def;
    init_sound_of(t);
    apply_preset_to(t, (uint32_t)k);
    t->p[P_LEVEL] = TP[P_LEVEL].def, t->p[P_PAN] = TP[P_PAN].def, t->p[P_MUTE] = 0;
    for (i = 0; i < NMSLOT; i++)
        t->p[MSLOT_ID(i)] = t->p[MSLOT_DST(i)] = t->p[MSLOT_AMT(i)] = 0;
    t->p[P_TWTYPE] = TT_OFF, t->p[P_DA_DRIVE] = 0, t->p[P_TW_RES] = 0;
    XV(t, X_SUBLVL) = 0, XV(t, X_SUBBUS) = 0;
    t->p[P_KTRK] = 0, t->p[P_MF_CUTOFF] = UF_STEPS, t->p[P_MF_RES] = 40, t->p[P_MF_MODE] = 0, t->p[P_MF_SLOPE] = 1;
    t->p[P_LD_FLT] = t->p[P_FE_FLT] = t->p[P_ED_FLT] = t->p[P_L2FLT] = 0;
    t->p[P_SUS] = 127, t->p[P_CHRD] = 0, t->p[P_VOICE] = V_POLY, t->p[P_AMODE] = 0;
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    bench_morph_flat();
    ui.force = 1;
    bench_say("OK sound", ds_name((uint32_t)k), 0);
}
static BENCH_FN void bench_con_cal(const char *w, const char *p)
{
    char x[16], y[16], z[16];
    int32_t n = 0, a = 0, part = 0;
    uint32_t b, on;
    x[0] = y[0] = z[0] = 0;
    if (bench_ieq(w, "mods")) {
        if (!bench_tok(&p, x, sizeof x) || !bench_tok(&p, y, sizeof y) || !(bench_ieq(y, "ON") || bench_ieq(y, "OFF")) ||
            (bench_word(x, BC_MODS, 3) >= 3u && !bench_ieq(x, "ALL"))) {
            bench_err("usage: mods ARP|SEQ|SENDS|ALL ON|OFF");
            return;
        }
        on = (uint32_t)bench_ieq(y, "OFF");
        for (b = 0; b < 3u; b++)
            if (bench_ieq(x, "ALL") || bench_word(x, BC_MODS, 3) == b)
                mods_put(1u << b, on);
        bench_say("OK mods", x, y);
    } else if (bench_ieq(w, "bypass")) {
        uint32_t all, bit = 0, g;
        if (!bench_tok(&p, x, sizeof x) || !bench_tok(&p, y, sizeof y) || !bench_tok(&p, z, sizeof z) || !(bench_ieq(z, "ON") || bench_ieq(z, "OFF"))) {
            bench_err("usage: bypass 1|2|g NAME ON|OFF");
            return;
        }
        g = x[0] == 'g' || x[0] == 'G';
        all = (uint32_t)bench_ieq(y, "ALL");
        if (!g && (!bench_int(x, &part) || part < 1 || part > 1)) {
            bench_err("PART is 1, or g");
            return;
        }
        b = g ? bench_word(y, BC_BYS, 5) : bench_word(y, BC_BYM, 11);
        if (!all && b >= (g ? 5u : 11u)) {
            bench_err("no such switch");
            return;
        }
        bit = all ? (g ? BYS_ALL : BY_ALL) : 1u << b;
        on = (uint32_t)bench_ieq(z, "ON");
        if (g)
            byp_sh = (uint8_t)(on ? byp_sh | bit : byp_sh & ~bit);
        else
            byp_m = (uint16_t)(on ? byp_m | bit : byp_m & ~bit);
        ui.force = 1;
        bench_say("OK bypass", y, z);
    } else if (bench_ieq(w, "master")) {
        if (!bench_tok(&p, x, sizeof x) || !bench_arg(&p, &n)) {
            bench_err("usage: master WIDTH 0..200 | BM 0..11");
            return;
        }
        if (bench_ieq(x, "WIDTH") && n >= 0 && n <= 200)
            song.ms[0] = (int16_t)n;
        else if (bench_ieq(x, "BM") && n >= 0 && n <= (int32_t)BM_N)
            song.bm = (int16_t)n;
        else {
            bench_err("usage: master WIDTH 0..200 | BM 0..11");
            return;
        }
        bench_say("OK master", x, 0);
    } else if (bench_ieq(w, "morph")) {
        if (!bench_arg(&p, &part) || part < 1 || part > 1 || !bench_tok(&p, x, sizeof x)) {
            bench_err("usage: morph PART OFF | ON | ROLL SEED AMOUNT | FADER 0..127");
            return;
        }
        if (bench_ieq(x, "OFF"))
            bench_morph_flat();
        else if (bench_ieq(x, "ON"))
            morph_rebase_part();
        else if (bench_ieq(x, "ROLL") && bench_arg(&p, &n) && bench_arg(&p, &a) && n > 0 && a >= 0 && a <= 100) {
            morph_rebase_part();
            morph_roll_cfg(1u, (uint32_t)n, (uint32_t)a, 0u);
        } else if (bench_ieq(x, "FADER") && bench_arg(&p, &n) && n >= 0 && n <= 127)
            morph_ready()->fader = (uint8_t)n;
        else {
            bench_err("usage: morph PART OFF | ON | ROLL SEED AMOUNT | FADER 0..127");
            return;
        }
        bench_say("OK morph", x, 0);
    } else {
        if (!bench_tok(&p, x, sizeof x) || !(bench_ieq(x, "OFF") || bench_ieq(x, "VEL") || bench_ieq(x, "AT") || bench_ieq(x, "BOTH"))) {
            bench_err("usage: keysense OFF|VEL|AT|BOTH");
            return;
        }
#if LRRY_VELO
        ui_idle = (uint8_t)((ui_idle & ~(KEYVEL_ON_BIT | AFTERT_OFF_BIT)) | (bench_ieq(x, "VEL") || bench_ieq(x, "BOTH") ? KEYVEL_ON_BIT : 0u) |
                            (bench_ieq(x, "AT") || bench_ieq(x, "BOTH") ? 0u : AFTERT_OFF_BIT));
        bench_say("OK keysense", x, 0);
#else
        bench_err("this build has no key sense");
#endif
    }
}
static volatile uint32_t bench_cal_sink;
static __attribute__((noinline)) uint32_t bench_cal_alu_r(uint32_t n)
{
    uint32_t a = 1u, b = 3u;
    while (n--) {
        a = a * b + n;
        b ^= a >> 3;
    }
    return a ^ b;
}
static __attribute__((noinline)) BENCH_FN uint32_t bench_cal_alu(uint32_t n)
{
    uint32_t a = 1u, b = 3u;
    while (n--) {
        a = a * b + n;
        b ^= a >> 3;
    }
    return a ^ b;
}
static __attribute__((noinline)) uint32_t bench_cal_mem_r(const uint32_t *t, uint32_t mask, uint32_t n)
{
    uint32_t s = 0, i = 1u;
    while (n--) {
        i = i * 1103515245u + 12345u;
        s += t[(i >> 8) & mask];
    }
    return s;
}
static __attribute__((noinline)) BENCH_FN uint32_t bench_cal_mem(const uint32_t *t, uint32_t mask, uint32_t n)
{
    uint32_t s = 0, i = 1u;
    while (n--) {
        i = i * 1103515245u + 12345u;
        s += t[(i >> 8) & mask];
    }
    return s;
}
static uint32_t bench_cal_ram[1024];
#define BENCH_CAL_FLASH (const uint32_t *)(((uintptr_t)(const void *)DS_PAIR + 3u) & ~(uintptr_t)3u)
static BENCH_FN void bench_cal(void)
{
    uint32_t k, r, t0, us[7] = {-1, -1, -1, -1, -1, -1, -1}, sink = 0, i;
    char b[260], *d;
    for (i = 0; i < 1024u; i++)
        bench_cal_ram[i] = i * 2654435761u;
    for (r = 0; r < 5u; r++)
        for (k = 0; k < 7u; k++) {
            t0 = fm1_ticks();
            if (k == 0u)
                sink += bench_cal_alu(200000u);
            else if (k == 1u)
                sink += bench_cal_mem(bench_cal_ram, 1023u, 200000u);
            else if (k == 2u)
                sink += bench_cal_mem((const uint32_t *)_pool_start, 16383u, 200000u);
            else if (k == 3u)
                sink += bench_cal_mem(BENCH_CAL_FLASH, 4095u, 200000u);
            else if (k == 4u)
                sink += bench_cal_alu_r(200000u);
            else if (k == 5u)
                sink += bench_cal_mem_r(bench_cal_ram, 1023u, 200000u);
            else
                sink += bench_cal_mem_r(BENCH_CAL_FLASH, 4095u, 200000u);
            bench_cal_sink = sink;
            t0 = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
            if (t0 < us[k])
                us[k] = t0;
        }
    bench_cal_sink = sink;
    d = bench_put(b, "BENCH,CAL,n 200000,alu_us ");
    d = bench_num(d, (int32_t)us[0]);
    d = bench_put(d, ",ram4k_us ");
    d = bench_num(d, (int32_t)us[1]);
    d = bench_put(d, ",pool64k_us ");
    d = bench_num(d, (int32_t)us[2]);
    d = bench_put(d, ",flash16k_us ");
    d = bench_num(d, (int32_t)us[3]);
    d = bench_put(d, ",RAMCODE alu ");
    d = bench_num(d, (int32_t)us[4]);
    d = bench_put(d, ",ram4k ");
    d = bench_num(d, (int32_t)us[5]);
    d = bench_put(d, ",flash16k ");
    d = bench_num(d, (int32_t)us[6]);
    bench_put(d, "\r\n");
    BENCH_REPLY(b);
}

#define BVK_N 28u
static const char *const BVK_NAME[BVK_N] BENCH_RO = {"EMPTY", "SAW", "TRI", "SINE", "PULSE", "SYNC", "FM", "FOLD", "SUPER7", "SAW+O2SAW", "SAW+NOISE", "SAW+PINK", "SAW+SUB", "SAW+SUBPULSE", "SAW+RING",
                                                     "FA12", "FA12BLEND", "FA24", "FB_SVF", "FB_LADDER", "FB_COMB", "DIRT_A", "DIRT_FOLD", "DIRT_AB", "PANRAMP", "FA12+FB_SVF", "FULLSTRESS", "SAW+OSC2 HALF"};
static lrry_pp_t bvk_pp;
static lrry_vs_t bvk_vs;
static int32_t bvk_oL[CTL], bvk_oR[CTL];
static BENCH_FN void bvk_cfg(uint32_t idx, lrry_vc_t *C, vmod_t *m)
{
    lrry_pp_t *P = &bvk_pp;
    uint32_t k, i;
    uint8_t *z = (uint8_t *)P;
    for (i = 0; i < sizeof *P; i++)
        z[i] = 0;
    for (i = 0; i < sizeof *C; i++)
        ((uint8_t *)C)[i] = 0;
    C->inc[0] = 21418254u; C->inc[1] = 21440000u; C->incs = 10709127u; C->pos_a = -1; C->pos_b = -1; C->uc = 40 << 8; C->vi = 0;
    m->amp0 = 20000; m->amp1 = 20400;
    P->f_serial = 0; P->layout = 3;
    P->sub_tg[0] = P->sub_tg[1] = LRRY_ONE;
    P->pa.g = P->pb.g = P->pd[0].g = P->pd[1].g = 0;
    for (k = 0; k < 2u; k++) { P->model[k] = LM_SAW; P->ratio[k] = 65536u * 3u / 2u; P->pw[k] = 0x80000000u; P->fmidx[k] = 5ll << 30; P->fold[k] = 3 << 24; }
    P->d_bits[0] = P->d_bits[1] = 24; P->d_drive[0] = P->d_drive[1] = 40000000; P->d_lvl[0] = P->d_lvl[1] = Q28C(0.9);
    P->fa_res = 40; P->fb_res = 40; P->fb_comb_fb = Q31C(0.7); P->comb_damp = Q31C(0.3); P->fa_mode = 0; P->fb_mode = LF_LP;
#define BVK_GAIN(s, g) do { P->tg[s][0][0] = P->tg[s][0][1] = P->tg_off[s][0][0] = P->tg_off[s][0][1] = (g); P->tg[s][1][0] = P->tg[s][1][1] = (g); } while (0)
    if (idx != 0u)
        BVK_GAIN(LS_O1, Q28C(0.7));
    switch (idx) {
    case 2: P->model[0] = LM_TRI; break;
    case 3: P->model[0] = LM_SINE; break;
    case 4: P->model[0] = LM_PULSE; break;
    case 5: P->model[0] = LM_SYNC; break;
    case 6: P->model[0] = LM_FM; break;
    case 7: P->model[0] = LM_FOLD; break;
    case 8: case 26:
        P->model[0] = LM_SUPER; P->sup_n[0] = 7;
        for (k = 0; k < 7u; k++) {
            P->sup_mul[0][k] = (uint32_t)(Q28C(1.0) + ((int32_t)k - 3) * 300000); P->sup_pl[0][k] = P->sup_pr[0][k] = Q28C(0.5);
        }
        P->lvp[0][0][0] = P->lvp[0][0][1] = P->lvp_off[0][0][0] = P->lvp_off[0][0][1] = Q28C(0.7); P->lvp[0][1][0] = P->lvp[0][1][1] = Q28C(0.7);
        break;
    case 9: case 14: case 27: BVK_GAIN(LS_O2, Q28C(0.5)); break;
    case 10: BVK_GAIN(LS_NOISE, Q28C(0.3)); break;
    case 11: BVK_GAIN(LS_NOISE, Q28C(0.3)); P->nz_type = 1; break;
    case 12: P->sub_g = Q28C(0.5); P->sub_wave = 0; break;
    case 13: P->sub_g = Q28C(0.5); P->sub_wave = 3; break;
    default: break;
    }
    if (idx == 14u) BVK_GAIN(LS_RING, Q28C(0.4));
    if (idx == 27u) { P->model[1] = LM_SAW; }
    if (idx == 15u || idx == 16u || idx == 17u || idx == 24u || idx == 25u || idx == 26u) {
        C->pos_a = 90;
        P->fa_p24 = idx == 17u || idx == 26u;
        if (idx == 16u) { P->fa_mode = 64; P->fa_always = 1; }
        if (idx == 24u) { P->pa.side = 1; P->pa.g = Q28C(0.6); P->pa.c = Q28C(0.8); P->pa0.side = 1; P->pa0.g = Q28C(0.9); P->pa0.c = Q28C(0.4359); }
    }
    if (idx == 18u || idx == 25u) { P->fb_kind = LB_SVF; C->pos_b = 80; }
    if (idx == 19u || idx == 26u) { P->fb_kind = LB_LADDER; C->pos_b = 80; }
    if (idx == 20u) { P->fb_kind = LB_COMB; C->pos_b = 0; C->comb_d = 200; }
    if (idx == 21u || idx == 23u) { P->d_type[0] = LD_SOFT; P->any_dirt = 1; }
    if (idx == 22u) { P->d_type[0] = LD_FOLD; P->any_dirt = 1; }
    if (idx == 23u || idx == 26u) { P->d_type[1] = LD_HARD; P->any_dirt = 1; P->layout = 4; }
    if (idx == 26u) { P->d_type[0] = LD_FUZZ; P->sub_g = Q28C(0.5); BVK_GAIN(LS_O2, Q28C(0.5)); BVK_GAIN(LS_NOISE, Q28C(0.3)); BVK_GAIN(LS_RING, Q28C(0.4)); P->model[1] = LM_SUPER; P->sup_n[1] = 7;
        for (k = 0; k < 7u; k++) { P->sup_mul[1][k] = (uint32_t)(Q28C(1.0) + ((int32_t)k - 3) * 200000); P->sup_pl[1][k] = P->sup_pr[1][k] = Q28C(0.5); }
        P->lvp[1][0][0] = P->lvp[1][0][1] = P->lvp_off[1][0][0] = P->lvp_off[1][0][1] = Q28C(0.5); P->lvp[1][1][0] = P->lvp[1][1][1] = Q28C(0.5); }
}
static BENCH_FN uint32_t bvk_time(const lrry_vc_t *C, const vmod_t *m, uint32_t n)
{
    uint32_t best = 0xFFFFFFFFu, r, t0, d;
    for (r = 0; r < 24u; r++) {
        t0 = fm1_ticks();
        lrry_voice(&bvk_pp, C, &bvk_vs, m, bvk_oL, bvk_oR, n);
        d = fm1_ticks() - t0;
        if (d < best)
            best = d;
    }
    return best;
}
static BENCH_FN void bench_vk(uint32_t only)
{
    uint32_t idx;
    for (idx = 0; idx < BVK_N; idx++) {
        lrry_vc_t C;
        vmod_t m;
        uint32_t t32, t16, t0z, i;
        char b[160], *d;
        if (only != 0xFFFFFFFFu && only != idx)
            continue;
        for (i = 0; i < sizeof m; i++)
            ((uint8_t *)&m)[i] = 0;
        bvk_cfg(idx, &C, &m);
        lrry_state_clear(&bvk_vs, 60u);
        lrry_voice(&bvk_pp, &C, &bvk_vs, &m, bvk_oL, bvk_oR, CTL);
        t32 = bvk_time(&C, &m, CTL);
        t16 = bvk_time(&C, &m, CTL / 2u);
        t0z = bvk_time(&C, &m, 0u);
        d = bench_put(b, "BENCH,VK,");
        d = bench_put(d, BVK_NAME[idx]);
        d = bench_put(d, ",t32 ");
        d = bench_num(d, (int32_t)(t32 * 100u / FM1_TICKS_PER_US));
        d = bench_put(d, ",t16 ");
        d = bench_num(d, (int32_t)(t16 * 100u / FM1_TICKS_PER_US));
        d = bench_put(d, ",t0 ");
        d = bench_num(d, (int32_t)(t0z * 100u / FM1_TICKS_PER_US));
        d = bench_put(d, ",perblock ");
        d = bench_num(d, ((int32_t)(2u * t16) - (int32_t)t32) * 100 / (int32_t)FM1_TICKS_PER_US);
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
    }
}
static BENCH_FN void bench_con(const char *p)
{
    char w[16], x[24];
    int32_t n = 0, m = 0;
    btl.last_cmd = fm1_ms;
    if (!bench_tok(&p, w, sizeof w)) {
        bench_say("ERR", "bench info reset end load mode set sound mods bypass master morph keysense scene budget ev measure run stop save-test slack calm pause lrun vrun vwin floor tcm", 0);
        return;
    }
    if (bench_ieq(w, "info") || bench_ieq(w, "state")) {
        char b[256], *d;
        if (bench_ieq(w, "info")) {
            bench_resolve();
            bench_line_info(b);
            BENCH_REPLY(b);
        }
        d = bench_put(b, "BENCH,STATE,sess ");
        d = bench_num(d, btl.sess);
        d = bench_put(d, ",run ");
        d = bench_num(d, btl.state);
        d = bench_put(d, ",evfree ");
        d = bench_num(d, (int32_t)(TL_N - (btl.w - btl.r)));
        d = bench_put(d, ",lost ");
        d = bench_num(d, btl.lost);
        d = bench_put(d, ",halves ");
        d = bench_num(d, (int32_t)btl.h);
        d = bench_put(d, ",uptime_ms ");
        d = bench_num(d, (int32_t)fm1_ms);
        d = bench_put(d, ",scn ");
        d = bench_num(d, (int32_t)BENCH_NSCN);
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
        return;
    }
    if (bench.on) {
        bench_err("a BENCH run is going (OCT - stops it)");
        return;
    }
    if (bench_ieq(w, "reset")) {
        bench_tl_on = 0;
        btl.state = TS_IDLE;
        btl.r = btl.w;
        btl.last_h = 0;
        memset(btl.rp, 0, sizeof btl.rp);
        btl.ms0 = 0, btl.ms1 = 0xFFFFFFFFu;
        bench_sess_begin();
        if (ui.menu == 5u)
            ui.menu = 1, ui.force = 1;
        transport_req = 4;
        bench_set(&BENCH_SCN[0]);
        bench_bopen = 0;
        bench_extras_back();
#if BENCH_TM
        for (n = 0; n < 8; n++)
            bench_tm_set((uint32_t)n, 0xFFFFFFFFu);
        bench_tm_clear();
#endif
        bench_say("OK reset", 0, 0);
        return;
    }
    if (bench_ieq(w, "end")) {
        bench_sess_end();
#if BENCH_TM
        for (n = 0; n < 8; n++)
            bench_tm_set((uint32_t)n, 0xFFFFFFFFu);
#endif
        bench_say("OK end", 0, 0);
        return;
    }
#if BENCH_TM
    if (bench_ieq(w, "slack") || bench_ieq(w, "calm") || bench_ieq(w, "pause") || bench_ieq(w, "lrun") || bench_ieq(w, "vrun")) {
        char kind = w[0];
        uint32_t what = kind == 's' ? 0u : kind == 'c' ? 1u : kind == 'l' ? 2u : 3u;
        x[0] = 0;
        if (kind == 'p') {
            if (!bench_tok(&p, x, sizeof x) || !(bench_ieq(x, "on") || bench_ieq(x, "off"))) {
                bench_err("usage: pause on | off (off: no pause after late or very late blocks; real faults still pause)");
                return;
            }
            bench_tm_set(2, bench_ieq(x, "off") ? 1000u : 0xFFFFFFFFu);
            bench_tm_set(3, bench_ieq(x, "off") ? 0u : 0xFFFFFFFFu);
            bench_tm_set(4, bench_ieq(x, "off") ? 0u : 0xFFFFFFFFu);
            bench_say("OK pause", bench_ieq(x, "off") ? "off" : "on", 0);
            return;
        }
        if (bench_tok(&p, x, sizeof x) && (bench_ieq(x, "default") || bench_ieq(x, "def")))
            n = -1;
        else if (!x[0] || !bench_int(x, &n) || n < 0 || n > (what == 0u ? 400000 : what == 1u ? 80000 : 1000) || (what == 2u && n < 1)) {
            bench_err(what == 0u ? "usage: slack TICKS 0..400000 | default (24 ticks = 1 us)" : what == 1u ? "usage: calm MS 0..80000 | default" :
                      what == 2u ? "usage: lrun N 1..1000 | default (late blocks in a row that pause the jobs)" : "usage: vrun N 0..1000 | default (very late blocks in a row that pause the jobs; 0: off, the default since BENCHT4)");
            return;
        }
        bench_tm_set(what, n < 0 ? 0xFFFFFFFFu : (uint32_t)n);
        bench_say("OK", w, x);
        return;
    }
    if (bench_ieq(w, "core1")) {
        x[0] = 0;
        if (!bench_tok(&p, x, sizeof x) || !(bench_ieq(x, "on") || bench_ieq(x, "off"))) {
            bench_err("usage: core1 off | on (off: core 0 renders every voice itself and the budget has the one-core numbers; until bench reset / end)");
            return;
        }
        bench_tm_set(7u, bench_ieq(x, "off") ? 1u : 0u);
        bench_say("OK core1", x, 0);
        return;
    }
    if (bench_ieq(w, "vwin") || bench_ieq(w, "floor")) {
        char x2[16];
        int32_t k = -1, ms = -1;
        uint32_t isf = w[0] == 'f' || w[0] == 'F';
        x[0] = 0, x2[0] = 0;
        if (bench_tok(&p, x, sizeof x) && (bench_ieq(x, "default") || bench_ieq(x, "def"))) {
            bench_tm_set(isf ? 6u : 4u, 0xFFFFFFFFu);
            if (!isf)
                bench_tm_set(5u, 0xFFFFFFFFu);
            bench_say("OK", w, x);
            return;
        }
        if (!x[0] || !bench_int(x, &k) || k < 0 || k > (isf ? 1 : 16)) {
            bench_err(isf ? "usage: floor 0 | 1 | default (the deadline's floor)" : "usage: vwin K [MS] K 0..16 MS 1..60000 | default");
            return;
        }
        if (!isf && bench_tok(&p, x2, sizeof x2) && (!bench_int(x2, &ms) || ms < 1 || ms > 60000)) {
            bench_err("usage: vwin K [MS] K 0..16 MS 1..60000 | default");
            return;
        }
        bench_tm_set(isf ? 6u : 4u, (uint32_t)k);
        if (!isf && ms > 0)
            bench_tm_set(5u, (uint32_t)ms);
        bench_say("OK", w, x);
        return;
    }
    if (bench_ieq(w, "stgmax")) {
        char b[260], *d = bench_put(b, "BENCH,STGMAX");
        uint32_t i;
        for (i = 0; i < 21u; i++) {
            d = bench_put(d, " ");
            d = bench_num(d, (int32_t)(stg_mx[i] / 3u));
            stg_mx[i] = 0;
        }
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
        d = bench_put(b, "BENCH,NTMAX");
        for (i = 0; i < 8u; i++) {
            d = bench_put(d, " ");
            d = bench_num(d, (int32_t)(nt_mx[i] / 3u));
            nt_mx[i] = 0;
        }
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
        return;
    }
    if (bench_ieq(w, "fprobe")) {
        char b[300], *d;
        uint32_t i, nn = lrry_fp_n;
        for (i = 0; i < nn && i < 16u; i++) {
            const lrry_fp_t *f = &lrry_fp[i];
            const int32_t v[16] = {f->pos, f->kk, f->a1, f->a2, f->a3, f->ck, f->t0, f->fax, f->flp, f->frun2, f->inmx, f->outmx, f->ic1, f->ic2, f->jc1, f->jc2};
            uint32_t q;
            d = bench_put(b, "BENCH,FP "); d = bench_num(d, (int32_t)i);
            for (q = 0; q < 16u; q++) { d = bench_put(d, " "); d = bench_num(d, v[q]); }
            bench_put(d, "\r\n");
            BENCH_REPLY(b);
        }
        lrry_fp_v = 0; lrry_fp_n = 0; lrry_fp_arm = 1;
        fmt_int(b, (int32_t)nn);
        bench_say("OK fprobe", b, 0);
        return;
    }
    if (bench_ieq(w, "vage")) {
        char b[300], *d;
        uint32_t c, i;
        (void)c;
#if defined(LRRY_VAGE) && LRRY_VAGE && defined(LRRY_TWOCORE) && LRRY_TWOCORE
        for (c = 0; c < 2u; c++) {
            static const uint8_t AB[4] = {0, 1, 2, 7};
            uint32_t a, q;
            d = bench_put(b, c ? "BENCH,VPASS1" : "BENCH,VPASS0");
            for (a = 0; a < 4u; a++) {
                uint32_t nn = vp_n[c][AB[a]] ? vp_n[c][AB[a]] : 1u;
                d = bench_put(d, " ");
                for (q = 0; q < 5u; q++) { d = bench_num(d, (int32_t)((uint64_t)vp_ps[c][AB[a]][q] * 10u / TC_TICKS_PER_US / nn)); d = bench_put(d, q < 4u ? "," : ""); }
            }
            for (a = 0; a < VP_NB; a++) for (q = 0; q < 5u; q++) vp_ps[c][a][q] = 0;
            bench_put(d, "\r\n");
            BENCH_REPLY(b);
        }
        for (c = 0; c < 2u; c++) {
            d = bench_put(b, c ? "BENCH,VAGE1" : "BENCH,VAGE0");
            for (i = 0; i < VP_NB; i++) {
                uint32_t nn = vp_n[c][i];
                d = bench_put(d, " "); d = bench_num(d, (int32_t)nn);
                d = bench_put(d, ","); d = bench_num(d, nn ? (int32_t)((uint64_t)vp_t[c][i] * 10u / TC_TICKS_PER_US / nn) : 0);
                d = bench_put(d, ","); d = bench_num(d, (int32_t)(vp_mx[c][i] / TC_TICKS_PER_US));
                d = bench_put(d, ","); d = bench_num(d, nn ? (int32_t)((uint64_t)vp_fm[c][i] * 100u / nn) : 0);
                d = bench_put(d, ","); d = bench_num(d, nn ? (int32_t)((uint64_t)vp_im[c][i] * 100u / nn) : 0);
                vp_n[c][i] = vp_t[c][i] = vp_mx[c][i] = vp_fm[c][i] = vp_im[c][i] = 0;
            }
            bench_put(d, "\r\n");
            BENCH_REPLY(b);
        }
#endif
        d = bench_put(b, "BENCH,VSTG");
        for (i = 0; i < 21u; i++) { d = bench_put(d, " "); d = bench_num(d, (int32_t)(stg_mx[i] / 3u)); stg_mx[i] = 0; }
        d = bench_put(d, " NT");
        for (i = 0; i < 8u; i++) { d = bench_put(d, " "); d = bench_num(d, (int32_t)(nt_mx[i] / 3u)); nt_mx[i] = 0; }
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
#ifndef BENCH_HOST
        d = bench_put(b, "BENCH,SHEDS");
        d = bench_put(d, " n"); d = bench_num(d, (int32_t)shp_n);
        for (i = 0; i < shp_n && i < 8u; i++) {
            uint32_t q;
            d = bench_put(d, " ");
            for (q = 0; q < 5u; q++) { d = bench_num(d, (int32_t)shp_ev[i][q]); d = bench_put(d, q < 4u ? "," : ""); }
        }
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
#endif
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
        d = bench_put(b, "BENCH,MCOST");
        {   const uint32_t fv[6] = {lrry_m_first[0], lrry_m_first[1], lrry_m_second[0], lrry_m_second[1], lrry_m_set, lrry_m_fix};
            for (i = 0; i < 6u; i++) { d = bench_put(d, " "); d = bench_num(d, (int32_t)(fv[i] / 16u / TC_TICKS_PER_US)); }
            d = bench_put(d, " k"); d = bench_num(d, (int32_t)lrry_m_fixk);
            d = bench_put(d, " notes"); d = bench_num(d, (int32_t)bnotes); d = bench_put(d, "/"); d = bench_num(d, (int32_t)bnotes1); }
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
#endif
        bench_say("OK vage", 0, 0);
        return;
    }
    if (bench_ieq(w, "vk")) {
        int32_t k = -1;
        char x1[8];
        if (bench_tok(&p, x1, sizeof x1) && bench_int(x1, &k) && k >= 0)
            bench_vk((uint32_t)k);
        else
            bench_vk(0xFFFFFFFFu);
        return;
    }
    if (bench_ieq(w, "cal")) {
        bench_cal();
        return;
    }
    if (bench_ieq(w, "tcm")) {
        bench_tmv_t m;
        char b[200], *d;
        uint32_t i;
        bench_tm_get(&m);
        d = bench_put(b, "BENCH,TCM,very late jobs ");
        d = bench_num(d, (int32_t)m.ev_n);
        d = bench_put(d, ",shown ");
        d = bench_num(d, (int32_t)m.ev_k);
        bench_put(d, " (ms since the test's start, block in the half, voices, delay, run, margin in us)\r\n");
        BENCH_REPLY(b);
        for (i = 0; i < m.ev_k; i++) {
            d = bench_put(b, "BENCH,TCM,");
            d = bench_num(d, (int32_t)m.ev[i].at_ms);
            d = bench_put(d, ",");
            d = bench_num(d, (int32_t)m.ev[i].blk);
            d = bench_put(d, ",");
            d = bench_num(d, (int32_t)m.ev[i].a1);
            d = bench_put(d, ",");
            d = bench_num(d, (int32_t)m.ev[i].a2);
            d = bench_put(d, ",");
            d = bench_num(d, m.ev[i].sd);
            d = bench_put(d, ",");
            d = bench_num(d, m.ev[i].rt);
            d = bench_put(d, ",");
            d = bench_num(d, m.ev[i].mg);
            bench_put(d, "\r\n");
            BENCH_REPLY(b);
        }
        return;
    }
#endif
    if (!btl.sess) {
        bench_err("no session: bench reset first");
        return;
    }
    if (bench_ieq(w, "load")) {
        char nm[16];
        if (!bench_tok(&p, w, sizeof w)) {
            bench_err("usage: load patch PART NN");
            return;
        }
        if (bench_ieq(w, "patch")) {
            if (!bench_arg(&p, &n) || !bench_arg(&p, &m) || n < 1 || n > 1 || m < 1 || m > (int32_t)UP_SLOTS) {
                bench_err("usage: load patch PART(1) NN(1..128)");
                return;
            }
            pc_recall((uint32_t)m - 1u, 0);
            sl_name((uint32_t)m - 1u, nm);
            fmt_int(x, m);
            bench_say("OK patch", x, nm);
        } else
            bench_err("usage: load patch PART NN");
        return;
    }
    if (bench_ieq(w, "sound")) {
        bench_con_sound(p);
        return;
    }
    if (bench_ieq(w, "mods") || bench_ieq(w, "bypass") || bench_ieq(w, "master") || bench_ieq(w, "morph") || bench_ieq(w, "keysense")) {
        bench_con_cal(w, p);
        return;
    }
    if (bench_ieq(w, "set")) {
        bench_con_set(p);
        return;
    }
    if (bench_ieq(w, "scene")) {
        uint32_t i;
        while (*p == ' ')
            p++;
        i = bench_find(p);
        if (i == BR_NONE) {
            bench_err("no such row");
            return;
        }
        bench_set(&BENCH_SCN[i]);
        bench_say("OK scene", p, 0);
        return;
    }
    if (bench_ieq(w, "notesdbg")) {
        bd_t b;
        uint32_t k, g;
        bd_build(&b);
        g = BD_U(b.idle + b.fx);
        con_kv("two", (int32_t)BD_TWO_NOW());
        con_kv("dev", (int32_t)bd_dev_pct());
        con_kv("g", (int32_t)g);
        con_kv("au", (int32_t)bd_lr_au(&b.p));
        con_kv("sends", (int32_t)bd_lr_sends);
        con_kv("cplim", (int32_t)LRRY_CP_LIM);
        con_kv("fxcap", (int32_t)LRRY_FXCAP);
        con_kv("cap", (int32_t)b.p.cap);
        for (k = 1; k <= 8u; k++) {
            con_puts("k");
            con_dec((int32_t)k);
            con_puts(" pk ");
            con_dec((int32_t)bd_lr_peak(&b.p, g, k, BD_TWO_NOW(), bd_dev_pct()));
            con_puts(" fx ");
            con_dec((int32_t)(k * bd_lr_au(&b.p)));
            con_puts("\r\n");
        }
        con_kv("notes", (int32_t)part_notes());
        return;
    }
    if (bench_ieq(w, "fit")) {
        if (bench_arg(&p, &n) && bench_arg(&p, &m) && n >= 0 && n < 4 && m >= 0) {
            bd_fit[n] = (uint32_t)m;
            bench_say("OK fit", 0, 0);
        } else
            bench_err("usage: fit N VALUE");
        return;
    }
    if (bench_ieq(w, "budget")) {
        if (bench_tok(&p, x, sizeof x) && (bench_ieq(x, "OPEN") || bench_ieq(x, "ON"))) {
            bench_bopen = (uint8_t)bench_ieq(x, "OPEN");
            bench_say("OK budget", bench_bopen ? "OPEN" : "ON", 0);
        } else
            bench_err("budget: OPEN or ON");
        return;
    }
    if (bench_ieq(w, "ev")) {
        bench_con_ev(p);
        return;
    }
    if (bench_ieq(w, "measure")) {
        if (bench_arg(&p, &n) && bench_arg(&p, &m) && n >= 0 && m > n) {
            btl.ms0 = (uint32_t)n, btl.ms1 = (uint32_t)m;
            bench_say("OK measure", 0, 0);
        } else
            bench_err("usage: measure T0 T1 (ms)");
        return;
    }
    if (bench_ieq(w, "run")) {
        uint32_t i;
        if (btl.state == TS_RUN || btl.state == TS_ARMED) {
            bench_err("a test is running");
            return;
        }
        if (!bench_tok(&p, x, sizeof x) || !bench_arg(&p, &n) || n < 100 || n > 3600000) {
            bench_err("usage: run NAME MS");
            return;
        }
        for (i = 0; x[i] && i < sizeof btl.name - 1u; i++)
            btl.name[i] = x[i];
        btl.name[i] = 0;
        btl.dur = bench_ms_to_h((uint32_t)n);
        btl.m0 = bench_ms_to_h(btl.ms0);
        btl.m1 = btl.ms1 == 0xFFFFFFFFu ? btl.dur : bench_ms_to_h(btl.ms1);
        btl.lost = 0, btl.flashes = 0, btl.win = 0, btl.flash_req = 0, btl.reported = 0;
        btl.n1 = btl.n0 = btl.s1 = btl.s0 = btl.c1 = btl.c0 = btl.d1 = btl.d0 = btl.pk1 = 0;
        btl.vsum = btl.vn = btl.lfn = 0;
#if BENCH_TC
        bench_tc_get(&btl.tc0);
#endif
#if BENCH_TM
        bench_tm_clear();
#endif
        memset(btl.rp, 0, sizeof btl.rp);
        btl.h = 0;
        btl.state = TS_ARMED;
        RING_PUBLISH();
        bench_tl_on = 1;
        bench_say("OK run", btl.name, 0);
        return;
    }
    if (bench_ieq(w, "stop")) {
        if (btl.state == TS_RUN || btl.state == TS_ARMED) {
            bench_tl_on = 0;
            btl.state = TS_STOP;
        }
        bench_say("OK stop", 0, 0);
        return;
    }
    if (bench_ieq(w, "save-test")) {
        bench_flash_write();
        bench_say(btl.flashes ? "OK save-test" : "ERR save-test: nothing written", 0, 0);
        return;
    }
    bench_err("unknown word");
}
