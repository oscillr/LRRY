/* SPDX-License-Identifier: GPL-3.0-only */

#include "budget.h"

#define BD_UM(i, m) ((((uint32_t)(i)) * 64u * (m) + 2099u) / 2100u)
#define BD_U(i) BD_UM(i, BUDGET_MARGIN)
#define BD_UDL(i) BD_UM(i, BUDGET_DL_MARGIN)

#define BD_F12 89u
#define BD_F24 123u
#define BD_PART_ON 64u
#define BD_MORPH 36u
#define BD_CYCLE 13u
#define BD_KTRK 1u
#define BD_MX_SLOT 20u  
#define BD_LFO 0u  
#define BD_ARP 303u  

static const uint16_t BD_IDLE[2] = {317, 319};
static const uint16_t BD_BUS[2] = {238, 496};
static const uint16_t BD_CHO[2] = {305, 553};
static const uint16_t BD_DLY[2][4] = {{295, 320, 365, 413}, {539, 537, 673, 712}};
static const uint16_t BD_REV[2][6] = {{246, 272, 295, 289, 299, 312}, {463, 516, 535, 590, 555, 565}};
static const uint16_t BD_SHD[2] = {386, 752};
static const uint16_t BD_SHM[2] = {390, 758};
#define BD_SHDM 387u
#define BD_REV_BYP 121u
#define BD_WIDTH 39u
#define BD_BMONO 38u
#define BD_LR_WIDTH 46u
#define BD_LR_WARM 134u
#define BD_LR_BMONO 46u
#define BD_LR_SENDS_ON 43u
#define BD_LR_SENDS_ANY 59u
static const uint16_t BD_LR_REVF[6] = {171, 177, 161, 161, 161, 177};
static const uint16_t BD_LR_DLYF[4] = {148, 151, 151, 151};
#define BD_LR_CHOF 66u

typedef struct {
    uint32_t eng, filt, ext;
    uint32_t misc;
    uint32_t base;
    uint32_t cap;
    uint32_t on;
    uint32_t mph;
    uint32_t mxs;
    uint32_t chpk;
    uint32_t bst, bst0;
} bd_part_t;
typedef struct { uint32_t idle, fx; bd_part_t p; } bd_t;

static uint32_t bd_slope(const int16_t *p)
{
    uint32_t i, mc = 0;
    for (i = 0; i < NMSLOT; i++)
        mc |= p[MSLOT_ID(i)] && p[MSLOT_DST(i)] == MD_MF_CUTOFF && p[MSLOT_AMT(i)];
    if (p[P_MF_CUTOFF] >= (int16_t)UF_STEPS && p[P_MF_MODE] <= 0 && p[P_MF_RES] <= 0 && !p[P_KTRK] &&
        !p[P_LD_FLT] && !p[P_FE_FLT] && !p[P_ED_FLT] && !p[P_L2FLT] && !mc)
        return 0;
    return p[P_MF_SLOPE] == 2 ? 2u : 1u;
}
static const int16_t *volatile bd_ahead;
static const int16_t *bd_now(const track_t *t, int16_t *q)
{
    const int16_t *a = bd_ahead;
    if (a)
        return a;
    if (t->mwon || t != &trk || !morph_view_on())
        return t->p;
    morph_view_all(q);
    return q;
}

