/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* L/RRY core types: the part, its voices, the parameters.
 * One part: its sound (the parameters), its voices and its 64-step pattern; NVOICE sounding voices (voice.c). The sound source
 * is the L/RRY voice (lrry_voice.c), the only one.
 * Sections: sizes, parameters, voices, the part and the song, system. */
#include <stdint.h>
#include "ext.h"            /* L/RRY cloud plan wave 0 (docs/design/CLOUD_FEAT_PLAN.md s3): NX, XV(t,k), the slot names; constants part */

/* ------------------------------------------------------------ sizes --- */
#ifndef LRRY_NVOICE              /* voices per part (owner, 2026-11-01: more than 8 if the unit holds it): 12; -DLRRY_NVOICE=8 builds the old size. The comb line of a voice shrinks with it (LRRY_COMB_LEN),
                                  * the budget's NOTES_MAX and the twocore asserts follow (twocore_run.c) */
#define LRRY_NVOICE 16           /* 2026-11-12 (owner: "why shouldn't we add more voices if we can?"): 16; the COMB lines keep their length (lrry_voice.c LRRY_COMB_LEN) */
#endif
#ifndef LRRY_FX_SENDS            /* owner decision 2026-11-01: L/RRY keeps only DIRT A and DIRT B (per voice) and the master stage (limiter, soft clip, DC blocker, MASTER, master WIDTH). 0 (default): the CHORUS, DELAY and REVERB buses (shimmer, SPACE, the return
                                  * fades and their lines in the pool) are not compiled in or run, STOP ALL has no flush to do, MODULES' SENDS cell is hidden, and budget.c charges none of them (the voices they would have cost are free).
                                  * 1 builds the buses back in (the code stays in fx.c / fx_bus.c). The parameters stay in the table either way (no id moves).
                                  * 2026-11-12 (owner: "give the stereo chorus back", delay and reverb too, with a switch to save voices): 1. fx.c part_mix_st feeds the sends from the stereo mix, GLO shows
                                  * CHORUS, DELAY 1/2 and 2/2, REVERB 1/2 (and 2/2 with TYPE SHIMMER) again (ui.c page_visible), MODULES' SENDS cell switches them OFF (no cost: budget.c charges them only while ON) */
#define LRRY_FX_SENDS 1
#endif
#define NVOICE LRRY_NVOICE       /* voices per part, and the budget shared by all parts */
#if NVOICE > 8                   /* a bit a voice: 8 bits as ever, 16 only in the bench build with more voices */
typedef uint16_t vmask_t;
#else
typedef uint8_t vmask_t;
#endif
#define NSTEP 64
#define PV_LEN 32                /* L/RRY 1.1 (owner: no name is cut for length): the room of a value text that param_format (params.c) or a list name fills, with its 0; the longest name (a two-line RESONANT\nTRAPEZOID, TRI+PULSE\nRING SYNC: 19) is well inside; every buffer given to param_format is PV_LEN */
#ifndef LRRY_TEST_MODE
#define LRRY_TEST_MODE 0        /* L/RRY developer switch (-DLRRY_TEST_MODE=1; env LRRY_TEST_MODE=1 for build.py / web/emu/build.sh / host_tests.sh): 1 builds in MENU > SYSTEM > TEST (the CPU test screen)
                                  * 0 (the release default) leaves it out */
#endif
#ifndef LRRY_BENCH
#define LRRY_BENCH 0            /* L/RRY developer switch (-DLRRY_BENCH=1; env LRRY_BENCH=1 + BENCH_TAG for tools/build.py): 1 builds in MENU > SYSTEM > BENCH, the
                                  * stage-timing bench (src/bench.c, docs/BENCH_GUIDE.md). 0 (every normal build) leaves all of it out: not a byte of it is compiled */
#endif
#ifndef LRRY_PIPELINE
#define LRRY_PIPELINE 1         /* L/RRY cores-pipeline (with LRRY_TWOCORE): the voices run one block ahead of the rest of the block: core 1 renders block N's voices while core 0 does block N-1's mix, master and DAC write
                                 * and block N+1's control; the sound comes out one block (0.725 ms) later, in every mode. 0 = the plain two-core runner (core 0 waits for core 1 inside the block), byte for byte
                                 * as before. twocore_run.c has the design */
#endif
#if !LRRY_TWOCORE
#undef LRRY_PIPELINE
#define LRRY_PIPELINE 0         /* (one core only: nothing to pipeline) */
#endif
#ifndef LRRY_NOLIMIT
#define LRRY_NOLIMIT 0         /* bench-only (build.py with BENCH_TAG, env LRRY_NOLIMIT=1): the NOTES budget gate, the VOICE CAP and the overload shedding never cut a note; the code stays compiled, off */
#endif
#if defined(LRRY_CORE1_PROBE) && LRRY_CORE1_PROBE
#error "LRRY_CORE1_PROBE (BENCH-B's synthetic core 1 rows) is not in this line: two-core stage 1 brings core 1 (twocore.c)"
#endif
#define HALF_FRAMES 128          /* I2S half buffer: 2.9 ms at 44.1 kHz (a key waits 0..1 half, then plays 1 half later) */
#define UP_SLOTS 128u            /* stored patches (upreset.c): shadows of the unit's sounds and user patches, 128 in all */
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
/* The velocity ACCENT LIFT (L/RRY 1.1, release_drafts/VELOCITY_AFTERTOUCH_V1.md): above velocity ACCENT_V0 the envelope opens the filter / the tone
 * (cutoff += envq15 x ACCENT_MAX >> 7). It was one step at 111 (full lift), and it made 24 of 127 sounds QUIETER at a harder key (up to 5 dB). Now it grows
 * linearly from 0 at ACCENT_V0 to ACCENT_MAX (24, as before) at ACCENT_V1 (Q8 weight, 256 at 127): no step. All sites (voice.c twice,
 * voice_chain.c, chain_f2.c) call accent_lift().
 * The falls had these causes (all found by switching one site off in the 127-sound scan, tests/velaccent_test.c):
 *   - the lift always moved a filter's cutoff UP, but only a low-pass opens that way: a high-pass opens DOWN, a band-pass / notch has no opening (the band only
 *     moves). Filter 1 follows its MODE (accent_dir_mode), filter 2 its TYPE (accent_dir_type): LP up, HP down, BP / NOTCH / COMB none. */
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
    return (envq15 * ACCENT_MAX * (int32_t)(((vel - ACCENT_V0) * 256u + 8u) / (ACCENT_V1 - ACCENT_V0))) >> 15;   /* weight Q8: 256 at 127, so the top is the old lift exactly (envq15 <= 32768: below 2^31) */
}
/* which way a filter opens, Q7 of the lift: MODE 0 (LP) +127 .. 64 (BP) 0 .. 127 (HP) -127; filter 2's TYPE (params.c TT_*: OFF 0, LP 1, BP 2, HP 3, NOTCH 4, LADDER 5, COMB 6): LP, LADDER +127, HP -127, rest 0 */
static inline int32_t accent_dir_mode(int32_t mode) { return 127 - 2 * (mode < 0 ? 0 : mode > 127 ? 127 : mode); }
static inline int32_t accent_dir_type(uint32_t ty) { return (ty == 1u || ty == 5u) ? 127 : ty == 3u ? -127 : 0; }
static inline int32_t accent_dir(int32_t lift, int32_t dir) { return (lift * dir) / 127; }
/* L/RRY (owner 2026-11-27: "when it's harder press, it should be louder"; DUELL's ruling of 2026-10-24: loudness never falls as velocity rises). The accent above
 * velocity 110 is a LEVEL: the voice's output gain rises smoothly from 1.0 at 110 to ACCENT_GAIN_Q16 at 127 (the same Q8 ramp as accent_lift). It used to open filter 1
 * (accent_lift, 24 steps at full envelope): with a resonant filter the peak then moved past the note's harmonics and the note came out up to 5 dB QUIETER at a harder key
 * (#11 ONE WITNESS, RES 74). A level cannot do that, whatever the patch's filter or matrix. Q16 multiplier for the voice's output; 0 up to 110 (no change, bit for bit) */
#ifndef ACCENT_GAIN_Q16
#define ACCENT_GAIN_Q16 92572                 /* +3.0 dB at 127 */
#endif
static inline int32_t accent_gain(uint32_t vel)
{
    if (vel <= ACCENT_V0)
        return 0;
    if (vel > ACCENT_V1)
        vel = ACCENT_V1;
    return 65536 + (int32_t)(((int64_t)(ACCENT_GAIN_Q16 - 65536) * (int32_t)(((vel - ACCENT_V0) * 256u + 8u) / (ACCENT_V1 - ACCENT_V0))) >> 8);
}

