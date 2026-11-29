/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The firmware editor handler, USB framing and UART recovery against RAM flash.
 * Build with the generated tables and the same flags as hostsim.c. */
static unsigned char host_samples[3][0x14000];   /* RAM flash at 0xA0000 */
#define LRRY_OTA 1
#define LRRY_FLASH 0
#define LRRY_VERSION_SHOWN "TEST"
#ifndef LRRY_CDC
#define LRRY_CDC 1                                    /* (as the developer builds: MENU > USB SERIAL switches the console; tests/menu_product_test.c builds it with 0) */
#endif
#define main hostsim_main
#include "hostsim.c"
#undef main

static uint32_t host_progress = 1, host_erases, host_writes;
static uint8_t host_wire[4096];
static uint32_t host_wire_n;
static void host_drain(void)
{
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u, i;
        uint32_t n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0; i < n && host_wire_n < sizeof host_wire; i++)
            host_wire[host_wire_n++] = (uint8_t)(p >> (8u * (i + 1u)));
    }
}
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { host_drain(); fm1_ms++; }
static void fm1_wdt_feed(void)
{
    fm1_ms++;
    if (host_progress && transport_req == 2u) { seq_stop(); transport_req = 0; }
}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
/* SETTINGS > MIDI > CHANNEL call ui_input.c's midi_ch_get / midi_ch_put (not built here): the same two, for the menu's rows */
static uint32_t midi_ch_get(void)
{
    uint32_t b = ui_midi_p1;
    return b >= 1u && b <= 16u ? b - 1u : 0u;
}
static void midi_ch_put(uint32_t ch)
{
    uint8_t *b = &ui_midi_p1;
    if (ch > 15u || *b == (uint8_t)(ch + 1u))
        return;
    *b = (uint8_t)(ch + 1u);
    midi_pch = (uint8_t)ch;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
static void panel_setup(void) {}
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"

static uint32_t flash_ok = 1;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static uint8_t *host_flash_ptr(uint32_t off) { return &host_samples[0][0] + off - 0xA0000u; }
static int fl_erase4k(uint32_t off, uint32_t *took)
{
    memset(host_flash_ptr(off), 0xFF, 4096); *took = 0; host_erases++; return 0;
}
static int fl_write(uint32_t off, const void *p, uint32_t n)
{
    memcpy(host_flash_ptr(off), p, n); host_writes++; return 0;
}
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
#include "../firmware/src/storage.c"
/* item 138: midi_learn.c (L/RRY 1.1) asks ui_draw.c card_hidden_vp whether the setup hides a control; this harness has no ui_draw.c (no screen), so no
 * control counts as hidden here (the hide rule itself is checked in midimap_test and ui_test, which build the drawing code). Without it the four tests built
 * on this file (editor, menuproduct, scope2, fuzz) did not link */
static int card_hidden_vp(const int16_t *vp) { (void)vp; return 0; }
#include "../firmware/src/editor.c"

static int check(const char *what, int ok)
{
    printf("editor: %-70s %s\n", what, ok ? "ok" : "FAIL");
    return !ok;
}
static void reset(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song); memset(&trk, 0, sizeof trk);
    memset(&ed_w, 0, sizeof ed_w); memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites); memset(&settings, 0, sizeof settings); settings_init();
    midi_map_ready = 0; ml_off();                       /* (the MIDI MAP: the power-on list again, nothing armed) */
    memset(&um, 0, sizeof um);
    pt_boot();                                          /* (L/RRY: the PATCH store empty again: no stored patch) */
    host_progress = 1; host_erases = host_writes = host_wire_n = 0;
    transport_req = panic_req = 0; sx_ready = sx_collect = sx_busy = 0;
    so_r = so_w = mi_r = mi_w = 0; midi_in_overflow = 0; usb.config = 1;
    for (i = 0; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.chs = (int16_t)GP[G_CHS].def;                  /* (the chorus's HISS: ON, as main.c lrry_init) */
    track_defaults(&trk); apply_preset_to(&trk, 0);
    track_defaults_steps(&trk);
}
static uint32_t request(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t i;
    host_wire_n = 0; ota_frame_done();
    sysex_byte(0xF0); sysex_byte(ED_HDR0); sysex_byte(ED_HDR1); sysex_byte(ED_HDR2); sysex_byte((uint8_t)cmd);
    for (i = 0; i < n; i++) sysex_byte(a[i]);
    sysex_byte(0xF7); ed_service(); host_drain();
    return host_wire_n;
}
static uint32_t pack7(const uint8_t *p, uint32_t n, uint8_t *a)
{
    uint32_t o = 0, i;
    while (n) {
        uint32_t k = n > 7u ? 7u : n, m = o++;
        a[m] = 0;
        for (i = 0; i < k; i++, n--) { a[m] |= (*p >> 7) << i; a[o++] = *p++ & 127u; }
    }
    return o;
}

/* 1.1 parameter locks over MOTION (64): ops 5 (set a lock), 6 (clear a step's locks, 127 every step's), 7 (the query
 * with the kinds); the query and ops 1..4 reply as before (a lock's id without bit 7) */
/* (L/RRY: one part: these run on track 1; P_DEC and P_ATK (AMP ENV): matrix destinations, so lockable (L/RRY has no effect sends there)) */
static int motion_locks(void)
{
    int bad = 0;
    uint32_t n;
    uint8_t a[8];
    reset();
    motion_clear(&trk);
    a[0] = 0; a[1] = 3; a[2] = 2; a[3] = P_DEC; a[4] = (uint8_t)((60 + 8192) & 127); a[5] = (uint8_t)((60 + 8192) >> 7);
    request(ED_MOTION, a, 6);                                           /* an automation event, step 2 */
    a[1] = 5; a[2] = 5; a[4] = (uint8_t)((100 + 8192) & 127); a[5] = (uint8_t)((100 + 8192) >> 7);
    n = request(ED_MOTION, a, 6);                                       /* a lock, step 5 */
    bad += check("MOTION op 5 sets a lock: rc 0, two records, then their kinds 0 1",
        host_wire[6] == 0 && host_wire[8] == 2 && host_wire[10] == 2 && host_wire[11] == P_DEC &&
        host_wire[14] == 5 && host_wire[15] == P_DEC && n == 5u + 5u + 2u * 4u + 2u + 2u + 1u &&   /* (item 138: L/RRY 1.1 adds one byte a record after the kinds: the id's high bit, editor.c ed_motion_reply) */
        host_wire[18] == 0 && host_wire[19] == 1 && motion_lock_count(&trk) == 1u);
    n = request(ED_MOTION, a, 1);
    bad += check("MOTION query as before 1.1: no kinds, the lock's id without bit 7", n == 5u + 5u + 2u * 4u + 1u &&
        host_wire[15] == P_DEC);
    a[1] = 7; n = request(ED_MOTION, a, 2);
    bad += check("MOTION op 7: the query with the kinds", n == 5u + 5u + 2u * 4u + 2u + 2u + 1u && host_wire[19] == 1);
    a[1] = 5; a[2] = 64; n = request(ED_MOTION, a, 6);
    bad += check("MOTION op 5 refuses step 64 (rc 1)", host_wire[6] == 1);
    a[1] = 6; a[2] = 2; request(ED_MOTION, a, 3);
    bad += check("MOTION op 6 on step 2: its automation event stays", host_wire[6] == 0 && host_wire[8] == 2);
    a[2] = 127; request(ED_MOTION, a, 3);
    bad += check("MOTION op 6, 127: every lock goes, the automation stays", host_wire[6] == 0 && host_wire[8] == 1 &&
        host_wire[14] == 0 && !motion_lock_count(&trk));
    motion_clear(&trk);
    /* 1.2 (INFO 41 01 00 01): 128 records; ops 1..7 reply as before (max 64, at most 64 records), op 8 all of them */
    {
        uint32_t i, ok = 1;
        for (i = 0; i < MOTION_MAX - 1u; i++)            /* 127 on the track (L/RRY: one part): two ids a step */
            ok &= !motion_set_event(&trk, i % NSTEP, i < NSTEP ? P_DEC : P_ATK, (int16_t)(i % 100u));
        a[1] = 5; a[2] = 63; a[3] = P_PAN; a[4] = (uint8_t)((-3 + 8192) & 127); a[5] = (uint8_t)((-3 + 8192) >> 7);
        n = request(ED_MOTION, a, 6);                   /* the 128th: a lock of PAN -3 */
        ok &= host_wire[6] == 0 && motion.count == MOTION_MAX && host_wire[8] == 64 && host_wire[9] == 64 &&
              n == 5u + 5u + 64u * 4u + 64u + 64u + 1u;
        bad += check("MOTION 1.2: 128 records on one track; op 5's reply as before: max 64, its first 64 listed", ok);
        a[1] = 3; a[2] = 0; a[3] = P_SUS; a[4] = 0; a[5] = 64;   /* (a recordable target: L/RRY records matrix destinations only) */
        n = request(ED_MOTION, a, 6);
        bad += check("  the 129th: rc 2 (full)", host_wire[6] == 2 && motion.count == MOTION_MAX);
        a[1] = 8; n = request(ED_MOTION, a, 2);
        ok = n == 5u + 7u + 128u * 4u + 128u + 128u + 1u && host_wire[8] == 0 && host_wire[9] == 1 && host_wire[10] == 0 &&
             host_wire[11] == 1 && host_wire[12 + 127u * 4u] == 63 && host_wire[13 + 127u * 4u] == P_PAN &&
             ed_rv(&host_wire[14 + 127u * 4u]) == -3 && host_wire[12 + 128u * 4u + 127u] == 1 &&
             host_wire[12 + 128u * 4u] == 0 && n <= sizeof ed_out;
        bad += check("  op 8: count and max as two 7-bit bytes (128), all 128 records, then their kinds", ok);
        a[1] = 8; a[2] = 0;
        bad += check("  op 8 with a further byte: no reply", !request(ED_MOTION, a, 3));
        motion_clear(&trk);
    }
    return bad;
}

static int preferences(void)
{
    int bad = 0;
    uint8_t a[4] = {0, 3, 0, 0};          /* (palette 3: a colour theme; L/RRY's 7 is GREY, whose T_BG is the neutral one) */
    reset();
    uint32_t n = request(ED_INFO, a, 0);
    {   /* the tagged tail after the song rows (0 since L/RRY): each tag, its version 1 and its payload, in the order the unit sends them (editor.c ED_INFO) */
        static const struct { uint8_t tag, len; int16_t v0, v1; } TG[] = {
            {0x55, 1, 9, 0}, {0x4D, 2, 64, 1}, {0x42, 1, 127, 0},   /* (caps 127: bit 6, value 64, the install's erase-first confirm, owner 2026-11-21) */
            {0x53, 1, 3, 0},
            {0x4E, 1, (int16_t)ED_MENU_N, 0}, {0x52, 1, 4, 0}, {0x4C, 1, 3, 0}, {0x41, 2, MOTION_MAX & 127, MOTION_MAX >> 7}, {0x54, 1, NUDGE_DIV, 0},
            {0x43, 1, ML_N, 0}, {0x58, 2, UP_SLOTS & 127, UP_SLOTS >> 7}, {0x5A, 1, 1, 0}, {0x59, 1, NX, 0}, {0x5B, 1, 1, 0},
            {0x4B, 1, 1, 0}, {0x4F, 1, 1, 0}, {0x5C, 1, 1, 0}};
        uint32_t p = n > 90u ? n - 90u : 14u, k;
        int ok = ED_SONG_RETIRED == 33 && ED_UI_STATE == 34 && ED_FAV_SET == 38;
        while (p + 2u < n && !(host_wire[p] == 0 && host_wire[p + 1] == 0x55 && host_wire[p + 2] == 1)) p++;
        ok &= p + 2u < n;
        for (p++, k = 0; ok && k < NELEM(TG); k++) {
            ok &= host_wire[p] == TG[k].tag && host_wire[p + 1] == 1 && host_wire[p + 2] == (uint8_t)TG[k].v0 && (TG[k].len < 2u || host_wire[p + 3] == (uint8_t)TG[k].v1);
            if (!ok) printf("  INFO tag %u: got %02X %u %u, expected %02X 1 %d\n", k, host_wire[p], host_wire[p + 1], host_wire[p + 2], TG[k].tag, TG[k].v0);
            p += 2u + TG[k].len;
        }
        ok &= p == n - 1u && host_wire[p] == 0xF7;
        bad += check("INFO explicitly tags display capabilities (song rows 0 since L/RRY), every tag in order with its value, without changing command 33", ok);
    }
    request(ED_UI_SET, a, 2);
    bad += check("UI_SET updates the actual palette and reports RAM-only saving",
        host_wire[5] == 3 && settings.palette == 3 && T_BG == UI_PALETTES[3].bg);
    a[1] = NPALETTES; request(ED_UI_SET, a, 2);
    bad += check("out-of-range palette leaves the display unchanged", host_wire[5] == 1 && settings.palette == 3);
    a[0] = 1; a[1] = 1; request(ED_UI_SET, a, 2);
    bad += check("the retired font weight is not supported (rc 2), UI_STATE says 127",
        host_wire[5] == 2 && host_wire[8] == 9 && host_wire[10] == 127);
    a[0] = 2; request(ED_UI_SET, a, 2);
    bad += check("unsupported preference is reported without applying it", host_wire[5] == 2);
    a[0] = 1; a[1] = 0; a[2] = 64; a[3] = 1;
    request(ED_FAV_SET, a, 4);
    bad += check("FAV_SET of a list L/RRY does not have: refused (rc 1)", host_wire[5] == 1 && !favorite_has(0));
    a[0] = 0;                                          /* (list 0: the patch slots) */
    request(ED_FAV_SET, a, 4);
    bad += check("FAV_SET marks a patch slot", host_wire[5] == 3 && favorite_has(0));
    request(ED_FAV_GET, a, 4);
    bad += check("FAV_GET reads the bounded favorite range", host_wire[5] == 0 && host_wire[10] == 1);
    a[0] = 0; a[1] = 127; request(ED_FAV_SET, a, 4);          /* (L/RRY 0.2.17: every slot of the 128 holds a sound, L/RRY's own sound or a saved one) */
    bad += check("a slot that holds its own sound can be starred (FAV is the slot's)", host_wire[5] == 3 && favorite_has(127));
    up_store(127, "Saved"); request(ED_FAV_SET, a, 4);
    bad += check("  and a saved sound in it keeps the star without changing its sound", host_wire[5] == 3 && favorite_has(127));
    a[1] = 0; a[2] = 1; request(ED_FAV_SET, a, 4);                   /* (the slot past the last: refused) */
    bad += check("  a slot past the 128 cannot be starred", host_wire[5] == 1);
    a[1] = 127; a[2] = 0;
    a[3] = 32; request(ED_FAV_GET, a, 4);
    bad += check("favorite range cannot cross the end of user slots", host_wire[5] == 1);
    request(ED_FAV_SET, a, 3);
    bad += check("short favorite writes return an error without reading absent bytes", host_wire[5] == 1);
    bad += check("UI_STATE rejects unexpected request bytes", request(ED_UI_STATE, a, 1) == 0);
    a[0] = 0; n = request(ED_SONG_RETIRED, a, 1);
    bad += check("SONG (33) is retired: no reply, the id stays taken", n == 0);
    return bad;
}

