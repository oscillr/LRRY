/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the UI (firmware/src/ui*.c with the sound sources of hostsim.c;
 * the display and the HAL are stubs, the buttons and knobs are driven through them):
 *   MIDI IN    MENU > MIDI > MIDI IN (ROUT): the channel, note-offs follow their note-ons, an overflow releases the held notes.
 *   MENU       the tabs and their rows, the settings, the prefs, FLAT as the only look, USB LEVEL, SAVE's page, the CPU bar.
 *   LEDS       the idle glow, the idle animation, the scale LEDs.
 *   HEADER     the A / B letter's room, the REC mark in the footer, the CELL pages and their cards (items 152 .. 164).
 *   USB SERIAL #67: MENU > USB SERIAL ON (default, the descriptors as before) / OFF (audio + MIDI only, class 0):
 *              the menu, the settings, the descriptor at boot (built with the console, as the firmware: LRRY_CDC).
 * Built and run by tests/run_tests.sh. */
#ifndef LRRY_CDC
#define LRRY_CDC 1                                    /* (as src/lrry.c: the console built in, MENU > USB SERIAL) */
#endif
#include <stddef.h>
#include <stdint.h>
/* L/RRY 1.1 (item 127): the grid cards (ui_draw.c draw_card_grid) keep a hash, not "LABEL|VALUE|UNIT", in ui.col, so a test reads a card from the texts drawn in its rectangle:
 * GFX_HOOK_TEXT records every text with its ink box while txt_on is set (card_text / card_is / card_hid below). Only the tests that ask (UI_TEXT_CAPTURE, or this file's own main) build the hook. */
#if defined(UI_TEXT_CAPTURE) || !defined(UI_TEST_NO_MAIN)
#define TXT_MAX 600
static struct { int16_t x0, y0, x1, y1; char s[40]; const void *f; int16_t rx0, rx1, cw; } txt_log[TXT_MAX];   /* (f: the face it was drawn in, item 152; rx0 / rx1 / cw: the ink on its canvas and the canvas width, item 158) */
static int32_t txt_cw;                                  /* (item 158: the width of the canvas the next text is drawn on) */
static const void *txt_face;                            /* .. set by GFX_HOOK_PEN just before GFX_HOOK_TEXT */
static uint32_t txt_grid_now(void);                     /* (the grid the page being drawn uses: grid_on, read when a canvas is blitted) */
static uint32_t txt_n, txt_pend, txt_grid;                        /* the texts so far; the first one of the canvas not yet blitted (its box is in canvas coordinates until then) */
static int txt_on;
static void txt_hook(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const char *s)
{
    if (txt_on && txt_n < TXT_MAX) {
        uint32_t i;
        txt_log[txt_n].x0 = (int16_t)x0; txt_log[txt_n].y0 = (int16_t)y0; txt_log[txt_n].x1 = (int16_t)x1; txt_log[txt_n].y1 = (int16_t)y1;
        txt_log[txt_n].f = txt_face;
        txt_log[txt_n].rx0 = (int16_t)x0; txt_log[txt_n].rx1 = (int16_t)x1; txt_log[txt_n].cw = (int16_t)txt_cw;
        for (i = 0; s[i] && i < 39u; i++)
            txt_log[txt_n].s[i] = s[i];
        txt_log[txt_n].s[i] = 0;
        txt_n++;
    }
}
static void txt_blit(int32_t x, int32_t y)             /* the canvas goes to the screen at (x, y): its texts get their screen boxes */
{
    if (txt_on && txt_grid_now())
        txt_grid = txt_grid_now();
    for (; txt_pend < txt_n; txt_pend++) {
        txt_log[txt_pend].x0 = (int16_t)(txt_log[txt_pend].x0 + x); txt_log[txt_pend].x1 = (int16_t)(txt_log[txt_pend].x1 + x);
        txt_log[txt_pend].y0 = (int16_t)(txt_log[txt_pend].y0 + y); txt_log[txt_pend].y1 = (int16_t)(txt_log[txt_pend].y1 + y);
    }
}
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) (txt_cw = (int32_t)cv_w, txt_hook((x0), (y0), (x1), (y1), (s)))
#define GFX_HOOK_PEN(y, f) (txt_face = (f))
#define GFX_HOOK_BLIT(x, y, r0) txt_blit((int32_t)(x), (int32_t)(y))
#define GFX_HOOK_BEGIN() (txt_pend = txt_n)
#define GFX_HOOK_PIXELS(n) ((void)0)
#endif
#define main hostsim_main
#include "hostsim.c"
#undef main

/* ------------------------------------------------------------ HAL stubs --- */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static uint8_t fm1_led_scl[FM1_NCOL], fm1_led_root[FM1_NCOL];   /* (0.2.9 rev. 2: the keyboard's sets at their levels, */
static uint8_t fm1_led_kout[FM1_NCOL], fm1_led_ktop[FM1_NCOL];   /* hal/fm1_input.h fm1_led_key_levels) */
#define FM1_LED_KL_FULL 240u
static uint32_t host_kl[5];                       /* .. the levels the UI asked for: out, scale, root, played peak, played trough */
static uint32_t host_pu_ms = 99u, host_pu_ph;
static void fm1_led_pulse(uint32_t ms, uint32_t ph) { host_pu_ms = ms; host_pu_ph = ph; }
static void fm1_led_key_levels(uint32_t o, uint32_t s, uint32_t r, uint32_t t, uint32_t l) { host_kl[0] = o; host_kl[1] = s; host_kl[2] = r; host_kl[3] = t; host_kl[4] = l; }
static uint32_t host_dim_lo;                      /* hal/fm1_input.h: the glow MENU > LEDS asked for (1: LOW) */
static void fm1_led_dim_level(uint32_t lo) { host_dim_lo = lo; }
static int host_anim;                             /* hal/fm1_input.h: the power-on sweep running (it has the LEDs) */
static int host_idle, host_idle_glow;             /* .. the idle animation (1.2: MENU > ANIM IDLE) running, its glow */
static int fm1_led_anim_on(void) { return host_anim || host_idle; }
static void fm1_led_idle_start(uint32_t glow) { host_idle = 1; host_idle_glow = (int)glow; }
static int fm1_led_idle_on(void) { return host_idle; }
static void fm1_led_anim_stop(void) { host_anim = host_idle = 0; }
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks, host_pressed, host_notes;
static int32_t host_enc[7];
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
/* host_enc_late: detents the TIMER5 scan counts just after a read (#102: while ui_input runs); the next read has them */
static int32_t host_enc_late[7];
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = host_enc[e % 7u];
    host_enc[e % 7u] = host_enc_late[e % 7u];
    host_enc_late[e % 7u] = 0;
    return s;
}
static void (*host_wdt_hook)(void);                /* (a test's: time passing in a blocking loop, as panel_setup's) */
static void fm1_wdt_feed(void) { if (host_wdt_hook) host_wdt_hook(); }
static void (*host_irq_hook)(int on);              /* (tests/loadcost_test.c: times the interrupts-off windows of the main loop) */
static void fm1_irq_off(void) { if (host_irq_hook) host_irq_hook(0); }
static void fm1_irq_on(void) { if (host_irq_hook) host_irq_hook(1); }
static uint16_t host_screen[240 * 240];
/* #181 a blank frame: while host_fl_on, every write of a frame is watched (host_fl_begin .. host_fl_end); a pixel that
 * shows, between two writes, a value that is neither the one before the frame nor the one after (a fill of the
 * background before a canvas lands over it) flashed */
static uint8_t host_fl_on, host_fl_n[240 * 240];
static uint16_t host_fl_was[240 * 240], host_fl_mid[240 * 240];
static void host_put(uint32_t k, uint16_t v)
{
    if (host_fl_on) {
        if (!host_fl_n[k])
            host_fl_was[k] = host_screen[k];
        else if (host_screen[k] != host_fl_was[k] && host_fl_n[k] < 2u)
            host_fl_mid[k] = host_screen[k], host_fl_n[k] = 2;   /* (2: an in-between value kept) */
        if (!host_fl_n[k])
            host_fl_n[k] = 1;
    }
    host_screen[k] = v;
}
static void host_fl_begin(void) { memset(host_fl_n, 0, sizeof host_fl_n); host_fl_on = 1; }
static uint32_t host_fl_end(uint32_t y0, uint32_t y1)   /* the rows y0..y1-1: pixels that flashed */
{
    uint32_t k, n = 0;
    host_fl_on = 0;
    for (k = y0 * 240u; k < y1 * 240u; k++)
        n += host_fl_n[k] == 2u && host_fl_mid[k] != host_screen[k];
    return n;
}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
#ifdef UI_FILL_HOOK
    UI_FILL_HOOK(x, y, w, h);                     /* (tests/ui_render.c: what a fill covers is gone) */
#endif
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            host_put((y + j) * 240u + x + i, (uint16_t)((c >> 8) | (c << 8)));
}
static void lcd_sync(void) {}
/* MENU > SCREEN OFF (lcd.c lcd_power / lcd_wake_now): what the panel was told, in order (0 off: DISPOFF, SLPIN;
 * 1 SLPOUT; 2 DISPON; 3 lcd_wake_now), with the time; host_bl the panel showing (the backlight itself stays on: PA2 is
 * the key matrix's /OE too, lcd.c lcd_power) */
static uint32_t host_pw_n, host_pw[256], host_pw_ms[256];
static int host_bl = 1;
static void host_pw_log(uint32_t s)
{
    if (host_pw_n < 256u) { host_pw[host_pw_n] = s; host_pw_ms[host_pw_n] = fm1_ms; }
    host_pw_n++;
    host_bl = s != 0u;
}
static void lcd_power(uint32_t s) { host_pw_log(s); }
static void lcd_wake_now(void) { host_pw_log(3u); }
/* (the HOME oscilloscope's buffer, scope_buf: fx.c, with hostsim.c) */
static uint32_t host_blit_rows;                    /* rows blitted (what a frame draws) */
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    host_blit_rows += h;
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++) host_put((y + j) * 240u + x + i, p[j * w + i]);
}
static struct { uint32_t stage, erase_max_us; } lrry_dbg;   /* (audio.c's; erase_max_us: the TEST screen, 0.2.11) */
#ifndef LRRY_FLASH
#define LRRY_FLASH 0
#endif
#if LRRY_FLASH                                        /* (a test of the stores on simulated NOR: tests/patslot_test.c;
                                                          * it gives the flash hooks below) */
static uint32_t irq_save(void);
static void irq_restore(uint32_t f);
static uint32_t fl_jedec_ram(void);
static void fl_plain_window_init(void);
#define FL_FAR(fn) (fn)
static uint8_t flash_ok;                                 /* (storage_hw.c's) */
#endif
#include "lrry_version.h"
#ifndef LRRY_VERSION_SHOWN
#define LRRY_VERSION_SHOWN LRRY_VERSION_STR
#endif
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
static int at_home(void) { return cur_page()->fam == FAM_TRK; }   /* HOME's round (MORPH, MORPH SET, MODE, MIXER); the OVERVIEW screen (ui.home) is gone */
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/twin_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"
#if LRRY_FLASH
#include "../firmware/src/storage.c"
#endif
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"

/* names the firmware no longer has (the SCALE quick layer, PATCHES' RESTORE dialog): kept only so that the tests which include this file compile */
enum { LAYER_SCL = LAYER_N, CF_RESTORE = CF_HOLD_PSLOT + 100 };
/* the parameter ids that no EDIT page shows any more (core.h PL_*) */
static int ui_id_retired(uint32_t id)
{
    return id == PL_ED_FX || (id >= PL_FM1_ATK && id <= PL_FM4_LEVEL) || (id >= PL_LN0 && id <= PL_LN7) || (id >= P_FREEA && id <= P_FREED);
}
static int check(const char *what, int ok)
{
    printf("ui: %-74s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

/* main.c lrry_init */
static void ui_power_on(void)
{
    uint32_t i;
    memset(&trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    ms_glob = 0xFFu;                              /* (2026-11-27: and the EFFECTS mode not looked at yet: a power-on) */
    ms_last = 0xFFFFFFFFu;                        /* (0.2.23 WIDTH: the RAM is gone, the first frame reads the settings bytes: a zeroed song.ms is no setting of WIDTH 0) */
    memset(&ui, 0, sizeof ui);
    page_over = 0;                                /* (no layer's knobs; roll_settle's test page gone) */
    cin_left = cin_total = 0;                     /* (no count-in) */
    memset(&nm, 0, sizeof nm);                    /* NAME closed */
    proj_name[0] = 0;
    memset(&favorites, 0, sizeof favorites);
    ml_off();                                     /* (MIDI LEARN off, nothing learned) */
    midi_map_ready = 0;                           /* (the MIDI MAP as at power-on: the shipped list, loaded at its first use) */
    memset(&undo, 0, sizeof undo);
    memset(&mph, 0, sizeof mph);                   /* L/RRY 4b: the MORPH as at power-on (.bss): nothing rolled, */
    memset(&morph, 0, sizeof morph);              /* SELECTED, no MIDI action queued, the CC triggers armed */
    mq_r = mq_w = mq_lost = 0;
    memset(midi_morph_fired, 0, sizeof midi_morph_fired);
    scale_g = 0; root_g = 0; offscale_g = OS_SNAP; scale_last = 0xFFFFFFFFu;   /* the global scale: the settings bytes are 0 (favorites cleared above): CHROMATIC, C, SNAP */
    memset(&pat_last, 0, sizeof pat_last);
    up_ram_reset();                                      /* (L/RRY: no patch stored; the PATCH store, upreset.c) */
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    undo_depth++;
    track_defaults(&trk);                               /* main.c lrry_init */
    apply_preset_to(&trk, 0);
    track_defaults_steps(&trk);
    pat_sig = steps_sig(&trk);
    pat_last = 0;
    undo_depth--;
    
    go_main_to(HP_MORPH);
    ui.force = 1;
    panel = PANEL_DEFAULT;
    settings.palette = UI_GREY_INDEX;
    palette_set(UI_GREY_INDEX);
    transport_req = 0;
    panic_req = 0;
    mi_r = mi_w = midi_in_overflow = 0;
    memset(midi_sel_on, 0, sizeof midi_sel_on);
    memset(midi_ch, 0, sizeof midi_ch);
    memset(&midi_owners, 0, sizeof midi_owners);
    memset(&midi_bend_q8, 0, sizeof midi_bend_q8);
    memset(&midi_bend_target, 0, sizeof midi_bend_target);
    memset(kb_chn, 0, sizeof kb_chn);                   /* chord.c: no key, MIDI chord or last chord */
    memset(mchord, 0, sizeof mchord);
    memset(&chord_last, 0, sizeof chord_last);
    memset(kb_sw, 0, sizeof kb_sw);                     /* (item 144: no STRUM tone waits, nothing held back by the voices' start limit: .bss at power-on) */
    memset(&vs_qn, 0, sizeof vs_qn);
    memset(&vs_n, 0, sizeof vs_n);
    kb_layer = 0;                                       /* no layer key held */
    mods_off = 0;                                       /* L/RRY 0.2.14 GLO > MODULES: the audio side's copy as at power-on (.bss; the settings say ON) */
    kb_mask = layer_bits();                             /* (ui_input sets it every frame) */
    memset(&lys, 0, sizeof lys);
    settings_hold = HOLD_DEF;
    fm1_in.buttons = fm1_in.notes = 0;
    memset(&motion, 0, sizeof motion);                  /* (main.c: no motion at power-on) */
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    motion_base_valid = motion_full = 0;
    memset(&scrn, 0, sizeof scrn);                        /* MENU > SCREEN OFF: on, idle from now (main.c) */
    scrn.idle = fm1_ms;
    kb_asleep = 0;
    panel_moved = 0;
}
/* card slot drawn with MOTION's mark (ui_draw.c card_mot: its icon, or a long label in the theme colour) */
static int card_motion(uint32_t slot) { return (card_mot >> slot) & 1u; }

/* one UI frame (input, then the drawing on the stub display) */
static void frame(void)
{
    host_ticks += 16000u;
    fm1_ms += 16u;
    ui_input();
    ui_draw();
}
static void press(uint32_t label)                 /* a tap: down, a frame, up, a frame */
{
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    frame();
}
static void frames(uint32_t ms) { uint32_t i; for (i = 0; i < ms / 16u; i++) frame(); }
#if defined(UI_TEXT_CAPTURE) || !defined(UI_TEST_NO_MAIN)
/* L/RRY 1.1 (item 127): what card c shows now = the texts drawn inside its rectangle (ui_draw.c grid_geo) by a full redraw of the screen (ui.force). The old cache key "LABEL|VALUE|UNIT"
 * is gone for the grid pages: card_is(c, "LABEL|VALUE|UNIT|..") asks that the label, the value and the unit (the fields that are not empty; a card's own \n is a space on the screen) were drawn
 * in the card; card_hid(c): nothing is drawn in it (or the old \x7f mark of a hidden card). */
static char ct_s[10][40];
static uint32_t ct_n;
static uint32_t txt_grid_now(void) { return grid_on; }
static void screen_read(void)                           /* a full redraw of the screen, every text with its box in txt_log */
{
    oct_show_t0 = 0;                                    /* (the OCTAVE overlay of a late octave press covers the page for 1.5 s: read the page, not it) */
    ui.force = 1;
    txt_n = txt_pend = txt_grid = 0;
    txt_on = 1;
    frame();
    txt_on = 0;
}
/* the pages drawn on the background (SEND FX, MODULES ..): the texts in the rows y0 .. y1 of the body, as one hash (what is shown there changed or not), and whether one text is there */
static uint32_t rows_sig(int32_t y0, int32_t y1)
{
    uint32_t i, h = 2166136261u;
    screen_read();
    for (i = 0; i < txt_n; i++)
        if (txt_log[i].y0 >= y0 && txt_log[i].y1 <= y1)
            h = str_hash(h, txt_log[i].s);
    return h;
}
static int rows_has(int32_t y0, int32_t y1, const char *f)
{
    uint32_t i;
    screen_read();
    for (i = 0; i < txt_n; i++)
        if (txt_log[i].y0 >= y0 && txt_log[i].y1 <= y1 && !strcmp(txt_log[i].s, f))
            return 1;
    return 0;
}
static void card_read(uint32_t c)
{
    int32_t gx = 0, gy = 0, gw = 0, gh = 0;
    uint32_t i;
    screen_read();
    ct_n = 0;
    if (!txt_grid)
        return;
    {   uint8_t keep = grid_on;
        grid_on = (uint8_t)txt_grid;
        grid_geo(c, &gx, &gy, &gw, &gh);
        grid_on = keep;
    }
    for (i = 0; i < txt_n && ct_n < 10u; i++)
        if (txt_log[i].x0 >= gx && txt_log[i].x1 <= gx + gw && txt_log[i].y0 >= gy && txt_log[i].y1 <= gy + gh)
            memcpy(ct_s[ct_n++], txt_log[i].s, 40);
}
static int card_has(const char *f)                     /* the field f is one of the texts, or two neighbours joined by a space (a two-line label: "PART 1" "CHANNEL"); case and spacing as drawn */
{
    uint32_t i;
    char j[82];
    for (i = 0; i < ct_n; i++) {
        if (!strcmp(ct_s[i], f))
            return 1;
        if (i + 1u < ct_n) {
            snprintf(j, sizeof j, "%s %s", ct_s[i], ct_s[i + 1u]);
            if (!strcmp(j, f))
                return 1;
        }
    }
    return 0;
}
static int card_match(uint32_t c, const char *spec)
{
    char f[40];
    uint32_t k = 0, i = 0;
    if (ui.col[c][0] == 0x7f)
        return 0;
    card_read(c);
    for (;; spec++) {
        if (*spec == '|' || !*spec) {
            f[i] = 0;
            if (f[0] && !card_has(f)) {
                if (getenv("CARD_DBG")) {   /* (a diagnostic for whoever reads a red card check: what was asked and what the card shows) */
                    uint32_t q;
                    printf("card %u: asked [%s]; drawn:", c, f);
                    for (q = 0; q < ct_n; q++)
                        printf(" [%s]", ct_s[q]);
                    printf("\n");
                }
                return 0;
            }
            i = 0;
            if (++k >= 3u || !*spec)
                break;
        } else if (i + 1u < sizeof f) {
            f[i++] = *spec == '\n' ? ' ' : *spec;
        }
    }
    return 1;
}
static int card_hidden(uint32_t c)
{
    if (ui.col[c][0] == 0x7f)
        return 1;
    card_read(c);
    return txt_grid && ct_n == 0u;
}
#else
static int rows_has(int32_t y0, int32_t y1, const char *f) { (void)y0; (void)y1; (void)f; return 0; }   /* (the includers that do not read the screen's texts never call the groups that do) */
#endif
static void btn_down(uint32_t label) { fm1_in.buttons |= 1u << panel.btn[label]; host_pressed |= 1u << panel.btn[label]; }
static void btn_up(uint32_t label) { fm1_in.buttons &= ~(1u << panel.btn[label]); }
static void hold(uint32_t label)                  /* held 0.8 s, then let go */
{
    uint32_t k;
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    for (k = 0; k < 52u; k++)
        frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    frame();
}
/* HOME held opens SETTINGS' list of the sections; the test then stands on a row of a section as if SELECT and OCT+ had brought it there */
static void settings_at(uint32_t row)
{
    hold(B_HOME);
    ui.menu_sel = (uint8_t)row;
    ui.menu = 1;
    ui.force = 1;
}
static void turn(uint32_t role, int32_t s)
{
    host_enc[panel.enc[role]] += s * panel.dir[role];
    frame();
    host_ticks += 200000u;                        /* (no knob acceleration between the turns) */
}
static void bpm_nudge(int32_t n)                  /* the tempo moved n (SELECT never does; GLO > CLOCK KNOB 1, MIDI clock, TAP) */
{
    song.g[G_BPM] = (int16_t)(song.g[G_BPM] + n);
    frame();
    host_ticks += 200000u;
}
static void stop_transport(void) { transport_req = 0; song.playing = 0; }
static int msg_is(const char *s) { return ui.msg_t && str_eq(ui.msg, s); }

static uint32_t go_page_missing;                  /* (a page L/RRY does not have: said, never past the table) */
static void go_page(uint32_t graph)               /* the page that draws graph */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph)
            break;
    if (i >= NPAGES) {
        fprintf(stderr, "go_page: no page draws graph %u\n", graph);
        go_page_missing++;
        return;
    }
    ui.page = (uint8_t)i;
    page_entered();
}
/* SEQ > AUTOMATION (1.2): its first row (PLAY, CLEAR); + ADD with id (a parameter, EV_CHANCE, EV_RATCH) on step */
static void go_auto_top(void)
{
    go_page(GR_EVENTS);
    ui.ev_row = 0;
    ui.ev_keep = 0;
}
static void go_auto_add(uint32_t id, uint32_t step)
{
    go_page(GR_EVENTS);
    ui.ev_row = 0xFFFFu;                          /* (ev_row: the last, + ADD) */
    ui.ev_keep = 0;
    ui.ev_id = (uint8_t)id;
    ui.ev_step = (uint8_t)step;
}
/* the row showing c (EVC), selected; 0: not listed */
static int auto_pick(uint32_t c)
{
    uint16_t rw[EV_ROWS];
    uint32_t n = ev_list(rw), r;
    for (r = 0; r < n && rw[r] != c; r++)
        ;
    if (r == n)
        return 0;
    ui.ev_row = (uint16_t)r;
    return 1;
}
/* the sound of a track: preset and the parameters that are not the track's own (param_kept) */
static int same_sound(const track_t *a, const track_t *b)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept(i) && a->p[i] != b->p[i])
            return 0;
    return a->preset == b->preset;
}

