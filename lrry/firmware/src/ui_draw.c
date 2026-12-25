/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "ui_tokens.h"
static void draw_menu(void);
static int name_on(void);
static int32_t morph_pending(uint32_t g);
static void name_draw(void);
static int32_t text_wrap(int32_t x, int32_t y, int32_t w, const aafont_t *f, const char *s, uint16_t fg, int32_t p);
#if LRRY_TEST_MODE
#endif

#define COL_W CARD_W
#define COL_H CARD_H

static int32_t batt_level(void)
{
    return song.batt_raw >= 591 ? 3 : song.batt_raw >= 561 ? 2 : song.batt_raw >= 531 ? 1 : 0;
}
static int32_t batt_shown(void)
{
    if (usb.config && !usb.suspended)
        return 4;
    return batt_level();
}

#define FT_GAP UT_FOOT_WORD_GAP
static int32_t foot_rec_dot(int32_t right16)
{
    if (!song.rec)
        return 0;
    return (right16 - UT_FOOT_REC_GAP * 16 - text_w16(&AF_S, "REC") - UT_REC_DOT_DX * 16) >> 4;
}
static void foot_rec_mark(int32_t right16)
{
    int32_t rx16, dx, dy = UT_FOOT_BASE - UT_REC_DOT_DY - Y_FOOT;
    if (!song.rec)
        return;
    rx16 = right16 - UT_FOOT_REC_GAP * 16 - text_w16(&AF_S, "REC");
    dx = foot_rec_dot(right16);
    GFX_HOOK_ALIGN(0, dy, 0, dy + UT_REC_DOT, AL_V, "footer REC mark on the names' line");
    cv_text_x16(rx16, UT_FOOT_BASE - Y_FOOT - AF_S_CAP_Y - AF_S_CAP_H + 1, &AF_S, "REC", T_REC, T_BG);
    cv_rrect(dx, dy, UT_REC_DOT, UT_REC_DOT, UT_REC_DOT / 2, T_REC, T_BG);
    if (!(song.rec & 1u))
        cv_rrect(dx + 2, dy + 2, UT_REC_DOT - 4, UT_REC_DOT - 4, UT_REC_DOT / 2 - 2, T_BG, T_REC);
}

static const uint8_t BAT_OUT[68] = {175, 255, 255, 255, 255, 255, 160, 15, 0, 0, 0, 0, 0, 15, 0, 240, 0, 0, 0, 0, 0, 240, 15, 0, 0, 0, 0, 0, 15, 204, 240, 0, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0, 0, 15, 255, 240, 0, 0, 0, 0, 0, 252, 207, 0, 0, 0, 0, 0, 15, 0, 175, 255, 255, 255, 255, 255, 160, 0};
static const uint8_t BAT_BOLT[68] = {175, 255, 255, 255, 255, 255, 160, 15, 0, 0, 0, 255, 0, 15, 0, 240, 0, 0, 255, 0, 0, 240, 15, 0, 0, 255, 0, 0, 15, 204, 240, 0, 255, 255, 240, 0, 255, 255, 0, 0, 15, 240, 0, 15, 255, 240, 0, 15, 240, 0, 0, 252, 207, 0, 15, 240, 0, 0, 15, 0, 175, 255, 255, 255, 255, 255, 160, 0};
static void draw_battery(void)
{
    int32_t lvl = batt_shown(), x = UT_BAT_X, y = UT_BAT_Y - Y_FOOT;
    uint16_t rv[16];
    ramp_lin(rv, T_MID, T_BG);
    if (lvl >= 4) {
        cv_alpha(x, y, UT_BAT_W, UT_BAT_H, BAT_BOLT, rv);
        return;
    }
    cv_alpha(x, y, UT_BAT_W, UT_BAT_H, BAT_OUT, rv);
    if (lvl >= 1)
        cv_rect(x + UT_BAT_FX, y + UT_BAT_FY, lvl >= 3 ? UT_BAT_FW : lvl * (UT_BAT_FW / 3), UT_BAT_FH, lvl == 1 ? T_ACCENT : T_MID);
}

#define HEAD_CPU_X 215
#define HEAD_CPU_Y 33
#define HEAD_CPU_W 22
#define HEAD_CPU_H 5
#define CPU_BAR_WIN_MS 1000u
#define CPU_BAR_STALE_MS 4000u
#define CPU_BAR_WARN 70u
#define CPU_BAR_HOT 85u
#define CPU_BAR_STEPS 8u
static uint16_t cpu_col(uint32_t lvl, uint16_t bg);
static struct { uint32_t t, n0, sum0, miss0; uint8_t ok, step, lvl; } cpub;
static void cpu_bar_set(uint32_t pct, uint32_t flash)
{
    cpub.step = (uint8_t)(flash || pct >= 100u ? CPU_BAR_STEPS : (pct * CPU_BAR_STEPS + 99u) / 100u);
    cpub.lvl = (uint8_t)(flash || pct >= CPU_BAR_HOT ? 2u : pct >= CPU_BAR_WARN ? 1u : 0u);
}
static void cpu_bar_poll(void)
{
    uint32_t dt = fm1_ms - cpub.t, n, sum, miss;
    if (cpub.ok && dt < CPU_BAR_WIN_MS)
        return;
    do {
        n = cpu_n;
        sum = cpu_sum;
        miss = cpu_miss;
    } while (n != cpu_n);
    if (cpub.ok && dt < CPU_BAR_STALE_MS && n != cpub.n0)
        cpu_bar_set((sum - cpub.sum0) * 100u / ((n - cpub.n0) * CPU_BUDGET_US), miss != cpub.miss0);
    cpub.t = fm1_ms;
    cpub.n0 = n;
    cpub.sum0 = sum;
    cpub.miss0 = miss;
    cpub.ok = 1;
}

#define ROLL_FRAMES 9u
#define ROLL_SNAP 3u
#define ROLL_BPM 4u
#define ROLL_Y 18
#define ROLL_H 18
static const uint8_t ROLL_EASE[17] = {0, 45, 84, 118, 147, 172, 193, 210, 223, 234, 242, 247, 251, 253, 254, 255, 255};

static int roll_digit(char c) { return c >= '0' && c <= '9'; }
static int roll_dir(const char *a, const char *b)
{
    uint32_t i;
    int d = 0, neg = 0;
    for (i = 0; a[i] || b[i]; i++) {
        if (i + 1u >= sizeof ui.roll[0].from || roll_digit(a[i]) != roll_digit(b[i]))
            return 0;
        if (!roll_digit(a[i]) && (a[i] != b[i] || (a[i] != '-' && a[i] != '+' && a[i] != '.')))
            return 0;
        neg |= a[i] == '-';
        if (!d && a[i] != b[i])
            d = b[i] > a[i] ? 1 : -1;
    }
    return neg ? -d : d;
}
static void roll_note(uint32_t k, const char *a, const char *b, int snap)
{
    uint32_t el = (uint8_t)(ui.frame - ui.roll[k].t0);
    int d = roll_dir(a, b);
    ui.roll[k].t0 = (uint8_t)ui.frame;
    ui.roll[k].from[0] = 0;
    if (snap || !d || el < ROLL_SNAP || (ui_prefs & PREF_ANIM_OFF))
        return;
    str_cpy(ui.roll[k].from, a, sizeof ui.roll[k].from);
    ui.roll[k].dir = (int8_t)d;
}
static int32_t roll_text(uint32_t k, int32_t x, int32_t y, const char *s, uint16_t fg)
{
    const aafont_t *f = &AF_M;
    uint32_t e = (uint8_t)(ui.frame - ui.roll[k].t0) + 1u, i, p = 0;
    const char *a = ui.roll[k].from;
    int32_t cy = k < ROLL_BPM ? ROLL_Y : 0, h = k < ROLL_BPM ? ROLL_H : H_HEAD;
    uint16_t bg = T_BG;
    char t[8], ch[2] = {0, 0};
    if (e >= ROLL_FRAMES)
        ui.roll[k].from[0] = 0;
    if (!a[0])
        return cv_text_on(x, y, f, s, fg, bg);
    str_cpy(t, s, sizeof t);
    for (i = 0; s[i]; i++)
        p += (uint32_t)roll_digit(s[i]);
    cv_cy0 = (int16_t)(cy + cv_oy);
    cv_cy1 = (int16_t)(cy + cv_oy + h);
    cv_scroll = 1;
    for (i = 0; s[i]; i++) {
        int32_t px, ny = y;
        t[i] = 0;
        px = x + text_w(f, t);
        t[i] = s[i];
        p -= (uint32_t)roll_digit(s[i]);
        if (s[i] != a[i]) {
            int32_t o = 0, dir = ui.roll[k].dir;
            if (e > p)
                o = (int32_t)((ROLL_EASE[((e - p) * 32u / (ROLL_FRAMES - p) + 1u) >> 1] * (uint32_t)h + 128u) >> 8);
            ch[0] = a[i];
            cv_text_on(px, y - dir * o, f, ch, fg, bg);
            ny = y + dir * (h - o);
        }
        ch[0] = s[i];
        cv_text_on(px, ny, f, ch, fg, bg);
    }
    cv_cy0 = 0;
    cv_cy1 = (int16_t)cv_h;
    cv_scroll = 0;
    return x + text_w(f, s);
}

static uint32_t oct_show_t0;
static uint32_t oct_press_t0;
static uint8_t oct_pend, oct_mod;
static int oct_show_on(void)
{
    return oct_show_t0 && (uint32_t)(fm1_ms - oct_show_t0) < 1500u && !ui.menu && !ui.uboot && !ui.confirm && !name_on() && !seq_counting();
}
#define HEAD_SY CAP_IN(S, H_HEAD)
#define HEAD_MY (CAP_IN(M, H_HEAD) - 2)
#define HEAD_TRK_X 3
#define HEAD_LEFT_R 32
#define HEAD_BAT_X 214
#define HEAD_GRP_R 208
#define HEAD_MSG_W 150
#define HEAD_ROOM_R 212
static int32_t head_hint_w(const char *s, int32_t maxw)
{
    uint32_t n, i;
    int32_t id = kc_tag(s, &n), w = 0;
    char b[48];
    for (i = 0; id < 0 && i < 7u && s[i] && s[i] != ' '; i++)
        ;
    if (id < 0 && i && s[i] == ' ' && (id = kc_tag(s + i + 1u, &n)) >= 0) {
        char wd[8] = {0};
        uint32_t j;
        for (j = 0; j < i; j++)
            wd[j] = s[j];
        w = text_w(&AF_S, wd) + KH_GAP;
        s += i + 1u;
    }
    if (id >= 0 && kc_w((uint32_t)id) + KH_GAP < maxw - w) {
        w += kc_w((uint32_t)id) + KH_GAP;
        s += n;
        while (*s == ' ')
            s++;
        if (!*s)
            return w - KH_GAP;
    }
    text_fit(b, sizeof b, s, &AF_S, maxw - w);
    return w + text_w(&AF_S, b);
}
static int head_is_hint(const char *s)
{
    uint32_t n, i;
    if (kc_tag(s, &n) >= 0)
        return 1;
    for (i = 0; i < 7u && s[i] && s[i] != ' '; i++)
        ;
    return i && s[i] == ' ' && kc_tag(s + i + 1u, &n) >= 0;
}
static void head_msg(int32_t x, int32_t maxw)
{
    const char *m = ui.msg_t ? ui.msg : layer_head();
    int lock = !ui.msg_t && layer_locked();
    int icon = m[0] == MSG_NOFILE[0], quick = !ui.msg_t && ui.layer;
    int32_t qb[4] = {0, 0, 0, 0};
    uint16_t ink = T_TEXT;
    int32_t lw = lock ? 15 : 0, iw = icon ? 16 + KH_GAP : 0;
    int big;
    (void)qb;
    big = !head_is_hint(m + icon) && text_w(&AF_M, m + icon) <= maxw - lw - iw;
    if (x < 0)
        x = 120 - HALF_UP(iw + (big ? text_w(&AF_M, m + icon) : head_hint_w(m + icon, maxw - lw - iw)) + lw);
    if (icon)
        (void)x;

    if (!big && !icon && !lock && !head_is_hint(m) && text_w(&AF_S, m) > maxw) {
        char l1[40], l2[40];
        uint32_t n = str_len(m), cut = 0, i;
        for (i = 1; i < n && i + 1u < sizeof l1; i++) {
            char t[40];
            uint32_t j;
            for (j = 0; j < i; j++)
                t[j] = m[j];
            t[i] = 0;
            if (text_w(&AF_S, t) > maxw)
                break;
            if (m[i] == ' ')
                cut = i;
        }
        if (!cut)
            cut = i - 1u;
        for (i = 0; i < cut; i++)
            l1[i] = m[i];
        l1[cut] = 0;
        str_cpy(l2, m + cut + (m[cut] == ' ' ? 1u : 0u), sizeof l2);
        {
            int32_t cx = x >= 0 ? x : 120 - HALF_UP(text_w(&AF_S, l1)), c2 = x >= 0 ? x : 120 - HALF_UP(text_w(&AF_S, l2));
            GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V | AL_N(2), "header message in two lines");
            cv_text(cx, -4, &AF_S, l1, ink);
            cv_free_text(c2, 8, &AF_S, l2, ink, T_BG, maxw);
        }
        return;
    }
    if ((quick || big) && !icon) {
        const aafont_t *qf = text_w(&AF_T, m) <= maxw - lw ? &AF_T : &AF_S;
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        if (qf == &AF_T)
            x = cv_text(x, UT_TITLE_BASE - AF_T_CAP_Y - AF_T_CAP_H + 1 - Y_HEAD, &AF_T, m, ink);
        else
            x = cv_free_text(x, HEAD_SY, &AF_S, m, ink, T_BG, maxw - lw);
    } else if (big) {
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_MY, &AF_M, m + icon, ink);
    } else if (quick) {
        x = cv_free_text(x, HEAD_SY, &AF_S, m, ink, T_BG, maxw - lw - iw);
    } else {
        x = cv_free_hint(x, HEAD_SY, m + icon, T_TEXT, T_BG, maxw - lw - iw);
    }
    if (lock)
        cv_icon_mid(x + 6, H_HEAD / 2, 16, ICON_X_LOCK, T_THEME, T_BG);
}
static void nm_title(char *b);
static void head_page_title(char *tb, uint32_t *pi)
{
    char nm[28], ct[8];
    *pi = ICON_NONE;
    if (oct_show_on()) {
        str_cpy(tb, "OCTAVE", 24);
    } else if (ui.uboot) {
        str_cpy(tb, "UPDATE MODE", 24);
    } else if (seq_counting() && !ui.confirm && !name_on()) {
        str_cpy(tb, "COUNT-IN", 24);
    } else if (ui.confirm) {
        str_cpy(tb, "CONFIRM", 24);
    } else if (name_on()) {
        nm_title(tb);
    } else {
        int roll = page_parts(nm, ct);
        str_cpy(tb, roll ? "SEQUENCER" : nm, 40);
        *pi = page_icon(cur_page());
    }
}
#define HEAD_AB_X (HEAD_TRK_X + 1 * 15)
#define HEAD_AB_W 15
static int head_ab_on(void)
{
    const page_t *pg = cur_page();
#ifdef LRRY_TEST_NO_AB
    return 0;
#endif
    if (ui.menu || ui.confirm || ui.uboot || name_on() || seq_counting())
        return 0;
    if (ui.layer)
        return ui.layer == LAYER_EDIT || ui.layer == LAYER_LFO || ui.layer == LAYER_ENV || ui.layer == LAYER_ARP || ui.layer == LAYER_FX ? morph_view_on() : 0;
    if (page_global(pg) || pg->scope != SC_TRACK || pg->fam == FAM_SAVE || pg->fam == FAM_HOME)
        return 0;
    if (pg->graph == GR_BROWSE || pg->graph == GR_PATS || pg->graph == GR_TOOLS || pg->graph == GR_EVENTS)
        return 0;
    return morph_view_on();
}
static uint32_t head_ab_b(void) { return morph_fader_of() >= 127u; }
static void head_ab(int32_t x)
{
    uint32_t b = head_ab_b();
    cv_trk_r(x, H_HEAD / 2 - 7, 14, b ? 'B' - '1' : 'A' - '1', T_PEND(b), T_BG, 0u);
}
#define HEAD_NOTES_GAP 6
static uint32_t head_notes(uint8_t *n)
{
    uint32_t k, v[2] = {0, 0};
    if (!notes_show_on())
        return 0;
    {
        uint32_t held = 0, lim = trk.p[P_MUTE] ? 0u : trk_nvoice_shown(&trk);
        for (k = 0; k < NVOICE; k++)
            held += trk.v[k].active && trk.v[k].gate && trk.v[k].stage != 4u;
        v[0] = lim > held ? lim - held : 0u;
    }
    n[0] = (uint8_t)v[0];
    return 1;
}
static char head_mode_ch(void)
{
    switch (trk.p[P_VOICE]) {
    case V_MONO: return 'M';
    case V_LEGATO: return 'L';
    case V_UNISON: return 'U';
    default: return 0;
    }
}
static uint32_t head_notes_cpu(void)
{
    return !trk.p[P_MUTE] && bnotes && bnotes < NVOICE && part_notes_reason() != NR_NONE;
}
static uint32_t head_notes_sig(void)
{
    uint8_t n[2];
    uint32_t c = head_notes(n), s = c * 977u;
    if (c)
        s += n[0] * 31u + (c == 2u ? n[1] * 1009u : 0u) + (bnotes < NVOICE ? 5u : 0u);
    return s;
}
static int32_t head_notes_w(void)
{
    uint8_t n[2];
    uint32_t c = head_notes(n), i;
    int32_t w = 0;
    char b[8];
    for (i = 0; i < c; i++) {
        b[0] = 0;
        fmt_int(b, n[i]);
        w += text_w(&AF_S, b) + (i ? HEAD_NOTES_GAP : 0);
    }
    return w ? w + 1 : 0;
}
static void head_notes_draw(int32_t x)
{
    uint8_t n[2];
    uint32_t c = head_notes(n), i;
    for (i = 0; i < c; i++) {
        char b[8];
        uint32_t hot = n[i] == 0u || head_notes_cpu();
        b[0] = 0;
        fmt_int(b, n[i]);
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_SY, &AF_S, b, hot ? T_ACCENT : T_THEME) + HEAD_NOTES_GAP;
    }
}