static int framing(void)
{
    uint32_t i, bad = 0;
    int16_t lvl0;
    static const uint8_t rt[] = {0xF0, 0x7D, 0xF8, 0x46, 0xFE, 0x4C, ED_PING, 0xFF, 0xF7};
    static const uint8_t aborted[] = {0xF0, 0x7D, 0x46, 0x4C, ED_SET, 0, P_LEVEL, 0x90, 0, 64, 0xF7};
    reset();
    lvl0 = TSEL->p[P_LEVEL];
    for (i = 0; i < sizeof rt; i++) sysex_byte(rt[i]);
    ed_service(); host_drain();
    bad += check("realtime bytes interleaved in SysEx do not enter the editor frame",
                 host_wire_n == 7u && host_wire[4] == ED_PING && host_wire[5] == 0);
    ota_frame_done(); host_wire_n = 0;
    for (i = 0; i < sizeof aborted; i++) sysex_byte(aborted[i]);
    ed_service(); host_drain();
    bad += check("a non-realtime status aborts SysEx without changing parameters",
                 !sx_ready && !host_wire_n && TSEL->p[P_LEVEL] == lvl0);
    bad += check("a valid request works after an aborted frame", request(ED_PING, 0, 0) == 7u);
    ota_frame_done();
    midi_in_event(0x467DF004u);                          /* F0 7D 46 */
    midi_in_event(0x00004C04u);                          /* unfinished SysEx */
    midi_in_event(0x643C9009u);
    sysex_byte(0xF7);
    bad += check("a channel event in another USB packet aborts an unfinished SysEx",
                 !sx_ready && mi_w == 1u && midi_in_q[0] == 0x643C9009u);
    midi_in_event(0x643C8009u);                          /* wrong CIN */
    midi_in_event(0x643CFF09u);                          /* wrong status */
    midi_in_event(0xFF3C9009u);                          /* not a seven-bit velocity */
    midi_in_event(0x64FF9009u);                          /* not a seven-bit note */
    bad += check("USB channel packets reject mismatched CIN and high data bits", mi_w == 1u);
    midi_in_event(0xFF05C00Cu);                          /* one-byte status: padding is ignored */
    midi_in_event(0xFF07D00Du);
    bad += check("USB program and channel pressure keep their one-byte payload", mi_w == 3u);
    mi_w = UINT32_MAX - 5u; mi_r = mi_w;
    for (i = 0; i < MQ + 8u; i++) midi_in_event(0x643C9009u);
    bad += check("USB MIDI ring stops at capacity across counter wrap", mi_w - mi_r == MQ && midi_in_overflow);
    mi_r = mi_w; midi_in_event(0x643C9009u);
    bad += check("USB rejects new messages until the audio consumer clears overflow", mi_w == mi_r);
    midi_in_overflow = 0; midi_in_event(0x643C9009u);
    bad += check("USB resumes after the audio consumer clears overflow", mi_w - mi_r == 1u);
    return bad;
}

static int uart_recovery(void)
{
    uint32_t i;
    int bad = 0;
    reset();
    um_byte(0x90); um_byte(50);
    for (i = 0; i < UM_RING; i++) um_ring[i] = 0;
    um_ring[126] = 0x90; um_ring[127] = 72; um_ring[0] = 99;
    uart_midi_take(UM_RING + 1u);
    bad += check("UART DMA overrun never combines a stale partial note with new data",
                 !mi_w && midi_in_overflow && um.drops == 2u && um.bytes == UM_RING && !um.pend);
    midi_in_overflow = 0; um_byte(0x90); um_byte(72); um_byte(99);
    bad += check("UART receives a complete fresh note after DMA recovery",
                 mi_w == 1u && midi_in_q[0] == 0x63489009u);
    reset();
    um_byte(0x90); um_byte(50);
    for (i = 0; i < UM_RING; i++) um_ring[i] = 60;
    uart_midi_take(UM_RING + 2u);
    bad += check("UART discards running-status data after lost bytes until a new status",
                 !mi_w && midi_in_overflow && um.drops == 2u && !um.st && !um.got);
    midi_in_overflow = 0;
    um_byte(0x91); um_byte(70); um_byte(100);
    bad += check("UART recovers immediately on a complete channel message", mi_w == 1u && midi_in_q[0] == 0x64469109u);
    reset(); mi_w = MQ;
    um_byte(0x90); um_byte(60); um_byte(100);
    bad += check("UART queue overflow latches the same recovery flag as USB", midi_in_overflow && um.drops == 1u && mi_w == MQ);
    mi_r = mi_w; um_byte(61); um_byte(101);
    bad += check("UART rejects a new stream until audio clears overflow", mi_w == mi_r && um.drops == 2u);
    midi_in_overflow = 0; um_byte(62); um_byte(102);
    bad += check("UART resumes valid running status after audio clears overflow",
                 mi_w - mi_r == 1u && midi_in_q[mi_r % MQ] == 0x663E9009u);
    return bad;
}

/* (L/RRY: one part: these run on track 1) */
static int steps(void)
{
    uint8_t a[80] = {0, 1, 60, 0, 0, 0, ST_NOTE, SF_ACCENT, 100, 0x12, 0x02, 1};
    step_t before;
    uint32_t n, ok = 1;
    int bad = 0;
    reset();
    bad += check("legacy 8-byte step writes take the note",
                 request(ED_STEP_SET, a, 9) == 21u && TSEL->step[0].note[0] == 60);
    bad += check("full step writes (0.2.14: the three lane bytes are read and dropped) take the note",
                 request(ED_STEP_SET, a, 12) == 21u && TSEL->step[0].note[0] == 60);
    before = TSEL->step[0]; a[2] = 71;
    for (n = 2; n <= sizeof a; n++) {
        if (n == 9u || n == 12u || n == 13u) continue;   /* (14: a[13], the ratchet, 0 is refused) */
        ok &= !request(ED_STEP_SET, a, n) && !memcmp(&before, &TSEL->step[0], sizeof before);
    }
    bad += check("partial or oversized step payloads never mutate a valid step", ok);
    a[0] = 0; a[1] = 0; memcpy(a + 2, (const uint8_t[]){1,64,0,0,0,ST_NOTE,0,99}, 8);
    bad += check("TRACK_STEP accepts its legacy payload on an unselected track",
                 request(ED_TRACK_STEP, a, 10) == 22u && trk.step[0].note[0] == 64 && 0u == 0);
    before = trk.step[0]; a[3] = 65;
    bad += check("TRACK_STEP rejects an incomplete grid extension",
                 !request(ED_TRACK_STEP, a, 11) && !memcmp(&before, &trk.step[0], sizeof before));
    /* RATCH (INFO 52 01 04): the hits 1..4 after the chance; the flags byte stays accent | slide both ways */
    memcpy(a, (const uint8_t[]){0, 1, 60, 0, 0, 0, ST_NOTE, SF_ACCENT, 100, 0, 0, 0, 80, 3}, 14);
    n = request(ED_STEP_SET, a, 14);
    bad += check("STEP_SET with the ratchet: x3 kept, replied after the chance, flags without it",
                 n == 21u && step_ratchet(&TSEL->step[0]) == 3u && step_chance(&TSEL->step[0]) == 80u &&
                 host_wire[n - 3] == 3 && host_wire[n - 4] == 80 && host_wire[n - 2] == 8 && host_wire[12] == SF_ACCENT);
    a[7] = SF_SLIDE; n = request(ED_STEP_SET, a, 13);
    ok = n == 21u && step_ratchet(&TSEL->step[0]) == 3u && TSEL->step[0].flags == (SF_SLIDE | 2u << SF_RATCH_SH);
    n = request(ED_STEP_SET, a, 9);
    bad += check("STEP_SET without the ratchet (an older editor) keeps the step's own",
                 ok && n == 21u && step_ratchet(&TSEL->step[0]) == 3u);
    before = TSEL->step[0]; ok = 1;
    for (n = 0; n < 8u; n++) {
        a[13] = (uint8_t)(n < 4u ? 0u : 5u + n);
        ok &= !request(ED_STEP_SET, a, 14) && !memcmp(&before, &TSEL->step[0], sizeof before);
    }
    bad += check("STEP_SET refuses a ratchet outside 1..4 and leaves the step", ok);
    memcpy(a, (const uint8_t[]){0, 2, 1, 64, 0, 0, 0, ST_NOTE, 0, 99, 0, 0, 0, 100, 4}, 15);   /* (L/RRY: track 1, the one part) */
    n = request(ED_TRACK_STEP, a, 15);
    ok = n == 22u && step_ratchet(&trk.step[2]) == 4u && host_wire[n - 3] == 4;
    a[14] = 1; n = request(ED_TRACK_STEP, a, 15);
    bad += check("TRACK_STEP sets the ratchet of the track (x4, then back to x1)",
                 ok && n == 22u && step_ratchet(&trk.step[2]) == 1u && !(trk.step[2].flags & SF_RATCH));
    /* NUDGE (1.2, INFO 54 01 16): the nudge + 8 after the ratchet, both ways; a write without it keeps the step's */
    memcpy(a, (const uint8_t[]){0, 1, 60, 0, 0, 0, ST_NOTE, SF_ACCENT, 100, 0, 0, 0, 80, 1, 8 - 5}, 15);
    n = request(ED_STEP_SET, a, 15);
    ok = n == 21u && step_nudge(&TSEL->step[0]) == -5 && host_wire[n - 2] == 3 && host_wire[12] == SF_ACCENT &&
         (TSEL->step[0].flags & (SF_ACCENT | SF_SLIDE)) == SF_ACCENT;
    a[7] = SF_SLIDE; n = request(ED_STEP_SET, a, 14);
    ok &= n == 21u && step_nudge(&TSEL->step[0]) == -5 && host_wire[12] == SF_SLIDE;
    n = request(ED_STEP_SET, a, 9);
    ok &= step_nudge(&TSEL->step[0]) == -5;
    bad += check("STEP_SET with the nudge (-5): kept, replied + 8 after the ratchet; a write without it keeps it", ok);
    before = TSEL->step[0];
    a[14] = 16;
    bad += check("STEP_SET refuses a nudge byte above 15 and leaves the step",
                 !request(ED_STEP_SET, a, 15) && !memcmp(&before, &TSEL->step[0], sizeof before));
    memcpy(a, (const uint8_t[]){0, 7, 1, 64, 0, 0, 0, ST_NOTE, 0, 99, 0, 0, 0, 100, 1, 15}, 16);
    n = request(ED_TRACK_STEP, a, 16);
    bad += check("TRACK_STEP sets the nudge of the track (+7)", n == 22u && step_nudge(&trk.step[7]) == 7 &&
                 host_wire[n - 2] == 15);
    return bad;
}

