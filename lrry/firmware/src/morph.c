/* SPDX-License-Identifier: GPL-3.0-only */

#define MORPH_HIST 3u
#ifndef XH
#define XH 3u
#endif
_Static_assert(XH >= 1u && XH <= MORPH_HIST && MORPH_HIST % XH == 0u, "XH: 1 or 3");
#define MORPH_AMOUNT_DEF 15u
#define MORPH_RAMP_N (FS / 20u)
#define MORPH_RAMP_STEP ((32768u * CTL + MORPH_RAMP_N / 2u) / MORPH_RAMP_N)
enum { MT_SELECTED };
#ifndef EDITB_PINH
#define EDITB_PINH MORPH_HIST
#endif
_Static_assert(EDITB_PINH >= 1u && EDITB_PINH <= MORPH_HIST && MORPH_HIST % EDITB_PINH == 0u, "EDITB_PINH: 1 or 3");
#define PIN_BYTES ((EXT_P_LEN + 7) / 8)
#define MK_PIN 0x40u

enum { MK_EX, MK_HARD, MK_CONT, MK_FADE, MK_SLOT, MK_STEP };
#define MF_LOG 1u
#define MF_ZERO 2u
#define MF_STEREO 4u
#define MF_CAP 8u
#define MF_FLOOR 16u
#define MF_CEIL 32u
#define MF_RISE 64u
#define MF_NFADE 128u
#define MF_PIT 256u
#define MF_NEVER 512u
#define MF_DRAW 2048u
#define MF_ARP 1024u
#define MF_WONLY 8192u
#define MF_WILD 32768u
#define MF_SW 4096u
#define MF_GONE 16384u
typedef struct { uint8_t kind; uint16_t flags; int8_t lim; } mtag_t;
#define T_EX {MK_EX, 0, 0}
#define T_HARD {MK_HARD, 0, 0}
#define T_C {MK_CONT, 0, 0}
#define T_CL {MK_CONT, MF_LOG, 0}
#define T_CF(f, l) {MK_CONT, (f), (l)}
#define T_F {MK_FADE, 0, 0}
#define T_FN(n) {MK_FADE, MF_NFADE, (n)}
#define T_SLOT {MK_SLOT, 0, 0}
#define T_PIT {MK_EX, MF_PIT, 0}
#define T_NEV {MK_EX, MF_NEVER, 0}
#define T_GONE(c) {MK_EX, MF_GONE, (c)}
#define T_ARPS {MK_HARD, MF_ARP, 0}
#define T_W(f, l) {MK_CONT, MF_WONLY | (f), (l)}
#define MORPH_SEND_CEIL 64
#define MORPH_CHOR_CEIL 76

#define MC_WILD 1u
#define MC_ARP 2u
#define MC_PIT 4u
#define MC_STEREO 8u
#define MC_PART 16u
#define MC_SET 7u
#define MC_LIST 32u
static uint8_t mrc;

static const mtag_t MT[P_E0] = {
    [P_LEVEL] = T_NEV,
    [P_ATK] = T_CF(MF_LOG | MF_CEIL, 96), [P_DEC] = T_CL,                                     [P_SUS] = T_CF(MF_FLOOR, 24), [P_REL] = T_CL,
    [P_ED_FLT] = T_GONE(1), [P_ED_PIT] = T_CF(MF_ZERO, 0), [P_ED_TIMBRE] = T_C, [P_FREE_8] = T_GONE(0),
    [P_LRATE] = T_CL, [P_LWAVE] = T_F, [P_LPHASE] = T_C, [P_LFADE] = T_CL,
    [P_LD_PIT] = T_CF(MF_ZERO, 0), [P_LD_FLT] = T_CF(MF_CAP, 32), [P_LD_TIMBRE] = T_C, [P_LD_AMP] = T_CF(MF_CAP, 12),
    [P_AMODE] = T_ARPS, [P_ARATE] = T_ARPS, [P_AOCT] = T_ARPS, [P_AGATE] = T_ARPS,
    [P_ASWING] = T_NEV, [P_APROB] = T_NEV, [P_AHOLD] = T_NEV, [P_AORDER] = T_NEV,
    [P_TW_RES] = T_CF(MF_CEIL, 108), [P_DA_DRIVE] = T_CF(MF_RISE, 32), [P_KTRK] = T_NEV, [P_TRANS] = T_PIT,
    [P_SLEN] = T_NEV, [P_SDIV] = T_NEV, [P_SSWING] = T_NEV, [P_SGATE] = T_NEV,
    [P_FREE_33] = T_GONE(0), [P_CHOR] = T_CF(MF_CEIL, MORPH_CHOR_CEIL), [P_DLY] = T_CF(MF_CEIL, MORPH_SEND_CEIL),
    [P_REV] = T_CF(MF_CEIL, MORPH_SEND_CEIL),
    [P_VOICE] = T_EX, [P_GLIDE] = T_CF(MF_LOG | MF_ZERO, 0), [P_PAN] = T_CF(MF_STEREO | MF_WILD, 0), [P_MUTE] = T_NEV,
    [P_GLMODE] = T_HARD, [P_PRIO] = T_HARD, [P_TWTYPE] = T_HARD, [P_DETUNE] = T_CF(MF_CAP, 32),
    [P_MF_CUTOFF] = T_GONE(0), [P_MF_RES] = T_GONE(0), [P_MF_MODE] = T_GONE(0), [P_MF_SLOPE] = T_GONE(1),
    [P_M1SRC] = T_SLOT, [P_M1DST] = T_SLOT, [P_M1AMT] = T_SLOT, [P_M2SRC] = T_SLOT, [P_M2DST] = T_SLOT, [P_M2AMT] = T_SLOT,
    [P_M3SRC] = T_SLOT, [P_M3DST] = T_SLOT, [P_M3AMT] = T_SLOT, [P_M4SRC] = T_SLOT, [P_M4DST] = T_SLOT, [P_M4AMT] = T_SLOT,
    [P_M5SRC] = T_SLOT, [P_M5DST] = T_SLOT, [P_M5AMT] = T_SLOT, [P_M6SRC] = T_SLOT, [P_M6DST] = T_SLOT, [P_M6AMT] = T_SLOT,
    [P_M7SRC] = T_SLOT, [P_M7DST] = T_SLOT, [P_M7AMT] = T_SLOT, [P_M8SRC] = T_SLOT, [P_M8DST] = T_SLOT, [P_M8AMT] = T_SLOT,
    [P_FE_ATK] = T_CL, [P_FE_DEC] = T_CL, [P_FE_SUS] = T_C, [P_FE_REL] = T_CL,
    [P_L2RATE] = T_CL, [P_L2WAVE] = T_F, [P_L2PHASE] = T_C, [P_L2FADE] = T_CL,
    [P_CHRD] = T_NEV, [P_VOIC] = T_NEV, [P_L2SYNC] = T_HARD, [P_L2TRIG] = T_HARD, [P_L2POL] = T_EX,
    [P_ATGT] = T_NEV, [P_SDIR] = T_NEV, [P_M9SRC] = T_SLOT, [P_M9DST] = T_SLOT, [P_M9AMT] = T_SLOT,
    [P_LSYNC] = T_HARD, [P_LTRIG] = T_HARD, [P_LPOL] = T_EX, [P_SQNT] = T_NEV, [P_SPRD] = T_CF(MF_STEREO, 0),
    [P_DADRY] = T_C, [P_DBDRY] = T_C,
     [P_DRIFT] = T_C,     [P_WARMTH] = T_C,     [P_BGUARD] = T_GONE(0),
    [P_BLEND] = T_C,
    [P_ESYNC] = T_HARD,
    [P_M10SRC] = T_SLOT, [P_M10DST] = T_SLOT,
    [P_M10AMT] = T_SLOT, [P_TW_CUTOFF] = T_C, [P_M11SRC] = T_SLOT, [P_M11DST] = T_SLOT,
    [P_M12SRC] = T_SLOT, [P_M12DST] = T_SLOT, [P_PATCH_LEVEL] = T_CF(MF_WILD, 0), [P_M12AMT] = T_SLOT,
    [P_M11AMT] = T_SLOT,
    [P_FE_FLT] = T_C, [P_FE_TIMBRE] = T_C,    
    [P_L2PIT] = T_GONE(1), [P_L2FLT] = T_CF(MF_CAP, 32), [P_L2_TIMBRE] = T_GONE(1),    
};

static const mtag_t MTX[NX] = {
    [X_ROUTE] = T_HARD, [X_LINK] = T_HARD,
    [X_TW_KTRK] = T_CF(MF_CAP, 32), [X_TW_FE] = T_C, [X_TW_LFO1] = T_CF(MF_CAP, 32), [X_TW_LFO2] = T_CF(MF_CAP, 32),
    [X_SUBLVL] = T_CF(MF_RISE, 48), [X_SUBOCT] = T_HARD, [X_SUBWAVE] = T_HARD, [X_SUBBUS] = T_C,
    [X_CYMODE] = T_HARD, [X_CYRISE] = T_CL, [X_CYFALL] = T_CL, [X_CYCURVE] = T_C, [X_CYSYNC] = T_HARD,
    [X_EDBDRV] = T_C, [X_FE_BLEND] = T_GONE(1), [X_FE_DADRV] = T_GONE(1), [X_FE_MF_RES] = T_GONE(1),     [X_CY_TW_CUTOFF] = T_C, [X_CYPAN] = T_C,
    [X_L2_TW_RES] = T_CF(MF_CAP, 32), [X_L2_MF_PAN] = T_CF(MF_CAP, 32), [X_L2_BLEND] = T_CF(MF_CAP, 32),
    [X_O1MODEL] = T_HARD, [X_O1COARSE] = T_PIT, [X_O1FINE] = T_CF(MF_CAP, 10), [X_O1LVL] = T_CF(MF_RISE, 48), [X_O1PAN] = T_CF(MF_STEREO, 0), [X_O1BUS] = T_C,
    [X_O2MODEL] = T_HARD, [X_O2COARSE] = T_PIT, [X_O2FINE] = T_CF(MF_CAP, 10), [X_O2LVL] = T_CF(MF_RISE, 48), [X_O2PAN] = T_CF(MF_STEREO, 0), [X_O2BUS] = T_C,
    [X_NZLVL] = T_CF(MF_RISE, 48), [X_NZPAN] = T_CF(MF_STEREO, 0), [X_NZBUS] = T_C,
    [X_RGLVL] = T_CF(MF_RISE, 48), [X_RGPAN] = T_CF(MF_STEREO, 0), [X_RGBUS] = T_C,
    [X_MF_PAN] = T_CF(MF_STEREO, 0), [X_TW_PAN] = T_CF(MF_STEREO, 0),
    [X_DATYPE] = T_EX, [X_DAPAN] = T_CF(MF_STEREO, 0), [X_DALVL] = T_CF(MF_RISE, 48),
    [X_DBTYPE] = T_EX, [X_DBDRV] = T_CF(MF_RISE, 32), [X_DBPAN] = T_CF(MF_STEREO, 0), [X_DBLVL] = T_CF(MF_RISE, 48),
    [X_FE_PIT] = T_CF(MF_ZERO, 0), [X_SUBPAN] = T_CF(MF_STEREO, 0), [X_NZTYPE] = T_NEV,
};
enum { MO_SAW, MO_TRI, MO_SINE, MO_PULSE, MO_SYNC, MO_SUPER, MO_FM, MO_FOLD, MO_N };
static mtag_t morph_osc_tag(int32_t model, uint32_t k)
{
    static const mtag_t TOSC[MO_N][3] = {
        [MO_SAW] = {T_EX, T_EX, T_EX}, [MO_TRI] = {T_EX, T_EX, T_EX}, [MO_SINE] = {T_EX, T_EX, T_EX},
        [MO_PULSE] = {T_C, T_EX, T_EX}, [MO_SYNC] = {T_C, T_EX, T_EX},
        [MO_SUPER] = {T_CF(MF_CAP, 13), T_HARD, T_CF(MF_STEREO, 0)},
        [MO_FM] = {T_PIT, T_CF(MF_RISE | MF_CAP, 12), T_EX},
        [MO_FOLD] = {T_NEV, T_EX, T_EX},
    };
    return TOSC[model >= 0 && model < MO_N ? model : 0][k < 3u ? k : 0u];
}
#define MORPH_OSCP(id) (((id) >= XW_BASE + X_O1P1 && (id) <= XW_BASE + X_O1P3) || ((id) >= XW_BASE + X_O2P1 && (id) <= XW_BASE + X_O2P3))
#define MORPH_GATE_B(id) ((id) == XW_BASE + X_O1BUS || (id) == XW_BASE + X_O2BUS || (id) == XW_BASE + X_NZBUS || (id) == XW_BASE + X_RGBUS || (id) == XW_BASE + X_SUBBUS || (id) == XW_BASE + X_TW_PAN)
#define MORPH_GATE_DA(id) ((id) == P_DA_DRIVE || (id) == XW_BASE + X_DAPAN || (id) == XW_BASE + X_DALVL || (id) == XW_BASE + X_FE_DADRV)
#define MORPH_GATE_DB(id) ((id) == XW_BASE + X_DBDRV || (id) == XW_BASE + X_DBPAN || (id) == XW_BASE + X_DBLVL || (id) == XW_BASE + X_EDBDRV)
#define MORPH_OLD(id) ((id) == P_TW_RES || (id) == P_DA_DRIVE || (id) == P_TWTYPE || (id) == P_BLEND || (id) == P_TW_CUTOFF)

