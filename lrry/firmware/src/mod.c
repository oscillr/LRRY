/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { MS_OFF, MS_LFO, MS_AMP_ENV, MS_VEL, MS_KEY, MS_RAND, MS_MODW, MS_AT, MS_EXPR, MS_SH, MS_SLEW,
       MS_FILTER_ENV,
       MS_LFO2,
       MS_MORPH,
       MS_CYCLE,
       MS_BREATH, MS_FOOT,
       MS_BEND, MS_SUS,
       MS_N };
enum { MD_OFF, MD_PITCH, MD_MF_CUTOFF,
       MD_TIMBRE,
       MD_AMP, MD_PAN,
       MD_NZPAN, MD_RGPAN, MD_DAPAN, MD_DBPAN,
       MD_RATE, MD_VIB,
       MD_O1P1, MD_O1P2, MD_O1P3, MD_O2P1, MD_O2P2, MD_O2P3,
       MD_O1LVL, MD_O2LVL,
       MD_DEPTH,
       MD_RATE2, MD_DEPTH2,
       MD_PATCH_LEVEL,
       MD_NZLVL, MD_RGLVL,
       MD_O1CRS, MD_O1FIN, MD_O2CRS, MD_O2FIN,
       MD_DALVL, MD_DBLVL,
       MD_FE_ATK, MD_FE_DEC, MD_FE_SUS, MD_FE_REL, MD_FE_FLT,
       MD_O1BUS,
       MD_MF_RES,
       MD_O2BUS, MD_NZBUS, MD_RGBUS,
       MD_REV,
       MD_CHO, MD_DLY, MD_DFB,
       MD_MF_MODE,
       MD_AATK, MD_ADEC, MD_ASUS, MD_AREL,
       MD_TW_CUTOFF,
       MD_TW_RES,
       MD_DA_DRIVE,
       MD_BLEND,
       MD_SUBLVL,
       MD_DADRY,
       MD_O1PAN, MD_O2PAN, MD_MF_PAN, MD_TW_PAN, MD_SUBPAN,
       MD_DBDRY,
       MD_BDRV,
       MD_DRIFT, MD_WARMTH,
       MD_SUBBUS,
       MD_N };
#define MD_PER_VOICE(d) ((d) == MD_PITCH || (d) == MD_MF_CUTOFF || (d) == MD_AMP)
#define MD_SPARE(d) ((void)(d), 0)
#define MD_OSCP(d) ((d) >= MD_O1P1 && (d) <= MD_O2P3)
#define MD_N_026 (MD_DEPTH2 + 1)
_Static_assert(NELEM(N_MSRC) == MS_N && NELEM(N_MDST) == MD_N, "N_MSRC / N_MDST == MS_* / MD_*");
_Static_assert(MD_TIMBRE == 3 && MD_DBPAN == 9 && MD_O1P1 == 12 && MD_O2LVL == 19 && MD_PATCH_LEVEL == 23 && MD_DBLVL == 31 && MD_O1BUS == 37 && MD_MF_RES == 38 && MD_RGBUS == 41 && MD_MF_MODE == 46 && MD_AATK == 47 &&
               MD_DADRY == 56 && MD_DBDRY == 62 && MD_O1PAN == 57 && MD_BDRV == 63 && MD_DRIFT == 64 && MD_WARMTH == 65 && MD_SUBBUS == 66 && MD_N == 67, "matrix DST: the L/RRY numbers");
_Static_assert(MD_TW_CUTOFF == EXT_MD_CUT2 && MD_TW_RES == EXT_MD_RES2 && MD_DA_DRIVE == EXT_MD_DRIVE && MD_BLEND == EXT_MD_BLEND && MD_SUBLVL == EXT_MD_SUBLVL && MS_CYCLE == EXT_MS_CYCLE && MS_BREATH == 15 && MS_FOOT == 16 && MS_BEND == 17 && MS_SUS == 18 && MS_N == 19,
               "ext.h: the matrix numbers 51..55 and source 14");
_Static_assert(P_DEC == P_ATK + 1 && P_SUS == P_ATK + 2 && P_REL == P_ATK + 3, "the AMP ENV times in a row");
_Static_assert(P_M2SRC == P_M1SRC + 3 && P_M4AMT == P_M1SRC + 11 && P_M5SRC == P_M4AMT + 1 && NMSLOT == 12u, "matrix slots: 3 ids each, 1..8 in a row, 9..12 on the free ids (core.h MSLOT_TAB)");
typedef struct { uint8_t src, dst, id; } vr_t;
static const vr_t VR[] = {
    {MS_FILTER_ENV, MD_TIMBRE, P_FE_TIMBRE},
    {MS_AMP_ENV, MD_BDRV, XW_BASE + X_EDBDRV},
    {MS_CYCLE, MD_TW_CUTOFF, XW_BASE + X_CY_TW_CUTOFF}, {MS_CYCLE, MD_O1PAN, XW_BASE + X_CYPAN}, {MS_CYCLE, MD_PITCH, XW_BASE + X_CYPIT},
    {MS_LFO2, MD_TW_RES, XW_BASE + X_L2_TW_RES}, {MS_LFO2, MD_MF_PAN, XW_BASE + X_L2_MF_PAN}, {MS_LFO2, MD_BLEND, XW_BASE + X_L2_BLEND},
    {MS_AMP_ENV, MD_TIMBRE, P_ED_TIMBRE}, {MS_LFO, MD_TIMBRE, P_LD_TIMBRE},
};
#define VR_N (sizeof VR / sizeof VR[0])
#define MR_N (NMSLOT + 2u + VR_N)
_Static_assert(MR_N <= 24u, "mod.c: the active mask is a uint32_t and bits 8, 9 are the LFOs'");
static __attribute__((noinline)) int mr_get(const int16_t *p, uint32_t k, uint32_t *s, uint32_t *d, int32_t *a)
{
    if (k < NMSLOT) {
        *s = (uint32_t)p[MSLOT_ID(k)];
        *d = (uint32_t)p[MSLOT_DST(k)];
        *a = p[MSLOT_AMT(k)];
        return *s && *d && *a;
    }
    k -= NMSLOT + 2u;
    *s = VR[k].src;
    *d = VR[k].dst;
    *a = p[VR[k].id];
    return *a != 0;
}
#define MS_VOICE(s) (((s) >= MS_AMP_ENV && (s) <= MS_RAND) || (s) == MS_FILTER_ENV || (s) == MS_CYCLE)
#define MS_BIPOLAR(s) ((s) == MS_LFO || (s) == MS_KEY || (s) == MS_RAND || (s) == MS_SH || (s) == MS_SLEW || \
                       (s) == MS_LFO2 || (s) == MS_BEND)