/* the patch store's STORE and RESTORE when audio cannot stop: nothing changes in RAM */
static int store_no_stop(void)
{
    uint8_t a[640] = {0};
    int bad = 0;
    reset();
    host_progress = 1;
    song.playing = 1; host_progress = 0; a[0] = 0; a[1] = 0;
    bad += check("user-preset STORE does not mutate RAM when audio cannot stop",
                 request(ED_UP_STORE, a, 2) == 8u && host_wire[6] == 2 && !up_used(0));
    song.playing = 0; up_store(0, "SAVED"); song.playing = 1;
    bad += check("slot RESTORE (UP_ERASE) of a saved slot reports failure when audio cannot stop, and keeps it",
                 request(ED_UP_ERASE, a, 1) == 8u && host_wire[6] == 2 && up_used(0));
    bad += check("  a slot that holds its own sound already answers rc 0 and writes nothing (even playing)",
                 (a[0] = 1, request(ED_UP_ERASE, a, 1) == 8u) && host_wire[6] == 0 && !up_used(1));
    song.playing = 0; up_put(0, 0);
    return bad;
}

/* (L/RRY: the song protocol went with the song mode: ED_SONG_RETIRED keeps the id) */
static int malformed_saves(void)
{
    static const uint8_t name[] = {0, 'X', 0, 'Y'};
    int bad = 0;
    reset();
    bad += check("UP_STORE rejects bytes after its name terminator without saving",
                 request(ED_UP_STORE, name, sizeof name) == 8u && host_wire[6] == 1 && !up_used(0));
    return bad;
}


/* UP_PUT -> UP_GET: every value round-trips through the v4 record (a byte each), negative ones too */
static int user_preset_roundtrip(void)
{
    static uint8_t a[16 + 2u * P_COUNT + 32u + 18u];
    int16_t want[P_COUNT], got[P_COUNT];
    uint32_t k = 0, i, p, ok, n;
    int bad = 0;
    reset();
    a[k++] = 3; a[k++] = 0;                                /* slot U04, ANALOG */
    memcpy(a + k, "ROUND", 5); k += 5; a[k++] = 0;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = param_desc_of(i);
        int16_t v = d->def;
        uint32_t u;
        if (i == P_TRIM) v = 90;                              /* (0.2.19: the patch's loudness; the mixer level, P_LEVEL, is no patch's: below) */
        if (i == P_PAN) v = -20;
        if (i == P_ED_FLT) v = -40;
        if (i == P_LD_FLT) v = d->min;
        if (i == P_E1) v = d->max;
        want[i] = v; u = (uint32_t)(v + 8192);
        a[k++] = u & 127u; a[k++] = (u >> 7) & 127u;
    }
    for (i = 0; i < 16u; i++) { a[k++] = i & 1u ? 0u : (uint8_t)(48u + i); a[k++] = 0; }
    want[P_LEVEL] = (int16_t)up_def(P_LEVEL);              /* a patch holds no mixer level: the sent 112 is not stored, the record reads its stored default */
    request(ED_UP_PUT, a, k);
    bad += check("UP_PUT stores a v4 record (no flash here: kept in RAM)",
                 host_wire[6] != 1u && up_used(3) && up_rec(3)->ver == UP_VER);
    up_values(up_rec(3), got);
    for (i = 0, ok = 1; i < P_COUNT; i++) ok &= got[i] == want[i];
    bad += check("UP_PUT keeps every value (PAN -20, FLT -40, min and max)", ok);
    a[0] = 3;
    request(ED_UP_GET, a, 1);
    ok = host_wire[5] == 3 && host_wire[6] == 1 && host_wire[7] == 0 && !memcmp(host_wire + 8, "ROUND", 6);
    for (i = 0, p = 14; i < P_COUNT; i++, p += 2u)
        ok &= (int32_t)(host_wire[p] | host_wire[p + 1] << 7) - 8192 == want[i];
    for (i = 0; i < 16u; i++, p += 2u)
        ok &= host_wire[p] == (i & 1u ? 0u : 48u + i);
    bad += check("UP_GET returns the values and the pattern UP_PUT sent", ok);
    bad += check("  .. then kind 0 and (1.2) the category: none sent, ANALOG's (OTHER)",
                 host_wire[p] == 0u && host_wire[p + 1u] == CAT_OTHER && host_wire[p + 2u] == 1u && host_wire[p + 3u] == 0xF7);   /* (0.2.17: then SAVED 1) */
    {   /* 1.2 (Discussion #90): UP_PUT's category after the kind's 16 bytes; UP_LIST lists the categories after the slots */
        uint32_t k0 = k;
        a[k++] = 0;
        for (i = 0; i < 16u; i++) a[k++] = 0;
        a[k++] = CAT_PAD;
        a[0] = 3;
        request(ED_UP_PUT, a, k);
        ok = host_wire[6] != 1u && up_cat(3) == CAT_PAD;
        a[k - 1u] = CAT_N;
        request(ED_UP_PUT, a, k);
        ok &= host_wire[6] == 1u && up_cat(3) == CAT_PAD;
        a[0] = 3;
        request(ED_UP_GET, a, 1);
        ok &= host_wire[p] == 0u && host_wire[p + 1u] == CAT_PAD;
        a[0] = 2; a[1] = 2;
        n = request(ED_UP_LIST, a, 2);
        ok &= host_wire[5] == 2u && host_wire[6] == 2u && host_wire[n - 3u] == 0u && host_wire[n - 2u] == 1u && host_wire[n - 4u] == CAT_PAD;   /* (the categories, then SAVED: slot 2 own sound 0, slot 3 saved 1) */
        bad += check("UP_PUT with a category (after the kind's 16 bytes; past the last: rc 1), UP_GET and UP_LIST give it", ok);
        k = k0;
    }
    return bad;
}

/* the frames of cmd in host_wire: how many, and the args of the last (into *args) */
static uint32_t wire_frames(uint32_t cmd, const uint8_t **args)
{
    uint32_t i, k = 0;
    for (i = 0; i + 5u < host_wire_n; i++)
        if (host_wire[i] == 0xF0 && host_wire[i + 1] == ED_HDR0 && host_wire[i + 4] == cmd) {
            k++;
            if (args) *args = host_wire + i + 5;
        }
    return k;
}
/* the CHANGED frames of scope sc (0 the part, 1 global, 2 a slot): their count, *args the last one's (2026-11-22: a sound load pushes the global effect settings it changed, scope 1) */
static uint32_t wire_changed(uint32_t sc, const uint8_t **args)
{
    uint32_t i, k = 0;
    for (i = 0; i + 6u < host_wire_n; i++)
        if (host_wire[i] == 0xF0 && host_wire[i + 1] == ED_HDR0 && host_wire[i + 4] == ED_CHANGED && host_wire[i + 5] == sc) {
            k++;
            if (args) *args = host_wire + i + 5;
        }
    return k;
}
static uint32_t sync_pass(void);
/* after a load: the next passes push only the global effect settings it changed (scope 1), then nothing */
static int preset_drained(void)
{
    uint32_t k;
    for (k = 0; k < 16u; k++)
        if (sync_pass() && (wire_changed(0u, 0) || wire_changed(2u, 0) || wire_frames(ED_RELOAD, 0)))
            return 0;
    return !sync_pass();
}
static uint32_t sync_pass(void)                          /* one main-loop pass of the pushes */
{
    host_wire_n = 0;
    fm1_ms += 30u;
    ed_sync();
    host_drain();
    return host_wire_n;
}

/* #65: WATCH while watching keeps what is not pushed yet; the editor's own sound load is not echoed as RELOAD */
static int live_sync(void)
{
    int bad = 0;
    uint8_t a[4] = {1, 0, 0, 0};
    const uint8_t *x = 0;
    reset();
    usb.resets = 0;
    request(ED_WATCH, a, 1);
    bad += check("WATCH 1 starts watching", host_wire[5] == 1 && ed_w.on && !sync_pass());
    TSEL->p[P_LEVEL] = 77;                               /* a device change, not pushed yet */
    request(ED_WATCH, a, 1);
    bad += check("WATCH 1 while watching keeps a pending change: CHANGED still goes out",
                 sync_pass() && wire_frames(ED_CHANGED, &x) == 1u && x[1] == P_LEVEL && ed_rv(x + 2) == 77);
    TSEL->p[P_LEVEL] = 66;
    a[0] = 0; request(ED_WATCH, a, 1);
    a[0] = 1; request(ED_WATCH, a, 1);
    bad += check("WATCH 0 then WATCH 1 starts from the values as they are (no push)", !sync_pass());
    TSEL->p[P_LEVEL] = 55;                               /* (L/RRY: one part: no other part's value to change) */
    a[0] = 3; request(ED_WATCH, a, 1);
    sync_pass();
    bad += check("WATCH 3 while watching: CHANGED kept, TRACK_CHANGED from the mix as it is",
                 host_wire_n && wire_frames(ED_CHANGED, 0) == 1u && !wire_frames(ED_TRACK_CHANGED, 0));
    usb.resets++;
    TSEL->p[P_LEVEL] = 44;
    request(ED_WATCH, a, 1);
    bad += check("WATCH after a USB reset starts over", !sync_pass());

    /* PRESET */
    TSEL->p[P_PAN] = -20;                                /* pending; a sound load keeps P_PAN and (0.2.19) the mixer P_LEVEL: it sets the trim, P_TRIM */
    a[0] = 0; a[1] = 2;
    request(ED_PRESET, a, 2);
    sync_pass();
    bad += check("the editor's own PRESET: no RELOAD, no CHANGED for the part's values it loaded, a pending CHANGED stays (2026-11-22: the effect settings it changed, globals, are pushed)",
                 TSEL->preset == 2 && !wire_frames(ED_RELOAD, 0) && wire_changed(0u, &x) == 1u && !wire_changed(2u, 0) &&
                 x[1] == P_PAN && preset_drained());
    sync_reload = 1;                                     /* a load on the device, not pushed yet */
    a[0] = 0; a[1] = 1;
    request(ED_PRESET, a, 2);
    sync_pass();
    bad += check("a RELOAD due before the editor's PRESET still goes out", wire_frames(ED_RELOAD, 0) == 1u);
    a[0] = 0; request(ED_WATCH, a, 1);
    sync_reload = 0;
    a[0] = 0; a[1] = 3;
    request(ED_PRESET, a, 2);
    a[0] = 1; request(ED_WATCH, a, 1);
    bad += check("not watching: PRESET as before, WATCH then starts from it", !sync_pass() && TSEL->preset == 3);
    return bad;
}

/* #64: SysEx through the USB packet path (ep1_take) at full speed: a 256-byte BACKUP_PUT piece (293 pack7 bytes, 101
 * event packets, 7 USB packets) arrives whole; one request at a time always works, a frame sent before the reply
 * to the one before is dropped whole (no reply; never a partial frame) */
static uint32_t usb_frame(const uint8_t *f, uint32_t n, uint8_t *usbp)   /* F0..F7 -> USB-MIDI event packets */
{
    uint32_t i = 0, o = 0;
    while (i < n) {
        uint32_t k = n - i >= 3u ? 3u : n - i, cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;
        usbp[o++] = (uint8_t)cin;
        usbp[o++] = f[i];
        usbp[o++] = k > 1u ? f[i + 1] : 0;
        usbp[o++] = k > 2u ? f[i + 2] : 0;
        i += k;
    }
    return o;
}
static uint32_t usb_feed(const uint8_t *p, uint32_t n)   /* whole 64-byte USB packets, as the host sends them */
{
    uint32_t o, refused = 0;
    for (o = 0; o < n; o += 64u)
        while (!ep1_take(p + o, n - o > 64u ? 64u : n - o))
            refused++;                                  /* NAK: the host sends it again */
    return refused;
}
static uint32_t put_frame(uint8_t *f, uint32_t op, uint32_t off, uint32_t count)
{
    static const uint8_t zero[256];
    uint32_t n = 0, i;
    f[n++] = 0xF0; f[n++] = ED_HDR0; f[n++] = ED_HDR1; f[n++] = ED_HDR2; f[n++] = ED_BACKUP_PUT;
    f[n++] = (uint8_t)op; f[n++] = 0;                  /* (object 0, the project: L/RRY has no object 2) */
    if (op == 0u) {
        for (i = 0; i < 5u; i++) f[n++] = (uint8_t)((sizeof(project_store_t) >> (7u * i)) & (i == 4u ? 15u : 127u));
        for (i = 0; i < 5u; i++) f[n++] = 0;
    } else if (op == 1u) {
        for (i = 0; i < 5u; i++) f[n++] = (uint8_t)((off >> (7u * i)) & (i == 4u ? 15u : 127u));
        n += pack7(zero, count, f + n);
    }
    f[n++] = 0xF7;
    return n;
}
static int usb_burst(void)
{
    static uint8_t f[700], u[1000], u2[2000];
    uint32_t off, n, k, ok = 1, max = 0;
    const uint8_t *x = 0;
    int bad = 0;
    reset();
    usb.rx_pend = 0;
    n = put_frame(f, 0, 0, 0);
    usb_feed(u, usb_frame(f, n, u)); host_wire_n = 0; ed_service(); host_drain();
    bad += check("BACKUP_PUT begin through ep1_take", wire_frames(ED_BACKUP_PUT, &x) == 1u && !x[2]);
    for (off = 0; off < sizeof(project_store_t); off += 256u) {
        uint32_t c = sizeof(project_store_t) - off > 256u ? 256u : sizeof(project_store_t) - off;
        n = put_frame(f, 1, off, c);
        if (n > max) max = n;
        k = usb_frame(f, n, u);
        usb_feed(u, k);
        host_wire_n = 0; ed_service(); host_drain();
        ok &= wire_frames(ED_BACKUP_PUT, &x) == 1u && !x[2] && sx_ready == 0;
    }
    bad += check("256-byte pieces in 64-byte USB packets at full speed: every piece taken (rc 0)",
                 ok && ed_bk_pos == sizeof(project_store_t) && max == 4u + 1u + 7u + 293u + 1u && max <= sizeof sx_frame);
    n = put_frame(f, 3, 0, 0);
    usb_feed(u, usb_frame(f, n, u)); host_wire_n = 0; ed_service(); host_drain();
    bad += check("abort through ep1_take", wire_frames(ED_BACKUP_PUT, &x) == 1u && !x[2] && !ed_bk_put);

    /* two frames back to back, before the reply: the second is dropped whole, the first answered intact */
    n = put_frame(f, 0, 0, 0);
    usb_feed(u, usb_frame(f, n, u)); host_wire_n = 0; ed_service(); host_drain();
    k = usb_frame(f, put_frame(f, 1, 0, 256), u2);
    k += usb_frame(f, put_frame(f, 1, 256, 256), u2 + k);
    usb_feed(u2, k);
    host_wire_n = 0; ed_service(); ed_service(); host_drain();
    bad += check("pipelined: the first piece is taken, the second (sent before its reply) dropped whole",
                 wire_frames(ED_BACKUP_PUT, &x) == 1u && !x[2] && ed_bk_pos == 256u && !sx_ready);
    n = put_frame(f, 1, 512, 256);
    usb_feed(u, usb_frame(f, n, u)); host_wire_n = 0; ed_service(); host_drain();
    bad += check("... so the next piece is refused (rc 1, offset), as a host that waits never sees",
                 wire_frames(ED_BACKUP_PUT, &x) == 1u && x[2] == 1u && ed_bk_pos == 256u);
    request(ED_BACKUP_PUT, (const uint8_t[]){3, 2}, 2);
    return bad;
}

