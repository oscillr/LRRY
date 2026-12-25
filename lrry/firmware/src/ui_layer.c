/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "ui_tools.c"
enum { LK_HOLD, LK_SET, LK_QUICK };
typedef struct {
    uint8_t btn, kind, fam;
    const char *head;
    const char *name, *tag;
} layer_t;
static const layer_t LAYERS[LAYER_N] = {
    {0, 0, 0, "", "", ""},
    {0, 0, 0, "", "", ""},
    {B_GLO, LK_QUICK, FAM_HOME, "QUICK GLO", "GLO", ""},
    {B_EDIT, LK_SET, FAM_EDIT, "QUICK EDIT", "EDIT", "SET"},    
    {B_SEQ, LK_SET, FAM_SEQ, "QUICK SEQ", "SEQ", "TOOLS"},
    {B_REC, LK_SET, FAM_HOME, "QUICK REC", "REC", "SET"},
    {B_LFO, LK_QUICK, FAM_LFO, "QUICK LFO", "LFO", ""},
    {B_ENV, LK_QUICK, FAM_ENV, "QUICK ENV", "ENV", ""},
    {B_ARP, LK_QUICK, FAM_ARP, "QUICK ARP", "ARP", ""},
    {B_FX, LK_QUICK, FAM_FX, "QUICK FX", "FX", ""},
};
static const uint8_t LY_KC[LAYER_N] = {0, 0, KC_GLO, KC_EDIT, KC_SEQ, KC_REC, KC_LFO, KC_ENV, KC_ARP, KC_FX};
static const page_t LY_SEQ = {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SGATE, 0xFF}};
static const page_t LY_Q[5] = {
    {"EDIT", FAM_EDIT, SC_TRACK, GR_NONE, {P_MF_CUTOFF, P_TW_CUTOFF, P_DA_DRIVE, XW_BASE + X_DBDRV}},
    {"LFO", FAM_LFO, SC_TRACK, GR_NONE, {P_LRATE, P_LD_FLT, P_L2RATE, XW_BASE + X_TW_LFO2}},
    {"ENV", FAM_ENV, SC_TRACK, GR_NONE, {P_ATK, P_REL, P_FE_FLT, P_FE_DEC}},
    {"ARP", FAM_ARP, SC_TRACK, GR_NONE, {P_AMODE, P_ARATE, P_AGATE, P_AOCT}},
    {"FX", FAM_FX, SC_TRACK, GR_NONE, {P_CHOR, P_DLY, P_REV, 0xFF}},
};
static const page_t LY_GLO = {"GLO", FAM_GLO, SC_TRACK, GR_NONE, {XW_BASE + X_O1LVL, XW_BASE + X_O2LVL, XW_BASE + X_SUBLVL, XW_BASE + X_NZLVL}};
static page_t ly_qp;
static uint32_t ly_q(uint32_t l) { return l == LAYER_EDIT ? 0u : l == LAYER_LFO ? 1u : l == LAYER_ENV ? 2u : l == LAYER_ARP ? 3u : l == LAYER_FX ? 4u : 5u; }
static const page_t *ly_page(uint32_t l)
{
    uint32_t q = ly_q(l);
    if (q > 4u) {
        if (l == LAYER_GLO) {
            ly_qp = LY_GLO;
            return &ly_qp;
        }
        return l == LAYER_SEQ ? &LY_SEQ : 0;
    }
    ly_qp = LY_Q[q];
    if (q == 1u) {
        if (TSEL->p[P_LSYNC])
            ly_qp.id[0] = P_LSYNC;
        if (TSEL->p[P_L2SYNC])
            ly_qp.id[2] = P_L2SYNC;
    }
    return &ly_qp;
}
static const char *page_card_name(const page_t *pg, uint32_t s)
{
    static const char *const SN[3] = {"SUB WAVE", "SUB OCTAVE", "NOISE TYPE"};
    static const char *const FSP[2] = {"MULTI FILTER\nPAN", "TWIN FILTER\nPAN"};
    static const char *const TN[4] = {"OSC 1 COARSE", "OSC 1 FINE", "OSC 2 COARSE", "OSC 2 FINE"};
    const char *t = pg->title;
    s &= 3u;
    if (pg->scope == SC_GLOBAL && pg->fam == FAM_GLO && pg->id[0] == GP_TPAN && s < 2u)
        return FSP[s];
    if (pg->scope != SC_TRACK)
        return 0;
    if (pg->fam != FAM_EDIT && pg->fam != FAM_FX)
        return 0;
    if (str_eq(t, "TUNING"))
        return TN[s];
    if (str_eq(t, "SUB + NOISE") && s < 3u)
        return SN[s];
    if (str_eq(t, "DIRT A") && s == 1u)
        return XV(TSEL, X_DATYPE) == LRRY_DIRT_CRUSH ? "BITS" : 0;
    if (str_eq(t, "DIRT B") && s == 1u)
        return XV(TSEL, X_DBTYPE) == LRRY_DIRT_CRUSH ? "BITS" : 0;
    return 0;
}
static const char *smix_name(const page_t *pg, uint32_t id, uint32_t s);
static const char *quick_label(const page_t *pg, uint32_t s)
{
    static const char *const OL[4] = {"OSC 1 LEVEL", "OSC 2 LEVEL", "SUB LEVEL", "NOISE LEVEL"};
    static const char *const FL[4] = {"MULTI CUTOFF", "TWIN CUTOFF", "DIRT A DRIVE", "DIRT B DRIVE"};
    if (pg != &ly_qp)
        return page_card_name(pg, s);
    if (ly_qp.id[0] == XW_BASE + X_O1LVL)
        return OL[s & 3u];
    if (ly_qp.id[0] == P_MF_CUTOFF)
        return s == 2u && XV(TSEL, X_DATYPE) == LRRY_DIRT_CRUSH ? "DIRT A BITS" : s == 3u && XV(TSEL, X_DBTYPE) == LRRY_DIRT_CRUSH ? "DIRT B BITS" : FL[s & 3u];
    if (ly_qp.id[0] == P_CHOR)
        return s == 0u ? "CHORUS MIX" : s == 1u ? "DELAY MIX" : s == 2u ? "REVERB MIX" : 0;
    if (ly_qp.id[1] == P_LD_FLT && ly_qp.id[3] == XW_BASE + X_TW_LFO2 && (s == 1u || s == 3u))
        return s == 1u ? "MULTI\nCUTOFF" : "TWIN\nCUTOFF";
    return 0;
}
static int ly_keys(uint32_t l) { return l && LAYERS[l % LAYER_N].kind != LK_QUICK && l != LAYER_EDIT; }
static int ly_lock(uint32_t l) { return l && LAYERS[l % LAYER_N].kind != LK_QUICK; }
static uint32_t ly_seen(uint32_t l) { return LAYERS[l % LAYER_N].kind == LK_QUICK ? 1u : 1u << l; }
#define LY_OPEN 2u
#define LY_COMBO 4u
#define LY_DEAD 8u
#define layer_seen (favorites.snd[15][31])

