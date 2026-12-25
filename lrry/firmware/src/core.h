/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include <stdint.h>
#include "ext.h"

#ifndef LRRY_NVOICE
#define LRRY_NVOICE 16
#endif
#ifndef LRRY_FX_SENDS
#define LRRY_FX_SENDS 1
#endif
#define NVOICE LRRY_NVOICE
#if NVOICE > 8
typedef uint16_t vmask_t;
#else
typedef uint8_t vmask_t;
#endif
#define NSTEP 64
#define PV_LEN 32
#ifndef LRRY_TEST_MODE
#define LRRY_TEST_MODE 0
#endif
#ifndef LRRY_BENCH
#define LRRY_BENCH 0
#endif
#ifndef LRRY_PIPELINE
#define LRRY_PIPELINE 1
#endif
#if !LRRY_TWOCORE
#undef LRRY_PIPELINE
#define LRRY_PIPELINE 0
#endif
#ifndef LRRY_NOLIMIT
#define LRRY_NOLIMIT 0
#endif
#if defined(LRRY_CORE1_PROBE) && LRRY_CORE1_PROBE
#error "LRRY_CORE1_PROBE (BENCH-B's synthetic core 1 rows) is not in this line: two-core stage 1 brings core 1 (twocore.c)"
#endif
#define HALF_FRAMES 128
#define UP_SLOTS 128u
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#ifndef ACCENT_MAX
#define ACCENT_MAX 24
#endif
#define ACCENT_V0 110
#define ACCENT_V1 127
static inline int32_t accent_lift(uint32_t vel, int32_t envq15)
{
    if (vel <= ACCENT_V0)
        return 0;
    if (vel > ACCENT_V1)
        vel = ACCENT_V1;
    return (envq15 * ACCENT_MAX * (int32_t)(((vel - ACCENT_V0) * 256u + 8u) / (ACCENT_V1 - ACCENT_V0))) >> 15;
}
static inline int32_t accent_dir_mode(int32_t mode) { return 127 - 2 * (mode < 0 ? 0 : mode > 127 ? 127 : mode); }
static inline int32_t accent_dir_type(uint32_t ty) { return (ty == 1u || ty == 5u) ? 127 : ty == 3u ? -127 : 0; }
static inline int32_t accent_dir(int32_t lift, int32_t dir) { return (lift * dir) / 127; }
#ifndef ACCENT_GAIN_Q16
#define ACCENT_GAIN_Q16 92572
#endif
static inline int32_t accent_gain(uint32_t vel)
{
    if (vel <= ACCENT_V0)
        return 0;
    if (vel > ACCENT_V1)
        vel = ACCENT_V1;
    return 65536 + (int32_t)(((int64_t)(ACCENT_GAIN_Q16 - 65536) * (int32_t)(((vel - ACCENT_V0) * 256u + 8u) / (ACCENT_V1 - ACCENT_V0))) >> 8);
}

enum {
    F_INT, F_PCT, F_BIPCT, F_TIME, F_LFOHZ, F_CUTOFF, F_DB, F_SEMI, F_ENUM, F_BPM, F_NOTE,
    F_ONOFF, F_OCT, F_STEPS,
    F_FREE_14, F_FREE_15, F_FREE_16, F_FREE_17, F_FREE_18,
    F_FREE_19, F_FREE_20, F_FREE_21, F_FREE_22,
    F_FILT,
    F_FMODE,
    F_LOCUT,
    F_BMONO,
    F_KTRK,
    F_FREE_23, F_FREE_24, F_FREE_25, F_FREE_26,
    F_TUNEHZ,
    F_DSEMI,
    F_N99,
    F_SAWS, F_SYRAT, F_FMRAT,
    F_PAN,
    F_BUS,
    F_SBUS
};

typedef struct {
    const char *label;
    uint8_t fmt;
    int16_t min, max, def;
    const char *const *names;
    const char *unit;
} param_desc_t;