#define CAP_X UT_CAP_X
#define CAP_Y UT_CAP_Y
#define CAP_H UT_CAP_H
#define CAP_NUM_W UT_CAP_CELL
#define CAP_LET_W UT_CAP_CELL
#define CAP_VOI_W (UT_CAP_W - 2 * UT_CAP_CELL)
#define CAP_W UT_CAP_W
#define HEAD_TITLE_L (CAP_X + CAP_W + 4)
#define HEAD_TITLE_R (240 - CAP_X - CAP_W - 4)
static int screen_global(void)
{
    const page_t *pg = cur_page();
    (void)pg;
    if (ui.menu || ui.uboot)
        return 1;
    if (name_on())
        return 0;
    return 0;
}
static void head_cell_text16(int32_t x16, int32_t cw, const char *s, uint16_t fg, uint16_t bg)
{
    int32_t y = UT_CAP_BASE - AF_S_CAP_Y - AF_S_CAP_H + 1 - Y_HEAD;
    GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
    if (s[0] >= '0' && s[0] <= '9' && s[1] >= '0' && s[1] <= '9' && !s[2]) {
        char d[2] = {0, 0};
        const aag_t *g0 = &AF_S.g[glyph(&AF_S, (uint32_t)(uint8_t)s[0])], *g1 = &AF_S.g[glyph(&AF_S, (uint32_t)(uint8_t)s[1])];
        int32_t a0, l16, r16, p16;
        d[0] = s[0];
        a0 = text_w16(&AF_S, d);
        l16 = g0->bx * 16;
        r16 = a0 - UT_CAP_TIGHT16 + (g1->bx + g1->bw) * 16;
        p16 = x16 + (cw * 16 - (r16 - l16)) / 2 - l16;
        cv_text_x16(p16, y, &AF_S, d, fg, bg);
        d[0] = s[1];
        cv_text_x16(p16 + a0 - UT_CAP_TIGHT16, y, &AF_S, d, fg, bg);
        return;
    }
    if (s[0] && !s[1]) {
        const aag_t *g = &AF_S.g[glyph(&AF_S, (uint32_t)(uint8_t)s[0])];
        cv_text_x16(x16 + (cw * 16 - g->bw * 16) / 2 - g->bx * 16, y, &AF_S, s, fg, bg);
        return;
    }
    cv_text_x16(x16 + (cw * 16 - text_w16(&AF_S, s)) / 2, y, &AF_S, s, fg, bg);
}
static void head_capsule(int32_t x, uint32_t k, uint32_t lit, uint32_t b, int32_t voices, uint32_t hot)
{
    uint16_t pc = lit ? T_PTHEME : T_DIM, cell = lit ? ux_mix(T_BG, pc, UT_CAP_DIM_PCT) : ux_mix(T_BG, T_TEXT, UT_CAP_OFF_PCT);
    char n[8];
    (void)hot;
    (void)k;
    {
        int32_t ox = x + UT_CAP_CELL - 1 - UT_CAP_GROW;
        cv_rrect(ox, UT_CAP_Y, UT_CAP_LET + UT_CAP_DIV + UT_CAP_VOI + 1, UT_CAP_H, UT_CAP_R, pc, T_BG);
        cv_rrect(ox + 1, UT_CAP_Y + 1, UT_CAP_LET + UT_CAP_DIV + UT_CAP_VOI - 1, UT_CAP_H - 2, UT_CAP_R - 1, cell, pc);
        cv_rect(ox + UT_CAP_LET, UT_CAP_Y + 1, UT_CAP_DIV, UT_CAP_H - 2, pc);
        n[0] = b ? 'B' : 'A';
        n[1] = 0;
        head_cell_text16((ox + 1) * 16, UT_CAP_LET - 1, n, ux_mix(T_BG, T_TEXT, UT_CAP_LETTER_PCT), cell);
        if (voices < -1) {
            n[0] = (char)(-voices);
            n[1] = 0;
            head_cell_text16((ox + UT_CAP_LET + UT_CAP_DIV) * 16, UT_CAP_VOI, n, T_TEXT, cell);
        } else if (voices >= 0) {
            fmt_int(n, voices);
            head_cell_text16((ox + UT_CAP_LET + UT_CAP_DIV) * 16, UT_CAP_VOI, n, T_TEXT, cell);
        }
    }
}
static int32_t head_title_ink(const char *tb, int glob, uint16_t ink, int32_t *pw);
static void head_title_draw(const char *tb, int glob)
{
    int32_t w;
    (void)head_title_ink(tb, glob, T_TEXT, &w);
}
static int32_t head_title_ink(const char *tb, int glob, uint16_t ink, int32_t *pw)
{
    int32_t tw, x16, lb = UT_TITLE_L, rb = UT_TITLE_R;
    const aafont_t *fo = &AF_T;
    if (glob) {
        lb = UT_CAP_X;
        rb = UT_TITLE_GR;
    } else {
        lb = UT_CAP_X;
        rb = 240 - UT_CAP_X - (UT_CAP_W - UT_CAP_CELL + 1 + UT_CAP_GROW) - UT_TITLE_GAP;
    }
    tw = text_w16(fo, tb);
    if ((tw + 8) >> 4 > rb - lb) {
        fo = &AF_S;
        tw = text_w16(fo, tb);
    }
    x16 = UT_TITLE_CX * 16 - tw / 2;
    x16 = UT_CAP_X << 4;
    if (x16 > (rb << 4) - tw)
        x16 = (rb << 4) - tw;
    if (x16 < (lb << 4))
        x16 = lb << 4;
    GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
    if (fo == &AF_T)
        cv_text_x16(x16, UT_TITLE_BASE - AF_T_CAP_Y - AF_T_CAP_H + 1 - Y_HEAD, &AF_T, tb, ink, T_BG);
    else
        cv_free_text(x16 >> 4, HEAD_SY, &AF_S, tb, ink, T_BG, rb - (x16 >> 4));
    *pw = tw;
    return x16;
}
static void draw_head(void)
{
    char tb[40];
    uint32_t pi;
    int msg = ui.msg_t || ui.layer, glob = screen_global();
    uint32_t sig, mut = 0;
    uint8_t vn[2];
    uint32_t nv = 0;
    head_page_title(tb, &pi);
    if (!glob)
        nv = head_notes(vn);
    sig = (uint32_t)glob * 7u + (ui.msg_t ? str_hash(7u, ui.msg) : ui.layer * 7919u + (uint32_t)layer_locked() * 3u) +
          head_notes_sig() * 6007u + (uint32_t)head_mode_ch() * 53u + 4093u +
          (msg ? 0u : str_hash(13u, tb) + pi * 31u) + (head_ab_b() ? 811u : 0u) + (uint32_t)(notes_show_on() ? 17u : 0u) + (uint32_t)nv * 41u;
    (void)mut;
    if (!ui.force && sig == ui.head_sig)
        return;
    ui.head_sig = sig;
    cv_begin(240, H_HEAD, T_BG);
    if (!glob) {
        int32_t v0 = -1;
        if (nv == 1u)
            v0 = vn[0];
        if (nv) {
            char m0 = head_mode_ch();
            if (m0)
                v0 = -(int32_t)m0;
        }
        head_capsule(240 - CAP_X - CAP_W, 0, 1u, morph_fader_of() >= 127u, v0, v0 == 0 || (nv == 1u && head_notes_cpu()));
    }
    if (msg) {
        head_msg(UT_CAP_X, (glob ? UT_TITLE_GR : 240 - UT_CAP_X - (UT_CAP_W - UT_CAP_CELL + 1 + UT_CAP_GROW) - UT_TITLE_GAP) - UT_CAP_X);
    } else {
        head_title_draw(tb, glob);
    }
    cv_blit(0, Y_HEAD);
}
static void gap_rows(uint32_t y0, uint32_t y1)
{
    lcd_fill(0, y0, 240, y1 - y0, T_BG);
}
static void draw_gaps(uint32_t y, uint32_t h)
{
    uint32_t i;
    lcd_fill(0, y, (uint32_t)CARD_X(0), h, T_BG);
    for (i = 0; i < 4u; i++) {
        uint32_t x = (uint32_t)(CARD_X(i) + CARD_W), w = i < 3u ? (uint32_t)CARD_X(i + 1u) - x : 240u - x;
        lcd_fill(x, y, w, h, T_BG);
    }
}
static void draw_frame(void)
{
    const uint32_t ch = CARD_H, gy = Y_GRAPH, gh = H_GRAPH;
    if (ui.force == 2)
        return;
    if (grid_on) {
        gap_rows(H_HEAD, Y_FOOT + 15);
        return;
    }
    gap_rows(H_HEAD, Y_LABEL);
    gap_rows(Y_LABEL + ch, gy);
    gap_rows(gy + gh, Y_FOOT);
    draw_gaps(Y_LABEL, ch);
}

#ifndef CARD_HOOK
#define CARD_HOOK(v, u) ((void)0)
#endif
static uint32_t card_mot_mask[(P_COUNT + 31u) / 32u];
static uint8_t card_mot_next, card_mot;
static const char *card_why_next;
static uint8_t card_hide_next;
static const char *quick_label(const page_t *pg, uint32_t s);
static uint8_t card_ctr_next;
static uint8_t card_mk_next;
static int32_t card_vv(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;
    int32_t v = *vp;
    if ((id < P_COUNT || (id >= XW_BASE && id < EXT_P_LEN)) && morph_view_on()) {
        v = morph_view((uint32_t)id);
        card_mk_next = (uint8_t)(v != *vp);
    }
    return v;
}
static void card_mot_of(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;
    card_mot_next = (uint8_t)(id < P_COUNT && ((card_mot_mask[id / 32u] >> (id % 32u)) & 1u));
}

