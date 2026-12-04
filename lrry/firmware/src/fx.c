/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: the effect chain (chorus, tempo delay, reverb; fx_bus.c), STEREO end to end (2026-12-02): every effect takes the mix's left and right and gives a left
 * and a right back into it; then the master. */
#define DLY_LEN 65536u           /* the delay's two lines (left, right), DLY_HALF each */
#define DLY_HALF (DLY_LEN / 2u)  /* a side's line: 0.74 s (a longer time halves until it fits: delay_split; 1/4 fits from TEMPO 81) */
#define CHO_LEN 2048u
#define CHO_HALF (CHO_LEN / 2u)  /* the chorus's two lines (left, right; the longest read is 413 samples: fx_bus.c) */
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
#define REV_COMB_N (1116 + 1188 + 1277 + 1356)
static int16_t rev_comb[REV_COMB_N] __attribute__((section(".pool")));
typedef union {                         /* ROOM's allpasses (HALL's diffusers, PLATE's lines 1 2 3 7) */
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} revu_t;
static revu_t rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
/* 2026-12-02 (stereo): the second set of diffusers, HALL's for the side (131 + 307) and PLATE's for the right (its lines 0..3 again, 334 with their mirrors) */
#define REV_X_N 448u
static int16_t rev_x[REV_X_N] __attribute__((section(".pool")));
typedef struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp, dly_lpr;             /* the delay's feedback low-passes (COLOR): the left line's, the right line's */
    uint32_t dm_pl, dm_pr;               /* the delay's modulation (fx_bus.c dly_mod): the two LFOs' phases (left, right tap) */
    int32_t dm_xl, dm_xr, dm_dev;        /* .. the two taps' offsets now (Q16 samples) and the depth reached (Q8 samples; glides, 0 = at rest) */
    int32_t cho_dq;                      /* the chorus's depth reached (Q8; fx_bus.c: it glides over a block, no jump of the read point) */
    uint8_t cho_on;                      /* .. cho_dq holds one (0: the first block takes its depth at once) */
    int32_t cho_bl, cho_br, cho_lpl, cho_lpr;   /* the BBD chorus (from DUELL 1.4; fx_bus.c cho_put, cho_tap): the low-passes before the left and the right line, the left and right taps' low-passes after them */
    uint32_t cho_n;                      /* .. its faint hiss's generator */
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    int32_t lo_lp, lo_lpr, lo_k, lo_g;   /* the reverb's LOW CUT (fx_bus.c rev_locut): the low-passes (Q12, left and right), its coefficient now (Q20) and the filter's share (Q12; 0 = off) */
    uint8_t rtype;                       /* the reverb model running (rtype_run: 0 ROOM, 2 HALL, 5 PLATE) */
    uint16_t pl_w[10];                   /* PLATE: its ten lines' write indices (rev_plate; the right's diffusers in rev_x share 0..3's), */
    int32_t pl_lp[2], pl_le[2];          /* .. the two loops' low-passes and their steps' remainders, */
    uint32_t pl_ph1, pl_ph2;             /* .. the two read points' sines (0.5 Hz, 0.3 Hz) */
    uint16_t cho_z;                      /* 0.2.21 (fx_bus.c cho_zrun): the chorus's run of zero input samples (saturates at CHO_ZRUN: the whole line is 0) */
    uint8_t byp;                         /* L/RRY 1.1 BYPASS of the REVERB: 1 = skipped, its buffers cleared (fx_bus.c rev_byp) */
    uint8_t cho_zs;                      /* .. 1: this block's chorus input is all 0 and the whole line was 0 before it: fx_buses_m leaves the chorus out (its output is 0) */
} fxs_t;
static fxs_t fx;
static int32_t lo_buf[CTL], lo_bufr[CTL];        /* the reverb low cut's output block, left and right (fx_bus.c rev_locut) */
static uint8_t byp_blk;                          /* L/RRY 1.1 BYPASS of the shared effects as this block saw them (mix_sends copies byp_sh once; BYS_*) */
static int32_t byp_cg = 32768;                   /* .. the CHORUS's input gain (Q15), the same ramp */
static int32_t byp_dg = 32768;                   /* .. the DELAY's return and feedback gain (Q15): ramps down to 0 and back over 8 blocks (mix_sends) */
#define SV_DFB (clamp(song.g[G_DFDBK] + mod_dfb, 0, 120) * 230)   /* (owner 2026-11-24: + the matrix's DELAY FEEDBACK, mod.c mod_dfb) */
#define SV_CDEP (clamp(song.g[G_CDEPTH], 0, 127) * 6)            /* (2026-12-02: held to 127, the chorus's lines are a half each) */
/* (REVERB TYPE as it plays, ROOM / HALL / PLATE: params.c rtype_run) */

/* HALL (G_RTYPE 2, 1.2): a smooth, dense, stereo reverb, again in ROOM's buffers (its few states and one block
 * of work in the pool, no .bss). ROOM's 4 combs each ring on their own (the metallic tone); here every echo
 * goes round 8 lines that all feed each other, and they run at half the rate (22.05 kHz: the same memory holds
 * twice the time, so twice the resonances, at half the work; the tail stops near 10 kHz, as a hall's air
 * does). The send (every other sample of it, low-passed 1 2 1; ROOM's level) -> a low cut (~110 Hz: no boom
 * in a long tail) -> 2 allpass diffusers (rev_ap: a drum's click smeared into a burst) -> into the 8 lines
 * (rev_comb, mutually prime lengths, 21 .. 34 ms). Lines 1, 2, 4, 7 are read through slow sines (+-HL_MOD
 * samples, between samples; 0.37 or 0.74 Hz, each in its own phase): the resonances drift instead of ringing.
 * Lines 0, 3, 5, 6, read at their ends, go through a one-pole low-pass (DAMP: the mixing takes every echo
 * through them); every
 * line through its gain (from its length: all decay alike; RT60 below the damping 0.5 s at SIZE 0, 4 s at
 * 90, 9 s at 127; ~2.4 s heard at 90 with DAMP 60); then the 8 x 8 mixing: a conference matrix (Paley,
 * order 8: every line feeds the 7 others, +-1 each, none itself: no flutter at a line's own length), with
 * the send added. Stereo out: left lines 0 3 4 -7, right 1 2 5 6 (sums spread over the matrix's rows). STEREO IN (2026-12-02): the send's middle
 * goes into every line as ever, its side (left minus right, its own low cut and diffusers in rev_x) into the left lines and out of the right ones.
 * Back to 44.1 kHz between samples. Rounding: the lines' gains round to the nearest (0.2.29: the
 * quiet lines too, hall_end: the tail decays as it should down to the lines' last LSB and then ends in exact silence),
 * and the low-passes keep their steps' remainders (no offset). */
#define HL_NL 8u                         /* lines */
#define HL_NAP 2u                        /* diffusers */
#define HL_NC (CTL / 2u)                 /* a block at half the rate */
#define HL_MOD 8                         /* the taps' swing, samples (read 2 .. 18 samples short of the end) */
#define HL_LPM 0x69u                     /* the lines with a low-pass */
#define HL_KD(d) (32767 - (d) * 180)     /* its coefficient (Q15) for DAMP d: none at 0 .. ~1 kHz at 127 */
#define HL_OUT 4                         /* the outputs' gain: the level of ROOM's tail */
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};   /* (+1 each: the mirror) */
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};               /* Q14: 0.7, 0.625 */
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / 2u &&
               131 + 307 <= sizeof rev_u.ap / 2u && 131 + 307 <= REV_X_N, "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
typedef struct {                         /* HALL's state (in the pool: no .bss); PLATE uses x, xs, m, s too */
    uint16_t i[HL_NL], d[HL_NAP], ds[HL_NAP];   /* the lines' write indices, the diffusers' (the middle's, the side's) */
    int32_t lp[HL_NL], le[HL_NL];        /* the low-passes and their steps' remainders */
    int32_t x, m, s, hp, he;             /* the send's last sample (PLATE: the left's), its low cut and that step's remainder; the
                                          * last mid and side out (half rate) */
    int32_t xs, hps, hes;                /* the side's last sample (PLATE: the right's), its low cut and that step's remainder */
    int16_t g[HL_NL], sz;                /* the lines' gains / sqrt(7) (Q14), for SIZE sz - 1 (0: none yet) */
    uint32_t ph;                         /* the taps' drift */
    int32_t bx[HL_NC], bs[HL_NC], l[HL_NC], r[HL_NC];   /* the block at half the rate: the diffused middle, the diffused side, left, right */
    int16_t y[HL_NL][HL_NC];             /* the lines' ends, then what goes back into them */
} hall_t;
static hall_t hl __attribute__((section(".pool")));


#include "master_stage.c"                         /* L/RRY: the master stage (limiter, soft clip, DC blocker, MASTER knob law), moved out of fx.c unchanged */

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static const uint8_t DIV48[7] = {32, 64, 4, 144, 72, 36, 18};   /* 4T 2T 32T 2D 4D 8D 16D in 1/48 quarter notes (div >= 10) */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static uint32_t beat_samples(void)
{
    return clock_src() && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter * DIV48[(div - 10u) % 7u] / 48u;
}

#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

static uint32_t delay_samples(void)
{
    uint32_t s = div_samples((uint32_t)song.g[G_DTIME]);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

/* HALL's helpers: m / 2^sh rounded towards zero (a product that feeds back must not floor: a loop of floors
 * holds an offset and a little noise for ever) */
static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
/* 2^-x, x Q16 (0 .. 16): Q15 (32768 at x = 0). 2^-x = 2^u / 2^(i + 1), u = 1 - frac(x); 2^u by a cubic (1e-4) */
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
/* the lines' gains (hall_gains): fx_bus.c */

/* an allpass diffuser over x[0 .. n) from q (its next samples, no wrap): its state rounded towards zero */
static inline void hall_ap(int16_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + sh_tz(y * g, 14);
        q[i] = (int16_t)clamp(v, -32768, 32767);
        x[i] = y - ((v * g + 8192) >> 14);
    }
}
/* a line's end over y[0 .. n) from b (no wrap; b[n] is still the line's: its mirror at the end): between b[i]
 * and b[i + 1], f / 256 of the way (rounded to the nearest: it stays between the two), times its gain g (Q14), rounded to the nearest.
 * L/RRY 0.2.29 (owner, T0226: M07 FINAL REEL's hall tail "cut like a noise gate"): until 0.2.28 a quiet line (two samples' sum under 32,
 * HL_LOUD) rounded its gain's product towards zero instead, so that the tail would end in exact silence; at a line of a few LSB that is a
 * loss of up to 1 / 6 a pass (0.374 x 15 = 5.6 -> 5), and the tail fell from its natural ~15..22 dB/s to ~200 dB/s once it was ~50 dB down
 * (the wet bus at -53 dBFS, the output at -60 with MASTER at the default; tests/hall_tail_test.c). Rounded to the nearest everywhere, the tail
 * decays at its own rate to ~-75 dBFS and still ends in exact silence: the products of a line of 1 LSB round to 0 (0.374 < 0.5), the
 * diffusers' states and the low-passes' remainders go towards zero, and no limit cycle was found (288 renders: SIZE 0..150, DAMP 0..127,
 * noise / 100 Hz / 5 kHz / an impulse at 0 .. -60 dBFS: all silent within 12 s) */