enum {
    P_LEVEL,
    P_ATK, P_DEC, P_SUS, P_REL,
    P_ED_FLT, P_ED_PIT, P_ED_TIMBRE, P_FREE_8,
    P_LRATE, P_LWAVE, P_LPHASE, P_LFADE,
    P_LD_PIT, P_LD_FLT, P_LD_TIMBRE, P_LD_AMP,
    P_AMODE, P_ARATE, P_AOCT, P_AGATE,
    P_ASWING, P_APROB, P_AHOLD, P_AORDER,
    P_TW_RES, P_DA_DRIVE, P_KTRK, P_TRANS,
    P_SLEN, P_SDIV, P_SSWING, P_SGATE,
    P_FREE_33, P_CHOR, P_DLY, P_REV,
    P_VOICE, P_GLIDE, P_PAN, P_MUTE,
    P_GLMODE, P_PRIO, P_TWTYPE, P_DETUNE,
    P_MF_CUTOFF, P_MF_RES, P_MF_MODE, P_MF_SLOPE,
    P_M1SRC, P_M1DST, P_M1AMT,
    P_M2SRC, P_M2DST, P_M2AMT,
    P_M3SRC, P_M3DST, P_M3AMT,
    P_M4SRC, P_M4DST, P_M4AMT,
    P_M5SRC, P_M5DST, P_M5AMT,
    P_M6SRC, P_M6DST, P_M6AMT,
    P_M7SRC, P_M7DST, P_M7AMT,
    P_M8SRC, P_M8DST, P_M8AMT,
    P_FE_ATK, P_FE_DEC, P_FE_SUS, P_FE_REL,
    P_L2RATE, P_L2WAVE, P_L2PHASE, P_L2FADE,
    P_CHRD, P_VOIC,
    P_L2SYNC, P_L2TRIG, P_L2POL,
    P_ATGT,
    P_SDIR, P_M9SRC, P_M9DST, P_M9AMT,
    P_LSYNC, P_LTRIG, P_LPOL,
    P_SQNT,
    P_SPRD,
    P_DADRY, P_DBDRY, P_DRIFT,      
    P_WARMTH, P_BGUARD,
                                   
    P_BLEND,
    P_ESYNC,
    P_M10SRC, P_M10DST,
    P_M10AMT, P_TW_CUTOFF, P_M12SRC, P_M12DST,
    P_PATCH_LEVEL,
    P_M12AMT,
    P_M11SRC, P_M11DST, P_M11AMT,
    P_FE_FLT, P_FE_TIMBRE,
    P_L2PIT, P_L2FLT, P_L2_TIMBRE,
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_COUNT
};

#define TUNE_MIN 4153
#define TUNE_MAX 4662
#define TUNE_DEF 4400
enum {
    G_BPM, G_SWING, G_CLOCK, G_TUNE,
    G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX,
    G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH,
    G_MIDI, G_SYNC, G_ROUTE, G_INFO,
    G_FREE16, G_NAME, G_FREE18, G_FREE19,
    G_FREE20, G_RLOCUT,
    G_CLRSEQ, G_INITSND,
    G_RTYPE,
    G_PINGSPREAD,
    G_FREE26,
    G_COUNT
};
#define G_BM G_COUNT
#define BM_N 11u
#define BM_DEF 8
static const uint16_t BM_HZ[BM_N] = {40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400};
static uint32_t rsv_word;
#define G_WD (G_COUNT + 5)
#define G_CHS (G_COUNT + 6)
#ifndef AW_DEF
#define AW_DEF 17
#endif
#define WD_DEF 100
#define G_SHPITCH G_FREE26
#define G_SHMOD G_NAME
enum { SHP_UP, SHP_DOWN, SHP_N };
#define G_DMDEP G_SYNC
#define G_DMRATE G_MIDI
#define G_DMODE G_INFO
enum { DMD_DIGITAL, DMD_PING, DMD_N };
#define GP_MIX 0xF0u
#define GP_TPAN 0xF4u
#define FX_CHAIN 255u
#define NFXP 18u
static const uint8_t FXP_ID[NFXP] __attribute__((unused)) = {G_CRATE, G_CDEPTH,
                                     G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR, G_PINGSPREAD, G_DMRATE, G_DMDEP, G_DMIX,
                                     G_RTYPE, G_RSIZE, G_RDAMP, G_RLOCUT, G_SHPITCH, G_SHMOD,
                                     G_BM, G_WD};

