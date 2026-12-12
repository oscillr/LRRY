/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* L/RRY: one compilation unit (the HAL is header-only). Each file uses what the files above it
 * define, so the order matters. */

/* ---------------------------------------------------- build options --- */
/* build.py: LRRY_<NAME>=0 / 1 in the environment overrides these. Elsewhere: LRRY_ICONS (icons.c, the parameter icons; on by default),
 * LRRY_OTA_RAMONLY (ota.c). */
/* FM-1 Big Screen (Patrick F. Kellogg, MIT: fm1bs_mirror.c, fm1bs_panel.c, screen_mirror.c; owner 2026-12-06): while an app asks
 * (F0 7D 'F' 'S' 00 F7, about once a second: FM-1 Live, FM-1 Big Screen), the screen goes out over USB SysEx, the panel's lights with
 * it, and the app may turn the knobs, set MASTER and press buttons and keys as a finger would (nothing blocked, owner 2026-12-06).
 * Silent with nobody asking: a DAW on the same port never sees a byte. FM1_BIG_SCREEN=0 leaves it out. */
#include <stdint.h>
#ifndef FM1_BIG_SCREEN
#define FM1_BIG_SCREEN 1
#endif
#if FM1_BIG_SCREEN
#define FM1BS_MASTER 1
#define FM1BS_GLOW(c) (fm1_led_dim[c] | fm1_led_breath[c] | fm1_led_mid[c])   /* the softer lights, sent apart from the lit ones */
#define FM1BS_HELD 1
static volatile uint8_t fm1bs_held_raw[16];   /* the app's presses, per column, ORed into the key scan (hal/fm1_input.h) */
#define FM1BS_BUFFER 6144u                    /* the screen's send buffer */
#define FM1BS_NAME LRRY_VERSION_SHOWN         /* the name the app shows ("L/RRY 0.3.2 beta") */
#define FM1BS_SOUND ""                        /* the sound's name to the app: none (as DUELL, owner 2026-12-07: FM-1 Live wrote the name it was given over the screen's header) */
/* The MORPH picture's motion (as DUELL, owner 2026-12-07: its motion over USB made the app slow): the app gets the picture once, when the
 * page opens or the whole screen is redrawn; after that it stays still there and moves on the unit only.
 * fm1bs_still: the picture of page pg is about to be drawn (force: a whole-screen draw); fm1bs_quiet keeps it from the app */
static uint8_t fm1bs_quiet;
static const void *fm1bs_still_pg;
#define FM1BS_QUIET fm1bs_quiet
static void fm1bs_still(const void *pg, int force) { fm1bs_quiet = !force && pg && fm1bs_still_pg == pg; fm1bs_still_pg = pg; }
static void fm1bs_service(void);   /* fm1bs_mirror.c */
static void fm1bs_redraw(void);   /* the whole screen again: at the end of this file */
static int32_t fm1bs_master = -1, fm1bs_master_pot = -1;   /* MASTER from the app until the real knob moves (fm1bs_panel.c) */
#endif
#ifndef LRRY_FLASH
#define LRRY_FLASH 1          /* flash driver + storage.c: settings, projects, user presets */
#endif
#ifndef LRRY_OTA
#define LRRY_OTA 1            /* M-UPGRADE update entry and the editor SysEx; needs LRRY_FLASH */
#endif
#ifndef LRRY_OTA_DRYRUN
#define LRRY_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef LRRY_CDC              /* USB CDC-ACM serial console (console.c): developer builds only (memory trim 1). The product has no console: no console.c, no CDC function in the
                                  * USB descriptors, no cdc_out / cdc_in rings (2.3 KB of RAM), no MENU > USB SERIAL row. USB-MIDI, USB audio, the editor and the updater do not use it. */