static uint32_t gated_notes(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].gate != 0;
    return n;
}

static void go_title(const char *title);
static int test_midi(void)
{
    int bad = 0;
    ui_power_on();
    midi_event(0x90, 0, 60, 100); midi_event(0x90, 9, 61, 100);
    bad += check("MIDI IN OWN CHANNEL (default): channel 1 -> the part, channel 10 ignored",
                 song.g[G_ROUTE] == 0 && MIDI_NOTE_AT(0, 60) == 1u && !MIDI_NOTE_AT(9, 61));
    frame(); bad += check("MIDI IN -> T1: no header message", !msg_is("MIDI IN -> T1"));
    song.g[G_ROUTE] = 1;
    midi_event(0x80, 0, 60, 0); midi_event(0x90, 3, 62, 100);
    bad += check("MIDI IN changed to ANY CHANNEL: the note-off releases its note, a note on channel 4 plays the part",
                 !MIDI_NOTE_AT(0, 60) && MIDI_NOTE_AT(3, 62) == 1u && midi_track(3) == &trk);
    midi_event(0x80, 3, 62, 0);
    bad += check("  .. and its note-off releases it", !MIDI_NOTE_AT(3, 62) && !gated_notes(&trk));
    ui_power_on();
    song.g[G_ROUTE] = 1;
    midi_event(0x90, 0, 61, 100);
    song.g[G_ROUTE] = 0;
    midi_event(0x80, 0, 61, 0);
    bad += check("a note across a MIDI IN change: its note-off still releases it",
                 !gated_notes(&trk) && !MIDI_NOTE_AT(0, 61));
    ui_power_on();
    trk.p[P_AMODE] = trk.p[P_AHOLD] = 1;         /* (L/RRY: one part; its ARP latched) */
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 0, 64, 100);
    song.playing = 1;
    {
        uint32_t i, held = 0;
        for (i = 0; i < MQ; i++) midi_in_event(0x643C9909u);
        midi_in_event(0x003C8908u);                      /* note-off lost to a full ring */
        events_block(CTL);
        for (i = 0; i < NVOICE; i++) held += trk.v[i].gate;
        bad += check("MIDI overflow releases held notes and latched ARP, keeps transport running",
                     !held && !trk.nheld && !trk.arp_phys && !MIDI_NOTE_AT(0, 60) &&
                     !MIDI_NOTE_AT(0, 64) && !midi_in_overflow && mi_r == mi_w && song.playing);
        midi_in_event(0x643D9009u);
        events_block(CTL);
        for (i = 0, held = 0; i < NVOICE; i++) held += trk.v[i].gate;
        bad += check("MIDI accepts a fresh note after overflow recovery (any voice: they rotate)", MIDI_NOTE_AT(0, 61) == 1u && held == 1u);
    }
    {   /* SETTINGS > MIDI holds CHANNEL and MIDI IN (were GLO > MIDI): the channel the setting it was (ui_input.c
         * midi_ch_*), MIDI IN the song's G_ROUTE, stored 0 / 1 as ever (OWN CHANNEL / ANY CHANNEL); GLO has no MIDI page any more */
        int16_t r0 = song.g[G_ROUTE];
        uint32_t i;
        int ok = 1;
        ui_power_on();
        hold(B_HOME);
        turn(EN_SELECT, 4); press(B_OCTUP);
        song.g[G_ROUTE] = 0;
        ok &= ui.menu == 1 && ui.menu_sel == MI_P1CH && menu_tab() == MTAB_MIDI;
        for (i = 0; i < 5u; i++) turn(EN_K1, 1);         /* (a detent a frame, as on the unit: a row steps once a frame) */
        ok &= midi_ch_get() == 5u && midi_pch == 5u && str_eq(menu_vname(MI_P1CH, menu_get(MI_P1CH)), "6");
        for (i = 0; i < 9u; i++) turn(EN_K1, -1);
        ok &= midi_ch_get() == 0u;                       /* (clamped at channel 1) */
        turn(EN_SELECT, 1); ok &= ui.menu_sel == MI_MIDIIN && str_eq(menu_vname(MI_MIDIIN, menu_get(MI_MIDIIN)), "OWN CHANNEL");
        turn(EN_K2, 1); ok &= song.g[G_ROUTE] == 1 && str_eq(menu_vname(MI_MIDIIN, menu_get(MI_MIDIIN)), "ANY CHANNEL");
        turn(EN_K2, -1); ok &= song.g[G_ROUTE] == 0 && midi_ch_get() == 0u;
        menu_close();
        for (i = 0; i < NPAGES; i++)                      /* GLO's MIDI, MIDI LEARN, MODULES and HOME's MORPH SET pages: hidden */
            ok &= !page_visible(i) || (PAGES[i].scope != SC_MIDI && PAGES[i].scope != SC_MODS && PAGES[i].graph != GR_MORPHSET);
        song.g[G_ROUTE] = r0;
        bad += check("SETTINGS > MIDI: CHANNEL (1..16, clamped) and MIDI IN OWN CHANNEL / ANY CHANNEL (G_ROUTE 0 / 1); no GLO MIDI, MIDI LEARN, MODULES or MORPH SET page", ok);
    }
    return bad;
}

static uint32_t go_title_missing;                 /* (main: a page asked for that L/RRY does not have is a failure) */
static void go_title(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    if (i >= NPAGES) {                             /* (a scene on a page L/RRY does not have: said, and the page stays; never past the table) */
        fprintf(stderr, "go_title: no page titled \"%s\"\n", title);
        go_title_missing++;
        return;
    }
    ui.page = (uint8_t)i;
    page_entered();
}
static uint32_t oct_leds_seen(int all)            /* over 1 s: the OCT LED bits lit at some point (all: throughout) */
{
    uint32_t k, any = 0, every = 3u | OCT_BREATH;
    for (k = 0; k < 64u; k++) {
        frame();
        any |= oct_leds();
        every &= oct_leds();
    }
    return all ? every : any;
}

/* key k of colour black (1) / white (0) at place p (seq.c key_place) */
static uint32_t key_at(int black, uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) == black && key_place(k) == p)
            return k;
    return 0;
}
static void tap_key(uint32_t k)                   /* a key down for a frame, then up */
{
    fm1_in.notes |= 1u << k;
    host_notes |= 1u << k;
    frame();
    fm1_in.notes &= ~(1u << k);
    frame();
}
static int test_screen(void)
{
    int bad = 0;
    ui_power_on();
    ui_say("STOP TO SAVE", "");
    ui.force = 1;
    ui_draw();
    bad += check("a message keeps the header's transport and BPM (drawn right of x 80)", ui.msg_t != 0);
    ui.uboot = 3;
    ui.menu = 1;
    ui.force = 1;
    ui_draw();
    bad += check("UPDATE MODE countdown drawn over the menu", ui.force == 0);
    ui.uboot = 0;
    ui.menu = 0;
    return bad;
}

static int32_t menu_value_w(uint32_t row, uint32_t v)  /* the width a row's value takes at the right (ui_menu.c menu_row) */
{
    const char *n = menu_vname(row, v);
    char b[8] = "0.4";
    if (!menu_valued(row))
        return 12;                                       /* (the chevron) */
    if (row == MI_ALGO && text_w(&AF_M, menu_label(row)) + MENU_VAL_GAP + text_w(&AF_M, n) > MR_VR - MR_LX) {   /* (L/RRY phase 56: a long name in its own two lines, ui_menu.c menu_row: the wider line) */
        const char *t = algo_name(algo_at(v), 0);
        char l1[24];
        uint32_t k = 0;
        while (t[k] && t[k] != '\n' && k + 1u < sizeof l1) { l1[k] = t[k]; k++; }
        l1[k] = 0;
        return text_w(&AF_M, l1) > text_w(&AF_M, t[k] ? t + k + 1 : "") ? text_w(&AF_M, l1) : text_w(&AF_M, t[k] ? t + k + 1 : "");
    }
    if (row == MI_HOLD || row == MI_TUNE)
        return text_w(&AF_S, row == MI_TUNE ? "Hz" : "s") + 3 + text_w(&AF_M, row == MI_TUNE ? n : b);
    if (menu_n(row) == 2u && (str_eq(n, "ON") || str_eq(n, "OFF")))
        return 26;                                       /* (the switch) */
    if (row == MI_COLOR)
        return 74 + 6 + text_w(&AF_M, n);
    return text_w(&AF_M, n);
}
#define MENU_FIT_GAP 8                                   /* (at least this much between a label and its value) */
static int menu_row_fits(uint32_t row, int print)
{
    const char *l = menu_label(row);
    char l1[24];
    uint32_t n = 0, v, k;
    int32_t wv = 0, w1, w2 = 0;
    while (l[n] && l[n] != '\n' && n + 1u < sizeof l1) { l1[n] = l[n]; n++; }
    l1[n] = 0;
    w1 = text_w(&AF_M, l1);
    if (l[n] == '\n')
        w2 = text_w(&AF_S, l + n + 1);
    k = menu_valued(row) ? (row == MI_TUNE ? 2u : menu_n(row)) : 1u;
    for (v = 0; v < k; v++) {                           /* (TUNE: its ends, "415.3" and "466.2" Hz) */
        int32_t w = menu_value_w(row, row == MI_TUNE ? (v ? TUNE_N - 1u : 0u) : v);
        if (w > wv) wv = w;
    }
    if (print)
        printf("    menu row %-12s label %3d / %3d, value %3d, room %3d\n", MI_NAME[row], w1, w2, wv, MR_VR - MR_LX);
    return w1 + MENU_FIT_GAP + wv <= MR_VR - MR_LX && w2 + MENU_FIT_GAP + wv <= MR_VR - MR_LX && str_len(MI_NAME[row]) <= 12u;
}
#if LRRY_CDC
#define MI_SER_ROW MI_SERIAL,                            /* (the USB SERIAL row exists in developer builds only: memory trim 1) */
#else
#define MI_SER_ROW
#endif
/* 1.0.5: the MENU in tabs (ui_menu.c, menu_items.c MI_TAB): every tab's rows in a run; ALGORITHM and PRESETS do nothing, SELECT walks
 * the rows across the tabs, any of KNOB 1..4 and OCT+ / OCT- change a value, OCT+ opens BUTTON MAP and ABOUT, HOME closes (OCT- not);
 * reopened at the same tab and row; the tabs slide with ANIM ON (only their strip drawn again), snap with ANIM OFF.
 * L/RRY 0.2.14 (rows of one or two units (a two-line label), at most MPAGE_UNITS (7) a page,
 * every label and its widest value fit the row (208 px between the label's pen and the value's right edge), every editor name at most
 * 12 characters, the tabs DISPLAY CONTROL AUDIO SYSTEM with the owner's rows; a tab with pages says "SYSTEM 1/2" in its pill */
static int test_menu_tabs(void)
{
    int bad = 0, ok = 1, fit = 1;
    uint32_t t, i, u, pg;
    /* SETTINGS' six sections of the list, their rows in the owner's order
     * (0xFF ends a list); PART FX stays hidden on L/RRY (menu_shown: no part effects) */
    static const uint8_t WANT[MTAB_COUNT][14] = {
#if LRRY_VELO
        {MI_KEYVEL, MI_AFTERT, MI_ALGO, MI_TUNE, 0xFF},
#else
        {MI_ALGO, MI_TUNE, 0xFF},
#endif
        {MI_CLICK, MI_CLKLVL, MI_COUNTIN, MI_CHADD, MI_PREVIEW, 0xFF},
        {MI_RSMART, MI_RARP, MI_RPITCH, 0xFF},
        {MI_ARP, MI_SEQ, MI_SENDS, 0xFF},
        {MI_P1CH, MI_MIDIIN, MI_MLEARN, 0xFF},
#if LRRY_TEST_MODE
        {MI_COLOR, MI_LEDS, MI_SCLLED, MI_ANIM, MI_SCROFF, MI_NOTESLEFT, MI_ACCEL, MI_HOLD, MI_RESTORE, MI_SER_ROW MI_TEST, MI_ABOUT, MI_ERASE, 0xFF},
#else
        {MI_COLOR, MI_LEDS, MI_SCLLED, MI_ANIM, MI_SCROFF, MI_NOTESLEFT, MI_ACCEL, MI_HOLD, MI_RESTORE, MI_SER_ROW MI_ABOUT, MI_ERASE, 0xFF},
#endif
        };
    static const char *const SEC[MTAB_COUNT] = {"PLAYING", "RECORDING", "MORPH", "MODULES", "MIDI", "SYSTEM"};
    for (t = 0; t < MTAB_COUNT; t++) {
        uint32_t f = mtab_first(t), e = mtab_end(t), n = 0, used[4] = {0, 0, 0, 0}, prev = 0xFFu;
        ok &= str_eq(MTAB_NAME[t], SEC[t]);
        for (i = 0; i < MI_COUNT; i++)                  /* its rows in one run (rows without a place may sit between) */
            ok &= MI_TAB[i] != t || (i >= f && i < e);
        for (i = f; i < e; i++) {
            if (!menu_shown(i))
                continue;
            ok &= WANT[t][n++] == i;                    /* (the owner's rows, in his order) */
            pg = menu_place(i, &u);
            ok &= pg < 4u && u + menu_units(i) <= MPAGE_UNITS && (menu_units(i) == 1u || menu_units(i) == 2u);
            if (pg < 4u) used[pg] += menu_units(i);
            if (prev != 0xFFu) {                        /* (each row after the one before it: same page further down, or the next page's top) */
                uint32_t u0, p0 = menu_place(prev, &u0);
                ok &= (pg == p0 && u == u0 + menu_units(prev)) || (pg == p0 + 1u && u == 0u);
            }
            prev = i;
            if (!menu_row_fits(i, 0)) {
                menu_row_fits(i, 1);
                fit = 0;
            }
        }
        ok &= WANT[t][n] == 0xFF;
        for (pg = 0; pg < mtab_pages(t); pg++)
            ok &= n == 0u || (used[pg] >= 1u && used[pg] <= MPAGE_UNITS);
        if (!ok) { printf("  section %u %s: rows differ\n", t, MTAB_NAME[t]); break; }
    }
    ok &= !menu_shown(MI_PANEL) && !menu_shown(MI_CPU);   /* (L/RRY: BUTMAP at power-on only; CPU METER retired) */
    ok &= mu_y(MPAGE_UNITS) - 1 + MP_PAD <= MK_Y - 6;    /* (a full page: the rows end 6 px above the key hints) */
    ok &= str_eq(menu_label(MI_ACCEL), "KNOB ACCELERATION") && str_eq(MI_NAME[MI_ACCEL], "KNOB ACCEL") && str_eq(menu_label(MI_LEDS), "LIGHTS") &&
          str_eq(menu_label(MI_RSMART), "SMART") && str_eq(menu_label(MI_P1CH), "CHANNEL");
    for (i = 0; i < MI_COUNT; i++) ok &= str_len(MI_NAME[i]) <= 12u;   /* (the editor's names) */
    ui_prefs = 0;
    bad += check("SETTINGS: PLAYING RECORDING MORPH MODULES MIDI SYSTEM with the owner's rows, in runs; PART FX hidden; pages of at most 8 units", ok);
    bad += check("SETTINGS: every label (both lines) and its widest value fit the row, every editor name at most 12 characters", fit);

    {   /* SYSTEM's pages: SELECT onto a row of the next page draws that page; the title row's counter says 1/2, 2/2 */
        static uint16_t p1[240 * 240];
        ui_power_on();
        hold(B_HOME);
        ok = ui.menu == 6;
        turn(EN_SELECT, 8); ok &= menu_sec() == MTAB_SYSTEM;   /* (clamped at the last section) */
        press(B_OCTUP); ok &= ui.menu == 1 && ui.menu_sel == MI_COLOR;
        ui.force = 1; frames(30);
        ok &= mtab_pages(MTAB_SYSTEM) == 2u && rows_has(0, 24, "1/2");
        memcpy(p1, host_screen, sizeof p1);
        for (i = 0; i < 20u && menu_page() == 0u; i++) turn(EN_SELECT, 1);
        frames(5);
        ok &= menu_page() == 1u && rows_has(0, 24, "2/2") && memcmp(p1, host_screen, sizeof p1);
        turn(EN_SELECT, -1); frames(5);
        ok &= menu_page() == 0u && rows_has(0, 24, "1/2");
        menu_close();
        bad += check("SETTINGS > SYSTEM: SELECT walks onto the next page and back (the page drawn), the title row's counter reads 1/2 / 2/2", ok);
    }

    ui_power_on();                                      /* the way round: the list, OCT+ opens a section, OCT- back; MIDI LEARN opens and comes back to MIDI */
    hold(B_HOME);
    ok = ui.menu == 6 && menu_sec() == MTAB_PLAYING;
    turn(EN_SELECT, 4); ok &= ui.menu == 6 && menu_sec() == MTAB_MIDI;
    turn(EN_SELECT, -9); ok &= ui.menu == 6 && menu_sec() == MTAB_PLAYING;   /* (clamped at the first) */
    turn(EN_SELECT, 4);
    press(B_OCTUP); ok &= ui.menu == 1 && menu_tab() == MTAB_MIDI && ui.menu_sel == MI_P1CH;
    turn(EN_SELECT, 2); ok &= ui.menu_sel == MI_MLEARN;
    turn(EN_SELECT, 3); ok &= ui.menu_sel == MI_MLEARN && menu_tab() == MTAB_MIDI;   /* (stops at the section's last row) */
    frame(); ok &= oct_leds() == (1u | OCT_BREATH);     /* (a row that opens: OCT- lit, OCT+ breathing) */
    press(B_OCTUP); ok &= ui.menu == 4;
    frames(3);
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_MLEARN;
    press(B_OCTDN); ok &= ui.menu == 6 && menu_sec() == MTAB_MIDI;
    frame(); ok &= oct_leds() == OCT_BREATH;
    press(B_OCTUP); ok &= ui.menu == 1 && ui.menu_sel == MI_MLEARN;   /* (reopened at the row last picked there) */
    turn(EN_SELECT, -9); ok &= ui.menu_sel == MI_P1CH;  /* (stops at the first) */
    press(B_OCTDN); press(B_OCTDN); ok &= !ui.menu;     /* (OCT- from the list leaves SETTINGS) */
    hold(B_HOME); ok &= ui.menu == 6 && menu_sec() == MTAB_MIDI;   /* (opened again at the section it was left at) */
    press(B_HOME); ok &= !ui.menu;
    bad += check("SETTINGS: list, SELECT picks a section, OCT+ opens it, OCT- back one level; SELECT stays in its section; MIDI LEARN opens and comes back; HOME closes", ok);

    ui_power_on();
    hold(B_HOME);
    turn(EN_SELECT, 5); press(B_OCTUP);
    ui.menu_sel = MI_LEDS;
    turn(EN_ALGO, 1); turn(EN_PRESET, -1);
    bad += check("SETTINGS: ALGORITHM and PRESETS do nothing but say HOME CLOSES SETTINGS", ui.menu_sel == MI_LEDS && ui.menu == 1 && msg_is("HOME CLOSES SETTINGS"));
    ui.menu_sel = MI_ACCEL;
    ok = !(ui_prefs & PREF_ACCEL);
    for (i = 0; i < 4u; i++) {                         /* any of KNOB 1..4: right ON, left OFF */
        turn(EN_K1 + i, 1); ok &= (ui_prefs & PREF_ACCEL) != 0u;
        turn(EN_K1 + i, -1); ok &= !(ui_prefs & PREF_ACCEL);
    }
    bad += check("SETTINGS: any of KNOB 1..4 changes the selected row's value, the section stays", ok && ui.menu == 1);

    /* the knobs: the next / previous value on every shown value row (stopping at the ends; COLOR wraps); OCT+ does not change a value */
    ok = 1;
    {
    uint8_t idle0 = ui_idle;
    uint32_t mcfg0 = morph.cfg;
    for (i = 0; i < MI_COUNT; i++) {
        uint32_t n = menu_n(i), v, j, want;
        uint8_t seen[512] = {0};                       /* (TUNE has 510 values) */
        if (!menu_valued(i) || !menu_shown(i) || i == MI_TUNE)   /* (TUNE: too many values to walk) */
            continue;
        ui.menu = 1; ui.menu_sel = (uint8_t)i;
        for (j = 0; j <= n; j++) turn(EN_K3, -1);      /* down to the first value (COLOR: round) */
        seen[menu_get(i) & 511u] = 1;
        for (j = 0; j <= n; j++) {                     /* up through every value */
            want = menu_step(i, 1);
            turn(EN_K2, 1);
            ok &= menu_get(i) == want && ui.menu == 1;
            seen[menu_get(i) & 511u] = 1;
        }
        for (j = 0; j < 512u; j++)
            ok &= seen[j] == (j < n);
        v = menu_get(i);
        press(B_OCTUP); ok &= menu_get(i) == v && ui.menu == 1;   /* (OCT+ on a value row: nothing) */
        if (i == MI_COLOR) {
            menu_put(i, n - 1u); turn(EN_K1, 1); ok &= menu_get(i) == 0u;
            turn(EN_K1, -1); ok &= menu_get(i) == n - 1u;
        } else {
            for (j = 0; j < n; j++) turn(EN_K4, 1);
            v = menu_get(i);
            turn(EN_K4, 1); ok &= menu_get(i) == v;
        }
        if (!ok) { printf("  row %s\n", MI_NAME[i]); break; }
    }
    ui_prefs = 0; settings_hold = HOLD_DEF; settings_leds = LEDS_DIM;
    menu_put(MI_COLOR, UI_GREY_INDEX);
    song.g[G_TUNE] = TUNE_DEF; song.g[G_ROUTE] = 0;
    ui_idle = idle0; morph.cfg = mcfg0;               /* (MODULES, MORPH as they were) */
    }
    bad += check("SETTINGS: the knobs step every shown value row up / down (COLOR wraps, the rest stop); OCT+ changes no value", ok);

    ui_power_on();                                      /* ABOUT: OCT+ opens, the knobs do not; OCT- back to SYSTEM; HOME closes */
    hold(B_HOME);
    turn(EN_SELECT, 5); press(B_OCTUP);
    turn(EN_SELECT, 30); turn(EN_SELECT, -1); frame(); /* (SELECT to ERASE DATA, then up one: ABOUT; SETTINGS remembers the row) */
    ok = ui.menu_sel == MI_ABOUT && oct_leds() == (1u | OCT_BREATH);
    turn(EN_K1, 1); turn(EN_K2, -1); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;
    press(B_OCTUP); ok &= ui.menu == 2;
    turn(EN_K1, 1); ok &= ui.menu == 2 && ui.menu_scroll == 18;   /* (KNOB 1 scrolls ABOUT, SELECT goes between its sections) */
    turn(EN_K1, -1); ok &= ui.menu == 2 && ui.menu_scroll == 0;
    turn(EN_SELECT, 2); ok &= ui.menu == 2 && ui.menu_scroll > 1;
    turn(EN_PRESET, 4); ok &= ui.menu == 2;
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;
#if LRRY_TEST_MODE
    ui.menu_sel = MI_TEST; frame();
    press(B_OCTUP); ok &= ui.menu == 3 && oct_leds() == 1u;
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_TEST;
    ui.menu_sel = MI_ABOUT;
#endif
    press(B_OCTUP); ok &= ui.menu == 2;
    press(B_HOME); ok &= !ui.menu;
    hold(B_HOME); ok &= ui.menu == 6 && menu_sec() == MTAB_SYSTEM;
    press(B_OCTUP); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;
    menu_close();
    bad += check("SETTINGS > SYSTEM: OCT+ opens ABOUT (TEST), the knobs never do; OCT- back to SYSTEM; HOME closes, reopened at SYSTEM's ABOUT", ok);
    return bad;
}