#define MS_GAIN(p, s) (((s) == MS_LFO && (p)[P_LPOL]) || ((s) == MS_LFO2 && (p)[P_L2POL]) ? MS_AMP_ENV : (s))

static const uint8_t MOD_NP[8] = {0, 0, 0, 1, 1, 3, 2, 1};
#define MOD_MODEL(t, o2) ((uint32_t)clamp(XV(t, (o2) ? X_O2MODEL : X_O1MODEL), 0, 7))
#define MOD_SUPER 5u

static uint32_t mod_param(uint32_t d)
{
    static const uint8_t ID[MD_N] = {[MD_TIMBRE] = XW_BASE + X_O1P1, [MD_PAN] = P_PAN,
                                       [MD_NZPAN] = XW_BASE + X_NZPAN, [MD_RGPAN] = XW_BASE + X_RGPAN, [MD_DAPAN] = XW_BASE + X_DAPAN, [MD_DBPAN] = XW_BASE + X_DBPAN,
                                       [MD_RATE] = P_LRATE, [MD_VIB] = P_LD_PIT, [MD_RATE2] = P_L2RATE,
                                       [MD_O1P1] = XW_BASE + X_O1P1, [MD_O1P2] = XW_BASE + X_O1P2, [MD_O1P3] = XW_BASE + X_O1P3,
                                       [MD_O2P1] = XW_BASE + X_O2P1, [MD_O2P2] = XW_BASE + X_O2P2, [MD_O2P3] = XW_BASE + X_O2P3,
                                       [MD_O1LVL] = XW_BASE + X_O1LVL, [MD_O2LVL] = XW_BASE + X_O2LVL, [MD_NZLVL] = XW_BASE + X_NZLVL, [MD_RGLVL] = XW_BASE + X_RGLVL,
                                       [MD_PATCH_LEVEL] = P_PATCH_LEVEL,
                                       [MD_O1CRS] = XW_BASE + X_O1COARSE, [MD_O1FIN] = XW_BASE + X_O1FINE, [MD_O2CRS] = XW_BASE + X_O2COARSE, [MD_O2FIN] = XW_BASE + X_O2FINE,
                                       [MD_DALVL] = XW_BASE + X_DALVL, [MD_DBLVL] = XW_BASE + X_DBLVL, [MD_DADRY] = P_DADRY, [MD_DBDRY] = P_DBDRY,
                                       [MD_FE_ATK] = P_FE_ATK, [MD_FE_DEC] = P_FE_DEC, [MD_FE_SUS] = P_FE_SUS, [MD_FE_REL] = P_FE_REL, [MD_FE_FLT] = P_FE_FLT,
                                       [MD_O1BUS] = XW_BASE + X_O1BUS, [MD_MF_RES] = P_MF_RES, [MD_O2BUS] = XW_BASE + X_O2BUS, [MD_NZBUS] = XW_BASE + X_NZBUS, [MD_RGBUS] = XW_BASE + X_RGBUS,
                                       [MD_MF_MODE] = P_MF_MODE, [MD_AATK] = P_ATK, [MD_ADEC] = P_DEC, [MD_ASUS] = P_SUS, [MD_AREL] = P_REL,
                                       [MD_TW_CUTOFF] = P_TW_CUTOFF, [MD_TW_RES] = P_TW_RES, [MD_DA_DRIVE] = P_DA_DRIVE, [MD_BLEND] = P_BLEND, [MD_SUBLVL] = XW_BASE + X_SUBLVL,
                                       [MD_O1PAN] = XW_BASE + X_O1PAN, [MD_O2PAN] = XW_BASE + X_O2PAN, [MD_MF_PAN] = XW_BASE + X_MF_PAN, [MD_TW_PAN] = XW_BASE + X_TW_PAN,
                                       [MD_SUBPAN] = XW_BASE + X_SUBPAN, [MD_BDRV] = XW_BASE + X_DBDRV, [MD_REV] = P_REV,
                                       [MD_CHO] = P_CHOR, [MD_DLY] = P_DLY, [MD_DEPTH] = XW_BASE + X_LFO1LVL, [MD_DEPTH2] = XW_BASE + X_LFO2LVL,
                                       [MD_DRIFT] = P_DRIFT, [MD_WARMTH] = P_WARMTH, [MD_SUBBUS] = XW_BASE + X_SUBBUS};    
    return d < MD_N ? ID[d] : 0u;
}

