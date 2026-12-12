/* SPDX-License-Identifier: GPL-3.0-only
 * L/RRY phase 4.3a: the stereo voice as firmware code. A port of LRRY/host/lrry_voice.h, lrry_filt2.h and lrry_dsp.h (design: LRRY/release_drafts/LRRY_STEREO_VOICE_DESIGN.md; results:
 * LRRY/RESULTS_STEP1..3.md) into the firmware's style: integers only (no libm, no run-time double: coefficient maths through lrry_tab.h), every product through lrry_mac.h, no divide in the
 * sample loop, one control block of CTL samples (the host rendered 128 at a time: the per-block ramps are now CTL long).
 *
 * What this file is: the KERNEL. It knows lrry_pp_t (the part's values for the block, decoded from track_t.p[] by lrry_param.c), lrry_vc_t (what one voice adds: its pitch and cutoffs) and
 * lrry_vs_t (one voice's state). It reads nothing else of the firmware but dsp.c's amp ramp (vmod_t amp0 / amp1, L/RRY's envelope and velocity and LFO -> AMP, as the voice amp of before took it).
 *
 * NO SHARED PER-VOICE GLOBALS (4.3b, the split by voice 0-3 / 4-7 on two cores): a voice's state is its own lrry_vs_t (an array indexed by part and voice, written only while that voice renders),
 * its scratch is on the stack, the part's lrry_pp_t is READ-ONLY while the voices render, and the tables are const. The COMB's lines are per voice lines of their own (below).
 *
 * Signal path of one voice (the Teensy architecture of the design): sources OSC 1, OSC 2, NOISE, RING (each with its own pan and A/B balance; SUPER is a stereo source) -> bus A / bus B
 * (+ the SUB LAYER, mono, with SUB PAN, into bus A) -> filter A (SVF 12 / 24 dB, L/RRY's MODE blend LP .. BP .. HP) and filter B (SVF, LADDER, COMB), each with its own pan, series or parallel -> dirt A and dirt B
 * (SOFT HARD FOLD FUZZ CRUSH), each with drive, pan and level, series or parallel -> the amp ramp (L/RRY's) -> the voice gain (24000 / 32768, the host's level plan item 2).
 * PANS (phase 50, owner): a MONO source (SAW TRI SINE PULSE SYNC FM FOLD, NOISE, RING, SUB, SUPER with SPREAD 0 or one saw) has the constant power law (lt_pan_lr: unity at the centre, 1.414 on the
 * panned side). The SUPER with SPREAD and more than one saw is BALANCED: pan right attenuates the LEFT only, the far gain is the mono law's far side, 0 at +-63. The four STAGES (filter A, filter B,
 * dirt A, dirt B: their L and R have their own states) have a LOUDNESS-KEEPING BALANCE (lrry_pan_set, owner 2026-12-09; a fold 2026-11-21 .. 12-09): the far channel down, the near one up to +3 dB, the
 * centre is exact identity. The output MID / SIDE stage is removed.
 * Differences from the host voice, all deliberate: (0) 32-bit (4.3c): every product is a 32-bit multiply-high behind lrry_mac.h's one macro, the filters are the host's variant 4 (Q31 coefficients, Q26 states), the 64-bit filter path is gone; (1) the envelope is L/RRY's (the host had its own); (2) the filters' RES and the levels are the table steps of the parameters (lrry_param.c);
 * (3) the SYNC correction of the slave's reset (host SYNC_CORR, off by default there) is not ported; (4) every SUPER oscillator has its own phases (the host shared one set of seven between the
 * two oscillators: a bug when both are SUPER, found while porting; the host file is untouched); (5) the filters' and dirt units' LEVEL is fixed at unity for filter A and B (no slot, ext.h);
 * (6) the COMB's lines are 16-bit (Q14) in their own memory and 402 samples long (lowest note 110 Hz, lower notes sound an octave up), the host's were 32-bit and 2048 long. */
#ifndef LRRY_VOICE_C
#define LRRY_VOICE_C
#include "lrry_tab.h"

enum { LM_SAW, LM_TRI, LM_SINE, LM_PULSE, LM_SYNC, LM_SUPER, LM_FM, LM_FOLD, LM_N };   /* the host's M_*: the numbers are stored (X_O1MODEL) */
enum { LS_O1, LS_O2, LS_NOISE, LS_RING, LS_N };
enum { LF_LP, LF_BP, LF_HP, LF_NOTCH };   /* the SVF modes of filter B (TYPE LP BP HP NOTCH). Filter A's MODE is not one of them: it is L/RRY's blend 0..127 (lrry_fa_weights) */
enum { LB_OFF, LB_SVF, LB_LADDER, LB_COMB };
enum { LD_OFF, LD_SOFT, LD_HARD, LD_FOLD, LD_FUZZ, LD_CRUSH };
#define LRRY_SUPMAX 7

/* LAYOUT (X_ROUTE, owner 2026-11-22): the steps of each layout, {op, buffer, source buffer} until 0. Buffers: 0 bus A, 1 bus B, 2 and 3 the lanes fed by A + B (lrry_voice passes 3 to 5).
 * The order is the stored value: params.c N_LAYOUT */
enum { LO_END, LO_FA, LO_FB, LO_DA, LO_DB, LO_ADD, LO_SET, LO_HALF, LO_THIRD };
enum { LY_DRIVEIN, LY_SANDWICH, LY_CROSS, LY_LANES, LY_FLTDIRT, LY_CHAIN, LY_3P1, LY_3FLT, LY_FOUR, LRRY_NLAYOUT };
static const uint8_t LRRY_LAYOUT[LRRY_NLAYOUT][34] = {
    [LY_DRIVEIN]  = {LO_DA, 0, 0, LO_FA, 0, 0, LO_DB, 1, 1, LO_FB, 1, 1},                                  /* A: DIRT A, filter A | B: DIRT B, filter B */
    [LY_SANDWICH] = {LO_DA, 0, 0, LO_FA, 0, 0, LO_ADD, 1, 0, LO_FB, 1, 1, LO_DB, 1, 1},                    /* A: DIRT A, filter A; + B; filter B, DIRT B */
    [LY_CROSS]    = {LO_DA, 0, 0, LO_FA, 0, 0, LO_FB, 1, 1, LO_DB, 1, 1},                                  /* A: DIRT A, filter A | B: filter B, DIRT B */
    [LY_LANES]    = {LO_FA, 0, 0, LO_DA, 0, 0, LO_FB, 1, 1, LO_DB, 1, 1},                                  /* A: filter A, DIRT A | B: filter B, DIRT B */
    [LY_FLTDIRT]  = {LO_FA, 0, 0, LO_FB, 1, 1, LO_ADD, 0, 1, LO_DA, 0, 0, LO_DB, 0, 0},                    /* filter A | filter B; sum; DIRT A, DIRT B */
    [LY_CHAIN]    = {LO_FA, 0, 0, LO_ADD, 1, 0, LO_FB, 1, 1, LO_DA, 1, 1, LO_DB, 1, 1},                    /* filter A; + B; filter B, DIRT A, DIRT B */
    [LY_3P1]      = {LO_SET, 2, 0, LO_ADD, 2, 1, LO_FA, 0, 0, LO_DA, 2, 2, LO_FB, 2, 2,
                     LO_ADD, 0, 2, LO_HALF, 0, 0, LO_DB, 0, 0},                                              /* A: filter A | A + B: DIRT A, filter B; sum / 2; DIRT B (owner 2026-12-01: "DIRT units ... really shouldn't" skip both filters: DIRT A's lane went straight to the sum) */
    [LY_3FLT]     = {LO_SET, 2, 0, LO_ADD, 2, 1, LO_DA, 0, 0, LO_DB, 1, 1, LO_FA, 2, 2,
                     LO_ADD, 2, 0, LO_ADD, 2, 1, LO_HALF, 2, 2, LO_FB, 2, 2},                                /* DIRT A | DIRT B | filter A on A + B; sum / 2; filter B */
    [LY_FOUR]     = {LO_SET, 2, 0, LO_ADD, 2, 1, LO_SET, 3, 2, LO_DA, 2, 2, LO_FA, 2, 2, LO_DB, 3, 3, LO_FB, 3, 3,
                     LO_SET, 0, 2, LO_ADD, 0, 3, LO_HALF, 0, 0},                                             /* A + B: DIRT A, filter A | A + B: DIRT B, filter B; sum / 2 (owner 2026-12-01: the two DIRT lanes went straight to the sum, past both filters) */
};
static const uint8_t LRRY_LAYOUT_OUT[LRRY_NLAYOUT] = {4, 1, 4, 4, 0, 1, 0, 2, 0};   /* the buffer pass 6 reads; 4: bus A + bus B */

/* the COMB's line memory: per voice and channel a line of its own (lrry_comb_mem), Q14 samples */
#ifndef LRRY_COMB_LEN
#define LRRY_COMB_LEN 268u      /* samples a line (6.1 ms, the COMB's lowest pitch ~164 Hz): the length 12 voices had; 2026-11-12, 16 voices: fixed */
#endif
#define LRRY_COMB_SHIFT 9               /* a line holds the Q23 sample >> 9: +-2 FS fits 16 bits (-84 dB steps; the owner may want the 32-bit lines: RAM) */
static union {                                         /* the COMB lines of the part's voices: per voice and channel LRRY_COMB_LEN samples, Q14 (the zeroed pool: main.c fm1_cstart clears it) */
    uint64_t align;
    int16_t s[NVOICE * 2u * LRRY_COMB_LEN];
} lrry_comb_mem __attribute__((section(".pool")));
#define LRRY_COMB_LINE(vi, ch) (lrry_comb_mem.s + (((uint32_t)(vi) * 2u + (uint32_t)(ch)) * LRRY_COMB_LEN))

/* ------------------------------------------------------------------------------ gains (the host's level plan, as constants) */
static const int32_t LRRY_MGQ[8] = {Q28C(1.00), Q28C(0.97), Q28C(0.79), Q28C(0.57), Q28C(1.01), Q28C(1.0), Q28C(1.10), Q28C(1.27)};   /* SAW TRI SINE PULSE SYNC SUPER FM FOLD */
#define LRRY_NGQ Q28C(0.97)             /* noise */
#define LRRY_SGQ Q28C(0.79)             /* SUB (a sine; the other waves are the same peak) */
#define LRRY_RGQ Q28C(1.33)             /* ring modulation */
#define LRRY_VGQ Q28C(0.7324)           /* 24000 / 32768: L/RRY's voice scale */
#define LRRY_ONE Q28C(1.0)

/* ------------------------------------------------------------------------------ types */
typedef struct { int32_t g; int32_t side; int32_t c; } lrry_pan_t;        /* a stereo pan: side 0 identity, +1 (right) L' = g L, R' = R + c L; -1 (left) R' = g R, L' = L + c R; g = cos, c = sin of |pan| x 90 deg, Q28 */
typedef struct { int32_t a1, a2, a3, k; } lrry_svfc_t;      /* the SVF: a1 a2 a3 Q31, k (damping) Q30 */
typedef struct { int32_t G, k; } lrry_ladc_t;                /* the LADDER: G = g / (1 + g) Q31, feedback k Q29 (4 = self oscillation) */
typedef struct { int32_t ic1, ic2; } lrry_svfs_t;            /* SVF state, Q26 (the LADDER's four stages and y4, the COMB's one-pole: Q26 too; the signal is Q23) */