#define PL_ED_FX 8u
#define PL_FM1_ATK 61u
#define PL_FM4_LEVEL 80u
#define PL_LN0 83u
#define PL_LN7 90u

#define UF_STEPS 82
#define UF_HP 127
#define UF_KT(k, pc) ((((k) * ((pc) - 60 * 16)) * 785) >> 12)
#define TW_OFF_MAX 36
#define TW_OFF_Q8(st) ((st) < 0 ? -(((-(st)) * 49496 + 128) >> 8) : (((st) * 49496 + 128) >> 8))
#define TW_OFF_STEPS(st) (((st) * 3093 + ((st) < 0 ? -2048 : 2048)) / 4096)
#define TW_STEPS_OFF(d) (((d) * 5423 + ((d) < 0 ? -2048 : 2048)) / 4096)

enum { V_POLY, V_MONO, V_LEGATO, V_UNISON };
typedef struct {
    uint8_t note, vel, gate, active;
    uint8_t stage;
    uint8_t side;
    uint8_t stage2;
    int32_t env;
    int32_t env_out;
    int32_t vg_out;
    int32_t env2;
    int32_t pitch16, pitch_cur;
    int32_t gstep;
    int32_t fine;
    int32_t apitch;
    int32_t again;
    int32_t again1;
    uint32_t age;
    uint8_t lraw;
    uint8_t mvel;
    int16_t mrnd;
} voice_t;

typedef struct {
    uint32_t ph;
    int32_t val;
    int32_t fade;
    uint32_t rnd;
    int16_t prev;
} lfo_t;

enum { MX_LWAVE, MX_L2WAVE, MX_FTYPE, MX_SLOPE, MX_N };
typedef struct {
    uint8_t on;
    uint8_t b[MX_N];
    uint16_t w[MX_N];
} mxf_t;
enum { ATG_O1 = 1u, ATG_O2 = 2u, ATG_NOISE = 4u, ATG_SUB = 8u, ATG_RING = 16u, ATG_ALL = 31u };
typedef struct {
    uint32_t inc;
    int32_t pitch16;
    int32_t amp0, amp1;
    int32_t cutoff;
    int32_t shape;
    int32_t envq15;
    int32_t fine;
    uint32_t amask;
    int32_t adelta;
    int32_t again;
    int32_t acc1;
    int32_t ucn;
    int32_t ucut;
    int32_t vg;
    int32_t vg0;
} vmod_t;

enum { ST_NOTE, ST_TIE, ST_REST };
#define SF_ACCENT 1u
#define SF_SLIDE 2u
#define SF_RATCH_SH 3u
#define SF_RATCH (3u << SF_RATCH_SH)
typedef struct {
    uint8_t note[4];
    uint8_t n;
    uint8_t time;
    uint8_t flags;
    uint8_t vel;
    uint8_t probability;
} step_t;
static uint32_t step_chance(const step_t *s) { return !s->probability ? 100u : s->probability <= 100u ? s->probability : 0u; }
static void step_set_chance(step_t *s, uint32_t chance) { s->probability = (uint8_t)(chance >= 100u ? 0u : chance ? chance : 101u); }
static uint32_t step_ratchet(const step_t *s) { return ((s->flags & SF_RATCH) >> SF_RATCH_SH) + 1u; }
static void step_set_ratchet(step_t *s, uint32_t hits)
{
    s->flags = (uint8_t)((s->flags & ~SF_RATCH) | ((hits < 1u ? 0u : hits > 4u ? 3u : hits - 1u) << SF_RATCH_SH));
}
#define NUDGE_DIV 16
#define SF_NUDGE (4u | 0xE0u)
static int32_t step_nudge(const step_t *s)
{
    uint32_t u = (uint32_t)(s->flags >> 5) | (uint32_t)(s->flags & 4u) << 1;
    return (int32_t)(u ^ 8u) - 8;
}
static void step_set_nudge(step_t *s, int32_t v)
{
    uint32_t u = (uint32_t)(v < -8 ? -8 : v > 7 ? 7 : v) & 15u;
    s->flags = (uint8_t)((s->flags & ~SF_NUDGE) | (u & 7u) << 5 | (u >> 1 & 4u));
}
#define MOTION_MAX 128u
#define MOTION_LOCK 0x80u
#define MOTION_ESC 127u
#define MOTION_ID(e) ((uint32_t)(e)->param & 0x7Fu)
#define MOTION_XFLAG 0x80u
#define MOTION_TRK(e) ((uint32_t)((e)->place >> 6) & 1u)
#define MOTION_STEP(e) ((uint32_t)(e)->place & 63u)
#define MOTION_TID(e) (((uint32_t)(e)->param & 0x7Fu) | ((uint32_t)(e)->place & MOTION_XFLAG))
#define MOTION_PLACE(k, step, tid) ((uint8_t)(((k) << 6) | (step) | ((tid) >= 128u ? MOTION_XFLAG : 0u)))
#define MOTION_PARAM(tid, kind) ((uint8_t)(((tid) & 0x7Fu) | (kind)))
#define MOTION_VBASE 192u
typedef struct { uint8_t place, param; int8_t value; } motion_event_t;
typedef struct { uint8_t count, on, rsv[2]; motion_event_t event[MOTION_MAX]; } motion_store_t;
_Static_assert(sizeof(motion_store_t) == 388u, "motion disk layout (FUN10)");
#define PS_SLOTS 32u

