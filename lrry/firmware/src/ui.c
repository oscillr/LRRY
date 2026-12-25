/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static void panel_setup(void);
static int up_used(uint32_t k);
static int up_load(uint32_t k);
static uint32_t up_count(void);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
static int ps_changed(uint32_t k);
static uint32_t ps_len(uint32_t k);
static int ps_save_trk(const track_t *t, uint32_t k, const char *name);
static void ps_name(uint32_t k, char *b);
static int ps_load_trk(track_t *t, uint32_t k);
static void ps_label(char *b, uint32_t k);
static void up_auto_name(char *b, uint32_t k);
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat);
static uint32_t up_cat(uint32_t k);
static int erase_data_run(void);
static uint32_t slot_of(const track_t *t);
static uint32_t slot_home(const track_t *t);
static void sl_name(uint32_t k, char *b);
static uint32_t sl_cat(uint32_t k);
static int sl_snd(uint32_t k, uint32_t *fk);
static int sl_load(uint32_t k);
static uint32_t up_gen;
static void patch_save_do(void);
static char save_nm[13] __attribute__((section(".pool")));
static void patch_restore_do(uint32_t k);
static void patch_restore_all_do(void);
#include "favorites.c"
#include "category.c"
#define ui_prefs (favorites.snd[15][30])
#define PREF_ANIM_OFF 2u
#define PREF_ACCEL 4u
#define PREF_SERIAL_OFF 64u
#define PREF_RESTORE_OFF 128u
#define ui_rec_prefs (favorites.snd[15][28])
#define PREF_REC 0xFF00u
#define PREF_SCALE_LEDS_OFF (0x80u << 8)
#define ui_prefs2 (favorites.snd[15][24])
#define PREF_X 0xFF0000u
#define PREF_PREVIEW (0x02u << 16)
#define PREF_CHORD_ADD (0x04u << 16)
#define PREF_MODE_RECALL (0x40u << 16)
#define PREF_CPU_OFF (0x10u << 16)
#define PREF_DEFAULTS (0x80u << 16)
#define ui_home_pg (favorites.snd[15][2])
#define ui_scale_set (favorites.snd[15][3])
#define ui_root_set (favorites.snd[15][4])
enum { HP_MORPH, HP_COUNT };
static uint8_t first_boot_pending;
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    return f == RP_LEVEL ? (v == 0u ? 1u : v == 1u ? 0u : 2u) : v;
}
static void rp_apply(void)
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
#define ui_algo_set (favorites.snd[15][29])
#define ui_morph_set (&favorites.snd[15][12])
#define ui_morph_cfg (favorites.snd[15][8])
#define ui_midi_p1 (favorites.snd[15][0])
static void draw_gaps(uint32_t y, uint32_t h);

static uint8_t sync_reload;