/* GREY is grayscale on every screen: every page, HOME, the menu, ABOUT, the dialogs (RGB565 gray:
 * R = B, G = 2 R). MONO (black and white, blended per channel) is neutral on every screen: R = B, G within 2 of 2 R
 * (the 5-6-5 rounding of its edges) */
static int screen_gray(void)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        if ((c >> 11) != (c & 31u) || ((c >> 5) & 63u) != (c >> 11) * 2u)
            return 0;
    }
    return 1;
}
static int screen_neutral(void)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        int32_t d = (int32_t)((c >> 5) & 63u) - (int32_t)(c >> 11) * 2;
        if ((c >> 11) != (c & 31u) || d < -2 || d > 2)
            return 0;
    }
    return 1;
}
static int mono_screens(uint32_t pal, int (*chk)(void), uint32_t *n)
{
    int ok = 1;
    uint32_t i;
    for (i = 0; i < NPAGES; i++) {
        ui_power_on(); song.playing = 1; song.rec = 1;
        ui.page = (uint8_t)i; page_entered();
        if (!page_visible(i)) continue;
        settings.palette = pal; palette_set(pal);
        memset(host_screen, 0, sizeof host_screen);
        ui.force = 1; ui_draw();
        ok &= chk();
        (*n)++;
    }
    ui_power_on(); go_main_to(HP_MORPH);
    settings.palette = pal; palette_set(pal);
    ui.force = 1; ui_draw(); ok &= chk();
    for (i = 0; i < 4u; i++) {
        ui_power_on(); song.rec = 3;
        settings.palette = pal; palette_set(pal);
        if (i < 2u) { ui.menu = (uint8_t)(i + 1u); ui.menu_scroll = 300; }
        else if (i == 2u) ui.confirm = CF_OVR_PSLOT;
        else ui.uboot = 2;
        ui.force = 1; ui_draw(); ok &= chk();
    }
    return ok;
}
static int test_mono_screens(void)
{
    int bad = 0, ok;
    uint32_t e, n = 0, nb = 0;
    ok = mono_screens(UI_GREY_INDEX, screen_gray, &n);
    bad += check("GREY: every pixel of every page, HOME, menu, ABOUT, dialog and countdown is gray", ok && n > 50u);   /* (L/RRY: 57 visible pages) */
    ok = mono_screens(UI_BW_INDEX, screen_neutral, &nb);
    bad += check("MONO (black and white): every pixel of every page, HOME, menu, ABOUT, dialog and countdown is neutral",
                 ok && nb == n);
    ui_power_on();
    for (e = 0; e < NPALETTES; e++) {               /* the other palettes are not gray: the check sees colour */
        ui_power_on(); palette_set(e); ui.force = 1; ui_draw();
        ok = screen_gray();
        if (e == UI_GREY_INDEX ? !ok : ok) bad += check("palette colour shows on HOME", 0);
    }
    palette_set(UI_GREY_INDEX);
    return bad;
}

/* ROLL: the rolling digits of the four cards and the header BPM (ui_draw.c roll_*). The old GLOBAL page's four (1.2: a
 * test page over HOME > CLOCK, whose KNOB 4 is empty since TUNE went to the MENU): BPM (also in the header), SWG, CLK (a
 * name), TUNE (signed). A roll frame differs from the static render only inside the
 * value strip, its last frame is the static render; unchanged digits stay; the direction follows the sign; a
 * change mid-roll retargets; a fast turn, another shape, a page / track / palette change and ui.force snap. */
static uint16_t roll_shot[240 * 240];
static const page_t ROLL_PG = {"CLOCK", FAM_TRK, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, G_CDEPTH}};
static void roll_settle(void)                     /* CLOCK + CDP (0.2.22: TUNE shows 440.0 Hz, too wide for a rolling card), nothing rolling, no knob hot */
{
    uint32_t k;
    go_title("TEMPO");                             /* (any real page: page_over below is what cur_page() returns) */
    page_over = &ROLL_PG;                         /* (cur_page(): its knobs, its cards; a layer's way, ui_layer.c) */
    ui.hot_t = 0; ui.bpm_t = 0;
    for (k = 0; k < 12u; k++) frame();
}
/* host_screen against roll_shot: the pixels that differ inside the box (in = 1) or outside it */
static uint32_t roll_diff(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int in)
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = 0; y < 240; y++)
        for (x = 0; x < 240; x++) {
            int inside = x >= x0 && x < x1 && y >= y0 && y < y1;
            if (inside == in && host_screen[y * 240 + x] != roll_shot[y * 240 + x]) n++;
        }
    return n;
}
static int roll_static_now(void)                  /* the screen is the static render (a forced redraw changes nothing) */
{
    memcpy(roll_shot, host_screen, sizeof roll_shot);
    ui.force = 1;
    ui_draw();
    return roll_diff(0, 0, 0, 0, 0) == 0;
}
#define STRIP(c) CARD_X(c), Y_LABEL + ROLL_Y, CARD_X(c) + COL_W, Y_LABEL + ROLL_Y + ROLL_H

static uint32_t auto_cur(void) { uint16_t rw[EV_ROWS]; return ev_cur(rw, 0); }

static int led_of(const uint8_t *l, uint32_t id);

static int test_panel(void)
{
    int bad = 0;
    panel = PANEL_DEFAULT;
    panel.btn[B_PLAY] = panel.btn[B_REC];
    panel_init();
    bad += check("duplicate button mappings recover to the default panel", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.enc[EN_K1] = panel.enc[EN_K2];
    panel_init();
    bad += check("duplicate knob mappings recover to the default panel", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.btn[B_PLAY] = 255;
    panel_init();
    bad += check("out-of-range panel data recovers without an invalid shift", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.dir[EN_K1] = -1;
    panel_init();
    bad += check("a valid reversed knob mapping is retained", panel.dir[EN_K1] == -1);
    return bad;
}

/* a key goes down / up in a block of its own: vs_block first, as events_block runs it before keyboard_block (item 144: the voices' start limit counts a block's
 * note-ons; a test that calls keyboard_block alone would otherwise pile every press into one block) */
static void key_down(uint32_t k) { fm1_in.notes |= 1u << k; host_notes |= 1u << k; vs_block(); keyboard_block(); }
static void key_up(uint32_t k) { fm1_in.notes &= ~(1u << k); vs_block(); keyboard_block(); }
static uint32_t gates(void)                        /* voices of the part with their key down */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].gate != 0;
    return n;
}
static uint32_t white(uint32_t w) { return key_at(0, w); }

/* the EDIT cycle (L/RRY: the source pages in signal order, then the voice) and its memory */
static int edit_cycle(const char *const *want, uint32_t n)   /* EDIT tapped from HOME, then n - 1 times more */
{
    uint32_t i;
    int ok = 1;
    frames(320);
    go_main_to(HP_MORPH); frame();
    for (i = 0; i < n; i++) {
        press(B_EDIT);
        frames(320);                                  /* (taps further apart than a double tap: #83 locks) */
        ok &= str_eq(cur_page()->title, want[i]);
    }
    return ok;
}
static int test_edit_cycle(void)
{
    /* EDIT's family is the voice in the order the sound flows (layout A, owner 2026-11-24): the sources, the filters and DIRT (TWIN MOD skipped: filter 2 OFF here) */
    static const char *const CYC[] = {"OSC 1", "OSC 2", "TUNING", "SUB + NOISE", "MULTI FILTER 1/2", "MULTI FILTER 2/2", "DIRT A", "TWIN FILTER", "DIRT B", "OSC 1"};
    int bad = 0, ok;
    uint32_t i;
    ui_power_on();
    btn_down(B_EDIT); frame();
    ok = at_home();
    btn_up(B_EDIT); frame();
    bad += check("EDIT opens OSC 1, when let go (not on press)", ok && str_eq(cur_page()->title, "OSC 1"));
    ui_power_on();
    TSEL->p[P_TWTYPE] = 0;
    bad += check("EDIT cycle: OSC 1, OSC 2, TUNING, SUB + NOISE, MULTI FILTER 1/2, 2/2, DIRT A, TWIN FILTER, DIRT B, and round", edit_cycle(CYC, NELEM(CYC)));
    go_title("SUB + NOISE"); ui.fam_last[FAM_EDIT] = ui.page;
    go_main_to(HP_MORPH); press(B_EDIT);
    bad += check("EDIT remembers its last page (as every family)", str_eq(cur_page()->title, "SUB + NOISE"));
    return bad;
}

static uint32_t black(uint32_t b) { return key_at(1, b); }

/* the STEP page's piano roll (ui_graph.c graph_roll), read back from the screen: per column the rows whose centre
 * pixel (the bar's middle, x + 6) is a bar colour, against the notes the step sounds (its own; a TIE: the note
 * before's; a REST: none) */
static int pr_is_bar(uint32_t x, uint32_t y)
{
    uint16_t c = swap16(host_screen[y * 240u + x]);
    return c == T_THEME || c == T_ACCENT || c == T_TEXT;
}

static uint32_t gated(const track_t *t, uint32_t note)   /* voices of t sounding note with their gate on */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate && (note > 127u || t->v[i].note == note);
    return n;
}
static void blocks(uint32_t n) { while (n--) events_block(CTL); }
static void tap_k(uint32_t k) { key_down(k); frame(); key_up(k); frame(); }

#ifndef UI_TEST_NO_MAIN
/* L is a sparse face (tools/gen_aa_font.py L_CHARS): every string drawn in it has all its glyphs */
static int test_large_face(void)
{
    static const char *const FIXED[] = {"L/RRY CRASH", "0123456789"};   /* main.c (the crash title, 2026-11-07), ui_menu.c; ui_draw.c draw_uboot */
    uint32_t i, missing = 0;
    const char *s;
    for (i = 0; i < NB + NE + 2u; i++)                              /* ui_input.c setup_show: the control names */
        for (s = i < NB ? B_NAME[i] : i < NB + NE ? E_NAME[i - NB] : FIXED[i - NB - NE]; *s; s++)
            missing += glyph_at(&AF_L, (uint8_t)*s) < 0;
    return check("the L face holds every glyph of the strings drawn in it", !missing);
}

static uint32_t lit_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++) {
        uint8_t q = led_pos[14u + k];
        m |= (uint32_t)(q != 0xFF && ((l[q >> 3] >> (q & 7u)) & 1u)) << k;
    }
    return m;
}
static int led_of(const uint8_t *l, uint32_t id)
{
    uint8_t q = led_pos[id];
    return q != 0xFF && ((l[q >> 3] >> (q & 7u)) & 1u);
}

/* #35: every idle button and key glows dim, the active ones are lit; a map of the keys' own stays lit / dark */
static int test_idle_glow(void)
{
    int bad = 0, ok;
    ui_power_on();
    ui_leds();
    memset(led_pos, 0xFF, sizeof led_pos);
    led_pos[panel.btn[B_HOME]] = 0u << 3 | 1u;
    led_pos[panel.btn[B_ENV]] = 0u << 3 | 2u;
    led_pos[panel.btn[B_PLAY]] = 0u << 3 | 3u;
    led_pos[14u + 0u] = 1u << 3 | 1u;              /* keys 1 and 2 */
    led_pos[14u + 1u] = 1u << 3 | 2u;
    go_main_to(HP_MORPH);
    settings_leds = LEDS_DIM;                      /* MEDIUM: the idle ones at the mid level (1 frame in 4), no glow */
    ui_leds();
    bad += check("MEDIUM: HOME lit, ENV at the mid level (PLAY's red LED dark when stopped, its green lit), the keys too, no glow, none lit",
                 fm1_led[0] == 2u && fm1_led_mid[0] == 6u && fm1_led_dim[0] == 0u && fm1_led[1] == 0u && fm1_led_mid[1] == 6u &&
                 fm1_led_dim[1] == 0u);
    settings_leds = LEDS_DIM_LO;                   /* LOW: the minimum glow */
    ui_leds();
    bad += check("HOME: its button lit, ENV glows (PLAY stopped: green), the keys glow, none lit",
                 fm1_led[0] == 2u && fm1_led_dim[0] == 6u && fm1_led[1] == 0u && fm1_led_dim[1] == 6u && fm1_led[8] == 2u);
    fm1_in.notes = 1u;
    song.playing = 1;
    ui_leds();
    ok = fm1_led[0] == 10u && (fm1_led_dim[0] & 8u) == 0u && fm1_led[8] == 0u && fm1_led[1] == 0u && fm1_led_ktop[1] == 2u &&
         fm1_led_dim[1] == 4u && host_kl[3] == 120u && host_kl[4] == 84u;
    fm1_in.notes = 0;
    song.playing = 0;
    bad += check("a key held at LOW's played pulse (0.2.11: 50 % .. 35 %), no glow under it; PLAY running: its red LED lit, its green dark", ok);
    ui.layer = 1;
    ui_leds();
    ok = fm1_led_dim[1] == 0u && fm1_led_dim[0] == 6u;
    ui.layer = 0;
    ui_leds();
    ok &= fm1_led_dim[1] == 6u;
    bad += check("a layer's map: the keys lit or dark (no glow), the buttons still glow", ok);
    /* MENU > LEDS MAX: the active ones dark, the idle ones lit (stock), no glow; a breath as in DIM (#119); a map
     * of the keys' own as in DIM */
    settings_leds = LEDS_INV;
    ui_leds();
    ok = fm1_led[0] == 4u && fm1_led_dim[0] == 0u && fm1_led[1] == 6u && fm1_led_dim[1] == 0u && fm1_led[8] == 2u;   /* HOME dark; PLAY (red) dark, green lit */
    fm1_in.notes = 1u;
    song.playing = 1;
    ui_leds();
    ok &= fm1_led[0] == 12u && fm1_led_dim[0] == 0u && fm1_led[1] == 4u && fm1_led_dim[1] == 0u && fm1_led[8] == 0u;   /* key 1 dark; PLAY's red lit (not inverted), green dark */
    fm1_in.notes = 0;
    song.playing = 0;
    bad += check("LEDS MAX: the page's button and a key held go dark, the rest lit, PLAY red when running / green when stopped, no glow", ok);
    ui.layer = 1;
    led_pos[panel.btn[layer_btn()]] = 0u << 3 | 4u;   /* the layer's button */
    {
        uint32_t seen = 0, t;
        for (t = 0; t < 4u; t++) {                  /* the layer's button breathes: never lit (inverted), never the glow */
            fm1_ms = t * 250u;
            ui_leds();
            seen |= ((fm1_led[0] >> 4) & 1u ? 1u : 2u) | ((fm1_led_dim[0] >> 4) & 1u ? 4u : 0u) |
                    ((fm1_led_breath[0] >> 4) & 1u ? 8u : 0u);
        }
        ok = seen == 10u && fm1_led_dim[1] == 0u && fm1_led[1] == (uint8_t)((layer_leds(0) & 3u) << 1);
    }
    ui.layer = 0;
    fm1_ms = 0;
    bad += check("LEDS MAX: the layer's button breathes (not inverted); a layer's map stays lit / dark as in DIM", ok);
    settings_leds = LEDS_DIM;
    led_pos_init();
    return bad;
}

/* 1.2 (Discussion #135): MENU > ANIM IDLE, the LEDs' idle animation (ui_input.c idle_leds; the picture and the scan:
 * tests/input_test.c). After a minute without panel input it starts (ui_leds then writes none), with the glow as LEDS
 * says; a key or a button held, a knob turned end it and act as ever (the turn changes its value, the key plays);
 * never while playing, armed, in a layer, the menu, a dialog or NAME, with a MIDI note lit, with ANIM ON or OFF; kept
 * with the settings ([15][10] bit 0) */
static int test_idle_leds(void)
{
    int bad = 0, ok;
    int16_t v;
    persist_t p;
    ui_power_on();
    host_idle = host_anim = 0;
    menu_put(MI_ANIM, 2);
    settings_leds = LEDS_DIM;
    frames(160);
    fm1_ms += IDLE_LEDS_MS - 1000u; frame(); ui_leds();
    ok = !host_idle;
    fm1_ms += 1000u; frame(); ui_leds();
    bad += check("ANIM IDLE: the idle animation after a minute without input (not before), with the glow (LEDS DIM)",
                 ok && host_idle && host_idle_glow);
    memset(fm1_led, 0x5A, sizeof fm1_led);
    ui_leds();
    bad += check("  it has the LEDs: ui_leds writes none", fm1_led[0] == 0x5A && fm1_led[3] == 0x5A);
    go_title("AMP ENV");                                /* (L/RRY: no EDIT 1 page; a part page with K1 a value) */
    v = TSEL->p[cur_page()->id[0]];
    turn(EN_K1, 3); ui_leds();
    bad += check("  a knob turned ends it at once and is not swallowed (the value turns)", !host_idle &&
                 TSEL->p[cur_page()->id[0]] != v && fm1_led[0] != 0x5A);
    frame(); fm1_ms += IDLE_LEDS_MS; frame(); ui_leds();   /* (the turn counted as input: a minute from it) */
    ok = host_idle;
    fm1_in.notes = 1u << 4; host_notes |= 1u << 4; frame(); ui_leds();
    ok &= !host_idle;
    fm1_in.notes = 0; frame(); ui_leds();
    ok &= !host_idle;
    fm1_ms += IDLE_LEDS_MS - 100u; frame(); ui_leds();
    bad += check("  a key held ends it (the scan does at once) and counts as input: a minute again", ok && !host_idle);
    fm1_ms += 200u; frame(); ui_leds();
    ok = host_idle;
    song.playing = 1; frame(); ui_leds();
    ok &= !host_idle;
    song.playing = 0; song.rec = 1; frame(); ui_leds();
    ok &= !host_idle;
    song.rec = 0; ui.menu = 1; frame(); ui_leds();
    ok &= !host_idle;
    ui.menu = 0; ui.confirm = CF_CLEAR_SEQ; frame(); ui_leds();
    ok &= !host_idle;
    ui.confirm = 0; ui.lock = LAYER_GLO; ui.layer = LAYER_GLO; ui_leds();
    ok &= !host_idle;
    ui.lock = 0; ui.layer = 0; fm1_ms += IDLE_LEDS_MS; ui_leds();   /* (a dialog counts as input, as for SCREEN OFF) */
    ok &= host_idle;
    bad += check("  never while playing, armed, in the menu, a dialog or a layer; back when they end", ok);
    menu_put(MI_ANIM, 0); ui_leds();
    ok = !host_idle;
    menu_put(MI_ANIM, 1); ui_leds();
    ok &= !host_idle;
    menu_put(MI_ANIM, 2); settings_leds = LEDS_OFF; ui_leds();
    bad += check("  ANIM ON / OFF: none; LEDS OFF: no glow", ok && host_idle && !host_idle_glow);
    settings_export(&p);
    ok = p.favorites.snd[15][10] == 1u && !(p.favorites.snd[15][30] & PREF_ANIM_OFF);
    p.favorites.snd[15][10] = 0;
    ok &= settings_import(&p, sizeof p) == 1 && menu_get(MI_ANIM) == 0u;
    bad += check("  kept with the settings ([15][10] bit 0; 0, every older setting: ANIM ON)", ok);
    host_idle = 0;
    ui_idle = 0;
    settings_leds = LEDS_DIM;
    return bad;
}