#define NMSLOT 12u
static const uint8_t MSLOT_TAB[NMSLOT][3] = {{P_M1SRC, P_M1DST, P_M1AMT}, {P_M2SRC, P_M2DST, P_M2AMT}, {P_M3SRC, P_M3DST, P_M3AMT}, {P_M4SRC, P_M4DST, P_M4AMT},
                                             {P_M5SRC, P_M5DST, P_M5AMT}, {P_M6SRC, P_M6DST, P_M6AMT}, {P_M7SRC, P_M7DST, P_M7AMT}, {P_M8SRC, P_M8DST, P_M8AMT},
                                             {P_M9SRC, P_M9DST, P_M9AMT}, {P_M10SRC, P_M10DST, P_M10AMT}, {P_M11SRC, P_M11DST, P_M11AMT}, {P_M12SRC, P_M12DST, P_M12AMT}};
#define MSLOT_ID(k) ((uint32_t)MSLOT_TAB[(k)][0])
#define MSLOT_DST(k) ((uint32_t)MSLOT_TAB[(k)][1])
#define MSLOT_AMT(k) ((uint32_t)MSLOT_TAB[(k)][2])
#define MSLOT_F(src, f) ((uint32_t)(src) == (uint32_t)P_M12SRC && (uint32_t)(f) == 2u ? (uint32_t)P_M12AMT : (uint32_t)(src) + (uint32_t)(f))
static inline int mslot_of(uint32_t id)
{
    uint32_t k, f;
    for (k = 0; k < NMSLOT; k++)
        for (f = 0; f < 3u; f++)
            if (MSLOT_TAB[k][f] == id)
                return (int)(k * 3u + f);
    return -1;
}
#define MOD_NK 22u
typedef struct {
    uint8_t on;
    uint8_t e2;
    uint8_t l2;
    uint8_t byp;
    int32_t lfo2;
    int32_t ldep2;
    uint8_t amp;
    uint8_t nv, nk;
    int32_t pit, cut, shp, gain;
    int32_t ldep;
    uint8_t vsrc[NMSLOT], vdst[NMSLOT];
    int8_t vamt[NMSLOT];
    uint8_t kid[MOD_NK];
    int16_t keep[MOD_NK];
} mod_win_t;

