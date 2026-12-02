/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Icons: 4-bit alpha cells of the Fukiai icon font (MIT), Huffman-coded (cv_alpha_hc), 12 px (parameters, lists) and 16 px
 * (header, dialogs, menu): web/fukiai.ttf -> build/gen/ui_icons.h
 * (tools/gen_aa_icons.py; names from assets/icons.json). Which icon a parameter gets is decided
 * here, by its label. LRRY_ICONS=0 turns the parameter icons off (labels get their full width back). */
#include "ui_icons.h"
#ifndef LRRY_ICONS
#define LRRY_ICONS 1
#endif
#define ICON_CELL 12

/* track k's indicator (1.0.2): not an icon of the font (its numerals alias at 12 to 16 px) but the digit 1..4 in
 * Inter Tight on a cushion, a rounded square in the keycap's language, drawn by cv_icon_on: the cushion in the
 * icon's ink (the selected track's: the accent), the digit in what lies under it; rounded, as the
 * keycaps are. (filled: kept for the callers; every cushion is filled) */
#define ICON_TRK 0xF0u                                /* + k (above ICON_COUNT, below ICON_AUTO) */
static uint32_t trk_icon(uint32_t k, int filled) { (void)filled; return ICON_TRK + 0u; }
static int32_t cv_trk_r(int32_t x, int32_t y, uint32_t size, uint32_t k, uint16_t fill, uint16_t under, uint32_t ring)
{
    const aafont_t *f = size > 16u ? &AF_M : &AF_S;
    char s[2] = {(char)('1' + k), 0};
    const aag_t *g = &f->g[glyph(f, (uint8_t)s[0])];
    int32_t in = size > 16u ? 2 : 0, w = (int32_t)size - 2 * in;
    int32_t nud = k == 0u ? 1 : 0;   /* the 1's ink centred looks right of centre (its flag): nudged left 1 px (2 looked left) */
    cv_rrect(x + in, y + in, w, w, -(w / 4), fill, under);
    if (ring)
        cv_rrect(x + in + 2, y + in + 2, w - 4, w - 4, -((w - 4) / 4), under, fill);
    GFX_HOOK_ALIGN(x + in - nud, y + in, x + in + w - nud, y + in + w, AL_HV, "track cushion digit");   /* (the 1: measured against its nudge) */
    if (ring)
        cv_text_on(x + in + (w - g->bw) / 2 - g->bx - nud, y + in + (w - g->bh) / 2 - g->by, f, s, fill, under);
    else
        cv_text_on(x + in + (w - g->bw) / 2 - g->bx - nud, y + in + (w - g->bh) / 2 - g->by, f, s, under, fill);   /* its ink centred */
    GFX_HOOK_ITEM(x + in, y + in, x + in + w, y + in + w);
    return (int32_t)size;
}
static int32_t cv_trk(int32_t x, int32_t y, uint32_t size, uint32_t k, uint16_t fill, uint16_t under)
{
    return cv_trk_r(x, y, size, k, fill, under, 0u);
}
/* outline); not lit, DIM (faded). Size 16: S digit, 24: M digit on a 20 px cushion */
static int32_t cv_part(int32_t x, int32_t y, uint32_t size, uint32_t k, uint32_t lit, uint16_t under)
{
    return cv_trk_r(x, y, size, k, lit ? T_PTHEME : T_DIM, under, 0u);
}

/* icon id's cell number at *size 12, 16 or 24 px (missing at 16 or 24: its 12 px cell, *size 12), -1: none */
static int32_t icon_cell(uint32_t *size, uint32_t id)
{
    const uint8_t *idx = *size == 24u ? AI24_IDX : *size == 16u ? AI16_IDX : AI12_IDX;
    if (id >= ICON_COUNT)
        return -1;
    if (idx[id] == 0xFFu) {
        if (*size == 12u || AI12_IDX[id] == 0xFFu)
            return -1;
        *size = 12u;
        idx = AI12_IDX;
    }
    return idx[id];
}
/* the ink box of icon id drawn at (0, 0) in a size px cell: b = x0 y0 x1 y1 (past the ink), from the generator's
 * table (tools/gen_aa_icons.py AI*_INK); a cushion: the cushion; nothing: the cell */