#define ACC T_THEME
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME)
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
#define Y_HEAD 0
#define H_HEAD 24
#define Y_LABEL 28
#define Y_SEP_END 72
#define CARD_W 57
#define CARD_H 44
#define CARD_X(c) (3 + 59 * (int32_t)(c))
static uint8_t grid_on;
#define Y_GRAPH (grid_on == 16 ? UT_A_GR_Y : grid_on == 6 ? 86 : grid_on == 5 || grid_on == 15 ? UT_T2_GR_Y : grid_on ? 27 : 76)
#define H_GRAPH (grid_on == 16 ? UT_A_GR_H : grid_on == 7 ? UT_T4_MUTE_Y + UT_T4_MUTE_H - 27 : grid_on == 6 ? 112 : grid_on == 5 ? UT_T2_GR_H : grid_on == 15 ? UT_T8E_H : grid_on == 3 ? 120 : grid_on ? 76 : 122)
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t page;
    uint8_t fam_last[FAM_COUNT];
    uint8_t bank;
    uint8_t cursor;
    uint8_t entry_open;
    uint8_t hot_col, hot_t;
    uint8_t menu;
    uint8_t menu_sel;
    uint8_t menu_row[8];
    uint16_t menu_scroll;
    uint32_t menu_sig, home_t0;
    uint8_t force;
    uint8_t msg_t;
    uint32_t patch_hi_t0;
    uint8_t bpm_t;
    uint8_t act;
    uint32_t rec_t0;
    uint32_t save_t0;
    uint8_t confirm;
    uint8_t confirm_trk;
    uint8_t svs;
    uint8_t ppick;
    uint16_t ev_row;
    uint8_t ev_step, ev_id;
    uint16_t ev_keep;
    uint8_t ev_vel;
    uint8_t uboot;
    uint32_t ly_t0;
    uint8_t ly;
    uint8_t layer;
    uint8_t lock;
    uint16_t pg_down;
    uint32_t layer_sig;
    char msg[48];
    char msg2[48];
    uint32_t enc_t[NE];
    char col[4][64];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    struct {
        char from[7];
        uint8_t t0;
        int8_t dir;
        uint8_t sig;
    } roll[5];
    struct {
        int8_t acc[4];
        uint8_t fired[4];
        uint32_t t[4];
    } mg;
    uint8_t tap_n;
    uint32_t tap_t[4];
    uint8_t mset_seen[3], mset_ok, mset_dirty;
    uint32_t mset_t;
    uint8_t mix_seen[2], mix_ok;
    uint8_t play_go; uint32_t play_t0, play_last;
    uint8_t mode_seen, mode_ok;
    struct {
        uint8_t on;
        uint8_t pick, id;
        volatile uint8_t io[2];
    } ml;
} ui;

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_USER, CF_LOAD_PAT,
       CF_INIT_SOUND, CF_CLEAR_MOTION, CF_RESTORE_ALL, CF_OVR_PSLOT,
       CF_SAVE_OVER, CF_ERASE_ALL, CF_HOLD_PSLOT };

#define ui_scr (favorites.snd[15][27])
#define ui_idle (favorites.snd[15][10])
#define MODS_SHIFT 1u
#define ui_notes_off (favorites.snd[15][23])
#define NOTES_OFF_BIT 0x01u
static uint32_t notes_show_on(void) { return (ui_notes_off & NOTES_OFF_BIT) == 0u; }
#if LRRY_VELO
#define KEYVEL_ON_BIT 0x40u
#define AFTERT_OFF_BIT 0x80u
static uint32_t keyvel_on(void) { return (ui_idle & KEYVEL_ON_BIT) != 0u; }
static uint32_t aftert_on(void) { return (ui_idle & AFTERT_OFF_BIT) == 0u; }
#define ui_sense_type (favorites.snd[15][22])
static uint32_t keyvel_type(void) { uint32_t t = ui_sense_type & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
static uint32_t aftert_type(void) { uint32_t t = (ui_sense_type >> 3) & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
#endif
static uint32_t mods_get(void) { return ((uint32_t)ui_idle >> MODS_SHIFT) & MODS_ALL; }
#define ui_runkeep (favorites.snd[15][23])
#define RUNKEEP_SHIFT 1u
static uint32_t mods_keep_get(void) { return ((uint32_t)ui_runkeep >> RUNKEEP_SHIFT) & 3u; }
static void mods_apply(void)
{
    mods_off = (uint8_t)mods_get();
    mods_keep = (uint8_t)(mods_keep_get() & ~(mods_get() & 3u));
}
static uint32_t mods_run_get(uint32_t k)
{
    if ((mods_get() >> k) & 1u)
        return 0;
    return (mods_keep_get() >> k) & 1u ? 2u : 1u;
}
static void mods_put(uint32_t bit, uint32_t off)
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
static void mods_run_put(uint32_t k, uint32_t v)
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
static uint32_t fx_mode_get(void) { return mods_get() & MODS_SENDS ? 0u : mods_get() & MODS_FXGLOB ? 2u : 1u; }
static void fx_mode_put(uint32_t v)
{
    mods_put(MODS_FXGLOB, v == 2u);
    mods_put(MODS_SENDS, v == 0u);
}
static int16_t *fxp_ptr(uint32_t i) { uint32_t id = FXP_ID[i]; return id == G_BM ? &song.bm : id == G_WD ? &song.ms[0] : &song.g[id]; }
static void fxp_get(uint8_t *b)
{
    for (uint32_t i = 0; i < NFXP; i++)
        b[i] = FXP_ID[i] == G_DMIX ? (uint8_t)FX_CHAIN : (uint8_t)clamp(*fxp_ptr(i), 0, 255);
}
static void fxp_defaults(uint8_t *b)
{
    for (uint32_t i = 0; i < NFXP; i++)
        b[i] = (uint8_t)GP[FXP_ID[i]].def;
}
static void fxp_put(const uint8_t *b)
{
    if (fx_mode_get() == 2u)
        return;
    for (uint32_t i = 0; i < NFXP; i++) {
        const param_desc_t *d = &GP[FXP_ID[i]];
        *fxp_ptr(i) = FXP_ID[i] == G_DMIX ? (int16_t)FX_CHAIN : (int16_t)param_fit(d, (int32_t)b[i]);
    }
}
static const char *const MODS_NAME[3] = {"ARP", "SEQ", "EFFECTS"};
static const char *const MODS_FULL[3] = {"MODULES: ARP OFF", "MODULES: SEQ OFF", "MODULES: EFFECTS OFF"};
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
static int page_fx_part(const page_t *pg)
{
    return pg->fam == FAM_FX && pg->scope == SC_TRACK;    
}
static uint32_t off_module(const page_t *pg)
{
    uint32_t b = 0;
    if (pg->scope == SC_FXSUM)
        b = MODS_SENDS;
    else if ((pg->fam == FAM_GLO || pg->fam == FAM_FX) && pg->scope == SC_GLOBAL)
        b = mods_of(1, pg->id[0]) == MODS_SENDS ? MODS_SENDS : 0u;
    else if (page_fx_part(pg))
        b = MODS_SENDS;
    else if (pg->fam == FAM_ARP)
        b = MODS_ARP;
    else if (pg->fam == FAM_SEQ && pg->graph != GR_SEQHELP && pg->graph != GR_TEMPO)
        b = MODS_SEQ;
    else if (pg->graph == GR_PATS)
        b = MODS_SEQ;
    return mods_off & b;
}
#define SCR_DEF 0u
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;
    uint8_t eat;
    uint32_t idle;
    uint32_t t;
    uint32_t eat_t;
} scrn;
static uint32_t scr_get(void)
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)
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
static void scr_wake_now(void)
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved)
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;
    kb_asleep = 0;
    return 0;
}
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)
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
    ui.msg_t = 0;
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;
static const page_t *cur_page(void) { return page_over ? page_over : &PAGES[ui.page]; }
static void presets_turn(int32_t s);

