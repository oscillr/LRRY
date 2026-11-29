/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (L/RRY) */
/* The web editor's layout, from the firmware's own tables (through hostsim.c, like descdump.c): the page table PAGES[], the parameter
 * descriptors with every value formatted by param_format (so labels, ranges, value names and units cannot drift), the mode-dependent
 * ones (the INSERT's A B C by TYPE, ENV SYNC), the matrix lists in the shown order and their "why" reasons, and L/RRY's
 * sounds. web/editor/layout.json is this output; the host
 * test (web/editor/test_layout.mjs) compares the file with a fresh run.
 *   build/host/editordump > web/editor/layout.json */
#include "lrry_version.h"
#define main hostsim_main
#include "hostsim.c"
#undef main

static void js_str(const char *s)
{
    putchar('"');
    for (; s && *s; s++) {
        if (*s == '\n') {                           /* L/RRY 1.1: a list name with its card break (DOUBLE\nSINE) is a JSON \n */
            putchar('\\');
            putchar('n');
            continue;
        }
        if (*s == '"' || *s == '\\')
            putchar('\\');
        putchar(*s);
    }
    putchar('"');
}

/* the formatted value tables, one per distinct (fmt, range, names, unit); a descriptor points at its table by index */
#define NSIG 1024
static struct { uint8_t fmt; int16_t min, max; const char *const *names; const char *unit; const param_desc_t *d; } sig[NSIG];
static int nsig;

static int fk_of(const param_desc_t *d)
{
    int i;
    if (d->fmt == F_ENUM || (d->fmt == F_INT && !d->names))
        return -1;
    for (i = 0; i < nsig; i++)
        if (sig[i].fmt == d->fmt && sig[i].min == d->min && sig[i].max == d->max && sig[i].names == d->names && sig[i].unit == d->unit)
            return i;
    sig[nsig].fmt = d->fmt; sig[nsig].min = d->min; sig[nsig].max = d->max; sig[nsig].names = d->names; sig[nsig].unit = d->unit;
    sig[nsig].d = d;
    return nsig++;
}

/* the shown order of an enum's values (what a knob steps), aliases left out */
static void js_order(const param_desc_t *d)
{
    int32_t v = d->def, n, first = 1;
    for (n = 0; n < 128; n++)
        v = param_turn(d, v, -1);
    putchar('[');
    for (n = 0; n < 128; n++) {
        int32_t w = param_turn(d, v, 1);
        printf("%s%d", first ? "" : ",", v);
        first = 0;
        if (w == v)
            break;
        v = w;
    }
    putchar(']');
}

static void js_desc(const param_desc_t *d)
{
    int32_t i;
    printf("{\"label\":");
    js_str(d->label);
    printf(",\"fmt\":%d,\"min\":%d,\"max\":%d,\"def\":%d,\"fk\":%d,\"unit\":", d->fmt, d->min, d->max, d->def, fk_of(d));
    js_str(d->unit ? d->unit : "");
    printf(",\"names\":");
    if (d->fmt == F_ENUM && d->names) {
        putchar('[');
        for (i = 0; i <= d->max - d->min; i++) {
            if (i)
                putchar(',');
            js_str(d->names[i]);
        }
        putchar(']');
        printf(",\"order\":");
        js_order(d);
    } else {
        printf("null,\"order\":null");
    }
    putchar('}');
}

static void js_descs(const param_desc_t *d, uint32_t n)
{
    uint32_t i;
    putchar('[');
    for (i = 0; i < n; i++) {
        if (i)
            printf(",\n  ");
        js_desc(&d[i]);
    }
    putchar(']');
}