/* ------------------------------------------------------- parameters --- */
enum {
    F_INT, F_PCT, F_BIPCT, F_TIME, F_LFOHZ, F_CUTOFF, F_DB, F_SEMI, F_ENUM, F_BPM, F_NOTE,
    F_ONOFF, F_OCT, F_STEPS,
    F_FREE_14, F_FREE_15, F_FREE_16, F_FREE_17, F_FREE_18,   /* reserved: the fmt numbers are in the protocol (were the EQ's gain and frequency formats) */
    F_FREE_19, F_FREE_20, F_FREE_21, F_FREE_22,   /* reserved: the fmt numbers are in the protocol (20 was the MIDI trigger setup's note card, removed) */
       /* L/RRY EQ: a gain (-12..+12 dB), the three freqs (a semitone step around 120 Hz /
                                                 * 1 kHz / 8 kHz), Q (1/6 octave steps around 1.0): all 0 at their default */
    F_FILT,                                /* the MULTIMODE FILTER's CUT (L/RRY 0.2.9; 0.2.2's bipolar CUT before): a dial step 0..UF_STEPS shown as its cutoff, Hz / kHz
                                            * (appended: the fmt numbers are in the protocol) */
    F_FMODE,                               /* L/RRY 0.2.9: the MULTIMODE FILTER's MODE, 0 LP .. 64 BP .. 127 HP, shown "LP" "LP>BP" "BP" "BP>HP" "HP" */
    F_LOCUT,                               /* L/RRY 0.2.14: the REVERB LOW CUT, 0 OFF, else its corner in Hz (LOCUT_HZ; 0.2.22: from 1000 Hz in kHz) */
    F_BMONO,                                /* L/RRY 0.2.19: BASS MONO, 0 OFF, 1..BM_N the corner in Hz (BM_HZ), the number big and "Hz" as its unit (a name "100 Hz" is too wide for a card) */
    F_KTRK,                                /* L/RRY 0.2.21: the multimode filter's KEY TRK, -63..+63 shown -100..+100 % (63 = 100 %: one octave of cutoff per octave played) */
    F_FREE_23, F_FREE_24, F_FREE_25, F_FREE_26,   /* reserved: the fmt numbers are in the protocol (were the compressor's THRESH, RATIO, ATTACK, RELEASE) */
    F_TUNEHZ,                              /* L/RRY 0.2.22: MASTER TUNE, the value is the frequency of A4 in 0.1 Hz (TUNE_MIN .. TUNE_MAX), shown "440.0" Hz */
    F_DSEMI,                               /* TWIN FILTER (ext.h, cloud job B): filter 2's OFFSET, whole dial steps shown as semitones with one decimal (a dial step is 0.1103 octave: 1.3236 st), "+1.3" "-83.4" st */
    F_N99,
    F_SAWS, F_SYRAT, F_FMRAT,             /* L/RRY (phase 4.7): the OSC P cards by MODEL: SUPERSAW SAWS 1..7, SYNC RATIO 1.0..8.0, FM RATIO 0.5..8.0 (params.c param_format; appended: the fmt numbers are in the protocol) */
    F_PAN,                                 /* a pan POSITION (owner 2026-11-18; 2026-11-24: L23, >C<, R52 as the editor): L100 .. L1, >C<, R1 .. R100 (appended: the fmt numbers are in the protocol) */
    F_BUS,                                 /* a source's A / B balance, its BUS (owner 2026-11-24, layout A): A100 .. A1, BOTH, B1 .. B100 (appended) */
    F_SBUS                                 /* the SUB's BUS (owner 2026-12-02: "one knob ... on the left A, on the middle B, and on the right C"): -64 A, 0 B, +63 C, a blend in between, shown A, A40 B60, B, B60 C40, C (appended) */
};

typedef struct {
    const char *label;
    uint8_t fmt;
    int16_t min, max, def;
    const char *const *names;   /* F_ENUM */
    const char *unit;           /* F_INT / F_ENUM optional unit */
} param_desc_t;

enum {                          /* per-track parameters */
    P_LEVEL,                    /* L/RRY 0.2.19 (owner, 2026-10-15): the MIXER LEVEL, the part's volume the player sets on the mixer: NOT part of a patch (a sound load,
                                 * never touches it; The sound's own
                                 * loudness is P_TRIM (below). Through 0.2.18 this one id was both. Owner 2026-11-23: no MIXER LEVEL on L/RRY (one patch plays): kept so no
                                 * format moves, read by nothing that sounds (fx.c part_lvl) */
    P_ATK, P_DEC, P_SUS, P_REL,
    P_ED_FLT, P_ED_PIT, P_ED_SHP, P_FREE_8,      /* P_FREE_8: the original firmware's P_ED_FX (never read), now the EQ's LOW gain (L/RRY, core.h PL_*) */
    P_LRATE, P_LWAVE, P_LPHASE, P_LFADE,
    P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP,
    P_AMODE, P_ARATE, P_AOCT, P_AGATE,
    P_ASWING, P_APROB, P_AHOLD, P_AORDER,
    P_RES2, P_DRV2, P_KTRK, P_TRANS,           /* P_RES2 / P_DRV2: the TWIN FILTER's RES 2 and DRIVE (ext.h), on the retired ROOT and SCALE ids 25, 26 (the scale and root are the instrument's: scale_g, root_g, params.c SCALE_D / ROOT_D). P_KTRK (L/RRY 0.2.21): the MULTIMODE FILTER's KEY TRK, on the id of the retired QNT (was P_QUANT; see KTRK below) */
    P_SLEN, P_SDIV, P_SSWING, P_SGATE,
    P_FREE_33, P_CHOR, P_DLY, P_REV,
    P_VOICE, P_GLIDE, P_PAN, P_MUTE,
    P_GLMODE, P_PRIO, P_TWTYPE, P_DETUNE,      /* P_TWTYPE: the TWIN FILTER's TYPE (ext.h), on the retired ALLOC id 43 (it was never read) */
    P_FREEA, P_FREEB, P_FREEC, P_FREED,        /* were the SLICER insert's SLCR PAT RATE DEPTH (removed). The MULTIMODE FILTER (L/RRY 0.2.9; 0.2.2's universal
                                                * filter): P_FREEA its CUT (0..UF_STEPS, the open end the default), P_FREEB RES (0..127), P_FREEC MODE (0 LP .. 64 BP
                                                * .. 127 HP), P_FREED SLOPE (1 = 12 dB, 2 = 24 dB), read by voice.c uf_run */
    P_M1SRC, P_M1DST, P_M1AMT,                 /* modulation matrix (mod.c): 8 slots of SRC, DST, AMT (L/RRY: slots 5..8 */
    P_M2SRC, P_M2DST, P_M2AMT,                 /* on the ids PL_* below frees); new common */
    P_M3SRC, P_M3DST, P_M3AMT,                 /* parameters go just before P_E0 (user presets and projects map by */
    P_M4SRC, P_M4DST, P_M4AMT,                 /* count), or onto a free id (none left) */
    P_M5SRC, P_M5DST, P_M5AMT,
    P_M6SRC, P_M6DST, P_M6AMT,
    P_M7SRC, P_M7DST, P_M7AMT,
    P_M8SRC, P_M8DST, P_M8AMT,
    P_E2ATK, P_E2DEC, P_E2SUS, P_E2REL,        /* L/RRY: ENV 2 (voice.c env2_tick), a matrix source only (mod.c MS_ENV2) */
    P_L2RATE, P_L2WAVE, P_L2PHASE, P_L2FADE,   /* L/RRY: LFO 2 (voice.c lfo_tick), LFO 1's RATE WAVE PHS FADE; matrix only */
    P_CHRD, P_VOIC,                            /* chord keys (chord.c): one key plays a chord; its voicing */
    P_L2SYNC, P_L2TRIG, P_L2POL,               /* L/RRY: LFO 2's SYNC TRIG POL (on the lane level ids, as the rest: */
    P_ATGT,                                    /* L/RRY (SPEC 2.3): ARP TARGET, the arp's units (params.c atgt_bits): 0 ALL, 1 OSC 1, 2 OSC 2, 3 NOISE, 4 SUB, 5 RING; on id 86 */
    P_SDIR, P_M9SRC, P_M9DST, P_M9AMT,               /* matrix slot 9 on ids 88..90 (owner 2026-12-01: 12 slots; were free). P_SDIR (L/RRY, owner 2026-11-22): the SEQUENCE's DIRECTION (SDIR_*: FORWARD REVERSE PING PONG RANDOM), the order the arp's
                                                           * SEQUENCE mode plays the steps in (seq.c arp_seq_pos), on id 87; 88..90: slot 9 (once the L/RRY EQ's MID gain / freq / Q, then free) */
    P_LSYNC, P_LTRIG, P_LPOL,                  /* 1.2 (#154): LFO SYNC (OFF, a note value), TRIG (NOTE, FREE), POL (BI, UNI) */
    P_SQNT,                                    /* 1.2 (#162): QUANTIZE, the steps' recorded / nudged timing (ON: none) */
    P_SPRD,                                    /* (#148): SPREAD, the voices of a POLY / UNISON track around PAN (fx.c) */
    P_DADRY, P_DBDRY, P_DRIFT,     /* P_DRIFT (id 98): ANALOG DRIFT (owner 2026-11-26, from DUELL 1.4: ROUTING K3 since the same day, voice.c drift_voice), 0..127, 0 = not run; was free (stored 0 in every record). */   /* P_DADRY, P_DBDRY: DIRT A DRY, DIRT B DRY (owner 2026-11-25, the Teensy L/RRY's dirt dry): the clean signal that enters the unit, mixed back after it, 0..127 (0 = none, the sound as before); were free ids 96, 97 */
    P_WARMTH, P_BGUARD,             /* P_BGUARD (id 100): BASS GUARD (owner 2026-12-02: "fix it and make it switchable, like ... the sequential has"; VOICE 2/2 K4): ON keeps the bass under the
                                    * resonance of a TWIN LADDER and a negative TWIN COMB, and under DIRT FOLD (lrry_voice.c LK_BK); OFF the stages as before, bit for bit. 0..1, default 0 (OFF; the LEAD and BASS patches ON, owner 2026-12-02); was free (stored 0). */
                                   /* P_WARMTH (id 99): ANALOG WARMTH (owner 2026-11-26, from DUELL 1.4; a PATCH value since the same day: ROUTING K4), 0..100 %, the master's analog stage (fx.c warm_stage) at the patch's value; 0 = not run; was free (stored 0). */   /* 1.5 (#78, #177): the INSERT, its TYPE, three values and MIX (fx.c) */
    P_BLEND,                                   /* the TWIN FILTER's BLEND (ext.h) on id 101, the retired filter TYPE (1.5, #104) */
    P_ESYNC,                                   /* 1.5 (#175): ENV SYNC: ATK DEC REL as note values of the tempo (voice.c) */
    P_M10SRC, P_M10DST,                            /* matrix slot 10 on ids 103..105 (owner 2026-12-01). Once the L/RRY EQ: HIGH gain and freq (P_COUNT 113, P_E0 105: stores map by count) */
    P_M10AMT, P_CUT2, P_M12SRC, P_M12DST,         /* slot 12's SRC and DST on ids 107, 108 (its AMT on 110: not in a row, mslot_id). P_CUT2: the TWIN FILTER's CUTOFF 2 (ext.h) on id 106, the retired DUCK NOTE (0.2.24 / 0.2.25's EQ switch, then free) */
    P_TRIM,                                    /*                                                * part): loading a sound sets it, SAVE stores it, (PATCHES K4 RESTORE reloads the saved one; RESTORE ALL brings the unit's one). On the id of the legacy DUCK HOLD (0.2.5: on no page, never read, always 0 in
                                                * a record): P_COUNT and every format keep their size; 0..127 as P_LEVEL (F_DB, 112 = 0 dB), default 104 (the old default level). Not morphed (morph.c pins End B to A) */
    P_M12AMT,                                   /* slot 12's AMT (id 110). Once the L/RRY DUCK (SPEC 5c.4; fx.c duck_*): the sidechain (P_COUNT 119, P_E0 111). P_M10AMT: the RELEASE's CURVE (LIN, EXP); was the MIDI CH (merged into P_M11SRC) */
    P_M11SRC, P_M11DST, P_M11AMT,                /* matrix slot 11 on ids 111..113 (owner 2026-12-01). Once the trigger SOURCE (0 PUMP, 1 PART, 2 MIDI; 0.2.22: it was 2..17 CH1..16, the channel is the SIDECHAIN page's now), then KNOB 2 by SRC: PUMP's RATE, PART's THRESHOLD (MIDI: none; P_DKNOTE is retired) (P_COUNT 122, P_E0 114) */
    P_E2FLT, P_E2SHP,                          /* L/RRY: ENV 2 DEST (the classic arrangement, SPEC 2.4): ENV 2's direct cutoff and shape depths, */
    P_L2PIT, P_L2FLT, P_L2SHP,                 /* LFO 2 DEST: LFO 2's pitch, cutoff, shape depths (as P_ED_* / P_LD_*; voice.c track_render) (P_COUNT 127, P_E0 119: the last ids
                                                * MIDI LEARN's codes (ML_E0 120) and the 7-bit stores allow) */
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_COUNT
};

