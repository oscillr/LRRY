/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum {
#if LRRY_VELO
       MI_KEYVEL,
       MI_AFTERT,
#endif
       MI_ALGO,
       MI_TUNE,
       MI_CLICK, MI_CLKLVL, MI_COUNTIN, MI_CHADD, MI_PREVIEW,
       MI_RSMART, MI_RARP, MI_RPITCH,
       MI_MACRO1, MI_MACRO2, MI_MACRO3, MI_MACRO4,
       MI_ARP, MI_SEQ, MI_EFFECTS,
       MI_P1CH, MI_MIDIIN,
       MI_MLEARN,
       MI_COLOR, MI_LEDS, MI_SCLLED, MI_ANIM, MI_SCROFF, MI_NOTESLEFT, MI_CPU,
       MI_ACCEL, MI_HOLD,
       MI_RESTORE, MI_PANEL,
#if LRRY_CDC
       MI_SERIAL,
#endif
#if LRRY_TEST_MODE
       MI_TEST,
#endif
       MI_ABOUT, MI_ERASE,
       MI_COUNT };
#define MI_IS_MACRO(row) ((row) >= MI_MACRO1 && (row) <= MI_MACRO4)
static int menu_valued(uint32_t row);
#if LRRY_TEST_MODE
#define MI_READONLY(row) ((row) == MI_TEST || (row) == MI_ABOUT)
#else
#define MI_READONLY(row) ((row) == MI_ABOUT)
#endif
#define MI_OPENS(row) ((row) == MI_MLEARN)
static int menu_valued(uint32_t row) { return row < MI_COUNT && row != MI_PANEL && row != MI_ERASE && !MI_READONLY(row) && !MI_OPENS(row); }
#define MI_PROJECT(row) ((row) == MI_TUNE || (row) == MI_MIDIIN || ((row) >= MI_RSMART && (row) <= MI_RPITCH))
static void midi_ch_put(uint32_t ch);
static const char *const MI_NAME[MI_COUNT] = {
#if LRRY_VELO
                                              "KEY VELOCITY", "AFTERTOUCH",
#endif
                                              "ALGORITHM", "TUNE",
                                              "CLICK", "CLICK LEVEL", "COUNT-IN", "STEP KEYS", "STEP PREVIEW",
                                              "MORPH SMART", "MORPH ARP", "MORPH PITCH", "MACRO KNOB 1", "MACRO KNOB 2", "MACRO KNOB 3", "MACRO KNOB 4",
                                              "ARP", "SEQ", "EFFECTS",
                                              "CHANNEL", "MIDI IN", "MIDI LEARN",
                                              "COLOR", "LEDS", "SCALE LEDS", "ANIMATION", "SCREEN OFF", "NOTES LEFT", "CPU METER",
                                              "KNOB ACCEL", "BUTTON HOLD",
                                              "RESTORE LAST", "BUTTON MAP",
#if LRRY_CDC
                                              "USB SERIAL",
#endif
#if LRRY_TEST_MODE
                                              "TEST",
#endif
                                              "ABOUT", "ERASE DATA"};
