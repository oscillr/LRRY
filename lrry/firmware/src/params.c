/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H"};
/* LFO 2 (1.2, #154). SYNC: OFF (RATE), or one cycle per note value of the tempo, longest first (LSYNC_DIV: its N_DIV);
 * TRIG: NOTE restarts it at PHS on a fresh phrase (as before), FREE never; POL: BI -1..+1 (as before), UNI 0..+1 */
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32",
                                       "4T", "2T", "32T", "2D", "4D", "8D", "16D"};   /* (append-only; the knob order: LSYNC_ORDER) */
static const uint8_t LSYNC_DIV[18] = {0, 9, 8, 7, 6, 0, 1, 4, 2, 5, 3, 10, 11, 12, 13, 14, 15, 16};
static const char *const N_LTRIG[] = {"NOTE", "FREE"};
static const char *const N_LPOL[] = {"BI", "UNI"};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT",   /* (append-only: seq.c AM_*) */
                                       "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD", "SEQ"};
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR",
                                     "4T", "2T", "32T", "2D", "4D", "8D", "16D"};   /* (append-only: stored indices; fx.c div_samples) */
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"};
static const char *const N_HOLD[] = {"OFF", "ARP", "ALL"};   /* P_AHOLD: 0/1 as before, 2 = ALL (keys latch with the arp off too) */
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_DMODE[] = {"DIGI", "PING"};   /* G_DMODE: the card's value and the fade reasons, 5 characters at most. 0.2.16: 0 DIGITAL, 1 PING-PONG (2026-12-02: 2 RANDOM and
                                                         * 3 OCT UP are gone, the stereo plan; a stored one loads as PING-PONG: param_fit, the list's end) */
static const char *const N_DMODE_FULL[] = {"DIGITAL", "PING-PONG"};
static const char *const N_SLOPE[] = {"-", "12dB", "24dB"};   /* the multimode filter's SLOPE: 1, 2 (0: clamped to 1, no store holds it) */
/* The TWIN FILTER's stored values (ext.h; cloud job B, TWIN_FILTER_DESIGN_2 3.1, EXTENSION_BLOCK_PLAN 2A): TYPE on id 43, CUTOFF 2 on 106, RES 2 on 25, DRIVE on 26, BLEND on 101, and the
 * extension slots X0..X14 (XTP below). The old filter TYPE (1.5, #104: LP / BP / HP) was retired: id 101 is BLEND */
static const char *const N_TWTYPE[] = {"OFF", "LP", "BP", "HP", "NOTCH", "LADDER", "COMB"};   /* (append-only: stored) */
static const char *const N_LAYOUT[] = {"DRIVE IN", "SANDWICH", "CROSS", "LANES", "FLT>DIRT", "CHAIN", "3+1", "3>FLT", "FOUR"};   /* LAYOUT (owner 2026-11-22): how filter A, filter B, DIRT A and DIRT B are wired, lrry_voice.c LRRY_LAYOUT (same order) */
static const char *const N_SUBOCT[] = {"-2", "-1", "0"};      /* stored 0..2 */
static const char *const N_SUBWAVE[] = {"SINE", "TRI", "SQUARE", "PULSE"};   /* (append-only) */
static const char *const N_CYMODE[] = {"LOOP", "ONCE"};
/* L/RRY (phase 4.3a): the voice's choices. MODEL: lrry_voice.c M_*; TYPE of a dirt unit: D_* (OFF SOFT HARD FOLD FUZZ CRUSH); DIRT ROUTE: parallel or serial */
static const char *const N_LMODEL[] = {"SAW", "TRI", "SINE", "PULSE", "SYNC", "SUPER", "FM", "WAVEFOLD"};
static const char *const N_NZTYPE[] = {"WHITE", "PINK", "BROWN"};   /* NOISE TYPE (PHASE58; L/RRY's COLR tilt as three choices; append-only) */
static const char *const N_DTYPE[] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH"};
/* ENV SYNC (1.5, #175; voice.c esync_coef): ATK DEC REL as note values of the tempo, shortest first. 0..127 split
 * evenly over these 25 (param_format's F_INT name list: value v is ESYNC_NAMES[v * 25 / 128]); ESYNC_UNITS: each in
 * 1/384 of a bar of 4/4 (a quarter 96), 0 = the shortest time ATK / DEC / REL 0 has. 0-terminated (param_format) */
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2BAR", "3BAR", "4BAR", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static const param_desc_t ESYNC_DESC[6] = {   /* ATK DEC REL with ENV SYNC on: the range and defaults as ever */
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
    {"ATK2", F_INT, 0, 127, 10, ESYNC_NAMES, 0},  /* L/RRY: ENV 2's (ENV SYNC is both envelopes') */
    {"DEC2", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL2", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }   /* (param_format's split) */
/* P_KTRK (id 27, L/RRY 0.2.21) took the id of the retired QNT (OFF / SNAP / WHITE / SEQ; owner 2026-10-12: the OFF-SCALE KEYS setting is global, core.h
 * offscale_g). Every store writes QNT 0 (up_def, project.c) and 0 is KEY TRK off, so no stored sound changes. Its labels are gone */
/* chord keys (chord.c): OFF, the diatonic triad / seventh of the track's ROOT and SCALE on the key, fixed shapes */
static const char *const N_CHRD[] = {"OFF", "DIA3", "DIA7", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7", "SUS4", "POW"};
static const char *const N_OFFSCALE[] = {"SNAP", "PLAY"};   /* core.h offscale_g: OS_SNAP, OS_PLAY (SCALE page K3) */
static const char *const N_VOIC[] = {"CLOSE", "OPEN", "INV1", "INV2", "+OCT"};   /* VC_CLOSE .. VC_BASS */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG"};   /* V_POLY .. V_LEGATO. UNISON (V_UNISON, voice.c mono_play) is NOT offered: 2026-11-13, owner ("we shouldn't offer Unison ...
                                                                         * because the users can go to the wildest settings and it still should work"): one key starts the whole stack, so a UNISON part's real peak ran 16 points over what the counter predicts (bench 1113C / 1113D, #005 SPLIT BELLY: 92.2 % and 93.9 % at the number the screen showed, a missed half, a shed voice and one click). The engine's code is kept */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
static const char *const N_CLOCK[] = {"INT", "USB", "TRS", "AUTO"};   /* (stored 0..2 as ever; 3 AUTO, L/RRY 0.2.14: core.h CLK_AUTO) */
/* MIDI IN (seq.c midi_pch), GLO > MIDI K3: OWN CH (stored 0) = each part listens on its own channel (P1 CH, P2 CH; default 1 and 2), the others
 * are ignored / SELECTED (1) = every channel plays the part chosen with ALGORITHM (values 2..4, the former CH5-8 .. CH13-16 blocks, read as OWN CH) */
static const char *const N_ROUTE[] = {"OWN CH", "SELECTED"};   /* (was PARTS, SEL: the same stored 0, 1) */
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_BM[] = {"OFF", "40Hz", "50Hz", "63Hz", "80Hz", "100Hz", "125Hz", "160Hz", "200Hz", "250Hz", "315Hz", "400Hz"};   /* G_BM (core.h, 0.2.19): BASS MONO, OFF or the corner below which the master is mono (fx.c BM_HZ) */
static const char *const N_SHP[] = {"UP", "DOWN"};   /* G_SHPITCH (core.h, 0.2.19): SHIM's return an octave up (as ever) or down (0.2.25, owner: BOTH removed; a stored BOTH reads UP) */
static const char *const N_RTYPE[] = {"ROOM", "SPRING", "HALL", "SHIM", "RESO", "PLATE"};   /* G_RTYPE: the reverb bus's model (fx.c); SHIM, RESO ported from JIANT; PLATE (0.2.14) after the CHOMPI firmware's reverb */
/* 2026-12-02 (owner: "we don't need all the different reverb", the stereo plan): REVERB TYPE plays ROOM, HALL or PLATE. SPRING (1), SHIM (3) and RESO (4) keep their codes
 * (old projects and patches load), the knob skips them (enum_skip), a load turns them into their replacement (param_fit) and a stored one plays it (fx.c, budget.c):
 * SPRING -> PLATE, SHIM and RESO -> HALL; a value past PLATE plays ROOM */
static uint32_t rtype_run(int32_t v)
{
    return v == 1 || v == 5 ? 5u : v >= 2 && v <= 4 ? 2u : 0u;
}
static const char *const N_GO[] = {"--", "GO"};
/* modulation matrix (mod.c): sources, destinations.
 * Append-only (stored values keep their meaning): S&H SLEW and DEPTH (#132) came after EXPR and E8 */
/* (L/RRY: "AENV" is ENV 1, the AMP ENV: stored value 2, mod.c MS_ENV) */
static const char *const N_MSRC[] = {"OFF", "LFO1", "AENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H", "SLEW",
                                     "ENV2", "LFO2",   /* L/RRY: ENV 2, LFO 2 (step 3) */
                                     "MORPH",                  /* L/RRY step 4b: the part's MORPH fader, 0..1 (mod.c MS_MORPH); L/RRY phase 51: L/RRY's DUCK (14) removed, no ducker */
                                     "CYCLE",                  /* cloud job B: the CYCLE envelope (mod.c MS_CYCLE; job F) */
                                     "BREATH", "FOOT",
                                     "BEND", "SUS"};   /* owner 2026-12-01: the PITCH BEND and the SUSTAIN pedal as matrix sources (mod.c MS_BEND, MS_SUS), appended */   /* L/RRY 1.1 (owner 2026-10-25: "we do not need to say controller; breath and foot is enough"): MIDI CC2 and CC4 as matrix sources, appended (mod.c MS_BREATH, MS_FOOT) */
/* L/RRY phase 51 (mod.c MD_*): the destinations' stored keys (the unit's sound tool's names, the editor's VALUE_NAMES keys; the unit shows mod_dst_name's full words). A key of a freed number
 * names its L/RRY value; "-" a spare (not offered) */
static const char *const N_MDST[] = {"OFF", "PITCH", "CUT", "SHP", "AMP", "PAN", "NZPAN", "RGPAN", "DAPAN", "DBPAN", "RAT1",
                                     "VIB", "O1P1", "O1P2", "O1P3", "O2P1", "O2P2", "O2P3", "O1LVL", "O2LVL", "DEP1",
                                     "RAT2", "DEP2",
                                     "TRIM", "NZLVL", "RGLVL", "O1CRS", "O1FIN", "O2CRS", "O2FIN", "DALVL", "DBLVL",
                                     "ATK2", "DEC2", "SUS2", "REL2", "E2FLT", "O1BAL", "FRES",
                                     "O2BAL", "NZBAL", "RGBAL", "REV", "CHO", "DLY", "DFB",
                                     "FMODE",
                                     "AATK", "ADEC", "ASUS", "AREL",
                                     "CUT2", "FRES2", "FDRV", "FBLND", "SUBLV", "DADRY",
                                     "O1PAN", "O2PAN", "APAN", "BPAN", "SUB PAN", "DBDRY", "BDRV",
                                     "DRIFT", "WARMTH",   /* owner 2026-12-01: ANALOG DRIFT, ANALOG WARMTH (mod.c MD_DRIFT, MD_WARMTH) */
                                     "SUB OSC BUS"};   /* 2026-12-07: SUB OSC BUS (mod.c MD_SUBBUS), its shown name */

/* ARP TARGET's names (atgt_bits below): the values stay 0 ALL, 1 OSC 1, 2 OSC 2 (saved patches load unchanged); 3 NOISE, 4 SUB, 5 RING added 2026-11-22 */
static const char *const N_SDIR[] = {"FORWARD", "REVERSE", "PING PONG", "RANDOM"};   /* P_SDIR (core.h SDIR_*) */
static const char *const N_ATG[] = {"ALL", "OSC 1", "OSC 2", "NOISE", "SUB", "RING"};

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PFREE {"-", F_INT, 0, 0, 0, 0, 0}   /* a free id (core.h P_FREE*) */
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 112),      /* 0.2.19: the MIXER level, unity (112 = 0 dB) by default; the sound's loudness is P_TRIM */
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_FREE_8] = PFREE,
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_PCT, 50, 75, 50),   /* NOT USED since 2026-11-24 (owner: one swing, TEMPO's): still stored, on no page, read by nothing. owner 2026-10-28: 50 .. 75 %, 50 = straight; stored and shown as that percentage (seq.c sw_old turns it into the old 0..100 timing scale) */
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_HOLD, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_RES2] = PD("RES", F_PCT, -64, 127, 0),       /* TWIN FILTER RES 2 (id 25, was ROOT): 0..127 (the damping law) for LP BP HP NOTCH LADDER, FEEDBACK -64..+63 on COMB (tw_desc): the stored range is both. Default 0 (stored: nothing; a chosen type starts from RES 0) */
    [P_DRV2] = PD("DRIVE", F_PCT, 0, 127, 0),       /* TWIN FILTER DRIVE (id 26, was SCALE): 0 = not run */
    [P_KTRK] = PD("KTRK", F_KTRK, -63, 63, 32),    /* 0.2.21: the multimode filter's KEY TRK (core.h UF_KT), -100..+100 %; 0.2.22 (owner): the default is 32 (shown +51 %; 50 % is between 31 and 32): a new / INIT sound and the unit's sounds track the keys, except the BASS, PERC and KICK ones, which set 0 (tools/gen_lrry_sounds.py), and the STORED default stays 0 (upreset.c up_def) */
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_DIV, 2),
    [P_SSWING] = PD("SWG", F_PCT, 50, 75, 50),   /* .. the same, the pattern's: NOT USED since 2026-11-24 (one swing, TEMPO's), still stored with the pattern */
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_FREE_33] = PFREE,
    [P_CHOR] = PD("CHO", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_TWTYPE] = PE("TYPE", N_TWTYPE, 0),       /* TWIN FILTER TYPE (id 43, was ALLOC: on no page, never read since T0227): OFF = filter 2 not run, the sound as before */
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_PAN, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    /* the SLICER's ids (removed). The MULTIMODE FILTER (L/RRY 0.2.9, voice.c uf_run; core.h UF_STEPS), 
     * CUT (dial steps, 30 Hz .. 16 kHz, the open end the default), RES (0 = Q 0.7), MODE (LP .. BP .. HP), SLOPE (12 / 24 dB). The
     * defaults are the bypass (MODE LP, CUT open: the filter is not run, bit for bit as without it) */
    [P_FREEA] = PD("CUT", F_FILT, 0, UF_STEPS, UF_STEPS),
    [P_FREEB] = PD("RES", F_PCT, 0, 127, 0),
    [P_FREEC] = PD("MODE", F_FMODE, 0, UF_HP, 0),   /* FILTER A's MODE, L/RRY's card as it was: 0 LP .. 64 BP .. 127 HP, shown "LP" "LP>BP" "BP" "BP>HP" "HP" (F_FMODE); lrry_voice.c lrry_fa_weights is voice.c uf_run's blend */
    [P_FREED] = {"SLOPE", F_ENUM, 1, 2, 1, N_SLOPE, 0},