/* the part's values for one block (lrry_param.c fills it; read only while the voices render). Q formats in the comments */
#define LRRY_NPAN 9                                    /* the pans that slew: OSC 1, OSC 2, NOISE, RING (LS_*), SUB, MULTI FILTER, TWIN FILTER, DIRT A, DIRT B */
typedef struct {
    uint8_t model[2];
    int8_t coarse[2], fine[2];                          /* semitones, cents */
    int32_t tg[LS_N][2][2];                             /* target gain of the mono sources [source][bus A/B][L/R]: pan gain x level x balance, Q28 */
    int32_t lvq[2][2];                                  /* the SUPER oscillator's: level x balance [osc][bus], Q28 (voice.c's cost reads it) */
    int32_t tg_off[LS_N][2][2];                         /* the same with no filter running (the host's rule: bus A only, balance 1): used while neither filter runs for the voice */
    int32_t lvq_off[2][2];
    int32_t lvp[2][2][2], lvp_off[2][2][2];             /* phase 50: lvq x the SUPER's pan [osc][bus][L/R] (the saws' SPREAD is inside the saws; the pan: the mono law at SPREAD 0 or one saw, else the balance) */
    uint32_t pw[2];                                     /* PULSE width, Q32 */
    uint32_t ratio[2];                                  /* SYNC / FM ratio, Q16 */
    int64_t fmidx[2];                                   /* FM index in phase units a radian (2^32 / 2 pi) */
    int32_t fold[2];                                    /* FOLD amount, Q24 */
    uint8_t sup_n[2];
    uint32_t sup_mul[2][LRRY_SUPMAX];                   /* the detune factor of saw k, Q28 */
    int32_t sup_pl[2][LRRY_SUPMAX], sup_pr[2][LRRY_SUPMAX];   /* its pan gains, Q28 */
    int32_t sub_g;                                      /* SUB LAYER level, Q28 (0: not run) */
    int32_t sub_tg[2];                                  /* SUB PAN: the mono law's gains L / R, Q28; LRRY_ONE both at the centre (then no gain is applied at all) */
    int32_t sub_c;                                      /* SUB BUS's share on bus C, the clean bus (owner 2026-12-02): it joins after the LAYOUT, no filter, no DIRT; Q28, 0 = none */
    int32_t sub_ab[2];                                  /* SUB BAL (owner 2026-11-23): the SUB's gains into bus A and bus B, Q28, the sources' law; LRRY_ONE, 0 = bus A only (the SUB before: the same bits) */
    uint8_t nz_type;                                    /* NOISE TYPE 0..2: WHITE PINK BROWN (X_NZTYPE; L/RRY's COLR 0 / 64 / 127 as three choices) */
    uint8_t sub_wave;                                   /* SUB WAVE 0..3: SINE TRIANGLE SQUARE PULSE (L/RRY's four) */
    uint8_t sub_shift;                                  /* the octaves below the note: 0, 1, 2 */
    uint8_t fa_mode, fa_p24, fa_always;                 /* filter A: MODE 0..127 (L/RRY's blend: 0 LP, 64 BP, 127 HP), 24 dB, 1 = runs whatever the cutoff (lrry_param.c: MODE not LP at the open end) */
    int32_t fa_res;                                     /* RES 0..127 */
    uint8_t fb_kind, fb_mode;                           /* LB_*, and F_* of the SVF */
    int32_t fb_res;                                     /* RES 0..127 (SVF, LADDER) */
    int32_t fb_comb_fb, comb_damp;                      /* COMB feedback (Q31, +-0.95) and damping (Q31) */
    uint8_t f_serial, layout;                          /* f_serial: the sources' BALANCE law of a layout where bus B joins bus A before filter B (SANDWICH, CHAIN); layout: LAYOUT 0..8 (X_ROUTE) */
    lrry_pan_t pa, pb, pd[2];
    lrry_pan_t pa0, pb0, pd0[2];                        /* phase 56: the stage pans of the last decoded block: each one ramps from it over the block, sample by sample (lrry_pr_t) */
    uint8_t d_type[2], d_bits[2];
    int32_t d_drive[2];                                 /* Q24 gain */
    int32_t d_lvl[2];                                   /* Q28 */
    int32_t d_dry[2], d_dry0[2];                        /* DIRT A / B DRY (owner 2026-11-25; 2026-12-02 a true dry / wet): the unit's clean input crossfaded with its dirt (its PAN moves the dirt only), Q28; the block before's, the ramp */
    int32_t d_drive0[2], d_lvl0[2];                     /* (2026-11-12, "nothing crackles") the block before's drive and level: d_ramp set, the unit ramps from them sample by sample (a matrix / ENV 2 route on DIRT LEVEL or DRIVE stepped once a block: a zipper) */
    uint8_t d_ramp;                                     /* 0: drive and level held still (the same bits as before the ramp); voice.c clears it when the decode is cached */
    uint8_t any_dirt;
    uint8_t bguard;                                      /* BASS GUARD (P_BGUARD, owner 2026-12-02): 1 = the bass makeup after a TWIN LADDER, a negative TWIN COMB and DIRT FOLD (LK_BK) */
    struct { int32_t identity; } ms;                    /* RETIRED (phase 50: the output MID / SIDE stage is removed): always 1; only voice.c's cost (the allocation job's file) still reads it */
    int32_t pan_now[LRRY_NPAN];                         /* pan slew (owner 2026-11-12: pan jumps never click): every pan's Q15 value as played, kept across decodes (lrry_param.c lrry_pan_slew) */
    uint8_t pan_live, pan_moving;                       /* pan_now holds values / one of them has not reached its target yet (voice.c: the decode is not skipped while one moves) */
} lrry_pp_t;

/* what one voice brings to the block */
typedef struct {
    uint32_t inc[2], incs;                              /* the oscillators' and the sub's phase increments (Q32 of a cycle a sample) */
    int32_t pos_a, pos_b;                               /* the cutoffs as table positions (lt_g), -1: the filter does not run */
    int32_t uc;                                         /* filter A's effective cutoff, Q8 dial steps 0 .. UF_TOP (the kill zones of the MODE blend) */
    int32_t comb_d;                                     /* the COMB's delay in samples, 0 when B is not a COMB */
    int32_t comb_f;                                     /* (owner 2026-11-23: a moving tuning clicked) the delay's fraction, 0..255: the delay is comb_d - comb_f / 256 samples, read between two cells; 0: the old read, bit for bit */
    uint32_t vi;                                        /* the voice (the COMB's lines) */
    uint8_t amask;                                      /* ARP TARGET (fault 4, 2026-11-18; NOISE, SUB, RING 2026-11-22): the unit that follows the arp, core.h ATG_* (OSC 1 / OSC 2: its pitch in inc[k]; SUB: in incs); 0: every unit on the key, no gain applied */
    int32_t ag;                                         /* .. the followed unit's gate, Q15 (voice.c atg_voice: the step's velocity, 0 in a rest, ~3 ms slew); read only where amask has a bit */
} lrry_vc_t;

#define LK_NINV (2 + 2 + 2 * LRRY_SUPMAX + 1)           /* inv memo slots: master 0..1, slave 2..3, SUPER saws 4 + 7 s + k, SUB 18 */
/* one voice's state */
typedef struct {
    uint32_t ph[2], ph2[2], sub_ph, sup_ph[2][LRRY_SUPMAX], nst;
    int32_t nz_b[4];                                    /* PINK: the three poles, BROWN: the integrator (s[4..7]) */
    lrry_svfs_t fa1[2], fa2[2], fb[2];                  /* [channel] */
    int16_t faw[3];                                     /* filter A's output weights of the last block (Q10: x, band-pass, low-pass), L/RRY's ufw: the ramp starts from them */
    uint8_t fa_t;                                       /* filter A: 0 from rest (no ramp), 1 ran 12 dB, 2 ran 24 dB last block (L/RRY's uft; 0 again while filter A is bypassed) */
    int32_t lad[2][4], lad_y[2];
    int32_t comb_lp[2];
    int32_t comb_fb;                                    /* (fault 7, 2026-11-18) the COMB feedback of the block before (Q31): a TWIN RES jump glides over the block, sample by sample; comb_fb_ok 0: a new note, at the target */
    uint8_t comb_fb_ok;
    uint32_t comb_w;
    uint8_t comb_on;
    uint8_t fb_k;                                       /* (2026-11-20) filter B's TYPE family that ran last (LB_* + 1; 0: none yet): B coming back as another family starts from rest */
    int32_t gprev[LS_N][2][2];                          /* last block's source gains: the per-sample ramp (no zipper; phase 56: a SUPER oscillator's are its level x balance x pan, lvq, ramped the same way) */
    int32_t sub_gp[2];                                  /* the SUB's last pan gains (its ramp); sub_gp_ok 0: a new note, the first block starts at the target (the sub never faded in) */
    uint8_t sub_gp_ok;
    int32_t sub_lv;                                     /* (fault 6, 2026-11-18) the SUB's level of the block before, Q28: a level change (a matrix route lifting SUB LEVEL from 0) glides over the block, sample by sample */
    int32_t dcb[2][4];                                  /* (crackle round 2026-11-19) each DIRT unit's DC blocker: L's level, L's remainder, R's level, R's remainder; 0 while the unit is off */
    int32_t dry[2][CTL];                                /* DIRT DRY (owner 2026-11-25): the clean input of the DIRT unit being run, kept to add back after it. Here, not on the stack: on the
                                                         * stack it took core 1's stack 20 B past its limit (bench 1125: 4,116 B, core 1 stopped) */
    int32_t bk[2];                                      /* BASS GUARD (2026-12-02): filter B's (LADDER, COMB) bass makeup, its one-pole L and R; 0 while not run */
    int32_t dfo[2][8];                                  /* (owner 2026-11-21) each DIRT unit's anti-aliased FOLD (lrry_fold_aa): L's last input and its integral, R's the same, [4] 1 once they hold a sample; 0 while off */
    uint32_t ik[LK_NINV];                               /* PHASE62: a memo of lt_inv56 (the p / inc reciprocals: the master's, the slave's, each SUPER saw's, the SUB's): the argument it was made for and the result. A pure function of its argument, so */
    uint64_t iv[LK_NINV];                               /* a hit is the same bits; most blocks have the same steps as the block before. Last in the struct: tests/lrry_kern_equiv_test.c compares the state before it */
    struct { int32_t kp, kk; lrry_svfc_t c; } mfa, mfb; /* voice-cheaper 2: a memo of the filters' coefficients (a pure function of the cutoff position and the damping: a hit is the same bits). kk 0 = empty (the damping is never 0: lt_k >= 0.05, ladder: res + 1) */
    struct { int32_t kp, kk; lrry_ladc_t c; } mlad;
#if defined(LRRY_BENCH) && LRRY_BENCH
#endif
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
    uint16_t m_age, m_last;                             /* MEASURED COST (owner 2026-11-26: "measured cost"; voice.c LRRY_VCALL): the renders since the note, the last render's time (ticks, 24 a us) */
    uint32_t m_ema;                                     /* .. the settled render time (from render LRRY_M_SETTLE on), ticks x 16, a running mean over about 8 blocks; 0 = none yet */
    uint8_t m_core, m_pad[3];                           /* .. the core that rendered it last */
#endif
#if defined(LRRY_BENCH) && LRRY_BENCH
    uint16_t b_fm, b_im;                                /* (bench probe 2026-11-26: filter-coefficient and reciprocal memo misses this block, console `bench vage`) */
    uint32_t b_ts[4];                                   /* (bench probe: when passes 1, 2, 3-5 and 6 started, lrry_voice LRRY_VST) */
#endif
} lrry_vs_t;
#if defined(LRRY_BENCH) && LRRY_BENCH
#define LRRY_VP_MISS(V, f) ((V)->f++)
#else
#define LRRY_VP_MISS(V, f) ((void)0)
#endif
/* (bench probe 2026-11-26, owner "yes, build a filter probe": #27 MOTH FUNERAL's note-start burst on the unit, not on the Mac: filter A of the first voice that starts
 * from rest after "fprobe" (bench.c), its first 16 blocks: cutoff, damping, coefficients, the start / fade flags, the level in and out, the states after) */