static const char *const MI_LABEL[MI_COUNT] = {
    [MI_LEDS] = "LIGHTS", [MI_SCLLED] = "SCALE LIGHTS",
    [MI_ALGO] = "ALGORITHM KNOB",
    [MI_RSMART] = "SMART", [MI_RARP] = "ARP", [MI_RPITCH] = "PITCH",
    [MI_RESTORE] = "RESTORE LAST\n",
    [MI_ACCEL] = "KNOB ACCELERATION",
#if LRRY_CDC
    [MI_SERIAL] = "USB SERIAL\nDEVELOPER CONSOLE"
#endif
};
static const char *menu_label(uint32_t row)
{
    return row >= MI_COUNT ? "" : MI_LABEL[row] ? MI_LABEL[row] : MI_NAME[row];
}
enum { MTAB_PLAYING, MTAB_RECORDING, MTAB_MORPH, MTAB_MODULES, MTAB_MIDI, MTAB_SYSTEM, MTAB_COUNT };
#define MTAB_LIST MTAB_COUNT
#define MPAGE_UNITS 8u
static const char *const MTAB_NAME[MTAB_COUNT] = {"PLAYING", "RECORDING", "MORPH", "MODULES", "MIDI", "SYSTEM"};
static const uint8_t MI_TAB[MI_COUNT] = {
#if LRRY_VELO
    MTAB_PLAYING, MTAB_PLAYING,
#endif
    MTAB_PLAYING, MTAB_PLAYING,
    MTAB_RECORDING, MTAB_RECORDING, MTAB_RECORDING, MTAB_RECORDING, MTAB_RECORDING,
    MTAB_MORPH, MTAB_MORPH, MTAB_MORPH, MTAB_MORPH, MTAB_MORPH, MTAB_MORPH, MTAB_MORPH,
    MTAB_MODULES, MTAB_MODULES, MTAB_MODULES,
    MTAB_MIDI, MTAB_MIDI, MTAB_MIDI,
    MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, 0xFFu,
    MTAB_SYSTEM, MTAB_SYSTEM,
    MTAB_SYSTEM, 0xFFu,
#if LRRY_CDC
    MTAB_SYSTEM,
#endif
#if LRRY_TEST_MODE
    MTAB_SYSTEM,
#endif
    MTAB_SYSTEM,
    MTAB_SYSTEM,
};
#define TUNE_N ((uint32_t)(TUNE_MAX - TUNE_MIN + 1))
typedef char mtab_fits_ui[sizeof ui.menu_row >= MTAB_COUNT ? 1 : -1];
static uint32_t mtab_first(uint32_t t)
{
    uint32_t i = 0;
    while (i < MI_COUNT && MI_TAB[i] != t)
        i++;
    return i;
}
static uint32_t mtab_end(uint32_t t)
{
    uint32_t i = MI_COUNT;
    while (i && MI_TAB[i - 1u] != t)
        i--;
    return i;
}
static int menu_shown(uint32_t row)
{
    return row < MI_COUNT && MI_TAB[row] < MTAB_COUNT && !(row == MI_EFFECTS && !LRRY_FX_SENDS);
}
#define MR_LX 16
#define MR_VR 224
#define MENU_VAL_GAP 8
static uint32_t menu_units(uint32_t row)
{
    const char *l = menu_label(row);
    if (!menu_shown(row))
        return 0;
    if (row == MI_ALGO)
        return 2u;
    if (MI_IS_MACRO(row))
        return text_w(&AF_M, l) + MENU_VAL_GAP + text_w(&AF_M, macro_knob_name(row - MI_MACRO1)) > MR_VR - MR_LX ? 2u : 1u;
    while (*l && *l != '\n')
        l++;
    return *l ? 2u : 1u;
}
static uint32_t menu_place(uint32_t row, uint32_t *unit)
{
    uint32_t i = mtab_first(MI_TAB[row % MI_COUNT]), pg = 0, u = 0, n;
    for (;; i++) {
        n = menu_units(i);
        if (n && u + n > MPAGE_UNITS) {
            pg++;
            u = 0;
        }
        if (i >= row % MI_COUNT)
            break;
        u += n;
    }
    if (unit)
        *unit = u;
    return pg;
}
static uint32_t mtab_pages(uint32_t t)
{
    return menu_place(mtab_end(t) - 1u, 0) + 1u;
}
typedef struct { uint8_t row; uint32_t bit; const char *name[2]; } menu_flag_t;
static const menu_flag_t MENU_FLAGS[] = {
    {MI_ACCEL, PREF_ACCEL, {"OFF", "ON"}},
#if LRRY_CDC
    {MI_SERIAL, PREF_SERIAL_OFF, {"ON", "OFF"}},
#endif
    {MI_RESTORE, PREF_RESTORE_OFF, {"ON", "OFF"}},
    {MI_SCLLED, PREF_SCALE_LEDS_OFF, {"AUTO", "OFF"}},
    {MI_PREVIEW, PREF_PREVIEW, {"OFF", "ON"}},
    {MI_CPU, PREF_CPU_OFF, {"ON", "OFF"}},
    {MI_CHADD, PREF_CHORD_ADD, {"WRITE", "ADD"}},
};
static const char *const HOLD_N[4] = {"0.3 s", "0.4 s", "0.5 s", "0.6 s"};
static const char *const CLICK_N[3] = {"OFF", "REC", "ON"};
static const char *const CLKLVL_N[3] = {"LOW", "MID", "HIGH"};
static const char *const COUNTIN_N[3] = {"OFF", "1 BAR", "2 BARS"};
static const char *const SCROFF_N[5] = {"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"};
static const char *const ANIM_N[3] = {"ON", "OFF", "IDLE"};
static const uint8_t ANIM_ORD[3] = {1, 0, 2};