#define TUNE_MIN 4153           /* L/RRY 0.2.22: MASTER TUNE (G_TUNE) is the frequency of A4 in 0.1 Hz: 415.3 .. 466.2 Hz (Roland's range), 510 steps, */
#define TUNE_MAX 4662           /* default 440.0 Hz; a stored value outside the range (an older project's cents) reads as the default (voice.c tune_get) */
#define TUNE_DEF 4400
enum {                          /* global parameters */
    G_BPM, G_SWING, G_CLOCK, G_TUNE,
    G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX,
    G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH,
    G_MIDI, G_SYNC, G_ROUTE, G_INFO,   /* G_ROUTE: MIDI IN, 0 PARTS, 1 SEL;
                                        * 2..4 (older: CH5-8 CH9-12 CH13-16) read as PARTS */
    G_FREE16, G_NAME, G_FREE18, G_FREE19,   /* G_FREE16, 18, 19, 20: unused (stored 0, read by nothing; the ids stay so G_COUNT and the formats do not move) */
    G_FREE20, G_RLOCUT,         /* G_RLOCUT (0.2.14, on the id of the unused
                                 * G_ENGGO, so G_COUNT and the formats do not move): the REVERB LOW CUT, K4 of the REVERB page. 0 OFF, 1..127 a one-pole
                                 * high-pass on the reverb bus's input, 20 Hz .. 450 Hz exponential (F_LOCUT; fx_bus.c rev_locut); default 61 (88 Hz).
                                 * L/RRY 0.2.22 (owner, 2026-10-16): 20 Hz .. 2 kHz over the same 127 values (3.7 % a step), default 75 = 299 Hz */
    G_CLRSEQ, G_INITSND,
    G_RTYPE,                    /* REVERB TYPE: 0 ROOM, 2 HALL (1.2, the power-on default), 5 PLATE (0.2.14) (fx.c). 1 SPRING, 3 SHIM, 4 RESO are gone (2026-12-02, stereo plan):
                                 * a stored one plays PLATE, HALL, HALL (fx.c rtype_run) and the knob skips them (params.c enum_skip). Was
                                 * G_DRCH, the GM drum part's MIDI channel (inert since 1.0, never read) */
    G_PINGSPREAD,               /* L/RRY: the PING-PONG's SPREAD (DLY 2), 0..100 %, stored directly, default 100 (GP def; 0 = the repeats
                                 * centred). Was G_DRLVL, the GM drum part's level (inert) */
    G_FREE26,                   /* UNUSED since 0.2.16 (stored 0, read by nothing): was the delay's PING-PONG switch (0 OFF, 1 ON; before that G_DRREV, the GM
                                 * drum part's reverb send, inert since 1.0). PING-PONG is a MODE of the delay now (G_DMODE 1). The id stays so G_COUNT
                                 * and the formats do not move */
    G_COUNT
};
/* L/RRY 0.2.5 (SPEC 5c.2): the delay's own modulation (DLY 2/2, fx_bus.c dly_mod) takes two global ids that nothing read: G_SYNC (a
 * placeholder, always 0: its range was the one name "--") is its DEPTH, 0 = off (every store has 0 there); G_MIDI (an USB / TRS
 * choice nothing ever read) is its RATE, a store's old 0 or 1 is only a slow rate that is heard at DEPTH > 0. G_COUNT, the project
 * formats and the protocol's ids do not move */
/* L/RRY 0.2.19 (owner request): SHIM's two settings, REVERB page 2 "REVERB 2/2" (shown only while TYPE is SHIM, ui.c page_visible), on the two global ids that nothing
 * reads: G_FREE26 (the old PING-PONG switch, stored 0 since 0.2.16) is the PITCH of the return, G_NAME (a card "NAME" that no page ever showed; stored 0) its MOD.
 * Both read 0 in every older store, and 0 is the old sound (PITCH UP, MOD 0: fx_bus.c rev_shim runs its plain loop, bit for bit), so G_COUNT, the PITCH: 0 UP (the octave up, as ever), 1 DOWN (an octave down: the same two crossfaded grains at 0.5
 * of the write speed), 2 BOTH (the two returns, each at 1/2 and 7.9 cents sharp: fx_bus.c). MOD 0..100 %: a slow drift of the return's pitch (two sines, 0.29 and 0.47 Hz, +-25 cents at 100) */
/* L/RRY 0.2.19 (owner, 2026-10-15): BASS MONO is a SOUND setting, the page MASTER's (GLO family, after SHIMMER; 0.2.21: it was FX's last page; no MENU row). Every global id is used, so it has the pseudo id
 * G_BM = G_COUNT: not a stored global, it lives in song.bm and is stored in a spare byte of the. 0 OFF, 1..BM_N the corner (fx.c BM_HZ: 40 .. 400 Hz). The page machinery (ui.c page_desc, params.c GP)
 * treats it as a global parameter; the editor reaches it as MENU setting id 33 (editor_menu.c) */
#define G_BM G_COUNT
#define BM_N 11u
#define BM_DEF 8                                         /* 0.2.24 (owner): ON at 200 Hz on a new unit (BM_HZ[7]); */
static const uint16_t BM_HZ[BM_N] = {40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400};   /* the corners in Hz (fx.c bass_mono's table BM_C is computed for these) */
/* The settings record's bytes favorites.snd[15][14..17] held the removed sidechain's MIDI setup: reserved, written 0, ignored on read (settings_persist.c settings_import) */
/* the pseudo ids G_COUNT + 1 .. + 4 are reserved (were the master compressor's THRESH, RATIO, ATTACK, RELEASE) */
static uint32_t rsv_word;                               /* the settings record's reserved word (settings_persist.c): kept as saved, nothing reads it (it held the master compressor's setting) */
/* L/RRY 0.2.23 (owner, 2026-10-16): the master WIDTH, its own GLO page, a DEVICE setting like COMP:
 * G_WD the page WIDTH's K1 WIDTH (0..200 %, 100 = as it is: the stage is not run; fx.c width_stage). Pseudo id past COMP's; it lives in song.ms[0] and is stored in the settings record's
 * bytes favorites.snd[15][18..21] (ui.c ui_ms_set: a tag byte, then WIDTH; bytes of the FX layer's old key map, retired in 0.2.2: an untagged record = the defaults). It does not run 0.2.25 (owner): the master saturator of 0.2.23 / 0.2.24 (G_SD, the DRIVE) is removed; its stored byte [20] is ignored */
#define G_WD (G_COUNT + 5)
/* L/RRY (owner 2026-11-23, the chorus from DUELL 1.4): the BBD chorus's HISS (CHORUS page K3: OFF / ON, default ON; fx_bus.c cho_put). A pseudo id past the stored globals (the id
 * of the removed DRIVE): it lives in song.chs, with the chorus's RATE and DEPTH in the project (byte 65: 1 = OFF, so every older store, 0 there, reads ON) */