#define MSLOT(k) [P_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [P_M##k##DST] = PE("DST" #k, N_MDST, 0), \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4), MSLOT(5), MSLOT(6), MSLOT(7), MSLOT(8),
    MSLOT(9), MSLOT(10), MSLOT(11), MSLOT(12),   /* owner 2026-12-01: 12 slots, 9..12 on the ids that were free (core.h MSLOT_TAB) */
#undef MSLOT
    /* L/RRY: the free ids (core.h PL_*: P_ED_FX, OP ENV, the lane levels; the ones no L/RRY parameter
     * took yet): no label, no range, on no page, in no list; a stored value loads as 0 */
    /* L/RRY: ENV 2 (voice.c env2_tick), ENV 1's ranges and defaults; routed only through the matrix (mod.c MS_ENV2). The
     * labels end in 2: unique for the editor's library keys and in every list (ENV 1's are ATK DEC SUS REL) */
    [P_E2ATK] = PD("ATK2", F_TIME, 0, 127, 10),
    [P_E2DEC] = PD("DEC2", F_TIME, 0, 127, 70),
    [P_E2SUS] = PD("SUS2", F_PCT, 0, 127, 90),
    [P_E2REL] = PD("REL2", F_TIME, 0, 127, 60),
    /* L/RRY: LFO 2 (voice.c lfo_tick, LFO 1's code), its ranges and defaults; routed only through the matrix (MS_LFO2) */
    [P_L2RATE] = PD("RATE2", F_LFOHZ, 0, 127, 51),   /* L/RRY phase 56 (owner, test2: both LFOs ran at 1.18 Hz in every patch): 0.73 Hz, LFO 1's 1.18 Hz / 1.62 (no whole-number ratio: the two never lock) */
    [P_L2WAVE] = PE("WAVE2", N_LWAVE, 0),
    [P_L2PHASE] = PD("PHS2", F_INT, 0, 127, 0),
    [P_L2FADE] = PD("FADE2", F_TIME, 0, 127, 0),
    [P_CHRD] = PE("CHRD", N_CHRD, 0),
    [P_VOIC] = PE("VOIC", N_VOIC, 0),
    [P_L2SYNC] = PE("SYNC2", N_LSYNC, 0),
    [P_L2TRIG] = PE("TRIG2", N_LTRIG, 1),   /* L/RRY 0.2.2: FREE (free-running) is the default, NOTE the option */
    [P_L2POL] = PE("POL2", N_LPOL, 0),
    [P_ATGT] = PE("TRGT", N_ATG, 0),             /* ARP TARGET (SPEC 2.3): ALL, OSC 1, OSC 2, NOISE, SUB, RING */
    [P_SDIR] = PE("DIR", N_SDIR, 0),             /* the SEQUENCE's DIRECTION (owner 2026-11-22): FORWARD .. RANDOM, ARP 3/3 */
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),
    [P_LTRIG] = PE("TRIG", N_LTRIG, 1),    /* L/RRY 0.2.2: FREE by default (was NOTE); the sparse patch store keeps NOTE as its own default: upreset.c up_def */
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_SQNT] = PE("QNTZ", N_ONOFF, 1),            /* ON: every step on its start, as before 1.2 */
    [P_SPRD] = PD("SPRD", F_PCT, 0, 127, 0),      /* #148: 0 = every voice on PAN, as before (fx.c mix_spread) */
    [P_DADRY] = PD("DRY", F_PCT, 0, 127, 0),       /* DIRT A DRY (owner 2026-11-25; 2026-12-02 a true dry / wet: "If it's on 100%, that means it should be 100% dry"): 0 the dirt alone, 100 % the clean input alone, a crossfade between */
    [P_DBDRY] = PD("DRY", F_PCT, 0, 127, 0),       /* DIRT B DRY */
    [P_DRIFT] = PD("ANALOG DRIFT", F_PCT, 0, 127, 0),   /* ANALOG DRIFT (owner 2026-11-26, from DUELL 1.4; ROUTING K3): each voice its own tuning, cutoff and envelope times, the tuning wandering (voice.c drift_voice); 0 = not run */
    [P_WARMTH] = PD("ANALOG WARMTH", F_PCT, 0, 100, AW_DEF),   /* ANALOG WARMTH (owner 2026-11-26, from DUELL 1.4; ROUTING K4): the master's analog stage at this patch's value (fx.c warm_stage); 0 = not run */
    [P_BGUARD] = PE("BASS GUARD", N_ONOFF, 0),   /* BASS GUARD (owner 2026-12-02: "Bass Guard it's called. Default on for leads and basses."; VOICE 2/2 K4): ON keeps the bass under a resonant TWIN LADDER and a negative TWIN COMB, and under DIRT FOLD (lrry_voice.c LK_BK); OFF the stages as before, bit for bit (a classic ladder's thinning). OFF by default (an INIT patch, every category but LEAD and BASS); the LEAD and BASS patches are ON (tools/gen_lrry_sounds.py). Saved with the patch, never morphs */
    [P_BLEND] = PD("BLEND", F_BIPCT, -64, 63, 0), /* TWIN FILTER BLEND (id 101, was the filter TYPE): -64 filter 1 alone, 0 both, +63 filter 2 alone */
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),          /* 1.5 (#175): OFF = ATK DEC REL in ms, as before (voice.c esync) */
    [P_CUT2] = {"CUTOFF", F_INT, -63, 82, 0, 0, 0}, /* TWIN FILTER CUTOFF 2 (id 106, was the retired DUCK NOTE, 0.2.24 / 0.2.25's EQ switch): ONE stored value with two meanings (tw_desc): LINK on = OFFSET -63..+63 dial steps from filter 1's cutoff, LINK off = CUTOFF 0..82, on COMB TUNE -24..+24 semitones; the stored range is all of them */
    [P_TRIM] = PD("TRIM", F_DB, 0, 127, 104),      /* 0.2.19: the PATCH TRIM (core.h), on the id of the legacy DUCK HOLD (0.2.5, never read); the old default level */
    /* L/RRY: ENV 2 DEST and LFO 2 DEST (the classic arrangement, SPEC 2.4): ENV 2 / LFO 2's own depths, ENV 1 DEST's and LFO 1
     * DEST's units and ranges (voice.c track_render adds them where ENV 1's and LFO 1's go). Default 0: every stored sound
     * loads as before (a store without them takes the default); a new sound sets ENV 2 FLT (+40) itself */
    [P_E2FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_E2SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_L2PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_L2FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_L2SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
};

/* The extension slots' descriptors (ext.h, EXTENSION_BLOCK_PLAN 2A; cloud job B): one for each of the NX slots, wide id 128 + k, beside TP[]. Ranges and defaults are the plan's; where it left a
 * default open this table picks (and the report says so): CYCLE MODE LOOP, RISE 10 and FALL 70 (ENV 2's ATK2 and DEC2 defaults: TP[P_E2ATK], TP[P_E2DEC]), RES 2 0.
 * Every label fits a 50 px card in the small font (tests/xvalues_test.c measures them with the unit's own font table); a longer name would break at a space or be cut.
 * The pages (job H) and the editor's layout generator (tests/editordump.c, job I) read this table: they need no other. A value read by other code through XV(t, k) */
static const param_desc_t XTP[NX] = {
    [X_ROUTE] = PE("ROUTING", N_LAYOUT, 0),       /* ROUTING (owner 2026-12-07: named ROUTING, was LAYOUT; owner 2026-11-22; was ROUTE SERIES / PARALLEL): DRIVE IN by default, the smooth one */
    [X_LINK] = PE("LINK", N_ONOFF, 1),             /* ON: filter 2's cutoff = filter 1's effective cutoff + OFFSET (CUTOFF 2); OFF: CUTOFF 2 is its own cutoff */
    [X_KTRK2] = PD("KTRK2", F_KTRK, -63, 63, 0),   /* filter 2's own KEY TRK, as P_KTRK's */
    [X_ENV2] = PD("ENV2", F_BIPCT, -64, 63, 0),    /* ENV 2 -> CUTOFF 2 (TUNE on COMB) */
    [X_LFO1] = PD("LFO1", F_BIPCT, -64, 63, 0),    /* LFO 1 -> CUTOFF 2 */
    [X_LFO2] = PD("LFO2", F_BIPCT, -64, 63, 0),    /* LFO 2 -> CUTOFF 2 */
    [X_SUBLVL] = PD("LEVEL", F_PCT, 0, 127, 0),    /* SUB LEVEL: 0 = not run */
    [X_SUBOCT] = PE("OCTAVE", N_SUBOCT, 1),        /* -2, -1, 0 stored 0..2; -1 */
    [X_SUBWAVE] = PE("WAVE", N_SUBWAVE, 0),
    [X_SUBBAL] = PD("BAL", F_SBUS, -64, 63, 0),   /* (owner 2026-12-02: "one knob ... on the left A, on the middle B, and on the right C. When you are in between A and B, it's a blend of A and B. When you are between B and C, it's a blend of C and B": -64 bus A, 0 bus B, +63 bus C, the clean bus after every filter and DIRT (lrry_param.c); 0 is B, the knob's middle); before: A / BOTH / B like every source's BUS, owner 2026-11-29; was SUB HARMONICS, never played) */
    [X_CYMODE] = PE("MODE", N_CYMODE, 0),          /* LOOP (the cycling one) / ONCE */
    [X_CYRISE] = PD("RISE", F_TIME, 0, 127, 10),   /* the ATK time table; note values with SYNC on (xdesc) */
    [X_CYFALL] = PD("FALL", F_TIME, 0, 127, 70),   /* the DEC time table */
    [X_CYCURVE] = PD("CURVE", F_BIPCT, -64, 63, 0),
    [X_CYSYNC] = PE("SYNC", N_ONOFF, 0),           /* CYCLE's own SYNC switch (not ENV SYNC) */
    /* L/RRY 1.1 (owner, DEST pages): per-source depth cards. Each runs through the matrix's smooth path as a virtual route (mod.c mod_vr_*), so it is as clean as the same route in a slot. The stored
     * labels are keys (LBL_SHOWN gives the words); depths -64..+63, 0 = off */
    [X_EDBDRV] = PD("DBDRV", F_BIPCT, -64, 63, 0), /* AMP ENV to DIRT B DRIVE (L/RRY phase 51; was AMP ENV to SATURATION) */
    [X_E2BLD] = PD("FBLND", F_BIPCT, -64, 63, 0),  /* FILTER ENV to FILTER BLEND */
    [X_E2DADRV] = PD("DADRV", F_BIPCT, -64, 63, 0),/* FILTER ENV to DIRT A DRIVE (L/RRY's FILTER DRIVE, P_DRV2) */
    [X_E2RES] = PD("MRES", F_BIPCT, -64, 63, 0),   /* FILTER ENV to MULTI RES */
    [X_CYCUT2] = PD("TCUT", F_BIPCT, -64, 63, 0),  /* CYCLE to TWIN CUTOFF */
    [X_CYPAN] = PD("PAN", F_BIPCT, -64, 63, 0),    /* CYCLE to PAN */
    [X_CYPIT] = PD("PIT", F_BIPCT, -64, 63, 0),    /* CYCLE to PITCH */
    [X_L2RES2] = PD("TRES", F_BIPCT, -64, 63, 0),  /* LFO 2 to TWIN RES */
    [X_L2FAPAN] = PD("MFPAN", F_BIPCT, -64, 63, 0),/* LFO 2 to MULTI FILTER PAN (L/RRY phase 51; was LFO 2 to MULTI MODE) */
    [X_L2BLD] = PD("FBLND", F_BIPCT, -64, 63, 0),  /* LFO 2 to FILTER BLEND */
    [X_LFO1LVL] = PD("LVL", F_PCT, 0, 127, 127),   /* LFO 1 LEVEL: the LFO's master depth (127 = 100 %, today's behaviour; the matrix DEPTH slots multiply on top) */
    [X_LFO2LVL] = PD("LVL", F_PCT, 0, 127, 127),   /* LFO 2 LEVEL */
    [X_STRUM] = {"STRUM", F_INT, 0, 100, 0, 0, "ms"},   /* X27 (L/RRY 1.1 item 144): the CHORD page's K3, ms between a chord's tones, low to high (seq.c strum_block); 0 shows OFF (ui_draw.c strum_card), as DUCK ATK's F_INT "ms" otherwise */
    /* L/RRY (phase 4.3a, ext.h X28 .. X63; the list with ranges and meanings: LRRY/PARAM_LIST.md). Labels as short as the other slots'; a page card's wording is the owner's (pages are not designed yet) */
    [X_O1MODEL] = PE("MODEL", N_LMODEL, 0), [X_O1COARSE] = PD("COARSE", F_SEMI, -24, 24, 0), [X_O1FINE] = {"FINE", F_INT, -50, 50, 0, 0, "ct"},
    [X_O1LVL] = PD("LEVEL", F_PCT, 0, 127, 64), [X_O1PAN] = PD("PAN", F_PAN, -64, 63, 0), [X_O1BAL] = PD("BAL", F_BUS, -64, 63, 0),
    [X_O1P1] = PD("P1", F_PCT, 0, 127, 64), [X_O1P2] = PD("P2", F_PCT, 0, 127, 64), [X_O1P3] = PD("P3", F_PCT, 0, 127, 64),
    [X_O2MODEL] = PE("MODEL", N_LMODEL, 0), [X_O2COARSE] = PD("COARSE", F_SEMI, -24, 24, 0), [X_O2FINE] = {"FINE", F_INT, -50, 50, 0, 0, "ct"},
    [X_O2LVL] = PD("LEVEL", F_PCT, 0, 127, 0), [X_O2PAN] = PD("PAN", F_PAN, -64, 63, 0), [X_O2BAL] = PD("BAL", F_BUS, -64, 63, 0),
    [X_O2P1] = PD("P1", F_PCT, 0, 127, 64), [X_O2P2] = PD("P2", F_PCT, 0, 127, 64), [X_O2P3] = PD("P3", F_PCT, 0, 127, 64),
    [X_NZLVL] = PD("LEVEL", F_PCT, 0, 127, 0), [X_NZPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_NZBAL] = PD("BAL", F_BUS, -64, 63, 0),
    [X_RGLVL] = PD("LEVEL", F_PCT, 0, 127, 0), [X_RGPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_RGBAL] = PD("BAL", F_BUS, -64, 63, 0),
    [X_FAPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_FBPAN] = PD("PAN", F_PAN, -64, 63, 0),
    [X_DATYPE] = PE("TYPE", N_DTYPE, 0), [X_DAPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_DALVL] = PD("LEVEL", F_PCT, 0, 127, 127),
    [X_DBTYPE] = PE("TYPE", N_DTYPE, 0), [X_DBDRV] = PD("DRIVE", F_PCT, 0, 127, 0), [X_DBPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_DBLVL] = PD("LEVEL", F_PCT, 0, 127, 127),
    [X_E2PIT] = PD("PIT", F_BIPCT, -64, 63, 0),    /* FILTER ENV to PITCH (owner 2026-11-23; X61 was the retired DIRT ROUTE) */
    [X_SUBPAN] = PD("PAN", F_PAN, -64, 63, 0),   /* SUB PAN (phase 50; X62 was OUTPUT MID): a pan position like the others (owner 2026-11-18: left, center, right) */
    [X_RETIRED63] = PE("TYPE", N_NZTYPE, 0),    /* X63 = NOISE TYPE (PHASE58; was retired OUTPUT SIDE): WHITE PINK BROWN, never morphs (morph.c T_NEV) */
};
static const param_desc_t XTP_SYNC[2] = {          /* CYCLE RISE / FALL with SYNC on: as ENV SYNC's ATK / DEC (ESYNC_DESC) */
    {"RISE", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"FALL", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
};
/* the TWIN FILTER's one-value-two-meanings: CUTOFF 2 is filter 1's OFFSET while LINK is on, filter 2's own CUTOFF with LINK off, TUNE on COMB (semitones around the note); RES 2 is RES (0..127) or, on COMB,
 * FDBK (FEEDBACK, -64..+63). TP[P_CUT2] / TP[P_RES2] hold the range of all of them (what is stored and clamped); tw_desc gives the one that applies (a page card, the editor, the matrix) */
enum { TT_OFF, TT_LP, TT_BP, TT_HP, TT_NOTCH, TT_LADDER, TT_COMB };   /* P_TWTYPE (N_TWTYPE) */
/* the TWIN FILTER's page helpers (ext.h). TWIN is on: TYPE is not OFF (a stored TYPE out of range reads OFF) */
int twin_on(const track_t *t) { return (uint32_t)t->p[P_TWTYPE] - 1u < (uint32_t)TT_COMB; }
/* LINK on or off, keeping the sound: CUTOFF 2 changes meaning with it (OFFSET -36..+36 whole semitones from filter 1's knob, or a dial 0..82), so the stored value is converted using filter 1's knob
 * (a dial step is 1.324 semitones: the conversion rounds to the nearest whole value either way). On COMB (TUNE: LINK is not read) the switch alone. The converted value is clamped to the new range */
void twin_link_set(track_t *t, int on)
{
    int32_t knob = clamp(t->p[P_FREEA], 0, UF_STEPS), c = t->p[P_CUT2];
    on = on != 0;
    if (on != (XV(t, X_LINK) != 0) && t->p[P_TWTYPE] != TT_COMB)
        t->p[P_CUT2] = (int16_t)(on ? clamp(TW_STEPS_OFF(c - knob), -TW_OFF_MAX, TW_OFF_MAX) : clamp(knob + TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)), 0, UF_STEPS));
    XV(t, X_LINK) = (int16_t)on;
}
/* TYPE (TT_*); entering or leaving COMB gives RES 2 (RES / FEEDBACK) and CUTOFF 2 (OFFSET or CUTOFF / TUNE) the new kind's defaults, so a RES of 0
 * never becomes the strongest negative feedback and a TUNE never reads as an offset */