static struct {
    uint8_t l, trk, loaded, oct;
    uint8_t cook;
    uint8_t rp_dirty;
    uint8_t qid[4];
    int16_t v[9];
    uint8_t quiet;
    uint32_t quiet_t;
    uint8_t dt_l, dt_hint, dtap;
    uint32_t dt_ms;
    struct { uint8_t page, act, seq, fam[FAM_COUNT], rec, go; } nv;
} lys;
#define LY_QUIET_MS 250u
#define LY_DTAP_MS 300u

static int layer_allowed(void) { return !ui.menu && !ui.confirm && !ui.uboot && !name_on(); }
static uint32_t ly_bit(uint32_t l) { return 1u << panel.btn[LAYERS[l].btn]; }
static uint32_t ly_down(uint32_t l) { return l && ((fm1_in.buttons & ly_bit(l)) != 0u || ui.lock == l); }
static uint32_t layer_bits(void)
{
    uint32_t l, m = 0;
    for (l = LAYER_GLO; l < LAYER_N; l++)
        if (ly_keys(l))
            m |= ly_bit(l);
    return m;
}
static uint32_t layer_btn(void) { return LAYERS[ui.layer % LAYER_N].btn; }
static const char *layer_head(void) { return LAYERS[ui.layer % LAYER_N].head; }
static void layer_foot_title(char *nm, char *ct)
{
    const layer_t *l = &LAYERS[ui.layer % LAYER_N];
    str_cpy(nm, l->name, 12);
    ct[0] = 0;
}
static uint32_t layer_open(void) { return ui.ly && (ui.ly_t0 & LY_OPEN) && ly_down(ui.ly) && layer_allowed() ? ui.ly : 0u; }
static int layer_set_open(void)
{
    return layer_open() && LAYERS[layer_open()].kind == LK_SET;
}
static uint32_t layer_held(void) { return ui.ly && ly_down(ui.ly) && layer_allowed(); }
static int glo_pg(void) { return layer_allowed() && (cur_page()->graph == GR_GLO || cur_page()->graph == GR_SMIX); }

static void layer_masks(void)
{
    uint32_t m = !layer_allowed() || (ui.ly && (ui.ly_t0 & LY_DEAD)) ? 0u
               : ui.ly ? (ly_keys(ui.ly) ? ly_bit(ui.ly) : 0u) : layer_bits() & ~fm1_in.buttons;
    kb_mask = m;
    kb_lock = (uint8_t)(m && ui.lock ? 1u : 0u);
}

static void layer_arm(uint32_t pressed, uint32_t now)
{
    uint32_t l;
    if (ui.ly)
        return;
    for (l = LAYER_GLO; l < LAYER_N; l++)
        if (pressed & ly_bit(l)) {
            ui.ly = (uint8_t)l;
            ui.ly_t0 = (now & ~15u) | 1u | (layer_allowed() ? 0u : LY_DEAD);
            lys.dtap = lys.dt_l == l && fm1_ms - lys.dt_ms <= LY_DTAP_MS;
            lys.dt_l = 0;
            return;
        }
}

static void layer_let_go(uint32_t quiet)
{
    if (lys.rp_dirty) {
        lys.rp_dirty = 0;
        settings_save();
    }
    if (quiet) {
        lys.quiet = 1;
        lys.quiet_t = fm1_ms;
    }
    ui.ly_t0 = 0;
    ui.ly = 0;
    ui.lock = 0;
}

static void layer_lock_input(uint32_t pressed)
{
    uint32_t keep = 1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if (lys.dt_l && (pressed & ~ly_bit(lys.dt_l)))
        lys.dt_l = 0;
    if (!ui.lock)
        return;
    if (pressed & ly_bit(ui.lock))
        ui.lock = 0;
    else if (pressed & ~keep)
        layer_let_go(1);
}
static int layer_locked(void) { return ui.lock && ui.layer == ui.lock; }

