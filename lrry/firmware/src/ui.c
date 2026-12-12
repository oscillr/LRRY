/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* L/RRY user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Inter Tight, three sizes), tracks
 * named by their numbers 1..4 on a cushion (icons.c trk_icon). Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
static void panel_setup(void);
static int up_used(uint32_t k);              /* a SAVED record in slot k: upreset.c (no record: the slot is its sound, sl_*) */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);   /* "#7" */
static void up_ui(uint32_t op, uint32_t k);
static int ps_changed(uint32_t k);               /* L/RRY: the pattern slots P01..P32 (patslot.c) */
static uint32_t ps_len(uint32_t k);
static int ps_save_trk(const track_t *t, uint32_t k, const char *name);
static void ps_name(uint32_t k, char *b);
static int ps_load_trk(track_t *t, uint32_t k);
static void ps_label(char *b, uint32_t k);
static void up_auto_name(char *b, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat);
static uint32_t up_cat(uint32_t k);
static int erase_data_run(void);                   /* L/RRY 0.2.2: MENU > SYSTEM > ERASE DATA (erase_data.c) */
/* The PATCH SLOTS (upreset.c, the slot layer): ONE list of UP_SLOTS (128), slot k = its saved record, else the unit's sound at browse position k */
static uint32_t slot_of(const track_t *t);         /* the slot t's sound is in, UP_SLOTS = none */
static uint32_t slot_home(const track_t *t);       /* .. where SAVE offers to write it */
static void sl_name(uint32_t k, char *b);
static uint32_t sl_cat(uint32_t k);
static int sl_snd(uint32_t k, uint32_t *fk);        /* the sound slot k falls back to (1: it has one) */
static int sl_load(uint32_t k);                    /* slot k -> the selected part (1 = loaded) */
static uint32_t up_gen;                      /* bumped on every patch store change (redraws) */
static void patch_save_do(void);             /* SAVE held, OCT+: the sound over its slot (upreset.c) */
static char save_nm[13] __attribute__((section(".pool")));   /* 0.2.21: the SAVE dialog's RENAME (K2, ui_name.c NK_SAVE_NAME): the name the saved record gets; "" = the sound's own (cleared when SAVE is held, and after the save) */
static void patch_restore_do(uint32_t k);
static void patch_restore_all_do(void);      /* SAVE > TOOLS: RESTORE ALL */
#include "favorites.c"
#include "category.c"                   /* sound categories (Discussion #90): PRESETS > LIST */
/* MENU's two-valued settings (ui_menu.c MENU_FLAGS), a bit each in an unused byte (as ui_layer.c layer_seen):
 * saved with the settings; 0 in older ones = every setting's default (append-only: a new setting takes a new bit,
 * its default is 0) */
#define ui_prefs (favorites.snd[15][30])
/* not in the settings record. [15][29], the retired STYLE byte, is unused again (it held BASS MONO in an early 0.2.19 build; whatever it
 * holds is ignored). ui_input copies song.bm to fx.c bm_sel every frame */
                                               /* (1: retired, was MENU > FX LATCH ON; the FX hold layer is removed in L/RRY 0.2.2: keep it clear, never reused) */
#define PREF_ANIM_OFF 2u                       /* MENU > ANIM OFF (#46): values snap (no rolling digits, no glide) */
#define PREF_ACCEL 4u                          /* MENU > KNOB ACCEL ON (#52): fast turns of wide values x2..x8 */
                                               /* (8: retired in L/RRY 0.2.25, was MENU > USB LEVEL FIXED: USB audio is always at the default MASTER level now; the bit stays in
                                                * the stored settings as it is, ignored: the record's size and layout do not change; never reused) */
                                               /* (16: retired, was BPM LOCK; SELECT is no tempo any more: keep it clear) */
                                               /* (32: retired, was MENU > LARGE ON; L/RRY 0.2.2 removed the view: the bit is ignored, never reused) */
#define PREF_SERIAL_OFF 64u                    /* MENU > USB SERIAL OFF (#67): no serial console, the device enumerates as
                                                * audio + MIDI only (usb.c usb_cdc_switch); clear in every older setting = ON */
#define PREF_RESTORE_OFF 128u                  /* MENU > RESTORE LAST OFF (1.2, Discussion #130): no autosave written, none
                                                * restored at power-on (project.c); clear in every older setting = ON */
/* MENU > AUDIO CLICK, CLICK LEVEL, COUNT-IN (1.1, Discussion #131; click.c, seq.c): two bits each in another byte no
 * engine uses, saved with the settings: bits 0-1 CLICK (OFF REC ON), 2-3 CLICK LEVEL (stored 0 MID, 1 LOW, 2 HIGH),
 * 4-5 COUNT-IN (OFF, 1 BAR, 2 BARS); 0 in older settings = OFF / MID / OFF, so nothing clicks or counts in that did
 * not; 3 (unknown) reads as 0 (settings_persist.c puts it back). Bit 6 (1.2): was MENU > SCALE LEDS ON (Discussion #127):
 * retired in 0.2.5, whatever it holds is ignored, never reused. Bit 7 (0.2.5): MENU > SCALE LEDS OFF (ui_input.c scale_leds); clear in every
 * older setting and a new unit = AUTO, so the scale shows by itself (an old ON or OFF alike) */
#define ui_rec_prefs (favorites.snd[15][28])
#define PREF_REC 0xFF00u                       /* (menu_items.c MENU_FLAGS: a bit of ui_rec_prefs, << 8) */
#define PREF_SCALE_LEDS_OFF (0x80u << 8)
/* 1.2: three more two-valued MENU settings, bits of another unused byte, saved with the settings; 0 in older
 * settings = today's behaviour (append-only, as ui_prefs): bit 0 DISPLAY > SCOPE MIX (Discussion #165, fx.c scope_mix),
 * bit 1 CONTROL > STEP PREVIEW ON (Discussion #169, ui_input.c step_preview), bit 2 CONTROL > CHORD ENTRY ADD (#155,
 * ui_input.c seq_entry). 1.5: bit 3 SYSTEM > HELP ON (Discussion #156; removed in L/RRY 0.2.2: the bit is ignored, never reused). Bit 4: CPU METER OFF (L/RRY 0.2.9).
 * Bit 5: was the first-start GUIDE seen (removed in L/RRY, reserved). 0.2.14: MENU > CONTROL > MULTI LOAD SETS MODE). Bit 7 (0.2.14): the 0.2.14 defaults applied (PREF_DEFAULTS, settings_persist.c settings_defaults).
 * L/RRY 0.2.14: bit 0 (SCOPE MIX) is retired with its MENU row (the scope always draws OUT, after MASTER): ignored, kept as stored, never reused */
#define ui_prefs2 (favorites.snd[15][24])
#define PREF_X 0xFF0000u                       /* (menu_items.c MENU_FLAGS: a bit of ui_prefs2, << 16) */
#define PREF_PREVIEW (0x02u << 16)
#define PREF_CHORD_ADD (0x04u << 16)
#define PREF_MODE_RECALL (0x40u << 16)         /*clear in every older setting = OFF (a load leaves the MODE as it is) */
#define PREF_CPU_OFF (0x10u << 16)             /* L/RRY 0.2.9: DISPLAY > CPU METER OFF (ui_draw.c cpu bar under the battery); clear in every older setting = ON (bit 3 was HELP: retired) */
#define PREF_DEFAULTS (0x80u << 16)            /* L/RRY 0.2.14: the one-time change to 0.2.14's defaults is done (settings_persist.c settings_defaults: KNOB ACCEL ON,
                                                * CLICK REC, USB SERIAL OFF where the old default was stored); clear in every older setting and on a new unit */
/* (bit 5 of ui_prefs2, 0x20 << 16: was "first-start GUIDE seen", removed in L/RRY with the guide; the stored bit stays reserved, never reused) */
/* L/RRY 0.1: MENU > CONTROL > HOME OPENS, the page the HOME button opens from another page, power-on and leaving the menu (go_main):
 * 0 MORPH (the default, every older setting), 1 MODE, 2 MIXER; [15][2], an unused byte, saved with the settings;
 * an unknown code reads as MORPH. HOME tapped on HOME's own pages goes round them from MORPH as ever (home_tap).
 * L/RRY 0.2.14 (owner): the OVERVIEW page is gone from HOME's round, and with it HOME OPENS' value 3 (OVERVIEW): a stored 3 reads as
 * MORPH (the unknown-code rule), kept as stored until HOME OPENS is changed. MENU > DISPLAY > OVERVIEW is gone too, and the OVERVIEW screen's
 * code (ui.home, its scope / TRACKS / LEVELS views, HOME's four cards); its settings byte [15][26] is kept as stored, read by nothing */
#define ui_home_pg (favorites.snd[15][2])
/* L/RRY: the global SCALE, ROOT and OFF-SCALE KEYS (core.h): [15][3] bit 7 the format flag (0: an older blob or a new unit = CHROMATIC, SNAP: its
 * other bits, the former SCALE LINK and a global scale of 0.2.1 builds, are not read), bit 6 PLAY (0 SNAP), bits 0-3 the scale (0 = CHROMATIC);
 * [15][4] the global root 0..11 (0 = C) */
#define ui_scale_set (favorites.snd[15][3])
#define ui_root_set (favorites.snd[15][4])
enum { HP_MORPH, HP_COUNT };   /* (L/RRY: HOME's MODE page is gone, HOME has the one page MORPH; a stored 1 (MODE) or higher reads MORPH. 0.2.14: 3 was OVERVIEW, retired; 0.2.25 layout round: 2 was MIXER, which is GLO's first page now, not HOME's: both read as MORPH) */
/* L/RRY 0.1: the very first start. project.c persist_boot raises it when the flash holds no valid settings (a new unit, stock firmware's
 * data or garbage in the sector, a flash erase) and main.c drops it again when an autosave was restored; ui_input.c first_boot_poll then
 * makes the start state (the first patch on the part; VIOLET is the theme of a settings record that is not valid:
 * panel.c settings_init). Valid settings (any L/RRY, the original firmware blob) never raise it, so the next start is an ordinary one */
static uint8_t first_boot_pending;
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)                     /* a field as the MENU steps it: 0..2 */
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    return f == RP_LEVEL ? (v == 0u ? 1u : v == 1u ? 0u : 2u) : v;   /* (LEVEL: LOW MID HIGH, MID stored as 0) */
}
static void rp_apply(void)                             /* the settings into click.c / seq.c (every frame: ui_input) */
{
    click_mode = (uint8_t)rp_get(RP_CLICK);
    click_lvl = (uint8_t)rp_get(RP_LEVEL);
    cin_bars = (uint8_t)rp_get(RP_COUNTIN);
}
static void rp_put(uint32_t f, uint32_t v)
{
    uint32_t st = f == RP_LEVEL ? (v == 1u ? 0u : v == 0u ? 1u : 2u) : v % 3u;
    ui_rec_prefs = (uint8_t)((ui_rec_prefs & ~(3u << (2u * f))) | st << (2u * f));
    rp_apply();
}
/* (favorites.snd[15][29]: the retired MENU > STYLE byte, FLAT or LINE; L/RRY 0.2.2: FLAT only, the byte was ignored.)
 * L/RRY phase 56: MENU > CONTROL > ALGORITHM KNOB (menu_items.c algo_code): bit 7 set = a choice was made, bits 0-6 its code (0 MORPH AMOUNT, 1 MORPH, 2 + a matrix
 * destination). Bit 7 clear (a new unit, ERASE DATA, an older record's STYLE 0 or 1) = the default, MORPH AMOUNT */
#define ui_algo_set (favorites.snd[15][29])
/* L/RRY 4b: the MORPH's settings (SPEC 3.4 AMOUNT, 3.4a TARGET), kept with the settings (not the patch, not a project) in
 * two unused bytes: [15][12] bit 7 TARGET BOTH (0 SELECTED; 0.2.9: reserved, kept as stored and never read:
 * AMOUNT (bit 7 free, 0); an AMOUNT as 1 + its percent, 0 = the default (MORPH_AMOUNT_DEF, 15 % since 2026-10-11, 25 % before: every older setting, and the default
 * state writes nothing). An unknown code (> 101) reads as the default. The ends, seeds and faders are not kept
 * (ui_input.c morph_settings) */