#define G_CHS (G_COUNT + 6)
#ifndef AW_DEF
#define AW_DEF 17                         /* ANALOG WARMTH's default in a patch (P_WARMTH; DUELL's "Unit default 17 %", owner 2026-11-25) */
#endif
#define WD_DEF 100
#define G_SHPITCH G_FREE26
#define G_SHMOD G_NAME
enum { SHP_UP, SHP_DOWN, SHP_N };          /* SHIM's PITCH: SHIM is gone (2026-12-02); the id is kept, read by nothing, so the formats do not move */
#define G_DMDEP G_SYNC
#define G_DMRATE G_MIDI
/* L/RRY 0.2.16 (owner, 2026-10-15): the DELAY's MODE, the first delay setting (DELAY 1/2 K1), on the id of the inert G_INFO (a "CPU" reading nothing wrote or read
 * since 1.2): 0 DIGITAL (the plain delay: clean repeats, low-passed feedback (COLR), the optional modulation; the old delay with PING off), 1 PING-PONG
 * (each side's line feeds the other's: a sound bounces between the sides; the modulation too; the old PING ON). Both stereo (2026-12-02). 2 RANDOM and 3 OCT UP
 * are gone (2026-12-02, the stereo plan): a stored one plays PING-PONG (fx.c dly_mode_run; params.c param_fit loads it as PING-PONG). There is no mode called
 * DELAY: all are delays. (0.2.14/0.2.15 stored 0 DELAY / 1 RAND / 2 OCT+ here and the PING-PONG switch on G_FREE26: those records are refused, MU_VER 4 /
 * PROJ_REV 2.) SPREAD (G_PINGSPREAD) sets the width of PING-PONG and is faded in DIGITAL. */
#define G_DMODE G_INFO
enum { DMD_DIGITAL, DMD_PING, DMD_N };
/* EFFECTS WITH THE PATCH (owner 2026-11-22: "effects saved with the patch"; "morph can change ... send levels for sure", then "let's not morph the effect settings, just sends"):
 * the settings of the shared effects are a patch's. song.g (and song.bm, song.ms[0]) stay the live values the effects, the pages, the editor and MIDI read: a sound or patch load
 * writes the patch's set into them (ui.c fxp_put; not with SETTINGS > MODULES > EFFECTS GLOBAL, core.h MODS_FXGLOB), SAVE stores them (upreset.c PTF_FX). MORPH never moves them
 * (only the send levels P_CHOR, P_DLY, P_REV, as before). TEMPO stays the unit's. A byte each, the value as it is (0..255: WIDTH reaches 200) */
/* THE EFFECT CHAIN (owner 2026-11-23, fx.c ch_*): CHORUS -> DELAY -> REVERB, each with one MIX, the part's P_CHOR, P_DLY, P_REV (were the send levels).
 * GP_MIX + k (k 0 CHORUS, 1 DELAY, 2 REVERB) on an SC_GLOBAL page is the card of the part's P_CHOR + k (params.c page_desc): each MIX on its effect's page.
 * G_DMIX (the delay's second MIX) is gone: its byte in a patch's set (FXP_ID) is FX_CHAIN in a patch saved since; any other value marks a patch from before,
 * whose send levels a load converts (ui.c fx_chain_conv) */
#define GP_MIX 0xF0u
/* GP_TPAN + k (k 0 MULTI FILTER, 1 TWIN FILTER) on an SC_GLOBAL page is the card of the part's X_FAPAN / X_FBPAN (params.c page_desc): GLO > MIXER: FILTER + STEREO (owner 2026-11-24, layout A) */
#define GP_TPAN 0xF4u
#define FX_CHAIN 255u
#define NFXP 18u
static const uint8_t FXP_ID[NFXP] __attribute__((unused)) = {G_CRATE, G_CDEPTH,                                                  /* CHORUS */
                                     G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR, G_PINGSPREAD, G_DMRATE, G_DMDEP, G_DMIX,   /* DELAY 1/2, 2/2 */
                                     G_RTYPE, G_RSIZE, G_RDAMP, G_RLOCUT, G_SHPITCH, G_SHMOD,        /* REVERB (PITCH and MOD: its SHIMMER type's) */
                                     G_BM, G_WD};                                                    /* STEREO MASTER: BASS MONO, WIDTH (pseudo ids: song.bm, song.ms[0]) */

/* L/RRY (step 3): the layout gave 29 ids to things L/RRY does not have: P_ED_FX (8, never read), OP ENV /
 * OP LEVEL (61..80) and lane levels (83..90). L/RRY
 * puts its own parameters there (matrix slots 5..8, ENV 2, LFO 2; the rest P_FREE*), so no 7-bit id (motion records, MIDI LEARN
 * codes, the editor protocol, user preset records) had to grow. Stores of the original firmware's layout are no longer read (0.2.14), so these names
 * are only the layout's check (the _Static_assert at track_t) and the tests' */
#define PL_ED_FX 8u
#define PL_FM1_ATK 61u                 /* + 5 x op (0..3) + ATK DEC SUS REL LEVEL (0..4) */
#define PL_FM4_LEVEL 80u
#define PL_LN0 83u                     /* lane levels KICK .. BELL */
#define PL_LN7 90u

/* L/RRY 0.2.9 MULTIMODE FILTER (SPEC 2.5, voice.c uf_run). CUT (P_FREEA) is a dial of UF_STEPS steps, each the old universal filter's
 * step (1.55 steps of the cutoff table, 30 Hz .. 16 kHz over 127): step d is table index (40 + 396 d) / 256, so 0 is 30 Hz and
 * UF_STEPS 16 kHz (the open end). SLOPE (P_FREED) is 1 or 2 (0.2.14: a store of before 0.2.9 that held 0.2.2's bipolar CUT is no longer converted) */
#define UF_STEPS 82
#define UF_HP 127                      /* MODE: 0 LP, 64 BP, 127 HP */
/* L/RRY 0.2.21 KEY TRK (P_KTRK, voice.c track_render): the multimode filter's cutoff follows the played note, around C3 (MIDI 60, pitch16 960: the
 * engine's own ANALOG KTR centre). -63..+63 shown -100..+100 %; +63 = one octave of cutoff per octave of pitch. One dial step is 0.1103 octave
 * (1.547 table steps of 14.02 a octave), so an octave is 2320.1 in the Q8 dial and +100 % moves it 12.084 a 1/16 semitone: per unit of KTRK
 * 0.19181, taken as 785 / 4096 (0.19165, 0.08 % short: 0.004 octave over five octaves). 0 adds nothing (the paths stay as they were, bit for bit) */
#define UF_KT(k, pc) ((((k) * ((pc) - 60 * 16)) * 785) >> 12)
/* TWIN FILTER OFFSET (1.0, owner 2026-10-21): the stored value of CUTOFF 2 with LINK on is WHOLE SEMITONES, -TW_OFF_MAX..+TW_OFF_MAX (3 octaves; a stored value beyond clamps). A semitone is
 * 127 / (12 log2(16000 / 30)) = 1.16828 table steps = 0.755252 dial steps = 193.3446 in the Q8 dial (49496 / 256 = 193.34375, 0.0009 short: 0.03 of a Q8 unit at 36 semitones).
 * TW_OFF_Q8: semitones -> Q8 dial (the filter); TW_OFF_STEPS / TW_STEPS_OFF: semitones <-> whole dial steps, rounded (LINK on / off, MORPH, the graphs) */
#define TW_OFF_MAX 36
#define TW_OFF_Q8(st) ((st) < 0 ? -(((-(st)) * 49496 + 128) >> 8) : (((st) * 49496 + 128) >> 8))
#define TW_OFF_STEPS(st) (((st) * 3093 + ((st) < 0 ? -2048 : 2048)) / 4096)
#define TW_STEPS_OFF(d) (((d) * 5423 + ((d) < 0 ? -2048 : 2048)) / 4096)


/* ---------------------------------------------------------- voices --- */
enum { V_POLY, V_MONO, V_LEGATO, V_UNISON };   /* P_VOICE */
typedef struct {
    uint8_t note, vel, gate, active;
    uint8_t stage;               /* env: 0 off, 1 attack, 2 decay/sustain, 3 release */
    uint8_t side;                /* SPREAD (fx.c mix_spread): 0 left of PAN, 1 right; set as the voice starts */
    uint8_t stage2;              /* ENV 2 (L/RRY, voice.c env2_tick): 0 off, 1 attack, 2 decay/sustain, 3 release */
    int32_t env;                 /* Q24 */
    int32_t env_out;             /* last control-rate amplitude, Q15 */
    int32_t vg_out;              /* (2026-11-27) the velocity ACCENT gain the last block ended at (Q16, 0 = none): a voice struck again at another velocity glides to the new one (lrry_voice.c pass 6) */
    int32_t env2;                /* ENV 2, Q24 (ticked only while a matrix slot reads it) */
    int32_t pitch16, pitch_cur;  /* 1/16 semitone, with glide */
    int32_t gstep;               /* glide TIME mode: 1/16 st per control tick, 0 = RATE mode */
    int32_t fine;                /* unison detune: phase increment * (1 + fine / 4096) */
    int32_t apitch;              /* ARP TARGET (SPEC 2.3, voice.c atg_voice): the arp pitch of the masked units, 1/16
                                  * semitone, with glide */
    int32_t again;               /* .. their level (the arp's gate and accent), Q15, smoothed */
    int32_t again1;              /* .. its first smoothing stage (2026-11-26: two stages, so a gate opens and closes without a corner) */
    uint32_t age;
    uint8_t lraw;                /* 1: a new note reads LFO 1 as it is (its restart), not the smoothed value, until the two meet (voice.c track_render; owner 2026-11-27 "start from restart") */
    uint8_t mvel;                /* mod.c: the note-on velocity (before UNISON scaling) and RAND of the note */
    int16_t mrnd;
} voice_t;