static inline void hall_end(const int16_t *b, int32_t f, int16_t *y, uint32_t n, int32_t g)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        y[i] = (int16_t)(((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g + 8192) >> 14);
}
/* a line's end over y[0 .. n) from b (no wrap), through the low-pass (kd, Q15; the state *lp and its step's
 * remainder *le), times its gain g (rounded as hall_end's) */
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
/* the block's HL_NC samples of a circular buffer of len from index d in at most two runs, no wrap inside them:
 * body with s (the run's start in the block) and k (its length); d moves on */
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))   /* the drift: 0.37 Hz (even lines), 0.74 Hz (odd) */

/* PLATE (G_RTYPE 5, 0.2.14): a plate reverb, again in ROOM's two buffers (no RAM of its own but 48 bytes of state a bus), stereo like HALL
 * (STEREO in and out since 2026-12-02: the left into the tank's first half, the right into its second, fx_bus.c rev_plate). Based on the reverb of the CHOMPI firmware (MIT; CHOMPI Club,
 * <https://github.com/CHOMPI-Club/CHOMPI>, firmware/chompi-tape/code/src/reverb.h and fx_engine.h), which is Emilie Gillet's plate reverb of
 * Mutable Instruments Rings / Clouds (MIT, Copyright 2014 Emilie Gillet; the Griesinger plate of Dattorro's paper): see LICENSING.md,
 * LICENSES/MIT-CHOMPI.txt and NOTICE.md. Rewritten here as integer code for L/RRY (Q15 coefficients, 16-bit lines, no float).
 *   the send (each side) -> 4 allpass diffusers in series (the right's in rev_x) -> a figure-eight tank of two halves that feed each other: half 1 reads line 9 at a
 *   drifting point (+-14 samples, a sine of 0.3 Hz), times the loop gain, a one-pole low-pass (DAMP), two allpasses, and writes line 6; half 2
 *   reads line 6 at a point drifting at 0.5 Hz, the same, and writes line 9. The output: the signal each half has after its two allpasses, times 2:
 *   left from half 1, right from half 2 (two different points of the tank: decorrelated, wide).
 * It runs at half the rate (22.05 kHz: the send 1 2 1 low-passed every other sample, the outputs between samples, as HALL) with CHOMPI's line
 * lengths x 0.273 (x 0.546 x the half rate): the ten lines (5,911 samples with their mirror sample) fill the 4,937 + 997 samples of ROOM's two buffers
 * (rev_comb: lines 0 4 5 6 8 9, 4,929; rev_u.ap: lines 1 2 3 7, 982). The tank's two halves are 138 and 114 ms long.
 *   SIZE   the loop gain g = 2^(-2.08 * 2^(-SIZE / 37.6)) (0.24 at 0, 0.76 at 90, 0.87 at 127, 0.90 at most), the tail's length:
 *          RT60 about 0.5 s at 0, 3 s at 90, 6 s at 127 (as the host comparison fitted it to HALL's)
 *   DAMP   the loops' low-pass: 0.81 (Q15 26668, ~2.8 kHz a pass) at 60, the comparison's setting; open (1.0) at 0, 0.30 (~1 kHz) at 127
 *   The diffusion (0.41) is fixed. Rounding: the loop gain's product towards zero and the low-passes keep their steps' remainders (the tail
 *   ends in exact silence, no offset); the allpasses (coefficient under 0.5) round to the nearest. Every line value is clamped to 16 bits. */
#define PL_N 10u
#define PL_LEN_SUM (42 + 59 + 88 + 145 + 597 + 735 + 1230 + 690 + 601 + 1724)
static const uint16_t PL_LEN[PL_N] = {41, 58, 87, 144, 596, 734, 1229, 689, 600, 1723};   /* the lines (+1 sample each: the mirror) */
static const uint16_t PL_OFF[PL_N] = {0, 0, 59, 147, 42, 639, 1374, 292, 2604, 3205};     /* where each starts in its buffer */
#define PL_ONB 0x8Eu                     /* the lines in rev_u.ap (the others in rev_comb) */
#define PL_KAP 13562                     /* the diffusion, Q15 (0.414: CHOMPI's knob 0.7) */
#define PL_IN 1548                       /* the send's gain into the lines, Q12 (ROOM's send level x CHOMPI's input gain 0.6 x 8: the lines use their bits) */
#define PL_INC1 97397u                   /* the read points' sines a tick (22.05 kHz): 0.5 Hz, */
#define PL_INC2 58438u                   /* .. 0.3 Hz (2^32 a turn) */
#define PL_DEP1 2795                     /* their depth, Q8 samples (10.9 and 13.7), */
#define PL_DEP2 3494
#define PL_BASE1 ((1229 * 256) - PL_DEP1 - 256)   /* .. the reads' centre, Q8 (the longest read reaches the line's last sample) */
#define PL_BASE2 ((1723 * 256) - PL_DEP2 - 256)
_Static_assert(PL_LEN_SUM == 5911 && 42 + 597 + 735 + 1230 + 601 + 1724 <= sizeof rev_comb / 2u && 59 + 88 + 145 + 690 <= sizeof rev_u.ap / 2u,
               "PLATE in ROOM's buffers");
_Static_assert(CTL % 2u == 0u, "PLATE: half the rate");
#define PL_XOFF0 0u                      /* the right's four diffusers in rev_x (2026-12-02): lines 0..3 again, with their mirrors */
#define PL_XOFF1 42u
#define PL_XOFF2 (42u + 59u)
#define PL_XOFF3 (42u + 59u + 88u)
_Static_assert(42 + 59 + 88 + 145 <= REV_X_N, "PLATE's right diffusers in rev_x");
#define PL_MQ(a, k) ((((a) * (k)) + 16384) >> 15)       /* (Q15 product, to the nearest: |a| < 2^16, k < 2^15) */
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
/* the loop gain for SIZE s (Q15) */
static __attribute__((noinline)) int32_t plate_gain(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)clamp(s, 0, 160) * 1743u), g = exp2_neg((q * 8519u) >> 11);
    return (int32_t)(g > 29491u ? 29491u : g);
}
/* the low-pass coefficient for DAMP d (Q15) */
static int32_t plate_damp(int32_t d)
{
    d = clamp(d, 0, 127);
    return d <= 60 ? 32767 - d * 6099 / 60 : 26668 - (d - 60) * 16838 / 67;
}

/* the delay line b (index mask m) read at the position p (Q16: the sample index in the high half), linear between the two
 * neighbours; p = (k << 16) is b[k]. The delay's modulation reads with it (fx_bus.c dly_mod) */
static inline int32_t dly_tap(const int16_t *b, uint32_t m, uint32_t p)
{
    uint32_t i = p >> 16;
    int32_t c0 = b[i & m], c1 = b[(i + 1u) & m];
    return c0 + (((c1 - c0) * (int32_t)((p >> 8) & 255u)) >> 8);
}
/* L/RRY 0.2.25 OVERLOAD GUARD (SPEC 6.3; automatic, always on, nothing stored). When the audio is near its limit, by the voice shedding's own
 * measure (audio.c shed_check: two halves in a row over SHED_PCT, 92 %, of their time), it engaged; back after the meter's load (song.cpu_q8, the CPU
 * bar's figure) has stayed under 70 % for ~3 s. It used to run the delay's RANDOM / OCT UP as the plain delay; those modes are gone (2026-12-02), so it
 * changes nothing in the sound now: it only counts (the bench, the console, budget.c's measured window). Not shown on ABOUT any more; flash code only */
static uint8_t ovl_lite;                 /* 1: the guard is engaged */
static uint16_t ovl_calm;                /* halves in a row with the meter's load under 70 % while engaged */
static uint32_t ovl_count;               /* times it engaged since power-on (the console) */
#define OVL_CALM_Q8 179u                 /* 70 % in the meter's Q8 (256 = the whole half): the bar's amber */
#define OVL_CALM_HALVES ((3u * FS + HALF_FRAMES / 2u) / HALF_FRAMES)   /* ~3 s of halves (1034) */
/* once a half (audio.c shed_check): over = the SHED_PCT rule held (two halves in a row), q8 = the meter's load */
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
static struct { int32_t r[CTL], l[CTL]; } mixlr HOTG_BSS;   /* the pair in one pinned object (core.h HOTG_BSS): the hot PERFORM / delay code reaches the left as the right + 128 */
#define mix_r (mixlr.r)
#define mix_l (mixlr.l)   /* (the mix: defined here for the effects, which add their returns to it) */

/* THE EFFECT CHAIN (owner 2026-11-23: "it's not a send effect anymore ... just effects", "just one mix"): CHORUS -> DELAY -> REVERB in series, each with ONE MIX,
 * its wet / dry balance. The three MIXes are the part's P_CHOR, P_DLY, P_REV (the ids the send levels had: the matrix, the locks, MORPH and the CCs reach them
 * as before). The law (ch_w / ch_d): 0 .. 50 % the dry stays at full level and the wet comes up to full; 50 .. 100 % the wet stays full and the dry goes down
 * to 0. So below 50 % a MIX is exactly what the send level was (the conversion of old patches: upreset.c fx_chain_conv). The chorus's input and the reverb's
 * are scaled by their wet gains (the effects are linear in their input); the delay's wet gain is its return's (ch_wd: the loops' dmix). The dry gains:
 * fx.c mix_sends scales the dry mix, and the chorus's output that leaves the delay stage (ch_dd: the loops, fx_bus.c) */
static int32_t ch_dd = 32768, ch_wd;    /* this block's DELAY dry and wet gains (Q15) */
static int32_t ch_dm;                   /* -1: the delay takes the chorus's output this block; 0: the delay is silent (MIX 0 or bypassed: no input, so no old echo waits in its line) */
#define CH_G(a, g) ((int32_t)(((int64_t)(a) * (g)) >> 15))   /* a x a Q15 gain (64 bits: a chorus sample reaches 2^16) */
static inline int32_t ch_w(int32_t v) { v = clamp(v, 0, 127) * 516; return v > 32768 ? 32768 : v; }           /* the wet gain of MIX v (0..127) */
static inline int32_t ch_d(int32_t v) { v = (127 - clamp(v, 0, 127)) * 516; return v > 32768 ? 32768 : v; }   /* the dry gain */