#define ui_morph_set (&favorites.snd[15][12])
/* L/RRY 3.5: the MORPH SET page's SMART / ARP / PITCH (morph.c MC_WILD, MC_ARP, MC_PIT: bit 0 WILD = SMART off, bit 1 ARP ON,
 * bit 2 PITCH ON) in [15][8], an unused byte: 0 = SMART, ARP OFF, PITCH OFF (the default: every older setting) */
#define ui_morph_cfg (favorites.snd[15][8])
/* [15][1], [15][5..7], [15][9]: unused settings bytes (they held a second part's MIDI channel and the output modes of a two-part firmware); never read,
 * kept as saved (the settings record keeps its size and layout).
 * [15][0]: the part's MIDI channel (seq.c midi_pch): 0 (every older setting) = the default, channel 1, else the channel 1..16 (an unknown code reads as the
 * default and is kept as saved until changed: ui_input.c midi_ch_get). Not in the project (the device's, like the clock) */
#define ui_midi_p1 (favorites.snd[15][0])
static void draw_gaps(uint32_t y, uint32_t h);        /* (ui_draw.c) */

static uint8_t sync_reload;                  /* preset / project / user preset loaded: editor RELOAD push */

#define ACC T_THEME                /* values, curves */
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME)   /* the knob just turned: accent */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: header 0..24, four cards 28..72 (57 px at x 3 + 59 c),
 * the panel 76..198 (a SURF area; the graphs live in it), footer 202..240; BG between them */
#define Y_HEAD 0
#define H_HEAD 24
#define Y_LABEL 28                    /* the cards */
#define Y_SEP_END 72
#define CARD_W 57
#define CARD_H 44
#define CARD_X(c) (3 + 59 * (int32_t)(c))
/* L/RRY 1.1 GRID layout (PAGES_V1_filter.png, env-lfo, engine; grid_on, ui_draw.c): the picture on top (rows 28..105), the four cards as a 2 x 2 grid of big values under it (rows 108..213),
 * the footer's second row only below them. The old layout (the pages not redrawn yet) keeps the four small cards and the tall panel. */
static uint8_t grid_on;                       /* 1 template 1 (part pages), 2 MODULES / MIDI, 3 MODE, 4 MATRIX, 5 template 2 (ENGINE), 6 MIDI LEARN, 7 template 4 (MIXER), 8 unused (template 3, the list pages, is removed: they are template 9 area pages), 9 template 5 (SENDS), 10 template 7 (STEP: the big roll and four compact cards), 11 SEQUENCER HELP (item 118), 12 MODULES, 13 a module switched OFF, 14 template 8 (the CELL pages, item 156), 15 the ENGINE page of LOFI / NOISE: template 2's K1 row and template 8's cells (item 165), 16 template 9 (the AREA page: the knob-1 line, the big area rows 48 .. 149, one card row; ui_tokens.h UT_A_*, ui_draw.c area_rect; PERFORM through perf_pg, the QUICK SEQ layer, ARP 1/3 and 2/3, PARAMETER LOCKS, SEQUENCER, GLOBAL SCALE, CHORD, PATCHES, MULTIS, PATTERNS), 17 TOOLS (no cards, three rows drawn whole by ui_graph.c graph_tools in their own strips in screen rows) */
#define Y_GRAPH (grid_on == 16 ? UT_A_GR_Y : grid_on == 6 ? 86 : grid_on == 5 || grid_on == 15 ? UT_T2_GR_Y : grid_on ? 27 : 76)   /* the panel (15: the engine list in the top cell's place, item 165; 16: the area page's big area, tested before perf_pg: PERFORM is an area page now) */
#define H_GRAPH (grid_on == 16 ? UT_A_GR_H : grid_on == 7 ? UT_T4_MUTE_Y + UT_T4_MUTE_H - 27 : grid_on == 6 ? 112 : grid_on == 5 ? UT_T2_GR_H : grid_on == 15 ? UT_T8E_H : grid_on == 3 ? 120 : grid_on ? 76 : 122)
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 a section's rows, 2 about + credits, 3 info (1.2), 5 BENCH, 6 the list of sections (HOME held opens it) */
    uint8_t menu_sel;            /* MENU: the row (menu_items.c MI_*; its tab MI_TAB), kept while the device runs */
    uint8_t menu_row[8];         /* SETTINGS: the row last picked in each section, from its first (opening the section comes back to it) */
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint32_t patch_hi_t0;        /* fm1_ms of the last sound load (never 0), 0 = none: the footer's patch label is highlighted for UI_PATCH_HI_MS */
    uint8_t bpm_t;               /* frames after GLO + F4 TAP set the tempo (ui_input.c; the header shows no tempo any more) */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint32_t rec_t0;             /* REC press time: a tap arms (btn_hold, no hold: held, REC opens its layer) */
    uint32_t save_t0;           /* SAVE press time (btn_hold: held = UNDO) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t svs;                 /* SAVE held (CF_SAVE_OVER): the slot the sound is written to (K1 picks it in the dialog) */
    uint8_t ppick;               /* SAVE > PATTERNS: the pattern picked (pat_count list index) */
    uint16_t ev_row;             /* SEQ > PARAMETER LOCKS (ui_events.c ev_*): the row selected (0 PLAY / CLEAR, 1 QUANTIZE, the
                                  * last + ADD; 1.2: up to EV_ROWS, past 255) */
    uint8_t ev_step, ev_id;      /* .. + ADD: the step and the parameter (or EV_CHANCE, EV_RATCH, EV_NUDGE, EV_VEL) it
                                  * adds on */
    uint16_t ev_keep;            /* .. the CHANCE / RATCH / NUDGE row being edited (its EVC code, 0 none): listed at its default */
    uint8_t ev_vel;              /* .. 1.5: the VEL rows shown (+ ADD VEL's SHOW / HIDE; off when the page is entered) */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint8_t lock;                /* #83: the layer locked open by a double tap (LAYER_*), 0 = none (ui_layer.c) */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[48];
    char msg2[48];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][64];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the four card values and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[5];
    struct {
        int8_t acc[4];           /* detents turned in this gesture, signed (a reversal starts anew) */
        uint8_t fired[4];        /* the gesture fired: its further detents do nothing until the knob rests */
        uint32_t t[4];           /* fm1_ms of its last detent */
    } mg;
    uint8_t tap_n;               /* TEMPO's TAP (ui_input.c tempo_tap): the taps counted (at most 4), their fm1_ms times (a rest of 2 s starts anew) */
    uint32_t tap_t[4];
    uint8_t mset_seen[3], mset_ok, mset_dirty;   /* 4b: the MORPH settings bytes as last synced (morph_settings) */
    uint32_t mset_t;             /* .. fm1_ms of the last change not saved yet */
    uint8_t mix_seen[2], mix_ok; /* .. and the two of KNOB 2..3 (XFADE, SPLIT; item 158: left-aligned) */
    uint8_t play_go; uint32_t play_t0, play_last;  /* PLAY STOP: its press time | 1 while down and not fired; the last press (double press: ui_input.c play_hold) */
    uint8_t mode_seen, mode_ok;  /* L/RRY step 5: the MODE's settings byte as last synced (mode_settings; its save: mset_*) */
    struct {                     /* MIDI LEARN (midi_learn.c; here, not loose globals: the audio ISR's data keeps its
                                  * layout and its cost, tests/target_budget.py) */
        uint8_t on;              /* MIDI LEARN is on */
        uint8_t pick, id;        /* a parameter picked (1): its P_* id */
        volatile uint8_t io[2];  /* midi_control.c ml_arm, ml_heard */
    } ml;
} ui;

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_USER, CF_LOAD_PAT,
       CF_INIT_SOUND, CF_CLEAR_MOTION, CF_RESTORE_ALL, CF_OVR_PSLOT,
       CF_SAVE_OVER, CF_ERASE_ALL, CF_HOLD_PSLOT };   /* ui.confirm: TOOLS' clears; a
                          * pattern over the user's steps; SAVE > TOOLS' RESTORE ALL (CF_RESTORE_ALL); PATTERNS: SAVE over a used
                          * one; CF_ERASE_ALL: MENU > SYSTEM > ERASE DATA (opened in the menu, drawn over it; erase_data.c); SAVE held: the sound over a patch slot (CF_SAVE_OVER, confirm_trk the part, 2 both; ui.svs the slot, K1 picks it);
                          * SAVE held on PATTERNS: the slot picked over itself under its own name (CF_HOLD_PSLOT) */

/* MENU > DISPLAY > SCREEN OFF (1.1.5): after a while with no input on the panel the screen goes dark (the backlight
 * stays on: lcd.c lcd_power)
 * (a picture held for hours can stay faintly on the panel); the sound, the sequencer, MIDI and USB go on, the LEDs
 * stay as they are. NEVER (the default since 1.1.5.1), 5, 15, 30, 60 minutes, kept in an unused byte, saved
 * with the settings (SCR_CODE). 1.1.5 stored value ^ 3, 0 (its default and every older setting) being 30 MIN; 1.1.5.1
 * reads that 0 as NEVER (the new default: the panel went dark for good on 1.1.5, see lcd.c lcd_power) and keeps the
 * other codes, 30 MIN now 4. Unknown codes read as NEVER.
 * Input is the panel's only: a button or key held or pressed, a knob turned (not MIDI, the editor or MASTER, an
 * analogue pot). The press, key or turn that wakes it is swallowed: no note (seq.c kb_asleep), no button, no
 * value, until everything is let go and the knobs rest for SCR_EAT_MS. A dialog, the count-in and the UPDATE MODE
 * countdown keep it on (and wake it); the crash screen, UPDATE and UBOOT wake it at once (lcd_wake_now).
 * Off: lcd_power(0) (DISPOFF, SLPIN) and nothing is drawn. Waking, a frame at a time (never a wait in
 * the loop): 120 ms after the SLPIN, SLPOUT (lcd_power(1)); 120 ms after that one frame redraws everything
 * (ui.force), then DISPON (lcd_power(2)) */
#define ui_scr (favorites.snd[15][27])
/* MENU > ANIM IDLE (1.2, Discussion #135; menu_items.c, ui_input.c idle_leds): bit 0, the LEDs' idle animation, in a
 * byte no engine uses, kept with the settings; 0 in every older setting = off. The other bits: 0 (room for a delay) */
#define ui_idle (favorites.snd[15][10])
/* L/RRY 0.2.14 GLO > MODULES (core.h MODS_*): bits 1..4 of the same byte, ARP SEQ SENDS (bit 4 reserved), a SET bit = that module OFF. Every older
 * record has them clear (settings_persist.c settings_defaults clears bits 1..7 of an older record once: nothing wrote them before), so a
 * new unit, ERASE DATA and any older setting read all three ON. Bits 5..7 stay free.
 * mods_apply copies them to the audio side every frame (ui_input; an import or an editor restore takes effect there too); a change made
 * on the page is saved ~2 s later (morph_settings' timer, ui.mset_dirty) */
#define MODS_SHIFT 1u
/* (bit 5 of the same byte was L/RRY 0.2.14's MENU > CONTROL > PERF LEAVE; PERFORM is removed (PHASE58): the bit is unused, never set, ignored when read) */
/* L/RRY 1.1 MENU > DISPLAY > NOTES LEFT (ON / OFF): bit 0 of the settings record's byte [15][23] (an unused byte, see settings_persist.c), set = OFF; a clear bit (a new unit,
 * ERASE DATA, every older record) = ON, the default. ui_draw.c draws the notes left of each part in the header's left corner while it is ON. */