#if !defined(LRRY_FPROBE) && defined(LRRY_BENCH) && LRRY_BENCH
#define LRRY_FPROBE 1
#endif
#if defined(LRRY_FPROBE) && LRRY_FPROBE
typedef struct { int32_t pos, kk, a1, a2, a3, ck, t0, fax, flp, frun2, inmx, outmx, ic1, ic2, jc1, jc2; } lrry_fp_t;
lrry_fp_t lrry_fp[16];
volatile uint32_t lrry_fp_n, lrry_fp_arm;
const void *volatile lrry_fp_v;
#endif
#if defined(LRRY_BENCH) && LRRY_BENCH && defined(LRRY_TWOCORE) && LRRY_TWOCORE
#define LRRY_VST(V, k) ((V)->b_ts[k] = TC_TICKS())       /* (bench probe 2026-11-26: the moment each pass of the render starts, voice.c LRRY_VCALL turns them into the passes' times) */
#else
#define LRRY_VST(V, k) ((void)0)
#endif

/* ------------------------------------------------------------------------------ the kernels */
/* the balance's far gain: the mono law's far side (lt_pan_lr), exactly 0 at the stored +-63 (LRRY_PAN_Q15 gives +32767 / -32768: the table's last interval does not end at 0 for +32767) */
static inline int32_t lrry_pan_far(int32_t pan_q15)
{
    int32_t gl, gr;
    if (pan_q15 >= 32767 || pan_q15 <= -32767)
        return 0;
    lt_pan_lr(pan_q15, &gl, &gr);
    return pan_q15 > 0 ? gl : gr;
}
/* a MONO source's pan law (lt_pan_lr) with the far side exactly 0 at the stored +-63 too (the table gave about -89 dB at +63, its last interval; the host's law is 0 there) */
static inline void lrry_pan_mono(int32_t pan_q15, int32_t *gl, int32_t *gr)
{
    lt_pan_lr(pan_q15, gl, gr);
    if (pan_q15 >= 32767)
        *gl = 0;
    else if (pan_q15 <= -32767)
        *gr = 0;
}
/* (owner 2026-12-09: "Loudness-keeping", after listening to reports/pan balance samples) A STAGE pan (MULTI FILTER, TWIN FILTER, DIRT A, DIRT B) is a LOUDNESS-KEEPING BALANCE:
 * the sources' pan law (lrry_pan_mono: unity at the centre, the far side 0 at +-63, the near side up to 1.414 = +3 dB). Panned right the LEFT channel goes down and the RIGHT one up
 * (left: the mirror); nothing moves from one channel to the other, so the stereo picture a source made before the stage (an oscillator's moving pan) is kept, and a panned stage keeps
 * the sound about as loud as at the centre. Centre: identity, exact. g: the far side's gain, c: the near side's. From 2026-11-21 to 2026-12-09 it was a fold (the far channel moved into
 * the near one): every sound stayed but a panned stage pulled the whole picture to its side. Known with a balance: two stages in SERIES panned hard opposite ways leave nothing (DUST BOWL,
 * 2026-11-21; MORPH's pan rule, morph.c morph_pan_open, keeps a roll from it). */
static inline void lrry_pan_set(lrry_pan_t *p, int32_t pan_q15)
{
    int32_t gl, gr;
    p->side = pan_q15 > 0 ? 1 : pan_q15 < 0 ? -1 : 0;
    if (!p->side) {
        p->g = p->c = LRRY_ONE;
        return;
    }
    lrry_pan_mono(pan_q15, &gl, &gr);
    p->g = pan_q15 > 0 ? gl : gr;                       /* the far side */
    p->c = pan_q15 > 0 ? gr : gl;                       /* the near side */
}
/* L/RRY phase 56 (owner, test2: crackle in the stereo field on the arp): a stage pan (MULTI FILTER, TWIN FILTER, DIRT A, DIRT B) the matrix, a DEST card or CYCLE moves was a gain step once a block
 * (32 samples), a zipper; an envelope route with a fast attack made a step on every note, on the release tails of the notes before it too. Now it ramps from the last block's to this block's over
 * the block, sample by sample, as the sources' gains do (g0 << CTL_LOG2 plus the step each sample). A pan that did not move is applied as one fixed balance (lrry_pan_pass); while one moves,
 * a side whose gain is 1.0 at both ends is left untouched (exact) */
typedef struct { int64_t acc[4]; int32_t step[4]; uint8_t on[4], moving; } lrry_pr_t;   /* the 2 x 2 matrix ll lr rl rr (L' = ll L + lr R, R' = rl L + rr R), each ramped */
static inline void lrry_pan_mat(const lrry_pan_t *p, int32_t m[4])
{
    m[0] = m[3] = LRRY_ONE, m[1] = m[2] = 0;
    if (p->side > 0)
        m[0] = p->g, m[3] = p->c;                      /* (the balance: the far side g, the near side c, no cross entries) */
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
        r->on[k] = a[k] != b[k] || (k == 0u || k == 3u ? a[k] != LRRY_ONE : a[k] != 0);   /* (an entry at identity at both ends is left out: exact) */
        r->acc[k] = (int64_t)a[k] << CTL_LOG2;
        r->step[k] = b[k] - a[k];
    }
}

/* SVF coefficients (the host's variant 4, LRRY/PREC_32_vs_64.md) from the cutoff position and the damping k (Q28, as lt_k gives it): a1 = 1 / (1 + g (g + k)), a2 = g a1, a3 = g a2, all in Q31
 * (1.0 clamps to 2^31 - 1), k in Q30 (2.0 clamps). The coefficient maths runs once a block and is 64-bit; the table g is Q28. The tick below is 32-bit multiply-high with the states in Q26 (3 more
 * fractional bits than the signal: the product's cut-off lands on an 8 times finer step than Q23, the reason this form is as clean as the old 64-bit kernel or cleaner). */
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
static inline int32_t lrry_svf_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int mode)   /* Q26 x Q31 -> high word -> Q25, x2 -> Q26 */
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2, out;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lt_clamp32(2 * (int64_t)v1 - s->ic1, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);   /* +-8 FS */
    s->ic2 = lt_clamp32(2 * (int64_t)v2 - s->ic2, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    switch (mode) {
    case LF_BP: out = v1; break;
    case LF_HP: out = x - LRRY_MULH(v1, c->k) * 4 - v2; break;
    case LF_NOTCH: out = x - LRRY_MULH(v1, c->k) * 4; break;
    default: out = v2;
    }
    return out >> 3;
}
/* FILTER A's MODE, L/RRY's blend (voice.c uf_run, 0.2.9, ported with the same numbers). md 0..127: 0 low-pass, 64 band-pass, 127 high-pass and every blend between. Output = cx x + cb band-pass + cl low-pass (Q10,
 * the SVF's own three outputs: x the input, band-pass = k v1 (unity at the cutoff), low-pass v2; the high-pass is x - band-pass - low-pass, which is cx 1, cb -1, cl -1). The KILL ZONES: within the last 4 dial steps
 * at an end the share that end closes fades to 0 (the low-pass and band-pass shares towards the bottom, the high-pass and band-pass ones towards the top), so a filter fully closed is silent. uc: the effective
 * cutoff, Q8 dial steps. Worked out once a block and ramped over it from the last block's (lrry_voice) */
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
/* one stage of filter A: the SVF's state update as lrry_svf_tick's, the output the weighted sum (Q10 weights; lp: the steady low-pass, its output is the low-pass itself, bit for bit what the filter was before the blend) */
static inline int32_t lrry_fa_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int lp, int32_t wx, int32_t wb, int32_t wl)
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lt_clamp32(2 * (int64_t)v1 - s->ic1, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    s->ic2 = lt_clamp32(2 * (int64_t)v2 - s->ic2, -8 * 8 * LRRY_FS, 8 * 8 * LRRY_FS);
    if (lp)
        return v2 >> 3;
    return (int32_t)(((int64_t)wx * x + (int64_t)wb * (LRRY_MULH(v1, c->k) * 4) + (int64_t)wl * v2) >> 10) >> 3;   /* (a 64-bit sum: exact at the weights' pure points, 1024 = 1.0) */
}
static inline void lrry_lad_coef(lrry_ladc_t *c, int32_t pos_q8, int32_t res)
{
    uint32_t g = lt_g(pos_q8);
    c->G = (int32_t)lrry_q31(((uint64_t)g * lt_recip31((1u << 28) + g)) >> 28);   /* g / (1 + g), Q31 */
    c->k = res * 16401408;                              /* 4 x 0.97 x res / 127, Q29: 4 x 0.97 x 2^29 / 127 = 16401408.2 (127 x that is under 2^31) */
}
static inline int32_t lrry_lad_tick(const lrry_ladc_t *c, int32_t *st, int32_t *y4, int32_t in)   /* stages and y4 in Q26 */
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
/* COMB: a feedback delay of D samples damped by a one-pole in the loop, 16-bit Q14 lines (LRRY_COMB_SHIFT) */
static inline int32_t lrry_comb_tick(const lrry_pp_t *P, int16_t *line, int32_t *lp, uint32_t w, uint32_t D, int32_t in)
{
    uint32_t rd = w >= D ? w - D : w + LRRY_COMB_LEN - D;
    int32_t d = (int32_t)line[rd] * (1 << (LRRY_COMB_SHIFT + 3)), out;      /* the line's sample as Q26 (the loop's one-pole state is Q26: the host's variant 4) */
    *lp += LRRY_MULH(d - *lp, P->comb_damp) * 2;
    out = lt_clamp32((int64_t)in + (LRRY_MULH(*lp, P->fb_comb_fb) >> 2), -2 * LRRY_FS, 2 * LRRY_FS);
    line[w] = (int16_t)lt_clamp32(out >> LRRY_COMB_SHIFT, -32768, 32767);
    return lt_softclip(out);
}

/* voice-cheaper 2: the COMB tick with the damping and the feedback in registers (P-> was read through a pointer every sample) and the read / write cells handed in */
#define LK_COMB_INL static inline __attribute__((always_inline))
/* (2026-11-27, owner "more voices", exact) the sum in 32 bits with one clamp, as lk_stc: the feedback term x = MULH(lp, fbk) >> 2 is at most 2^24 in size (the line's sample d is at most
 * 2^27, the damping 0.3 moves lp toward d and overshoots it by at most 1, so |lp| <= 2^27 + 1; |fbk| < 2^31), so an input beyond +-(2^25 + 2) gives a sum beyond +-(2^24 + 1) and the clamp's end
 * whatever x is, and the input clamped to +-(2^25 + 2) gives that same end: the old 64-bit sum and its clamp had the same result. The line's cell then needs only its top limit: out is
 * within +-2^24, so out >> 9 is within -32768 .. 32768. Same output bit for bit (hash over the 128 patches) */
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

