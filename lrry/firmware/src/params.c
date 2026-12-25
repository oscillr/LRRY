/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H"};
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32",
                                       "4T", "2T", "32T", "2D", "4D", "8D", "16D"};
static const uint8_t LSYNC_DIV[18] = {0, 9, 8, 7, 6, 0, 1, 4, 2, 5, 3, 10, 11, 12, 13, 14, 15, 16};
static const char *const N_LTRIG[] = {"NOTE", "FREE"};
static const char *const N_LPOL[] = {"BI", "UNI"};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT",
                                       "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD", "SEQ"};
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR",
                                     "4T", "2T", "32T", "2D", "4D", "8D", "16D"};
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"};
static const char *const N_HOLD[] = {"OFF", "ARP", "ALL"};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_DMODE[] = {"DIGI", "PING"};
static const char *const N_DMODE_FULL[] = {"DIGITAL", "PING-PONG"};
static const char *const N_SLOPE[] = {"-", "12dB", "24dB"};
static const char *const N_TWTYPE[] = {"OFF", "LP", "BP", "HP", "NOTCH", "LADDER", "COMB"};
static const char *const N_ROUTING[] = {"DRIVE IN", "SANDWICH", "CROSS", "LANES", "FLT>DIRT", "CHAIN", "3+1", "3>FLT", "FOUR"};
static const char *const N_SUBOCT[] = {"-2", "-1", "0"};
static const char *const N_SUBWAVE[] = {"SINE", "TRI", "SQUARE", "PULSE"};
static const char *const N_CYMODE[] = {"LOOP", "ONCE"};
static const char *const N_LMODEL[] = {"SAW", "TRI", "SINE", "PULSE", "SYNC", "SUPER", "FM", "WAVEFOLD"};
static const char *const N_NZTYPE[] = {"WHITE", "PINK", "BROWN"};
static const char *const N_DTYPE[] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH"};
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2BAR", "3BAR", "4BAR", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static const param_desc_t ESYNC_DESC[6] = {
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
    {"FEATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"FEDEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"FEREL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }
static const char *const N_CHRD[] = {"OFF", "DIA3", "DIA7", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7", "SUS4", "POW"};
static const char *const N_OFFSCALE[] = {"SNAP", "PLAY"};
static const char *const N_VOIC[] = {"CLOSE", "OPEN", "INV1", "INV2", "+OCT"};
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG"};
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
static const char *const N_CLOCK[] = {"INT", "USB", "TRS", "AUTO"};
static const char *const N_ROUTE[] = {"OWN CH", "SELECTED"};
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_BM[] = {"OFF", "40Hz", "50Hz", "63Hz", "80Hz", "100Hz", "125Hz", "160Hz", "200Hz", "250Hz", "315Hz", "400Hz"};
static const char *const N_SHP[] = {"UP", "DOWN"};
static const char *const N_RTYPE[] = {"ROOM", "SPRING", "HALL", "SHIM", "RESO", "PLATE"};
static uint32_t rtype_run(int32_t v)
{
    return v == 1 || v == 5 ? 5u : v >= 2 && v <= 4 ? 2u : 0u;
}
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_MSRC[] = {"OFF", "LFO1", "AENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H", "SLEW",
                                     "FENV", "LFO2",
                                     "MORPH",
                                     "CYCLE",
                                     "BREATH", "FOOT",
                                     "BEND", "SUS"};    
static const char *const N_MDST[] = {"OFF", "PITCH", "MFCUT", "TIMBRE", "AMP", "PAN", "NZPAN", "RGPAN", "DAPAN", "DBPAN", "L1RATE",
                                     "VIB", "O1P1", "O1P2", "O1P3", "O2P1", "O2P2", "O2P3", "O1LVL", "O2LVL", "L1LVL",
                                     "L2RATE", "L2LVL",
                                     "PATCHLVL", "NZLVL", "RGLVL", "O1CRS", "O1FIN", "O2CRS", "O2FIN", "DALVL", "DBLVL",
                                     "FEATK", "FEDEC", "FESUS", "FEREL", "FEMFCUT", "O1BUS", "MFRES",
                                     "O2BUS", "NZBUS", "RGBUS", "REV", "CHO", "DLY", "DFB",
                                     "MFMODE",
                                     "AATK", "ADEC", "ASUS", "AREL",
                                     "TWCUT", "TWRES", "DADRV", "FBLND", "SUBLV", "DADRY",
                                     "O1PAN", "O2PAN", "MFPAN", "TWPAN", "SUB PAN", "DBDRY", "DBDRV",
                                     "DRIFT", "WARMTH",
                                     "SUB OSC BUS"};

static const char *const N_SDIR[] = {"FORWARD", "REVERSE", "PING PONG", "RANDOM"};
static const char *const N_ATG[] = {"ALL", "OSC 1", "OSC 2", "NOISE", "SUB", "RING"};

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PFREE {"-", F_INT, 0, 0, 0, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 112),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_TIMBRE] = PD("TIMBRE", F_BIPCT, -64, 63, 0),
    [P_FREE_8] = PFREE,
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_TIMBRE] = PD("TIMBRE", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_PCT, 50, 75, 50),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_HOLD, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_TW_RES] = PD("RES", F_PCT, -64, 127, 0),
    [P_DA_DRIVE] = PD("DRIVE", F_PCT, 0, 127, 0),
    [P_KTRK] = PD("KTRK", F_KTRK, -63, 63, 32),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_DIV, 2),
    [P_SSWING] = PD("SWG", F_PCT, 50, 75, 50),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_FREE_33] = PFREE,
    [P_CHOR] = PD("CHO", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_TWTYPE] = PE("TYPE", N_TWTYPE, 0),
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_PAN, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    [P_MF_CUTOFF] = PD("CUT", F_FILT, 0, UF_STEPS, UF_STEPS),
    [P_MF_RES] = PD("RES", F_PCT, 0, 127, 0),
    [P_MF_MODE] = PD("MODE", F_FMODE, 0, UF_HP, 0),
    [P_MF_SLOPE] = {"SLOPE", F_ENUM, 1, 2, 1, N_SLOPE, 0},
#define MSLOT(k) [P_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [P_M##k##DST] = PE("DST" #k, N_MDST, 0), \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4), MSLOT(5), MSLOT(6), MSLOT(7), MSLOT(8),
    MSLOT(9), MSLOT(10), MSLOT(11), MSLOT(12),