#if LRRY_CDC
static uint32_t menu_serial_at;
#endif
static void usb_serial_apply(void)
{
#if LRRY_CDC
    if (menu_serial_at && fm1_ms - (menu_serial_at & ~1u) < 200u)
        return;
    menu_serial_at = 0;
#if LRRY_BENCH
    usb_cdc_switch(LRRY_CDC_DEFAULT);
#else
    usb_cdc_switch(LRRY_CDC_DEFAULT && !(ui_prefs & PREF_SERIAL_OFF));
#endif
#endif
}
static const menu_flag_t *menu_flag(uint32_t row)
{
    uint32_t i;
    for (i = 0; i < NELEM(MENU_FLAGS); i++)
        if (MENU_FLAGS[i].row == row)
            return &MENU_FLAGS[i];
    return 0;
}

#define ALGO_AMOUNT 0u
#define ALGO_FADER 1u
#define ALGO_DST0 2u
#define ALGO_N_MAX (ALGO_DST0 + MD_N)
static int algo_dst_ok(uint32_t d)
{
    uint32_t id;
    if (d == 0u || d >= MD_N || mod_dst_removed(0, (int32_t)d))
        return 0;
    id = mod_lock_id(d);
    return id != 0u && id < MOTION_VBASE;
}
static uint32_t algo_list(uint8_t *c)
{
    uint32_t n = 0, i;
    c[n++] = ALGO_FADER;
    c[n++] = ALGO_AMOUNT;
    for (i = 1; i < MD_N; i++)
        if (algo_dst_ok(MDST_ORDER[i]))
            c[n++] = (uint8_t)(ALGO_DST0 + MDST_ORDER[i]);
    return n;
}
static uint32_t algo_code(void)
{
    uint32_t b = ui_algo_set, c = b & 0x7Fu;
    if (!(b & 0x80u) || (c >= ALGO_DST0 && (c - ALGO_DST0 >= MD_N || !algo_dst_ok(c - ALGO_DST0))))
        return ALGO_FADER;
    return c;
}
static const char *algo_name(uint32_t c, int one)
{
    static char b[32];
    uint32_t i;
    if (c == ALGO_AMOUNT)
        return "MORPH AMOUNT";
    if (c == ALGO_FADER)
        return "MORPH";
    str_cpy(b, mod_dst_name(TSEL, (int32_t)(c - ALGO_DST0)), sizeof b);
    for (i = 0; one && b[i]; i++)
        if (b[i] == '\n')
            b[i] = ' ';
    return b;
}
static uint32_t algo_index(uint32_t c)
{
    uint8_t l[ALGO_N_MAX];
    uint32_t n = algo_list(l), i;
    for (i = 0; i < n; i++)
        if (l[i] == c)
            return i;
    return 0;
}
static uint32_t algo_at(uint32_t v)
{
    uint8_t l[ALGO_N_MAX];
    uint32_t n = algo_list(l);
    return l[v < n ? v : 0u];
}