/* BASS GUARD (owner 2026-12-02: "fix it and make it switchable, like ... the sequential has"; the measure: tests/bassthru_test.c). A resonant LADDER thins the bass as a classic ladder does
 * (its feedback cancels the pass band: 1 / (1 + k), -14 dB at full RES), a negative COMB the same (1 / (1 + |fb|) at DC), and DIRT FOLD folds the fundamental away. The makeup:
 *   LADDER        what the ladder took out of its input, low-passed (a one-pole at a quarter of the cutoff, at most LK_BK_A about 150 Hz), added back: its low band is the input's again.
 *                 This also brings back what a ringing ladder loses in its own soft clip (at a high cutoff and RES the loss is up to -21 dB, more than the 1 / (1 + k)). RES 0 adds nothing
 *                 (the share grows with k up to RES 16), the resonance peak is untouched, and a cutoff set under the note still takes the note out (by 20 dB or more, measured);
 *   COMB          a negative FEEDBACK's output plus |fb| x its own low band (the one-pole at LK_BK_A): the DC loss 1 / (1 + |fb|) made up exactly; FEEDBACK 0 or above adds nothing;
 *   FOLD          the clean input's low band minus the folded one's, added back: the fundamental of the clean signal under the folded one.
 * (The 24 dB MULTI low-pass keeps its bass: measured under the master's limiter it does; its resonance peak, up to +18 dB, pulls the limiter down on a full-level saw.)
 * lp: the one-pole (Q23 as the signal), a: its coefficient Q31 (MULH x 2), t: its input while on, 0 while it fades out (the switch turned OFF, the type or the sign changed: the makeup
 * dies away in about a millisecond, no step) */
#define LK_BK_A 45893412                                /* 2 pi 150 / 44100, Q31 */
#define LK_BK_K0 (16 * 16401408)                        /* the LADDER's k at RES 16 (lrry_lad_coef): from there the whole low band is made up, under it a share k / K0 (RES 0: nothing, the same bits) */
#define LK_BK(lp, a, t) ((lp) += LRRY_MULH((t) - (lp), (a)) * 2)
#define LK_BK_DONE(lp) do { if ((lp) > -64 && (lp) < 64) (lp) = 0; } while (0)   /* (a fade that reached the floor: the state is empty again, the plain loop runs) */
static inline int32_t lk_bk_a(uint32_t g_q28)          /* the corner for a filter at g = tan(pi fc / SR) (Q28): a quarter of the cutoff (Euler 2 pi fc / 4 / SR = g / 2 x .. ~ g, Q31 g x 4), at most LK_BK_A */
{
    return g_q28 < (uint32_t)(LK_BK_A >> 2) ? (int32_t)(g_q28 << 2) : LK_BK_A;
}

/* dirt: the host's dirt_shape on lt_softclip (D_* as LD_*) */
static inline int32_t lrry_dirt_shape(int ty, int32_t v, int bits)
{
    switch (ty) {
    case LD_SOFT: return lt_softclip(v);
    case LD_HARD: return lt_clamp32(v, -24000 * 256, 24000 * 256);
    case LD_FOLD: {
        int32_t u = (int32_t)(((uint32_t)(v + 16384 * 256)) & 0xFFFFFFu) - 32768 * 256;   /* triangle of period 2^24 */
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
        sh = 24 - bits;                                 /* step = 2^sh: the divide is a shift, in 32 bits (v is under 4 FS here) */
        q = v >= 0 ? (v + ((1 << sh) >> 1)) >> sh : -((-v + ((1 << sh) >> 1)) >> sh);
        return lt_clamp32((int64_t)q * (1 << sh), -LRRY_FS, LRRY_FS);
    }
    default: return v;
    }
}
/* drive: the signal is clamped to +-4 FS first (exact: the gain is 1.0 or more, so a larger input would be clamped by the result clamp anyway) so that MUL_Q24's pre-shift by 6 bits fits 32 bits */
static inline int32_t lrry_drive_in(int32_t x)
{
    return x > 4 * LRRY_FS - 1 ? 4 * LRRY_FS - 1 : x < -4 * LRRY_FS + 1 ? -4 * LRRY_FS + 1 : x;
}
static inline int32_t lrry_drive_mul(int32_t x, int32_t gq24)
{
    return lt_clamp32(MUL_Q24(lrry_drive_in(x), gq24), -4 * LRRY_FS, 4 * LRRY_FS);
}
/* DIRT FOLD with first-order anti-aliasing (owner 2026-11-21, CELLAR's clicks: the plain fold's sharp corners alias, heard as ticks while the signal dips in and
 * out of the first fold). The output is the fold's average over the step from the last input to this one: (F(x) - F(x0)) / (x - x0), F the fold's integral; the
 * same fold as lrry_dirt_shape's LD_FOLD (a triangle of period 2^24, x 1.5), half a sample later, always (also on its straight part: a switch between the two would
 * step by that half sample). Worked in 1/256 steps of the drive's output (+-2^17: F fits 32 bits). s: this channel's x0, F(x0); p: primed */
static inline int32_t lrry_fold_F(int32_t x)            /* x in 1/256 steps: the triangle's integral, periodic (the triangle has no DC) */
{
    int32_t u = (int32_t)(((uint32_t)(x + 16384)) & 0xFFFFu) - 32768;
    return 16384 * u - ((u * (u < 0 ? -u : u)) >> 1);
}
static inline int32_t lrry_fold_aa(int32_t v, int32_t *s, int32_t *p)
{
    int32_t x = v >> 8, F = lrry_fold_F(x), x0 = s[0], d = x - x0, y;
    if (!*p) {
        y = lrry_dirt_shape(LD_FOLD, v, 24);            /* (the first sample: nothing to average from) */
    } else if (d > 1 || d < -1) {
        y = (F - s[1]) / d;                             /* the average over the step: the triangle's value, 1/256 scale */
        y = (y + (y >> 1)) * 256;
    } else {
        y = lrry_dirt_shape(LD_FOLD, (x + x0) * 128, 24);   /* (a step too small to divide: the fold at the middle) */
    }
    s[0] = x;
    s[1] = F;
    *p = 1;
    return y;
}
static inline void lrry_dirt_pair(int ty, int32_t gq24, int bits, int32_t *l, int32_t *r)
{
    *l = lrry_dirt_shape(ty, lrry_drive_mul(*l, gq24), bits);
    *r = lrry_dirt_shape(ty, lrry_drive_mul(*r, gq24), bits);
}

/* ------------------------------------------------------------------------------ oscillators */
static inline int32_t lrry_res(int64_t x)               /* the BLEP residual at x samples (Q24) from the jump, Q24 of a unit jump */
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
/* inv = lt_inv56(inc), once a block: the host's (p << 24) / inc without the divide */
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
/* the SUB's four waves, L/RRY's chain_sub.c shapes (peak = the sine's FS): TRIANGLE a quarter cycle on (starts at its zero crossing as the sine does); SQUARE low then high; PULSE 1/4 wide, high +FS,
 * low -FS/3 (L/RRY's x 4/3: unsymmetric there too); the edges band-limited by the voice's BLEP (inv = lt_inv56(sub step), once a block) */
static inline int32_t lrry_subw(uint32_t w, uint32_t p, uint32_t inc, uint64_t inv)
{
    if (w == 1u) { int32_t x = (int32_t)(p + 0x40000000u); x = x < 0 ? -x - 1 : x; return (x >> 7) - LRRY_FS + 1; }
    if (w == 2u)
        return lrry_pulse(p + 0x80000000u, inc, inv, 0x80000000u);
    if (w == 3u)
        return (int32_t)(((int64_t)lrry_pulse(p + 0x40000000u, inc, inv, 0x40000000u) * 2) / 3) + LRRY_FS / 3;
    return lt_sin(p);
}
static inline int32_t lrry_tri(uint32_t p) { int32_t x = (int32_t)(p + 0x40000000u); x = x < 0 ? -x - 1 : x; return (x >> 7) - LRRY_FS + 1; }

/* a new note (voice.c voice_start; sounding = the voice was playing: a retrigger or a steal keeps the state, as L/RRY keeps phases and filters) */
static inline void lrry_state_clear(lrry_vs_t *s, uint32_t note)
{
    typedef uint32_t __attribute__((may_alias)) word_t;    /* PHASE62: a word at a time (the byte loop was 21 us of a note-on on the unit) */
    uint32_t i;
    word_t *b = (word_t *)s;
    _Static_assert(sizeof(lrry_vs_t) % 4 == 0, "lrry_state_clear clears words");
    for (i = 0; i < sizeof *s / 4u; i++)
        b[i] = 0;
    s->nst = 0x9E3779B9u * (note + 1u);
}

/* NOISE TYPE PINK / BROWN (32-bit maths only: three leaky poles (Kellet) for pink, one leaky integrator for brown), on the 15-bit white sample, back to the 24-bit scale; PINK x 1.344 so that
 * all three types have the same RMS as WHITE (measured: pink is 0.744, brown 0.992 of white's RMS before it). type 1 PINK, 2 BROWN; WHITE (0) never comes here */
/* NZ_LEAK(b, L): a pole's leak b x (32768 - L) / 32768, floored, written as b - ceil(b x L / 32768): the same number for every b, but b x L stays far inside 32 bits
 * (crackle round 2026-11-19: b x 32580 and b x 32690 went past 32 bits when the state passed about 65 000, the product wrapped and the sample jumped: one-sample spikes on BROWN,
 * a wrong level on PINK. With the leak written this way the largest product is b2 x 14090 < 1.2e9 at the state's own ceiling) */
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

/* ------------------------------------------------------------------------------ PHASE62: the kernel as PASSES
 * Measured on the unit (bench vk, PHASE62_VOICE_COST_REPORT.md): the old kernel was ONE loop over the samples that carried every stage of the voice at once (sources, sub, noise, ring, both filters,
 * both dirt units, four pans, amp). With nothing playing that loop still cost 80 us of a 725 us block (2.5 us a sample): all its branches, its 330 stack loads and 190 stack stores (too many live
 * values for the registers) ran every sample whatever was switched on. Now the block is rendered in PASSES, each a small loop over the 32 samples with its own few values in registers; a stage
 * that is off has no pass at all. The arithmetic of every sample is the old one, expression for expression (tests/lrry_kern_equiv_test.c proves it against tests/lrry_voice_ref.h: the same samples
 * and the same state, bit for bit, on random voices): every stage's own state is touched in the same order, and the sums into a bus are integer adds (their order does not matter).
 * LK_INL: always inlined, so that the loop's constants (the oscillator MODEL, the filter type, the dirt type) fold away inside the pass. */
#define LK_INL static inline __attribute__((always_inline))

typedef struct { uint32_t inc, w, w1, wm; uint64_t inv; } lrry_bl_t;   /* an oscillator's BLEP constants for the block: the step, the window (BLEP_M / 2 steps), the p / inc reciprocal;
                                                                              * w1 = w - 1 and wm = 2 w - 1: the window "p < w or p > -w" is the one compare (uint32)(p + w1) < wm (empty: wm = 0) */