void twin_type_set(track_t *t, int type)
{
    if (type < TT_OFF || type > TT_COMB)
        return;
    if ((t->p[P_TWTYPE] == TT_COMB) != (type == TT_COMB)) {
        t->p[P_RES2] = 0;
        t->p[P_CUT2] = (int16_t)(type == TT_COMB || XV(t, X_LINK) ? 0 : UF_STEPS);
    }
    t->p[P_TWTYPE] = (int16_t)type;
}
static const param_desc_t TWD_OFFSET = {"OFFSET", F_DSEMI, -TW_OFF_MAX, TW_OFF_MAX, 0, 0, 0};   /* (1.0, owner: whole semitones, 3 octaves; the stored value past it is clamped by the filter and shown clamped) */
static const param_desc_t TWD_CUTOFF = {"CUTOFF", F_FILT, 0, UF_STEPS, UF_STEPS, 0, 0};
static const param_desc_t TWD_TUNE = {"TUNE", F_SEMI, -24, 24, 0, 0, 0};
static const param_desc_t TWD_RES = {"RES", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t TWD_FDBK = {"FDBK", F_BIPCT, -64, 63, 0, 0, 0};
static const param_desc_t SCALE_D = PE("SCALE", N_SCALE, 0);     /* the instrument's SCALE and ROOT (core.h scale_g, root_g: the SCALE page, ui_input.c scale_knob): not parameters of a part, so no P_ id (25 and 26 are the TWIN FILTER's now) */
static const param_desc_t ROOT_D = PD("ROOT", F_NOTE, 0, 11, 0);
static const param_desc_t XFREE_D = PFREE;
/* L/RRY OSC P1 P2 P3 by MODEL (stored MODEL numbers 0 SAW, 1 TRIANGLE, 2 SINE, 3 PULSE, 4 SYNC, 5 SUPERSAW, 6 FM, 7 FOLD; the meanings are lrry_param.c's decode; PAGE_ORDER_PROPOSAL table 1c): the names the cards show.
 * SYNC's RATIO is 1.0 .. 8.0, FM's 0.5 .. 8.0 (F_SYRAT, F_FMRAT), SAWS is the number of saws 1 .. 7 (F_SAWS); the rest are shares of the range */
static const param_desc_t LPD[8][3] = {
    {{0}, {0}, {0}}, {{0}, {0}, {0}}, {{0}, {0}, {0}},                                       /* SAW, TRIANGLE, SINE: none */
    {{"WIDTH", F_PCT, 0, 127, 64, 0, 0}, {0}, {0}},                                           /* PULSE */
    {{"RATIO", F_SYRAT, 0, 127, 64, 0, 0}, {0}, {0}},                                         /* SYNC */
    {{"DETUNE", F_PCT, 0, 127, 64, 0, 0}, {"SAWS", F_SAWS, 0, 127, 64, 0, 0}, {"SPREAD", F_PCT, 0, 127, 64, 0, 0}},   /* SUPERSAW */
    {{"RATIO", F_FMRAT, 0, 127, 64, 0, 0}, {"INDEX", F_PCT, 0, 127, 64, 0, 0}, {0}},          /* FM */
    {{"AMOUNT", F_PCT, 0, 127, 64, 0, 0}, {0}, {0}},                                          /* FOLD */
};
/* extension slot k's descriptor for part t (CYCLE's RISE / FALL by its SYNC switch); t 0: the stored range alone */
static const param_desc_t *xdesc(const track_t *t, uint32_t k)
{
    if (k >= NX)
        return &XFREE_D;
    if (t && XV(t, X_CYSYNC) && (k == X_CYRISE || k == X_CYFALL))
        return &XTP_SYNC[k - X_CYRISE];
    if (t && ((k >= X_O1P1 && k <= X_O1P3) || (k >= X_O2P1 && k <= X_O2P3))) {   /* L/RRY OSC P1 P2 P3: the chosen MODEL's own control names (PAGE_ORDER_PROPOSAL table 1c); a model without that control: the stored range (the card hides, ui_draw.c osc_card_hidden) */
        uint32_t o2 = k >= X_O2P1, m = (uint32_t)clamp(XV(t, o2 ? X_O2MODEL : X_O1MODEL), 0, 7), i = k - (o2 ? X_O2P1 : X_O1P1);
        if (LPD[m][i].label)
            return &LPD[m][i];
    }
    return &XTP[k];
}
static const param_desc_t *tw_desc(const track_t *t, uint32_t id)
{
    int comb = t->p[P_TWTYPE] == TT_COMB;
    if (id == P_CUT2)
        return comb ? &TWD_TUNE : XV(t, X_LINK) ? &TWD_OFFSET : &TWD_CUTOFF;
    return comb ? &TWD_FDBK : &TWD_RES;
}
/* every common track parameter back to its default, the extension slots too (a sound load, INIT) */
static void ext_defaults(track_t *t)
{
    uint32_t k;
    for (k = 0; k < NX; k++)
        XV(t, k) = XTP[k].def;
}

static const param_desc_t GP[G_COUNT + 7u] = {
    [G_BPM] = PD("TEMPO", F_BPM, 40, 240, 120),
    [G_SWING] = PD("SWG", F_PCT, 50, 75, 50),   /* .. the same, the whole instrument's (TEMPO) */
    [G_CLOCK] = PE("CLK", N_CLOCK, CLK_AUTO),   /* L/RRY 0.2.14: AUTO by default (a fresh unit, ERASE DATA, RESTORE LAST OFF) */
    [G_TUNE] = PD("TUNE", F_TUNEHZ, TUNE_MIN, TUNE_MAX, TUNE_DEF),   /* 0.2.22: the frequency of A4 in 0.1 Hz (was cents); edited on MENU > AUDIO TUNE (menu_items.c MI_TUNE) */
    [G_DTIME] = PE("TIME", N_DIV, 1),
    [G_DFDBK] = PD("FDBK", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("COLR", F_PCT, 0, 127, 70),
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),   /* 2026-11-23: no longer a control and on no page (the delay's MIX is P_DLY, the chain); its byte in a patch's set is the chain's mark (core.h FX_CHAIN, ui.c fxp_get / fxp_put); the descriptor stays as it was (the editor's tables) */
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 90),
    [G_RDAMP] = PD("DAMP", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("CRT", F_LFOHZ, 0, 127, 49),          /* (DUELL 1.4, owner 2026-11-24: 0.66 Hz, between the Juno's I and II) */
    [G_CDEPTH] = PD("CDP", F_PCT, 0, 127, 84),          /* (DUELL 1.4, owner 2026-11-24: 66 % on screen) */
    /* G_MIDI, G_SYNC, G_INFO: the old SYSTEM page's (gone in 1.2), on no page: MIDI's value was never read (its card
     * showed the USB state), SYNC was a placeholder, CPU a reading; the USB state and the CPU load are MENU > SYSTEM >
     * INFO's now (ui_menu.c). Kept: the ids and G_COUNT are fixed by the formats and the protocol (0.2.5: MIDI and SYNC carry the delay's modulation, below) */
    /* L/RRY 0.2.5: the delay's MODULATION (SPEC 5c.2) on these two ids (core.h G_DMDEP, G_DMRATE): DEPTH 0 = off (the delay as before, bit for
     * bit), 100 = the time swings +- 10 ms (never more than a quarter of the delay time); RATE as the chorus's, 0.05 .. 3.4 Hz, 0.51 Hz at power-on */
    [G_DMRATE] = PD("MRATE", F_LFOHZ, 0, 80, 44),
    [G_DMDEP] = PD("MDEPTH", F_PCT, 0, 100, 0),
    /* MIDI IN's routing, edited on GLO > MIDI K3 (L/RRY 0.1; MENU > MIDI > MIDI IN in 1.2..1.5, up to 1.1.5 GLO > SYSTEM ROUT),
     * stored with the project as before. (was "--": stored 0 = CH1-4, as MIDI IN always was) */
    [G_ROUTE] = PE("ROUT", N_ROUTE, 0),
    [G_DMODE] = PE("MODE", N_DMODE, DMD_DIGITAL),   /* 0.2.16 (on the id of the old, unused G_INFO): the delay's mode, DIGI(TAL) / PING(-PONG) (2026-12-02: both stereo; RAND and OCT+ gone) */
    [G_FREE16] = PFREE,                          /* (unused) */
    [G_SHMOD] = PD("MOD", F_PCT, 0, 100, 0),   /* 0.2.19 (on the id of the old, never shown G_NAME): SHIM's drift of the return's pitch. SHIM is gone (2026-12-02): on no page, read by nothing; the id stays */
    [G_FREE18] = PFREE,                          /* (unused) */
    [G_FREE19] = PFREE,                          /* (unused) */
    [G_FREE20] = PFREE,                          /* (unused) */
    [G_RLOCUT] = PD("LOCUT", F_LOCUT, 0, 127, 75),   /* 0.2.14 (on the id of the old, unused G_ENGGO): the reverb's low cut; 0.2.22: 20 Hz .. 2 kHz, the default 75 = 299 Hz (61 = 88 Hz up to 0.2.21) */
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    /* the reverb's model on the REVERB page: the id of the old GM drum channel (G_DRCH, inert since 1.0) */
    [G_RTYPE] = PE("TYPE", N_RTYPE, 2),         /* HALL at power-on since 1.2 (ROOM before; projects keep theirs). 2026-12-02: ROOM, HALL, PLATE (rtype_run above) */
    /* inert: they set the GM drum part (level, reverb send), which is gone (no drums). On no page; kept so the ids and G_COUNT, which the project format and the
     * editor protocol depend on, do not move */
    [G_PINGSPREAD] = PD("SPREAD", F_PCT, 0, 100, 100),   /* L/RRY: the id of the old GM drum part's level; 100 = full left / right, as PING-PONG ran */
    /* G_FREE26 (0.2.16): the delay's PING-PONG switch was here, it is the MODE PING-PONG now (G_DMODE); 0.2.19: SHIM's PITCH (G_SHPITCH) */
    [G_SHPITCH] = PE("PITCH", N_SHP, SHP_UP),     /* (SHIM is gone 2026-12-02: on no page, read by nothing; the id stays) */
    [G_CHS] = PE("HISS", N_ONOFF, 1),
    [G_WD] = PD("WIDTH", F_PCT, 0, 200, WD_DEF),                  /* 0.2.23: the master stereo width (WIDTH page, song.ms[0], a device setting): 0 mono .. 100 as it is .. 200 %; shown as its value */
    [G_BM] = PD("BMONO", F_BMONO, 0, BM_N, BM_DEF),   /* 0.2.19: BASS MONO (the full name: the editor, the header, the help), the pseudo id past the stored globals (core.h G_BM): song.bm, MASTER K1; "OFF" or the Hz; 0.2.24: a unit setting, 200 Hz by default */
};

/* DELAY MODE (core.h G_DMODE): the mode the delay RUNS in as the UI knows it: DIGITAL, or PING-PONG for 1 and anything past it (a stored RANDOM or OCT UP, gone 2026-12-02: fx.c dly_mode_run) */
static uint32_t dly_mode_ui(void)
{
    return song.g[G_DMODE] >= DMD_PING ? (uint32_t)DMD_PING : (uint32_t)DMD_DIGITAL;
}
/* 1: the delay has its MODE card in the output mode now */
static uint32_t dly_modes_here(void) { return 1; }
static const param_desc_t *glob_desc(uint32_t id)
{
    return &GP[id];
}
/* why the delay's card for song.g[id] does nothing in this mode (<= 7 characters; 0: it works). Only what a selection makes impossible (owner rule):
 *  - SPREAD (the width of PING-PONG's repeats) in DIGITAL: "DIGI" */
static const char *dly_mode_why(uint32_t id)
{
    if (id == G_PINGSPREAD && dly_mode_ui() == DMD_DIGITAL)
        return N_DMODE[DMD_DIGITAL];
    return 0;
}

/* the MODE in full ("DIGITAL", "PING-PONG"): the header says it when MODE is turned */
static const char *dly_mode_full(void)
{
    return N_DMODE_FULL[dly_mode_ui()];
}

/* ARP TARGET (SPEC 2.3, P_ATGT): 0 ALL is the classic arp (a note per step); 1 .. 5 (OSC 1, OSC 2, NOISE, SUB, RING) keeps one voice per held
 * key on the root and gives that unit to the arp (seq.c atg_fire, voice.c atg_voice): OSC 1, OSC 2 and SUB play its notes, NOISE and RING
 * its rhythm. The unit's bit: core.h ATG_* (value v: bit v - 1) */
static uint32_t atgt_bits(const track_t *t)
{
    uint32_t v = (uint32_t)t->p[P_ATGT];
    if (!arp_mode(t) || !v || v > 5u)                  /* (0.2.14: the arp as it plays now, MODULES' ARP OFF / SEQ OFF) */
        return 0;
    return 1u << (v - 1u);
}

/* the eight retired ids P_E0..P_E7 (no card, no sound): the stored range, so a load keeps a value as it was */
static const param_desc_t RSV_D = {"-", F_INT, -64, 127, 0, 0, 0};
static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if (id >= P_COUNT)                                /* an extension slot (ext.h): XTP; 127, the reserved empty entry (and the retired SCALE ordinal of the keys block): a free id */
        return id >= XW_BASE ? xdesc(t, id - XW_BASE) : &XFREE_D;
    if (id == P_CUT2 || id == P_RES2)                 /* TWIN FILTER: one value, the meaning by LINK / TYPE */
        return tw_desc(t, id);
    if (id >= P_E0 && id <= P_E7)                     /* retired */
        return &RSV_D;
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))   /* ENV SYNC: note values (1.5, #175) */
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    if (t->p[P_ESYNC] && (id == P_E2ATK || id == P_E2DEC || id == P_E2REL))   /* .. ENV 2's too (L/RRY) */
        return &ESYNC_DESC[id == P_E2ATK ? 3 : id == P_E2DEC ? 4 : 5];
    return &TP[id];
}