static mtag_t morph_cfg_tag(mtag_t g, uint32_t id, uint32_t stereo)
{
    uint32_t pit = g.flags & (MF_ZERO | MF_PIT);
    if (g.flags & MF_GONE)
        return g;
    if (g.flags & MF_NEVER)
        return (mtag_t)T_EX;
    if (g.flags & MF_WONLY) {
        if (!(mrc & (MC_WILD | MC_LIST)))
            return (mtag_t)T_EX;
        g.flags &= (uint16_t)~MF_WONLY;
        return g;
    }
    if (g.flags & MF_WILD) {
        if (!(mrc & (MC_WILD | MC_LIST)))
            return (mtag_t)T_EX;
        return g;
    }
    if (g.flags & MF_ARP) {
        g.kind = !(mrc & MC_ARP) ? MK_EX : id == P_AGATE ? MK_CONT : MK_STEP;
        g.flags &= (uint16_t)~MF_ARP;
        if (id != P_AGATE && !(mrc & (MC_WILD | MC_LIST)))
            g.flags |= MF_SW;
        return g;
    }
    if (pit && !(mrc & MC_PIT)) {
        mtag_t x = T_EX;
        if (g.kind == MK_CONT)
            x.flags = MF_DRAW;
        return x;
    }
    if (mrc & MC_WILD) {
        if (g.kind == MK_EX || g.kind == MK_HARD || g.kind == MK_FADE)
            g.kind = MK_STEP;
        g.flags &= MF_LOG;
        g.lim = 0;
        return g;
    }
    if ((g.flags & MF_STEREO) && !stereo)
        g.kind = MK_EX;
    if (g.kind == MK_FADE && (id == P_LWAVE || id == P_L2WAVE) && !(mrc & MC_LIST))
        g.flags |= MF_SW;
    if (pit) {
        if (g.kind == MK_EX)
            g.kind = MK_STEP;
        g.flags &= (uint16_t)~MF_ZERO;
        if (!(mrc & MC_LIST) && id != P_GLIDE)
            g.flags |= MF_SW;
    }
    return g;
}
static mtag_t morph_twin_gate(mtag_t g, const int8_t *o, uint32_t id)
{
    mtag_t x = T_EX;
    x.flags = MF_DRAW;
    if (id == P_TWTYPE) {
        mtag_t n = T_EX;
        return o[P_TWTYPE] ? g : n;
    }
    if (id == XW_BASE + X_SUBBUS)
        return !(mrc & MC_LIST) ? x : g;
    if (id >= XW_BASE + X_SUBLVL && id <= XW_BASE + X_SUBBUS)
        return g;
    if ((id == XW_BASE + X_FE_BLEND || id == XW_BASE + X_CY_TW_CUTOFF || id == XW_BASE + X_L2_TW_RES || id == XW_BASE + X_L2_BLEND) &&
        !(mrc & (MC_WILD | MC_LIST)) && !o[P_TWTYPE])
        return x;
    if (!(mrc & (MC_WILD | MC_LIST)) && ((MORPH_GATE_B(id) && !o[P_TWTYPE]) || (MORPH_GATE_DA(id) && !o[XW_BASE + X_DATYPE]) ||
                                         (MORPH_GATE_DB(id) && !o[XW_BASE + X_DBTYPE])))
        return x;
    if (!(mrc & (MC_WILD | MC_LIST)) && ((id == P_DA_DRIVE && o[XW_BASE + X_DATYPE] == 5) || (id == XW_BASE + X_DBDRV && o[XW_BASE + X_DBTYPE] == 5)))
        return x;
    if (id >= XW_BASE + X_CYMODE || id == P_DA_DRIVE)
        return g;
    if (!(mrc & (MC_WILD | MC_LIST)) && !o[P_TWTYPE])
        return x;
    return g;
}
static mtag_t morph_tag(const int8_t *o, uint32_t id, uint32_t stereo)
{
    mtag_t g = T_EX;
    if (id >= P_COUNT) {
        if (id < XW_BASE || id >= XW_BASE + NX || (id >= XW_BASE + X_LFO1LVL && id <= XW_BASE + X_STRUM) || id == XW_BASE + X_CYPIT)
            return g;
        g = MORPH_OSCP(id) ? morph_osc_tag(o[id >= XW_BASE + X_O2MODEL ? XW_BASE + X_O2MODEL : XW_BASE + X_O1MODEL], (id - XW_BASE - X_O1P1) % 9u) : MTX[id - XW_BASE];
        return morph_twin_gate(morph_cfg_tag(g, id, stereo), o, id);
    }
    if (id == P_MF_CUTOFF || id == P_MF_RES) {
        g.kind = MK_CONT;
        return g;
    }
    if (id == P_MF_MODE) {
        g.kind = MK_CONT;
        return g;
    }
    if (id == P_MF_SLOPE)
        return morph_cfg_tag((mtag_t)T_HARD, id, stereo);
    if (id == P_KTRK) {
        g.kind = MK_CONT;
        g.flags = MF_CAP;
        g.lim = 32;
        return g;
    }
    if (id < P_E0) {
        g = morph_cfg_tag(MT[id], id, stereo);
        if ((MT[id].flags & MF_WILD) && !(mrc & (MC_WILD | MC_LIST))) {
            mtag_t x = T_EX;
            if (id == P_PAN)
                x.flags = MF_DRAW;
            return x;
        }
        if (MORPH_OLD(id))
            return morph_twin_gate(g, o, id);
        return g;
    }
    return g;
}

static const param_desc_t MORPH_E_D = {"-", F_INT, -64, 127, 0, 0, 0};
static const param_desc_t *morph_desc(uint32_t id) { return id >= XW_BASE ? xdesc(0, id - XW_BASE) : id >= P_COUNT ? &XFREE_D : id >= P_E0 ? &MORPH_E_D : &TP[id]; }

static uint32_t mr_next(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
static uint32_t mr_below(uint32_t *s, uint32_t n) { return (uint32_t)(((uint64_t)mr_next(s) * n) >> 32); }
static int32_t morph_move(uint32_t *s, int32_t v, int32_t maxoff, int32_t alo, int32_t ahi)
{
    uint32_t r = mr_next(s);
    int32_t m, x;
    if (maxoff <= 0)
        return v;
    m = 1 + (int32_t)(((uint64_t)(r & 0x7FFFFFFFu) * (uint32_t)maxoff) >> 31);
    x = (r >> 31) ? v - m : v + m;
    if (x < alo || x > ahi) {
        x = 2 * v - x;
        if (x < alo || x > ahi)
            x = ahi - v >= v - alo ? ahi : alo;
    }
    return x;
}
static uint32_t morph_state(uint32_t seed, uint32_t part)
{
    uint32_t x = (seed & 0xFFFFu) * 0x9E3779B1u ^ (part + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return x ? x : 0x6D2B79F5u;
}

#define MS_PERF(s) ((s) == MS_MODW || (s) == MS_AT || (s) == MS_EXPR || (s) == MS_BREATH || (s) == MS_FOOT || (s) == MS_BEND || (s) == MS_SUS)
static int morph_loop(uint32_t s, uint32_t d)
{
    return ((s == MS_LFO || s == MS_SH || s == MS_SLEW) && (d == MD_RATE || d == MD_DEPTH)) ||
           (s == MS_LFO2 && (d == MD_RATE2 || d == MD_DEPTH2));
}
#define MS_N_OLD (MS_MORPH + 1)
static int morph_src_ok(uint32_t s) { return s > MS_OFF && s < MS_N_OLD && !MS_PERF(s) && s != MS_MORPH; }
static int morph_dead_dst(uint32_t d) { return d == MD_TIMBRE || (d >= MD_O1P1 && d <= MD_O2LVL); }
static int morph_new_dst(uint32_t d) { return (d >= MD_O1PAN && d <= MD_SUBPAN) || d == MD_DRIFT || d == MD_WARMTH || d == MD_O1FIN || d == MD_O2FIN; }
static int morph_dst_ok(uint32_t s, uint32_t d, uint32_t stereo)
{
    if (d == MD_OFF || (d >= MD_N_026 && !morph_new_dst(d)) || d == MD_PITCH || d == MD_VIB || morph_loop(s, d) || morph_dead_dst(d))
        return 0;
    if (d == MD_PAN)
        return 0;
    (void)stereo;
    return 1;
}

static int morph_route_fixed(uint32_t s, uint32_t d)
{
    return d == MD_PITCH || d == MD_VIB || MS_PERF(s);
}

static int32_t morph_cont(uint32_t *rs, mtag_t g, const param_desc_t *pd, int32_t v, int32_t o, uint32_t amount)
{
    int32_t lo = pd->min, hi = pd->max, maxoff = (int32_t)amount * (hi - lo) / 100;
    if (!(mrc & MC_WILD) && (pd == &TP[P_CHOR] || pd == &TP[P_DLY] || pd == &TP[P_REV]))
        maxoff /= 2;
    v = clamp(v, lo, hi);
    o = clamp(o, lo, hi);
    if ((g.flags & MF_ZERO) && !o) {
        (void)mr_next(rs);
        return v;
    }
    if (g.flags & MF_CAP) {
        if (maxoff > g.lim)
            maxoff = g.lim;
        if (lo < o - g.lim)
            lo = o - g.lim;
        if (hi > o + g.lim)
            hi = o + g.lim;
    }
    if ((g.flags & MF_FLOOR) && lo < (o < g.lim ? o : g.lim))
        lo = o < g.lim ? o : g.lim;
    if ((g.flags & MF_CEIL) && hi > (o > g.lim ? o : g.lim))
        hi = o > g.lim ? o : g.lim;
    if ((g.flags & MF_RISE) && hi > o + g.lim)
        hi = o + g.lim;
    if (lo > v)
        lo = v;
    if (hi < v)
        hi = v;
    return morph_move(rs, v, maxoff, lo, hi);
}

static int32_t morph_other(uint32_t *rs, int32_t lo, int32_t n, int32_t v)
{
    int32_t k;
    if (n - lo < 2)
        return v;
    k = lo + (int32_t)mr_below(rs, (uint32_t)(n - lo - 1));
    return k >= v ? k + 1 : k;
}

static void morph_slot(uint32_t *rs, uint32_t *rz, const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, uint32_t k,
                       uint32_t amount, uint32_t stereo)
{
    uint32_t id = MSLOT_ID(k), idd = MSLOT_DST(k), ida = MSLOT_AMT(k), s = (uint32_t)st[id], d = (uint32_t)st[idd], i, n;
    int32_t a = st[ida];
    uint8_t cand[MD_N];
    if (!s || !d || s >= MS_N || d >= MD_N)
        return;
    if (!(mrc & MC_WILD) && (!org[id] || !org[idd] || !org[ida]))
        return;
    if (!a && (mrc & MC_WILD)) {
        if (s == MS_MORPH || (d == MD_PAN && !stereo) || ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)))
            return;
        for (i = 0, n = 0; i < NMSLOT; i++) {
            const int8_t *q = i < k ? end : st;
            n += q[MSLOT_ID(i)] && q[MSLOT_DST(i)] && q[MSLOT_AMT(i)];
        }
        if (n < 4u)
            end[ida] = (int8_t)morph_cont(rz, (mtag_t)T_C, &TP[ida], 0, 0, amount);
        return;
    }
    if (!(mrc & MC_WILD)) {
        end[id] = (int8_t)s;
        end[idd] = (int8_t)d;
        if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {
            (void)mr_next(rs);
            end[ida] = (int8_t)a;
            return;
        }
        if (d == MD_O1CRS || d == MD_O2CRS) {
            (void)mr_next(rs);
            end[ida] = (int8_t)a;
            return;
        }
        end[ida] = (int8_t)morph_cont(rs, (mtag_t)T_C, &TP[ida], a, a, d == MD_CHO || d == MD_DLY || d == MD_REV ? amount / 2u : amount);
        return;
    }
    if (s == MS_MORPH)
        return;
    if (d == MD_PAN && !stereo)
        return;
    if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {
        (void)mr_next(rs);
        return;
    }
    (void)o;
    if (!morph_route_fixed(s, d)) {
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MS_N; i++)
                if (i != s && morph_src_ok(i) && !morph_loop(i, d))
                    cand[n++] = (uint8_t)i;
            if (n)
                s = cand[mr_below(rs, n)];
        }
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MD_N; i++)
                if (i != d && morph_dst_ok(s, i, stereo))
                    cand[n++] = (uint8_t)i;
            if (n)
                d = cand[mr_below(rs, n)];
        }
    }
    if (!(mrc & MC_WILD)) {
        s = (uint32_t)st[id];
        d = (uint32_t)st[idd];
    }
    end[id] = (int8_t)s;
    end[idd] = (int8_t)d;
    end[ida] = (int8_t)morph_cont(rs, (mtag_t)T_C, &TP[ida], a, a, amount);
}