#define LBL_W (COL_W - 19)
static const char *label_split(const char *label, char *l1)
{
    uint32_t i, cut = 0;
    for (i = 0; label[i] && i < 15u; i++)
        if (label[i] == '\n') {
            str_cpy(l1, label, i + 1u);
            return label + i + 1;
        }
    if (!label[0] || text_w(&AF_S, label) <= LBL_W)
        return 0;
    for (i = 0; label[i] && i < 15u; i++)
        if (label[i] == ' ') {
            str_cpy(l1, label, i + 1u);
            if (text_w(&AF_S, l1) <= LBL_W)
                cut = i;
        }
    if (!cut)
        return 0;
    str_cpy(l1, label, cut + 1u);
    return label + cut + 1;
}
#ifndef CARD_TRACK_HOOK
#define CARD_TRACK_HOOK(l, trk) ((void)0)
#endif
#ifndef CARD_LABEL_FIT_HOOK
#define CARD_LABEL_FIT_HOOK(c, l, before, room, mode, trk, after, lines) ((void)0)
#endif
static int32_t lbl_adv(const aafont_t *f, const char *s, int32_t t)
{
    int32_t n = 0;
    while (s[n])
        n++;
    return (text_w16(f, s) + t * n + 8) >> 4;
}
#define LBL_TRK_MAX 16
#define LBL_EDGE (-1)
static int lbl_fits_l(int32_t lx, const aafont_t *f, const char *s, int32_t t, int32_t lim)
{
    int32_t b[4];
    text_trk = t;
    (void)text_run(lx, 0, f, s, 0, b);
    text_trk = 0;
    return b[2] <= (lim == LBL_EDGE ? (int32_t)cv_w - 1 : lim) || b[2] <= b[0];
}
static int lbl_fits(int32_t lx, const aafont_t *f, const char *s, int32_t t) { return lbl_fits_l(lx, f, s, t, LBL_EDGE); }
static int32_t lbl_t_l(int32_t lx, const aafont_t *f, const char *s, int *ok, int32_t lim)
{
    int32_t t = 0;
    *ok = lbl_fits_l(lx, f, s, 0, lim);
    while (!*ok && t > -LBL_TRK_MAX) {
        t--;
        *ok = lbl_fits_l(lx, f, s, t, lim);
    }
    return *ok ? t : 0;
}
static int32_t lbl_t(int32_t lx, const aafont_t *f, const char *s, int *ok) { return lbl_t_l(lx, f, s, ok, LBL_EDGE); }
static uint8_t lbl_quiet;
static int32_t lbl_trk(uint32_t c, int32_t lx, const aafont_t *f, const char *s, int32_t room)
{
    int ok, nat = lbl_fits(lx, f, s, 0);
    int32_t t = lbl_t(lx, f, s, &ok);
    if (t)
        CARD_TRACK_HOOK(s, t);
    if (!nat && !lbl_quiet)
        CARD_LABEL_FIT_HOOK(c, s, lbl_adv(f, s, 0), room, ok ? 1 : 3, t, lbl_adv(f, s, t), 1);
    return t;
}
static void card_label_line(uint32_t c, int32_t lx, int32_t ly, const char *txt, int hot, uint16_t lc)
{
    const aafont_t *lf = &AF_S;
    int32_t cy = ly + AF_S_CAP_Y;
    if (text_w(lf, txt) > COL_W - 2 - lx && !lbl_fits(lx, lf, txt, -LBL_TRK_MAX))
        CARD_LABEL_HOOK(c, txt, text_w(lf, txt), COL_W - 2 - lx);
    text_trk = lbl_trk(c, lx, lf, txt, COL_W - 2 - lx);
    if (hot && T_ACCENT == T_MID) {
        int32_t b[4], w;
        text_ink(lf, txt, b);
        w = b[2] - b[0] + 4;
        if (w > COL_W + 1 - lx - b[0]) w = COL_W + 1 - lx - b[0];
        cv_rrect(lx + b[0] - 2, cy - 3, w, 15, 3, T_ACCENT, T_BG);
        GFX_HOOK_ALIGN(lx + b[0] - 2, cy - 3, lx + b[0] - 2 + w, cy + 12, AL_HV,
                       "card label chip (MONO hot)");
        cv_text_on(lx, ly, lf, txt, T_INK, T_ACCENT);
    } else
        cv_text_on(lx, ly, lf, txt, lc, T_BG);
    text_trk = 0;
}
static uint8_t grid_big;
static const char *grid_d;
static uint8_t grid_wide;
static uint8_t grid_mot;
static uint8_t cell_n, cell_at[4] = {0xFFu, 0xFFu, 0xFFu, 0xFFu}, cell_seg_n, cell_seg_i;
#define CELLS_ON (grid_on == 14)
#define AREA_ON (grid_on == 16)
#define AREA_ROW_ON (grid_on == 16 || grid_on == 5)
static uint8_t area_cols = 3u, area_two;
#define AREA_TWO (area_two || grid_on == 5)
static const char *k1_after_next;
static uint16_t k1_after_col;
static uint8_t k1_after_r;
static void area_rect(int32_t *y, int32_t *h)
{
    *y = UT_A_GR_Y;
    *h = UT_A_GR_H - (area_two ? UT_A_LBL2_PITCH : 0);
}
static void area_geo(uint32_t c, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    uint32_t cols = grid_on == 5 ? 3u : area_cols;
    int32_t top = UT_A_CARD_Y - (AREA_TWO ? UT_A_LBL2_PITCH : 0);
    *x = *y = *w = *h = 0;
    if (c < 1u || c > cols)
        return;
    *x = UT_A_X0 + (cols == 2u ? UT_A_DX2 : UT_A_DX3) * (int32_t)(c - 1u);
    *w = cols == 2u ? UT_A_W2 : UT_A_W3;
    *y = top;
    *h = UT_A_CARD_Y + UT_A_CARD_H - top;
}
static void grid_geo(uint32_t c, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *x = UT_CARD_X0 + UT_CARD_DX * (int32_t)(c & 1u);
    *w = UT_CARD_W;
    if (AREA_ON && c == 0u) {
        *x = 0;
        *y = UT_A_K1_Y;
        *w = 240;
        *h = UT_A_K1_H;
        return;
    }
    if (AREA_ROW_ON) {
        area_geo(c, x, y, w, h);
        return;
    }
    if (CELLS_ON) {
        uint32_t k = cell_at[c & 3u];
        int32_t y0 = UT_T8_Y0, dy = UT_T8_DY;
        *x = UT_T8_X0;
        *y = y0;
        *w = UT_T8_WIDE;
        *h = UT_T8_H;
        if (k >= cell_n) {
            *w = *h = 0;
        } else if (cell_n >= 4u) {
            *x = UT_T8_X0 + UT_T8_DX * (int32_t)(k & 1u);
            *y = y0 + dy * (int32_t)(k >> 1);
            *w = UT_T8_W;
        } else if (cell_n == 3u && k) {
            *x = UT_T8_X0 + UT_T8_DX * (int32_t)(k - 1u);
            *y = y0 + dy;
            *w = UT_T8_W;
        } else if (cell_n == 2u) {
            *y = y0 + dy * (int32_t)k;
        }
        return;
    }
    if (grid_on == 6) {
        *x = 4 + 117 * (int32_t)(c & 1u);
        *w = 115;
        *y = 28;
        *h = 52;
        return;
    }
    if (grid_on == 7) {
        *x = UT_T4_X0 + UT_T4_DX * (int32_t)(c & 1u);
        *w = UT_T4_W;
        *y = (c >> 1) ? UT_T4_PAN_Y : UT_T4_LEV_Y;
        *h = UT_T4_H;
        return;
    }
    if (grid_on == 10) {
        static const int16_t W7[3] = {UT_T7_CARD_W0, UT_T7_CARD_W1, UT_T7_CARD_W2};
        uint32_t i;
        *x = UT_T7_X;
        for (i = 0; i < c; i++)
            *x += W7[i] + UT_T7_CARD_GAP;
        *w = c == 3u ? UT_T7_CARD_R - *x : W7[c];
        *y = UT_T7_CARD_Y;
        *h = UT_T7_CARD_H;
        return;
    }
    if (grid_on == 3) {
        *x = 4 + 78 * (int32_t)(c - 1u);
        *w = 76;
        *y = 150;
        *h = UT_CARD_H;
        return;
    }
    if (grid_on == 2) {
        *y = 28 + 88 * (int32_t)(c >> 1);
        *h = 84;
        if (grid_wide && c == 2u) {
            *x = 4;
            *w = 232;
        }
    } else {
        *y = UT_CARD_Y0 + UT_CARD_DY * (int32_t)(c >> 1);
        *h = UT_CARD_H;
    }
}
#ifndef CARD_VALUE_HOOK
#define CARD_VALUE_HOOK(c, v, need, room) ((void)0)
#endif
#ifndef CARD_LABEL_HOOK
#define CARD_LABEL_HOOK(c, l, need, room) ((void)0)
#endif
static void dot_label(uint32_t c, int32_t dx, int32_t lx, int32_t base, const char *label, uint16_t dc, uint16_t lc, int32_t room, uint16_t under)
{
    char dg[2] = {(char)('1' + c), 0};
    int32_t dy = base - AF_S_CAP_H + 1;
    cv_rrect(dx, dy, AF_S_CAP_H, AF_S_CAP_H, AF_S_CAP_H / 2, dc, under);
    cv_text_in(dx, dy + HALF_UP(AF_S_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_S_CAP_H, &AF_DOT, dg, under, dc);
    if (text_w(&AF_S, label) > room && !lbl_fits(lx, &AF_S, label, -LBL_TRK_MAX))
        CARD_LABEL_HOOK(c, label, text_w(&AF_S, label), room);
    text_trk = lbl_trk(c, lx, &AF_S, label, room);
    cv_text_on(lx, UT_TY(S, base), &AF_S, label, lc, under);
    text_trk = 0;
}
static void card_label(uint32_t c, int32_t dx, int32_t lx, int32_t base, const char *label, uint16_t lc, int32_t room)
{
    dot_label(c, dx, lx, base, label, lc, lc, room, T_BG);
}
static int32_t card_ty(const aafont_t *f, int32_t base)
{
    return f == &AF_N ? UT_TY(N, base) : f == &AF_L ? UT_TY(L, base) : f == &AF_M ? UT_TY(M, base) : f == &AF_T ? UT_TY(T, base) : UT_TY(S, base);
}
static int card_figure(const char *s)
{
    int32_t i;
    for (i = 0; s[i]; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == '-' || s[i] == '+' || s[i] == '%'))
            return 0;
    return i > 0;
}
typedef struct { int16_t pad, lbl_base, lbl_dx, lbl_pad_r, val_base, val2_b1, val2_b2, unit_gap, bar_y, pill_base; uint8_t num, cut, seg, bold, area, two; } card_geo_t;
static const card_geo_t CG1 = {UT_CARD_PAD, UT_CARD_LBL_BASE, UT_CARD_LBL_DX, UT_CARD_LBL_PAD_R, UT_CARD_VAL_BASE, UT_CARD_VAL2_BASE1, UT_CARD_VAL2_BASE2, UT_CARD_UNIT_GAP, UT_CARD_BAR_Y, 0, 0, 0, 0, 0, 0, 1};
static const card_geo_t CG3 = {UT_CARD_PAD, UT_CARD_LBL_BASE, UT_CARD_LBL_DX, UT_CARD_LBL_PAD_R, UT_CARD_VAL_BASE, UT_CARD_VAL2_BASE1, UT_CARD_VAL2_BASE2, UT_CARD_UNIT_GAP, UT_CARD_BAR_Y, 0, 0, 1, 0, 0, 0, 1};
static const card_geo_t CG8 = {UT_T8_PAD, UT_T8_LBL_BASE, UT_T8_LBL_DX, UT_T8_LBL_PAD_R, UT_T8_VAL_BASE, UT_T8_VAL2_BASE1, UT_T8_VAL2_BASE2, UT_T8_UNIT_GAP, UT_T8_BAR_Y, 0, 1, 1, 1, 1, 0, 1};
static const card_geo_t CGA = {UT_A_PAD, UT_A_LBL_BASE, UT_A_LBL_DX, UT_A_LBL_PAD_R, UT_A_VAL_BASE, UT_A_VAL2_BASE1, UT_A_VAL2_BASE2, UT_A_UNIT_GAP_W, UT_A_BAR_Y, UT_A_PILL_BASE, 1, 1, 1, 1, 1, 0};
static const card_geo_t CGE = {UT_A_PAD, UT_A_LBL_BASE, UT_A_LBL_DX, UT_A_LBL_PAD_R, UT_A_VAL_BASE, UT_A_VAL2_BASE1, UT_A_VAL2_BASE2, UT_A_UNIT_GAP_W, UT_A_BAR_Y, UT_A_PILL_BASE, 1, 1, 1, 0, 1, 0};
static const card_geo_t *grid_cg(void)
{
    return grid_on == 1 ? &CG1 : grid_on == 3 ? &CG3 : grid_on == 5 ? &CGE : CELLS_ON ? &CG8 : AREA_ON ? &CGA : 0;
}
#define CARD_SEG_ON (grid_cg() && grid_cg()->seg)
static const char *area_label_lines(const char *label, char *one, char *l1, int32_t room)
{
    uint32_t i, j = 0, brk = 0xFFu, cut = 0;
    for (i = 0; label[i] && j + 1u < 24u; i++) {
        if (label[i] == '\n') {
            brk = i;
            if (j && one[j - 1u] != '-')
                one[j++] = ' ';
            continue;
        }
        one[j++] = label[i];
    }
    one[j] = 0;
    if (!one[0] || text_w(&AF_S, one) <= room)
        return 0;
    if (brk != 0xFFu) {
        str_cpy(l1, label, brk + 1u < 24u ? brk + 1u : 24u);
        return label + brk + 1;
    }
    for (i = 0; one[i]; i++)
        if (one[i] == ' ') {
            str_cpy(l1, one, i + 1u);
            if (text_w(&AF_S, l1) <= room)
                cut = i;
        }
    if (!cut)
        return 0;
    str_cpy(l1, one, cut + 1u);
    return label + cut + 1;
}
static const aafont_t *card_unit(const card_geo_t *g, const aafont_t *vf, const char *unit, int32_t *gap, uint16_t *col)
{
    *gap = g->unit_gap;
    *col = T_MID;
    if (!g->area)
        return &AF_M;
    *col = T_TEXT;
    if (unit[0] == '%' || unit[0] == '/')
        *gap = UT_A_UNIT_GAP;
    return unit[0] == '/' ? vf : &AF_M;
}
static int32_t card_uw(const card_geo_t *g, const aafont_t *vf, const char *unit)
{
    int32_t gap;
    uint16_t col;
    const aafont_t *uf = card_unit(g, vf, unit, &gap, &col);
    return unit[0] ? text_w(uf, unit) + gap : 0;
}
static void lbl_join(const char *raw, char *one)
{
    uint32_t i, j = 0;
    for (i = 0; raw[i] && j + 1u < 24u; i++) {
        one[j++] = raw[i] == '\n' ? ' ' : raw[i];
    }
    one[j] = 0;
}
static int lbl_two(const char *raw, const char *one, int32_t lx, char *l1, char *l2)
{
    uint32_t i, brk = 0xFFu;
    int ok1, ok2;
    for (i = 0; raw[i]; i++)
        if (raw[i] == '\n') {
            brk = i;
            break;
        }
    if (brk != 0xFFu) {
        str_cpy(l1, raw, brk + 1u < 24u ? brk + 1u : 24u);
        lbl_join(raw + brk + 1, l2);
        (void)lbl_t(lx, &AF_S, l1, &ok1);
        (void)lbl_t(lx, &AF_S, l2, &ok2);
        return ok1 && ok2;
    }
    for (i = 0; one[i]; i++)
        ;
    while (i--) {
        if (one[i] != ' ')
            continue;
        str_cpy(l1, one, i + 1u);
        str_cpy(l2, one + i + 1, 24);
        (void)lbl_t(lx, &AF_S, l1, &ok1);
        (void)lbl_t(lx, &AF_S, l2, &ok2);
        if (ok1 && ok2)
            return 1;
    }
    return 0;
}
static void card_label_c2(const card_geo_t *g, uint32_t c, int32_t pad, const char *raw, uint16_t lc, int32_t lroom)
{
    char one[24], l1[24], l2[24];
    int32_t lx = pad + g->lbl_dx;
    int ok;
    lbl_join(raw, one);
    {
        int brk = 0;
        uint32_t i;
        for (i = 0; raw[i]; i++)
            brk |= raw[i] == '\n';
        ok = !(brk && text_w(&AF_S, one) > lroom && g->two);
        if (ok)
            (void)lbl_t(lx, &AF_S, one, &ok);
    }
    if (!ok && g->two && lbl_two(raw, one, lx, l1, l2)) {
        int32_t t1, t2, b1 = UT_LBL2_BASE1, b2 = UT_LBL2_BASE1 + UT_A_LBL2_PITCH;
        int o1, o2;
        lbl_quiet = 1;
        card_label(c, pad, lx, b1, l1, lc, lroom);
        t2 = lbl_trk(c, lx, &AF_S, l2, lroom);
        text_trk = t2;
        cv_text_on(lx, UT_TY(S, b2), &AF_S, l2, lc, T_BG);
        text_trk = 0;
        lbl_quiet = 0;
        t1 = lbl_t(lx, &AF_S, l1, &o1);
        (void)lbl_t(lx, &AF_S, l2, &o2);
        {
            int32_t w1 = lbl_adv(&AF_S, l1, t1), w2 = lbl_adv(&AF_S, l2, t2);
            CARD_LABEL_FIT_HOOK(c, one, lbl_adv(&AF_S, one, 0), lroom, 2, t1 < t2 ? t1 : t2, w1 > w2 ? w1 : w2, 2);
            (void)w1; (void)w2;
        }
        return;
    }
    card_label(c, pad, lx, g->lbl_base, one, lc, lroom);
}
static int lbl_line_lim(int32_t lx, int32_t y, const char *s, int32_t lim, uint16_t col, int32_t *w)
{
    int ok;
    int32_t t = lbl_t_l(lx, &AF_S, s, &ok, lim);
    *w = lbl_adv(&AF_S, s, t);
    text_trk = t;
    cv_text_on(lx, y, &AF_S, s, col, T_BG);
    text_trk = 0;
    return ok;
}
static void card_paint(const card_geo_t *g, uint32_t c, int32_t gx, int32_t gw, int32_t gh, const char *label, const char *vb, const char *val, const char *unit,
                       uint16_t vc, int32_t ratio, int hot, int ctr, int big)
{
    const aafont_t *vf = g->num && card_figure(vb) ? &AF_N : &AF_L;
    int32_t pad = g->pad, room = gw - 2 * pad, uw, x, i, two = 0, kn = -1;
    uint32_t kl;
    uint16_t col;
    if (ux.glob && !ux.bw && vc == T_THEME)
        vc = grad_col(gx + gw / 2);
    col = vt(vc, T_BG);
    if (big) {
        int ok = vb[0] != 0;
        for (i = 0; vb[i]; i++)
            ok &= (vb[i] >= '0' && vb[i] <= '9') || vb[i] == 'A' || vb[i] == 'B';
        if (ok) {
            cv_text_fit(pad, UT_TY(X, g->val_base), &AF_X, vb, col, T_BG, room);
            if (!UT_CARD_BIG_BAR)
                ratio = -1;
        } else
            big = 0;
    }
    if (!big) {
        uint16_t lc = hot ? T_ACCENT : grid_mot ? T_THEME : T_MID;
        int32_t lroom = gw - pad - g->lbl_dx - g->lbl_pad_r;
        if (label[0] && g->area) {
            char one[24], l1[24];
            const char *l2 = area_label_lines(label, one, l1, lroom);
            if (l2) {
                int32_t t1, t2, w1, w2;
                int o1;
                lbl_quiet = 1;
                card_label(c, pad, pad + g->lbl_dx, g->lbl_base - UT_A_LBL2_PITCH, l1, lc, lroom);
                t2 = lbl_trk(c, pad + g->lbl_dx, &AF_S, l2, lroom);
                text_trk = t2;
                cv_text_on(pad + g->lbl_dx, UT_TY(S, g->lbl_base), &AF_S, l2, lc, T_BG);
                text_trk = 0;
                lbl_quiet = 0;
                t1 = lbl_t(pad + g->lbl_dx, &AF_S, l1, &o1);
                w1 = lbl_adv(&AF_S, l1, t1);
                w2 = lbl_adv(&AF_S, l2, t2);
                CARD_LABEL_FIT_HOOK(c, one, lbl_adv(&AF_S, one, 0), lroom, 2, t1 < t2 ? t1 : t2, w1 > w2 ? w1 : w2, 2);
            } else
                card_label(c, pad, pad + g->lbl_dx, g->lbl_base, one, lc, lroom);
        } else if (label[0])
            card_label_c2(g, c, pad, label, lc, lroom);
        if (g->pill_base)
            kn = kc_tag(vb, &kl);
        if (unit[0] == '/' && vf == &AF_N)
            vf = &AF_L;
        uw = card_uw(g, vf, unit);
        if (vf == &AF_N && text_w(vf, vb) + uw > room)
            vf = &AF_L;
        uw = card_uw(g, vf, unit);
        if (g->bold) {
            if (vf == &AF_L && text_w(vf, vb) + uw > room)
                vf = &AF_T;
        } else {
            if (vf == &AF_L && text_w(vf, vb) + uw > room)
                vf = &AF_T;
            uw = card_uw(g, vf, unit);
            if (text_w(vf, vb) + uw > room)
                vf = &AF_S;
        }
        uw = card_uw(g, vf, unit);
        for (i = 0; val[i] && val[i] != '\n'; i++)
            ;
        if (kn >= 0) {
            cv_keycap(pad, g->pill_base - KC_H + 1, (uint32_t)kn, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_KINK, T_BG);
            ratio = -1;
        } else if (vf == &AF_S && text_w(vf, vb) + uw > room && val[i]) {
            char v1[PV_LEN];
            str_cpy(v1, val, (uint32_t)i + 1u);
            if (g->cut) {
                cv_text_on(pad, UT_TY(S, g->val2_b1), &AF_S, v1, col, T_BG);
                cv_text_on(pad, UT_TY(S, g->val2_b2), &AF_S, val + i + 1, col, T_BG);
            } else {
                cv_text_fit(pad, UT_TY(S, g->val2_b1), &AF_S, v1, col, T_BG, room);
                cv_text_fit(pad, UT_TY(S, g->val2_b2), &AF_S, val + i + 1, col, T_BG, room);
            }
            two = 1;
        } else if (vb[0]) {
            int32_t ty = card_ty(vf, g->val_base), ug;
            int32_t dx = g->cut && vf == &AF_N ? UT_T2_NUM_DX : 0;
            uint16_t ucol;
            const aafont_t *uf = card_unit(g, vf, unit, &ug, &ucol);
            x = (g->cut ? cv_text_on(pad + dx, ty, vf, vb, col, T_BG) : cv_text_fit(pad, ty, vf, vb, col, T_BG, room - uw)) - dx;
            if (unit[0])
                cv_text_on(x + ug, card_ty(uf, g->val_base), uf, unit, ucol, T_BG);
        }
    }
    if ((ratio >= 0 && !two) || (g->seg && cell_seg_n > 1u && !big)) {
        int32_t bw = gw - 2 * pad, fx = (ratio * bw + 500) / 1000;
        uint16_t gc = hot ? T_ACCENT : vc == T_DIM ? T_DIM : ux.glob && !ux.bw ? grad_col(gx + gw / 2) : T_THEME;
        uint16_t rest = ux_mix(T_BASE, T_THEME, UT_CARD_BAR_REST_PCT);
        cv_rrect(pad, g->bar_y, bw, UT_CARD_BAR_H, UT_CARD_BAR_R, rest, T_BG);
        if (g->seg && cell_seg_n > 1u) {
            int32_t sx = pad + (int32_t)cell_seg_i * bw / (int32_t)cell_seg_n, ex = pad + ((int32_t)cell_seg_i + 1) * bw / (int32_t)cell_seg_n;
            cv_rrect(sx, g->bar_y, ex - sx, UT_CARD_BAR_H, UT_CARD_BAR_R, gc, rest);
        } else if (ctr) {
            int32_t half = bw / 2, ext = (ratio - 500) * half / 500, x0 = pad + half;
            cv_rrect(ext < 0 ? x0 + ext : x0 - (ext ? 0 : 1), g->bar_y, ext < 0 ? -ext : ext < 2 ? 2 : ext, UT_CARD_BAR_H, UT_CARD_BAR_R, gc, rest);
        } else
            cv_rrect(pad, g->bar_y, fx < UT_CARD_BAR_MIN ? UT_CARD_BAR_MIN : fx, UT_CARD_BAR_H, UT_CARD_BAR_R, gc, rest);
    }
    (void)gh;
}
static void card_t4_paint(uint32_t c, int32_t gw, int32_t gh, const char *label, const char *vb, const char *unit, uint16_t vc, int32_t ratio, int hot, int ctr)
{
    const aafont_t *vf = &AF_L;
    int32_t pad = UT_T4_PAD, room = gw - 2 * pad, uw = unit[0] ? text_w(&AF_M, unit) + UT_T4_UNIT_GAP : 0, x;
    uint16_t grey = ux_mix(T_BASE_P1, T_TEXT, UT_GREY_PCT), col = vt(vc, T_BG);
    if (label[0])
        dot_label(c, pad, pad + UT_T4_LBL_DX, UT_T4_LBL_BASE, label, hot ? T_ACCENT : T_TEXT, hot ? T_ACCENT : grey, gw - pad - UT_T4_LBL_DX - 4, T_BG);
    if (text_w(vf, vb) + uw > room)
        vf = &AF_M;
    if (text_w(vf, vb) + uw > room)
        vf = &AF_S;
    if (vb[0]) {
        x = cv_text_on(pad, card_ty(vf, UT_T4_VAL_BASE), vf, vb, col, T_BG);
        if (unit[0])
            cv_text_on(x + UT_T4_UNIT_GAP, UT_TY(M, UT_T4_VAL_BASE), &AF_M, unit, grey, T_BG);
    }
    if (ratio >= 0) {
        int32_t bw = gw - 2 * pad, fx = (ratio * bw + 500) / 1000;
        uint16_t gc = hot ? T_ACCENT : vc, rest = ux_mix(T_BASE_P1, T_TEXT, UT_T4_TRACK_PCT);
        cv_rrect(pad, UT_T4_BAR_Y, bw, UT_T4_BAR_H, UT_T4_BAR_R, rest, T_BG);
        if (ctr) {
            int32_t half = bw / 2, ext = (ratio - 500) * half / 500, x0 = pad + half;
            cv_rect(x0, UT_T4_BAR_Y - UT_T4_TICK_DY, 1, UT_T4_BAR_H + 2 * UT_T4_TICK_DY, grey);
            if (ext)
                cv_rrect(ext < 0 ? x0 + ext : x0, UT_T4_BAR_Y, ext < 0 ? -ext : ext, UT_T4_BAR_H, UT_T4_BAR_R, gc, rest);
        } else
            cv_rrect(pad, UT_T4_BAR_Y, fx < UT_T4_BAR_MIN ? UT_T4_BAR_MIN : fx, UT_T4_BAR_H, UT_T4_BAR_R, gc, rest);
    }
}
static void card_t7_paint(uint32_t c, int32_t gw, int32_t gh, const char *label, const char *vb, const char *unit, uint16_t vc, int hot)
{
    const aafont_t *vf = &AF_L;
    int32_t room = gw - UT_T7_VAL_X - UT_T7_VAL_PAD_R, uw = unit[0] ? text_w(&AF_M, unit) + UT_CARD_UNIT_GAP : 0, x;
    if (label[0])
        card_label(c, UT_T7_DOT_X, UT_T7_LBL_DX, UT_T7_LBL_BASE, label, hot ? T_ACCENT : T_MID, gw - UT_T7_LBL_DX - 3);
    if (text_w(vf, vb) + uw > room)
        vf = &AF_M;
    if (text_w(vf, vb) + uw > room)
        vf = &AF_S;
    if (vb[0]) {
        x = cv_text_on(UT_T7_VAL_X, card_ty(vf, UT_T7_VAL_BASE), vf, vb, vt(vc, T_BG), T_BG);
        if (unit[0])
            cv_text_on(x + UT_CARD_UNIT_GAP, UT_TY(M, UT_T7_VAL_BASE), &AF_M, unit, T_MID, T_BG);
    }
}
static void k1_line(const char *label, const char *value, const char *unit, const char *after, uint16_t vc, uint16_t ac, int after_r, int hot)
{
    int32_t base = UT_A_K1_BASE - UT_A_K1_Y, ty = UT_TY(S, base), x = UT_A_K1_LBL_X;
    uint16_t lc = hot ? T_ACCENT : grid_mot ? T_THEME : T_MID;
    if (label[0]) {
        dot_label(0, UT_A_K1_DOT_X, UT_A_K1_LBL_X, base, label, lc, lc, 240 - UT_A_K1_LBL_X, T_BG);
        x += text_w(&AF_S, label) + UT_A_K1_VAL_GAP;
    }
    if (ux.glob && !ux.bw && vc == T_THEME)
        vc = grad_col(x);
    if (value[0])
        x = cv_text_on(x, UT_TY(T, base), &AF_T, value, vt(vc, T_BG), T_BG);
    if (unit[0])
        x = cv_text_on(x + (unit[0] == '/' ? 0 : text_w(&AF_S, " ")), ty, &AF_S, unit, T_TEXT, T_BG);
    if (after && after[0]) {
        if (!after_r) {
            int32_t xs = x + UT_A_K1_AFTER_GAP, w = text_w(&AF_S, after);
            if (xs + w > UT_A_K1_R + 1)
                xs = UT_A_K1_R + 1 - w;
            if (xs >= x + 4)
                cv_text_on(xs, ty, &AF_S, after, ac, T_BG);
        }
        else if (x + UT_A_K1_AFTER_GAP <= UT_A_K1_R - text_w(&AF_S, after))
            cv_text_r(UT_A_K1_R, ty, &AF_S, after, ac, T_BG);
    }
}
static const char *k1_after_of(char *b, uint16_t *ac, int *right)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    *ac = T_TEXT;
    *right = 0;
    if (k1_after_next) {
        *ac = k1_after_col;
        *right = k1_after_r;
        str_cpy(b, k1_after_next, 24);
        return b;
    }
    if (pg->graph == GR_CHORD && t->p[P_CHRD]) {
        uint8_t nn[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        if (chord_last.n) {
            r = chord_last.root;
            mask = chord_last.mask;
        } else
            (void)chord_make(t, (uint32_t)(60 + root_of(t)), nn, &r, &mask);
        chord_name(b, (uint32_t)r, mask);
        return b;
    }
    if (pg->graph == GR_ARP && arp_drawn(t) && !t->nheld) {
        *right = 1;
        str_cpy(b, "EXAMPLE: C E G", 24);
        return b;
    }
    return 0;
}
#define room_scale_card (COL_W - 8)
static void draw_card_grid(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio, int hot, int ctr)
{
    char lb[24], vb[PV_LEN], dg[2], key[16];
    uint32_t i, h;
    const aafont_t *vf = &AF_L;
    int32_t x, uw = unit[0] ? text_w(&AF_S, unit) : 0, vy, gx, gy, gw, gh, vcy = grid_on == 2 ? 36 : grid_on == 5 ? 38 : 30;
    const char *desc = grid_d;
    int big1 = grid_on == 1 && grid_big;
    grid_d = 0;
    if (grid_on == 1)
        grid_big = 0;
    if (grid_on == 2 && grid_wide && c == 3u)
        return;
    char ab[24];
    const char *after = 0;
    uint16_t acol = T_TEXT;
    int aright = 0;
    if (AREA_ON && c == 0u)
        after = k1_after_of(ab, &acol, &aright);
    k1_after_next = 0;
    grid_geo(c, &gx, &gy, &gw, &gh);
    if (!gw)
        return;
    for (i = 0; label[i] && i + 1u < sizeof lb; i++)
        lb[i] = label[i] == '\n' ? ' ' : label[i];
    lb[i] = 0;
    for (i = 0; val[i] && i + 1u < sizeof vb; i++)
        vb[i] = val[i] == '\n' ? ' ' : val[i];
    vb[i] = 0;
    h = str_hash(str_hash(str_hash(str_hash(0x51u + c, lb), vb), unit), desc ? desc : "") + (uint32_t)vc * 7u + (uint32_t)(ratio + 2) * 131u + (uint32_t)hot * 17u + (uint32_t)ctr * 5u + (uint32_t)grid_mot * 29u + ux.gen * 3u + (uint32_t)gw;
    if (CELLS_ON || AREA_ROW_ON)
        h += (uint32_t)gx * 101u + (uint32_t)gy * 7919u + (uint32_t)cell_seg_n * 977u + (uint32_t)cell_seg_i * 31u + (uint32_t)AREA_TWO * 3331u;
    if (after)
        h = str_hash(h + (uint32_t)acol * 13u + (uint32_t)aright * 7u, after);
    for (i = 0; i < 8u; i++)
        key[i] = (char)('A' + ((h >> (4u * i)) & 15u));
    key[8] = 0;
    if (!ui.force && str_eq(ui.col[c], key))
        return;
    str_cpy(ui.col[c], key, sizeof ui.col[c]);
    cv_begin((uint32_t)gw, (uint32_t)gh, T_BG);
    if (!label[0] && !vb[0]) {
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (AREA_ON && c == 0u) {
        k1_line(lb, vb, unit, after, vc, acol, aright, hot);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (AREA_ROW_ON) {
        card_geo_t ga = grid_on == 5 ? CGE : CGA;
        if (AREA_TWO) {
            ga.lbl_base = (int16_t)(ga.lbl_base + UT_A_LBL2_PITCH);
            ga.val_base = (int16_t)(ga.val_base + UT_A_LBL2_PITCH);
            ga.val2_b1 = (int16_t)(ga.val2_b1 + UT_A_LBL2_PITCH);
            ga.val2_b2 = (int16_t)(ga.val2_b2 + UT_A_LBL2_PITCH);
            ga.bar_y = (int16_t)(ga.bar_y + UT_A_LBL2_PITCH);
            ga.pill_base = (int16_t)(ga.pill_base + UT_A_LBL2_PITCH);
        }
        card_paint(&ga, c, gx, gw, gh, label[0] ? label : "", vb, val, unit, vc, ratio, hot, ctr, 0);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_on == 1 || grid_on == 3) {
        card_paint(grid_on == 1 ? &CG1 : &CG3, c, gx, gw, gh, label[0] ? label : "", vb, val, unit, vc, ratio, hot, ctr, big1);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (CELLS_ON) {
        card_paint(&CG8, c, gx, gw, gh, label[0] ? label : "", vb, val, unit, vc, ratio, hot, ctr, 0);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_on == 7) {
        card_t4_paint(c, gw, gh, lb, vb, unit, vc, ratio, hot, ctr);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_on == 10) {
        card_t7_paint(c, gw, gh, lb, vb, unit, vc, hot);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_big) {
        int ok = 1;
        grid_big = 0;
        for (i = 0; vb[i]; i++)
            ok &= (vb[i] >= '0' && vb[i] <= '9') || vb[i] == 'A' || vb[i] == 'B';
        if (ok && vb[0]) {
            cv_text_fit(4, gh / 2 + 13 - AF_X.asc, &AF_X, vb, vt(vc, T_BG), T_BG, gw - 14);
            cv_blit((uint32_t)gx, (uint32_t)gy);
            return;
        }
    }
    if (label[0]) {
        uint16_t mk = hot ? T_ACCENT : T_TEXT;
        dg[0] = (char)('1' + c);
        dg[1] = 0;
        cv_rrect(4, 6, 11, 11, 5, mk, T_BG);
        cv_text_in(4, 6 + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, dg, T_BG, mk);
        {
            uint16_t lcol = hot ? T_ACCENT : ux_mix(T_BASE, T_TEXT, 44);
            int32_t cut = -1, ly = 11 - AF_S_CAP_Y - AF_S_CAP_H / 2;
            for (i = 0; lb[i]; i++)
                if (lb[i] == ' ')
                    cut = (int32_t)i;
            if (text_w(&AF_S, lb) > gw - 26)
                CARD_LABEL_HOOK(c, lb, text_w(&AF_S, lb), gw - 26);
            if (text_w(&AF_S, lb) > gw - 26 && cut > 0) {
                int32_t nat = text_w(&AF_S, lb);
                char l2g[24], nat_s[24];
                str_cpy(nat_s, lb, sizeof nat_s);
                str_cpy(l2g, lb + cut + 1, sizeof l2g);
                lb[cut] = 0;
                int32_t w1, w2;
                int o1 = lbl_line_lim(19, ly - 6, lb, 19 + gw - 26, lcol, &w1), o2 = lbl_line_lim(19, ly + 7, l2g, 19 + gw - 26, lcol, &w2);
                CARD_LABEL_FIT_HOOK(c, nat_s, nat, gw - 26, o1 && o2 ? 2 : 3, 0, w1 > w2 ? w1 : w2, 2);
                (void)nat; (void)o1; (void)o2;
            } else if (text_w(&AF_S, lb) > gw - 26) {
                int32_t w1;
                int o1 = lbl_line_lim(4, ly + 13, lb, 4 + gw - 12, lcol, &w1);
                CARD_LABEL_FIT_HOOK(c, lb, text_w(&AF_S, lb), gw - 12, o1 ? 2 : 3, 0, w1, 2);
                (void)o1;
            } else
                cv_text_on(19, ly, &AF_S, lb, lcol, T_BG);
        }
    }
    if (text_w(vf, vb) + uw > gw - 14)
        vf = &AF_M;
    if (text_w(vf, vb) + uw > gw - 14)
        vf = &AF_S;
    for (i = 0; val[i] && val[i] != '\n'; i++)
        ;
    if (vf == &AF_S && text_w(vf, vb) + uw > gw - 14 && val[i]) {
        char v1[PV_LEN];
        const char *v2 = val + i + 1;
        str_cpy(v1, val, i + 1u);
        cv_text_fit(4, vcy - AF_S_CAP_Y - AF_S_CAP_H / 2 - 7, &AF_S, v1, vt(vc, T_BG), T_BG, gw - 14);
        cv_text_fit(4, vcy - AF_S_CAP_Y - AF_S_CAP_H / 2 + 6, &AF_S, v2, vt(vc, T_BG), T_BG, gw - 14);
        vb[0] = 0;
    }
    vy = vf == &AF_L ? vcy - AF_L_CAP_Y - AF_L_CAP_H / 2 : vf == &AF_M ? vcy - AF_M_CAP_Y - AF_M_CAP_H / 2 : vcy - AF_S_CAP_Y - AF_S_CAP_H / 2;
    if (ux.glob && !ux.bw && vc == T_THEME)
        vc = grad_col(gx + gw / 2);
    x = cv_text_fit(4, vy, vf, vb, vt(vc, T_BG), T_BG, vf == &AF_S && text_w(vf, vb) + uw <= gw - 8 ? gw - 8 - uw : gw - 14 - uw);
    if (unit[0])
        cv_text_on(x, vy + vf->asc - AF_S.asc, &AF_S, unit, T_MID, T_BG);
    if (desc && desc[0])
        text_wrap(4, vcy + 10, gw - 14, &AF_M, desc, T_TEXT, 14);
    if (ratio >= 0) {
        int32_t bw = gw - 8, fx = ratio * bw / 1000, by = grid_on == 2 ? gh - 4 : grid_on == 5 ? gh - 12 : gh - 10;
        uint16_t gc = hot ? T_ACCENT : vc == T_DIM ? T_DIM : ux.glob && !ux.bw ? grad_col(gx + gw / 2) : T_THEME;
        if (ctr) {
            int32_t half = bw / 2, ext = (ratio - 500) * half / 500, x0 = 4 + half;
            cv_rrect(ext < 0 ? x0 + ext : x0 - (ext ? 0 : 1), by, ext < 0 ? -ext : ext < 2 ? 2 : ext, 3, 1, gc, T_BG);
        } else
            cv_rrect(4, by, fx < 3 ? 3 : fx, 3, 1, gc, T_BG);
    }
    cv_blit((uint32_t)gx, (uint32_t)gy);
}
static void sp_card_set(uint32_t c, const char *label, const char *val, const char *unit);
static void sp_cards_clear(void);
static void draw_column(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon)
{
    if (grid_on == 4 || (grid_on == 3 && c == 0u) || (grid_on == 6 && c >= 2u)) {
        card_hide_next = 0;
        card_mk_next = card_mot_next = card_ctr_next = 0;
        return;
    }
    sp_card_set(c, card_hide_next ? "" : label, card_hide_next ? "" : val, unit);
    char key[64], l1[16];
    const char *l2 = label_split(label, l1);
    char v1[PV_LEN];
    const char *v2 = 0;
    int hot = c == ui.hot_col && ui.hot_t, named = fmt_named, mot = card_mot_next && label[0], strip, snap;
    uint8_t sig;
    uint16_t lc = hot ? T_ACCENT : T_MID;
    int32_t x, lx = 5, uw, room = COL_W - 8;
    const aafont_t *vf = &AF_M;
    uint32_t n, kn;
    int32_t kid = kc_tag(val, &kn);
    int mk = card_mk_next;
    int ctr = card_ctr_next && ratio >= 0;
    uint16_t gcol = T_THEME;
    if (ux.glob && !ux.bw) {
        gcol = grad_col(CARD_X(c) + COL_W / 2);
        if (vc == T_THEME)
            vc = gcol;
    }
    card_ctr_next = 0;
    const char *why = card_why_next;
    card_why_next = 0;
    if (card_hide_next) {
        card_hide_next = 0;
        card_mk_next = 0;
        card_mot_next = 0;
        fmt_named = 0;
        card_mot = (uint8_t)(card_mot & ~(1u << c));
        if (!ui.force && str_eq(ui.col[c], "\x7f"))
            return;
        str_cpy(ui.col[c], "\x7f", sizeof ui.col[c]);
        ui.roll[c].from[0] = 0;
        if (grid_on) {
            int32_t hx, hy, hw, hh;
            if (grid_on == 2 && grid_wide && c == 3u)
                return;
            grid_geo(c, &hx, &hy, &hw, &hh);
            if (!hw)
                return;
            cv_begin((uint32_t)hw, (uint32_t)hh, T_BG);
            cv_blit((uint32_t)hx, (uint32_t)hy);
            return;
        }
        cv_begin(COL_W, COL_H, T_BG);
        cv_blit((uint32_t)CARD_X(c), Y_LABEL);
        return;
    }
    if (grid_on) {
        int hot_g = c == ui.hot_col && ui.hot_t, ctr_g = ctr;
        if (named && ((grid_on == 1 && !UT_CARD_ENUM_BAR) || (grid_on == 5 && !UT_T2_ENUM_BAR)))
            ratio = -1;
        if (named && CARD_SEG_ON)
            ratio = -1;
        fmt_named = 0;
        card_mk_next = 0;
        card_mot_next = 0;
        card_ctr_next = 0;
        card_why_next = 0;
        card_mot = (uint8_t)((card_mot & ~(1u << c)) | (uint32_t)mot << c);
        grid_mot = (uint8_t)mot;
        if (str_eq(unit, label))
            unit = "";
        draw_card_grid(c, label, val, unit, vc, ratio, hot_g, ctr_g);
        grid_mot = 0;
        return;
    }
    fmt_named = 0;
    card_mk_next = 0;
    card_mot_next = 0;
    card_mot = (uint8_t)((card_mot & ~(1u << c)) | (uint32_t)mot << c);
    if (str_eq(unit, label))
        unit = "";
    icon = ICON_NONE;
    if (l2) {
        icon = ICON_NONE;
        ratio = -1;
        why = 0;
    }
    if (!l2) {
        uint32_t i;
        for (i = 0; val[i] && i < PV_LEN - 1u; i++)
            if (val[i] == '\n') {
                str_cpy(v1, val, i + 1u);
                v2 = val + i + 1;
                ratio = -1;
                why = 0;
                break;
            }
    }
    str_cpy(key, label, 12);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), val, PV_LEN);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), unit, 8);
    n = str_len(key);
    key[n] = (char)('A' + (vc & 15u));
    key[n + 1] = (char)('A' + ((vc >> 4) & 15u));
    key[n + 2] = (char)('A' + ((vc >> 8) & 15u));
    key[n + 3] = (char)('A' + (vc >> 12));
    key[n + 4] = (char)(' ' + (ratio < 0 ? 0 : 1 + ratio * (COL_W - 10) / 1000));
    key[n + 5] = (char)(icon == ICON_NONE ? '~' : '!' + icon % 90u);
    key[n + 6] = (char)('0' + hot + 2 * mot + 16 * mk + 32 * ctr);
    key[n + 7] = (char)(why ? '#' + (int)(str_hash(5u, why) & 31u) : '-');
    key[n + 8] = (char)(why ? '#' + (int)((str_hash(5u, why) >> 5) & 31u) : '-');
    key[n + 9] = 0;
    uw = unit[0] ? text_w(&AF_S, unit) : 0;
    if (!v2 && !l2 && kid < 0 && !why && text_w(&AF_S, val) + uw > room) {
        uint32_t i;
        for (i = 0; val[i] && i + 1u < PV_LEN; i++)
            if (val[i] == ' ') {
                str_cpy(v1, val, i + 1u);
                if (text_w(&AF_S, v1) <= room && text_w(&AF_S, val + i + 1) + uw <= room) {
                    v2 = val + i + 1;
                    ratio = -1;
                    break;
                }
            }
    }
    if (why)
        vf = &AF_S;
    if (v2 || text_w(vf, val) + uw > room || l2) {
        vf = &AF_S;
        if (!l2)
            CARD_HOOK(val, unit);
    }
    sig = (uint8_t)str_hash(str_hash(0u + ux.gen * 64u, label), unit);
    snap = ui.force || sig != ui.roll[c].sig;
    strip = !snap && str_eq(key, ui.col[c]);
    if (strip && !ui.roll[c].from[0])
        return;
    if (strip) {
        cv_begin(COL_W, ROLL_H, T_BG);
        cv_oy = -ROLL_Y;
    } else {
        char ov[PV_LEN];
        const char *k = ui.col[c];
        uint32_t i = 0;
        while (*k && *k != '|')
            k++;
        while (*k && k[1] && k[1] != '|' && i + 1u < sizeof ov)
            ov[i++] = *++k;
        ov[i] = 0;
        ui.roll[c].sig = sig;
        if (!str_eq(ov, val))
            roll_note(c, ov, val, snap || named || vf != &AF_M || kid >= 0);
        else if (snap)
            ui.roll[c].from[0] = 0;
        str_cpy(ui.col[c], key, sizeof ui.col[c]);
        cv_begin(COL_W, COL_H, T_BG);
    }
    if (label[0] || val[0]) {
        if (!strip && label[0]) {
            char dg[2] = {(char)('1' + c), 0};
            int wide = text_w(&AF_S, l2 ? (text_w(&AF_S, l1) > text_w(&AF_S, l2) ? l1 : l2) : label) > COL_W - 19;
            if (!wide) {
                cv_rrect(4, 4, 11, 11, 5, hot ? T_ACCENT : T_TEXT, T_BG);
                cv_text_in(4, 4 + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, dg, T_BG, hot ? T_ACCENT : T_TEXT);
                lx = 17;
            } else
                lx = 5;
        }
        if (!strip && l2) {
            if (mot)
                lc = hot ? T_ACCENT : T_THEME;
            card_label_line(c, lx, 2, l1, hot, lc);
            card_label_line(c, lx, 15, l2, hot, lc);
        } else if (!strip && label[0]) {
            const aafont_t *lf = &AF_S;
            int32_t lw = text_w(lf, label), ix = lx, ly = v2 ? 2 : 3;
            if (lw > COL_W - 2 - lx && !lbl_fits(lx, lf, label, -LBL_TRK_MAX))
                CARD_LABEL_HOOK(c, label, lw, COL_W - 2 - lx);
            int32_t cy = ly + AF_S_CAP_Y, chh = AF_S_CAP_H;
            uint32_t ic = ICON_NONE;
            if (mot && ix + ICON_CELL + ICON_GAP + lw > COL_W - 2)
                ix = COL_W - 2 - lw - ICON_GAP - ICON_CELL;
            if (LRRY_ICONS && ic != ICON_NONE && ix >= 1 && ix + ICON_CELL + ICON_GAP + lw <= COL_W - 2) {
                GFX_HOOK_ALIGN(ix, cy, ix, cy + chh, AL_V, "card icon on its label's line");
                lx = ix + cv_icon_in(ix, cy, 0, chh, ICON_CELL, ic,
                                     mot ? (hot ? T_ACCENT : T_THEME) : lc, T_BG) + ICON_GAP;
            }
            else if (mot)
                lc = hot ? T_ACCENT : T_THEME;
            text_trk = lbl_trk(c, lx, lf, label, COL_W - 2 - lx);
            if (hot && T_ACCENT == T_MID) {
                int32_t b[4], w;
                text_ink(lf, label, b);
                w = b[2] - b[0] + 4;
                if (w > COL_W + 1 - lx - b[0]) w = COL_W + 1 - lx - b[0];
                cv_rrect(lx + b[0] - 2, cy - 3, w, 15, 3, T_ACCENT, T_BG);
                GFX_HOOK_ALIGN(lx + b[0] - 2, cy - 3, lx + b[0] - 2 + w, 18, AL_HV,
                               "card label chip (MONO hot)");
                cv_text_on(lx, ly, lf, label, T_INK, T_ACCENT);
            } else
                cv_text_on(lx, ly, lf, label, lc, T_BG);
            text_trk = 0;
        }
        if (v2) {
            if (text_w(vf, v1) > room)
                CARD_VALUE_HOOK(c, v1, text_w(vf, v1), room);
            if (text_w(vf, v2) + uw > room)
                CARD_VALUE_HOOK(c, v2, text_w(vf, v2) + uw, room);
            cv_text_on(5, 15, vf, v1, vt(vc, T_BG), T_BG);
            x = cv_text_on(5, 28, vf, v2, vt(vc, T_BG), T_BG);
        } else if (kid >= 0)
            x = cv_keycap(5, 20, (uint32_t)kid, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_KINK, T_BG);
        else if (vf == &AF_M) {
            if (!ui.roll[c].from[0] && val[0])
                GFX_HOOK_ALIGN(0, ROLL_Y, COL_W, ROLL_Y + ROLL_H, AL_V, "card value in its roll window");
            x = roll_text(c, 5, 17, val, vt(vc, T_BG));
        } else {
            if (text_w(vf, val) + uw > room)
                CARD_VALUE_HOOK(c, val, text_w(vf, val) + uw, room);
            x = cv_text_on(5, l2 ? 28 : why ? 17 : 20, vf, val, vt(vc, T_BG), T_BG);
        }
        if (unit[0]) {
            GFX_HOOK_ALIGN(0, 0, 0, vf == &AF_M ? 17 + AF_M.asc : (l2 || v2 ? 28 : 20) + AF_S.asc, AL_B, "card unit on its value's baseline");
            cv_text_on(x, l2 || v2 ? 28 : 20, &AF_S, unit, T_MID, T_BG);
        }
        if (!strip && why) {
            GFX_HOOK_ALIGN(0, 28, 0, 28 + AF_S.asc, AL_B, "card reason under its value");
            cv_text_fit(5, 28, &AF_S, why, T_MID, T_BG, room + 1);
        }
        if (!strip && ratio >= 0 && !why) {
            int32_t gw = COL_W - 10, fx = ratio * gw / 1000;
            if (ctr) {
                int32_t half = gw / 2, ext = (ratio - 500) * half / 500, x0 = 5 + half;
                cv_rrect(ext < 0 ? x0 + ext : x0 - (ext ? 0 : 1), 38, ext < 0 ? -ext : ext < 2 ? 2 : ext, 3, 1, hot ? T_ACCENT : vc == T_DIM ? T_DIM : gcol, T_BG);
            } else
            cv_rrect(5, 38, fx < 3 ? 3 : fx, 3, 1, hot ? T_ACCENT : vc == T_DIM ? T_DIM : gcol, T_BG);
        }
        if (!strip && mk)
            cv_rrect(5, 42, 7, 2, 1, T_ACCENT, T_BG);
    }
    cv_oy = 0;
    cv_blit((uint32_t)CARD_X(c), Y_LABEL + (strip ? ROLL_Y : 0));
}