/* the descriptor of parameter id without a part's mode-dependent one (range and default are the same): what the editor protocol, the patches and
 * the projects use */
static const param_desc_t *param_desc_of(uint32_t id)
{
    return id >= XW_BASE ? xdesc(0, id - XW_BASE) : id >= P_COUNT ? &XFREE_D : id >= P_E0 ? &RSV_D : &TP[id];   /* (a wide id: the stored range, XTP; 127: free) */
}

/* a stored value as the parameter takes it (projects, patches, motion): inside d's range */
static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    if (d == &GP[G_RTYPE])
        return (int32_t)rtype_run(v);                   /* (2026-12-02: a stored SPRING loads as PLATE, SHIM and RESO as HALL) */
    return clamp(v, d->min, d->max);                    /* (G_DMODE: a stored RANDOM or OCT UP is past the list's end: PING-PONG) */
}

/* v is a value a knob passes over: REVERB TYPE's SPRING, SHIM and RESO (gone 2026-12-02; their codes stay, rtype_run) */
static int enum_skip(const param_desc_t *d, int32_t v)
{
    return d == &GP[G_RTYPE] && v >= 1 && v <= 4 && v != 2;
}
/* a knob moved an F_ENUM from `from` to v: past any value it skips in that direction; with none left to the end, the
 * last one it does not skip on the way from `from` (else `from`) */
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

/* #48: the note divisions in the order of their length, longest first (triplets between their neighbours), on the
 * knobs and the gauges; the stored values (N_DIV indices: projects, presets, the editor protocol) stay.
 * -> the shown order of d's values (index: position, entry: value), 0 = the values' own order */
static const uint8_t DIV_ORDER[17] = {9, 8, 7, 13, 6, 14, 11, 0, 15, 10, 1, 16, 4, 2, 5, 3, 12};
/* 4BAR 2BAR 1/1 1/2D 1/2 1/4D 2T 1/4 1/8D 4T 1/8 1/16D 8T 1/16 16T 1/32 32T (by length) */
static const uint8_t LSYNC_ORDER[18] = {0, 1, 2, 3, 14, 4, 15, 12, 5, 16, 11, 6, 17, 7, 8, 9, 10, 13};   /* OFF, then the same */
/* the matrix lists, grouped on the knob (stored indices stay: the later ones were appended) */
static const uint8_t MSRC_ORDER[19] = {0, 2, 11, 14, 1, 12, 3, 4, 5, 6, 7, 8, 9, 10, 13, 15, 16, 17, 18};   /* (owner 2026-12-01: BEND, SUSTAIN after FOOT) */   /* OFF AENV ENV2 CYCLE LFO1 LFO2 VEL..SLEW MORPH BREATH FOOT (CYCLE after ENV 2: the envelopes together; L/RRY phase 51: no DUCK) */
/* L/RRY phase 51 (owner: "populate the matrix the way L/RRY does", destinations by group as L/RRY's change list 2026-10-28 section D; MDST_GRP below names the groups): the DESTINATION knob steps
 * OFF; PITCH: PITCH, LFO 1 DEPTH, OSC 1 COARSE, OSC 1 FINE, OSC 2 COARSE, OSC 2 FINE;
 * FILTER: MULTI CUTOFF, MULTI RES, MULTI MODE, TWIN CUTOFF, TWIN RES, DIRT A DRIVE, DIRT A LEVEL, DIRT B DRIVE, DIRT B LEVEL, ROUTING BLEND, OSC 1 / OSC 2 / NOISE / RING / SUB OSC BUS;
 * AMP: AMP LEVEL, PATCH LEVEL, PATCH PAN, then the nine pans in the order of the signal (OSC 1, OSC 2, SUB, NOISE, RING, MULTI FILTER, TWIN FILTER, DIRT A, DIRT B);
 * ENGINE: TIMBRE, OSC 1 LEVEL, OSC 2 LEVEL, SUB LEVEL, NOISE LEVEL, RING LEVEL, OSC 1's model controls, OSC 2's; AMP ENV: ATTACK DECAY SUSTAIN RELEASE; FILTER ENV: ATTACK DECAY SUSTAIN RELEASE, MULTI CUTOFF;
 * LFO: LFO 1 RATE, LFO 1 LEVEL, LFO 2 RATE, LFO 2 LEVEL (offered again 2026-11-24); EFFECTS: CHORUS MIX, DELAY MIX, DELAY FEEDBACK, REVERB MIX (the chain's order, owner 2026-11-24); then the spares (never offered). Only the order: every number keeps its meaning.
 * The PARAMETER LOCKS list (ui_events.c) and the editor (labels.js MATRIX_GROUPS, layout.json "order") follow this order */
static const uint8_t MDST_ORDER[67] = {0,
                                       1, 11, 26, 27, 28, 29, 64,   /* (owner 2026-12-01: ANALOG DRIFT, the tuning's drift, ends PITCH; ANALOG WARMTH ends AMP) */
                                       2, 38, 46, 51, 52, 53, 30, 56, 63, 31, 62, 54, 37, 39, 40, 41, 66,   /* (DIRT A DRIVE LEVEL DRY, DIRT B DRIVE LEVEL DRY: 2026-11-25; SUB OSC BUS after the other BUSes, 2026-12-07) */
                                       4, 23, 5, 57, 58, 61, 6, 7, 59, 60, 8, 9, 65,
                                       3, 18, 19, 55, 24, 25, 12, 13, 14, 15, 16, 17,
                                       47, 48, 49, 50,
                                       32, 33, 34, 35, 36,
                                       10, 20, 21, 22,
                                       43, 44, 45, 42};
_Static_assert(sizeof MDST_ORDER == NELEM(N_MDST) && sizeof MSRC_ORDER == NELEM(N_MSRC), "the matrix lists' knob order: every value once");
/* the destinations' groups along the DESTINATION knob (L/RRY's change list 2026-10-28 section D; L/RRY phase 51, mod.c MD_*): index the stored destination number, entry the group in MDST_GRPNAME.
 * The effects' groups (INSERT, DUCK, PART FX, CHORUS, DELAY, REVERB, SPACE) are gone with their destinations. The MATRIX page's rows (ui_graph.c graph_mod_new) and the tests read it */
static const uint8_t MDST_GRP[67] = {
    0, 1, 2, 4, 3, 3, 3, 3, 3, 3,       /*  0 OFF, PITCH, MULTI CUTOFF, TIMBRE (ENGINE), AMP LEVEL, PAN, NOISE PAN, RING PAN, DIRT A PAN, DIRT B PAN (AMP, as L/RRY's PAN) */
    7, 1,                               /* 10 LFO 1 RATE, 11 LFO 1 DEPTH (the pitch's) */
    4, 4, 4, 4, 4, 4, 4, 4,             /* 12 .. 17 OSC 1 / OSC 2's model controls, 18 OSC 1 LEVEL, 19 OSC 2 LEVEL (as SUB LEVEL) */
    7, 7, 7, 3,                         /* 20 LFO 1 LEVEL (retired), 21 LFO 2 RATE, 22 LFO 2 LEVEL (retired), 23 PATCH LEVEL */
    4, 4, 1, 1, 1, 1, 2, 2,             /* 24 NOISE LEVEL, 25 RING LEVEL, 26 .. 29 OSC 1 / OSC 2 COARSE and FINE (PITCH), 30 DIRT A LEVEL, 31 DIRT B LEVEL (FILTER, beside their DRIVE) */
    6, 6, 6, 6, 6, 2,                   /* 32 .. 36 FILTER ENV ATTACK, DECAY, SUSTAIN, RELEASE, MULTI CUTOFF, 37 OSC 1 BALANCE (FILTER, beside FILTER BLEND) */
    2, 2, 2, 2, 8, 8, 8, 8,             /* 38 MULTI RES, 39 .. 41 OSC 2 / NOISE / RING BALANCE, 42 REVERB MIX (owner 2026-11-23), 43 CHORUS MIX, 44 DELAY MIX, 45 DELAY FEEDBACK (owner 2026-11-24) */
    2,                                  /* 46 MULTI MODE */
    5, 5, 5, 5,                         /* 47 .. 50 AMP ENV ATTACK, DECAY, SUSTAIN, RELEASE */
    2, 2, 2, 2,                         /* 51 TWIN CUTOFF, 52 TWIN RES, 53 DIRT A DRIVE (L/RRY's FILTER DRIVE), 54 FILTER BLEND */
    4, 2,                               /* 55 SUB LEVEL, 56 DIRT A DRY (FILTER, beside its LEVEL; 2026-11-25) */
    3, 3, 3, 3, 3, 2, 2,                /* 57 .. 61 OSC 1 PAN, OSC 2 PAN, MULTI FILTER PAN, TWIN FILTER PAN, SUB PAN, 62 DIRT B DRY, 63 DIRT B DRIVE (FILTER) */
    1, 3,                               /* 64 ANALOG DRIFT (PITCH), 65 ANALOG WARMTH (AMP) (owner 2026-12-01) */
    2};                                 /* 66 SUB OSC BUS (FILTER, beside the other BUSes; 2026-12-07) */
static const char *const MDST_GRPNAME[9] = {"", "PITCH", "FILTER", "AMP", "ENGINE", "AMP ENV", "FILTER ENV", "LFO", "EFFECTS"};
/* rule B1 (owner): the categories whose word is NOT repeated in the item under it: the row says AMP ENV over ATTACK, FILTER ENV over DECAY.
 * The other categories keep their items' own names as the owner decided them (PITCH, AMP LEVEL, FILTER BLEND, LFO 1 RATE: change list section H 2 .. 4) */
static const uint8_t MDST_GRP_STRIP[8] = {0, 0, 0, 0, 0, 1, 1, 0};
/* the arp's MODE: OFF, SEQ (appended last, shown second so it is not missed), then the rest as stored */
static const uint8_t AMODE_ORDER[16] = {0, 15, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
static const uint8_t CLK_ORDER[4] = {CLK_AUTO, 0, 1, 2};   /* CLK as shown: AUTO INT USB TRS */
static const uint8_t *enum_order(const param_desc_t *d)
{
    return d->names == N_DIV ? DIV_ORDER : d->names == N_LSYNC ? LSYNC_ORDER
           : d->names == N_AMODE ? AMODE_ORDER : d->names == N_CLOCK ? CLK_ORDER : d->names == N_MSRC ? MSRC_ORDER : d->names == N_MDST ? MDST_ORDER : 0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)   /* v's place in the shown order (+ min): the gauges */
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
/* the options the knob reaches (enum_skip's left out: REVERB TYPE's gone SPRING, SHIM, RESO) and v's place among them, in the shown order: a CHOICE's segment bar
 * (ui_draw.c; 2026-12-02: REVERB TYPE shows three options, not six) */
static uint32_t enum_shown_n(const param_desc_t *d)
{
    int32_t w;
    uint32_t n = 0;
    for (w = d->min; w <= d->max; w++)
        n += !enum_skip(d, w);
    return n;
}
static uint32_t enum_shown_i(const param_desc_t *d, int32_t v)
{
    int32_t w, r = enum_rank(d, v);
    uint32_t i = 0;
    for (w = d->min; w <= d->max; w++)
        i += !enum_skip(d, w) && enum_rank(d, w) < r;
    return i;
}
/* a knob turned `steps` (signed) from v: clamped, over the shown order, past aliases (enum_step) */
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (o)
        return o[clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min)] + d->min;
    if (d->names == ESYNC_NAMES) {                    /* ENV SYNC: a note value a step (the first value showing it) */
        int32_t k = clamp((int32_t)esync_idx(v) + steps, 0, ESYNC_N - 1);
        return (k * 128 + ESYNC_N - 1) / ESYNC_N;
    }
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

static uint8_t fmt_named;        /* the last param_format was a name (F_ENUM, even "4"): ui_draw.c's digits do not roll it */