enum { LAYER_NONE, LAYER_RES, LAYER_GLO, LAYER_EDIT, LAYER_SEQ, LAYER_REC,
       LAYER_LFO, LAYER_ENV, LAYER_ARP,
       LAYER_FX,
       LAYER_N };
static uint32_t off_layer(uint32_t l) { return l == LAYER_ARP ? (mods_off & MODS_ARP) : l == LAYER_SEQ ? (mods_off & MODS_SEQ) : 0u; }
static void draw_layer(void);
static int glo_pg(void);
static uint32_t midi_ch_get(void);
static const char *layer_head(void);
static int layer_locked(void);
static void layer_foot_title(char *nm, char *ct);
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

static int page_twin_sub(uint32_t i)
{
    return PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == XW_BASE + X_TW_KTRK;
}
static int page_empty(const page_t *pg);
static int page_visible(uint32_t i)
{
    if (PAGES[i].scope == SC_MODS || PAGES[i].scope == SC_MIDI || PAGES[i].graph == GR_MORPHSET)
        return 0;
    if (PAGES[i].fam == FAM_FX && ((PAGES[i].scope != SC_TRACK && PAGES[i].scope != SC_GLOBAL) || page_fx_part(&PAGES[i])))
        return 0;
    if (PAGES[i].fam == FAM_FX && ((!LRRY_FX_SENDS && PAGES[i].scope == SC_GLOBAL && (PAGES[i].id[0] == G_CRATE || PAGES[i].id[0] == G_DMODE || PAGES[i].id[0] == G_PINGSPREAD || PAGES[i].id[0] == G_RTYPE || PAGES[i].id[0] == G_SHPITCH))))
        return 0;
    if (page_empty(&PAGES[i]))
        return 0;
    if (PAGES[i].graph == GR_SMIX && PAGES[i].id[0] == XW_BASE + X_DBLVL)
        return XV(TSEL, X_DBTYPE) != 0;
    if (PAGES[i].graph == GR_SMIX && PAGES[i].id[0] == XW_BASE + X_DALVL)
        return XV(TSEL, X_DATYPE) != 0;
    if (page_twin_sub(i))
        return twin_on(TSEL);
    return 1;
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_visible(i))
            return i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