static const char *clock_why(int clk_card)
{
    uint32_t st = clock_state(), s = clock_src();
    if (song.g[G_CLOCK] == CLK_AUTO && clk_card)
        return val_shown(&GP[G_CLOCK], GP[G_CLOCK].names[s]);
    return !st ? 0 : st == 2u ? "NO CLK" : s == 1u ? "USB" : "TRS MIDI";
}

static void draw_column_hide(uint32_t c)
{
    card_hide_next = 1;
    draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
}
static int twin_card_hidden(const track_t *t, const int16_t *vp)
{
    if (vp == &t->p[P_TW_CUTOFF] || vp == &t->p[P_TW_RES])    
        return !twin_on(t);
    if (vp == &XV(t, X_CY_TW_CUTOFF) || vp == &XV(t, X_L2_TW_RES) || vp == &XV(t, X_L2_BLEND))
        return !twin_on(t);
    if (vp > &XV(t, X_ROUTE) && vp <= &XV(t, X_TW_LFO2))
        return !twin_on(t) || (t->p[P_TWTYPE] == TT_COMB && (vp == &XV(t, X_LINK) || vp == &XV(t, X_TW_KTRK)));
    return 0;
}
#define LRRY_DIRT_CRUSH 5
static int lrry_card_hidden(const track_t *t, const int16_t *vp)
{
    static const uint8_t NP[8] = {0, 0, 0, 1, 1, 3, 2, 1};
    uint32_t k;
    if (vp < &XV(t, 0) || vp > &XV(t, NX - 1)) {
        if (vp == &t->p[P_DADRY])
            return !XV(t, X_DATYPE);
        if (vp == &t->p[P_DBDRY])
            return !XV(t, X_DBTYPE);
        return vp == &t->p[P_DA_DRIVE] && !XV(t, X_DATYPE);
    }
    k = (uint32_t)(vp - &XV(t, 0));
    if (k >= X_O1P1 && k <= X_O1P3)
        return k - X_O1P1 >= NP[clamp(XV(t, X_O1MODEL), 0, 7)];
    if (k >= X_O2P1 && k <= X_O2P3)
        return k - X_O2P1 >= NP[clamp(XV(t, X_O2MODEL), 0, 7)];
    if (k == X_TW_PAN)
        return !twin_on(t);
    if (k == X_DALVL || k == X_DAPAN)
        return !XV(t, X_DATYPE);
    if (k == X_DBDRV || k == X_DBLVL || k == X_DBPAN || k == X_EDBDRV)
        return !XV(t, X_DBTYPE);
    return 0;
}
static int32_t twin_card(const track_t *t, const int16_t *vp, const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    int comb = t->p[P_TWTYPE] == TT_COMB;
    if (d->fmt == F_ENUM && d->names && (vp == &t->p[P_TWTYPE] || (vp >= &XV(t, 0) && vp <= &XV(t, NX - 1)))) {
        str_cpy(val, val_shown(d, d->names[clamp(v, d->min, d->max)]), PV_LEN);
        if (d->unit)
            *unit = d->unit;
        if (vp == &t->p[P_TWTYPE])
            return -1;
        return d->max < 2 ? -1 : RATIO(d, enum_rank(d, v));
    }
    if ((vp == &t->p[P_DA_DRIVE] && XV(t, X_DATYPE) == LRRY_DIRT_CRUSH) || (vp == &XV(t, X_DBDRV) && XV(t, X_DBTYPE) == LRRY_DIRT_CRUSH)) {
        fmt_int(val, 24 - (clamp(v, 0, 127) * 23 + 63) / 127);
        *unit = "";
        return clamp(v, 0, 127) * 1000 / 127;
    }
    if (vp == &t->p[P_DA_DRIVE]) {
        if (v <= 0)
            str_cpy(val, "OFF", 12);
        else
            fmt_int(val, v);
        *unit = "";
        return v * 1000 / 127;
    }
    if (vp == &t->p[P_BLEND]) {
        if (v <= -64) {
            str_cpy(val, "MULTI", 12);
        } else if (v >= 63) {
            str_cpy(val, "TWIN", 12);
        } else if (!v) {
            str_cpy(val, "BOTH", 12);
        } else {
            char b[8];
            fmt_int(b, v < 0 ? -v * 100 / 64 : v * 100 / 63);
            str_cpy(val, v < 0 ? "MULTI\n" : "TWIN\n", 12);
            str_cpy(val + str_len(val), b, 5);
            str_cpy(val + str_len(val), "%", 2);
        }
        *unit = "";
        card_ctr_next = 1;
        return 500 + v * 500 / (v < 0 ? 64 : 63);
    }
    if (vp == &t->p[P_TW_CUTOFF] && (comb || XV(t, X_LINK))) {
        card_ctr_next = 1;
        return 500 + clamp(v, d->min, d->max) * 500 / (comb ? 24 : TW_OFF_MAX);
    }
    if (vp == &t->p[P_TW_RES] && comb) {
        card_ctr_next = 1;
        return 500 + clamp(v, -64, 63) * 500 / (v < 0 ? 64 : 63);
    }
    return -2;
}
static int card_hidden_vp(const int16_t *vp)
{
    const track_t *t = TSEL;
    if (!vp)
        return 0;
    if (mods_fade_vp(vp))
        return 1;
    if (twin_card_hidden(t, vp) || lrry_card_hidden(t, vp))
        return 1;
    if (vp == &song.g[G_BPM] && clock_src())
        return 1;
    if (vp >= song.g && vp < song.g + G_COUNT && dly_mode_why((uint32_t)(vp - song.g)))
        return 1;
    if (vp == &XV(t, X_STRUM) && !strum_acts(t))
        return 1;
    if (vp == &t->p[P_SDIR] && t->p[P_AMODE] != AM_SEQ_ID)
        return 1;
    if (vp == &t->p[P_PRIO] && t->p[P_VOICE] == V_POLY)
        return 1;
    if (vp == &t->p[P_DETUNE] && t->p[P_VOICE] != V_UNISON)
        return 1;
    if (vp == &t->p[P_SPRD] && (t->p[P_VOICE] == V_MONO || t->p[P_VOICE] == V_LEGATO))
        return 1;
    if ((vp == &t->p[P_ED_TIMBRE] || vp == &t->p[P_LD_TIMBRE] || vp == &t->p[P_FE_TIMBRE] || vp == &t->p[P_L2_TIMBRE]) && mod_shp_inert(t))
        return 1;
    return (vp == &t->p[P_LRATE] && t->p[P_LSYNC]) || (vp == &t->p[P_L2RATE] && t->p[P_L2SYNC]);
}