static int morph_resp(uint32_t d)
{
    return !morph_dead_dst(d);
}
static void morph_add_routes(uint32_t *rs, int8_t *end, uint32_t amount, uint32_t stereo)
{
    uint32_t tries, k, i, n, active = 0;
    for (k = 0; k < NMSLOT; k++)
        active += end[MSLOT_ID(k)] && end[MSLOT_DST(k)] && end[MSLOT_AMT(k)];
    for (tries = 0; tries < 2u && active < 4u; tries++) {
        uint8_t ss[8], dd[MD_N];
        uint32_t ns = 0, nd = 0, s, d, q, lfo1 = end[P_LD_FLT] || end[P_LD_TIMBRE] || end[P_LD_AMP], lfo2 = end[P_L2FLT] || end[P_L2_TIMBRE], m;
        int32_t a;
        if (mr_below(rs, 100u) >= 2u * amount)
            continue;
        for (k = 0; k < NMSLOT; k++) {
            uint32_t es = (uint32_t)end[MSLOT_ID(k)];
            if (end[MSLOT_DST(k)] && end[MSLOT_AMT(k)]) {
                lfo1 |= es == MS_LFO;
                lfo2 |= es == MS_LFO2;
            }
        }
        for (s = MS_LFO; s < MS_N; s++)
            if (s == MS_LFO || s == MS_LFO2 || s == MS_AMP_ENV || s == MS_FILTER_ENV || s == MS_VEL || s == MS_KEY ||
                s == MS_RAND)
                ss[ns++] = (uint8_t)s;
        s = ss[mr_below(rs, ns)];
        for (d = MD_MF_CUTOFF; d < MD_N; d++) {
            if (d >= MD_N_026 && !morph_new_dst(d))
                continue;
            if (d == MD_MF_CUTOFF || d == MD_TIMBRE || d == MD_AMP) {
                if (!morph_resp(d))
                    continue;
            } else if (d == MD_PAN || (d >= MD_NZPAN && d <= MD_DBPAN) || (d >= MD_O1PAN && d <= MD_SUBPAN)) {
                if (!stereo)
                    continue;
            } else if (d == MD_DRIFT || d == MD_WARMTH || d == MD_O1FIN || d == MD_O2FIN) {
                ;
            } else if (d == MD_RATE || d == MD_DEPTH) {
                if (!lfo1 || morph_loop(s, d))
                    continue;
            } else if (d == MD_RATE2 || d == MD_DEPTH2) {
                if (!lfo2 || morph_loop(s, d))
                    continue;
            } else {
                continue;
            }
            for (q = 0; q < NMSLOT; q++)
                if ((uint32_t)end[MSLOT_ID(q)] == s && (uint32_t)end[MSLOT_DST(q)] == d &&
                    end[MSLOT_AMT(q)])
                    break;
            if (q == NMSLOT)
                dd[nd++] = (uint8_t)d;
        }
        if (!nd)
            continue;
        d = dd[mr_below(rs, nd)];
        m = 6u + mr_below(rs, 1u + amount * 18u / 100u);
        if (d == MD_MF_CUTOFF)
            m = m > 16u ? 16u : m;
        else if (d == MD_TIMBRE)
            m = m > 20u ? 20u : m;
        a = (mr_below(rs, 2u) ? -(int32_t)m : (int32_t)m);
        if (a < 0 && !MS_BIPOLAR(s) && d == MD_MF_CUTOFF)
            a = -a;
        for (i = 0, n = 0; i < NMSLOT; i++)
            if (!(end[MSLOT_ID(i)] && end[MSLOT_DST(i)] && end[MSLOT_AMT(i)])) {
                n = i + 1u;
                break;
            }
        if (!n)
            break;
        k = n - 1u;
        end[MSLOT_ID(k)] = (int8_t)s;
        end[MSLOT_DST(k)] = (int8_t)d;
        end[MSLOT_AMT(k)] = (int8_t)clamp(a, -64, 63);
        active++;
    }
}

static int32_t reflect_floor(int32_t x, int32_t o, int32_t fl)
{
    int32_t m = o < fl ? o : fl, y = 2 * o - x;
    return x >= m ? x : y <= 127 ? y : m;
}
#define MORPH_CUT_FLOOR 30
#define MORPH_HP_CEIL 70
#define MORPH_BP_LO 40
#define MORPH_BP_HI 90
#define MORPH_CUT_DOWN 32
#define MORPH_UF_LO 45
#define MORPH_UF_HI 25
#define MORPH_UF_RESBP 40
#define MORPH_UF_BP0 36
#define MORPH_UF_BP1 50
#define MORPH_UF_RES 60
#define MORPH_RES_CEIL 108
static int32_t morph_band_over(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi)
{
    int32_t ed = end[P_ED_FLT], e2 = end[P_FE_FLT];
    int32_t lf = ((end[P_LD_FLT] < 0 ? -end[P_LD_FLT] : end[P_LD_FLT]) + (end[P_L2FLT] < 0 ? -end[P_L2FLT] : end[P_L2FLT])) >> 1;
    int32_t lo = end[cut] + (ed < 0 ? ed : 0) + (e2 < 0 ? e2 : 0) - lf, hi = end[cut] + (ed > 0 ? ed : 0) + (e2 > 0 ? e2 : 0) + lf;
    return (lo < wlo ? wlo - lo : 0) + (hi > whi ? hi - whi : 0);
}
static int morph_band_ok(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi) { return !morph_band_over(end, cut, wlo, whi); }
static void morph_open(int8_t *end, const int8_t *o, uint32_t cut, uint32_t ftid, int sine)
{
    int32_t ft = end[ftid], wlo = ft == 1 ? MORPH_BP_LO : -255, whi = ft == 1 ? (sine ? 60 : MORPH_BP_HI) : sine ? 50 : MORPH_HP_CEIL;
    if (ft == 1 || ft == 2) {
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_ED_FLT] != o[P_ED_FLT])
            end[P_ED_FLT] = (int8_t)(end[P_ED_FLT] + (o[P_ED_FLT] > end[P_ED_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_FE_FLT] != o[P_FE_FLT])
            end[P_FE_FLT] = (int8_t)(end[P_FE_FLT] + (o[P_FE_FLT] > end[P_FE_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_LD_FLT] != o[P_LD_FLT])
            end[P_LD_FLT] = (int8_t)(end[P_LD_FLT] + (o[P_LD_FLT] > end[P_LD_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_L2FLT] != o[P_L2FLT])
            end[P_L2FLT] = (int8_t)(end[P_L2FLT] + (o[P_L2FLT] > end[P_L2FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[cut] != o[cut])
            end[cut] = (int8_t)(end[cut] + (o[cut] > end[cut] ? 1 : -1));
        if (morph_band_ok(end, cut, wlo, whi) || ft == o[ftid])
            return;
        end[ftid] = o[ftid];
        if (o[ftid] == 1 || o[ftid] == 2)
            return;
    }
    end[cut] = (int8_t)reflect_floor(end[cut], o[cut], MORPH_CUT_FLOOR);
}
static int morph_cut_route(const int8_t *o, const int8_t *x, uint32_t k)
{
    uint32_t id = MSLOT_ID(k), idd = MSLOT_DST(k);
    return o[id] && o[id] == x[id] && o[idd] == MD_MF_CUTOFF && x[idd] == MD_MF_CUTOFF && !MS_BIPOLAR((uint32_t)o[id]) &&
           !MS_PERF((uint32_t)o[id]);
}
static int32_t morph_cut_net(const int8_t *o, const int8_t *x, uint32_t cut)
{
    int32_t s1 = 96 + (x[P_SUS] >> 2), s2 = 96 + (x[P_FE_SUS] >> 2), n, k;
    n = ((x[cut] - o[cut]) << 7) + (x[P_ED_FLT] - o[P_ED_FLT]) * s1 + (x[P_FE_FLT] - o[P_FE_FLT]) * s2;
    for (k = 0; k < (int32_t)NMSLOT; k++)
        if (morph_cut_route(o, x, (uint32_t)k))
            n += (x[MSLOT_AMT(k)] - o[MSLOT_AMT(k)]) << 6;
    return n;
}
static void morph_cut_steer(int8_t *end, const int8_t *o, const int8_t *st, uint32_t cut, int32_t win, int32_t ft)
{
    int32_t dn = win / 2 < MORPH_CUT_DOWN ? win / 2 : MORPH_CUT_DOWN, lo = -(dn << 7), hi = ft == 1 ? dn << 7 : win << 7;
    int32_t n, k, pass, ni = 3, sg = ft == 1 || ft == 2 ? -1 : 1;
    uint32_t id[3 + NMSLOT];
    id[0] = cut;
    id[1] = P_ED_FLT;
    id[2] = P_FE_FLT;
    for (k = 0; k < (int32_t)NMSLOT; k++)
        if (morph_cut_route(o, end, (uint32_t)k))
            id[ni++] = MSLOT_AMT(k);
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < ni; k++) {
            int32_t best = -1, bm = 0, j;
            n = morph_cut_net(o, end, cut) * sg;
            if (n >= lo && n <= hi)
                return;
            for (j = 0; j < ni; j++) {
                int32_t m = (end[id[j]] - st[id[j]]) * sg * (j ? (j < 3 ? 112 : 64) : 128), r = 2 * st[id[j]] - end[id[j]];
                if (!pass && (r < (j ? -64 : 0) || r > (j ? 63 : 127)))
                    continue;
                if ((n < lo ? -m : m) > bm) {
                    bm = n < lo ? -m : m;
                    best = j;
                }
            }
            if (best < 0)
                break;
            if (!pass) {
                end[id[best]] = (int8_t)(2 * st[id[best]] - end[id[best]]);
            } else {
                while (end[id[best]] != st[id[best]]) {
                    end[id[best]] = (int8_t)(end[id[best]] + (st[id[best]] > end[id[best]] ? 1 : -1));
                    n = morph_cut_net(o, end, cut) * sg;
                    if (n >= lo && n <= hi)
                        return;
                }
            }
        }
}
static void morph_env_level(int8_t *end, const int8_t *o, const int8_t *st, uint32_t amount)
{
    int32_t s = o[P_SUS], lo = s - s / 5, hi = s + s / 4 + 2, d = (int32_t)amount * 127 / 450, v = st[P_SUS];
    int32_t dlo = o[P_DEC] - d, dhi = o[P_DEC] + d;
    lo = v < lo ? v : lo;
    hi = v > hi ? v : hi;
    if (s >= 24 && end[P_SUS] < lo)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] <= (hi < 127 ? hi : 127) ? 2 * v - end[P_SUS] : lo);
    if (end[P_SUS] > hi && hi < 127)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] >= (s >= 24 ? lo : 0) ? 2 * v - end[P_SUS] : hi);
    dlo = st[P_DEC] < dlo ? st[P_DEC] : dlo;
    dhi = st[P_DEC] > dhi ? st[P_DEC] : dhi;
    if (s < 48 && d > 0 && (end[P_DEC] > dhi || end[P_DEC] < dlo))
        end[P_DEC] = (int8_t)(end[P_DEC] > dhi ? dhi : dlo);
}
static int32_t morph_turn_in(int32_t x, int32_t v, int32_t lo, int32_t hi)
{
    if ((x > hi && v >= hi) || (x < lo && v <= lo))
        x = 2 * v - x;
    return x < lo ? lo : x > hi ? hi : x;
}
static void morph_uf_range(const int8_t *o, int32_t m, int32_t *lo, int32_t *hi, int32_t *bp)
{
    int32_t oc = o[P_MF_CUTOFF];
    int32_t bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
    *lo = 0;
    *hi = UF_STEPS;
    *bp = bw >= 16;
    if (bw >= 16) {
        *lo = lw >= 16 ? MORPH_UF_LO : hw >= 16 ? 24 : MORPH_UF_BP0;
        *hi = hw >= 16 ? 30 : MORPH_UF_BP1;
    } else if (lw >= 16) {
        *lo = MORPH_UF_LO;
    } else if (hw >= 16) {
        *hi = MORPH_UF_HI;
    }
    if (m - o[P_MF_MODE] <= 8 && o[P_MF_MODE] - m <= 8) {
        *lo = oc < *lo ? oc : *lo;
        *hi = oc > *hi ? oc : *hi;
    }
}
static void morph_uf_safe(const int8_t *o, const int8_t *org, int8_t *end, uint32_t amount)
{
    int32_t m = end[P_MF_MODE], c = end[P_MF_CUTOFF], oc = o[P_MF_CUTOFF], lo, hi, bp, cc, lim = (int32_t)amount * UF_STEPS / 100, it;
    int32_t rq = org[P_MF_RES] > o[P_MF_RES] ? org[P_MF_RES] : o[P_MF_RES];
    for (it = 0; it < 64; it++) {
        morph_uf_range(o, m, &lo, &hi, &bp);
        cc = c < lo ? lo : c > hi ? hi : c;
        if (((cc - oc <= lim && oc - cc <= lim) && !(bp && o[P_MF_SLOPE] == 2 && !(mrc & MC_WILD))) || m == o[P_MF_MODE])
            break;
        m += m < o[P_MF_MODE] ? 2 : -2;
        if ((m - o[P_MF_MODE]) * (end[P_MF_MODE] - o[P_MF_MODE]) < 0)
            m = o[P_MF_MODE];
    }
    end[P_MF_MODE] = (int8_t)m;
    morph_uf_range(o, m, &lo, &hi, &bp);
    end[P_MF_CUTOFF] = (int8_t)morph_turn_in(c, oc, lo, hi);
    if (bp) {
        if (mrc & MC_WILD)
            end[P_MF_SLOPE] = 1;
        if (end[P_MF_RES] > MORPH_UF_RESBP && end[P_MF_RES] > rq)
            end[P_MF_RES] = (int8_t)morph_turn_in(end[P_MF_RES], o[P_MF_RES], 0, rq > MORPH_UF_RESBP ? rq : MORPH_UF_RESBP);
    }
    if (end[P_MF_RES] > (rq > MORPH_UF_RES ? rq : MORPH_UF_RES))
        end[P_MF_RES] = (int8_t)morph_turn_in(end[P_MF_RES], o[P_MF_RES], 0, rq > MORPH_UF_RES ? rq : MORPH_UF_RES);
}
static int morph_sine(const int8_t *x)
{
    int32_t m1 = x[XW_BASE + X_O1MODEL];
    return (m1 == MO_TRI || m1 == MO_SINE) && !x[XW_BASE + X_O2LVL] && !x[XW_BASE + X_NZLVL] && !x[XW_BASE + X_RGLVL];
}
static void morph_uf_open(const int8_t *o, int8_t *end)
{
    static const uint8_t DEP[4] = {P_ED_FLT, P_FE_FLT, P_LD_FLT, P_L2FLT};
    int32_t m = end[P_MF_MODE], bw = m <= 64 ? m : (127 - m) * 64 / 63, hw = m > 64 ? (m - 64) * 64 / 63 : 0, wlo, whi, k, over;
    uint32_t tried = 0;
    int sine = morph_sine(end);
    if (bw < 16 && hw < 16)
        return;
    wlo = bw >= 16 && hw < 16 ? MORPH_UF_BP0 - 6 : -255;
    whi = bw >= 16 ? (sine ? MORPH_UF_BP1 : MORPH_UF_BP1 + 10) : MORPH_UF_HI + 15;
    {
        int8_t mine[4];
        for (k = 0; k < 4; k++) {
            mine[k] = end[DEP[k]];
            end[DEP[k]] = o[DEP[k]];
        }
        over = morph_band_over(end, P_MF_CUTOFF, wlo, whi);
        for (k = 0; k < 4; k++)
            end[DEP[k]] = mine[k];
    }
    while (morph_band_over(end, P_MF_CUTOFF, wlo, whi) > over) {
        int32_t best = -1, far = 0, v, mv;
        for (k = 0; k < 4; k++) {
            int32_t d = end[DEP[k]] - o[DEP[k]];
            d = d < 0 ? -d : d;
            if (d > far) {
                far = d;
                best = k;
            }
        }
        if (best < 0)
            break;
        v = end[DEP[best]];
        mv = 2 * o[DEP[best]] - v;
        if (!(tried >> best & 1u) && mv >= TP[DEP[best]].min && mv <= TP[DEP[best]].max) {
            tried |= 1u << best;
            end[DEP[best]] = (int8_t)mv;
            if (morph_band_over(end, P_MF_CUTOFF, wlo, whi) <= over)
                break;
            end[DEP[best]] = (int8_t)v;
        }
        end[DEP[best]] = (int8_t)(v + (o[DEP[best]] > v ? 1 : -1));
    }
}
static void morph_rules(const int8_t *o, const int8_t *st, int8_t *end, uint32_t amount)
{
    int32_t win = (int32_t)amount * 127 / 100;
    morph_env_level(end, o, st, amount);
    {
        int32_t m = end[P_MF_MODE], bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
        morph_cut_steer(end, o, st, P_MF_CUTOFF, win, bw >= lw && bw >= hw && bw >= 16 ? 1 : hw > lw ? 2 : 0);
    }
}