#ifndef ANN_HOOKED
static int ann_wire_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; return -1; }
#endif
#include "announce.c"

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
static void ui_refresh(void)
{
    if (!ui.force)
        ui.force = 2;
}
#define MSG_NOFILE "\x01"

static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || transport_req == 1u || seq_counting();
    fm1_irq_on();
    return busy;
}

static uint32_t lock_id(uint32_t k)
{
    static const uint8_t HOME_KNOB[4] = {P_MF_CUTOFF, P_MF_RES, P_ATK, P_REL};
    uint32_t id = HOME_KNOB[k & 3u];
    return id < 256u && motion_param(id) && mod_lock_ok(TSEL, id) ? id : 0xFFu;
}

static uint8_t pl_pend_on;
static void ev_enter(void);
static void page_entered(void)
{
    const page_t *pg;
    pg = cur_page();
    if (pg->graph == GR_EVENTS)
        ev_enter();
    song.seq_mode = pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;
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

static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

static uint32_t page_next(int32_t dir)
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
    if (cur_page()->fam == fam) {
        ui.page = (uint8_t)page_next(1);
    } else if (fam == FAM_SAVE) {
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

static void go_main_to(uint32_t want)
{
    ui.page = (uint8_t)page_first(FAM_TRK);
    (void)want;
    ui.fam_last[FAM_TRK] = ui.page;
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    page_entered();
}
static void go_main(void) { go_main_to(ui_home_pg < HP_COUNT ? ui_home_pg : HP_MORPH); }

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
            return;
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

static void home_tap(void)
{
    uint32_t i = ui.page + 1u;
    if (cur_page()->fam != FAM_TRK) {
        go_main();
    } else if (i < NPAGES && PAGES[i].fam == FAM_TRK) {
        open_family(FAM_TRK);
    } else {
        go_main_to(HP_MORPH);
    }
}

static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n)
            return 0;
    return 1;
}