/* ---- MENU_DESC / MENU_SET (72, 73): the menu's settings over the editor ---- */
typedef struct { uint32_t index, id, kind, nnames, tab, rest; int32_t value, min, max; char name[32], names[20][32], tabname[32], unit[16]; } menu_item_t;   /* (SETTINGS: names up to PV_LEN, FOLLOWS PATCH 13) */
static uint32_t menu_desc(uint32_t index, menu_item_t *it)   /* the reply's payload length; it parsed */
{
    uint8_t a[1] = {(uint8_t)index};
    uint32_t n = request(ED_MENU_DESC, a, 1), p = 14, k;
    memset(it, 0, sizeof *it);
    if (n < 8u || host_wire[4] != ED_MENU_DESC || host_wire[n - 1] != 0xF7) return 0;
    it->index = host_wire[5]; it->id = host_wire[6];
    if (n < 15u) return n - 6u;
    it->kind = host_wire[7];
    it->value = ed_rv(host_wire + 8); it->min = ed_rv(host_wire + 10); it->max = ed_rv(host_wire + 12);
    for (k = 0; p < n - 1u && host_wire[p] && k < 31u; ) it->name[k++] = (char)host_wire[p++];
    p++;
    if (it->kind == 1u || it->kind == 2u) {                 /* (a number, 0.2.22: or a number in tenths: its unit, then the tab) */
        for (k = 0; p < n - 1u && host_wire[p] && k < 15u; ) it->unit[k++] = (char)host_wire[p++];
        p++;
    }
    while (it->kind == 0u && p < n - 1u && it->nnames < 20u && (int32_t)it->nnames < it->max - it->min + 1) {   /* (kind 0: max - min + 1) */
        for (k = 0; p < n - 1u && host_wire[p] && k < 31u; ) it->names[it->nnames][k++] = (char)host_wire[p++];
        p++; it->nnames++;
    }
    it->tab = 127;                                          /* 1.0.5: then the row's tab, index and name */
    if (p < n - 1u) {
        it->tab = host_wire[p++];
        for (k = 0; p < n - 1u && host_wire[p] && k < 31u; ) it->tabname[k++] = (char)host_wire[p++];
        p++;
    }
    it->rest = p < n - 1u ? n - 1u - p : 0u;                /* (bytes left over: none) */
    return n - 6u;
}
static uint32_t menu_set(uint32_t id, int32_t v)            /* -> rc; host_wire[6], [7..8]: id, value */
{
    uint8_t a[3] = {(uint8_t)id, (uint8_t)((v + 8192) & 127), (uint8_t)(((v + 8192) >> 7) & 127)};
    uint32_t n = request(ED_MENU_SET, a, 3);
    return n == 10u && host_wire[4] == ED_MENU_SET ? host_wire[5] : 99u;
}
static int menu_protocol(void)
{
    /* L/RRY 0.2.14: the new names (ANIMATION, BUTTON HOLD, OUTPUT EQ, STEP KEYS WRITE / ADD), SCALE LEDS in
     * DISPLAY, SCOPE (18) and OVERVIEW (23) retired, HOME OPENS without OVERVIEW; a fresh unit's defaults: KNOB ACCEL ON, USB SERIAL OFF,
     * CLICK REC (settings_persist.c settings_defaults, as persist_boot runs it on a unit with no settings) */
/* (owner 2026-11-16): the unit's SETTINGS order, PLAYING RECORDING MORPH MODULES MIDI SYSTEM, then the GLOBAL tab's MASTER rows;
 * new ids 55 CHANNEL, 57 MIDI IN, 59 .. 61 MORPH SMART, ARP, PITCH */
#define MDN (25u + LRRY_CDC)
    static const char *const WANT[MDN][2] = {
        {"TUNE", 0},
        {"CLICK", "OFF,REC,ON"}, {"CLICK LEVEL", "LOW,MID,HIGH"}, {"COUNT-IN", "OFF,1 BAR,2 BARS"}, {"STEP KEYS", "WRITE,ADD"}, {"STEP PREVIEW", "OFF,ON"},
        {"MORPH SMART", "OFF,ON"}, {"MORPH ARP", "OFF,ON"}, {"MORPH PITCH", "OFF,ON"},
        {"ARP", "OFF,FOLLOWS PATCH,KEEPS RUNNING"}, {"SEQ", "OFF,FOLLOWS PATCH,KEEPS RUNNING"}, {"EFFECTS", "OFF,PATCH,GLOBAL"},
        {"CHANNEL", "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16"}, {"MIDI IN", "OWN CHANNEL,ANY CHANNEL"},
        {"COLOR", 0}, {"LEDS", "OFF,LOW,MEDIUM,MAX"}, {"SCALE LEDS", "AUTO,OFF"}, {"ANIMATION", "ON,OFF,IDLE"}, {"SCREEN OFF", "NEVER,5 MIN,15 MIN,30 MIN,60 MIN"},
        {"KNOB ACCEL", "OFF,ON"}, {"BUTTON HOLD", "0.3 s,0.4 s,0.5 s,0.6 s"}, {"RESTORE LAST", "ON,OFF"},
#if LRRY_CDC
        {"USB SERIAL", "ON,OFF"},
#endif
        {"BASS MONO", "OFF,40Hz,50Hz,63Hz,80Hz,100Hz,125Hz,160Hz,200Hz,250Hz,315Hz,400Hz"}, {"WIDTH", 0}, {"HISS", "OFF,ON"}};   /* (HISS: the chorus's, 2026-11-23) */
    static const uint8_t ID[MDN] = {22, 12, 13, 14, 20, 19, 59, 60, 61, 28, 29, 30, 55, 57, 0, 4, 16, 3, 17, 6, 5, 15,
#if LRRY_CDC
                                    11,
#endif
                                    33, 42, 64};
    static const int32_t DEF[MDN] = {4400, 1, 1, 0, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0, -1, 2, 0, 0, 0, 1, 1, 0,
#if LRRY_CDC
                                     1,
#endif
                                     8, 100, 1};   /* (a fresh unit: HISS ON, CLICK REC, SMART ON, the MODULES ON, channel 1, OWN CHANNEL, COLOR the default palette, KNOB ACCEL ON, USB SERIAL OFF) */
    static const uint8_t TAB[MDN] = {0, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5,
#if LRRY_CDC
                                     5,
#endif
                                     8, 8, 8};
    static const char *const TABN[9] = {"PLAYING", "RECORDING", "MORPH", "MODULES", "MIDI", "SYSTEM", "", "", "MASTER"};   /* (MASTER: the GLO > MASTER page, tab 8 on the wire; 6 and 7 are unused) */
    int bad = 0, ok = 1;
    uint32_t i, k, n;
    menu_item_t it;
    char joined[400];
    const char *json = getenv("MENU_JSON");
    FILE *jf = json ? fopen(json, "w") : 0;
    reset();
    settings_defaults(favorites.snd[15]);          /* (a new unit: persist_boot with no settings) */
    song.ms[0] = GP[G_WD].def; song.bm = GP[G_BM].def;   /* (2026-11-27: with EFFECTS PATCH, the default, WIDTH and BASS MONO are the loaded patch's: a new unit's first patch with its */
    ms_glob = 0xFFu, ms_last = 0xFFFFFFFFu, ms_sync();   /*  defaults; the unit's own copy is GLOBAL's only. Was: the first look read the settings bytes' defaults) */
    if (jf) fprintf(jf, "[");
    for (i = 0; i < MDN; i++) {
        n = menu_desc(i, &it);
        joined[0] = 0;
        for (k = 0; k < it.nnames; k++) { if (k) strcat(joined, ","); strcat(joined, it.names[k]); }
        ok &= ID[i] == 42u ? n > 10u && it.index == i && it.id == ID[i] && it.kind == 1 && it.min == 0 && it.max == 200 &&
                             !it.nnames && !strcmp(it.unit, "%") && !strcmp(it.name, WANT[i][0])   /* (WIDTH 0..200 %) */
              : ID[i] == 22u ? n > 10u && it.index == i && it.id == ID[i] && it.kind == 2 && it.min == 4153 && it.max == 4662 &&
                             !it.nnames && !strcmp(it.unit, "Hz") && !strcmp(it.name, "TUNE")     /* (a number in tenths: A4 in 0.1 Hz, 415.3 .. 466.2) */
                           : n > 10u && it.index == i && it.id == ID[i] && it.kind == 0 && it.min == 0 && !it.unit[0] &&
                             it.max + 1 == (int32_t)it.nnames && !strcmp(it.name, WANT[i][0]) &&
                             (WANT[i][1] ? !strcmp(joined, WANT[i][1]) : it.nnames == NPALETTES);
        ok &= it.value == (ID[i] == 0u ? (int32_t)settings.palette : DEF[i]) &&
              it.tab == TAB[i] && !strcmp(it.tabname, TABN[TAB[i]]) && !it.rest;
        if (ID[i] == 0u)
            for (k = 0; k < NPALETTES; k++) ok &= !strcmp(it.names[k], UI_PALETTES[k].name);
        if (!ok) { printf("  MENU_DESC %u: %s [%s] value %d max %d tab %u %s\n", i, it.name, joined, it.value, it.max, it.tab, it.tabname); break; }
        if (jf) {
            fprintf(jf, "%s\n {\"id\":%u,\"kind\":%u,\"min\":%d,\"max\":%d,\"value\":%d,\"name\":\"%s\",\"names\":[", i ? "," : "",
                    it.id, it.kind, it.min, it.max, it.value, it.name);
            for (k = 0; k < it.nnames; k++) fprintf(jf, "%s\"%s\"", k ? "," : "", it.names[k]);
            fprintf(jf, "],\"unit\":\"%s\",\"tab\":%u,\"tabName\":\"%s\"}", it.unit, it.tab, it.tabname);
        }
    }
    if (jf) { fprintf(jf, "]\n"); fclose(jf); }
    bad += check("MENU_DESC: the items in SETTINGS' order (PLAYING RECORDING MORPH MODULES MIDI SYSTEM, then MASTER), ids, names, values, defaults; TUNE a number in tenths 4153..4662 Hz/10", ok);
    bad += check("MENU_DESC (1.0.5): after the names (TUNE: the unit) each item's tab, index and name", ok);
    {   /* an older editor reads the names and stops: the tab is past them, nothing it reads moved */
        uint32_t m, p = 14, q, l = 0;
        while (l < MDN && ID[l] != 4u) l++;                /* (LEDS, a SYSTEM row) */
        m = menu_desc(l, &it);
        for (q = 0; q < 1u + it.nnames; q++) { while (host_wire[p]) p++; p++; }   /* name, the names */
        ok = m > 10u && host_wire[p] == MTAB_SYSTEM && !strcmp((const char *)host_wire + p + 1, "SYSTEM") &&
             p + 1u + 7u == m + 6u - 1u;
        bad += check("MENU_DESC: the tab comes after every byte of the 1.0.4 reply (older editors ignore it)", ok);
    }
    ok = 1;
    for (i = 0; i < MDN; i++) {
        menu_desc(i, &it);
        ok &= strcmp(it.name, "CALIBRATION") && strcmp(it.name, "BUTTON MAP") && strcmp(it.name, "ABOUT") && strcmp(it.name, "TEST") &&
              strcmp(it.name, "GUIDE") && strcmp(it.name, "ERASE DATA") && strcmp(it.name, "SCOPE") && strcmp(it.name, "OVERVIEW");
    }
    n = menu_desc(MDN, &it);
    ok &= n == 2u && it.index == MDN && it.id == 127;
    n = menu_desc(127, &it);
    bad += check("MENU_DESC: no BUTTON MAP / TEST / GUIDE / ABOUT / ERASE DATA, no SCOPE / OVERVIEW; an index past the list answers index, 127 (no item)",
                 ok && n == 2u && it.index == 127 && it.id == 127);
    {
        uint8_t a[3] = {0, 0, 0};
        ok = request(ED_MENU_DESC, a, 0) == 0 && request(ED_MENU_DESC, a, 2) == 0 && request(ED_MENU_SET, a, 2) == 0 &&
             request(ED_MENU_SET, a, 1) == 0;
        bad += check("MENU_DESC / MENU_SET with the wrong length: no reply", ok);
    }

    /* MENU_SET: each setting, applied as the menu applies it; RAM only here (no flash: rc 3). A new unit (0.2.14's defaults: ui_prefs
     * ACCEL | SERIAL OFF = 0x44, ui_prefs2 the flag 0x80, CLICK REC) */
    reset();
    settings_defaults(favorites.snd[15]);
    ui.force = 0;
    ok = ui_prefs == 0x44u && ui_prefs2 == 0x80u && ui_rec_prefs == 1u;
    ok &= menu_set(0, 2) == 3 && host_wire[6] == 0 && ed_rv(host_wire + 7) == 2 && settings.palette == 2u &&
         T_BG == UI_PALETTES[2].bg && ui.force;
    ok &= menu_set(1, 1) == 1 && menu_set(2, 1) == 1 && menu_set(24, 1) == 1 && ui_prefs == 0x44u && ui_prefs2 == 0x80u;   /* (STYLE 1, LARGE 2, HELP 24: retired in L/RRY 0.2.2, unknown ids: rc 1, nothing set) */
    ok &= menu_set(3, 1) == 3 && (ui_prefs & PREF_ANIM_OFF);
    ok &= menu_set(4, 0) == 3 && settings_leds == LEDS_OFF && menu_set(4, 1) == 3 && settings_leds == LEDS_DIM_LO;
    ok &= menu_set(5, 3) == 3 && settings_hold == 3u;
    ok &= menu_set(6, 1) == 3 && (ui_prefs & PREF_ACCEL);
    ok &= menu_set(7, 1) == 1 && !(ui_prefs & 1u);   /* (FX LATCH, id 7: retired in L/RRY 0.2.2, an unknown id: rc 1, its bit stays clear) */
    ok &= menu_set(8, 1) == 1 && !(ui_prefs & 16u);   /* (BPM LOCK, id 8: retired, an unknown id: rc 1) */
    ok &= menu_set(9, 2) == 1 && host_wire[6] == 9;   /* (OUTPUT EQ, id 9: retired in L/RRY 0.2.19, an unknown id: rc 1) */
    ok &= menu_set(10, 1) == 1 && host_wire[6] == 10 && !(ui_prefs & 8u);   /* (USB LEVEL, id 10: retired in L/RRY 0.2.25, an unknown id: rc 1; the bit stays clear) */
    ok &= menu_set(12, 1) == 3 && click_mode == CLICK_REC && menu_set(12, 2) == 3 && click_mode == CLICK_ON;
    ok &= menu_set(13, 0) == 3 && click_lvl == 0u;
    ok &= menu_set(14, 2) == 3 && cin_bars == 2u;
    ok &= menu_set(15, 1) == 3 && (ui_prefs & PREF_RESTORE_OFF);
    ok &= menu_set(16, 1) == 3 && (ui_rec_prefs & 0x80u) && click_mode == CLICK_ON && cin_bars == 2u;   /* (its own bit) */
    ok &= menu_set(17, 0) == 3 && scr_get() == 0u && menu_set(17, 9) == 3 && scr_get() == 4u &&   /* (clamped) */
          menu_set(17, 2) == 3 && scr_get() == 2u && ui_scr == 1u;
    ok &= menu_set(18, 1) == 1 && ui_prefs2 == 0x80u && !scope_mix;                              /* (SCOPE, id 18: retired in L/RRY 0.2.14, an unknown id: rc 1) */
    ok &= menu_set(19, 1) == 3 && ui_prefs2 == 0x82u && menu_set(20, 1) == 3 && ui_prefs2 == 0x86u;   /* (1.2: their own byte) */
    ok &= menu_set(21, 1) == 1 && song.g[G_ROUTE] == 0 &&       /* (MIDI IN, id 21: retired, an unknown id) */  menu_set(22, 4387) == 0 && song.g[G_TUNE] == 4387;   /* (1.2: the
                                                         * project's, rc 0: in the music, no settings record) */
    ok &= menu_set(23, 1) == 1 && favorites.snd[15][26] == 0u && ui_prefs2 == 0x86u && ui_scr == 1u;   /* (OVERVIEW, id 23: retired in L/RRY 0.2.14, an unknown id: rc 1) */
    /* (ui_idle: bits 1..5 are the MODULES (bit 5 was PERF LEAVE); bit 6 belongs to another setting, set on a new L/RRY: the checks look at bits 1..5) */
    ok &= menu_set(25, 1) == 1 && menu_set(26, 1) == 1 && menu_set(27, 1) == 1 && ui_prefs2 == 0x86u;   /* (HOME OPENS, CPU METER: retired in L/RRY, unknown ids: rc 1, nothing set) */
    ok &= (ui_idle & 0x3Eu) == 0u && menu_set(28, 0) == 3 && ed_rv(host_wire + 7) == 0 && (ui_idle & 0x3Eu) == 2u && mods_off == MODS_ARP &&   /* (0.2.14 MODULES: ARP OFF, bit 1 of [15][10]; */
          menu_set(29, 0) == 3 && menu_set(30, 0) == 3 && (ui_idle & 0x3Eu) == 14u && mods_off == (MODS_ARP | MODS_SEQ | MODS_SENDS) &&   /* SEQ, SENDS bits 2..3; */
          menu_set(31, 0) == 1 &&                                                                     /* (PART FX, id 31: gone with the part effects, an unknown id) */
          menu_set(30, 9) == 3 && ed_rv(host_wire + 7) == 2 && (ui_idle & 0x3Eu) == 0x16u &&   /* (2026-11-22 EFFECTS: 0 OFF, 1 PATCH, 2 GLOBAL) clamped to GLOBAL: SENDS clear, the GLOBAL bit (MODS_FXGLOB, bit 4) set; */
          menu_set(30, 1) == 3 && ed_rv(host_wire + 7) == 1 && (ui_idle & 0x3Eu) == 6u &&   /* PATCH: both clear */
          ui_prefs2 == 0x86u;                                                                         /* .. nothing else moved) */
    ok &= menu_set(32, 1) == 1 && (ui_idle & 0x3Eu) == 6u && mods_off == (MODS_ARP | MODS_SEQ);              /* (PERF LEAVE, id 32: retired with PERFORM, an unknown id) */
    {   /* (2026-11-27) EFFECTS PATCH (the default): BASS MONO is the patch's, the audio side at once and no byte of the settings written; EFFECTS GLOBAL: the unit's,
         * the settings byte [15][21] = setting + 1 (0.2.24), as before */
        uint8_t was[4];
        memcpy(was, ui_ms_set, 4);
        ok &= menu_set(33, 5) == 3 && song.bm == 5 && bm_sel == 5u && !memcmp(was, ui_ms_set, 4);
        menu_set(30, 2);
        ms_sync();
    }
    ok &= menu_set(33, 5) == 3 && ed_rv(host_wire + 7) == 5 && song.bm == 5 && bm_sel == 5u && ui_ms_set[0] == MS_TAG && ui_ms_set[3] == 6u && ui_prefs2 == 0x86u && (ui_idle & 0x3Eu) == 0x16u &&   /* (0.2.24 BASS MONO 100 Hz: GLOBAL's unit setting, the settings byte [15][21] = 6, rc 3 = saved; the audio side at once) */
          menu_set(33, 99) == 3 && ed_rv(host_wire + 7) == (int32_t)BM_N && menu_set(33, 0) == 3 && ed_rv(host_wire + 7) == 0 && song.bm == 0 && ui_ms_set[3] == 1u;
    menu_set(33, 5);
    ok &= menu_set(34, -10) == 1 && menu_set(35, 5) == 1 && menu_set(36, 7) == 1 && menu_set(37, 9) == 1 &&   /* (COMP THRESH .. RELEASE, ids 34..37: the COMPRESSOR is removed (core.h LRRY_COMP 0): unknown ids) */
          ui_prefs2 == 0x86u && (ui_idle & 0x3Eu) == 6u && song.bm == 5;
    {   /* ids 38..41 (the removed sidechain's MIDI setup): unused, answered as any unknown id; the settings bytes [15][14..17] stay untouched */
        ok = menu_set(38, 5) == 1 && host_wire[6] == 38 && menu_set(39, 0) == 1 && host_wire[6] == 39 &&
             menu_set(40, 9) == 1 && host_wire[6] == 40 && menu_set(41, 127) == 1 && host_wire[6] == 41 &&
             !favorites.snd[15][14] && !favorites.snd[15][15] && !favorites.snd[15][16] && !favorites.snd[15][17];
        bad += check("MENU_SET 38..41 (the removed sidechain setup): unknown ids, nothing stored", ok);
    }
    {   /* 0.2.23 WIDTH: id 42, a device setting in the settings bytes [15][18..21] (wd_sel: the audio side's copy) */
        ok = menu_set(42, 150) == 3 && ed_rv(host_wire + 7) == 150 && song.ms[0] == 150 && wd_sel == 150u && ui_ms_set[0] == MS_TAG && ui_ms_set[1] == 150u &&
             menu_set(42, 999) == 3 && ed_rv(host_wire + 7) == 200 && menu_set(42, -5) == 3 && ed_rv(host_wire + 7) == 0 && wd_sel == 0u &&
             menu_set(43, 64) == 1 && host_wire[6] == 43 && ui_ms_set[2] == 0u &&   /* (0.2.25: the saturator's DRIVE, id 43, is gone: an unknown id) */
             song.bm == 5;
        bad += check("MENU_SET 42 (WIDTH): set, clamped (0..200 %), applied to the audio side and stored in the settings bytes (tag, WIDTH); 43 (the removed DRIVE) is an unknown id", ok);
        menu_set(42, 100);
        bad += check("  .. the default again: WIDTH 100 % (the stage off)", wd_sel == 100u);
        {   /* (2026-11-27) back to EFFECTS PATCH: a WIDTH set sounds at once and writes nothing (the patch holds it) */
            uint8_t was[4];
            menu_set(30, 1);
            ms_sync();
            memcpy(was, ui_ms_set, 4);
            ok = menu_set(42, 130) == 3 && song.ms[0] == 130 && wd_sel == 130u && !memcmp(was, ui_ms_set, 4);
            bad += check("  .. EFFECTS PATCH: WIDTH and BASS MONO sound at once and are the patch's: no byte of the unit's settings written (no flash wear on patch loads)", ok);
            menu_set(42, 100);
        }
    }
    {   /* the new SETTINGS ids: 55 CHANNEL (0..15, the setting, midi_pch at once), 57 MIDI IN (the project's G_ROUTE), 59 .. 61 MORPH SMART, ARP, PITCH (morph.cfg) */
        int ok2 = menu_set(55, 4) == 3 && ed_rv(host_wire + 7) == 4 && midi_ch_get() == 4u && midi_pch == 4u &&
                  menu_set(55, 99) == 3 && ed_rv(host_wire + 7) == 15 && menu_set(55, 0) == 3 && midi_ch_get() == 0u;
        ok2 &= menu_set(57, 1) == 0 && song.g[G_ROUTE] == 1 && menu_set(57, 0) == 0 && song.g[G_ROUTE] == 0;   /* (the music's: rc 0, no settings record) */
        ok2 &= menu_set(59, 0) == 0 && (morph.cfg & MC_WILD) && menu_set(59, 1) == 0 && !(morph.cfg & MC_WILD) &&
               menu_set(60, 1) == 0 && (morph.cfg & MC_ARP) && menu_set(60, 0) == 0 && !(morph.cfg & MC_ARP) &&
               menu_set(61, 1) == 0 && (morph.cfg & MC_PIT) && menu_set(61, 0) == 0 && !(morph.cfg & MC_PIT);
        bad += check("MENU_SET: 55 CHANNEL (clamped 1..16), 57 MIDI IN, 59 .. 61 MORPH SMART, ARP, PITCH set as SETTINGS does", ok2);
    }
    for (i = 0; i < 29u; i++) {                         /* MENU_DESC reads them back (by id: the list is in SETTINGS' order; retired ids skipped) */
        static const uint8_t RID[29] = {0, 3, 4, 5, 6, 11, 12, 13, 14, 15, 16, 17, 19, 20, 22, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 42};
        static const int32_t SET[29] = {2, 1, 1, 3, 1, 1, 2, 0, 2, 1, 1, 2, 1, 1, 4387, 1, 1, 1, 0, 0, 1, 1, 1, 5, -10, 5, 7, 9, 100};   /* (0.2.25: HOME OPENS MODE, 1: MIXER is gone) */
        uint32_t l = 0;
        while (l < MDN && ID[l] != RID[i]) l++;
        if (l == MDN) continue;
        menu_desc(l, &it);
        ok &= it.value == SET[i];
    }
    bad += check("MENU_SET: every setting applied as the menu does (palette, CLICK, COUNT-IN at once, RESTORE LAST, SCALE LEDS, SCREEN OFF, STEP PREVIEW, STEP KEYS, MODULES, BASS MONO; the retired ids refused), read back", ok);
    ok = menu_set(3, 0) == 3 && !(ui_prefs & PREF_ANIM_OFF) && (ui_prefs & PREF_ACCEL) &&
         menu_set(19, 0) == 3 && !(ui_prefs2 & 0x02u) && ui_prefs2 == 0x84u;   /* (STEP PREVIEW back to OFF: its bit clears, the others stay) */
    bad += check("MENU_SET: a flag back to its default leaves the other flags", ok);

    /* clamping: the reply carries the device's value */
    ok = menu_set(0, 50) == 3 && ed_rv(host_wire + 7) == (int32_t)NPALETTES - 1 && settings.palette == NPALETTES - 1u;
    ok &= menu_set(0, -5) == 3 && ed_rv(host_wire + 7) == 0 && settings.palette == 0u;
    ok &= menu_set(4, 99) == 3 && ed_rv(host_wire + 7) == 3 && settings_leds == LEDS_INV;
    ok &= menu_set(5, 8191) == 3 && ed_rv(host_wire + 7) == 3 && settings_hold == 3u;
    ok &= menu_set(6, 7) == 3 && ed_rv(host_wire + 7) == 1 && (ui_prefs & PREF_ACCEL);
    ok &= menu_set(14, 9) == 3 && ed_rv(host_wire + 7) == 2 && cin_bars == 2u;
    ok &= menu_set(12, -1) == 3 && ed_rv(host_wire + 7) == 0 && click_mode == CLICK_OFF;
    ok &= menu_set(25, 99) == 1;                         /* (HOME OPENS: retired, an unknown id whatever the value) */
    ok &= menu_set(22, -99) == 0 && ed_rv(host_wire + 7) == 4153 && song.g[G_TUNE] == 4153;
    ok &= menu_set(22, 4663) == 0 && ed_rv(host_wire + 7) == 4662 && song.g[G_TUNE] == 4662;
    ok &= menu_set(22, 8000) == 0 && ed_rv(host_wire + 7) == 4662 && song.g[G_TUNE] == 4662;
    ok &= menu_set(22, 4400) == 0 && ed_rv(host_wire + 7) == 4400 && song.g[G_TUNE] == 4400;
    song.g[G_TUNE] = -5;                                 /* (an older project's cents, or a stray value: MENU_DESC reads 440.0) */
    { menu_item_t t; uint32_t q; for (q = 0; q < MDN; q++) { menu_desc(q, &t); if (t.id == 22u) break; } ok &= t.id == 22u && t.value == 4400; }
    song.g[G_TUNE] = 4400;
    bad += check("MENU_SET: out-of-range values clamped, the reply says the value the device took (TUNE 4153..4662 = 415.3 .. 466.2 Hz; an out-of-range stored value reads 440.0)", ok);

    /* an id nobody has */
    {
        static uint8_t fav0[sizeof favorites], set0[sizeof settings];
        uint8_t hold0 = settings_hold, leds0 = settings_leds;
        memcpy(fav0, &favorites, sizeof favorites); memcpy(set0, &settings, sizeof settings);
        ok = menu_set(44, 1) == 1 && host_wire[6] == 44 && ed_rv(host_wire + 7) == 1;   /* (0.2.23: 42, 43 WIDTH, DRIVE; 0.2.14: 28..31 are MODULES', 32 PERF LEAVE, 0.2.19: 33 BASS MONO, 0.2.21: 34..37 COMP, 0.2.22: 38..41 SIDECHAIN) */
        ok &= menu_set(126, -3) == 1 && host_wire[6] == 126 && ed_rv(host_wire + 7) == -3;
        ok &= menu_set(127, 0) == 1 && host_wire[6] == 127;
        ok &= !memcmp(fav0, &favorites, sizeof favorites) && !memcmp(set0, &settings, sizeof settings) &&
              hold0 == settings_hold && leds0 == settings_leds;
        bad += check("MENU_SET: an unknown id answers rc 1, id and value echoed, nothing changed", ok);
    }

    /* the MENU page shown: the editor's change redraws it */
    ui.menu = 1; ui.force = 0;
    menu_set(6, 0);
    bad += check("MENU_SET while the MENU page is shown: the page redraws (ui.force)", ui.force && ui.menu == 1);
    ui.menu = 0;

#if LRRY_CDC
    /* USB SERIAL: the reply first, the re-enumeration 200 ms later (usb_serial_apply, called every frame). (usb.up
     * stays 0 here: the host has no USB registers; usb.config 0 = the device off the bus, enumerated afresh) */
    {
        uint32_t t0;
        reset();
        usb_cdc_on = 1;
        usb_serial_apply();
        ok = usb_cdc_on && usb.config;
        ok &= menu_set(11, 1) == 3 && host_wire[6] == 11 && ed_rv(host_wire + 7) == 1 && (ui_prefs & PREF_SERIAL_OFF);
        t0 = fm1_ms;
        usb_serial_apply();
        ok &= usb_cdc_on && usb.config;                 /* the reply has left; USB as it was */
        fm1_ms = t0 + 150u; usb_serial_apply();
        ok &= usb_cdc_on && usb.config;
        fm1_ms = t0 + 201u; usb_serial_apply();
        ok &= !usb_cdc_on && !usb.config;               /* off the bus: usb_retry attaches again without the console */
        bad += check("MENU_SET USB SERIAL OFF: reply first, applied ~200 ms later (the device re-enumerates)", ok);
        usb.config = 1;
        ok = menu_set(11, 0) == 3 && !(ui_prefs & PREF_SERIAL_OFF);
        t0 = fm1_ms;
        ui.menu = 1;                                    /* the MENU shown: applied when it closes, as the menu's own */
        fm1_ms = t0 + 500u;                             /* (ui_input calls usb_serial_apply only with the menu closed) */
        ok &= !usb_cdc_on && usb.config;
        ui.menu = 0; usb_serial_apply();
        ok &= usb_cdc_on && !usb.config;
        usb.config = 1;
        ok &= menu_set(11, 0) == 3;                     /* unchanged: no re-enumeration */
        fm1_ms += 300u; usb_serial_apply();
        ok &= usb_cdc_on && usb.config;
        bad += check("MENU_SET USB SERIAL ON: applied later (with the MENU open: when it closes); unchanged: no drop", ok);
    }
#endif
    reset();
    return bad;
}