#if (defined(LRRY_BENCH) && LRRY_BENCH) || (defined(LRRY_TEST_MODE) && LRRY_TEST_MODE)
#define LRRY_CDC 1            /* LRRY_BENCH / LRRY_TEST_MODE builds (the bench suite's runner and `memr` need the console) */
#else
#define LRRY_CDC 0
#endif
#endif
#ifndef LRRY_UAC
#define LRRY_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c) */
#endif
#ifndef LRRY_UAC_TONE
#define LRRY_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef LRRY_UART
#define LRRY_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#ifndef LRRY_RAMPLACE
#define LRRY_RAMPLACE 0
#endif
#ifndef LRRY_ID
#define LRRY_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#ifndef LRRY_TWOCORE
#define LRRY_TWOCORE 0
#endif
#ifndef LRRY_VELO
#define LRRY_VELO 0             /* L/RRY: key velocity and aftertouch from the keys (sense.c, docs/design/VELO_STUDY.md; developer builds until the recording tunes sense_cal.h) */
#endif
#ifndef LRRY_VELO_CAPTURE
#define LRRY_VELO_CAPTURE 0     /* L/RRY developer build ONLY (tools/build.py: env LRRY_VELO_CAPTURE=1 with LRRY_CDC=1; never with --release): the raw key readings over the USB serial console (velocap.h, velocap.c, docs/VELO_CSV.md) */
#endif
#if LRRY_VELO_CAPTURE && !(LRRY_VELO && LRRY_CDC)
#error "LRRY_VELO_CAPTURE is a developer build: it needs LRRY_VELO and the USB serial console (LRRY_CDC=1, which no release build has)"
#endif
#include "lrry_version.h"       /* generated from the VERSION file (tools/gen_version.py) */
#ifndef LRRY_VERSION_SHOWN
#define LRRY_VERSION_SHOWN LRRY_VERSION_STR /* "L/RRY 0.MINOR.BUILD beta": shown in the splash, ABOUT, INFO, the console and the editor */
#endif
#if LRRY_OTA && !LRRY_FLASH
#error "LRRY_OTA needs LRRY_FLASH"
#endif

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#if FM1_BIG_SCREEN
/* Big Knobs: MASTER set from the app (fm1bs_mirror.c) until the real knob moves */
static int32_t fm1bs_adc_read(uint32_t ch)
{
    int32_t v = fm1_adc_read(ch);
    if (ch != FM1_ADC_MASTER || fm1bs_master < 0 || v < 0)
        return v;
    if (fm1bs_master_pot < 0)
        fm1bs_master_pot = v;
    else if (v > fm1bs_master_pot + 24 || v < fm1bs_master_pot - 24) {
        fm1bs_master = -1;
        return v;
    }
    return fm1bs_master;
}
#define fm1_adc_read fm1bs_adc_read
#endif
#define FM1_LCD_BL_LATE 1        /* item 163: the backlight on only after the panel's first black frame (lcd.c lcd_init); the loader keeps 0 */
#include "fm1_lcd_hw.h"
#if LRRY_TWOCORE
#include "fm1_core1.h"           /* the second core's start, entry and waiting loop; the hal of twocore.h */
#endif
#if defined(LRRY_RAMPLACE) && LRRY_RAMPLACE
#define LT_RAM __attribute__((section(".ramx.lt_tables")))   /* (2026-11-26, the note-start cost: the voice's small lookup tables (lrry_tab_data.h) in RAM range X, copied at power-on:
                                                                * a new voice's lookups missed the flash cache, worst on core 1 (bench 1126-k: its oscillators 212 us in the first block, 31 from RAM) */
#endif
#include "lrry_tables.h"      /* generated by build.py (tools/gen_tables.py) */

/* ----------------------------------------------------- base, display --- */
#include "libc.c"
#include "lcd.c"
#include "gfx.c"

/* ----------------------------------------------------------- sound --- */
#include "core.h"
#if LRRY_TWOCORE
#include "twocore.c"             /* the hand-over's words and core 0's side (docs/TWOCORE_STAGE1.md) */
#endif
#if LRRY_VELO
#include "sense.c"               /* key velocity and aftertouch: the state machine, the mapping, the calibration (plain C; the scan tick calls it) */
#endif
#if LRRY_RAMPLACE
#include "ramplace.c"            /* the RAM ranges' start-up copy and check (main.c, ABOUT: ui_menu.c) */
#endif
#include "dsp.c"                 /* the small DSP helpers (the voice, the effects) */
#include "sounds.c"              /* L/RRY's 128 sounds (build/gen/lrry_sounds.h) */
#include "params.c"
#include "mod.c"               /* the modulation matrix, used by voice.c and fx.c */
#include "morph.c"               /* L/RRY MORPH: the ends, the fader's blend (its hook: fx.c mix_block, voice.c) */
#include "voice.c"
#include "slicer.c"              /* the 2.9 ms gain ramp (SL_*); the SLICER insert and the FX layer's buffer are removed */
#include "fx.c"
#include "budget.c"             /* the NOTES budget (reads the master and bus settings of fx.c)*/

/* ------------------------------------------------- MIDI, sequencer --- */
#if FM1_BIG_SCREEN
#define SXQ 512u                 /* the SysEx send queue: the screen to FM-1 Big Screen at ~67 KB/s (128: ~25 KB/s, BIG_SCREEN.md); the loader keeps 64 */
#else
#define SXQ 128u                 /* the SysEx send queue holds a whole screen reader SAY ((ANN_MAX + 9) / 3 packets; the loader keeps 64) */
#endif
#include "usb.c"
/* the screen reader (announce.c, included by ui.c; fm1-reader INTEGRATION.md section 2). The unit sends nothing until a reader page
 * says HELLO over USB, and stops 5 s after the last one */
#define ANN_HOOKED 1
#define ANN_NAME LRRY_VERSION_SHOWN               /* the HELLO answer ("L/RRY 0.1.0 beta": the name once) */
#include "ann_words.h"                             /* ANN_WORDS_URL: the link to the words file (tools/gen_words.py from firmware/words.tsv) */
static int ann_wire_send(const uint8_t *p, uint32_t n)   /* one whole message, never waits: no room (nobody reading), not sent */
{
#if LRRY_OTA
    if (!usb.config || SXQ - (so_w - so_r) < (n + 2u) / 3u)
        return -1;
    return ota_wire_send(p, n);
#else
    (void)p;
    (void)n;
    return -1;
#endif
}
#if LRRY_OTA
/* PANEL OUT (PolarPatch, MIT, panel_out.c as published; as DUELL 1.5.6, owner 2026-12-07): the buttons and keys held, the octave and
 * each knob turned, to an app that draws the FM-1's panel (FM-1 Live). Silent until an app asks; it only reports */