enum { UNDO_SOUND = 1, UNDO_PAT = 2, UNDO_MOT = 4 };
static struct {
    uint8_t has;
    uint8_t keep;
    uint8_t what;
    uint8_t preset, user, patn;
    int16_t p[P_COUNT];
    uint8_t fx[NFXP];
    step_t step[NSTEP];
    motion_store_t motion_backup;
    uint32_t after;
    uint32_t pat;
    uint32_t t_ms;
} undo __attribute__((section(".pool")));
static uint8_t undo_depth;
static uint32_t pat_sig;
static uint8_t pat_last;
static uint8_t load_mo;
static uint8_t hold_keep;

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)
{
    uint8_t id[2] = {t->preset, t->user};
    uint8_t fx[NFXP];
    uint32_t h, k = 0u;
    fxp_get(fx);
    h = fnv(fnv(fnv(steps_sig(t), t->p, P_COUNT * sizeof t->p[0]), id, 2), fx, NFXP);
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
static uint32_t motion_sig(const track_t *t)
{
    uint32_t h = 2166136261u, k = 0u;
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}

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
        pl_pend_on = 0;
    if (undo_depth++)
        return;
    hold_keep = (uint8_t)arp_hold(t);
    motion_restore(t);
    if (undo.keep && undo.has && !(undo.what & UNDO_MOT) && track_sig(t) == undo.after) {
        undo.what |= (uint8_t)what;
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
    if (load_mo & 1u) {
        (void)mod_legacy_move(t);
        mod_preselect(t);
    }
    mod_compact(t);
    if (load_mo & 1u) {
        ui.patch_hi_t0 = fm1_ms ? fm1_ms : 1u;
        t->p[P_PAN] = 0;
        morph_rebase(t);
        {
            uint32_t k;
            for (k = 0; k < MACRO_N; k++)
                lrry_macro[k] = 0;
        }
        lrry_sweep_snap = 1;
        if ((load_mo & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
    }
    motion_rebase(t);
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static void load_extend(track_t *t)
{
    if (undo.keep && undo.has && !(undo.what & UNDO_MOT) && fm1_ms - undo.t_ms < 1500u) {
        undo.after = track_sig(t);
        undo.t_ms = fm1_ms;
    }
}

static uint32_t undo_mot_tag;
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
static void step_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT | UNDO_PAT); }
static void motion_undo_done(track_t *t)
{
    undo.after = edit_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static int param_kept(uint32_t i);
static uint32_t scale_pack(void)
{
    return 0x80u | ((uint32_t)scale_g & 15u) | (offscale_g == OS_PLAY ? 0x40u : 0u) | (uint32_t)(root_g % 12) << 8;
}
static uint32_t scale_last = 0xFFFFFFFFu;
static void scale_sync(void)
{
    uint32_t ram = scale_pack(), by = (ui_scale_set & 0x80u) ? (ui_scale_set & 0xCFu) | (uint32_t)ui_root_set << 8 : 0x80u;
    if (ram != scale_last && scale_last != 0xFFFFFFFFu) {
        scale_gen++;
        ui_scale_set = (uint8_t)(ram & 0xFFu);
        ui_root_set = (uint8_t)(ram >> 8);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (by != ram || scale_last == 0xFFFFFFFFu) {
        scale_g = (int16_t)(by & 15u);
        offscale_g = (uint8_t)((by & 0x40u) ? OS_PLAY : OS_SNAP);
        root_g = (int16_t)((by >> 8) % 12u);
        scale_gen++;
    }
    scale_last = scale_pack();
}
#define ui_ms_set (&favorites.snd[15][18])
#define MS_TAG 0xB7u
static uint32_t ms_last = 0xFFFFFFFFu;
static uint32_t ms_pack(void) { return (uint32_t)song.ms[0] | (uint32_t)song.bm << 16; }
static uint8_t ms_glob = 0xFFu;
static void ms_sync(void)
{
    uint8_t *b = ui_ms_set;
    if (fx_mode_get() != 2u) {
        song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);
        song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
        ms_last = ms_pack();
        ms_glob = 0;
        wd_sel = (uint8_t)song.ms[0];
        return;
    }
    if (ms_glob == 0u) {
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
    uint32_t m = b[0] == MS_TAG && b[3] >= 1u && b[3] <= BM_N + 1u ? b[3] - 1u : (uint32_t)BM_DEF;
    song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);
    song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
    ram = ms_pack();
    if (ms_last != 0xFFFFFFFFu && ram != ms_last) {
        b[0] = (uint8_t)MS_TAG, b[1] = (uint8_t)song.ms[0], b[2] = 0, b[3] = (uint8_t)(song.bm + 1);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ram != (w | m << 16) || ms_last == 0xFFFFFFFFu) {
        song.ms[0] = (int16_t)w;
        song.bm = (int16_t)m;
    }
    ms_last = ms_pack();
    wd_sel = (uint8_t)song.ms[0];
}
static int param_kept_on(const track_t *t, uint32_t i) { (void)t; return param_kept(i) || (i == P_AHOLD && hold_keep); }
static void ds_seq_back(track_t *t);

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
    fm1_irq_off();
    if (undo.what & UNDO_SOUND) {
        uint8_t pr = t->preset, u = t->user;
        panic_req |= 1u;
        t->preset = undo.preset;
        t->user = undo.user;
        undo.preset = pr;
        undo.user = u;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept_on(t, i) || (i >= P_AMODE && i <= P_AORDER)) {
                int16_t v = t->p[i];
                t->p[i] = undo.p[i];
                undo.p[i] = v;
            }
        {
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
    undo.keep = 0;
    if (undo.what & UNDO_SOUND)
        morph_rebase(t);
    if (t == TSEL)
        sync_reload = 1;
    ui_message("UNDO/REDO");
    ui.force = 1;
}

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

static uint32_t pat_count(void) { return PS_SLOTS; }

static void pat_label(uint32_t n, char *tag, char *name)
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

static int pat_needs_confirm(const track_t *t)
{
    return !seq_is_empty(t) && steps_sig(t) != pat_sig;
}

static uint32_t pat_pick(void)
{
    uint32_t n = pat_count();
    return ui.ppick < n ? ui.ppick : n - 1u;
}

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
    pat_last = (uint8_t)(pat_pick() + 1u);
    pat_sig = steps_sig(TSEL);
    ui_say("SAVED ", l);
    ui.force = 1;
}
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE && i != P_KTRK && i != P_TW_RES && i != P_DA_DRIVE && i != P_TRANS) ||    
           i == P_CHRD || i == P_VOIC || i == P_SQNT || i == P_SDIR;
}