static void icon_ink(uint32_t size, uint32_t id, int32_t *b)
{
    uint32_t sz = size, v, i;
    int32_t k = id == ICON_TRK ? -1 : icon_cell(&sz, id), in = id == ICON_TRK && size > 16u ? 2 : 0;
    if (k < 0) {
        b[0] = b[1] = in;
        b[2] = b[3] = (int32_t)size - in;
        return;
    }
    if (sz == 24u) {
        v = AI24_INK[k];                            /* x0 y0 x1 y1: a byte each */
    } else {                                        /* 12 16: a nibble each, x1-1 y1-1: as the 24's */
        v = sz == 16u ? AI16_INK[k] : AI12_INK[k];
        v = ((v & 15u) | (v & 0xF0u) << 4 | (v & 0xF00u) << 8 | (v & 0xF000u) << 12) + 0x01010000u;
    }
    for (i = 0; i < 4u; i++)
        b[i] = (int32_t)(v >> (8u * i) & 255u);
}

/* icon id at size 12, 16 or 24 px (24: the header battery and USB, the FX map; one missing: its 12 px cell),
 * fg on bg; returns its width */
static int32_t cv_icon_on(int32_t x, int32_t y, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t k;
    if (id == ICON_TRK)       /* a part's cushion in MID or THEME: that part's colour (SPEC 5a); DIM, ACCENT, INK stay */
        return cv_trk(x, y, size, id - ICON_TRK, fg == T_MID || fg == T_THEME ? T_PTHEME : fg, bg);
    if ((k = icon_cell(&size, id)) < 0)
        return 0;
    cv_alpha_hc(x, y, size, size, size == 24u ? AI24_DATA + AI24_OFF[k] : size == 16u ? AI16_DATA + AI16_OFF[k] :
                AI12_DATA + AI12_OFF[k], AI_HC, ramp(fg, bg));
    GFX_HOOK_ICON(x, y, size, id);
    GFX_HOOK_TEXT(x, y + cv_oy, x + (int32_t)size, y + cv_oy + (int32_t)size, "icon", 4u);
    return (int32_t)size;
}
/* the same, its ink centred across x .. x + w (w 0: the cell at x) and up and down in y .. y + h (h 0: the cell at y);
 * a pixel left over goes left / up */
static int32_t cv_icon_in(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t b[4];
    icon_ink(size, id, b);
    if (w)
        x += HALF_UP(w - (b[2] - b[0])) - b[0];
    if (h)
        y += HALF_UP(h - (b[3] - b[1])) - b[1];
    return cv_icon_on(x, y, size, id, fg, bg);
}
/* the same, its ink centred on the line cy (between rows cy - 1 and cy: the middle of rows 0 .. 2 cy - 1, the odd row
 * left over going up; header icons: each glyph sits differently in its cell) */
static int32_t cv_icon_mid(int32_t x, int32_t cy, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    GFX_HOOK_ALIGN(0, 0, 0, 2 * cy, AL_V | AL_PASS, "header icon on its middle");
    return cv_icon_in(x, 0, 0, 2 * cy, size, id, fg, bg);
}
#define ICON_X_QUICK ICON_ACCENT          /* L/RRY 0.2.9: the QUICK layers' header mark, a lightning bolt (Fukiai symbol_thunder_f, the ACCENT
                                           * icon's glyph, drawn at 12 px: no new cell, ui_draw.c head_msg) */
#define ICON_NONE 0xFFu                   /* no icon (empty column) */
#define ICON_AUTO 0xFEu                   /* draw_column: look the label up */
#define ICON_GAP 2                        /* px between the icon and the label */