static int test_scale_leds(void)
{
    static const int8_t MAP[6][FM1_NCOL] = {     /* (hal/fm1_input.h FM1_KEYMAP; the host stub is zero) */
        {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
        { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
        {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
        {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
        { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
        {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    };
    static const uint8_t MODES[LEDS_COUNT] = {LEDS_OFF, LEDS_DIM_LO, LEDS_DIM, LEDS_INV};
    const uint32_t ALL = 0x7FFFFFFu, C_KEYS = 1u << 7 | 1u << 19;
    int bad = 0, ok;
    uint32_t id, p, r, k, mi, root = 0, sc, white = 0;
    track_t *t;
    ui_power_on();
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (MAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)(p << 3 | r);
    }
    for (k = 0; k < 27u; k++)
        white |= (uint32_t)!key_black(k) << k;
    
    t = TSEL;
    scale_g = 1;                                        /* C major */
    root_g = 0;
    settings_leds = LEDS_DIM;
    ui_rec_prefs = 0x40u;                               /* an old setting with SCALE LEDS ON (the retired bit 6): AUTO */
    ui_leds();
    ok = !menu_get(MI_SCLLED) && str_eq(MI_NAME[MI_SCLLED], "SCALE LEDS") && MI_TAB[MI_SCLLED] == MTAB_SYSTEM &&   /* (0.2.14: DISPLAY; now SYSTEM) */
         str_eq(menu_vname(MI_SCLLED, 0), "AUTO") && str_eq(menu_vname(MI_SCLLED, 1), "OFF") && menu_n(MI_SCLLED) == 2u;
    ok &= scale_leds(&root) == white && root == C_KEYS;
    ui_rec_prefs = 0;                                   /* an old setting with SCALE LEDS OFF / a new unit: AUTO too */
    sc = scale_leds(&root);
    bad += check("0.2.5 SCALE LEDS AUTO by default (old settings, bit clear or the retired bit 6 set, load as AUTO); C major: the white keys, the root C4 C5",
                 ok && !menu_get(MI_SCLLED) && sc == white && root == C_KEYS);
    for (mi = 0; mi < LEDS_COUNT; mi++) {              /* 0.2.11: the keyboard's levels per mode, neighbours >= 1.4x apart in duty */
        const uint8_t *kv = KEY_LV[MODES[mi]];
        uint32_t out = kv[KL_OUT] ? kv[KL_OUT] : 4u;    /* (0: the glow, ~1/60 = 4 /240) */
        char what[200];
        /* out < in-scale < played trough < root = played peak (MAX: its played keys are dark..dim, below the scale, the root above it) */
        ok = out * 14u <= kv[KL_SCL] * 10u && kv[KL_SCL] * 14u <= kv[KL_ROOT] * 10u;
        if (MODES[mi] == LEDS_INV)
            ok &= kv[KL_LOW] == 0u && kv[KL_TOP] > 0u && kv[KL_TOP] < kv[KL_SCL] && kv[KL_ROOT] == 240u;
        else
            ok &= kv[KL_SCL] * 14u <= kv[KL_LOW] * 10u && kv[KL_LOW] * 14u <= kv[KL_ROOT] * 10u && kv[KL_TOP] == kv[KL_ROOT] &&
                  kv[KL_LOW] * 14u <= kv[KL_TOP] * 10u;
        snprintf(what, sizeof what, "0.2.11 KEY_LV %s: out %u, scale %u, trough %u, root = peak %u /240: adjacent states >= 1.4x apart (MAX: played %u..%u)",
                 LEDS_NAME[MODES[mi]], (unsigned)kv[KL_OUT], (unsigned)kv[KL_SCL], (unsigned)kv[KL_LOW], (unsigned)kv[KL_ROOT],
                 (unsigned)kv[KL_LOW], (unsigned)kv[KL_TOP]);
        bad += check(what, ok);
    }
    ok = KEY_LV[LEDS_DIM][KL_SCL] == 50u && KEY_LV[LEDS_DIM][KL_ROOT] == 240u && KEY_LV[LEDS_DIM][KL_LOW] == 168u &&   /* (MEDIUM's scale keys a glow of 21 % now: ui_input.c KEY_LV) */
         KEY_LV[LEDS_DIM_LO][KL_ROOT] < 240u && KEY_LV[LEDS_DIM_LO][KL_SCL] < KEY_LV[LEDS_DIM][KL_SCL] &&
         KEY_LV[LEDS_INV][KL_SCL] > KEY_LV[LEDS_DIM][KL_SCL] && KEY_LV[LEDS_INV][KL_ROOT] == 240u && !KEY_LV[LEDS_INV][KL_LOW];
    bad += check("0.2.11 KEY_LV: MEDIUM's scale keys a 21 % glow, its root full; LOW dimmer overall; MAX brighter (the root lit, the played keys dim..dark)", ok);
    for (mi = 0; mi < LEDS_COUNT; mi++) {
        uint32_t m = MODES[mi], held = 1u << 1 | 1u << 9;   /* F#3 (out of the scale) and D4 (in it) held */
        uint32_t scale = white & ~C_KEYS, k_all;
        uint32_t ht = held;                             /* 0.2.11: the keys held pulse (the played set), never lit steadily */
        uint32_t r0 = C_KEYS & (0u - C_KEYS), outs = ALL & ~white, ko = KEY_LV[m][KL_OUT] ? outs : 0u, kd = ko ? 0u : outs;
        char what[160];
        settings_leds = (uint8_t)m;
        fm1_in.notes = 0;
        ui_leds();
        ok = !lit_keys(fm1_led) && lit_keys(fm1_led_root) == C_KEYS && lit_keys(fm1_led_scl) == scale &&
             !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_mid) && !lit_keys(fm1_led_breath) && !lit_keys(fm1_led_kout) &&
             !lit_keys(fm1_led_ktop) &&
             !memcmp(host_kl, (uint32_t[5]){KEY_LV[m][0], KEY_LV[m][1], KEY_LV[m][2], KEY_LV[m][3], KEY_LV[m][4]}, sizeof host_kl);
        fm1_in.notes = held;
        ui_leds();
        k_all = lit_keys(fm1_led) | lit_keys(fm1_led_dim) | lit_keys(fm1_led_mid) | lit_keys(fm1_led_scl) |
                lit_keys(fm1_led_root) | lit_keys(fm1_led_kout) | lit_keys(fm1_led_ktop);
        ok &= !lit_keys(fm1_led) && lit_keys(fm1_led_ktop) == ht && lit_keys(fm1_led_scl) == (scale & ~held) &&
              lit_keys(fm1_led_root) == C_KEYS && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_mid) &&
              k_all == ((white & ~held) | ht);
        fm1_in.notes = held | r0;                       /* and the lower root key held: the held level, out of the root's */
        ui_leds();
        ok &= !lit_keys(fm1_led) && lit_keys(fm1_led_ktop) == (held | r0) &&
              lit_keys(fm1_led_root) == (C_KEYS & (C_KEYS - 1u));
        snprintf(what, sizeof what, "0.2.9 LEDS %s: out of the scale dark, the scale and the root at the mode's levels, the root STEADY (its own set, no pulse), the keys held pulse (a root key too)",
                 LEDS_NAME[m]);
        bad += check(what, ok);
        offscale_g = OS_PLAY;                           /* OFF-SCALE PLAY: the keys out of the scale glow (MAX: a level), the rest as above */
        fm1_in.notes = 0;
        ui_leds();
        ok = !lit_keys(fm1_led) && lit_keys(fm1_led_root) == C_KEYS && lit_keys(fm1_led_scl) == scale && lit_keys(fm1_led_dim) == kd &&
             lit_keys(fm1_led_kout) == ko && !lit_keys(fm1_led_mid) && !lit_keys(fm1_led_breath);
        fm1_in.notes = held;
        ui_leds();
        ok &= !lit_keys(fm1_led) && lit_keys(fm1_led_ktop) == ht && lit_keys(fm1_led_root) == C_KEYS &&
              lit_keys(fm1_led_scl) == (scale & ~held) && lit_keys(fm1_led_dim) == (kd & ~held) && lit_keys(fm1_led_kout) == (ko & ~held) &&
              !lit_keys(fm1_led_mid);
        snprintf(what, sizeof what, "0.2.9 LEDS %s, OFF-SCALE PLAY: the keys out of the scale %s (SNAP: dark), a held one at the held level",
                 LEDS_NAME[m], ko ? "at their level" : "glow");
        bad += check(what, ok);
        offscale_g = OS_SNAP;
    }
    fm1_in.notes = 0;
    settings_leds = LEDS_DIM;
    scale_g = 0;                                        /* CHROMATIC: no scale display; every mode as without it */
    for (mi = 0; mi < LEDS_COUNT; mi++) {
        uint32_t held = 1u << 1 | 1u << 9;
        settings_leds = MODES[mi];
        fm1_in.notes = 0;
        ui_leds();
        ok = !scale_leds(&root) && !root && !lit_keys(fm1_led_scl) && !lit_keys(fm1_led_root) &&
             !lit_keys(fm1_led_kout) && !lit_keys(fm1_led_ktop) &&
             (MODES[mi] == LEDS_INV ? lit_keys(fm1_led) == ALL && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_mid)
              : !lit_keys(fm1_led) && lit_keys(fm1_led_dim) == (MODES[mi] == LEDS_DIM_LO ? ALL : 0u) &&   /* LOW: the glow, */
                lit_keys(fm1_led_mid) == (MODES[mi] == LEDS_DIM ? ALL : 0u));                           /* MEDIUM: 1 frame in 4 */
        bad += check("0.2.5 SCALE LEDS AUTO with CHROMATIC: nothing to show, the keys as without it (each LEDS mode)", ok);
        fm1_in.notes = held;
        ui_leds();
        ok = (MODES[mi] == LEDS_INV ? lit_keys(fm1_led) == (ALL & ~held) : !lit_keys(fm1_led)) && lit_keys(fm1_led_ktop) == held &&
             lit_keys(fm1_led_dim) == (MODES[mi] == LEDS_DIM_LO ? ALL & ~held : 0u) &&   /* (the glow and the mid level stop under the pulse) */
             lit_keys(fm1_led_mid) == (MODES[mi] == LEDS_DIM ? ALL & ~held : 0u);
        bad += check("0.2.11 CHROMATIC, keys held: they pulse (peak..trough) in every mode, MAX among the lit ones, no glow under them", ok);
    }
    {   /* 0.2.11 the played keys' pulse follows the notes: one pulse a beat while the transport runs or an arp sounds, phase-locked, else free */
        uint32_t bpm0 = song.g[G_BPM];
        settings_leds = LEDS_DIM;
        song.g[G_BPM] = 120;
        song.playing = 0;
        fm1_in.notes = 1u;
        host_pu_ms = 99u;
        ui_leds();
        ok = host_pu_ms == 0u;                          /* a held key, nothing running: free, ~0.9 Hz */
        song.playing = 1;
        ui_leds();
        ok &= host_pu_ms == 500u && host_pu_ph < 65536u;   /* running at 120 BPM: a pulse every beat (500 ms) */
        song.g[G_BPM] = 240;
        ui_leds();
        ok &= host_pu_ms == 250u;
        song.g[G_BPM] = 30;
        ui_leds();
        ok &= host_pu_ms == 2000u;                      /* (the hardware clamps to 150..2000 ms: 30 BPM is the slowest it follows) */
        song.playing = 0;
        song.g[G_BPM] = 120;
        trk.p[P_AMODE] = 1;                          /* an arp sounding (a note held), the transport stopped: the beat too */
        trk.nheld = 1;
        ui_leds();
        ok &= host_pu_ms == 500u;
        trk.p[P_AMODE] = 0;
        trk.nheld = 0;
        song.g[G_BPM] = (uint8_t)bpm0;
        fm1_in.notes = 0;
        ui_leds();
        ok &= host_pu_ms == 0u;
        bad += check("0.2.11 played-key pulse: free (~0.9 Hz) with nothing running, one pulse per beat while the transport runs (500 ms at 120, 250 at 240)", ok);
    }
    fm1_in.notes = 0;
    scale_g = 1;
    settings_leds = LEDS_DIM;
    menu_put(MI_SCLLED, 1);                             /* OFF: its own bit (7), the retired 6 left alone */
    ok = menu_get(MI_SCLLED) == 1u && (ui_rec_prefs & 0x80u) && !(ui_rec_prefs & 0x40u) && !ui_prefs && !scale_leds(&root);
    ui_leds();
    ok &= lit_keys(fm1_led_mid) == ALL && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_scl) && !lit_keys(fm1_led_root);
    bad += check("0.2.5 SCALE LEDS OFF: the scale is not shown, every key glows as before", ok);
    menu_put(MI_SCLLED, 0);
    ok = !(ui_rec_prefs & 0x80u) && scale_leds(&root) == white;
    bad += check("0.2.5 SCALE LEDS AUTO again: the bit clears", ok);
    fm1_in.notes = 0;
    settings_leds = LEDS_DIM;
    root_g = 2;                                         /* D major: F# and C# in, F and C out, D the root */
    sc = scale_leds(&root);
    ok = (sc >> 1 & 1u) && (sc >> 8 & 1u) && !(sc & 1u) && !(sc >> 7 & 1u) && root == (1u << 9 | 1u << 21) &&
         __builtin_popcount(sc) == 16;
    root_g = 0;
    t->p[P_TRANS] = 2;                                  /* C major, TRN +2: F3 plays G3 (in), A#3 plays C4 (the root) */
    sc = scale_leds(&root);
    ok &= (sc & 1u) && !(sc >> 1 & 1u) && root == (1u << 5 | 1u << 17);
    t->p[P_TRANS] = 0;
    bad += check("#127 the keys as they play: ROOT D, TRN +2", ok);
    offscale_g = OS_SNAP;                               /* the keys of the scale (SNAP: the others play a scale note; PLAY: they play as they are) */
    sc = scale_leds(&root);
    ok = sc == white && root == C_KEYS;
    scale_g = 5;                                        /* PEN: five notes an octave, the roots the same C keys */
    sc = scale_leds(&root);
    ok &= sc != white && __builtin_popcount(sc) < __builtin_popcount(white) && root == C_KEYS;
    ui_leds();
    ok &= lit_keys(fm1_led_scl) == (sc & ~root) && lit_keys(fm1_led_root) == root && !lit_keys(fm1_led);
    scale_g = 0;                                        /* CHROMATIC: no scale display */
    sc = scale_leds(&root);
    ok &= !sc && !root;
    bad += check("#127 SCALE LEDS follow the global scale: C major the white keys, PEN its five, CHROMATIC none (nothing to tell apart)", ok);
    scale_g = 1;
    ui.layer = LAYER_SCL;                               /* a layer: its own map, no scale display under it */
    ui_leds();
    ok = !lit_keys(fm1_led_mid) && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_scl) && !lit_keys(fm1_led_root);
    ui.layer = 0;
    bad += check("#127 a layer keeps its LEDs: no scale display over it", ok);
    ui_rec_prefs = 0;
    settings_leds = LEDS_DIM;
    led_pos_init();
    ui_power_on();
    return bad;
}


/* L/RRY 0.2.16: KNOB ACCEL ON, PATCHES' K1 steps by the turn speed and loads only the sound the turn ends on (ui.c pl_step / pl_poll);
 * OFF: one place a detent, each loaded, as before */
static uint32_t snd_sig(void) { return (uint32_t)TSEL->preset * 131u + (uint32_t)TSEL->user; }
static int test_patch_accel(void)
{
    int bad = 0, ok;
    uint32_t k, total, c0, c1, n, loads, sig, sig0;
    ui_power_on();
    ui_prefs |= PREF_ACCEL;
    memset(ui.enc_t, 0, sizeof ui.enc_t);
    go_page(GR_BROWSE);
    frames(500);
    c0 = pl_cursor(&total);
    ok = total > 100u && c0 < total;
    fm1_ms += 1000;
    sig0 = sig = snd_sig();
    for (k = 0, loads = 0; k < 12u; k++) {            /* a detent a frame (16 ms): 1 + 1 + 3 x 10 places */
        turn(EN_K1, 1);
        if (snd_sig() != sig) { loads++; sig = snd_sig(); }
    }
    c1 = pl_cursor(&total);
    ok &= c1 > c0 + 12u + 12u && pl_pend_on && loads <= 2u;
    ok &= snd_sig() != sig0 && snd_sig() == sig;      /* (the two slow detents loaded; the fast ones did not) */
    bad += check("PATCHES K1 with KNOB ACCEL ON: 12 fast detents move the cursor 32 places, only the first two (slow) detents load", ok);
    frames(40);                                      /* before the settle time: still waiting */
    ok = pl_pend_on && pl_cursor(&total) == c1;
    frames(300);
    (void)preset_pos(&n);
    ok &= !pl_pend_on && preset_pos(&n) == c1 && snd_sig() != sig;
    bad += check("  .. and after 150 ms the sound under the cursor loads (once), the cursor stays", ok);
    fm1_ms += 1000;                                  /* a turn left: the same speed back */
    for (k = 0; k < 40u; k++) turn(EN_K1, -1);
    ok = pl_pend_on && pl_cursor(&total) == 0u;
    frames(300);
    ok &= !pl_pend_on && preset_pos(&n) == 0u;
    bad += check("  .. a fast turn to the start stops at the first place (no wrap), the sound there loads", ok);
    fm1_ms += 1000;
    turn(EN_K1, -1);                                 /* a slow detent at the start: round to the last place, loaded at once */
    ok = !pl_pend_on && pl_cursor(&total) == total - 1u;
    bad += check("  .. a single slow detent wraps round the end and loads at once", ok);
    /* TYPE changes while a step waits: the waiting place is dropped */
    fm1_ms += 1000;
    for (k = 0; k < 10u; k++) turn(EN_K1, -1);
    ok = pl_pend_on;
    turn(EN_K2, 1);
    ok &= !pl_pend_on;
    bad += check("  .. TYPE (K2) drops the waiting place", ok);
    list_set(0u);
    /* KNOB ACCEL OFF: one place a detent, each loaded */
    ui_prefs &= ~PREF_ACCEL;
    frames(300);
    c0 = pl_cursor(&total);
    sig = snd_sig();
    for (k = 0, loads = 0; k < 12u; k++) {
        turn(EN_K1, 1);
        if (snd_sig() != sig) { loads++; sig = snd_sig(); }
    }
    c1 = pl_cursor(&total);
    ok = c1 == (c0 + 12u) % total && !pl_pend_on && loads >= 11u;
    bad += check("PATCHES K1 with KNOB ACCEL OFF: 12 detents are 12 places, each loaded, nothing waits", ok);
    return bad;
}

/* L/RRY 1.1 (owner 2026-10-27, HANDOFF_V2 item 141): ONE pitch setting, TRANSPOSE (TRN, P_TRANS, -24..+24 semitones), STORED WITH THE PATCH: VOICE 1/2 K4; the CHORD page is
 * K1 CHRD, K2 VOIC, K3 STRUM (item 144), K4 free; the KEY OFFSET is gone (ext.h X27 is STRUM now). A loaded sound sets 0, a saved patch its own, undo swaps it, the keys follow it */
static int test_transpose_patch(void)
{
    int bad = 0, ok, ok2 = 0;
    uint32_t i, k, n = 0, sl = 41u;
    int16_t trn_snd, held;
    track_t *t;
    ui_power_on();
    t = TSEL;
    for (i = 0, ok = 0; i < NPAGES; i++) {
        for (k = 0; k < 4u && PAGES[i].scope == SC_TRACK; k++)       /* (the part pages: a GLOBAL page's ids are G_ ids, COMPRESSOR's 28 is G_CT) */
            n += PAGES[i].id[k] == P_TRANS;
        if (str_eq(PAGES[i].title, "VOICE 1/2"))
            ok = PAGES[i].fam == FAM_GLO && PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_VOICE && PAGES[i].id[1] == P_PRIO && PAGES[i].id[2] == P_DETUNE &&
                 PAGES[i].id[3] == P_TRANS;
        if (str_eq(PAGES[i].title, "CHORD"))
            ok2 = PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_CHRD && PAGES[i].id[1] == P_VOIC && PAGES[i].id[2] == XW_BASE + X_STRUM && PAGES[i].id[3] == 0xFFu;
    }
    bad += check("TRANSPOSE: VOICE 1/2's K4 (MODE PRIORITY DETUNE TRANSPOSE), on no other part page; -24..+24 semitones, default 0", ok && n == 1u &&
                 TP[P_TRANS].min == -24 && TP[P_TRANS].max == 24 && TP[P_TRANS].def == 0 && TP[P_TRANS].fmt == F_SEMI);
    bad += check("  the CHORD page: K1 CHRD, K2 VOIC, K3 STRUM (item 144), K4 no control (TRANSPOSE left it, the KEY OFFSET is gone)", ok2);
    bad += check("  the KEY OFFSET is gone: slot 27 is STRUM now (0..100 ms, learnable; item 144), no label KOFF", X_STRUM == 27 && str_eq(XTP[X_STRUM].label, "STRUM")   /* (L/RRY added slots after it: no longer the last) */
                  &&
                 XTP[X_STRUM].min == 0 && XTP[X_STRUM].max == 100 && map_code_ok(XW_BASE + X_STRUM) && str_eq(label_shown("TRN"), "TRANSPOSE") && str_eq(label_shown("KOFF"), "KOFF"));
    t->p[P_VOICE] = V_UNISON;                                                   /* (all four cards: PRIORITY and DETUNE act) */
    go_title("VOICE 1/2"); frame();
    t->p[P_TRANS] = 0;
    turn(EN_K4, -40); frame();
    ok = t->p[P_TRANS] == -24 && card_match(3, "TRANSPOSE") && card_match(2, "DETUNE");
    bad += check("  VOICE 1/2 in UNISON: K4 turns TRANSPOSE down to -24 (held there), the card says TRANSPOSE", ok);
    t->p[P_VOICE] = V_POLY; frame();                                            /* (POLY: PRIORITY and DETUNE hide, the cards after them move left: ui_draw.c) */
    turn(EN_K2, 3); frame();
    ok = card_match(1, "TRANSPOSE") && card_hidden(2) && card_hidden(3) && t->p[P_TRANS] > -24 && t->p[P_TRANS] <= -21;
    t->p[P_TRANS] = -24;
    bad += check("  .. in POLY the hidden PRIORITY and DETUNE leave TRANSPOSE on K2 (the card and the knob)", ok);
    t->p[P_CHRD] = CH_MAJ; t->p[P_AMODE] = 0; XV(t, X_STRUM) = 0;
    go_title("CHORD"); frame();
    ok = !card_hidden(0) && !card_hidden(1) && !card_hidden(2) && card_hidden(3) && card_match(2, "STRUM|OFF");
    turn(EN_K3, 5); frame();
    ok2 = XV(t, X_STRUM) > 0 && XV(t, X_STRUM) <= 100 && card_match(2, "STRUM|ms");
    bad += check("  the CHORD page (item 144): K3 STRUM, OFF at 0, K3 turns it up (ms); no card at K4", ok && ok2);
    t->p[P_CHRD] = CH_OFF; frame();
    ok = card_hidden(2);
    t->p[P_CHRD] = CH_MAJ; t->p[P_AMODE] = 1; frame();
    ok &= card_hidden(2);
    t->p[P_AMODE] = 0; t->p[P_VOICE] = V_MONO; frame();
    ok &= card_hidden(2);
    t->p[P_VOICE] = V_POLY; frame();
    ok &= !card_hidden(2);
    XV(t, X_STRUM) = 0;
    bad += check("  .. STRUM hides with CHRD OFF, with the ARP on, in MONO (it cannot act there); back with CHRD on, POLY, ARP off", ok);
    /* the keys: F3 (key 0) plays 53 + 12 x OCT + TRANSPOSE */
    song.octave = 0;
    scale_g = 0;
    t->p[P_CHRD] = CH_OFF;
    ok = kb_map(t, 0) == 53u - 24u;
    t->p[P_TRANS] = 7;
    ok &= kb_map(t, 0) == 60u;
    bad += check("  the keys follow it: F3 plays F1 at -24, C4 at +7 (no other octave is added)", ok);
    /* stored with the patch: SAVE stores it, a loaded sound sets its own (0), the saved patch brings its own back, undo swaps it */
    
    t = TSEL;
    sl_load(sl);
    t->p[P_TRANS] = -24;
    ok = up_patch_save_part(sl) == 0 && up_value(up_rec(sl), P_TRANS) == -24;
    sl_load(97u);
    trn_snd = t->p[P_TRANS];
    held = t->p[P_TRANS] = 5;                                                   /* (a change after the load: a load replaces it) */
    sl_load(sl);
    ok &= trn_snd == 0 && t->p[P_TRANS] == -24;
    bad += check("  stored with the patch: saved at -24, a sound loaded between sets 0, the saved patch brings -24 back", ok && held == 5);
    undo_swap();
    ok = t->p[P_TRANS] == 5;
    undo_swap();
    ok &= t->p[P_TRANS] == -24;
    bad += check("  undo of that load gives the part's TRANSPOSE before it (5) back, redo the patch's (-24)", ok);
    (void)sl_restore(sl);
    t->p[P_TRANS] = 0;
    return bad;
}

/* L/RRY 0.2.25: MENU > USB LEVEL is removed (USB audio is always at the fixed level). Its stored bit (ui_prefs 8) stays reserved: an old record that has it
 * still loads, the bit is kept as it is (the record's size and layout do not change) and nothing reads it; no MENU row, no editor id (10) */