#undef MSLOT
    [P_FE_ATK] = PD("FEATK", F_TIME, 0, 127, 10),
    [P_FE_DEC] = PD("FEDEC", F_TIME, 0, 127, 70),
    [P_FE_SUS] = PD("FESUS", F_PCT, 0, 127, 90),
    [P_FE_REL] = PD("FEREL", F_TIME, 0, 127, 60),
    [P_L2RATE] = PD("RATE2", F_LFOHZ, 0, 127, 51),
    [P_L2WAVE] = PE("WAVE2", N_LWAVE, 0),
    [P_L2PHASE] = PD("PHS2", F_INT, 0, 127, 0),
    [P_L2FADE] = PD("FADE2", F_TIME, 0, 127, 0),
    [P_CHRD] = PE("CHRD", N_CHRD, 0),
    [P_VOIC] = PE("VOIC", N_VOIC, 0),
    [P_L2SYNC] = PE("SYNC2", N_LSYNC, 0),
    [P_L2TRIG] = PE("TRIG2", N_LTRIG, 1),
    [P_L2POL] = PE("POL2", N_LPOL, 0),
    [P_ATGT] = PE("TRGT", N_ATG, 0),
    [P_SDIR] = PE("DIR", N_SDIR, 0),
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),
    [P_LTRIG] = PE("TRIG", N_LTRIG, 1),
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_SQNT] = PE("QNTZ", N_ONOFF, 1),
    [P_SPRD] = PD("SPRD", F_PCT, 0, 127, 0),
    [P_DADRY] = PD("DRY", F_PCT, 0, 127, 0),
    [P_DBDRY] = PD("DRY", F_PCT, 0, 127, 0),
    [P_DRIFT] = PD("ANALOG DRIFT", F_PCT, 0, 127, 0),
    [P_WARMTH] = PD("ANALOG WARMTH", F_PCT, 0, 100, AW_DEF),
    [P_BGUARD] = PE("BASS GUARD", N_ONOFF, 0),
    [P_BLEND] = PD("BLEND", F_BIPCT, -64, 63, 0),
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),
    [P_TW_CUTOFF] = {"CUTOFF", F_INT, -63, 82, 0, 0, 0},
    [P_PATCH_LEVEL] = PD("PATCHLVL", F_DB, 0, 127, 104),
    [P_FE_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_FE_TIMBRE] = PD("TIMBRE", F_BIPCT, -64, 63, 0),
    [P_L2PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_L2FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_L2_TIMBRE] = PD("TIMBRE", F_BIPCT, -64, 63, 0),
};