static uint32_t menu_n(uint32_t row)
{
#if LRRY_VELO
    if (row == MI_KEYVEL || row == MI_AFTERT)
        return SC_TYPE_N + 1u;
#endif
    if (row == MI_ALGO) {
        uint8_t l[ALGO_N_MAX];
        return algo_list(l);
    }
    return row == MI_COLOR ? NPALETTES : (row >= MI_CLICK && row <= MI_COUNTIN) ? 3u :
           row == MI_HOLD ? 4u : row == MI_LEDS ? LEDS_COUNT : row == MI_SCROFF ? NELEM(SCROFF_N) :
           row == MI_TUNE ? TUNE_N : row == MI_ANIM ? 3u :
           MI_IS_MACRO(row) ? macro_knob_n() :
           row == MI_P1CH ? 16u :
           row == MI_ARP || row == MI_SEQ || row == MI_EFFECTS ? 3u : 2u;
}
static uint32_t menu_get(uint32_t row)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t i = 0;
    if (f)
        return ((ui_prefs | (uint32_t)ui_rec_prefs << 8 | (uint32_t)ui_prefs2 << 16) & f->bit) != 0;
    switch (row) {
    case MI_COLOR: return settings.palette % NPALETTES;
    case MI_HOLD: return settings_hold % 4u;
    case MI_SCROFF: return scr_get();
    case MI_ANIM: return ui_prefs & PREF_ANIM_OFF ? 1u : (ui_idle & 1u) ? 2u : 0u;
    case MI_ALGO: return algo_index(algo_code());
    case MI_RSMART: return !(morph.cfg & MC_WILD);
    case MI_RARP: return (morph.cfg & MC_ARP) != 0u;
    case MI_RPITCH: return (morph.cfg & MC_PIT) != 0u;
    case MI_MACRO1: case MI_MACRO2: case MI_MACRO3: case MI_MACRO4: return macro_knob_index(row - MI_MACRO1);
    case MI_P1CH: return midi_ch_get();
    case MI_MIDIIN: return song.g[G_ROUTE] == 1;
    case MI_ARP: case MI_SEQ: return mods_run_get(row - MI_ARP);
    case MI_EFFECTS: return fx_mode_get();
    case MI_NOTESLEFT: return notes_show_on();
#if LRRY_VELO
    case MI_KEYVEL: return keyvel_on() ? 1u + keyvel_type() : 0u;
    case MI_AFTERT: return aftert_on() ? 1u + aftert_type() : 0u;
#endif
    case MI_CLICK: case MI_CLKLVL: case MI_COUNTIN: return rp_get(row - MI_CLICK);
    case MI_TUNE: return (uint32_t)((song.g[G_TUNE] >= TUNE_MIN && song.g[G_TUNE] <= TUNE_MAX ? song.g[G_TUNE] : TUNE_DEF) - TUNE_MIN);
    case MI_LEDS:
        while (i + 1u < LEDS_COUNT && LEDS_MENU[i] != settings_leds)
            i++;
        return i;
    }
    return 0;
}
static const char *menu_vname(uint32_t row, uint32_t v)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t pg, e;
    if (f)
        return f->name[v & 1u];
    switch (row) {
    case MI_COLOR: return UI_PALETTES[v % NPALETTES].name;
    case MI_HOLD: return HOLD_N[v & 3u];
    case MI_CLICK: return CLICK_N[v % 3u];
    case MI_CLKLVL: return CLKLVL_N[v % 3u];
    case MI_COUNTIN: return COUNTIN_N[v % 3u];
    case MI_SCROFF: return SCROFF_N[v % NELEM(SCROFF_N)];
    case MI_ANIM: return ANIM_N[v % 3u];
#if LRRY_VELO
    case MI_KEYVEL: case MI_AFTERT: {
        static const char *const TYPE_N[6] = {"OFF", "SOFTER", "SOFT", "NORMAL", "HARD", "HARDER"};
        return TYPE_N[v % 6u];
    }
#endif
    case MI_NOTESLEFT: return v & 1u ? "ON" : "OFF";
    case MI_RSMART: case MI_RARP: case MI_RPITCH: return v & 1u ? "ON" : "OFF";
    case MI_MACRO1: case MI_MACRO2: case MI_MACRO3: case MI_MACRO4: pg = mk_nth(v, &e); return pg == MK_NONE ? "" : mk_name(pg, e);
    case MI_MIDIIN: return v & 1u ? "ANY CHANNEL" : "OWN CHANNEL";
    case MI_ARP: case MI_SEQ: return v == 0u ? "OFF" : v == 1u ? "ON" : "KEEPS RUNNING";
    case MI_EFFECTS: return v == 0u ? "OFF" : v == 1u ? "PATCH" : "GLOBAL";
    case MI_P1CH: {
        static char b[PV_LEN];
        fmt_int(b, (int32_t)v + 1);
        return b;
    }
    case MI_ALGO: return algo_name(algo_at(v), 1);
    case MI_LEDS: return LEDS_NAME[LEDS_MENU[v % LEDS_COUNT]];
    case MI_TUNE: {
        static char b[8];
        fmt_fix(b, (int32_t)(v % TUNE_N) + TUNE_MIN, 1);
        return b;
    }
    }
    return "";
}
static void menu_put(uint32_t row, uint32_t v)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t pg, e;
    if (f) {
        if (f->bit & PREF_X)
            ui_prefs2 = (uint8_t)(v ? ui_prefs2 | f->bit >> 16 : ui_prefs2 & ~(f->bit >> 16));
        else if (f->bit & PREF_REC)
            ui_rec_prefs = (uint8_t)(v ? ui_rec_prefs | f->bit >> 8 : ui_rec_prefs & ~(f->bit >> 8));
        else
            ui_prefs = (uint8_t)(v ? ui_prefs | f->bit : ui_prefs & ~f->bit);
        return;
    }
    switch (row) {
    case MI_COLOR:
        settings.palette = v;
        palette_set(v);
        ui.force = 1;
        break;
    case MI_HOLD: settings_hold = (uint8_t)v; break;
    case MI_SCROFF: scr_put(v); break;
    case MI_ANIM:
        ui_prefs = (uint8_t)(v == 1u ? ui_prefs | PREF_ANIM_OFF : ui_prefs & ~PREF_ANIM_OFF);
        ui_idle = (uint8_t)(v == 2u ? ui_idle | 1u : ui_idle & ~1u);
        break;
    case MI_LEDS: settings_leds = LEDS_MENU[v]; break;
#if LRRY_VELO
    case MI_KEYVEL:
        ui_idle = (uint8_t)(v ? ui_idle | KEYVEL_ON_BIT : ui_idle & ~KEYVEL_ON_BIT);
        if (v)
            ui_sense_type = (uint8_t)((ui_sense_type & ~7u) | (v <= SC_TYPE_N ? v : SC_TYPE_NORMAL + 1u));
        sense_enable(v != 0u);
        sense_vel_type_set(keyvel_type());
        break;
    case MI_AFTERT:
        ui_idle = (uint8_t)(v ? ui_idle & ~AFTERT_OFF_BIT : ui_idle | AFTERT_OFF_BIT);
        if (v)
            ui_sense_type = (uint8_t)((ui_sense_type & ~(7u << 3)) | ((v <= SC_TYPE_N ? v : SC_TYPE_NORMAL + 1u) << 3));
        sense_at_enable(v != 0u);
        sense_at_type_set(aftert_type());
        break;
#endif
    case MI_NOTESLEFT: ui_notes_off = (uint8_t)(v ? ui_notes_off & ~NOTES_OFF_BIT : ui_notes_off | NOTES_OFF_BIT); break;
    case MI_ALGO: ui_algo_set = (uint8_t)(0x80u | algo_at(v)); break;    
    case MI_CLICK: case MI_CLKLVL: case MI_COUNTIN: rp_put(row - MI_CLICK, v); break;
    case MI_TUNE: song.g[G_TUNE] = (int16_t)((int32_t)v + TUNE_MIN); break;
    case MI_RSMART: case MI_RARP: case MI_RPITCH:
        (void)morph_do(row == MI_RSMART ? MQ_SMART : row == MI_RARP ? MQ_ARP : MQ_PITCH, v & 1u);
        break;
    case MI_MACRO1: case MI_MACRO2: case MI_MACRO3: case MI_MACRO4: pg = mk_nth(v, &e); if (pg != MK_NONE) mk_put(row - MI_MACRO1, pg, e); break;
    case MI_P1CH: midi_ch_put(v); break;
    case MI_MIDIIN: song.g[G_ROUTE] = (int16_t)(v & 1u); break;
    case MI_ARP: case MI_SEQ: mods_run_put(row - MI_ARP, v); break;
    case MI_EFFECTS: fx_mode_put(v); break;
    }
}
static uint32_t menu_step(uint32_t row, int32_t s)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t v = menu_get(row), n = menu_n(row);
    if (row == MI_TUNE)
        return (uint32_t)clamp((int32_t)v + s, 0, (int32_t)n - 1);
    if (row == MI_ANIM)
        return ANIM_ORD[clamp((int32_t)ANIM_ORD[v % 3u] + (s > 0) - (s < 0), 0, 2)];
    if (f && str_eq(f->name[0], "ON"))
        s = -s;
    if (s > 0)
        return v + 1u < n ? v + 1u : row == MI_COLOR ? 0u : v;
    if (s < 0)
        return v ? v - 1u : row == MI_COLOR ? n - 1u : 0u;
    return v;
}