static void morph_old_draw(uint32_t *r, uint32_t id, uint32_t amount)
{
    uint32_t step = id == P_TW_RES || id == P_DA_DRIVE ? (mrc & MC_PIT) : id == P_TWTYPE ? (mrc & MC_WILD) : id == P_BLEND ? 1u : 0u;
    if (step && mr_below(r, 100u) < amount)
        (void)mr_next(r);
}

static void morph_twin_roll(const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, uint32_t amount, uint32_t seed, uint32_t part)
{
    static const uint8_t TWI[5] = {P_TW_RES, P_DA_DRIVE, P_TWTYPE, P_BLEND, P_TW_CUTOFF};
    uint32_t rsx = morph_state(seed, part + 40u), k, comb = end[P_TWTYPE] == TT_COMB;
    for (k = 0; k < 5u + NX; k++) {
        uint32_t id = k < 5u ? TWI[k] : XW_BASE + k - 5u;
        mtag_t g = morph_tag(o, id, 1);
        const param_desc_t *pd = morph_desc(id);
        if (g.kind == MK_CONT) {
            int32_t v = morph_cont(&rsx, g, pd, st[id], org[id], amount);
            if (!(g.flags & MF_SW))
                end[id] = (int8_t)v;
        } else if (g.kind == MK_STEP) {
            if (mr_below(&rsx, 100u) < amount) {
                int32_t v = id == P_TWTYPE ? morph_other(&rsx, TT_LP, TT_COMB + 1, st[id]) : morph_other(&rsx, pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)mr_next(&rsx);
        }
    }
    comb = end[P_TWTYPE] == TT_COMB;
    if (end[P_TW_CUTOFF] != st[P_TW_CUTOFF])
        end[P_TW_CUTOFF] = (int8_t)clamp(end[P_TW_CUTOFF], comb ? -24 : end[XW_BASE + X_LINK] ? -TW_OFF_MAX : 0, comb ? 24 : end[XW_BASE + X_LINK] ? TW_OFF_MAX : UF_STEPS);
    if (end[P_TW_RES] != st[P_TW_RES])
        end[P_TW_RES] = (int8_t)clamp(end[P_TW_RES], comb ? -64 : 0, comb ? 63 : 127);
}
#define MORPH_PATH_LO 18
#define MORPH_PATH_HI 62
#define MORPH_LPHP_GAP 8
static int32_t morph_twin_eff(const int8_t *r);
static int morph_fshut(int32_t kind, int32_t c)
{
    return kind == 0 ? c < MORPH_PATH_LO : kind == 2 ? c > MORPH_PATH_HI : kind == 1 ? (c < MORPH_PATH_LO || c > MORPH_PATH_HI) : 0;
}
static int morph_path_shut(const int8_t *r)
{
    int32_t sus = clamp(r[P_FE_SUS], 0, 127), mode = clamp(r[P_MF_MODE], 0, 127), ty = r[P_TWTYPE];
    int32_t ca = r[P_MF_CUTOFF] + MX_AMT(r[P_FE_FLT]) * sus / 127;
    int32_t ka = mode < 48 ? 0 : mode <= 80 ? 1 : 2;
    int32_t sa = morph_fshut(ka, ca), sb = 0, kb, cb, bl = r[P_BLEND];
    if (ty <= TT_OFF)
        return sa;
    kb = ty == 1 || ty == TT_LADDER ? 0 : ty == 2 ? 1 : ty == 3 ? 2 : 3;
    cb = morph_twin_eff(r) + MX_AMT(r[XW_BASE + X_TW_FE]) * sus / 127;
    sb = morph_fshut(kb, cb);
    if (LAY_FSER(r[XW_BASE + X_ROUTE]))
        return sa || sb || (ka == 0 && kb == 2 && ca < cb + MORPH_LPHP_GAP) || (ka == 2 && kb == 0 && cb < ca + MORPH_LPHP_GAP);
    return (bl < 22 ? sa : 1) && (bl > -22 ? sb : 1);
}
static void morph_path_open(const int8_t *o, int8_t *end)
{
    static const uint8_t back[] = {P_FE_FLT, XW_BASE + X_TW_FE, P_MF_CUTOFF, P_TW_CUTOFF, P_MF_MODE, P_BLEND};
    uint32_t k, n = 0;
    if (!morph_path_shut(end) || morph_path_shut(o))
        return;
    for (k = 0; k < sizeof back && morph_path_shut(end); k++)
        while (morph_path_shut(end) && end[back[k]] != o[back[k]] && n++ < 600u)
            end[back[k]] = (int8_t)(end[back[k]] + (o[back[k]] > end[back[k]] ? 1 : -1));
    if (morph_path_shut(end)) {
        end[P_TWTYPE] = o[P_TWTYPE];
        end[XW_BASE + X_ROUTE] = o[XW_BASE + X_ROUTE];
    }
}
static void morph_pan_stage(int64_t *e, int32_t q)
{
    q = clamp(q, -64, 64);
    if (q > 0)
        e[0] = e[0] * (64 - q) * (64 - q) / 4096;
    else if (q < 0)
        e[1] = e[1] * (64 + q) * (64 + q) / 4096;
}
static int64_t morph_pan_energy(const int8_t *r)
{
    static const uint8_t lv[5] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL, X_SUBLVL}, pn[5] = {X_O1PAN, X_O2PAN, X_NZPAN, X_RGPAN, X_SUBPAN};
    static const int8_t bl[5] = {X_O1BUS, X_O2BUS, X_NZBUS, X_RGBUS, X_SUBBUS};
    const int8_t *x = r + XW_BASE;
    int32_t twin = r[P_TWTYPE] > TT_OFF, ser = !twin || LAY_FSER(x[X_ROUTE]), dser = LAY_DSER(x[X_ROUTE]);
    int32_t qa = x[X_DATYPE] ? x[X_DAPAN] * clamp(x[X_DALVL], 0, 127) / 127 : 0, qb = x[X_DBTYPE] ? x[X_DBPAN] * clamp(x[X_DBLVL], 0, 127) / 127 : 0;
    int64_t sum = 0;
    uint32_t s, k;
    for (s = 0; s < 5u; s++) {
        int64_t l = clamp(x[lv[s]], 0, 127), e[2], f[2][2], g[2];
        int32_t p = clamp(x[pn[s]], -64, 64), b = clamp((bl[s] >= 0 ? x[bl[s]] : 0) + r[P_BLEND], -64, 64);
        if (!l)
            continue;
        e[0] = l * l * (64 - p);
        e[1] = l * l * (64 + p);
        for (k = 0; k < 2u; k++) {
            f[k][0] = e[0];
            f[k][1] = e[1];
        }
        morph_pan_stage(f[0], x[X_MF_PAN]);
        if (ser) {
            if (twin)
                morph_pan_stage(f[0], x[X_TW_PAN]);
            g[0] = f[0][0];
            g[1] = f[0][1];
        } else {
            morph_pan_stage(f[1], x[X_TW_PAN]);
            g[0] = (f[0][0] * (64 - b) + f[1][0] * (64 + b)) / 128;
            g[1] = (f[0][1] * (64 - b) + f[1][1] * (64 + b)) / 128;
        }
        if (dser) {
            morph_pan_stage(g, qa);
            morph_pan_stage(g, qb);
        } else if (qa || qb) {
            int64_t h[2] = {g[0], g[1]};
            morph_pan_stage(g, qa);
            morph_pan_stage(h, qb);
            g[0] = (g[0] + h[0]) / 2;
            g[1] = (g[1] + h[1]) / 2;
        }
        sum += g[0] + g[1];
    }
    return sum;
}
static void morph_pan_open(const int8_t *o, int8_t *end)
{
    static const uint8_t back[] = {X_MF_PAN, X_TW_PAN, X_DAPAN, X_DBPAN, X_O1PAN, X_O2PAN, X_NZPAN, X_RGPAN, X_SUBPAN};
    int64_t want = morph_pan_energy(o) / 16;
    uint32_t k, n = 0;
    for (k = 0; k < sizeof back && morph_pan_energy(end) < want; k++) {
        int8_t *v = &end[XW_BASE + back[k]];
        int8_t t = o[XW_BASE + back[k]];
        while (morph_pan_energy(end) < want && *v != t && n++ < 1200u)
            *v = (int8_t)(*v + (t > *v ? 1 : -1));
    }
}
static int32_t morph_twin_eff(const int8_t *r)
{
    int32_t bo = r[XW_BASE + X_LINK] ? r[P_MF_CUTOFF] : 0;
    return bo + (r[XW_BASE + X_LINK] ? TW_OFF_STEPS(clamp(r[P_TW_CUTOFF], -TW_OFF_MAX, TW_OFF_MAX)) : r[P_TW_CUTOFF]);
}
#define MORPH_SRC_AUD 38
#define MORPH_SRC_SUM 229
static void morph_src_rules(const int8_t *o, int8_t *end)
{
    static const uint8_t lv[5] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL, X_SUBLVL};
    int32_t k, top = 0, aud = 0, sum = 0, osum = 0, cap, n = 0;
    for (k = 0; k < 5; k++) {
        int32_t a = XW_BASE + lv[k];
        if (o[a] > o[XW_BASE + lv[top]])
            top = k;
        aud |= end[a] >= MORPH_SRC_AUD;
        sum += end[a];
        osum += o[a];
    }
    if (!aud && o[XW_BASE + lv[top]] >= MORPH_SRC_AUD) {
        int32_t a = XW_BASE + lv[top];
        while (end[a] < MORPH_SRC_AUD && end[a] != o[a])
            end[a] = (int8_t)(end[a] + (o[a] > end[a] ? 1 : -1));
    }
    cap = osum > MORPH_SRC_SUM ? osum : MORPH_SRC_SUM;
    for (sum = 0, k = 0; k < 5; k++)
        sum += end[XW_BASE + lv[k]];
    while (sum > cap && n++ < 700) {
        int32_t best = -1, far = 0;
        for (k = 0; k < 5; k++) {
            int32_t a = XW_BASE + lv[k], d = end[a] - o[a];
            if (d > far) {
                far = d;
                best = k;
            }
        }
        if (best < 0)
            break;
        end[XW_BASE + lv[best]]--;
        sum--;
    }
}
#define MORPH_CLK_SUS 10
#define MORPH_CLK_DEC 24
static void morph_amp_click(const int8_t *o, int8_t *end)
{
    if (o[P_SUS] < MORPH_CLK_SUS && o[P_DEC] < MORPH_CLK_DEC)
        return;
    while (end[P_SUS] < MORPH_CLK_SUS && end[P_DEC] < MORPH_CLK_DEC && end[P_DEC] != o[P_DEC])
        end[P_DEC] = (int8_t)(end[P_DEC] + (o[P_DEC] > end[P_DEC] ? 1 : -1));
    while (end[P_SUS] < MORPH_CLK_SUS && end[P_DEC] < MORPH_CLK_DEC && end[P_SUS] != o[P_SUS])
        end[P_SUS] = (int8_t)(end[P_SUS] + (o[P_SUS] > end[P_SUS] ? 1 : -1));
}
static void morph_twin_rules(const int8_t *o, const int8_t *st, int8_t *end)
{
    int32_t ty = end[P_TWTYPE], link = end[XW_BASE + X_LINK], be = link ? end[P_MF_CUTOFF] : 0, eo = morph_twin_eff(o), es = morph_twin_eff(st), lo = -255, hi = 255, c, cd;
    int32_t el = eo < es ? eo : es, eh = eo > es ? eo : es;
    if (end[P_MF_RES] > (st[P_MF_RES] > 100 ? st[P_MF_RES] : 100) && end[P_DA_DRIVE] > st[P_DA_DRIVE])
        end[P_DA_DRIVE] = st[P_DA_DRIVE];
    if (ty <= TT_OFF)
        return;
    if (ty != TT_COMB && end[P_TW_RES] > (st[P_TW_RES] > 100 ? st[P_TW_RES] : 100) && end[XW_BASE + X_DBDRV] > st[XW_BASE + X_DBDRV])
        end[XW_BASE + X_DBDRV] = st[XW_BASE + X_DBDRV];
    if (ty == TT_LP || ty == TT_LADDER)
        lo = el < MORPH_UF_LO ? el : MORPH_UF_LO;
    else if (ty == TT_HP)
        hi = eh > MORPH_UF_HI ? eh : MORPH_UF_HI;
    else if (ty == TT_BP) {
        lo = el < MORPH_UF_BP0 ? el : MORPH_UF_BP0;
        hi = eh > MORPH_UF_BP1 ? eh : MORPH_UF_BP1;
    } else
        return;
    c = end[P_TW_CUTOFF];
    cd = link ? TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)) : c;
    if (cd + be < lo || cd + be > hi) {
        int32_t t = morph_turn_in(cd + be, es, lo, hi);
        c = link ? TW_STEPS_OFF(t - be) : t - be;
    }
    end[P_TW_CUTOFF] = (int8_t)clamp(c, link ? -TW_OFF_MAX : 0, link ? TW_OFF_MAX : UF_STEPS);
}