typedef struct track {
    _Alignas(16) int16_t p[EXT_P_LEN];    
    uint8_t preset;
    uint8_t user;
    voice_t v[NVOICE];
    union {
        struct {
            uint32_t lfo_ph;
            int32_t lfo_val;
            int32_t lfo_fade;
            uint32_t lfo_rnd;
            int16_t lfo_prev;
        };
        lfo_t lfo1;
    };
    lfo_t lfo2;
    uint8_t held[16];
    uint8_t nheld;
    uint8_t arp_phys;
    uint8_t arp_ph;
    uint32_t arp_pos;
    uint32_t arp_idx;
    uint8_t arp_note;
    uint8_t arp_walk;
    uint8_t arp_ch[3];
    uint8_t atg_note;
    uint8_t atg_vel;
    uint8_t atg_lat;
    uint32_t arp_off;
    step_t step[NSTEP];
    uint32_t seq_pos;
    uint16_t seq_idx;
    uint8_t seq_notes[4];
    uint8_t seq_n;
    uint8_t seq_hold;
    uint8_t slide_glide;
    uint8_t rat_left;
    uint32_t seq_off;
    uint8_t seq_active;
    uint8_t rskip_idx;
    uint8_t rskip_n, rskip[4];
    uint32_t nd_late;
    uint32_t nd_early;
    uint8_t nd_fired;
    uint8_t rh_n, rh_note[4];
    uint8_t rh_start;
    uint8_t rh_ties;
    uint8_t rh_last;
    step_t rh_bak;
    uint8_t mono_stack[8];
    uint8_t nmono;
    uint8_t mono_note;
    uint8_t rr;
    int32_t peak;
    uint8_t tail;
    uint8_t mf;
    int16_t armp, aholdp;
    uint8_t mw, at;
    uint8_t ex_off;
    uint8_t m_vel, m_key, m_vi;
    uint8_t sp_alt;
    int16_t m_rnd;
    int32_t m_env;
    int32_t m_env2;
    mod_win_t mdw;
    mxf_t mxw;
    uint8_t mwon, mwpi;
    uint32_t esk[3], esk2[3];
    uint32_t rngs;
    int32_t m_cycle, f2add, venv;
    uint16_t f2m, cym;
    uint8_t cy;
    uint8_t vrm;
    uint8_t arp_rs;
    uint8_t rsv_sz[1];
} track_t;
_Static_assert(P_FREE_8 == PL_ED_FX && P_M5SRC == PL_FM1_ATK && P_FE_ATK == P_M8AMT + 1 && P_L2FADE == PL_FM4_LEVEL &&
               P_L2SYNC == PL_LN0 && P_M9AMT == PL_LN7 && P_SDIR == 87 && P_M9AMT + 1 == P_LSYNC && P_ESYNC + 3 == P_M10AMT && P_M12AMT + 1 == P_M11SRC && P_M11AMT + 1 == P_FE_FLT && P_M9SRC == 88 && P_M10SRC == 103 && P_M12SRC == 107 && P_M12AMT == 110 && P_M11SRC == 111 && P_L2_TIMBRE + 1 == P_E0 && P_E0 == 119 && P_COUNT == 127,
               "L/RRY: the retired ids (PL_*) and the layout");
_Static_assert(P_LWAVE == P_LRATE + 1 && P_LFADE == P_LRATE + 3 && P_LPOL == P_LSYNC + 2 && P_L2WAVE == P_L2RATE + 1 &&
               P_L2FADE == P_L2RATE + 3 && P_L2POL == P_L2SYNC + 2, "LFO ids in a row");
_Static_assert(sizeof(track_t) % 16u == 0, "track_t: a multiple of 16 bytes (a cheap trk index on the target)");
_Static_assert(P_COUNT < XW_BASE && EXT_P_LEN == 192, "ext.h: the grown p[] (P_COUNT 127, a gap at 127, NX slots)");
_Static_assert(P_COUNT <= MOTION_ESC && XW_BASE == MOTION_ESC + 1u, "no real parameter id is 127 (MOTION_ESC, the reserved extension escape); the slots' wide ids start at 128");
#define LRRY_EXT_TYPES_DONE
#include "ext.h"
#include "up_xb.h"

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t grid;
    uint8_t rec;
    int8_t octave;
    uint32_t tick;
    uint32_t cpu_q8;
    uint32_t master_q12;
    int32_t batt_raw;
    int16_t bm;
    int16_t ms[1];
    int16_t chs;
} song_t;

