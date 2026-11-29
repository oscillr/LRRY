/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MENU's settings for the editor (EDITOR_PROTOCOL.md "MENU settings"): MENU_DESC describes one, MENU_SET sets one;
 * INFO 4E 01 count. The editor builds its settings from these; the values, names and the apply path are the menu's
 * own (menu_items.c), so the two cannot differ. BUTTON MAP (was CALIBRATION), ABOUT and ERASE DATA are not offered (no value). 1.0.5: each reply
 * ends with the row's MENU tab (MI_TAB: its index and name), so the editor can group the settings as the device does.
 * ED_MENU: {row, id}, the 1.0.4 settings in the menu's order, then the later ones as they came (1.1: CLICK, CLICK LEVEL,
 * COUNT-IN, rows of AUDIO; 1.2: RESTORE LAST, SYSTEM; SCALE LEDS, CONTROL; 1.1.5: SCREEN OFF, DISPLAY; 1.2: SCOPE,
 * DISPLAY; STEP PREVIEW, CHORD ENTRY, CONTROL; MIDI IN, MIDI; TUNE, AUDIO; 1.3: HOME, DISPLAY): an index keeps its
 * setting too, so an older editor lists what it knew where it was (the
 * editor groups them by their tab). An id keeps its meaning for good: a new setting takes the next free id
 * (append-only), wherever its row goes; ids 0..126 (127: none). L/RRY: id 8 (BPM LOCK) is retired, never reused (SELECT is
 * no tempo any more), so the index of every setting after it is its id - 1.
 * 1.2: TUNE (22) is the project's G_TUNE (menu_items.c MI_PROJECT; L/RRY 0.1: MIDI IN (21), the project's G_ROUTE, left MENU for
 * GLO > MIDI: its id is retired, MIDI IN is no MENU setting), the same value as a SET of global 3: MENU_SET applies them to the music in RAM, kept with the project (the autosave, PROJECT SAVE),
 * not in the settings record: rc 0, nothing for settings_save to write. TUNE is a number (until 0.2.21 EDM_INT: the cents -50..50, unit "ct"; L/RRY 0.2.22 EDM_TENTHS: the frequency of A4
 * in 0.1 Hz, 4153..4662 = 415.3 .. 466.2 Hz, unit "Hz", a value out of range reads 440.0; v14 holds it as it is, no coarse / fine pair) */
enum { ED_MENU_DESC = 72, ED_MENU_SET };
/* L/RRY 0.2.14: GLO > MODULES' four switches (core.h MODS_*, ui.c mods_put) are device settings but no MENU rows (they live on the GLO page):
 * here they are the rows ED_MODS + 0..2 (ARP, SEQ, SENDS; no MI_ row has such a number), ids 28..30, values 0 OFF / 1 ON (the
 * knob's order: left OFF, right ON; ON the default), their tab index MTAB_COUNT (4) named "MODULES" (no MENU tab: the device shows them
 * on GLO > MODULES). A SET switches as the page's knob does and saves the settings record */
#define ED_MODS 0x60u
#define ED_MODS_TAB "MODULES"
/* L/RRY 0.2.19 (owner: BASS MONO is a SOUND setting, not a MENU one): id 33, BASS MONO, is the page GLO > MASTER's K1 (core.h G_BM, song.bm: kept with the music, the. Like TUNE it is described here as a setting, but its row ED_BM is no MI_ row (the MENU has none) and its tab index MTAB_COUNT + 1 is named
 * "MASTER" (no MENU tab): the editor shows it on the GLOBAL tab. A SET changes the value as the knob does; rc 0 (the music holds it, no settings to save). The unit the value is kept and a SET is still applied */
#define ED_BM 0x64u
#define ED_BM_TAB "MASTER"
/* The MASTER rows' tab index on the wire: 8, as it always was (the editor reads it; 6 and 7 are unused since the sidechain rows, ids 38..41, were removed) */
#define ED_TAB_MASTER 8u
/* L/RRY 0.2.23 (owner: two more master stages, DEVICE settings like COMP): id 42 WIDTH (GLO > WIDTH, 0..200 %, 100 = as it is) (core.h G_WD,
 * song.ms[0]; ui.c ms_sync), row ED_MS (no MI_ row), tab MTAB_COUNT + 1 "MASTER" (as BASS MONO and COMP: the editor's GLOBAL tab). A number (EDM_INT; unit "%"). 0.2.25: id 43, DRIVE, is gone (the saturator is removed).
 * A SET changes the value as the knob does and saves the settings record (rc as the MENU's). the values are kept and a SET is still applied */