static __attribute__((noinline)) int mod_shp_inert(const track_t *t)
{
    return !MOD_NP[MOD_MODEL(t, 0)] && !MOD_NP[MOD_MODEL(t, 1)];
}
static int mod_oscp_inert(const track_t *t, uint32_t d)
{
    uint32_t o2 = d >= MD_O2P1;
    return d - (o2 ? MD_O2P1 : MD_O1P1) >= MOD_NP[MOD_MODEL(t, o2)];
}
static __attribute__((noinline)) int mod_dst_removed(uint32_t eng, int32_t d)
{
    (void)eng;
    return MD_SPARE(d) || (!LRRY_FX_SENDS && (d == MD_REV || d == MD_CHO || d == MD_DLY || d == MD_DFB));
}

static uint32_t mod_seed = 0x2545F491u;
static int16_t mod_rand(void)
{
    mod_seed ^= mod_seed << 13;
    mod_seed ^= mod_seed >> 17;
    mod_seed ^= mod_seed << 5;
    return (int16_t)(mod_seed >> 16);
}

static int32_t mod_key(uint32_t note) { return clamp(((int32_t)note - 60) * 512, -32767, 32767); }

static int32_t mod_sh(const track_t *t) { return t->lfo_rnd ? (int32_t)(t->lfo_rnd >> 16) - 32768 : 0; }

static uint8_t mod_cc[2];
static int16_t mod_bend;
static uint8_t mod_sus;
static int32_t mod_tsrc(const track_t *t, uint32_t s, int32_t lfo)
{
    switch (s) {
    case MS_SH:
        return mod_sh(t);
    case MS_SLEW:
        return t->lfo_prev + (((mod_sh(t) - t->lfo_prev) * (int32_t)(t->lfo_ph >> 17)) >> 15);
    case MS_LFO:
        return lfo;
    case MS_LFO2:
        return MODW(t).lfo2;
    case MS_AMP_ENV:
        return t->m_env;
    case MS_FILTER_ENV:
        return t->m_env2;
    case MS_CYCLE:
        return t->m_cycle;
    case MS_VEL:
        return t->m_vel * 258;
    case MS_KEY:
        return mod_key(t->m_key);
    case MS_RAND:
        return t->m_rnd;
    case MS_MODW:
        return t->mw * 258;
    case MS_AT:
        return t->at * 258;
    case MS_BREATH:
        return mod_cc[0] * 258;
    case MS_FOOT:
        return mod_cc[1] * 258;
    case MS_BEND:
        return (int32_t)mod_bend * 4;
    case MS_SUS:
        return mod_sus ? 32767 : 0;
    default:
        return (s == MS_MORPH ? t->mf : 127 - t->ex_off) * 258;
    }
}

static int32_t mod_gain(uint32_t s, int32_t x, int32_t a)
{
    int32_t u = MS_BIPOLAR(s) ? (x + 32768) >> 1 : x;
    return clamp(32767 - (a > 0 ? ((32767 - u) * a) >> 6 : (u * -a) >> 6), 0, 32767);
}

static void mod_voice_add(uint32_t s, uint32_t d, int32_t x, int32_t a, int32_t *pit, int32_t *cut, int32_t *shp,
                          int32_t *gain)
{
    if (d == MD_PITCH)
        *pit += (x * a * 3) >> 15;
    else if (d == MD_MF_CUTOFF)
        *cut += (x * a) >> 7;
    else
        *gain = mulq15(*gain, mod_gain(s, x, a));
}

#ifndef MX_SLEW
#define MX_SLEW 6554
#endif
typedef struct {
    int32_t v[MR_N];
    uint8_t src[MR_N];
    uint32_t ok;
} mx_sl_t;
#define MXR_BSS __attribute__((section(".bss.mxr")))
static mx_sl_t mx_sl MXR_BSS;

static __attribute__((noinline)) int32_t mx_slew(const track_t *t, uint32_t k, int32_t x)
{
    mx_sl_t *c = &mx_sl;
    int32_t v, d;
    if (!((c->ok >> k) & 1u)) {
        c->ok |= 1u << k;
        c->v[k] = x;
        return x;
    }
    v = c->v[k];
    d = x - v;
    v += d > MX_SLEW ? MX_SLEW : d < -MX_SLEW ? -MX_SLEW : d;
    c->v[k] = v;
    return v;
}
static uint8_t mod_mixmv MXR_BSS;
#define MD_MIXED(d) ((d) == MD_PAN || (d) == MD_PATCH_LEVEL)

static __attribute__((noinline)) int32_t mod_depth(const track_t *t, int32_t lfo, uint32_t dep)
{
    const int16_t *p = t->p;
    int32_t g = 32767;
    for (; dep; dep &= dep - 1u) {
        uint32_t k = (uint32_t)__builtin_ctz(dep), s = (uint32_t)p[MSLOT_ID(k)];
        if (s < MS_N)
            g = mulq15(g, mod_gain(MS_GAIN(p, s), mx_slew(t, k, mod_tsrc(t, s, lfo)), MX_AMT(p[MSLOT_AMT(k)])));
    }
    return g;
}