static track_t trk;
#define HOTG_BSS __attribute__((section(".bss.hotg")))
#define SCRATCH_BSS __attribute__((section(".bss.scr")))
static song_t song HOTG_BSS;
#define CLK_AUTO 3
static uint32_t clock_src(void);
#define CPU_BUDGET_US (HALF_FRAMES * 1000000u / FS)
static volatile uint32_t cpu_sum, cpu_n, cpu_pk, cpu_miss;
#define C0_STK_FILL 0xC0C0C0C0u
#if LRRY_BENCH
static void c0_stack_bounds(uint32_t **b);
#endif
#if LRRY_BENCH
static void bench_open(void);
static void bench_draw(void);
static int bench_input(uint32_t pressed, uint32_t notes);
static uint8_t bench_bopen __attribute__((section(".bench_bss")));
static void bench_con(const char *args);
static void bench_half(void);
static volatile uint8_t bench_tl_on __attribute__((section(".bench_bss")));
#endif

typedef struct {
    int32_t buf[CTL];
    int32_t bufR[CTL];
    int32_t dry[CTL], dryd[CTL];
    int32_t sbuf[CTL];
    uint8_t spread_on;
} part_scr_t;
static part_scr_t pscr;
#define MXF(t) ((t)->mxw)
#define MODW(t) ((t)->mdw)
#define TSEL (&trk)

#define MODS_ARP 1u
#define MODS_SEQ 2u
#define MODS_SENDS 4u
#define MODS_FXGLOB 8u
#define MODS_ALL 15u
static volatile uint8_t mods_off;
#define BY_MULTI (1u << 0)
#define BY_TWIN  (1u << 1)
#define BY_LFO1  (1u << 2)
#define BY_LFO2  (1u << 3)
#define BY_ENV2  (1u << 4)
#define BY_CYC   (1u << 5)
#define BY_DIRTA (1u << 6)
#define BY_DIRTB (1u << 7)
#define BY_SEND  (1u << 10)
#define BY_ALL   0x4FFu
#define BYS_CHO  1u
#define BYS_DLY  2u
#define BYS_REV  4u
#define BYS_MST  8u
#define BYS_ALL  15u
static volatile uint16_t byp_m;
static volatile uint8_t byp_sh;
#define BYP(t, bit) ((MODW(t).byp & (bit)) != 0u)
#define E2Q(t, v) (BYP(t, BY_ENV2) ? 0 : (v)->env2 >> 9)
#define MODK_ARP 1u
#define MODK_SEQ 2u
static volatile uint8_t mods_keep;
#define AM_SEQ_ID 15
enum { SDIR_FWD, SDIR_REV, SDIR_PP, SDIR_RND, SDIR_N };
static inline int32_t arp_mode(const track_t *t)
{
    int32_t m = t->p[P_AMODE];
    return !m || (mods_off & MODS_ARP) || (m == AM_SEQ_ID && (mods_off & MODS_SEQ)) ? 0 : m;
}
static inline int32_t arp_hold(const track_t *t)
{
    int32_t h = t->p[P_AHOLD];
    return h == 1 && t->p[P_AMODE] && !arp_mode(t) ? 0 : h;
}

enum { OS_SNAP, OS_PLAY, OS_N };
static volatile int16_t scale_g, root_g;
static volatile uint8_t scale_gen;
static volatile uint8_t offscale_g;
static int32_t scale_of(const track_t *t) { (void)t; return scale_g; }
static int32_t root_of(const track_t *t) { (void)t; return root_g; }

#define SWING_MAX 100
static inline int32_t track_swing(const track_t *t)
{
    int32_t sw = song.g[G_SWING];
    (void)t;
    return sw < 0 ? 0 : sw > SWING_MAX ? SWING_MAX : sw;
}
static inline uint32_t swing_step_len(const track_t *t, uint32_t base, uint32_t idx)
{
    int32_t sw = track_swing(t) * (int32_t)base / 250;
    return base + (uint32_t)((idx & 1u) ? -sw : sw);
}

#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static volatile uint32_t fm1_ms;
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