#define ED_MS 0x70u
/* (owner 2026-11-23, the chorus from DUELL 1.4): id 64 HISS, the BBD chorus's faint hiss (GLO > CHORUS K3; core.h G_CHS, song.chs), row ED_CHS (no MI_ row), tab MASTER (the editor
 * draws it in its CHORUS box). OFF / ON (EDM_ENUM). The project holds it, not the settings: a SET changes it as the knob does, rc 0 */
#define ED_CHS (ED_MS + 1u)
#if LRRY_CDC
#define ED_ROW_SERIAL(row) ((row) == MI_SERIAL)       /* (the USB SERIAL row exists in developer builds only) */
#else
#define ED_ROW_SERIAL(row) 0
#endif
enum { EDM_ENUM, EDM_INT, EDM_TENTHS };                /* kind: names follow; or a unit (THRESH); 0.2.22: a number in tenths of its unit (TUNE: 4400 = 440.0 Hz, shown with one decimal) */
static const uint8_t ED_MENU[][2] = {
    /* : in the unit's SETTINGS order (PLAYING RECORDING MORPH MODULES MIDI SYSTEM, then the GLOBAL tab's MASTER rows), so the editor lists them as
     * the unit does; the ids never change (retired: 1 STYLE, 2 LARGE, 7 FX LATCH, 8 BPM LOCK, 9 OUTPUT EQ, 10 USB LEVEL, 18 SCOPE, 21 MIDI IN (old), 23 OVERVIEW, 24 HELP, 25 HOME OPENS,
     * 26 CPU METER, 27 MULTI LOAD, 31 PART FX, 32 PERF LEAVE, 38..41 the sidechain's MIDI setup, 43 DRIVE). New ids: 55 CHANNEL, 57 MIDI IN, 59 .. 61 MORPH's SMART, ARP, PITCH */
#if LRRY_VELO
    {MI_KEYVEL, 44}, {MI_AFTERT, 45},                  /* PLAYING: KEY VELOCITY, AFTERTOUCH (OFF / SOFTER .. HARDER; developer builds with KEY SENSE only) */
#endif
    {MI_TUNE, 22},                                     /* TUNE: the project's G_TUNE (ALGORITHM KNOB has no editor id) */
    {MI_CLICK, 12}, {MI_CLKLVL, 13}, {MI_COUNTIN, 14}, {MI_CHADD, 20}, {MI_PREVIEW, 19},   /* RECORDING */
    {MI_RSMART, 59}, {MI_RARP, 60}, {MI_RPITCH, 61},   /* MORPH: MORPH SET's SMART, ARP, PITCH */
    {ED_MODS + 0u, 28}, {ED_MODS + 1u, 29},            /* MODULES: ARP, SEQ, SENDS (no MI_ row here: ED_MODS) */
    {ED_MODS + 2u, 30},
    {MI_P1CH, 55}, {MI_MIDIIN, 57},                    /* MIDI: CHANNEL, MIDI IN, */
    {MI_COLOR, 0}, {MI_LEDS, 4}, {MI_SCLLED, 16}, {MI_ANIM, 3}, {MI_SCROFF, 17},   /* SYSTEM: the look, */
    {MI_ACCEL, 6}, {MI_HOLD, 5},                       /* the feel, */
    {MI_RESTORE, 15},                                  /* RESTORE LAST */
#if LRRY_CDC
    {MI_SERIAL, 11},                                   /* (developer builds only: the product has no console and no USB SERIAL row; the id stays retired there, never reused) */
#endif
    {ED_BM, 33},                                       /* the GLOBAL tab's MASTER rows: BASS MONO, */
    {ED_MS + 0u, 42},                                  /* WIDTH (0.2.25: id 43, DRIVE, is removed and not reused), */
    {ED_CHS, 64},                                      /* the chorus's HISS (id 65: ANALOG WARMTH for one day, 2026-11-26, now a patch value: retired, never reused) */
};
_Static_assert(MI_COUNT < ED_MODS && ED_MODS + 3u <= ED_BM && ED_BM < ED_MS, "editor_menu.c: the MODULES rows, BASS MONO and WIDTH are no MI_ row");
#define ED_MENU_N NELEM(ED_MENU)