#define ui_notes_off (favorites.snd[15][23])
#define NOTES_OFF_BIT 0x01u
static uint32_t notes_show_on(void) { return (ui_notes_off & NOTES_OFF_BIT) == 0u; }
#if LRRY_VELO
#define KEYVEL_ON_BIT 0x40u         /* L/RRY (job D): MENU > CONTROL > KEY VELOCITY ON (sense.c sense_enable); bit 6 of the same byte, set = ON: a clear bit (a new unit, ERASE DATA, every older record) = OFF, the default (0.2.31, owner 2026-10-21; before: the bit meant OFF, default ON) */
/* L/RRY 1.0 (owner, 2026-10-21): MENU > CONTROL > AFTERTOUCH ON / OFF, on its own line (sense.c sense_at_enable): bit 7 of the same byte, set = OFF; a clear bit (a new unit, ERASE DATA,
 * every older record) = ON, the default (0.2.32, owner 2026-10-22; KEY VELOCITY stays OFF by default). Aftertouch is the matrix source AT; with the line OFF the keys send no channel pressure, KEY VELOCITY is unaffected */
#define AFTERT_OFF_BIT 0x80u
static uint32_t keyvel_on(void) { return (ui_idle & KEYVEL_ON_BIT) != 0u; }
static uint32_t aftert_on(void) { return (ui_idle & AFTERT_OFF_BIT) == 0u; }
/* L/RRY 1.1 (owner): the two lines are OFF plus 5 ON types, SOFTER SOFT NORMAL HARD HARDER (sense_cal.h SC_TYPE_EXP_Q8). The ON / OFF stays in the two bits above, unchanged, so an
 * older record reads as before: OFF stays OFF, ON becomes NORMAL (today's curve exactly). The type is in the byte [15][22] (unused until now; 0 = NORMAL, the default): bits 0..2 the
 * KEY VELOCITY type + 1, bits 3..5 the AFTERTOUCH type + 1 (stored 0 = NORMAL, 1..5 = SOFTER .. HARDER; anything above 5 reads as NORMAL: settings_persist.c clears it). A device The menu value is 0 = OFF, 1..5 = SOFTER .. HARDER */
#define ui_sense_type (favorites.snd[15][22])
static uint32_t keyvel_type(void) { uint32_t t = ui_sense_type & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
static uint32_t aftert_type(void) { uint32_t t = (ui_sense_type >> 3) & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
#endif
static uint32_t mods_get(void) { return ((uint32_t)ui_idle >> MODS_SHIFT) & MODS_ALL; }
/* L/RRY 1.1 (owner, ARP_SEQ_RUN_SWITCH_V1.md): the ARP and SEQ cards have OFF, FOLLOWS PATCH (the default) and KEEPS RUNNING. OFF is the MODULES bit above; KEEPS RUNNING is a bit of its own in the byte
 * [15][23] (bit 1 ARP, bit 2 SEQ; bit 0 is NOTES LEFT): set = KEEPS RUNNING while the module is not OFF. The document proposed the bits 6 and 7 of [15][10], but they are KEY VELOCITY and AFTERTOUCH
 * (below, LRRY_VELO builds). A clear bit (a new unit, ERASE DATA, every older record) = FOLLOWS PATCH. */
#define ui_runkeep (favorites.snd[15][23])
#define RUNKEEP_SHIFT 1u
static uint32_t mods_keep_get(void) { return ((uint32_t)ui_runkeep >> RUNKEEP_SHIFT) & 3u; }
static void mods_apply(void)
{
    mods_off = (uint8_t)mods_get();
    mods_keep = (uint8_t)(mods_keep_get() & ~(mods_get() & 3u));   /* (OFF wins: a module that is OFF keeps nothing) */
}
/* the card k's value (0 ARP, 1 SEQ): 0 OFF, 1 FOLLOWS PATCH, 2 KEEPS RUNNING */
static uint32_t mods_run_get(uint32_t k)
{
    if ((mods_get() >> k) & 1u)
        return 0;
    return (mods_keep_get() >> k) & 1u ? 2u : 1u;
}
static void mods_put(uint32_t bit, uint32_t off)       /* bit: MODS_*; off 1 / 0 */
{
    uint32_t m = off ? mods_get() | bit : mods_get() & ~bit;
    if (m == mods_get())
        return;
    ui_idle = (uint8_t)((ui_idle & ~(MODS_ALL << MODS_SHIFT)) | m << MODS_SHIFT);
    mods_apply();
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    ui.force = 1;
}
static void mods_run_put(uint32_t k, uint32_t v)       /* k 0 ARP, 1 SEQ; v as mods_run_get */
{
    uint8_t kb = (uint8_t)(1u << (RUNKEEP_SHIFT + k)), nb = (uint8_t)(v == 2u ? ui_runkeep | kb : ui_runkeep & ~kb);
    if (nb != ui_runkeep) {
        ui_runkeep = nb;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    mods_put(1u << k, v == 0u);
    mods_apply();
    ui.force = 1;
}
/* SETTINGS > MODULES > EFFECTS (owner 2026-11-22): 0 OFF (MODS_SENDS: no effects), 1 PATCH (the default: a load brings the patch's effect settings), 2 GLOBAL (MODS_FXGLOB: a load
 * brings only the send levels, the effect settings stay as they are) */
static uint32_t fx_mode_get(void) { return mods_get() & MODS_SENDS ? 0u : mods_get() & MODS_FXGLOB ? 2u : 1u; }
static void fx_mode_put(uint32_t v)
{
    mods_put(MODS_FXGLOB, v == 2u);
    mods_put(MODS_SENDS, v == 0u);
}
/* the patch's effect settings (core.h FXP_ID): the live value of entry i, and the set as bytes */
static int16_t *fxp_ptr(uint32_t i) { uint32_t id = FXP_ID[i]; return id == G_BM ? &song.bm : id == G_WD ? &song.ms[0] : &song.g[id]; }
static void fxp_get(uint8_t *b)
{
    for (uint32_t i = 0; i < NFXP; i++)
        b[i] = FXP_ID[i] == G_DMIX ? (uint8_t)FX_CHAIN : (uint8_t)clamp(*fxp_ptr(i), 0, 255);   /* (G_DMIX: the mark of the chain's patches, core.h FX_CHAIN) */
}
static void fxp_defaults(uint8_t *b)                   /* the power-on settings (params.c GP): a record or a sound without its own set */
{
    for (uint32_t i = 0; i < NFXP; i++)
        b[i] = (uint8_t)GP[FXP_ID[i]].def;
}
/* a load: the patch's set b in, each value in its range; not with EFFECTS GLOBAL. The reverb fades by itself when its TYPE changes (fx_bus.c rev_switch) */
static void fxp_put(const uint8_t *b)
{
    if (fx_mode_get() == 2u)
        return;
    for (uint32_t i = 0; i < NFXP; i++) {
        const param_desc_t *d = &GP[FXP_ID[i]];
        *fxp_ptr(i) = FXP_ID[i] == G_DMIX ? (int16_t)FX_CHAIN : (int16_t)param_fit(d, (int32_t)b[i]);   /* (2026-12-02 param_fit: an old REVERB TYPE loads as its replacement) */
    }
}
/* the page's cards, K1..K3 = bits 0..2 (MODS_ARP SEQ SENDS): names, icons. A module OFF hides its cards (ui_draw.c card_hidden_vp); MODS_FULL
 * is the header's line for the PLAY button, which still runs the clock */
static const char *const MODS_NAME[3] = {"ARP", "SEQ", "EFFECTS"};   /* (owner 2026-12-07: EFFECTS, they are not sends any more; was SENDS) */
static const char *const MODS_FULL[3] = {"MODULES: ARP OFF", "MODULES: SEQ OFF", "MODULES: EFFECTS OFF"};
/* the module a parameter belongs to (MODS_*; 0: none): glob a song.g id, else a part's. SENDS: the three sends and the CHORUS, DELAY 1/2,
 * 2/2 and REVERB pages' globals; ARP: the arp's nine; SEQ: the
 * steps' DIV and SWING (they only time the playback; LEN and GATE also serve the editing and STEP PREVIEW) */
static uint32_t mods_of(uint32_t glob, uint32_t id)
{
    if (glob) {
        switch (id) {
        case G_CRATE: case G_CDEPTH: case G_DTIME: case G_DFDBK: case G_DCOLOR: case G_DMIX: case G_PINGSPREAD:
        case G_DMRATE: case G_DMDEP: case G_DMODE: case G_RTYPE: case G_RSIZE: case G_RDAMP: case G_RLOCUT: case G_SHPITCH: case G_SHMOD: case G_CHS:
            return MODS_SENDS;
        default:
            return 0;
        }
    }
    switch (id) {
    case P_CHOR: case P_DLY: case P_REV:
        return MODS_SENDS;
    case P_AMODE: case P_ARATE: case P_AOCT: case P_AGATE: case P_ASWING: case P_APROB: case P_AHOLD: case P_AORDER: case P_ATGT: case P_SDIR:
        return MODS_ARP;
    case P_SDIV: case P_SSWING:
        return MODS_SEQ;
    default:
        return 0;
    }
}
/* the module that hides a card now (MODS_*; 0: a live card): t the part (0: id is a song.g id). The arp's cards: every one with ARP OFF, or
 * with SEQ OFF on a part whose MODE is SEQUENCER (its arp plays the steps); HOLD only while it holds ARP (no chord to keep: no latch; OFF
 * and ALL act as ever) */
static uint32_t mods_fade(const track_t *t, uint32_t id)
{
    uint32_t b = mods_of(!t, id);
    if (b == MODS_ARP) {
        if (id == P_AHOLD && t->p[P_AHOLD] != 1)
            return 0;
        if (mods_off & MODS_ARP)
            return MODS_ARP;
        return (mods_off & MODS_SEQ) && t->p[P_AMODE] == AM_SEQ_ID ? MODS_SEQ : 0u;
    }
    return mods_off & b;
}
/* .. of a card's value pointer (a part's p[] or song.g[]): the module that hides it, or 0 */
static uint32_t mods_fade_vp(const int16_t *vp)
{
    if (!vp)
        return 0;
    if (vp >= song.g && vp < song.g + G_COUNT)
        return mods_fade(0, (uint32_t)(vp - song.g));
    {
if (vp >= trk.p && vp < trk.p + P_COUNT)
            return mods_fade(&trk, (uint32_t)(vp - trk.p));
}
    return 0;
}
/* L/RRY 1.1 item 125: the module (MODS_*) whose switch in GLO > MODULES is OFF and whose function page pg is: such a page shows only a notice (ui_graph.c graph_off) and every knob of it jumps to MODULES
 * (ui_input.c off_knob); 0 for every other page and while the module is on. ARP: the ARP pages; SEQ: STEP, PARAMETER LOCKS, PATTERNS (SEQUENCER HELP stays); SENDS: CHORUS, DELAY 1/2, 2/2, REVERB 1/2, REVERB 2/2,
 * the part's SEND FX; PART FX: the part's FX, INSERT, EQ, DUCK pages (the quick layers ARP and SEQ: off_layer, ui_draw.c) */
static int page_fx_part(const page_t *pg)   /* phase 54: one of the eight PART FX pages (FX, SEND FX, INSERT, EQ, DUCK): the FX family's pages that are not the filter pages (GR_FILT) and not the dirt pages DIRT A, DIRT B 1/2, DIRT B 2/2 */
{
    return pg->fam == FAM_FX && pg->scope == SC_TRACK;   /* (layout A, 2026-11-24: the filter and DIRT pages are EDIT's, so every part page left behind FX is one of these) */   /* (PHASE58: DIRT B 2/2 starts with DIRT B's PAN; STAGE PAN is GLO's) */
}
static uint32_t off_module(const page_t *pg)
{
    uint32_t b = 0;
    if (pg->scope == SC_FXSUM)
        b = MODS_SENDS;
    else if ((pg->fam == FAM_GLO || pg->fam == FAM_FX) && pg->scope == SC_GLOBAL)   /* (2026-11-22: the effect pages are FX's) */
        b = mods_of(1, pg->id[0]) == MODS_SENDS ? MODS_SENDS : 0u;
    else if (page_fx_part(pg))   /* (L/RRY: the filter and stage pages behind the FX button are not the PART FX module's) */
        b = MODS_SENDS;   /* (the FX page holds the send levels only: the SENDS module's) */
    else if (pg->fam == FAM_ARP)
        b = MODS_ARP;
    else if (pg->fam == FAM_SEQ && pg->graph != GR_SEQHELP && pg->graph != GR_TEMPO)   /* (TEMPO, SEQ's since 2026-11-24, also runs the arp: never dimmed by SEQ OFF) */
        b = MODS_SEQ;
    else if (pg->graph == GR_PATS)
        b = MODS_SEQ;
    return mods_off & b;
}
#define SCR_DEF 0u                                     /* NEVER (1.1.5.1; 1.1.5: 30 MIN) */
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};    /* the stored byte of NEVER 5 15 30 60 MIN (1.1.5: 3 2 1 0 7) */
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};   /* .. and back (3: 1.1.5's NEVER; 5, 6 unknown) */
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};  /* NEVER, minutes */
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;                  /* SCR_*: SCR_WAKE asked, SCR_SLPOUT sent, SCR_SHOW the frame that redraws */
    uint8_t eat;                 /* the wake gesture: panel input swallowed (ui_input) */
    uint32_t idle;               /* fm1_ms of the last panel input (or blocker) */
    uint32_t t;                  /* fm1_ms of the last panel command (SLPIN, SLPOUT) */
    uint32_t eat_t;              /* fm1_ms of the last swallowed knob detent */
} scrn;
static uint32_t scr_get(void)                          /* the MENU's value: 0 NEVER .. 4 60 MIN */
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)                        /* (the time counts from the change: the editor's too) */
{
    ui_scr = SCR_CODE[v < NELEM(SCR_MIN) ? v : SCR_DEF];
    scrn.idle = fm1_ms;
}
static void scr_wake(void)
{
    if (scrn.st == SCR_OFF)
        scrn.st = SCR_WAKE;
    scrn.eat = 1;
}
static void scr_wake_now(void)                         /* main.c: the crash screen, UPDATE, UBOOT */
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
/* ui_input, every pass: 1 = the pass is swallowed (the screen dark or waking, or the wake gesture going on) */
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)                           /* (every knob's turns go) */
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved)
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;                                       /* all let go, the knobs at rest: input again */
    kb_asleep = 0;
    return 0;
}
/* ui_draw, every frame: 1 = draw it */
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {    /* (never dark under these) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)   /* (signed: robust to a wrap) */
            return 1;
        lcd_power(0);
        scrn.st = SCR_OFF;
        scrn.t = fm1_ms;
        scrn.eat = 1;
        kb_asleep = 1;
        break;
    case SCR_WAKE:
        if (fm1_ms - scrn.t >= 120u) {
            lcd_power(1);
            scrn.st = SCR_SLPOUT;
            scrn.t = fm1_ms;
        }
        break;
    case SCR_SLPOUT:
        if (fm1_ms - scrn.t >= 120u) {
            scrn.st = SCR_SHOW;
            ui.force = 1;
            return 1;
        }
        break;
    case SCR_SHOW:
        return 1;
    }
    ui.msg_t = 0;                                      /* (dark: what would have shown is over; a clean page back) */
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)                            /* after the frame: the redrawn page on */
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
static const page_t *cur_page(void) { return page_over ? page_over : &PAGES[ui.page]; }
static void presets_turn(int32_t s);