static void layer_opened(uint32_t l);
static void layer_lock(uint32_t l, uint32_t now)
{
    ui.page = lys.nv.page;
    memcpy(ui.fam_last, lys.nv.fam, sizeof ui.fam_last);
    ui.act = lys.nv.act;
    song.seq_mode = lys.nv.seq;
    ui.entry_open = 0;
    if (lys.dt_hint || l == LAYER_REC)
        ui.msg_t = 0;
    if (l == LAYER_REC) {
        song.rec = lys.nv.rec;
        if (lys.nv.go && transport_req == 1u)
            transport_req = 0;
        else if (lys.nv.go && (song.playing || seq_counting()))
            transport_req = 2;
        ui.force = 1;
    }
    ui.lock = (uint8_t)l;
    ui.ly_t0 = (now & ~15u) | 1u | LY_OPEN;
    ui.force = 1;
    layer_opened(l);
}

static void layer_opened(uint32_t l)
{
    uint32_t k;
    if (!(layer_seen & ly_seen(l))) {
        layer_seen |= (uint8_t)ly_seen(l);
        settings_save();
    }
    if (lys.dt_hint && ui.msg_t && ui.msg[0] == 'H' && ui.msg[5] == '[') {
        ui.msg_t = 0;
        lys.dt_hint = 0;
    }
    lys.l = (uint8_t)l;
    lys.trk = 0u;
    lys.loaded = 0;
    lys.cook = 0;
    if (l == LAYER_SEQ || l == LAYER_REC) {
        memcpy(tl_open.step, TSEL->step, sizeof tl_open.step);
        motion_snapshot_track(TSEL, &tl_open.mo);
    }
    for (k = 0; k < 4u; k++)
        lys.v[k] = l == LAYER_SEQ ? TSEL->p[P_SLEN + k] : 0;
    if (l == LAYER_EDIT)
        for (k = 0; k < 4u; k++) {
            lys.qid[k] = ly_page(l)->id[k];
            lys.v[4u + k] = ly_page(l)->id[k] == 0xFFu ? 0 : TSEL->p[ly_page(l)->id[k]];
        }
    lys.v[8] = song.g[G_BPM];
    if (l == LAYER_REC)
        lys.v[0] = ui_rec_prefs;
}