/* value string (<= PV_LEN - 1 chars; the caller's buffer is PV_LEN; a list name is copied whole, L/RRY 1.1: the old cut at 5 letters is gone, every name is measured to the card's 49 px) and unit for a parameter value */
static const char *val_shown(const param_desc_t *d, const char *n);   /* (the option texts a card shows: defined with LBL_SHOWN below) */
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    if (d == &GP[G_BPM] && clock_src()) {           /* L/RRY 1.3: an external clock sets the tempo; the TEMPO knob shows EXT */
        str_cpy(val, "EXT", 6);
        fmt_named = 1;
        return;
    }
    switch (d->fmt) {
    case F_PCT:                                     /* a 0..100 range (SWG) is its value, others a share of 127 */
        fmt_int(val, d->max == 100 || d->max == 200 || d->max == 75 ? v : (v * 100 + 63) / 127);   /* (0.2.23: WIDTH's 0..200 too; SWING's 50..75: its value) */
        *unit = "%";
        break;
    case F_SAWS:                                    /* L/RRY SUPERSAW SAWS: 1 .. 7 saws (lrry_param.c: n = 1 + (P2 * 6 + 63) / 127) */
        fmt_int(val, 1 + (v * 6 + 63) / 127);
        break;
    case F_SYRAT:                                   /* L/RRY SYNC RATIO: 1.0 .. 8.0 (Q16 ratio = 1 + 7 P1 / 127) */
        fmt_fix(val, 10 + (v * 70 + 63) / 127, 1);
        break;
    case F_FMRAT:                                   /* L/RRY FM RATIO: 0.5 .. 8.0 (Q16 ratio = 0.5 + 7.5 P1 / 127) */
        {
            int32_t x = 5 + (v * 75 + 63) / 127;
            if (x < 10) {
                val[0] = '0';
                val[1] = '.';
                val[2] = (char)('0' + x);
                val[3] = 0;
            } else
                fmt_fix(val, x, 1);
        }
        break;
    case F_N99:
        fmt_int(val, (v * 99 + 63) / 127);
        break;
    case F_PAN:                                     /* owner 2026-11-18: left, center, right, no percent; 2026-11-24 (as the editor): L23, >C<, R52 (the F_BIPCT scale, no space) */
    case F_BUS:                                     /* owner 2026-11-24 (layout A): a source's BUS, A100 .. BOTH .. B100 (bus A below 0: lrry_param.c) */
        if (!v) {
            str_cpy(val, d->fmt == F_BUS ? "BOTH" : ">C<", PV_LEN);
        } else {
            char t[8];
            fmt_int(t, v > 0 ? v * 100 / 63 : -v * 100 / 64);
            val[0] = d->fmt == F_BUS ? (v > 0 ? 'B' : 'A') : v > 0 ? 'R' : 'L';
            str_cpy(val + 1, t, 7);
        }
        fmt_named = 1;
        break;
    case F_SBUS:                                    /* the SUB's BUS (owner 2026-12-02): A at the left end, B in the middle, C at the right end; in between the blend, each bus's share: A40 B60, B70 C30 */
        if (v <= -64 || !v || v >= 63) {
            str_cpy(val, v <= -64 ? "A" : v ? "C" : "B", PV_LEN);
        } else {
            int32_t o = v < 0 ? -v * 100 / 64 : v * 100 / 63, n = 100 - o;   /* o: the share of the end bus (A or C), n: B's */
            char t[8];
            if (!o) o = 1, n = 99;
            if (!n) n = 1, o = 99;
            unsigned l;
            val[0] = v < 0 ? 'A' : 'B';
            fmt_int(val + 1, v < 0 ? o : n);
            l = str_len(val);
            val[l++] = ' ', val[l++] = v < 0 ? 'B' : 'C';
            fmt_int(t, v < 0 ? n : o);
            str_cpy(val + l, t, PV_LEN - l);
        }
        fmt_named = 1;
        break;
    case F_BIPCT:                                   /* 1.0 (owner): -100 at the bottom (-64), 0 in the middle, +100 at the top (+63): v * 100 / 63 above 0, v * 100 / 64 below (was / 64 both: +63 read +98) */
        fmt_int(val, v * 100 / (v > 0 ? 63 : 64));
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_fix(val, LEVEL_DB_X10[v], 1);
            if (val[0] == '.' || (val[0] == '-' && val[1] == '.')) {   /* 0.2.19: unity is the mixer's default, "0.0", not ".0" (a leading zero under 1 dB) */
                char *d = val + (val[0] == '-');
                d[3] = 0;
                d[2] = d[1];
                d[1] = '.';
                d[0] = '0';
            }
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        str_cpy(val, val_shown(d, d->names[v < d->min ? d->min : v > d->max ? d->max : v]), PV_LEN);
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 6);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 6);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    case F_FILT:                                    /* L/RRY 0.2.9: the multimode filter's CUT, its cutoff (core.h UF_STEPS) */
        v = 40 + 396 * clamp(v, 0, UF_STEPS);          /* (its table index, Q8: between two entries) */
        v = CUTOFF_HZ[v >> 8] + (v < (127 << 8) ? ((CUTOFF_HZ[(v >> 8) + 1] - CUTOFF_HZ[v >> 8]) * (v & 255)) >> 8 : 0);
        if (v < 1000) {
            fmt_int(val, v);
            *unit = "Hz";
        } else {
            fmt_fix(val, v / 100, 1);
            *unit = "kHz";
        }
        break;
    case F_DSEMI:                                   /* TWIN FILTER OFFSET (1.0, owner): WHOLE semitones, -36..+36 (a stored value past it shows what the filter does: clamped), "0" "+7" "-12" */
        v = v < -TW_OFF_MAX ? -TW_OFF_MAX : v > TW_OFF_MAX ? TW_OFF_MAX : v;
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_KTRK:                                    /* KEY TRK: -63..+63 as -100..+100 % (63 = 100 %: an octave of cutoff per octave) */
        fmt_int(val, (v * 100 + (v > 0 ? 31 : v < 0 ? -31 : 0)) / 63);
        if (v > 0) {
            char t[8];
            fmt_int(t, (v * 100 + 31) / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_FMODE:                                   /* .. its MODE: the ends and the middle by name, a blend as the two */
        str_cpy(val, v <= 0 ? "LP" : v < 64 ? "LP>BP" : v == 64 ? "BP" : v < UF_HP ? "BP>HP" : "HP", 6);
        break;
    case F_LOCUT:                                   /* the reverb's LOW CUT: OFF, else the corner in Hz */
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            if (LOCUT_HZ[v & 127] < 1000u) {            /* 0.2.22: from 1000 Hz in kHz ("1.0 kHz", as the filter's CUT) */
                fmt_int(val, LOCUT_HZ[v & 127]);
                *unit = "Hz";
            } else {
                fmt_fix(val, (int32_t)((LOCUT_HZ[v & 127] + 50u) / 100u), 1);
                *unit = "kHz";
            }
        }
        break;
    case F_TUNEHZ:                                  /* MASTER TUNE: A4 in Hz, one decimal ("440.0"; a value out of range reads 440.0) */
        fmt_fix(val, v >= TUNE_MIN && v <= TUNE_MAX ? v : TUNE_DEF, 1);
        *unit = "Hz";
        break;
    case F_BMONO:                                   /* BASS MONO: OFF, else the corner in Hz */
        if (v <= 0 || v > (int32_t)BM_N) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_int(val, BM_HZ[v - 1]);
            *unit = "Hz";
        }
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names */
            while (d->names[k])
                k++;
            str_cpy(val, val_shown(d, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)]), PV_LEN);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_STEP, SC_TRK,   /* SC_TRK: HOME's MIXER page (0.2.14 .. 0.2.25; retired: no page has it) */
       SC_MORPH,         /* L/RRY 4b: HOME's MORPH pages: no parameter, the morph's controls (ui_input.c morph_knob) */
       SC_TEST,          /* L/RRY 0.1-beta: GLO's TEST page (CPU test): no parameter, ui_input.c test_knob */
       SC_SCALE,         /* L/RRY: the SCL button's first page, GLOBAL (core.h scale_g, root_g, offscale_g): K1 SCALE, K2 ROOT, K3 OFF-SCALE; no parameter id
                          * (ui_input.c scale_knob); */
       SC_MIDI,          /* L/RRY step 6: GLO's MIDI pages (all MIDI settings live here): MIDI,
                          * SIDECHAIN (KNOB 1, 2 the selected part's DUCK SRC and NOTE: the track's own parameters), MIDI LEARN (KNOB 1 LEARN, KNOB 2 CLEAR):
                          * ui_input.c midi_knob */
       SC_MODS,          /* L/RRY 0.2.14: GLO's MODULES page (core.h MODS_*: four device switches, ui.c mods_put; ui_input.c mods_knob): no parameter id */
       SC_FXSUM,
       SC_GMIX };        /* 0.2.25 layout round: GLO's MIXER page: no parameter id */       /* L/RRY 0.2.22: FX's second page, SEND FX (the SELECTED part's three send levels with the global effect they feed under them: K1 CHORUS, K2 DELAY,
                          * K3 REVERB; a twist jumps to that effect's page in GLO; ui_draw.c, ui_input.c fxsum_knob): no parameter id, nothing stored (the levels are P_CHOR, P_DLY, P_REV) */
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_USER /* (retired: no page) */, GR_TRK,
       GR_SLCR /* (retired: no page, no graph; kept so the ids after it hold) */, GR_MOD, GR_PATS, GR_TOOLS, GR_CHORD, GR_SLICES /* (retired with SLICE, 0.2.9: no page) */, GR_EVENTS,
       GR_INS,           /* (GR_STEPS: SEQ TOOLS' knobs) */
       GR_MORPH, GR_MORPHSET,     /* L/RRY 4b: HOME's MORPH (fader, AMOUNT, ROLL, UNDO) and MORPH SET (SMART ARP PITCH; 0.2.9: TARGET is ALGORITHM's BOTH) */
       GR_GLO, GR_MIDI, GR_MLEARN,   /* L/RRY step 6: GLO, MIDI (GR_MIDI: channels, MIDI IN), MIDI LEARN */
       GR_TEST,                      /* L/RRY 0.1-beta: GLO's TEST page (the CPU test: patches, CPU load; ui_menu.c graph_test) */
       GR_TEMPO,                     /* L/RRY 2026-10-12: the TEMPO page (SEQ's, after STEP, since 2026-11-24) (KNOB 1 TEMPO, 2 TAP, 3 SWG, 4 CLK: ui_input.c tempo_tap) */
       GR_MODS,                      /* L/RRY 0.2.14: GLO's MODULES (ARP SEQ SENDS ON / OFF; ui_graph.c graph_mods: a line each) */
       GR_MSTG,                      /* L/RRY 0.2.23: GLO's WIDTH and MASTER */
       GR_FXSUM,
       GR_EQ,                        /* 0.2.25 layout round (owner): the part EQ's curve (EQ 1/2, 2/2; ui_graph.c graph_eq) */
       GR_FILT,                      /* .. the filter's response: MULTI FILTER 1/2, 2/2 and the TWIN FILTER's three pages: both filters in one picture (graph_filt, twin_graph.c) */
       GR_SUB,                       /* .. SUB OSC: the sub's wave small, with its octave copies when HARM is up (ui_graph.c graph_sub) */
       GR_CYCLE,                     /* .. CYCLE ENV 1/2, 2/2: the cycle's shapes, the curve (ui_graph.c graph_cycle) */
       GR_SEQHELP,                   /* item 118: SEQUENCER HELP, the legend of the STEP page's symbols (ui_graph.c graph_seqhelp; no knob does anything there) */                   /* L/RRY 0.2.24: FX's SEND FX (the hint that a twist jumps to the effect's GLO page, and which effect is inactive for this part: ui_graph.c graph_fxsum) */
       GR_OSC,                       /* L/RRY phase 53 (owner, test1 feedback): an oscillator's first page in L/RRY's ENGINE pattern (TEMPLATE 2, grid_on 5): K1 MODEL in the slim row, the model's picture in the panel
                                      * (ui_graph.c pic_osc; the model list while K1 turns), K2 .. K4 the model's own controls in the card row */
       GR_SMIX };                    /* L/RRY phase 53: GLO's MIXER 1/3 .. 3/3, the sources' LEVEL and PAN in L/RRY's MIXER template (TEMPLATE 4, grid_on 7: the MUTE cell and its meter on top, K1 LEVEL a, K2 LEVEL b over
                                      * K3 PAN a, K4 PAN b; ui_layer.c smix_cards); the part's own values, edited as every part card (ui_input.c edit_param) */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;

#define TEMPO_TAP_SLOT 2u        /* TEMPO's TAP card: the knob that is no parameter (ui_input.c edit_param, tempo_tap; ui_draw.c) */

/* The title of GLO's master-stage page (header, tests, help): "BASS MONO" while that was its only card (the owner, 2026-10-16); 0.2.24 (owner): the SATURATOR's DRIVE joined it
 * and the page was "MASTER"; 0.2.25 (owner): the saturator is removed, the page keeps the name MASTER with its one card, BASS MONO (the editor has MASTER_TITLE in web/editor/layout.js) */