/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
enum { LAYER_NONE, LAYER_RES, LAYER_GLO, LAYER_EDIT, LAYER_SEQ, LAYER_REC,
       LAYER_LFO, LAYER_ENV, LAYER_ARP,               /* L/RRY 0.2.9: the QUICK EDIT layers of LFO, ENV, ARP (the keys stay notes) */
       LAYER_FX,                                      /* PHASE58 (owner): QUICK FX, FX held (the old PERFORM hold is gone; LAYER_RES stays unused so the seen bits hold) */
       LAYER_N };
static uint32_t off_layer(uint32_t l) { return l == LAYER_ARP ? (mods_off & MODS_ARP) : l == LAYER_SEQ ? (mods_off & MODS_SEQ) : 0u; }
static void draw_layer(void);
static int glo_pg(void);                              /* (ui_layer.c: GLO's main page shown) */
static uint32_t midi_ch_get(void);                    /* (ui_input.c: the MIDI channel, 0..15) */
static const char *layer_head(void);
static int layer_locked(void);
static void layer_foot_title(char *nm, char *ct);   /* the footer's page name and number for a layer (ui_layer.c) */
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

static int page_twin_sub(uint32_t i)   /* TWIN MOD or TWIN CHAIN (cloud job H): the pages that exist only while filter 2's TYPE is not OFF */
{
    return PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == XW_BASE + X_KTRK2;   /* (TWIN CHAIN always shows since LAYOUT, 2026-11-22: the layout wires the DIRT units too) */
}
static int page_empty(const page_t *pg);              /* (ui_draw.c, item 158: a CELL page with no card to show) */
static int page_visible(uint32_t i)
{
    if (PAGES[i].scope == SC_MODS || PAGES[i].scope == SC_MIDI || PAGES[i].graph == GR_MORPHSET)   /* (GLO's MODULES, SIDECHAIN, MIDI,
                                                        * MIDI LEARN and HOME's MORPH SET are SETTINGS rows now (menu_items.c; MIDI LEARN its screen, MLEARN_PAGE); the pages stay in the table so no index moves) */
        return 0;
    if (PAGES[i].fam == FAM_FX && ((PAGES[i].scope != SC_TRACK && PAGES[i].scope != SC_GLOBAL) || page_fx_part(&PAGES[i])))   /* (2026-11-12: but the FX page, the send levels, with core.h LRRY_FX_SENDS) L/RRY (PAGE_ORDER_PROPOSAL 1f): the eight FX pages (FX, INSERT, EQ, DUCK, SEND FX) are hidden, their code stays; the FX button opens the filter pages, then DIRT A, DIRT B, STAGE PAN (phase 54) */
        return 0;
    if (PAGES[i].fam == FAM_FX && ((!LRRY_FX_SENDS && PAGES[i].scope == SC_GLOBAL && (PAGES[i].id[0] == G_CRATE || PAGES[i].id[0] == G_DMODE || PAGES[i].id[0] == G_PINGSPREAD || PAGES[i].id[0] == G_RTYPE || PAGES[i].id[0] == G_SHPITCH))))
        return 0;                                       /* .. and GLO's SIDECHAIN (the DUCK is hidden); its five effect pages CHORUS, DELAY 1/2, DELAY 2/2, REVERB 1/2, REVERB 2/2 only with core.h LRRY_FX_SENDS 0 (kept in the table) */
    if (page_empty(&PAGES[i]))                        /* item 158 (owner: no empty pages): a page that would show no card at all is not in the page order (DUCK 2/2 with SOURCE OFF; */
        return 0;
    if (PAGES[i].graph == GR_SMIX && PAGES[i].id[0] == XW_BASE + X_DBLVL)   /* MIXER: DIRT B (owner 2026-11-25): with DIRT B's TYPE OFF no page */
        return XV(TSEL, X_DBTYPE) != 0;
    if (PAGES[i].graph == GR_SMIX && PAGES[i].id[0] == XW_BASE + X_DALVL)   /* GLO > MIXER: DIRT (layout A, 2026-11-24): its cards hide with their unit's TYPE OFF, the page with both OFF (item 158: no empty pages) */
        return XV(TSEL, X_DATYPE) != 0;                 /* MIXER: DIRT A: with DIRT A's TYPE OFF no page */
    if (page_twin_sub(i))   /* TWIN MOD, TWIN CHAIN (cloud job H): filter 2's, skipped by the page buttons and SELECT while its TYPE is OFF
                                                         * (twin_on; TWIN FILTER, the page with the TYPE switch, is always there); the footer's page count counts the visible ones only (ui_graph.c page_parts) */
        return twin_on(TSEL);
    return 1;
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_visible(i))   /* (L/RRY: the first page that shows; a family whose first pages are hidden) */
            return i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* the screen reader's protocol (announce.c, MPL-2.0, Charles Vestal's fm1-base; unchanged copy). The firmware build hooks it to USB
 * (lrry.c, ANN_HOOKED); every other build that has the UI (host tests, the emulator until it hooks it) gets a send that never sends */
#ifndef ANN_HOOKED
static int ann_wire_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; return -1; }
#endif
#include "announce.c"

/* transient message in the top bar, right of the transport and the BPM: a + b. also said to a listening screen reader (at once,
 * cutting off what it was saying; a leading icon byte is not text) */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    {
        const char *t = a;
        while (*t && (uint8_t)*t < 0x20u)
            t++;
        ann_say(t, b, ANN_NOW);
    }
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
    ui.msg2[0] = 0;
}

static void ui_message(const char *s) { ui_say(s, ""); }
/* item 152 A: a redraw of the SAME page and layout whose values changed (a patch load, the TYPE, the fader's colour): force = 2. Everything is drawn again but the BG
 * between the strips and cards is NOT filled first (ui_draw.c draw_frame): that fill went to the panel before the cards and the picture landed on it, and the whole
 * body blinked on every change. Any other reason (a page, a layer, a dialog, a theme with a new background) sets force = 1 and still fills; 1 wins over 2 */
static void ui_refresh(void)
{
    if (!ui.force)
        ui.force = 2;
}
/* a message led by an icon: its first byte (ui_draw.c draw_head draws the icon, then the words) */
#define MSG_NOFILE "\x01"                      /* the no-file icon (ICON_X_NOFILE) */

/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || transport_req == 1u || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}


/* parameter locks: the parameter of HOME's control k (filter A's CUT and RES, ATTACK, RELEASE) if it can be locked, 0xFF = none.
 * L/RRY 1.0 (change list B.8): the page remembered for the old hold-a-step gesture (ui.plk_src) is removed with the gesture;
 * PARAMETER LOCKS' + ADD starts on this (ui_events.c ev_fix) */
static uint32_t lock_id(uint32_t k)
{
    static const uint8_t HOME_KNOB[4] = {P_FREEA, P_FREEB, P_ATK, P_REL};
    uint32_t id = HOME_KNOB[k & 3u];
    return id < 256u && motion_param(id) && mod_lock_ok(TSEL, id) ? id : 0xFFu;   /* (1.1: only what the matrix offers for this part now) */
}

static uint8_t pl_pend_on;                       /* PATCHES: a cursor place waits for its load (K1 accelerated, pl_step below) */
static void ev_enter(void);
static void page_entered(void)
{
    const page_t *pg;
    pg = cur_page();
    if (pg->graph == GR_EVENTS)      /* PARAMETER LOCKS: + ADD on the SEQ cursor's step */
        ev_enter();
    song.seq_mode = pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.act = 0;
    pl_pend_on = 0;
    ui.force = 1;
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && st->n; }

static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->probability = 0;
}

/* LEN (1.5, Discussions #178, #173): a NOTE step's length on the piano roll is the step and the TIE steps after it
 * (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer: the steps after it
 * become clean TIEs (a REST or an empty step; it stops at the next step holding notes, a REST's kept ones too,
 * which stays, and at LEN);
 * shorter: its last TIEs become RESTs (step_clear). The steps' locks stay. Returns the length it got */
static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--)
        step_clear(&t->step[i + n - 1u]);
    for (; n < want && i + n < len && !t->step[i + n].n; n++) {
        step_clear(&t->step[i + n]);
        t->step[i + n].time = ST_TIE;
    }
    return n;
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* a page button tapped (1.2, Discussion #153: SEQ STEP <-> PARAMETER LOCKS, GLO: CLOCK (L/RRY: no SONG page, no song mode),
 * SAVE USER -> PRESETS -> PATTERNS -> PROJECT -> TOOLS (1.5, #173; L/RRY: PATCHES PATTERNS TOOLS, SPEC 3.6)
 * to 1.4.1 the last); HOME: home_tap). From another
 * family the family's page shown last (SAVE: USER); one that is not the family's any more (a page that moved, as GLOBAL
 * and SYSTEM in 1.2), or not shown for this track, gives the family's first */