typedef struct {                 /* an LFO's state (voice.c lfo_tick): track_t's LFO 1 (its lfo_* fields) and LFO 2 */
    uint32_t ph;
    int32_t val;                 /* Q15, POL applied */
    int32_t fade;                /* Q15 ramp after a fresh phrase */
    uint32_t rnd;                /* the S&H value of this cycle (0: none yet) */
    int16_t prev;                /* .. of the cycle before */
} lfo_t;

/* L/RRY MORPH (morph.c, SPEC 3.3): the cross-fade of a choice that differs between the morph's two ends. While a part's block
 * renders (fx.c mix_block: morph_begin .. morph_end) t->p holds the choice of one end (value a) and mxf the other (b) with its
 * weight w (Q15, 1..32767; 0 = no fade, the code path as it always was). Reader: the LFO waves (voice.c lfo_tick). mxf.on = 0: every reader skips it */
enum { MX_LWAVE, MX_L2WAVE, MX_FTYPE, MX_SLOPE, MX_N };   /* MX_SLOPE: the multimode filter's SLOPE (0.2.9) */
typedef struct {
    uint8_t on;                  /* some w below is not 0 */
    uint8_t b[MX_N];             /* the other end's choice */
    uint16_t w[MX_N];            /* its weight, Q15 */
} mxf_t;
/* ARP TARGET (SPEC 2.3, params.c atgt_bits): the unit a value 1 .. 5 sends to the arp, bit (value - 1). OSC 1, OSC 2 and SUB take the arp's
 * notes (pitch and gate); NOISE and RING have no pitch of their own (RING is OSC 1 x OSC 2), they take its rhythm (the gate) */
enum { ATG_O1 = 1u, ATG_O2 = 2u, ATG_NOISE = 4u, ATG_SUB = 8u, ATG_RING = 16u, ATG_ALL = 31u };
typedef struct {                 /* per-voice control-rate modulation, computed in voice.c */
    uint32_t inc;                /* phase increment of the base pitch */
    int32_t pitch16;
    int32_t amp0, amp1;          /* Q15 ramp over the block */
    int32_t cutoff;              /* 0..127 << 8 */
    int32_t shape;               /* 0..127 << 8 */
    int32_t envq15;              /* env value */
    int32_t fine;                /* the residual below 1/16 semitone in inc: unison detune, TUNE, bend (1/4096) */
    uint32_t amask;              /* ARP TARGET (SPEC 2.3): the units that follow the arp (ATG_* below: OSC 1, OSC 2, NOISE, SUB, RING),
                                  * 0 = none (every unit on pitch16 / inc: the rest unset) */
    int32_t adelta;              /* .. their pitch (OSC 1, OSC 2, SUB): pitch16 + adelta (1/16 semitone), with the same fine */
    int32_t again;               /* .. their level, Q15 (voice.c atg_voice) */
    int32_t acc1;                /* the accent lift as filter 1 took it (signed by its MODE), inside cutoff and ucut; 0 when it took none */
    int32_t ucn;                 /* filter 1's effective cutoff without the accent (filter 2 LINK and NOISE's make-up follow this) */
    int32_t ucut;                /* filter 1's effective cutoff for this voice and block, Q8 dial steps (voice.c; UF_TOP when it is bypassed) */
    int32_t vg;                  /* L/RRY (2026-11-27): the velocity ACCENT as the voice's output gain, Q16 (0 = none: velocity up to 110); lrry_voice.c pass 6 */
    int32_t vg0;                 /* .. the gain the block starts from (the voice's vg_out): != vg only in the block after a voice was struck again at another velocity, ramped over it */
} vmod_t;




/* ------------------------------------------------- tracks, the song --- */
enum { ST_NOTE, ST_TIE, ST_REST };
#define SF_ACCENT 1u
#define SF_SLIDE 2u
#define SF_RATCH_SH 3u                   /* RATCH: the hits of a NOTE step - 1 (0..3: x1..x4, seq.c seq_ratchet); */
#define SF_RATCH (3u << SF_RATCH_SH)     /* bits 3..4, so a user preset's pattern (flag 4 = tie) carries it too */
typedef struct {                 /* acid-style step: up to 4 notes (POLY), time, accent, slide (L/RRY 0.2.14: the drum lane hits of 1.0..0.2.13 are gone; the stores keep their two bytes, always 0) */
    uint8_t note[4];
    uint8_t n;                   /* notes in use, 0 = empty */
    uint8_t time;                /* ST_NOTE / ST_TIE / ST_REST */
    uint8_t flags;               /* SF_ACCENT | SF_SLIDE | SF_RATCH */
    uint8_t vel;
    uint8_t probability;         /* 0 = legacy 100%; 1..100 = percent, 101 = silent */
} step_t;
/* Probability keeps zero-initialized and legacy patterns at 100%. */
static uint32_t step_chance(const step_t *s) { return !s->probability ? 100u : s->probability <= 100u ? s->probability : 0u; }
static void step_set_chance(step_t *s, uint32_t chance) { s->probability = (uint8_t)(chance >= 100u ? 0u : chance ? chance : 101u); }
/* RATCH: a NOTE step plays its notes and hits this many times (1..4), in equal parts of the step; every older
 * pattern holds 0 there, x1 */
static uint32_t step_ratchet(const step_t *s) { return ((s->flags & SF_RATCH) >> SF_RATCH_SH) + 1u; }
static void step_set_ratchet(step_t *s, uint32_t hits)
{
    s->flags = (uint8_t)((s->flags & ~SF_RATCH) | ((hits < 1u ? 0u : hits > 4u ? 3u : hits - 1u) << SF_RATCH_SH));
}
/* NUDGE (1.2, #162, D98): a step's timing, in 1/NUDGE_DIV of the track's DIV, -8..+7 (half a step early .. 7/16 late);
 * live recording keeps it, SEQ > PARAMETER LOCKS' NUDGE rows and STEP (steps held + PRESETS) set it, the track's QUANTIZE
 * OFF (P_SQNT, PARAMETER LOCKS' QUANTIZE row) plays it (seq.c seq_tick).
 * Four bits of the flags no other field uses: 4 (bit 3 of the nudge, its sign) and 32 64 128 (bits 0..2). 0 = on the
 * step: every older pattern. A user preset's pattern keeps none (upreset.c up_pat_norm) */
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
#define MOTION_MAX 128u          /* 1.2 (FUN10): 64 before */
/* Four tracks x64 steps fit one byte. Values retain their signed parameter range (-64..127: an int8_t, 1.2).
 * param: the P_* id (< 128: P_COUNT is at most 127, project.c), bit 7 (MOTION_LOCK, 1.1) a parameter lock: the value
 * sounds on that step only and goes back after it (motion.c motion_step); without it an automation event, the
 * value holds until another one changes it. One record per (track, step, id), of either kind */
#define MOTION_LOCK 0x80u
#define MOTION_ESC 127u          /* the "extension escape" (EXTENSION_BLOCK_PLAN 3.3, format only: nothing writes or reads it yet): a record whose id is 127 names an
                                  * extension slot in its value byte and the next record carries the value. No real parameter id is 127 (the assert below) */
#define MOTION_ID(e) ((uint32_t)(e)->param & 0x7Fu)
/* L/RRY 1.1 (owner: every matrix destination can be locked): the record's target is a 0..255 "TARGET ID" (MOTION_TID). 0..126 are the P_ ids as ever; the place byte uses bit 6 for the track
 * and bit 7 is the EXTENDED flag: the id's 7 bits then name target 128 + id. 128..155 are the extension slots by their wide ids (ext.h XW_BASE + slot; SUB LEVEL is the one the
 * matrix offers), 192 + d the VIRTUAL targets of the matrix destinations that have no stored value of their own (d = the destination number: PITCH, TIMBRE, VOICE AMP, the bus values, SPACE):
 * their value is an AMOUNT, -64..+63, added like a matrix amount at a full-size source (mod.c mod_begin, lk_virt). Same 3 bytes a record, same disk layouts */
#define MOTION_XFLAG 0x80u
#define MOTION_TRK(e) ((uint32_t)((e)->place >> 6) & 1u)
#define MOTION_STEP(e) ((uint32_t)(e)->place & 63u)
#define MOTION_TID(e) (((uint32_t)(e)->param & 0x7Fu) | ((uint32_t)(e)->place & MOTION_XFLAG))
#define MOTION_PLACE(k, step, tid) ((uint8_t)(((k) << 6) | (step) | ((tid) >= 128u ? MOTION_XFLAG : 0u)))
#define MOTION_PARAM(tid, kind) ((uint8_t)(((tid) & 0x7Fu) | (kind)))
#define MOTION_VBASE 192u        /* the virtual targets: 192 + the destination number */
typedef struct { uint8_t place, param; int8_t value; } motion_event_t;
typedef struct { uint8_t count, on, rsv[2]; motion_event_t event[MOTION_MAX]; } motion_store_t;
_Static_assert(sizeof(motion_store_t) == 388u, "motion disk layout (FUN10)");
#define PS_SLOTS 32u             /* L/RRY: the pattern slots P01..P32, ONE list for the whole device (patslot.c, SAVE > PATTERNS) */

#define NMSLOT 12u              /* owner 2026-12-01: 12 matrix slots (was 8); slots 9..12 on the free ids (enum above), P_COUNT and every format unchanged: an older patch loads with them empty */
/* slot k's ids (0 SRC, 1 DST, 2 AMT): slots 1..8 three in a row from P_M1SRC, 9..12 on the ids that were free (slot 12's AMT is not next to its DST) */
static const uint8_t MSLOT_TAB[NMSLOT][3] = {{P_M1SRC, P_M1DST, P_M1AMT}, {P_M2SRC, P_M2DST, P_M2AMT}, {P_M3SRC, P_M3DST, P_M3AMT}, {P_M4SRC, P_M4DST, P_M4AMT},
                                             {P_M5SRC, P_M5DST, P_M5AMT}, {P_M6SRC, P_M6DST, P_M6AMT}, {P_M7SRC, P_M7DST, P_M7AMT}, {P_M8SRC, P_M8DST, P_M8AMT},
                                             {P_M9SRC, P_M9DST, P_M9AMT}, {P_M10SRC, P_M10DST, P_M10AMT}, {P_M11SRC, P_M11DST, P_M11AMT}, {P_M12SRC, P_M12DST, P_M12AMT}};