/* 1.5 MIDI LEARN (78 LEARN_GET, 79 LEARN_SET; editor_learn.c): the map as the device keeps it (midi_learn.c) */
static int learn_entry(uint32_t i, uint32_t used, uint32_t cc, uint32_t k, uint32_t id)   /* (a LEARN_GET reply) */
{
    const uint8_t *e = &host_wire[6u + 4u * i];      /* (ML_N, then the entries) */
    return e[0] == used && e[1] == cc && e[2] == k && e[3] == id;
}
static int learn_protocol(void)
{
    int bad = 0, ok;
    uint32_t n, i;
    reset();
    n = request(ED_LEARN_GET, 0, 0);
    ok = n == 6u + 1u + 4u * ML_N && host_wire[4] == ED_LEARN_GET && host_wire[5] == ML_N;
    for (i = 0; i < ML_N; i++)
        ok &= !memcmp(&host_wire[6u + 4u * i], "\0\0\0\0", 4);
    bad += check("LEARN_GET: 16 entries, all empty at first", ok);
    {   /* (the numbers are free ones: this test runs on the legacy map, where CC74 and CC20 are the standard map's and the morph's) */
        const uint8_t a[] = {0, 8, 0, P_ATK}, b[] = {0, 9, 0, P_TRIM}, c[] = {0, 9, 0, P_PAN}, cf[] = {0, 9, 0, P_PAN, 1};   /* (L/RRY: one part, track 0) */
        n = request(ED_LEARN_SET, a, 4);
        ok = n == 6u + 2u + 4u * ML_N && host_wire[4] == ED_LEARN_SET && (host_wire[5] == 0u || host_wire[5] == 3u) &&
             host_wire[6] == ML_N && !memcmp(&host_wire[7], (const uint8_t[]){1, 8, 0, P_ATK}, 4);   /* (rc, then GET's) */
        request(ED_LEARN_SET, b, 4);
        n = request(ED_LEARN_SET, c, 4);                 /* (CC9 again: PAN, but the number is LEVEL's: refused, rc 6, the owner after the list) */
        if (!(host_wire[5] == 6u)) printf("    LEARN: CC27 again rc %u n %u owner '%s'\n", host_wire[5], n, (const char *)&host_wire[6u + 1u + 4u * ML_N]);
        ok &= host_wire[5] == 6u && n == 6u + 2u + 4u * ML_N + 12u && !memcmp(&host_wire[6u + 1u + 4u * ML_N], "PATCH LEVEL", 12);
        n = request(ED_LEARN_GET, 0, 0);
        ok &= learn_entry(0, 1, 8, 0, P_ATK) && learn_entry(1, 1, 9, 0, P_TRIM) && learn_entry(2, 0, 0, 0, 0);
        n = request(ED_LEARN_SET, cf, 5);                /* (with force: the new editor takes it) */
        ok &= (host_wire[5] == 0u || host_wire[5] == 3u);
        n = request(ED_LEARN_GET, 0, 0);
        ok &= learn_entry(0, 1, 8, 0, P_ATK) && learn_entry(1, 1, 9, 0, P_PAN) && learn_entry(2, 0, 0, 0, 0);
        bad += check("LEARN_SET op 0: learns (ATTACK on CC8); CC9 taken by PATCH LEVEL: refused (rc 6 and its name), forced: PAN in its place", ok);
    }
    {
        const uint8_t t74[] = {0, 74, 0, P_TRIM}, t74f[] = {0, 74, 0, P_TRIM, 1};   /* (owner 2026-11-23: id 0, the old MIXER LEVEL, is no target: the PATCH LEVEL here) */
        n = request(ED_LEARN_SET, t74, 4);
        ok = host_wire[5] == 6u && !memcmp(&host_wire[6u + 1u + 4u * ML_N], "CUTOFF", 7) && ml_cc_of(P_TRIM) == 0u;   /* (the standard map's number is not taken silently) */
        request(ED_LEARN_SET, t74f, 5);
        ok &= ml_cc_of(P_TRIM) == 75u;
        bad += check("LEARN_SET on a shipped number (CC74): refused with the owner's name, with force 1 taken", ok);
    }
    {
        const uint8_t bad1[] = {0, 64, 0, 1}, bad2[] = {0, 21, 1, 1}, bad3[] = {0, 21, 0, P_COUNT}, bad4[] = {0, 120, 0, 1};   /* (bad2: track 2: L/RRY has one) */
        ok = request(ED_LEARN_SET, bad1, 4) && host_wire[5] == 1u;
        ok &= request(ED_LEARN_SET, bad2, 4) && host_wire[5] == 1u;
        ok &= request(ED_LEARN_SET, bad3, 4) && host_wire[5] == 1u;
        ok &= request(ED_LEARN_SET, bad4, 4) && host_wire[5] == 1u;
        n = request(ED_LEARN_GET, 0, 0);
        ok &= learn_entry(0, 1, 8, 0, P_ATK) && learn_entry(1, 1, 9, 0, P_PAN) && learn_entry(2, 1, 74, 0, P_TRIM);
        ml_drop(74, P_COUNT);
        {
            uint32_t id = 20u;                          /* (14 more parameters, never ATTACK or PAN: a parameter keeps one number, a second learn moves it) */
            for (i = 0; i < ML_N - 2u; i++, id++) {     /* (numbers L/RRY's standard map leaves free: build/gen/midi_map_defaults.h) */
                static const uint8_t FREE[14] = {56, 57, 58, 59, 60, 61, 62, 63, 65, 66, 67, 68, 69, 104};
                uint8_t f[4];
                while (id == P_ATK || id == P_PAN || id == P_LEVEL || id == P_TRIM) id++;
                f[0] = 0; f[1] = FREE[i % 14u]; f[2] = 0; f[3] = (uint8_t)id;
                request(ED_LEARN_SET, f, 4);
            }
        }
        { const uint8_t f[] = {0, 105, 0, 40}; ok &= request(ED_LEARN_SET, f, 4) && host_wire[5] == 5u; }
        bad += check("LEARN_SET refuses CC64 / CC120, track 2, a parameter past P_COUNT (rc 1); a 17th: rc 5 (full)", ok);
    }
    {
        const uint8_t one[] = {1, 8}, all[] = {2}, odd[] = {3};
        request(ED_LEARN_SET, one, 2);
        n = request(ED_LEARN_GET, 0, 0);
        {
            uint32_t id0 = 20u;                          /* (the fill's first parameter, as above) */
            while (id0 == P_ATK || id0 == P_PAN || id0 == P_LEVEL) id0++;
            ok = learn_entry(0, 1, 9, 0, P_PAN) && learn_entry(1, 1, 56, 0, id0) && ml_count() == ML_N - 1u;
        }
        ok &= request(ED_LEARN_SET, odd, 1) && host_wire[5] == 1u;
        request(ED_LEARN_SET, all, 1);
        ok &= host_wire[5] != 1u && host_wire[5] != 5u && !ml_count() && !memcmp(midi_map, MIDI_MAP_DEFAULTS, sizeof midi_map);
        ok &= request(ED_LEARN_GET, odd, 1) == 0u;          /* (GET takes no arguments) */
        bad += check("LEARN_SET op 1 clears one CC, op 2 all; unknown ops rc 1; GET with arguments: no reply", ok);
    }
    (void)n;
    return bad;
}