static uint32_t layer_gesture(uint32_t now, uint32_t combo)
{
    uint32_t *t0 = &ui.ly_t0, l = ui.ly;
    if (!l)
        return 0;
    if (!layer_allowed()) {
        *t0 |= LY_DEAD;
        ui.lock = 0;
    }
    if (ly_down(l)) {
        if (!(*t0 & (LY_OPEN | LY_DEAD)) &&
            (combo || now - (*t0 & ~15u) >= (uint32_t)HOLD_MS[settings_hold % 4u] * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= LY_OPEN | (combo ? LY_COMBO : 0u);
            layer_opened(l);
        }
        return 0;
    }
    l = *t0 & (LY_OPEN | LY_DEAD) || combo ? 0u : l;
    if (l && lys.dtap) {
        lys.dtap = 0;
        layer_lock(l, now);
        return 0;
    }
    layer_let_go(*t0 & LY_OPEN || combo);
    return l;
}

static int layer_knobs_quiet(void)
{
    if (lys.quiet && fm1_ms - lys.quiet_t >= LY_QUIET_MS)
        lys.quiet = 0;
    return layer_allowed() && (ui.ly || ui.layer || lys.quiet);
}

static void layer_show(void)
{
    uint32_t show = layer_allowed() ? (layer_open() ? layer_open() : kb_layer ? ui.layer : 0u) : 0u;
    if (show != ui.layer) {
        ui.layer = (uint8_t)show;
        ui.force = 1;
    }
}

static void layer_tap(uint32_t l)
{
    uint8_t m = ui.msg_t;
    int acted;
    lys.nv.page = ui.page;
    lys.nv.act = ui.act;
    lys.nv.seq = song.seq_mode;
    memcpy(lys.nv.fam, ui.fam_last, sizeof lys.nv.fam);
    lys.nv.rec = song.rec;
    if (l == LAYER_REC) {
        uint32_t idle = !song.playing && !seq_counting() && transport_req != 1u;
        acted = !rec_tap();
        lys.nv.go = (uint8_t)(idle && transport_req == 1u);
    } else {
        acted = page_tap(LAYERS[l].btn);
    }
    lys.dt_hint = 0;
    (void)m;
    if (!acted && !name_on() && !ui.confirm && !ui.menu && ly_lock(l)) {
        lys.dt_l = (uint8_t)l;
        lys.dt_ms = fm1_ms;
    }
}

static int quick_put_back(void)
{
    uint32_t k;
    int d = 0;
    for (k = 0; k < 4u; k++)
        if (lys.qid[k] != 0xFFu && TSEL->p[lys.qid[k]] != lys.v[4u + k]) {
            TSEL->p[lys.qid[k]] = lys.v[4u + k];
            d = 1;
        }
    return d;
}

static void tools_key(uint32_t p)
{
    const char *m;
    char n[4];
    if (!tl_cell(p))
        return;
    if (!(m = tl_do(TSEL, p)))
        return;
    if (p == TL_COOK && lys.cook < 99u) {
        lys.cook++;
        fmt_int(n, lys.cook);
        ui_say("COOKED ", n);
    } else {
        ui_message(m);
    }
    lys.loaded = 1;
    ui.force = 1;
}

static const uint8_t RL_F[3] = {RP_CLICK, RP_COUNTIN, RP_LEVEL};
static const char *const RL_LABEL[3] = {"CLICK", "COUNT", "LEVEL"};
static const uint8_t RL_ICON[3] = {ICON_TEMPO, ICON_TIME, ICON_LEVEL};
static const char *rl_name(uint32_t r, uint32_t v)
{
    return (r == 0u ? CLICK_N : r == 1u ? COUNTIN_N : CLKLVL_N)[v % 3u];
}
static void rec_set(uint32_t r, uint32_t v)
{
    if (v == rp_get(RL_F[r]))
        return;
    rp_put(RL_F[r], v);
    lys.rp_dirty = 1;
}
static const char W_NOTE[16] = {'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G'};

static void layer_key(uint32_t l, uint32_t k)
{
    uint32_t p = key_place(k);
    if (l == LAYER_SEQ) {
        if (!key_black(k))
            tools_key(p);
    }
}
static void layer_keys(uint32_t keys)
{
    uint32_t k, l = layer_open() ? layer_open() : ui.layer ? ui.layer : 0u;
    for (k = 0; keys && k < 27u; k++)
        if ((keys >> k) & 1u)
            layer_key(l, k);
}

static int layer_quick_reset(uint32_t l, uint32_t k)
{
    uint32_t dn = (fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u, up = (fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u;
    uint8_t pg = ui.page;
    int r;
    if (kr_on[k]) {
        if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
            kr_t[k] = fm1_ms;
            return 1;
        }
        kr_on[k] = 0;
    }
    if (ly_q(l) > 4u || !dn || up)
        return 0;
    ui.page = (uint8_t)page_first(LAYERS[l].fam);
    page_over = ly_page(l);
    r = knob_reset(k);
    page_over = 0;
    ui.page = pg;
    if (!r)
        return 0;
    oct_mod = 1;
    kr_on[k] = 1;
    kr_t[k] = fm1_ms;
    return 1;
}
static void rec_clear_ask(void);
static void layer_knob(uint32_t k, int32_t s)
{
    uint32_t l = layer_open();
    if (l && off_layer(l)) {
        if (kr_on[k]) {
            if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
                kr_t[k] = fm1_ms;
                return;
            }
            kr_on[k] = 0;
        }
        layer_let_go(1);
        off_knob(k, s);
        return;
    }
    if (l && layer_quick_reset(l, k))
        return;
    if (l == LAYER_REC) {
        if (k < 3u)
            rec_set(k, (uint32_t)clamp((int32_t)rp_get(RL_F[k]) + s, 0, 2));
        else if (s)
            rec_clear_ask();
    } else if (l) {                                      
        uint8_t pg = ui.page;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        edit_param(k, s);
        page_over = 0;
        ui.page = pg;
    }
}

static int layer_glo_held(void) { return ui.ly == LAYER_GLO && ly_down(LAYER_GLO) && layer_allowed(); }
static int layer_glo_oct(uint32_t b)
{
    uint32_t k = b == B_OCTUP;
    int16_t m;
    if (ui.ly != LAYER_GLO || !ly_down(LAYER_GLO) || !layer_allowed())
        return 0;
    if (!(ui.ly_t0 & (LY_OPEN | LY_DEAD))) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(LAYER_GLO);
    } else {
        ui.ly_t0 |= LY_COMBO;
    }
    if (k)
        return 1;
    m = (int16_t)!trk.p[P_MUTE];
    ml_knob(&trk, P_MUTE);
    trk.p[P_MUTE] = m;
    ui_say("", m ? "MUTE" : "UNMUTE");
    ui.force = 1;
    return 1;
}

static int layer_play(void)
{
    return 0;
}

static void layer_oct_open(uint32_t pressed)
{
    uint32_t l = ui.ly, oct = 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if ((pressed & oct) && l && !(ui.ly_t0 & (LY_OPEN | LY_DEAD)) && layer_held() &&
        LAYERS[l].kind == LK_SET) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(l);
    }
}

static uint32_t layer_oct(uint32_t pressed, uint32_t oct)
{
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP], k, mine;
    if (layer_set_open())
        lys.oct |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    mine = oct & lys.oct;
    if ((mine & 1u) && !oct_mod) {
        if (lys.l == LAYER_EDIT) {
            if (quick_put_back())
                ui_message("VALUES PUT BACK");
        } else if (lys.l == LAYER_SEQ || lys.l == LAYER_REC) {
            track_t *t = &trk;
            {
                if (lys.loaded) {
                    tl_undo_take(t);
                    memcpy(t->step, tl_open.step, sizeof t->step);
                    if (motion_replace_track(t, &tl_open.mo))
                        motion_full = 1;
                }
                if (lys.l == LAYER_REC) {
                    lys.rp_dirty |= (uint8_t)(ui_rec_prefs != (uint8_t)lys.v[0]);
                    ui_rec_prefs = (uint8_t)lys.v[0];
                    rp_apply();
                } else {
                    for (k = 0; k < 4u; k++)
                        t->p[P_SLEN + k] = lys.v[k];
                }
                lys.loaded = 0;
                lys.cook = 0;
                ui_message(lys.l == LAYER_REC ? "REC PUT BACK" : "SEQUENCE PUT BACK");
            }
        }
    }
    lys.oct &= (uint8_t)(((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1);
    return oct & ~mine;
}

static int glo_sounding(void) { return !trk.p[P_MUTE]; }
static int rec_clearable(void) { return !seq_is_empty(TSEL) || motion_count(TSEL) != 0u; }
static void rec_clear_ask(void)
{
    if (!rec_clearable()) {
        ui_message("NOTHING TO CLEAR");
        return;
    }
    lys.loaded = 1;
    confirm_open(CF_CLEAR_SEQ, 0u);
}
static uint32_t layer_leds(uint32_t *br)
{
    uint32_t k, m = 0, n = 0, l = ui.layer;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), b = (uint32_t)key_black(k), on = 0, can = 0;
        if (l == LAYER_SEQ) {
            can = !b && tl_cell(p);
        }
        m |= on << k;
        n |= (can & !on) << k;
    }
    if (br)
        *br = n;
    return m;
}