_Static_assert(P_AORDER == P_AMODE + 7, "the arp's eight ids in a row");
static uint8_t ds_lent;
static int16_t ds_arp_was[8], ds_arp_set[8];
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
        int16_t nb[8];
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
        if (hold_keep)
            nb[P_AHOLD - P_AMODE] = (int16_t)(hold_keep == 1u && !nb[0] ? 2 : hold_keep);
        memcpy(a, nb, sizeof nb);
        memcpy(ds_arp_set, a, sizeof ds_arp_set);
        ds_lent = 1;
    }
}

static const uint8_t DS_KEYID[2] = {P_CHRD, P_VOIC};
static uint8_t ds_klent;
static int16_t ds_key_was[2], ds_key_set[2];
static void ds_keys(track_t *t, const ds_sound_t *s, const int16_t *ov)
{
    uint32_t i;
    if (ds_kept)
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

static void apply_preset_to(track_t *t, uint32_t pi)
{
    uint32_t n = ds_count(), i;
    const ds_sound_t *s;
    load_begin(t, UNDO_SOUND);
    panic_req |= 1u;
    panic_keep |= 1u;
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    t->preset = (uint8_t)(n ? pi % n : 0u);
    s = ds_get(t->preset);
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept_on(t, i))
            t->p[i] = param_desc_of(i)->def;
    ext_defaults(t);
    if (s)
        ds_put(s, t->p, 0);
    {
        uint8_t fx[NFXP];
        uint32_t has = (uint32_t)ds_fx(t->preset, fx);
        if (!has)
            fxp_defaults(fx);
        fx_chain_conv(t->p, fx, has);
        fxp_put(fx);
    }
    ds_arp(t, s, 0);
    ds_keys(t, s, 0);
    if (!ds_kept && !(mods_keep & MODK_SEQ))
        ds_seq_back(t);
    load_end(t);
}

#ifndef IRQW_BEGIN
#define IRQW_BEGIN() ((void)0)
#define IRQW_END(k) ((void)0)
#endif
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

static void init_sound(void)
{
    init_sound_of(TSEL);
    TSEL->p[P_KTRK] = TP[P_KTRK].def;
    TSEL->p[P_FE_FLT] = 40;
    TSEL->p[P_BGUARD] = 1;
}

#define ui_lcat (favorites.snd[15][11])
#define LIST_N (1u + CAT_N)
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
static int list_fav(uint32_t k) { return favorite_has(k); }
static int list_keep(uint32_t k)
{
    uint32_t m = list_mode();
    return m == 1u ? list_fav(k) : m ? sl_cat(k) == m - 1u : 1;
}
static uint32_t track_cat(const track_t *t)
{
    uint32_t s = slot_of(t);
    return s < UP_SLOTS ? sl_cat(s) : preset_cat(t->preset);
}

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
static uint32_t preset_at(uint32_t n)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (list_keep(k) && !n--) return k;
    return UP_SLOTS;
}
static void preset_go(uint32_t n);
#define PL_SETTLE_MS 150u
static uint16_t pl_pend;
static uint32_t pl_pend_t;
static int32_t accel(uint32_t role, int32_t s, int32_t range);
static uint32_t pl_cursor(uint32_t *total)
{
    uint32_t n, pos = preset_pos(&n);
    *total = n;
    if (pl_pend_on && pl_pend < n)
        return pl_pend;
    return pos < n ? pos : 0xFFFFFFFFu;
}
static void pl_go(uint32_t i)
{
    pl_pend_on = 0;
    preset_go(i);
}
static void pl_commit(void)
{
    uint32_t total;
    if (!pl_pend_on)
        return;
    (void)pl_cursor(&total);
    if (pl_pend < total)
        pl_go(pl_pend);
    pl_pend_on = 0;
}
static void pl_poll(void)
{
    if (!pl_pend_on)
        return;
    if (cur_page()->graph != GR_BROWSE || ui.menu)
        pl_pend_on = 0;
    else if ((int32_t)(fm1_ms - pl_pend_t) >= 0)
        pl_commit();
}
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
    t = (int32_t)cur + s;
    t = t < 0 ? 0 : t >= (int32_t)total ? (int32_t)total - 1 : t;
    pl_pend_on = 1;
    pl_pend = (uint16_t)t;
    pl_pend_t = fm1_ms + PL_SETTLE_MS;
    ui_refresh();
}
static uint32_t pl_cursor_slot(void)
{
    uint32_t total, cur = pl_cursor(&total);
    return cur < total ? preset_at(cur) : UP_SLOTS;
}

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