static int mod_compact(track_t *t)
{
    int16_t *p = t->p;
    uint32_t k, w = 0;
    int moved = 0;
    for (k = 0; k < NMSLOT; k++) {
        if (!p[MSLOT_ID(k)])
            continue;
        if (w != k) {
            p[MSLOT_ID(w)] = p[MSLOT_ID(k)];
            p[MSLOT_DST(w)] = p[MSLOT_DST(k)];
            p[MSLOT_AMT(w)] = p[MSLOT_AMT(k)];
            moved = 1;
        }
        w++;
    }
    for (; w < NMSLOT; w++) {
        if (p[MSLOT_DST(w)] | p[MSLOT_AMT(w)])
            moved |= !p[MSLOT_ID(w)] ? 0 : 1;
        if (p[MSLOT_ID(w)] | p[MSLOT_DST(w)] | p[MSLOT_AMT(w)])
            moved = 1;
        p[MSLOT_ID(w)] = p[MSLOT_DST(w)] = p[MSLOT_AMT(w)] = 0;
    }
    return moved;
}
static int mod_is_src(uint32_t id) { int m = mslot_of(id); return m >= 0 && m % 3 == 0; }

static __attribute__((noinline)) uint32_t mod_legacy_move(track_t *t)
{
    static const struct { uint8_t id, src, dst; } L[6] = {
        {P_ED_FLT, MS_AMP_ENV, MD_MF_CUTOFF},
        {P_L2PIT, MS_LFO2, MD_PITCH}, {P_L2_TIMBRE, MS_LFO2, MD_TIMBRE},
        {XW_BASE + X_FE_BLEND, MS_FILTER_ENV, MD_BLEND}, {XW_BASE + X_FE_DADRV, MS_FILTER_ENV, MD_DA_DRIVE}, {XW_BASE + X_FE_MF_RES, MS_FILTER_ENV, MD_MF_RES}};
    int16_t *p = t->p;
    uint32_t i, k, lost = 0;
    byp_m = 0;
    for (i = 0; i < 6u; i++) {
        if (!p[L[i].id])
            continue;
        (void)mod_compact(t);
        for (k = 0; k < NMSLOT && !(p[MSLOT_ID(k)] == L[i].src && p[MSLOT_DST(k)] == L[i].dst); k++)
            ;
        if (k < NMSLOT) {
            p[MSLOT_AMT(k)] = (int16_t)clamp(p[MSLOT_AMT(k)] + p[L[i].id], -64, 63);
            p[L[i].id] = 0;
            continue;
        }
        for (k = 0; k < NMSLOT && (p[MSLOT_ID(k)] | p[MSLOT_DST(k)] | p[MSLOT_AMT(k)]); k++)
            ;
        if (k == NMSLOT)
            for (k = 0; k < NMSLOT && p[MSLOT_AMT(k)]; k++)
                ;
        if (k == NMSLOT) {
            lost++;
            continue;
        }
        p[MSLOT_ID(k)] = L[i].src;
        p[MSLOT_DST(k)] = L[i].dst;
        p[MSLOT_AMT(k)] = p[L[i].id];
        p[L[i].id] = 0;
    }
    return lost;
}
#define MP_N 8u
static const struct { uint8_t src, dst; } MP_PRE[MP_N] = {
    {MS_AT, MD_BDRV},
#if LRRY_FX_SENDS
    {MS_AMP_ENV, MD_REV},
#else
    {MS_AMP_ENV, MD_TIMBRE},
#endif
    {MS_LFO2, MD_MF_PAN},
    {MS_CYCLE, MD_RATE},
    {MS_RAND, MD_PAN},
    {MS_KEY, MD_AREL},
    {MS_VEL, MD_AATK},
    {MS_MODW, MD_VIB},
};
static __attribute__((noinline)) void mod_preselect(track_t *t)
{
    int16_t *p = t->p;
    uint32_t k, n = 0, j;
    (void)mod_compact(t);
    for (k = 0; k < NMSLOT; k++) {
        int dup;
        if (p[MSLOT_ID(k)] | p[MSLOT_DST(k)] | p[MSLOT_AMT(k)])
            continue;
        for (dup = 1; n < MP_N && dup; ) {
            dup = 0;
            for (j = 0; j < NMSLOT; j++)
                dup |= p[MSLOT_ID(j)] == MP_PRE[n].src && p[MSLOT_DST(j)] == MP_PRE[n].dst;
            if (dup)
                n++;
        }
        if (n >= MP_N)
            return;
        p[MSLOT_ID(k)] = MP_PRE[n].src;
        p[MSLOT_DST(k)] = MP_PRE[n].dst;
        p[MSLOT_AMT(k)] = 0;
        n++;
    }
}

static __attribute__((noinline)) const param_desc_t *mod_pd(const track_t *t, uint32_t id)
{
    return id >= XW_BASE || id == P_TW_RES || id >= P_E0 ? track_desc(t, id) : &TP[id];
}