#define LC_X(c) (6 + 58 * (int32_t)(c))
#define LC_W 54
#define LC_H 42
enum { LS_OFF, LS_SEL, LS_HELD, LS_WAIT, LS_DIM, LS_MUTE };

static uint16_t lc_fill(uint32_t st, uint16_t *ink)
{
    *ink = st == LS_DIM ? T_DIM : T_TEXT;
    if (st == LS_MUTE) {
        *ink = T_INK;
        return T_KEY;
    }
    if (st == LS_HELD) {
        *ink = T_BG;
        return T_ACCENT;
    }
    if (st == LS_SEL || st == LS_WAIT) {
        *ink = T_INK;
        return T_THEME;
    }
    return T_BG;
}
static uint16_t lc_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill)
{
    { CV_HL(x, y, w, h); cv_rrect(x, y, w, h, 4, fill, T_BG); }
    return fill;
}
#include "ui_boxes.c"
#define GC_W 88
#define GC_X(k) (6 + 140 * (int32_t)(k))
#define GM_X 98
#define GM_W 44
#define GM_Y 4
#define GM_H 92
#define GM_BY 9
#define GM_BH 76
#define GM_U0 112
#define GM_UHOT 224
#define GM_UCLIP 237
#define GM_CLIP_A 29205
#define GM_HOLD_MS 1200u
#define GM_LAMP_MS 1500u
static struct {
    int32_t lvl, hold;
    uint32_t hold_t, clip_t, t;
    uint32_t sig;
    uint8_t seen;
} gm;
static int32_t gm_units(int32_t a)
{
    static const uint8_t F[16] = {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15};
    int32_t lg = 0;
    if (a < 16)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    return lg * 16 + (int32_t)F[((a << 4) >> lg) & 15];
}
static int32_t gm_px(int32_t u16)
{
    return clamp((u16 / 16 - GM_U0) * GM_BH / 128, 0, GM_BH);
}
static void glo_meter_step(void)
{
    uint32_t now = fm1_ms, dt = now - gm.t;
    gm.t = now;
    if (!gm.seen || dt > 200u)
        dt = 33u;
    {
        int32_t a = trk.peak, u;
        trk.peak = 0;
        if (!glo_sounding())
            a = 0;
        u = gm_units(a) * 16;
        gm.lvl = u > gm.lvl ? u : gm.lvl - (int32_t)(dt * 3u >> 1);
        if (gm.lvl < 0)
            gm.lvl = 0;
        if (u >= gm.hold) {
            gm.hold = u;
            gm.hold_t = now;
        } else if (now - gm.hold_t > GM_HOLD_MS) {
            gm.hold -= (int32_t)(dt * 3u >> 1);
            if (gm.hold < gm.lvl)
                gm.hold = gm.lvl;
        }
        if (a >= GM_CLIP_A)
            gm.clip_t = now | 1u;
        if (gm.clip_t && now - gm.clip_t > GM_LAMP_MS)
            gm.clip_t = 0;
    }
    gm.seen = 1;
}
static uint16_t gm_zone(int32_t u16)
{
    uint16_t c = u16 / 16 >= GM_UCLIP ? T_REC : u16 / 16 >= GM_UHOT ? T_ACCENT : T_PTHEME;
    return c != T_PTHEME && ux_cr(c, T_PTHEME) < 160u ? T_TEXT : c;
}
static void glo_meters(void)
{
    static const int8_t DB[5] = {0, -12, -24, -36, -48};
    static const char *const DBN[5] = {"0", "-12", "-24", "-36", "-48"};
    uint32_t i;
    uint32_t sig = 0x6D5u;
    int32_t px, hp;
    {
        px = gm_px(gm.lvl);
        hp = gm_px(gm.hold);
        sig = (sig * 33u + (uint32_t)px) * 33u + (uint32_t)hp;
        sig = sig * 33u + (gm.clip_t != 0u) + (uint32_t)gm_zone(gm.hold) * 7u + glo_sounding() * 3u;
    }
    sig += ux.gen * 4099u + (uint32_t)T_BG * 131u;
    if (!ui.force && sig == gm.sig)
        return;
    gm.sig = sig;
    cv_begin(GM_W, GM_H, T_BG);
    cv_bg = T_BG;
    for (i = 0; i < 5u; i++) {
        int32_t y = GM_BY + GM_BH - (DB[i] + 48) * GM_BH / 48;
        cv_text_in(12, y - AF_S_CAP_Y - AF_S_CAP_H / 2, 20, &AF_S, DBN[i], T_MID, T_BG);
    }
    {
        int32_t x = 0, yb = GM_BY + GM_BH, z1 = GM_BH * (GM_UHOT - GM_U0) / 128, z2 = GM_BH * (GM_UCLIP - GM_U0) / 128, n;
        { CV_HL(x, GM_BY, 12, GM_BH); cv_rect(x, GM_BY, 12, GM_BH, T_RAISE);            }
        n = px < z1 ? px : z1;
        if (n > 0)
            { CV_HL(x, yb - n, 12, n); cv_rect(x, yb - n, 12, n, glo_sounding() ? T_PTHEME : T_DIM); }
        if (px > z1)
            cv_rect(x, yb - (px < z2 ? px : z2), 12, (px < z2 ? px : z2) - z1, gm_zone(GM_UHOT * 16));
        if (px > z2)
            cv_rect(x, yb - px, 12, px - z2, gm_zone(GM_UCLIP * 16));
        cv_rect(x, yb - z1, 12, 1, T_BG);
        cv_rect(x, yb - z2, 12, 1, T_BG);
        if (hp > 0)
            cv_rect(x, yb - hp - (hp < GM_BH ? 1 : 0), 12, 2, gm_zone(gm.hold) == T_PTHEME ? T_TEXT : gm_zone(gm.hold));
        cv_rect(x, GM_BY - 1, 12, 1, T_BG);
        cv_rect(x, 0, 12, 6, gm.clip_t ? gm_zone(GM_UCLIP * 16) : T_RAISE);
    }
    cv_blit(GM_X, Y_GRAPH + GM_Y);
}
static void glo_mute_cards(void)
{
    {
        uint32_t mu = trk.p[P_MUTE] != 0, kc = KC_OCTDN;
        int32_t x = UT_T4_X0, y = UT_T4_MUTE_Y - Y_GRAPH, kx;
        uint16_t fill = mu ? T_PTHEME : T_BG, ink = mu ? T_INK : T_TEXT, grey = mu ? T_INK : ux_mix(T_BASE_P1, T_TEXT, UT_GREY_PCT);
        char lb[8] = "MUTE";
        { CV_HL(x, y, UT_T4_W, UT_T4_MUTE_H); cv_rrect(x, y, UT_T4_W, UT_T4_MUTE_H, UT_T4_R, fill, T_BG); }
        cv_text_on(x + UT_T4_PAD, y + UT_TY(S, UT_T4_LBL_BASE), &AF_S, lb, grey, fill);
        kx = cv_text_on(x + UT_T4_PAD, y + UT_TY(M, UT_T4_HOLD_BASE), &AF_M, "Hold", ink, fill) + UT_T4_KEY_GAP;
        cv_keycap(kx, y + UT_T4_HOLD_BASE - KC_H + 2, KC_GLO, T_KEY, T_KINK, fill);
        kx = cv_text_on(x + UT_T4_PAD, y + UT_TY(M, UT_T4_PRESS_BASE), &AF_M, "and press", ink, fill) + UT_T4_KEY_GAP;
        cv_keycap(kx, y + UT_T4_PRESS_BASE - KC_H + 2, kc, T_KEY, T_KINK, fill);
    }
}
static void glo_meters7(void)
{
    uint32_t sig = 0x7D5u;
    int32_t px, hp;
    {
        px = gm_px(gm.lvl) * UT_T4_METER_H / GM_BH;
        hp = gm_px(gm.hold) * UT_T4_METER_H / GM_BH;
        sig = (sig * 33u + (uint32_t)px) * 33u + (uint32_t)hp + glo_sounding() * 3u + (uint32_t)trk.p[P_MUTE] * 5u;
    }
    sig += ux.gen * 4099u;
    if (!ui.force && sig == gm.sig)
        return;
    gm.sig = sig;
    {
        uint16_t under = trk.p[P_MUTE] ? T_PTHEME : T_BG, track = trk.p[P_MUTE] ? T_RAISE : ux_mix(T_BASE_P1, T_TEXT, UT_T4_TRACK_PCT);
        cv_begin(UT_T4_METER_W, UT_T4_METER_H, under);
        cv_rrect(0, 0, UT_T4_METER_W, UT_T4_METER_H, UT_T4_METER_R, track, under);
        if (px > 0)
            cv_rrect(0, UT_T4_METER_H - px, UT_T4_METER_W, px, px < 2 * UT_T4_METER_R ? px / 2 : UT_T4_METER_R, glo_sounding() ? T_PTHEME : T_DIM, track);
        if (hp > 0)
            cv_rect(0, UT_T4_METER_H - 1 - hp, UT_T4_METER_W, 2, T_TEXT);
        cv_blit((uint32_t)(UT_T4_X0 + UT_T4_METER_X), (uint32_t)(UT_T4_MUTE_Y + UT_T4_METER_Y));
    }
}
static void layer_glo(void)
{
    {
        uint32_t mu = trk.p[P_MUTE] != 0, kc = KC_OCTDN;
        int32_t x = GC_X(0), y = 4 + 112 - KC_H - 6;
        uint16_t fill = mu ? T_PTHEME : T_BG;
        fill = lc_box(x, 4, GC_W, 112, fill);
        cv_part(x + 8, 4 + HALF_UP(112 - 20), 20, 0u, !mu, fill);
        GFX_HOOK_ALIGN(0, 4, 0, 4 + 112, AL_V, "glo cell word centred up/down");
        cv_text_on(x + 32, 4 + CAP_IN(M, 112), &AF_M, "MUTE", mu ? T_INK : T_MID, fill);
        if (ui.layer == LAYER_GLO) {
            GFX_HOOK_ALIGN(x, 0, x + GC_W, 0, AL_H, "glo cell key centred across");
            cv_keycap(x + HALF_UP(GC_W - kc_w(kc)), y, kc, T_KEY, T_KINK, fill);
        } else {
            int32_t w = kc_w(KC_GLO) + 4 + text_w(&AF_S, "+") + 4 + kc_w(kc), kx = x + HALF_UP(GC_W - w);
            kx = cv_keycap(kx, y, KC_GLO, T_KEY, T_KINK, fill) + 4;
            GFX_HOOK_ALIGN(0, y, 0, y + KC_H, AL_V | AL_PASS, "glo cell + on its keycaps' line");
            kx = cv_text_on(kx, y - 1, &AF_S, "+", mu ? T_INK : T_MID, fill) + 4;
            cv_keycap(kx, y, kc, T_KEY, T_KINK, fill);
        }
    }
}
static const char *const LQ_NAME[5][2] = {{"FILTERS", "DIRT"}, {"LFO 1", "LFO 2"}, {"AMP ENV", "FILTER ENV"}, {"ARP", 0}, {"EFFECTS", 0}};
static const uint8_t LQ_SPLIT[5] = {2, 2, 2, 4, 4};
static void layer_quick(uint32_t q, int32_t y, int32_t h)
{
    uint32_t g, split = LQ_SPLIT[q];
    const char *const *nm = LQ_NAME[q];
    if (grid_on == 1) {
        uint32_t ng = nm[1] ? 2u : 1u;
        for (g = 0; g < ng; g++) {
            uint32_t k0 = g ? split : 0u, k1 = g ? 4u : split, k;
            int32_t base = ng == 1u ? 46 : g ? 63 : 31, x = 9;
            const aafont_t *f = &AF_L;
            for (k = k0; k < k1; k++, x += AF_S_CAP_H + 2) {
                char dg[2] = {(char)('1' + k), 0};
                int32_t dy = base - 13;
                cv_rrect(x, dy, AF_S_CAP_H, AF_S_CAP_H, AF_S_CAP_H / 2, T_MID, T_BG);
                cv_text_in(x, dy + HALF_UP(AF_S_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_S_CAP_H, &AF_DOT, dg, T_BG, T_MID);
            }
            x += 6;
            if (x + text_w(f, nm[g]) > 232)
                f = &AF_M;
            cv_text_on(x, f == &AF_L ? UT_TY(L, base) : UT_TY(M, base), f, nm[g], T_TEXT, T_BG);
        }
        (void)y;
        (void)h;
        return;
    }
    for (g = 0; g < 2u && nm[g]; g++) {
        int32_t x0 = CARD_X(g ? split : 0u) + 3, x1 = CARD_X((g ? 4u : split) - 1u) + CARD_W - 3;
        uint16_t ink, fill = lc_box(x0, y, x1 - x0, h, lc_fill(LS_OFF, &ink));
        GFX_HOOK_ALIGN(x0, y, x1, y + h, AL_HV, "quick layer group name centred");
        cv_text_in(x0, y + CAP_IN(M, h), x1 - x0, &AF_M, nm[g], ink, fill);
    }
}
static const char *const TL_NAME[TL_N] = {"CLEAR", "REVERSE", "SHIFT <", "SHIFT >", "RANDOM", "COOK", "TRANS +", "TRANS -"};
#define TL_BIG ((1u << TL_CLEAR) | (1u << TL_COOK))
static void layer_seq(void)
{
    box_t b[8];
    uint32_t p;
    for (p = 0; p < 8u; p++) {
        b[p].name = p < TL_N ? TL_NAME[p] : "";
        b[p].key = W_NOTE[p];
        b[p].big = (uint8_t)((TL_BIG >> p) & 1u);
        b[p].state = LS_OFF;
    }
    box_grid(UT_BOX_QS_Y0, 2u, 4u, UT_BOX_QS_DY, UT_BOX_QS_H, b);
}

static void smix_cards_of(const page_t *pg);
static void glo_cards(void) { smix_cards_of(ly_page(LAYER_GLO)); }
static int smix_is_pan(uint32_t id) { return id == XW_BASE + X_O1PAN || id == XW_BASE + X_O2PAN || id == XW_BASE + X_NZPAN || id == XW_BASE + X_RGPAN || id == XW_BASE + X_SUBPAN || id == XW_BASE + X_DAPAN || id == XW_BASE + X_DBPAN; }
static int smix_is_bus(uint32_t id) { return id == XW_BASE + X_O1BUS || id == XW_BASE + X_O2BUS || id == XW_BASE + X_NZBUS || id == XW_BASE + X_RGBUS || id == XW_BASE + X_SUBBUS; }
static const char *smix_name(const page_t *pg, uint32_t id, uint32_t s)
{
    static const char *const LV[7] = {"LEVEL OSC 1", "LEVEL OSC 2", "LEVEL SUB", "LEVEL NOISE", "LEVEL RING", "LEVEL DIRT A", "LEVEL DIRT B"},
                      *const PN[7] = {"PAN OSC 1", "PAN OSC 2", "PAN SUB", "PAN NOISE", "PAN RING", "PAN DIRT A", "PAN DIRT B"};
    uint32_t k = id == XW_BASE + X_O1LVL || id == XW_BASE + X_O1PAN ? 0u : id == XW_BASE + X_O2LVL || id == XW_BASE + X_O2PAN ? 1u : id == XW_BASE + X_SUBLVL || id == XW_BASE + X_SUBPAN ? 2u
               : id == XW_BASE + X_NZLVL || id == XW_BASE + X_NZPAN ? 3u : id == XW_BASE + X_RGLVL || id == XW_BASE + X_RGPAN ? 4u
               : id == XW_BASE + X_DALVL || id == XW_BASE + X_DAPAN ? 5u : id == XW_BASE + X_DBLVL || id == XW_BASE + X_DBPAN ? 6u : 7u;
    int one = pg->graph == GR_SMIX;
    (void)s;
    if (id == P_DADRY || id == P_DBDRY)
        return "DRY";
    if (smix_is_bus(id))
        return "BUS";
    if (k > 6u)
        return 0;
    if (one)
        return smix_is_pan(id) ? "PAN" : "LEVEL";
    return smix_is_pan(id) ? PN[k] : LV[k];
}
static int lrry_card_hidden(const track_t *t, const int16_t *vp);
static void smix_cards_of(const page_t *pg)
{
    char val[PV_LEN];
    const char *unit;
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const param_desc_t *d = pg->id[c] != 0xFFu ? page_desc(pg, c, &vp) : 0;
        int32_t v;
        if (!d || !vp || !smix_name(pg, pg->id[c], c) || lrry_card_hidden(TSEL, vp)) {
            draw_column_hide(c);
            continue;
        }
        v = card_vv(vp);
        param_format(d, (int16_t)v, val, &unit);
        if (smix_is_pan(pg->id[c]) || smix_is_bus(pg->id[c]))
            card_ctr_next = 1;
        draw_column(c, smix_name(pg, pg->id[c], c), val, unit, glo_sounding() ? T_PTHEME : T_DIM, RATIO(d, v), ICON_AUTO);
    }
}
static void smix_cards(void) { smix_cards_of(cur_page()); }
static void layer_cards(uint32_t l)
{
    uint32_t c;
    if (l == LAYER_GLO && !ui.layer && cur_page()->graph == GR_SMIX) {
        smix_cards();
    } else if (l == LAYER_GLO) {
        glo_cards();
    } else if (l == LAYER_REC) {
        for (c = 0; c < 3u; c++) {
            uint32_t v = rp_get(RL_F[c]);
            cell_seg_n = 3;
            cell_seg_i = (uint8_t)(v % 3u);
            draw_column(c, RL_LABEL[c], rl_name(c, v), "", VAL(c), -1, RL_ICON[c]);
        }
        cell_seg_n = cell_seg_i = 0;
        draw_column(3, "CLEAR", rec_clearable() ? "TURN TO CLEAR" : "NO SEQUENCE", "", rec_clearable() ? VAL(3u) : T_DIM, -1, ICON_NONE);
    } else {
        uint8_t pg = ui.page;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        draw_columns();
        page_over = 0;
        ui.page = pg;
    }
}