#if LRRY_ICONS
typedef struct {
    const char *label;
    uint8_t icon;
} icon_map_t;

/* label -> icon. Labels shared by several parameters (RATE, WAVE, SET) are
 * told apart by descriptor in param_icon(). Unknown labels get ICON_GENERIC. */
static const icon_map_t ICON_MAP[] = {
    /* track: ENV, LFO, destinations */
    {"LVL", ICON_LEVEL}, {"ATK", ICON_ATTACK}, {"DEC", ICON_DECAY}, {"SUS", ICON_SUSTAIN},
    {"REL", ICON_RELEASE}, {"FLT", ICON_CUTOFF}, {"PIT", ICON_PITCH}, {"SHP", ICON_SHAPE},
    {"FX", ICON_MOD}, {"RATE", ICON_RATE}, {"WAVE", ICON_WAVE}, {"PHS", ICON_PHASE},
    {"FADE", ICON_FADE}, {"AMP", ICON_LEVEL},
    /* arp, scale, pattern */
    {"MODE", ICON_ARP}, {"OCT", ICON_OCTAVE}, {"GATE", ICON_GATE}, {"SWG", ICON_SWING},
    {"PROB", ICON_PROB}, {"HOLD", ICON_HOLD}, {"ORD", ICON_ORDER}, {"ROOT", ICON_PITCH},
    {"SCALE", ICON_SCALE}, {"TRN", ICON_TRANSPOSE}, {"LEN", ICON_LENGTH},
    {"DIV", ICON_DIVISION}, {"VOIC", ICON_OCTAVE},   /* (CHRD: below) */
    /* fx sends, voice */
    {"SAT", ICON_DIST}, {"LOW", ICON_TONE}, {"MID", ICON_TONE}, {"HIGH", ICON_TONE},
    {"PING", ICON_DELAY}, {"CHO", ICON_CHORUS}, {"DLY", ICON_DELAY}, {"REV", ICON_REVERB},
    {"VCE", ICON_VOICE}, {"GLD", ICON_GLIDE}, {"GLMOD", ICON_GLIDE}, {"PRIO", ICON_ORDER},
    {"DTUNE", ICON_DETUNE}, {"PAN", ICON_PAN}, {"MUTE", ICON_MUTE},
    /* global */
    {"TEMPO", ICON_TEMPO}, {"CLK", ICON_TEMPO}, {"TUNE", ICON_TUNE}, {"TIME", ICON_TIME},
    {"FDBK", ICON_FEEDBACK}, {"COLR", ICON_TONE}, {"MIX", ICON_MIX}, {"SIZE", ICON_SIZE},
    {"DAMP", ICON_DAMP}, {"TYPE", ICON_REVERB}, {"CRT", ICON_RATE}, {"CDP", ICON_MOD}, {"MIDI", ICON_MIDI},
    {"SYNC", ICON_TEMPO}, {"ROUT", ICON_MIX}, {"CPU", ICON_CHIP}, {"SLOT", ICON_SAVE},
    {"LOAD", ICON_LOAD}, {"SAVE", ICON_SAVE}, {"CLRSQ", ICON_CLEAR},
    {"INIT", ICON_CLEAR}, {"ERASE", ICON_CLEAR}, {"LEVEL", ICON_LEVEL},
    /* card labels */
    {"NOIS", ICON_NOISE}, {"CUT", ICON_CUTOFF}, {"RES", ICON_RESO},
    {"VIB", ICON_VIBRATO},
    {"ARP", ICON_ARP}, {"BITS", ICON_BITS}, {"WAVE2", ICON_WAVE}, {"ENV", ICON_ENV},
    {"FOLD", ICON_FOLD},
    {"PERC", ICON_DECAY}, {"CLICK", ICON_ATTACK},
    {"SPRD", ICON_NOISE}, {"MODEL", ICON_PHYS}, {"HARM", ICON_RATIO},
    {"CHRD", ICON_SCALE}, {"SNAP", ICON_NOISE},
    {"RAND", ICON_PROB},
    {"SLOT", ICON_LOAD},
    /* fixed columns drawn by ui_draw.c (STEP page, preset browser) */
    {"NOTE", ICON_PITCH}, {"STEP", ICON_STEPS}, {"FLAG", ICON_ACCENT},
    {"KTRK", ICON_KEYTRACK}, {"ENV 2", ICON_ENV}, {"LFO 1", ICON_LFO_WAVE},   /* MULTI FILTER 2/2 (0.2.21) */
};

