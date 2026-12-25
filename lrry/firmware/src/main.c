/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
#if 1
extern char _ustack_top[];
static void c0_stack_bounds(uint32_t **b)
{
    b[0] = (uint32_t *)(uintptr_t)_ustack_lo; b[1] = (uint32_t *)(uintptr_t)_ustack_top;
    b[2] = (uint32_t *)(uintptr_t)_sstack_lo; b[3] = (uint32_t *)(uintptr_t)_sstack_top;
}
static void c0_stack_paint(void)
{
    uint32_t here, *p, *b[4], *e = (uint32_t *)((uintptr_t)&here - 256u);
    c0_stack_bounds(b);
    for (p = b[0]; p < e && p < b[1]; p++)
        *p = C0_STK_FILL;
    for (p = b[2]; p < b[3]; p++)
        *p = C0_STK_FILL;
}
#endif

void fm1_timer5_irq(void)
{
    static uint32_t sub, owed;
    uint32_t t0 = fm1_ticks(), usb_due = sub % 5u == 0u;
    fm1_timer5_ack();
    lrry_dbg.timer_irqs++;
    fm1_input_tick();
    {
        static uint32_t last, acc;
        acc += t0 - last;
#if LRRY_BENCH
        {
            uint32_t gap = (t0 - last) / FM1_TICKS_PER_US;
            if (last && gap > t5_gap_max_us)
                t5_gap_max_us = gap;
            if (last && gap >= 1000u)
                t5_gaps_1ms++;
        }
#endif
        last = t0;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (usb_due)
        owed |= 1u;
#if LRRY_UART
    if (sub % 5u == 2u)
        owed |= 2u;
#endif
    if (++sub == 10u)
        sub = 0;
    if (lrry_dbg.in_audio) {
        lrry_dbg.nested++;
#if LRRY_UAC
        if (usb_due)
            uac_service();
#endif
        t5_nested_ticks += fm1_ticks() - t0;
        return;
    }
    if (owed & 1u)
        usb_poll();
#if LRRY_UART
    if (owed & 2u)
        uart_midi_poll();
#endif
    owed = 0;
}
extern void isr_timer5(void);

static void timer5_start(void)
{
    fm1_timer5_start(isr_timer5, 4);
}

static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
    fm1_audio_stop();
    scr_wake_now();
    lcd_fill(0, 0, 240, 240, UI_CRASH_BG);
    draw_text_line(0, 8, 240, &AF_M, "L/RRY CRASH", UI_CRASH_INK, UI_CRASH_BG, 1);
    hexs(b, c->vec);
    draw_text_line(10, 40, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->pc);
    draw_text_line(10, 60, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->emu);
    draw_text_line(10, 84, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->dbg);
    draw_text_line(10, 102, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->rets);
    draw_text_line(10, 120, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

static void lrry_init(void)
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.chs = (int16_t)GP[G_CHS].def;
    undo_depth++;
    {
        track_t *t = &trk;
        track_defaults(t);
        if (up_used(0))
            (void)sl_load(0);
        else
            init_sound_at(t, ds_list_at(0));
        track_defaults_steps(t);
        pat_sig = steps_sig(t);
        pat_last = 0;
    }
    undo_depth--;
    
    song.master_q12 = 2048;
    go_main();
}

static uint32_t crash_seen __attribute__((section(".noinit")));
static uint8_t boot_clean;
static void boot_leds(void)
{
    uint32_t crashed = fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.count != crash_seen;
    crash_seen = fm1_crash.count;
    boot_clean = !crashed && !bootguard.failed && !(fm1_boot.p3_rst & 4u);
    fm1_led_dim_level(settings_leds == LEDS_DIM_LO);
    if (boot_clean && !(ui_prefs & PREF_ANIM_OFF))
        fm1_led_anim_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
}

static void fm1_main(void)
{
    persist_boot();
#if LRRY_OTA
    if (flash_ok)
        ota_boot_cleanup();
#endif
    settings_init();
    usb_serial_apply();
    lcd_init();
    draw_splash();
    if (lrry_dbg.magic != DBG_MAGIC) {
        memset(&lrry_dbg, 0, sizeof lrry_dbg);
        lrry_dbg.magic = DBG_MAGIC;
    }
    lrry_dbg.boots++;
    lrry_dbg.max_us = 0;
    lrry_dbg.erase_max_us = lrry_dbg.erase_last_us = lrry_dbg.prog_max_us = lrry_dbg.erases = 0;
    lrry_dbg.in_audio = 0;
    lrry_dbg.prev_stage = lrry_dbg.stage;
    lrry_dbg.prev_page = lrry_dbg.page;
    lrry_dbg.prev_home = lrry_dbg.home;
    lrry_dbg.prev_frames = lrry_dbg.ui_frames;
    lrry_dbg.prev_rst = fm1_boot.p3_rst;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    lrry_init();
    master_boot();
    kb_boot_hold = 1;
#if LRRY_TWOCORE
    tc_boot(fm1_boot.p3_rst, fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.count != crash_seen, bootguard.failed != 0);
#endif
    audio_init();
    usb_start();
#if LRRY_UART
    uart_midi_init();
#endif
    boot_leds();
    timer5_start();
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & 3u) == 3u) {
        panel_setup();
        settings_save();
    }
    if (autosave_boot(boot_clean))
        first_boot_pending = 0;
    splash_begin();
    scrn.idle = fm1_ms;

    for (;;) {
        uint32_t m = fm1_ms;
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        if (erase_restart_due()) {
            BG_ERASE_ALL(bootguard);
#if LRRY_TWOCORE
            tc_forget();
#endif
            audio_duck();
            fm1_reboot();
        }
        if (fm1_ms > 30000u && bootguard.pending) {
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {
#if LRRY_VELO
            static uint32_t seen;
            int32_t b = fm1_an.batt_n != seen ? fm1_an.batt : 0;
            seen = fm1_an.batt_n;
#else
            int32_t b = fm1_adc_read(FM1_ADC_BATT);
#endif
            if (b > 0)
                song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
        }
        master_poll();
        {
            static uint32_t t0;
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) != both) {
                if (ui.uboot) {
                    ui.uboot = 0;
                    ui.force = 1;
                    ui_message("UPDATE CANCELLED");
                }
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != ui.uboot) {
                    ui.uboot = (uint8_t)left;
                    ui.force = 1;
                }
            } else if (fm1_ms - t0 > 5000u) {
                audio_duck_slow();
                fm1_audio_stop();
                scr_wake_now();
                lcd_fill(0, 0, 240, 240, T_BG);
                draw_text_box(0, 110, 240, &AF_M, "UBOOT", T_THEME, 1);
                usb_detach();
                fm1_delay_ms(30);
                bootguard.pending = 0;
                fm1_enter_uboot_dark();
            }
        }