static void draw_layer(void)
{
    uint32_t l = ui.layer ? ui.layer % LAYER_N : LAYER_GLO, sig = l * 7919u + ux.gen * 977u;
    if (off_layer(l) && grid_on == 13) {
        if (ui.force || sig != ui.layer_sig) {
            ui.layer_sig = sig;
            graph_off(off_layer(l));
        }
        return;
    }
    layer_cards(l);
    sig += vals_hash(TSEL) * 2246822519u + ui.page * 40503u;
    if (l == LAYER_GLO)
        sig += (uint32_t)trk.p[P_MUTE] * 131u;
    else if (l == LAYER_REC)
        sig += (uint32_t)ui_rec_prefs * 31u + (uint32_t)rec_clearable() * 5u;
    else if (l == LAYER_EDIT)
        sig += (uint32_t)ly_page(l)->id[2] * 4099u + (uint32_t)ly_page(l)->id[3] * 65537u;
    if (l == LAYER_REC && grid_on == 14)
        return;
    if (ui.force || sig != ui.layer_sig) {
        ui.layer_sig = sig;
        cv_begin(240, H_GRAPH, T_BG);
        cv_bg = T_BG;
        if (l == LAYER_GLO && grid_on == 7)
            glo_mute_cards();
        else if (l == LAYER_GLO)
            layer_glo();
        else if (l == LAYER_SEQ)
            layer_seq();
        else if (l == LAYER_REC)
            ;
        else
            layer_quick(ly_q(l), 4, 112);
        cv_blit(0, Y_GRAPH);
        if (l == LAYER_GLO)
            gm.sig = 0;
    }
    if (l == LAYER_GLO) {
        glo_meter_step();
        if (grid_on == 7)
            glo_meters7();
        else
            glo_meters();
    }
}

static int32_t text_wrap(int32_t x, int32_t y, int32_t w, const aafont_t *f, const char *s, uint16_t fg, int32_t p)
{
    char ln[64];
    uint32_t n, last;
    const char *q = s;
    while (*q) {
        last = 0;
        for (n = 0; q[n] && n + 1u < sizeof ln; n++) {
            ln[n] = q[n];
            ln[n + 1u] = 0;
            if (q[n] == ' ')
                last = n;
            if (text_w(f, ln) > w && last) {
                n = last;
                break;
            }
        }
        ln[n] = 0;
        cv_text(x, y, f, ln, fg);
        y += p;
        q += n;
        while (*q == ' ')
            q++;
    }
    return y;
}

#include "ui_speak.c"