static uint32_t page_next(int32_t dir)              /* the family's next (dir > 0) / previous visible page, wrapping */
{
    uint32_t n, i = ui.page, fam = cur_page()->fam;
    for (n = 0; n < NPAGES; n++) {
        i = dir > 0 ? (i + 1u) % NPAGES : (i + NPAGES - 1u) % NPAGES;
        if (PAGES[i].fam == fam && page_visible(i)) break;
    }
    return i;
}
static void open_family(uint32_t fam)
{
    if (cur_page()->fam == fam) {          /* same button again: next page */
        ui.page = (uint8_t)page_next(1);
    } else if (fam == FAM_SAVE) {
        /* L/RRY 0.2.2: SAVE opens the page that fits: PATTERNS from the sequencer (SEQ's pages), else by the output MODE:
         * the PATCHES; TOOLS never. SELECT moves between them */
        uint32_t i, want = cur_page()->fam == FAM_SEQ ? GR_PATS : GR_BROWSE;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].graph == want) break;
        ui.page = (uint8_t)i;
    } else {
        uint32_t i = ui.fam_last[fam];
        ui.page = (uint8_t)(i && i < NPAGES && PAGES[i].fam == fam && page_visible(i) ? i : page_first(fam));
    }
    ui.fam_last[fam] = ui.page;
    page_entered();
}

/* L/RRY 3.5: the main page. HOME's round is MORPH, MORPH SET, MODE (FAM_TRK's pages, in PAGES order; 0.2.14: no OVERVIEW; 0.2.25: the MIXER is GLO's); power-on, a tap of HOME from another page and leaving the menu open the page
 * MENU > CONTROL > HOME OPENS says (ui_home_pg; MORPH unless changed) */
static void go_main_to(uint32_t want)
{
    ui.page = (uint8_t)page_first(FAM_TRK);
    (void)want;                                         /* (L/RRY: HOME opens its first page; there is no second one) */
    ui.fam_last[FAM_TRK] = ui.page;
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    page_entered();
}
static void go_main(void) { go_main_to(ui_home_pg < HP_COUNT ? ui_home_pg : HP_MORPH); }

/* The SELECT knob (SPEC 1.2): the previous / next sub-page of the screen shown, wrapping: the family's pages, the order
 * its button's taps go round (open_family). HOME's round: its pages, round (SELECT right from MODE goes to MORPH, left from MORPH to MODE) */
static void page_select(int32_t dir)
{
    uint32_t i;
    if (cur_page()->fam == FAM_TRK) {
        uint8_t pg[8];
        uint32_t m = 0, at = 0;
        for (i = 0; i < NPAGES && m < sizeof pg; i++)
            if (PAGES[i].fam == FAM_TRK && page_visible(i))
                pg[m++] = (uint8_t)i;
        if (!m)
            return;
        for (i = 0, at = 0u; i < m; i++)
            if (pg[i] == ui.page)
                at = i;
        at = (at + (dir > 0 ? 1u : m - 1u)) % m;
        if (pg[at] == ui.page)
            return;                                   /* (owner 2026-11-24 / 2026-11-29 "fix all": HOME with one page shown: SELECT went round to the same page and redrew the whole screen, a flicker) */
        ui.page = pg[at];
        ui.fam_last[FAM_TRK] = ui.page;
        page_entered();
        return;
    }
    i = page_next(dir);
    if (i != ui.page) {
        ui.page = (uint8_t)i;
        ui.fam_last[PAGES[i].fam] = ui.page;
        page_entered();
    }
}

/* HOME tapped: from another page MORPH; then MORPH SET, MODE, MIXER, and MORPH again (0.2.14: no OVERVIEW after MIXER). HOME's
 * pages are FAM_TRK's, in PAGES order, always from the first (none remembered). Held: the menu (ui_input) */
static void home_tap(void)
{
    uint32_t i = ui.page + 1u;
    if (cur_page()->fam != FAM_TRK) {
        go_main();
    } else if (i < NPAGES && PAGES[i].fam == FAM_TRK) {
        open_family(FAM_TRK);                         /* (on HOME's page again: the next one) */
    } else {
        go_main_to(HP_MORPH);                         /* (the last page, MIXER: round to MORPH) */
    }
}

/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n)
            return 0;
    return 1;
}

/* One-step UNDO of a load. A sound load (a preset, TOOLS INIT, the
 * editor's PRESET / G_ENGSEL / UP_LOAD) changes the sound only; a pattern load (SAVE > PATTERNS) changes
 * the steps and the pattern parameters only. Each first copies the track as it was; SAVE held 0.7 s
 * swaps back what the loads changed (held again: the loads again), so steps recorded after a sound
 * load, or a sound edited after a pattern load, stay as they are. One copy for all tracks: the last
 * load wins. Loads in a row on one track with nothing changed in between (the PRESETS knob through the
 * list, one pattern after the other, an editor audition) keep the copy from before the first, so the
 * undo goes back past the whole browse. Not snapshotted: power-on, projects.
 * 1.1.5: a lock or automation edit by hand (a step held and a knob turned, a step's locks cleared, SEQ > PARAMETER LOCKS)
 * takes the copy too (UNDO_MOT: SAVE held puts the track's motion back, the sound and the steps stay; motion_undo_take).
 * A sound load keeps the track's motion (load_end); a pattern load drops it all (the steps it was on are gone) */
enum { UNDO_SOUND = 1, UNDO_PAT = 2, UNDO_MOT = 4 };
static struct {
    uint8_t has;                 /* 1 = a copy is held, 0 = nothing to undo */
    uint8_t keep;                /* the track is as the last load left it (undo.after): a next load keeps the copy */
    uint8_t what;                /* UNDO_SOUND | UNDO_PAT: what the loads since the copy changed (undo_swap) */
    uint8_t preset, user, patn;
    int16_t p[P_COUNT];
    uint8_t fx[NFXP];            /* the effect settings (core.h FXP_ID): a patch's since 2026-11-22 */
    step_t step[NSTEP];
    motion_store_t motion_backup; /* one track only, swaps with the shared event pool on undo */
    uint32_t after;              /* track_sig right after the last load */
    uint32_t pat;                /* pat_sig of the copy */
    uint32_t t_ms;               /* time of the last load (the editor's SETs after it belong to it) */
} undo __attribute__((section(".pool")));   /* (main loop only: off the audio code's .bss) */
static uint8_t undo_depth;       /* loads nest : the outer one counts;
                                  * lrry_init / project_load raise it to take no copy at all */
static uint32_t pat_sig;   /* steps_sig of the pattern the last pattern load put into each track: such
                                  * steps, untouched, are replaced by the next pattern without asking */
static uint8_t pat_last;   /* that pattern's list index + 1, 0 = none */
static uint8_t load_mo;          /* .. the track's motion paused while the sound changes: bit 0 set, bit 1 it was ON */
static uint8_t hold_keep;        /* HOLD as it acted when the load began (arp_hold: 0 off, 1 ARP, 2 ALL): a HOLD that is on stays on through a
                                  * patch change (owner 2026-12-02: "make sure that the rec button stays on hold if I switch a patch"); param_kept_on
                                  * and ds_arp leave it in place, so the audio never sees it off in between */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)      /* the sound, the steps */
{
    uint8_t id[2] = {t->preset, t->user};
    uint8_t fx[NFXP];
    uint32_t h, k = 0u;
    fxp_get(fx);
    h = fnv(fnv(fnv(steps_sig(t), t->p, P_COUNT * sizeof t->p[0]), id, 2), fx, NFXP);   /* (2026-11-22: and the patch's effect settings) */
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
static uint32_t motion_sig(const track_t *t)     /* the track's motion only (the sound moves while it plays) */
{
    uint32_t h = 2166136261u, k = 0u;
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}

/* load_begin, the copy taken: a pattern load drops the track's motion (its steps go); a sound load pauses it (PLAY
 * OFF while the sound changes under it) and load_end turns it back on */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & UNDO_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_mo = (uint8_t)(1u | (motion_enabled(t) ? 2u : 0u));
    motion_set_enabled(t, 0);
}

static void load_begin(track_t *t, uint32_t what)
{
    if (what & UNDO_SOUND)
        pl_pend_on = 0;                           /* (no cursor place waits for a load) */
    if (undo_depth++)
        return;
    hold_keep = (uint8_t)arp_hold(t);
    motion_restore(t);
    if (undo.keep && undo.has && !(undo.what & UNDO_MOT) && track_sig(t) == undo.after) {
        undo.what |= (uint8_t)what;               /* browsing on: the copy from before the first load stays */
        load_motion_hold(t, what);
        return;
    }
    undo.has = 1u;
    undo.what = (uint8_t)what;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    fxp_get(undo.fx);
    memcpy(undo.step, t->step, sizeof undo.step);
    undo.pat = pat_sig;
    undo.patn = pat_last;
    motion_snapshot_track(t, &undo.motion_backup);
    load_motion_hold(t, what);
}

static void load_end(track_t *t)
{
    if (--undo_depth)
        return;
    hold_keep = 0;
    if (load_mo & 1u) {                           /* L/RRY 1.1: a sound load: the routes of the retired DEST cards move into the matrix (same sound), then the empty slots show the preselected pairs at amount 0 (mod.c) */
        (void)mod_legacy_move(t);
        mod_preselect(t);
    }
    mod_compact(t);                               /* (0.2.24: a sound with gaps in its matrix is packed as it loads, before the morph's ends are taken: sound-identical) */
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
        ui.patch_hi_t0 = fm1_ms ? fm1_ms : 1u;           /* every sound load (program change, preset step, browse): the footer's patch label in the accent colour for UI_PATCH_HI_MS (ui_draw.c draw_foot) */
        t->p[P_PAN] = 0;                          /* (owner 2026-12-04: PATCH PAN "should be in the dead center at all times on every single patch": every patch load puts it in the middle) */
        morph_rebase(t);                          /* L/RRY: the MORPH's ends belong to the sound before (morph.c) */
        lrry_mcut = 0, lrry_mcut_snap = 1;        /* (2026-12-02: at once, no glide over the new patch) (owner 2026-12-01: "cutoff macro doesn't reset on the fm-1": the MORPH page's CUTOFF knob back to the middle with every new patch, as the Force's macros) */
        if ((load_mo & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
    }
    motion_rebase(t);
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

/* the editor's SET right after a load on the selected track (an audition: G_ENGSEL, then the patch's
 * values): part of that load, the copy from before it stays */
static void load_extend(track_t *t)
{
    if (undo.keep && undo.has && !(undo.what & UNDO_MOT) && fm1_ms - undo.t_ms < 1500u) {
        undo.after = track_sig(t);
        undo.t_ms = fm1_ms;
    }
}

/* 1.1.5: a lock / automation edit by hand on track t is about to happen: the undo copy of the track as it is (as
 * ui_tools.c tl_undo_take, UNDO_MOT: the swap puts back its motion only). A knob turned on (the same tag, not 0:
 * the same knob of the same gesture), on the same track, nothing else changed and less than 1.5 s apart, shares the
 * copy from before its first detent; tag 0 (an add, a delete, a clear, a kind) always takes its own.
 * motion_undo_done after each */
static uint32_t undo_mot_tag;
/* what an edit's copy compares (undo.after): the motion; with the steps (UNDO_PAT: step_undo_take) the steps too */
static uint32_t edit_sig(const track_t *t) { return undo.what & UNDO_PAT ? motion_sig(t) ^ steps_sig(t) : motion_sig(t); }
static void edit_undo_take(track_t *t, uint32_t tag, uint32_t what)
{
    if (tag && tag == undo_mot_tag && undo.keep && undo.has && undo.what == what &&
        edit_sig(t) == undo.after && fm1_ms - undo.t_ms < 1500u)
        return;
    undo_mot_tag = tag;
    undo.has = 1u;
    undo.what = (uint8_t)what;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    fxp_get(undo.fx);
    memcpy(undo.step, t->step, sizeof undo.step);
    undo.pat = pat_sig;
    undo.patn = pat_last;
    motion_snapshot_track(t, &undo.motion_backup);
    undo.keep = 0;
}
static void motion_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT); }
/* 1.2: a step's CHANCE / RATCH edited on SEQ > PARAMETER LOCKS (ui_events.c): the swap puts back the steps (and LEN DIV
 * SWING GATE, as copied) and the motion, the sound stays. motion_undo_done after each, as for a lock */