#if LRRY_OTA
        ann_poll();
        ed_service();
        ota_service();
#if FM1_BIG_SCREEN
        fm1bs_service();
#endif
        if (usb.ota_req) {
            usb.ota_req = 0;
            panic_req = 1u;
            scr_wake_now();
#if LRRY_TWOCORE
            tc_hold_clean();
#endif
            audio_duck_slow();
            if (flash_ok)
                ota_session();
            audio_unduck();
            lcd_fill(0, 0, 240, 240, T_BG);
            ui.force = 1;
        }
#endif
        if (usb.uboot_req) {
            audio_duck_slow();
            fm1_audio_stop();
            scr_wake_now();
            lcd_fill(0, 0, 240, 240, T_BG);
            draw_text_box(0, 110, 240, &AF_M, "UBOOT (USB)", T_THEME, 1);
            fm1_delay_ms(20);
            usb_detach();
            fm1_delay_ms(30);
            bootguard.pending = 0;
            fm1_enter_uboot_dark();
        }
#if LRRY_CDC
        cdc_task();
#if LRRY_VELO_CAPTURE
        velocap_drain();
#endif
#endif
        lrry_dbg.ui_frames++;
        lrry_dbg.page = ui.page;
        lrry_dbg.stage = 1;
        ui_input();
        budget_poll();
#if LRRY_TWOCORE
        tc_watch(fm1_ms);
        tc_trim_poll();
#endif
        settings_poll();
        autosave_poll();
        lrry_dbg.stage = 2;
        ui_leds();
        ui_draw();
        ui_speak();
        ann_tick(fm1_ms);
#if LRRY_PANEL_OUT
        if (po_on())
            po_tick(fm1_ms, fm1_in.buttons, fm1_in.notes, song.octave, kb_map(TSEL, 0u), master_knob >> 7);
#endif
        lrry_dbg.stage = 9;
        while (fm1_ms - m < 15u) {
            ui_input();
#if LRRY_VELO_CAPTURE
            velocap_drain();
#endif
#if LRRY_OTA
            ann_poll();
            ed_service();
#endif
        }
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    int bg_enter;
#if LRRY_TWOCORE
    fm1_cpu1_halt();
#endif
    c0_stack_paint();
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    BG_START(bootguard, BOOTGUARD_MAGIC, bg_enter);
    if (bg_enter)
        fm1_enter_uboot();
#if LRRY_RAMPLACE
    ramplace_copy();
#endif
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;
#if LRRY_RAMPLACE
    ramplace_boot();
#endif
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}