static int test_usb_level(void)
{
    int bad = 0, ok = 1;
    uint32_t i;
    ui_power_on();
    frame();
    for (i = 0; i < MI_COUNT; i++)
        ok &= strcmp(MI_NAME[i], "USB LEVEL") != 0;
    {
        persist_t p;
        ui_prefs2 |= PREF_DEFAULTS >> 16;
        ui_prefs = 8u | PREF_ACCEL;                    /* (a record from before: USB LEVEL FIXED set) */
        settings_export(&p);
        ui_prefs = 0;
        ok &= settings_import(&p, (int)sizeof p) == 1 && ui_prefs == (8u | PREF_ACCEL);   /* (kept, ignored) */
        frame();
        ok &= ui_prefs == (8u | PREF_ACCEL);
    }
    bad += check("MENU > USB LEVEL is removed: no row of that name; an old record's bit 8 still loads and is kept, unread", ok);
    ui_prefs = 0;
    ui_prefs2 = 0;
    frame();
    return bad;
}

#if LRRY_CDC                                          /* (developer builds: the product has no console, no USB SERIAL row, no descriptor choice; tests/release_test.c) */
/* #67 MENU > USB SERIAL: ON by default (and in every older setting): the console presented, the descriptors as
 * before. OFF: audio + MIDI only, device class 0, bcdUSB 1.10 (CFG_DESC_PLAIN: a LRRY_CDC=0 build's bytes), applied
 * when the menu closes (one re-enumeration); saved; at boot the saved choice before USB starts (never on then off) */
static int dev_class(void)                              /* the device class GET_DESCRIPTOR sends now (-1: none) */
{
    const uint8_t *d;
    uint16_t n;
    return get_desc(0x0100, &d, &n) && n == 18u ? d[4] : -1;
}
static int dev_is(const uint8_t *want)                  /* the device descriptor sent now = want */
{
    const uint8_t *d;
    uint16_t n;
    return get_desc(0x0100, &d, &n) && n == 18u && !memcmp(d, want, 18);
}
static int plain_desc(void)                             /* device + configuration = the console-less bytes */
{
    const uint8_t *d, *c;
    uint16_t n, m;
    return get_desc(0x0100, &d, &n) && get_desc(0x0200, &c, &m) && n == 18u && !memcmp(d, DEV_DESC_PLAIN, 18) &&
           m == sizeof CFG_DESC_PLAIN && !memcmp(c, CFG_DESC_PLAIN, m);
}
static int test_usb_serial(void)
{
    int bad = 0, ok;
    ui_power_on();
    usb.up = 0;                                          /* (no SIE here: usb_cdc_switch only flips the descriptors) */
    frame();
    ok = usb_cdc_on && dev_class() == 0xEF && !(ui_prefs & PREF_SERIAL_OFF) && str_eq(MI_NAME[MI_SERIAL], "USB SERIAL") &&
         str_eq(menu_flag(MI_SERIAL)->name[0], "ON") && str_eq(menu_flag(MI_SERIAL)->name[1], "OFF");
    ok &= dev_is(DEV_DESC);
    bad += check("#67 MENU > USB SERIAL: the bit clear is ON, the console presented (misc / IAD, as before; 0.2.14: OFF is the default, persistence_test)", ok);
    settings_at(MI_SERIAL);
    ui_draw();
    turn(EN_K1, -1);
    ok = (ui_prefs & PREF_SERIAL_OFF) && usb_cdc_on;    /* left: OFF; applied when the menu closes */
    turn(EN_K1, 1); ok &= !(ui_prefs & PREF_SERIAL_OFF);   /* right: ON (the switch's knob right) */
    turn(EN_K3, -1); ok &= (ui_prefs & PREF_SERIAL_OFF) && ui.menu && usb_cdc_on;   /* (any knob left: OFF; OCT- is BACK) */
    press(B_HOME);
    ok &= ui.menu == 0 && usb_cdc_on;                 /* (HOME acts as it is let go: closed this frame) */
    frame();
    ok &= !ui.menu && !usb_cdc_on && !usb.config && plain_desc() && dev_class() == 0;
    bad += check("  a knob left OFF, right ON; the menu closed (HOME): audio + MIDI only, class 0", ok);
    {
        persist_t p;
        ui_prefs2 |= PREF_DEFAULTS >> 16;              /* (a 0.2.14 record: the one-time defaults done, read back as saved) */
        settings_export(&p);
        ui_prefs = 0;
        ok = settings_import(&p, (int)sizeof p) == 1 && ui_prefs == PREF_SERIAL_OFF;
        ok &= settings_import(&p, (int)sizeof p) == 1 && ui_prefs == PREF_SERIAL_OFF;     /* (again: the same) */
        /* boot (main.c): the settings, usb_serial_apply, then usb_start: the console-less descriptors from the start */
        usb_cdc_on = 1;
        usb.up = 0;
        usb_serial_apply();
        ok &= !usb_cdc_on && !usb.up && plain_desc();
        settings_export(&p);                            /* a 0.2.14 record with ON (the user's choice): ON, the console */
        p.favorites.snd[15][30] &= (uint8_t)~PREF_SERIAL_OFF;
        ok &= settings_import(&p, (int)sizeof p) == 1 && !(ui_prefs & PREF_SERIAL_OFF);
        usb_serial_apply();
        ok &= usb_cdc_on && dev_is(DEV_DESC);
        memset(&p.favorites, 0, sizeof p.favorites);   /* settings from before it (PER3): ON there, OFF once now (0.2.14's default) */
        p.magic = PERSIST_MAGIC;                     /* (a record with no favourites bytes: the flag clear, as 0.2.13 left it)*/
        ok &= settings_import(&p, (int)sizeof p) == 1 && (ui_prefs & PREF_SERIAL_OFF);
        usb_serial_apply();
        ok &= !usb_cdc_on && plain_desc();
    }
    bad += check("  saved with the settings (a 0.2.14 ON stays ON; older ones: OFF once); at boot the device enumerates with the saved choice", ok);
    {   /* OFF: the soft key and the update frames still come in (USB-MIDI SysEx, EP1) */
        static const uint8_t KEY[8] = {0x04, 0xF0, 0x22, 0x24, 0x07, 0x35, 0x7D, 0xF7};
        ui_prefs = PREF_SERIAL_OFF;
        frame();
        usb.uboot_req = 0;
        ok = !usb_cdc_on && ep1_take(KEY, sizeof KEY) && usb.uboot_req;
        usb.uboot_req = 0;
        bad += check("  OFF: the soft key (SysEx on the MIDI endpoint) still asks for UPDATE MODE", ok);
    }
    ui_prefs = 0;
    ui_prefs2 = 0;
    frame();
    return bad;
}

#endif

/* MENU (1.0.5: in tabs): every row reachable with SELECT, each tab its own page; #46 MENU > ANIM: ON by
 * default (and in every older setting), OFF snaps the rolling digits, the piano roll and the menu's tabs */
static int test_menu_prefs(void)
{
    int bad = 0, ok = 1;
    uint32_t k, j;
    uint64_t seen = 0;
    static uint16_t shot[MTAB_COUNT][240 * 240];
    ui_power_on();
    ui_prefs = 0;
    hold(B_HOME);
    turn(EN_SELECT, -9);
    for (k = 0; k < MTAB_LIST; k++) {               /* every section of the list opened, SELECT right through its rows */
        ok &= ui.menu == 6 && menu_sec() == k;
        press(B_OCTUP);
        ok &= ui.menu == 1 && menu_tab() == k;
        for (j = 0; j < 20u; j++) {
            seen |= 1ull << ui.menu_sel;
            ok &= menu_tab() == k && menu_shown(ui.menu_sel);
            turn(EN_SELECT, 1);
        }
        ui.force = 1; ui_draw();                    /* (the section's last row shown) */
        memcpy(shot[k], host_screen, sizeof shot[k]);
        for (j = 0; j < k; j++) ok &= memcmp(shot[j], shot[k], sizeof shot[k]) != 0;
        press(B_OCTDN);                             /* back to the list */
        turn(EN_SELECT, 1);                         /* the next section; the last: stays */
    }
    {   /* every shown row is reached; the retired CPU METER, BUTTON MAP and L/RRY's hidden PART FX row are not */
        uint64_t want = 0;
        uint32_t r;
        for (r = 0; r < MI_COUNT; r++)
            if (MI_TAB[r] < MTAB_LIST && menu_shown(r))
                want |= 1ull << r;
        ok &= seen == want && !(seen & (1ull << MI_CPU)) && !(seen & (1ull << MI_PANEL));
    }
    menu_close();
    hold(B_HOME); turn(EN_SELECT, 5); press(B_OCTUP);
    bad += check("SETTINGS: SELECT reaches every shown row of every section (CPU METER, BUTTON MAP, PART FX passed by), each section a page of its own", ok);
    ui.menu_sel = 0;
    /* ANIM */
    ui.menu_sel = MI_ANIM;
    ok = str_eq(MI_NAME[MI_ANIM], "ANIMATION") && !(ui_prefs & PREF_ANIM_OFF);
    turn(EN_K1, 1); ok &= !(ui_prefs & PREF_ANIM_OFF) && (ui_idle & 1u) && menu_get(MI_ANIM) == 2u;   /* right: IDLE (1.2) */
    turn(EN_K1, 1); ok &= (ui_idle & 1u) && str_eq(menu_vname(MI_ANIM, menu_get(MI_ANIM)), "IDLE");  /* (the end) */
    turn(EN_K1, -1); ok &= !(ui_prefs & PREF_ANIM_OFF) && !ui_idle && menu_get(MI_ANIM) == 0u;      /* left: ON */
    turn(EN_K1, -1); ok &= (ui_prefs & PREF_ANIM_OFF) != 0 && !ui_idle;                             /* left: OFF */
    turn(EN_K1, -1); ok &= (ui_prefs & PREF_ANIM_OFF) != 0;                                         /* (the end) */
    turn(EN_K1, 1); ok &= !(ui_prefs & PREF_ANIM_OFF) && !ui_idle;                                  /* right: ON */
    turn(EN_K2, -1); ok &= (ui_prefs & PREF_ANIM_OFF) && ui.menu;  /* (any knob left: OFF; OCT- is BACK) */
    ok &= !(ui_prefs & ~(uint32_t)PREF_ANIM_OFF);                 /* (no other setting moved) */
    press(B_HOME);
    bad += check("#46 SETTINGS > ANIMATION: ON by default, the knobs step OFF ON IDLE (1.2), the values 0 ON 1 OFF 2 IDLE",
                 ok && !ui.menu && str_eq(ANIM_N[0], "ON") && str_eq(ANIM_N[1], "OFF"));
    ui_prefs = 0;
    ui_idle = 0;
    {   /* (owner 2026-11-28: from the power-on sound's own CHORUS DEPTH, whatever it is; it was 60 once, the check stood on 60 -> 61) */
        int16_t cd0;
        ui_power_on(); roll_settle();
        cd0 = song.g[G_CDEPTH];
        turn(EN_K4, 1);
        ok = song.g[G_CDEPTH] == cd0 + 1 && ui.roll[3].from[0];      /* ON: one step up rolls */
        ui_power_on(); ui_prefs = PREF_ANIM_OFF; roll_settle();      /* (ui_power_on clears the favorites record) */
        cd0 = song.g[G_CDEPTH];
        turn(EN_K4, 1);
        ok &= song.g[G_CDEPTH] == cd0 + 1 && !ui.roll[3].from[0] && roll_static_now();   /* OFF: the value at once, static */
    }
    bpm_nudge(1);
    ok &= !ui.roll[ROLL_BPM].from[0];
    bad += check("#46 ANIM OFF: the card values and the header BPM snap (no rolling digits), the frame is static", ok);
    {   /* the piano roll's view: ON glides toward the notes over frames, OFF jumps there at once */
        track_t *t = TSEL;
        uint32_t lo_on;
        ui_power_on();
        for (k = 0; k < NSTEP; k++) step_clear(&t->step[k]);
        t->step[0].n = 1; t->step[0].note[0] = 30; t->step[0].time = ST_NOTE;
        ui.force = 0;
        proll.init = 0; pr_follow(t); ui.frame++;
        t->step[0].note[0] = 90; pr_follow(t); lo_on = proll.lo;
        ui_prefs = PREF_ANIM_OFF;
        proll.init = 0; t->step[0].note[0] = 30; pr_follow(t); ui.frame++;
        t->step[0].note[0] = 90; pr_follow(t);
        ok = proll.moving == 0 && proll.lo > lo_on && lo_on != 0u;
        if (!ok) printf("  piano roll view: ON %u, OFF %u (moving %u)\n", lo_on, proll.lo, proll.moving);
        bad += check("#46 ANIM OFF: the piano roll's view jumps to the notes (ON: it glides)", ok);
    }
    {   /* saved with the settings; settings from before it: ON */
        persist_t p;
        ui_prefs = PREF_ANIM_OFF;
        settings_export(&p);
        ui_prefs = 0;
        ok = settings_import(&p, (int)sizeof p) == 1 && (ui_prefs & PREF_ANIM_OFF);
        memset(&p.favorites, 0, sizeof p.favorites);
        p.magic = PERSIST_MAGIC;                     /* (a record with no favourites bytes: the flag clear, as 0.2.13 left it)*/
        ok &= settings_import(&p, (int)sizeof p) == 1 && !(ui_prefs & PREF_ANIM_OFF);   /* (0.2.14: + the new defaults) */
        bad += check("#46 ANIM saved with the settings; settings from before it: ON", ok);
    }
    ui_prefs = 0;
    return bad;
}

/* L/RRY 0.2.2: FLAT is the only look. MENU has no STYLE (and no LARGE, no HELP: their ids are retired); a stored STYLE byte of
 * an older setting (LINE 1, the retired PIXEL 2, anything) and a stored LARGE / HELP bit are ignored: the SURF cards stay, the
 * normal layout stays, and the settings record round-trips untouched (idempotent) */
static int test_flat_only(void)
{
    int bad = 0, ok = 1;
    uint32_t i;
    persist_t p, q;
    ui_power_on();
    frame();
    for (i = 0; i < MI_COUNT; i++)
        ok &= strcmp(MI_NAME[i], "STYLE") && strcmp(MI_NAME[i], "LARGE") && strcmp(MI_NAME[i], "HELP");
    ok &= ui_prefs == 0u;
    bad += check("MENU: no STYLE, LARGE or HELP row; the cards are SURF (FLAT)", ok);
    settings_export(&p);
    p.favorites.snd[15][29] = 1;                    /* LINE of an older setting */
    p.favorites.snd[15][30] = (uint8_t)(p.favorites.snd[15][30] | 32u);       /* LARGE ON */
    p.favorites.snd[15][24] = (uint8_t)(p.favorites.snd[15][24] | 8u);        /* HELP ON */
    ok = settings_import(&p, (int)sizeof p) == 1;
    q = p;
    ok &= settings_import(&q, (int)sizeof q) == 1 && !memcmp(&p, &q, sizeof p);
    ui.force = 1; frame();
    p.favorites.snd[15][29] = 2;                    /* the retired PIXEL, and an unknown value */
    ok &= settings_import(&p, (int)sizeof p) == 1;
    p.favorites.snd[15][29] = 7;
    ok &= settings_import(&p, (int)sizeof p) == 1;
    ui.force = 1; frame();
    bad += check("an older setting with STYLE LINE (or PIXEL, or junk), LARGE ON, HELP ON: imported, ignored, FLAT drawn", ok);
    ui_power_on(); frame();
    return bad;
}

/* L/RRY 0.2.9: the CPU bar under the header's battery (ui_draw.c cpu_bar_poll / draw_cpu_bar; MENU > DISPLAY > CPU METER). The load of the
 * last second from the audio counters (cpu_sum / cpu_n / cpu_miss), 8 steps, amber from 70 %, red from 85 %, the whole bar red for the
 * second after a missed half; the header redraws only when the step or colour changes; the setting's bit (ui_prefs2 bit 4, clear = ON) */
static void cpu_window(uint32_t pct, uint32_t miss)    /* a second of 100 halves at pct % of their time, then the bar's poll */
{
    fm1_ms += 1000u;
    cpu_n += 100u;
    cpu_sum += pct * CPU_BUDGET_US;
    cpu_miss += miss;
    cpu_bar_poll();
}
static int test_cpu_bar(void)
{
    int bad = 0, ok = 1;
    static const struct { uint16_t pct; uint8_t step, lvl; } TH[] = {
        {0, 0, 0}, {1, 1, 0}, {12, 1, 0}, {13, 2, 0}, {50, 4, 0}, {69, 6, 0}, {70, 6, 1}, {84, 7, 1}, {85, 7, 2}, {100, 8, 2}, {170, 8, 2}};
    uint32_t i;
    persist_t pr;
    ui_power_on();
    ui_prefs2 = 7u;                                     /* an older setting (the three bits of 1.2): the bar is ON */
    ok = !menu_get(MI_CPU) && str_eq(MI_NAME[MI_CPU], "CPU METER") && MI_TAB[MI_CPU] == 0xFFu && menu_n(MI_CPU) == 2u &&
         str_eq(menu_vname(MI_CPU, 0), "ON") && str_eq(menu_vname(MI_CPU, 1), "OFF") && mtab_pages(MTAB_SYSTEM) == 2u && !menu_shown(MI_CPU);
    bad += check("0.2.9 CPU METER: ON / OFF, ON in an older setting (bit clear); no row (retired), SYSTEM two pages", ok);
    menu_put(MI_CPU, 1);
    ok = menu_get(MI_CPU) == 1u && ui_prefs2 == (7u | 0x10u) && !ui_prefs && !ui_rec_prefs && menu_step(MI_CPU, 1) == 0u;
    ui_prefs2 |= 0x80u;                                 /* (0.2.14: a record with the new defaults done, so the bytes read back as saved) */
    settings_export(&pr);
    menu_put(MI_CPU, 0);
    ok &= !menu_get(MI_CPU) && ui_prefs2 == (7u | 0x80u) && menu_step(MI_CPU, -1) == 1u;
    ok &= settings_import(&pr, sizeof pr) == 1 && menu_get(MI_CPU) == 1u && ui_prefs2 == (7u | 0x10u | 0x80u);   /* the saved OFF comes back */
    menu_put(MI_CPU, 0);
    settings_export(&pr);
    menu_put(MI_CPU, 1);
    ok &= settings_import(&pr, sizeof pr) == 1 && !menu_get(MI_CPU);
    pr.favorites.snd[15][24] = 7;                   /* an older record: its byte holds the three old bits only */
    ok &= settings_import(&pr, sizeof pr) == 1 && !menu_get(MI_CPU) && ui_prefs2 == (7u | 0x80u);   /* (+ 0.2.14's flag: its defaults done once) */
    bad += check("0.2.9 CPU METER OFF is saved with the settings (its own bit, the others stay) and read back; an older record loads ON", ok);
    ui_prefs2 = 0;
    ok = 1;
    for (i = 0; i < NELEM(TH); i++) {                   /* the steps and colour levels by load */
        memset(&cpub, 0, sizeof cpub);
        cpu_window(0, 0);                               /* (the first poll only sets the window) */
        cpu_window(TH[i].pct, 0);
        ok &= cpub.step == TH[i].step && cpub.lvl == TH[i].lvl;
        if (!ok) { printf("    CPU bar %u %%: step %u level %u (want %u %u)\n", TH[i].pct, cpub.step, cpub.lvl, TH[i].step, TH[i].lvl); break; }
    }
    bad += check("0.2.9 CPU bar: 8 steps (any load shows one), theme colour below 70 %, amber from 70 %, red from 85 %, full from 100 %", ok);
    memset(&cpub, 0, sizeof cpub);
    cpu_window(0, 0);
    cpu_window(20, 0);
    ok = cpub.step == 2u && cpub.lvl == 0u;
    cpu_window(20, 1);                                  /* a half missed its time: the whole bar red */
    ok &= cpub.step == 8u && cpub.lvl == 2u;
    fm1_ms += 500u;
    cpu_bar_poll();                                     /* (inside the window: unchanged, no second read) */
    ok &= cpub.step == 8u && cpub.lvl == 2u;
    cpu_window(20, 0);                                  /* the next second without a miss: back to the load */
    ok &= cpub.step == 2u && cpub.lvl == 0u;
    fm1_ms += 9000u;                                    /* no header drawn for a long time (a menu): a fresh window, the old miss is not shown */
    cpu_n += 100u; cpu_sum += 20u * CPU_BUDGET_US; cpu_miss += 3u;
    cpu_bar_poll();
    ok &= cpub.step == 2u && cpub.lvl == 0u;
    bad += check("0.2.9 CPU bar: a missed block flashes the whole bar red for the next second; a long gap starts a fresh window", ok);
    /* (L/RRY 1.1: the bar is no longer drawn anywhere, ui_draw.c draw_cpu_bar / cpu_bar_state have no caller since the battery moved to the footer: the two checks of its pixels, "x 215..236, y 19..23 .. in the
     * header .. OFF draws nothing" and "under the battery .. no ink between x 208 and 214", are gone with the feature (item 127); the window, steps and colour levels above stay, cpu_bar_poll is still there) */
    ui_prefs2 = 0;
    ui_power_on();
    return bad;
}

/* L/RRY 0.2.10 (owner): the header has no number, no asterisk and no REC mark, on any page. The armed-for-recording mark is a red dot
 * and "REC" in the footer's second row (ui_draw.c foot_rec_mark), on every page while any part is armed: filled dot = the selected part,
 * outlined = another one only */
static uint32_t head_ink_cols(int32_t x0, int32_t x1)  /* header columns x0..x1 with anything not BG */
{
    uint32_t n = 0;
    for (int32_t x = x0; x <= x1; x++)
        for (int32_t y = 2; y < 22; y++)
            if (swap16(host_screen[(uint32_t)y * 240u + (uint32_t)x]) != T_BG) { n++; break; }
    return n;
}
static uint32_t foot_rec_px(void)                       /* footer pixels in the REC colour */
{
    uint32_t n = 0, x, y;
    for (y = 0; y < H_FOOT; y++)
        for (x = 0; x < 240u; x++)
            n += swap16(host_screen[(Y_FOOT + y) * 240u + x]) == T_REC;
    return n;
}
/* cloud job G, task 4: the A / B letter takes 15 px of the page title's room (ui_draw.c head_ab). For every page that shows it , the level draw_head
 * sets the title in (0 M with the octave, 1 S with it, 2 M without it, 3 does not fit) with and without the letter, at octave 0 and at the widest octaves: the pages the letter moves to a smaller
 * level are listed (information), a title that fits at no level fails */