#define MSLOT_ID(k) ((uint32_t)MSLOT_TAB[(k)][0])    /* slot k's SRC */
#define MSLOT_DST(k) ((uint32_t)MSLOT_TAB[(k)][1])
#define MSLOT_AMT(k) ((uint32_t)MSLOT_TAB[(k)][2])
/* field f (0 SRC, 1 DST, 2 AMT) of the slot whose SRC is id src: src + f, except slot 12's AMT (id 110, its DST 108: the MORPH's lists keep a slot as its SRC id) */
#define MSLOT_F(src, f) ((uint32_t)(src) == (uint32_t)P_M12SRC && (uint32_t)(f) == 2u ? (uint32_t)P_M12AMT : (uint32_t)(src) + (uint32_t)(f))
/* the slot and field of parameter id: slot * 3 + field (0 SRC, 1 DST, 2 AMT), -1 = not a matrix id */
static inline int mslot_of(uint32_t id)
{
    uint32_t k, f;
    for (k = 0; k < NMSLOT; k++)
        for (f = 0; f < 3u; f++)
            if (MSLOT_TAB[k][f] == id)
                return (int)(k * 3u + f);
    return -1;
}
#define MOD_NK 22u               /* L/RRY 1.1: per-block parameters a part's block can hold modulated at once: the 8 slots' destinations plus the DEST cards' virtual routes (mod.c VR). L/RRY phase 51: 18 (was 16): the DEST cards reach 9 distinct values (TIMBRE is two), 8 slots another 8 at most = 17 */
typedef struct {                 /* the part in mix_part, its window: one per part: a field of track_t, so a reader has it at a fixed offset from t */
    uint8_t on;                  /* a slot is active: track_render calls mod_voice */
    uint8_t e2;                  /* L/RRY: an active slot reads ENV 2: track_render ticks it (voice.c env2_tick) */
    uint8_t l2;                  /* L/RRY: an active slot reads LFO 2: track_render ticks it (voice.c lfo_tick) */
    uint8_t byp;                 /* L/RRY 1.1 BYPASS: the part's six module switches (BY_MULTI .. BY_CYC) as this block sees them: mod_begin copies byp_m here, so a reader in the voice loop finds them at a fixed offset from t (no division by the size of a track) */
    int32_t lfo2;                /* L/RRY: LFO 2 as the slots read it this block (FADE, DEPTH2 applied; Q15) */
    int32_t ldep2;               /* L/RRY: DEPTH2, LFO 2's gain (Q15, 32767 = none) */
    uint8_t amp;                 /* an AMP slot: the voice gain applies */
    uint8_t nv, nk;              /* voice terms, per-block parameters held */
    int32_t pit, cut, shp, gain; /* per voice, from the per-track sources (gain Q15) */
    int32_t ldep;                /* DEPTH: the track LFO's gain (Q15; 32767 = none, track_render leaves it alone) */
    uint8_t vsrc[NMSLOT], vdst[NMSLOT];
    int8_t vamt[NMSLOT];
    uint8_t kid[MOD_NK];         /* per-block: the parameter, its stored value */
    int16_t keep[MOD_NK];
} mod_win_t;

typedef struct track {
    _Alignas(16) int16_t p[EXT_P_LEN];   /* (aligned to 16: sizeof(track_t) stays a multiple of 16, a cheap trk index) */        /* P_COUNT ids, a gap at 127, then the NX extension slots (ext.h XV); every store and format still counts P_COUNT */
    uint8_t preset;              /* the L/RRY sound (sounds.c) the part's sound came from, its number (0..127) */
    uint8_t user;                /* user preset slot + 1 the sound came from (UI), 0 = none */
    voice_t v[NVOICE];
    /* LFO 1: its fields by their names (lfo_ph ..), or as an lfo_t (lfo1) for voice.c lfo_tick, which LFO 2 shares */
    union {
        struct {
            uint32_t lfo_ph;
            int32_t lfo_val;     /* Q15 */
            int32_t lfo_fade;    /* Q15 ramp after note-on */
            uint32_t lfo_rnd;
            int16_t lfo_prev;    /* the S&H value of the cycle before (mod.c SLEW glides from it to lfo_rnd's) */
        };
        lfo_t lfo1;
    };
    lfo_t lfo2;                  /* L/RRY: LFO 2 (ticked only while a matrix slot reads it: mod.c MS_LFO2) */
    /* keyboard / arp input: held notes in press order */
    uint8_t held[16];
    uint8_t nheld;
    uint8_t arp_phys;            /* keys physically held for the arp */
    uint8_t arp_ph;              /* the arp has played a note since the keys were pressed: its next steps are the same phrase (voice.c: the LFO's FADE, and its phase with TRIG NOTE (the option; the default is FREE), restart once, not every step) */
    /* arp runtime */
    uint32_t arp_pos;            /* q8 samples into the current arp step */
    uint32_t arp_idx;
    uint8_t arp_note;            /* sounding arp note, 0 = none */
    uint8_t arp_walk;            /* WALK: the place in the note list it stands on */
    uint8_t arp_ch[3];           /* CHORD: the other notes sounding with arp_note, 0 = none */
    /* ARP TARGET (SPEC 2.3, seq.c atg_fire): with units masked the arp moves the held voices' masked units (no arp_note
     * sounds then: arp_off counts the step's gate down) */
    uint8_t atg_note;            /* the arp's note now, 0 = none yet (the units on the root) */
    uint8_t atg_vel;             /* its gate: the step's velocity (accent 127), 0 = off (a rest, the gate over) */
    uint8_t atg_lat;             /* HOLD: keys let go whose root voices still sound (latched) */
    uint32_t arp_off;            /* q8 sample time of its note-off (ARP TARGET: of the step's gate) */
    /* sequencer */
    step_t step[NSTEP];
    uint32_t seq_pos;            /* q8 samples into the current step */
    uint16_t seq_idx;
    uint8_t seq_notes[4];       /* sounding seq notes (the step's notes) */
    uint8_t seq_n;
    uint8_t seq_hold;            /* last step slides: keep the notes until the next step */
    uint8_t slide_glide;         /* next legato note glides (slide) */
    uint8_t rat_left;            /* RATCH: repeats of the playing step still to come (seq.c seq_ratchet) */
    uint32_t seq_off;
    uint8_t seq_active;          /* any step programmed */
    uint8_t rskip_idx;           /* live recording put notes into the step about to play: */
    uint8_t rskip_n, rskip[4];       /* do not trigger them again there (they sound already) */
    /* NUDGE (QUANTIZE OFF, seq.c seq_tick): a step plays at its start + its nudge. Latched as a step starts: */
    uint32_t nd_late;            /* the step playing now plays at this seq_pos + 1 (0: it played) */
    uint32_t nd_early;           /* the next step plays early, at this seq_pos + 1 of this one (0: on its start) */
    uint8_t nd_fired;            /* that step + 1 once it played early (its start then plays nothing), 0 = none */
    /* live recording of held notes (seq.c rec_hold): the steps they are held into become TIEs */
    uint8_t rh_n, rh_note[4];    /* recorded notes still held, 0 = none */
    uint8_t rh_start;            /* the step they were recorded into */
    uint8_t rh_ties;             /* TIE steps written after it */
    uint8_t rh_last;             /* the last of them; rh_bak: what it held (an early release puts it back) */
    step_t rh_bak;
    /* mono */
    uint8_t mono_stack[8];
    uint8_t nmono;
    uint8_t mono_note;           /* note the MONO / LEGATO / UNISON voice(s) play, 0 = none */
    uint8_t rr;                  /* POLY ROTATE: next voice to try */
    /* mix runtime */
    int32_t peak;
    uint8_t tail;                /* blocks to mix after the last voice (the DIST / INSERT tail) */
    uint8_t mf;                  /* L/RRY 4b: the part's MORPH fader as this block has it (morph.c morph_begin; the matrix's
                                  * MORPH source, mod.c), 0..127 */
    int16_t armp, aholdp;        /* P_AMODE / P_AHOLD as last seen by the ISR */
    /* modulation matrix (mod.c): MIDI performance controllers of the track's channel, 0..127 */
    uint8_t mw, at;              /* CC1 mod wheel, channel aftertouch */
    uint8_t ex_off;              /* 127 - CC11 expression (0: full, the MIDI default) */
    uint8_t m_vel, m_key, m_vi;  /* the latest note-on: velocity, note, voice index (per-block destinations) */
    uint8_t sp_alt;              /* SPREAD: the side the next voice starts on (alternating, voice.c voice_start) */
    int16_t m_rnd;               /* .. its RAND */
    int32_t m_env;               /* the amp envelope of voice m_vi, last block (Q15) */
    int32_t m_env2;              /* .. its ENV 2 (L/RRY), last block (Q15) */
    mod_win_t mdw;               /* MIXSPLIT job 2: the part's matrix window (mod.c) and MORPH cross-fade (mxw), the morph window's state (morph.c: mwon, the part's index mwpi), and one byte each: mdk (a slot moves DUCK DEPTH), eqlv (the EQ states may hold a signal). In the track so the
                                  * audio code has them at a fixed offset from t: no per-part index, no division */
    mxf_t mxw;
    uint8_t mwon, mwpi;
    uint32_t esk[3], esk2[3];    /* job 3: the envelope's ENV SYNC steps of this block (voice.c esync_coef / env_tick; ENV 2's: esk2): the part's own */
    uint32_t rngs;               /* job 3: this part's own random state for the voice stage (voice.c part_rand: parts 2.. */
    /* cloud job B (docs/design/EXTENSION_BLOCK_PLAN.md 3.4, CLOUD_FEAT_PLAN): the matrix's SECOND LIST, for what the hot mod_voice must not learn (mod.c mod_begin fills it, mod_f2_voice and
     * mod_cycle_voice read it; the part's own, written by the one core that renders the part): the slots whose destination is CUTOFF 2 (per-voice sources: f2m; the per-track sources' sum:
     * f2add, Q8 dial steps) and whose source is CYCLE with a per-note destination (cym), CYCLE read by an active slot (cy: the cycle ticks, job F), the latest note's CYCLE (m_cycle, Q15: the
     * per-block destinations read it as ENV 2's m_env2) and this voice's ENV for filter 2 (venv, Q15). All 0 with the second list empty */
    int32_t m_cycle, f2add, venv;
    uint16_t f2m, cym;           /* (owner 2026-12-01: 12 slots, a bit each: 16 bits, was uint8_t) */
    uint8_t cy;
    uint8_t vrm;                 /* L/RRY 1.1: the DEST cards' virtual per-note routes (mod.c VR): bit 0 CYCLE to TWIN CUTOFF, bit 1 CYCLE to PITCH */
    uint8_t arp_rs;              /* DIRECTION RANDOM: the step the arp's SEQUENCE plays now (seq.c arp_fire draws it, one of LEN) */
    uint8_t rsv_sz[1];           /* (2026-11-22: one byte of the pad is arp_rs) (L/RRY phase 51: 8 less: mod_win_t grew by 8 with MOD_NK 18, the size of track_t stays; L/RRY 4.3a: NX 28 -> 64 grew p[] by 72 bytes: 8 more pad; sizeof(track_t) a multiple of 16: below; 0.2.14: 12 more, the step_t hit / acc bytes and the drum notes gone; L/RRY: 15 before ENV 2, LFO 2; 4b: 7 before mf; EQ: 4 less for P_COUNT 113; DUCK: 4 more for 119; DUCK 3: 6 more for 122, the old pad of 6 gone and 4 added; ENV 2 / LFO 2 DEST: 2 more for 127, the p[] growth padded to 4; wave 0: p[] 17 entries longer = 34 B, the pad 4 -> 2) */
} track_t;
/* the audio ISR indexes trk with a multiply by a small immediate and a shift while the size is a multiple of 16; 1.5's
 * new track parameters (the INSERT, the filter TYPE, ENV SYNC) and state would make it no multiple (the constant
 * loaded first: +3 % on the ISR's static cost, target_budget.py): one pad, rsv_sz, keeps it */