LK_INL void lrry_bl_set(lrry_bl_t *b, uint32_t inc, uint64_t inv)
{
    b->inc = inc;
    b->inv = inv;
    if (inc > (1u << 29)) {                             /* (lrry_blep: no edge correction at such a step: a window that is never entered) */
        b->w = 0;
        b->w1 = 0;
        b->wm = 0;
    } else {
        b->w = (uint32_t)(LRRY_BLEP_M / 2) * inc;
        b->w1 = b->w - 1u;
        b->wm = b->w ? 2u * b->w - 1u : 0xFFFFFFFFu;    /* (a step of 0: the old code's second test, p > 0, is the whole window, kept as it was) */
    }
}
LK_INL int32_t lrry_blep_b(uint32_t p, const lrry_bl_t *b)   /* lrry_blep with the block's constants worked out */
{
    if ((uint32_t)(p + b->w1) < b->wm) {
        if (p < b->w)
            return lrry_res((int64_t)(((uint64_t)p * b->inv) >> 32));
        return lrry_res(-(int64_t)(((uint64_t)(0u - p) * b->inv) >> 32));
    }
    return 0;
}
LK_INL int32_t lrry_saw_b(uint32_t p, const lrry_bl_t *b) { return (int32_t)(p + 0x80000000u) / 256 - lrry_blep_b(p, b); }