static const param_desc_t XTP[NX] = {
    [X_ROUTE] = PE("ROUTING", N_ROUTING, 0),
    [X_LINK] = PE("LINK", N_ONOFF, 1),
    [X_TW_KTRK] = PD("TWKTRK", F_KTRK, -63, 63, 0),
    [X_TW_FE] = PD("FENV", F_BIPCT, -64, 63, 0),
    [X_TW_LFO1] = PD("LFO1", F_BIPCT, -64, 63, 0),
    [X_TW_LFO2] = PD("LFO2", F_BIPCT, -64, 63, 0),
    [X_SUBLVL] = PD("LEVEL", F_PCT, 0, 127, 0),
    [X_SUBOCT] = PE("OCTAVE", N_SUBOCT, 1),
    [X_SUBWAVE] = PE("WAVE", N_SUBWAVE, 0),
    [X_SUBBUS] = PD("BUS", F_SBUS, -64, 63, 0),
    [X_CYMODE] = PE("MODE", N_CYMODE, 0),
    [X_CYRISE] = PD("RISE", F_TIME, 0, 127, 10),
    [X_CYFALL] = PD("FALL", F_TIME, 0, 127, 70),
    [X_CYCURVE] = PD("CURVE", F_BIPCT, -64, 63, 0),
    [X_CYSYNC] = PE("SYNC", N_ONOFF, 0),
    [X_EDBDRV] = PD("DBDRV", F_BIPCT, -64, 63, 0),
    [X_FE_BLEND] = PD("FBLND", F_BIPCT, -64, 63, 0),
    [X_FE_DADRV] = PD("DADRV", F_BIPCT, -64, 63, 0),
    [X_FE_MF_RES] = PD("MRES", F_BIPCT, -64, 63, 0),
    [X_CY_TW_CUTOFF] = PD("TCUT", F_BIPCT, -64, 63, 0),
    [X_CYPAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [X_CYPIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [X_L2_TW_RES] = PD("TRES", F_BIPCT, -64, 63, 0),
    [X_L2_MF_PAN] = PD("MFPAN", F_BIPCT, -64, 63, 0),
    [X_L2_BLEND] = PD("FBLND", F_BIPCT, -64, 63, 0),
    [X_LFO1LVL] = PD("LVL", F_PCT, 0, 127, 127),
    [X_LFO2LVL] = PD("LVL", F_PCT, 0, 127, 127),
    [X_STRUM] = {"STRUM", F_INT, 0, 100, 0, 0, "ms"},
    [X_O1MODEL] = PE("MODEL", N_LMODEL, 0), [X_O1COARSE] = PD("COARSE", F_SEMI, -24, 24, 0), [X_O1FINE] = {"FINE", F_INT, -50, 50, 0, 0, "ct"},
    [X_O1LVL] = PD("LEVEL", F_PCT, 0, 127, 64), [X_O1PAN] = PD("PAN", F_PAN, -64, 63, 0), [X_O1BUS] = PD("BUS", F_BUS, -64, 63, 0),
    [X_O1P1] = PD("P1", F_PCT, 0, 127, 64), [X_O1P2] = PD("P2", F_PCT, 0, 127, 64), [X_O1P3] = PD("P3", F_PCT, 0, 127, 64),
    [X_O2MODEL] = PE("MODEL", N_LMODEL, 0), [X_O2COARSE] = PD("COARSE", F_SEMI, -24, 24, 0), [X_O2FINE] = {"FINE", F_INT, -50, 50, 0, 0, "ct"},
    [X_O2LVL] = PD("LEVEL", F_PCT, 0, 127, 0), [X_O2PAN] = PD("PAN", F_PAN, -64, 63, 0), [X_O2BUS] = PD("BUS", F_BUS, -64, 63, 0),
    [X_O2P1] = PD("P1", F_PCT, 0, 127, 64), [X_O2P2] = PD("P2", F_PCT, 0, 127, 64), [X_O2P3] = PD("P3", F_PCT, 0, 127, 64),
    [X_NZLVL] = PD("LEVEL", F_PCT, 0, 127, 0), [X_NZPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_NZBUS] = PD("BUS", F_BUS, -64, 63, 0),
    [X_RGLVL] = PD("LEVEL", F_PCT, 0, 127, 0), [X_RGPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_RGBUS] = PD("BUS", F_BUS, -64, 63, 0),
    [X_MF_PAN] = PD("PAN", F_PAN, -64, 63, 0), [X_TW_PAN] = PD("PAN", F_PAN, -64, 63, 0),
    [X_DATYPE] = PE("TYPE", N_DTYPE, 0), [X_DAPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_DALVL] = PD("LEVEL", F_PCT, 0, 127, 127),
    [X_DBTYPE] = PE("TYPE", N_DTYPE, 0), [X_DBDRV] = PD("DRIVE", F_PCT, 0, 127, 0), [X_DBPAN] = PD("PAN", F_PAN, -64, 63, 0), [X_DBLVL] = PD("LEVEL", F_PCT, 0, 127, 127),
    [X_FE_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [X_SUBPAN] = PD("PAN", F_PAN, -64, 63, 0),
    [X_NZTYPE] = PE("TYPE", N_NZTYPE, 0),
};
static const param_desc_t XTP_SYNC[2] = {
    {"RISE", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"FALL", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
};
enum { TT_OFF, TT_LP, TT_BP, TT_HP, TT_NOTCH, TT_LADDER, TT_COMB };
int twin_on(const track_t *t) { return (uint32_t)t->p[P_TWTYPE] - 1u < (uint32_t)TT_COMB; }
void twin_link_set(track_t *t, int on)
{
    int32_t knob = clamp(t->p[P_MF_CUTOFF], 0, UF_STEPS), c = t->p[P_TW_CUTOFF];
    on = on != 0;
    if (on != (XV(t, X_LINK) != 0) && t->p[P_TWTYPE] != TT_COMB)
        t->p[P_TW_CUTOFF] = (int16_t)(on ? clamp(TW_STEPS_OFF(c - knob), -TW_OFF_MAX, TW_OFF_MAX) : clamp(knob + TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)), 0, UF_STEPS));
    XV(t, X_LINK) = (int16_t)on;
}
void twin_type_set(track_t *t, int type)
{
    if (type < TT_OFF || type > TT_COMB)
        return;
    if ((t->p[P_TWTYPE] == TT_COMB) != (type == TT_COMB)) {
        t->p[P_TW_RES] = 0;
        t->p[P_TW_CUTOFF] = (int16_t)(type == TT_COMB || XV(t, X_LINK) ? 0 : UF_STEPS);
    }
    t->p[P_TWTYPE] = (int16_t)type;
}
static const param_desc_t TWD_OFFSET = {"OFFSET", F_DSEMI, -TW_OFF_MAX, TW_OFF_MAX, 0, 0, 0};
static const param_desc_t TWD_CUTOFF = {"CUTOFF", F_FILT, 0, UF_STEPS, UF_STEPS, 0, 0};
static const param_desc_t TWD_TUNE = {"TUNE", F_SEMI, -24, 24, 0, 0, 0};
static const param_desc_t TWD_RES = {"RES", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t TWD_FDBK = {"FDBK", F_BIPCT, -64, 63, 0, 0, 0};
static const param_desc_t SCALE_D = PE("SCALE", N_SCALE, 0);
static const param_desc_t ROOT_D = PD("ROOT", F_NOTE, 0, 11, 0);
static const param_desc_t XFREE_D = PFREE;
static const param_desc_t LPD[8][3] = {
    {{0}, {0}, {0}}, {{0}, {0}, {0}}, {{0}, {0}, {0}},
    {{"WIDTH", F_PCT, 0, 127, 64, 0, 0}, {0}, {0}},
    {{"RATIO", F_SYRAT, 0, 127, 64, 0, 0}, {0}, {0}},
    {{"DETUNE", F_PCT, 0, 127, 64, 0, 0}, {"SAWS", F_SAWS, 0, 127, 64, 0, 0}, {"SPREAD", F_PCT, 0, 127, 64, 0, 0}},
    {{"RATIO", F_FMRAT, 0, 127, 64, 0, 0}, {"INDEX", F_PCT, 0, 127, 64, 0, 0}, {0}},
    {{"AMOUNT", F_PCT, 0, 127, 64, 0, 0}, {0}, {0}},
};
static const param_desc_t *xdesc(const track_t *t, uint32_t k)
{
    if (k >= NX)
        return &XFREE_D;
    if (t && XV(t, X_CYSYNC) && (k == X_CYRISE || k == X_CYFALL))
        return &XTP_SYNC[k - X_CYRISE];
    if (t && ((k >= X_O1P1 && k <= X_O1P3) || (k >= X_O2P1 && k <= X_O2P3))) {
        uint32_t o2 = k >= X_O2P1, m = (uint32_t)clamp(XV(t, o2 ? X_O2MODEL : X_O1MODEL), 0, 7), i = k - (o2 ? X_O2P1 : X_O1P1);
        if (LPD[m][i].label)
            return &LPD[m][i];
    }
    return &XTP[k];
}
static const param_desc_t *tw_desc(const track_t *t, uint32_t id)
{
    int comb = t->p[P_TWTYPE] == TT_COMB;
    if (id == P_TW_CUTOFF)
        return comb ? &TWD_TUNE : XV(t, X_LINK) ? &TWD_OFFSET : &TWD_CUTOFF;
    return comb ? &TWD_FDBK : &TWD_RES;
}
static void ext_defaults(track_t *t)
{
    uint32_t k;
    for (k = 0; k < NX; k++)
        XV(t, k) = XTP[k].def;
}

static const param_desc_t GP[G_COUNT + 7u] = {
    [G_BPM] = PD("TEMPO", F_BPM, 40, 240, 120),
    [G_SWING] = PD("SWG", F_PCT, 50, 75, 50),
    [G_CLOCK] = PE("CLK", N_CLOCK, CLK_AUTO),
    [G_TUNE] = PD("TUNE", F_TUNEHZ, TUNE_MIN, TUNE_MAX, TUNE_DEF),
    [G_DTIME] = PE("TIME", N_DIV, 1),
    [G_DFDBK] = PD("FDBK", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("COLR", F_PCT, 0, 127, 70),
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 90),
    [G_RDAMP] = PD("DAMP", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("CRT", F_LFOHZ, 0, 127, 49),
    [G_CDEPTH] = PD("CDP", F_PCT, 0, 127, 84),
    [G_DMRATE] = PD("MRATE", F_LFOHZ, 0, 80, 44),
    [G_DMDEP] = PD("MDEPTH", F_PCT, 0, 100, 0),
    [G_ROUTE] = PE("ROUT", N_ROUTE, 0),
    [G_DMODE] = PE("MODE", N_DMODE, DMD_DIGITAL),
    [G_FREE16] = PFREE,
    [G_SHMOD] = PD("MOD", F_PCT, 0, 100, 0),
    [G_FREE18] = PFREE,
    [G_FREE19] = PFREE,
    [G_FREE20] = PFREE,
    [G_RLOCUT] = PD("LOCUT", F_LOCUT, 0, 127, 75),
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    [G_RTYPE] = PE("TYPE", N_RTYPE, 2),
    [G_PINGSPREAD] = PD("SPREAD", F_PCT, 0, 100, 100),
    [G_SHPITCH] = PE("PITCH", N_SHP, SHP_UP),
    [G_CHS] = PE("HISS", N_ONOFF, 1),
    [G_WD] = PD("WIDTH", F_PCT, 0, 200, WD_DEF),
    [G_BM] = PD("BMONO", F_BMONO, 0, BM_N, BM_DEF),
};

static uint32_t dly_mode_ui(void)
{
    return song.g[G_DMODE] >= DMD_PING ? (uint32_t)DMD_PING : (uint32_t)DMD_DIGITAL;
}
static uint32_t dly_modes_here(void) { return 1; }
static const param_desc_t *glob_desc(uint32_t id)
{
    return &GP[id];
}
static const char *dly_mode_why(uint32_t id)
{
    if (id == G_PINGSPREAD && dly_mode_ui() == DMD_DIGITAL)
        return N_DMODE[DMD_DIGITAL];
    return 0;
}

static const char *dly_mode_full(void)
{
    return N_DMODE_FULL[dly_mode_ui()];
}

static uint32_t atgt_bits(const track_t *t)
{
    uint32_t v = (uint32_t)t->p[P_ATGT];
    if (!arp_mode(t) || !v || v > 5u)
        return 0;
    return 1u << (v - 1u);
}

static const param_desc_t RSV_D = {"-", F_INT, -64, 127, 0, 0, 0};
static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if (id >= P_COUNT)
        return id >= XW_BASE ? xdesc(t, id - XW_BASE) : &XFREE_D;
    if (id == P_TW_CUTOFF || id == P_TW_RES)
        return tw_desc(t, id);
    if (id >= P_E0 && id <= P_E7)
        return &RSV_D;
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    if (t->p[P_ESYNC] && (id == P_FE_ATK || id == P_FE_DEC || id == P_FE_REL))
        return &ESYNC_DESC[id == P_FE_ATK ? 3 : id == P_FE_DEC ? 4 : 5];
    return &TP[id];
}

static const param_desc_t *param_desc_of(uint32_t id)
{
    return id >= XW_BASE ? xdesc(0, id - XW_BASE) : id >= P_COUNT ? &XFREE_D : id >= P_E0 ? &RSV_D : &TP[id];
}

static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    if (d == &GP[G_RTYPE])
        return (int32_t)rtype_run(v);
    return clamp(v, d->min, d->max);
}

static int enum_skip(const param_desc_t *d, int32_t v)
{
    return d == &GP[G_RTYPE] && v >= 1 && v <= 4 && v != 2;
}
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

static const uint8_t DIV_ORDER[17] = {9, 8, 7, 13, 6, 14, 11, 0, 15, 10, 1, 16, 4, 2, 5, 3, 12};
static const uint8_t LSYNC_ORDER[18] = {0, 1, 2, 3, 14, 4, 15, 12, 5, 16, 11, 6, 17, 7, 8, 9, 10, 13};
static const uint8_t MSRC_ORDER[19] = {0, 2, 11, 14, 1, 12, 3, 4, 5, 6, 7, 8, 9, 10, 13, 15, 16, 17, 18};    
static const uint8_t MDST_ORDER[67] = {0,
                                       1, 11, 26, 27, 28, 29, 64,
                                       2, 38, 46, 51, 52, 53, 30, 56, 63, 31, 62, 54, 37, 39, 40, 41, 66,
                                       4, 23, 5, 57, 58, 61, 6, 7, 59, 60, 8, 9, 65,
                                       3, 18, 19, 55, 24, 25, 12, 13, 14, 15, 16, 17,
                                       47, 48, 49, 50,
                                       32, 33, 34, 35, 36,
                                       10, 20, 21, 22,
                                       43, 44, 45, 42};
_Static_assert(sizeof MDST_ORDER == NELEM(N_MDST) && sizeof MSRC_ORDER == NELEM(N_MSRC), "the matrix lists' knob order: every value once");
static const uint8_t MDST_GRP[67] = {
    0, 1, 2, 4, 3, 3, 3, 3, 3, 3,
    7, 1,
    4, 4, 4, 4, 4, 4, 4, 4,
    7, 7, 7, 3,
    4, 4, 1, 1, 1, 1, 2, 2,
    6, 6, 6, 6, 6, 2,
    2, 2, 2, 2, 8, 8, 8, 8,
    2,
    5, 5, 5, 5,
    2, 2, 2, 2,
    4, 2,
    3, 3, 3, 3, 3, 2, 2,
    1, 3,
    2};
static const char *const MDST_GRPNAME[9] = {"", "PITCH", "FILTER", "AMP", "ENGINE", "AMP ENV", "FILTER ENV", "LFO", "EFFECTS"};
static const uint8_t MDST_GRP_STRIP[8] = {0, 0, 0, 0, 0, 1, 1, 0};
static const uint8_t AMODE_ORDER[16] = {0, 15, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
static const uint8_t CLK_ORDER[4] = {CLK_AUTO, 0, 1, 2};
static const uint8_t *enum_order(const param_desc_t *d)
{
    return d->names == N_DIV ? DIV_ORDER : d->names == N_LSYNC ? LSYNC_ORDER
           : d->names == N_AMODE ? AMODE_ORDER : d->names == N_CLOCK ? CLK_ORDER : d->names == N_MSRC ? MSRC_ORDER : d->names == N_MDST ? MDST_ORDER : 0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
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
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (o)
        return o[clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min)] + d->min;
    if (d->names == ESYNC_NAMES) {
        int32_t k = clamp((int32_t)esync_idx(v) + steps, 0, ESYNC_N - 1);
        return (k * 128 + ESYNC_N - 1) / ESYNC_N;
    }
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

static uint8_t fmt_named;

static const char *val_shown(const param_desc_t *d, const char *n);
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    if (d == &GP[G_BPM] && clock_src()) {
        str_cpy(val, "EXT", 6);
        fmt_named = 1;
        return;
    }
    switch (d->fmt) {
    case F_PCT:
        fmt_int(val, d->max == 100 || d->max == 200 || d->max == 75 ? v : (v * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_SAWS:
        fmt_int(val, 1 + (v * 6 + 63) / 127);
        break;
    case F_SYRAT:
        fmt_fix(val, 10 + (v * 70 + 63) / 127, 1);
        break;
    case F_FMRAT:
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
    case F_PAN:
    case F_BUS:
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
    case F_SBUS:
        if (v <= -64 || !v || v >= 63) {
            str_cpy(val, v <= -64 ? "A" : v ? "C" : "B", PV_LEN);
        } else {
            int32_t o = v < 0 ? -v * 100 / 64 : v * 100 / 63, n = 100 - o;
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
    case F_BIPCT:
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
            if (val[0] == '.' || (val[0] == '-' && val[1] == '.')) {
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
    case F_FILT:
        v = 40 + 396 * clamp(v, 0, UF_STEPS);
        v = CUTOFF_HZ[v >> 8] + (v < (127 << 8) ? ((CUTOFF_HZ[(v >> 8) + 1] - CUTOFF_HZ[v >> 8]) * (v & 255)) >> 8 : 0);
        if (v < 1000) {
            fmt_int(val, v);
            *unit = "Hz";
        } else {
            fmt_fix(val, v / 100, 1);
            *unit = "kHz";
        }
        break;
    case F_DSEMI:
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
    case F_KTRK:
        fmt_int(val, (v * 100 + (v > 0 ? 31 : v < 0 ? -31 : 0)) / 63);
        if (v > 0) {
            char t[8];
            fmt_int(t, (v * 100 + 31) / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_FMODE:
        str_cpy(val, v <= 0 ? "LP" : v < 64 ? "LP>BP" : v == 64 ? "BP" : v < UF_HP ? "BP>HP" : "HP", 6);
        break;
    case F_LOCUT:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            if (LOCUT_HZ[v & 127] < 1000u) {
                fmt_int(val, LOCUT_HZ[v & 127]);
                *unit = "Hz";
            } else {
                fmt_fix(val, (int32_t)((LOCUT_HZ[v & 127] + 50u) / 100u), 1);
                *unit = "kHz";
            }
        }
        break;
    case F_TUNEHZ:
        fmt_fix(val, v >= TUNE_MIN && v <= TUNE_MAX ? v : TUNE_DEF, 1);
        *unit = "Hz";
        break;
    case F_BMONO:
        if (v <= 0 || v > (int32_t)BM_N) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_int(val, BM_HZ[v - 1]);
            *unit = "Hz";
        }
        break;
    default:
        if (d->names) {
            uint32_t k = 0;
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

enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_STEP, SC_TRK,
       SC_MORPH,
       SC_TEST,
       SC_SCALE,
       SC_MIDI,
       SC_MODS,
       SC_FXSUM,
       SC_GMIX };         
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_USER  , GR_TRK,
       GR_SLCR  , GR_MOD, GR_PATS, GR_TOOLS, GR_CHORD, GR_SLICES  , GR_EVENTS,
       GR_INS,
       GR_MORPH, GR_MORPHSET,
       GR_GLO, GR_MIDI, GR_MLEARN,
       GR_TEST,
       GR_TEMPO,
       GR_MODS,
       GR_MSTG,
       GR_FXSUM,
       GR_EQ,
       GR_FILT,
       GR_SUB,
       GR_CYCLE,
       GR_SEQHELP,                    
       GR_OSC,
       GR_SMIX,
       GR_MACRO };

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];
} page_t;

#define TEMPO_TAP_SLOT 2u

#define MASTER_PAGE_TITLE "MIXER: FILTER + STEREO"
static const page_t PAGES[] = {
    {"AMP ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"AMP ENV DEST", FAM_ENV, SC_TRACK, GR_ADSR, {P_ED_PIT, P_ED_TIMBRE, XW_BASE + X_EDBDRV, P_ESYNC}},    
    {"FILTER ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_FE_ATK, P_FE_DEC, P_FE_SUS, P_FE_REL}},
    {"FILTER ENV DEST", FAM_ENV, SC_TRACK, GR_ADSR, {P_FE_FLT, XW_BASE + X_TW_FE, XW_BASE + X_FE_PIT, P_FE_TIMBRE}},       
    {"LFO 1", FAM_LFO, SC_TRACK, GR_LFO, {P_LWAVE, P_LRATE, P_LSYNC, P_LFADE}},
    {"LFO 1 TRIG", FAM_LFO, SC_TRACK, GR_LFO, {P_LTRIG, P_LPHASE, P_LPOL, XW_BASE + X_LFO1LVL}},
    {"LFO 1 DEST", FAM_LFO, SC_TRACK, GR_LFO, {P_LD_PIT, P_LD_FLT, P_LD_TIMBRE, P_LD_AMP}},
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_L2WAVE, P_L2RATE, P_L2SYNC, P_L2FADE}},
    {"LFO 2 TRIG", FAM_LFO, SC_TRACK, GR_LFO, {P_L2TRIG, P_L2PHASE, P_L2POL, XW_BASE + X_LFO2LVL}},
    {"LFO 2 DEST", FAM_LFO, SC_TRACK, GR_LFO, {XW_BASE + X_TW_LFO2, XW_BASE + X_L2_TW_RES, XW_BASE + X_L2_MF_PAN, XW_BASE + X_L2_BLEND}},    
    {"MATRIX", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},
    {"SENDS", FAM_FX, SC_FXSUM, GR_FXSUM, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_CHOR, P_DLY, P_REV, 0xFF}},
    {"SCALE", FAM_SCL, SC_SCALE, GR_SCALE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, XW_BASE + X_STRUM, 0xFF}},
    {"OSC 1", FAM_EDIT, SC_TRACK, GR_OSC, {XW_BASE + X_O1MODEL, XW_BASE + X_O1P1, XW_BASE + X_O1P2, XW_BASE + X_O1P3}},
    {"OSC 2", FAM_EDIT, SC_TRACK, GR_OSC, {XW_BASE + X_O2MODEL, XW_BASE + X_O2P1, XW_BASE + X_O2P2, XW_BASE + X_O2P3}},
    {"TUNING", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_O1COARSE, XW_BASE + X_O1FINE, XW_BASE + X_O2COARSE, XW_BASE + X_O2FINE}},
    {"SUB + NOISE", FAM_EDIT, SC_TRACK, GR_SUB, {XW_BASE + X_SUBWAVE, XW_BASE + X_SUBOCT, XW_BASE + X_NZTYPE, 0xFF}},
    {"MULTI FILTER 1/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_MF_CUTOFF, P_MF_RES, P_MF_MODE, P_MF_SLOPE}},
    {"MULTI FILTER 2/2", FAM_EDIT, SC_TRACK, GR_FILT, {P_KTRK, P_FE_FLT, P_LD_FLT, XW_BASE + X_MF_PAN}},       
    {"TWIN FILTER", FAM_EDIT, SC_TRACK, GR_FILT, {P_TWTYPE, XW_BASE + X_LINK, P_TW_CUTOFF, P_TW_RES}},
    {"TWIN CUTOFF MOD", FAM_EDIT, SC_TRACK, GR_FILT, {XW_BASE + X_TW_KTRK, XW_BASE + X_TW_FE, XW_BASE + X_TW_LFO1, XW_BASE + X_TW_LFO2}},
    {"DIRT A", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_DATYPE, P_DA_DRIVE, XW_BASE + X_DALVL, XW_BASE + X_DAPAN}},       
    {"DIRT B", FAM_EDIT, SC_TRACK, GR_NONE, {XW_BASE + X_DBTYPE, XW_BASE + X_DBDRV, XW_BASE + X_DBLVL, XW_BASE + X_DBPAN}},
    {"ROUTING", FAM_GLO, SC_TRACK, GR_FILT, {XW_BASE + X_ROUTE, P_BLEND, P_DRIFT, P_WARMTH}},
    {"MIXER: OSC 1", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_O1LVL, XW_BASE + X_O1PAN, XW_BASE + X_O1BUS, 0xFF}},
    {"MIXER: OSC 2", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_O2LVL, XW_BASE + X_O2PAN, XW_BASE + X_O2BUS, 0xFF}},
    {"MIXER: SUB OSC", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_SUBLVL, XW_BASE + X_SUBPAN, XW_BASE + X_SUBBUS, 0xFF}},
    {"MIXER: NOISE", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_NZLVL, XW_BASE + X_NZPAN, XW_BASE + X_NZBUS, 0xFF}},
    {"MIXER: RING", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_RGLVL, XW_BASE + X_RGPAN, XW_BASE + X_RGBUS, 0xFF}},
    {"MIXER: DIRT A", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_DALVL, XW_BASE + X_DAPAN, P_DADRY, 0xFF}},
    {"MIXER: DIRT B", FAM_GLO, SC_TRACK, GR_SMIX, {XW_BASE + X_DBLVL, XW_BASE + X_DBPAN, P_DBDRY, 0xFF}},    
    {MASTER_PAGE_TITLE, FAM_GLO, SC_GLOBAL, GR_NONE, {GP_TPAN + 0u, GP_TPAN + 1u, G_WD, G_BM}},
    {"VOICE 1/2", FAM_GLO, SC_TRACK, GR_NONE, {P_VOICE, P_PRIO, P_DETUNE, P_TRANS}},
    {"VOICE 2/2", FAM_GLO, SC_TRACK, GR_NONE, {P_GLMODE, P_GLIDE, P_PATCH_LEVEL, P_BGUARD}},    
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, G_CHS, GP_MIX + 0u}},
    {"DELAY 1/2", FAM_FX, SC_GLOBAL, GR_NONE, {G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR}},
    {"DELAY 2/2", FAM_FX, SC_GLOBAL, GR_NONE, {G_PINGSPREAD, G_DMRATE, G_DMDEP, GP_MIX + 1u}},
    {"REVERB 1/2", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RLOCUT}},
    {"REVERB 2/2", FAM_FX, SC_GLOBAL, GR_NONE, {GP_MIX + 2u, 0xFF, 0xFF, 0xFF}},    
    {"MODULES", FAM_GLO, SC_MODS, GR_MODS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MIDI", FAM_GLO, SC_MIDI, GR_MIDI, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MIDI LEARN", FAM_GLO, SC_MIDI, GR_MLEARN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PATCHES", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PATTERNS", FAM_SAVE, SC_GLOBAL, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
    {"ARP 1/3", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, P_AHOLD, P_AORDER, P_AOCT}},
    {"ARP 2/3", FAM_ARP, SC_TRACK, GR_ARP, {P_ARATE, P_AGATE, P_APROB, 0xFF}},       
    {"ARP 3/3", FAM_ARP, SC_TRACK, GR_NONE, {P_ATGT, P_SDIR, 0xFF, 0xFF}},
    {"SEQUENCER", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
    {"TEMPO", FAM_SEQ, SC_GLOBAL, GR_TEMPO, {G_CLOCK, G_BPM, 0xFF, G_SWING}},
    {"SEQUENCER HELP", FAM_SEQ, SC_TRACK, GR_SEQHELP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PARAMETER LOCKS", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MORPH", FAM_TRK, SC_MORPH, GR_MORPH, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MORPH SET", FAM_TRK, SC_MORPH, GR_MORPHSET, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CYCLE ENV 1/2", FAM_ENV, SC_TRACK, GR_CYCLE, {XW_BASE + X_CYMODE, XW_BASE + X_CYSYNC, XW_BASE + X_CYRISE, XW_BASE + X_CYFALL}},
    {"CYCLE ENV 2/2", FAM_ENV, SC_TRACK, GR_CYCLE, {XW_BASE + X_CYCURVE, XW_BASE + X_CY_TW_CUTOFF, XW_BASE + X_CYPAN, XW_BASE + X_CYPIT}},
    {"MATRIX", FAM_ENV, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},
    {"MACRO", FAM_TRK, SC_MORPH, GR_MACRO, {0xFF, 0xFF, 0xFF, 0xFF}},
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
#if LRRY_TEST_MODE
static const page_t TEST_PAGE = {"TEST", FAM_GLO, SC_TEST, GR_TEST, {0xFF, 0xFF, 0xFF, 0xFF}};
#endif
static const page_t MLEARN_PAGE = {"MIDI LEARN", FAM_GLO, SC_MIDI, GR_MLEARN, {0xFF, 0xFF, 0xFF, 0xFF}};
static int page_global(const page_t *pg)
{
    return pg->scope == SC_SCALE || (pg->fam == FAM_GLO && pg->scope != SC_TEST);
}
static uint8_t mod_ui_slot;
static uint8_t mod_ui_top;
static uint32_t mod_page_base(const page_t *pg)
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

static const uint8_t FXSUM_ID[3] = {P_CHOR, P_DLY, P_REV};
static const uint8_t FXSUM_TO[3] = {G_CRATE, G_DMODE, G_RTYPE};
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

static uint32_t pg_id(const page_t *pg, uint32_t slot)
{
    return pg->id[slot & 3u];
}
static const param_desc_t DST_TCUT = {"TCUT", F_BIPCT, -64, 63, 0, 0, 0};
static const param_desc_t DST_O1PAN = {"O1PAN", F_BIPCT, -64, 63, 0, 0, 0};
static const param_desc_t KT_FLT[3] = {{"FILTER ENV", F_BIPCT, -64, 63, 0, 0, 0}, {"LFO 1", F_BIPCT, -64, 63, 0, 0, 0}, {"LFO 2", F_BIPCT, -64, 63, 0, 0, 0}};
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
    if (pg->scope == SC_GLOBAL && id >= GP_MIX && id < GP_MIX + 3u) {
        *valp = &TSEL->p[P_CHOR + id - GP_MIX];
        return track_desc(TSEL, P_CHOR + id - GP_MIX);
    }
    if (pg->scope == SC_GLOBAL && id >= GP_TPAN && id < GP_TPAN + 2u) {
        *valp = &XV(TSEL, id == GP_TPAN ? X_MF_PAN : X_TW_PAN);
        return track_desc(TSEL, XW_BASE + (id == GP_TPAN ? X_MF_PAN : X_TW_PAN));
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = id == G_CHS ? &song.chs : id == G_BM ? &song.bm : id >= G_WD ? &song.ms[0] : &song.g[id];
        return glob_desc(id);
    }
    if (pg->graph == GR_MOD)
        id = MSLOT_TAB[mod_ui_slot % NMSLOT][(id - P_M1SRC) % 3u];
    *valp = &TSEL->p[id];
    if (pg->scope == SC_TRACK && pg->id[0] == P_KTRK && (id == P_FE_FLT || id == P_LD_FLT || id == P_L2FLT))
        return &KT_FLT[id == P_L2FLT ? 2u : id == P_LD_FLT ? 1u : 0u];
    if (id == XW_BASE + X_TW_LFO2 && pg->id[0] == XW_BASE + X_TW_LFO2)
        return &DST_TCUT;
    if (id == XW_BASE + X_TW_FE && pg->id[0] == P_FE_FLT)
        return &DST_TCUT;
    if (id == XW_BASE + X_CYPAN)
        return &DST_O1PAN;
    return track_desc(TSEL, id);
}