static uint32_t icon_for_label(const char *l)
{
    uint32_t i;
    if (!l || !l[0] || l[0] == '-')
        return ICON_NONE;
    for (i = 0; i < sizeof(ICON_MAP) / sizeof(ICON_MAP[0]); i++)
        if (str_eq(l, ICON_MAP[i].label))
            return ICON_MAP[i].icon;
    return ICON_GENERIC;
}

/* WAVE / WAVE2 set to a shape: that shape's icon (value names of the oscillator and the LFO) */
static const icon_map_t WAVE_ICON[] = {
    {"SIN", ICON_W_SIN}, {"TRI", ICON_W_TRI}, {"SAW", ICON_W_SAW}, {"SQR", ICON_W_SQR},
    {"PLS", ICON_W_PLS}, {"PWM", ICON_W_PWM}, {"S&H", ICON_W_SH}, {"NOIS", ICON_NOISE},
    {"DOUBLE\nSINE", ICON_W_DSIN}, {"NOISE", ICON_NOISE}, {"SPLS", ICON_W_SPLS}, {"RSAW", ICON_W_RSAW}, {"RTRI", ICON_W_RTRI},
    {"RTRP", ICON_W_RTRP},
    {"SQUARE", ICON_W_SQR}, {"PULSE", ICON_W_PLS}, {"SAW\nPULSE", ICON_W_SPLS}, {"RESONANT\nSAW", ICON_W_RSAW},
    {"RESONANT\nTRIANGLE", ICON_W_RTRI}, {"RESONANT\nTRAPEZOID", ICON_W_RTRP},
};

static uint32_t param_icon(const param_desc_t *d, int32_t v)
{
    uint32_t i;
    if (!d)
        return ICON_NONE;
    if (d->fmt == F_ENUM && d->names && v >= d->min && v <= d->max &&
        (str_eq(d->label, "WAVE") || str_eq(d->label, "WAVE 1") || str_eq(d->label, "WAVE 2") || str_eq(d->label, "WAVE2")))
        for (i = 0; i < sizeof(WAVE_ICON) / sizeof(WAVE_ICON[0]); i++)
            if (str_eq(d->names[v], WAVE_ICON[i].label))
                return WAVE_ICON[i].icon;
    if (d == &TP[P_LWAVE])
        return ICON_LFO_WAVE;                 /* "WAVE" is also the oscillator wave */
    if (d == &TP[P_ARATE])
        return ICON_DIVISION;                 /* the arp's RATE is a note division, not Hz */
    if (d == &TP[P_TWTYPE] || d == &TP[P_FREEC] || d == &TP[P_FREED])
        return ICON_CUTOFF;                   /* the filter TYPE (1.5): "TYPE" is also the reverb's; the multimode filter's MODE, SLOPE (0.2.9) */
    if (d == &TP[P_ESYNC])
        return ICON_TEMPO;                    /* ENV SYNC (1.5): as LFO 2's SYNC */
    return icon_for_label(d->label);
}