#define BD_LR_T(t10) (((t10) * 4526u + 5000u) / 10000u)
#define BD_LR_FIXED_PCT 71u
static const uint16_t BD_LR_MODEL[8] = {0, 0, 4, 14, 31, 0  , 61, 0};
#define BD_LR_BASE 220u
#define BD_LR_OSC2 94u
#define BD_LR_NOISE 80u
#define BD_LR_RING 88u
#define BD_LR_FA12 150u
#define BD_LR_FAMIX24 122u
#define BD_LR_DRIFT 5u
#define BD_LR_DRIFT_OPEN 85u
#define BD_LR_FAMIX 22u
#define BD_LR_FA24 254u
static const uint16_t BD_LR_FB_SVF[7] = {0, 101, 100, 124, 122, 0, 0};
#define BD_LR_FB_LAD 248u
#define BD_LR_BK_LAD 58u
#define BD_LR_BK_COMB 51u
#define BD_LR_BK_FOLD 30u
#define BD_LR_FB_COMB 186u
static const uint16_t BD_LR_DIRT[6] = {0, 146, 117, 237, 157, 181};
#define BD_LR_MXV0 12u
#define BD_LR_SLOTV 0u
#define BD_LR_MS 20u
#define BD_LR_DRY 17u
#define BD_LR_PAN 31u
#define BD_LR_SUB_B 41u
#define BD_LR_SUB_C 126u
#define BD_LR_SUB 107u
#if LRRY_BENCH
static uint32_t bd_fit[4];
#define BD_FIT(i, v) (bd_fit[i] ? bd_fit[i] : (v))
#else
#define BD_FIT(i, v) (v)
#endif
#ifndef BD_LR_CTL
#define BD_LR_CTL 85u
#endif
#ifndef BD_LR_HO0
#define BD_LR_HO0 235u
#endif
#define BD_LR_HO1 5u
#define BD_LR_GLOBAL 1048u
#ifndef BD_LR_BURST
#define BD_LR_BURST 0u
#endif
#ifndef BD_LR_BURST0
#define BD_LR_BURST0 0u
#endif
#define BD_LR_J1 710u
#ifndef BD_LR_IMB
#define BD_LR_IMB 0u
#endif
#define BD_LR_K12 500u
#define BD_LR_C1N 6u
#ifndef BD_LR_MXPK0
#define BD_LR_MXPK0 300u
#endif
#ifndef BD_LR_MXPK
#define BD_LR_MXPK 60u
#endif
#ifndef BD_LR_KX
#define BD_LR_KX 400u
#endif
#ifndef BD_LR_CHORDPK
#define BD_LR_CHORDPK 250u
#endif
#ifndef BD_LR_J2
#define BD_LR_J2 400u
#endif
#define BD_LR_FBMOD 5u
static uint32_t bd_lr_osc(const int16_t *x, uint32_t o)
{
    uint32_t m = (uint32_t)clamp(x[o ? X_O2MODEL : X_O1MODEL], 0, 7), n;
    if (m != 5u)
        return BD_LR_MODEL[m];
    n = 1u + (((uint32_t)clamp(x[(o ? X_O2P2 : X_O1P2)], 0, 127) * 6u + 63u) / 127u);
    return 68u * n - 18u;
}
static uint32_t bd_lrry_voice(const int16_t *p, uint32_t sl)
{
    uint32_t bd_dry_a, bd_dry_b;
    const int16_t *x = &p[XW_BASE];
    uint32_t c = BD_LR_BASE, o2 = x[X_O2LVL] > 0 || x[X_RGLVL] > 0, ty = (uint32_t)clamp(p[P_TWTYPE], 0, 6), i;
    uint8_t mr[MD_N] = {0};
    for (i = 0; i < NMSLOT; i++)
        if (p[MSLOT_ID(i)] && p[MSLOT_AMT(i)] && (uint32_t)p[MSLOT_DST(i)] < MD_N)
            mr[p[MSLOT_DST(i)]] = 1;
    c += bd_lr_osc(x, 0);
    if (o2)
        c += BD_LR_OSC2 + bd_lr_osc(x, 1);
    c += x[X_NZLVL] > 0 ? BD_LR_NOISE : 0u;
    c += x[X_RGLVL] > 0 ? BD_LR_RING : 0u;
    c += sl == 2u ? BD_LR_FA24 : sl ? BD_LR_FA12 : 0u;
    c += sl && p[P_MF_MODE] != 0 ? sl == 2u ? BD_LR_FAMIX24 : BD_LR_FAMIX : 0u;
    c += p[P_DRIFT] || mr[MD_DRIFT] ? BD_LR_DRIFT + (sl ? 0u : BD_LR_DRIFT_OPEN) : 0u;
    if (ty) {
        c += ty == 5u ? BD_LR_FB_LAD : ty == 6u ? BD_LR_FB_COMB : BD_LR_FB_SVF[ty];
        c += p[P_BGUARD] && ty == 5u ? BD_LR_BK_LAD : p[P_BGUARD] && ty == 6u ? BD_LR_BK_COMB : 0u;
        if (x[X_TW_KTRK] || x[X_TW_FE] || x[X_TW_LFO1] || x[X_TW_LFO2])
            c += BD_LR_FBMOD;
        for (i = 0; i < NMSLOT; i++)
            if (p[MSLOT_ID(i)] && p[MSLOT_DST(i)] == MD_TW_CUTOFF && p[MSLOT_AMT(i)]) {
                c += BD_LR_FBMOD;
                break;
            }
    }
    c += BD_LR_DIRT[clamp(x[X_DATYPE], 0, 5)];
    c += p[P_BGUARD] && x[X_DATYPE] == 3 ? BD_LR_BK_FOLD : 0u;
    {
        uint32_t ra = 0, rb = 0;
        for (i = 0; i < NMSLOT; i++)
            if (p[MSLOT_ID(i)] && p[MSLOT_AMT(i)]) {
                ra |= p[MSLOT_DST(i)] == MD_DADRY;
                rb |= p[MSLOT_DST(i)] == MD_DBDRY;
            }
        bd_dry_a = x[X_DATYPE] && (p[P_DADRY] > 0 || ra);
        bd_dry_b = x[X_DBTYPE] && (p[P_DBDRY] > 0 || rb);
    }
    c += bd_dry_a ? BD_LR_DRY : 0u;
    {
        uint32_t ly = (uint32_t)clamp(x[X_ROUTE], 0, 8), bq = 1;
        static const uint8_t lvl[4] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL}, bal[4] = {X_O1BUS, X_O2BUS, X_NZBUS, X_RGBUS};
        if (ty == 0u && (ly == 0u || ly == 2u || ly == 3u || ly == 7u)) {
            bq = x[X_SUBLVL] > 0 && x[X_SUBBUS] > -64 && x[X_SUBBUS] < 63;
            for (i = 0; i < 4u; i++)
                bq |= x[lvl[i]] > 0 && x[bal[i]] + p[P_BLEND] > -63;
            for (i = 0; i < NMSLOT; i++) {
                const int32_t d = p[MSLOT_DST(i)];
                bq |= p[MSLOT_ID(i)] && p[MSLOT_AMT(i)] && (d == MD_O1BUS || d == MD_O2BUS || d == MD_NZBUS || d == MD_RGBUS || d == MD_BLEND || d == MD_SUBBUS);
            }
        }
        c += bq ? BD_LR_DIRT[clamp(x[X_DBTYPE], 0, 5)] : 0u;
        c += bq && p[P_BGUARD] && x[X_DBTYPE] == 3 ? BD_LR_BK_FOLD : 0u;
        c += bq && bd_dry_b ? BD_LR_DRY : 0u;
    }
    {
        uint32_t np = ((x[X_O1PAN] != 0 || mr[MD_O1PAN])) + (o2 && (x[X_O2PAN] != 0 || mr[MD_O2PAN])) + (x[X_NZLVL] > 0 && (x[X_NZPAN] != 0 || mr[MD_NZPAN])) + (x[X_RGLVL] > 0 && (x[X_RGPAN] != 0 || mr[MD_RGPAN])) + (x[X_SUBLVL] > 0 && (x[X_SUBPAN] != 0 || mr[MD_SUBPAN])) +
                      (sl && (x[X_MF_PAN] != 0 || mr[MD_MF_PAN])) + (ty && (x[X_TW_PAN] != 0 || mr[MD_TW_PAN])) + (x[X_DATYPE] > 0 && (x[X_DAPAN] != 0 || mr[MD_DAPAN])) + (x[X_DBTYPE] > 0 && (x[X_DBPAN] != 0 || mr[MD_DBPAN]));
        c += np * BD_LR_PAN;
    }
    {
        uint32_t ns = 0;
        for (i = 0; i < NMSLOT; i++)
            ns += p[MSLOT_ID(i)] && p[MSLOT_DST(i)] && p[MSLOT_AMT(i)];
        c += ns ? BD_LR_MXV0 + ns * BD_LR_SLOTV : 0u;
    }
    c += x[X_SUBLVL] > 0 ? BD_LR_SUB + (x[X_SUBBUS] > 0 ? BD_LR_SUB_C : x[X_SUBBUS] > -64 ? BD_LR_SUB_B : 0u) : 0u;
    {
        static const uint8_t BD_LR_LAYOUT[9] = {0, 24, 0, 0, 24, 24, 54, 109, 101};
        c += BD_LR_LAYOUT[clamp(x[X_ROUTE], 0, 8)];
    }
    return BD_LR_T(c);
}
static void bd_part(const track_t *t, bd_part_t *r)
{
    int16_t now[EXT_P_LEN];
    const int16_t *p = bd_now(t, now);
    uint32_t i, sl, lf = 0;
    memset(r, 0, sizeof *r);
    r->cap = NOTES_MAX;
    r->cap = r->cap < NVOICE ? r->cap : NVOICE;
    if (p[P_VOICE] == V_MONO || p[P_VOICE] == V_LEGATO)
        r->cap = 1;
    if (p[P_MUTE])
        return;
    r->on = 1;
    sl = bd_slope(p);
    r->filt = sl == 2u ? BD_F24 : sl ? BD_F12 : 0;
    r->misc = sl && p[P_KTRK] ? BD_KTRK : 0;
    for (i = 0; i < NMSLOT; i++) {
        const int16_t q[3] = {p[MSLOT_ID(i)], p[MSLOT_DST(i)], p[MSLOT_AMT(i)]};
        if (q[0] && q[1] && q[2]) {
            r->misc += BD_MX_SLOT;
            r->mxs++;
            lf |= (q[0] == MS_LFO ? 1u : 0u) | (q[0] == MS_LFO2 ? 2u : 0u);
        }
    }
    r->misc += ((lf & 1u) + (lf >> 1)) * BD_LFO;
    r->misc += arp_mode(t) ? BD_ARP : 0;
    r->base = BD_PART_ON;
    {
        int16_t q[EXT_P_LEN];
        const int16_t *v = LRRY_MACRO_COSTS(t, p, q);
        r->eng = bd_lrry_voice(v, bd_slope(v));
    }
    r->filt = 0;
    r->mph = mph.nid != 0;
    r->misc += mph.nid ? BD_MORPH : 0u;
    r->ext = 0u;
    r->chpk = p[P_CHRD] ? BD_LR_CHORDPK : 0u;
    r->bst = clamp(p[P_TWTYPE], 0, 6) == 6 ? BD_LR_T(BD_LR_BURST) : 0u;
    r->bst0 = clamp(p[P_TWTYPE], 0, 6) == 6 ? BD_LR_T(BD_LR_BURST0) : 0u;
    for (i = 0; i < NMSLOT; i++)
        if (p[MSLOT_ID(i)] == MS_CYCLE && p[MSLOT_DST(i)] && p[MSLOT_AMT(i)]) {
            r->ext += BD_CYCLE;
            break;
        }
}