static int32_t preset_pat_hint(void)
{
    return -1;
}

static void preset_hinted(void)
{
    int32_t h;
    if ((h = preset_pat_hint()) >= 0)
        ui.ppick = (uint8_t)h;
    ui_refresh();
}

static void preset_go(uint32_t n)
{
    uint32_t k = preset_at(n);
    if (k < UP_SLOTS)
        sl_load(k);
    preset_hinted();
}

static void sound_label(const track_t *t, char *b);
static void pc_recall(uint32_t prog, uint32_t bank)
{
    if (bank > 1u || prog >= UP_SLOTS)
        return;
    (void)sl_load(prog);
    sync_reload = 1;
    ui_refresh();
}
static void pc_poll(void)
{
    while (pcq_r != pcq_w) {
        uint32_t q = pcq_buf[pcq_r % PCQ_N];
        pcq_r = (uint8_t)(pcq_r + 1u);
        pc_recall((q >> 8) & 0x7Fu, q >> 16);
    }
}

static void preset_step(int32_t direction)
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
    s = (int32_t)cur + s;
    preset_go((uint32_t)(s < 0 ? 0 : s >= (int32_t)total ? (int32_t)total - 1 : s));
}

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

#include "ui_events.c"
#include "midi_learn.c"
#include "macro_knobs.c"

static int go_id(uint32_t id) { return id == G_CLRSEQ || id == G_INITSND; }

static uint32_t act_cols(void)
{
    const page_t *pg = cur_page();
    uint32_t c, m = 0;
    if (pg->graph == GR_EVENTS) return 16u;
    if (pg->graph == GR_TOOLS) return up_count() ? 7u : 3u;
    if (pg->graph == GR_PATS)
        return 6u;
    if (pg->scope == SC_GLOBAL)
        for (c = 0; c < 4u; c++)
            if (go_id(pg->id[c]))
                m |= 1u << c;
    return m;
}

static uint32_t act_col(void)
{
    if (cur_page()->graph == GR_EVENTS) return 5u;
    return cur_page()->graph == GR_PATS && !ui.act ? 2u : ui.act;
}

static const char *act_name(uint32_t c)
{
    uint32_t id = cur_page()->id[c & 3u];
    if (cur_page()->graph == GR_EVENTS) return ev_act_name();
    if (cur_page()->graph == GR_TOOLS) {
        static const char *const actions[] = {"CLEAR", "INIT", "REVERT", ""};
        return actions[c & 3u];
    }
    if (cur_page()->graph == GR_PATS)
        return c == 2u ? "SAVE" : "ON";
    return id == G_CLRSEQ ? "CLEAR" : "INIT";
}

static int act_ready(void)
{
    uint32_t c = act_col(), s = 0u, id;
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_EVENTS) return ev_act_ready();
    if (cur_page()->graph == GR_TOOLS)
        return c == 0u ? !seq_is_empty(TSEL) || motion_count(TSEL) : c == 1u ? 1 : up_count() > 0u;
    if (cur_page()->graph == GR_PATS) {
        if (c == 2u) return 1;
        return pat_last != pat_pick() + 1u || steps_sig(TSEL) != pat_sig;
    }
    id = cur_page()->id[c & 3u];
    if (id == G_CLRSEQ)
        return !seq_is_empty(TSEL);
    return 1;
}