static void step_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT | UNDO_PAT); }
static void motion_undo_done(track_t *t)
{
    undo.after = edit_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static int param_kept(uint32_t i);
/* The global SCALE / ROOT / OFF-SCALE KEYS (core.h) <-> their settings bytes (ui_scale_set, ui_root_set). Every frame (ui_input.c), and at once
 * after a menu change: a RAM value changed since the last sync (the SCL pages, the quick layer) is written to the bytes and saved ~2 s later
 * (morph_settings' timer); a byte changed from outside (power-on, a settings import) is read. An unknown value reads as the default */
static uint32_t scale_pack(void)
{
    return 0x80u | ((uint32_t)scale_g & 15u) | (offscale_g == OS_PLAY ? 0x40u : 0u) | (uint32_t)(root_g % 12) << 8;
}
static uint32_t scale_last = 0xFFFFFFFFu;
static void scale_sync(void)
{
    uint32_t ram = scale_pack(), by = (ui_scale_set & 0x80u) ? (ui_scale_set & 0xCFu) | (uint32_t)ui_root_set << 8 : 0x80u;   /* (unflagged: the defaults) */
    if (ram != scale_last && scale_last != 0xFFFFFFFFu) {           /* changed here */
        scale_gen++;
        ui_scale_set = (uint8_t)(ram & 0xFFu);
        ui_root_set = (uint8_t)(ram >> 8);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (by != ram || scale_last == 0xFFFFFFFFu) {            /* changed outside, or the first look */
        scale_g = (int16_t)(by & 15u);
        offscale_g = (uint8_t)((by & 0x40u) ? OS_PLAY : OS_SNAP);
        root_g = (int16_t)((by >> 8) % 12u);
        scale_gen++;
    }
    scale_last = scale_pack();
}
/* WIDTH (L/RRY 0.2.23; fx.c width_stage): song.ms[] (WIDTH 0..200 %; core.h G_WD) <-> the settings record's bytes
 * favorites.snd[15][18..21] (ui_ms_set; bytes of the FX layer's key map, retired in 0.2.2, that nothing has read since): [18] the tag MS_TAG, [19] WIDTH, [20] (0.2.25: the SATURATOR's DRIVE of 0.2.23 / 0.2.24, removed: never read, written 0), [21] BASS MONO + 1 (0.2.24; 0 = the default, ON at 200 Hz). DEVICE settings like COMP: no Without the tag (every older record: 0, or what the old key map left) the bytes are the defaults (WIDTH 100 %:
 * the stage off); a value out of range reads as its default. As cmp_sync: written only when changed here (saved ~2 s later), read when changed from outside (power-on,
 * a backup restore), every frame (ui_input.c); the audio side gets wd_sel */
#define ui_ms_set (&favorites.snd[15][18])
#define MS_TAG 0xB7u
static uint32_t ms_last = 0xFFFFFFFFu;
static uint32_t ms_pack(void) { return (uint32_t)song.ms[0] | (uint32_t)song.bm << 16; }
static uint8_t ms_glob = 0xFFu;                       /* (2026-11-27) the EFFECTS mode at the last look: 1 GLOBAL, 0 PATCH or OFF, 0xFF not looked yet */
static void ms_sync(void)
{
    uint8_t *b = ui_ms_set;
    if (fx_mode_get() != 2u) {                         /* (2026-11-27) EFFECTS PATCH (or OFF): WIDTH and BASS MONO are the patch's (core.h FXP_ID), as every effect setting is. The
                                                         * unit's copy below is GLOBAL's own: it is neither written (a patch load with another WIDTH rewrote the settings sector
                                                         * ~2 s later, every time) nor read (at power-on it overrode the first patch's) */
        song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);
        song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
        ms_last = ms_pack();
        ms_glob = 0;
        wd_sel = (uint8_t)song.ms[0];
        return;
    }
    if (ms_glob == 0u) {                               /* (2026-11-27) just switched to EFFECTS GLOBAL: the copy takes the values as they sound now (nothing jumps) */
        song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);
        song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
        b[0] = (uint8_t)MS_TAG, b[1] = (uint8_t)song.ms[0], b[2] = 0, b[3] = (uint8_t)(song.bm + 1);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
        ms_last = ms_pack();
        ms_glob = 1;
        wd_sel = (uint8_t)song.ms[0];
        return;
    }
    ms_glob = 1;
    uint32_t w = b[0] == MS_TAG && b[1] <= 200u ? b[1] : (uint32_t)WD_DEF, ram;
    uint32_t m = b[0] == MS_TAG && b[3] >= 1u && b[3] <= BM_N + 1u ? b[3] - 1u : (uint32_t)BM_DEF;   /* 0.2.24 BASS MONO, a device setting: [21] = setting + 1, 0 (and no tag) = the default, ON at 200 Hz */
    song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);                  /* (an editor or a stray write: in range) */
    song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
    ram = ms_pack();
    if (ms_last != 0xFFFFFFFFu && ram != ms_last) {                   /* changed here */
        b[0] = (uint8_t)MS_TAG, b[1] = (uint8_t)song.ms[0], b[2] = 0, b[3] = (uint8_t)(song.bm + 1);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ram != (w | m << 16) || ms_last == 0xFFFFFFFFu) {   /* changed outside, or the first look */
        song.ms[0] = (int16_t)w;
        song.bm = (int16_t)m;
    }
    ms_last = ms_pack();
    wd_sel = (uint8_t)song.ms[0];
}
/* param_kept for the sound loaded into track t: a load never touches the global scale (core.h), and no patch holds one */
static int param_kept_on(const track_t *t, uint32_t i) { (void)t; return param_kept(i) || (i == P_AHOLD && hold_keep); }   /* (HOLD on: kept through the load, hold_keep) */
static void ds_seq_back(track_t *t);              /* (upreset.c: a patch's lent sequencer pattern back) */

/* What the loads changed (undo.what) and the copy change places, so again = the loads again. L/RRY save flow
 * (2026-10-11): SAVE held is SAVE OVER now (ui_input.c patch_save_ask); this stays the EDIT layer's OCT- (ui_layer.c). The sound: the preset and its parameters (not param_kept); the pattern: the steps and LEN
 * DIV SWING GATE. The mix (LEVEL PAN MUTE) stays: no load changes it */
static void undo_swap(void)
{
    track_t *t;
    uint32_t i;
    if (!undo.has) {
        ui_message("NOTHING TO UNDO");
        return;
    }
    t = &trk;
    motion_restore(t);
    motion_store_t current_motion;
    motion_snapshot_track(t, &current_motion);
    if (motion_replace_track(t, &undo.motion_backup) != 0) {
        ui_message("PARAMETER LOCKS FULL");
        return;
    }
    undo.motion_backup = current_motion;
    fm1_irq_off();                                /* the audio ISR must not see half a sound */
    if (undo.what & UNDO_SOUND) {
        uint8_t pr = t->preset, u = t->user;
        panic_req |= 1u;
        t->preset = undo.preset;
        t->user = undo.user;
        undo.preset = pr;
        undo.user = u;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept_on(t, i) || (i >= P_AMODE && i <= P_AORDER)) {   /* (2026-11-27: the arp's eight too: a load sets the patch's own arp (ds_arp, L/RRY 1.0), so the undo puts
                                                                                * the old patch's arp back with it; it brought the old patch back with the new one's ARP MODE, RATE, GATE, SWING.
                                                                                * With ARP KEEPS RUNNING the load left the arp alone: both copies hold the same, nothing moves) */
                int16_t v = t->p[i];
                t->p[i] = undo.p[i];
                undo.p[i] = v;
            }
        {                                         /* (2026-11-22: the patch's effect settings with it) */
            uint8_t fx[NFXP];
            fxp_get(fx);
            fxp_put(undo.fx);
            memcpy(undo.fx, fx, NFXP);
        }
    }
    if (undo.what & UNDO_PAT) {
        uint32_t ps = pat_sig;
        uint8_t pn = pat_last;
        pat_sig = undo.pat;
        undo.pat = ps;
        pat_last = undo.patn;
        undo.patn = pn;
        for (i = P_SLEN; i <= P_SGATE; i++) {
            int16_t v = t->p[i];
            t->p[i] = undo.p[i];
            undo.p[i] = v;
        }
        for (i = 0; i < NSTEP; i++) {
            step_t s = t->step[i];
            t->step[i] = undo.step[i];
            undo.step[i] = s;
        }
    }
    fm1_irq_on();
    undo.keep = 0;                                /* the next load copies the track as it is now */
    if (undo.what & UNDO_SOUND)
        morph_rebase(t);                          /* L/RRY: another sound, the MORPH starts from it (morph.c) */
    if (t == TSEL)
        sync_reload = 1;
    ui_message("UNDO/REDO");
    ui.force = 1;
}

/* one step of the pattern tables' format (a note 0 = rest; flags 1 accent, 2 slide, 4 tie): PATTERNS[] (the slots' defaults, patslot.c), user presets */
static void pat_make_step(step_t *s, uint8_t n, uint8_t fl)
{
    s->note[0] = n;
    s->note[1] = s->note[2] = s->note[3] = 0;
    s->n = n ? 1 : 0;
    s->time = (fl & 4u) ? ST_TIE : n ? ST_NOTE : ST_REST;
    s->flags = n ? (fl & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0;
    s->vel = n ? 96 : 0;
    s->probability = 0;
}
/* a 16-step pattern (user presets' format) into steps 1..16, the rest empty, LEN 16 */
static void load_pat16(track_t *t, const uint8_t *note, const uint8_t *flags)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        pat_make_step(&t->step[i], i < 16u ? note[i] : 0, i < 16u ? flags[i] : 0);
    t->p[P_SLEN] = 16;
}


static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
}

/* SAVE > PATTERNS: ONE list of L/RRY's 32 pattern slots ("P01".."P32") for the whole device, all overwritable, none empty
 * (patslot.c). The 32 default patterns (PATTERNS[]: seq.c, SPEC 3.7) are installed in the slots as ordinary content
 * ("P03 OFFBEAT"); no second list exists (the arp's SEQ mode plays the part's own steps, which came from a slot or were played).
 * SAVE writes the selected part's pattern into the slot, ERASE gives the slot's default back. The patterns inside user
 * sounds are not listed (a sound still carries one). A slot holds all 64 steps with its LEN, DIV, SWING, GATE and QUANTIZE. The notes are
 * loaded as they are: the defaults are C4 (60) + an offset, so they also serve the SEQUENCER arp as it is;
 * SCL TRANS / OCT transpose what plays */
static uint32_t pat_count(void) { return PS_SLOTS; }

static void pat_label(uint32_t n, char *tag, char *name)   /* tag: 4 bytes ("P03"), name: 13 ("OFFBEAT"; "SAVED" if it has none) */
{
    ps_label(tag, n % PS_SLOTS);
    ps_name(n % PS_SLOTS, name);
    if (!name[0])
        str_cpy(name, "SAVED", 13);
}

static void pat_load(track_t *t, uint32_t n)
{
    load_begin(t, UNDO_PAT);
    ps_load_trk(t, n);
    pat_sig = steps_sig(t);
    pat_last = (uint8_t)(n + 1u);
    load_end(t);
    ui.force = 1;
}

/* a pattern load would throw away steps of the user's (recorded, edited, from a project): ask first */
static int pat_needs_confirm(const track_t *t)
{
    return !seq_is_empty(t) && steps_sig(t) != pat_sig;
}

static uint32_t pat_pick(void)                   /* ui.ppick inside the list (user presets may be gone) */
{
    uint32_t n = pat_count();
    return ui.ppick < n ? ui.ppick : n - 1u;
}