static int byp_card(const page_t *pg, const int16_t *vp)
{
    static const struct { const char *title; uint16_t part; uint8_t sh; } B[] = {
        {"MULTI FILTER 1/2", BY_MULTI, 0}, {"MULTI FILTER 2/2", BY_MULTI, 0}, {"TWIN FILTER", BY_TWIN, 0}, {"TWIN CUTOFF MOD", BY_TWIN, 0},
        {"LFO 1", BY_LFO1, 0}, {"LFO 1 TRIG", BY_LFO1, 0}, {"LFO 1 DEST", BY_LFO1, 0},
        {"LFO 2", BY_LFO2, 0}, {"LFO 2 TRIG", BY_LFO2, 0}, {"LFO 2 DEST", BY_LFO2, 0},
        {"FILTER ENV", BY_ENV2, 0}, {"FILTER ENV DEST", BY_ENV2, 0}, {"CYCLE ENV 1/2", BY_CYC, 0}, {"CYCLE ENV 2/2", BY_CYC, 0},
        {"DIRT A", BY_DIRTA, 0}, {"DIRT B", BY_DIRTB, 0},
        {"SENDS", BY_SEND, 0},
        {"CHORUS", 0, BYS_CHO}, {"DELAY 1/2", 0, BYS_DLY}, {"DELAY 2/2", 0, BYS_DLY}, {"REVERB 1/2", 0, BYS_REV}, {"REVERB 2/2", 0, BYS_REV},
        };
    uint32_t i;
    if (!(byp_m | byp_sh))
        return 0;
    if (pg->scope == SC_GLOBAL && pg->id[0] == GP_TPAN)
        return vp == &XV(TSEL, X_MF_PAN) ? (byp_m & BY_MULTI) != 0u : vp == &XV(TSEL, X_TW_PAN) ? (byp_m & BY_TWIN) != 0u : (byp_sh & BYS_MST) != 0u;
    if (str_eq(pg->title, "FX"))
        return (byp_m & BY_SEND) != 0u;
    for (i = 0; i < sizeof B / sizeof B[0]; i++)
        if (str_eq(pg->title, B[i].title))
            return (byp_m & B[i].part) != 0u || (byp_sh & B[i].sh) != 0u;
    return 0;
}

static void draw_act_column(uint32_t c, const char *label, uint16_t vc, uint32_t icon)
{
    int picked = act_col() == c + 1u;
    draw_column(c, label, picked || AREA_ON ? "[OCT+]" : "--", "", picked ? (act_ready() ? T_ACCENT : T_DIM) : vc, -1, icon);
}

static void sound_name(const track_t *t, char *b)
{
    b[0] = 0;
    if (t->user)
        sl_name((uint32_t)t->user - 1u, b);
    else
        str_cpy(b, ds_name(t->preset), 16);
}

static void sound_label(const track_t *t, char *b)
{
    uint32_t sl = slot_of(t);
    b[0] = 0;
    if (sl < UP_SLOTS) {
        up_slot_label(b, sl);
        str_cpy(b + str_len(b), " ", 2);
    }
    sound_name(t, b + str_len(b));
}
static void foot_label(const track_t *t, char *pf, char *full)
{
    uint32_t sl = slot_of(t);
    pf[0] = 0;
    if (sl < UP_SLOTS) {
        up_slot_label(pf, sl);
        str_cpy(pf + str_len(pf), " ", 2);
    }
    str_cpy(pf + str_len(pf), CAT_NAME[track_cat(t)], 12 - str_len(pf));
    str_cpy(full, pf, 32);
    str_cpy(full + str_len(full), "  ", 32 - str_len(full));
    sound_name(t, full + str_len(full));
}

