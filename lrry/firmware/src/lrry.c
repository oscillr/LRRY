/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#include <stdint.h>
#ifndef FM1_BIG_SCREEN
#define FM1_BIG_SCREEN 1
#endif
#if FM1_BIG_SCREEN
#define FM1BS_MASTER 1
#define FM1BS_GLOW(c) (fm1_led_dim[c] | fm1_led_breath[c] | fm1_led_mid[c])
#define FM1BS_HELD 1
static volatile uint8_t fm1bs_held_raw[16];
#define FM1BS_BUFFER 6144u
#define FM1BS_NAME LRRY_VERSION_SHOWN
#define FM1BS_SOUND ""
static uint8_t fm1bs_quiet;
static const void *fm1bs_still_pg;
#define FM1BS_QUIET fm1bs_quiet
static void fm1bs_still(const void *pg, int force) { fm1bs_quiet = !force && pg && fm1bs_still_pg == pg; fm1bs_still_pg = pg; }
static void fm1bs_service(void);
static void fm1bs_redraw(void);
static int32_t fm1bs_master = -1, fm1bs_master_pot = -1;
#endif
#ifndef LRRY_FLASH
#define LRRY_FLASH 1
#endif
#ifndef LRRY_OTA
#define LRRY_OTA 1
#endif
#ifndef LRRY_OTA_DRYRUN
#define LRRY_OTA_DRYRUN 0
#endif
#ifndef LRRY_CDC
#if (defined(LRRY_BENCH) && LRRY_BENCH) || (defined(LRRY_TEST_MODE) && LRRY_TEST_MODE)
#define LRRY_CDC 1
#else
#define LRRY_CDC 0
#endif
#endif
#ifndef LRRY_UAC
#define LRRY_UAC 1
#endif
#ifndef LRRY_UAC_TONE
#define LRRY_UAC_TONE 0
#endif
#ifndef LRRY_UART
#define LRRY_UART 1
#endif
#ifndef LRRY_RAMPLACE
#define LRRY_RAMPLACE 0
#endif
#ifndef LRRY_ID
#define LRRY_ID "FM-1_900"
#endif
#ifndef LRRY_TWOCORE
#define LRRY_TWOCORE 0
#endif
#ifndef LRRY_VELO
#define LRRY_VELO 0
#endif
#ifndef LRRY_VELO_CAPTURE
#define LRRY_VELO_CAPTURE 0
#endif
#if LRRY_VELO_CAPTURE && !(LRRY_VELO && LRRY_CDC)
#error "LRRY_VELO_CAPTURE is a developer build: it needs LRRY_VELO and the USB serial console (LRRY_CDC=1, which no release build has)"
#endif
#include "lrry_version.h"
#ifndef LRRY_VERSION_SHOWN
#define LRRY_VERSION_SHOWN LRRY_VERSION_STR
#endif
#if LRRY_OTA && !LRRY_FLASH
#error "LRRY_OTA needs LRRY_FLASH"
#endif

#include <stdint.h>
#include "fm1_time.h"
static void fm1_lights_out(void);
#define FM1_RESET_DARK() fm1_lights_out()
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#if FM1_BIG_SCREEN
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
#define FM1_LCD_BL_LATE 1
#include "fm1_lcd_hw.h"
#if LRRY_TWOCORE
#include "fm1_core1.h"
#endif
#if defined(LRRY_RAMPLACE) && LRRY_RAMPLACE
#define LT_RAM __attribute__((section(".ramx.lt_tables")))
#endif
#include "lrry_tables.h"

#include "libc.c"
#include "lcd.c"
#include "gfx.c"

#include "core.h"
#if LRRY_TWOCORE
#include "twocore.c"
#endif
#if LRRY_VELO
#include "sense.c"
#endif
#if LRRY_RAMPLACE
#include "ramplace.c"
#endif
#include "dsp.c"
#include "sounds.c"
#include "params.c"
#include "mod.c"
#include "morph.c"
#include "voice.c"
#include "slicer.c"
#include "fx.c"
#include "budget.c"

#if FM1_BIG_SCREEN
#define SXQ 512u
#else
#define SXQ 128u
#endif
#include "usb.c"
#define ANN_HOOKED 1
#define ANN_NAME LRRY_VERSION_SHOWN
#include "ann_words.h"
static int ann_wire_send(const uint8_t *p, uint32_t n)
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
#define LRRY_PANEL_OUT 1
#define PO_NAME LRRY_VERSION_SHOWN
static int po_wire_send(const uint8_t *p, uint32_t n) { return ann_wire_send(p, n) ? -1 : 0; }
#include "panel_out.c"
#else
#define LRRY_PANEL_OUT 0
#endif
#if FM1_BIG_SCREEN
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

#include "panel.c"
#include "ui.c"
#include "menu_items.c"
#include "icons.c"
#include "ui_graph.c"
#include "twin_graph.c"
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"

#if LRRY_FLASH
#if LRRY_RAMPLACE
#define FL_LED_STEPS 1
#endif
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#endif
#define ERASE_FEED() fm1_wdt_feed()
#include "upreset.c"
#include "project.c"
#if LRRY_OTA
#define OTA_ERASE_DATA() erase_data_run()
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"
static void ann_poll(void)
{
    const uint8_t *p;
    uint32_t n;
    if (ota_frame_get(&p, &n) && (ann_frame(p, n, fm1_ms)
#if LRRY_PANEL_OUT
                                  || po_frame(p, n, fm1_ms)
#endif
                                  ))
        ota_frame_done();
}
#endif
#if LRRY_CDC
#include "console.c"
#if LRRY_VELO_CAPTURE
#include "velocap.c"
#endif
#endif
#include "master.c"
#include "bootguard.h"
#if FM1_BIG_SCREEN
#include "fm1bs_mirror.c"           /* FM-1 Big Screen (MIT) */
#endif
#include "main.c"

#if LRRY_BENCH
#define BENCH_FN __attribute__((section(".bench_text"), noinline))
#define BENCH_RO __attribute__((section(".bench_rodata")))
#define BENCH_BSS __attribute__((section(".bench_bss")))
#include "bench.c"
#endif
#if FM1_BIG_SCREEN
static void fm1bs_redraw(void) { ui.force = 1; }
#endif