_Static_assert(P_FREE_8 == PL_ED_FX && P_M5SRC == PL_FM1_ATK && P_E2ATK == P_M8AMT + 1 && P_L2FADE == PL_FM4_LEVEL &&
               P_L2SYNC == PL_LN0 && P_M9AMT == PL_LN7 && P_SDIR == 87 && P_M9AMT + 1 == P_LSYNC && P_ESYNC + 3 == P_M10AMT && P_M12AMT + 1 == P_M11SRC && P_M11AMT + 1 == P_E2FLT && P_M9SRC == 88 && P_M10SRC == 103 && P_M12SRC == 107 && P_M12AMT == 110 && P_M11SRC == 111 && P_L2SHP + 1 == P_E0 && P_E0 == 119 && P_COUNT == 127,
               "L/RRY: the retired ids (PL_*) and the layout");
/* an LFO's ids: RATE WAVE PHS FADE in a row, SYNC TRIG POL in a row (voice.c lfo_tick reads them from the first) */
_Static_assert(P_LWAVE == P_LRATE + 1 && P_LFADE == P_LRATE + 3 && P_LPOL == P_LSYNC + 2 && P_L2WAVE == P_L2RATE + 1 &&
               P_L2FADE == P_L2RATE + 3 && P_L2POL == P_L2SYNC + 2, "LFO ids in a row");
_Static_assert(sizeof(track_t) % 16u == 0, "track_t: a multiple of 16 bytes (a cheap trk index on the target)");
_Static_assert(P_COUNT < XW_BASE && EXT_P_LEN == 192, "ext.h: the grown p[] (P_COUNT 127, a gap at 127, NX slots)");
_Static_assert(P_COUNT <= MOTION_ESC && XW_BASE == MOTION_ESC + 1u, "no real parameter id is 127 (MOTION_ESC, the reserved extension escape); the slots' wide ids start at 128");
#define LRRY_EXT_TYPES_DONE
#include "ext.h"                /* second time: the hook declarations */
#include "up_xb.h"              /* the patch record's extension block and the hand-set B edit list (job A, the store) */

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t grid;                /* 2: NAME (ui_name.c): no key plays (0 otherwise) */
    uint8_t rec;                 /* live recording armed: bit per track */
    int8_t octave;
    uint32_t tick;               /* sub-blocks since play */
    uint32_t cpu_q8;             /* audio ISR load, 1/256 */
    uint32_t master_q12;
    int32_t batt_raw;            /* smoothed ADC ch3 (battery divider), 0 = not read yet */
    int16_t bm;                  /* G_BM: BASS MONO, 0 OFF .. BM_N (0.2.19; at the end: no other field moves) */
    int16_t ms[1];               /* G_WD: the master WIDTH (0..200 %) (0.2.23); a device setting: ui.c ms_sync */
    int16_t chs;                 /* G_CHS: the chorus's HISS, 0 OFF, 1 ON (the project: project.c byte 65) */
} song_t;

static track_t trk;        /* the instrument: parts A and B */
#define HOTG_BSS __attribute__((section(".bss.hotg")))   /* variables that the hot (RAM-placed) functions read, in a section of their own: the compiler's
                                  * global merging packs small variables into blocks in the order of their size, so what sits at the start of a block (a 2-byte
                                  * load) or deep in it (a 4-byte load, a second address constant) changes whenever any other small variable grows or
                                  * shrinks. That moved the hot block's free bytes by 20 B when the parts went 4 -> 2 (memory trim 1). Pinned: song, and the dry mix
                                  * pair (fx.c mixlr, as one object: the left is the right + 128). Check the free bytes after a change of small globals (build.py) */
#define SCRATCH_BSS __attribute__((section(".bss.scr")))   /* main-loop scratch buffers kept in ordinary RAM instead of the pool (memory trim 1, item 5: the pool tail is where the
                                  * core-1 code of range Z grows; the ordinary RAM had 18 KB to spare). A section of its own, so the compiler's merging of small globals is not disturbed.
                                  * Only buffers that the main loop alone touches (no interrupt, no core 1, no second owner at the same time) may use it */
static song_t song HOTG_BSS;
/* L/RRY 0.2.14: G_CLOCK is the CHOICE (SEQ > TEMPO K1 CLK; GLO > TEMPO before 2026-11-24): 0 INT, 1 USB, 2 TRS (as every older store), 3 AUTO (the default: the internal
 * clock, or the MIDI clock arriving on USB or TRS). What reads "is an external clock running" asks clock_src() (midi_clock.c): the ACTIVE
 * source, 0 INT, 1 USB, 2 TRS (a fixed choice: itself; AUTO: the port it locked onto, else 0) */
#define CLK_AUTO 3
static uint32_t clock_src(void);
/* the CPU load meter's counters (audio.c writes them per I2S half, ui_menu.c cpu_meter_poll reads them) and the half's time */
#define CPU_BUDGET_US (HALF_FRAMES * 1000000u / FS)
static volatile uint32_t cpu_sum, cpu_n, cpu_pk, cpu_miss;
#define C0_STK_FILL 0xC0C0C0C0u                                              /* main.c c0_stack_paint, bench.c c0_stack_peak: core 0's stack marks (every build since 2026-12-03; editor.c INFO 5E) */
#if LRRY_BENCH
static void c0_stack_bounds(uint32_t **b);                                   /* b[0..3] = the user stack's bottom and top, the exception stack's bottom and top (main.c; a host test names its own) */
#endif
#if LRRY_BENCH                  /* src/bench.c (bench builds only): its hooks in ui_input.c (first: the BENCH screen's input, the run's clock), ui_menu.c (its
                                  * drawing), (the BENCH row, now gone with the GUIDE row) and budget.c (the cost rows hold the NOTES budget open) */
static void bench_open(void);
static void bench_draw(void);
static int bench_input(uint32_t pressed, uint32_t notes);   /* ui_input.c, first: 1 = the BENCH screen took the frame */
static uint8_t bench_bopen __attribute__((section(".bench_bss")));   /* 1: budget.c budget_poll gives no numbers (bnotes 0: the budget off), the cost rows */
static void bench_con(const char *args);                    /* console.c: the console word `bench ...` (stage 1: src/bench.c) */
static void bench_half(void);                               /* audio.c, bench builds only: the start of a half (the timeline player) */
static volatile uint8_t bench_tl_on __attribute__((section(".bench_bss")));   /* 1: a timeline test is running (audio.c calls bench_half then) */
#endif

/* the scratch of one part's block. (they could run in any order, or on two cores). Written and read inside one part's stages only. fx_bus.c rev_switch borrows pscr.buf
 * after the parts (the send stage; nothing of a part is alive then) */