static uint32_t head_fit_level(const char *tb, uint32_t pi, int oct, int ab)
{
    char ob[8];
    int32_t ow, iw = 0, ib[4] = {0, 0, 0, 0}, lb, rb, tw;
    uint32_t lv;
    str_cpy(ob, song.octave > 0 ? "+" : "", sizeof ob);
    fmt_int(ob + str_len(ob), song.octave);
    ow = text_w(&AF_S, "OCT") + 4 + text_w(&AF_M, ob);
    if (pi != ICON_NONE) {
        icon_ink(16, pi, ib);
        iw = ib[2] - ib[0] + 4;
    }
    for (lv = 0; lv < 3u; lv++) {
        int oc_on = oct && lv < 2u;
        const aafont_t *fo = lv == 1u ? &AF_S : &AF_M;
        lb = HEAD_LEFT_R + (ab ? HEAD_AB_W : 0) + 4;
        rb = oc_on ? HEAD_GRP_R - ow - 6 : HEAD_ROOM_R;
        tw = iw + text_w(fo, tb);
        if (tw <= rb - lb)
            return lv;
    }
    return 3u;
}
static int test_head_ab_fit(void)
{
    int bad = 0, ok = 1;
    uint32_t i, o, n = 0, drops = 0;
    static const int OCT[3] = {0, -3, 3};
    ui_power_on();
    morph_roll(1);
    frames(8);
    for (i = 0; i < NPAGES; i++) {
        char tb[24];
        uint32_t pi;
        ui.page = (uint8_t)i;
        if (!head_ab_on())
            continue;
        n++;
        head_page_title(tb, &pi);
        for (o = 0; o < 3u; o++) {
            uint32_t with, without;
            song.octave = (int8_t)OCT[o];
            with = head_fit_level(tb, pi, OCT[o] != 0, 1);
            without = head_fit_level(tb, pi, OCT[o] != 0, 0);
            if (with == 3u)
                ok = 0;
            if (with != without) {
                drops++;
                printf("ui: head letter: \"%s\" (octave %+d) goes from level %u to %u\n", tb, OCT[o], without, with);
            }
        }
    }
    song.octave = 0;
    printf("ui: head letter: %u pages show it; %u title/octave cases move to a smaller font or drop the octave (level 0 M+octave, 1 S+octave, 2 M, 3 none)\n", n, drops);
    bad += check("0.2.26 header letter: every page title that shows it fits the room left of the octave and the battery at some level, at octave 0 and +-3", ok && n > 20u);
    return bad;
}

static int test_head_rec_foot(void)
{
    int bad = 0, ok = 1, fok = 1;
    uint32_t pg, n_self = 0;
    ui_power_on();
    settings.palette = 0; palette_set(0);
    frames(50);
    trk.step[0].note[0] = 70; trk.step[0].n = 1;
    for (pg = 0; pg < 4u; pg++) {
        if (pg == 1u) open_family(FAM_SEQ);
        if (pg == 2u) open_family(FAM_EDIT);
        if (pg == 3u) go_main_to(HP_MORPH);
        song.rec = 1u;
        memset(host_screen, 0, sizeof host_screen);
        ui.force = 1; draw_head(); draw_foot(); ui.force = 0;
        ok &= head_ab_on() ? head_ink_cols(33, 46) != 0 : !head_ink_cols(33, 46);   /* nothing after the part badges: no number, no asterisk, no REC mark (cloud job G: the A / B letter, on the sound pages with a live morph) */
        n_self = foot_rec_px();
        song.rec = 0;
        memset(host_screen, 0, sizeof host_screen);
        ui.force = 1; draw_foot(); ui.force = 0;
        fok &= n_self > 20u && foot_rec_px() == 0u;
    }
    bad += check("header: no number, no asterisk and no REC mark after the part badge, armed or not, on every page", ok);
    bad += check("footer: a red dot and REC on every page while the part is armed, none otherwise", fok);
    ui_power_on();
    return bad;
}

/* L/RRY 0.2.2: a short press of SAVE opens the page that fits: PATTERNS from the sequencer (SEQ's pages), else PATCHES; TOOLS never first; hold SAVE on PATTERNS saves over the slot picked */
static int test_save_opens(void)
{
    int bad = 0, ok;
    static const struct { const char *from; uint32_t want; } T[] = {
        {"LFO 1", GR_BROWSE}, {"ENV 2", GR_BROWSE}, {"STEP", GR_PATS}, {"PARAMETER LOCKS", GR_PATS}, {"MIXER: OSC 1", GR_BROWSE},
        {"MORPH", GR_BROWSE}, {"REVERB 1/2", GR_BROWSE}, {"AMP ENV", GR_BROWSE},
    };
    uint32_t i;
    for (i = 0; i < NELEM(T); i++) {
        ui_power_on();
        go_title(T[i].from);
        press(B_SAVE);
        ok = !at_home() && cur_page()->fam == FAM_SAVE && cur_page()->graph == T[i].want;
        if (!ok)
            printf("  save_opens %s -> %s\n", T[i].from, cur_page()->title);
        bad += check("SAVE opens the page that fits (SEQ's pages: PATTERNS; the others: PATCHES)", ok);
    }
    ui_power_on();                                      /* HOME counts as any other page; TOOLS is never the first */
    go_main_to(HP_MORPH);
    press(B_SAVE);
    bad += check("  from HOME: PATCHES", cur_page()->graph == GR_BROWSE);
    press(B_SAVE);
    bad += check("  SAVE again inside the family: the next page (PATTERNS after PATCHES)", cur_page()->graph == GR_PATS);
    press(B_SAVE);
    bad += check("  .. then TOOLS", cur_page()->graph == GR_TOOLS);
    press(B_SAVE);
    bad += check("  .. and round to PATCHES (TOOLS is never the first page)", cur_page()->graph == GR_BROWSE);
    turn(EN_SELECT, -1);
    bad += check("  SELECT moves between the three", cur_page()->fam == FAM_SAVE && cur_page()->graph != GR_BROWSE);

    /* hold SAVE on PATTERNS: SAVE OVER <name>? */
    ui_power_on();
    go_title("PATTERNS");
    ui.ppick = 4;
    hold(B_SAVE);
    bad += check("hold SAVE on PATTERNS: the dialog for the slot picked (not the patch's)", ui.confirm == CF_HOLD_PSLOT && ui.confirm_trk == 4u);
    press(B_OCTDN);
    bad += check("  OCT-: nothing saved", !ui.confirm && !ps_changed(4));
    hold(B_SAVE);
    press(B_OCTUP);
    bad += check("  OCT+: saved at once, no NAME screen", !ui.confirm && !name_on() && ps_changed(4) && msg_is("SAVED P05"));
    return bad;
}

/* ---------------------------------------------------------------- item 152 (2026-10-28, owner's test9 report) --- */
/* A. FLICKER: a change on a page (the MORPH fader's colour, a patch load, the PATCHES TYPE) draws the page again WITHOUT the BG fill that went to the panel before the cards (ui_refresh,
 * draw_frame): no pixel of the screen shows a value between the one before the frame and the one after (host_fl_*), and the screen equals a hard forced redraw (nothing stale left by not filling).
 * C. PATCHES: the header shows PATCHES at every patch (M on a higher baseline), the title's pixels are the same at all 128 patches.
 * D. MATRIX: the destination's smaller steps are the Bold face (L, T), never M or S, and fit their room.
 * E. MATRIX: the rows show the amounts as the fader sounds them (End B at the fader's B end), like the AMT card */
static uint32_t screen_hash(uint32_t y0, uint32_t y1, uint32_t x0, uint32_t x1)
{
    uint32_t h = 2166136261u, x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            h = (h ^ host_screen[y * 240u + x]) * 16777619u;
    return h;
}
static int forced_equals_now(const char *what)           /* the screen now against a hard forced redraw of the same state */
{
    static uint16_t keep[240 * 240];
    uint32_t i, diff = 0;
    frames(800);                                         /* (the rolling digits settle) */
    memcpy(keep, host_screen, sizeof keep);
    ui.force = 1;
    frame();
    for (i = 0; i < 240u * 240u; i++)
        diff += keep[i] != host_screen[i];
    if (diff)
        printf("    item 152 A %s: %u pixels differ from a hard redraw\n", what, diff);
    return diff == 0;
}
static int test_item152_flicker(void)
{
    int bad = 0, ok = 1, ok_eq = 1, ok_soft = 1;
    uint32_t i, n, flashed = 0, steps = 0, hs[130], same = 1;
    /* MORPH page: the fader's colour moves A -> B */
    ui_power_on();
    go_main_to(HP_MORPH);
    frames(160);
    for (i = 0; i < 12u; i++) {
        host_fl_begin();
        turn(EN_K1, 4);
        n = host_fl_end(0, 240);
        flashed += n;
        steps++;
        ok_soft &= ui.force == 0;
    }
    ok &= flashed == 0u;
    if (flashed)
        printf("    item 152 A MORPH: %u pixels flashed in %u fader steps\n", flashed, steps);
    ok_eq &= forced_equals_now("MORPH");
    bad += check("item 152 A: the MORPH fader moving (colour A -> B) draws the page again with no blank frame (no pixel shows a value between before and after)", ok && ok_soft);
    bad += check("item 152 A:   .. and the screen equals a hard forced redraw (the BG between the cards needs no fill)", ok_eq);
    /* PATCHES: K1 through 128 patches, TYPE, FAV */
    ui_power_on();
    go_title("PATCHES");
    frames(160);
    flashed = 0;
    for (i = 0; i < 128u; i++) {
        host_fl_begin();
        turn(EN_K1, 1);
        n = host_fl_end(0, 240);
        flashed += n;
        hs[i] = screen_hash(0, 24, 47, 193);             /* the title's room (UT_TITLE_L .. UT_TITLE_R) */
        if (i > 0 && hs[i] != hs[0])
            same = 0;
    }
    bad += check("item 152 A: PATCHES, K1 through the list: no blank frame at any patch", flashed == 0u);
    if (flashed)
        printf("    item 152 A PATCHES: %u pixels flashed\n", flashed);
    host_fl_begin();
    turn(EN_K2, 1);                                      /* TYPE */
    n = host_fl_end(0, 240);
    host_fl_begin();
    turn(EN_K2, -1);
    n += host_fl_end(0, 240);
    host_fl_begin();
    turn(EN_K4, 1);                                      /* FAV (L/RRY: K4; K3 is SAVE, it opens the save window) */
    n += host_fl_end(0, 240);
    bad += check("item 152 A:   .. the TYPE and the FAV card: no blank frame", n == 0u);
    bad += check("item 152 A:   .. and the screen equals a hard forced redraw", forced_equals_now("PATCHES"));
    bad += check("item 152 C:   .. the title's pixels are the same at all 128 patches (PATCHES, one face, one baseline)", same);
    {   /* where the message would stand: M on caps rows 4 .. 14 against the title's T on 6 .. 16 (reported, not changed: other messages use it) */
        uint32_t k;
        int32_t ty0 = -1;
        screen_read();
        for (k = 0; k < txt_n; k++)
            if (!strcmp(txt_log[k].s, "PATCHES") && txt_log[k].y0 < 24) ty0 = txt_log[k].y0;
        bad += check("item 152 C:   .. the title PATCHES is drawn in the header's title face (T) on its baseline", ty0 >= 0);
    }
    return bad;
}
/* item 153 (owner): the capsule's third cell. POLY keeps the number of voices still free; MONO shows M, LEGATO L, UNISON U in its place (each part its own letter). The cell is
 * compared with head_capsule drawn directly with the number / the letter, so the test sees the pixels, not the code path. The A / B letter cell is not touched */
static void cap_cell(uint32_t part, uint16_t *out)       /* the header's capsule cells (all three), rows 0..H_HEAD; L/RRY's one capsule stands at the right (ui_draw.c draw_head) */
{
    int32_t x0 = 240 - CAP_X - CAP_W, x, y;
    (void)part;
    for (y = 0; y < H_HEAD; y++)
        for (x = 0; x < CAP_W; x++)
            out[y * CAP_W + x] = host_screen[(Y_HEAD + y) * 240 + x0 + x];
}
static int test_item153_capsule(void)
{
    /* L/RRY: one part, one capsule; the modes POLY MONO LEGATO (UNISON is not offered: params.c N_VOICE) */
    int bad = 0, ok_ref = 1, ok_poly = 1, ok_diff = 1, ok_ab = 1;
    static const char CH[4] = {0, 'M', 'L', 'U'};
    static uint16_t got[H_HEAD * 40], ref[H_HEAD * 40], seen[4][H_HEAD * 40];
    uint32_t m, a, b, i, nm = (uint32_t)TP[P_VOICE].max + 1u;
    ui_power_on();
    settings.palette = 0; palette_set(0);
    go_main_to(HP_MORPH);
    frames(20);
    for (m = 0; m < nm; m++) {
        uint32_t lit, bb, nv;
        int32_t code;
        trk.p[P_VOICE] = (int16_t)m;
        memset(host_screen, 0, sizeof host_screen);
        ui.force = 1; draw_head(); ui.force = 0;
        cap_cell(0, got);
        {
            uint8_t n[2];
            nv = head_notes(n);
            code = m == V_POLY ? (nv == 1u ? (int32_t)n[0] : -1) : -(int32_t)CH[m];   /* (the number: the part's free voices; MONO / LEGATO their letter) */
        }
        lit = 1u;
        bb = morph_fader_of() >= 127u;
        memset(host_screen, 0, sizeof host_screen);
        cv_begin(240, H_HEAD, T_BG);
        head_capsule(240 - CAP_X - CAP_W, 0, lit, bb, code, code == 0 || (nv == 1u && head_notes_cpu()));   /* (as draw_head: its place and its hot flag) */
        cv_blit(0, Y_HEAD);
        cap_cell(0, ref);
        for (i = 0; i < (uint32_t)(H_HEAD * CAP_W); i++)
            if (got[i] != ref[i])
                ok_ref = 0;
        if (m == V_POLY)
            ok_poly &= code >= 0;
        memcpy(seen[m], got, sizeof seen[m]);
    }
    for (a = 0; a < nm; a++)                             /* the looks (number, M, L) all differ in the third cell */
        for (b = a + 1u; b < nm; b++) {
            uint32_t same = 1, x, y;
            for (y = 0; y < H_HEAD; y++)
                for (x = 2u * CAP_NUM_W; x < CAP_W; x++)
                    if (seen[a][y * CAP_W + x] != seen[b][y * CAP_W + x])
                        same = 0;
            if (same)
                ok_diff = 0;
        }
    for (a = 1; a < nm; a++) {                           /* the A / B cell and the part number cell are the same in all */
        uint32_t x, y;
        for (y = 0; y < H_HEAD; y++)
            for (x = 0; x < 2u * CAP_NUM_W; x++)
                if (seen[a][y * CAP_W + x] != seen[0][y * CAP_W + x])
                    ok_ab = 0;
    }
    trk.p[P_VOICE] = (int16_t)V_POLY;
    bad += check("item 153: the capsule's third cell = head_capsule with the number in POLY and with M / L in MONO / LEGATO (pixel for pixel)", ok_ref && ok_poly);
    bad += check("item 153:   .. number, M, L all look different", ok_diff);
    (void)ok_ab;                                         /* (2026-11-18: DUELL's A / B and part number cells are gone: the header's number is AVAILABLE VOICES, which follows the mode) */
    return bad;
}
static int test_item152_matrix(void)
{
    int bad = 0, ok_face = 1, ok_fit = 1, seen_t = 0, seen_l = 0, ok_view = 1;
    uint32_t d, k, a;
    static const int8_t AM[2] = {-64, 63};
    ui_power_on();
    go_title("MATRIX");
    for (a = 0; a < 2u; a++)
        for (d = 1; d < MD_N; d++) {
            TSEL->p[P_M1SRC] = MS_LFO;
            TSEL->p[P_M1DST] = (int16_t)d;
            TSEL->p[P_M1AMT] = AM[a];
            mod_ui_slot = 0;
            screen_read();
            for (k = 0; k < txt_n; k++) {
                int32_t row = 56;                        /* MX_Y0, row 0 */
                if (txt_log[k].y0 >= row + 17 && txt_log[k].y1 < row + 38 && txt_log[k].x0 >= 30) {   /* the lower line of the row: the destination and the amount */
                    const void *f = txt_log[k].f;
                    if (f == (const void *)&AF_T) seen_t = 1;
                    if (f == (const void *)&AF_L) seen_l = 1;
                    if (f != (const void *)&AF_T && f != (const void *)&AF_L && !((f == (const void *)&AF_M || f == (const void *)&AF_S) && !strcmp(txt_log[k].s, "%"))) {   /* (L/RRY: the unit sign lighter (M) beside its Bold amount, as SETTINGS' Hz) */
                        ok_face = 0;
                        printf("    item 152 D: dst %u '%s' drawn in another face\n", d, txt_log[k].s);
                    }
                    if (txt_log[k].x1 > 236 || txt_log[k].x0 < 33) {
                        ok_fit = 0;
                        printf("    item 152 D: dst %u '%s' box %d .. %d\n", d, txt_log[k].s, txt_log[k].x0, txt_log[k].x1);
                    }
                }
            }
        }
    bad += check("item 152 D: MATRIX rows: the destination's name and the amount are in the Bold faces at every step (L, else T), never the thin M or S (the % sign beside it may be)", ok_face && seen_t && seen_l);
    bad += check("item 152 D:   .. every destination x both widest amounts fits the row", ok_fit);
    /* E: the rows follow the fader: End B at 127 */
    {
        uint32_t seed, moved = 0;
        char want[16], ex[16];
        const char *u;
        ui_power_on();
        TSEL->p[P_M1SRC] = MS_LFO; TSEL->p[P_M1DST] = MD_CUT; TSEL->p[P_M1AMT] = 20;
        TSEL->p[P_M2SRC] = MS_ENV; TSEL->p[P_M2DST] = MD_TIMBRE; TSEL->p[P_M2AMT] = -30;
        go_title("MATRIX");
        morph_act(MQ_AMOUNT, 60u);
        morph_act(MQ_ROLL, 1u);
        frames(64);
        morph_act(MQ_FADER, 127u);
        frames(160);
        moved = morph_view(MSLOT_AMT(0)) != TSEL->p[P_M1AMT];
        param_format(&TP[P_M1AMT], morph_view(MSLOT_AMT(0)), want, &u);
        param_format(&TP[P_M1AMT], TSEL->p[P_M1AMT], ex, &u);
        screen_read();
        for (k = 0, seed = 0; k < txt_n; k++)
            if (txt_log[k].y0 >= 56 + 17 && txt_log[k].y1 < 56 + 38 && !strcmp(txt_log[k].s, want))
                seed = 1;
        ok_view = moved && seed;
        if (!ok_view)
            printf("    item 152 E: End B moved the amount: %u, row shows '%s' (the Original '%s')\n", moved, seed ? want : "?", ex);
        bad += check("item 152 E: MATRIX rows show the amount as the fader sounds it (at B: the rolled End B's), as the AMT card does", ok_view);
    }
    return bad;
}

/* ---------------------------------------------------------------- item 156 (owner-approved design: the CELL pages, TEMPLATE 8) --- */
/* The pages whose picture was only the calm curve (CHORUS, DELAY 1/2, DELAY 2/2, REVERB 1/2, REVERB 2/2, VOICE 1/2, VOICE 2/2; not ARP 3/3: it keeps its old layout and live scope) have no picture: the cards that show are big cells,
 * placed by their number (4: 2 x 2 of 116 x 92 at x 3 / 121, y 27 / 124; 3: one 234 wide on top, two under it; 2: two wide rows; 1: one wide on top). The expected rectangles are written here from the design,
 * not taken from the firmware. A CHOICE has a segment bar: 1/N of the track at the option's place in the knob's order (a switch: a half); a value keeps its bar from the left */
