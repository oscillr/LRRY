/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (L/RRY) */
#define SP_MAX 241u
#define SP_CARD 40u
static char sp_card[4][SP_CARD];
static char sp_buf[SP_MAX];
static struct {
    uint8_t started, due;
    uint32_t ctx, ctx_t;
    uint32_t hot, row, snd;
} sp;

static void sp_cat(char *b, const char *s, uint32_t max)
{
    uint32_t n = str_len(b);
    for (; s && *s && n + 1u < max; s++) {
        char ch = *s == '\n' ? ' ' : *s;
        if ((uint8_t)ch < 0x20u || (uint8_t)ch > 0x7Eu || ch == '[' || ch == ']')
            continue;
        if (ch == ' ' && (!n || b[n - 1] == ' '))
            continue;
        b[n++] = ch;
    }
    b[n] = 0;
}
static void sp_item(char *b, const char *s)
{
    char t[SP_CARD + 8];
    uint32_t n;
    t[0] = 0;
    sp_cat(t, s, sizeof t);
    for (n = str_len(t); n && t[n - 1] == ' '; n--)
        t[n - 1] = 0;
    if (!t[0])
        return;
    if (b[0])
        sp_cat(b, ". ", SP_MAX);
    sp_cat(b, t, SP_MAX);
}

static void sp_card_set(uint32_t c, const char *label, const char *val, const char *unit)
{
    char *b = sp_card[c & 3u];
    if (!ann_on())
        return;
    b[0] = 0;
    if (!label[0] && !val[0])
        return;
    sp_cat(b, label, SP_CARD);
    if (b[0])
        sp_cat(b, " ", SP_CARD);
    sp_cat(b, str_eq(val, ">C<") ? "CENTER" : val, SP_CARD);
    if (unit && unit[0]) {
        sp_cat(b, " ", SP_CARD);
        sp_cat(b, unit, SP_CARD);
    }
}

static void sp_cards_clear(void)
{
    uint32_t c;
    for (c = 0; c < 4u; c++)
        sp_card[c][0] = 0;
}

static uint32_t sp_title(char *t)
{
    uint32_t pi, n;
    static const char *const MENU_SCREEN[7] = {"", "", "ABOUT", "TEST", "MIDI LEARN", "BENCH", "SETTINGS"};
    t[0] = 0;
    if (splash_on) {
        str_cpy(t, "L/RRY. STEREO-FIELD MORPHING SYNTHESIZER", 48);
        return 5;
    }
    if (ui.confirm) {
        str_cpy(t, "CONFIRM", 48);
        return 1;
    }
    if (ui.menu == 1u) {
        str_cpy(t, MTAB_NAME[menu_sec() % MTAB_COUNT], 48);
        return 2;
    }
    if (ui.menu) {
        str_cpy(t, MENU_SCREEN[ui.menu < 7u ? ui.menu : 0u], 48);
        if (ui.menu == 6u) {
            sp_cat(t, ". ", 48);
            sp_cat(t, MTAB_NAME[menu_sec() % MTAB_COUNT], 48);
        }
        return 3;
    }
    if (ui.layer) {
        sp_cat(t, layer_head(), 48);
        return 4;
    }
    head_page_title(t, &pi);
    n = str_len(t);
    if (n > 4u && n + 3u <= 48u && t[n - 4u] == ' ' && t[n - 2u] == '/' && t[n - 3u] >= '0' && t[n - 3u] <= '9') {
        t[n + 2u] = 0;
        t[n + 1u] = ')';
        t[n] = t[n - 1u];
        t[n - 1u] = t[n - 2u];
        t[n - 2u] = t[n - 3u];
        t[n - 3u] = '(';
    }
    return 0;
}

static void sp_menu_row(char *b)
{
    uint32_t row = ui.menu_sel;
    b[0] = 0;
    sp_cat(b, menu_label(row), SP_MAX);
    if (menu_valued(row)) {
        sp_cat(b, " ", SP_MAX);
        sp_cat(b, menu_vname(row, menu_get(row)), SP_MAX);
        if (row == MI_TUNE)
            sp_cat(b, " Hz", SP_MAX);
    }
}

static void sp_sound(char *b)
{
    char s[24];
    b[0] = 0;
    sound_label(TSEL, s);
    sp_cat(b, s, 48);
}

static void sp_screen(const char *title, uint32_t kind)
{
    char a[48], d[32];
    uint32_t c;
    sp_buf[0] = 0;
    sp_item(sp_buf, title);
    if (kind == 1u) {
        a[0] = d[0] = 0;
        confirm_text(a, d);
        sp_item(sp_buf, a);
        sp_item(sp_buf, d);
        sp_item(sp_buf, "OCT+ YES, OCT- NO");
        return;
    }
    if (kind == 2u) {
        sp_menu_row(a);
        sp_item(sp_buf, a);
        return;
    }
    if (kind == 5u || kind == 3u)
        return;
    sp_sound(a);
    sp_item(sp_buf, a);
    for (c = 0; c < 4u; c++)
        sp_item(sp_buf, sp_card[c]);
}

static void ui_speak(void)
{
    char t[48];
    uint32_t kind, h, now = fm1_ms;
    int all;
    if (!ann_on()) {
        sp.started = 0;
        return;
    }
    all = !sp.started || ann_where();
    kind = sp_title(t);
    h = str_hash(kind * 977u + (uint32_t)ui.layer * 31u + (uint32_t)ui.menu * 7u + ui.confirm * 3u, t);
    if (all || h != sp.ctx) {
        sp.ctx = h;
        sp.ctx_t = now;
        sp.due = 1;
    }
    if (sp.due) {
        if (!all && now - sp.ctx_t < 200u)
            return;
        sp.due = 0;
        sp.started = 1;
        sp_screen(t, kind);
        ann_say(sp_buf, 0, ANN_NOW);
        sp.hot = ui.hot_t && ui.hot_col < 4u ? str_hash(ui.hot_col, sp_card[ui.hot_col]) : 0u;
        sp_menu_row(sp_buf);
        sp.row = str_hash(0u, sp_buf);
        sp_sound(sp_buf);
        sp.snd = str_hash(0u, sp_buf);
        return;
    }
    if (kind == 2u) {
        sp_menu_row(sp_buf);
        h = str_hash(0u, sp_buf);
        if (h != sp.row) {
            sp.row = h;
            ann_later(sp_buf, ANN_NOW, 120u, now);
        }
        return;
    }
    if (kind)
        return;
    if (ui.hot_t && ui.hot_col < 4u) {
        h = str_hash(ui.hot_col, sp_card[ui.hot_col]);
        if (h != sp.hot && sp_card[ui.hot_col][0]) {
            sp.hot = h;
            ann_later(sp_card[ui.hot_col], ANN_NOW, 120u, now);
        }
    }
    sp_sound(sp_buf);
    h = str_hash(0u, sp_buf);
    if (h != sp.snd) {
        sp.snd = h;
        ann_later(sp_buf, ANN_NOW, 200u, now);
    }
}