static int8_t lk_virt[MD_N];
static uint8_t lk_virt_n;
_Static_assert(MOTION_VBASE + MD_PITCH <= 255u && MOTION_VBASE + MD_TIMBRE <= 255u && MOTION_VBASE + MD_AMP <= 255u, "lk_virt: a virtual target 192 + d fits the byte (only PITCH, AMP and TIMBRE are virtual)");
static inline uint32_t byp_src(const track_t *t, uint32_t s)
{
    static const uint8_t SRCBIT[MS_N] = {[MS_LFO] = BY_LFO1, [MS_SH] = BY_LFO1, [MS_SLEW] = BY_LFO1, [MS_LFO2] = BY_LFO2, [MS_FILTER_ENV] = BY_ENV2, [MS_CYCLE] = BY_CYC};
    return MODW(t).byp & SRCBIT[s];
}
static __attribute__((noinline)) void mod_lock_virt(mod_win_t *mod)
{
    uint32_t k;
    for (k = 1; k < MD_N; k++) {
        int32_t a = lk_virt[k];
        if (!a || !MD_PER_VOICE(k))
            continue;
        a = MX_AMT(a);
        mod->amp |= k == MD_AMP;
        mod_voice_add(MS_MODW, k, 32767, a, &mod->pit, &mod->cut, &mod->shp, &mod->gain);
    }
}
static int16_t mod_aw = -1;
static int32_t mod_dfb;
static __attribute__((noinline)) int mod_blk_add(track_t *t, mod_win_t *mod, int32_t *off, uint32_t id, int32_t xa)
{
    const param_desc_t *pd = mod_pd(t, id);
    uint32_t j;
    for (j = 0; j < mod->nk && mod->kid[j] != id; j++)
        ;
    if (j == mod->nk) {
        if (j >= MOD_NK)
            return 0;
        mod->kid[j] = (uint8_t)id;
        mod->keep[j] = t->p[id];
        off[j] = 0;
        mod->nk++;
    }
    off[j] += (xa * (pd->max - pd->min)) >> 15;
    return 1;
}
static __attribute__((noinline)) int mod_begin(track_t *t)
{
    const int16_t *p = t->p;
    mod_win_t *mod = &MODW(t);
    int32_t lfo, off[MOD_NK];
    uint32_t k, j, act = 0, dep = 0, dep2 = 0, mx = 0, vrm = 0;
    mx_sl_t *mc = &mx_sl;
    uint32_t f2m = 0, cym = 0, cy = 0;
    mod->on = 0;
    mod_aw = -1;
    mod_dfb = 0;
    mod->e2 = mod->l2 = 0;
    mod->byp = (uint8_t)(byp_m & 0x3Fu);
    t->f2add = 0;
    for (k = 0; k < MR_N; k++) {
        uint32_t qs, qd;
        int32_t qa;
        if (k == NMSLOT || k == NMSLOT + 1u)
            continue;
        if (mr_get(p, k, &qs, &qd, &qa) && !byp_src(t, qs)) {
            if (mc && mc->src[k] != (uint8_t)qs) {
                mc->src[k] = (uint8_t)qs;
                mc->ok &= ~(1u << k);
            }
            act |= 1u << k;
            dep |= (uint32_t)(qd == MD_DEPTH) << k;
            dep2 |= (uint32_t)(qd == MD_DEPTH2) << k;
            mx |= MD_MIXED(qd);
            mod->e2 |= qs == MS_FILTER_ENV;
            mod->l2 |= qs == MS_LFO2;
            cy |= qs == MS_CYCLE;
        }
    }
    t->f2m = t->cym = t->vrm = 0;
    t->cy = (uint8_t)(cy != 0);
    {
        mc->ok &= act | (3u << NMSLOT);
        mod_mixmv = (uint8_t)(mx != 0 || t->mwon);
    }
    if (!act && !lk_virt_n)
        return 0;
    lfo = mulq15(t->lfo_val, t->lfo_fade);
    mod->lfo2 = mod->l2 ? mulq15(t->lfo2.val, t->lfo2.fade) : 0;
    mod->on = 1;
    mod->amp = 0;
    mod->nv = mod->nk = 0;
    mod->pit = mod->cut = mod->shp = 0;
    mod->gain = 32767;
    mod->ldep = dep ? mod_depth(t, lfo, dep) : 32767;
    mod->ldep2 = dep2 ? mod_depth(t, lfo, dep2) : 32767;
    if (mod->ldep < 32767)
        lfo = mulq15(lfo, mod->ldep);
    if (mod->ldep2 < 32767)
        mod->lfo2 = mulq15(mod->lfo2, mod->ldep2);
    for (act &= ~(dep | dep2); act; act &= act - 1u) {
        uint32_t s, d, id;
        int32_t a, x, xa;
        k = (uint32_t)__builtin_ctz(act);
        (void)mr_get(p, k, &s, &d, &a);
        a = MX_AMT(a);
        if (s >= MS_N || d >= MD_N || MD_SPARE(d))
            continue;
        if (d == MD_TW_CUTOFF) {
            if (k >= NMSLOT)
                vrm |= 1u;
            else if (MS_VOICE(s))
                f2m |= 1u << k;
            else
                t->f2add += (mx_slew(t, k, mod_tsrc(t, s, lfo)) * a) >> 7;
            continue;
        }
        if (MD_PER_VOICE(d) && s == MS_CYCLE) {
            if (k >= NMSLOT)
                vrm |= 2u;
            else
                cym |= 1u << k;
            continue;
        }
        if (MD_PER_VOICE(d)) {
            mod->amp |= d == MD_AMP;
            if (MS_VOICE(s)) {
                mod->vsrc[mod->nv] = (uint8_t)s;
                mod->vdst[mod->nv] = (uint8_t)d;
                mod->vamt[mod->nv++] = (int8_t)a;
            } else {
                mod_voice_add(MS_GAIN(p, s), d, mx_slew(t, k, mod_tsrc(t, s, lfo)), a, &mod->pit, &mod->cut, &mod->shp, &mod->gain);
            }
            continue;
        }
        x = mx_slew(t, k, mod_tsrc(t, s, lfo));
        if (d == MD_DFB) {
            mod_dfb += (((x * a) >> (MS_BIPOLAR(MS_GAIN(p, s)) ? 7 : 6)) * 120) >> 15;
            continue;
        }
        id = mod_param(d);
        if (!id)
            continue;
        xa = (x * a) >> (MS_BIPOLAR(MS_GAIN(p, s)) ? 7 : 6);
        (void)mod_blk_add(t, mod, off, id, xa);
        if (d == MD_TIMBRE)
            (void)mod_blk_add(t, mod, off, XW_BASE + X_O2P1, xa);
    }
    if (lk_virt_n) {
        mod_lock_virt(mod);
        if (lk_virt[MD_TIMBRE]) {
            int32_t xa = (32767 * MX_AMT(lk_virt[MD_TIMBRE])) >> 6;
            (void)mod_blk_add(t, mod, off, XW_BASE + X_O1P1, xa);
            (void)mod_blk_add(t, mod, off, XW_BASE + X_O2P1, xa);
        }
    }
    for (j = 0; j < mod->nk; j++) {
        uint32_t id = mod->kid[j];
        const param_desc_t *pd = mod_pd(t, id);
        t->p[id] = (int16_t)clamp(mod->keep[j] + off[j], pd->min, pd->max);
        if (id == P_WARMTH)
            mod_aw = t->p[id];
    }
    t->f2m = (uint16_t)f2m;
    t->cym = (uint16_t)cym;
    t->vrm = (uint8_t)vrm;
    return 1;
}