static uint32_t part_cost(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.eng + r.filt + r.ext);
}
static uint32_t part_fixed(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.misc + r.base);
}
static void part_dl(const track_t *t, uint32_t *fixed, uint32_t *voice)
{
    bd_part_t r;
    bd_part(t, &r);
    *fixed = BD_UDL(r.misc + r.base);
    *voice = BD_UDL(r.eng + r.filt + r.ext);
}

static uint8_t bd_lr_sends;
static void bd_global(uint32_t *idle, uint32_t *fx)
{
    int16_t now[EXT_P_LEN];
    const int16_t *p = bd_now(&trk, now);
    uint32_t m = 0u  , dm = dly_mode_run(), rt = rtype_run(song.g[G_RTYPE]), cho = 0, dly = 0, rev = 0;
    int32_t t = 0, lrb = 0;
    *idle = BD_IDLE[m];
    uint32_t drun = !(dly_idle && (p[P_DLY] == 0 || (byp_sh & BYS_DLY))),
             rrun = !(rev_resting() && (p[P_REV] == 0 || (byp_sh & BYS_REV)));    
    cho |= !p[P_MUTE] && p[P_CHOR] != 0 && !(byp_sh & BYS_CHO), dly |= !p[P_MUTE] && p[P_DLY] != 0 && drun, rev |= !p[P_MUTE] && p[P_REV] != 0 && rrun;
    bd_lr_sends = LRRY_FX_SENDS && !(mods_off & MODS_SENDS) && (cho | dly | rev);
    if (LRRY_FX_SENDS && !(mods_off & MODS_SENDS)) {    
        {
            lrb = (int32_t)BD_LR_SENDS_ON + (drun || rrun || cho ? (int32_t)BD_LR_SENDS_ANY : 0) + (rrun ? (int32_t)BD_LR_REVF[rt] : 0) + (drun ? (int32_t)BD_LR_DLYF[dm] : 0) +
                  (cho ? (int32_t)BD_LR_CHOF : 0);
            t = 0;
        }
    }
    if (!m) {
        t += LRRY_MACRO_WIDTH(wd_sel) != 100u && !(byp_sh & BYS_MST) ? (int32_t)BD_WIDTH : 0;
        t += bm_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_BMONO : 0;
    }
#if LRRY_VELO
    t += sense_running() ? 23 : 0;
#endif
    *idle = BD_LR_T(BD_LR_GLOBAL);
    t = (t * (int32_t)BD_LR_FIXED_PCT + 50) / 100 + lrb;
    if (!m)
        t += (LRRY_MACRO_WIDTH(wd_sel) != 100u && !(byp_sh & BYS_MST) ? (int32_t)BD_LR_WIDTH - ((int32_t)BD_WIDTH * (int32_t)BD_LR_FIXED_PCT + 50) / 100 : 0) +
             (bm_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_LR_BMONO - ((int32_t)BD_BMONO * (int32_t)BD_LR_FIXED_PCT + 50) / 100 : 0) +
             (aw_sel ? (int32_t)BD_LR_WARM : 0);    
    *fx = (uint32_t)t;
}
static uint32_t global_cost(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_U(i + f);
}
static uint32_t global_cost_dl(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_UDL(i + f);
}