typedef struct {
    int32_t buf[CTL];            /* the part's block: voices in (part_voice), the effects in place (part_fx), the mix out (part_mix). L/RRY: the LEFT channel */
    int32_t bufR[CTL];           /* L/RRY phase 4.3a: the RIGHT channel of the part's stereo voices (voice.c track_render, fx.c part_mix); the part's mix is stereo from the voices on */
    int32_t dry[CTL], dryd[CTL]; /* PFX_FADE: the dry block (and SPREAD's side) of the PART FX crossfade (fx.c pfx_mix, pfx_mute) */
    int32_t sbuf[CTL];           /* SPREAD: the left voices (voice.c track_render, fx.c mix_spread) */
    uint8_t spread_on;           /* SPREAD runs for the part's block (set by fx.c part_voice, read by voice.c track_render) */
} part_scr_t;
static part_scr_t pscr;
#define MXF(t) ((t)->mxw)        /* part t's MORPH cross-fade (morph.c morph_begin / morph_end; the readers: voice.c lfo_tick) */
#define MODW(t) ((t)->mdw)       /* part t's matrix window (mod.c) */
#define TSEL (&trk)    /* the selected track */

/* L/RRY 0.2.14 GLO > MODULES (SPEC "Modules"): three DEVICE switches, ARP, SEQ, SENDS, each ON (the default) or OFF. Kept in the
 * settings byte favorites.snd[15][10] bits 1..4 (ui.c ui_mods; a SET bit is OFF, so a new unit, ERASE DATA and every older record ui_input copies them here every frame (ui.c mods_apply); the audio side
 * reads only this byte. The stored values of the arp, the steps, the sends and the part effects are never touched by a switch */
#define MODS_ARP 1u              /* ARP OFF: no arp plays, whatever its MODE (seq.c: arp_mode below); the keys play directly */
#define MODS_SEQ 2u              /* SEQ OFF: no stored step plays (seq.c seq_play), nor the arp's SEQUENCER mode (it plays the steps) */
#define MODS_SENDS 4u            /* SENDS OFF: the chorus, delay and reverb buses and SPACE skipped after a ~22 ms fade (fx.c snd_*) */
#define MODS_FXGLOB 8u           /* EFFECTS GLOBAL (owner 2026-11-22): a patch load brings only its send levels, the effect settings stay as they are. The stored bit 3 of the settings byte (it was reserved:
                                  * never set, so every older unit reads PATCH). SETTINGS > MODULES > EFFECTS: OFF (MODS_SENDS), PATCH (both clear, the default), GLOBAL (this bit) */
#define MODS_ALL 15u
static volatile uint8_t mods_off;
/* L/RRY 1.1 BYPASS (web/EDITOR_PROTOCOL.md "BYPASS", command 89): TEMPORARY switches for sound design, never stored, RAM only, all 0 at power on.
 * byp_m: 6 module bits and the SENDS bit (BY_*); byp_sh: the shared effects (BYS_*). A part's bits clear when a sound loads into it (mod.c mod_legacy_move); byp_sh does not. A flag check per module, nothing more */
#define BY_MULTI (1u << 0)       /* MULTI FILTER: the multimode filter stage passes the sound (voice.c, voice_chain.c) */
#define BY_TWIN  (1u << 1)       /* TWIN FILTER: filter 2 passes the sound; DRIVE and BLEND still act (chain_f2.c) */
#define BY_LFO1  (1u << 2)       /* LFO 1 sends nothing (value 0, its matrix routes skipped) */
#define BY_LFO2  (1u << 3)
#define BY_ENV2  (1u << 4)       /* FILTER ENV */
#define BY_CYC   (1u << 5)       /* CYCLE ENV */
#define BY_DIRTA (1u << 6)       /* DIRT A (owner 2026-12-03: "a bypass for the dirt sections"): the unit's DRY glides to 100 % over one block, so only its clean input passes (lrry_param.c) */
#define BY_DIRTB (1u << 7)       /* DIRT B, the same */
/* bits 8 and 9 are reserved (protocol: always 0; they were the part's EQUALIZER and DUCKING; 6 and 7 were SATURATOR and INSERT) */
#define BY_SEND  (1u << 10)      /* the part's SENDS */
#define BY_ALL   0x4FFu
#define BYS_CHO  1u              /* the shared effects: CHORUS, DELAY, REVERB, STEREO MASTER (BASS MONO and WIDTH) */
#define BYS_DLY  2u
#define BYS_REV  4u
#define BYS_MST  8u
/* bit 4 (BYS value 16) is reserved (protocol: always 0; it was the COMPRESSOR) */
#define BYS_ALL  15u
static volatile uint16_t byp_m;                         /* the part's switches (the protocol's second part reads 0) */
static volatile uint8_t byp_sh;
#define BYP(t, bit) ((MODW(t).byp & (bit)) != 0u)   /* (the block's copy, set by mod.c mod_begin before the part's voices render) */
#define E2Q(t, v) (BYP(t, BY_ENV2) ? 0 : (v)->env2 >> 9)   /* FILTER ENV's output, Q15 (0 while bypassed: it keeps running) */
/* L/RRY 1.1 (owner, ARP_SEQ_RUN_SWITCH_V1.md): the ARP and SEQ cards of GLO > MODULES have a third value, KEEPS RUNNING (OFF, FOLLOWS PATCH, KEEPS RUNNING). mods_keep: bit 0 ARP, bit 1 SEQ = KEEPS RUNNING
 * (a module that is OFF has its bit clear). FOLLOWS PATCH, the default, is today's behaviour. ui.c mods_apply sets it from the settings byte; ui.c ds_arp / ds_keys / the pattern lend and seq.c's panic read it */
#define MODK_ARP 1u
#define MODK_SEQ 2u
static volatile uint8_t mods_keep;
/* the arp's MODE as it plays now: the stored P_AMODE, or 0 (OFF) while MODULES switches it off: ARP OFF every mode, SEQ OFF the SEQUENCER
 * mode (15, seq.c AM_SEQ: it plays the steps). Every read that decides whether the arp plays goes through it (seq.c, params.c atgt_bits) */
#define AM_SEQ_ID 15
enum { SDIR_FWD, SDIR_REV, SDIR_PP, SDIR_RND, SDIR_N };   /* P_SDIR's values: FORWARD, REVERSE, PING PONG, RANDOM */
static inline int32_t arp_mode(const track_t *t)
{
    int32_t m = t->p[P_AMODE];
    return !m || (mods_off & MODS_ARP) || (m == AM_SEQ_ID && (mods_off & MODS_SEQ)) ? 0 : m;
}
/* .. its HOLD as it acts now. HOLD ARP (1) means "the arp keeps its chord": with the arp switched off by MODULES there is no chord to
 * keep, so no latch (0). HOLD ALL (2) latches the keys whatever the arp does. An arp whose own MODE is OFF: HOLD as stored (as ever) */
static inline int32_t arp_hold(const track_t *t)
{
    int32_t h = t->p[P_AHOLD];
    return h == 1 && t->p[P_AMODE] && !arp_mode(t) ? 0 : h;
}

/* ONE GLOBAL SCALE (L/RRY; owner design 2026-10-12, replaces SCALE LINK): SCALE and ROOT are settings of the instrument, not of a patch,
 * a part, a MULTI or a unit sound: scale_g (0 = CHROMATIC, the default; an unknown value reads as it) and root_g (0 = C), and the
 * OFF-SCALE KEYS setting offscale_g: OS_SNAP (the default) moves a key or MIDI note outside the scale to the NEAREST scale note (a tie
 * goes DOWN) before it reaches the parts (seq.c note_snap); OS_PLAY lets it pass. Chromatic: nothing to snap. The per-part P_SCALE /
 * P_ROOT / P_QUANT ids stay reserved (patch, MULTI and editor formats do not change) but nothing reads them (a MULTI or an old patch
 * record that holds a scale is read and discarded). Kept with the settings,
 * favorites.snd[15][3] (bit 7 the format flag, bit 6 PLAY, bits 0-3 the scale) and [4] (the root): ui.c ui_scale_set / scale_sync;
 * a zero byte (a new unit, any older blob) is CHROMATIC, C, SNAP. EVERY consumer reads scale_of / root_of (or scale_mask, note_snap:
 * seq.c); the UI edits scale_g / root_g / offscale_g only (ui_input.c scale_knob, the SCL quick layer). A note already sounding keeps
 * its pitch (every source remembers the notes it started) */
enum { OS_SNAP, OS_PLAY, OS_N };
static volatile int16_t scale_g, root_g;               /* the global SCALE (0 = CHROMATIC) and ROOT (0 = C) */
static volatile uint8_t scale_gen;                     /* bumped when SCALE / ROOT / OFF-SCALE change (ui.c scale_sync); seq.c keyboard_block rebuilds the arp's chords */
static volatile uint8_t offscale_g;                    /* OS_SNAP / OS_PLAY */
static int32_t scale_of(const track_t *t) { (void)t; return scale_g; }
static int32_t root_of(const track_t *t) { (void)t; return root_g; }

/* SWING of a track's step clock: TEMPO's, the one swing (owner 2026-11-24; was the track's own plus the global, #31). The sequencer
 * (seq.c step_samples) times steps with it. At 100 the even
 * steps are 1.4 x the straight length and the odd ones 0.6 x. */
#define SWING_MAX 100
static inline int32_t track_swing(const track_t *t)
{
    int32_t sw = song.g[G_SWING];
    (void)t;
    return sw < 0 ? 0 : sw > SWING_MAX ? SWING_MAX : sw;
}
/* the length of step idx of a straight length `base`, swung: even steps longer, odd ones shorter */
static inline uint32_t swing_step_len(const track_t *t, uint32_t base, uint32_t idx)
{
    int32_t sw = track_swing(t) * (int32_t)base / 250;
    return base + (uint32_t)((idx & 1u) ? -sw : sw);
}

/* ----------------------------------------------------------- system --- */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */
static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR in main.c) */
/* boot-loop guard (main.c): two boots in a row that die in the first 30 s -> UBOOT */
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