static void morph_roll_step(const int8_t *org, const int8_t *st, int8_t *end, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    uint32_t rs = morph_state(seed, part), rs2 = morph_state(seed, part + 8u), rs3 = morph_state(seed, part + 16u), rs5 = morph_state(seed, part + 32u), rs6 = morph_state(seed, part + 48u), id;
    int8_t tv[EXT_P_LEN];
    const int8_t *o = tv;
    for (id = 0; id < EXT_P_LEN; id++)
        end[id] = tv[id] = st[id];
    tv[P_TWTYPE] = org[P_TWTYPE] ? st[P_TWTYPE] : org[P_TWTYPE];
    tv[XW_BASE + X_DATYPE] = org[XW_BASE + X_DATYPE];
    tv[XW_BASE + X_DBTYPE] = org[XW_BASE + X_DBTYPE];
    if (!amount)
        return;
    amount = amount > 100u ? 100u : amount;
    for (id = 0; id < P_COUNT; id++) {
        mtag_t g = morph_tag(o, id, stereo);
        const param_desc_t *pd = morph_desc(id);
        uint32_t *r = id >= P_FE_FLT && id <= P_L2_TIMBRE ? &rs2 : &rs;
        if (MORPH_OLD(id)) {
            morph_old_draw(r, id, amount);
            continue;
        }
        if (id == P_KTRK) {
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs5, g, pd, st[id], org[id], amount);
            continue;
        }
        if (id >= P_MF_CUTOFF && id <= P_MF_SLOPE) {
            if (id == P_MF_SLOPE)
                (void)mr_next(r);
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)mr_next(r);
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs3, g, pd, st[id], org[id], amount);
            else if ((g.kind == MK_FADE || g.kind == MK_STEP) && mr_below(&rs3, 100u) < amount) {
                int32_t v = morph_other(&rs3, pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_CONT) {
            int32_t v = morph_cont(r, g, pd, st[id], org[id], amount);
            if (!(g.flags & MF_SW) || (org[id] && id != P_ED_PIT && id != P_LD_PIT && id != P_L2PIT))
                end[id] = (int8_t)v;
        } else if (g.kind == MK_FADE) {
            if (mr_below(r, 100u) < amount) {
                int32_t v = morph_other(r, 0, (g.flags & MF_NFADE) ? g.lim : pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)mr_next(r);
        } else if (g.kind == MK_EX && (g.flags & MF_GONE)) {
            if (g.lim)
                (void)mr_next(r);
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)mr_next(r);
        } else if (g.kind == MK_STEP) {
            if (mr_below(r, 100u) < amount && !(id == P_AMODE && !org[id])) {
                int32_t v = morph_other(r, id == P_AMODE ? 1 : pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_SLOT && mslot_of(id) % 3 == 0) {
            morph_slot(&rs, &rs6, o, st, org, end, (uint32_t)mslot_of(id) / 3u, amount, stereo);
        }
    }
    end[P_BGUARD] = org[P_BGUARD];
    end[P_PATCH_LEVEL] = org[P_PATCH_LEVEL];
    if (mrc & MC_WILD)
        morph_add_routes(&rs, end, amount, stereo);
    if (!(mrc & MC_WILD))
        morph_rules(org, st, end, amount);
    morph_uf_safe(st, org, end, amount);
    if (!(mrc & MC_WILD))
        morph_uf_open(st, end);
    morph_twin_roll(o, st, org, end, amount, seed, part);
    if (!(mrc & MC_WILD)) {
        morph_twin_rules(org, st, end);
        morph_src_rules(org, end);
        morph_amp_click(org, end);
        morph_path_open(org, end);
        morph_pan_open(org, end);
    }
}
static void morph_roll_full(const int8_t *o, int8_t *end, uint32_t amount, uint32_t seed, uint32_t part, uint32_t stereo)
{
    morph_roll_step(o, o, end, amount, seed, part, stereo);
}
static void morph_roll_pure(const int8_t *o, int8_t *end, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    int8_t of[EXT_P_LEN], ef[EXT_P_LEN];
    uint32_t k;
    memcpy(of, o, P_COUNT);
    of[P_COUNT] = 0;
    for (k = 0; k < NX; k++)
        of[XW_BASE + k] = (int8_t)XTP[k].def;
    morph_roll_full(of, ef, amount, seed, part, stereo);
    memcpy(end, ef, P_COUNT);
}

typedef struct { uint8_t id, kind, mx; int8_t lo, hi; } ment_t;
#define MK_STEREO 0x80u
#define MV_N (P_COUNT + NX)
typedef struct {
    int8_t base[EXT_P_LEN];
    int8_t h[2][MORPH_HIST][P_COUNT];
    int8_t hx[2][XH][NX];
    uint8_t xv[2];
    uint16_t seed[2][MORPH_HIST];
    uint8_t rcfg[2][MORPH_HIST], ramt[2][MORPH_HIST];
    uint8_t rdep[2][MORPH_HIST];
    uint8_t top[2], n[2];
    uint8_t fader, amount;
    uint8_t aset;
    uint8_t apre;
    uint8_t pin[EDITB_PINH][PIN_BYTES];
    uint8_t bstay;
    uint8_t preset, user;
    uint8_t nid;
    ment_t ent[MV_N];
    int8_t sm_old[P_COUNT];
    int8_t smx_old[NX];
    uint8_t sm_end;
    uint16_t sm_r;
    uint8_t cvalid, cfader, cst, cn;
    volatile uint8_t cbusy;
    uint8_t cid[MV_N];
    int16_t clive[MV_N], cval[MV_N];
    mxf_t cxf;
} morph_part_t;
static morph_part_t mph;
static struct {
    uint8_t cfg;
    uint8_t target;
    uint16_t seed;
    uint32_t gen;
} morph;

static const int8_t *morph_cur(const morph_part_t *mp, uint32_t e) { return mp->h[e][mp->top[e]]; }
static const int8_t *morph_curx(const morph_part_t *mp, uint32_t e) { return mp->hx[e][mp->top[e] % XH]; }
static int32_t morph_wb(uint32_t f) { return f >= 127u ? 32768 : (int32_t)((f * 32768u + 63u) / 127u); }
static uint32_t morph_mx(uint32_t id)
{
    return id == P_LWAVE ? MX_LWAVE : id == P_L2WAVE ? MX_L2WAVE : id == P_MF_SLOPE ? MX_SLOPE : 0xFFu;
}

static int morph_stale(const track_t *t, const morph_part_t *mp);

#if defined(FM1_IRQ_TARGET) || defined(HOST_IRQ_HOOK)
#define MORPH_LOCK() fm1_irq_off()
#define MORPH_UNLOCK() fm1_irq_on()
#else
#define MORPH_LOCK() ((void)0)
#define MORPH_UNLOCK() ((void)0)
#endif

static void morph_build(morph_part_t *mp)
{
    const int8_t *a = morph_cur(mp, 0), *b = morph_cur(mp, 1), *s = mp->sm_old;
    const int8_t *ax = morph_curx(mp, 0), *bx = morph_curx(mp, 1), *sx = mp->smx_old;
    uint32_t ii, id, q, n = 0, ramp = mp->sm_r < 32768u;
    const uint8_t *pn = mp->pin[mp->top[1] % EDITB_PINH];
    uint8_t sv = mrc;
    mrc = MC_ARP | MC_PIT | MC_LIST;
    for (ii = 0; ii < MV_N; ii++) {
        mtag_t g;
        uint32_t w, diff = 0, x = ii >= P_COUNT, ix = x ? ii - P_COUNT : ii, wq = x ? 1u : P_COUNT - ii < 3u ? P_COUNT - ii : 3u;
        const int8_t *A = x ? ax : a, *B = x ? bx : b, *S = x ? sx : s, *O = x ? mp->base + XW_BASE : mp->base;
        id = x ? XW_BASE + ix : ii;
        for (q = 0; q < wq; q++) {
            uint32_t iq = x ? ix + q : MSLOT_F(ix, q);
            diff |= A[iq] != O[iq] || B[iq] != O[iq] ||
                    (ramp && S[iq] != O[iq]) ||
                    (pn[(id + iq - ix) >> 3] >> ((id + iq - ix) & 7u) & 1u);
        }
        if (!diff)
            continue;
        diff = 0;
        g = morph_tag(mp->base, id, 1);
        w = g.kind == MK_SLOT ? 3u : 1u;
        if (g.kind == MK_EX || g.kind == MK_HARD ||
            (g.kind == MK_FADE && (g.flags & MF_NFADE) &&
             (A[ix] < 0 || A[ix] >= g.lim || B[ix] < 0 || B[ix] >= g.lim || S[ix] < 0 || S[ix] >= g.lim)))
            g.kind = MK_STEP;
        if ((id == P_TW_CUTOFF && ax[X_LINK] != bx[X_LINK]) ||
            (id == P_TW_RES && (a[P_TWTYPE] == TT_COMB) != (b[P_TWTYPE] == TT_COMB)))
            g.kind = MK_STEP;
        if (g.kind != MK_CONT && g.kind != MK_FADE && g.kind != MK_SLOT && g.kind != MK_STEP)
            continue;
        if (g.kind == MK_SLOT && mslot_of(id) % 3)
            continue;
        for (q = 0; q < w; q++) {
            uint32_t iq = x ? ix + q : MSLOT_F(ix, q);
            diff |= A[iq] != O[iq] || B[iq] != O[iq] ||
                    (ramp && S[iq] != O[iq]) || (pn[(id + iq - ix) >> 3] >> ((id + iq - ix) & 7u) & 1u);
        }
        if (!diff)
            continue;
        mp->ent[n].id = (uint8_t)id;
        q = g.kind == MK_SLOT ? MSLOT_F(id, 2u) : id;
        mp->ent[n].kind = (uint8_t)(g.kind | ((g.flags & MF_STEREO) ? MK_STEREO : 0u) | ((pn[q >> 3] >> (q & 7u) & 1u) ? MK_PIN : 0u));
        mp->ent[n].mx = (uint8_t)morph_mx(id);
        mp->ent[n].lo = (int8_t)morph_desc(id)->min;
        mp->ent[n].hi = (int8_t)morph_desc(id)->max;
        n++;
    }
    mrc = sv;
    mp->nid = (uint8_t)n;
    mp->cvalid = 0;
}

static int32_t morph_dip(int32_t w, uint32_t x, int32_t r)
{
    int32_t d = r < 16384 ? 32768 - 2 * r : 2 * r - 32768;
    return x ? (w * d) >> 15 : 32768 - (((32768 - w) * d) >> 15);
}

static void morph_apply(const morph_part_t *mp, int16_t *p, int32_t w, int ramp, mxf_t *xf)
{
    const int8_t *A0 = morph_cur(mp, 0), *B0 = morph_cur(mp, 1), *base0 = mp->base, *O0 = mp->sm_old;
    const int8_t *Ax = morph_curx(mp, 0), *Bx = morph_curx(mp, 1), *basex = mp->base + XW_BASE, *Ox = mp->smx_old;
    uint32_t j, X = mp->sm_end;
    int32_t r = mp->sm_r;
    ramp = ramp && r < 32768;
    for (j = 0; j < mp->nid; j++) {
        const ment_t *en = &mp->ent[j];
        uint32_t id = en->id, kind = en->kind, x = id >= XW_BASE, ix = x ? id - XW_BASE : id;
        const int8_t *A = x ? Ax : A0, *B = x ? Bx : B0, *O = x ? Ox : O0, *base = x ? basex : base0;
        uint32_t pin = kind & MK_PIN;
        kind &= 0x3Fu;
        if (kind == MK_CONT) {
            int32_t a8 = A[ix] << 8, b8 = B[ix] << 8, v;
            if (ramp && O[ix] != (X ? B : A)[ix]) {
                int32_t o8 = O[ix] << 8, x8 = o8 + ((((X ? B : A)[ix] - O[ix]) * 256 * r) >> 15);
                if (X)
                    b8 = x8;
                else
                    a8 = x8;
            }
            if (pin)
                a8 += (p[id] - base[ix]) << 8;
            v = (a8 + (((b8 - a8) * w) >> 15) + 128) >> 8;
            p[id] = (int16_t)clamp(pin ? v : p[id] + v - base[ix], en->lo, en->hi);
        } else if (kind == MK_FADE) {
            int32_t a = A[ix], b = B[ix], we = w;
            if (p[id] != base[ix]) {
                if (!pin)
                    continue;
                a = p[id];
            }
            if (ramp && O[ix] != (X ? B : A)[ix]) {
                if (r < 16384) {
                    if (X)
                        b = O[ix];
                    else
                        a = O[ix];
                }
                we = morph_dip(w, X, r);
            }
            if (a == b || we <= 0) {
                p[id] = (int16_t)a;
            } else if (we >= 32768) {
                p[id] = (int16_t)b;
            } else {
                p[id] = (int16_t)a;
                xf->b[en->mx] = (uint8_t)b;
                xf->w[en->mx] = (uint16_t)we;
                xf->on = 1;
            }
        } else if (kind == MK_STEP) {
            if (p[id] != base[ix] && (!pin || w < 16384))
                continue;
            p[id] = (int16_t)(w < 16384 ? A[ix] : B[ix]);
        } else {
            int32_t sa = A[ix], da = A[MSLOT_F(id, 1u)], aa = A[MSLOT_F(id, 2u)] << 8, sb = B[ix], db = B[MSLOT_F(id, 1u)], ab = B[MSLOT_F(id, 2u)] << 8;
            int32_t we = w, s, d, v8;
            if (p[id] != base[ix] || p[MSLOT_F(id, 1u)] != base[MSLOT_F(id, 1u)])
                continue;
            if (ramp && (O[ix] != (X ? B : A)[ix] || O[MSLOT_F(id, 1u)] != (X ? B : A)[MSLOT_F(id, 1u)] ||
                         O[MSLOT_F(id, 2u)] != (X ? B : A)[MSLOT_F(id, 2u)])) {
                const int8_t *N = X ? B : A;
                if (O[ix] == N[id] && O[MSLOT_F(id, 1u)] == N[MSLOT_F(id, 1u)]) {
                    int32_t x8 = (O[MSLOT_F(id, 2u)] << 8) + (((N[MSLOT_F(id, 2u)] - O[MSLOT_F(id, 2u)]) * 256 * r) >> 15);
                    if (X)
                        ab = x8;
                    else
                        aa = x8;
                } else {
                    if (r < 16384) {
                        if (X) {
                            sb = O[ix];
                            db = O[MSLOT_F(id, 1u)];
                            ab = O[MSLOT_F(id, 2u)] << 8;
                        } else {
                            sa = O[ix];
                            da = O[MSLOT_F(id, 1u)];
                            aa = O[MSLOT_F(id, 2u)] << 8;
                        }
                    }
                    we = morph_dip(w, X, r);
                }
            }
            if (pin)
                aa += (p[MSLOT_F(id, 2u)] - base[MSLOT_F(id, 2u)]) << 8;
            if (sa == sb && da == db) {
                s = sa;
                d = da;
                v8 = aa + (((ab - aa) * we) >> 15);
            } else if (we < 16384) {
                s = sa;
                d = da;
                v8 = (aa * (32768 - 2 * we)) >> 15;
            } else {
                s = sb;
                d = db;
                v8 = (ab * (2 * we - 32768)) >> 15;
            }
            p[id] = (int16_t)s;
            p[MSLOT_F(id, 1u)] = (int16_t)d;
            p[MSLOT_F(id, 2u)] = (int16_t)clamp(pin ? (v8 + 128) >> 8 : p[MSLOT_F(id, 2u)] + ((v8 + 128) >> 8) - base[MSLOT_F(id, 2u)], -64, 63);
        }
    }
}

typedef struct {
    uint8_t tid[MV_N], chk[MV_N];
    int16_t tlive[MV_N];
} mwork_t;
static mwork_t mwork;

static int morph_stale(const track_t *t, const morph_part_t *mp)
{
    return t->preset != mp->preset || t->user != mp->user;
}

static int morph_begin(track_t *t, int adv)
{
    uint32_t j, q, m = 0, n;
    morph_part_t *mp;
    mxf_t *mxp = &t->mxw;
    mp = &mph;
    t->mf = mp->fader;
    if (!mp->nid || t->mwon || morph_stale(t, mp))
        return 0;
    t->mwon = 1;
    t->mwpi = 0u;
    if (!mp->cbusy && mp->cvalid && mp->cfader == mp->fader && mp->cst == 1u) {
        n = mp->cn;
        for (j = 0; j < n; j++) {
            uint32_t id = mp->cid[j];
            if (t->p[id] != mp->clive[j])
                break;
            t->p[id] = mp->cval[j];
        }
        if (j == n) {
            if (mp->cxf.on)
                *mxp = mp->cxf;
            return 1;
        }
        while (j--)
            t->p[mp->cid[j]] = mp->clive[j];
    }
    {
        uint8_t *tid = mwork.tid, *chk = mwork.chk;
        int16_t *tlive = mwork.tlive;
        for (j = 0; j < mp->nid; j++) {
            const ment_t *en = &mp->ent[j];
            uint32_t kind = en->kind & 0x3Fu;
            for (q = 0; q < (kind == MK_SLOT ? 3u : 1u); q++) {
                int16_t v = t->p[MSLOT_F(en->id, q)];
                tid[m] = (uint8_t)MSLOT_F(en->id, q);
                chk[m] = (en->kind & MK_PIN) || kind != MK_CONT || v <= en->lo || v >= en->hi;
                tlive[m++] = v;
            }
        }
        morph_apply(mp, t->p, morph_wb(mp->fader), 1, mxp);
        if (!mp->cbusy) {
            for (j = 0, n = 0; j < m; j++)
                if (t->p[tid[j]] != tlive[j] || chk[j]) {
                    mp->cid[n] = tid[j];
                    mp->clive[n] = tlive[j];
                    mp->cval[n++] = t->p[tid[j]];
                }
            mp->cn = (uint8_t)n;
            mp->cxf = *mxp;
            mp->cfader = mp->fader;
            mp->cst = 1u;
            mp->cvalid = mp->sm_r >= 32768u;
        }
    }
    if (adv && mp->sm_r < 32768u)
        mp->sm_r = (uint16_t)(mp->sm_r + MORPH_RAMP_STEP < 32768u ? mp->sm_r + MORPH_RAMP_STEP : 32768u);
    return 1;
}

static void morph_end(track_t *t)
{
    const morph_part_t *mp = &mph;
    uint32_t j;
    if (!t->mwon)
        return;
    for (j = 0; j < mp->cn; j++)
        t->p[mp->cid[j]] = mp->clive[j];
    t->mwon = 0;
    if (t->mxw.on)
        memset(&t->mxw, 0, sizeof t->mxw);
}

static struct {
    uint8_t cid[MV_N];
    int16_t clive[MV_N], cval[MV_N];
    int16_t live[EXT_P_LEN];
} mprep;
#ifdef FM1_IRQ_TARGET
static void morph_room(const int16_t *q);
#define MORPH_ROOM(q) morph_room(q)
#else
#define MORPH_ROOM(q) ((void)0)
#endif
static void morph_prep(uint32_t f)
{
    track_t *t;
    morph_part_t *mp;
    int16_t q[EXT_P_LEN];
    mxf_t xf;
    uint32_t j, k, n = 0;
    t = &trk;
    mp = &mph;
    if (!mp->nid || mp->sm_r < 32768u || morph_stale(t, mp)) {
        mp->fader = (uint8_t)f;
        return;
    }
    memcpy(mprep.live, t->p, sizeof mprep.live);
    memcpy(q, mprep.live, sizeof q);
    memset(&xf, 0, sizeof xf);
    morph_apply(mp, q, morph_wb(f), 1, &xf);
    MORPH_ROOM(q);
    for (j = 0; j < mp->nid; j++) {
        const ment_t *en = &mp->ent[j];
        uint32_t kind = en->kind & 0x3Fu;
        for (k = 0; k < (kind == MK_SLOT ? 3u : 1u); k++) {
            uint32_t id = MSLOT_F(en->id, k);
            int16_t v = mprep.live[id];
            if (q[id] != v || (en->kind & MK_PIN) || kind != MK_CONT || v <= en->lo || v >= en->hi) {
                mprep.cid[n] = (uint8_t)id;
                mprep.clive[n] = v;
                mprep.cval[n++] = q[id];
            }
        }
    }
    MORPH_LOCK();
    mp->cbusy = 1;
    __asm__ volatile("" ::: "memory");
    memcpy(mp->cid, mprep.cid, n);
    memcpy(mp->clive, mprep.clive, n * sizeof mp->clive[0]);
    memcpy(mp->cval, mprep.cval, n * sizeof mp->cval[0]);
    mp->cn = (uint8_t)n;
    mp->cxf = xf;
    mp->cfader = mp->fader = (uint8_t)f;
    mp->cst = 1u;
    mp->cvalid = 1;
    __asm__ volatile("" ::: "memory");
    mp->cbusy = 0;
    MORPH_UNLOCK();
}

static int morph_view_on(void)
{
    const morph_part_t *mp = &mph;
    return mp->n[0] && mp->nid && !morph_stale(&trk, mp);
}
static void morph_view_all(int16_t *v)
{
    mxf_t xf;
    uint32_t j;
    memcpy(v, trk.p, sizeof trk.p);
    if (!morph_view_on())
        return;
    memset(&xf, 0, sizeof xf);
    morph_apply(&mph, v, morph_wb(mph.fader), 1, &xf);
    for (j = 0; j < mph.nid; j++) {
        const ment_t *en = &mph.ent[j];
        if ((en->kind & 0x3Fu) == MK_FADE && en->id < EXT_P_LEN && xf.on && xf.w[en->mx] >= 16384u)
            v[en->id] = xf.b[en->mx];
    }
}
static int32_t morph_view(uint32_t id)
{
    int16_t v[EXT_P_LEN];
    if (id >= EXT_P_LEN || (id >= P_COUNT && id < XW_BASE))
        return 0;
    if (!morph_view_on())
        return trk.p[id];
    morph_view_all(v);
    return v[id];
}
static int morph_view_moved(uint32_t id)
{
    return morph_view_on() && morph_view(id) != trk.p[id];
}

static uint32_t morph_new_seed(void);
static void morph_roll_cfg(uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg);
static uint32_t morph_cfg_of(void) { return (morph.cfg & MC_SET) | MC_STEREO; }
static const xb_endb_t *morph_ld;
static xb_endb_t morph_ds_eb;
static uint16_t mb_said;
static void morph_b_load(morph_part_t *mp, const xb_endb_t *eb);
static void morph_pan_home(morph_part_t *mp)
{
    mp->h[1][mp->top[1]][P_PAN] = mp->base[P_PAN];
    mp->pin[mp->top[1] % EDITB_PINH][P_PAN >> 3] &= (uint8_t)~(1u << (P_PAN & 7u));
}
static void morph_rebase_part(void)
{
    morph_part_t *mp = &mph;
    const track_t *t = &trk;
    uint32_t id, e;
    MORPH_LOCK();
    for (id = 0; id < EXT_P_LEN; id++)
        mp->base[id] = (int8_t)clamp(t->p[id], -128, 127);
    for (e = 0; e < 2u; e++) {
        memcpy(mp->h[e][0], mp->base, P_COUNT);
        memcpy(mp->hx[e][0], mp->base + XW_BASE, NX);
        mp->xv[e] = 1;
        mp->seed[e][0] = 0;
        mp->rcfg[e][0] = mp->ramt[e][0] = mp->rdep[e][0] = 0;
        mp->top[e] = 0;
        mp->n[e] = 1;
    }
    memset(mp->pin, 0, sizeof mp->pin);
    mp->bstay = 0;
    mb_said = 0;
    mp->preset = t->preset;
    mp->user = t->user;
    mp->sm_r = 32768;
    mp->nid = 0;
    mp->fader = 0;
    MORPH_UNLOCK();
    if (morph_ld && morph_ld->amt) {
        mp->amount = (uint8_t)(morph_ld->amt - 1u > 100u ? 100u : morph_ld->amt - 1u);
        morph_b_load(mp, morph_ld);
        morph_pan_home(mp);
    } else if (!t->user && t->preset < ds_count() && ds_endb(t->preset, &morph_ds_eb)) {
        mp->amount = (uint8_t)(morph_ds_eb.amt - 1u > 100u ? 100u : morph_ds_eb.amt - 1u);
        morph_b_load(mp, &morph_ds_eb);
        morph_pan_home(mp);
    } else if (!t->user && t->preset < ds_count()) {
        morph_roll_cfg(1u, ds_seed(t->preset), ds_amount(t->preset),
                       MC_STEREO);
        mp->amount = (uint8_t)ds_amount(t->preset);
    } else {
        morph_roll_cfg(1u, morph_new_seed(), mp->amount, morph_cfg_of());
    }
}
static void morph_ready_first(void);
static void morph_rebase(const track_t *t)
{
    if (mph.n[0])
        morph_rebase_part();
    else if (morph_ld)
        morph_ready_first();
    morph_ld = 0;
}
static void morph_rebase_all(void)
{
    {
morph_rebase(&trk);
}
}

static void morph_ready_first(void)
{
    morph_part_t *mp = &mph;
    if (!mp->apre)
        mp->aset = mp->amount = MORPH_AMOUNT_DEF;
    mp->n[0] = 1;
    morph_rebase_part();
}
static morph_part_t *morph_ready(void)
{
    morph_part_t *mp = &mph;
    if (!mp->n[0]) {
        morph_ready_first();
    } else if (trk.preset != mp->preset || trk.user != mp->user) {
        morph_rebase_part();
    }
    return mp;
}

static void morph_effective_x(uint32_t e, int16_t *out)
{
    mxf_t xf;
    memcpy(out, trk.p, EXT_P_LEN * sizeof trk.p[0]);
    morph_apply(&mph, out, e ? 32768 : 0, 0, &xf);
}
static void morph_effective(uint32_t e, int16_t *out)
{
    int16_t v[EXT_P_LEN];
    morph_effective_x(e, v);
    memcpy(out, v, P_COUNT * sizeof v[0]);
}

static void morph_fold(void)
{
    morph_part_t *mp = &mph;
    int16_t v[EXT_P_LEN];
    uint32_t e, id, gl = mp->sm_r < 32768u;
    for (e = 0; e < 2u; e++) {
        int8_t *c = mp->h[e][mp->top[e]], *cx = mp->hx[e][mp->top[e] % XH];
        uint32_t g = gl && e == mp->sm_end;
        morph_effective_x(e, v);
        for (id = 0; id < P_COUNT; id++) {
            int32_t nv = clamp(v[id], -128, 127);
            if (g)
                mp->sm_old[id] = (int8_t)clamp(mp->sm_old[id] + nv - c[id], -128, 127);
            c[id] = (int8_t)nv;
        }
        for (id = 0; id < NX; id++) {
            int32_t nv = clamp(v[XW_BASE + id], -128, 127);
            if (g)
                mp->smx_old[id] = (int8_t)clamp(mp->smx_old[id] + nv - cx[id], -128, 127);
            cx[id] = (int8_t)nv;
        }
    }
    for (id = 0; id < EXT_P_LEN; id++)
        mp->base[id] = (int8_t)clamp(trk.p[id], -128, 127);
    if (!gl)
        mp->sm_r = 32768;
    morph_build(mp);
}

static void morph_ramp(morph_part_t *mp, uint32_t x)
{
    int32_t w = morph_wb(mp->fader), wx = x ? w : 32768 - w, r = mp->sm_r;
    uint32_t j;
    if (wx <= 0) {
        if (mp->sm_end == x)
            mp->sm_r = 32768;
        return;
    }
    if (r < 32768 && mp->sm_end == x) {
        const int8_t *C = morph_cur(mp, x), *Cx = morph_curx(mp, x);
        for (j = 0; j < mp->nid; j++) {
            const ment_t *en = &mp->ent[j];
            uint32_t id = en->id, kind = en->kind & 0x3Fu, xs = id >= XW_BASE, ix = xs ? id - XW_BASE : id, q;
            int8_t *O = xs ? mp->smx_old : mp->sm_old;
            const int8_t *N = xs ? Cx : C;
            if (kind == MK_CONT)
                O[ix] = (int8_t)(O[ix] + (((N[ix] - O[ix]) * r + 16384) >> 15));
            else if (kind == MK_SLOT && O[ix] == N[ix] && O[MSLOT_F(id, 1u)] == N[MSLOT_F(id, 1u)]) {
                q = MSLOT_F(id, 2u);
                O[q] = (int8_t)(O[q] + (((N[q] - O[q]) * r + 16384) >> 15));
            } else if (r >= 16384)
                for (q = 0; q < (kind == MK_SLOT ? 3u : 1u); q++)
                    O[q ? MSLOT_F(id, q) : ix] = N[q ? MSLOT_F(id, q) : ix];
        }
    } else {
        memcpy(mp->sm_old, morph_cur(mp, x), P_COUNT);
        memcpy(mp->smx_old, morph_curx(mp, x), NX);
    }
    mp->sm_end = (uint8_t)x;
    mp->sm_r = 0;
}

static void morph_end_pure(morph_part_t *mp, const int8_t *st, int8_t *end, uint32_t seed, uint32_t amount, uint32_t cfg)
{
    uint32_t part = cfg & MC_PART ? 1u : 0u;
    uint8_t sv = mrc;
    mrc = (uint8_t)(cfg & (MC_SET | MC_STEREO));
    morph_roll_step(mp->base, st, end, amount, seed, part, (cfg & MC_STEREO) != 0u);
    mrc = sv;
}
static uint32_t pin_count(const uint8_t *pn);
static void morph_roll_from(uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg, uint32_t chain)
{
    morph_part_t *mp;
    int8_t end[EXT_P_LEN], st[EXT_P_LEN];
    uint32_t k, dep = 0, ndep;
    mp = morph_ready();
    x &= 1u;
    amount = amount > 100u ? 100u : amount;
    MORPH_LOCK();
    morph_fold();
    MORPH_UNLOCK();
    memcpy(st, mp->base, EXT_P_LEN);
    if (chain) {
        memcpy(st, morph_cur(mp, x), P_COUNT);
        memcpy(st + XW_BASE, morph_curx(mp, x), NX);
        dep = mp->rdep[x][mp->top[x]];
    }
    morph_end_pure(mp, st, end, seed, amount, cfg);
    ndep = dep < 255u ? dep + 1u : 255u;
    if (chain && !amount && !(x && pin_count(mp->pin[mp->top[1] % EDITB_PINH]))) {
        uint32_t t = mp->top[x];
        seed = mp->seed[x][t];
        cfg = mp->rcfg[x][t];
        amount = mp->ramt[x][t];
        ndep = dep;
    }
    MORPH_LOCK();
    morph_ramp(mp, x);
    k = (mp->top[x] + 1u) % MORPH_HIST;
    memcpy(mp->h[x][k], end, P_COUNT);
    memcpy(mp->hx[x][k % XH], end + XW_BASE, NX);
    mp->xv[x] = (uint8_t)(mp->xv[x] < XH ? mp->xv[x] + 1u : XH);
    mp->seed[x][k] = (uint16_t)seed;
    mp->rcfg[x][k] = (uint8_t)cfg;
    mp->ramt[x][k] = (uint8_t)amount;
    mp->rdep[x][k] = (uint8_t)ndep;
    mp->top[x] = (uint8_t)k;
    if (mp->n[x] < MORPH_HIST)
        mp->n[x]++;
    if (x) {
        memset(mp->pin[k % EDITB_PINH], 0, PIN_BYTES);
        mp->bstay = 0;
    }
    morph_build(mp);
    MORPH_UNLOCK();
}
static void morph_roll_cfg(uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg)
{
    morph_roll_from(x, seed, amount, cfg, 0u);
}
static void morph_roll_seed(uint32_t x, uint32_t seed)
{
    morph_roll_from(x, seed, morph_ready()->amount, morph_cfg_of(), 1u);
}

static uint8_t *morph_pins(morph_part_t *mp) { return mp->pin[mp->top[1] % EDITB_PINH]; }
static uint32_t pin_get(const uint8_t *pn, uint32_t wid) { return pn[wid >> 3] >> (wid & 7u) & 1u; }
static uint32_t pin_count(const uint8_t *pn)
{
    uint32_t i, n = 0;
    for (i = 0; i < PIN_BYTES; i++)
        n += (uint32_t)__builtin_popcount(pn[i]);
    return n;
}
static int8_t *morph_bval(morph_part_t *mp, uint32_t wid)
{
    return wid < P_COUNT ? &mp->h[1][mp->top[1]][wid] : &mp->hx[1][mp->top[1] % XH][wid - XW_BASE];
}

static int morph_editable(const morph_part_t *mp, uint32_t wid, int strict)
{
    uint8_t sv = mrc;
    uint32_t k;
    mtag_t g;
    if (wid >= EXT_P_LEN || wid == P_COUNT || (wid > P_COUNT && wid < XW_BASE) || (wid >= XW_BASE + NX))
        return 0;
    if (wid == P_TWTYPE || wid == XW_BASE + X_ROUTE || wid == XW_BASE + X_LINK || wid == XW_BASE + X_SUBOCT || wid == XW_BASE + X_SUBWAVE ||
        wid == XW_BASE + X_CYMODE)
        return 1;
    mrc = (uint8_t)(MC_LIST | (strict ? morph.cfg & (MC_ARP | MC_PIT) : MC_ARP | MC_PIT));
    g = morph_tag(mp->base, wid, 1u);
    mrc = sv;
    k = g.kind;
    if (g.flags & MF_GONE)
        return 0;
    if (k == MK_SLOT)
        return mslot_of(wid) % 3 == 2;
    return k == MK_CONT || k == MK_FADE;
}

static uint32_t morph_b_mode(uint32_t wid)
{
    const morph_part_t *mp = &mph;
    if (!mp->n[0] || mp->fader != 127u || morph_stale(&trk, mp) || wid >= EXT_P_LEN || wid == P_COUNT)
        return 0;
    return morph_editable(mp, wid, 1) ? 1u : 2u;
}
static uint32_t morph_b_say(uint32_t kind, uint32_t wid)
{
    uint16_t k = (uint16_t)(kind << 8 | (kind == 3u ? 0u : wid));
    if (k == mb_said)
        return 0;
    mb_said = k;
    return 1;
}

static void morph_b_stay(morph_part_t *mp)
{
    uint32_t t = mp->top[1], k = (t + 1u) % MORPH_HIST;
    memcpy(mp->h[1][k], mp->h[1][t], P_COUNT);
    if (k % XH != t % XH)
        memcpy(mp->hx[1][k % XH], mp->hx[1][t % XH], NX);
    mp->seed[1][k] = mp->seed[1][t];
    mp->rcfg[1][k] = mp->rcfg[1][t];
    mp->ramt[1][k] = mp->ramt[1][t];
    mp->rdep[1][k] = mp->rdep[1][t];
    if (k % EDITB_PINH != t % EDITB_PINH)
        memcpy(mp->pin[k % EDITB_PINH], mp->pin[t % EDITB_PINH], PIN_BYTES);
    mp->xv[1] = (uint8_t)(mp->xv[1] < XH ? mp->xv[1] + 1u : XH);
    mp->top[1] = (uint8_t)k;
    if (mp->n[1] < MORPH_HIST)
        mp->n[1]++;
    mp->bstay = 1;
}
static int morph_b_set(uint32_t wid, int32_t v)
{
    morph_part_t *mp = &mph;
    const param_desc_t *d = morph_desc(wid);
    MORPH_LOCK();
    if (!mp->bstay)
        morph_b_stay(mp);
    *morph_bval(mp, wid) = (int8_t)clamp(v, d->min, d->max);
    morph_pins(mp)[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    morph_build(mp);
    MORPH_UNLOCK();
    return 0;
}
static int morph_b_can(uint32_t wid)
{
    if (wid >= EXT_P_LEN || wid == P_COUNT || (wid > P_COUNT && wid < XW_BASE))
        return 0;
    if (wid >= XW_BASE) {
        uint32_t k = wid - XW_BASE;
        return !((k >= X_LFO1LVL && k <= X_STRUM) || k == X_CYPIT || (MTX[k].flags & (MF_NEVER | MF_GONE)));
    }
    if (wid == P_MF_CUTOFF || wid == P_MF_RES || wid == P_MF_MODE || wid == P_MF_SLOPE || wid == P_KTRK)
        return 1;
    return wid < P_E0 && !(MT[wid].flags & (MF_NEVER | MF_GONE));
}
static void morph_b_load(morph_part_t *mp, const xb_endb_t *eb)
{
    uint32_t wid;
    uint8_t *pn = morph_pins(mp);
    MORPH_LOCK();
    for (wid = 0; wid < EXT_P_LEN; wid++) {
        int16_t v;
        const param_desc_t *d;
        if (!morph_b_can(wid) || !xb_endb_get(eb, wid, &v))
            continue;
        d = morph_desc(wid);
        *morph_bval(mp, wid) = (int8_t)clamp(v, d->min, d->max);
        pn[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    }
    morph_build(mp);
    MORPH_UNLOCK();
}
static void morph_b_get(xb_endb_t *eb)
{
    int16_t v[EXT_P_LEN];
    uint32_t wid;
    xb_endb_clear(eb);
    morph_ready();
    morph_effective_x(1u, v);
    for (wid = 0; wid < EXT_P_LEN; wid++)
        if (morph_b_can(wid) && v[wid] != trk.p[wid])
            (void)xb_endb_add(eb, wid, v[wid]);
    eb->amt = (uint8_t)(mph.amount + 1u);
}
static uint32_t morph_sig(void)
{
    uint32_t wid, h = 2166136261u;
    {
        morph_part_t *mp = &mph;
        uint32_t e = mp->top[1], v;
        v = mp->n[0] ? (uint32_t)mp->seed[1][e] | (uint32_t)mp->rcfg[1][e] << 16 | (uint32_t)mp->ramt[1][e] << 24 : 0u;
        h = (h ^ v) * 16777619u;
        h = (h ^ (mp->n[0] ? mp->rdep[1][e] : 0u)) * 16777619u;
        h = (h ^ (mp->n[0] ? mp->amount : 0u)) * 16777619u;
        if (!(!mp->n[0])) {
        for (wid = 0; wid < EXT_P_LEN; wid++)
            if (pin_get(morph_pins(mp), wid))
                h = (h ^ (wid | (uint32_t)(uint8_t)*morph_bval(mp, wid) << 8)) * 16777619u;
        }
    }
    return h;
}

static void morph_load_part(const xb_endb_t *eb, uint32_t amount)
{
    morph_part_t *mp = &mph;
    amount = eb && eb->amt ? eb->amt - 1u : amount;
    amount = amount > 100u ? 100u : amount;
    mp->amount = (uint8_t)amount;
    mp->apre = 1;
    if (!mp->n[0])
        mp->n[0] = 1;
    morph_ld = eb && eb->amt ? eb : 0;
    morph_rebase_part();
    morph_ld = 0;
    mp->amount = (uint8_t)amount;
}

static uint32_t morph_new_seed(void)
{
    uint32_t s;
    morph.gen = morph.gen * 1664525u + 1013904223u + fm1_ms;
    s = (morph.gen >> 16) & 0xFFFFu;
    return s ? s : 1u;
}

static uint32_t morph_roll(uint32_t x)
{
    uint32_t seed = morph_new_seed();
    morph_roll_seed(x, seed);
    morph.seed = (uint16_t)seed;
    return seed;
}

static int morph_undo_part(uint32_t x)
{
    morph_part_t *mp;
    x &= 1u;
    mp = morph_ready();
    if (mp->n[x] <= 1u)
        return 0;
    MORPH_LOCK();
    morph_ramp(mp, x);
    mp->top[x] = (uint8_t)((mp->top[x] + MORPH_HIST - 1u) % MORPH_HIST);
    mp->n[x]--;
    if (x) {
        mp->bstay = 0;
        if (EDITB_PINH == 1u)
            memset(mp->pin, 0, sizeof mp->pin);
    }
    if (mp->xv[x] > 1u)
        mp->xv[x]--;
    else
        memcpy(mp->hx[x][mp->top[x] % XH], mp->base + XW_BASE, NX);
    morph_build(mp);
    MORPH_UNLOCK();
    return 1;
}

static int morph_undo(uint32_t x)
{
    return morph_undo_part(x);
}
static void morph_set_fader(uint32_t f)
{
    morph_part_t *mp = morph_ready();
    f = f > 127u ? 127u : f;
    if (f != 127u) {
        mp->bstay = 0;
        mb_said = 0;
    }
    morph_prep(f);
}
static void morph_set_amount(uint32_t a)
{
    morph_ready()->aset = morph_ready()->amount = (uint8_t)(a > 100u ? 100u : a);
}
static void morph_set_cfg(uint32_t bit, uint32_t on)
{
    morph.cfg = (uint8_t)(on ? morph.cfg | bit : morph.cfg & ~bit);
}

enum { MQ_FADER, MQ_AMOUNT, MQ_FREE2, MQ_ROLL, MQ_UNDO, MQ_SMART, MQ_ARP, MQ_PITCH };
#define MQ_N 16u
static uint32_t mq_buf[MQ_N];
static volatile uint8_t mq_w, mq_r;
static volatile uint8_t mq_lost;

static uint32_t morph_fader_of(void) { return mph.fader; }
static uint32_t morph_amount_of(void) { return mph.n[0] ? mph.amount : MORPH_AMOUNT_DEF; }
static uint32_t morph_seed_of(uint32_t e)
{
    const morph_part_t *mp = &mph;
    return mp->n[0] ? mp->seed[e & 1u][mp->top[e & 1u]] : 0u;
}
static uint32_t morph_hist_of(uint32_t e)
{
    const morph_part_t *mp = &mph;
    return mp->n[e & 1u] > 1u ? mp->n[e & 1u] - 1u : 0u;
}

static uint32_t morph_do(uint32_t kind, uint32_t v)
{
    uint32_t r = 0, seed = 0;
    if (kind >= MQ_SMART) {
        morph_set_cfg(kind == MQ_SMART ? MC_WILD : kind == MQ_ARP ? MC_ARP : MC_PIT, kind == MQ_SMART ? !v : v);
        return 0;
    }
    if (kind == MQ_ROLL)
        seed = morph_new_seed();
    switch (kind) {
    case MQ_FADER:
        (void)morph_ready();
        v = v > 127u ? 127u : v;
        if (v != 127u) {
            mph.bstay = 0;
            mb_said = 0;
        }
        morph_prep(v);
        break;
    case MQ_AMOUNT: morph_ready()->aset = morph_ready()->amount = (uint8_t)(v > 100u ? 100u : v); break;
    case MQ_ROLL: morph_roll_seed(v & 1u, seed); break;
    default: r |= (uint32_t)morph_undo_part(v); break;
    }
    if (kind == MQ_ROLL) {
        morph.seed = (uint16_t)seed;
        return seed;
    }
    return r;
}

static void morph_push(uint32_t kind, uint32_t v)
{
    uint32_t w = mq_w, e = kind | v << 16;
    if (w != mq_r && (kind == MQ_FADER || kind == MQ_AMOUNT) && (mq_buf[(w - 1u) % MQ_N] & 0xFFFFu) == kind) {
        mq_buf[(w - 1u) % MQ_N] = e;
        return;
    }
    if ((uint8_t)(w - mq_r) >= MQ_N) {
        mq_lost = 1;
        return;
    }
    mq_buf[w % MQ_N] = e;
    mq_w = (uint8_t)(w + 1u);
}
static uint32_t morph_pop(uint32_t *q)
{
    uint32_t n = 0;
    MORPH_LOCK();
    while (mq_r != mq_w && n < MQ_N) {
        q[n++] = mq_buf[mq_r % MQ_N];
        mq_r = (uint8_t)(mq_r + 1u);
    }
    MORPH_UNLOCK();
    return n;
}

#define MORPH_PACK_PART (8u + 2u * P_COUNT)
#define MORPH_PACK_SIZE (4u + MORPH_PACK_PART)
static uint32_t morph_pack(uint8_t *b)
{
    uint32_t e;
    b[0] = 'M';
    b[1] = 1;
    b[2] = morph.target;
    b[3] = 1;
    {
        morph_part_t *mp = morph_ready();
        uint8_t *q = b + 4u;
        q[0] = mp->fader;
        q[1] = mp->amount;
        for (e = 0; e < 2u; e++) {
            q[2u + 2u * e] = (uint8_t)mp->seed[e][mp->top[e]];
            q[3u + 2u * e] = (uint8_t)(mp->seed[e][mp->top[e]] >> 8);
            memcpy(q + 8u + e * P_COUNT, morph_cur(mp, e), P_COUNT);
            q[6u + e] = mp->rdep[e][mp->top[e]];
        }
    }
    return MORPH_PACK_SIZE;
}
static int morph_unpack(const uint8_t *b, uint32_t n)
{
    uint32_t e;
    if (n < 4u || b[0] != 'M' || b[1] != 1u)
        return 0;
    if (b[3] == 0u)
        return 1;
    if (n < 4u + MORPH_PACK_PART)
        return 0;
    {
        morph_part_t *mp = morph_ready();
        const uint8_t *q = b + 4u;
        morph_rebase_part();
        MORPH_LOCK();
        mp->fader = q[0] > 127u ? 127u : q[0];
        mp->amount = q[1] > 100u ? 100u : q[1];
        for (e = 0; e < 2u; e++) {
            mp->top[e] = 0;
            mp->n[e] = 1;
            mp->xv[e] = 1;
            memcpy(mp->hx[e][0], mp->base + XW_BASE, NX);
            mp->rcfg[e][0] = 0;
            mp->ramt[e][0] = mp->amount;
            mp->seed[e][0] = (uint16_t)(q[2u + 2u * e] | q[3u + 2u * e] << 8);
            mp->rdep[e][0] = q[6u + e] ? q[6u + e] : mp->seed[e][0] ? 1u : 0u;
            memcpy(mp->h[e][0], q + 8u + e * P_COUNT, P_COUNT);
        }
        morph_build(mp);
        MORPH_UNLOCK();
    }
    return 1;
}