static const char *const FAMN[] = {"HOME", "ENV", "LFO", "FX", "SCL", "EDIT", "GLO", "SAVE", "ARP", "SEQ", "TRK"};
static const char *const SCN[] = {"TRACK", "GLOBAL", "STEP", "TRK", "MORPH", "TEST", "SCALE", "MIDI", "MODS", "FXSUM", "GMIX"};   /* (every SC_* of params.c, MODS and FXSUM too: an index past the table read whatever string lay after it) */
static const char *const GRN[] = {"NONE", "ADSR", "LFO", "STEPS", "ARP", "SCALE", "FX", "ROLL", "BROWSE", "USER", "TRK", "SLCR", "MOD", "PATS",
                                  "TOOLS", "CHORD", "SLICES", "EVENTS", "INS", "MORPH", "MORPHSET", "GLO",
                                  "MIDI", "MLEARN", "TEST", "TEMPO", "MODS", "MSTG", "FXSUM", "EQ", "FILT", "SUB", "CYCLE", "SEQHELP", "OSC", "SMIX"};   /* (L/RRY phase 53: OSC, SMIX) */   /* (every GR_* of params.c: MODS was missing, so MODULES' name was whatever string lay after the table; 0.2.25: FXSUM was missing too, then EQ COMP FILT) */
_Static_assert(sizeof GRN / sizeof GRN[0] == GR_SMIX + 1u && sizeof SCN / sizeof SCN[0] == SC_GMIX + 1u, "editordump: a name for every GR_* and SC_* (0.2.25)");