/* L/RRY MIDI MAP (85 MAP_GET, 86 MAP_SET, 87 MAP_ARM, 88 MAP_RESET; editor_map.c): the whole table, typed lines, the rules */
static uint32_t map_wire_line(uint32_t cc)             /* a line out of the last MAP_GET reply (chunk 32 lines; line 3 bytes after the chunk and version) */
{
    const uint8_t *e = &host_wire[7u + 3u * (cc % 32u)];
    return e[0] | (uint32_t)e[1] << 7 | (uint32_t)e[2] << 14;
}
static uint32_t map_get_line(uint32_t cc)
{
    uint8_t a[1];
    a[0] = (uint8_t)(cc / 32u);
    request(ED_MAP_GET, a, 1);
    return map_wire_line(cc);
}
static int map_protocol(void)
{
    int bad = 0, ok;
    uint32_t n, c, i;
    uint8_t a[8];
    reset();
    for (ok = 1, c = 0; c < 4u; c++) {
        a[0] = (uint8_t)c;
        n = request(ED_MAP_GET, a, 1);
        ok &= n == 5u + 2u + 96u + 1u && host_wire[4] == ED_MAP_GET && host_wire[5] == c && host_wire[6] == MAP_REC_VER;
        for (i = 0; i < 32u; i++)
            ok &= map_wire_line(32u * c + i) == midi_map[32u * c + i];
    }
    bad += check("MAP_GET: four chunks of 32 lines, 3 bytes a line, every line as the table has it", ok);
    a[0] = 4; a[1] = P_ATK; a[2] = 0;
    n = request(ED_MAP_GET, a, 3);
    ok = host_wire[6] == P_ATK && host_wire[8] == MAP_K_CONTINUOUS && host_wire[9] == MAP_S_PATCH && host_wire[10] == 1u &&
         host_wire[11] == 0u && !memcmp(&host_wire[12], "AMP ENV ATTACK", 15);
    a[1] = MAP_T_ROLL_A & 127; a[2] = MAP_T_ROLL_A >> 7;
    n = request(ED_MAP_GET, a, 3);
    ok &= host_wire[8] == MAP_K_ACTION && host_wire[10] == 0u;
    a[1] = 127; a[2] = 0;
    n = request(ED_MAP_GET, a, 3);
    ok &= host_wire[8] == 0u && host_wire[12] == 0u;           /* (127 is the motion escape: no target) */
    bad += check("MAP_GET 4 code: kind, where saved, automation, inert, the name of a target (an action fires once; 127 is none)", ok);
    /* (L/RRY's standard map takes 30, 31 and 45: the checks use the free 8, 9 and 56; one part: the rule PART1) */
    {   /* MAP_SET: a typed line */
        const uint8_t s1[] = {0, 8, P_E0 & 127, P_E0 >> 7, MAP_R_CHANNEL, 0};
        n = request(ED_MAP_SET, s1, 6);
        ok = n == 5u + 3u + 3u + 1u + 1u && host_wire[5] == MAP_OK && host_wire[7] == 8u;
        ok &= midi_map[8] == MAP_LINE(P_E0, MAP_R_CHANNEL, MAP_W_TYPED) && (host_wire[8] | host_wire[9] << 7 | host_wire[10] << 14) == midi_map[8];
        bad += check("MAP_SET 0: CC8 moves E1 of the channel's part (a typed line); the reply holds the line", ok);
    }
    {   /* a number that moves something else, a locked number, invalid */
        const uint8_t s74[] = {0, 74, P_ATK, 0, MAP_R_CHANNEL, 0}, s74f[] = {0, 74, P_ATK, 0, MAP_R_CHANNEL, 1}, s64[] = {0, 64, P_ATK, 0, 0, 1};
        const uint8_t sbad[] = {0, 9, 127, 0, 0, 0}, sg[] = {0, 9, MAP_T_G(G_CRATE) & 127, MAP_T_G(G_CRATE) >> 7, MAP_R_CHANNEL, 0};
        n = request(ED_MAP_SET, s74, 6);
        ok = host_wire[5] == MAP_E_CONFLICT && !memcmp(&host_wire[n - 8], "CUTOFF", 7) && midi_map[74] == MIDI_MAP_DEFAULTS[74];
        n = request(ED_MAP_SET, s74f, 6);
        ok &= host_wire[5] == MAP_OK && midi_map[74] == MAP_LINE(P_ATK, MAP_R_CHANNEL, MAP_W_TYPED) && map_get_line(73) == (MAP_EMPTY | MAP_CLEARED);
        n = request(ED_MAP_SET, s64, 6);
        ok &= host_wire[5] == MAP_E_LOCKED && MAP_IS_LOCKED(midi_map[64]);
        n = request(ED_MAP_SET, sbad, 6);
        ok &= host_wire[5] == MAP_E_BAD && MAP_IS_EMPTY(midi_map[9]);
        n = request(ED_MAP_SET, sg, 6);
        ok &= host_wire[5] == MAP_E_BAD && MAP_IS_EMPTY(midi_map[9]);          /* (a global value wants the rule GLOBAL) */
        bad += check("MAP_SET: a taken number is refused with the owner's name (CUTOFF), force takes it and the parameter's old number is freed; CC64 locked; 127 and a bad rule invalid", ok);
    }
    {
        const uint8_t clr[] = {1, 8}, clrl[] = {1, 64}, clre[] = {1, 9};
        n = request(ED_MAP_SET, clr, 2);
        ok = host_wire[5] == MAP_OK && MAP_IS_EMPTY(midi_map[8]) && (midi_map[8] & MAP_CLEARED);
        n = request(ED_MAP_SET, clrl, 2);
        ok &= host_wire[5] == MAP_E_LOCKED;
        n = request(ED_MAP_SET, clre, 2);
        ok &= host_wire[5] == MAP_OK && !(midi_map[9] & MAP_CLEARED);
        bad += check("MAP_SET 1: a number cleared (marked cleared by the user), a standard number refused, an empty one stays unmarked", ok);
    }
    {
        const uint8_t arm[] = {P_ATK, 0, MAP_R_PART1}, armbad[] = {127, 0, 0}, armg[] = {MAP_T_G(G_CRATE) & 127, MAP_T_G(G_CRATE) >> 7, MAP_R_GLOBAL};
        n = request(ED_MAP_ARM, arm, 3);
        ok = n == 7u && host_wire[5] == 0u && ui.ml.on && ml_arm && ui.ml.pick;
        ml_heard = 56 + 1;                                             /* (the ISR hears CC56, a free number on L/RRY) */
        ml_poll();
        ok &= midi_map[56] == MAP_LINE(P_ATK, MAP_R_PART1, MAP_W_TYPED) && !ml_arm && !ui.ml.on;
        n = request(ED_MAP_ARM, armbad, 3);
        ok &= host_wire[5] == 3u && !ml_arm;
        n = request(ED_MAP_ARM, armg, 3);
        ok &= host_wire[5] == 0u && ml_arm;
        n = request(ED_MAP_ARM, 0, 0);
        ok &= host_wire[5] == 0u && !ml_arm && !ui.ml.on;
        bad += check("MAP_ARM: the next CC heard becomes the row's line (a typed line, PART1); an invalid row 3; no argument cancels", ok);
    }
    {
        n = request(ED_MAP_RESET, 0, 0);
        ok = n == 5u + 2u + 1u && host_wire[5] == 0u && !memcmp(midi_map, MIDI_MAP_DEFAULTS, sizeof midi_map);
        n = request(ED_MAP_RESET, a, 1);
        ok &= host_wire[5] == 3u;
        bad += check("MAP_RESET: exactly the shipped list (a call with an argument: rc 3)", ok);
    }
    {   /* a fuzz of MAP_SET / MAP_ARM / LEARN_SET: any bytes, any length: the table stays valid (locked numbers, known targets, one number a parameter, at most 16 learned) */
        uint32_t r = 12345u, k, cnt;
        uint16_t keep[MAP_N];
        map_sanitize();                                 /* (the legacy map's CC7 is id 0: made valid first, as at boot: it moves the PATCH LEVEL) */
        for (k = 0, ok = 1; k < 30000u && ok; k++) {
            uint8_t f[8];
            r = r * 1103515245u + 12345u;
            n = (r >> 16) % 9u;
            for (i = 0; i < n; i++) {
                r = r * 1103515245u + 12345u;
                f[i] = (uint8_t)((r >> 16) % ((k & 3u) == 0u ? 128u : 6u) + (i == 1u && (k & 3u) == 1u ? 0u : 0u));
            }
            if (k % 7u == 0u && n >= 6u) { f[0] = 0; f[1] = (uint8_t)((r >> 8) % 128u); f[2] = (uint8_t)((r >> 3) % 128u); f[3] = (uint8_t)((r >> 11) & 3u); f[4] = (uint8_t)((r >> 5) & 3u); f[5] = (uint8_t)((r >> 20) & 1u); }
            request(k % 11u == 0u ? ED_MAP_ARM : k % 5u == 0u ? ED_LEARN_SET : ED_MAP_SET, f, n);
            if (ml_arm && (k % 3u == 0u)) { ml_heard = (uint8_t)(1u + (r >> 9) % 128u); ml_poll(); }
            memcpy(keep, midi_map, sizeof keep);
            map_sanitize();
            ok &= !memcmp(keep, midi_map, sizeof keep);
            for (cnt = c = 0; c < MAP_N; c++)
                cnt += MAP_WHO(midi_map[c]) == MAP_W_LEARNED && !MAP_IS_EMPTY(midi_map[c]);
            ok &= cnt <= ML_N;
            for (c = 0; c < MAP_N; c++)
                ok &= MAP_LOCKED_CC(c) == (uint32_t)MAP_IS_LOCKED(midi_map[c]);
        }
        bad += check("fuzz: 30000 MAP_SET / MAP_ARM / LEARN_SET frames of any bytes: the table stays valid (nothing to sanitize)", ok);
    }
    reset();
    return bad;
}