/* SAVE > PATTERNS LOAD: slot n into track t, "LOADED P03 OFFBEAT" */
static void pat_load_ui(track_t *t, uint32_t n)
{
    char tag[4], nm[13], b[20];
    pat_label(n, tag, nm);
    pat_load(t, n);
    str_cpy(b, tag, sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
    ui_say("LOADED ", b);
}

/* SAVE > PATTERNS SAVE: the selected part's pattern into the slot picked under the name the NAME screen gave it
 * (ui_name.c NK_PATTERN; "SAVED P03"; "PATTERN LIST FULL" when it does not fit the slot's object); ERASE: the slot's default back
 * ("ALREADY DEFAULT" when it holds it). Both
 * at once, while playing too: the flash write follows when nothing plays (patslot.c ps_poll) */
static void pslot_save_ui(uint32_t k, const char *name)
{
    char l[4];
    ps_label(l, k);
    switch (ps_save_trk(TSEL, k, name)) {
    case 0:
        break;
    case 2:
        ui_message("PATTERN LIST FULL");
        return;
    default:
        ui_message("SAVE ERROR");
        return;
    }
    pat_last = (uint8_t)(pat_pick() + 1u);   /* (the part now plays what the slot holds) */
    pat_sig = steps_sig(TSEL);
    ui_say("SAVED ", l);
    ui.force = 1;
}
/* the track's settings, not the sound's: what a sound load (a preset,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the MIXER; 0.2.19: LEVEL is the player's mixer level, the sound's loudness is P_TRIM, which a load sets), the arpeggiator (ARP, ARP 2),
 * the chord keys (CHRD, VOIC; not id 27, KEY TRK, nor id 28, TRANSPOSE, which are the sound's), the pattern parameters (LEN, DIV, SWING, GATE; 1.2: QUANTIZE). (L/RRY: the SLICER
 * insert's ids were kept too; it is removed, its ids P_FREEA..D are not) */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE && i != P_KTRK && i != P_RES2 && i != P_DRV2 && i != P_TRANS) ||   /* (L/RRY 1.1, owner 2026-10-27: TRANSPOSE, id 28, is the PATCH's: a load sets it, a save stores it, undo swaps it) */   /* (0.2.21: id 27, once QNT, is the multimode filter's KEY TRK: part of the sound; ids 25 and 26, once ROOT and SCALE, are the TWIN FILTER's RES 2 and DRIVE: part of the sound too) */
           i == P_CHRD || i == P_VOIC || i == P_SQNT || i == P_SDIR;   /* (P_SDIR: the SEQUENCE's DIRECTION, a patch lends it with its pattern) */
}

/* L/RRY patches and the arp: every patch sets the part's arp (L/RRY 1.0, owner: a patch restores its own arp state, OFF as well):
 * a unit sound's arp pairs, or the defaults (OFF) when it has none; a stored patch's AK block (upreset.c up_load), or the defaults. The load keeps the
 * part's own arp settings (P_AMODE .. P_AORDER) aside; the next patch loaded gives them back first, unless the arp was changed since (then the change
 * stays: the player's) and then sets its own. The global GLO > MODULES ARP switch still kills every arp. */
_Static_assert(P_AORDER == P_AMODE + 7, "the arp's eight ids in a row");
static uint8_t ds_lent;
static int16_t ds_arp_was[8], ds_arp_set[8];
/* ov: a stored patch's own arp (upreset.c: its AK block, the eight values, or the defaults); 0: the unit's sound s's (its pairs, else the defaults) */
/* L/RRY 1.1 (owner, ARP_SEQ_RUN_SWITCH_V1.md, option B): with MODULES ARP on KEEPS RUNNING, a patch without an arp of its own (MODE OFF, or a unit sound without DSF_ARP; INIT too) leaves the part's arp
 * exactly as it is: no give-back of the lent one, no new one, and the chord keys and the sequencer pattern stay as well (ds_keys, ds_seq_back and ds_seq_lend skip while ds_kept is set).
 * A patch with an arp of its own takes over as ever. FOLLOWS PATCH (the default): everything as before. ds_arp is the first of the four calls of a load and sets ds_kept for the others */
static uint8_t ds_kept;
static int ds_has_arp(const ds_sound_t *s, const int16_t *ov) { return ov ? ov[0] != 0 : s && (s->flags & DSF_ARP) != 0u; }
static void ds_arp(track_t *t, const ds_sound_t *s, const int16_t *ov)
{
    uint32_t i;
    int16_t *a = &t->p[P_AMODE];
    ds_kept = (uint8_t)(((mods_keep & MODK_ARP) != 0u) && !ds_has_arp(s, ov));
    if (ds_kept)
        return;
    if (ds_lent) {
        if (!memcmp(a, ds_arp_set, sizeof ds_arp_set))
            memcpy(a, ds_arp_was, sizeof ds_arp_was);
        ds_lent = 0;
    }
    if (ov || s) {
        int16_t nb[8];                                /* the new arp built aside, then put in at once: a kept HOLD never reads OFF */
        memcpy(ds_arp_was, a, sizeof ds_arp_was);
        if (ov)
            memcpy(nb, ov, sizeof nb);
        else {
            int16_t tmp[P_COUNT];
            memcpy(tmp, t->p, sizeof tmp);
            for (i = 0; i < 8u; i++)
                tmp[P_AMODE + i] = TP[P_AMODE + i].def;
            ds_put(s, tmp, 1);
            memcpy(nb, &tmp[P_AMODE], sizeof nb);
        }
        if (hold_keep)                                /* HOLD on stays on (hold_keep): ALL as it was; ARP on a patch with no arp latches the keys (ALL), as REC does */
            nb[P_AHOLD - P_AMODE] = (int16_t)(hold_keep == 1u && !nb[0] ? 2 : hold_keep);
        memcpy(a, nb, sizeof nb);
        memcpy(ds_arp_set, a, sizeof ds_arp_set);
        ds_lent = 1;
    }
}

/* the same for the chord keys (P_CHRD, P_VOIC; DSF_KEYS): a pad may set chord keys. No scale: it is the instrument's (core.h) */
static const uint8_t DS_KEYID[2] = {P_CHRD, P_VOIC};
static uint8_t ds_klent;
static int16_t ds_key_was[2], ds_key_set[2];
static void ds_keys(track_t *t, const ds_sound_t *s, const int16_t *ov)   /* ov: a patch's own CHRD VOIC (as ds_arp) */
{
    uint32_t i;
    if (ds_kept)                                        /* (ARP KEEPS RUNNING and this patch has no arp: the chord keys stay) */
        return;
    if (ds_klent) {
        for (i = 0; i < 2u; i++)
            if (t->p[DS_KEYID[i]] == ds_key_set[i])
                t->p[DS_KEYID[i]] = ds_key_was[i];
        ds_klent = 0;
    }
    if (ov || s) {
        for (i = 0; i < 2u; i++) {
            ds_key_was[i] = t->p[DS_KEYID[i]];
            t->p[DS_KEYID[i]] = TP[DS_KEYID[i]].def;
        }
        if (ov)
            for (i = 0; i < 2u; i++)
                t->p[DS_KEYID[i]] = ov[i];
        else
            ds_put(s, t->p, 2);
        for (i = 0; i < 2u; i++)
            ds_key_set[i] = t->p[DS_KEYID[i]];
        ds_klent = 1;
    }
}

/* L/RRY's sound pi (sounds.c; pi modulo the count): the sound only (not the steps, not param_kept: the mixer LEVEL stays; but the sound's TRIM,
 * its loudness, and its arp: ds_arp) */
static void apply_preset_to(track_t *t, uint32_t pi)
{
    uint32_t n = ds_count(), i;
    const ds_sound_t *s;
    load_begin(t, UNDO_SOUND);
    panic_req |= 1u;       /* MONO/POLY may change: release what sounds */
    panic_keep |= 1u;      /* (a sound load: ARP KEEPS RUNNING may keep the arp's note list, seq.c) */
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    t->preset = (uint8_t)(n ? pi % n : 0u);
    s = ds_get(t->preset);
    for (i = 0; i < P_COUNT; i++)                     /* INIT: the sound's parameters to their defaults (a sound */
        if (!param_kept_on(t, i))                     /* sounds the same after any edit) */
            t->p[i] = param_desc_of(i)->def;
    ext_defaults(t);                                  /* .. the extension slots too (ext.h: TWIN, SUB, CYCLE values; the sound's pairs on top) */
    if (s)
        ds_put(s, t->p, 0);
    {                                                 /* the sound's effect settings (2026-11-22; sounds.c ds_fx) */
        uint8_t fx[NFXP];
        uint32_t has = (uint32_t)ds_fx(t->preset, fx);
        if (!has)
            fxp_defaults(fx);
        fx_chain_conv(t->p, fx, has);                 /* (a sound written before the effect chain: its sends to MIXes) */
        fxp_put(fx);
    }
    ds_arp(t, s, 0);
    ds_keys(t, s, 0);
    if (!ds_kept && !(mods_keep & MODK_SEQ))
        ds_seq_back(t);                               /* (a lent sequencer pattern back: upreset.c; not while the arp or SEQ KEEPS RUNNING) */
    load_end(t);
}

#ifndef IRQW_BEGIN                                      /* (bench timing from audio.c; a host test that has no audio.c: nothing) */
#define IRQW_BEGIN() ((void)0)
#define IRQW_END(k) ((void)0)
#endif
/* INIT: the defaults and the first sound (power-on, INIT SOUND), with the audio IRQ off: the ISR never sees half a sound */
static void init_sound_at(track_t *t, uint32_t pi)
{
    load_begin(t, UNDO_SOUND);
    {
    IRQW_BEGIN();
    fm1_irq_off();
    apply_preset_to(t, pi);
    fm1_irq_on();
    IRQW_END(0);
    }
    load_end(t);
}
static void init_sound_of(track_t *t) { init_sound_at(t, 0); }
static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = param_desc_of(i)->def;
    ext_defaults(t);
    track_defaults_steps(t);
}

/* INIT (the SOUND INIT dialog, the INIT page): the defaults and the first sound, then KEY TRK at the new-sound default (0.2.22: a BASS sound sets 0 itself) */
static void init_sound(void)
{
    init_sound_of(TSEL);
    TSEL->p[P_KTRK] = TP[P_KTRK].def;
    TSEL->p[P_E2FLT] = 40;                       /* L/RRY 1.1 (owner): a NEW / INIT sound has the FILTER ENV to MULTI CUTOFF depth +40 (inaudible at the open cutoff, it works as soon as the cutoff is turned down); a loaded sound keeps its own, so no stored sound changes */
    TSEL->p[P_BGUARD] = 1;                       /* BASS GUARD ON in a NEW / INIT sound (owner 2026-12-02: "make the bass guard default on on init"); a loaded sound keeps its own */
}


/* PATCHES (SPEC 3.6, 0.2.17): ONE list of 128 SLOTS, in slot order #1..#128. A slot is its saved record, else the unit's sound at that
 * browse position (upreset.c, the slot layer sl_*): there is no other kind of entry, no empty place and no tail. The PRESETS knob, the
 * PATCHES page and MIDI program change all step this list. A part whose sound is in no slot (the editor's; or its slot
 * was overwritten) is at no place of it: total is returned (the browser shows "--", a step goes
 * to the first / last entry) */

/* PATCHES > TYPE (KNOB 2): ALL, FAV (favorites.filter, as up to 1.1.5) or one category (1.2, Discussion #90: BASS ..
 * OTHER, category.c): the list mode 0 ALL, 1 FAV, 1 + CAT_* a category. The category is kept with the settings (ui_lcat: 0 = none;
 * a larger byte than a category reads ALL; favorites.filter stays 0 / 1 for the editor and backups); the PRESETS knob and page
 * browse that list. The filters look at what the slots hold now */
