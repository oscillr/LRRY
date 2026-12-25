/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { ED_MENU_DESC = 72, ED_MENU_SET };
#define ED_MODS 0x60u
#define ED_MODS_TAB "MODULES"
#define ED_BM 0x64u
#define ED_BM_TAB "MASTER"
#define ED_TAB_MASTER 8u
#define ED_MS 0x70u
#define ED_CHS (ED_MS + 1u)
#if LRRY_CDC
#define ED_ROW_SERIAL(row) ((row) == MI_SERIAL)
#else
#define ED_ROW_SERIAL(row) 0
#endif
enum { EDM_ENUM, EDM_INT, EDM_TENTHS, EDM_LIST };
static const uint8_t ED_MENU[][2] = {
#if LRRY_VELO
    {MI_KEYVEL, 44}, {MI_AFTERT, 45},
#endif
    {MI_TUNE, 22},
    {MI_CLICK, 12}, {MI_CLKLVL, 13}, {MI_COUNTIN, 14}, {MI_CHADD, 20}, {MI_PREVIEW, 19},
    {MI_RSMART, 59}, {MI_RARP, 60}, {MI_RPITCH, 61},
    {MI_MACRO1, 66}, {MI_MACRO2, 67}, {MI_MACRO3, 68}, {MI_MACRO4, 69},
    {ED_MODS + 0u, 28}, {ED_MODS + 1u, 29},
    {ED_MODS + 2u, 30},
    {MI_P1CH, 55}, {MI_MIDIIN, 57},
    {MI_COLOR, 0}, {MI_LEDS, 4}, {MI_SCLLED, 16}, {MI_ANIM, 3}, {MI_SCROFF, 17},
    {MI_ACCEL, 6}, {MI_HOLD, 5},
    {MI_RESTORE, 15},
#if LRRY_CDC
    {MI_SERIAL, 11},
#endif
    {ED_BM, 33},
    {ED_MS + 0u, 42},
    {ED_CHS, 64},
};
_Static_assert(MI_COUNT < ED_MODS && ED_MODS + 3u <= ED_BM && ED_BM < ED_MS, "editor_menu.c: the MODULES rows, BASS MONO and WIDTH are no MI_ row");
#define ED_MENU_N NELEM(ED_MENU)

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

static int ed_menu_list(uint32_t row, const uint8_t *a)
{
    int32_t i = ed_rv(a + 1);
    uint32_t pg, e, was = MK_NONE;
    if (!MI_IS_MACRO(row) || i < 0)
        return 0;
    ed_b(a[1]);
    ed_b(a[2]);
    for (; i < (int32_t)macro_knob_n() && ed_n < 680u; i++) {
        pg = mk_nth((uint32_t)i, &e);
        ed_str(pg == was ? "" : pg == MK_MACROS ? "MACROS" : PAGES[pg].title, 40u);
        ed_str(mk_name(pg, e), 40u);
        was = pg;
    }
    return 1;
}
static int ed_menu_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t i, row, k;
    int32_t v, lo;
    if (cmd == ED_MENU_DESC) {
        ed_b(a[0]);
        if (a[0] >= ED_MENU_N) {
            ed_b(127);
            return 1;
        }
        row = ED_MENU[a[0]][0];
        if (n == 3u)
            return ed_menu_list(row, a);
        if (row == ED_BM) {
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
        if (row == ED_CHS) {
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
        if (row >= ED_MS) {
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
        if (row >= ED_MODS) {
            k = row - ED_MODS;
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(k < 2u ? (int32_t)mods_run_get(k) : (int32_t)fx_mode_get());
            ed_v(0);
            ed_v(2);
            ed_str(k < 2u ? MODS_NAME[k] : "EFFECTS", PV_LEN);
            ed_str("OFF", PV_LEN);
            if (k < 2u) {
                ed_str("FOLLOWS PATCH", PV_LEN);
                ed_str("KEEPS RUNNING", PV_LEN);
            } else {
                ed_str("PATCH", PV_LEN);
                ed_str("GLOBAL", PV_LEN);
            }
            ed_b(MTAB_MODULES);
            ed_str(MTAB_NAME[MTAB_MODULES], PV_LEN);
            return 1;
        }
        k = menu_n(row);
        lo = row == MI_TUNE ? TUNE_MIN : 0;
        ed_b(ED_MENU[a[0]][1]);
        ed_b(row == MI_TUNE ? EDM_TENTHS : MI_IS_MACRO(row) ? EDM_LIST : EDM_ENUM);
        ed_v((int32_t)menu_get(row) + lo);
        ed_v(lo);
        ed_v((int32_t)k - 1 + lo);
        ed_str(MI_NAME[row], PV_LEN);
        if (row == MI_TUNE)
            ed_str("Hz", PV_LEN);
        else if (MI_IS_MACRO(row))
            ed_str(menu_vname(row, menu_get(row)), 40u);
        else
            for (i = 0; i < k; i++)
                ed_str(menu_vname(row, i), PV_LEN);
        ed_b(MI_TAB[row]);
        ed_str(MTAB_NAME[MI_TAB[row]], PV_LEN);
        return 1;
    }
    if (cmd != ED_MENU_SET)
        return 0;
    (void)n;
    v = ed_rv(a + 1);
    for (i = 0; i < ED_MENU_N && ED_MENU[i][1] != a[0]; i++)
        ;
    if (i == ED_MENU_N) {
        ed_b(1); ed_b(a[0]); ed_v(v);
        return 1;
    }
    row = ED_MENU[i][0];
    if (row == ED_BM) {
        ms_sync();
        song.bm = (int16_t)clamp(v, 0, (int32_t)BM_N);
        ms_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.bm);
        return 1;
    }
    if (row == ED_CHS) {
        song.chs = (int16_t)clamp(v, 0, 1);
        ed_b(0);
        ed_b(a[0]);
        ed_v(song.chs);
        return 1;
    }
    if (row >= ED_MS) {
        ms_sync();
        song.ms[0] = (int16_t)clamp(v, 0, GP[G_WD].max);
        ms_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.ms[0]);
        return 1;
    }
    if (row >= ED_MODS) {
        k = row - ED_MODS;
        if (k < 2u)
            mods_run_put(k, (uint32_t)clamp(v, 0, 2));
        else
            fx_mode_put((uint32_t)clamp(v, 0, 2));
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(k < 2u ? (int32_t)mods_run_get(k) : (int32_t)fx_mode_get());
        return 1;
    }
    lo = row == MI_TUNE ? TUNE_MIN : 0;
    menu_put(row, (uint32_t)(clamp(v, lo, lo + (int32_t)menu_n(row) - 1) - lo));
#if LRRY_CDC
    if (row == MI_SERIAL)
        menu_serial_at = fm1_ms | 1u;
#endif
    ui.force = 1;
    ed_b(MI_PROJECT(row) ? 0u : menu_n(row) == 2u || ED_ROW_SERIAL(row) ? ed_menu_save() : ed_menu_defer());
    ed_b(a[0]);
    ed_v((int32_t)menu_get(row) + lo);
    return 1;
}