static const char *const LBL_SHOWN[][2] = {
    {"ATK", "ATTACK"}, {"DEC", "DECAY"}, {"SUS", "SUSTAIN"}, {"REL", "RELEASE"},
    {"FEATK", "ATTACK"}, {"FEDEC", "DECAY"}, {"FESUS", "SUSTAIN"}, {"FEREL", "RELEASE"},
    {"PIT", "PITCH"}, {"FLT", "MULTI\nCUTOFF"}, {"ESYNC", "SYNC"},
    {"DBDRV", "DIRT B\nDRIVE"}, {"FBLND", "ROUTING\nBLEND"}, {"DADRV", "DIRT A\nDRIVE"}, {"MRES", "MULTI\nRES"}, {"TCUT", "TWIN\nCUTOFF"}, {"O1PAN", "OSC 1\nPAN"}, {"TRES", "TWIN\nRES"}, {"MFPAN", "MULTI FILTER\nPAN"},
    {"PHS", "PHASE"}, {"PHS2", "PHASE"}, {"RATE2", "RATE"}, {"WAVE2", "WAVE"}, {"FADE2", "FADE"}, {"SYNC2", "SYNC"},
    {"TRIG", "TRIGGER"}, {"TRIG2", "TRIGGER"}, {"POL", "POLARITY"}, {"POL2", "POLARITY"},
    {"SAT", "SATURATION"}, {"CHO", "MIX"}, {"DLY", "MIX"}, {"REV", "MIX"},
    {"SRC", "SOURCE"},
    {"VOIC", "VOICING"}, {"TRN", "TRANSPOSE"}, {"TRGT", "TARGET"}, {"DIR", "DIRECTION"}, {"ORD", "ORDER"},
    {"KTRK", "KEY TRACK"},
    {"TWKTRK", "KEY TRACK"}, {"FENV", "FILTER ENV\nDEPTH"}, {"LFO1", "LFO 1\nDEPTH"}, {"LFO2", "LFO 2\nDEPTH"},
    {"CUT", "CUTOFF"}, {"VCE", "MODE"}, {"PRIO", "PRIORITY"}, {"GLMOD", "GLIDE MODE"}, {"GLD", "GLIDE"}, {"SPRD", "SPREAD"},
    {"DTUNE", "DETUNE"},
    {"SWG", "SWING"}, {"CLK", "CLOCK"}, {"COLR", "COLOR"}, {"CRT", "RATE"}, {"CDP", "DEPTH"},
    {"MRATE", "MOD RATE"}, {"MDEPTH", "MOD DEPTH"}, {"LOCUT", "LOW CUT"}, {"CLRSQ", "CLEAR"},
    {"LVL", "LEVEL"}, {"LEN", "LENGTH"}, {"DIV", "DIVISION"},
    {"NOIS", "NOISE"},
    {"ENV", "SHAPING\nENV"},
    {"VIB", "VIBRATO"},
    {"RAND", "RANDOM\nVOWEL"},
    {"CHRD", "CHORD"},
    {"QNTZ", "QUANTIZE"}, {"ARP", "ARPEGGIO"}, {"PERC", "PERCUSSION"}, {"CLICK", "KEY\nCLICK"},     {"DAMP", "DAMPING"}, {"HARM", "HARMONICS"},
    {"ROUT", "ROUTING"},
    
};
static const char *const VAL_SHOWN[][3] = {
    {"POL", "BI", "BIPOLAR"}, {"POL", "UNI", "UNIPOLAR"}, {"POL2", "BI", "BIPOLAR"}, {"POL2", "UNI", "UNIPOLAR"},
    {"VCE", "LEG", "LEGATO"}, {"VCE", "UNI", "UNISON"},
    {"TRIG", "NOTE", "FIRST\nNOTE"}, {"TRIG2", "NOTE", "FIRST\nNOTE"},
    {"MODE", "DN", "DOWN"}, {"MODE", "UPDN", "UP AND DOWN"}, {"MODE", "RND", "RANDOM"}, {"MODE", "DNUP", "DOWN AND UP"}, {"MODE", "CONV", "CONVERGE"},
    {"MODE", "DIVG", "DIVERGE"}, {"MODE", "SEQ", "SEQUENCE"},
    {"MODE", "DIGI", "DIGITAL"}, {"MODE", "PING", "PING-PONG"}, {"MODE", "RAND", "RANDOM"}, {"MODE", "OCT+", "OCTAVE UP"},
    {"MODEL", "TRI", "TRIANGLE"}, {"MODEL", "SUPER", "SUPERSAW"},
    {"ROUTE", "PARALLEL", "PARALLEL"},
    {"CURVE", "LIN", "LINEAR"}, {"CURVE", "EXP", "EXPONENTIAL"},
    {"CLK", "INT", "INTERNAL"}, {"ROUT", "OWN CH", "OWN CHANNEL"}, {"ROUT", "SELECTED", "ANY CHANNEL"},
    {"TYPE", "SHIM", "SHIMMER"}, {"TYPE", "RESO", "RESONATOR"},
    {"VOIC", "INV1", "INVERSION 1"}, {"VOIC", "INV2", "INVERSION 2"},
    {"TABLE", "SAWSQ", "SQUARE\nSAW"}, {"TABLE", "HARM", "HARMONICS"}, {"TABLE", "ODD", "SQR\nSWEEP"}, {"TABLE", "RESO", "FILTER\nSWEEP"}, {"TABLE", "DIGI", "FM"},
    {"TABLE", "HOOVR", "HOOVER"}, {"TABLE", "WOBBL", "WOBBLE"}, {"TABLE", "USR1", "USER 1"}, {"TABLE", "USR2", "USER 2"}, {"TABLE", "USR3", "USER 3"},
    {"SCALE", "CHR", "CHROMATIC"}, {"SCALE", "MAJ", "MAJOR"}, {"SCALE", "MIN", "MINOR"}, {"SCALE", "DOR", "DORIAN"}, {"SCALE", "MIX", "MIXOLYDIAN"},
    {"SCALE", "PEN", "MAJOR\nPENTATONIC"}, {"SCALE", "MPEN", "MINOR\nPENTATONIC"}, {"SCALE", "HARM", "HARMONIC\nMINOR"}, {"SCALE", "PHRY", "PHRYGIAN"},
    {"SCALE", "LYD", "LYDIAN"}, {"SCALE", "LOC", "LOCRIAN"}, {"SCALE", "MEL", "MELODIC\nMINOR"}, {"SCALE", "WHOLE", "WHOLE\nTONE"},
    {"SCALE", "DIMHW", "DIMINISHED\nHALF-WHOLE"}, {"SCALE", "DIMWH", "DIMINISHED\nWHOLE-HALF"},
    {"CHRD", "DIA3", "DIATONIC\n3"}, {"CHRD", "DIA7", "DIATONIC\n7TH"}, {"CHRD", "MAJ", "MAJOR"}, {"CHRD", "MIN", "MINOR"}, {"CHRD", "DOM7", "DOMINANT\n7TH"},
    {"CHRD", "MAJ7", "MAJOR\n7TH"}, {"CHRD", "MIN7", "MINOR\n7TH"}, {"CHRD", "SUS4", "SUSPENDED\n4TH"}, {"CHRD", "POW", "POWER\nCHORD"}, {"VOIC", "+OCT", "BASS\nNOTE"},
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
static const char *mod_timbre_name(const track_t *t);
static const char *desc_shown(const param_desc_t *d)
{
    static const struct { uint8_t id; const char *name; } TS[] = {
        {P_PATCH_LEVEL, "PATCH\nLEVEL"}, {P_APROB, "CHANCE"}, {P_CHRD, "TYPE"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(TS); i++)
        if (d == &TP[TS[i].id])
            return TS[i].name;
    if (d == &GP[G_SHMOD])
        return "DRIFT";
    if (d == &GP[G_BM])
        return "BASS\nMONO";
    if (d->label && str_eq(d->label, "TIMBRE"))
        return mod_timbre_name(TSEL);
    if (d == &KT_FLT[0])
        return "FILTER ENV\nDEPTH";
    if (d == &KT_FLT[1])
        return "LFO 1\nDEPTH";
    if (d == &KT_FLT[2])
        return "LFO 2\nDEPTH";
    return label_shown(d->label);
}
static void desc_said(const param_desc_t *d, char *b, uint32_t n)
{
    uint32_t i;
    str_cpy(b, d && d->label ? desc_shown(d) : "", n);
    for (i = 0; b[i]; i++)
        if (b[i] == '\n')
            b[i] = ' ';
}
static const char *title_shown(const char *t)
{
    static const char *const TT[][2] = {
        {"FLT", "FILTER"}, {"OP TUNE", "OPERATOR TUNE"}, {"OP ENV", "OPERATOR ENV"}, {"OP MODE", "OPERATOR MODE"},
        {"PHS", "OSC"}, {"MOTN", "MOTION"}, {"VOWL", "SPEECH"}, {"BARS", "DRAWBARS"}, {"EXCT", "EXCITER"}, {"SRC", "SOURCE"}, {"MOVE", "MOTION"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(TT); i++)
        if (str_eq(t, TT[i][0]))
            return TT[i][1];
    return t;
}