static void bd_build(bd_t *b)
{
    bd_global(&b->idle, &b->fx);
    b->p = (bd_part_t){0};
    bd_part(&trk, &b->p);
}
#if !defined(BD_BOTH_MODELS)
#define BD_BOTH_MODELS 0
#endif
#define BD_PIPE_CODE (LRRY_PIPELINE || BD_BOTH_MODELS)
#if LRRY_PIPELINE
#define BD_TWO_NOW() (bd_two_now() ? 2u : 0u)
#else
#define BD_TWO_NOW() bd_two_now()
#endif
#define LRRY_DEV_PCT 100u
#define LRRY_MARGIN 500u
#ifndef LRRY_CP_TOP
#define LRRY_CP_TOP 9650u
#endif
#define LRRY_CP_LIM (BD_FIT(0, LRRY_CP_TOP) - LRRY_MARGIN)
#define LRRY_CP_LIM_OLD2 (8310u - LRRY_MARGIN)
#define LRRY_CP_LIM1 (8060u - LRRY_MARGIN)
#define LRRY_CP_LIM1_OLD (8710u - LRRY_MARGIN)
#define LRRY_MEAS_MS 200u
static uint32_t bd_meas_key, bd_meas_t;
static uint16_t bd_meas_pct;
static uint8_t bd_meas_n;
#define LRRY_MEAS_N 4u
#define LRRY_MEAS_OK 8500u
static uint16_t bd_meas_ring[LRRY_MEAS_N];
static uint8_t bd_meas_w;
static uint32_t bd_meas_ovl;
#ifndef LRRY_MEAS_GATE
#define LRRY_MEAS_GATE 0
#endif
static uint32_t bd_dev_pct(void) { return LRRY_MEAS_GATE && bd_meas_pct > LRRY_DEV_PCT ? bd_meas_pct : LRRY_DEV_PCT; }
static uint32_t bd_lr_peak(const bd_part_t *r, uint32_t g, uint32_t k, uint32_t two, uint32_t dev)
{
    uint32_t c = BD_U(r->eng + r->filt + r->ext), fx = BD_U(r->misc + r->base);
    uint32_t cu = (c * dev + 99u) / 100u, ccu = BD_U(BD_LR_T(BD_LR_CTL)) < cu ? BD_U(BD_LR_T(BD_LR_CTL)) : cu, au = cu - ccu;
    uint32_t bu = (BD_U(r->bst) * dev + 99u) / 100u, b0 = (BD_U(r->bst0) * dev + 99u) / 100u, cp, nb = k;
    uint32_t n1 = k / 2u, n0 = k - n1, h0 = (BD_U(BD_LR_HO0) * dev + 99u) / 100u, h1 = (BD_U(BD_LR_HO1) * dev + 99u) / 100u;
    uint32_t mf0 = 0, mb = 0;
#if LRRY_PIPELINE
#define LRRY_M_U(tk) (((tk) * 147u + 128u) >> 8)
    if (lrry_h_set && lrry_m_snd == LRRY_M_KEY()) {
        uint32_t am = LRRY_M_U(lrry_h_set);
        if (am > au) {
            au = am;
            cu = au + ccu;
        }
    }
#endif
    uint32_t cs = h0 + k * ccu + (n0 * au > h1 + n1 * au ? n0 * au : h1 + n1 * au);
#if BD_PIPE_CODE
    if (two == 2u && k >= 2u) {
        uint32_t f0 = g + fx + h0 + k * ccu, lim1 = k < BD_LR_C1N ? k : BD_LR_C1N, best, nbest;
        f0 = mf0 > f0 ? mf0 : f0;
        uint32_t tot = f0 + k * au + h1;
        if (2u * (h1 + lim1 * au) >= tot) {
            best = (tot + 1u) / 2u;
            nbest = k / 2u;
        } else {
            best = f0 + (k - lim1) * au;
            nbest = k - lim1;
        }
        best += (au * BD_LR_IMB + 50u) / 100u;
        if (best < g + fx + k * cu) {
            cp = best + BD_FIT(2, BD_LR_J2);
            nb = nbest;
        } else
            cp = g + fx + k * cu + BD_FIT(2, BD_LR_J2);
        return cp + b0 + nb * bu + mb + (r->mxs || r->mph ? BD_LR_MXPK0 + k * BD_LR_MXPK : 0u) + (k > 3u ? ((k < 7u ? k : 7u) - 3u) * BD_FIT(1, BD_LR_KX) : 0u) + (k > 12u ? (k - 12u) * BD_LR_K12 : 0u) + r->chpk;
    }
#endif
    if (two && k >= 2u && cs < k * cu) {
        cp = g + fx + cs + BD_LR_J2;
        nb = n0;
    } else
        cp = g + fx + k * cu + (two ? BD_LR_J2 : BD_LR_J1);
    return cp + b0 + nb * bu + mb + (r->mxs || r->mph ? BD_LR_MXPK0 + k * BD_LR_MXPK : 0u) + (two && k > 3u ? ((k < 7u ? k : 7u) - 3u) * BD_FIT(1, BD_LR_KX) : 0u) + (two && k >= 2u ? r->chpk : 0u);
}
#define LRRY_FXCAP 11200u
static uint32_t bd_lr_au(const bd_part_t *r)
{
    uint32_t cu = (BD_U(r->eng + r->filt + r->ext) * bd_dev_pct() + 99u) / 100u, ccu = BD_U(BD_LR_T(BD_LR_CTL));
    return cu > ccu ? cu - ccu : 0u;
}
static void budget_solve2(const bd_t *b, uint32_t *out, uint32_t two)
{
    uint32_t g = BD_U(b->idle + b->fx), k;
    if (!b->p.on) {
        *out = b->p.cap;
        return;
    }
    for (k = b->p.cap; k > 1u; k--)
        if (bd_lr_peak(&b->p, g, k, two, bd_dev_pct()) <= (two ? LRRY_CP_LIM : LRRY_CP_LIM1) && !(two && bd_lr_sends && k * bd_lr_au(&b->p) > BD_FIT(3, LRRY_FXCAP)))
            break;
    *out = k;
}
static void budget_solve(const bd_t *b, uint32_t *out) { budget_solve2(b, out, BD_TWO_NOW()); }