static void c156_rect(uint32_t n, uint32_t k, int32_t r[4])
{
    r[3] = 92;
    if (n >= 4u) { r[0] = 3 + 118 * (int32_t)(k & 1u); r[1] = 27 + 97 * (int32_t)(k >> 1); r[2] = 116; }
    else if (n == 3u && k) { r[0] = 3 + 118 * (int32_t)(k - 1u); r[1] = 124; r[2] = 116; }
    else { r[0] = 3; r[1] = 27 + (n == 2u ? 97 * (int32_t)k : 0); r[2] = 234; }
}
typedef struct { const char *title; int8_t voice, dksrc, dmode, rtype; uint8_t n; } c156_case_t;
static void c156_state(const c156_case_t *s)
{
    ui_power_on();
    settings.palette = 0; palette_set(0);
    if (s->voice >= 0) TSEL->p[P_VOICE] = s->voice;
    if (s->dmode >= 0) song.g[G_DMODE] = s->dmode;
    if (s->rtype >= 0) song.g[G_RTYPE] = s->rtype;
    go_title(s->title);
    frames(64);
    screen_read();
}
/* the bar row of the cell at r (its middle row): the run of the colour at x0 + mid, -> its first x and its end (exclusive), screen columns */
static void c156_run(const int32_t r[4], int32_t mid, int32_t *a, int32_t *b)
{
    int32_t y = r[1] + 75 + 1, x = mid;
    uint16_t f = host_screen[y * 240 + x];
    for (*a = x; *a - 1 >= r[0] && host_screen[y * 240 + *a - 1] == f; (*a)--) ;
    for (*b = x; *b < r[0] + r[2] && host_screen[y * 240 + *b] == f; (*b)++) ;
}
/* a CHOICE's segment: the cell of column c shows option i of n: the run is 1/n of the track (x + 6 .. x + w - 6) at its place, +-1 px; the track beside it is another colour */
static int c156_seg(uint32_t c, uint32_t i, uint32_t n, const char *what)
{
    int32_t r[4], bw, sx, ex, a, b, y;
    c156_rect(cell_n, cell_at[c], r);
    bw = r[2] - 12;
    sx = r[0] + 6 + (int32_t)i * bw / (int32_t)n;
    ex = r[0] + 6 + ((int32_t)i + 1) * bw / (int32_t)n;
    c156_run(r, (sx + ex) / 2, &a, &b);
    y = r[1] + 76;
    if (abs(a - sx) > 1 || abs(b - ex) > 1 || host_screen[y * 240 + (i ? r[0] + 7 : r[0] + r[2] - 8)] == host_screen[y * 240 + (sx + ex) / 2]) {
        printf("    item 156 %s: option %u of %u: segment %d .. %d, expected %d .. %d\n", what, i, n, a, b, sx, ex);
        return 0;
    }
    return 1;
}
static int test_item156_cells(void)
{
    static const c156_case_t CS[] = {
        {"REVERB 1/2", -1, -1, -1, 2, 4}, {"CHORUS", -1, -1, -1, -1, 4}, {"REVERB 2/2", -1, -1, -1, 2, 1}, {"DELAY 1/2", -1, -1, 0, -1, 4},   /* (owner 2026-11-23: each effect's MIX card; CHORUS RATE DEPTH HISS MIX, REVERB 2/2 with SHIMMER PITCH MOD MIX) */
        {"DELAY 2/2", -1, -1, 0, -1, 3}, {"DELAY 2/2", -1, -1, 1, -1, 4}, {"DELAY 2/2", -1, -1, 2, -1, 4}, {"DELAY 2/2", -1, -1, 3, -1, 4},   /* (2026-12-02: a stored RANDOM / OCT UP plays PING-PONG: nothing hidden) */
        {"VOICE 1/2", V_POLY, -1, -1, -1, 2}, {"VOICE 1/2", V_MONO, -1, -1, -1, 3}, {"VOICE 1/2", V_LEGATO, -1, -1, -1, 3},
        {"VOICE 2/2", V_POLY, -1, -1, -1, 4}, {"VOICE 2/2", V_MONO, -1, -1, -1, 4},   /* (L/RRY: VOICE 2/2 shows the same cards in POLY too; owner 2026-12-02: K4 BASS GUARD, 4 cards) */
    };
    static const struct { const char *title; uint8_t grid; } KEEP[] = {   /* pages with a real picture: as they were */
        {"SUB + NOISE", 1}, {"AMP ENV", 1}, {"LFO 1", 1}, {"ARP 1/3", 16}, {"ARP 3/3", 14},   /* (L/RRY's ARP pages: template 16 and cells) */
    };
    int bad = 0, ok_n = 1, ok_geo = 1, ok_txt = 1, ok_px = 1, ok_keep = 1, ok_seg = 1, ok_val = 1, ok_redraw = 1, ok_sw = 1;
    uint32_t k, c, i;
    for (k = 0; k < sizeof CS / sizeof CS[0]; k++) {
        const c156_case_t *s = &CS[k];
        int32_t rr[4][4], y, x, nsh = 0;
        uint16_t bg;
        char nm[48];
        c156_state(s);
        snprintf(nm, sizeof nm, "%s voice %d src %d mode %d", s->title, s->voice, s->dksrc, s->dmode);
        if (grid_on != 14u || cell_n != s->n) {
            printf("    item 156 %s: grid %u, %u cells (expected 14, %u)\n", nm, grid_on, cell_n, s->n);
            ok_n = 0;
            continue;
        }
        for (c = 0; c < 4u; c++) {                       /* the cells in the columns' order, each where the design puts it */
            int32_t g[4];
            if (cell_at[c] == 0xFFu)
                continue;
            if (cell_at[c] != (uint32_t)nsh)
                ok_geo = 0;
            c156_rect(s->n, cell_at[c], rr[nsh]);
            grid_geo(c, &g[0], &g[1], &g[2], &g[3]);
            if (memcmp(g, rr[nsh], sizeof g)) {
                printf("    item 156 %s K%u: cell %d,%d %dx%d, expected %d,%d %dx%d\n", nm, c + 1, g[0], g[1], g[2], g[3], rr[nsh][0], rr[nsh][1], rr[nsh][2], rr[nsh][3]);
                ok_geo = 0;
            }
            {   /* its label on the label row (pen x + 21, the capitals' last row y + 19) and its value on the value row (x + 6, y + 58); the hook gives line boxes, a little wider */
                uint32_t q, lbl = 0, val = 0;
                for (q = 0; q < txt_n; q++) {
                    if (txt_log[q].x0 >= rr[nsh][0] + 20 && txt_log[q].x0 <= rr[nsh][0] + 26 && txt_log[q].y1 >= rr[nsh][1] + 18 && txt_log[q].y1 <= rr[nsh][1] + 22)   /* (the hook's box: the line box) */
                        lbl = 1;
                    if (txt_log[q].x0 >= rr[nsh][0] + 4 && txt_log[q].x0 <= rr[nsh][0] + 11 && txt_log[q].y1 >= rr[nsh][1] + 56 && txt_log[q].y1 <= rr[nsh][1] + 62)
                        val = 1;
                }
                if (!lbl || !val) {
                    printf("    item 156 %s K%u: label %u value %u on their rows\n", nm, c + 1, lbl, val);
                    ok_txt = 0;
                }
            }
            nsh++;
        }
        for (i = 0; i < txt_n; i++) {                    /* every text of the body inside one cell, whole (not cut by its edge), no two texts overlap */
            uint32_t q, in = 0;
            if (txt_log[i].y0 < 27 || txt_log[i].y1 > 215)
                continue;
            for (q = 0; q < (uint32_t)nsh; q++)
                if (txt_log[i].x0 >= rr[q][0] && txt_log[i].x1 < rr[q][0] + rr[q][2] && txt_log[i].y0 >= rr[q][1] && txt_log[i].y1 < rr[q][1] + rr[q][3])
                    in++;
            for (q = 0; q < txt_n; q++)
                if (q != i && txt_log[q].y0 >= 27 && txt_log[q].y1 <= 215 && txt_log[q].x0 <= txt_log[i].x1 && txt_log[i].x0 <= txt_log[q].x1 && txt_log[q].y0 <= txt_log[i].y1 && txt_log[i].y0 <= txt_log[q].y1)
                    in = 9;
            if (in == 0u) {                              /* a LABEL wider than its room is cut by the cell's edge, never shortened (the long-label rule, as on the card it had before): listed, not a failure */
                for (q = 0; q < (uint32_t)nsh; q++)
                    if (txt_log[i].x0 == rr[q][0] + 21 && txt_log[i].y1 >= rr[q][1] + 18 && txt_log[i].y1 <= rr[q][1] + 22 && txt_log[i].x1 >= rr[q][0] + rr[q][2]) {
                        printf("    item 156 (info) %s: the label '%s' is %d px, cut by the cell's edge (x %d) as on the card before\n", nm, txt_log[i].s, txt_log[i].x1 - txt_log[i].x0 + 1, rr[q][0] + rr[q][2] - 1);
                        in = 1;
                    }
            }
            if (in != 1u) {
                printf("    item 156 %s: text '%s' %d,%d .. %d,%d %s\n", nm, txt_log[i].s, txt_log[i].x0, txt_log[i].y0, txt_log[i].x1, txt_log[i].y1, in == 9u ? "overlaps another" : "not inside one cell");
                ok_txt = 0;
            }
        }
        bg = host_screen[120 * 240 + 1];                 /* (x 1: left of every cell) */
        for (y = 27; y <= 215; y++)                      /* nothing outside the cells: no picture, no curve, no stale card */
            for (x = 0; x < 240; x++) {
                int32_t q, in = 0;
                for (q = 0; q < nsh; q++)
                    in |= x >= rr[q][0] && x < rr[q][0] + rr[q][2] && y >= rr[q][1] && y < rr[q][1] + rr[q][3];
                if (!in && host_screen[y * 240 + x] != bg) {
                    if (ok_px)
                        printf("    item 156 %s: pixel %d,%d outside the cells is drawn\n", nm, x, y);
                    ok_px = 0;
                    y = 999;
                    break;
                }
            }
    }
    bad += check("item 156: the CELL pages (CHORUS, DELAY 1/2, 2/2, REVERB 1/2, REVERB 2/2, VOICE 1/2, 2/2): template 8, as many cells as cards show in every state", ok_n);
    bad += check("item 156:   .. each cell where the design puts it (4: 2 x 2 of 116 x 92; 3: a wide one over two; 2: two wide rows; 1: one wide on top), in the columns' order", ok_geo);
    bad += check("item 156:   .. the label and the value on their rows; every text inside one cell, whole, none overlapping", ok_txt);
    bad += check("item 156:   .. nothing drawn outside the cells (no calm curve, no picture, nothing left of a card that hid)", ok_px);
    for (k = 0; k < sizeof KEEP / sizeof KEEP[0]; k++) {
        c156_case_t s = {KEEP[k].title, -1, -1, -1, -1, 0};
        c156_state(&s);
        if (grid_on != KEEP[k].grid) {
            printf("    item 156 %s: grid %u, expected %u as before\n", KEEP[k].title, grid_on, KEEP[k].grid);
            ok_keep = 0;
        }
    }
    bad += check("item 156:   .. the pages with a picture keep their template (SUB + NOISE, AMP ENV, LFO 1, ARP 1/3, ARP 3/3; MIXER: FILTER + STEREO has no picture since layout A, owner 2026-11-24)", ok_keep);
    /* the CHOICE segments */
    {
        static const c156_case_t RV = {"REVERB 1/2", -1, -1, -1, 0, 4}, DL = {"DELAY 1/2", -1, -1, 0, -1, 4}, VO = {"VOICE 1/2", V_POLY, -1, -1, -1, 2},
                                 V2 = {"VOICE 2/2", V_POLY, -1, -1, -1, 4};   /* (2026-12-02: REVERB 2/2 has only its MIX: SHIM's PITCH is gone) */
        static const int8_t DIV_V[5] = {9, 0, 1, 12, 7}, DIV_R[5] = {0, 7, 10, 16, 2};   /* N_DIV stored -> its place by length: 4BAR first, 1/4 8th, 1/8 11th, 32T last, 1/1 3rd */
        c156_state(&RV);
        for (i = 0; i < 3u; i++) {                       /* REVERB TYPE: 3 options in a 116 cell (2026-12-02: ROOM, HALL, PLATE; the stored codes 0, 2, 5) */
            song.g[G_RTYPE] = (int16_t)(i == 0u ? 0 : i == 1u ? 2 : 5);
            screen_read();
            ok_seg &= c156_seg(0, i, 3, "REVERB TYPE");
        }
        song.g[G_RTYPE] = 2;
        song.g[G_RSIZE] = 0;                             /* a value (SIZE) keeps its bar from the left */
        screen_read();
        {
            int32_t r[4], a, b;
            c156_rect(cell_n, cell_at[1], r);
            c156_run(r, r[0] + 7, &a, &b);
            ok_val &= a == r[0] + 6 && b - a >= 3 && b - a <= 5;
            song.g[G_RSIZE] = 127;
            screen_read();
            c156_run(r, r[0] + 7, &a, &b);
            ok_val &= a == r[0] + 6 && b >= r[0] + r[2] - 7;
        }
        c156_state(&DL);
        for (i = 0; i < 5u; i++) {                       /* DELAY TIME: 17 note values in the knob's order (by length) */
            song.g[G_DTIME] = DIV_V[i];
            screen_read();
            ok_seg &= c156_seg(1, (uint32_t)DIV_R[i], 17, "DELAY TIME");
        }
        for (i = 0; i < 3u; i++) {                       /* VOICE MODE: 3 options (L/RRY: no UNISON); the cell is wide (POLY: 2 cards) or narrow (3 cards) */
            c156_case_t d = VO;
            d.voice = (int8_t)i;
            c156_state(&d);
            ok_seg &= c156_seg(0, i, 3, "VOICE MODE");
            if (i == V_MONO)                             /* PRIORITY: LAST LOW HIGH */
                for (c = 0; c < 3u; c++) {
                    TSEL->p[P_PRIO] = (int16_t)c;
                    screen_read();
                    ok_seg &= c156_seg(1, c, 3, "PRIORITY");
                }
        }
        c156_state(&V2);                                 /* switches: the left half or the right half */
        for (i = 0; i < 2u; i++) {
            TSEL->p[P_GLMODE] = (int16_t)i;
            screen_read();
            ok_sw &= c156_seg(0, i, 2, "GLIDE MODE");
        }
    }
    bad += check("item 156: a CHOICE's segment bar: 1/N of the track at the option's place in the knob's order (REVERB TYPE 3, DELAY TIME 17 by length, VOICE MODE 3, PRIORITY 3; wide and narrow cells)", ok_seg);
    bad += check("item 156:   .. a switch (GLIDE MODE): the left or the right half", ok_sw);
    bad += check("item 156:   .. a value (REVERB SIZE) keeps its bar from the left", ok_val);
    /* a card that shows or hides moves the cells: the screen equals a hard redraw (nothing stale), turning the knob as the owner does */
    {
        c156_case_t v = {"VOICE 1/2", V_POLY, -1, -1, -1, 2};
        c156_state(&v);
        turn(EN_K1, 1);                                  /* POLY -> MONO: 2 cells -> 3 */
        ok_redraw &= TSEL->p[P_VOICE] == V_MONO && cell_n == 3u && forced_equals_now("VOICE 1/2 POLY -> MONO");
        turn(EN_K1, -1);                                 /* -> POLY: 2 */
        ok_redraw &= TSEL->p[P_VOICE] == V_POLY && cell_n == 2u && forced_equals_now("VOICE 1/2 MONO -> POLY");
    }
    bad += check("item 156:   .. a card showing or hiding (VOICE MODE turned) moves the cells: the screen equals a hard redraw, nothing stale", ok_redraw);
    return bad;
}

/* ---------------------------------------------------------------- item 162 (owner, test10: "it doesn't show anything"): TEMPO is a CELL page --- */
/* The TEMPO page's picture was the calm curve (graph_calm), the same at every tempo, swing, clock and tap: it is gone, the cards that show are cells as item 156's pages. INT / AUTO on the
 * internal clock: 4 cells (CLOCK, TEMPO, TAP, SWING); USB / TRS: 2 (CLOCK, SWING: the tempo and the tap are the external clock's). CLOCK is a CHOICE (its segment in the knob's order
 * AUTO, INTERNAL, USB, TRS MIDI), TEMPO and SWING values (bar from the left), TAP keeps its own card (no bar; TAP, 1, then the tapped tempo in BPM). The rectangles: c156_rect (the design) */