/* ---- the oscillators: one pass each, writing the oscillator's output (after the model's level) to o[0 .. n-1]. ph: the phase (kept in a register, written back) */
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
    for (i = 0; i < n; i++) {                           /* master phase p (before this sample's advance), slave s2; the reset placed in time */
        uint32_t sp = s2, pn = p + inc;
        int32_t y = lrry_saw_b(sp, bs);
        if (pn < p)
            s2 = (uint32_t)(((uint64_t)pn * ratio) >> 16);   /* the slave restarts, already as far on as the master's step past the wrap */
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
/* SUPER: the saws one after the other over the whole block (a saw's phase and constants stay in registers); the pair's sums are the old per sample sums (adds: any order) */
LK_INL void lrry_osc_super(const lrry_pp_t *P, lrry_vs_t *V, uint32_t s, const uint32_t *sinc, const uint64_t *sinv, uint32_t n, int32_t *oL, int32_t *oR)
{
    /* voice-cheaper 2: the accumulators hold the SUM OF THE MULTIPLY-HIGH WORDS (no x 4 per product: MUL_Q28 is MULH(a, c x 4) x 4, and a sum of products x 4 is the sum x 4 in the same 32-bit arithmetic), the one
     * x 4 is applied once at the end; the pan gains are pre-multiplied by 4 once a block; the saw is inlined by hand: the window test is a single compare against the block's constants */
    int32_t accL[CTL], accR[CTL];
    uint32_t i, k, nk = P->sup_n[s];
    int32_t invsq = LT_INVSQ[nk];
    if (!nk)
        for (i = 0; i < n; i++)
            accL[i] = accR[i] = 0;
    for (k = 0; k + 1u < nk; k += 2u) {                 /* two saws a loop, one read and one write of the accumulators for both; the first pair writes them (no clearing pass) */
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

/* ---- sources into a bus: bus[i] += MUL_Q28(src[i], g), the gain g steady or ramping (the old ramp: g0 << CTL_LOG2 plus the step each sample, floored) */
LK_INL void lrry_bus_add(int32_t *d, const int32_t *src, int64_t acc, int32_t step, uint32_t n, int has)   /* has: the bus already holds a source (else the first source writes it) */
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

/* the same source into both sides of a bus with one gain (the pair's two products are the same product) */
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
/* ---- a stage pan over the block: not moving: the loudness-keeping balance, the far channel down and the near one up (centre: nothing); moving: the four matrix entries ramped sample by sample */
LK_INL void lrry_pan_pass(const lrry_pr_t *r, const lrry_pan_t *p1, int32_t *L, int32_t *R, uint32_t n)
{
    uint32_t i;
    if (!r->moving) {
        int32_t g = p1->g, c = p1->c, *F, *N;           /* F: the far channel, turned down; N: the near one, up to +3 dB */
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

/* ---- the filters' state update in 32 bits where it cannot overflow. The old ticks clamp a 64-bit 2 v - ic to +-8 FS (Q26): every state is itself such a clamp (or 0), so |ic| <= 2^29, and
 * when |v| < 2^29 the sum stays under 2^31: the same result in plain 32-bit arithmetic (a 64-bit subtract and two 64-bit compares are a dozen instructions on this core). Otherwise the old line. */
#define LK_STB (8 * 8 * LRRY_FS)
LK_INL int32_t lk_stc(int32_t v, int32_t ic)            /* lt_clamp32(2 * (int64_t)v - ic, -LK_STB, LK_STB) */
{
    /* voice-cheaper (a): v is clamped to +-LK_STB first, then everything is 32 bits and one more clamp. Exact because |ic| <= LK_STB (every state is such a clamp, or 0): a v above LK_STB makes
     * 2 v - ic >= LK_STB (result LK_STB), and so does the clamped v; below -LK_STB likewise; inside the range 2 v - ic is under 2^31 in magnitude. (The old line tested the range and kept a 64-bit path.) */
    int32_t w = v < -LK_STB ? -LK_STB : v > LK_STB ? LK_STB : v, t = 2 * w - ic;
    return t < -LK_STB ? -LK_STB : t > LK_STB ? LK_STB : t;
}
LK_INL int32_t lk_fa_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int lp, int32_t wx, int32_t wb, int32_t wl)   /* lrry_fa_tick with lk_stc */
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
LK_INL int32_t lk_fa_tick_nx(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int32_t wb, int32_t wl)   /* lk_fa_tick with wx = 0: (0 * x + wb bp + wl lp) >> 10 >> 3, the first product is 0 */
{
    int32_t x = in * 8, v3 = x - s->ic2, v1, v2;
    v1 = (LRRY_MULH(c->a1, s->ic1) + LRRY_MULH(c->a2, v3)) * 2;
    v2 = s->ic2 + (LRRY_MULH(c->a2, s->ic1) + LRRY_MULH(c->a3, v3)) * 2;
    s->ic1 = lk_stc(v1, s->ic1);
    s->ic2 = lk_stc(v2, s->ic2);
    return (int32_t)(((int64_t)wb * (LRRY_MULH(v1, c->k) * 4) + (int64_t)wl * v2) >> 10) >> 3;
}
LK_INL int32_t lk_svf_tick(const lrry_svfc_t *c, lrry_svfs_t *s, int32_t in, int mode)   /* lrry_svf_tick with lk_stc */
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
/* voice-cheaper (a): one stage of the ladder in plain 32-bit maths with ONE clamp. Why that is exact (no 64-bit path, no range test): every state is a clamp to +-2^29 (LK_STB) or 0; the first
 * stage's input x is a softclip times 8 (under 2^26); G < 1, so y = st + v lies between x and st (|y| <= 2^29 + 2) and every later stage's x is the stage before's y. So |x - st| < 2^30 + 4,
 * |v| < 2^30 + 4 and y + v < 1.5 x 2^30: no int32 overflow anywhere, and the old code's two paths (32-bit clamp, 64-bit clamp) both computed lt_clamp32(y + v) of this very number. */
LK_INL int32_t lk_lad_stage(int32_t *st, int32_t x, int32_t G)   /* one stage: returns y, updates *st */
{
    int32_t v = LRRY_MULH(x - *st, G) * 2, y = *st + v, t = y + v;
    *st = t < -LK_STB ? -LK_STB : t > LK_STB ? LK_STB : t;
    return y;
}
LK_INL int32_t lk_lad_tick(const lrry_ladc_t *c, int32_t *st, int32_t *y4, int32_t in)   /* lrry_lad_tick with the 32-bit state update */
{
    int32_t u = lt_softclip((in * 8 - LRRY_MULH(*y4, c->k) * 8) >> 3) * 8, y;
    y = lk_lad_stage(&st[0], u, c->G);
    y = lk_lad_stage(&st[1], y, c->G);
    y = lk_lad_stage(&st[2], y, c->G);
    y = lk_lad_stage(&st[3], y, c->G);
    *y4 = y;
    return lt_softclip(y >> 3);
}
/* ---- filter A: one stage over the block (lrry_fa_tick per sample; lp: the steady low-pass, the weights are not used) */
LK_INL void lrry_fa_pass(const lrry_svfc_t *c, lrry_svfs_t *sL, lrry_svfs_t *sR, int lp, int32_t fax, int32_t fab, int32_t fal, int32_t fdx, int32_t fdb, int32_t fdl, uint32_t n, int32_t *L, int32_t *R)
{
    lrry_svfs_t l = *sL, r = *sR;
    uint32_t i;
    if (lp) {
        for (i = 0; i < n; i++) {
            L[i] = lk_fa_tick(c, &l, L[i], 1, 0, 0, 0);
            R[i] = lk_fa_tick(c, &r, R[i], 1, 0, 0, 0);
        }
    } else if (!(fdx | fdb | fdl)) {                   /* voice-cheaper (a): steady weights (the ramp adds nothing: fax >> 5 is the same every sample), the shifts done once; with no HIGH-PASS share (wx 0: MODE up to 64) */
        int32_t wx = fax >> 5, wb = fab >> 5, wl = fal >> 5;     /* the x term is then exactly 0, so it is left out */
        if (!wx)
            for (i = 0; i < n; i++) {
                L[i] = lk_fa_tick_nx(c, &l, L[i], wb, wl);
                R[i] = lk_fa_tick_nx(c, &r, R[i], wb, wl);
            }
        else
            for (i = 0; i < n; i++) {
                L[i] = lk_fa_tick(c, &l, L[i], 0, wx, wb, wl);
                R[i] = lk_fa_tick(c, &r, R[i], 0, wx, wb, wl);
            }
    } else {
        for (i = 0; i < n; i++) {
            int32_t wx, wb, wl;
            fax += fdx; fab += fdb; fal += fdl;
            wx = fax >> 5; wb = fab >> 5; wl = fal >> 5;
            L[i] = lk_fa_tick(c, &l, L[i], 0, wx, wb, wl);
            R[i] = lk_fa_tick(c, &r, R[i], 0, wx, wb, wl);
        }
    }
    *sL = l;
    *sR = r;
}
/* ---- filter B */
#define LK_FB_SVF_LOOP(MODE) do { \
        lrry_svfs_t l = *sL, r = *sR; \
        uint32_t i; \
        for (i = 0; i < n; i++) { \
            L[i] = lk_svf_tick(c, &l, L[i], MODE); \
            R[i] = lk_svf_tick(c, &r, R[i], MODE); \
        } \
        *sL = l; \
        *sR = r; \
    } while (0)
/* voice-cheaper 2: one loop a TYPE, the mode a literal in each (it was a run-time value: a compare chain in every tick of the HP, BP and NOTCH loops) */
LK_INL void lrry_fb_svf(const lrry_svfc_t *c, lrry_svfs_t *sL, lrry_svfs_t *sR, int mode, uint32_t n, int32_t *L, int32_t *R)
{
    switch (mode) {
    case LF_BP: LK_FB_SVF_LOOP(LF_BP); break;
    case LF_HP: LK_FB_SVF_LOOP(LF_HP); break;
    case LF_NOTCH: LK_FB_SVF_LOOP(LF_NOTCH); break;
    default: LK_FB_SVF_LOOP(LF_LP); break;
    }
}
/* ---- the DIRT units' DC blocker (crackle round 2026-11-19, owner's yes): a clipped or crushed uneven wave carries a DC offset, and DIRT sits before the amp, so the offset rose and fell
 * with every note (up to about 7000 in front of the master on #15 WHISKEY ROOM and #113 MACHINE ROOM): a low thump at each note's start and end. As a pedal's output capacitor: a one-pole
 * high-pass of about 14 Hz (FS / (2 pi 2^9) at 44.1 kHz) right after the unit's level, before its pan. The level follows the input in steps of 1/512 with the step's remainder kept (error
 * feedback, as master_stage.c's dc_block), so it settles exactly and leaves no offset of its own. |x| < 2^26 here (the shapes saturate at or below 4 FS, the level is at most unity) */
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
/* ---- dirt: one unit over the block (drive, shape, level), the type folded into the loop */
LK_INL void lrry_dirt_pass(int ty, int32_t gq24, int bits, int32_t lvl, uint32_t n, int32_t *L, int32_t *R, int32_t *fo)
{
    uint32_t i;
    int32_t bl = fo[5], br = fo[6], bon = fo[7];        /* FOLD's BASS GUARD (LK_BK): fo[5], fo[6] the restore L / R, fo[7] 1 while on */
    const int bk = ty == LD_FOLD && (bon | bl | br);
    for (i = 0; i < n; i++) {
        int32_t l, r;
        if (ty == LD_FOLD) {                            /* (owner 2026-11-21: anti-aliased) */
            l = lrry_fold_aa(lrry_drive_mul(L[i], gq24), fo, fo + 4);
            r = lrry_fold_aa(lrry_drive_mul(R[i], gq24), fo + 2, fo + 4);
            if (bk) {                                   /* BASS GUARD: the clean input's low band under the folded one */
                LK_BK(bl, LK_BK_A, bon ? L[i] - l : 0);
                LK_BK(br, LK_BK_A, bon ? R[i] - r : 0);
                l += bl;
                r += br;
            }
        } else if (ty == LD_SOFT || ty == LD_HARD || ty == LD_FUZZ) {   /* voice-cheaper (a): these three saturate at or below 4 FS themselves (softclip: from 2^25 on; HARD: 24000 * 256; FUZZ: 20000 * 256 / softclip), so the drive's own clamp to +-4 FS after the product is a no-op for them, whatever the product (also a wrapped one): left out */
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
/* the same unit while its drive or level moves (d_ramp): both ramp from the block before's to this block's, sample by sample, as the pans do (CTL samples a block).
 * (2026-11-27, owner "more voices", exact: as lrry_dirt_pass, SOFT, HARD and FUZZ leave out the drive's own clamp to +-4 FS, which is a no-op for them, and each TYPE gets its own loop,
 * so a moving MORPH or DRIVE no longer pays a 64-bit clamp and a type test on every sample. The output is the same bit for bit: tests by hash over the 128 patches) */
LK_INL void lrry_dirt_ramp_t(int ty, int32_t g0, int32_t g1, int bits, int32_t v0, int32_t v1, uint32_t n, int32_t *L, int32_t *R, int32_t *fo)
{
    int64_t ga = (int64_t)g0 << CTL_LOG2, va = (int64_t)v0 << CTL_LOG2;
    int32_t gs = g1 - g0, vs = v1 - v0;
    uint32_t i;
    int32_t bl = fo[5], br = fo[6], bon = fo[7];        /* FOLD's BASS GUARD, as lrry_dirt_pass */
    const int bk = ty == LD_FOLD && (bon | bl | br);
    for (i = 0; i < n; i++) {
        int32_t g, v, l, r;
        ga += gs; va += vs;
        g = (int32_t)(ga >> CTL_LOG2); v = (int32_t)(va >> CTL_LOG2);
        if (ty == LD_FOLD) {                            /* (owner 2026-11-21: anti-aliased) */
            l = lrry_fold_aa(lrry_drive_mul(L[i], g), fo, fo + 4);
            r = lrry_fold_aa(lrry_drive_mul(R[i], g), fo + 2, fo + 4);
            if (bk) {
                LK_BK(bl, LK_BK_A, bon ? L[i] - l : 0);
                LK_BK(br, LK_BK_A, bon ? R[i] - r : 0);
                l += bl;
                r += br;
            }
        } else if (ty == LD_SOFT || ty == LD_HARD || ty == LD_FUZZ) {   /* (the drive's clamp left out: see lrry_dirt_pass) */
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

LK_INL uint64_t lk_inv(lrry_vs_t *V, uint32_t slot, uint32_t x)   /* lt_inv56(x), x >= 1, from the voice's memo when the step is the block before's */
{
    if (V->ik[slot] != x) {
        LRRY_VP_MISS(V, b_im);
        V->iv[slot] = lt_inv56(x);
        V->ik[slot] = x;
    }
    return V->iv[slot];
}

/* voice-cheaper (a): the SUB LAYER pass as a function of its own (it sat in the voice's one big function, where its loop competed with every other stage for registers and spilled): mono into L and R of bus A,
 * with SUB PAN (the mono law, ramped as the sources); at the centre no gain at all. The wave is chosen once a block (one loop a wave), not by a switch every sample. Same arithmetic, same order. */
static __attribute__((noinline)) void lrry_sub_pass(const lrry_pp_t *P, lrry_vs_t *V, int32_t sub_g, uint32_t incs, uint64_t sub_inv, int32_t sub_on, int64_t *sacc, const int32_t *sstep, uint32_t n, int32_t *aL, int32_t *aR, int32_t *bL, int32_t *bR)
{
    /* SUB BAL (owner 2026-11-23): on bus A only (gb 0) the loops below are the ones before, bit for bit; split, each sample goes to both buses with the balance's gains.
     * 2026-12-02 bus C (the clean bus): with a share on C (gc) every sample also goes into V->dry (written, not added; the caller moves it out at once and adds it after the LAYOUT).
     * NOT as two more arguments: a sixteen-argument call stopped core 1 on the unit (bench 1202B / 1202Y, the fault gone with the old argument list) */
    const int32_t ga = P->sub_ab[0], gb = P->sub_ab[1], gc = P->sub_c, two = gb != 0 || gc != 0;
    int32_t *cL = V->dry[0], *cR = V->dry[1];
    /* voice-cheaper 2: the SUB PAN branch is outside the loops (centre: no gain; moving: the two ramps in registers), the pulse waves use the block's BLEP constants (lrry_bl_set: the window worked out once a block, not twice
     * a sample) and the "x 2 / 3" runs in 32 bits (the pulse is under 2^26 in magnitude: LRRY_FS plus two residuals of at most 2^24 each, so x 2 fits) */
    uint32_t ph = V->sub_ph, i;
    int32_t v, gr[CTL];
    {                                                   /* (fault 6: the level from the block before's to this block's, a step a sample; steady: the same value every sample, the same bits as before) */
        int64_t ga = (int64_t)V->sub_lv << CTL_LOG2;
        int32_t gs = sub_g - V->sub_lv;                 /* (sub_g: the level this block, P->sub_g or with the ARP TARGET SUB gate) */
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
              if (two) { aL[i] += MUL_Q28(sl, ga); aR[i] += MUL_Q28(sr, ga); bL[i] += MUL_Q28(sl, gb); bR[i] += MUL_Q28(sr, gb); \
                         if (gc) { cL[i] = MUL_Q28(sl, gc); cR[i] = MUL_Q28(sr, gc); } } \
              else { aL[i] += sl; aR[i] += sr; } } \
        } \
    else \
        for (i = 0; i < n; i++) { \
            v = (WAVE_EXPR); \
            v = MUL_Q28(MUL_Q28(v, gr[i]), LRRY_SGQ); \
            ph += incs; \
            if (two) { int32_t va = MUL_Q28(v, ga), vb = MUL_Q28(v, gb); aL[i] += va; aR[i] += va; bL[i] += vb; bR[i] += vb; \
                       if (gc) cL[i] = cR[i] = MUL_Q28(v, gc); } \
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
/* ------------------------------------------------------------------------------ the voice block */
/* Renders n (<= CTL) samples of the voice and ADDS them to outL / outR at the firmware's sample scale (the one conversion: LRRY_TO_FW). m carries L/RRY's amp ramp (amp0 -> amp1: envelope,
 * velocity, LFO -> AMP). Returns nothing: the voice's life (its release end) is L/RRY's env_tick. */
static __attribute__((noinline)) void lrry_voice(const lrry_pp_t *P, const lrry_vc_t *C, lrry_vs_t *V, const vmod_t *m, int32_t *outL, int32_t *outR, uint32_t n)
{
    uint32_t i, s, k;
    uint64_t inv[2], sl_inv[2], sup_inv[2][LRRY_SUPMAX], sub_inv = 0;
    uint32_t sup_inc[2][LRRY_SUPMAX], slave_inc[2];
    lrry_svfc_t ca, cb;
    lrry_ladc_t lc;
    int32_t fcx = 0, fcb = 0, fcl = 1024, fax = 0, fab = 0, fal = 0, fdx = 0, fdb = 0, fdl = 0, ffd = 0, fxg = 32;   /* filter A's MODE weights and their ramp, the slope fade */
    int flp = 1, frun2 = 0;
    int fa_on = C->pos_a >= 0, fb_on = P->fb_kind != LB_OFF && C->pos_b >= 0 && (P->fb_kind != LB_COMB || C->comb_d > 0);
    int fa_x = 0;                                       /* (fault 5, 2026-11-18) filter A starts or stops on a sounding voice (CUT across the open end, the BYPASS switch): +1 the block fades from the dry signal into
                                                         * the filtered one, -1 the filter runs one block more and fades out to the dry signal; a new note starts as it is (no fade) */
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
    int64_t sacc[2];                                    /* SUB PAN's ramp, as gacc */
    lrry_pr_t pra, prb, prd[2];                         /* phase 56: the four stage pans' ramps */
    int32_t sstep[2], sub_on;
    int any_f, a_init = 0, b_init = 0, b_live;
    if (n > CTL)
        n = CTL;
    any_f = fa_on || P->fb_kind != LB_OFF;              /* (the host's rule: with no filter running every source goes to bus A at its level) */
    const int32_t (*tg)[2][2] = any_f ? P->tg : P->tg_off;      /* the block's target gains: with a filter running, or the host's "no filter" rule (bus A only) */
    const int32_t (*lvq)[2][2] = any_f ? P->lvp : P->lvp_off;
    int32_t tga[LS_N][2][2], lva[2][2][2];              /* (ARP TARGET: the targets with the followed unit's gate; only when C->amask has a source's bit) */
    static const uint8_t ATG_SRC[LS_N] = {ATG_O1, ATG_O2, ATG_NOISE, ATG_RING};   /* (each source's ARP TARGET bit: RING is gated as a unit of its own, OSC 1 and OSC 2 stay on the key) */
    int32_t sub_g = C->amask & ATG_SUB ? (int32_t)(((int64_t)P->sub_g * C->ag) >> 15) : P->sub_g;   /* the SUB's level this block (ARP TARGET SUB: with the gate) */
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
    int fresh = !V->sub_gp_ok;                          /* (phase 56: a new note; a SUPER oscillator starts at its gains, as before: no fade in) */
    if (!V->sub_gp_ok) {                                /* a new note: the SUB starts at its target pan (no fade in, as before SUB PAN) */
        V->sub_gp[0] = P->sub_tg[0];
        V->sub_gp[1] = P->sub_tg[1];
        V->sub_lv = sub_g;                              /* (a new note: the SUB at its level from the first sample, as before; ARP TARGET SUB: the gate's) */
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
    {                                                   /* which sources sound (a gain at 0 now and last block: nothing to mix, and an oscillator nobody hears is not rendered); j = source x 2 + bus, the arrays flat [s][k][c] */
        const int32_t *tgf = &tg[0][0][0], *lvf = &lvq[0][0][0], *gpf = &V->gprev[0][0][0];
        for (k = 0; k < 2u * LS_N; k++) {
            int32_t t0 = tgf[2 * k], t1 = tgf[2 * k + 1], g0l = gpf[2 * k], g0r = gpf[2 * k + 1];
            if (k < 4u && P->model[k >> 1] == LM_SUPER) {   /* (phase 56: SUPER's gains ramp too, from its last block's; they stepped once a block) */
                t0 = lvf[2 * k]; t1 = lvf[2 * k + 1];
                if (fresh) { g0l = t0; g0r = t1; }
            }
            act[k >> 1][k & 1u] = (t0 | t1 | g0l | g0r) != 0;
        }
    }
    b_live = fb_on || P->f_serial || (P->sub_ab[1] && P->sub_g);   /* (SUB BAL: the SUB on bus B, owner 2026-11-23) */                      /* bus B can hold something: a source on it, filter B running, or SERIAL (bus A goes through B) */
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
        inv[s] = use_osc[s] && (mo == LM_SAW || mo == LM_PULSE) ? lk_inv(V, s, C->inc[s] ? C->inc[s] : 1u) : 0;   /* (only the models that band-limit an edge of their own read it) */
        slave_inc[s] = (uint32_t)(((uint64_t)C->inc[s] * P->ratio[s]) >> 16);
        sl_inv[s] = use_osc[s] && mo == LM_SYNC ? lk_inv(V, 2 + s, slave_inc[s] ? slave_inc[s] : 1u) : 0;
        if (mo == LM_SUPER)
            for (k = 0; k < P->sup_n[s]; k++) {
                sup_inc[s][k] = lt_scale_inc(C->inc[s], P->sup_mul[s][k]);
                sup_inv[s][k] = use_osc[s] ? lk_inv(V, 4 + LRRY_SUPMAX * s + k, sup_inc[s][k] ? sup_inc[s][k] : 1u) : 0;
            }
    }
    for (s = 0; s < 2; s++)
        if (!use_osc[s]) {                              /* not rendered: the phases move on as if it were */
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
            if (C->pos_a >= 0 && (V->mfa.kp != C->pos_a || V->mfa.kk != kk)) {   /* (fault 5: the fade-out block keeps the last coefficients) */
                LRRY_VP_MISS(V, b_fm);
                lrry_svf_coef(&V->mfa.c, C->pos_a, kk);
                V->mfa.kp = C->pos_a; V->mfa.kk = kk;
            }
            ca = V->mfa.c;
        }
        lrry_fa_weights(P->fa_mode, C->uc, &fcx, &fcb, &fcl);
        if (!t0) {                                      /* from rest (a new note, or filter A was bypassed): no ramp */
            V->faw[0] = (int16_t)fcx; V->faw[1] = (int16_t)fcb; V->faw[2] = (int16_t)fcl;
        }
        fax = V->faw[0] << 5; fab = V->faw[1] << 5; fal = V->faw[2] << 5;   /* (CTL 32: the weights ramp, Q15, exactly onto this block's) */
        fdx = fcx - V->faw[0]; fdb = fcb - V->faw[1]; fdl = fcl - V->faw[2];
        flp = !(fdx | fdb | fdl | fcx | fcb) && fcl == 1024;   /* a steady low-pass */
        if (s24 && t0 != 2u)                            /* the second stage starts charged with the first's low-pass (L/RRY's: no step when 24 dB is chosen while it sounds) */
            for (k = 0; k < 2; k++) {
                V->fa2[k].ic1 = 0;
                V->fa2[k].ic2 = V->fa1[k].ic2;
            }
        if (t0 && t0 != 1u + s24)                       /* SLOPE turned while sounding: the second stage fades in (out) over the block */
            ffd = s24 ? 1 : -1;
        fxg = ffd > 0 ? 0 : 32;
        frun2 = s24 || ffd;
    } else {
        V->fa_t = 0;
    }
    if (fb_on) {
        if (V->fb_k != P->fb_kind + 1u) {               /* (2026-11-20) B runs as another family than last time (COMB -> SVF -> COMB, a switch): that family's state is from long ago, it starts from rest */
            if (V->fb_k) {
                if (P->fb_kind == LB_SVF)
                    V->fb[0].ic1 = V->fb[0].ic2 = V->fb[1].ic1 = V->fb[1].ic2 = 0;
                else if (P->fb_kind == LB_LADDER) {
                    for (i = 0; i < 4u; i++)
                        V->lad[0][i] = V->lad[1][i] = 0;
                    V->lad_y[0] = V->lad_y[1] = 0;
                } else
                    V->comb_on = 0;                     /* (the line is cleared below, as on a voice's first COMB) */
                V->bk[0] = V->bk[1] = 0;          /* (BASS GUARD's restore belongs to the family that ran) */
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
            if (!V->comb_on) {                          /* the lines start empty (once, when the voice first needs them) */
                typedef uint32_t __attribute__((may_alias)) word_t;    /* PHASE62: two samples a store (a line is LRRY_COMB_LEN x 2 bytes, the pool is 8 byte aligned: with an even length every line is word aligned) */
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
    /* ---------------------------------------------------------------- the passes (PHASE62). The signal arrays of the block: bus A (aL, aR), bus B (bL, bR), the oscillators and the sources */
    {
    int32_t aL[CTL], aR[CTL], bL[CTL], bR[CTL];
    int32_t os[2][CTL], orr[2][CTL], nzs[CTL], rgs[CTL];
    const int32_t *srcL[LS_N], *srcR[LS_N];             /* the source arrays: a mono source's right is its left */

    /* pass 1: the oscillators and the noise */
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
            V->ph[s] += inc * n;                        /* (the old loop advanced the main phase here too: SUPER does not read it) */
            break; }
        }
        srcL[s] = os[s];
        srcR[s] = P->model[s] == LM_SUPER ? orr[s] : os[s];
    }
    if (nz_on) {                                        /* voice-cheaper 2: one loop a colour, the state in registers (it was read and written through V on every sample) */
        uint32_t x = V->nst;
        if (P->nz_type == 1u) {                         /* PINK (lrry_nz_color's expressions) */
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
        } else if (P->nz_type) {                        /* BROWN */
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
    if (ring_on) {                                      /* RING: OSC 1 x OSC 2 */
        for (i = 0; i < n; i++)
            rgs[i] = MUL_Q28(MUL_Q23(os[0][i], os[1][i]), LRRY_RGQ);
        srcL[LS_RING] = srcR[LS_RING] = rgs;
    }

    LRRY_VST(V, 1);
    /* pass 2: the sources into the two buses (each its own gains, ramped from the last block's), then the SUB LAYER into bus A */
    for (s = 0; s < LS_N; s++)
        for (k = 0; k < 2; k++) {
            int sup = s < 2u && P->model[s] == LM_SUPER;
            uint32_t c;
            if (!act[s][k])
                continue;
            int32_t t[2], g[2];                         /* the targets and the starts of the gain ramps (the block before's, a new SUPER's: its own targets) */
            for (c = 0; c < 2u; c++) {
                t[c] = sup ? lvq[s][k][c] : tg[s][k][c];
                g[c] = sup && fresh ? t[c] : V->gprev[s][k][c];
            }
            if (!sup && t[0] == t[1] && g[0] == g[1])   /* a mono source with the same gain on both sides (a centred one): one product for the pair */
                lrry_bus_pair(k ? bL : aL, k ? bR : aR, srcL[s], g[0], t[0] - g[0], n, k ? b_init : a_init);
            else
                for (c = 0; c < 2u; c++)                /* (SUPER: its own L and R, level x balance x its pan; a mono source: gain L and gain R) */
                    lrry_bus_add(c ? (k ? bR : aR) : (k ? bL : aL), c ? srcR[s] : srcL[s], (int64_t)g[c] << CTL_LOG2, t[c] - g[c], n, k ? b_init : a_init);
            if (k)
                b_init = 1;
            else
                a_init = 1;
        }
    if (!a_init) {                                      /* bus A is read below whatever happens (the filters and the sums run on silence too) */
        for (i = 0; i < n; i++)
            aL[i] = aR[i] = 0;
        a_init = 1;
    }
    if (!b_init && b_live && !P->f_serial) {            /* bus B runs a filter on silence (a serial B gets bus A's output below) */
        for (i = 0; i < n; i++)
            bL[i] = bR[i] = 0;
        b_init = 1;
    }
    if ((sub_g | V->sub_lv) && P->sub_ab[1] && !b_init) {   /* SUB BAL: the SUB on bus B starts it from silence (owner 2026-11-23) */
        for (i = 0; i < n; i++)
            bL[i] = bR[i] = 0;
        b_init = 1;
    }
    const int sub_cl = (sub_g | V->sub_lv) && P->sub_c;   /* (2026-12-02) the SUB has a share on bus C this block: added after the LAYOUT, below (read before the pass sets sub_lv) */
    if (sub_g | V->sub_lv)                              /* (fault 6: also the block in which it glides down to 0) */
        lrry_sub_pass(P, V, sub_g, C->incs, sub_inv, sub_on, sacc, sstep, n, aL, aR, bL, bR);
    if (sub_cl)                                         /* (its samples out of V->dry into the NOISE and RING blocks, free once pass 2 mixed them: the DIRT units use V->dry next) */
        for (i = 0; i < n; i++)
            nzs[i] = V->dry[0][i], rgs[i] = V->dry[1][i];

    LRRY_VST(V, 2);
    /* passes 3 to 5: the LAYOUT (X_ROUTE; owner 2026-11-22: nine ways to wire filter A, filter B, DIRT A and DIRT B, LRRY/working docs/design studies/filter-dirt-layouts_2026-11-22.html).
     * Each layout is a short list of steps on four stereo buffers: 0 bus A, 1 bus B (as the sources' BALANCE filled them), 2 and 3 the lanes fed by A + B (copies of the sum, in the
     * oscillator arrays: free once pass 2 has mixed the sources). One copy of each stage's code runs them (the voice stays the size it was). A stage that is off is a wire; a buffer that holds
     * nothing (`live` 0) is silence: a DIRT unit on it is left out, a filter B that runs (its tail) starts it from zeros. Where lanes fed by the same signal are summed, the sum is scaled back
     * to unity (3 lanes: half, 4 lanes: a third), as SERIAL side by side was (owner 2026-11-19, "always halve") */
    {
    int32_t *pL = aL, *pR = aR, *qL = 0, *qR = 0;       /* what pass 6 reads: p, plus q when there is one */
    int half = 0;
    {
        int32_t *BL[4] = {aL, bL, os[0], os[1]}, *BR[4] = {aR, bR, orr[0], orr[1]};
        uint8_t live[4] = {1, (uint8_t)b_init, 0, 0};
        const uint8_t *op = LRRY_LAYOUT[P->layout < LRRY_NLAYOUT ? P->layout : 0];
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
                    for (k = 0; k < 1u + (uint32_t)frun2; k++) {    /* stage 1; stage 2 ("24 dB: the same MODE again") */
                        int32_t *xL = XL, *xR = XR;
                        if (k && ffd) {                             /* SLOPE turned while sounding: the second stage fades in (out) over the block: it works on a copy */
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
                    if (fa_x)                                       /* (fault 5) dry into filtered (+1) or filtered into dry (-1), a step a sample */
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
                        int32_t l4[4], r4[4], ly0 = V->lad_y[0], ly1 = V->lad_y[1];
                        for (k = 0; k < 4u; k++) {
                            l4[k] = V->lad[0][k];
                            r4[k] = V->lad[1][k];
                        }
                        int32_t bl = V->bk[0], br = V->bk[1], ba = P->bguard && lc.k ? lk_bk_a(lt_g(C->pos_b)) : 0;   /* BASS GUARD (LK_BK): the corner a quarter of the cutoff, at most LK_BK_A */
                        if (ba | bl | br) {
                            int32_t a = ba ? ba : LK_BK_A, amt = !ba ? 0 : lc.k >= LK_BK_K0 ? 0x7FFFFFFF : (int32_t)(((int64_t)lc.k << 31) / LK_BK_K0);   /* the share made up (Q31): full from RES 16 */
                            for (i = 0; i < n; i++) {
                                int32_t xl = XL[i], xr = XR[i], yl = lk_lad_tick(&lc, l4, &ly0, xl), yr = lk_lad_tick(&lc, r4, &ly1, xr);
                                LK_BK(bl, a, LRRY_MULH(xl - yl, amt) * 2);
                                LK_BK(br, a, LRRY_MULH(xr - yr, amt) * 2);
                                XL[i] = yl + bl;
                                XR[i] = yr + br;
                            }
                            if (!ba) {
                                LK_BK_DONE(bl);
                                LK_BK_DONE(br);
                            }
                            V->bk[0] = bl;
                            V->bk[1] = br;
                        } else
                            for (i = 0; i < n; i++) {
                                XL[i] = lk_lad_tick(&lc, l4, &ly0, XL[i]);
                                XR[i] = lk_lad_tick(&lc, r4, &ly1, XR[i]);
                            }
                        for (k = 0; k < 4u; k++) {
                            V->lad[0][k] = l4[k];
                            V->lad[1][k] = r4[k];
                        }
                        V->lad_y[0] = ly0;
                        V->lad_y[1] = ly1;
                    } else {
                        uint32_t w = V->comb_w, D = (uint32_t)C->comb_d, cf = (uint32_t)C->comb_f & 255u;
                        int32_t lp0 = V->comb_lp[0], lp1 = V->comb_lp[1], damp = P->comb_damp, fbk = V->comb_fb_ok ? V->comb_fb : P->fb_comb_fb;
                        int64_t fa = (int64_t)fbk << CTL_LOG2, fs = n ? (((int64_t)P->fb_comb_fb - fbk) << CTL_LOG2) / (int64_t)n : 0;   /* (fault 7: the feedback's ramp; 0 when steady: the same bits as before) */
                        int32_t bl = V->bk[0], br = V->bk[1], bon = P->bguard && P->fb_comb_fb < 0, bc = bon ? -P->fb_comb_fb : 0;   /* BASS GUARD (LK_BK): a negative FEEDBACK takes the bass out (1 / (1 + |fb|) at DC), made up by |fb| x the low band; a positive one adds bass, left alone */
                        const int bk = bon | bl | br;
                        for (i = 0; i < n;) {                       /* voice-cheaper 2: runs without a wrap of the write or the read index (at most three a block): pointers that only step, no wrap test a sample */
                            uint32_t rd = w >= D ? w - D : w + LRRY_COMB_LEN - D, run = n - i, t = LRRY_COMB_LEN - w, j;
                            int16_t *w0 = line[0] + w, *w1 = line[1] + w, *r0 = line[0] + rd, *r1 = line[1] + rd;
                            const int16_t *q0 = r0 + 1, *q1 = r1 + 1;   /* the next younger cell (delay D - 1): the fraction reads between the two */
                            if (t < run) run = t;
                            t = LRRY_COMB_LEN - rd;
                            if (cf) {                               /* (the younger cell must not wrap inside a run: at the line's last cell one sample with the wrapped pointers) */
                                if (t > 1u) {
                                    if (t - 1u < run) run = t - 1u;
                                } else {
                                    run = 1u;
                                    q0 = line[0];
                                    q1 = line[1];
                                }
                            } else if (t < run)
                                run = t;
                            for (j = 0; j < run; j++) {
                                if (fs) {
                                    fa += fs;
                                    fbk = (int32_t)(fa >> CTL_LOG2);
                                }
                                if (cf) {
                                    XL[i + j] = lk_comb_tick((int16_t)(((int32_t)r0[j] * (256 - cf) + (int32_t)q0[j] * cf) >> 8), &w0[j], &lp0, damp, fbk, XL[i + j]);
                                    XR[i + j] = lk_comb_tick((int16_t)(((int32_t)r1[j] * (256 - cf) + (int32_t)q1[j] * cf) >> 8), &w1[j], &lp1, damp, fbk, XR[i + j]);
                                } else {
                                    XL[i + j] = lk_comb_tick(r0[j], &w0[j], &lp0, damp, fbk, XL[i + j]);
                                    XR[i + j] = lk_comb_tick(r1[j], &w1[j], &lp1, damp, fbk, XR[i + j]);
                                }
                                if (bk) {
                                    LK_BK(bl, LK_BK_A, LRRY_MULH(XL[i + j], bc) * 2);
                                    LK_BK(br, LK_BK_A, LRRY_MULH(XR[i + j], bc) * 2);
                                    XL[i + j] += bl;
                                    XR[i + j] += br;
                                }
                            }
                            i += run;
                            w += run;
                            if (w >= LRRY_COMB_LEN)
                                w = 0u;
                        }
                        if (bk) {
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
                    if (dry)                            /* (DRY: the clean input, kept) */
                        for (i = 0; i < n; i++) {
                            cL[i] = XL[i];
                            cR[i] = XR[i];
                        }
                    V->dfo[k][7] = P->bguard && P->d_type[k] == LD_FOLD;   /* BASS GUARD on FOLD (LK_BK) */
                    if (!V->dfo[k][7] && P->d_type[k] != LD_FOLD)
                        V->dfo[k][5] = V->dfo[k][6] = 0;            /* (another TYPE: no FOLD restore to fade) */
                    if (P->d_ramp && (P->d_drive0[k] != P->d_drive[k] || P->d_lvl0[k] != P->d_lvl[k]))
                        lrry_dirt_ramp(P->d_type[k], P->d_drive0[k], P->d_drive[k], P->d_bits[k], P->d_lvl0[k], P->d_lvl[k], n, XL, XR, V->dfo[k]);
                    else
                        lrry_dirt_unit(P->d_type[k], P->d_drive[k], P->d_bits[k], P->d_lvl[k], n, XL, XR, V->dfo[k]);
                    lrry_dcb_pass(V->dcb[k], n, XL, XR);
                    lrry_pan_pass(&prd[k], &P->pd[k], XL, XR, n);
                    if (dry)                            /* DRY, a true dry / wet (owner 2026-12-02: "If it's on 100%, that means it should be 100% dry"): the dirt (panned) x (1 - DRY) + the clean
                                                         * input x DRY, the gain ramped over the block (a matrix route never zips); DRY 100 %: the clean input alone, no distorted signal */
                        for (i = 0; i < n; i++, dg += dstep) {
                            XL[i] += MUL_Q28(cL[i] - XL[i], dg);
                            XR[i] += MUL_Q28(cR[i] - XR[i], dg);
                        }
                } else {
                    V->dcb[k][0] = V->dcb[k][1] = V->dcb[k][2] = V->dcb[k][3] = 0;   /* off: the blocker starts from rest when the unit comes back */
                    V->dfo[k][4] = 0;                   /* (and the FOLD's last sample is gone) */
                    V->dfo[k][5] = V->dfo[k][6] = 0;    /* (and its BASS GUARD restore) */
                }
                break;
            case LO_ADD:                                /* d += s (d = s when d holds nothing) */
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
            case LO_SET:                                /* d = s */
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
            default:                                    /* LO_THIRD */
                if (live[d])
                    for (i = 0; i < n; i++) {
                        XL[i] = (int32_t)(((int64_t)XL[i] * 21845) >> 16);
                        XR[i] = (int32_t)(((int64_t)XR[i] * 21845) >> 16);
                    }
                break;
            }
        }
        d = LRRY_LAYOUT_OUT[P->layout < LRRY_NLAYOUT ? P->layout : 0];   /* the output: one buffer, or bus A + bus B (4) */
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
    if (sub_cl) {                                       /* bus C (owner 2026-12-02: "a clean bus"): the SUB's share joins here, after every filter and DIRT unit, before the amp. Pass 6 halves
                                                         * the two branches' sum in some layouts: C goes in twice there, so it is heard at its own level */
        const int sh = qL && half;
        for (i = 0; i < n; i++) {
            pL[i] += sh ? nzs[i] << 1 : nzs[i];
            pR[i] += sh ? rgs[i] << 1 : rgs[i];
        }
    }

    LRRY_VST(V, 3);
    /* pass 6: (the sum of the two branches,) the amp ramp (envelope x velocity x LFO -> AMP), the voice gain, and the one conversion to the firmware's scale, added to the part's block.
     * voice-cheaper (b): the amp gain and the voice gain are ONE gain a sample (ag = MULH(a << 16, VGQ x 4): a x 0.7324 in Q14, 1 multiply for both channels) and each channel is ONE multiply
     * (MULH(x, ag) >> 5), 1.5 multiplies a channel-sample against 2 before, 1 against 2 when the amp is steady. The old line cut its product twice (MUL_Q15, then the voice gain): the new one once,
     * so a sample can differ by 1 LSB of the output (tests/lrry_kern_equiv_test.c measures it: the error against the old kernel). ON BY DEFAULT since voice-cheaper 2 (owner's rule "perfect firmware first": 1 LSB at Q15, -107.7 dB, about 0.9 us a voice; tests/lrry_pan_test.c's "every pan at 0" hashes were re-based): -DLRRY_PASS6_LEGACY brings back the old two-product line, bit for bit the reference (the proof of the (a) changes). */
#if !defined(LRRY_PASS6_ONEGAIN) && !defined(LRRY_PASS6_LEGACY)
#define LRRY_PASS6_ONEGAIN 1
#endif
#ifndef LRRY_PASS6_ONEGAIN
#define LK_P6(x, a) (LRRY_MULH(MUL_Q15((x), (a)), lk_vg) >> 6)
#else
#define LK_P6(x, a) (LRRY_MULH((x), (a)) >> 5)
#define LK_P6G(a) LRRY_MULH((a) * 65536, lk_vg)        /* (lk_vg: LRRY_VGQ x 4, x the velocity ACCENT above 110: core.h accent_gain) */
#endif
#ifndef LRRY_PASS6_ONEGAIN
#define LK_AG(a) (a)
#else
#define LK_AG(a) LK_P6G(a)
#endif
    {
        const int32_t lk_vg = m->vg ? (int32_t)(((int64_t)(LRRY_VGQ * 4) * m->vg) >> 16) : LRRY_VGQ * 4;   /* (the voice gain; the ACCENT's above velocity 110, 2026-11-27) */
        int32_t d = m->amp1 - m->amp0, xr = 0;           /* amp_at(m, i) as a running product: xr = d * i, the same value, no multiply a sample */
#define LK_AMPI (m->amp0 + ((xr + ((xr >> 31) & (CTL - 1))) >> CTL_LOG2))
    if (m->vg0 != m->vg) {                              /* (2026-11-27) the block after a voice was struck again at another velocity: the accent's gain glides from the block before's to the new
                                                         * one over the block, as the amp does (a step here clicked: the random clean-play sets). Rare, so its own loop; every other block is the
                                                         * loops below, unchanged. The gain at sample i: g0 + (g1 - g0) x i / CTL, then the amp's, the same products as LK_AG / LK_P6 */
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
        if (!d) {                                       /* a steady amp: the same gain every sample (amp_at gives amp0 for each i) */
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
    {                                                   /* the gains of this block, the next block's ramps start from them */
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
        V->fa_t = 0;                                    /* (fault 5: faded out: from rest next time) */
    }
}

#endif