#ifndef EDITOR_TEST_NO_MAIN                              /* (robust_test.c, fuzz_*.c: this file is their base) */
/* EDITABLE B in the editor. Cloud job G wrote A at the B end ("the web editor shows A"); item 159: the editor shows the values at the fader and writes as the
 * unit's knob writes (editor.c ed_put): at the B end End B's value (as ui_input.c's knob: morph_b_set), the stored Original unchanged; the STORED form
 * (TRACK_PARAM scope + 4, the librarian's copy) still writes A, End B and its list as they were */
static int editb_editor(void)
{
    int bad = 0;
    uint8_t a[8];
    xb_endb_t eb;
    int16_t bv = 0;
    int8_t b0[P_COUNT];
    int16_t before;
    uint32_t w = P_COUNT, id;
    morph_set_amount(40);
    morph_roll(1);
    morph_set_fader(127);
    memcpy(b0, morph_cur(&mph, 1), P_COUNT);
    for (id = 0; id < P_COUNT && w == P_COUNT; id++) {   /* (L/RRY: a value the roll moved, editable over 33 .. 90) */
        const param_desc_t *d = ed_tdesc(TSEL, id);
        if (d && d->min <= 33 && d->max >= 90 && morph_cur(&mph, 1)[id] != trk.p[id] && trk.p[id] != 90 && trk.p[id] != 33)
            w = id;
    }
    if (w == P_COUNT) w = 0;
    before = trk.p[w];
    a[0] = 0; a[1] = w; a[2] = (uint8_t)((8192 + 90) & 127); a[3] = (uint8_t)((8192 + 90) >> 7);
    request(ED_SET, a, 4);
    bad += check("EDITABLE B (item 159): at fader 127 an editor SET of a value the morph can move is End B's, as the knob: B holds it (hand-set), the Original as it was, the reply 90",
                 morph_b_mode(w) == 1u && trk.p[w] == before && before != 90 && (morph_b_get(&eb), xb_endb_get(&eb, w, &bv)) && bv == 90 &&
                 morph_cur(&mph, 1)[w] == 90 && morph_view(w) == 90 && ed_rv(host_wire + 7) == 90);
    memcpy(b0, morph_cur(&mph, 1), P_COUNT);
    a[0] = 0; a[1] = w; a[2] = (uint8_t)((8192 + 33) & 127); a[3] = (uint8_t)((8192 + 33) >> 7); a[4] = 4;
    request(ED_TRACK_PARAM, a, 5);
    bad += check("EDITABLE B: the STORED form (TRACK_PARAM scope 4) at fader 127 writes A as before: the stored value 33, End B as it was, the reply the stored 33",
                 trk.p[w] == 33 && !memcmp(b0, morph_cur(&mph, 1), P_COUNT) && ed_rv(host_wire + 7) == 33 && host_wire[9] == 4);
    return bad;
}