static uint32_t bd_two_now(void)
{
#if LRRY_TWOCORE
    return tc.up && !tc.failed && !tcr.paused TCR_AND_NOT_NOCORE1;
#else
    return 0;
#endif
}

static uint32_t part_notes(void)
{
    bd_t b;
    uint32_t n;
    bd_build(&b);
    budget_solve(&b, &n);
    return n;
}
static uint8_t part_notes_shown(void)
{
    if (bnotes)
        return bnotes;
    return (uint8_t)part_notes();
}

static uint8_t part_notes_reason(void)
{
    bd_t b, q;
    uint32_t n, m, k, best = 0, gain = 0, bcost = 0;
    static const uint8_t WHY[3] = {NR_FILTER, NR_FX, NR_MISC};
    bd_build(&b);
    budget_solve(&b, &n);
    for (k = 0; k < 3u; k++) {
        uint32_t cost = 0;
        q = b;
        switch (k) {
        case 0: cost = q.p.filt > BD_F12 ? q.p.filt - BD_F12 : 0, q.p.filt = BD_F12 * (q.p.filt != 0); break;
        case 1: cost = q.fx, q.fx = 0; break;
        default: cost = q.p.misc + q.p.ext, q.p.misc = q.p.ext = 0; break;
        }
        if (!cost)
            continue;
        budget_solve(&q, &m);
        if (m > n && (m - n > gain || (m - n == gain && cost > bcost))) {
            gain = m - n;
            bcost = cost;
            best = WHY[k];
        }
    }
    if (best)
        return (uint8_t)best;
    if (n >= b.p.cap)
        return b.p.cap < NOTES_MAX && b.p.cap < NVOICE ? NR_ENGINE : NR_NONE;
    return NR_ENGINE;
}