#define FT_R 232
static int foot_arp_page(void)
{
    return !ui.layer && !page_over && cur_page()->fam == FAM_ARP;
}
static uint32_t off_screen(void)
{
    if (ui.menu || ui.uboot || ui.confirm || name_on())
        return 0;
    return ui.layer ? off_layer(ui.layer) : off_module(cur_page());
}
static int foot_steps(void)
{
    if (off_screen())
        return 0;
    if (ui.layer)
        return ui.layer == LAYER_SEQ;
    if (page_over)
        return 0;
    if (cur_page()->graph == GR_ROLL || cur_page()->graph == GR_SEQHELP)
        return 0;
    return cur_page()->fam == FAM_SEQ || (cur_page()->fam == FAM_ARP && arp_mode(TSEL) == AM_SEQ);
}
static uint32_t foot_playhead(const track_t *t)
{
    uint32_t k;
    if (foot_arp_page()) {
        uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
        if (!t->nheld || t->arp_idx == 0xFFFFFFFFu)
            return 0xFFu;
        k = arp_seq_pos(t, len, 0);
    } else {
        if (!song.playing)
            return 0xFFu;
        k = t->seq_idx;
    }
    return k / 16u == ui.bank ? k : 0xFFu;
}
#define FOOT_CT_R UT_FOOT_CT_R
static uint32_t foot_names(void)
{
    const page_t *pg = cur_page();
    if (pg->scope == SC_GLOBAL && pg->fam != FAM_FX && pg->fam != FAM_GLO && !ui.layer && !name_on())
        return 0u;
    return 2u;
}
static int32_t foot_scroll(const char *s, int32_t w)
{
    int32_t over = text_w(&AF_S, s) - w, cyc, t;
    if (over <= 0 || w <= 0 || (ui_prefs & PREF_ANIM_OFF))
        return 0;
    cyc = 1200 + over * 40 + 1200;
    t = (int32_t)(fm1_ms % (uint32_t)cyc);
    return t < 1200 ? 0 : t < 1200 + over * 40 ? (t - 1200) / 40 : over;
}
#define UI_PATCH_HI_MS 1000u
static int foot_patch_hi(void)
{
    return ui.patch_hi_t0 && (uint32_t)(fm1_ms - ui.patch_hi_t0) < UI_PATCH_HI_MS;
}
static void draw_foot(void)
{
    char s[48], pn[32], pf[12], ti[28], ct[8], ln[56], pfl[24], pfr[24];
    const track_t *t = TSEL;
    uint32_t sig;
    const char *save_hint;
    int32_t ctp, rdot;
    uint32_t fnm;
    int foot_short;
    pfl[0] = pfr[0] = 0;

    foot_label(t, pf, pn);
    if (ui.layer) {
        layer_foot_title(ti, ct);
    } else {
        page_parts(ti, ct);
    }
    s[0] = 0;
    str_cpy(s + str_len(s), pn, 32);
    str_cpy(s + str_len(s), ct, sizeof ct);
    sig = str_hash(0x9E3779B9u, s) + (uint32_t)ui.layer * 4177u + (song.rec ? (song.rec & 1u ? 0x2B1Fu : 0x3C27u) : 0u);
    if (foot_steps()) {
        uint32_t ph = foot_playhead(t);
        sig += 0x57E9u + ph * 97u + (song.seq_mode && !foot_arp_page() ? ui.cursor : 0xFFu) * 3001u + steps_hash(t) + ui.bank * 7u + (uint32_t)t->p[P_SLEN] * 13u;
    }
    save_hint = !ui.ml.on && !ui.layer && !off_screen() && (grid_on != 16 || UT_T3_HINT) && (cur_page()->graph == GR_PATS || cur_page()->graph == GR_BROWSE)
                    ? (cur_page()->graph == GR_PATS ? "Hold SAVE = save pattern" : "Hold SAVE = save patch") : 0;
    if (save_hint)
        sig = str_hash(sig + 0x5A7Eu, save_hint);
    if (ui.ml.on) {
        ml_line(ln);
        sig += str_hash(0x1EA2u, ln);
    }
    if (pfl[0])
        sig = str_hash(str_hash(sig + 0x9E2Fu, pfl), pfr);
    sig += (uint32_t)batt_shown() * 7777u;
    fnm = foot_names();
    sig += fnm * 3571u + (uint32_t)foot_patch_hi() * 8209u;
    ctp = FOOT_CT_R * 16 - (ct[0] ? text_w16(&AF_S, ct) : 0);
    rdot = foot_rec_dot(ctp);
    {
        int32_t pen = UT_FOOT_X * 16;
        int32_t nw = (rdot ? rdot : (ctp >> 4)) - UT_FOOT_WORD_GAP - (pen >> 4);
        sig += (uint32_t)foot_scroll(pn, nw) * 131u;
    }
    if (!ui.force && sig == ui.foot_sig)
        return;
    ui.foot_sig = sig;
    foot_short = (grid_on == 1 || grid_on == 3 || grid_on == 4 || grid_on == 5 || grid_on == 7 || grid_on == 9 || grid_on == 10 || grid_on == 11 || grid_on == 12 || grid_on == 13 || grid_on == 14 || grid_on == 15 || grid_on == 16 || grid_on == 17) && !pfl[0] && !save_hint && !foot_steps();
    cv_begin(240, foot_short ? H_FOOT - 15 : pfl[0] ? H_FOOT + 15 : H_FOOT, T_BG);
    cv_oy = foot_short ? -15 : pfl[0] ? 15 : 0;
    if (ui.ml.on) {
        const int32_t ly = foot_short ? UT_FOOT_BASE - Y_FOOT - AF_S_CAP_Y - AF_S_CAP_H + 1 : 2 - 3;
        khint_t kh = {KC_OCTUP, "DONE"};
        int32_t kw = kh_w(KC_OCTUP, "DONE"), mt;
        int mok;
        mt = lbl_t_l(8, &AF_S, ln, &mok, 8 + 232 - kw - 8 - 8);
        if (mt) {
            text_trk = mt;
            cv_text_flags(8, ly, &AF_S, ln, T_ACCENT, T_BG, 8u);
            text_trk = 0;
        } else
            cv_free_text(8, ly, &AF_S, ln, T_ACCENT, T_BG, 232 - kw - 8 - 8);
        cv_key_row(232 - kw, 232, ly + 3, &kh, 1, 1u, T_BG);
    } else if (save_hint) {
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "footer save hint centred");
        cv_text_in(0, 2, 240, &AF_S, save_hint, T_DIM, T_BG);
    } else if (foot_steps()) {
        uint32_t i, ph = foot_playhead(t);
        if ((ui.bank + 1u) * 16u <= (uint32_t)t->p[P_SLEN])
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_CELLS | AL_N(16), "footer step bars centred");
        for (i = 0; i < 16u; i++) {
            uint32_t si = ui.bank * 16u + i;
            int32_t sx = bar_x(i);
            const step_t *st = &seq_steps(t)[si];
            if (si >= (uint32_t)t->p[P_SLEN])
                continue;
            if (step_on(st))
                cv_rrect(sx, 1, 9, 11, 2, (st->flags & SF_ACCENT) ? T_ACCENT : T_THEME, T_BG);
            else
                cv_rrect(sx, 9, 9, 3, 1, st->time == ST_TIE ? T_MID : T_DIM, T_BG);
            if (song.seq_mode && !foot_arp_page() && si == ui.cursor)
                cv_rect(sx, 14, 9, 2, T_ACCENT);
            else if (si == ph)
                cv_rect(sx, 14, 9, 2, T_TEXT);
        }
    }
    if (!(ui.ml.on && foot_short)) {
        int32_t fy = UT_FOOT_BASE - Y_FOOT - AF_S_CAP_Y - AF_S_CAP_H + 1, pen = UT_FOOT_X * 16, nr = rdot ? rdot : (ctp >> 4), nx, nw;
        nr -= UT_FOOT_WORD_GAP;
        nx = pen >> 4;
        nw = nr - nx;
        if (fnm & 2u) {
            cv_scroll = 1;
            int32_t px = pen - foot_scroll(pn, nw) * 16, pw = (int32_t)str_len(pf);
            cv_text_x16(px, fy, &AF_S, pf, T_MID, T_BG);
            cv_text_x16(px + text_w16(&AF_S, pf) + 2 * text_w16(&AF_S, " "), fy, &AF_S, pn + pw + 2, foot_patch_hi() ? T_ACCENT : T_TEXT, T_BG);
            cv_scroll = 0;
            cv_rect(0, fy, nx, 20, T_BG);
            cv_rect(nr, fy, 240 - nr, 20, T_BG);
        }
        foot_rec_mark(ctp);
        if (ct[0])
            cv_text_x16(ctp, fy, &AF_S, ct, T_MID, T_BG);
        draw_battery();
    }
    cv_oy = 0;
    cv_blit(0, foot_short ? Y_FOOT + 15 : pfl[0] ? Y_FOOT - 15 : Y_FOOT);
}
static void t2_row(uint32_t c, const char *nm)
{
    {
        char key[16];
        uint32_t h, i, hot = c == ui.hot_col && ui.hot_t;
        uint16_t lc = hot ? T_ACCENT : T_MID;
        int32_t base = UT_T2_ROW_BASE - UT_T2_ROW_Y, dy = base - AF_M_CAP_H + 1;
        h = str_hash(0x7Eu, nm) + hot * 31u + ux.gen * 3u;
        for (i = 0; i < 8u; i++)
            key[i] = (char)('A' + ((h >> (4u * i)) & 15u));
        key[8] = 0;
        if (!ui.force && str_eq(ui.col[0], key))
            return;
        str_cpy(ui.col[0], key, sizeof ui.col[0]);
        cv_begin(240, UT_T2_ROW_H, T_BG);
        cv_rrect(UT_T2_ROW_DOT_X, dy, AF_M_CAP_H, AF_M_CAP_H, AF_M_CAP_H / 2, lc, T_BG);
        cv_text_in(UT_T2_ROW_DOT_X, dy + HALF_UP(AF_M_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_M_CAP_H, &AF_DOT, "1", T_BG, lc);
        cv_text_on(UT_T2_ROW_NAME_X, UT_TY(T, base), &AF_T, nm, lc, T_BG);
        cv_blit(0, UT_T2_ROW_Y);
    }
}
static int page_compacts(const page_t *pg)
{
    uint32_t g = pg->graph;
    if (ui.layer || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL))
        return 0;
    if (g == GR_EVENTS || g == GR_TOOLS || g == GR_BROWSE || g == GR_PATS || g == GR_MOD || g == GR_ROLL || g == GR_GLO)
        return 0;
    return !act_cols();
}
#define MODS_HIDDEN(k) (((k) >= 3u) || (!LRRY_FX_SENDS && (k) == 2u))
static int slot_hidden(const page_t *pg, uint32_t s)
{
    int16_t *vp;
    if (pg->scope == SC_MODS)
        return MODS_HIDDEN(s);
    if (pg->graph == GR_TEMPO && s == TEMPO_TAP_SLOT)
        return clock_src() != 0;
    (void)page_desc(pg, s, &vp);
    return vp && card_hidden_vp(vp);
}
static int slot_blank(const page_t *pg, uint32_t s)
{
    int16_t *vp;
    const param_desc_t *d;
    if (pg->scope == SC_MODS)
        return 0;
    if ((pg->graph == GR_TEMPO && s == TEMPO_TAP_SLOT))
        return 0;
    d = page_desc(pg, s, &vp);
    return !d || !d->label || d->label[0] == '-';
}
static uint32_t page_cards(const page_t *pg, uint8_t vis[4])
{
    uint32_t s, n = 0, hid = 0;
    for (s = 0; s < 4u; s++)
        vis[s] = (uint8_t)s;
    if (!page_compacts(pg))
        return 4u;
    for (s = 0; s < 4u; s++)
        hid |= (uint32_t)slot_hidden(pg, s) << s;
    if (!hid)
        return 4u;
    for (s = 0; s < 4u; s++)
        if (!((hid >> s) & 1u) && !slot_blank(pg, s))
            vis[n++] = (uint8_t)s;
    for (s = n; s < 4u; s++)
        vis[s] = 0xFFu;
    return n;
}
static uint32_t knob_slot(const page_t *pg, uint32_t k)
{
    uint8_t vis[4];
    uint32_t n = page_cards(pg, vis);
    return k < n ? vis[k] : 0xFFu;
}
static int cells_page(const page_t *pg)
{
    if (pg->scope == SC_MODS)
        return 1;
    return !((pg->graph != GR_NONE && pg->graph != GR_TEMPO) || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL));
}
static int page_empty(const page_t *pg)
{
    uint32_t s, g = pg->graph;
    if (off_module(pg) || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL))
        return 0;
    if (g == GR_EVENTS || g == GR_TOOLS || g == GR_BROWSE || g == GR_PATS || g == GR_MOD || g == GR_ROLL || g == GR_GLO || g == GR_SEQHELP)
        return 0;
    for (s = 0; s < 4u; s++)
        if (!slot_blank(pg, s) && !slot_hidden(pg, s))
            return 0;
    return 1;
}
static int cells_plan(const page_t *pg)
{
    uint8_t vis[4], at[4];
    uint32_t c, n = page_cards(pg, vis), k = 0;
    int moved;
    for (c = 0; c < 4u; c++) {
        uint32_t s = c < n ? vis[c] : 0xFFu;
        at[c] = 0xFFu;
        if (s < 4u && !slot_blank(pg, s) && !slot_hidden(pg, s))
            at[c] = (uint8_t)k++;
    }
    moved = k != cell_n || at[0] != cell_at[0] || at[1] != cell_at[1] || at[2] != cell_at[2] || at[3] != cell_at[3];
    cell_n = (uint8_t)k;
    for (c = 0; c < 4u; c++)
        cell_at[c] = at[c];
    return moved;
}
static int area_page(const page_t *pg)
{
    uint32_t g = pg->graph;
    return g == GR_ARP || g == GR_EVENTS || g == GR_ROLL || pg->scope == SC_SCALE || g == GR_CHORD || g == GR_BROWSE || g == GR_PATS;
}
static int area_plan(const page_t *pg, uint32_t g)
{
    uint8_t vis[4];
    uint32_t cols = 3u, s, c, n, slots = 0;
    int two = 0, moved;
    if (g == 16u && (pg->scope == SC_SCALE || pg->graph == GR_PATS))
        cols = 2u;
    else if (g == 16u && (pg->graph == GR_EVENTS || pg->graph == GR_ROLL || pg->graph == GR_BROWSE))
        cols = 3u;
    else {
        for (s = 1; s < 4u; s++)
            slots += !slot_blank(pg, s);
        cols = g == 5u || slots >= 3u ? 3u : 2u;
        n = page_cards(pg, vis);
        for (c = 1; c < 4u && c < n; c++) {
            int16_t *vp;
            const param_desc_t *d;
            const char *lb;
            char one[24], l1[24];
            s = vis[c];
            if (s >= 4u || slot_blank(pg, s) || slot_hidden(pg, s))
                continue;
            d = page_desc(pg, s, &vp);
            if (!d)
                continue;
            lb = quick_label(pg, s) ? quick_label(pg, s) : desc_shown(d);
            two |= area_label_lines(lb, one, l1, (cols == 2u ? UT_A_W2 : UT_A_W3) - UT_A_PAD - UT_A_LBL_DX - UT_A_LBL_PAD_R) != 0;
        }
    }
    if (g == 5u)
        two = 0;
    moved = cols != area_cols || (uint8_t)two != area_two;
    area_cols = (uint8_t)cols;
    area_two = (uint8_t)two;
    return moved;
}
static uint32_t midi_cards(uint8_t vis[4])
{
    vis[0] = 0;
    vis[1] = 0xFFu;
    vis[2] = 2;
    vis[3] = 0xFFu;
    return 3;
}
static void param_card(uint32_t c, const page_t *pg, const param_desc_t *d, int16_t *vp, const char *label)
{
    char val[PV_LEN];
    const char *unit;
    int32_t twin_rt, vv;
    if (vp && byp_card(pg, vp)) {
        draw_column(c, label, "BYPASS", "", T_DIM, -1, param_icon(d, *vp));
        return;
    }
    vv = card_vv(vp);
    param_format(d, (int16_t)vv, val, &unit);
    if (vp && vp == &XV(TSEL, X_STRUM) && vv <= 0) {
        str_cpy(val, "OFF", PV_LEN);
        unit = "";
    }
    card_mot_of(vp);
    if (pg->scope == SC_TRACK && pg->graph != GR_MOD && (twin_rt = twin_card(TSEL, vp, d, vv, val, &unit)) != -2) {
        draw_column(c, label, val, unit, VAL(c), twin_rt, param_icon(d, (int16_t)vv));
        return;
    }
    if (CARD_SEG_ON && d->fmt == F_ENUM && d->names && d->max > d->min) {
        cell_seg_n = (uint8_t)enum_shown_n(d);
        cell_seg_i = (uint8_t)enum_shown_i(d, (int32_t)vv);
    }
    draw_column(c, label, val, unit, VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, enum_rank(d, (int16_t)vv)),
                param_icon(d, (int16_t)vv));
    cell_seg_n = cell_seg_i = 0;
}
static void macro_card(uint32_t k)
{
    const uint32_t m = macro_knob_get(k);
    const track_t *t = TSEL;
    const char *name, *unit = "", *v = 0;
    char val[PV_LEN], nm[40];
    uint32_t s, ms, live = 1;
    int32_t rt = -1, n;
    int16_t *vp = 0;
    const param_desc_t *d;
    const page_t *pg;
    if (m < MACRO_N) {
        n = lrry_macro[m];
        val[0] = n > 0 ? '+' : 0;
        val[1] = 0;
        fmt_int(val + str_len(val), n);
        card_ctr_next = 1;
        draw_column(k, MACRO_NAME[m], val, "%", VAL(k), 500 + n * 5, ICON_NONE);
        return;
    }
    name = mk_break(macro_knob_name(k), nm);
    pg = macro_knob_page(k, &s, &ms);
    if (ms < NMSLOT) {
        const uint32_t id = MSLOT_TAB[ms][s - 1u];
        n = morph_view(id);
        card_mk_next = (uint8_t)(n != t->p[id]);
        live = n && !(s == 2u && mod_dst_why(t, n));
        if (s == 3u) {
            param_format(&TP[id], (int16_t)n, val, &unit);
            rt = RATIO(&TP[id], n);
            v = val;
        } else
            v = s == 1u ? msrc_shown(n) : mod_dst_name(t, n);
    } else if (pg->scope == SC_SCALE) {
        d = s == 0u ? &SCALE_D : &ROOT_D;
        n = clamp(s == 0u ? scale_g : root_g, 0, d->max);
        if (s == 2u)
            v = clamp(scale_g, 0, SCALE_D.max) ? N_OFFSCALE[offscale_g % OS_N] : 0;
        else {
            param_format(d, (int16_t)n, val, &unit);
            rt = RATIO(d, enum_rank(d, n));
            v = val;
        }
    } else {
        d = page_desc(pg, s, &vp);
        if (d && vp && !slot_hidden(pg, s) && d->max != d->min && d->label && d->label[0] != '-') {
            if (vp == &song.g[G_CLOCK])
                card_why_next = clock_why(1);
            param_card(k, pg, d, vp, name);
            return;
        }
    }
    draw_column(k, name, v ? v : "--", v ? unit : "", v && live ? VAL(k) : T_DIM, v ? rt : -1, ICON_NONE);
}
static void draw_columns(void)
{
    uint32_t c, nvis;
    uint8_t vis[4];
    char val[PV_LEN];
    const char *unit;
    int32_t twin_rt;
    grid_wide = 0;
    sp_cards_clear();
    (void)motion_mask(card_mot_mask);
    if (off_module(cur_page()))
        return;
    if (cur_page()->graph == GR_SEQHELP)
        return;
    if (cur_page()->graph == GR_EVENTS) {
        const track_t *t = TSEL;
        uint16_t rw[EV_ROWS];
        uint32_t n, c = ev_cur(rw, &n), r = ev_row(n), k = c >> 8, step, id;
        int16_t v;
        char nm[32];
        const param_desc_t *d;
        if (k == EVK_TOP) {
            draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
            fmt_int(val, (int32_t)(motion_count(t) - motion_lock_count(t)));
            draw_column(1, "EVENT", val, "", T_MID, -1, ICON_NONE);
            fmt_int(val, (int32_t)motion_lock_count(t));
            draw_column(2, "LOCK", val, "", T_MID, -1, ICON_NONE);
            if (mods_off & MODS_SEQ)
                draw_column_hide(3);
            else {
                if (CARD_SEG_ON) {
                    cell_seg_n = 2;
                    cell_seg_i = (uint8_t)(motion_enabled(t) != 0);
                }
                draw_column(3, "PLAY", motion_enabled(t) ? "ON" : "OFF", "", VAL(3u), -1, motion_icon());
                cell_seg_n = cell_seg_i = 0;
            }
            return;
        }
        if (k == EVK_QNT) {
            draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
            fmt_int(val, (int32_t)ev_nudged(t));
            draw_column(1, "NUDGED", val, "", T_MID, -1, ICON_NONE);
            draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
            draw_column(3, "QUANTIZE", t->p[P_SQNT] ? "ON" : "OFF", "", VAL(3u), -1, ICON_QUANTIZE);
            return;
        }
        if (k == EVK_ADD) {
            ev_fix();
            str_cpy(val, "ADD", sizeof val);
        } else {
            fmt_int(val, (int32_t)r - 1);
            str_cpy(val + str_len(val), "/", 4);
            fmt_int(val + str_len(val), (int32_t)n - 3);
        }
        step = ev_step_of(c);
        id = k == EVK_REC ? MOTION_TID(&motion.event[c & 0xFFu]) : k == EVK_ADD ? ui.ev_id :
             k == EVK_CHANCE ? EV_CHANCE : k == EVK_RATCH ? EV_RATCH : k == EVK_VEL ? EV_VEL : EV_NUDGE;
        draw_column(0, "ROW", val, "", VAL(0u), -1, ICON_AUTO);
        fmt_int(val, (int32_t)step + 1);
        draw_column(1, "STEP", val, "", k != EVK_ADD || step < (uint32_t)t->p[P_SLEN] ? VAL(1u) : T_DIM, -1, ICON_AUTO);
        if (!ev_id_ok(t, id)) {
            draw_column(2, "PARAM", "--", "", T_DIM, -1, ICON_AUTO);
            draw_column(3, "VALUE", "--", "", T_DIM, -1, ICON_AUTO);
            return;
        }
        ev_dest_name(t, id, nm, 1);
        draw_column(2, "PARAM", nm, "", k == EVK_REC || k == EVK_ADD ? VAL(2u) : T_MID, -1, ICON_AUTO);
        if (id == EV_NUDGE) {
            const step_t *cs = &t->step[step % NSTEP];
            int32_t sv = k == EVK_ADD ? ev_sadd(EVK_NUDGE) : step_nudge(cs);
            ev_nudge_fmt(val, sv);
            draw_column(3, "VALUE", val, "/16", k != EVK_ADD && ev_nudge_plays(t, cs) ? VAL(3u) : T_DIM, (sv + 8) * 66,
                        ICON_AUTO);
            return;
        }
        if (id == EV_VEL) {
            const step_t *cs = &t->step[step % NSTEP];
            int32_t sv = ev_sval(cs, EVK_VEL);
            if (k == EVK_ADD) {
                draw_column(3, "ROWS", ui.ev_vel ? "SHOWN" : "HIDDEN", "", T_DIM, -1, ICON_AUTO);
                return;
            }
            fmt_int(val, sv);
            draw_column(3, "VALUE", val, "", ev_vel_plays(cs) ? VAL(3u) : T_DIM, sv * 1000 / 127, ICON_LEVEL);
            return;
        }
        if (id == EV_CHANCE || id == EV_RATCH) {
            const step_t *cs = &t->step[step % NSTEP];
            uint32_t sk = ev_skind(id), sv = (uint32_t)(k == EVK_ADD ? ev_sadd(sk) : ev_sval(cs, sk));
            int plays = sk == EVK_CHANCE || (cs->time == ST_NOTE && cs->n);
            if (sk == EVK_CHANCE) {
                fmt_int(val, (int32_t)sv);
            } else {
                val[0] = 'x';
                val[1] = (char)('0' + sv);
                val[2] = 0;
            }
            draw_column(3, "VALUE", val, sk == EVK_CHANCE ? "%" : "", k != EVK_ADD && plays ? VAL(3u) : T_DIM,
                        sk == EVK_CHANCE ? (int32_t)sv * 10 : ((int32_t)sv - 1) * 333, sk == EVK_CHANCE ? ICON_PROB : ICON_X_REPEAT);
            return;
        }
        v = k == EVK_REC ? motion.event[c & 0xFFu].value : motion_base_value(t, id);
        d = lock_desc(t, id);
        param_format(d, v, val, &unit);
        draw_column(3, k == EVK_ADD ? "VALUE" : (motion.event[c & 0xFFu].param & MOTION_LOCK) ? "LOCK" : "AUTO", val, unit,
                    k != EVK_ADD ? VAL(3u) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        sp_card_set(0, "CLEAR PATTERN", "THE SOUND", "");
        sp_card_set(1, "INITIALIZE SOUND", "THE SOUND", "");
        sp_card_set(2, "REVERT ALL PATCHES", up_count() ? "Every slot replaced" : "NOTHING TO REVERT", "");
        sp_card_set(3, "", "", "");
        return;
    }
    if (cur_page()->scope == SC_MORPH) {
        uint32_t f = morph_fader_of();
        int32_t g;
        if (cur_page()->graph == GR_MORPHSET) {
            draw_column(0, "SMART", morph.cfg & MC_WILD ? "WILD" : "ON", "", VAL(0u), -1, ICON_NONE);
            draw_column(1, "ARP", morph.cfg & MC_ARP ? "ON" : "OFF", "", VAL(1u), -1, ICON_NONE);
            draw_column(2, "PITCH", morph.cfg & MC_PIT ? "ON" : "OFF", "", VAL(2u), -1, ICON_NONE);
            draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
            return;
        }
        (void)f;
        if (cur_page()->graph == GR_MACRO) {
            uint32_t k;
            for (k = 0; k < 4u; k++)
                macro_card(k);
            return;
        }
        {
            int32_t c = lrry_sweep;
            val[0] = c > 0 ? '+' : 0;
            val[1] = 0;
            fmt_int(val + str_len(val), c);
            card_ctr_next = 1;
            draw_column(0, "FILTER SWEEP", val, "%", VAL(0u), 500 + c * 5, ICON_NONE);
        }
        g = morph_pending(0);
        draw_column(1, "ROLL", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(1u), -1, ICON_NONE);
        g = morph_pending(1);
        draw_column(2, "UNDO", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(2u), -1, ICON_NONE);
        fmt_int(val, (int32_t)morph_amount_of());
        draw_column(3, "AMOUNT", val, "%", VAL(3u), (int32_t)morph_amount_of() * 10, ICON_PROB);
        return;
    }
#if LRRY_TEST_MODE
    if (cur_page()->scope == SC_TEST) {
        uint32_t f = morph_fader_of();
        int32_t g;
        if (f == 0u || f == 127u)
            str_cpy(val, f ? "B" : "A", sizeof val);
        else
            fmt_int(val, (int32_t)f);
        draw_column(0, "MORPH", val, "", VAL(0u), (int32_t)f * 1000 / 127, ICON_MIX);
        g = morph_pending(0);
        draw_column(1, "ROLL", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(1u), -1, ICON_NONE);
        draw_column_hide(2);
        draw_column(3, "RESET", "--", "", VAL(3u), -1, ICON_AUTO);
        return;
    }
#endif
    if (cur_page()->scope == SC_MODS) {
        static const char *const L[3] = {"ARP", "SEQ", "EFFECTS"};
        for (c = 0; c < 4u; c++) {
            uint32_t rv = c < 2u ? mods_run_get(c) : ((mods_off >> c) & 1u) ? 0u : 1u;
            if (MODS_HIDDEN(c)) {
                draw_column_hide(c);
                continue;
            }
            cell_seg_n = c < 2u ? 3u : 2u;
            cell_seg_i = (uint8_t)rv;
            draw_column(c, L[c], rv == 0u ? "OFF" : rv == 1u ? "ON" : "KEEPS RUNNING", "", VAL(c), -1, ICON_AUTO);
            cell_seg_n = cell_seg_i = 0;
        }
        return;
    }
    if (cur_page()->scope == SC_FXSUM)
        return;
    if (cur_page()->scope == SC_MIDI) {
        if (cur_page()->graph == GR_MLEARN) {
            char n[10] = "NONE";
            draw_column(0, "LEARN", ui.ml.on ? "ON" : "OFF", "", ui.ml.on ? T_ACCENT : VAL(0u), -1, ICON_MIDI);
            if (ml_count()) {
                fmt_int(n, (int32_t)ml_count());
                str_cpy(n + str_len(n), " CC", 4);
            }
            draw_column(1, "CLEAR", n, "", ml_count() ? VAL(1u) : T_DIM, -1, ICON_MIDI);
            for (c = 2; c < 4u; c++)
                draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
            return;
        }
        {
            uint32_t sel = song.g[G_ROUTE] == 1, k, n = midi_cards(vis);
            grid_wide = 1;
            for (c = 0; c < 4u; c++) {
                k = c < n ? vis[c] : 0xFFu;
                if (k < 1u) {
                    fmt_int(val, (int32_t)midi_ch_get() + 1);
                    grid_d = "Stereo output";
                    draw_column(c, "CHANNEL", val, "", VAL(c), (int32_t)midi_ch_get() * 1000 / 15, ICON_MIDI);
                } else if (k == 2u) {
                    grid_d = sel ? "Any channel plays the sound" : "Only its own channel plays";
                    draw_column(c, "MIDI IN", sel ? "ANY\nCHANNEL" : "OWN\nCHANNEL", "", VAL(c), -1, ICON_MIDI);
                } else if (n < 3u) {
                    draw_column_hide(c);
                } else {
                    draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
                }
            }
        }
        return;
    }
    if (cur_page()->scope == SC_SCALE) {
        const param_desc_t *ds = &SCALE_D, *dr = &ROOT_D;
        int16_t sv = (int16_t)clamp(scale_g, 0, ds->max), rv = (int16_t)clamp(root_g, 0, dr->max);
        param_format(ds, sv, val, &unit);
        if ((page_over || ui.layer) && text_w(&AF_S, val) > room_scale_card) {
            fmt_int(val, sv + 1);
            str_cpy(val + str_len(val), "/", 8u);
            fmt_int(val + str_len(val), (int32_t)ds->max + 1);
        }
        draw_column(0, "SCALE", val, unit, VAL(0u), RATIO(ds, enum_rank(ds, sv)), param_icon(ds, sv));
        param_format(dr, rv, val, &unit);
        if (CARD_SEG_ON && dr->fmt == F_ENUM && dr->max > dr->min) {
            cell_seg_n = (uint8_t)(dr->max - dr->min + 1);
            cell_seg_i = (uint8_t)clamp(enum_rank(dr, rv) - dr->min, 0, dr->max - dr->min);
        }
        draw_column(1, "ROOT", val, unit, VAL(1u), RATIO(dr, enum_rank(dr, rv)), param_icon(dr, rv));
        cell_seg_n = cell_seg_i = 0;
        if (!sv)
            draw_column_hide(2);
        else {
            if (CARD_SEG_ON) {
                cell_seg_n = OS_N;
                cell_seg_i = (uint8_t)(offscale_g % OS_N);
            }
            draw_column(2, "OFF-\nSCALE", N_OFFSCALE[offscale_g % OS_N], "", VAL(2u), -1, ICON_AUTO);
            cell_seg_n = cell_seg_i = 0;
        }
        draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
        return;
    }
    if (cur_page()->graph == GR_BROWSE) {
        uint32_t total, cur = pl_cursor(&total), k = pl_cursor_slot();
        char sl[6];
        up_slot_label(sl, k < UP_SLOTS ? k : 0u);
        draw_column(0, "PATCH", k < UP_SLOTS ? sl : "--", "", VAL(0u), cur < total && total > 1u ? (int32_t)(cur * 1000u / (total - 1u)) : -1, ICON_NONE);
        if (CARD_SEG_ON) {
            cell_seg_n = (uint8_t)LIST_N;
            cell_seg_i = (uint8_t)list_mode();
        }
        draw_column(1, "TYPE", list_name(list_mode()), "", VAL(1u), -1, ICON_X_FOLDER);
        cell_seg_n = cell_seg_i = 0;
        draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);
        if (k < UP_SLOTS) {
            if (CARD_SEG_ON) {
                cell_seg_n = 2;
                cell_seg_i = (uint8_t)(list_fav(k) != 0);
            }
            draw_column(3, "FAV", list_fav(k) ? "ON" : "OFF", "", VAL(3u), -1, ICON_X_STAR);
            cell_seg_n = cell_seg_i = 0;
        } else
            draw_column_hide(3);
        return;
    }
    if (cur_page()->graph == GR_PATS) {
        uint32_t n = pat_count(), k = pat_pick();
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        draw_column(0, "SLOT", tag, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(n > 1u ? n - 1u : 1u), ICON_X_PATTERN);
        str_cpy(val, tag, sizeof val);
        str_cpy(val + str_len(val), " ", 2);
        str_cpy(val + str_len(val), nm, sizeof val - str_len(val));
        sp_card_set(0, "SLOT", val, "");
        draw_act_column(1, "LOAD", T_THEME, ICON_AUTO);
        draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);
        draw_column_hide(3);
        return;
    }
    if (cur_page()->graph == GR_MOD) {
        const track_t *t = TSEL;
        uint32_t id = MSLOT_ID(mod_ui_slot);
        int32_t s = morph_view(id), d = morph_view(MSLOT_DST(mod_ui_slot)), a = morph_view(MSLOT_AMT(mod_ui_slot));
        uint8_t mks = s != t->p[id], mkd = d != t->p[MSLOT_DST(mod_ui_slot)], mka = a != t->p[MSLOT_AMT(mod_ui_slot)];
        fmt_int(val, (int32_t)mod_ui_slot + 1);
        draw_column(0, "SLOT", val, "/12", VAL(0u), (int32_t)mod_ui_slot * 1000 / (NMSLOT - 1u),
                    mod_src_icon(MS_OFF));
        card_mk_next = mks;
        draw_column(1, "SOURCE", msrc_shown(s), "", s ? VAL(1u) : T_DIM, -1, mod_src_icon(s));
        card_mk_next = mkd;
        draw_column(2, "DEST", mod_dst_name(t, d), "", d && !mod_dst_why(t, d) ? VAL(2u) : T_DIM, -1, mod_dst_icon(t, d));
        param_format(&TP[MSLOT_AMT(mod_ui_slot)], a, val, &unit);
        card_mk_next = mka;
        draw_column(3, "AMOUNT", val, unit, a ? VAL(3u) : T_DIM, RATIO(&TP[MSLOT_AMT(mod_ui_slot)], a), mod_src_icon(MS_OFF));
        return;
    }
    if (cur_page()->scope == SC_STEP) {
        static const char *const TIME_N[3] = {"NOTE", "TIE", "REST"};
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        char u[8];
        uint32_t cnt = st->n, first = st->note[0];
        if (cnt) {
            note_name(val, first);
            u[0] = 0;
            if (cnt > 1) {
                str_cpy(u, "+", 8);
                fmt_int(u + 1, (int32_t)cnt - 1);
            }
        } else {
            str_cpy(val, "--", 12);
            u[0] = 0;
        }
        {
            static const char *const FLAG_N[4] = {"-", "ACCENT", "SLIDE", "ACCENT\nSLIDE"};
            char sn[8], sl[8];
            fmt_int(sn, (int32_t)ui.cursor + 1);
            str_cpy(sl, "/", 8);
            fmt_int(sl + 1, TSEL->p[P_SLEN]);
            draw_column(0, "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
            draw_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM, -1, ICON_AUTO);
            if (step_on(st)) {
                fmt_int(sn, (int32_t)note_len(TSEL, ui.cursor));
                draw_column(2, "LENGTH", sn, "", VAL(2u), -1, icon_for_label("LEN"));
            } else {
                if (CARD_SEG_ON) {
                    cell_seg_n = 3;
                    cell_seg_i = (uint8_t)(st->time % 3u);
                }
                draw_column(2, "TIME", TIME_N[st->time % 3u], "", VAL(2u), -1, ICON_AUTO);
                cell_seg_n = cell_seg_i = 0;
            }
            if (CARD_SEG_ON) {
                cell_seg_n = 4;
                cell_seg_i = (uint8_t)((st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u));
            }
            draw_column(3, "FLAG", FLAG_N[(st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u)], "",
                        VAL(3u), -1, ICON_AUTO);
            cell_seg_n = cell_seg_i = 0;
        }
        return;
    }
    nvis = page_cards(cur_page(), vis);
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        int32_t vv;
        uint32_t s = c < nvis ? vis[c] : 0xFFu;
        const param_desc_t *d;
        if (s == 0xFFu) {
            draw_column_hide(c);
            continue;
        }
        d = page_desc(cur_page(), s, &vp);
        if (cur_page()->graph == GR_OSC && s == 0u && grid_on == 5 && d && vp && d->names) {
            t2_row(c, val_shown(d, d->names[clamp(card_vv(vp), d->min, d->max)]));
            sp_card_set(c, d->label, val_shown(d, d->names[clamp(card_vv(vp), d->min, d->max)]), "");
            continue;
        }
        if (cur_page()->graph == GR_TEMPO && s == TEMPO_TAP_SLOT) {
            uint32_t n = tempo_tapping();
            if (clock_src()) {
                draw_column_hide(c);
                continue;
            }
            if (n >= 2u)
                fmt_int(val, song.g[G_BPM]);
            else
                str_cpy(val, n ? "1" : "TAP", sizeof val);
            draw_column(c, "TAP", val, n >= 2u ? "BPM" : "", n ? T_ACCENT : VAL(c), -1, ICON_TEMPO);
            continue;
        }
        if (vp && card_hidden_vp(vp)) {
            draw_column_hide(c);
            continue;
        }
        if (!d || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
            continue;
        }
        if (cur_page()->graph == GR_TEMPO && s == 0u)
            card_why_next = clock_why(1);
        if ((act_cols() >> s) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        param_card(c, cur_page(), d, vp, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d));
    }
}