/* rc as UI_SET: 0 applied and saved, 3 applied in RAM only (no flash, a failed write), 4 queued until STOP */
static uint32_t ed_menu_save(void)
{
    settings_save();
#if LRRY_FLASH
    if (!flash_ok || persist_pending == 2u) return 3;
    if (persist_pending == 1u) return 4;
    {
        persist_t p;
        persist_base(&p);
        settings_export(&p);
        return persist_is_saved(&p) ? 0u : 3u;
    }
#else
    return 3;
#endif
}

/* T0227 (flicker fix): a MENU_SET of a setting with many values (BASS MONO, WIDTH, COMP, the MENU rows that are not two-value switches) is saved as
 * the unit's own knob saves it: ui.mset_dirty, written once the setting has rested ~2 s (ui_input.c morph_settings' timer; while something sounds the write waits:
 * project.c settings_poll). A slider dragged in the editor so erases the flash once, not once per step (st_erase darkens the LED rows for 17..40 ms each time).
 * MODULES: mods_put queues it the same way. -> rc 0 nothing to save (the record holds it already), 4 queued, 3 RAM only (no flash, or a failed write waiting for its retry) */
static uint32_t ed_menu_defer(void)
{
#if LRRY_FLASH
    persist_t p;
    if (!flash_ok || persist_pending == 2u)
        return 3;
    persist_base(&p);
    settings_export(&p);
    if (persist_is_saved(&p))
        return persist_pending ? 4u : 0u;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    return 4;
#else
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    return 3;
#endif
}