static void bd_measure(const bd_t *b, uint32_t two)
{
    const bd_part_t *r = &b->p;
    uint32_t key, n = 0, i, c, cc, a, g, fx, x, m, dev;
    if (!r->on)
        return;
    c = BD_U(r->eng + r->filt + r->ext);
    fx = BD_U(r->misc + r->base);
    g = BD_U(b->idle + b->fx);
    key = c * 2654435761u ^ fx * 40503u ^ g;
    if (key != bd_meas_key) {
        bd_meas_key = key;
        bd_meas_pct = 0;
        bd_meas_n = 0xFFu;
        memset(bd_meas_ring, 0, sizeof bd_meas_ring);
        bd_meas_w = 0;
    }
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].active && trk.v[i].stage != 4u;
    if (n != bd_meas_n || ovl_lite || ovl_count != bd_meas_ovl) {
        bd_meas_n = (uint8_t)n;
        bd_meas_t = fm1_ms;
        bd_meas_ovl = ovl_count;
        return;
    }
    if (!n || fm1_ms - bd_meas_t < LRRY_MEAS_MS)
        return;
    bd_meas_t = fm1_ms;
    cc = BD_U(BD_LR_T(BD_LR_CTL)) < c ? BD_U(BD_LR_T(BD_LR_CTL)) : c;
    a = c - cc;
    if (two && n >= 2u) {
        uint32_t n1 = n / 2u, n0 = n - n1;
        x = BD_U(BD_LR_HO0) + n * cc + (n0 * a > BD_U(BD_LR_HO1) + n1 * a ? n0 * a : BD_U(BD_LR_HO1) + n1 * a);
#if BD_PIPE_CODE
        if (two == 2u) {
            uint32_t best = 0xFFFFFFFFu, nn, w0, w1, m, lim1 = n < LRRY_C1_MAX ? n : LRRY_C1_MAX;
            for (nn = 1; nn <= lim1; nn++) {
                w0 = g + fx + BD_U(BD_LR_HO0) + n * cc + (n - nn) * a;
                w1 = BD_U(BD_LR_HO1) + nn * a;
                m = w0 > w1 ? w0 : w1;
                best = m < best ? m : best;
            }
            x = best > g + fx ? best - g - fx : 0u;
        }
#endif
        if (x > n * c)
            x = n * c;
    } else
        x = n * c;
    m = song.cpu_q8 * 10000u / 256u;
    if (!x || m <= g + fx || m >= LRRY_MEAS_OK)
        return;
    dev = (m - g - fx) * 100u / x;
    if (dev > 400u)
        dev = 400u;
    bd_meas_ring[bd_meas_w] = (uint16_t)dev;
    bd_meas_w = (uint8_t)((bd_meas_w + 1u) % LRRY_MEAS_N);
    for (i = 0, dev = 0; i < LRRY_MEAS_N; i++)
        dev = bd_meas_ring[i] > dev ? bd_meas_ring[i] : dev;
    bd_meas_pct = (uint16_t)dev;
}
static __attribute__((noinline)) uint32_t budget_notes_fresh(void)
{
    bd_t b;
    uint32_t n;
    bd_build(&b);
    budget_solve2(&b, &n, bd_one_now ? 0u : BD_TWO_NOW());
    return n;
}
static __attribute__((noinline, unused)) uint32_t budget_peak_at(const int16_t *q, uint32_t k)
{
    bd_t b;
    bd_ahead = q;
    bd_build(&b);
    bd_ahead = 0;
    return b.p.on ? bd_lr_peak(&b.p, BD_U(b.idle + b.fx), k, bd_one_now ? 0u : BD_TWO_NOW(), bd_dev_pct()) : 0u;
}
static void budget_poll(void)
{
    bd_t b;
    uint32_t n;
#if LRRY_BENCH
    if (bench_bopen) {
        bnotes = bnotes1 = 0;
        return;
    }
#endif
    bd_build(&b);
#if LRRY_PIPELINE
    {
        int16_t q[EXT_P_LEN];
        const int16_t *v = LRRY_MACRO_COSTS(&trk, trk.p, q);
        lrry_m_set_key = b.p.on ? bd_lrry_voice(v, bd_slope(v)) + b.p.ext : 0u;
    }
#endif
    lrry_sp_gx = (uint16_t)(b.fx < 65535u ? b.fx : 65535u);
    bd_measure(&b, BD_TWO_NOW());
    budget_solve2(&b, &n, 0);
    bnotes1 = (uint8_t)n;
    if (bd_two_now())
        budget_solve2(&b, &n, BD_TWO_NOW());
    bnotes = (uint8_t)n;
}