#define SPLASH_MS 1200u
#define SPL_STEP_MS 66u
static uint8_t splash_on;
static uint32_t splash_t0, splash_fr;
static void splash_logo_draw(int32_t y0, int32_t h)
{
    uint16_t tx = T_TEXT;
    uint32_t i, p = 0;
    uint8_t gray = (tx >> 11) == (tx & 31u);
    for (i = 0; i < (uint32_t)sizeof SPL_LOGO; i++) {
        uint32_t v = SPL_LOGO[i] >> 4, n = (SPL_LOGO[i] & 15u) + 1u, e = p + n;
        for (; v && p < e; p++) {
            int32_t py = SPL_LOGO_Y0 + (int32_t)(p / SPL_LOGO_W) - y0, px = SPL_LOGO_X0 + (int32_t)(p % SPL_LOGO_W), a = (int32_t)(v * 100u / 15u);
            uint16_t c;
            if (py < 0 || py >= h)
                continue;
            c = swap16(cv_px[py * 240 + px]);
            if (gray && (c >> 11) == (c & 31u)) {
                int32_t r = c >> 11, t = tx >> 11;
                cv_px[py * 240 + px] = swap16(ux_gray((uint32_t)(r + ((t - r) * a + 50) / 100)));
            } else
                cv_px[py * 240 + px] = swap16(ux_mix(c, tx, a));
        }
        p = e;
    }
}
static const khint_t ABOUT_KEYS[2] = {{KC_K1, "SCROLL"}, {KC_SELECT, "HEADINGS"}};   /* (L/RRY 1.1: SELECT jumps to the next heading: the logo, ABOUT, CREDITS, LICENSES) */
#define ABOUT_KY 206
#define ABOUT_KDY 17
static void about_keys(int32_t y)
{
    cv_key_row(8, 232, y, ABOUT_KEYS, 2u, 3u, T_BG);
    cv_key_hint(8, y + ABOUT_KDY, KC_OCTDN, "BACK", 1, T_BG);
}
#define SPL_EX 214
#define SPL_EY 128
static void spl_seg(int32_t px, int32_t py, int32_t x, int32_t y, int32_t y0, int32_t h, uint16_t c)
{
    if (!((py < y0 && y < y0) || (py >= y0 + h && y >= y0 + h)))
        cv_line(px, py, x, y, c);
}
static void splash_bg(uint32_t st, int32_t y0, int32_t h)
{
    static const int8_t EO[5][4] = {{0, 0, 82, 25}, {-5, -2, 68, 21}, {-12, 1, 49, 15}, {7, 1, 42, 13}, {9, 1, 18, 6}};
    static const uint32_t ET[5] = {0x00000000u, 0xF8000000u, 0x02800000u, 0xFD800000u, 0x00000000u};
    static const uint8_t DE[4] = {0, 1, 3, 0};
    static const uint32_t DA[4] = {0x88000000u, 0xB0000000u, 0x50000000u, 0x18000000u};
    static const uint8_t DS[4] = {2, 1, 1, 2};
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    uint32_t i, k;
    for (i = 0; i < 5u; i++) {
        int32_t base = 96 + (int32_t)i * 22, px = 0, py = 0, x;
        uint16_t c = pl->hc ? pl->c[i & 1u ? 2 : 0] : ux_mix(T_BG, pl->c[i % 3u], 22 + (int32_t)(i & 1u) * 8);
        for (x = 0; x <= 240; x += 8) {
            uint32_t u = (uint32_t)x * 0x00E00000u + st * 0x00C00000u + i * 0x2E000000u;
            int32_t y = base + (sine_i(u) * 14 >> 15) + (sine_i(2u * u + i * 0x51000000u - st * 0x00400000u) * 5 >> 15);
            if (x)
                spl_seg(px, py, x, y, y0, h, c);
            px = x;
            py = y;
        }
    }
    for (i = 0; i < 5u; i++) {
        int32_t cx = SPL_EX + EO[i][0], cy = SPL_EY + EO[i][1], ra = EO[i][2], rb = EO[i][3], px = 0, py = 0;
        uint32_t th = ET[i] + (uint32_t)(sine_i(st * 0x01000000u + i * 0x33000000u) >> 4) * 0x6000u;
        int32_t ct = sine_i(th + 0x40000000u), sn = sine_i(th);
        uint16_t c = pl->hc ? pl->c[i ? 2 : 0] : i ? ux_mix(T_BG, pl->c[i & 1u ? 1 : 2], 70) : pl->c[0];
        for (k = 0; k <= 48u; k++) {
            uint32_t a = k * (0xFFFFFFFFu / 48u);
            int32_t ex = sine_i(a + 0x40000000u) * ra >> 15, ey = sine_i(a) * rb >> 15;
            int32_t x = cx + ((ex * ct - ey * sn) >> 15), y = cy + ((ex * sn + ey * ct) >> 15);
            if (k)
                spl_seg(px, py, x, y, y0, h, c);
            px = x;
            py = y;
        }
    }
    for (k = 0; k < 4u; k++) {
        uint32_t e = DE[k], a = DA[k] + st * (0x00900000u + k * 0x00300000u);
        uint32_t th = ET[e] + (uint32_t)(sine_i(st * 0x01000000u + e * 0x33000000u) >> 4) * 0x6000u;
        int32_t ct = sine_i(th + 0x40000000u), sn = sine_i(th), r = DS[k], dx, dy;
        int32_t ex = sine_i(a + 0x40000000u) * EO[e][2] >> 15, ey = sine_i(a) * EO[e][3] >> 15;
        int32_t x = SPL_EX + EO[e][0] + ((ex * ct - ey * sn) >> 15), y = SPL_EY + EO[e][1] + ((ex * sn + ey * ct) >> 15);
        uint16_t c = pl->c[k & 1u ? 2 : 0];
        for (dy = -r; dy <= r; dy++)
            for (dx = -r; dx <= r; dx++)
                if (dx * dx + dy * dy <= r * r + (r > 1 ? 1 : 0))
                    cv_pset(x + dx, y + dy, (dx && dy && (dx * dx + dy * dy) >= r * r) ? ux_mix(T_BG, c, 45) : c);
    }
}
static void splash_frame(uint32_t st, int32_t hint_y)
{
    static const int32_t EDGE[4] = {0, 108, 200, 240};
    uint32_t band;
    for (band = 0; band < 3u; band++) {
        int32_t y0 = EDGE[band], h = EDGE[band + 1] - y0;
        cv_begin(240, (uint32_t)h, T_BG);
        cv_oy = -y0;
        splash_bg(st, y0, h);
        cv_oy = -y0;
        splash_logo_draw(y0, h);
        if (hint_y && hint_y >= y0 && hint_y < y0 + h)
            about_keys(hint_y);
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
    lcd_sync();
}
static void draw_splash(void) { splash_frame(0, 0); }
static void splash_begin(void)
{
    splash_on = 1;
    splash_t0 = fm1_ms;
    splash_fr = 0;
}
static void splash_end(void)
{
    splash_on = 0;
    kb_boot_hold = 0;
    ui.force = 1;
}
static void splash_draw(void)
{
    uint32_t st;
    if (kb_boot_hold && fm1_ms - splash_t0 >= 100u)
        kb_boot_hold = 0;
    if (fm1_ms - splash_t0 >= SPLASH_MS) {
        splash_end();
        return;
    }
    st = (ui_prefs & PREF_ANIM_OFF) ? 0u : (fm1_ms - splash_t0) / SPL_STEP_MS;
    if (st == splash_fr)
        return;
    splash_fr = st;
    splash_frame(st, 0);
}

static void draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    draw_text_box(0, 76, 240, &AF_M, "STARTS IN", T_TEXT, 1);
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    {
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), x = HALF_UP(240 - w);
        cv_begin(240, KC_H + 6, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(3), "update-mode keys centred");
        x = cv_keycap(x, 3, KC_OCTDN, T_KEY, T_KINK, T_BG) + 3;
        cv_key_hint(x, 3, KC_OCTUP, "LET GO TO CANCEL", 1, T_BG);
        cv_blit(0, 147);
        lcd_sync();
    }
    ui.force = 0;
}