/* the MOD page: the icon of a source, of a destination (an oscillator parameter: its own) */
static uint32_t mod_src_icon(int32_t s)
{
    static const uint8_t I[MS_N] = {ICON_MOD, ICON_LFO_WAVE, ICON_ENV, ICON_ACCENT, ICON_KEYTRACK, ICON_PROB,
                                    ICON_MOD, ICON_MIDI, ICON_LEVEL, ICON_W_SH, ICON_GLIDE, [MS_ENV2] = ICON_ENV, [MS_LFO2] = ICON_LFO_WAVE,
                                    [MS_MORPH] = ICON_MIX, [MS_CYCLE] = ICON_ENV, [MS_BREATH] = ICON_MIDI, [MS_FOOT] = ICON_MIDI, [MS_BEND] = ICON_PITCH, [MS_SUS] = ICON_MIDI};
    return I[clamp(s, 0, MS_N - 1)];
}
static uint32_t mod_dst_icon(const track_t *t, int32_t d)   /* (L/RRY phase 51: the pans PAN, the filters and the dirt drives CUTOFF, the levels LEVEL, TIMBRE and the model controls SHAPE, the rest the parameter's own) */
{
    static const uint8_t I[MD_VIB + 1] = {ICON_MOD, ICON_PITCH, ICON_CUTOFF, ICON_SHAPE, ICON_LEVEL, ICON_PAN, ICON_PAN, ICON_PAN, ICON_PAN, ICON_PAN, ICON_RATE, ICON_VIBRATO};
    uint32_t id;
    d = clamp(d, 0, MD_N - 1);
    if (d <= MD_VIB)
        return I[d];
    if (d == MD_DEPTH || d == MD_DEPTH2)
        return ICON_LFO_WAVE;
    if (d == MD_RATE2)
        return ICON_RATE;
    if (d >= MD_O1PAN && d <= MD_SUBPAN)
        return ICON_PAN;
    if (MD_OSCP(d))
        return ICON_SHAPE;
    if ((d >= MD_CUT2 && d <= MD_BLEND) || d == MD_BDRV || d == MD_O1BAL || (d >= MD_O2BAL && d <= MD_RGBAL))   /* (cloud job B) filter 2's values, the dirt drives, the A / B balances */
        return ICON_CUTOFF;
    if (d == MD_SUBLVL || d == MD_O1LVL || d == MD_O2LVL || d == MD_NZLVL || d == MD_RGLVL || d == MD_DALVL || d == MD_DBLVL)
        return ICON_LEVEL;
    id = mod_param((uint32_t)d);                        /* a part's parameter: its own */
    return id ? param_icon(track_desc(t, id), t->p[id]) : ICON_MOD;
}


/* MOTION: the knob and its trace; recording into it (REC armed on the selected track, playing): its REC form */
static uint32_t motion_icon(void) { return rec_on(TSEL) ? ICON_X_MOTION_REC : ICON_X_MOTION; }

/* the icon beside a page's title in the footer (the pages that have one of their own; else ICON_NONE) */
static uint32_t page_icon(const page_t *pg)
{
    switch (pg->graph) {
    case GR_GLO: return ICON_X_MIXER;         /* MIXER (GLO's first page, 0.2.25; HOME's before): vertical faders */
    case GR_PATS: return ICON_X_PATTERN;      /* SAVE > PATTERNS: the pattern loader */
    case GR_EVENTS: return motion_icon();     /* PARAMETER LOCKS */
    default: return ICON_NONE;
    }
}

#else
static uint32_t icon_for_label(const char *l) { (void)l; return ICON_NONE; }
static uint32_t param_icon(const param_desc_t *d, int32_t v) { (void)d; (void)v; return ICON_NONE; }
static uint32_t mod_src_icon(int32_t s) { (void)s; return ICON_NONE; }
static uint32_t mod_dst_icon(const track_t *t, int32_t d) { (void)t; (void)d; return ICON_NONE; }
static uint32_t motion_icon(void) { return ICON_NONE; }
static uint32_t page_icon(const page_t *pg) { (void)pg; return ICON_NONE; }
#endif