#define ui_lcat (favorites.snd[15][11])
#define LIST_N (1u + CAT_N)                              /* ALL FAV BASS LEAD PAD PLUCK KEYS PERC FX OTHER ARP */
static uint32_t list_mode(void) { return favorites.filter ? 1u : ui_lcat && ui_lcat < LIST_N - 1u ? 1u + ui_lcat : 0u; }
static void list_set(uint32_t m)
{
    pl_pend_on = 0;
    favorites.filter = m == 1u;
    ui_lcat = (uint8_t)(m >= 2u && m < LIST_N ? m - 1u : 0u);
}
static const char *list_name(uint32_t m)
{
    return m == 0u ? "ALL" : m == 1u ? "FAV" : CAT_NAME[(m - 1u) % CAT_N];
}
/* FAV is the slot's flag (favorites.c: the bits of the 128 slots): it stays through a save and a restore */
static int list_fav(uint32_t k) { return favorite_has(k); }
static int list_keep(uint32_t k)
{
    uint32_t m = list_mode();
    return m == 1u ? list_fav(k) : m ? sl_cat(k) == m - 1u : 1;
}
/* the category of the sound track t plays: its slot's, else its sound's (the editor's default) */
static uint32_t track_cat(const track_t *t)
{
    uint32_t s = slot_of(t);
    return s < UP_SLOTS ? sl_cat(s) : preset_cat(t->preset);
}

/* place of the selected part's slot in the list shown (*total its length); total when its sound is in no slot or not in this TYPE */
static uint32_t preset_pos(uint32_t *total)
{
    uint32_t s = slot_of(TSEL), k, n = 0, pos = 0xFFFFFFFFu;
    for (k = 0; k < UP_SLOTS; k++) {
        if (!list_keep(k)) continue;
        if (k == s) pos = n;
        n++;
    }
    *total = n;
    return pos == 0xFFFFFFFFu ? n : pos;
}
static uint32_t preset_at(uint32_t n)                    /* place n of the list shown -> its slot; UP_SLOTS past the end */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (list_keep(k) && !n--) return k;
    return UP_SLOTS;
}
static void preset_go(uint32_t n);
/* PATCHES (SPEC 3.6): the cursor is the place of the slot the selected part plays; K1 steps on and loads it. */
/* L/RRY 0.2.16 (KNOB ACCEL ON): K1 on PATCHES steps the cursor by the turn speed (accel, ui_input.c: x2..x8 over this list of 128 places) and loads
 * ONLY THE SOUND IT ENDS ON: an accelerated step moves the cursor (pl_pend) and loads nothing; the load follows PL_SETTLE_MS after the last step
 * (pl_poll, every frame), so a fast turn never loads the sounds it passes. A single step (a slow turn, KNOB ACCEL OFF) loads at once as before. */
#define PL_SETTLE_MS 150u
static uint16_t pl_pend;                                 /* its place index */
static uint32_t pl_pend_t;                               /* the fm1_ms it loads at */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static uint32_t pl_cursor(uint32_t *total)               /* place index, 0xFFFFFFFF = the sound is not in this TYPE */
{
    uint32_t n, pos = preset_pos(&n);
    *total = n;
    if (pl_pend_on && pl_pend < n)
        return pl_pend;
    return pos < n ? pos : 0xFFFFFFFFu;
}
static void pl_go(uint32_t i)                            /* place i (< total): its slot loads */
{
    pl_pend_on = 0;
    preset_go(i);
}
static void pl_commit(void)                              /* the waiting place loads now */
{
    uint32_t total;
    if (!pl_pend_on)
        return;
    (void)pl_cursor(&total);
    if (pl_pend < total)
        pl_go(pl_pend);
    pl_pend_on = 0;
}
static void pl_poll(void)                                /* every frame */
{
    if (!pl_pend_on)
        return;
    if (cur_page()->graph != GR_BROWSE || ui.menu)       /* the page was left: the cursor place is dropped, nothing loads */
        pl_pend_on = 0;
    else if ((int32_t)(fm1_ms - pl_pend_t) >= 0)
        pl_commit();
}
/* K1 / PRESETS: role = the knob's accel role, or 0xFF for no acceleration. steps = the signed detents of this read. KNOB ACCEL OFF (or role 0xFF): one place
 * per read in the direction of the turn, loaded at once, round the ends, exactly as before. */
static void pl_step(uint32_t role, int32_t steps)
{
    uint32_t total, cur = pl_cursor(&total);
    int32_t s = steps > 0 ? 1 : -1, t;
    if (!total) {
        ui_message(list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST");
        return;
    }
    if (role != 0xFFu && (ui_prefs & PREF_ACCEL))
        s = accel(role, steps, (int32_t)total);
    if (s == 1 || s == -1 || cur >= total) {
        pl_go(cur >= total ? (s > 0 ? 0u : total - 1u) : (cur + (s > 0 ? 1u : total - 1u)) % total);
        return;
    }
    t = (int32_t)cur + s;                                /* a faster step: no wrap, no load until the turn settles */
    t = t < 0 ? 0 : t >= (int32_t)total ? (int32_t)total - 1 : t;
    pl_pend_on = 1;
    pl_pend = (uint16_t)t;
    pl_pend_t = fm1_ms + PL_SETTLE_MS;
    ui_refresh();
}
/* the slot the cursor is on (also a place a fast turn waits on, pl_pend); UP_SLOTS: none (the list shown is empty, or the part's sound is in no slot of it) */
static uint32_t pl_cursor_slot(void)
{
    uint32_t total, cur = pl_cursor(&total);
    return cur < total ? preset_at(cur) : UP_SLOTS;
}

/* FAV of the selected part's slot (a sound in no slot has no flag: the card says NO SLOT) */
static int preset_favorite(void)
{
    uint32_t s = slot_of(TSEL);
    return s < UP_SLOTS && list_fav(s);
}
static void preset_mark(int on)
{
    uint32_t s = slot_of(TSEL);
    if (s >= UP_SLOTS) {
        ui_message("NO SLOT");
        return;
    }
    if (favorite_set(s, on)) {
        ui_refresh();
        settings_save();
    }
}

/* the pattern the selected track's sound suggests: its slot in the SAVE > PATTERNS list (a unit preset's PAT(n) =
 * slot n), or -1 (a user sound's own pattern is not in the list) */
static int32_t preset_pat_hint(void)
{
    return -1;                                          /* (L/RRY's sounds suggest no pattern: sounds.c) */
}

static void preset_hinted(void)                     /* after a sound load: SAVE > PATTERNS starts at the suggested pattern */
{
    int32_t h;
    if ((h = preset_pat_hint()) >= 0)
        ui.ppick = (uint8_t)h;
    ui_refresh();
}

static void preset_go(uint32_t n)                    /* load place n of the list shown into the selected track (the sound only) */
{
    uint32_t k = preset_at(n);
    if (k < UP_SLOTS)
        sl_load(k);
    preset_hinted();
}

/* L/RRY (SPEC 4.2a): a PROGRAM CHANGE midi_control.c midi_pc queued, run here in the main loop.
 * A sound for part pi: program n = patch slot n (#n + 1), bank 0 and bank 1 alike (0.2.17: one list of slots; the banks were two lists before);
 * whatever TYPE the PATCHES page shows (a program number must not move with a browsing filter); loaded as the PRESETS knob loads it
 * (load_begin / load_end: the part's notes off, the MORPH at A from the new sound), the part's other settings kept,
 * the selection too (the load's functions work on the selected part: it is pointed at the part for the load only).
 * The patch label at the bottom left shows what was loaded (ui_draw.c draw_foot: it is drawn in the accent colour for UI_PATCH_HI_MS after a sound load, ui.patch_hi_t0 set in load_end) */
static void sound_label(const track_t *t, char *b);  /* (ui_draw.c: "#12 FOLD BASS") */
static void pc_recall(uint32_t prog, uint32_t bank)
{
    if (bank > 1u || prog >= UP_SLOTS)
        return;
    (void)sl_load(prog);
    sync_reload = 1;
    ui_refresh();
}
static void pc_poll(void)                            /* every main-loop pass: the recalls waiting, in order */
{
    while (pcq_r != pcq_w) {
        uint32_t q = pcq_buf[pcq_r % PCQ_N];
        pcq_r = (uint8_t)(pcq_r + 1u);
        pc_recall((q >> 8) & 0x7Fu, q >> 16);
    }
}

static void preset_step(int32_t direction)   /* direction: the signed detents of the PRESETS knob; KNOB ACCEL ON speeds a fast turn (owner 2026-11-27) */
{
    uint32_t total, cur = preset_pos(&total);
    int32_t s;
    if (!total) { ui_message(list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST"); return; }
    s = accel(EN_PRESET, direction, (int32_t)total);
    if (s == 1 || s == -1 || s == 0 || cur >= total) {
        preset_go(cur >= total ? (direction > 0 ? 0 : total - 1) :
                  (cur + (direction > 0 ? 1u : total - 1u)) % total);
        return;
    }
    s = (int32_t)cur + s;                                /* a faster step: stops at the ends, no wrap (as PATCHES' K1) */
    preset_go((uint32_t)(s < 0 ? 0 : s >= (int32_t)total ? (int32_t)total - 1 : s));
}

/* Seven display rows. FAV and a category use a bounded window, not a repeating carousel.
 * Return total for an empty row; a current sound not in the list shows the start. */
static uint32_t preset_visible(uint32_t cur, uint32_t total, uint32_t row)
{
    uint32_t first, last;
    if (!total || row >= 7u) return total;
    if (!list_mode())
        return (cur + total * 4u + row - 3u) % total;
    first = cur < total && cur > 3u ? cur - 3u : 0u;
    last = total > 7u ? total - 7u : 0u;
    if (first > last) first = last;
    return first + row < total ? first + row : total;
}

#include "ui_events.c"                            /* SEQ > PARAMETER LOCKS: locks, events, CHANCE, RATCH as a list (an action page) */
#include "midi_learn.c"                           /* MIDI LEARN (1.5): GLO + D4, a knob, a CC */

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (SAVE > USER, PATTERNS, PROJECT, TOOLS, SEQ > PARAMETER LOCKS): the knobs pick,
 * OCT+ does it, OCT- cancels the picked action or goes HOME (ui_input.c). There OCT- / OCT+ do not
 * shift the octave */
static int go_id(uint32_t id) { return id == G_CLRSEQ || id == G_INITSND; }

static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    uint32_t c, m = 0;
    if (pg->graph == GR_EVENTS) return 16u;     /* PARAMETER LOCKS: no knob is an action; OCT+ by the row (ev_oct) */
    if (pg->graph == GR_TOOLS) return up_count() ? 7u : 3u;   /* CLEAR (the pattern), INIT (the sound), RESTORE (all slots; none when none holds a saved sound) */
    if (pg->graph == GR_PATS)
        return 6u;                               /* LOAD SAVE (K2, K3: a pattern slot P1..P16) */
    if (pg->scope == SC_GLOBAL)
        for (c = 0; c < 4u; c++)
            if (go_id(pg->id[c]))
                m |= 1u << c;
    return m;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet (PATTERNS: LOAD until another is picked) */
static uint32_t act_col(void)
{
    if (cur_page()->graph == GR_EVENTS) return 5u;
    return cur_page()->graph == GR_PATS && !ui.act ? 2u : ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    uint32_t id = cur_page()->id[c & 3u];
    if (cur_page()->graph == GR_EVENTS) return ev_act_name();
    if (cur_page()->graph == GR_TOOLS) {
        static const char *const actions[] = {"CLEAR", "INIT", "REVERT", ""};
        return actions[c & 3u];
    }
    if (cur_page()->graph == GR_PATS)
        return c == 2u ? "SAVE" : "ON";   /* K2 LOAD, K3 SAVE */
    return id == G_CLRSEQ ? "CLEAR" : "INIT";
}

/* the picked action would do something now (OCT+ breathes): another pattern, a saved slot, stopped for
 * a flash write, steps to clear */
static int act_ready(void)
{
    uint32_t c = act_col(), s = 0u, id;
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_EVENTS) return ev_act_ready();
    if (cur_page()->graph == GR_TOOLS)                  /* one case per column: CLEAR PAT, INIT, RESTORE ALL */
        return c == 0u ? !seq_is_empty(TSEL) || motion_count(TSEL) : c == 1u ? 1 : up_count() > 0u;
    if (cur_page()->graph == GR_PATS) {                 /* LOAD: another pattern; SAVE: any slot */
        if (c == 2u) return 1;
        return pat_last != pat_pick() + 1u || steps_sig(TSEL) != pat_sig;
    }
    id = cur_page()->id[c & 3u];
    if (id == G_CLRSEQ)
        return !seq_is_empty(TSEL);
    return 1;
}