#define MASTER_PAGE_TITLE "MIXER: FILTER + STEREO"   /* the page of WIDTH and BASS MONO (owner 2026-11-24, layout A: GLO's last MIXER page with the filters' pans; was STEREO MASTER, 0.2.25) */
static const page_t PAGES[] = {
    {"AMP ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},   /* ENV 1, the amp's (titles: 11 characters at
                                                                             * most, ui_graph.c page_parts: so not "AMP ENV DEST") */
    {"AMP DEST", FAM_ENV, SC_TRACK, GR_ADSR, {P_ED_PIT, P_ED_SHP, XW_BASE + X_EDBDRV, P_ESYNC}},   /* L/RRY phase 51: PITCH, TIMBRE (OSC 1 and OSC 2's P1, mod.c VR), DIRT B DRIVE (L/RRY's SATURATION), SYNC */   /* L/RRY 1.1 (owner): PITCH, TIMBRE, SATURATION, ENV SYNC (the MULTI CUTOFF card is gone and no longer acts: the FILTER ENV covers it; P_ED_FLT stays a stored id, never read). Was: PITCH CUTOFF SHAPE as LFO 1 / 2 DEST and the matrix's DEST list;
                                                                             * 1.5: ESYNC, ENV's times as note values */
    {"ENV 2", FAM_ENV, SC_TRACK, GR_ADSR, {P_E2ATK, P_E2DEC, P_E2SUS, P_E2REL}},   /* L/RRY: ENV 2, the filter envelope (and a
                                                                             * matrix source); ESYNC above is both's */
    {"ENV 2 DEST", FAM_ENV, SC_TRACK, GR_ADSR, {P_E2FLT, XW_BASE + X_ENV2, XW_BASE + X_E2PIT, P_E2SHP}},   /* owner 2026-11-23 (the BASS STATION 2 / Virus way: the FILTER ENV is the mod envelope): MULTI CUTOFF, TWIN CUTOFF (the stored X_ENV2, also on TWIN MOD), PITCH, TIMBRE (P_E2SHP acts again, mod.c VR); FILTER BLEND, DIRT A DRIVE, MULTI RES moved to the matrix (mod.c mod_legacy_move) */   /* L/RRY phase 51: K3 DIRT A DRIVE (L/RRY's FILTER DRIVE, the same value) */   /* L/RRY 1.1 (owner): MULTI CUTOFF, FILTER BLEND, FILTER DRIVE, MULTI RES (the TIMBRE card is gone and no longer acts; P_E2SHP stays a stored id, never read) */
    {"LFO 1", FAM_LFO, SC_TRACK, GR_LFO, {P_LWAVE, P_LRATE, P_LSYNC, P_LFADE}},   /* WAVE RATE SYNC FADE: the shape, the speed (SYNC replaces RATE) */
    {"LFO 1 TRIG", FAM_LFO, SC_TRACK, GR_LFO, {P_LTRIG, P_LPHASE, P_LPOL, XW_BASE + X_LFO1LVL}},   /* how it starts: TRIG, the start PHS, POL */
    {"LFO 1 DEST", FAM_LFO, SC_TRACK, GR_LFO, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},   /* 0.2.25 layout round (owner): the DEST pages draw their envelope's / LFO's curve as its first page (ui_graph.c env_of / lfo_is2) */
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_L2WAVE, P_L2RATE, P_L2SYNC, P_L2FADE}},   /* L/RRY: LFO 2, a matrix source */
    {"LFO 2 TRIG", FAM_LFO, SC_TRACK, GR_LFO, {P_L2TRIG, P_L2PHASE, P_L2POL, XW_BASE + X_LFO2LVL}},   /* L/RRY 1.1: K4 LEVEL, the LFO's master depth */
    {"LFO 2 DEST", FAM_LFO, SC_TRACK, GR_LFO, {XW_BASE + X_LFO2, XW_BASE + X_L2RES2, XW_BASE + X_L2FAPAN, XW_BASE + X_L2BLD}},   /* L/RRY phase 51: K3 MULTI FILTER PAN (was MULTI MODE: a choice of four in L/RRY) */   /* L/RRY 1.1 (owner): TWIN CUTOFF (the stored X_LFO2, also on TWIN MOD), TWIN RES, MULTI MODE, FILTER BLEND. The old PITCH / MULTI CUTOFF / TIMBRE cards are gone and no longer act (P_L2PIT / P_L2FLT / P_L2SHP stay stored ids, never read; the matrix reaches the same destinations) */
    {"MATRIX", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},   /* KNOB 1: the slot, 1..12 (mod_ui_slot; 12 since 2026-12-01; owner 2026-11-24: one page, was MATRIX 1-4 and 5-8) */
    /* FAM_FX (0.2.21: only the PART's own pages) in the order the sound flows (fx.c mix_part): the part's DIST (FX page, KNOB 1) -> INSERT -> EQ -> DUCK -> level, pan and the
     * sends (FX page KNOBS 2-4); the global buses (CHORUS, the delay, the REVERB) are GLO's pages now, and the second page here, SEND FX, shows the part's three sends beside them */
    {"SEND FX", FAM_FX, SC_FXSUM, GR_FXSUM, {0xFF, 0xFF, 0xFF, 0xFF}},   /* 0.2.22 (owner): the FX family's SECOND page (after FX, before INSERT 1/2), part-scoped (only the selected part's badge): K1 CHORUS, K2 DELAY, K3 REVERB show THIS part's send level (P_CHOR, P_DLY, P_REV: the FX page edits them) and what the global effect is (delay mode and time, reverb type and size); K4 no card. A twist of K1 / K2 / K3 jumps to GLO's CHORUS / DELAY 1/2 / REVERB (ui_input.c fxsum_knob), no value changes */
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_CHOR, P_DLY, P_REV, 0xFF}},   /* L/RRY 2026-11-12 (owner: option A, the send levels behind the FX button, last: the mix comes last; SAT hidden, the cards close up: ui_draw.c card_hidden_vp) */
    /* SCL (the button printed SEL): page 1 SCALE is GLOBAL (K1 SCALE, K2 ROOT, K3 OFF-SCALE SNAP / PLAY: the instrument's, core.h), page 2 CHORD is the
     * SELECTED PART's (K1 CHRD, K2 VOIC: chord.c, K3 STRUM: seq.c strum_block; TRANSPOSE is the patch's since L/RRY 1.1: VOICE 1/2 K4). No page mixes the two kinds (owner rule) */
    {"SCALE", FAM_SCL, SC_SCALE, GR_SCALE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, XW_BASE + X_STRUM, 0xFF}},   /* L/RRY 1.1 (owner 2026-10-27): K1 CHRD, K2 VOIC (the part's chord keys), K3 STRUM (item 144: ext slot X27, hidden where it cannot act: ui_draw.c card_hidden_vp), K4 free. TRANSPOSE left
                                                                             * this page for VOICE 1/2 K4 (it is the patch's now: a setting sits on the page it belongs to); the KEY OFFSET is removed */
    /* L/RRY phase 4.7 (PAGE_ORDER_PROPOSAL 1a): the EDIT family, the one part's sound in the order the signal flows: OSC 1, OSC 2 (cards by MODEL: ui_draw.c osc_card_hidden, params.c xdesc), SUB OSC (L/RRY's),
     * VOICE (phase 53: the source mixing went to GLO's MIXER pages; phase 54: DIRT A, DIRT B and STAGE PAN went behind the FX button). A card's name where the page names it by its source (STAGE PAN, DIRT ROUTE, BITS ..): ui_layer.c page_card_name.
     * The filter and DIRT pages follow the sources (layout A, 2026-11-24, below). ENGINE, EDIT 1, EDIT 2 and the operator pages are not in the table any more (their code stays) */
    {"OSC 1", FAM_EDIT, SC_TRACK, GR_OSC, {XW_BASE + X_O1MODEL, XW_BASE + X_O1P1, XW_BASE + X_O1P2, XW_BASE + X_O1P3}},   /* phase 53 (owner): L/RRY's ENGINE page pattern: K1 MODEL, the picture of the model, K2 .. K4 its own controls (table 1c; SAW, TRIANGLE, SINE: MODEL alone). PHASE58: one page, no "1/2" */
    {"OSC 2", FAM_EDIT, SC_TRACK, GR_OSC, {XW_BASE + X_O2MODEL, XW_BASE + X_O2P1, XW_BASE + X_O2P2, XW_BASE + X_O2P3}},
    {"TUNING", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_O1COARSE, XW_BASE + X_O1FINE, XW_BASE + X_O2COARSE, XW_BASE + X_O2FINE}},   /* PHASE58 (PAGE_STRUCTURE_PROPOSAL 3): both oscillators' pitch pairs on one page; cards named by page_card_name (OSC 1 COARSE ..) */
    /* owner 2026-11-24, layout A ("A, go with the voice on EDIT"; OWNER_RULES C6 replaced): EDIT is the voice in the order the sound flows: the sources, the filters and DIRT (bus A: MULTI FILTER, DIRT A;
     * bus B: TWIN FILTER, TWIN MOD, DIRT B). SUB + NOISE (owner: "they just don't have that many parameters"): SUB WAVE, SUB OCTAVE, NOISE TYPE; their LEVEL, PAN and BUS are GLO's MIXER pages.
     * The MULTI FILTER, TWIN FILTER and DIRT pages were the FX button's (phase 54); DIRT B is one page (PAN on KNOB 4, free since LAYOUT; was DIRT B 1/2, 2/2) */
    {"SUB + NOISE", FAM_EDIT, SC_TRACK, GR_SUB, {XW_BASE + X_SUBWAVE, XW_BASE + X_SUBOCT, XW_BASE + X_NZTYPE, 0xFF}},
    {"MULTI FILTER 1/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_FREEA, P_FREEB, P_FREEC, P_FREED}},   /* the MULTIMODE filter (L/RRY 0.2.9): K1 CUT K2 RES K3 MODE K4 SLOPE (0.2.20, owner: back to this order);
                                                                             * the generic cutoff routes CC74 / CC71 and the matrix's CUT / FRES drive it */
    {"MULTI FILTER 2/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_KTRK, P_E2FLT, P_LD_FLT, XW_BASE + X_FAPAN}},   /* PHASE58 (owner): K4 PAN, the MULTI FILTER's own pan (the stored X_FAPAN, also GLO > STAGE PAN) */   /* (L/RRY 1.1: K4, the LFO 2 cutoff depth, is gone with the LFO 2 DEST card: it no longer acts) */   /* 0.2.21: K1 KEY TRK (voice.c: the cutoff follows the note); 0.2.22: K2 ENV 2, K3 LFO 1, K4 LFO 2 (owner: no AMP ENV card) -> the cutoff:
                                                                             * the SAME stored values as the DEST pages' FLT cards (P_E2FLT, P_LD_FLT, P_L2FLT; page_desc gives them their names here). A depth connects two modules, so it is
                                                                             * reachable at both: on the multimode filter's page and on its source's DEST page (owner 2026-10-16). All four cards always show */
    {"TWIN FILTER", FAM_EDIT, SC_TRACK, GR_FILT, {P_TWTYPE, XW_BASE + X_LINK, P_CUT2, P_RES2}},
    {"TWIN MOD", FAM_EDIT, SC_TRACK, GR_FILT, {XW_BASE + X_KTRK2, XW_BASE + X_ENV2, XW_BASE + X_LFO1, XW_BASE + X_LFO2}},
    {"DIRT A", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_DATYPE, P_DRV2, XW_BASE + X_DALVL, XW_BASE + X_DAPAN}},   /* PHASE58 (owner): K4 PAN (X_DAPAN, also GLO > STAGE PAN), hidden with DIRT A's TYPE OFF */   /* TYPE, DRIVE (BITS on CRUSH), LEVEL; DRIVE and LEVEL hide with DIRT A's own TYPE OFF (L/RRY's P_DRV2 is DIRT A's DRIVE) */   /* (owner 2026-12-09: EDIT page 9, right before DIRT B; it was page 7, after MULTI FILTER 2/2) */
    {"DIRT B", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_DBTYPE, XW_BASE + X_DBDRV, XW_BASE + X_DBLVL, XW_BASE + X_DBPAN}},   /* TYPE, DRIVE (BITS on CRUSH), LEVEL, PAN; the cards after TYPE hide with TYPE OFF */
    /* 1.2 (Discussion #153): a family's pages go round in this order, a tap of its button each (ui.c open_family) */
    /* L/RRY (SPEC 1.3, step 6; reworked 2026-10-12, 2026-10-16): GLO's pages, in this order (the CPU TEST is not one of them: MENU > SYSTEM > TEST): TEMPO (graph GR_TEMPO): KNOB 1 CLK,
     * KNOB 2 TEMPO (inert, EXT, with an external MIDI clock), KNOB 3 TAP (TEMPO_TAP_SLOT: a detent either way is one tap), KNOB 4 SWG (the tempo is edited nowhere else: SELECT is the page knob);
     *
     * then the GLOBAL effects (0.2.21, they were FX's pages): CHORUS, DELAY 1/2, DELAY 2/2, REVERB 1/2, REVERB 2/2 (only while the reverb TYPE is SHIMMER), STEREO MASTER (0.2.25: BASS MONO, WIDTH), COMPRESSOR;
     * then MODULES, then the MIDI-related pages together: SIDECHAIN (0.2.22: the ducker's MIDI setup, a device setting: KNOB 1 P1 CH, 2 P1 NOTE, 3 P2 CH, 4 P2 NOTE), MIDI (KNOB 1 P1 CH, 2 P2 CH, 3 MIDI IN: OWN CH / SELECTED, 4 none), MIDI LEARN (KNOB 1 LEARN, 2 CLEAR).
     * The old first page GLO (MUTE 1, 2, LEVEL 1, 2 and the meters, graph GR_GLO) left the round in 0.2.21 and came back in 0.2.25 as MIXER (owner); HOME's MIXER page is gone */
    /* owner 2026-11-24, layout A: GLO is the MIXER, in the order of the sound: ROUTING first ("you select what route you use, and then you adjust how you use those routes"), one MIXER page
     * per source (LEVEL, PAN, BUS: the source's A / B balance, the web editor's MIXER), the DIRT units, then the master steps last: the filters' pans, WIDTH, BASS MONO (owner: "if something is
     * happening on the master ... you don't put it earlier than the end"). Then the voice (VOICE 1/2, 2/2). (TEMPO is SEQ's page after STEP since 2026-11-24.) ROUTING was TWIN CHAIN (LAYOUT, BLEND, the LAYOUT picture: ui_graph.c kind 3).
     * MIXER: FILTER + STEREO is a GLOBAL page (WIDTH and BASS MONO live in song) whose first two cards are the part's MULTI and TWIN FILTER PAN (core.h GP_TPAN, params.c page_desc) */
    {"ROUTING", FAM_GLO, SC_TRACK, GR_FILT, {XW_BASE + X_ROUTE, P_BLEND, P_DRIFT, P_WARMTH}},   /* K3 ANALOG DRIFT, K4 ANALOG WARMTH (owner 2026-11-26: "they both could be on the unit also at the route page"; WARMTH was on the hidden FX page, DRIFT on VOICE 2/2) */
    {"MIXER: OSC 1", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_O1LVL, XW_BASE + X_O1PAN, XW_BASE + X_O1BAL, 0xFF}},
    {"MIXER: OSC 2", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_O2LVL, XW_BASE + X_O2PAN, XW_BASE + X_O2BAL, 0xFF}},
    {"MIXER: SUB OSC", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_SUBLVL, XW_BASE + X_SUBPAN, XW_BASE + X_SUBBAL, 0xFF}},
    {"MIXER: NOISE", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_NZLVL, XW_BASE + X_NZPAN, XW_BASE + X_NZBAL, 0xFF}},
    {"MIXER: RING", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_RGLVL, XW_BASE + X_RGPAN, XW_BASE + X_RGBAL, 0xFF}},
    {"MIXER: DIRT A", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_DALVL, XW_BASE + X_DAPAN, P_DADRY, 0xFF}},   /* owner 2026-11-25: one page a DIRT unit as a source's (LEVEL, PAN, DRY; the editor's strip), hidden with its TYPE OFF */
    {"MIXER: DIRT B", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_DBLVL, XW_BASE + X_DBPAN, P_DBDRY, 0xFF}},   /* (was MIXER: DIRT, both units' LEVELs over their PANs) */   /* LEVEL DIRT A, LEVEL DIRT B, PAN DIRT A, PAN DIRT B (the MIXER template: LEVELs on top); a unit's cards hide with its TYPE OFF, the page with both OFF (ui.c page_visible) */
    {MASTER_PAGE_TITLE, FAM_GLO, SC_GLOBAL, GR_NONE, {GP_TPAN + 0u, GP_TPAN + 1u, G_WD, G_BM}},   /* owner 2026-11-24: MULTI FILTER PAN, TWIN FILTER PAN, STEREO WIDTH, BASS MONO (fx.c: width_stage, then bass_mono), no picture */
    {"VOICE 1/2", FAM_GLO, SC_TRACK, GR_NONE, {P_VOICE, P_PRIO, P_DETUNE, P_TRANS}},   /* 0.2.18, top-down: how the voices are used (MODE, PRIORITY, DETUNE); L/RRY 1.1 (owner 2026-10-27): K4 TRANSPOSE,
                                                                             * -24..+24 semitones, STORED WITH THE PATCH (ui.c param_kept no longer keeps it: a bass patch recalls at -24, a lead at 0; was the part's, on the CHORD page). T0227 (owner): VOICE ALLOCATION is no
                                                                             * control any more: the voices always rotate (voice.c voice_alloc; the stored P_ALLOC byte stays in the formats, ignored) */
    {"VOICE 2/2", FAM_GLO, SC_TRACK, GR_NONE, {P_GLMODE, P_GLIDE, P_TRIM, P_BGUARD}},   /* K4 BASS GUARD (owner 2026-12-02: per patch, VOICE 2/2 KNOB 4) */   /* 0.2.18: the glide (GLMOD, GLD), then the stereo end: SPRD (#148); 0.2.19: and the sound's output last, its TRIM (the PATCH TRIM, stored with the
                                                                             * patch; the player's MIXER LEVEL is the MIXER page's K4). PAN, a mixer setting a sound load leaves alone (ui.c param_kept), left this page: it is the MIXER's K2 (and the editor's part header) */
    /* 2026-11-22 (owner: "effects saved with the patch"): CHORUS .. STEREO MASTER are the patch's now (core.h FXP_ID): the FX family's last pages, after FX (the send levels).
     * Scope SC_GLOBAL stays: the cards edit song.g, the live values a load fills from the patch (ui.c fxp_put) */
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, G_CHS, GP_MIX + 0u}},   /* K4 MIX (owner 2026-11-23: the effect chain, core.h GP_MIX) */
    {"DELAY 1/2", FAM_FX, SC_GLOBAL, GR_NONE, {G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR}},   /* 0.2.16, top-down: MODE first, then the loop: TIME, FDBK, COLR */
    {"DELAY 2/2", FAM_FX, SC_GLOBAL, GR_NONE, {G_PINGSPREAD, G_DMRATE, G_DMDEP, GP_MIX + 1u}},   /* SPREAD (PING-PONG, RANDOM, OCT UP), the delay's MODULATION RATE, DEPTH (CHANCE in RANDOM / OCT UP), MIX last (2026-11-23: the one MIX, P_DLY) */
    {"REVERB 1/2", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RLOCUT}},   /* K4 LOCUT (0.2.14); TYPE: ROOM / SPRING / HALL / SHIM / RESO / PLATE */
    {"REVERB 2/2", FAM_FX, SC_GLOBAL, GR_NONE, {GP_MIX + 2u, 0xFF, 0xFF, 0xFF}},   /* (2026-12-02: SHIM is gone, so its PITCH and MOD cards; owner 2026-12-09: the MIX, the page's only card, on K1, it was left on K3) */   /* 0.2.19: SHIMMER's PITCH (UP, DOWN, BOTH), MOD (their cards only while TYPE is SHIMMER: ui_draw.c card_hidden_vp); 2026-11-23: K3 the reverb's MIX (no empty slot before it, A1), so the page is always there */
    {"MODULES", FAM_GLO, SC_MODS, GR_MODS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* L/RRY 0.2.14 (owner): K1 ARP, K2 SEQ, K3 SENDS, each ON / OFF (core.h MODS_*) */
    {"MIDI", FAM_GLO, SC_MIDI, GR_MIDI, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MIDI LEARN", FAM_GLO, SC_MIDI, GR_MLEARN, {0xFF, 0xFF, 0xFF, 0xFF}},
    /* SAVE's taps (1.5, #173; names and order 2026-10-11, 2026-10-12): PATCHES (one list of the sounds; SAVE's first tap), PATTERNS (the original firmware's PHRASES, with L/RRY's slots P1..P16), MULTI
     * TOOLS.
     * L/RRY has no song mode: GLO keeps the TEMPO page, the original firmware's SONG page is gone */
    {"PATCHES", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},  /* L/RRY: ONE list, the unit's sounds, user patches, empty places: K1 PATCH, K2 TYPE, K3 SAVE (opens the save window), K4 FAV
                                                                             * (ui.c pl_*, ui_input.c; replaced PRESETS and USER PATCHES) */
    {"PATTERNS", FAM_SAVE, SC_GLOBAL, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* SLOT, LOAD SAVE (ui.c pat_load; the 16 slots
                                                                             * patslot.c); the tap after PRESETS */
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
    {"ARP 1/3", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, P_AHOLD, P_AORDER, P_AOCT}},   /* 0.2.18, top-down: what it plays: MODE, HOLD (also REC outside the sequencer), ORD, OCT */
    {"ARP 2/3", FAM_ARP, SC_TRACK, GR_ARP, {P_ARATE, P_AGATE, P_APROB, 0xFF}},   /* owner 2026-11-24: no SWING here, the one swing is TEMPO's (SEQ > TEMPO K4) */   /* 0.2.25 layout round (owner): ARP 1/3 and 2/3 draw the MODE's pattern (ui_graph.c graph_arp) */   /* .. then when: RATE, GATE, SWG, PROB */
    {"ARP 3/3", FAM_ARP, SC_TRACK, GR_NONE, {P_ATGT, P_SDIR, 0xFF, 0xFF}},   /* L/RRY: ARP TARGET (SPEC 2.3), DIRECTION (the SEQUENCE's step order, owner 2026-11-22) */
    {"STEP", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
    {"TEMPO", FAM_SEQ, SC_GLOBAL, GR_TEMPO, {G_CLOCK, G_BPM, 0xFF, G_SWING}},   /* owner 2026-11-24: with the sequencer, after STEP (was GLO's). 0.2.18, top-down: K1 CLK (the source decides whether the tempo is live), K2 TEMPO, K3 TAP (TEMPO_TAP_SLOT), K4 SWG */
    {"SEQUENCER HELP", FAM_SEQ, SC_TRACK, GR_SEQHELP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* item 118 (FINAL_V1_07b_sequencer_help): page 3 of the STEP family (after TEMPO), the symbols of the piano roll in words; the knobs do nothing here */
    {"PARAMETER LOCKS", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},  /* the locks, events, CHANCE and RATCH as a
                                                                             * list, PLAY and CLEAR (ui_events.c) */
    /* HOME's pages, in this order, a tap of HOME (or a SELECT detent) each, then
     * the round again (0.2.14: no OVERVIEW) (ui.c home_tap, page_select). L/RRY 3.5 (SPEC 3.5): MORPH is the main page (KNOB 1 CUTOFF (2026-11-22: the fader is ALGORITHM's), 2
     * ROLL A / B, 3 UNDO of the far end, 4 AMOUNT: twist gestures past a detent, ui_input.c morph_knob), then MORPH SET (KNOB 1
     * SMART, 2 ARP, 3 PITCH, 4 empty: 0.2.9, TARGET is ALGORITHM's BOTH), the MIXER (MUTE PAN SPACE LEVEL: the mixer level). No P_* id: the morph is not a
     * parameter */
    {"MORPH", FAM_TRK, SC_MORPH, GR_MORPH, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MORPH SET", FAM_TRK, SC_MORPH, GR_MORPHSET, {0xFF, 0xFF, 0xFF, 0xFF}},
    /* (0.2.25 layout round, owner: HOME's MIXER page is gone: the mixer is GLO's first page, MIXER, and the hold-GLO layer; SPACE is PERFORM's K2) */
    /* the matrix pages again as the ENV family's last two (after AMP ENV, AMP DEST, ENV 2, ENV 2 DEST): the same title, graph and ids as the LFO
     * family's MOD 1 / MOD 2, so ENV 2 is routable without the LFO button. Appended here so no earlier PAGES index moves; the family
     * order, the counter and the remembered page work by index + family, the help by title (the same hint), mod_ui_slot is shared */
    /* cloud job H (owner-approved 2026-10-19): the CYCLE envelope (job F) in the ENV family after ENV 2 DEST and before the matrix pages (the family goes round in table order, so the pages are put here and no earlier index moves).
     * CYCLE has five stored values: 1/2 MODE (LOOP, ONCE), SYNC (OFF / ON), RISE, FALL; 2/2 CURVE alone on K1 */
    {"CYCLE ENV 1/2", FAM_ENV, SC_TRACK, GR_CYCLE, {XW_BASE + X_CYMODE, XW_BASE + X_CYSYNC, XW_BASE + X_CYRISE, XW_BASE + X_CYFALL}},
    {"CYCLE ENV 2/2", FAM_ENV, SC_TRACK, GR_CYCLE, {XW_BASE + X_CYCURVE, XW_BASE + X_CYCUT2, XW_BASE + X_CYPAN, XW_BASE + X_CYPIT}},   /* L/RRY 1.1 (owner): CURVE, TWIN CUTOFF, PAN, PITCH */
    {"MATRIX", FAM_ENV, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
/* The CPU TEST screen (L/RRY 0.2.2): on no button and in no family's round (not in PAGES: the GLO group is MIXER, TEMPO, CHORUS, DELAY 1/2, 2/2, REVERB 1/2, REVERB 2/2, STEREO MASTER, COMPRESSOR, MODULES, SIDECHAIN, MIDI, MIDI LEARN).
  * part's patch, the CPU meter; K1 MORPH, K2 ROLL, K3 LOAD MULTI, K4 RESET (ui_input.c test_knob) */
#if LRRY_TEST_MODE                                      /* developer builds only (LRRY_TEST_MODE); SC_TEST / GR_TEST stay in the enums so no id moves */
static const page_t TEST_PAGE = {"TEST", FAM_GLO, SC_TEST, GR_TEST, {0xFF, 0xFF, 0xFF, 0xFF}};
#endif
/* SETTINGS > MIDI > MIDI LEARN (ui.menu 4, ui_menu.c), the screen GLO's MIDI LEARN page was: K1 LEARN, K2 CLEAR (ui_input.c midi_knob), shown the same way as TEST */
static const page_t MLEARN_PAGE = {"MIDI LEARN", FAM_GLO, SC_MIDI, GR_MLEARN, {0xFF, 0xFF, 0xFF, 0xFF}};
/* GLOBAL pages: they edit the instrument, not the selected part, so the header says it. One flag for the header: the SCALE page and GLO's pages (0.2.21: the global effects are GLO's now) except TEST (the selected part's MORPH). A page
 * never mixes global and per-part controls. */
static int page_global(const page_t *pg)
{
    return pg->scope == SC_SCALE || (pg->fam == FAM_GLO && pg->scope != SC_TEST);
}
static uint8_t mod_ui_slot;      /* the MATRIX page: the slot KNOB 1 chose, 0..NMSLOT - 1 (owner 2026-11-24: one page; 2026-12-01: 12 slots); KNOB 2..4 edit it */
/* a MOD page's first slot (0: MOD, 4: MOD 2) */
static uint8_t mod_ui_top;       /* the MATRIX page's first shown row, 0..4: the four rows scroll one slot at a time with KNOB 1 (owner 2026-11-24: "a scroll, not a swap page") */
static uint32_t mod_page_base(const page_t *pg)   /* the four rows the MATRIX page draws: a window that follows the chosen slot one row at a time */
{
    (void)pg;
    if (mod_ui_slot < mod_ui_top)
        mod_ui_top = mod_ui_slot;
    else if (mod_ui_slot > mod_ui_top + 3u)
        mod_ui_top = (uint8_t)(mod_ui_slot - 3u);
    if (mod_ui_top > NMSLOT - 4u)
        mod_ui_top = (uint8_t)(NMSLOT - 4u);
    return mod_ui_top;
}

/* SEND FX (0.2.22): card k's stored send level (the selected part's) and the GLO page its twist jumps to (the page whose first card is that id) */
static const uint8_t FXSUM_ID[3] = {P_CHOR, P_DLY, P_REV};
static const uint8_t FXSUM_TO[3] = {G_CRATE, G_DMODE, G_RTYPE};
/* a patch from before the effect chain (owner 2026-11-23, fx.c ch_*): its set b's G_DMIX byte is not FX_CHAIN (has 0: no set of its own, the old power-on MIX 90).
 * Its send levels in p become the MIXes that sound the same with the effects side by side: the MIX law keeps the dry at full level up to 50 % and the wet
 * there is MIX x 2, so CHORUS and REVERB MIX = send / 2; DELAY MIX = send x the old delay MIX / 127 / 2 (the send and the delay's MIX were both on the delay's way).
 * What changes is only that the effects are now one after the other (the reverb hears the delay and the chorus). b's mark is set: the set is the chain's */
static __attribute__((unused)) void fx_chain_conv(int16_t *p, uint8_t *b, uint32_t has)
{
    int32_t dm = 90;
    for (uint32_t i = 0; i < NFXP; i++)
        if (FXP_ID[i] == G_DMIX) {
            if (has) {
                if (b[i] == FX_CHAIN)
                    return;
                dm = b[i] > 127 ? 127 : b[i];
            }
            b[i] = FX_CHAIN;
        }
    p[P_CHOR] = (int16_t)((clamp(p[P_CHOR], 0, 127) + 1) >> 1);
    p[P_DLY] = (int16_t)((clamp(p[P_DLY], 0, 127) * dm + 127) / 254);
    p[P_REV] = (int16_t)((clamp(p[P_REV], 0, 127) + 1) >> 1);
}

/* the parameter id of card `slot` of page pg: the page table's */
static uint32_t pg_id(const page_t *pg, uint32_t slot)
{
    return pg->id[slot & 3u];
}
/* MULTI FILTER 2/2 (0.2.21, 0.2.22): ENV 2's, LFO 1's and LFO 2's cutoff amounts are the DEST pages' P_E2FLT, P_LD_FLT, P_L2FLT (one stored value each, TP's "FLT"); here a card
 * names its source, so the page reads KTRK, ENV 2, LFO 1, LFO 2. Same range, format and default as TP's */
static const param_desc_t DST_TCUT = {"TCUT", F_BIPCT, -64, 63, 0, 0, 0};   /* LFO 2 DEST K1, FILTER ENV DEST K2: TWIN CUTOFF (key TCUT: LBL_SHOWN) */
static const param_desc_t DST_O1PAN = {"O1PAN", F_BIPCT, -64, 63, 0, 0, 0};   /* CYCLE ENV 2/2 K3: the card moves OSC 1's pan (mod.c VR), so it says OSC 1 PAN (owner 2026-11-23) */
static const param_desc_t KT_FLT[3] = {{"ENV 2", F_BIPCT, -64, 63, 0, 0, 0}, {"LFO 1", F_BIPCT, -64, 63, 0, 0, 0}, {"LFO 2", F_BIPCT, -64, 63, 0, 0, 0}};
static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg_id(pg, slot);
    if (id == 0xFFu) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK || pg->scope == SC_MORPH || pg->scope == SC_TEST ||
        pg->scope == SC_SCALE || pg->scope == SC_MODS || pg->scope == SC_FXSUM) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_GLOBAL && id >= GP_MIX && id < GP_MIX + 3u) {   /* an effect's MIX on its page: the part's (core.h GP_MIX) */
        *valp = &TSEL->p[P_CHOR + id - GP_MIX];
        return track_desc(TSEL, P_CHOR + id - GP_MIX);
    }
    if (pg->scope == SC_GLOBAL && id >= GP_TPAN && id < GP_TPAN + 2u) {   /* MIXER: FILTER + STEREO's MULTI and TWIN FILTER PAN: the part's (core.h GP_TPAN) */
        *valp = &XV(TSEL, id == GP_TPAN ? X_FAPAN : X_FBPAN);
        return track_desc(TSEL, XW_BASE + (id == GP_TPAN ? X_FAPAN : X_FBPAN));
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = id == G_CHS ? &song.chs : id == G_BM ? &song.bm : id >= G_WD ? &song.ms[0] : &song.g[id];   /* (G_BM, 0.2.19, G_CT .. G_CL, 0.2.21, G_WD, 0.2.23: past the stored globals) */
        return glob_desc(id);
    }
    if (pg->graph == GR_MOD)                          /* SRC DST AMT of the slot shown (owner 2026-12-01: slots 9..12 on other ids, core.h MSLOT_TAB) */
        id = MSLOT_TAB[mod_ui_slot % NMSLOT][(id - P_M1SRC) % 3u];
    *valp = &TSEL->p[id];
    if (pg->scope == SC_TRACK && pg->id[0] == P_KTRK && (id == P_E2FLT || id == P_LD_FLT || id == P_L2FLT))
        return &KT_FLT[id == P_L2FLT ? 2u : id == P_LD_FLT ? 1u : 0u];
    if (id == XW_BASE + X_LFO2 && pg->id[0] == XW_BASE + X_LFO2)   /* LFO 2 DEST (L/RRY 1.1): the page names the source, the card the destination: TWIN CUTOFF (the same stored value as TWIN MOD's LFO 2 DEPTH) */
        return &DST_TCUT;
    if (id == XW_BASE + X_ENV2 && pg->id[0] == P_E2FLT)   /* FILTER ENV DEST (owner 2026-11-23): TWIN CUTOFF, the same stored value as TWIN MOD's FILTER ENV DEPTH */
        return &DST_TCUT;
    if (id == XW_BASE + X_CYPAN)                          /* CYCLE ENV 2/2: OSC 1 PAN */
        return &DST_O1PAN;
    return track_desc(TSEL, id);
}

/* T0227 unit label pass (0.2.25, owner; release_drafts/LAYOUT_PROPOSAL.md section F): the name a card SHOWS, where it is not the stored label. The stored labels stay
 * the keys (the icons, the tests, the unit's sound tool, the editor's tables); only the screen and the header say these. The rule: the full word when it fits the card
 * (50 px), a two-word name that does not fit breaks into two lines at its space (ui_draw.c label_split: the value on the third line, no gauge), a single word that does
 * not fit keeps its accepted short form (THRESH, FREQ, ALLOC, FDBK, DAMP, POL, OCT, TRANSP, POS, PW, PERC, RES, Q). A "\n" is a break chosen here. One thing, one word:
 * DETUNE everywhere, KEY TRACK everywhere, CUTOFF for every filter's cutoff and depth, FILTER ENV for the second (filter) envelope */
static const char *const LBL_SHOWN[][2] = {
    {"ATK", "ATTACK"}, {"DEC", "DECAY"}, {"SUS", "SUSTAIN"}, {"REL", "RELEASE"},
    {"ATK2", "ATTACK"}, {"DEC2", "DECAY"}, {"SUS2", "SUSTAIN"}, {"REL2", "RELEASE"},
    {"PIT", "PITCH"}, {"FLT", "MULTI\nCUTOFF"}, {"SHP", "TIMBRE"}, {"ESYNC", "SYNC"},
    {"DBDRV", "DIRT B\nDRIVE"}, {"FBLND", "ROUTING\nBLEND"}, {"DADRV", "DIRT A\nDRIVE"}, {"MRES", "MULTI\nRES"}, {"TCUT", "TWIN\nCUTOFF"}, {"O1PAN", "OSC 1\nPAN"}, {"TRES", "TWIN\nRES"}, {"MFPAN", "MULTI FILTER\nPAN"},   /* (L/RRY 1.1: the DEST pages' new depth cards; the page names the source, the card the destination) */
    {"PHS", "PHASE"}, {"PHS2", "PHASE"}, {"RATE2", "RATE"}, {"WAVE2", "WAVE"}, {"FADE2", "FADE"}, {"SYNC2", "SYNC"},
    {"TRIG", "TRIGGER"}, {"TRIG2", "TRIGGER"}, {"POL", "POLARITY"}, {"POL2", "POLARITY"},   /* (L/RRY 1.1, owner: no cryptic codes; LABEL_AUDIT_V1.md) */
    {"SAT", "SATURATION"}, {"CHO", "MIX"}, {"DLY", "MIX"}, {"REV", "MIX"},   /* (2026-11-23: the effects' MIXes, each on its effect's page) */
    {"SRC", "SOURCE"},
    {"VOIC", "VOICING"}, {"TRN", "TRANSPOSE"}, {"TRGT", "TARGET"}, {"DIR", "DIRECTION"}, {"ORD", "ORDER"},
    {"KTRK", "KEY TRACK"},
    {"KTRK2", "KEY TRACK"}, {"ENV2", "FILTER ENV\nDEPTH"}, {"LFO1", "LFO 1\nDEPTH"}, {"LFO2", "LFO 2\nDEPTH"},   /* the TWIN MOD page (XTP's stored labels are the keys): the same names as MULTI FILTER 2/2 */
    {"CUT", "CUTOFF"}, {"VCE", "MODE"}, {"PRIO", "PRIORITY"}, {"GLMOD", "GLIDE MODE"}, {"GLD", "GLIDE"}, {"SPRD", "SPREAD"},
    {"DTUNE", "DETUNE"},
    {"SWG", "SWING"}, {"CLK", "CLOCK"}, {"COLR", "COLOR"}, {"CRT", "RATE"}, {"CDP", "DEPTH"},
    {"MRATE", "MOD RATE"}, {"MDEPTH", "MOD DEPTH"}, {"LOCUT", "LOW CUT"}, {"CLRSQ", "CLEAR"},
    {"LVL", "LEVEL"}, {"LEN", "LENGTH"}, {"DIV", "DIVISION"},
    {"NOIS", "NOISE"},
    {"BAL", "BUS"},                           /* a source's A / B balance (owner 2026-11-24, layout A: BUS, as the editor) */
    {"ENV", "SHAPING\nENV"},                  /* PHASE (owner, 0.2.25) */
    {"VIB", "VIBRATO"},
    {"RAND", "RANDOM\nVOWEL"},
    {"CHRD", "CHORD"},
    /* L/RRY 1.1 label audit (owner: a label is a full word wherever one fits; ui_text/LABEL_AUDIT_V1.md): the editor's own word, where it is one plain word */
    {"QNTZ", "QUANTIZE"}, {"ARP", "ARPEGGIO"}, {"PERC", "PERCUSSION"}, {"CLICK", "KEY\nCLICK"},   /* (owner 2026-10-25: WHEEL, PHYSICAL, VOICE) */ {"DAMP", "DAMPING"}, {"HARM", "HARMONICS"},
    {"ROUT", "ROUTING"},
    
};
/* L/RRY 1.1 label audit (owner): the option texts a card shows where the stored name is a code. Keyed by the card's stored label and the stored name (the stored names stay the
 * keys: the unit's sound tool, the tests, the editor's value tables); the editor spells the same words (labels.js VALUE_NAMES). Note values (8T, 1/16, 2BAR) stay (NAMING_RULES 8) */
static const char *const VAL_SHOWN[][3] = {
    {"POL", "BI", "BIPOLAR"}, {"POL", "UNI", "UNIPOLAR"}, {"POL2", "BI", "BIPOLAR"}, {"POL2", "UNI", "UNIPOLAR"},
    {"VCE", "LEG", "LEGATO"}, {"VCE", "UNI", "UNISON"},
    {"TRIG", "NOTE", "FIRST\nNOTE"}, {"TRIG2", "NOTE", "FIRST\nNOTE"},                          /* LFO 1 / LFO 2 TRIGGER (owner 2026-10-25): it restarts only when a note starts while no other key is held (voice.c note_on), not on every note */
    {"MODE", "DN", "DOWN"}, {"MODE", "UPDN", "UP AND DOWN"}, {"MODE", "RND", "RANDOM"}, {"MODE", "DNUP", "DOWN AND UP"}, {"MODE", "CONV", "CONVERGE"},
    {"MODE", "DIVG", "DIVERGE"}, {"MODE", "SEQ", "SEQUENCE"},                                  /* ARP MODE */
    {"MODE", "DIGI", "DIGITAL"}, {"MODE", "PING", "PING-PONG"}, {"MODE", "RAND", "RANDOM"}, {"MODE", "OCT+", "OCTAVE UP"},   /* DELAY MODE */
    {"MODEL", "TRI", "TRIANGLE"}, {"MODEL", "SUPER", "SUPERSAW"},                                   /* L/RRY OSC MODEL (phase 4.7): the stored names TRI and SUPER stay the keys (the sound tool, the tests) */
    {"ROUTE", "PARALLEL", "PARALLEL"},                                                             /* TWIN CHAIN ROUTE */
    {"CURVE", "LIN", "LINEAR"}, {"CURVE", "EXP", "EXPONENTIAL"},
    {"CLK", "INT", "INTERNAL"}, {"ROUT", "OWN CH", "OWN CHANNEL"}, {"ROUT", "SELECTED", "ANY CHANNEL"},
    {"TYPE", "SHIM", "SHIMMER"}, {"TYPE", "RESO", "RESONATOR"},                                  /* REVERB TYPE */
    {"VOIC", "INV1", "INVERSION 1"}, {"VOIC", "INV2", "INVERSION 2"},
    {"TABLE", "SAWSQ", "SQUARE\nSAW"}, {"TABLE", "HARM", "HARMONICS"}, {"TABLE", "ODD", "SQR\nSWEEP"}, {"TABLE", "RESO", "FILTER\nSWEEP"}, {"TABLE", "DIGI", "FM"},
    {"TABLE", "HOOVR", "HOOVER"}, {"TABLE", "WOBBL", "WOBBLE"}, {"TABLE", "USR1", "USER 1"}, {"TABLE", "USR2", "USER 2"}, {"TABLE", "USR3", "USER 3"},   /* WAVE (owner 2026-10-25: the stored names stay the keys) */
    /* the scales (owner 2026-10-25: full words; the stored names are the keys; GLOBAL SCALE card, the piano roll title) */
    {"SCALE", "CHR", "CHROMATIC"}, {"SCALE", "MAJ", "MAJOR"}, {"SCALE", "MIN", "MINOR"}, {"SCALE", "DOR", "DORIAN"}, {"SCALE", "MIX", "MIXOLYDIAN"},
    {"SCALE", "PEN", "MAJOR\nPENTATONIC"}, {"SCALE", "MPEN", "MINOR\nPENTATONIC"}, {"SCALE", "HARM", "HARMONIC\nMINOR"}, {"SCALE", "PHRY", "PHRYGIAN"},
    {"SCALE", "LYD", "LYDIAN"}, {"SCALE", "LOC", "LOCRIAN"}, {"SCALE", "MEL", "MELODIC\nMINOR"}, {"SCALE", "WHOLE", "WHOLE\nTONE"},
    {"SCALE", "DIMHW", "DIMINISHED\nHALF-WHOLE"}, {"SCALE", "DIMWH", "DIMINISHED\nWHOLE-HALF"},
    /* the chord keys' TYPE list and the voicing (owner 2026-10-25) */
    {"CHRD", "DIA3", "DIATONIC\n3"}, {"CHRD", "DIA7", "DIATONIC\n7TH"}, {"CHRD", "MAJ", "MAJOR"}, {"CHRD", "MIN", "MINOR"}, {"CHRD", "DOM7", "DOMINANT\n7TH"},
    {"CHRD", "MAJ7", "MAJOR\n7TH"}, {"CHRD", "MIN7", "MINOR\n7TH"}, {"CHRD", "SUS4", "SUSPENDED\n4TH"}, {"CHRD", "POW", "POWER\nCHORD"}, {"VOIC", "+OCT", "BASS\nNOTE"},
    /* the other lists (owner 2026-10-25) */
    {"MODE", "UP+8", "UP AND\nOCTAVE"}, {"MODE", "ORD", "AS\nPLAYED"}, {"HOLD", "ARP", "ARP\nONLY"}, {"CLK", "TRS", "TRS MIDI"},
    {"SRC", "PUMP", "TEMPO\nPUMP"}, {"SRC", "MIDI", "MIDI\nNOTE"},
    {"TRIG", "FREE", "FREE\nRUNNING"}, {"TRIG2", "FREE", "FREE\nRUNNING"},
};
static const char *val_shown(const param_desc_t *d, const char *n)
{
    uint32_t i;
    if (!d || !d->label || !n)
        return n;
    for (i = 0; i < NELEM(VAL_SHOWN); i++)
        if (str_eq(d->label, VAL_SHOWN[i][0]) && str_eq(n, VAL_SHOWN[i][1]))
            return VAL_SHOWN[i][2];
    return n;
}
static const char *label_shown(const char *l)
{
    uint32_t i;
    if (!l)
        return l;
    for (i = 0; i < NELEM(LBL_SHOWN); i++)
        if (str_eq(l, LBL_SHOWN[i][0]))
            return LBL_SHOWN[i][1];
    return l;
}
static const char *mod_timbre_name(const track_t *t);   /* (mod.c) */
static const char *desc_shown(const param_desc_t *d)
{
    static const struct { uint8_t id; const char *name; } TS[] = {
        {P_TRIM, "PATCH\nLEVEL"}, {P_APROB, "CHANCE"}, {P_CHRD, "TYPE"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(TS); i++)
        if (d == &TP[TS[i].id])
            return TS[i].name;
    if (d == &GP[G_SHMOD])
        return "DRIFT";
    if (d == &GP[G_BM])
        return "BASS\nMONO";
    if (d->label && str_eq(d->label, "SHP"))          /* the DEST pages' TIMBRE: OSC 1+2 TIMBRE, it moves both oscillators (owner 2026-11-24; mod.c mod_timbre_name) */
        return mod_timbre_name(TSEL);
    if (d == &KT_FLT[0])                              /* MULTI FILTER 2/2 (L/RRY 1.1, owner naming rule): the page names the destination, so a card names the SOURCE and its amount */
        return "FILTER ENV\nDEPTH";
    if (d == &KT_FLT[1])
        return "LFO 1\nDEPTH";
    if (d == &KT_FLT[2])
        return "LFO 2\nDEPTH";
    return label_shown(d->label);
}
/* the same in one line (b holds n): the header, PARAMETER LOCKS, MIDI LEARN */
static void desc_said(const param_desc_t *d, char *b, uint32_t n)
{
    uint32_t i;
    str_cpy(b, d && d->label ? desc_shown(d) : "", n);
    for (i = 0; b[i]; i++)
        if (b[i] == '\n')
            b[i] = ' ';
}
/* a page's title as the header shows it (the stored titles stay the keys: the help, the tests, the editor's tables). The second envelope is the FILTER envelope */
static const char *title_shown(const char *t)
{
    static const char *const TT[][2] = {
        {"STEP", "SEQUENCER"}, {"ENV 2", "FILTER ENV"}, {"ENV 2 DEST", "FILTER ENV DEST"}, {"AMP DEST", "AMP ENV DEST"}, {"TWIN MOD", "TWIN CUTOFF MOD"}, {"SEND FX", "SENDS"},   /* (L/RRY 1.1, owner: the DEST pages say ENV; the header picks the font that fits: ui_draw.c head) */
        /* the engines' EDIT 1 / EDIT 2 titles */
        {"FLT", "FILTER"}, {"OP TUNE", "OPERATOR TUNE"}, {"OP ENV", "OPERATOR ENV"}, {"OP MODE", "OPERATOR MODE"},
        {"PHS", "OSC"}, {"MOTN", "MOTION"}, {"VOWL", "SPEECH"}, {"BARS", "DRAWBARS"}, {"EXCT", "EXCITER"}, {"SRC", "SOURCE"}, {"MOVE", "MOTION"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(TT); i++)
        if (str_eq(t, TT[i][0]))
            return TT[i][1];
    return t;
}