static __attribute__((noinline)) void mod_end(track_t *t)
{
    mod_win_t *mod = &MODW(t);
    uint32_t j;
    for (j = 0; j < mod->nk; j++)
        t->p[mod->kid[j]] = mod->keep[j];
    mod->on = 0;
}

static __attribute__((noinline)) void mod_voice(track_t *t, voice_t *v, vmod_t *m, int32_t fine)
{
    const mod_win_t *mod = &MODW(t);
    int32_t pit = mod->pit, cut = mod->cut, shp = mod->shp, gain = mod->gain, env = m->envq15;
    uint32_t k;
    if (v == &t->v[t->m_vi]) {
        t->m_env = env;
        t->m_env2 = ((mod->byp & BY_ENV2) ? 0 : v->env2 >> 9);
    }
    for (k = 0; k < mod->nv; k++) {
        uint32_t s = mod->vsrc[k];
        int32_t x = s == MS_AMP_ENV ? env : s == MS_FILTER_ENV ? ((mod->byp & BY_ENV2) ? 0 : v->env2 >> 9) : s == MS_VEL ? v->mvel * 258 : s == MS_KEY ?
                    mod_key(v->note) : v->mrnd;
        mod_voice_add(s, mod->vdst[k], x, mod->vamt[k], &pit, &cut, &shp, &gain);
    }
    if (pit) {
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * fine);
    }
    m->cutoff = clamp(m->cutoff + cut, -150 * 256, 150 * 256);
    m->shape = clamp(m->shape + shp, -62 * 256, 190 * 256);
    if (mod->amp) {
        m->amp1 = mulq15(m->amp1, gain);
        v->env_out = m->amp1;
    }
}

static __attribute__((noinline)) int32_t mod_f2_voice(track_t *t, voice_t *v)
{
    const int16_t *p = t->p;
    int32_t sum = t->f2add;
    uint32_t m;
    for (m = t->f2m; m; m &= m - 1u) {
        uint32_t k = (uint32_t)__builtin_ctz(m), s = (uint32_t)p[MSLOT_ID(k)];
        int32_t x = s == MS_AMP_ENV ? t->venv : s == MS_FILTER_ENV ? E2Q(t, v) : s == MS_VEL ? v->mvel * 258 : s == MS_KEY ? mod_key(v->note) : s == MS_CYCLE ? cycle_value(t, v) : v->mrnd;
        sum += (x * MX_AMT(p[MSLOT_AMT(k)])) >> 7;
    }
    if (t->vrm & 1u)
        sum += (cycle_value(t, v) * MX_AMT(XV(t, X_CY_TW_CUTOFF))) >> 7;
    return sum;
}
static __attribute__((noinline)) void mod_cycle_voice(track_t *t, voice_t *v, vmod_t *m, int32_t fine)
{
    const int16_t *p = t->p;
    int32_t pit = 0, cut = 0, shp = 0, gain = 32767, x = cycle_value(t, v);
    uint32_t cm, amp = 0;
    if (v == &t->v[t->m_vi])
        t->m_cycle = x;
    for (cm = t->cym; cm; cm &= cm - 1u) {
        uint32_t k = (uint32_t)__builtin_ctz(cm), d = (uint32_t)p[MSLOT_DST(k)];
        amp |= d == MD_AMP;
        mod_voice_add(MS_CYCLE, d, x, MX_AMT(p[MSLOT_AMT(k)]), &pit, &cut, &shp, &gain);
    }
    if (t->vrm & 2u)
        mod_voice_add(MS_CYCLE, MD_PITCH, x, MX_AMT(XV(t, X_CYPIT)), &pit, &cut, &shp, &gain);
    if (!t->cym && !(t->vrm & 2u))
        return;
    if (pit) {
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * fine);
    }
    m->cutoff = clamp(m->cutoff + cut, -150 * 256, 150 * 256);
    m->shape = clamp(m->shape + shp, -62 * 256, 190 * 256);
    if (amp) {
        m->amp1 = mulq15(m->amp1, gain);
        v->env_out = m->amp1;
    }
}
static void mod_note(track_t *t, uint32_t note, uint32_t vel)
{
    t->m_vel = (uint8_t)vel;
    t->m_key = (uint8_t)note;
    t->m_rnd = mod_rand();
}