static int c162_layout(uint32_t n, const char *nm)       /* cell count, every cell where the design puts it, label / value rows, texts inside, nothing drawn outside */
{
    int32_t rr[4][4], y, x, nsh = 0;
    uint32_t c, i;
    uint16_t bg = host_screen[120 * 240 + 1];
    int ok = 1;
    if (grid_on != 14u || cell_n != n) {
        printf("    item 162 %s: grid %u, %u cells (expected 14, %u)\n", nm, grid_on, cell_n, n);
        return 0;
    }
    for (c = 0; c < 4u; c++) {
        int32_t g[4];
        uint32_t q, lbl = 0, val = 0;
        if (cell_at[c] == 0xFFu)
            continue;
        ok &= cell_at[c] == (uint32_t)nsh;
        c156_rect(n, cell_at[c], rr[nsh]);
        grid_geo(c, &g[0], &g[1], &g[2], &g[3]);
        if (memcmp(g, rr[nsh], sizeof g)) {
            printf("    item 162 %s K%u: cell %d,%d %dx%d, expected %d,%d %dx%d\n", nm, c + 1, g[0], g[1], g[2], g[3], rr[nsh][0], rr[nsh][1], rr[nsh][2], rr[nsh][3]);
            ok = 0;
        }
        for (q = 0; q < txt_n; q++) {
            if (txt_log[q].x0 >= rr[nsh][0] + 20 && txt_log[q].x0 <= rr[nsh][0] + 26 && txt_log[q].y1 >= rr[nsh][1] + 18 && txt_log[q].y1 <= rr[nsh][1] + 22)
                lbl = 1;
            if (txt_log[q].x0 >= rr[nsh][0] + 4 && txt_log[q].x0 <= rr[nsh][0] + 11 && txt_log[q].y1 >= rr[nsh][1] + 56 && txt_log[q].y1 <= rr[nsh][1] + 62)
                val = 1;
        }
        if (!lbl || !val) {
            printf("    item 162 %s K%u: label %u value %u on their rows\n", nm, c + 1, lbl, val);
            ok = 0;
        }
        nsh++;
    }
    for (i = 0; i < txt_n; i++) {
        int32_t q, in = 0;
        if (txt_log[i].y0 < 27 || txt_log[i].y1 > 215)
            continue;
        for (q = 0; q < nsh; q++)
            in += txt_log[i].x0 >= rr[q][0] && txt_log[i].x1 < rr[q][0] + rr[q][2] && txt_log[i].y0 >= rr[q][1] && txt_log[i].y1 < rr[q][1] + rr[q][3];
        if (in != 1) {
            printf("    item 162 %s: text '%s' not inside one cell\n", nm, txt_log[i].s);
            ok = 0;
        }
    }
    for (y = 27; y <= 215; y++)
        for (x = 0; x < 240; x++) {
            int32_t q, in = 0;
            for (q = 0; q < nsh; q++)
                in |= x >= rr[q][0] && x < rr[q][0] + rr[q][2] && y >= rr[q][1] && y < rr[q][1] + rr[q][3];
            if (!in && host_screen[y * 240 + x] != bg) {
                printf("    item 162 %s: pixel %d,%d outside the cells is drawn (a picture?)\n", nm, x, y);
                return 0;
            }
        }
    return ok;
}
static int c162_text(const char *s)                      /* a body text s drawn (after screen_read) */
{
    uint32_t q;
    for (q = 0; q < txt_n; q++)
        if (txt_log[q].y0 >= 27 && txt_log[q].y1 <= 215 && str_eq(txt_log[q].s, s))
            return 1;
    return 0;
}
static int test_item162_tempo(void)
{
    static const int8_t CLK_V[4] = {CLK_AUTO, 0, 1, 2};  /* the knob's order: AUTO, INTERNAL, USB, TRS MIDI (params.c CLK_ORDER) */
    static const c156_case_t TP = {"TEMPO", -1, -1, -1, -1, 0};
    int bad = 0, ok_lay = 1, ok_seg = 1, ok_val = 1, ok_tap = 1, ok_redraw = 1, ok_still = 1;
    uint32_t i;
    char nm[48];
    for (i = 0; i < 4u; i++) {
        c156_case_t s = TP;
        c156_state(&s);
        song.g[G_CLOCK] = CLK_V[i];
        frames(64);
        screen_read();
        snprintf(nm, sizeof nm, "TEMPO CLK %d", CLK_V[i]);
        ok_lay &= c162_layout(i < 2u ? 4u : 2u, nm);
        ok_lay &= str_eq(cur_page()->title, "TEMPO") && c162_text("CLOCK") && c162_text("SWING") && (i < 2u) == c162_text("TAP") && (i < 2u) == c162_text("BPM");
        ok_seg &= c156_seg(0, i, 4, nm);             /* CLOCK: the segment at its place in the knob's order */
    }
    bad += check("item 162: TEMPO is a CELL page (template 8): 4 cells (CLOCK, TEMPO, TAP, SWING) on the internal clock (AUTO, INTERNAL), 2 (CLOCK, SWING) on USB / TRS MIDI; each cell where the design puts it, texts inside, nothing else drawn (no calm curve)", ok_lay);
    bad += check("item 162:   .. CLOCK is a CHOICE: its segment 1/4 of the track at AUTO, INTERNAL, USB, TRS MIDI in the knob's order", ok_seg);
    {   /* TEMPO and SWING: value bars from the left (min: a stub, max: the whole track); TAP: no bar at all */
        int32_t r[4], a, b, x;
        uint16_t bg;
        c156_state(&TP);
        song.g[G_CLOCK] = 0;
        song.g[G_BPM] = GP[G_BPM].min; song.g[G_SWING] = GP[G_SWING].min;   /* (SWING's least is 50 %) */
        frames(64);
        screen_read();
        c156_rect(cell_n, cell_at[1], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b - a >= 3 && b - a <= 5;
        c156_rect(cell_n, cell_at[3], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b - a >= 3 && b - a <= 5;
        song.g[G_BPM] = GP[G_BPM].max; song.g[G_SWING] = GP[G_SWING].max;
        screen_read();
        c156_rect(cell_n, cell_at[1], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b >= r[0] + r[2] - 7;
        c156_rect(cell_n, cell_at[3], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b >= r[0] + r[2] - 7;
        bg = host_screen[120 * 240 + 1];
        c156_rect(cell_n, cell_at[2], r);                /* TAP: its bar rows are background */
        for (x = r[0]; x < r[0] + r[2]; x++)
            ok_tap &= host_screen[(r[1] + 75) * 240 + x] == bg && host_screen[(r[1] + 76) * 240 + x] == bg && host_screen[(r[1] + 77) * 240 + x] == bg;
        ok_tap &= c162_text("TAP") && c162_layout(4u, "TEMPO TAP before a tap");
        song.g[G_BPM] = 120;
        frames(64);
        turn(EN_K3, 1);                                  /* one tap: "1" */
        screen_read();
        ok_tap &= c162_text("1") && c162_layout(4u, "TEMPO one tap");
        frames(400);
        turn(EN_K3, 1);                                  /* the second: the tempo of the taps, BPM */
        screen_read();
        {
            char want[8];
            snprintf(want, sizeof want, "%d", song.g[G_BPM]);
            ok_tap &= song.g[G_BPM] != 120 && c162_text(want) && c162_layout(4u, "TEMPO two taps");
        }
        for (x = r[0]; x < r[0] + r[2]; x++)
            ok_tap &= host_screen[(r[1] + 75) * 240 + x] == bg && host_screen[(r[1] + 76) * 240 + x] == bg && host_screen[(r[1] + 77) * 240 + x] == bg;
    }
    bad += check("item 162:   .. TEMPO and SWING are values: their bar from the left (a stub at the minimum, the whole track at the maximum)", ok_val);
    bad += check("item 162:   .. TAP keeps its own card (no bar): TAP, then 1 after a tap, then the tapped tempo", ok_tap);
    {   /* K1 turned INTERNAL -> USB -> back: the cells move 4 -> 2 -> 4, the page drawn whole (the screen equals a hard redraw) */
        c156_state(&TP);
        song.g[G_CLOCK] = 0;
        frames(64);
        turn(EN_K1, 1);
        ok_redraw &= song.g[G_CLOCK] == 1 && cell_n == 2u && forced_equals_now("TEMPO INTERNAL -> USB");
        turn(EN_K1, -1);
        ok_redraw &= song.g[G_CLOCK] == 0 && cell_n == 4u && forced_equals_now("TEMPO USB -> INTERNAL");
    }
    bad += check("item 162:   .. CLOCK turned INTERNAL -> USB -> INTERNAL: the cells move (4 -> 2 -> 4) and the screen equals a hard redraw, nothing stale", ok_redraw);
    {   /* nothing moves by itself: the body is the same 2 s later (the curve was redrawn every second frame) */
        uint32_t h0;
        c156_state(&TP);
        h0 = screen_hash(27, 216, 0, 240);
        frames(2000);
        ok_still &= h0 == screen_hash(27, 216, 0, 240);
    }
    bad += check("item 162:   .. the body stands still (no picture drawn over time)", ok_still);
    return bad;
}

/* item 162 (owner, test10: "a very brief flicker when the device started"): the splash's end filled the whole panel with the background and drew the page a frame
 * LATER (draw_frame then filled the body again): a whole frame of blank screen between the splash and the page. Now the frame the splash ends in draws the page:
 * right after it the screen equals a hard redraw of the page (nothing blank, nothing of the splash left), by time, by a knob, and the first start's OCT+ to the GUIDE */
static int test_item162_boot(void)
{
    static uint16_t keep[240 * 240];
    int bad = 0, ok = 1;
    uint32_t how, i, d;
    for (how = 0; how < 2u; how++) {
        ui_power_on();
        settings.palette = 0; palette_set(0);
        for (i = 0; i < 240u * 240u; i++)
            host_screen[i] = 0;                         /* (lcd_init: the panel black) */
        draw_splash();
        splash_begin();
        ui.force = 1;
        frames(600);
        if (how == 1u)
            turn(EN_K1, 1);                             /* a knob ends it */
        for (i = 0; i < 100u && splash_on && fm1_ms + 16u - splash_t0 < SPLASH_MS; i++)
            frame();                                    /* (by time: up to the frame that ends it; the splash's own steps are no flash) */
        host_fl_begin();
        for (i = 0; i < 100u && splash_on; i++)
            frame();
        {   /* the header and the footer land straight on the splash: no pixel of theirs passes through the background (the whole-screen fill did that) */
            uint32_t fh = host_fl_end(0, H_HEAD), ff = host_fl_end(Y_FOOT + 15, 240);   /* (the rows draw_frame does not fill: the body's fill ends at Y_FOOT + 15) */
            if (fh || ff)
                printf("    item 162 splash end (%s): header %u, footer %u pixels flashed\n", how == 0u ? "by time" : "a knob", fh, ff);
            ok &= fh == 0u && ff == 0u;
        }
        memcpy(keep, host_screen, sizeof keep);         /* the screen the frame that ended the splash left */
        for (i = 0; i < 240u * 240u; i++)
            host_screen[i] = 0x5A5A;                    /* a marked screen: the hard redraw must cover it all */
        ui.force = 1;
        frame();
        for (i = d = 0; i < 240u * 240u; i++)
            d += keep[i] != host_screen[i];
        if (d)
            printf("    item 162 splash end (%s): %u pixels differ from the page drawn whole (blank or splash left)\n", how == 0u ? "by time" : "a knob", d);
        ok &= d == 0u && !splash_on;
    }
    bad += check("item 162: the splash's end draws the page in the same frame: no blank frame between, the header and footer straight over the splash, nothing of it left (by time, by a knob)", ok);
    return bad;
}

/* ---------------------------------------------------------------- item 158 S2 (owner): a CELL's text keeps the large face's weight (Bold: N, L, then T); no ink cut at a cell's edge --- */
static uint32_t c158_n, c158_t, c158_bad_in, c158_bad_face, c158_formant;
static char c158_tl[16][40];                            /* the values that fell to T (distinct) */
static uint32_t c158_tn;
static void c158_check(const char *nm)
{
    int32_t r[4][4], y, x;
    uint32_t c, q, i, nsh = 0;
    uint16_t bg = host_screen[120 * 240 + 1];
    c158_n++;
    for (c = 0; c < 4u; c++)
        if (cell_at[c] != 0xFFu)
            c156_rect(cell_n, cell_at[c], r[nsh++]);
    for (q = 0; q < nsh; q++) {                         /* the cell's outermost ring: background (1 px margin, nothing reaching the edge) */
        int ok = 1;
        for (x = r[q][0]; x < r[q][0] + r[q][2]; x++)
            ok &= host_screen[r[q][1] * 240 + x] == bg && host_screen[(r[q][1] + r[q][3] - 1) * 240 + x] == bg;
        for (y = r[q][1]; y < r[q][1] + r[q][3]; y++)
            ok &= host_screen[y * 240 + r[q][0]] == bg && host_screen[y * 240 + r[q][0] + r[q][2] - 1] == bg;
        if (!ok) {
            if (c158_bad_in < 12u)
                printf("    item 158 S2 %s: ink on the edge ring of cell %d,%d %dx%d\n", nm, r[q][0], r[q][1], r[q][2], r[q][3]);
            c158_bad_in++;
        }
    }
    for (i = 0; i < txt_n; i++) {
        uint32_t in = 0;
        if (txt_log[i].y0 < 27 || txt_log[i].y1 > 216)
            continue;
        for (q = 0; q < nsh; q++) {
            if (txt_log[i].x0 >= r[q][0] + 1 && txt_log[i].x1 <= r[q][0] + r[q][2] - 1 && txt_log[i].y0 >= r[q][1] + 1 && txt_log[i].y1 <= r[q][1] + r[q][3] - 1)
                in = 1;
            if (txt_log[i].x0 >= r[q][0] + 4 && txt_log[i].x0 <= r[q][0] + 11 && txt_log[i].y1 >= r[q][1] + 50 && txt_log[i].y1 <= r[q][1] + 62) {   /* the value row */
                const void *f = txt_log[i].f;
                if (f != (const void *)&AF_N && f != (const void *)&AF_L && f != (const void *)&AF_T) {
                    if (c158_bad_face < 12u)
                        printf("    item 158 S2 %s: the value '%s' in a face that is not Bold (N / L / T)\n", nm, txt_log[i].s);
                    c158_bad_face++;
                }
                if (f == (const void *)&AF_T) {
                    uint32_t k;
                    c158_t++;
                    for (k = 0; k < c158_tn && strcmp(c158_tl[k], txt_log[i].s); k++)
                        ;
                    if (k == c158_tn && c158_tn < 16u)
                        str_cpy(c158_tl[c158_tn++], txt_log[i].s, sizeof c158_tl[0]);
                }
            }
        }
        if (!in) {
            if (c158_bad_in < 12u)
                printf("    item 158 S2 %s: '%s' %d,%d .. %d,%d not inside a cell with 1 px to spare\n", nm, txt_log[i].s, txt_log[i].x0, txt_log[i].y0, txt_log[i].x1, txt_log[i].y1);
            c158_bad_in++;
        }
    }
}
/* every value of the card in slot s (its range; a list: every option), the screen checked at each */
static void c158_sweep(const page_t *pg, uint32_t s, const char *nm)
{
    int16_t *vp, was;
    const param_desc_t *d = page_desc(pg, s, &vp);
    int32_t v;
    char n2[96];
    if (!d || !vp)
        return;
    was = *vp;
    for (v = d->min; v <= d->max; v++) {
        *vp = (int16_t)v;
        screen_read();
        if (grid_on != 14u)
            break;
        snprintf(n2, sizeof n2, "%s, %s = %d", nm, d->label ? d->label : "?", v);
        c158_check(n2);
    }
    *vp = was;
}
static int test_item158_cells(void)
{
    static const char *const PG[] = {"CHORUS", "DELAY 1/2", "DELAY 2/2", "REVERB 1/2", "REVERB 2/2", "VOICE 1/2", "VOICE 2/2", "TEMPO"};   /* (item 162: + TEMPO) */
    int bad = 0;
    uint32_t k, pages = 0;
    c158_n = c158_t = c158_bad_in = c158_bad_face = c158_formant = c158_tn = 0;
    for (k = 0; k < sizeof PG / sizeof PG[0]; k++)
        {
                c156_case_t st = {PG[k], -1, -1, -1, k == 4u ? 3 : -1, 0};
                const page_t *pg;
                uint8_t vis[4];
                uint32_t n, a, b, ns;
                char nm[64];
                c156_state(&st);
                pg = cur_page();
                if (grid_on != 14u || !str_eq(pg->title, PG[k]))
                    continue;
                pages++;
                snprintf(nm, sizeof nm, "%s", PG[k]);
                c158_check(nm);
                n = page_cards(pg, vis);
                for (a = 0; a < n; a++) {                /* a list of a few options (MODE, SOURCE, TYPE ..): each option a state, every other card swept in it */
                    int16_t *vp, was;
                    const param_desc_t *d = page_desc(pg, vis[a], &vp);
                    int32_t v;
                    if (!d || !vp || d->fmt != F_ENUM || d->max - d->min > 16)
                        continue;
                    was = *vp;
                    for (v = d->min; v <= d->max; v++) {
                        uint8_t v2[4];
                        *vp = (int16_t)v;
                        screen_read();
                        ns = page_cards(pg, v2);
                        for (b = 0; b < ns; b++)
                            if (v2[b] != vis[a])
                                c158_sweep(pg, v2[b], nm);
                    }
                    *vp = was;
                }
                for (a = 0; a < n; a++)                  /* and every card alone in the page's first state */
                    c158_sweep(pg, vis[a], nm);
            }
    printf("    item 158 S2 (info): %u page states, %u screens checked; %u values fell from L to T:", pages, c158_n, c158_t);
    for (k = 0; k < c158_tn; k++)
        printf(" '%s'", c158_tl[k]);
    printf("\n");
    bad += check("item 158 S2: CELL pages, every value of every card in every option of the page's lists (every state of the voice, delay and reverb pages): every text inside its cell with 1 px to spare, no ink on a cell's edge (FORMANT SHIFT too: its letter spacing tightened, item 158)", !c158_bad_in && c158_n > 1000u);
    bad += check("item 158 S2:   .. every value in a Bold face (N, L, else T: the large face's weight, smaller), never M or S", !c158_bad_face && c158_t > 0u);
    return bad;
}

/* ---------------------------------------------------------------- item 164 (owner): a value too wide for its card keeps the Bold weight (T, 15 px), never Medium --- */
static int c164_find(const char *str, const void **f)    /* a value text in the capture: its face */
{
    uint32_t i;
    for (i = 0; i < txt_n; i++)
        if (txt_log[i].y0 >= 27 && txt_log[i].y1 <= 216 && !strcmp(txt_log[i].s, str)) { *f = txt_log[i].f; return 1; }
    return 0;
}
static int test_item164(void)
{
    uint32_t n_m = 0, n_t = 0;
    int bad = 0, ok_all = 1;
    char first_bad[48] = "";
    {   /* every card page once */
        uint32_t id;
        for (id = 0; id < NPAGES; id++) {
            c156_case_t st = {PAGES[id].title, -1, -1, -1, -1, 0};
            const page_t *pg;
            uint8_t vis[4];
            uint32_t n, a;
            c156_state(&st);
            pg = cur_page();
            if (!grid_on || !str_eq(pg->title, st.title))
                continue;
            n = page_cards(pg, vis);
            for (a = 0; a < n; a++) {
                int16_t *vp, was;
                const param_desc_t *d = page_desc(pg, vis[a], &vp);
                int32_t v;
                if (!d || !vp || d->fmt != F_ENUM || d->max - d->min > 40)
                    continue;
                was = *vp;
                for (v = d->min; v <= d->max; v++) {
                    char vb[PV_LEN];
                    const char *u;
                    const void *f;
                    *vp = (int16_t)v;
                    screen_read();
                    if (!str_eq(cur_page()->title, st.title))
                        break;
                    param_format(d, v, vb, &u);
                    if (!c164_find(vb, &f))
                        continue;
                    if (f == (const void *)&AF_M) {
                        n_m++;
                        ok_all = 0;
                        if (!first_bad[0]) snprintf(first_bad, sizeof first_bad, "%s / %s = '%s'", st.title, d->label ? d->label : "?", vb);
                        printf("    item 164: Medium 15: %s / %s = '%s'\n", st.title, d->label ? d->label : "?", vb);
                    }
                    if (f == (const void *)&AF_T)
                        n_t++;
                }
                *vp = was;
            }
        }
    }
    printf("    item 164 (info): %u values in Medium 15 (must be 0; first: %s), %u in Bold 15\n", n_m, first_bad[0] ? first_bad : "-", n_t);
    bad += check("item 164: no value on any card page (L/RRY: every card page; every option of every list) is drawn in Medium 15: too wide for Bold 23 it takes Bold 15 (T), same weight (rule C2)", ok_all && n_t > 0u);
    {   /* two pages that show only in a state (ui_render's scenes 'chord' and 'lfo2'): the same rule */
        const void *f1 = 0, *f2 = 0;
        int ok2;
        c156_state(&(c156_case_t){"CHORD", -1, -1, -1, -1, 0});
        TSEL->p[P_CHRD] = CH_DIA7;
        go_title("CHORD");
        frames(64);
        screen_read();
        ok2 = c164_find("DIATONIC 7TH", &f1) && f1 == (const void *)&AF_T;
        TSEL->p[P_LSYNC] = 6; TSEL->p[P_LTRIG] = 1; TSEL->p[P_LPOL] = 1;
        go_title("LFO 1 TRIG");
        frames(64);
        screen_read();
        ok2 &= c164_find("FREE RUNNING", &f2) && f2 == (const void *)&AF_T;
        printf("    item 164 (info): CHORD 'DIATONIC 7TH' face %s, LFO 1 TRIG 'FREE RUNNING' face %s\n", f1 == (const void *)&AF_T ? "T" : f1 == (const void *)&AF_M ? "M" : "other", f2 == (const void *)&AF_T ? "T" : f2 == (const void *)&AF_M ? "M" : "other");
        bad += check("item 164:   .. CHORD's TYPE 'DIATONIC 7TH' and LFO 1 TRIG's TRIGGER 'FREE RUNNING' (pages that show only in a state) are Bold 15, not Medium", ok2);
    }
    return bad;
}

/* ---------------------------------------------------------------- item 158 (coordinator): the OLD matrix row list (ui_graph.c graph_mod) shows the amounts as the fader sounds them, as graph_mod_new (item 152 E) --- */
/* (graph_mod is drawn only when a GR_MOD page is current outside template 4; under PERFORM or a layer's page_over the current page is never a MATRIX page, so no screen reaches it today:
 * the test draws it directly, on the MATRIX page, into the graph canvas) */
static int i158_modrow0(char *amt, size_t n)            /* graph_mod drawn; the amount text of row 1 (x 172, rows 4 .. 21) -> amt */
{
    uint32_t k;
    txt_n = txt_pend = txt_grid = 0;
    txt_on = 1;
    cv_begin(240, 124, T_BG);
    graph_mod(TSEL, T_THEME);
    cv_blit(0, 76);
    txt_on = 0;
    for (k = 0; k < txt_n; k++)
        if (txt_log[k].x0 >= 170 && txt_log[k].x0 <= 176 && txt_log[k].y0 >= 76 && txt_log[k].y1 <= 76 + 24) {
            str_cpy(amt, txt_log[k].s, n);
            return 1;
        }
    return 0;
}
static int test_item158_modlist(void)
{
    char before[16], after[16], want[16], orig[16];
    const char *u;
    int ok;
    uint32_t s0;
    ui_power_on();
    TSEL->p[P_M1SRC] = MS_LFO; TSEL->p[P_M1DST] = MD_CUT; TSEL->p[P_M1AMT] = 20;
    go_title("MATRIX");
    ok = i158_modrow0(before, sizeof before);
    s0 = graph_signature();
    morph_act(MQ_AMOUNT, 60u);
    morph_act(MQ_ROLL, 0u);          /* ROLL A, the fader at A */
    frames(64);
    morph_act(MQ_FADER, 0u);
    frames(160);
    ok &= i158_modrow0(after, sizeof after);
    param_format(&TP[P_M1AMT], morph_view(MSLOT_AMT(0)), want, &u);
    param_format(&TP[P_M1AMT], TSEL->p[P_M1AMT], orig, &u);
    ok &= strcmp(want, orig) && !strcmp(after, want) && strcmp(after, before) && graph_signature() != s0;   /* (and the redraw signature follows it: graph_signature, GR_MOD) */
    printf("    item 158 (info): the old matrix list's row 1: '%s' before, '%s' after ROLL A at fader A (sounding '%s', stored '%s')\n", before, after, want, orig);
    return check("item 158: the old matrix row list (graph_mod) shows the amount as the fader sounds it after ROLL A at fader A (as graph_mod_new), not the stored Original; its redraw signature changes", ok);
}

/* ---------------------------------------------------------------- item 158 S3 (owner): no empty pages: a page with no card to show is not in the page order --- */
static int i158_title_is(const char *want)              /* the header's title text (after screen_read) */
{
    uint32_t k;
    for (k = 0; k < txt_n; k++)
        if (txt_log[k].y0 < H_HEAD && !strcmp(txt_log[k].s, want))
            return 1;
    return 0;
}
static uint32_t i158_page(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    return i;
}
static int i158_count_ok(void)                         /* the footer's count (page_parts) = the visible pages of the family, the page's place among them */
{
    char nm[28], ct[8], want[8];
    uint32_t i, n = 0, k = 0;
    (void)page_parts(nm, ct);
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == cur_page()->fam && page_visible(i)) {
            n++;
            if (i == ui.page) k = n;
        }
    want[0] = 0;
    if (n > 1u) { fmt_int(want, (int32_t)k); str_cpy(want + str_len(want), "/", 4); fmt_int(want + str_len(want), (int32_t)n); }
    return k && !strcmp(ct, want);
}
static int test_item158_pages(void)
{
    int bad = 0, ok_jump = 1, ok_all = 1;
    uint32_t i, f, s;
    ui_power_on();                                      /* every family button from every family: a page in the order */
    for (f = FAM_HOME + 1u; f < FAM_COUNT; f++) {
        go_main();
        open_family(f);
        if (!page_visible(ui.page)) {
            printf("    item 158 S3: family %u opened '%s', not in the order\n", f, cur_page()->title);
            ok_jump = 0;
        }
    }
    bad += check("item 158 S3: every family button opens a page in the order", ok_jump);
    for (i = 0; i < NPAGES; i++) {                      /* a visible CELL page has at least one card; an empty one is not visible */
        uint32_t n = 0;
        if (!cells_page(&PAGES[i]) || off_module(&PAGES[i]))
            continue;
        for (s = 0; s < 4u; s++)
            n += !slot_blank(&PAGES[i], s) && !slot_hidden(&PAGES[i], s);
        if (!n && page_visible(i)) {
            printf("    item 158 S3: '%s' visible with no card\n", PAGES[i].title);
            ok_all = 0;
        }
    }
    bad += check("item 158 S3:   .. no CELL page in the order without a card", ok_all);
    return bad;
}

/* ---------------------------------------------------------------- item 158 (owner): no label or value on a card touches or crosses the card's edge, on any page, in any state --- */
static int test_item158_edges(void)
{
    /* every state v of the cards that hide and show */
    static char seen[24][96];
    uint32_t i, v, k, nbad = 0, ns = 0, screens = 0, nopen = 0, open_seen = 0;
            for (v = 0; v < 8u; v++) {
                ui_power_on();
                settings.palette = 0; palette_set(0);
                TSEL->p[P_VOICE] = (int16_t)(v % 3u); TSEL->p[P_TWTYPE] = (int16_t)(v & 1u);
                song.g[G_RTYPE] = (int16_t)(v % 6u); song.g[G_DMODE] = (int16_t)(v & 3u);
                TSEL->p[P_LSYNC] = TSEL->p[P_L2SYNC] = (int16_t)(v >> 2 & 1u);
                for (i = 0; i < NPAGES; i++) {
                    if (!page_visible(i))
                        continue;
                    ui.page = (uint8_t)i;
                    page_entered();
                    screen_read();
                    screens++;
                    for (k = 0; k < txt_n; k++) {
                        uint32_t q;
                        char b[96];
                        if (txt_log[k].y0 <= 24 || txt_log[k].y1 >= 218 || txt_log[k].cw <= 0 || txt_log[k].cw >= 240)
                            continue;           /* (the cards' canvases: narrower than the screen, under the header, over the footer) */
                        if (txt_log[k].rx0 >= 1 && txt_log[k].rx1 <= txt_log[k].cw - 1)
                            continue;
                        {   /* KNOWN OPEN (coordinator): labels that need more than 1 px a letter of tightening are drawn as before item 158 (cut); the owner decides how to fit them */
                            static const char *const OPEN[] = {"WAVE SHAPING", "OSC 2 INTERVAL", "OSC 3 INTERVAL", "BRIGHTNESS", "STRUCTURE", "FILTER ENV DEPTH", "INITIALIZE", "TALK TIME"};   /* (item 165: LOFI's PULSE WIDTH is in a cell now and fits: no longer open) */
                            uint32_t o, isopen = 0;
                            for (o = 0; o < sizeof OPEN / sizeof OPEN[0]; o++)
                                isopen |= !strcmp(txt_log[k].s, OPEN[o]) && txt_log[k].f == (const void *)&AF_S;
                            if (isopen) {
                                int32_t ib[4];
                                text_run(0, 0, &AF_S, txt_log[k].s, 0, ib);   /* (untightened: its ink as wide as the plain text's) */
                                if (txt_log[k].rx1 - txt_log[k].rx0 != ib[2] - ib[0]) {
                                    printf("    item 158 edges: OPEN label '%s' drawn tightened (ink %d px, plain %d px)\n", txt_log[k].s, txt_log[k].rx1 - txt_log[k].rx0, ib[2] - ib[0]);
                                    nbad++;
                                }
                                nopen |= 1u << 0;
                                for (o = 0; o < sizeof OPEN / sizeof OPEN[0] && strcmp(txt_log[k].s, OPEN[o]); o++)
                                    ;
                                if (!(open_seen >> o & 1u))
                                    printf("    item 158 edges (info, OPEN): %s: '%s' (label %d px) cut by its %d px card, drawn as before item 158\n", PAGES[i].title, txt_log[k].s, text_w(&AF_S, txt_log[k].s), txt_log[k].cw);
                                open_seen |= 1u << o;
                                continue;
                            }
                        }
                        nbad++;
                        snprintf(b, sizeof b, "%s: '%s' ink %d .. %d on a %d px card", PAGES[i].title, txt_log[k].s, txt_log[k].rx0, txt_log[k].rx1 - 1, txt_log[k].cw);
                        for (q = 0; q < ns && strcmp(seen[q], b); q++)
                            ;
                        if (q == ns && ns < 24u) {
                            str_cpy(seen[ns++], b, sizeof seen[0]);
                            printf("    item 158 edges: %s (state %u)\n", b, v);
                        }
                    }
                }
            }
    printf("    item 158 edges (info): %u screens\n", screens);
    ui_power_on();
    (void)nopen;
    (void)open_seen;
    return check("item 158: every page x state: no label or value on a card touches or crosses the card's edge (1 px kept; the labels over the 1 px a letter cap listed OPEN, drawn untightened)", !nbad);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = 0;
    bad += test_large_face();
    bad += test_midi();
    bad += test_screen();
    bad += test_mono_screens();
    bad += test_panel();
    bad += test_menu_prefs();
    bad += test_menu_tabs();                        /* (0.2.14: ported, run again: rows, names, pages, fit) */
    bad += test_flat_only();
    bad += test_save_opens();
    bad += test_usb_level();
#if LRRY_CDC
    bad += test_usb_serial();
#endif
    bad += test_edit_cycle();
    bad += test_idle_glow();
    bad += test_idle_leds();
    bad += test_scale_leds();                       /* (0.2.5: ported to the automatic scale display, run again) */
    bad += test_cpu_bar();                          /* (L/RRY 0.2.9: the CPU bar under the battery) */
    bad += test_head_ab_fit();                      /* (cloud job G: the A / B letter's room)
    bad += test_head_rec_foot();                    /* (L/RRY 0.2.10: no number / REC mark in the header; the footer's armed mark) */
    bad += test_patch_accel();                      /* (L/RRY 0.2.16: PATCHES' K1 with KNOB ACCEL ON) */
    bad += test_transpose_patch();                  /* (L/RRY 1.1, item 141: TRANSPOSE is the patch's, VOICE 1/2 K4; no KEY OFFSET) */
    bad += test_item152_flicker();                  /* (item 152: no blank frame on a change, PATCHES' title) */
    bad += test_item153_capsule();                  /* (item 153: M / L / U in the capsule's third cell) */
    bad += test_item152_matrix();                   /* (item 152: the MATRIX rows' Bold steps, the amounts as the fader sounds them) */
    bad += test_item156_cells();                    /* (item 156: the CELL pages, their layouts and the CHOICE segment bars) */
    bad += test_item162_tempo();                    /* (item 162: TEMPO a CELL page, the calm curve gone) */
    bad += test_item162_boot();                     /* (item 162: no blank frame between the splash and the page) */
    bad += test_item158_cells();                    /* (item 158 S2: the CELL pages' Bold fallback, nothing cut at a cell's edge) */
    bad += test_item164();                          /* (item 164: no Medium values on the cards) */
    bad += test_item158_modlist();                  /* (item 158: the old matrix list's amounts as the fader sounds them) */
    bad += test_item158_pages();                    /* (item 158 S3: no empty pages) */
    bad += test_item158_edges();                    /* (item 158: nothing on a card cut by its edge) */
    bad += check("every page and graph the checks ask for exists on L/RRY (go_title / go_page: none missing)", !go_title_missing && !go_page_missing);
    printf(bad ? "ui: %d FAILED\n" : "ui: all passed\n", bad);
    return bad ? 1 : 0;
}
#endif