#define CI_Y 88
#define CI_H 72
static void draw_countin(void)
{
    static uint32_t shown;
    uint32_t total = cin_total, e = total - cin_left, j, sig = total * 64u + e + 1u;
    char sub[16];
    if (!ui.force && shown == sig)
        return;
    shown = sig;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    if (total > 4u) {
        str_cpy(sub, "BAR 1 OF 2", sizeof sub);
        sub[4] = (char)('1' + e / 4u % 9u);
        sub[9] = (char)('0' + total / 4u % 10u);
    } else
        str_cpy(sub, "1 BAR", sizeof sub);
    draw_text_box(0, 56, 240, &AF_S, sub, T_MID, 1);
    cv_begin(216, CI_H, T_BG);
    for (j = 0; j < 4u; j++) {
        int32_t x = (int32_t)j * 56;
        char d[2] = {(char)('4' - j), 0};
        int now = j == e % 4u, gone = j < e % 4u;
        uint16_t fill = now ? T_THEME : T_BG;
        { CV_HL(x, 0, 48, CI_H); cv_rrect(x, 0, 48, CI_H, 8, fill, T_BG); }
        GFX_HOOK_ALIGN(x, 0, x + 48, CI_H, AL_HV, "count-in beat centred in its cell");
        cv_text_in(x, CAP_IN(L, CI_H), 48, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);
    }
    cv_blit(12, CI_Y);
    draw_text_box(0, CI_Y + CI_H + 14, 240, &AF_S, "RECORDING STARTS AFTER 1", T_MID, 1);
    {
        int32_t x = HALF_UP(240 - kh_ink(KC_PLAY, "STOP"));
        cv_begin(240, KC_H + 6, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "count-in key centred");
        cv_key_hint(x, 3, KC_PLAY, "STOP", 1, T_BG);
        cv_blit(0, 204);
        lcd_sync();
    }
    ui.force = 0;
}

#define DLG_X 16
#define DLG_Y 62
#define DLG_W 208
#define DLG_H 116
static void confirm_text(char *a, char *b)
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_OVR_PSLOT:
        str_cpy(a, "OVERWRITE ", 24);
        ps_label(a + str_len(a), k % PS_SLOTS);
        str_cpy(a + str_len(a), "?", 2);
        {
            char tag[4];
            pat_label(k % PS_SLOTS, tag, b);
        }
        break;
    case CF_HOLD_PSLOT: {
        char tag[4];
        str_cpy(a, "SAVE OVER ", 24);
        pat_label(k % PS_SLOTS, tag, b);
        str_cpy(a + str_len(a), b[0] ? b : tag, 13);
        str_cpy(a + str_len(a), "?", 2);
        str_cpy(b, tag, 24);
        break;
    }
    case CF_INIT_SOUND:
        str_cpy(a, "INITIALIZE SOUND?", 24);
        break;
    case CF_SAVE_OVER: {
        char n[2][13], l[6], src[13];
        sl_name(ui.svs % UP_SLOTS, n[0]);
        up_slot_label(l, ui.svs % UP_SLOTS);
        if (save_nm[0])
            str_cpy(src, save_nm, sizeof src);
        else
            sound_name(&trk, src);
        str_cpy(a, "OVERWRITE ", 32);
        str_cpy(a + str_len(a), l, 6);
        str_cpy(a + str_len(a), " ", 2);
        str_cpy(a + str_len(a), n[0], 14);
        str_cpy(a + str_len(a), "?", 2);
        str_cpy(b, "WITH ", 32);
        str_cpy(b + str_len(b), src, 14);
        break;
    }
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR PARAMETER LOCKS?", 32);
        break;
    case CF_RESTORE_ALL:
        str_cpy(a, "REVERT ALL PATCHES?", 32);
        str_cpy(b, "Saved sounds are lost", 32);
        break;
    case CF_LOAD_PAT: {
        char tag[4];
        str_cpy(a, "REPLACE SEQUENCE?", 24);
        pat_label(pat_pick(), tag, b);
        {
            char nm[13];
            str_cpy(nm, b, sizeof nm);
            str_cpy(b, tag, 24);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), nm, 24 - str_len(b));
        }
        break;
    }
    default:
        str_cpy(a, "CLEAR SEQUENCE?", 24);
        break;
    }
}
static const char *const ERASE_LINES[5] = {"SETTINGS, favourites,", "autosave, saved patches,", "patterns.",
                                           "L/RRY's own patches come back.", "This cannot be undone."};
#define ERASE_X 8
#define ERASE_W 224
#define ERASE_H 188
#define ERASE_BY 150
#define ERASE_STRIP 100
static void draw_confirm_erase(void)
{
    const char *const *L = ERASE_LINES;
    const int32_t H = ERASE_H, BY = ERASE_BY, W = ERASE_W;
    uint32_t i, strip;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    for (strip = 0; strip < 2u; strip++) {
        const int32_t y0 = strip ? ERASE_STRIP : 0;
        cv_begin((uint32_t)W, strip ? (uint32_t)(H - ERASE_STRIP) : (uint32_t)ERASE_STRIP, T_BG);
        cv_oy = -y0;
        GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog icon centred");
        GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog question centred");
        cv_text_in(0, 20, W, &AF_M, "ERASE ALL MY DATA?", T_TEXT, T_BG);
        for (i = 0; i < 5u; i++) {
            GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog detail centred");
            cv_text_in(0, 46 + (int32_t)i * 17, W, &AF_S, L[i], i == 4u ? T_ACCENT : T_MID, T_BG);
        }
        GFX_HOOK_ALIGN(16, BY, 106, BY + 26, AL_HV | AL_N(2), "dialog button NO");
        cv_key_hint(16 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), BY + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_BG);
        { CV_HL(118, BY, 90, 26); cv_rrect(118, BY, 90, 26, 6, T_THEME, T_BG);      }
        {
            int32_t x = 118 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
            GFX_HOOK_ALIGN(118, BY, 208, BY + 26, AL_HV | AL_N(2), "dialog button YES");
            x = cv_keycap(x, BY + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
            cv_text_on(x + KH_GAP, BY + HALF_UP(26 - KC_H) - 3, &AF_S, "YES", T_INK, T_THEME);
        }
        cv_oy = 0;
        cv_blit(ERASE_X, (uint32_t)(H_HEAD + 6 + y0));
    }
}
static void draw_confirm(void)
{
    char a[32], b[32];
    const aafont_t *tf = &AF_M;
    int hint = ui.confirm == CF_SAVE_OVER && ui.confirm_trk < 2u;
    int32_t dh = hint ? 22 : 0, by = 80 + dh;
    b[0] = 0;
    if (ui.confirm == CF_ERASE_ALL) {
        draw_confirm_erase();
        return;
    }
    confirm_text(a, b);
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    cv_begin(DLG_W, DLG_H + dh, T_BG);
    GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog icon centred");
    if (text_w(tf, a) > DLG_W - 16)
        tf = &AF_S;
    GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog question centred");
    cv_text_in(0, 34, DLG_W, tf, a, T_TEXT, T_BG);
    if (b[0]) {
        char f[32];
        text_fit(f, sizeof f, b, &AF_M, DLG_W - 16);
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog detail centred");
        cv_text_flags(ink_in(&AF_M, f, DLG_W), 55, &AF_M, f, T_MID, T_BG, 8u | (f[str_len(f) - 1u] == ELLIPSIS));
    }
    if (hint) {
        GFX_HOOK_ALIGN(0, 78, DLG_W, 78 + KC_H, AL_H | AL_N(4), "dialog hint centred");
        int32_t w1 = kh_ink(KC_K1, "OTHER SLOT"), w2 = kh_ink(KC_K2, "RENAME"), x0 = HALF_UP(DLG_W - (w1 + 14 + w2));
        cv_key_hint(x0, 78, KC_K1, "OTHER SLOT", 1, T_BG);
        cv_key_hint(x0 + w1 + 14, 78, KC_K2, "RENAME", 1, T_BG);
    }
    GFX_HOOK_ALIGN(10, by, 100, by + 26, AL_HV | AL_N(2), "dialog button NO");
    cv_key_hint(10 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), by + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_BG);
    { CV_HL(108, by, 90, 26); cv_rrect(108, by, 90, 26, 6, T_THEME, T_BG);      }
    {
        int32_t x = 108 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
        GFX_HOOK_ALIGN(108, by, 198, by + 26, AL_HV | AL_N(2), "dialog button YES");
        x = cv_keycap(x, by + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
        cv_text_on(x + KH_GAP, by + HALF_UP(26 - KC_H) - 3, &AF_S, "YES", T_INK, T_THEME);
    }
    cv_blit(DLG_X, DLG_Y);
}

static void ui_draw_page(uint32_t counting);
static void draw_foot(void);
static void draw_oct_page(void)
{
    static int32_t shown = 99;
    int32_t o = song.octave, i;
    if (ui.force || o != shown) {
        char b[4];
        shown = o;
        b[0] = o > 0 ? '+' : o < 0 ? '-' : '0';
        b[1] = o ? (char)('0' + (o < 0 ? -o : o)) : 0;
        b[2] = 0;
        cv_begin(240, 124, T_BG);
        cv_text_in(0, 16, 240, &AF_B, b, T_TEXT, T_BG);
        cv_blit(0, H_HEAD);
        cv_begin(240, (uint32_t)(Y_FOOT - H_HEAD - 124), T_BG);
        for (i = -3; i <= 3; i++) {
            int32_t cx = 120 + i * 18, cy = 28;
            if (i == o)
                cv_rrect(cx - 5, cy - 5, 10, 10, 5, T_TEXT, T_BG);
            else
                cv_rrect(cx - 4, cy - 4, 8, 8, 4, T_DIM, T_BG);
        }
        cv_blit(0, H_HEAD + 124);
    }
    draw_head();
    draw_foot();
    ui.force = 0;
}
static uint8_t loud_seen;
static void ui_draw(void)
{
    static uint8_t counting;
    {
        uint8_t keep = (uint8_t)(ux.glob == (uint8_t)(screen_global() != 0));
        uint16_t bg0 = ux.bg;
        if (theme_follow(morph_fader_of(), screen_global())) {
            if (keep && bg0 == ux.bg)
                ui_refresh();
            else
                ui.force = 1;
        }
    }
    ui.frame++;
    {
        static uint8_t oct_was;
        uint8_t on = (uint8_t)oct_show_on();
        if (on != oct_was) {
            oct_was = on;
            ui.force = 1;
        }
    }
    if (counting != (uint8_t)seq_counting()) {
        counting = (uint8_t)seq_counting();
        ui.force = 1;
    }
    if (!scr_frame()) {
        loud_on &= 2u;
        return;
    }
    if (splash_on) {
        splash_draw();
        if (splash_on)
            return;
    }
    loud_seen = 0;
    ui_draw_page(counting);
    loud_on = (uint8_t)((loud_on & 2u) | loud_seen);
    scr_shown();
}
#define LL_W 104
#define LL_DX 6
#define LL_DY 63
static void draw_loudness(void)
{
    static uint32_t sig;
    int32_t x, y, w, h, px = (int32_t)loud_steps() * LL_W / (int32_t)LOUD_STEPS, mk = (int32_t)LOUD_MARK * LL_W / (int32_t)LOUD_STEPS;
    uint32_t s;
    uint16_t tr;
    if (cur_page()->id[2] != P_PATCH_LEVEL || cur_page()->scope != SC_TRACK || page_over || !CELLS_ON)
        return;
    grid_geo(2u, &x, &y, &w, &h);
    if (w < LL_W + 4)
        return;
    loud_seen = 1;
    s = str_hash((uint32_t)px * 31u + ux.gen * 4099u + (uint32_t)(y * 240 + x) * 7u + 1u, ui.col[2]);
    if (!ui.force && s == sig)
        return;
    sig = s;
    tr = ux_mix(T_BASE, T_TEXT, 14);
    cv_begin(LL_W, 10, T_BG);
    cv_rrect(0, 3, LL_W, 4, 1, tr, T_BG);
    if (px > 0)
        cv_rrect(0, 3, px, 4, px > 2 ? 1 : 0, T_TEXT, tr);
    cv_rect(mk - 1, 0, 2, 10, T_TEXT);
    cv_blit((uint32_t)(x + LL_DX), (uint32_t)(y + LL_DY));
}
static void ui_draw_page(uint32_t counting)
{
    {
        uint8_t quiet = !(ui.menu || ui.uboot || ui.confirm || name_on() || counting || oct_show_on());
        uint8_t want = ui.menu == 4u ? 6u
                     : (ui.layer == LAYER_GLO || (!ui.layer && glo_pg())) && quiet ? 7u
                     : off_layer(ui.layer) && quiet ? 13u
                     : ui.layer == LAYER_SEQ && quiet ? 16u
                     : ui.layer == LAYER_REC && quiet ? 14u
                     : (ui.layer == LAYER_EDIT || ui.layer == LAYER_LFO || ui.layer == LAYER_ENV || ui.layer == LAYER_ARP || ui.layer == LAYER_FX) && quiet ? 1u : 0u;
        if (want == 16u && (area_cols != 3u || area_two)) {
            area_cols = 3u;
            area_two = 0;
            ui.force = 1;
        }
        if (want == 14u && ui.layer == LAYER_REC && cell_n != 4u) {
            uint32_t c;
            cell_n = 4u;
            for (c = 0; c < 4u; c++)
                cell_at[c] = (uint8_t)c;
            ui.force = 1;
        }
        if (grid_on && grid_on != want && (ui.layer || ui.menu || ui.uboot || ui.confirm || name_on() || counting || oct_show_on() || glo_pg())) {
            grid_on = 0;
            ui.force = 1;
        }
        if (want && grid_on != want) {
            grid_on = want;
            ui.force = 1;
        }
    }
    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (oct_show_on()) {
        draw_oct_page();
        return;
    }
    if (ui.menu && ui.confirm != CF_ERASE_ALL) {
        draw_menu();
        ui.force = 0;
        return;
    }
    if (counting && !ui.confirm && !name_on()) {
        draw_countin();
        draw_head();
        return;
    }
    if (ui.confirm) {
        if (ui.force) {
            draw_confirm();
            ui.force = 0;
        }
        draw_head();
        return;
    }
    if (name_on()) {
        name_draw();
        return;
    }
    if (ui.layer || glo_pg()) {
        if (ui.force)
            draw_frame();
        draw_head();
        draw_layer();
        draw_foot();
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        if (ui.hot_t)
            ui.hot_t--;
        if (ui.bpm_t)
            ui.bpm_t--;
        ui.force = 0;
        return;
    }
    if (!page_visible(ui.page)) {
        ui.page = (uint8_t)page_next(-1);
        page_entered();
    }
    cursor_fix();
    {
        const page_t *gp = cur_page();
        uint8_t g = 0;
        if (!page_over) {
            uint32_t gk = gp->graph;
            if ((gp->scope == SC_TRACK || gp->scope == SC_STEP) && gk != GR_MOD && gk != GR_USER &&
                gk != GR_TRK && gk != GR_SLCR)
                g = 1;
            if (gp->scope == SC_SCALE)
                g = 1;
            if (gp->scope == SC_MODS)
                g = 12;
            if (gp->scope == SC_FXSUM)
                g = 9;
            if (gp->fam == FAM_SAVE || gp->fam == FAM_ARP || gk == GR_ROLL || gk == GR_EVENTS || gk == GR_BROWSE || gk == GR_PATS || gk == GR_TOOLS)
                g = 0;
            if (gk == GR_TOOLS)
                g = 17;
            if (gp->scope == SC_GLOBAL && (gp->fam == FAM_GLO || gp->fam == FAM_FX) && gk != GR_GLO)
                g = 1;
        }
        if (!page_over && gp->scope == SC_MORPH && (gp->graph == GR_MORPH || gp->graph == GR_MACRO))
            g = 1;
        if (!page_over && gp->scope == SC_MORPH && gp->graph == GR_MORPHSET)
            g = 1;
        if (!page_over && gp->graph == GR_ROLL)
            g = 10;
        if (!page_over && gp->graph == GR_SEQHELP)
            g = 11;
        if (!page_over && gp->scope == SC_TRACK && gp->graph == GR_MOD)
            g = 4;
        if (!page_over && gp->graph == GR_OSC)
            g = 5;
        if (!page_over && area_page(gp))
            g = 16;
        if (!page_over && gp->scope == SC_MIDI && gp->graph == GR_MLEARN)
            g = 6;
        if (!page_over && (gp->scope == SC_MIDI && (gp->graph == GR_MIDI)))
            g = 2;
        if (!page_over && cells_page(gp))
            g = 14;
        if (!page_over && off_module(gp))
            g = 13;
        {
            int moved = g == 14 && cells_plan(gp);
            if ((g == 16 || g == 5) && area_plan(gp, g))
                moved = 1;
            if (g != grid_on) {
                grid_on = g;
                ui.force = 1;
            } else if (moved)
                ui.force = 1;
        }
    }
    if (ui.force)
        draw_frame();
    lrry_dbg.stage = 3;
    draw_head();
    lrry_dbg.stage = 4;
    draw_columns();
    draw_loudness();
    lrry_dbg.stage = 5;
    draw_graph();
#if FM1_BIG_SCREEN
    fm1bs_quiet = 0;
#endif
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    lrry_dbg.stage = 6;
    draw_foot();
    ui.force = 0;
}