static __attribute__((noinline)) void mod_midi(track_t *t, uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0xD0u) {
        t->at = (uint8_t)d1;
    } else if (st == 0xB0u) {
        if (d1 == 1u)
            t->mw = (uint8_t)d2;
        else if (d1 == 11u)
            t->ex_off = (uint8_t)(127u - d2);
        else if (d1 == 2u)
            mod_cc[0] = (uint8_t)d2;
        else if (d1 == 4u)
            mod_cc[1] = (uint8_t)d2;
        else if (d1 == 64u)
            mod_sus = d2 >= 64u;
        else if (d1 == 121u) {
            t->mw = t->at = t->ex_off = 0;
            mod_cc[0] = mod_cc[1] = 0;
            mod_bend = 0;
            mod_sus = 0;
        }
    } else if (st == 0xE0u) {
        mod_bend = (int16_t)((int32_t)(d1 | (d2 << 7)) - 8192);
    }
}

static const char *mod_timbre_name(const track_t *t)
{
    (void)t;
    return "OSC 1+2\nTIMBRE";
}
static __attribute__((noinline)) const char *mod_dst_name(const track_t *t, int32_t v)
{
    static char oscp[6][24];
    v = clamp(v, 0, MD_N - 1);
    if (MD_OSCP(v)) {
        uint32_t k = (uint32_t)(v - MD_O1P1), o2 = k >= 3u, i = k % 3u;
        const param_desc_t *pd = track_desc(t, XW_BASE + (o2 ? X_O2P1 : X_O1P1) + i);
        char *b = oscp[k];
        str_cpy(b, o2 ? "OSC 2\n" : "OSC 1\n", sizeof oscp[0]);
        if (mod_oscp_inert(t, (uint32_t)v))
            str_cpy(b + 6, "NO CONTROL", sizeof oscp[0] - 6u);
        else
            str_cpy(b + 6, desc_shown(pd), sizeof oscp[0] - 6u);
        return b;
    }
    if (t->p[P_TWTYPE] == TT_COMB && (v == MD_TW_CUTOFF || v == MD_TW_RES))
        return v == MD_TW_CUTOFF ? "TWIN\nTUNE" : "TWIN\nFEEDBACK";
    switch (v) {
    case MD_OFF:    return "NONE";
    case MD_PITCH:  return "PITCH";
    case MD_MF_CUTOFF:    return "MULTI\nCUTOFF";
    case MD_TIMBRE: return mod_timbre_name(t);       
    case MD_AMP:    return "AMP\nLEVEL";
    case MD_PAN:    return "PATCH\nPAN";
    case MD_NZPAN:  return "NOISE\nPAN";
    case MD_RGPAN:  return "RING\nPAN";
    case MD_DAPAN:  return "DIRT A\nPAN";
    case MD_DBPAN:  return "DIRT B\nPAN";
    case MD_RATE:   return "LFO 1\nRATE";
    case MD_VIB:    return "LFO 1\nPITCH DEPTH";         
    case MD_O1LVL:  return "OSC 1\nLEVEL";
    case MD_O2LVL:  return "OSC 2\nLEVEL";
    case MD_DEPTH:  return "LFO 1\nLEVEL";
    case MD_RATE2:  return "LFO 2\nRATE";
    case MD_DEPTH2: return "LFO 2\nLEVEL";
    case MD_PATCH_LEVEL:  return "PATCH\nLEVEL";
    case MD_NZLVL:  return "NOISE\nLEVEL";
    case MD_RGLVL:  return "RING\nLEVEL";
    case MD_O1CRS:  return "OSC 1\nCOARSE";
    case MD_O1FIN:  return "OSC 1\nFINE";
    case MD_O2CRS:  return "OSC 2\nCOARSE";
    case MD_O2FIN:  return "OSC 2\nFINE";
    case MD_DALVL:  return "DIRT A\nLEVEL";
    case MD_DBLVL:  return "DIRT B\nLEVEL";
    case MD_DRIFT:  return "ANALOG\nDRIFT";
    case MD_WARMTH: return "ANALOG\nWARMTH";
    case MD_DADRY:  return "DIRT A\nDRY";
    case MD_DBDRY:  return "DIRT B\nDRY";
    case MD_FE_ATK:  return "FILTER ENV\nATTACK";
    case MD_FE_DEC:  return "FILTER ENV\nDECAY";
    case MD_FE_SUS:  return "FILTER ENV\nSUSTAIN";
    case MD_FE_REL:  return "FILTER ENV\nRELEASE";
    case MD_FE_FLT:  return "FILTER ENV\nMULTI CUTOFF";
    case MD_O1BUS:  return "OSC 1\nBUS";
    case MD_MF_RES:    return "MULTI\nRES";
    case MD_O2BUS:  return "OSC 2\nBUS";
    case MD_NZBUS:  return "NOISE\nBUS";
    case MD_RGBUS:  return "RING\nBUS";
    case MD_SUBBUS: return "SUB OSC\nBUS";
    case MD_MF_MODE:  return "MULTI\nMODE";
    case MD_AATK:   return "AMP ENV\nATTACK";
    case MD_ADEC:   return "AMP ENV\nDECAY";
    case MD_ASUS:   return "AMP ENV\nSUSTAIN";
    case MD_AREL:   return "AMP ENV\nRELEASE";
    case MD_TW_CUTOFF:   return "TWIN\nCUTOFF";
    case MD_TW_RES:   return "TWIN\nRES";
    case MD_DA_DRIVE:  return "DIRT A\nDRIVE";
    case MD_BLEND:  return "ROUTING\nBLEND";
    case MD_SUBLVL: return "SUB OSC\nLEVEL";
    case MD_O1PAN:  return "OSC 1\nPAN";
    case MD_O2PAN:  return "OSC 2\nPAN";
    case MD_MF_PAN:  return "MULTI FILTER\nPAN";
    case MD_TW_PAN:  return "TWIN FILTER\nPAN";
    case MD_CHO:    return "CHORUS\nMIX";
    case MD_DLY:    return "DELAY\nMIX";
    case MD_DFB:    return "DELAY\nFEEDBACK";
    case MD_REV:    return "REVERB\nMIX";
    case MD_SUBPAN: return "SUB OSC\nPAN";
    case MD_BDRV:   return "DIRT B\nDRIVE";
    default:        return "SPARE";
    }
}