/* the buses (fx_bus.c) on their globals */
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

/* the chorus and the delay over one block, STEREO (2026-12-02): chl / chr the chorus's input (the mix's left and right at its wet gain), dyl / dyr the delay's
 * (at the chorus's dry gain); their returns are added to the mix (mix_l, mix_r). The delay's MODE as it runs: DIGITAL or PING-PONG (dly_mode_run) */
static uint32_t delay_split(void);
static uint32_t dly_mode_run(void)
{
    return song.g[G_DMODE] >= DMD_PING ? (uint32_t)DMD_PING : (uint32_t)DMD_DIGITAL;   /* (a stored RANDOM or OCT UP, gone 2026-12-02: PING-PONG) */
}
/* THE DELAY IDLE (owner 2026-12-02: "if I bypass the fx or put the mix on 0, or all 3 fx, the voice number doesn't grow ... Yes, fix it"): with its MIX at 0
 * (the wet gain and its glide at 0) or its BYPASS all the way on, the delay takes nothing in and gives nothing out. It still runs until its echoes have died:
 * every sample written into its lines stayed under DLY_QUIET (about -78 dB) for a whole line (DLY_HALF samples, the longest time), so the lines hold nothing
 * louder (a MIX that the matrix or MORPH swings through 0 keeps its echoes, as before). Then it is not run: the chorus runs alone (fx_bus.c cho_only) and the
 * lines are cleared DLY_CLR samples a block (16 blocks for both), so when it comes back it starts from silence. If it comes back before they are clear, the
 * rest is cleared at once. dly_idle tells the note counter (budget.c bd_global) */