#define LRRY_PANEL_OUT 1
#define PO_NAME LRRY_VERSION_SHOWN
static int po_wire_send(const uint8_t *p, uint32_t n) { return ann_wire_send(p, n) ? -1 : 0; }   /* (no room: not sent, again next pass) */
#include "panel_out.c"
#else
#define LRRY_PANEL_OUT 0
#endif
#if FM1_BIG_SCREEN
/* The screen reader (announce.c) and PANEL OUT drop a message that finds no room in the USB queue, and the screen can keep it full
 * (DUELL, owner's test 2026-12-07: FM-1 Live's Play page got almost nothing). While a reader or PANEL OUT listens, the screen leaves
 * room for one whole SAY (ANN_MAX) */
#if LRRY_PANEL_OUT
#define FM1BS_KEEP (ann_on() || po_on() ? (ANN_MAX + 9u) / 3u + 1u : 0u)
#else
#define FM1BS_KEEP (ann_on() ? (ANN_MAX + 9u) / 3u + 1u : 0u)
#endif
#endif
#if LRRY_UART
#include "midi_uart.c"
#endif
#include "seq.c"
#include "audio.c"

/* -------------------------------------------------------------- UI --- */
#include "panel.c"
#include "ui.c"
#include "menu_items.c"          /* MENU's rows and settings (ui_menu.c, editor_menu.c) */
#include "icons.c"               /* parameter icons (LRRY_ICONS), used by ui_draw.c */
#include "ui_graph.c"
#include "twin_graph.c"            /* the TWIN FILTER's graph for the pages (cloud job E): uses ui_graph.c's filter helpers */
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"              /* the quick layers (FX GLO SCL EDIT REC held; SEQ TOOLS: ui_tools.c) */

/* --------------------------------------------- storage, update, editor --- */
#if LRRY_FLASH
#if LRRY_RAMPLACE
#define FL_LED_STEPS 1                  /* (2026-11-11, ) the LEDs keep their picture through an erase (hal/fm1_flash.h fl_erase4k_led; in range Z, tools/ram_fns_z.py):
                                         * the panel no longer goes dark for 17-40 ms at every flash write, the step in the LED current that clicked the outputs */
#endif
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#endif
#define ERASE_FEED() fm1_wdt_feed()   /* erase_data.c (via project.c): the watchdog fed between the erases */
#include "upreset.c"             /* user presets (RAM mirror; flash with LRRY_FLASH) */
#include "project.c"
#if LRRY_OTA
#define OTA_ERASE_DATA() erase_data_run()   /* (owner 2026-11-21: the installer's erase inside the install, one restart: ota.c) */
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */
static void ann_poll(void)       /* a screen reader's SysEx (announce.c), taken before the editor and the updater look */
{
    const uint8_t *p;
    uint32_t n;
    if (ota_frame_get(&p, &n) && (ann_frame(p, n, fm1_ms)
#if LRRY_PANEL_OUT
                                  || po_frame(p, n, fm1_ms)          /* (PANEL OUT's HELLO, BYE, STATE) */
#endif
                                  ))
        ota_frame_done();
}
#endif
#if LRRY_CDC
#include "console.c"
#if LRRY_VELO_CAPTURE
#include "velocap.c"            /* developer capture build: the readings' main-loop side (never in a release or normal build) */
#endif
#endif
#include "master.c"              /* the MASTER pot (#137: read before the audio starts) */
#include "bootguard.h"          /* the boot guard's rules (main.c; tests/bootguard_test.c runs the same lines) */
#if FM1_BIG_SCREEN
#include "fm1bs_mirror.c"           /* FM-1 Big Screen (MIT) */
#endif
#include "main.c"

/* ------------------------------------------------- L/RRY BENCH (bench builds only) --- */
/* MENU > SYSTEM > BENCH (LRRY_BENCH=1, docs/BENCH_GUIDE.md). Last in the unit and in sections of their own (the linker scripts put them after
 * everything else), so the normal build's data, its hot RAM block and the RAM ranges keep their places and every function its size (only the
 * code after the UI hooks moves a few bytes); a normal build has none of it */
#if LRRY_BENCH
/* every function, table and variable of the bench in a section of its own (clang 4 has no '#pragma clang section'): the linker scripts put them
 * after everything else, and a global with a section is never merged with the others (LLVM's GlobalMerge), so the normal code and data keep
 * their shape */
#define BENCH_FN __attribute__((section(".bench_text"), noinline))   /* (never inlined into the normal code: its functions keep their size) */
#define BENCH_RO __attribute__((section(".bench_rodata")))
#define BENCH_BSS __attribute__((section(".bench_bss")))
#include "bench.c"
#endif
#if FM1_BIG_SCREEN
static void fm1bs_redraw(void) { ui.force = 1; }   /* FM-1 Big Screen: a new viewer gets the whole screen */
#endif