static int ed_menu_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t i, row, k;
    int32_t v, lo;
    if (cmd == ED_MENU_DESC) {                         /* index -> index, id, kind, value, min, max (v14), name, names,
                                                          * (1.0.5) its tab: index, name */
        ed_b(a[0]);
        if (a[0] >= ED_MENU_N) {
            ed_b(127);                                 /* no such item: the list ends */
            return 1;
        }
        row = ED_MENU[a[0]][0];
        if (row == ED_BM) {                            /* (0.2.19: BASS MONO, the MASTER page's: song.bm) */
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(song.bm > 0 && song.bm <= (int16_t)BM_N ? song.bm : 0);
            ed_v(0);
            ed_v((int32_t)BM_N);
            ed_str("BASS MONO", PV_LEN);
            for (i = 0; i <= BM_N; i++)
                ed_str(N_BM[i], PV_LEN);
            ed_b(ED_TAB_MASTER);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row == ED_CHS) {                           /* (the chorus's HISS, OFF / ON; tab MASTER) */
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(song.chs ? 1 : 0);
            ed_v(0);
            ed_v(1);
            ed_str(GP[G_CHS].label, PV_LEN);
            ed_str("OFF", PV_LEN);
            ed_str("ON", PV_LEN);
            ed_b(ED_TAB_MASTER);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row >= ED_MS) {                            /* (0.2.23: WIDTH 0..200 % as a number; tab MASTER) */
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_INT);
            ed_v(song.ms[0]);
            ed_v(0);
            ed_v(GP[G_WD].max);
            ed_str(GP[G_WD].label, PV_LEN);
            ed_str("%", PV_LEN);
            ed_b(ED_TAB_MASTER);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row >= ED_MODS) {                          /* (0.2.14: a MODULES switch: OFF / ON, its tab MODULES) */
            k = row - ED_MODS;
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(k < 2u ? (int32_t)mods_run_get(k) : (int32_t)fx_mode_get());
            ed_v(0);
            ed_v(2);                                   /* (L/RRY 1.1: ARP and SEQ: 0 OFF, 1 FOLLOWS PATCH, 2 KEEPS RUNNING; 2026-11-22 EFFECTS: 0 OFF, 1 PATCH, 2 GLOBAL) */
            ed_str(k < 2u ? MODS_NAME[k] : "EFFECTS", PV_LEN);
            ed_str("OFF", PV_LEN);
            if (k < 2u) {
                ed_str("FOLLOWS PATCH", PV_LEN);
                ed_str("KEEPS RUNNING", PV_LEN);
            } else {
                ed_str("PATCH", PV_LEN);
                ed_str("GLOBAL", PV_LEN);
            }
            ed_b(MTAB_MODULES);                        /* (SETTINGS > MODULES) */
            ed_str(MTAB_NAME[MTAB_MODULES], PV_LEN);
            return 1;
        }
        k = menu_n(row);
        lo = row == MI_TUNE ? TUNE_MIN : 0;            /* (a number: its values from min) */
        ed_b(ED_MENU[a[0]][1]);
        ed_b(row == MI_TUNE ? EDM_TENTHS : EDM_ENUM);
        ed_v((int32_t)menu_get(row) + lo);
        ed_v(lo);
        ed_v((int32_t)k - 1 + lo);
        ed_str(MI_NAME[row], PV_LEN);
        if (row == MI_TUNE)
            ed_str("Hz", PV_LEN);                          /* (EDM_TENTHS: its unit) */
        else
            for (i = 0; i < k; i++)
                ed_str(menu_vname(row, i), PV_LEN);
        ed_b(MI_TAB[row]);                             /* (after the names: an older editor stops before it) */
        ed_str(MTAB_NAME[MI_TAB[row]], PV_LEN);
        return 1;
    }
    if (cmd != ED_MENU_SET)
        return 0;
    (void)n;                                           /* id, value v14 -> rc, id, value v14 (the device's, clamped) */
    v = ed_rv(a + 1);
    for (i = 0; i < ED_MENU_N && ED_MENU[i][1] != a[0]; i++)
        ;
    if (i == ED_MENU_N) {
        ed_b(1); ed_b(a[0]); ed_v(v);
        return 1;
    }
    row = ED_MENU[i][0];
    if (row == ED_BM) {                                /* (0.2.19: BASS MONO: OFF .. 400 Hz; a device setting since 0.2.24: ms_sync takes it into the settings bytes) */
        ms_sync();                                     /* (its first look reads the bytes: before the write, so the write is not read back over) */
        song.bm = (int16_t)clamp(v, 0, (int32_t)BM_N);
        ms_sync();                                     /* (the settings bytes now: the save below writes them) */
        ed_b(ed_menu_defer());                         /* (T0227: saved once it rests; no forced redraw: the card and the picture redraw by their own keys) */
        ed_b(a[0]);
        ed_v(song.bm);
        return 1;
    }
    if (row == ED_CHS) {                               /* (the chorus's HISS: the project's, nothing to save here) */
        song.chs = (int16_t)clamp(v, 0, 1);
        ed_b(0);
        ed_b(a[0]);
        ed_v(song.chs);
        return 1;
    }
    if (row >= ED_MS) {                                /* (0.2.23: WIDTH: clamped; ms_sync takes it into the settings bytes, the record saved) */
        ms_sync();                                     /* (its first look reads the bytes: before the write) */
        song.ms[0] = (int16_t)clamp(v, 0, GP[G_WD].max);
        ms_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.ms[0]);
        return 1;
    }
    if (row >= ED_MODS) {                              /* (0.2.14: a MODULES switch, as its knob: 0 OFF, 1 ON; saved with the settings) */
        k = row - ED_MODS;
        if (k < 2u)                                    /* (L/RRY 1.1: ARP, SEQ: 0 OFF, 1 FOLLOWS PATCH, 2 KEEPS RUNNING; an older editor's 1 = ON is FOLLOWS PATCH) */
            mods_run_put(k, (uint32_t)clamp(v, 0, 2));
        else
            fx_mode_put((uint32_t)clamp(v, 0, 2));     /* (2026-11-22 EFFECTS: 0 OFF, 1 PATCH, 2 GLOBAL; an older editor's 1 = ON is PATCH) */
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(k < 2u ? (int32_t)mods_run_get(k) : (int32_t)fx_mode_get());
        return 1;
    }
    lo = row == MI_TUNE ? TUNE_MIN : 0;                /* (a number: from its min) */
    menu_put(row, (uint32_t)(clamp(v, lo, lo + (int32_t)menu_n(row) - 1) - lo));
#if LRRY_CDC
    if (row == MI_SERIAL)
        menu_serial_at = fm1_ms | 1u;                  /* (applied 200 ms after this reply: usb_serial_apply) */
#endif
    ui.force = 1;                                      /* (the MENU page, if shown, redraws) */
    ed_b(MI_PROJECT(row) ? 0u : menu_n(row) == 2u || ED_ROW_SERIAL(row) ? ed_menu_save() : ed_menu_defer());   /* (the project's: in the music, no settings to save;
                                                         * T0227: as the menu's knob, a two-value switch saved at once, the others once they rest) */
    ed_b(a[0]);
    ed_v((int32_t)menu_get(row) + lo);
    return 1;
}