#define DLY_CLR 4096u
#define DLY_QUIET 4
static uint8_t dly_idle;
static uint32_t dly_clr;                                /* the samples of the lines cleared so far (DLY_LEN: all) */
static uint32_t dly_qn;                                 /* the samples in a row written under DLY_QUIET while nothing goes in or out */
static void fx_chain(const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr, uint32_t n)
{
    uint32_t pp = dly_mode_run() == DMD_PING;           /* (L/RRY, SPEC 5c.2: PING-PONG, the lines feed each other) */
    uint32_t off = !ch_dm && !mulq15(ch_wd, byp_dg), w0 = fx.dly_w, i;   /* (no input this block and its return at 0) */
    cho_zrun(chl, chr, n);                              /* (0.2.21: the chorus lines' zero run, before any path writes them) */
    if (off && dly_idle) {
        if (dly_clr < DLY_LEN) {
            uint32_t k = DLY_LEN - dly_clr < DLY_CLR ? DLY_LEN - dly_clr : DLY_CLR;
            memset(dly_buf + dly_clr, 0, k * sizeof dly_buf[0]);
            dly_clr += k;
        }
        cho_only(chl, chr, n);
        if (song.g[G_DMDEP] > 0 || fx.dm_dev)
            dly_mod_skip(delay_split(), n);             /* (its wobble moves on: fx_bus.c dly_mod_skip) */
        fx.dly_w += n;                                  /* (the write point and the feedback low-passes as from silence) */
        fx.dly_lp = fx.dly_lpr = 0;
        return;
    }
    if (!off) {
        if (dly_idle && dly_clr < DLY_LEN)              /* (back: the lines silent first) */
            memset(dly_buf + dly_clr, 0, (DLY_LEN - dly_clr) * sizeof dly_buf[0]);
        dly_idle = 0;
        dly_qn = 0;
    }
    if (song.g[G_DMDEP] > 0 || fx.dm_dev)               /* (the delay's modulation: fx_bus.c dly_mod) */
        fx_buses_mod(delay_split(), chl, chr, dyl, dyr, n, pp);
    else
        fx_buses_m(delay_split(), chl, chr, dyl, dyr, n, pp);
    fx.cho_zs = 0;                                      /* (fx_bus.c cho_zrun: the flag is for this block only) */
    if (off) {                                          /* (the samples this block wrote into both lines: all quiet, or the count starts again) */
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

/* HOST TESTS ONLY (no firmware code calls it; the compiler drops it): the chain as the tests knew it before 2026-12-02, a mono input to every effect. The chorus's
 * input cho_in and the delay's dly_in go into both sides, then the reverb's rev_in (when given) into both sides; the returns are measured on an empty mix: wet
 * gets their middle ((L + R) / 2), rev_side their side ((L - R) / 2), hl_side_t is 1. */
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

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> INSERT -> EQ -> mute -> DUCK -> level / pan / sends -> buses -> master; out: stereo Q15 */
/* MIXSPLIT job 2: the block's shared control state, read ONCE per block (blk_snap, in mix_block after the event stage and PERFORM's begin) into
 * this struct. The parts' stages (part_voice .. part_mix, mix_spread, pfx_*, perf_mute*) and mix_gather receive it by pointer and only read it:
 * perf_*: volatile) cannot change between the parts. Nothing in it is written by a part. mix_sends and mix_master still
 * read the live variables: nothing writes them between the parts and those stages.
 *   snd_st  MODULES SENDS state    mods_off  MODULES switches
 *   perf_*, pf_*  PERFORM: the knobs, the effects running, the parts whose mute is on (pf_mute) and the mute's goal gain Q15 (mute_tg: 0 held, 32768 free)
 *  
 *   (the voice budget, voice.c voices_busy / voice_room, is not in it: only the event stage uses it, live, a note-on changes it inside the block; counting it
 *   every block costs 10 host instructions a sample for a value no part stage reads) */
typedef struct {
    uint8_t snd_st, mods_off;
} blockstate_t;

/* L/RRY 0.2.14 GLO > MODULES, SENDS (core.h MODS_SENDS): the state of the shared buses (mix_block, snd_step below). SND_ON: as ever, bit for bit.
 * SND_FADE: the returns
 * glide out over 993 samples (22.5 ms, the MODE dip's slope) against the dry mix, or back in when ON comes again before the end. SND_OFF:
 * the parts send nothing, the buses and the side mixes are skipped, the output is the dry mix; its first blocks clear the lines (the
 * delay line a DM_CHUNK a block, then the chorus and reverb lines) so an ON starts the buses from silence, no stale tail. */
enum { SND_ON, SND_FADE, SND_OFF };
static uint8_t snd_st;                   /* SND_* */
static uint8_t snd_clr;                  /* SND_OFF: the delay line's chunks cleared so far; DLY_LEN / DM_CHUNK + 1: all the lines clear */
static int32_t snd_x;                    /* SND_FADE: the returns' share taken away, Q15 (0 the whole return, 32768 none) */
static int32_t snd_dl[CTL], snd_dr[CTL]; /* SND_FADE: this block's dry mix (before the buses) */
static uint8_t snd_panic;                /* STOP ALL (seq.c stop_all): a one-shot SENDS OFF, FADE then the lines cleared, then back to the user's own state */
static uint32_t snd_off(void) { return ((mods_off & MODS_SENDS) != 0u) || snd_panic; }   /* the buses to be off: the user's switch or the panic */

static __attribute__((noinline)) void events_block(uint32_t n);   /* seq.c (a function of its own: mix_events) */
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL];
static int32_t send_cr[CTL], send_dr[CTL], send_rr[CTL];   /* 2026-12-02 (stereo): the right sides of the chorus's, the delay's and the reverb's inputs (send_c / _d / _r: the left); wet stays 0 (the returns go into the mix) */
/* MIXSPLIT job 2: each part adds its block into ITS OWN accumulators (pacc: the dry mix l / r, the three sends sc / sd / sr). A part ASSIGNS its block into them (no clear, no read-modify-write; a send at 0 is left alone and flagged off in pacc_on);
 * a silent part writes nothing. mix_gather then sums the parts' that are on into the globals above (mix_l,
 * whatever order the parts ran. */
typedef struct {
    int32_t l[CTL], r[CTL];
    int32_t sc[CTL], sd[CTL], sr[CTL];
} part_acc_t;
_Static_assert(sizeof(part_acc_t) == 5u * CTL * sizeof(int32_t), "part_acc_t is five arrays of CTL");
static part_acc_t pacc;
static uint8_t pacc_on;                          /* the part wrote its accumulators this block: bit 0 l / r, bits 1..3 the sends sc / sd / sr that are not 0, (a silent part writes none: mix_gather skips it) */

/* floor(sqrt(x)) (twin_graph.c reads it too) */
static uint32_t sw_isqrt(uint32_t x)            /* floor(sqrt(x)) */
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

/* BASS MONO (L/RRY 0.2.19, the page MASTER; the owner's request for clubs and vinyl): the master below a chosen frequency in mono, stereo above it,
 * so the wide effects (chorus, SPREAD, PING-PONG, the reverbs) do not smear the low end. The side (L - R) goes through a 2-pole
 * Butterworth high-pass (12 dB/oct, -3.01 dB at the printed Hz); the part of the side it takes out is moved from the two channels, L - d / 2
 * and R + d / 2, so L + R is not touched (below the corner L = R = the mid). The wet bus (mono: the same on both) is no side, so it is not read.
 * Where: the end of mix_block's mix (after the sends, PERFORM and the MODE's dip), before master_out (MASTER's gain is linear: the order with it does not
 * matter; then the DC blocker, the limiter, the soft clip). USB audio and the
 * DAC are the one output (uac_tap reads it): both get it. stage would mix them): it does not run there, and its state is cleared where the mix switches (dm_lines_clear).
 * OFF: not a bit of code run (bm_sel and bm.a both 0: mix_block's one test), the mix bit for bit as before. ON from OFF the share a (Q15)
 * fades in over 1024 samples (23 ms, 32 a sample) with the filter running from rest; OFF fades it out, then the state is dropped. A change of the
 * corner moves the coefficients 1/16 of the way a block (11.6 ms) and in straight lines inside it (as perform.c pf_chan: the same trapezoidal
 * state-variable filter, coefficients Q30, states x 1024, products 32 x 32 -> 64 bits). The table: g = tan(pi f / 44100), a1 = 1 / (1 + g (g + sqrt 2)),
 * a2 = g a1, a3 = g a2 (33 constants, kept here and checked by tests/bassmono_test.c) */
/* BM_N (core.h): the corners 40 .. 400 Hz in 1/3-octave steps (R10 series), value 1..BM_N; 0 = OFF */
#define BM_SH 10                                     /* the states carry 10 more bits than the signal */
#define BM_XMAX (1 << 18)                            /* the side's clamp (8 x full scale: x 1024 within 2^28) */
#define BM_K 1518500250                              /* the damping sqrt 2, Q30 */
#define BM_FADE 32                                   /* the share's ramp a sample, Q15 */
static const int32_t BM_C[BM_N][3] = {
    {1069423538, 3047349, 8683},      {1068346683, 3805356, 13554},     {1066948392, 4788485, 21491},
    {1065122619, 6070236, 34595},     {1062978650, 7572568, 53946},     {1060304755, 9441989, 84081},
    {1056572595, 12043408, 137278},   {1052323346, 14994082, 213644},   {1047035795, 18649137, 332167},
    {1040201639, 23345989, 523971},   {1031331827, 29395934, 837869},
};
static volatile uint8_t bm_sel;                      /* the setting now (ui_input copies it every frame): 0 OFF, 1..BM_N the corner */
static struct { int32_t c[3], z0, z1, a; } bm;       /* the coefficients now (Q30), the states, the share (Q15; 0 = at rest) */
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
    if (sel) {                                           /* the corner: from rest at once, else 1/16 of the way a block and a line inside it */
        const int32_t *ct = BM_C[(sel - 1u) % BM_N];
        int32_t df[3], j;
        if (!a)
            a1 = ct[0], a2 = ct[1], a3 = ct[2], z0 = z1 = 0;
        df[0] = ct[0] - a1, df[1] = ct[1] - a2, df[2] = ct[2] - a3;
        for (j = 0; j < 3; j++)
            df[j] = df[j] > -16 && df[j] < 16 ? df[j] : df[j] >> 4;
        if (df[0] > -32 && df[0] < 32 && df[1] > -32 && df[1] < 32 && df[2] > -32 && df[2] < 32) {
            a1 += df[0], a2 += df[1], a3 += df[2];       /* (a step too small for a line: taken at once, 3e-8 of a coefficient) */
        } else {
            d1 = n == CTL ? df[0] >> CTL_LOG2 : df[0] / (int32_t)n;
            d2 = n == CTL ? df[1] >> CTL_LOG2 : df[1] / (int32_t)n;
            d3 = n == CTL ? df[2] >> CTL_LOG2 : df[2] / (int32_t)n;
        }
    }
    if (a == 32768 && at == 32768 && !(d1 | d2 | d3)) {  /* steady: the one loop */
        for (i = 0; i < n; i++) {
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            low >>= 1;
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    } else {                                             /* the corner or the share moving */
        for (i = 0; i < n; i++) {
            a1 += d1, a2 += d2, a3 += d3;
            a += clamp(at - a, -BM_FADE, BM_FADE);
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            low = mulq16(low, (uint32_t)a);              /* (half of low x a / 32768) */
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    }
    bm.c[0] = a1, bm.c[1] = a2, bm.c[2] = a3;
    bm.a = a;
    bm.z0 = a || sel ? z0 : 0;                           /* (faded out: at rest, the state dropped) */
    bm.z1 = a || sel ? z1 : 0;
}
/* MASTER STEREO WIDTH (L/RRY 0.2.23, the page WIDTH; the owner's request). A mid / side width on the mix: WIDTH 0..200 %, 100 = as it is (the stage
 * is not run: bit for bit), 0 = mono, 200 = the side twice as loud. The mid (L + R) is never touched, so the mono sum stays exactly what it was at every setting; only the side
 * (L - R) moves, by k = (WIDTH - 100) / 100 of itself: L + d, R - d with d = k x side / 2.
 *   wider (k > 0): only the side above the crossover, 125 Hz (a 2-pole Butterworth high-pass of the side: BASS MONO's filter and its 125 Hz coefficients, BM_C[WD_XO]),
 *                  so the bass is never made wider;
 *   narrower (k < 0): the whole side (no filter): toward mono it narrows the bass too, which is always safe.
 * Where: after the MODE's dip and before BASS MONO, so BASS MONO, when it is on, still has the last word below its corner (a wide mix stays mono there), then COMP sees the
 * mix as it will be heard. The wet bus (mono: the same on both sides) has no side, so it is not read. calls it there and dm_lines_clear drops its state). k glides WD_GLIDE a sample (0 -> +-100 % in 23 ms): no click; back at 100 % k ends at 0 exactly, the crossover's
 * states are dropped and the gate shuts */
#define WD_XO 5u                                        /* the crossover: BM_HZ[5] = 125 Hz */
#define WD_GLIDE 32                                     /* k's step a sample, Q15 */
static volatile uint8_t wd_sel = 100;                   /* the setting (ui_input copies it every frame): 0..200 %, 100 = neutral */
static struct { int32_t k, z0, z1; } wdn;               /* k now (Q15: -32768 .. 32768), the crossover's states */
static __attribute__((noinline)) void width_stage(uint32_t n)
{
    uint32_t i, w = wd_sel <= 200u ? wd_sel : 100u;
    int32_t kt = ((int32_t)w - 100) * 32768 / 100, k = wdn.k, z0 = wdn.z0, z1 = wdn.z1, s, x, v1, v2, v3, low, d;
    const int32_t a1 = BM_C[WD_XO][0], a2 = BM_C[WD_XO][1], a3 = BM_C[WD_XO][2];
    if (k == kt && k < 0) {                              /* steady, narrower: the whole side */
        for (i = 0; i < n; i++) {
            d = (int32_t)(((int64_t)(mix_l[i] - mix_r[i]) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
        z0 = z1 = 0;
    } else if (k == kt) {                                /* steady, wider: the side above the crossover */
        for (i = 0; i < n; i++) {
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) << BM_SH;
            BM_STEP;
            d = (int32_t)(((int64_t)(s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    } else {                                             /* k gliding (the filter runs on both sides of 100 %: no seam where k changes sign) */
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
    wdn.z0 = k ? z0 : 0;                                 /* (back at 100 %: at rest, the states dropped) */
    wdn.z1 = k ? z1 : 0;
}
#undef BM_STEP

/* 256 x log2 and 65536 x 2^-x tables for the graphs and the twin filter's picture (ui_graph.c, twin_graph.c) */
static const uint8_t LOG2_TAB[128] = {   /* 256 log2(1 + (i + 1/2) / 128): the fraction of an octave of an amplitude, i = the top 7 bits after the leading 1 */
    1, 4, 7, 10, 13, 16, 18, 21, 24, 26, 29, 32, 34, 37, 40, 42,
    45, 47, 50, 52, 55, 57, 60, 62, 65, 67, 69, 72, 74, 77, 79, 81,
    84, 86, 88, 90, 93, 95, 97, 99, 102, 104, 106, 108, 110, 112, 114, 117,
    119, 121, 123, 125, 127, 129, 131, 133, 135, 137, 139, 141, 143, 145, 147, 149,
    151, 153, 155, 156, 158, 160, 162, 164, 166, 168, 169, 171, 173, 175, 177, 178,
    180, 182, 184, 185, 187, 189, 191, 192, 194, 196, 198, 199, 201, 203, 204, 206,
    208, 209, 211, 212, 214, 216, 217, 219, 220, 222, 224, 225, 227, 228, 230, 231,
    233, 234, 236, 238, 239, 241, 242, 244, 245, 247, 248, 249, 251, 252, 254, 255,
};
static const uint16_t EXP2_TAB[129] = {   /* 32768 2^(-i / 128): the gain of i / 128 octave of reduction, Q15 */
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
/* 256 x log2 of an amplitude >= 1: the leading one by clz, the next 7 bits into the table (+-0.03 dB) */
static inline int32_t q8_log2(uint32_t a)
{
    uint32_t n = 31u - (uint32_t)__builtin_clz(a);
    uint32_t f = n >= 7u ? (a >> (n - 7u)) & 127u : (a << (7u - n)) & 127u;
    return (int32_t)(n << 8) + LOG2_TAB[f];
}
/* 65536 x 2^(-e / 256), e in Q8 octaves of reduction (negative: a boost, down to -510); a half step of interpolation */
static inline int32_t q8_exp2(int32_t e)
{
    int32_t n = e >> 8, f = e & 255, i = f >> 1, y = EXP2_TAB[i];
    y -= ((y - (int32_t)EXP2_TAB[i + 1]) * (f & 1)) >> 1;
    return n >= 0 ? (n > 16 ? 0 : (y << 1) >> n) : (y << 1) << -n;
}

#define DM_CHUNK 8192u                  /* the delay line's samples cleared a silent block (8 blocks: 5.8 ms) */

/* PING-PONG: the delay time halved until it fits a half of the line (a note value of the tempo stays one: 1/4 -> 1/8 ..) */
static uint32_t delay_split(void)
{
    uint32_t s = delay_samples();
    while (s >= DLY_HALF)
        s >>= 1;
    return s;
}

/* L/RRY 0.2.14 MODULES (SENDS: snd_* above; PART FX: pfx_* below): the fades' step a sample, Q15: 993 samples, 22.5 ms (993 samples a step, as the old mode dip) */
#define MF_STEP 33
/* STOP ALL's flush (0.2.14): the same machinery as SENDS OFF, asked once by seq.c stop_all: the returns fade out (22.5 ms), the delay line (dly_buf),
 * the chorus and both reverb buses are cleared (~6.5 ms), the sends fade back in over silent lines (22.5 ms).
 * SENDS OFF is not changed (snd_step ends the panic and goes on with the user's switch). A second press during it starts it again */
/* SENDS OFF: the lines to silence (snd_step, after the delay line's chunks). The buses' part of dm_lines_clear: the limiters,
 * width and PERFORM's lines are not the sends' and keep their state */
static __attribute__((noinline)) void snd_lines_clear(void)
{
    memset(cho_buf, 0, sizeof cho_buf);
    rev_clear();
    fx.dly_lp = fx.dly_lpr = 0;
    fx.lo_lp = fx.lo_lpr = fx.lo_k = fx.lo_g = 0;       /* (SENDS ON again: the low cut from rest) */
    fx.cho_bl = fx.cho_br = fx.cho_lpl = fx.cho_lpr = 0;   /* (the BBD chorus's low-passes from rest) */
}
/* once a block, before the parts, while SENDS is OFF or not at rest (mix_block): ON -> FADE when OFF is asked; FADE -> OFF at its end (or
 * back to ON, faded in again); OFF: the lines cleared, a DM_CHUNK of the delay line a block, then the rest (9 blocks, ~6.5 ms); ON asked
 * after that: FADE from silent lines (the chorus's and the delay's first return glides in, no step) */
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
            snd_st = SND_ON;                            /* (faded back in) */
        else if (off && snd_x >= 32768) {
            snd_st = SND_OFF;                           /* (faded out: from now on skipped) */
            snd_clr = 0;
        }
        return;
    }
    if (snd_clr <= DLY_LEN / DM_CHUNK) {                /* OFF: the lines to silence first (and stays OFF until they are) */
        if (snd_clr < DLY_LEN / DM_CHUNK)
            memset(dly_buf + (uint32_t)snd_clr * DM_CHUNK, 0, DM_CHUNK * sizeof dly_buf[0]);
        else
            snd_lines_clear();
        snd_clr++;
        return;
    }
    snd_panic = 0;                                      /* (STOP ALL's flush is done: the user's own state from here, OFF stays OFF) */
    off = (mods_off & MODS_SENDS) != 0u;
    if (!off) {
        snd_st = SND_FADE;                              /* ON again: the buses from silence, their return faded in */
        snd_x = 32768;
    }
}
/* SND_FADE, after the buses: the mix = the dry mix (snd_dl, snd_dr) + the buses' contribution (all they added to mix_l / mix_r and wet) x the
 * return's share, a sample at a time toward OFF (none) or ON (all); wet folded in (mix_block adds it to both channels) */
static __attribute__((noinline)) void snd_fade(uint32_t n)
{
    uint32_t i;
    int32_t x = snd_x, st = snd_off() ? MF_STEP : -MF_STEP;
    for (i = 0; i < n; i++) {
        uint32_t g;
        x = clamp(x + st, 0, 32768);
        g = (uint32_t)(32768 - x) << 1;                 /* (Q16: 65536 the whole return, exactly) */
        mix_l[i] = snd_dl[i] + mulq16(mix_l[i] + wet[i] - snd_dl[i], g);
        mix_r[i] = snd_dr[i] + mulq16(mix_r[i] + wet[i] - snd_dr[i], g);
        wet[i] = 0;
    }
    snd_x = x;
}

/* The part's gain, Q12 (L/RRY 0.2.19, owner 2026-10-15): the sound's PATCH TRIM times the MIXER LEVEL, as a real synth does: both are the same
 * 0.5 dB steps (LEVEL_Q12, 112 = 0 dB = 4096), so the product is their dB sum. A mixer level at unity (112) leaves the trim exactly (a * 4096 >> 12 = a): a part plays
 * at its trim as the one old LEVEL played. The product is held to the top of the table (+7.5 dB: LEVEL_Q12[127]), the headroom the stages after it were made for
 * (a loud chord x gain stays inside 32 bits); it binds only where the trim and the mixer together are above +7.5 dB. 0 in either = silent. One call a block, out of
 * line (the hot mix functions keep their size) */
static inline int32_t lvl_of(int32_t trim, int32_t level)
{
    int32_t g = ((int32_t)LEVEL_Q12[trim & 127] * (int32_t)LEVEL_Q12[level & 127]) >> 12;
    return g > (int32_t)LEVEL_Q12[127] ? (int32_t)LEVEL_Q12[127] : g;
}
static __attribute__((noinline)) int32_t part_lvl(const track_t *t) { return lvl_of(t->p[P_TRIM], 112); }   /* (owner 2026-11-23: L/RRY plays one patch, so no MIXER LEVEL: the part plays at its PATCH LEVEL alone; P_LEVEL is kept, unread, so no format moves) */
/* PAN without a zipper (L/RRY 0.2.24, owner: a PAN turned from the editor or the knob crackled). The part's STORED pan is followed in Q8 (pan_x, pan x 256) a block at a
 * time: 5/16 of what is left each block, the rest snapped under 1/16 of a step (a step of the knob is smooth within ~13 ms, a jump across the whole range within ~30 ms);
 * a silent part takes the new pan at once (nothing to click). The matrix's offset on PAN (mod_begin writes the modulated value for the block) is added on top as it was:
 * a modulated pan steps per block exactly as before, so every render of before is bit for bit the same while the stored pan does not move. In the plain (no SPREAD) mix
 * the gains of a moving block go in a straight line from the block before's gains (pan_g) to this block's; mix_spread (hot) takes the Q8 pan and steps once a block
 * (its gains are the Q8 pan >> 2: the same numbers as pan x 64). pan_follow is not hot code */
static int32_t pan_x;                            /* the stored PAN as the mix has it, Q8 */
static int32_t pan_g[2];                         /* the plain mix's gains the last block ended at (gl, gr; Q12) */
static uint8_t pan_gv;                           /* .. valid (the block before was a plain sounding block) */
static __attribute__((noinline)) int32_t pan_follow(int32_t stored, int silent)
{
    int32_t tg = stored << 8, d = tg - pan_x;
    if (silent || (d > -16 && d < 16)) {
        pan_x = tg;
        return 0;
    }
    pan_x += (d * 5) >> 4;           /* (fine: the SPREAD mix, whose gains step once a block (hot code, no ramp): 1/8 of what is left, ~30 ms for a knob step) */
    return 1;
}
/* the one part's block context, built by part_voice and handed on by pointer. Nothing here is state across blocks (that lives in track_t
 * and in the part's variables: pan_x / pan_g / pan_gv, dist_x / dist_live, pfx_x, duck_st, ins[], the EQ states, pf.mg).
 *   t, n          the part (trk), the block's samples
 *   b             the part's block: pscr.buf (core.h), mono, Q15 x voices (written by part_voice, in place through part_fx, read by part_mix)
 *   acc           the part's own accumulators (pacc): part_mix and mix_spread add into these, mix_gather sums the parts' later
 *   scr           the part's scratch (pscr)
 *   bs            the block's shared control state, read once (blockstate_t above): the stages only read it
 *   pan_st        the STORED pan before the matrix writes the block's (pan_follow);  dist_st  the stored SAT likewise (dist_follow)
 *   pan_mv        the pan is on its way (part_fx -> part_mix: the gains ramp)  pq  the pan this block mixes at, Q8
 *   fxm           PART FX mode (PFX_RUN / PFX_FADE / PFX_SKIP)  spread  SPREAD runs for this part (pscr.spread_on) */
typedef struct {
    track_t *t;
    int32_t *b;
    part_acc_t *acc;
    part_scr_t *scr;
    const blockstate_t *bs;
    uint32_t n;
    int32_t pan_st, pan_mv, pq;
} mixpart_t;

/* PAN, PATCH LEVEL and the sends moved by the MATRIX without a step (L/RRY 0.2.25, the matrix round; the study's PAN 613 -> 19, PATCH LEVEL 575 -> 17, DLY send
 * 385 -> 11 thousandths of the peak): mod_begin writes the modulated values once a block, so the plain mix's gains (left / right, the level, the three sends)
 * stepped at the block boundary, a click on a jump and a 1.4 kHz zipper under an LFO. While a matrix route moves one of them (mod.c mod_mixmv), and one block
 * after it stops (the step back to the stored value), the plain mix takes all six in a straight line from the values the block before ended at to this
 * block's. A part with no such route mixes as ever (bit for bit); the stored pan's own follower (pan_follow) is unchanged. Not the SPREAD mix (mix_spread is
 * hot code: its gains still step a block, as before). 1 .. 15 host instructions a sample while the values move; flash code */
static int32_t mx_lv MXR_BSS, mx_sd[3] MXR_BSS;   /* the level and the sends the plain mix's last block ended at (mod.c MXR_BSS: a section of their own) */
static uint8_t mx_ok MXR_BSS;                    /* .. valid (the block before was a plain or SPREAD sounding block) */
/* ------------------------------------------------------------------------------------------------------------------------------
 * MIXSPLIT (0.2.25 test line, job 1 of the second-core work). mix_block is a
 * chain of stages with explicit inputs and outputs, each a function of its own (noinline), the arithmetic of each exactly what was inline
 * in mix_block (renders bit for bit; tests/mixsplit_test.c):
 *   mix_events    EVENTS  notes, sequencer, arp, MIDI, clock, the MODE and SENDS state machines. Control: writes the voices' note state, the
 *                         parts' parameters and the mode/sends flags; reads and writes no audio buffer. Runs before the parts, never between
 *   per part, in this order (mix_part below), the data in a mixpart_t:
 *   part_voice    VOICES  the part's voices into its pscr buf (mod_begin first: the matrix's values into t->p), or the silent way out
 *   part_rest     (silent part) the effects' state at rest, the pan and SAT taken at once; mod_end; nothing is mixed
 *   part_fx       EFFECTS PAN / SAT follow, DUCK key, SAT (track_dist), INSERT, EQ, PERFORM's MUTE, the DUCK, PART FX crossfade (or
 *                         mix_spread, which also mixes: SPREAD); in place on the part's buf
 *   part_mix      LEVEL, PAN into the part's own accumulators pacc (dry mix, sends) and the part's peak
 *   mix_gather    GATHER  the parts' accumulators summed, in a fixed order, into mix_l / mix_r / send_*
 *   mix_master    MASTER  PERFORM's master, the MODE's dip, WIDTH, BASS MONO, COMP, the level, the DC blocker, limiter and soft Reads mix_l / mix_r / wet, writes out
 * The parts' stages share nothing but the scratch and accumulators named in each stage's comment; in one core and the order matters only where the comments say so.
 * ------------------------------------------------------------------------------------------------------------------------------ */

/* VOICE stage. Reads: t (voices, parameters, envelope and LFO state), the matrix and MORPH values (morph_begin has already written the
 * block's values into t->p; mod_begin adds the matrix's), song.g's shared voice settings (tune, MIDI bend, vage), dm_split. Writes: the part's buf
 * (via b), t's voices / envelopes / LFOs / tail, mod (the part in its window: shared scratch, one part at a time), the SPREAD scratch.
 * Returns 1 when the part sounds (a voice, or the DIST / INSERT / EQ tail running out), 0 when silent (part_rest then follows) */
static __attribute__((noinline)) int part_voice(mixpart_t *m, track_t *t, uint32_t n, const blockstate_t *bs)
{
    int32_t *b = pscr.buf;
    m->t = t;
    m->n = n;
    m->b = b;
    m->acc = &pacc;
    m->scr = &pscr;
    m->bs = bs;
    pacc_on = 0;                                 /* (the part has not written its accumulators: part_mix / mix_spread do, a silent part not) */
    m->pan_st = t->p[P_PAN];                             /* (0.2.24: the STORED pan before the matrix writes the block's; pan_follow) */
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
    return track_render(t, b, n) != 0;
}

/* SILENT part (part_voice returned 0): a part with no voice sounding costs the LFO tick and a cleared buffer only (after the DIST tail has run
 * out). Writes: t's EQ / INSERT / PART FX / DUCK state at rest,
 * pan_x, dist_x, dist_live, pan_gv, pf.mg (PERFORM's MUTE gain), duck_st and, for DUCK SRC PART, duck_st.key
 * t->p[P_PAN / P_FREE_33] as stored again (mod_end). No audio buffer is touched */
static __attribute__((noinline)) void part_rest(mixpart_t *m)
{
    track_t *t = m->t;
    int32_t pan_st = m->pan_st;
    pan_follow(pan_st, 1);                       /* (silent: the pan at once) */
    pan_gv = 0;
    mx_ok = 0;                                      /* (0.2.25: the matrix's mix ramp starts again from this block's values) */
    if (MODW(t).on)
        mod_end(t);
}

/* EFFECT stage (the part's insert chain), on the part's block b in place. Reads: t's parameters (SAT, INSERT, EQ, DUCK, PAN), the block's snapshot (mods_off for PART FX,
 * block before), the morph's / matrix's values already in t->p. Writes: b (the part's buf), t's INSERT / EQ / SAT states, pan_x, dist_x,
 * dist_live[pp], pfx_x[pp], pscr.dry / dryd (the part's own), pscr.sbuf (SPREAD), duck_st[pp] (its own key follower: read by part_end puts the stored back), and with SPREAD the whole mix (mix_spread:
 * the part's pacc, t->peak: see part_mix). Fills m->fxm, m->pan_mv, m->pq for part_mix */
static __attribute__((noinline)) void part_fx(mixpart_t *m)
{
    track_t *t = m->t;
    int32_t pan_mv, pq;
    pan_mv = pan_follow(m->pan_st, 0);
    pq = pan_x + ((t->p[P_PAN] - m->pan_st) << 8);  /* the pan this block mixes at, Q8: the smoothed stored pan plus the matrix's offset as it was */
    m->pan_mv = pan_mv;
    m->pq = pq;
}

/* MIX stage (the plain, no SPREAD, part: with SPREAD part_fx's mix_spread has done this). The part's block into the dry mix and the sends.
 * Reads: b (the part's buf), t's LEVEL / TRIM / CHOR / DLY / REV / PEAK, snd_st, dm_split, the pan state (pan_g,
 * pan_gv). Writes (assigns, into the part's OWN accumulators pacc): l, r, sc, sd, sr,
 * pan_g, pan_gv, t->peak. */
/* L/RRY 4.3a: the stereo mix of a part. The part's two channels (pscr buf = left, bufR = right) times the part's level and the part's PAN as a balance (the far side down, the near one as it is: the
 * plain mix's gains), each channel on its own: no mono, no pan of a mono sum. The level and the two gains go in a straight line from the block before's values to this block's (mix_ramp's way, always:
 * a steady part gives the constants, a matrix route or a knob on level / pan never steps). Peak: the louder channel.
 * The effects (core.h LRRY_FX_SENDS 1): no sends since 2026-11-23 (the chain, fx.c ch_*): the part gives its three MIXes as this block has them (ch_v) and whether the chain runs (ch_on).
 * LRRY_FX_SENDS 0: l and r only (pacc_on 1), as before */
#if LRRY_FX_SENDS
static int16_t ch_v[3];                          /* the chain's MIXes (P_CHOR, P_DLY, P_REV) as the part's last block had them */
static uint8_t ch_on;                            /* 0: MODULES SENDS OFF or the part's SENDS BYPASS: the chain passes the dry as it is */
static uint8_t ch_fresh = 1;                     /* 1: the gains start at this block's values (the part sounds again: mx_ok was 0; as the matrix's mix ramp) */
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
    int32_t glq = gl0 * 65536, grq = gr0 * 65536, dgl = ((gl - gl0) * 65536) / ni, dgr = ((gr - gr0) * 65536) / ni;   /* (multiplies, not shifts: the steps are negative) */
    int32_t lq = lv0 * 256, dl = ((lvl - lv0) * 256) / ni;
#if LRRY_FX_SENDS
    ch_v[0] = (int16_t)t->p[P_CHOR], ch_v[1] = (int16_t)t->p[P_DLY], ch_v[2] = (int16_t)t->p[P_REV];   /* the chain's MIXes as this block has them (the matrix, MORPH: the part's window) */
    ch_on = (uint8_t)(m->bs->snd_st != SND_OFF && !(byp_m & BY_SEND));
    ch_fresh |= (uint8_t)!mx_ok;
#endif
    pacc_on = 1u;                                   /* (written; the sends below add their bits) */
    for (i = 0; i < n; i++) {
        int32_t l, gli, gri, xl, xr, a;
        lq += dl; glq += dgl; grq += dgr;
        if (i + 1u == n) {                              /* (the last sample on this block's values exactly) */
            l = lvl, gli = gl, gri = gr;
        } else {
            l = lq >> 8, gli = glq >> 16, gri = grq >> 16;
        }
        /* both products as multiply-high (lrry_mac.h): floor(a x b / 2^k) exactly as the plain (a x b) >> k, but with no int32 intermediate. The plain products wrapped for a loud
         * part (part sum x LV4(level) at 2^31, xl x gli at 2^31): LV4 is under 2^12 (level at most +7.5 dB), gli at most 4096, so b << 18 fits and a x 16 (a x 4) fits for |a| under 2^27 (2^29) */
        xl = LRRY_MULH(bl[i] * 16, LV4(l) << 18);       /* = (bl x LV4(l)) >> 10 */
        xr = LRRY_MULH(br[i] * 16, LV4(l) << 18);
        a = xl < 0 ? -xl : xl;
        if (a > pk)
            pk = a;
        a = xr < 0 ? -xr : xr;
        if (a > pk)
            pk = a;
        ac->l[i] = LRRY_MULH(xl * 4, gli << 18);        /* = (xl x gli) >> 12 */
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

/* the end of a sounding part's window: the stored SAT back (mod_end below also does), then the matrix's stored values */
static inline void part_end(const mixpart_t *m)
{
    if (MODW(m->t).on)
        mod_end(m->t);                                  /* the stored values back */
}

/* one synth part into the dry mix and the sends: its stages in order (a part with no voice sounding costs the LFO tick and a cleared buffer only).
 * The callers' morph_begin / morph_end bracket it (mix_block); this function is the one place that fixes the order of a part's stages */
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
#include "twocore_run.c"                             /* L/RRY TWO-CORE, split by voice (L/RRY 4.3b): the job core 1 plays (voices 4..7) and the runner */
#endif

/* GATHER stage, after the part and before mix_sends: the part's accumulators that were written this block (pacc_on: bit 0 l / r, bits 1..3 the sends sc / sd / sr that are
 * not 0) into the globals the send stage and the master read: mix_l, mix_r, send_*. A silent part wrote nothing: the arrays
 * are 0, as the clear at the head of a block used to leave them */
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

/* the HOME oscilloscope (ui_graph.c graph_scope): every other sample of the left channel. MENU > DISPLAY > SCOPE (1.2,
 * Discussion #165): OUT (0, the default) what goes out, after MASTER (audio.c audio_block, before the click); MIX the
 * mix before MASTER (and before SPEAKER EQ and the limiter), at the level MASTER at its top gives, so its
 * size does not follow the volume. The click is in neither */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static int16_t scope_buf_r[SCOPE_N];                    /* the right channel, same slots (HOME's rings, ui_graph.c graph_rings) */
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)                         /* (((x >> 2) * MASTER_FULL) >> 10 is x) */
    {
        uint32_t sw = scope_w++ & (SCOPE_N - 1u);
        scope_buf[sw] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
        scope_buf_r[sw] = (int16_t)clamp(mix_r[i] + wet[i], -32767, 32767);
    }
}

/* EVENT stage: everything that is not audio and runs at the head of a block. events_block (seq.c: MIDI in, notes, the sequencer, the arp, the
 * clocks, the PUMP DUCK's beat count), then the MODE's step (the dip, dm_step) and MODULES SENDS' (snd_step). Reads: the MIDI / USB queues,
 * the transport, song.*. Writes: the voices' note state (t->v, envelopes, midi_bend), the parts' parameters (t->p, via the sequencer, CCs
 * and the morph's queue), duck_st[].ph / run / pos, dm_*, snd_st, mod_dk. It touches NO audio buffer (mix_l, send_*, pscr.buf, ...), so it
 * can run on the core that owns the events while the other core renders: its outputs are the parts' and the buses' controls the
 * render stages then read (see MIXSPLIT_NOTES.md). Takes and gives no audio data */
static __attribute__((noinline)) void mix_events(uint32_t n)
{
    events_block(n);
#if LRRY_FX_SENDS
    if (snd_st != SND_ON || (mods_off & MODS_SENDS) || snd_panic)
        snd_step();                                     /* L/RRY 0.2.14 MODULES SENDS: OFF, fading, clearing its lines */
#endif
}

/* the buffer x times a gain that goes in a line from g0 to g1 (Q15) over the block (BYPASS of the chorus and the delay) */
static __attribute__((noinline)) void byp_scale(int32_t *x, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        x[i] = mulq16(x[i], (uint32_t)(g0 + (g1 - g0) * (int32_t)(i + 1u) / (int32_t)n) << 1);
}
/* SEND stage, STEREO (2026-12-02): the effect chain on the mix's left and right. Reads: song.g (the effects' settings), snd_st, the MIXes. Writes: mix_l, mix_r (the
 * returns are added to them: so ANALOG WARMTH, WIDTH and everything after see the whole sound), snd_dl / snd_dr (a SENDS fade's dry copy), the effects' lines and
 * states (the pool: the one owner of each). wet[] stays 0 */
static int32_t ch_g[5] = {0, 32768, 32768, 0, 32768};   /* the gains the last block ended at: chorus wet, chorus dry, chorus x delay dry, reverb wet, reverb dry (Q15) */
static int32_t ch_rg = 32768;                    /* the REVERB's BYPASS as a gain (32768 = on), the same 8-block ramp as the chorus's and the delay's */
/* x = g x s, g in a line from g0 to g1 over the block (Q15; a step a sample, no division in the loop); g 0 at both ends: x all 0 */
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
/* x times a gain in a line from g0 to g1 (Q15), left alone when both are 1 */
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
/* THE REVERB IDLE (owner 2026-12-02, as the delay's above): with its MIX at 0 nothing goes in; its tail plays out as before (the model runs on its own
 * output into its own buffers, then that is added to the mix), and once the tail has stayed under REV_QUIET (about -78 dB
 * of a full chorus sample, 2^16) for REV_QBLK blocks (~93 ms) the buffers are cleared and the model is not run until a sound goes in again: it starts from
 * silence, as after its BYPASS. rev_idle tells the note counter (budget.c bd_global). Its BYPASS (fx_bus.c rev_byp) works as before */
#define REV_QUIET 8
#define REV_QBLK 128u
static uint8_t rev_idle;
static uint16_t rev_quiet;
static uint32_t rev_resting(void) { return rev_idle || fx.byp; }   /* (the note counter: the reverb not run, MIX 0 at rest or its BYPASS: budget.c bd_global) */
static int32_t rev_tl[CTL], rev_tr[CTL];                /* (its own: rev_stage's model switch and BYPASS fade use the parts' scratch) */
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
    if (snd_st == SND_FADE) {                           /* (MODULES SENDS changing: the dry mix kept, snd_fade below) */
        memcpy(snd_dl, mix_l, n * sizeof mix_l[0]);
        memcpy(snd_dr, mix_r, n * sizeof mix_r[0]);
    }
    byp_blk = byp_sh;                                   /* L/RRY 1.1 BYPASS of CHORUS / DELAY / REVERB: each effect's wet goes down in 8 blocks (a line) and its dry back up to full, the tail of each stops (the reverb: fx_bus.c rev_byp) */
    {
        int32_t cg = byp_cg, dg = byp_dg, ct = (byp_blk & BYS_CHO) ? 0 : 32768, dt = (byp_blk & BYS_DLY) ? 0 : 32768, rt = (byp_blk & BYS_REV) ? 0 : 32768;
        cg += clamp(ct - cg, -4096, 4096);
        byp_dg = dg + clamp(dt - dg, -4096, 4096);
        ch_rg += clamp(rt - ch_rg, -4096, 4096);
        byp_cg = cg;
    }
    if (snd_st == SND_OFF) {                            /* (MODULES SENDS OFF: no effect, the dry as it is) */
        ch_g[0] = ch_g[3] = 0, ch_g[1] = ch_g[2] = ch_g[4] = 32768;
        return;
    }
    {                                                   /* this block's gains: MIX (ch_v) through the law, an effect bypassed or the chain off: its wet 0, its dry full */
        int32_t vc = ch_on ? ch_v[0] : 0, vd = ch_on ? ch_v[1] : 0, vr = ch_on ? ch_v[2] : 0, dc, dd, dr;
        dc = 32768 - CH_G(32768 - ch_d(vc), byp_cg);
        dd = 32768 - CH_G(32768 - ch_d(vd), byp_dg);
        dr = 32768 - CH_G(32768 - ch_d(vr), ch_rg);
        g[0] = CH_G(ch_w(vc), byp_cg), g[1] = dc, g[2] = CH_G(dc, dd), g[3] = ch_w(vr), g[4] = dr;
        {                                               /* (2026-11-26, bench LRRY-CRACKLE: the delay's loops hold these two for a whole block, so a MIX step (MORPH, a knob) was a step of the
                                                         * dry and the echo level and clicked: they glide, ~6 ms as the pitch bend, a quarter of the way each block, landing exactly) */
            int32_t wt = ch_w(vd), e;
            if (ch_fresh)
                ch_dd = dd, ch_wd = wt;                 /* (the part sounds again: start at this block's values, as ch_g) */
            e = dd - ch_dd;
            ch_dd += e > 0 ? (e < 4 ? e : (e + 3) / 4) : (e > -4 ? e : (e - 3) / 4);
            e = wt - ch_wd;
            ch_wd += e > 0 ? (e < 4 ? e : (e + 3) / 4) : (e > -4 ? e : (e - 3) / 4);
            ch_dm = CH_G(wt, byp_dg) > 0 || CH_G(ch_wd, byp_dg) > 0 ? -1 : 0;   /* (the input stays open while the echo level glides down) */
        }
    }
    if (ch_fresh)
        memcpy(ch_g, g, sizeof g), ch_fresh = 0;
    /* 1 CHORUS: its input the dry's left and right at its wet gain; the delay's input the dry at the chorus's dry gain (the loops add the chorus's output);
     * the dry mix at the chorus's and the delay's dry gains */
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
    /* 1 + 2 CHORUS and DELAY (one pass of the loops): their returns into the mix */
    fx_chain(send_c, send_cr, send_d, send_dr, n);
    /* 3 REVERB: its input the left and the right of all that (at its wet gain), the rest at its dry gain, then its return into the mix */
    ch_take(send_r, mix_l, n, ch_g[3], g[3]);
    ch_take(send_rr, mix_r, n, ch_g[3], g[3]);
    ch_scale(mix_l, n, ch_g[4], g[4]);
    ch_scale(mix_r, n, ch_g[4], g[4]);
    if (ch_g[3] | g[3]) {                               /* (a sound goes in: the reverb as always) */
        rev_idle = 0, rev_quiet = 0;
        rev_stage(send_r, send_rr, mix_l, mix_r, n);
    } else if (!rev_idle)
        rev_tail(n);                                    /* (nothing goes in: its tail plays out, then it stops: rev_tail) */
    memcpy(ch_g, g, sizeof g);
    if (snd_st == SND_FADE)
        snd_fade(n);                                    /* (MODULES SENDS: the effects' share of the mix toward OFF or ON) */
#else
    (void)n;                                            /* L/RRY (core.h LRRY_FX_SENDS 0): no effects; wet[] stays 0 (nothing else writes it), mix_l / mix_r are the dry mix */
#endif
}

/* ANALOG WARMTH (owner 2026-11-26, from DUELL 1.4 fx.c, unchanged in its sound; DUELL research/analog-warmth-study_2026-11-24.html, B): the master's analog stage,
 * at the playing patch's ANALOG WARMTH (ROUTING K4, P_WARMTH, 0..100 %; mix_master reads it every block into aw_sel). After WIDTH and BASS MONO, before the level, the limiter and the soft clip.
 * Per side: a low lift (a one-pole low-pass at ~96 Hz added back, up to +3.4 dB), a soft saturation with a bias (the uneven curve: even harmonics; (tanh(g (x + b)) - tanh(g b)) / g,
 * unity for small signals), a gentle top roll-off (a one-pole low-pass, ~14 kHz at 50 %, ~10 kHz at 100 %) and a DC blocker (~7 Hz: the bias's offset). The amount glides
 * (0.29 s over the whole range, aw.a, Q8 of a %); the stage blends in from the dry signal over its first 10 % so a start or a stop never clicks; at 0, at rest, it is not run
 * and its states are dropped (the mix bit for bit as before) */
static uint8_t aw_sel = AW_DEF;                         /* the patch's value this block (mix_master; budget.c reads it): 0..100 %, 0 = off */
static struct { int32_t a, lp[2], top[2], dx[2], dy[2]; } aw = {AW_DEF << 8};   /* (at power-on already at the default: nothing sounds yet, so no glide is needed, and every render starts alike) */
static __attribute__((noinline)) void warm_stage(uint32_t n)
{
    int32_t tgt = (aw_sel <= 100u ? (int32_t)aw_sel : 0) << 8, a, g, ginv, bias, s0, sh, c, k;
    uint32_t i, ch;
    aw.a += clamp(tgt - aw.a, -64, 64);                 /* (a block: 64 / 25600 of the range) */
    a = aw.a;                                           /* 0 .. 25600 */
    if (!a) {
        memset(&aw, 0, sizeof aw);
        return;
    }
    g = 4096 + a * 5734 / 25600;                        /* drive, Q12: 1.0 .. 2.4 */
    ginv = 16777216 / g;                                /* 1 / drive, Q12 */
    bias = a * 7864 / 25600;                            /* 0 .. 0.24 of full scale (32768) */
    s0 = softclip((bias * g) >> 12);
    sh = a * 17039 / 25600;                             /* the low lift's share, Q15: 0 .. 0.52 (+3.4 dB) */
    c = 32768 - a * 7864 / 25600;                       /* the top roll-off's coefficient, Q15: 1 .. 0.76 */
    k = a >= 2560 ? 32768 : a * 32768 / 2560;           /* the blend from dry over the first 10 % */
    for (ch = 0; ch < 2u; ch++) {
        int32_t *b = ch ? mix_r : mix_l, lp = aw.lp[ch], top = aw.top[ch], dx = aw.dx[ch], dy = aw.dy[ch];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], u, y, d;
            d = (x << 8) - lp;                          /* (the low-pass with 8 more bits: ~96 Hz, 1/64 - 1/512 a sample) */
            lp += (d >> 6) - (d >> 9);
            u = clamp(x + (((clamp(lp >> 8, -200000, 200000) >> 1) * sh) >> 14), -200000, 200000);   /* (in 32 bits: 100000 x 17039; (u + bias) x g: 207864 x 9830) */
            y = (((softclip(((u + bias) * g) >> 12) - s0) * ginv) >> 12);
            top += (((y - top) >> 1) * c) >> 14;
            y = top - dx + dy - (dy >> 10);             /* the DC blocker */
            dx = top;
            dy = y;
            b[i] = k == 32768 ? y : x + ((((y - x) >> 4) * (k >> 4)) >> 7);   /* (in 32 bits for any mix) */
        }
        aw.lp[ch] = lp, aw.top[ch] = top, aw.dx[ch] = dx, aw.dy[ch] = dy;
    }
}

/* DJ FILTER (owner 2026-12-01: the CUTOFF macro, "patch + DJ filter"): on the whole output (the dry mix and the return), after WIDTH, BASS MONO and ANALOG WARMTH, before the level, limiter and soft clip.
 * The CUTOFF knob (FM-1: the MORPH page's KNOB 1, lrry_mcut; the Force: its CUTOFF macro, LRRY_DJ_AMT) moves the patch's filters (lrry_cut_on) and this:
 * - two one-pole low-passes (12 dB an octave) from 18 kHz at -1 down to 35 Hz at -100, + two one-pole high-passes from 20 Hz at +1 up to 5.9 kHz
 * at +100 (DJ_LP / DJ_HP: the coefficient 1 - e^(-2 pi f / 44100), Q16, a step of 1 %). It glides in and out over 10 ms (dj_k); at 0, once out, nothing runs (no cost, no voice taken); the states
 * start again from the signal when it comes back (low-pass: the sample, high-pass: 0). */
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
extern volatile int8_t lrry_mcut;                       /* (fx.c, the MORPH page's CUTOFF knob: defined below) */
static int8_t lrry_mcg;                                 /* the knob's amount as it sounds: glides to lrry_mcut (lrry_cut_on, below) */
#ifndef LRRY_DJ_AMT
#define LRRY_DJ_AMT() ((int32_t)lrry_mcg)
#endif
static int32_t dj_st[2][2];                             /* [channel][stage], the low-passes' states with 8 more bits */
static int8_t dj_was;                                   /* the amount the filter runs at (0: off); a change of side or from 0 starts the states again */
static int32_t dj_k;                                    /* the filtered share of the output, 0..DJ_ONE: it glides, so the stage never switches in or out at once */
#define DJ_ONE 32768
#ifndef DJ_GLIDE
#define DJ_GLIDE 74                                     /* (DJ_ONE / 441: in and out over 10 ms; owner 2026-12-02: "When I change the cutoff from 1 to 0, it clicks a little bit": the stage switched off in one sample, the jump from the filtered sound to the plain one) */
#endif
static void dj_stage(int32_t *l, int32_t *r, uint32_t n)   /* l, r: the output, summed (the dry mix + the return) */
{
    int32_t a = clamp(LRRY_DJ_AMT(), -100, 100), g, ch, i, k0 = dj_k, k = k0, to;
    if (!a && !dj_was)
        return;
    if (a && dj_was && (a < 0) != (dj_was < 0))
        a = 0;                                          /* (a change of side: the old side glides out first, the new one glides in from 0 after it) */
    if (a && !dj_was) {
        for (ch = 0; ch < 2; ch++)
            dj_st[ch][0] = dj_st[ch][1] = a < 0 ? (ch ? r[0] : l[0]) << 8 : 0;
        k0 = k = 0;
    }
    if (a)
        dj_was = (int8_t)a;                             /* (0: the last amount keeps running while it glides out) */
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
                y = x - s0;                             /* (the first high-pass) */
                s1 += (int32_t)(((int64_t)(y - s1) * g) >> 16);
                y -= s1;                                /* (the second) */
            }
            k = k < to ? (k + DJ_GLIDE > to ? to : k + DJ_GLIDE) : (k - DJ_GLIDE < to ? to : k - DJ_GLIDE);
            b[i] = k == DJ_ONE ? y >> 8 : b[i] + (int32_t)(((int64_t)((y >> 8) - b[i]) * k) >> 15);
        }
        dj_st[ch][0] = s0, dj_st[ch][1] = s1;
    }
    dj_k = k;
    if (!a && !k)
        dj_was = 0;                                     /* (out: the stage is off from the next block, no cost) */
}

/* MASTER stages, after the buses: PERFORM's master (when held), the MODE's dip, WIDTH, BASS MONO, COMP, then the level and
 * master_out's DC blocker, limiter and soft clip. Takes mix_l / mix_r (the dry mix with the side returns) and
 * wet (the return), gives out[2n] (interleaved L R). mg: the master level Q12 (the reference MASTER_USB_REF; mix_block);
 * perf: PERFORM at work this block. Reads: song.* (master, WIDTH, BASS MONO, COMP settings), the pf.* / dm_* state. Writes: mix_l, mix_r,
 * wet (PERFORM's stage), the stages' own states (bm, wdn, cmp, the limiter's envelope and DC states: only these stages touch them) and out. */
static __attribute__((noinline)) void mix_master(int32_t *out, uint32_t n, int32_t mg)
{
    uint32_t i;
    uint32_t wds = wd_sel, bms = bm_sel, aws;
    aw_sel = (uint8_t)clamp(mod_aw >= 0 ? mod_aw : trk.p[P_WARMTH], 0, 100);   /* ANALOG WARMTH: the patch's (2026-11-26); a matrix route's value this block (mod.c mod_aw, owner 2026-12-01) */
    aws = aw_sel;
    if (byp_sh & BYS_MST) {                             /* L/RRY 1.1 BYPASS of STEREO MASTER (WIDTH and BASS MONO): the stage's setting reads as neutral for this block, so its own fade takes it out and back in (no click).
                                                         * (owner 2026-12-04: one BYPASS for the stereo panel, "bypassing both width and base mono for easier testing patches"; ANALOG WARMTH, the patch's own colour, no longer drops with it) */
        wd_sel = 100;
        bm_sel = 0;
    }
    if (wd_sel != 100u || wdn.k)
        width_stage(n);                                 /* L/RRY 0.2.23 WIDTH, the master stereo width (100 %: this test only) */
    if (bm_sel || bm.a)
        bass_mono(n);                                   /* L/RRY 0.2.19 BASS MONO (OFF: this test only) */
    if (aw_sel || aw.a)
        warm_stage(n);                                  /* ANALOG WARMTH (2026-11-26, from DUELL 1.4; 0: this test only) */
    wd_sel = (uint8_t)wds;                              /* (BYPASS: the settings back) */
    bm_sel = (uint8_t)bms;
    aw_sel = (uint8_t)aws;
    if (LRRY_DJ_AMT() || dj_was) {                      /* the DJ FILTER (above): the return into the dry mix first, so it filters both */
        for (i = 0; i < n; i++) {
            mix_l[i] += wet[i];
            mix_r[i] += wet[i];
            wet[i] = 0;
        }
        dj_stage(mix_l, mix_r, n);
    }
    for (i = 0; i < n; i++) {
        int32_t l = ((mix_l[i] + wet[i]) * LV4(mg)) >> 10;
        int32_t r = ((mix_r[i] + wet[i]) * LV4(mg)) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

/* the block's snapshot (blockstate_t): called once, after EVENTS and PERFORM's begin, before the first part; plain reads of the variables the parts'
 * stages used to read themselves (the UI-written ones are volatile) */
static __attribute__((noinline)) void blk_snap(blockstate_t *bs)
{
    bs->snd_st = snd_st;
    bs->mods_off = mods_off;
}

/* The MORPH page's KNOB 1 CUTOFF (owner 2026-11-22): -100 .. 100, the middle is the patch as it is. Each block it moves the MULTI's CUTOFF and the
 * TWIN's CUTOFF 2 (only with LINK off: with LINK on it follows the MULTI's) all the way: +100 % the top, -100 % the bottom, from where the patch and MORPH
 * have it (owner 2026-11-24: "the cutoff should be working to a full range"; was half the range), on top of the patch and MORPH, for that block
 * only (lrry_cut_off puts both back), so the cards, the patch and MORPH's ends never change; not saved, 0 at power-on. The Force plugin's CUTOFF
 * macro does the same (mpc/core/lrry_core.c); the plugin has its own macros instead of this knob */
volatile int8_t lrry_mcut;
volatile uint8_t lrry_mcut_snap;                        /* set with a new patch (ui.c): the amount goes to the knob at once, no glide over the new patch */
static int32_t lrry_mca;                                /* the amount as it sounds, x 256 */
#ifndef LRRY_MC_GLIDE
#define LRRY_MC_GLIDE 384                               /* 1.5 % a block (32 samples): the whole range in ~50 ms. Owner 2026-12-02 ("Just fix it"): OCT- + KNOB 1 (back to the middle) or a fast turn moved the patch's filters many steps in one block, a click (Mac: x38 for -40 to 0) */
#endif
static int16_t lrry_mcs[2];
static uint8_t lrry_mcon;
static void lrry_cut_on(track_t *t)
{
    static const uint8_t id[2] = {P_FREEA, P_CUT2};
    int32_t a, k, v, to = (int32_t)lrry_mcut * 256;
    if (lrry_mcut_snap) {
        lrry_mcut_snap = 0;
        lrry_mca = to;
    }
    lrry_mca = lrry_mca < to ? (lrry_mca + LRRY_MC_GLIDE > to ? to : lrry_mca + LRRY_MC_GLIDE) : (lrry_mca - LRRY_MC_GLIDE < to ? to : lrry_mca - LRRY_MC_GLIDE);
    lrry_mcg = (int8_t)(lrry_mca / 256);                /* (toward 0: the DJ FILTER reaches 0 only when the glide has) */
    a = lrry_mca;                                       /* (x 256 from here) */
    lrry_mcon = a != 0;
    if (!lrry_mcon)
        return;
    for (k = 0; k < 2; k++) {
        const param_desc_t *d = track_desc(t, id[k]);
        lrry_mcs[k] = t->p[id[k]];
        if (!d || (k && (t->p[XW_BASE + X_LINK] || t->p[P_TWTYPE] == 6)))   /* (TWIN on COMB, TT_COMB 6: CUTOFF 2 is its TUNE in semitones; moving it stepped the comb's pitch a semitone at a time, heard as jumps: owner 2026-11-30) */
            continue;
        v = clamp(t->p[id[k]], d->min, d->max);
        v += ((a > 0 ? d->max : d->min) - v) * (a < 0 ? -a : a) / 25600;   /* all the way at 100 % (a: x 256) */
        t->p[id[k]] = (int16_t)clamp(v, d->min, d->max);
    }
}
static void lrry_cut_off(track_t *t)
{
    if (!lrry_mcon)
        return;
    t->p[P_FREEA] = lrry_mcs[0];
    t->p[P_CUT2] = lrry_mcs[1];
    lrry_mcon = 0;
}
#ifndef LRRY_MACRO_ON                                   /* the Force plugin's macros (mpc/core/lrry_core.c) replace this: offsets on top of the patch and MORPH for one block */
#define LRRY_MACRO_ON(t) lrry_cut_on(t)
#define LRRY_MACRO_OFF(t) lrry_cut_off(t)
#endif

/* One block, in the stages above: EVENTS, the PARTS (voices, effects, mix), GATHER, SENDS, the meters, MASTER. The order is the data flow: each part
 * clears and adds into its own accumulators (pacc), mix_gather sums them into mix_l / mix_r / send_*, the sends read them, the master reads the sum. The block's frame setup (PERFORM's begin) stays here: a few tests and the PERFORM calls */
static void mix_block(int32_t *out, uint32_t n)
{
#if !LRRY_TWOCORE
    uint32_t i;
#endif
    blockstate_t bs;
    int32_t mg = MIX_MG();                              /* (the device: the default level, MASTER scales the DAC after: audio.c master_dac; host tests: see MIX_MG) */
    STG_RESET();
#if LRRY_PIPELINE
    lrry_m_t0 = TC_TICKS();                             /* (MEASURED COST: the block's start; audio.c audio_block takes core 0's work outside the voices at its end) */
    lrry_m_col = lrry_m_own = 0;
#endif
    mix_events(n);
    blk_snap(&bs);                              /* the shared control state, once: the parts only read it */
#if LRRY_TWOCORE
    tcr_begin(n);
    STG(0);                                             /* L/RRY TWO-CORE, by voice (twocore_run.c): voices 4..7 go to core 1 from inside the part's voice stage (voice.c lrry_render_stage), voices 0..3 stay here */
    {
        int mo = morph_begin(&trk, 1);
        LRRY_MACRO_ON(&trk);
        mix_part(&trk, n, &bs);
        LRRY_MACRO_OFF(&trk);
        if (mo)
            morph_end(&trk);
    }
    tcr_end();                                          /* (the block counted) */
#else
    {                      /* (L/RRY: tracks 3..4 do not render) */
        int mo = morph_begin(&trk, 1);               /* L/RRY MORPH: the fader's values into t->p (morph.c) */
        LRRY_MACRO_ON(&trk);                          /* (the Force plugin's macros on top, for this block; on the unit: nothing) */
        mix_part(&trk, n, &bs);
        LRRY_MACRO_OFF(&trk);
        if (mo)
            morph_end(&trk);                         /* .. and the stored ones back */
    }
#endif
    mix_gather(n, &bs);                                 /* the parts' accumulators into mix_l / mix_r / send_* */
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