static __attribute__((noinline)) const char *mod_dst_why(const track_t *t, int32_t v)
{
    v = clamp(v, 0, MD_N - 1);
    if ((MD_OSCP(v) && mod_oscp_inert(t, (uint32_t)v)) || (v == MD_TIMBRE && mod_shp_inert(t)))
        return "MODEL";
    if ((v == MD_TW_CUTOFF || v == MD_TW_RES || v == MD_TW_PAN) && !t->p[P_TWTYPE])
        return "TWIN OFF";
    if ((v == MD_DA_DRIVE || v == MD_DALVL || v == MD_DAPAN || v == MD_DADRY) && !XV(t, X_DATYPE))
        return "DIRT OFF";
    if ((v == MD_BDRV || v == MD_DBLVL || v == MD_DBPAN || v == MD_DBDRY) && !XV(t, X_DBTYPE))
        return "DIRT OFF";
    return 0;
}

static __attribute__((noinline)) int mod_dst_offered(const track_t *t, int32_t v)
{
    if (v <= 0)
        return 1;
    if (v >= MD_N || mod_dst_removed(0, v))
        return 0;
    if ((v == MD_O1P2 && MOD_MODEL(t, 0) == MOD_SUPER) || (v == MD_O2P2 && MOD_MODEL(t, 1) == MOD_SUPER))
        return 0;
    return !mod_dst_why(t, v);
}

static __attribute__((noinline)) uint32_t mod_lock_id(uint32_t d)
{
    if (d == 0u || d >= MD_N)
        return 0;
    if (MD_PER_VOICE(d) && d != MD_MF_CUTOFF)
        return MOTION_VBASE + d;
    if (d == MD_TIMBRE)
        return MOTION_VBASE + d;
    return d == MD_MF_CUTOFF ? P_MF_CUTOFF : mod_param(d);
}
static __attribute__((noinline)) uint32_t mod_lock_dst(uint32_t id)
{
    uint32_t d;
    if (id == 0u || id > 255u)
        return 0;
    for (d = 1; d < MD_N; d++)
        if (mod_lock_id(d) == id)
            return d;
    return 0;
}
static const param_desc_t LOCK_VD = PD("AMT", F_BIPCT, -64, 63, 0);
static const param_desc_t *lock_desc_of(uint32_t tid) { return tid >= MOTION_VBASE ? &LOCK_VD : param_desc_of(tid); }
static const param_desc_t *lock_desc(const track_t *t, uint32_t tid) { return tid >= MOTION_VBASE ? &LOCK_VD : track_desc(t, tid); }
static __attribute__((noinline)) int mod_lock_ok(const track_t *t, uint32_t id)
{
    uint32_t d = mod_lock_dst(id);
    return d && mod_dst_offered(t, (int32_t)d);
}

static __attribute__((noinline)) void mod_dst_line(const track_t *t, int32_t v, char *b, const char **more)
{
    const char *why;
    uint32_t n;
    v = clamp(v, 0, MD_N - 1);
    why = mod_dst_why(t, v);
    str_cpy(b, "DEST: ", 32);
    n = str_len(b);
    str_cpy(b + n, mod_dst_name(t, v), 32 - n);
    for (; b[n]; n++)
        if (b[n] == '\n')
            b[n] = ' ';
    *more = !why ? 0 : why[0] == 'M' ? "NOT USED BY THIS MODEL" : why[0] == 'T' ? "THE TWIN FILTER IS OFF" : "THIS DIRT UNIT IS OFF";
}