/* item 159 (owner: "The editor should be updated as well. We should be seeing the actual values of the current sound at the morph setting that we are at"):
 * every value the editor reads of a part is morph_view's, after a roll and at the fader A, middle and B, for every id 0..155 (0..126 by DUMP / TRACK_DUMP /
 * GET / TRACK_PARAM, 128..155 by GET / TRACK_PARAM scope 2, 127 the empty gap); the pushes follow a fader move and a roll (CHANGED for the selected
 * part, TRACK_CHANGED with WATCH bit 2 for the other); the stored forms read the Original; nothing the editor reads changes the stored sound; a save
 * through the editor stores the Original and both ends exactly as the unit's own save */
static uint32_t i159_frames(int16_t *sel)   /* apply every CHANGED on the wire to the editor's model (wide ids) */
{
    uint32_t i, n = 0;
    for (i = 0; i + 8u < host_wire_n; i++) {
        const uint8_t *f = host_wire + i;
        if (f[0] != 0xF0 || f[1] != ED_HDR0)
            continue;
        if (f[4] == ED_CHANGED && f[5] != 1u) {
            sel[f[5] == 2u ? XW_BASE + f[6] : f[6]] = (int16_t)ed_rv(f + 7); n++;
        }
    }
    return n;
}
static int item159(void)
{
    int bad = 0;
    uint8_t a[8];
    uint32_t pos, id, pass;
    static const uint8_t FAD[3] = {0, 64, 127};
    reset();
    usb.resets = 0;
    a[0] = 0; a[1] = 3; request(ED_PRESET, a, 2);       /* part 1: ANALOG #4 */
    morph_set_cfg(MC_WILD, 1);                            /* (WILD: more values move, the extension slots too) */
    morph_set_amount(60);
    morph_roll(0);
    morph_roll(1);
    for (pos = 0; pos < 3u; pos++) {
        int16_t st[EXT_P_LEN], v[EXT_P_LEN];
        uint32_t ok = 1, moved = 0, xmoved = 0, gap = 1;
        morph_set_fader(FAD[pos]);
        memcpy(st, trk.p, sizeof st);
        for (id = 0; id < EXT_P_LEN; id++)
            v[id] = (int16_t)(id == P_COUNT ? 0 : morph_view(id));
        request(ED_DUMP, 0, 0);
        for (id = 0; id < P_COUNT; id++)
            ok &= ed_rv(host_wire + 7 + 2u * id) == v[id];
        {
            a[0] = 0; request(ED_TRACK_DUMP, a, 1);
            for (id = 0; id < P_COUNT; id++)
                ok &= ed_rv(host_wire + 8 + 2u * id) == v[id];
            for (id = 0; id < P_COUNT; id++) {
                a[0] = 0; a[1] = (uint8_t)id; request(ED_TRACK_PARAM, a, 2);
                ok &= ed_rv(host_wire + 7) == v[id];
                moved += v[id] != st[id];
            }
            for (id = 0; id < NX; id++) {
                a[0] = 0; a[1] = (uint8_t)id; a[2] = 2; request(ED_TRACK_PARAM, a, 3);
                ok &= ed_rv(host_wire + 7) == v[XW_BASE + id];
                xmoved += v[XW_BASE + id] != st[XW_BASE + id];
            }
        }
        for (id = 0; id < EXT_P_LEN; id++) {             /* GET of the selected part, scope 0 and 2 */
            if (id == P_COUNT) { gap &= v[id] == 0 && trk.p[id] == 0; continue; }
            a[0] = id < P_COUNT ? 0u : 2u; a[1] = (uint8_t)(id < P_COUNT ? id : id - XW_BASE); request(ED_GET, a, 2);
            ok &= ed_rv(host_wire + 7) == v[id];
        }
        printf("editor: item 159 fader %3u: %u part values and %u extension slots differ from the stored Original\n", FAD[pos], moved, xmoved);
        bad += check(pos == 0 ? "item 159 fader A (0): DUMP, TRACK_DUMP of the part, GET, TRACK_PARAM (scope 0 and 2): every id 0..155 = morph_view" :
                     pos == 1 ? "item 159 fader middle (64): every id 0..155 of the part = morph_view, as the cards show" :
                                "item 159 fader B (127): every id 0..155 of the part = morph_view, as the cards show",
                     ok && gap && moved >= 10u && !memcmp(st, trk.p, sizeof st));
        a[0] = 0; a[1] = 1; request(ED_TRACK_DUMP, a, 2);
        ok = 1;
        for (id = 0; id < P_COUNT; id++)
            ok &= ed_rv(host_wire + 8 + 2u * id) == motion_base_value(&trk, id);
        for (id = 0; id < NX; id++) {
            a[0] = 0; a[1] = (uint8_t)id; a[2] = 6; request(ED_TRACK_PARAM, a, 3);
            ok &= ed_rv(host_wire + 7) == motion_base_value(&trk, XW_BASE + id) && host_wire[9] == 6;
        }
        bad += check("item 159: the STORED forms (TRACK_DUMP byte 1, TRACK_PARAM scope 4 / 6) read the stored Original", ok);
    }
    /* the pushes: WATCH 7, the fader moves 0 -> 64 -> 127, then a roll of B at 127: the editor's two models (from the DUMPs) end equal to morph_view */
    {
        static int16_t m0[EXT_P_LEN];
        uint32_t ok = 1, n = 0, step;
        morph_set_fader(0);
        a[0] = 7; request(ED_WATCH, a, 1);
        a[0] = 0; request(ED_TRACK_DUMP, a, 1);
        for (id = 0; id < P_COUNT; id++) m0[id] = (int16_t)ed_rv(host_wire + 8 + 2u * id);
        for (id = 0; id < NX; id++) { a[0] = 0; a[1] = (uint8_t)id; a[2] = 2; request(ED_TRACK_PARAM, a, 3); m0[XW_BASE + id] = (int16_t)ed_rv(host_wire + 7); }
        for (step = 0; step < 3u; step++) {
            if (step < 2u) morph_set_fader(step ? 127u : 64u);
            else morph_roll(1);
            for (pass = 0; pass < 200u; pass++) { request(ED_PING, 0, 0); sync_pass(); n += i159_frames(m0); }   /* (a request each pass keeps WATCH alive) */
            for (id = 0; id < EXT_P_LEN; id++)
                if (id != P_COUNT && m0[id] != morph_view(id)) {
                    if (ok) printf("editor: item 159 push: step %u id %u model %d shown %d\n", step, id, m0[id], (int)morph_view(id));
                    ok = 0;
                }
        }
        printf("editor: item 159 pushes: %u values pushed over two fader moves and a roll\n", n);
        bad += check("item 159: a fader move (0 -> 64 -> 127) and a roll at B are pushed: CHANGED (selected part) and leaves the editor's values = morph_view, ids 0..155",
                     ok && n >= 20u && !sync_pass());
        a[0] = 0; request(ED_WATCH, a, 1);
    }
    /* writes as the knob: fader in the middle, a value the morph moves, the editor writes shown + 5: the Original moves by 5 (5 knob steps), shown = written */
    {
        int16_t was, shown;
        uint32_t w = P_COUNT;
        morph_set_fader(64);
        for (id = 0; id < P_COUNT && w == P_COUNT; id++) {
            const param_desc_t *d = ed_tdesc(TSEL, id);
            if (d->fmt != F_ENUM && morph_view(id) != trk.p[id] && trk.p[id] + 5 < d->max && morph_view(id) + 5 < d->max &&
                morph_view(id) - trk.p[id] < 20 && morph_view(id) - trk.p[id] > -20)
                w = id;
        }
        was = trk.p[w]; shown = (int16_t)morph_view(w);
        a[0] = 0; a[1] = (uint8_t)w; a[2] = (uint8_t)((8192 + shown + 5) & 127); a[3] = (uint8_t)((8192 + shown + 5) >> 7);
        request(ED_SET, a, 4);
        printf("editor: item 159 write at the middle: id %u stored %d shown %d -> written %d: stored %d shown %d\n", w, was, shown, shown + 5, trk.p[w], (int)morph_view(w));
        bad += check("item 159: at the fader's middle an editor SET of shown + 5 moves the stored Original by 5 (as 5 knob steps), the reply and the card show the written value",
                     w < P_COUNT && trk.p[w] == was + 5 && morph_view(w) == shown + 5 && ed_rv(host_wire + 7) == shown + 5);
    }
    /* saves: an UP_STORE from the editor stores exactly what the unit's own save stores (the Original, End B, ..), not the shown values */
    {
        uint32_t differ = 0;
        morph_set_fader(64);
        for (id = 0; id < P_COUNT; id++) differ += morph_view(id) != trk.p[id];
        (void)up_store(6, "M159");                       /* (the unit's own store first: the editor's adopts the slot afterwards, as the device's SAVE) */
        a[0] = 5; memcpy(a + 1, "M159", 5); request(ED_UP_STORE, a, 6);
        bad += check("item 159: an editor save (UP_STORE) with the fader in the middle (shown values differ) = the unit's own save, byte for byte; its values are the stored Original",
                     differ > 0u && up_used(5) && up_used(6) && !memcmp(up_rec(5), up_rec(6), sizeof(up_rec_t)));
    }
    morph_set_fader(0); morph_set_cfg(MC_WILD, 0);
    reset();
    return bad;
}

/* L/RRY 2026-11-24: the MORPH fader (cmds 90, 91; INFO 5C 01 1): read, set as the page's knob, no reply to a bad value, the push when it moves on the unit */
static int morph_fader_editor(void)
{
    int bad = 0;
    uint8_t a[2];
    reset(); memset(&ed_mf, 0, sizeof ed_mf);
    morph_do(MQ_FADER, 0u);
    request(ED_INFO, a, 0);
    {
        uint32_t i, seen = 0;
        for (i = 5; i + 2 < host_wire_n; i++) if (host_wire[i] == 0x5C && host_wire[i + 1] == 1 && host_wire[i + 2] == 1) seen = 1;
        bad += check("INFO says 5C 01 1 (the MORPH fader)", seen);
    }
    request(ED_MORPH, a, 0);
    bad += check("MORPH reads the fader", host_wire[4] == ED_MORPH && host_wire[5] == 0);
    a[0] = 64; request(ED_MORPH, a, 1);
    bad += check("MORPH 64 sets the fader as the knob does", host_wire[5] == 64 && morph_fader_of() == 64u);
    a[0] = 127; request(ED_MORPH, a, 1);
    bad += check("MORPH 127 puts it at the B end", host_wire[5] == 127 && morph_fader_of() == 127u);
    a[0] = 128; bad += check("MORPH 128 gets no reply and moves nothing", request(ED_MORPH, a, 1) == 0 && morph_fader_of() == 127u);
    a[0] = 1; request(ED_WATCH, a, 1);
    request(ED_MORPH, a, 0);
    morph_do(MQ_FADER, 30u);
    fm1_ms += 40; host_wire_n = 0; ed_w.run_ms = 0; ed_sync(); host_drain();
    {
        uint32_t i, got = 0;
        for (i = 0; i + 5 < host_wire_n; i++) if (host_wire[i] == 0xF0 && host_wire[i + 4] == ED_MORPH_CHANGED && host_wire[i + 5] == 30) got = 1;
        bad += check("a fader move on the unit is pushed (MORPH_CHANGED 30)", got);
    }
    morph_do(MQ_FADER, 0u);
    return bad;
}

/* owner 2026-11-26 ("why isn't it adjusting also on the editor?"): TRACK_DUMP ends with the patch the part plays (1, slot), so the editor shows its number */
static int patch_slot_editor(void)
{
    int bad = 0, ok = 1;
    uint8_t a[2] = {0, 0};
    static const uint32_t ks[3] = {11u, 40u, 0u};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        sl_load(ks[i]);
        request(ED_TRACK_DUMP, a, 1);
        ok &= host_wire[8 + 2u * P_COUNT] == 1 && host_wire[9 + 2u * P_COUNT] == ks[i] && host_wire[10 + 2u * P_COUNT] == 0xF7;
    }
    bad += check("TRACK_DUMP ends with the patch the unit plays (PATCHES #12, #41, #1 loaded on the unit: 1, slot)", ok);
    return bad;
}

int main(void)
{
    int bad = preferences() + motion_locks() + framing() + uart_recovery() + steps() + store_no_stop() + malformed_saves() +
              user_preset_roundtrip() + live_sync() + usb_burst() + menu_protocol() +
              learn_protocol() + editb_editor() + map_protocol() + item159() + morph_fader_editor() + patch_slot_editor();
    printf("%s\n", bad ? "EDITOR TEST FAILED" : "editor test passed");
    return bad != 0;
}
#endif