/* (the same typedef as src/gfx.c: the generated build/gen/ui_palettes.h is the one table both read) */
typedef struct { const char *name; uint16_t bg, gbg, surf, gsurf, text, mid, line, gline, raise, graise, rec, c[4], a[2], g, ga; uint8_t hc; } ui_pal_t;   /* (as gfx.c) */
#include "ui_palettes.h"
/* the UI palettes (src/gfx.c UI_PALETTES, RGB565 as "#rrggbb"): the editor takes the unit's COLOR setting (MENU id 0 = the palette index) and maps it to its own colours */
static void js_rgb(uint16_t c)
{
    unsigned r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    printf("\"#%02x%02x%02x\"", (r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
}
static void js_rgbs(const uint16_t *c, int n)
{
    int i;
    putchar('[');
    for (i = 0; i < n; i++) { if (i) putchar(','); js_rgb(c[i]); }
    putchar(']');
}
static void js_palettes(void)
{
    uint32_t i;
    printf("{\"DEFAULT\":%u,\"GREY\":%u,\"BW\":%u,\"DIM_PCT\":%d,\"LIST\":[", (unsigned)UI_DEFAULT_INDEX, (unsigned)UI_GREY_INDEX, (unsigned)UI_BW_INDEX, UI_DIM_PCT);
    for (i = 0; i < UI_NPALETTES; i++) {
        const ui_pal_t *p = &UI_PALETTES[i];
        printf("%s\n {\"name\":", i ? "," : "");
        js_str(p->name);
        printf(",\"bg\":"); js_rgb(p->bg);
        printf(",\"gbg\":"); js_rgb(p->gbg);
        printf(",\"surf\":"); js_rgb(p->surf);
        printf(",\"gsurf\":"); js_rgb(p->gsurf);
        printf(",\"text\":"); js_rgb(p->text);
        printf(",\"mid\":"); js_rgb(p->mid);
        printf(",\"line\":"); js_rgb(p->line);
        printf(",\"gline\":"); js_rgb(p->gline);
        printf(",\"raise\":"); js_rgb(p->raise);
        printf(",\"graise\":"); js_rgb(p->graise);
        printf(",\"rec\":"); js_rgb(p->rec);
        printf(",\"c\":"); js_rgbs(p->c, 4);
        printf(",\"a\":"); js_rgbs(p->a, 2);
        printf(",\"g\":"); js_rgb(p->g);                /* 0.2.24: the GLOBAL colour and its accent (the editor's global column) */
        printf(",\"ga\":"); js_rgb(p->ga);
        printf(",\"hc\":%d}", p->hc);
    }
    printf("]}");
}

int main(void)
{
    uint32_t i, k;
    printf("{\"version\":");
    js_str(LRRY_VERSION_STR);
    printf(",\"P_COUNT\":%d,\"G_COUNT\":%d,\"P_E0\":%d,\"NSTEP\":%d,\"ESYNC_N\":%d,\n", P_COUNT, G_COUNT, P_E0, NSTEP, (int)ESYNC_N);
    printf("\"ID\":{\"P_LEVEL\":%d,\"P_PAN\":%d,\"P_MUTE\":%d,\"P_ESYNC\":%d,\"P_ATK\":%d,\"P_DEC\":%d,\"P_REL\":%d,\"P_E2ATK\":%d,\"P_E2DEC\":%d,\"P_E2REL\":%d,"
           "\"P_ATGT\":%d,\"P_CUT2\":%d,\"P_RES2\":%d,\"P_DRV2\":%d,\"P_TWTYPE\":%d,\"P_BLEND\":%d,\"P_M4SRC\":%d,\"P_LSYNC\":%d,\"P_L2SYNC\":%d,"
           "\"P_M1SRC\":%d,\"P_M5SRC\":%d,\"P_FREEA\":%d,\"P_AMODE\":%d,\"P_SLEN\":%d,\"P_SDIV\":%d,\"P_SSWING\":%d,\"P_SGATE\":%d,\"P_SQNT\":%d,"
           "\"P_TRIM\":%d,\"P_LRATE\":%d,\"P_L2RATE\":%d,\"P_VOICE\":%d,\"P_GLIDE\":%d,\"P_GLMODE\":%d,\"P_SUS\":%d,\"P_E2SUS\":%d,\"P_TRANS\":%d,\"P_KTRK\":%d,\"P_E2FLT\":%d,\"P_LD_FLT\":%d,\"P_ED_FLT\":%d,\"P_L2FLT\":%d,\"P_FREEC\":%d,\"P_ED_SHP\":%d,\"P_LD_SHP\":%d,\"P_E2SHP\":%d,\"P_L2SHP\":%d,"
           "\"G_BPM\":%d,\"G_ROUTE\":%d,\"G_RTYPE\":%d,\"G_DMODE\":%d,\"G_DMDEP\":%d,\"G_DMRATE\":%d,\"G_PINGSPREAD\":%d,\"G_SHPITCH\":%d,\"G_SHMOD\":%d,\"G_BM\":%d,\"G_WD\":%d},\n",
           P_LEVEL, P_PAN, P_MUTE, P_ESYNC, P_ATK, P_DEC, P_REL, P_E2ATK, P_E2DEC, P_E2REL, P_ATGT, P_CUT2, P_RES2, P_DRV2, P_TWTYPE, P_BLEND, P_M4SRC,
           P_LSYNC, P_L2SYNC, P_M1SRC, P_M5SRC, P_FREEA, P_AMODE, P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_SQNT, P_TRIM, P_LRATE, P_L2RATE, P_VOICE, P_GLIDE, P_GLMODE, P_SUS, P_E2SUS, P_TRANS, P_KTRK, P_E2FLT, P_LD_FLT, P_ED_FLT, P_L2FLT, P_FREEC, P_ED_SHP, P_LD_SHP, P_E2SHP, P_L2SHP, G_BPM, G_ROUTE, G_RTYPE, G_DMODE, G_DMDEP, G_DMRATE, G_PINGSPREAD, G_SHPITCH, G_SHMOD, G_BM, G_WD);
    printf("\"FAM\":[");
    for (i = 0; i < NELEM(FAMN); i++) { if (i) putchar(','); js_str(FAMN[i]); }
    printf("],\n\"PAGES\":[");
    for (i = 0; i < NPAGES; i++) {
        const page_t *pg = &PAGES[i];
        printf("%s\n {\"title\":", i ? "," : "");
        js_str(pg->title);
        printf(",\"fam\":");
        js_str(FAMN[pg->fam]);
        printf(",\"scope\":");
        js_str(SCN[pg->scope]);
        printf(",\"graph\":");
        js_str(GRN[pg->graph]);
        printf(",\"ids\":[");
        for (k = 0; k < 4; k++)                  /* (2026-11-23: an effect's MIX, core.h GP_MIX, is the part's P_CHOR + k: -1 here, its P id in "mix") */
            printf("%s%d", k ? "," : "", pg->id[k] == 0xFFu || (pg->scope == SC_GLOBAL && pg->id[k] >= GP_MIX && pg->id[k] < GP_TPAN + 2u) ? -1 : (int)pg->id[k]);   /* (GP_TPAN, layout A 2026-11-24: the part's filter pans, "part" below) */
        printf("],\"global\":%d", page_global(pg));
        for (k = 0; k < 4; k++)
            if (pg->scope == SC_GLOBAL && pg->id[k] >= GP_MIX && pg->id[k] < GP_MIX + 3u)
                printf(",\"mix\":{\"knob\":%u,\"id\":%d}", k + 1u, (int)(P_CHOR + pg->id[k] - GP_MIX));   /* the effect's MIX: knob K1..K4 of the page, the part's parameter id */
        for (k = 0; k < 4; k++)
            if (pg->scope == SC_GLOBAL && pg->id[k] >= GP_TPAN && pg->id[k] < GP_TPAN + 2u)
                printf(",\"part%u\":{\"knob\":%u,\"id\":%d}", k + 1u, k + 1u, (int)(XW_BASE + (pg->id[k] == GP_TPAN ? X_FAPAN : X_FBPAN)));   /* MIXER: FILTER + STEREO's MULTI / TWIN FILTER PAN: the part's wide id */
        putchar('}');
    }
    printf("],\n\"TP\":");
    js_descs(TP, P_E0);
    printf(",\n\"GP\":");
    js_descs(GP, G_COUNT);
    printf(",\n\"MASTER\":");                    /* 0.2.19: the MASTER page's card, BASS MONO (pseudo id G_BM, past the stored globals: the editor reaches it as MENU setting 33) */
    js_desc(&GP[G_BM]);
    printf(",\n\"MSTG\":");                      /* 0.2.23: the WIDTH page's card (pseudo id G_WD: the editor reaches it as MENU setting 42; 0.2.25: the saturator's DRIVE is gone) */
    js_descs(&GP[G_WD], 1);
    printf(",\n\"FXMIX\":{\"CHORUS\":%d,\"DELAY\":%d,\"REVERB\":%d,\"chain\":[\"CHORUS\",\"DELAY\",\"REVERB\"]}", P_CHOR, P_DLY, P_REV);   /* 2026-11-23: the effect chain, one MIX each (the part's; fx.c ch_*) */
    printf(",\n\"CHS\":");                       /* the CHORUS page's HISS (pseudo id G_CHS: the editor reaches it as MENU setting 64) */
    js_desc(&GP[G_CHS]);
    printf(",\n\"DMD\":{\"chance\":");                   /* the DELAY MODE: DEPTH is CHANCE in RANDOM / OCT UP (params.c glob_desc); RATE is faded in those two and SPREAD in DIGITAL, with the mode's card name */
    js_desc(&DMD_CHANCE);
    printf(",\"why\":[");
    for (k = 0; k < DMD_N; k++) {
        if (k) putchar(',');
        js_str(N_DMODE[k]);
    }
    printf("],\"full\":[");                               /* the modes in full (the header, the editor's menu) */
    for (k = 0; k < DMD_N; k++) {
        if (k) putchar(',');
        js_str(N_DMODE_FULL[k]);
    }
    printf("],\"chanceDef\":%d}", DMD_CHANCE_DEF);       /* (the CHANCE a switch into RANDOM / OCT UP starts with when it is 0: params.c dly_mode_changed) */
    printf(",\n\"SOUNDS\":[");                   /* L/RRY's sounds (sounds.c), in slot order: name, category */
    for (k = 0; k < ds_count(); k++) {
        const ds_sound_t *s = ds_get(k);
        printf("%s[", k ? "," : "");
        js_str(s->name);
        printf(",%u]", (unsigned)s->cat);
    }
    printf("],\n\"SLOTS\":%u", (unsigned)UP_SLOTS);
    printf(",\n\"ESYNC\":");
    js_descs(ESYNC_DESC, 6);
    /* L/RRY phase 51 (mod.c MD_*): no INSERT, no bus values, no ENV 2 TIMBRE among the destinations: those keys are -100 (no number), so the editor's ranges built on them are empty;
     * SHP is TIMBRE (OSC 1 and OSC 2's P1) */
    printf(",\n\"MD\":{\"E1\":%d,\"INSA\":%d,\"IMIX\":%d,\"RES\":%d,\"PAN\":%d,\"BUS\":%d,\"N\":%d,\"SHP\":%d,\"E2SHP\":%d,\"FMODE\":%d,\"AATK\":%d,"
           "\"CUT2\":%d,\"RES2\":%d,\"DRIVE\":%d,\"BLEND\":%d,\"SUBLVL\":%d,\"S_CYCLE\":%d},\n", -100, -100, -100, MD_RES, MD_PAN, -100, MD_N, MD_TIMBRE, -100, MD_FMODE, MD_AATK,
           MD_CUT2, MD_RES2, MD_DRIVE, MD_BLEND, MD_SUBLVL, MS_CYCLE);
    {   /* (mod.c mod_dst_removed): the destinations the DEST knob never offers (rm: L/RRY's retired LFO depths, the spares) */
        int32_t d, first = 1;
        printf("\"MXH\":{\"rm\":[");
        for (d = 1; d < MD_N; d++)
            if (mod_dst_removed(0, d))
                printf("%s%d", first ? "" : ",", d), first = 0;
        printf("]},\n");
    }
    printf("\"PALETTES\":");
    js_palettes();
    {   /* cloud job I: the extension slots (ext.h, params.c XTP: wide id XW_BASE + k, protocol scope 2). XID: the slot numbers by name; XTP: their descriptors (the stored range; X15 is the spare, label "-");
         * XSYNC: CYCLE RISE and FALL with SYNC on (note values, as ESYNC); TW: the TWIN FILTER's one-value-two-meanings (params.c tw_desc): CUTOFF 2 is OFFSET (LINK on), CUTOFF (LINK off) or TUNE (COMB),
         * RES 2 is RES or FEEDBACK (COMB, label FDBK) */
        static const char *const XN[] = {"X_ROUTE", "X_LINK", "X_KTRK2", "X_ENV2", "X_LFO1", "X_LFO2", "X_SUBLVL", "X_SUBOCT", "X_SUBWAVE", "X_SUBBAL",
                                         "X_CYMODE", "X_CYRISE", "X_CYFALL", "X_CYCURVE", "X_CYSYNC"};
        _Static_assert(sizeof XN / sizeof XN[0] == X_CYSYNC + 1u, "editordump: a name for every extension slot");
        printf(",\n\"NX\":%d,\"XW_BASE\":%d,\"XID\":{", NX, XW_BASE);
        for (k = 0; k < NELEM(XN); k++)
            printf("%s\"%s\":%u", k ? "," : "", XN[k], (unsigned)k);
        printf("},\n\"XTP\":");
        js_descs(XTP, NX);
        printf(",\n\"XSYNC\":");
        js_descs(XTP_SYNC, 2);
        printf(",\n\"TW\":{\"OFFSET\":");
        js_desc(&TWD_OFFSET);
        printf(",\"CUTOFF\":");
        js_desc(&TWD_CUTOFF);
        printf(",\"TUNE\":");
        js_desc(&TWD_TUNE);
        printf(",\"RES\":");
        js_desc(&TWD_RES);
        printf(",\"FDBK\":");
        js_desc(&TWD_FDBK);
        printf(",\"COMB\":%d}", (int)TT_COMB);
    }
    printf(",\n\"FMTS\":[");
    for (i = 0; i < (uint32_t)nsig; i++) {                 /* (after every descriptor: fk_of filled the table) */
        int32_t v;
        printf("%s\n [", i ? "," : "");
        for (v = sig[i].min; v <= sig[i].max; v++) {
            char val[PV_LEN];
            const char *unit;
            param_format(sig[i].d, v, val, &unit);
            printf("%s[", v > sig[i].min ? "," : "");
            js_str(val);
            putchar(',');
            js_str(unit);
            putchar(']');
        }
        putchar(']');
    }
    printf("]}\n");
    return 0;
}
