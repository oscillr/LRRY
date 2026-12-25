/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define PANEL_X0 10
#define PANEL_W 220
#define GOY (grid_on ? 1 : 11)
#define graph_ht (grid_on ? 76 : 100)
static void graph_cap_at(int32_t x, const char *s, uint16_t col, int32_t up)
{
    int32_t o = cv_oy;
    cv_oy = 0;
    if (grid_on)
        cv_text_on(x, UT_TY(S, UT_GR_NOTE_BASE - UT_GR_Y) - up, &AF_S, s, col, T_BG);
    else
        cv_text_on(x, 94 + o - up, &AF_S, s, col, T_BG);
    cv_oy = o;
}
static void graph_cap(const char *s, uint16_t col) { graph_cap_at(grid_on ? UT_GR_NOTE_X : PANEL_X0 + 2, s, col, 0); }
static int32_t text_wrap(int32_t x, int32_t y, int32_t w, const aafont_t *f, const char *s, uint16_t fg, int32_t p);   
static uint32_t knob_slot(const page_t *pg, uint32_t k);
#ifndef CARD_LABEL_HOOK
#define CARD_LABEL_HOOK(c, l, need, room) ((void)0)
#endif
#include "ui_kb.c"
static void area_rect(int32_t *y, int32_t *h);
#define AREA_PIC (grid_on == 16)

static uint32_t env_of(const page_t *pg)
{
    return pg->id[0] == P_ED_PIT ? (uint32_t)P_ATK : pg->id[0] == P_FE_FLT ? (uint32_t)P_FE_ATK : pg->id[0];
}
#define GR_GUIDE (grid_on == 1 ? ux_mix(T_BASE, T_TEXT, UT_GR_GUIDE_PCT) : T_RAISE)
static void env_seg(int32_t pass, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t bot, uint16_t c, uint16_t fill)
{
    if (pass == 0) {
        int32_t x, n = x1 - x0 ? x1 - x0 : 1;
        for (x = x0; x <= x1; x++) {
            int32_t y = y0 + (y1 - y0) * (x - x0) / n;
            if (bot >= y)
                cv_rect(x, y, 1, bot - y + 1, fill);
        }
    } else
        cv_line_t(x0, y0, x1, y1, c, 2);
}
static void graph_adsr(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    uint32_t e0 = env_of(pg);
    int32_t a = 4 + t->p[e0] * 50 / 127, d = 6 + t->p[e0 + 1u] * 50 / 127, r = 6 + t->p[e0 + 3u] * 60 / 127;
    int32_t top = 6 * graph_ht / 100, bot = 88 * graph_ht / 100, sus = t->p[e0 + 2u] * 1000 / 127;
    int32_t x0 = 12, x1 = x0 + a, x3 = 226 - r, i, px, py, pass;
    uint16_t fill = ux_mix(T_BASE, T_THEME, UT_GR_FILL_PCT);
    CV_HL(PANEL_X0, 0, PANEL_W, graph_ht);
#define EGY(lvl) (bot - (lvl) * (bot - top) / 1000)
    cv_rect(PANEL_X0, bot + (grid_on == 1 ? 1 : 2), PANEL_W, 1, GR_GUIDE);
    for (pass = grid_on == 1 ? 0 : 1; pass < 2; pass++) {
        int32_t e = 32768;
        env_seg(pass, x0, bot, x1, top, bot, c, fill);
        px = x1;
        py = top;
        for (i = 1; i <= d; i++) {
            int32_t lvl;
            e = (e * (32768 - 150733 / d)) >> 15;
            lvl = sus + ((1000 - sus) * e >> 15);
            env_seg(pass, px, py, x1 + i, EGY(lvl), bot, c, fill);
            px = x1 + i;
            py = EGY(lvl);
        }
        env_seg(pass, px, py, x3, EGY(sus), bot, c, fill);
        px = x3;
        py = EGY(sus);
        e = 32768;
        for (i = 1; i <= r; i++) {
            e = (e * (32768 - 150733 / r)) >> 15;
            env_seg(pass, px, py, x3 + i, EGY(sus * e >> 15), bot, c, fill);
            px = x3 + i;
            py = EGY(sus * e >> 15);
        }
    }
#undef EGY
}

static void graph_lfo(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int l2 = (pg->id[0] >= P_L2RATE && pg->id[0] <= P_L2FADE) || (pg->id[0] >= P_L2SYNC && pg->id[0] <= P_L2POL) || pg->id[0] == XW_BASE + X_TW_LFO2;
    uint32_t r = l2 ? P_L2RATE : P_LRATE, s = l2 ? P_L2SYNC : P_LSYNC;
    int32_t x, cy = graph_ht / 2 - (grid_on == 1), a = 38 * graph_ht / 100, py = cy, uni = t->p[s + 2u] != 0;
    uint32_t ph = (uint32_t)t->p[r + 2u] << 25;
    int32_t z = uni ? cy + a : cy;
    cv_rect(PANEL_X0, z, PANEL_W, 1, GR_GUIDE);
    for (x = 0; x < PANEL_W; x++) {
        int32_t w = lfo_wave_of(t->p[r + 1u], l2 ? t->lfo2.rnd : t->lfo_rnd, ph + (uint32_t)x * (0xFFFFFFFFu / (PANEL_W / 2u))), y;
        if (t->p[r + 1u] == 4)
            w = (int32_t)((x / 20 * 2654435761u) >> 16) - 32768;
        y = uni ? z - (w + 32768) * a / 32768 : cy - w * a / 32768;
        if (x)
            cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}

static int32_t bar_x(uint32_t i) { return 12 + (int32_t)(i % 16u) * 13 + (int32_t)(i % 16u / 4u) * 4; }

#define PR_AREA (grid_on == 16)
#define PR_ROWS (PR_AREA ? 12 : UT_T7_ROWS)
#define PR_RH UT_T7_RH
#define PR_Y0 (PR_AREA ? UT_A_ROLL_Y - 1 : UT_T7_Y0)
#define PR_WY0 (PR_AREA ? UT_A_ROLL_Y : PR_Y0)
#define PR_WY1 (PR_AREA ? UT_A_ROLL_Y + UT_A_ROLL_H : PR_Y0 + PR_ROWS * PR_RH)
#define PR_LOCK_Y (PR_AREA ? UT_A_ROLL_Y + UT_A_ROLL_H + 1 : PR_Y0 + PR_ROWS * PR_RH + UT_T7_LOCK_DY)
#define PR_X0 UT_T7_X0
#define PR_CW UT_T7_CW
#define PR_KX UT_T7_KX
#define PR_KEYW ux_mix(T_BASE, T_TEXT, UT_T7_KEYW_PCT)
#define PR_KEYB ux_mix(T_BASE, T_TEXT, UT_T7_KEYB_PCT)
#define PR_LANE ux_mix(T_BASE, T_THEME, UT_T7_LANE_PCT)
static struct {
    uint8_t lo, trk, init, moving;
    uint32_t frame;
} proll;
static const uint8_t KEY_BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};

static int32_t pr_note(const step_t *st, uint32_t j)
{
    return j < st->n ? st->note[j] : -1;
}
static uint32_t pr_src(const track_t *t, uint32_t si, uint32_t len)
{
    uint32_t k;
    for (k = 0; k < len && seq_steps(t)[si].time == ST_TIE; k++)
        si = (si + len - 1u) % len;
    return step_on(&seq_steps(t)[si]) ? si : NSTEP;
}
static uint32_t pr_held(void)
{
    uint32_t k, i, m = 0;
    for (k = 0; k < 27u; k++)
        if (kb_chn[k])
            for (i = 0; i < kb_chn[k]; i++) {
                int32_t r = (int32_t)proll.lo + PR_ROWS - 1 - kb_chord[k][i];
                if (r >= 0 && r < PR_ROWS)
                    m |= 1u << r;
            }
    return m;
}
static void pr_follow(const track_t *t)
{
    uint32_t i, j, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    int32_t lo = 127, hi = -1, tgt, d, cur = proll.lo;
    int snap = ui.force || !proll.init || proll.trk != 0u || ui.frame != proll.frame + 1u || (ui_prefs & PREF_ANIM_OFF);
    if (proll.init && proll.frame == ui.frame)
        return;
    for (i = 0; i < 16u && base + i < len; i++) {
        uint32_t s = pr_src(t, base + i, len);
        for (j = 0; s < NSTEP && j < 4u; j++) {
            int32_t n = pr_note(&seq_steps(t)[s], j);
            if (n < 0)
                continue;
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    }
    if (hi < 0)
        lo = hi = last_note;
    if (hi - lo <= PR_ROWS - 1)
        tgt = !snap && !proll.moving && lo >= cur && hi <= cur + PR_ROWS - 1 ? cur : (lo + hi + 1) / 2 - PR_ROWS / 2;
    else {
        const step_t *st = &seq_steps(t)[ui.cursor];
        tgt = (st->n ? st->note[0] : (lo + hi) / 2) - PR_ROWS / 2;
    }
    tgt = clamp(tgt, 0, 128 - PR_ROWS);
    d = tgt - cur;
    proll.lo = (uint8_t)(snap ? tgt : cur + (d / 3 ? d / 3 : d > 0 ? 1 : d < 0 ? -1 : 0));
    proll.moving = proll.lo != tgt;
    proll.trk = (uint8_t)0u;
    proll.frame = ui.frame;
    proll.init = 1;
}
static int32_t pr_row_y(int32_t n) { return PR_Y0 + ((int32_t)proll.lo + PR_ROWS - 1 - n) * PR_RH; }
static void pr_split(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint32_t hits)
{
    int32_t k, pw = (w - (int32_t)hits + 1) / (int32_t)hits;
    if (hits < 2u) {
        cv_rect(x, y, w, h, c);
        return;
    }
    for (k = 0; k < (int32_t)hits; k++)
        cv_rect(x + k * (pw + 1), y, pw, h, c);
}
static void pr_bars(const step_t *st, int32_t x, int32_t w, uint16_t c, int acc_all, int32_t *first, uint32_t hits)
{
    uint32_t j;
    int32_t ybot = PR_Y0 + PR_ROWS * PR_RH;
    for (j = 0; j < 4u; j++) {
        int32_t n = pr_note(st, j), y;
        int acc;
        if (n < 0)
            continue;
        acc = acc_all;
        y = pr_row_y(n);
        if (*first < -1000)
            *first = y;
        if (y < PR_Y0)
            pr_split(x, PR_WY0, w, 1, c, hits);
        else if (y >= ybot)
            pr_split(x, PR_WY1 - 1, w, 1, c, hits);
        else if (acc)
            pr_split(x, y, w, PR_RH, c == T_THEME ? c : T_TEXT, hits);
        else
            pr_split(x, y + 1, w, PR_RH - 2, c, hits);
    }
}
static void graph_roll(const track_t *t, uint16_t c)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u, ncol, mask = scale_mask(t), held = pr_held();
    uint64_t locks = motion_lock_steps();
    int32_t r, ybot = PR_Y0 + PR_ROWS * PR_RH, gw;
    char nb[8];
    ncol = base < len ? (len - base < 16u ? len - base : 16u) : 0u;
    gw = (int32_t)ncol * PR_CW + 1;
    for (r = 0; r < PR_ROWS; r++) {
        int32_t n = (int32_t)proll.lo + PR_ROWS - 1 - r, y = PR_Y0 + r * PR_RH;
        uint32_t pc = (uint32_t)n % 12u;
        int in = mask == 0xFFFu ? !KEY_BLACK[pc] : (int)((mask >> ((uint32_t)(n - root_of(t) + 120) % 12u)) & 1u);
        if (in)
            cv_rect(PR_X0, y, gw, PR_RH, PR_LANE);
        if ((held >> r) & 1u)
            cv_rect(PR_KX, y, 9, PR_RH - 1, T_ACCENT);
        else
            cv_rect(PR_KX, y, KEY_BLACK[pc] ? 5 : 9, PR_RH - 1, KEY_BLACK[pc] ? PR_KEYB : PR_KEYW);
        if (pc == 0u)
            cv_rect(PR_X0, y + PR_RH - 1, gw, 1, PR_KEYW);
        if ((pc == 0u || pc == 4u || pc == 7u) &&
            (!PR_AREA || (y + PR_RH - AF_S_CAP_H + 1 >= PR_WY0 && y + PR_RH < PR_WY1))) {
            int32_t nk[4];
            note_name(nb, (uint32_t)n);
            text_ink(&AF_S, nb, nk);
            GFX_HOOK_ALIGN(0, y, UT_T7_NAME_R, y + PR_RH, AL_R | AL_PASS, "piano roll note names' right edge");
            cv_text_on(UT_T7_NAME_R - nk[2], UT_TY(S, y + PR_RH), &AF_S, nb, T_DIM, T_BG);
        }
    }
    for (i = 0; i <= ncol; i++)
        cv_rect(PR_X0 + (int32_t)i * PR_CW, PR_WY0, 1, PR_WY1 - PR_WY0, i % 4u ? T_GRID : PR_KEYW);
    for (i = 0; i < ncol; i++) {
        uint32_t si = base + i;
        int32_t x = PR_X0 + (int32_t)i * PR_CW;
        if (si == ui.cursor) {
            if (PR_AREA)
                cv_frame(x, PR_WY0, PR_CW + 1, PR_WY1 - PR_WY0, T_TEXT);
            else
                cv_frame(x, PR_Y0 - 2, PR_CW + 1, ybot - PR_Y0 + 4, T_TEXT);
        }
        if (song.playing && si == t->seq_idx)
            cv_rect(x + 6, PR_WY0, 1, PR_WY1 - PR_WY0, T_ACCENT);
    }
    for (i = 0; i < ncol; i++) {
        uint32_t si = base + i, s = pr_src(t, si, len), nx = (si + 1u) % len;
        const step_t *st, *ns = &seq_steps(t)[nx];
        int32_t x = PR_X0 + (int32_t)i * PR_CW, y = -10000;
        uint16_t col;
        if (s == NSTEP)
            continue;
        st = &seq_steps(t)[s];
        col = s == ui.cursor || si == ui.cursor ? c : ux_mix(T_BASE, c, UT_T7_NOTE_PCT);
        if (s == si)
            pr_bars(st, x + UT_T7_NOTE_X, UT_T7_NOTE_W, col, (st->flags & SF_ACCENT) != 0u, &y, step_ratchet(st));
        else
            pr_bars(st, x - 1, 12, col, (st->flags & SF_ACCENT) != 0u, &y, 1u);
        if ((st->flags & SF_SLIDE) && step_ratchet(st) == 1u &&
            ns->time == ST_NOTE && ns->n && y >= PR_Y0 && y < ybot) {
            int32_t ny = clamp(pr_row_y(ns->note[0]), PR_Y0, ybot - PR_RH);
            cv_line(x + UT_T7_NOTE_X + UT_T7_NOTE_W, y + PR_RH / 2, x + PR_CW + UT_T7_NOTE_X + 2, ny + PR_RH / 2, T_TEXT);
        }
    }
    if (PR_AREA) {
        int32_t ay, ah;
        area_rect(&ay, &ah);
        cv_rect(0, ay, 240, PR_WY0 - ay, T_BG);
        cv_rect(0, PR_WY1, 240, ay + ah - PR_WY1, T_BG);
    }
    for (i = 0; i < ncol; i++)
        if ((locks >> (base + i)) & 1u)
            cv_rect(PR_X0 + (int32_t)i * PR_CW + 3, PR_LOCK_Y, 7, 2, T_ACCENT);
}
static uint32_t scale_lit(const track_t *t)
{
    uint32_t i, lit = 0, mask = scale_mask(t);
    for (i = 0; i < 12u; i++)
        if ((mask >> ((i + 12u - (uint32_t)root_of(t) % 12u) % 12u)) & 1u)
            lit |= 1u << i;
    return lit;
}
static void graph_scale(const track_t *t, uint16_t c)
{
    kb_draw(UT_A_KB_X, UT_A_KB_Y, UT_A_KB_W, UT_A_KB_H, scale_lit(t), (uint32_t)root_of(t) % 12u, 1u, c);
}
static void panel_note(const char *a, const char *b, const char *c);
static void panel_alert(uint32_t id, const char *a);
#if LRRY_TEST_MODE
static void graph_test(void);
#endif
static uint32_t test_sig(void);
static uint32_t tempo_tapping(void);
#define CHORD_KB_SPAN 24u
static uint32_t chord_keys(const track_t *t, uint32_t *lo_out, uint32_t *root_out)
{
    uint8_t nn[CHORD_MAX];
    uint32_t n, i, lo, lit = 0;
    int32_t r;
    uint16_t mask;
    if (chord_last.n) {
        r = chord_last.root;
        n = chord_last.n;
        for (i = 0; i < n && i < CHORD_MAX; i++)
            nn[i] = chord_last.note[i];
    } else
        n = chord_make(t, (uint32_t)(60 + root_of(t)), nn, &r, &mask);
    *root_out = 0xFFu;
    *lo_out = 48u;
    if (!n)
        return 0;
    lo = nn[0] - nn[0] % 12u;
    for (i = 0; i < n && i < CHORD_MAX; i++) {
        uint32_t d = (uint32_t)nn[i] - lo;
        if (d < CHORD_KB_SPAN) {
            lit |= 1u << d;
            if (*root_out == 0xFFu && (uint32_t)nn[i] % 12u == (uint32_t)r % 12u)
                *root_out = d;
        }
    }
    *lo_out = lo;
    return lit;
}
static uint32_t chord_sounding(uint32_t *set)
{
    uint32_t k, i, n = 0;
    set[0] = set[1] = set[2] = set[3] = 0;
    if (!TSEL->p[P_CHRD])
        return 0;
    for (k = 0; k < 27u; k++) {
        const uint8_t *nt = kb_chord[k];
        uint32_t c = kb_chn[k];
        for (i = 0; i < c && i < CHORD_MAX; i++) {
            uint32_t x = nt[i] & 127u;
            if (!((set[x >> 5] >> (x & 31u)) & 1u)) {
                set[x >> 5] |= 1u << (x & 31u);
                n++;
            }
        }
    }
    return n;
}
static uint32_t chord_live_keys(const track_t *t, const uint32_t *set, uint32_t *root_out)
{
    uint32_t x, lo = 128u, lit = 0, rp = chord_last.root % 12u;
    *root_out = 0xFFu;
    for (x = 0; x < 128u; x++)
        if ((set[x >> 5] >> (x & 31u)) & 1u) {
            if (lo == 128u)
                lo = x - x % 12u;
            if (x - lo < CHORD_KB_SPAN) {
                lit |= 1u << (x - lo);
                if (*root_out == 0xFFu && chord_last.n && x % 12u == rp)
                    *root_out = x - lo;
            }
        }
    return lit;
}
static void chord_kb(uint32_t lit, uint32_t root, uint16_t c)
{
    kb_draw(UT_A_KB_X, UT_A_KB_Y, UT_A_KB_W, UT_A_KB_H, lit, root, 2u, c);
}
static void graph_chord(const track_t *t, uint16_t c)
{
    uint32_t root, lo, lit;
    if (!t->p[P_CHRD]) {
        int32_t ay, ah, base = UT_A_KB_Y + UT_A_KB_H + 14;
        chord_kb(0u, 0xFFu, c);
        area_rect(&ay, &ah);
        if (base < ay + ah)
            cv_text_on(UT_A_KB_X, UT_TY(S, base), &AF_S, "Keys play chords in the scale", T_MID, T_BG);
        return;
    }
    {
        uint32_t set[4];
        if (chord_sounding(set))
            lit = chord_live_keys(t, set, &root);
        else
            lit = chord_keys(t, &lo, &root);
    }
    chord_kb(lit, root, c);
}
static void graph_fx(const track_t *t, uint16_t c)
{
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        int32_t h = t->p[P_CHOR + i] * 76 / 127, x = CARD_X(i) + 26;
        cv_rrect(x, 6, 4, 82, 2, T_RAISE, T_BG);
        if (h > 3)
            cv_rrect(x, 88 - h, 4, h, 2, c, T_RAISE);
        cv_rrect(x - 4, 85 - h, 12, 6, 3, c, T_BG);
    }
}
static const char *msrc_shown(int32_t s)
{
    s = clamp(s, 0, MS_N - 1);
    switch (s) {
    case MS_AMP_ENV:  return "AMP\nENV";
    case MS_FILTER_ENV: return "FILTER\nENV";
    case MS_LFO:  return "LFO 1";
    case MS_LFO2: return "LFO 2";
    case MS_MODW: return "MOD\nWHEEL";
    case MS_AT:   return "AFTERTOUCH";
    case MS_EXPR: return "EXPRESSION";
    case MS_KEY:  return "KEY\nTRACK";
    case MS_RAND: return "RANDOM";
    case MS_VEL:  return "VELOCITY";
    case MS_BEND: return "PITCH\nBEND";
    case MS_SUS:  return "SUSTAIN\nPEDAL";
    case MS_SLEW: return "SMOOTH\nRANDOM";
    default:      return N_MSRC[s];
    }
}
static void one_line(char *d, uint32_t n, const char *s)
{
    uint32_t i;
    for (i = 0; s[i] && i + 1u < n; i++)
        d[i] = s[i] == '\n' ? ' ' : s[i];
    d[i] = 0;
}
static void graph_mod(const track_t *t, uint16_t c)
{
    uint32_t k, base = mod_page_base(cur_page());
    char line[32];
    const char *more;
    int32_t dv = morph_view(MSLOT_DST(mod_ui_slot));
    for (k = 0; k < 4u; k++) {
        const int16_t p[3] = {t->p[MSLOT_ID(base + k)], t->p[MSLOT_DST(base + k)], t->p[MSLOT_AMT(base + k)]};
        int32_t am = morph_view(MSLOT_AMT(base + k));
        int32_t y = 4 + (int32_t)k * 20, on = p[0] && p[1] && am && !mod_dst_why(t, p[1]), sel = base + k == mod_ui_slot, x;
        uint16_t bg = sel ? T_THEME : T_BG, col = sel ? T_INK : on ? c : T_DIM;
        char b[PV_LEN];
        const char *unit;
        if (sel)
            { CV_HL(6, y, 228, 17); cv_rrect(6, y, 228, 17, 4, T_THEME, T_BG); }
        fmt_int(b, (int32_t)(base + k) + 1);
        GFX_HOOK_ALIGN(0, y, 0, y + 17, AL_V, "mod row text centred up/down");
        cv_text_on(14, y + CAP_IN(M, 17), &AF_M, b, sel ? T_INK : T_MID, bg);
        GFX_HOOK_ALIGN(0, y, 0, y + 17, AL_V, "mod row text centred up/down");
        {
            char sn[24];
            one_line(sn, sizeof sn, msrc_shown(p[0]));
            if (text_w(&AF_M, sn) <= 54)
                cv_text_on(30, y + CAP_IN(M, 17), &AF_M, sn, col, bg);
            else
                cv_free_text(30, y + CAP_IN(S, 17), &AF_S, sn, col, bg, 54);
        }
        cv_line(84, y + 8, 98, y + 8, col);
        cv_line(94, y + 4, 98, y + 8, col);
        cv_line(94, y + 12, 98, y + 8, col);
        {
            const char *dn = mod_dst_name(t, p[1]);
            char one[40];
            one_line(one, sizeof one, dn);
            if (text_w(&AF_M, one) <= 64)
                cv_text_on(106, y + CAP_IN(M, 17), &AF_M, one, col, bg);
            else
                cv_free_text(106, y + CAP_IN(S, 17), &AF_S, one, col, bg, 64);
        }
        param_format(&TP[P_M1AMT], (int16_t)am, b, &unit);
        GFX_HOOK_ALIGN(0, y, 0, y + 17, AL_V, "mod row text centred up/down");
        x = cv_text_on(172, y + CAP_IN(M, 17), &AF_M, b, col, bg) + 2;
        GFX_HOOK_ALIGN(0, 0, 0, y + CAP_IN(M, 17) + AF_M.asc, AL_B, "mod row unit on its amount's baseline");
        cv_text_on(x, y + CAP_IN(M, 17) + AF_M.asc - AF_S.asc, &AF_S, unit, sel ? T_INK : T_DIM, bg);
    }
    mod_dst_line(t, dv, line, &more);
    cv_free_text(14, 86 + CAP_IN(M, 17), &AF_M, line, dv && !mod_dst_why(t, dv) ? T_TEXT : T_DIM, T_BG, 212);
    if (more)
        cv_free_text(14, 105, &AF_S, more, T_MID, T_BG, 212);
}

#define PIC_NOTE16 (60 * 16)
static int32_t pic_wave(uint32_t kind, uint32_t ph, uint32_t pw)
{
    int32_t v = (int32_t)(ph >> 22);
    switch (kind) {
    case 0: return -1000 + v * 2000 / 1023;
    case 1: return v < (int32_t)pw ? 1000 : -1000;
    case 2: return v < 512 ? -1000 + v * 4000 / 1023 : 3000 - v * 4000 / 1023;
    default: return sine_i(ph) * 1000 / 32767;
    }
}
static void pic_draw(uint32_t kind, uint32_t pw, uint16_t c)
{
    int32_t x, py = 0, cy = graph_ht / 2, a = graph_ht * 4 / 10, first = 1;
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / (PANEL_W / 2u));
        int32_t w = pic_wave(kind, ph, pw), y;
        y = cy - w * a / 1000;
        if (!first)
            cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, c, 2);
        py = y;
        first = 0;
    }
}
static int32_t pic_osc_saw(uint32_t p) { return (int32_t)(p + 0x80000000u) / 256; }
static int32_t pic_osc_at(uint32_t m, uint64_t ph, int32_t p1, int32_t p2)
{
    uint32_t p = (uint32_t)ph;
    switch (m) {
    case LM_TRI:
        return lrry_tri(p);
    case LM_SINE:
        return sine_i(p) * 256;
    case LM_PULSE:
        return p < LRRY_PW_BASE + (uint32_t)p1 * LRRY_PW_STEP ? LRRY_FS - 1 : -LRRY_FS;
    case LM_SYNC:
        return pic_osc_saw((uint32_t)(((uint64_t)p * (65536u + (uint32_t)p1 * LRRY_SYR_STEP)) >> 16));
    case LM_FM: {
        uint32_t mp = (uint32_t)((ph * (uint64_t)(LRRY_FMR_BASE + (uint32_t)p1 * LRRY_FMR_STEP)) >> 16);
        int64_t mod = (int64_t)sine_i(mp) * 256;
        return sine_i(p + (uint32_t)((mod * ((int64_t)p2 * LRRY_FMI_STEP)) >> 23)) * 256;
    }
    case LM_FOLD:
        return lt_clamp32(lrry_dirt_shape(LD_FOLD, MUL_Q24(lrry_tri(p), 16777216 + p1 * LRRY_FOLD_STEP), 24), -LRRY_FS, LRRY_FS);
    default:
        return pic_osc_saw(p);
    }
}
static void pic_super(int32_t p1, int32_t p2, int32_t p3, uint16_t c, int32_t cy, int32_t a)
{
    int32_t n = 1 + (p2 * 6 + 63) / 127, det_q8 = (p1 * LRRY_SUPDET_Q8) >> 8, spread = p3 * 258, inv_n1 = n > 1 ? (65536 + (n - 1) / 2) / (n - 1) : 0, gl[LRRY_SUPMAX], gr[LRRY_SUPMAX];
    int32_t k, x, pass, top = 1, py[2] = {0, 0};
    uint32_t mul[LRRY_SUPMAX];
    uint16_t c2 = ux_mix(c, T_TEXT, UT_PIC_TINT_PCT);
    for (k = 0; k < n; k++) {
        int32_t o_q16 = (2 * k - (n - 1)) * inv_n1, x_q24 = (int32_t)(((int64_t)det_q8 * o_q16 * 13981) >> 24);
        mul[k] = lt_pow2(x_q24);
        lt_pan_lr((int32_t)(((int64_t)(o_q16 >> 1) * spread) >> 15), &gl[k], &gr[k]);
    }
    for (k = 0; k < n; k++)
        for (x = 0; x < PANEL_W; x++) {
            uint64_t ph = (uint64_t)x * (0xFFFFFFFFu / (PANEL_W / 2u));
            int32_t y = cy - (int32_t)((int64_t)pic_osc_saw((uint32_t)((ph * mul[k]) >> 28)) * a / LRRY_FS);
            if (x)
                cv_line_t(PANEL_X0 + x - 1, py[0], PANEL_X0 + x, y, T_RAISE, 1);
            py[0] = y;
        }
    for (pass = 0; pass < 3; pass++)
        for (x = 0; x < PANEL_W; x++) {
            uint64_t ph = (uint64_t)x * (0xFFFFFFFFu / (PANEL_W / 2u));
            int64_t l = 0, r = 0;
            int32_t y;
            for (k = 0; k < n; k++) {
                int32_t w = pic_osc_saw((uint32_t)((ph * mul[k]) >> 28));
                l += MUL_Q28(w, gl[k]);
                r += MUL_Q28(w, gr[k]);
            }
            if (pass == 0) {
                int64_t m = l < 0 ? -l : l, mr = r < 0 ? -r : r;
                m = mr > m ? mr : m;
                if (m > top)
                    top = (int32_t)(m > 0x7FFFFFFF ? 0x7FFFFFFF : m);
                continue;
            }
            y = cy - (int32_t)((pass == 1 ? r : l) * a / top);
            if (x)
                cv_line_t(PANEL_X0 + x - 1, py[pass - 1], PANEL_X0 + x, y, pass == 1 ? c2 : c, 2);
            py[pass - 1] = y;
        }
}
static void pic_osc(const track_t *t, uint32_t o, uint16_t c)
{
    uint32_t m = (uint32_t)clamp(XV(t, o), 0, LM_N - 1);
    int32_t p1 = clamp(XV(t, o + 6u), 0, 127), p2 = clamp(XV(t, o + 7u), 0, 127), p3 = clamp(XV(t, o + 8u), 0, 127);
    int32_t x, py = 0, cy = graph_ht / 2, a = graph_ht * 4 / 10;
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    if (m == LM_SUPER) {
        pic_super(p1, p2, p3, c, cy, a);
        return;
    }
    for (x = 0; x < PANEL_W; x++) {
        int32_t y = cy - (int32_t)((int64_t)pic_osc_at(m, (uint64_t)x * (0xFFFFFFFFu / (PANEL_W / 2u)), p1, p2) * a / LRRY_FS);
        if (x)
            cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}
static void graph_calm(uint32_t seed)
{
    int32_t x, py = 0, cy = graph_ht / 2, a = graph_ht * 3 / 10;
    cv_oy = 0;
    cv_rect(PANEL_X0, cy + 1, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / PANEL_W);
        int32_t w = sine_i(ph * (2u + seed % 3u) + seed * 0x13579BDFu) * 5 / 8 + sine_i(ph * (5u + seed % 4u) + seed * 0x2468ACEu) / 4 + sine_i(ph * 9u + seed * 0x7654321u) / 10;
        int32_t y = cy + 1 - w * a / 32767;
        if (x)
            cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, grad_col(PANEL_X0 + x), 2);
        py = y;
    }
}
#define MX_LEG_Y 28
#define MX_Y0 56
#define MX_PITCH 40
#define MX_H 38
#define MX_SPLIT 134
static void graph_mod_new(const track_t *t)
{
    uint32_t base = mod_page_base(cur_page()), k, band;
    for (band = 0; band < 2u; band++) {
        const int32_t y0 = band ? MX_SPLIT : MX_LEG_Y;
        cv_begin(240, band ? 218u - MX_SPLIT : MX_SPLIT - MX_LEG_Y, T_BG);
        cv_oy = -y0;
        if (!band) {
            static const char *const LG[4] = {"SLOT", "SOURCE", "DESTINATION", "AMOUNT"};
            for (k = 0; k < 4u; k++) {
                char d[2] = {(char)('1' + k), 0};
                int32_t lx = k & 1u ? 124 : 9, ly = MX_LEG_Y + (int32_t)(k >> 1) * 14;
                cv_rrect(lx, ly, 11, 11, 5, T_TEXT, T_BG);
                cv_text_in(lx, ly + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, d, T_BG, T_TEXT);
                cv_text(lx + 15, UT_TY(S, ly + 10), &AF_S, LG[k], T_TEXT);
            }
        }
        for (k = 0; k < 4u; k++) {
            const int32_t y = MX_Y0 + (int32_t)k * MX_PITCH;
            const int16_t p[3] = {t->p[MSLOT_ID(base + k)], t->p[MSLOT_DST(base + k)], (int16_t)morph_view(MSLOT_AMT(base + k))};
            int32_t sel = base + k == mod_ui_slot, on = p[0] && p[1] && p[2] && !mod_dst_why(t, p[1]);
            uint16_t bg = sel ? T_THEME : T_BG, big = sel ? T_INK : on ? T_TEXT : T_DIM, sm = sel ? T_INK : T_MID, amc = sel ? T_INK : on ? T_THEME : T_DIM;
            char b[PV_LEN], sn[24], dn[40], line[32], num[4], am[16];
            const char *unit, *more = 0, *grp;
            int32_t x, aw, room;
            if (y + MX_H <= y0 || y >= y0 + (int32_t)cv_h)
                continue;
            fmt_int(num, (int32_t)(base + k) + 1);
            if (sel) CV_HL(3, y, 234, MX_H);
            cv_rrect(3, y, 234, MX_H, 4, bg, T_BG);
            one_line(sn, sizeof sn, msrc_shown(p[0]));
            one_line(dn, sizeof dn, mod_dst_name(t, p[1]));
            mod_dst_line(t, p[1], line, &more);
            grp = mod_dst_why(t, p[1]) ? mod_dst_why(t, p[1]) : MDST_GRPNAME[p[1] >= 0 && p[1] < MD_N ? MDST_GRP[p[1]] : 0];
            {
                uint32_t gi = p[1] >= 0 && p[1] < MD_N ? MDST_GRP[p[1]] : 0u, gl = str_len(MDST_GRPNAME[gi]);
                if (MDST_GRP_STRIP[gi] && grp == MDST_GRPNAME[gi] && !memcmp(dn, MDST_GRPNAME[gi], gl) && dn[gl] == ' ')
                    str_cpy(dn, dn + gl + 1u, sizeof dn);
            }
            param_format(&TP[P_M1AMT], p[2], b, &unit);
            str_cpy(am, b, sizeof am);
            aw = text_w(&AF_L, am) + (unit[0] ? text_w(&AF_M, unit) + UT_A_UNIT_GAP : 0);
            if (num[1])
                cv_text_on(12, y + HALF_UP(MX_H - AF_T_CAP_H) - AF_T_CAP_Y, &AF_T, num, sel ? T_INK : T_THEME, bg);
            else
                cv_text_on(12, y + HALF_UP(MX_H - AF_L_CAP_H) - AF_L_CAP_Y, &AF_L, num, sel ? T_INK : T_THEME, bg);
            cv_text_on(34, y, &AF_S, sn, sm, bg);
            if (grp[0])
                cv_text_on(34 + text_w(&AF_S, sn) + 12, y, &AF_S, grp, sm, bg);
            x = 232 - aw;
            cv_text_on(x, y + 12, &AF_L, am, amc, bg);
            if (unit[0])
                cv_text_on(x + text_w(&AF_L, am) + UT_A_UNIT_GAP, UT_TY(M, y + 12 + AF_L_CAP_Y + AF_L_CAP_H - 1), &AF_M, unit, sel ? T_INK : on ? T_TEXT : T_DIM, bg);
            room = x - 6 - 34;
            if (text_w(&AF_L, dn) <= room)
                cv_text_on(34, y + 12, &AF_L, dn, big, bg);
            else if (text_w(&AF_T, dn) <= room)
                cv_text_on(34, y + 20, &AF_T, dn, big, bg);
            else
                cv_free_text(34, y + 20, &AF_T, dn, big, bg, room);
            (void)more;
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
}

static uint32_t steps_hash(const track_t *t)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < NSTEP; i++) {
        const step_t *st = &seq_steps(t)[i];
        h = (h ^ (st->note[0] + st->n * 128u + st->time * 1024u + st->flags * 4096u + st->note[1] * 65536u)) *
            16777619u;
        h = (h ^ ((uint32_t)st->note[2] << 16 | (uint32_t)st->note[3] << 24)) * 16777619u;
    }
    return h;
}

static uint32_t str_hash(uint32_t h, const char *s)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

static int page_parts(char *nm, char *ct)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint32_t i, n = 0, k = 0;
    int roll = 0;
    const char *pt = 0;
    ct[0] = 0;
    for (i = 0; i < NPAGES && pg->scope != SC_TEST; i++)
        if (PAGES[i].fam == pg->fam && page_visible(i)) {
            n++;
            if (i == ui.page)
                k = n;
        }
    str_cpy(nm, title_shown(pt ? pt : pg->title), 28);    
    if (!pt && pg->scope == SC_TRACK) {
        uint32_t L = str_len(pg->title), m = 0, j;
        if (L > 4u && pg->title[L - 4u] == ' ' && pg->title[L - 2u] == '/') {
            for (i = 0; i < NPAGES; i++)
                if (PAGES[i].fam == pg->fam && page_visible(i) && str_len(PAGES[i].title) == L) {
                    for (j = 0; j < L - 4u && PAGES[i].title[j] == pg->title[j]; j++)
                        ;
                    m += j == L - 4u;
                }
            L = str_len(nm);
            if (m == 1u && L > 4u && nm[L - 4u] == ' ' && nm[L - 2u] == '/')
                nm[L - 4u] = 0;
        }
    }
    if (pg->scope == SC_SCALE)
        str_cpy(nm, "GLOBAL SCALE", 16);
    if (n > 1) {
        fmt_int(ct, (int32_t)k);
        str_cpy(ct + str_len(ct), "/", 4);
        fmt_int(ct + str_len(ct), (int32_t)n);
    }
    if (pg->graph == GR_ROLL) {
        str_cpy(nm, N_NOTE[(uint32_t)root_of(t) % 12u], 4);
        str_cpy(nm + str_len(nm), " ", 4);
        one_line(nm + str_len(nm), 25u, val_shown(&SCALE_D, N_SCALE[clamp(scale_of(t), 0, (int32_t)(sizeof N_SCALE / sizeof N_SCALE[0]) - 1)]));
        roll = 1;
    }
    return roll;
}
static void page_title(char *ti)
{
    char nm[28], ct[8];
    int roll = page_parts(nm, ct);
    str_cpy(ti, nm, 28);
    if (ct[0] && !roll) {
        str_cpy(ti + str_len(ti), " ", 4);
        str_cpy(ti + str_len(ti), ct, 8);
    }
}
#define GF_N 56u
#define GF_STEP 74307u
#define GF_F0 (20u << 8)
static int32_t gr_lg64(uint64_t a)
{
    int32_t sh = 0;
    while (a >> 32) {
        a >>= 1;
        sh += 256;
    }
    return q8_log2((uint32_t)a | 1u) + sh;
}
static int32_t gr_db10(int32_t lgn, int32_t lgd) { return ((lgn - lgd) * 7706) >> 16; }
static int32_t gf_x(uint32_t f_q8)
{
    int32_t x = (q8_log2(f_q8 | 1u) - q8_log2(GF_F0)) * (int32_t)(4u * (GF_N - 1u)) / 2551;
    return clamp(x, 0, (int32_t)(4u * (GF_N - 1u)));
}

static int32_t svf_db10(uint32_t f_q8, uint32_t fc, int32_t wl, int32_t wb, int32_t wh, int32_t k, int32_t kb)
{
    uint64_t r = ((uint64_t)f_q8 << 8) / (fc ? fc : 1u), u;
    int64_t u2, A, B, Dr, Di, W_l = (int64_t)wl << 6, W_b = (int64_t)wb << 6, W_h = (int64_t)wh << 6, K = (int64_t)k << 4, KB = (int64_t)kb << 4;
    u = r <= 65536u ? r : ((uint64_t)1 << 32) / (r ? r : 1u);
    u2 = (int64_t)((u * u) >> 16);
    A = r <= 65536u ? W_l - ((W_h * u2) >> 16) : ((W_l * u2) >> 16) - W_h;
    B = (((W_b * KB) >> 16) * (int64_t)u) >> 16;
    Dr = r <= 65536u ? 65536 - u2 : u2 - 65536;
    Di = (K * (int64_t)u) >> 16;
    return gr_db10(gr_lg64((uint64_t)(A * A + B * B) + 1u), gr_lg64((uint64_t)(Dr * Dr + Di * Di) + 1u));
}
static uint32_t gf_cut_hz(int32_t idx_q8)
{
    int32_t i = clamp(idx_q8, 0, 127 << 8) >> 8, fr = idx_q8 & 255;
    return CUTOFF_HZ[i] + (i < 127 ? (uint32_t)(((int32_t)(CUTOFF_HZ[i + 1] - CUTOFF_HZ[i]) * fr) >> 8) : 0u);
}
static void graph_twin(const track_t *t, uint16_t c, uint32_t kind);
static void graph_filt(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int s24 = 0, flat = 0;
    {
        uint32_t id0 = pg->id[0], kind = id0 == P_TWTYPE ? 1u : id0 == XW_BASE + X_TW_KTRK ? 2u : id0 == XW_BASE + X_ROUTE ? 3u : (id0 == P_MF_CUTOFF || id0 == P_KTRK) && twin_on(t) ? 4u : 0u;
        if (kind) {
            graph_twin(t, c, kind);
            return;
        }
    }
    int32_t wl, wb, wh, k1, k2 = 0, kb, z = 30, px = 0, py = 0;
    uint32_t fc, i, f = GF_F0;
    {
        int32_t md = clamp(t->p[P_MF_MODE], 0, UF_HP), res = clamp(t->p[P_MF_RES], 0, 127), cut = clamp(t->p[P_MF_CUTOFF], 0, UF_STEPS);
        wb = md <= 64 ? md << 4 : ((UF_HP - md) * 65) >> 2, wl = md < 64 ? 1024 - wb : 0, wh = md > 64 ? 1024 - wb : 0;
        s24 = t->p[P_MF_SLOPE] == 2;
        k1 = s24 ? UF_K24A : UF_K(res);
        k2 = UF_K24B(res);
        kb = -1;
        fc = gf_cut_hz(40 + 396 * cut);
        flat = cut >= UF_STEPS && md <= 0;
    }
    cv_rect(PANEL_X0, z, PANEL_W, 1, T_RAISE);
    if (!flat)
        cv_rect(PANEL_X0 + gf_x(fc << 8), 4, 1, 92, T_RAISE);
    for (i = 0; i < GF_N; i++, f = (uint32_t)(((uint64_t)f * GF_STEP) >> 16)) {
        int32_t db = 0, x = PANEL_X0 + 4 * (int32_t)i, y;
        if (!flat) {
            db = svf_db10(f, fc, wl, wb, wh, k1, kb < 0 ? k1 : kb);
            if (s24)
                db += svf_db10(f, fc, wl, wb, wh, k2, k2);
        }
        y = z - clamp(db, -420, 180) * 3 / 20;
        if (i)
            cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }
}

static void graph_twin(const track_t *t, uint16_t c, uint32_t kind)
{
    const int on = twin_on(t), comb = t->p[P_TWTYPE] == TT_COMB, link = XV(t, X_LINK) != 0;
    const int bright = kind == 3u ? 2 : (kind == 1u || kind == 2u) && on ? 1 : 0;
    int32_t cut1 = clamp(t->p[P_MF_CUTOFF], 0, UF_STEPS), cut2 = link ? clamp(cut1 * 256 + TW_OFF_Q8(clamp(t->p[P_TW_CUTOFF], -TW_OFF_MAX, TW_OFF_MAX)), 0, UF_STEPS * 256) : clamp(t->p[P_TW_CUTOFF], 0, UF_STEPS) * 256;
    int32_t flat1 = cut1 >= UF_STEPS && clamp(t->p[P_MF_MODE], 0, UF_HP) <= 0, x1 = PANEL_X0 + gf_x(gf_cut_hz(40 + 396 * cut1) << 8), x2 = PANEL_X0 + gf_x(gf_cut_hz(40 + ((396 * cut2) >> 8)) << 8);
    char cap[40];
    uint32_t pass;
    const int32_t zc = kind == 3u ? 10 : 20, zs = kind == 3u ? 1 : 2;
    if (kind != 3u)
        cv_rect(PANEL_X0, zc, PANEL_W, 1, T_RAISE);
    if (kind != 3u) {
        if (!flat1)
            cv_rect(x1, 4, 1, 58, bright == 0 ? T_MID : T_RAISE);
        if (on && !comb)
            cv_rect(x2, 4, 1, 58, bright == 1 ? T_MID : T_RAISE);
        if (on && !flat1 && !comb) {
            const int32_t w1 = text_w(&AF_S, "MULTI"), w2 = text_w(&AF_S, "TWIN");
            int32_t a1 = x2 < x1 ? x1 + 3 : x1 - 2 - w1, a2 = x2 < x1 ? x2 - 2 - w2 : x2 + 3;
            if (a1 < PANEL_X0)
                a1 = x1 + 3;
            else if (a1 + w1 > PANEL_X0 + PANEL_W)
                a1 = x1 - 2 - w1;
            if (a2 < PANEL_X0)
                a2 = x2 + 3;
            else if (a2 + w2 > PANEL_X0 + PANEL_W)
                a2 = x2 - 2 - w2;
            cv_text_on(a1, 2, &AF_S, "MULTI", bright == 0 ? T_TEXT : T_MID, T_BG);
            cv_text_on(a2, a2 < a1 + w1 + 2 && a2 + w2 + 2 > a1 ? 14 : 2, &AF_S, "TWIN", bright == 1 ? T_TEXT : T_MID, T_BG);
        }
    }
    for (pass = kind == 3u ? 2u : 0u; pass < 2u; pass++) {
        uint32_t w;
        for (w = 0; w < 3u; w++) {
            int dim = (int)w != bright;
            uint32_t i, f = GF_F0;
            int32_t px = 0, py = 0;
            if ((pass == 0u) != dim)
                continue;
            if (kind != 3u && (w == 2u || (w != (uint32_t)bright && !on)))
                continue;
            for (i = 0; i < GF_N; i++, f = (uint32_t)(((uint64_t)f * GF_STEP) >> 16)) {
                int32_t db = twin_graph_db(t, (int)w, f >> 8) * 10 / 16, x = PANEL_X0 + 4 * (int32_t)i, y = zc - clamp(db, grid_on && kind != 3u ? -360 : -420, 180) * zs / 20;
                if (i)
                    cv_line_t(px, py, x, y, dim ? T_DIM : c, dim ? 1 : 2);
                px = x;
                py = y;
            }
        }
    }
    cap[0] = 0;
    if (kind == 3u) {
        static const struct { uint8_t n, in[4], st[4][2], post[3]; } LG[9] = {
            {2, {0, 1}, {{3, 1}, {4, 2}}, {0}},
            {2, {0, 1}, {{3, 1}, {0}}, {2, 4}},
            {2, {0, 1}, {{3, 1}, {2, 4}}, {0}},
            {2, {0, 1}, {{1, 3}, {2, 4}}, {0}},
            {2, {0, 1}, {{1}, {2}}, {3, 4}},
            {2, {0, 1}, {{1}, {0}}, {2, 3, 4}},
            {2, {0, 2}, {{1}, {3, 2}}, {4}},
            {3, {0, 1, 2}, {{3}, {4}, {1}}, {2}},
            {2, {2, 2}, {{3, 1}, {4, 2}}, {0}},
        };
        static const char *const W[5] = {"", "MULTI", "TWIN", "DIRT A", "DIRT B"}, *const IN[3] = {"A", "B", "A+B"};
        const uint32_t ly = (uint32_t)clamp(XV(t, X_ROUTE), 0, 8), nl = LG[ly].n;
        const uint16_t ac = T_DIM, lcol = T_MID;
        const int32_t h = 5, pitch = 12, y0 = 4 + (60 - pitch * (int32_t)nl) / 2, x0 = grid_on ? UT_GR_NOTE_X : PANEL_X0 + 2;
        const int32_t xs = x0 + text_w(&AF_S, nl > 2u || LG[ly].in[1] == 2u ? "A+B" : "A") + 4;
        int32_t xe[4], xm = 0, y, x;
        uint32_t l, j;
        uint16_t on4[5];
        on4[0] = T_DIM; on4[1] = T_TEXT; on4[2] = on ? T_TEXT : T_DIM;
        on4[3] = XV(t, X_DATYPE) ? T_TEXT : T_DIM; on4[4] = XV(t, X_DBTYPE) ? T_TEXT : T_DIM;
        for (l = 0; l < nl; l++) {
            y = y0 + pitch * (int32_t)l;
            cv_text_on(x0, y, &AF_S, IN[LG[ly].in[l]], T_MID, T_BG);
            x = xs;
            for (j = 0; j < 2u && LG[ly].st[l][j]; j++) {
                if (j)
                    x = cv_text_on(x, y, &AF_S, ">", ac, T_BG) + 2;
                x = cv_text_on(x, y, &AF_S, W[LG[ly].st[l][j]], on4[LG[ly].st[l][j]], T_BG) + 2;
            }
            xe[l] = x;
            if (x > xm)
                xm = x;
        }
        xm += 3;
        for (l = 0; l < nl; l++) {
            y = y0 + pitch * (int32_t)l + h;
            cv_rect(xe[l], y, xm - xe[l], 1, lcol);
        }
        cv_rect(xm, y0 + h, 1, pitch * ((int32_t)nl - 1) + 1, lcol);
        y = y0 + pitch * ((int32_t)nl - 1) / 2;
        cv_rect(xm, y + h, 4, 1, lcol);
        x = xm + 6;
        for (j = 0; j < 3u && LG[ly].post[j]; j++) {
            x = cv_text_on(x, y, &AF_S, W[LG[ly].post[j]], on4[LG[ly].post[j]], T_BG) + 2;
            x = cv_text_on(x, y, &AF_S, ">", ac, T_BG) + 2;
        }
        cv_text_on(x, y, &AF_S, "AMP", T_MID, T_BG);
    } else if (kind == 4u) {
        if (link && !comb)
            str_cpy(cap, "TWIN FOLLOWS MULTI", sizeof cap);
    } else if (!on) {
        str_cpy(cap, "TWIN FILTER OFF", sizeof cap);
    } else if (kind == 1u) {
        str_cpy(cap, comb ? "Shown at C3" : link ? "TWIN = MULTI + OFFSET" : "TWIN FILTER on its own", sizeof cap);
    } else {
        str_cpy(cap, link && !comb ? "Added to what MULTI sends" : "TWIN FILTER ONLY", sizeof cap);
    }
    if (cap[0])
        graph_cap(cap, T_MID);
}

static int32_t sub_wave(uint32_t wave, uint32_t ph)
{
    int32_t x = (int32_t)(ph >> 17);
    switch (wave & 3u) {
    case 0:
        return sine_i(ph);
    case 1:
        return clamp(x < 8192 ? 4 * x : x < 24576 ? 65536 - 4 * x : 4 * x - 131072, -32767, 32767);
    case 2:
        return x < 16384 ? 32767 : -32767;
    default:
        return x < 8192 ? 32767 : -32767;
    }
}
static void graph_sub(const track_t *t, uint16_t c)
{
    int32_t cy = graph_ht / 2, lv = clamp(XV(t, X_SUBLVL), 0, 127), h = 0  , oct = clamp(XV(t, X_SUBOCT), 0, 2), amp = lv ? 4 + lv * 36 / 127 : 14;
    uint32_t wave = (uint32_t)XV(t, X_SUBWAVE), cyc = 1u << (uint32_t)oct, i, k;
    int32_t a1 = lv ? amp * (h < 64 ? h : 64) / 128 : 0, a2 = lv && h > 64 ? amp * (h - 64) / 126 : 0, px[3] = {0, 0, 0}, py[3] = {0, 0, 0};
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (i = 0; i <= 110u; i++) {
        int32_t x = PANEL_X0 + 2 * (int32_t)i, y[3], sum;
        uint32_t ph = (uint32_t)(((uint64_t)i * cyc << 32) / 110u);
        y[0] = sub_wave(wave, ph) * amp / 32767;
        y[1] = a1 ? sub_wave(wave, ph * 2u) * a1 / 32767 : 0;
        y[2] = a2 ? sub_wave(wave, ph * 4u) * a2 / 32767 : 0;
        sum = y[0] + y[1] + y[2];
        if (i) {
            if (a1)
                cv_line_t(px[1], py[1], x, cy - y[1], T_DIM, 1);
            if (a2)
                cv_line_t(px[2], py[2], x, cy - y[2], T_DIM, 1);
            cv_line_t(px[0], py[0], x, cy - clamp(sum, -46, 46), lv ? c : T_DIM, 2);
        }
        for (k = 0; k < 3u; k++) {
            px[k] = x;
            py[k] = cy - (k == 0u ? clamp(sum, -46, 46) : y[k]);
        }
    }
    if (!lv)
        graph_cap("SUB OFF: LEVEL ON GLO", T_MID);
}

static void graph_cycle(const track_t *t, uint16_t c)
{
    const int big = cur_page()->id[0] == XW_BASE + X_CYCURVE;
    int32_t top = 8, base = 92, cv = clamp(XV(t, X_CYCURVE), -64, 63) * 512, w = PANEL_W - 4, n = big || XV(t, X_CYMODE) ? 1 : 3, x0 = PANEL_X0 + 2, px = 0, py = 0, cw, rw, fw, i;
    uint32_t pass;
    uint64_t dr, df;
    uint32_t r = (uint32_t)XV(t, X_CYRISE) & 127u, f = (uint32_t)XV(t, X_CYFALL) & 127u;
    if (XV(t, X_CYSYNC)) {
        dr = (uint64_t)ESYNC_UNITS[esync_idx((int32_t)r)] + 2u;
        df = (uint64_t)ESYNC_UNITS[esync_idx((int32_t)f)] + 2u;
    } else {
        dr = (uint64_t)((1ull << 40) / (ENV_LIN[r] ? ENV_LIN[r] : 1u));
        df = (uint64_t)((1ull << 40) / (ENV_LIN[f] ? ENV_LIN[f] : 1u));
    }
    cw = XV(t, X_CYMODE) && !big ? w * 2 / 3 : w / n;
    rw = big ? cw / 2 : (int32_t)((uint64_t)cw * dr / (dr + df));
    rw = clamp(rw, 3, cw - 3);
    fw = cw - rw;
    cv_rect(PANEL_X0, base, PANEL_W, 1, T_RAISE);
    for (pass = 0; pass < (big && cv ? 2u : 1u); pass++) {
        int32_t cc = pass == 0u && big && cv ? 0 : cv, k;
        for (k = 0; k < (n); k++) {
            int32_t xs = x0 + k * cw;
            for (i = 0; i <= cw; i++) {
                int32_t y01, x, y;
                if (i <= rw) {
                    int32_t u = i * 32768 / rw;
                    y01 = u + ((cc * ((u * u >> 15) - u)) >> 15);
                } else {
                    int32_t u = (i - rw) * 32768 / fw;
                    y01 = 32768 - (u + ((cc * ((u * u >> 15) - u)) >> 15));
                }
                x = xs + i;
                y = base - clamp(y01, 0, 32768) * (base - top) / 32768;
                if (i || k)
                    cv_line_t(px, py, x, y, pass == 0u && big && cv ? T_DIM : c, pass == 0u && big && cv ? 1 : 2);
                px = x;
                py = y;
            }
        }
        if (XV(t, X_CYMODE) && !big)
            cv_line_t(px, py, PANEL_X0 + PANEL_W - 2, base, c, 2);
    }
}

static void graph_mstg(uint16_t c)
{
    int32_t cy = 30, base = 12, wd = clamp(song.ms[0], 0, 200), xb = 0, x, i, w, pw = -1, px = 0;
    uint32_t bm = (uint32_t)song.bm, f = GF_F0;
    if (bm >= 1u && bm <= BM_N)
        xb = PANEL_X0 + gf_x((uint32_t)BM_HZ[bm - 1u] << 8);
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (i = 0; i < (int32_t)GF_N; i++, f = (uint32_t)(((uint64_t)f * GF_STEP) >> 16)) {
        x = PANEL_X0 + 4 * i;
        w = x < xb ? 0 : wd <= 100 || f >= (125u << 8) ? base * wd / 100 : base;
        if (i && pw >= 0) {
            cv_line_t(px, cy - pw, x, cy - w, c, 2);
            cv_line_t(px, cy + pw, x, cy + w, c, 2);
        }
        px = x;
        pw = w;
    }
    if (xb) {
        cv_rect(xb, cy - 27, 1, 54, T_RAISE);
        if (xb - PANEL_X0 >= text_w(&AF_S, "MONO") + 4)
            graph_cap_at(PANEL_X0 + 2, "MONO", T_MID, 0);
    }
    if (PANEL_X0 + PANEL_W - (xb > PANEL_X0 ? xb : PANEL_X0) >= text_w(&AF_S, "STEREO") + 8)
        graph_cap_at(PANEL_X0 + PANEL_W - 2 - text_w(&AF_S, "STEREO"), "STEREO", T_MID, 0);
}

#define ARP_TOP (UT_A_GR_Y + 10)
#define ARP_BOT (UT_A_GR_Y + 88)
static int arp_drawn(const track_t *t) { uint32_t m = (uint32_t)t->p[P_AMODE]; return m != AM_OFF && m != AM_SEQ && m < 16u; }
static uint32_t arp_view_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t i, n, o, len = 0;
    if (t->nheld)
        return arp_list(t, list, cnt);
    n = 3u;
    for (o = 0; o < (uint32_t)clamp(t->p[P_AOCT], 1, 4); o++)
        for (i = 0; i < n; i++)
            list[len++] = 60u + (uint32_t)(i == 0u ? 0 : i == 1u ? 4 : 7) + 12u * o;
    *cnt = n;
    if (t->p[P_AMODE] == AM_REPEAT)
        list[0] = 67u, len = 1u;
    return len;
}
static uint32_t arp_view_sig(const track_t *t)
{
    uint32_t h = t->nheld * 977u, i;
    for (i = 0; i < t->nheld && i < 16u; i++)
        h = (h ^ t->held[i]) * 16777619u;
    return h;
}
static uint32_t arp_view_pick(uint32_t m, uint32_t i, uint32_t len, uint32_t *walk)
{
    uint32_t cyc = len > 1u ? 2u * len - 2u : 1u, k = i % cyc, h = (i * 2654435761u) >> 16, w = *walk;
    switch (m) {
    case AM_DN: return len - 1u - i % len;
    case AM_UPDN: return k < len ? k : cyc - k;
    case AM_DNUP: return k < len ? len - 1u - k : k - (len - 1u);
    case AM_RND: return h % len;
    case AM_CONV:
    case AM_DIVG:
        k = i % len;
        if (m == AM_DIVG)
            k = len - 1u - k;
        return (k & 1u) ? len - 1u - k / 2u : k / 2u;
    case AM_PINKY: return len < 2u ? 0u : (k & 1u) ? len - 1u : k / 2u;
    case AM_THUMB: return len < 2u ? 0u : (k & 1u) ? 1u + k / 2u : 0u;
    case AM_WALK:
        if (i == 1u)
            w = 0;
        else if (w >= len)
            w = len - 1u;
        else if (len > 1u)
            w = !w ? 1u : w == len - 1u ? w - 1u : (h >> 7) & 1u ? w + 1u : w - 1u;
        *walk = w;
        return w;
    default: return i % len;
    }
}
static void graph_arp(const track_t *t, uint16_t c)
{
    uint32_t list[66], cnt = 0, len = arp_view_list(t, list, &cnt), m = (uint32_t)t->p[P_AMODE], i, j, walk = 0, lo = 127, hi = 0;
    int32_t gw = 2 + clamp(t->p[P_AGATE], 1, 127) * 8 / 127, sw = clamp(song.g[G_SWING] - 50, 0, 25) * 6 / 25, rows, rh;
    uint16_t dc = t->p[P_APROB] < 127 ? T_MID : c;
    uint8_t nt[16][4], nn[16];
    if (!len)
        return;
    if (m == AM_UP8 && len < 64u)
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * t->p[P_AOCT], 0, 127);
    for (i = 0; i < 16u; i++) {
        nn[i] = 0;
        if (m == AM_CHORD) {
            uint32_t o = (i + 1u) % (uint32_t)clamp(t->p[P_AOCT], 1, 4);
            for (j = 0; j < cnt && j < 4u; j++)
                nt[i][nn[i]++] = (uint8_t)clamp((int32_t)list[j] + 12 * (int32_t)o, 0, 127);
        } else {
            nt[i][nn[i]++] = (uint8_t)list[arp_view_pick(m, i + 1u, len, &walk) % len];
        }
        for (j = 0; j < nn[i]; j++) {
            lo = nt[i][j] < lo ? nt[i][j] : lo;
            hi = nt[i][j] > hi ? nt[i][j] : hi;
        }
    }
    rows = (int32_t)(hi - lo) + 1;
    rh = rows <= 1 ? 4 : clamp(72 / rows, 2, 8);
    for (i = 0; i < 16u; i++) {
        int32_t x = bar_x(i) + ((i & 1u) ? sw : 0);
        for (j = 0; j < nn[i]; j++) {
            int32_t y = ARP_BOT - ((int32_t)nt[i][j] - (int32_t)lo) * rh - (rows <= 1 ? 36 : (ARP_BOT - ARP_TOP - rows * rh) / 2);
            cv_rrect(x, y - 2, gw, rh < 4 ? 3 : rh - 1, 1, dc, T_BG);
        }
    }
}

static uint32_t mv_tick(void);
static uint32_t vals_hash(const track_t *t)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < P_COUNT; i++)
        h = (h ^ (uint32_t)(uint16_t)t->p[i]) * 16777619u;
    for (i = 0; i < NX; i++)
        h = (h ^ (uint32_t)(uint16_t)XV(t, i)) * 16777619u;
    for (i = 0; i < G_COUNT; i++)
        h = (h ^ (uint32_t)(uint16_t)song.g[i]) * 16777619u;
    return h;
}
static uint32_t graph_signature(void)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint32_t h = 2166136261u, i;
    if (off_module(pg))
        return (h ^ off_module(pg)) * 16777619u + grid_on;
    h ^= (uint32_t)pg->graph * 131u + ui.page * 1291u;
    if (pg->graph == GR_NONE || pg->graph == GR_TEMPO || (pg->graph == GR_ARP && !arp_drawn(t) && !AREA_PIC)) h ^= ui.frame / 2u;
    if (pg->graph == GR_MSTG)
        h = (h ^ ((uint32_t)song.bm * 977u + (uint32_t)song.ms[0] * 7919u)) * 16777619u;
    if (pg->graph == GR_ARP)
        h = (h ^ arp_view_sig(t)) * 16777619u;
    for (i = 0; i < P_COUNT; i++)
        h = (h ^ (uint32_t)t->p[i]) * 16777619u;
    if (pg->graph == GR_OSC)
        h = (h ^ (ui.hot_t && ui.hot_col == 0u ? 0x51ED27u : 0u)) * 16777619u;
    if (pg->graph == GR_CHORD)
        h = (h ^ (uint32_t)song.octave * 2246822519u) * 16777619u;
    if (pg->graph == GR_FILT || pg->graph == GR_SUB || pg->graph == GR_CYCLE || pg->graph == GR_ADSR || pg->graph == GR_LFO || pg->graph == GR_OSC)
        for (i = 0; i < NX; i++)
            h = (h ^ (uint32_t)XV(t, i)) * 16777619u;
    h = (h ^ ((uint32_t)scale_g | (uint32_t)root_g << 4 | (uint32_t)offscale_g << 8)) * 16777619u;
    h ^= (uint32_t)TSEL->preset * 7u + TSEL->user * 257u + up_gen * 7919u + list_mode() * 15485863u +
         ui.ppick * 1299709u;
    if (pg->graph == GR_CHORD) {
        h = (h ^ (chord_last.root + 131u * chord_last.mask)) * 16777619u;
        for (i = 0; i < CHORD_MAX; i++)
            h = (h ^ chord_last.note[i]) * 16777619u;
        {
            uint32_t set[4];
            (void)chord_sounding(set);
            for (i = 0; i < 4u; i++)
                h = (h ^ set[i]) * 16777619u;
        }
    }
    if (pg->graph == GR_MOD) {
        uint32_t mb = mod_page_base(pg), mk;
        h ^= (mod_ui_slot + 1u) * 40503u;
        for (mk = 0; mk < 4u; mk++)
            h = (h ^ (uint32_t)(morph_view(MSLOT_AMT(mb + mk)) + 128)) * 16777619u;
    }
    if (pg->scope == SC_MIDI)
        h = (h ^ (((uint32_t)midi_pch | (uint32_t)(song.g[G_ROUTE] == 1) << 8 |
                  (uint32_t)ui.ml.on << 11 | (uint32_t)ui.ml.pick << 12 | ml_count() << 13 | (uint32_t)ui.ml.id << 19) * 0x9E3779B1u)) * 16777619u;
    if (pg->graph == GR_FXSUM)
        h = (h ^ ((uint32_t)(TSEL->p[P_CHOR] <= 0) | (uint32_t)(TSEL->p[P_DLY] <= 0) << 1 | (uint32_t)(TSEL->p[P_REV] <= 0) << 2 | 8u | (uint32_t)(mods_off & MODS_SENDS) << 4 |
                  dly_mode_ui() << 8) * 2654435761u) * 16777619u;
    if (pg->graph == GR_MODS)
        h = (h ^ (ui.hot_t ? ui.hot_col + 1u : 0u) * 2654435761u) * 16777619u;
    if (pg->graph == GR_FXSUM)
        h = (h ^ ((uint32_t)(uint8_t)song.g[G_DTIME] | (uint32_t)(uint8_t)song.g[G_RTYPE] << 8 | (uint32_t)(uint8_t)song.g[G_RSIZE] << 16 | 0x01000000u) * 40503u) * 16777619u;
    h = (h ^ (clock_state() + 1u + clock_src() * 4u) * 3266489917u) * 16777619u;
    if (pg->graph == GR_TEMPO)
        h = (h ^ (tempo_tapping() + 1u + (uint32_t)song.g[G_BPM] * 7u) * 2246822519u) * 16777619u;
#if LRRY_TEST_MODE
    if (pg->graph == GR_TEST)
        h = (h ^ test_sig()) * 16777619u;
#endif
    h = (h ^ (mods_get() + 1u + mods_keep_get() * 64u) * 0x85EBCA6Bu) * 16777619u;
    if (pg->scope == SC_MORPH) {
        h = (h ^ (morph_fader_of() | morph_amount_of() << 8 | (uint32_t)morph.target << 16 | (uint32_t)morph.cfg << 20)) * 16777619u;
        h = (h ^ ((uint32_t)(uint8_t)lrry_sweep + 0x9E37u)) * 16777619u;
        if (pg->graph == GR_MORPH || pg->graph == GR_MACRO)
            h = (h ^ (mv_tick() + 1u) * 2654435761u) * 16777619u;
    }
    if (pg->graph == GR_TOOLS)
        h = (h ^ (up_count() != 0u) * 0x27D4EB2Fu) * 16777619u;
    if (pg->graph == GR_EVENTS)
        h = (h ^ ev_sig()) * 16777619u;
    if (pg->graph == GR_ROLL) {
        uint32_t ph = song.playing ? t->seq_idx : 0xFFFFu;
        if (ph / 16u != ui.bank)
            ph = 0xFFFFu;
        h ^= steps_hash(t) + ph * 31u + ui.cursor * 7919u + ui.bank * 613u;
        {
            uint64_t lk = motion_lock_steps();
            h = (h ^ (uint32_t)lk ^ (uint32_t)(lk >> 32) * 2654435761u) * 16777619u;
        }
        {
            pr_follow(t);
            h = (h ^ (proll.lo + 1u)) * 16777619u;
            h = (h ^ pr_held()) * 16777619u;
        }
    }
    return h;
}
#define LIST_T3 (grid_on == 5 || grid_on == 15)
#define LIST_Y(k) ((grid_on == 5 || grid_on == 15 ? UT_T2_LIST_Y : 3) + (LIST_T3 ? UT_T3_ROW_PITCH : 17) * (int32_t)(k))
#define LIST_TY CAP_IN(M, 16)
#define LIST_NX 64
static void list_row(int32_t y, int sel, const char *tag, uint16_t tc, const char *name, uint16_t nc, int32_t x1)
{
    if (grid_on == 1 && y + 16 > (int32_t)H_GRAPH)
        return;
    uint16_t bg = sel ? T_THEME : T_BG;
    if (LIST_T3) {
        int32_t ty;
        uint16_t on_part = ux_cr(T_TEXT, T_THEME) >= 300u ? T_TEXT : ux_cr(T_BG, T_THEME) >= ux_cr(T_TEXT, T_THEME) ? T_BG : T_TEXT;
        if (y < 0 || y + UT_T3_ROW_H > (int32_t)cv_h)
            return;
        ty = UT_TY(M, y + UT_T3_TEXT_BASE);
        if (sel)
            { CV_HL(UT_T3_ROW_X, y, UT_T3_ROW_W, UT_T3_ROW_H); cv_rrect(UT_T3_ROW_X, y, UT_T3_ROW_W, UT_T3_ROW_H, UT_T3_ROW_R, T_THEME, T_BG); }
        GFX_HOOK_ALIGN(0, y, 0, y + UT_T3_ROW_H - 1, AL_V, "list row text centred up/down");
        cv_text_on(UT_T3_TAG_X, ty, &AF_M, tag, sel ? on_part : tc, bg);
        if (name[0])
            GFX_HOOK_ALIGN(0, y, 0, y + UT_T3_ROW_H - 1, AL_V, "list row text centred up/down");
        cv_free_text(UT_T3_NAME_X, ty, &AF_M, name, sel ? on_part : nc, bg, x1 - UT_T3_NAME_X);
        return;
    }
    if (sel)
        { CV_HL(6, y, 228, 16); cv_rrect(6, y, 228, 16, 4, T_THEME, T_BG); }
    GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
    cv_text_on(14, y + LIST_TY, &AF_M, tag, sel ? T_INK : tc, bg);
    if (name[0])
        GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
    cv_free_text(LIST_NX, y + LIST_TY, &AF_M, name, sel ? T_INK : nc, bg, x1 - LIST_NX);
}
static void list_star(int32_t y, int sel)
{
    if (LIST_T3) {
        if (y < 0 || y + UT_T3_ROW_H > (int32_t)cv_h)
            return;
        GFX_HOOK_ALIGN(0, y, 0, y + UT_T3_ROW_H - 1, AL_V, "list row star centred up/down");
        cv_icon_in(UT_T3_STAR_X, y + UT_T3_STAR_DY, 0, 12, 12, ICON_X_STAR, sel ? (ux_cr(T_TEXT, T_THEME) >= 300u ? T_TEXT : ux_cr(T_BG, T_THEME) >= ux_cr(T_TEXT, T_THEME) ? T_BG : T_TEXT) : T_THEME, sel ? T_THEME : T_BG);
        return;
    }
    GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row star centred up/down");
    cv_icon_in(214, y, 0, 16, 12, ICON_X_STAR, sel ? T_INK : T_ACCENT, sel ? T_THEME : T_BG);
}
static void note_line(int32_t y, const char *s, uint16_t fg)
{
    uint32_t n;
    int32_t id = kc_tag(s, &n);
    if (id < 0) {
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
        cv_text_in(0, y, 240, &AF_S, s, fg, T_BG);
        return;
    }
    s += n;
    while (*s == ' ')
        s++;
    GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "panel note hint centred");
    cv_text_on(cv_keycap(HALF_UP(240 - kh_ink((uint32_t)id, s)), y + 3, (uint32_t)id, T_KEY, T_KINK, T_BG) + KH_GAP, y,
               &AF_S, s, fg, T_BG);
}
static void panel_note(const char *a, const char *b, const char *c)
{
    GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "panel note centred");
    cv_text_in(0, 30, 240, &AF_M, a, T_TEXT, T_BG);
    if (b) note_line(60, b, T_MID);
    if (c) note_line(82, c, T_DIM);
}
#define PA_GAP 6
static void panel_alert(uint32_t id, const char *a)
{
    int32_t bi[4], bt[4], x, y = CAP_IN(M, (int32_t)H_GRAPH);
    icon_ink(16, id, bi);
    text_ink(&AF_M, a, bt);
    x = HALF_UP(240 - (bi[2] - bi[0] + PA_GAP + bt[2] - bt[0])) - bi[0];
    GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "panel alert centred");
    GFX_HOOK_ALIGN(0, y + AF_M_CAP_Y, 0, y + AF_M_CAP_Y + AF_M_CAP_H, AL_V | AL_PASS, "panel alert icon on its title's line");
    cv_icon_in(x, y + AF_M_CAP_Y, 0, AF_M_CAP_H, 16, id, T_ACCENT, T_BG);
    GFX_HOOK_ALIGN(0, 0, 0, (int32_t)H_GRAPH, AL_V | AL_PASS, "panel alert title in the panel's middle");
    cv_text_on(x + bi[2] + PA_GAP - bt[0], y, &AF_M, a, T_TEXT, T_BG);
}

static void list_row5(uint32_t k, int sel, const char *tag, const char *cat, const char *name, uint16_t nc, int star)
{
    int32_t top = UT_L5_Y0 + UT_L5_PITCH * (int32_t)k, ty = UT_TY(M, top + UT_L5_TEXT_BASE), x1 = star ? UT_L5_STAR_X - 2 : UT_L5_X + UT_L5_W - 2, nx = UT_L5_NAME_X;
    uint16_t bg = sel ? T_THEME : T_BG;
    if (sel)
        { CV_HL(UT_L5_X, top, UT_L5_W, UT_L5_H); cv_rrect(UT_L5_X, top, UT_L5_W, UT_L5_H, UT_T3_ROW_R, T_THEME, T_BG); }
    cv_text_on(UT_L5_TAG_X, ty, &AF_M, tag, sel ? T_INK : T_DIM, bg);
    if (cat) {
        int32_t cx = UT_L5_TAG_X + text_w(&AF_M, "#128") + 2 * text_w(&AF_M, " ");
        cv_text_on(cx, ty, &AF_M, cat, sel ? T_INK : T_DIM, bg);
        nx = cx + text_w(&AF_M, "PLUCK") + 3 * text_w(&AF_M, " ");
    }
    if (name[0])
        cv_free_text(nx, ty, &AF_M, name, sel ? T_INK : nc, bg, x1 - nx);
    if (star)
        cv_icon_in(UT_L5_STAR_X, top + UT_T3_STAR_DY, 0, 12, 12, ICON_X_STAR, sel ? T_TEXT : T_THEME, bg);
}
static void list5_note(const char *a, const char *b)
{
    cv_text_on(UT_L5_TAG_X, UT_TY(M, UT_L5_Y0 + UT_L5_TEXT_BASE), &AF_M, a, T_TEXT, T_BG);
    if (b)
        cv_free_hint(UT_L5_TAG_X, UT_TY(S, UT_L5_Y0 + UT_L5_PITCH + UT_L5_TEXT_BASE), b, T_MID, T_BG, UT_L5_X + UT_L5_W - UT_L5_TAG_X);
}
static uint32_t list5_first(uint32_t cur, uint32_t n)
{
    uint32_t first = cur > UT_L5_ROWS / 2u ? cur - UT_L5_ROWS / 2u : 0u, last = n > UT_L5_ROWS ? n - UT_L5_ROWS : 0u;
    return first > last ? last : first;
}
static void graph_browse(void)
{
    uint32_t total, cur = pl_cursor(&total), c0;
    int32_t row;
    if (AREA_PIC) {
        uint32_t r;
        if (!total) {
            char b[24];
            if (list_mode() == 1u) {
                list5_note("NO FAVORITES", "TYPE ALL to add sounds");
                return;
            }
            str_cpy(b, "NO ", sizeof b);
            str_cpy(b + 3, list_name(list_mode()), sizeof b - 3);
            str_cpy(b + str_len(b), " SOUNDS", sizeof b - str_len(b));
            list5_note(b, "[K2] ANOTHER TYPE");
            return;
        }
        c0 = cur < total ? cur : 0u;
        for (r = 0; r < UT_L5_ROWS; r++) {
            char tag[6], nm[13];
            uint32_t index, k;
            if (!list_mode())
                index = (c0 + total * 4u + r - UT_L5_ROWS / 2u) % total;
            else {
                index = list5_first(cur < total ? cur : 0u, total) + r;
                if (index >= total)
                    continue;
            }
            k = preset_at(index);
            up_slot_label(tag, k);
            sl_name(k, nm);
            list_row5(r, index == cur, tag, CAT_NAME[sl_cat(k)], nm, T_TEXT, list_fav(k));
        }
        return;
    }
    if (!total) {
        char b[24];
        if (list_mode() == 1u) {
            panel_note("NO FAVORITES", "TYPE ALL to add sounds", 0);
            return;
        }
        str_cpy(b, "NO ", sizeof b);
        str_cpy(b + 3, list_name(list_mode()), sizeof b - 3);
        str_cpy(b + str_len(b), " SOUNDS", sizeof b - str_len(b));
        panel_note(b, "[K2] ANOTHER TYPE", 0);
        return;
    }
    c0 = cur < total ? cur : 0u;
    for (row = -3; row <= 3; row++) {
        int32_t y = LIST_Y(row + 3);
        char tag[6], nm[20];
        uint32_t index, k;
        int sel, fav;
        if (!list_mode()) {
            index = (c0 + total * 4u + (uint32_t)(row + 3) - 3u) % total;
        } else {
            uint32_t first = cur < total && cur > 3u ? cur - 3u : 0u, last = total > 7u ? total - 7u : 0u;
            if (first > last)
                first = last;
            index = first + (uint32_t)(row + 3);
            if (index >= total)
                continue;
        }
        sel = index == cur;
        k = preset_at(index);
        up_slot_label(tag, k);
        str_cpy(nm, CAT_NAME[sl_cat(k)], sizeof nm);
        str_cpy(nm + str_len(nm), " ", sizeof nm - str_len(nm));
        sl_name(k, nm + str_len(nm));
        fav = list_fav(k);
        list_row(y, sel, tag, T_DIM, nm, T_TEXT, fav ? 212 : 232);
        if (fav)
            list_star(y, sel);
    }
}
static void graph_pats(void)
{
    uint32_t n = pat_count(), cur = pat_pick();
    int32_t row, first = clamp((int32_t)cur - 3, 0, (int32_t)n > 7 ? (int32_t)n - 7 : 0);
    if (AREA_PIC) {
        uint32_t r, f = list5_first(cur, n);
        for (r = 0; r < UT_L5_ROWS && f + r < n; r++) {
            char tag[4], nm[13];
            pat_label(f + r, tag, nm);
            list_row5(r, f + r == cur, tag, 0, nm, T_TEXT, 0);
        }
        return;
    }
    for (row = 0; row < 7 && (uint32_t)(first + row) < n; row++) {
        uint32_t k = (uint32_t)(first + row);
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        list_row(LIST_Y(row), k == cur, tag, T_MID, nm, T_TEXT, 232);
    }
}
#define TOOLS_Y0 27
#define TOOLS_Y1 120
#define TOOLS_END 217
#define TOOLS_TOP0 43
#define TOOLS_PITCH 58
#define TOOLS_DOT_X 9
#define TOOLS_DOT 11
#define TOOLS_NAME_X 24
#define TOOLS_SUB_BASE 34
#define TOOLS_PILL_X 164
static void tools_block(uint32_t k, int32_t y0, int32_t y1, const char *name, const char *sub, int on)
{
    int32_t top = TOOLS_TOP0 + TOOLS_PITCH * (int32_t)k, sb = top + TOOLS_SUB_BASE, pt = sb - AF_M_CAP_H - HALF_UP(KC_H - AF_M_CAP_H) + 1;
    uint16_t dc = on ? T_TEXT : T_DIM, nc = on ? T_TEXT : T_DIM, sc = on ? vt(T_THEME, T_BG) : T_DIM;
    if (top >= y0 && top + AF_NAME_CAP_H <= y1) {
        char d[2] = {(char)('1' + k), 0};
        cv_rrect(TOOLS_DOT_X, top, TOOLS_DOT, TOOLS_DOT, TOOLS_DOT / 2, dc, T_BG);
        cv_text_in(TOOLS_DOT_X, top + HALF_UP(TOOLS_DOT - AF_D_CAP_H) - AF_D_CAP_Y, TOOLS_DOT, &AF_DOT, d, T_BG, dc);
        cv_text_on(TOOLS_NAME_X, top - AF_NAME_CAP_Y, &AF_NAME, name, nc, T_BG);
    }
    if (pt >= y0 && pt + KC_H <= y1) {
        cv_text_on(TOOLS_NAME_X, UT_TY(M, sb), &AF_M, sub, sc, T_BG);
        cv_keycap(TOOLS_PILL_X, pt, KC_OCTUP, on ? T_ACCENT : T_DIM, T_KINK, T_BG);
    }
}
static void graph_tools(void)
{
    const char *part = "THE SOUND";
    uint32_t s;
    int restore = up_count() != 0u;
    for (s = 0; s < 2u; s++) {
        int32_t y0 = s ? TOOLS_Y1 : TOOLS_Y0, y1 = s ? TOOLS_END : TOOLS_Y1;
        cv_begin(240, (uint32_t)(y1 - y0), T_BG);
        cv_bg = T_BG;
        cv_oy = -y0;
        tools_block(0u, y0, y1, "CLEAR PATTERN", part, 1);
        tools_block(1u, y0, y1, "INITIALIZE SOUND", part, 1);
        tools_block(2u, y0, y1, "REVERT ALL PATCHES", restore ? "Every slot replaced" : "NOTHING TO REVERT", restore);
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
}
#define LK_X 9
#define LK_SX 42
#define LK_NX 66
#define LK_R 230
#define LK_BASE0 68
#define LK_PITCH 20
#define LK_ROWS 4
#define LK_FILL_DY 15
static int32_t lk_value(int32_t base, const char *v, const char *unit, uint16_t fg, uint16_t bg)
{
    int32_t x = LK_R;
    if (unit && unit[0]) {
        x = cv_text_r(x, UT_TY(S, base), &AF_S, unit, fg, bg);
    }
    return cv_text_r(x, UT_TY(M, base), &AF_M, v, fg, bg);
}
static int32_t lk_value_w(const char *v, const char *unit)
{
    int32_t w = text_w(&AF_M, v);
    if (unit && unit[0])
        w += text_w(&AF_S, unit);
    return w;
}
static void graph_events(void)
{
    const track_t *t = TSEL;
    uint16_t rw[EV_ROWS], vis[EV_ROWS];
    uint32_t n = ev_list(rw), cur = ev_row(n), k, nv = 0;
    int32_t row, first, cv = -1;
    for (k = 0; k < n; k++)
        if (rw[k] >> 8 != EVK_TOP) {
            if (k == cur)
                cv = (int32_t)nv;
            vis[nv++] = rw[k];
        }
    first = clamp(cv - 1, 0, (int32_t)nv > LK_ROWS ? (int32_t)nv - LK_ROWS : 0);
    for (row = 0; row < LK_ROWS && first + row < (int32_t)nv; row++) {
        int32_t base = LK_BASE0 + LK_PITCH * row, top = base - LK_FILL_DY;
        uint32_t c = vis[first + row];
        int sel = first + row == cv;
        uint16_t bg = sel ? T_THEME : T_BG;
        if (sel)
            { CV_HL(UT_T3_ROW_X, top, UT_T3_ROW_W, UT_L5_H); cv_rrect(UT_T3_ROW_X, top, UT_T3_ROW_W, UT_L5_H, UT_T3_ROW_R, T_THEME, T_BG); }
        if (c >> 8 == EVK_ADD) {
            ev_fix();
            cv_text_on(LK_X, UT_TY(M, base), &AF_M, ui.ev_id == EV_CHANCE ? "+ ADD CHANCE" : ui.ev_id == EV_RATCH ?
                       "+ ADD RATCHET" : ui.ev_id == EV_NUDGE ? "+ ADD NUDGE" : ui.ev_id == EV_VEL ?
                       (ui.ev_vel ? "+ HIDE VEL" : "+ SHOW VEL") : "+ ADD LOCK", sel ? T_INK : T_DIM, bg);
            cv_free_hint(142, UT_TY(S, base), ui.ev_id == EV_VEL ? "[OCT+] TOGGLE" : "[OCT+] ADD", sel ? T_INK : T_MID, bg, 88);
            break;
        }
        if (c >> 8 == EVK_QNT) {
            char b[16];
            int32_t x;
            str_cpy(b, "NUDGED ", sizeof b);
            fmt_int(b + str_len(b), (int32_t)ev_nudged(t));
            x = cv_text_on(LK_X, UT_TY(M, base), &AF_M, "QUANTIZE", sel ? T_INK : T_TEXT, bg);
            cv_text_on(x + UT_A_K1_VAL_GAP, UT_TY(M, base), &AF_M, t->p[P_SQNT] ? "ON" : "OFF", sel ? T_INK : T_THEME, bg);
            cv_text_r(LK_R, UT_TY(M, base), &AF_M, b, sel ? T_INK : T_TEXT, bg);
            continue;
        }
        if (c >> 8 != EVK_REC) {
            uint32_t s = c & 0xFFu, kd = c >> 8;
            int32_t v = ev_sval(&t->step[s], kd);
            uint16_t vc = (kd == EVK_NUDGE && !ev_nudge_plays(t, &t->step[s])) ||
                          (kd == EVK_VEL && !ev_vel_plays(&t->step[s])) ? T_DIM : T_TEXT;
            char b[8];
            b[0] = (char)('0' + (s + 1u) / 10u);
            b[1] = (char)('0' + (s + 1u) % 10u);
            b[2] = 0;
            cv_text_on(LK_X, UT_TY(M, base), &AF_M, "STEP", sel ? T_INK : T_MID, bg);
            cv_text_on(LK_SX, UT_TY(M, base), &AF_M, b, sel ? T_INK : T_MID, bg);
            cv_text_on(LK_NX, UT_TY(M, base), &AF_M, kd == EVK_CHANCE ? "CHANCE" : kd == EVK_RATCH ? "RATCHET" :
                       kd == EVK_VEL ? "VEL" : "NUDGE", sel ? T_INK : vc, bg);
            if (kd == EVK_CHANCE || kd == EVK_VEL) {
                fmt_int(b, v);
            } else if (kd == EVK_RATCH) {
                b[0] = 'x';
                b[1] = (char)('0' + v);
                b[2] = 0;
            } else {
                ev_nudge_fmt(b, v);
            }
            lk_value(base, b, kd == EVK_CHANCE ? "%" : kd == EVK_NUDGE ? "/16" : "", sel ? T_INK : vc, bg);
            continue;
        }
        {
            const motion_event_t *e = &motion.event[c & 0xFFu];
            uint32_t id = MOTION_TID(e), lock = (e->param & MOTION_LOCK) != 0u;
            char b[PV_LEN], nm[32];
            const char *unit;
            const param_desc_t *d = lock_desc(t, id);
            uint16_t kc = sel ? T_INK : lock ? T_ACCENT : T_TEXT;
            int32_t x;
            b[0] = (char)('0' + ((e->place & 63u) + 1u) / 10u);
            b[1] = (char)('0' + ((e->place & 63u) + 1u) % 10u);
            b[2] = 0;
            cv_text_on(LK_X, UT_TY(M, base), &AF_M, lock ? "LOCK" : "AUTO", kc, bg);
            cv_text_on(LK_SX, UT_TY(M, base), &AF_M, b, kc, bg);
            param_format(d, e->value, b, &unit);
            ev_dest_name(t, id, nm, 0);
            x = LK_R - lk_value_w(b, unit);
            if (text_w(&AF_M, nm) <= x - 4 - LK_NX) {
                cv_text_on(LK_NX, UT_TY(M, base), &AF_M, nm, sel ? T_INK : T_TEXT, bg);
            } else {
                if (text_w(&AF_S, nm) > x - 4 - LK_NX)
                    CARD_LABEL_HOOK(0, nm, text_w(&AF_S, nm), x - 4 - LK_NX);
                cv_scroll = 1;
                cv_text_on(LK_NX, UT_TY(S, base), &AF_S, nm, sel ? T_INK : T_TEXT, bg);
                cv_scroll = 0;
                cv_rect(x - 4, top, 4, UT_L5_H, bg);
            }
            lk_value(base, b, unit, sel ? T_INK : T_TEXT, bg);
        }
    }
}
#define TS_MY 39
#define TS_MH 32
#define KB_X 4
#define KB_Y 37
#define KS_Y 86
static int32_t meter_px(int32_t a)
{
    int32_t lg = 0, v;
    if (a < 64)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    v = lg * 8 + (((a << 3) >> lg) & 7);
    return clamp((v - 48) * (TS_MH - 2) / 80, 0, TS_MH - 2);
}

#define KA_END 384
static void knob_arc(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t lo, int32_t hi,
                     uint16_t tr, uint16_t vc, uint16_t bg)
{
    const uint16_t *rt = ramp(tr, bg), *rv = ramp(vc, bg);
    int32_t i, j, m;
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t k = (uint32_t)(j * r + i), a = (cov[k >> 1] >> ((k & 1u) ? 0 : 4)) & 15u;
            int32_t q = ang[k];
            if (!a)
                continue;
            for (m = 0; m < 4; m++) {
                int32_t s = m == 0 ? q : m == 1 ? 512 - q : m == 2 ? q - 512 : -q;
                int32_t px = m < 2 ? x + r + i : x + r - 1 - i, py = (m == 0 || m == 3 ? y + r - 1 - j : y + r + j) + cv_oy;
                if (s < -KA_END || s > KA_END || (uint32_t)px >= cv_w || (uint32_t)py >= cv_h)
                    continue;
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = (s >= lo && s <= hi ? rv : rt)[a];
            }
        }
}
static void knob(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t v, int32_t lo,
                 int32_t hi, uint16_t vc)
{
    int32_t a0, a1;
    if (lo < 0) {
        int32_t s = v * KA_END / (v < 0 ? -lo : hi);
        a0 = (s < 0 ? s : 0) - 8;
        a1 = (s > 0 ? s : 0) + 8;
    } else {
        a0 = -KA_END;
        a1 = v > lo ? -KA_END + (v - lo) * 2 * KA_END / (hi - lo) : -KA_END - 1;
    }
    knob_arc(x, y, r, cov, ang, a0, a1, T_RAISE, vc, T_BG);
}

static uint32_t trk_level(uint32_t c) { return (uint32_t)trk.p[P_LEVEL] & 127u; }

static void trk_short_name(uint32_t c, char *b)
{
    const track_t *t = &trk;
    if (t->user)
        sl_name((uint32_t)t->user - 1u, b);
    else
        str_cpy(b, ds_name(t->preset), 13);
}

static void graph_scope(uint16_t c)
{
    static int16_t snap[SCOPE_N] __attribute__((section(".pool")));
    uint32_t w = scope_w, i, trig = 0;
    int32_t cy = (int32_t)cv_h / 2, py = cy, x, peak = 1500, a = 46;
    for (i = 0; i < SCOPE_N; i++) {
        snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (snap[i] > peak)
            peak = snap[i];
        else if (-snap[i] > peak)
            peak = -snap[i];
    }
    for (i = 1; i < SCOPE_N - 240u; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) {
            trig = i;
            break;
        }
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        int32_t y = cy - snap[trig + (uint32_t)x] * a / peak;
        if (x)
            cv_line_t(PANEL_X0 - 1 + x, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}

#define MV_BX0 6
#define MV_BX1 234
#define MV_BY0 2
#define MV_BY1 76
#define MV_NC 114
#define MV_TY 84
#define MV_TX0 38
#define MV_TX1 202
#define MV_KY 95
#define MV_SY 108
#define MV_SOFT 30
static uint8_t mv_lvl;
static uint32_t mv_step = 0xFFFFFFFFu;
typedef struct {
    uint32_t ph;
    int32_t pit;
    uint8_t act, env;
    int16_t l1, l2;
} mv_part_t;
static mv_part_t mv_p;
static void mv_reset(void)
{
    memset(&mv_p, 0, sizeof mv_p);
    mv_p.pit = 60 * 16;
    mv_lvl = 0;
    mv_step = 0xFFFFFFFFu;
}
static uint32_t mv_tick(void) { return (ui_prefs & PREF_ANIM_OFF) ? 0u : ui.frame >> 2; }
static void mv_levels(uint32_t tk)
{
    {
        int32_t a = trk.peak, lg = 0, v = 0;
        trk.peak = 0;
        if (a >= 64) {
            while ((a >> lg) > 1)
                lg++;
            v = clamp((lg * 8 + (((a << 3) >> lg) & 7) - 48) * 255 / 72, 0, 255);
        }
        if (v >= mv_lvl)
            mv_lvl = (uint8_t)v;
        else if (tk != mv_step)
            mv_lvl = (uint8_t)(mv_lvl > 10u ? mv_lvl - 10u : 0u);
    }
}
static void mv_listen(uint32_t n)
{
    const track_t *t = &trk;
    mv_part_t *m = &mv_p;
    int32_t pit = -1, env = 0, act;
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active) {
            if (t->v[i].pitch_cur > pit)
                pit = t->v[i].pitch_cur;
            if (t->v[i].env_out > env)
                env = t->v[i].env_out;
        }
    env = clamp(env >> 7, 0, 255);
    act = env > mv_lvl ? env : mv_lvl;
    m->act = (uint8_t)act;
    m->env = (uint8_t)env;
    m->l1 = (int16_t)((mulq15(t->lfo_val, t->lfo_fade) >> 7) * act >> 8);
    m->l2 = (int16_t)((mulq15(t->lfo2.val, t->lfo2.fade) >> 7) * act >> 8);
    if (!n)
        return;
    if (pit >= 0)
        m->pit += (pit - m->pit) * (int32_t)(n > 2u ? 2u : n) / 4;
    m->ph += n * ((1u << 18) + (uint32_t)act * 327680u);
}
static int32_t mv_fold(int32_t v, int32_t lo, int32_t hi)
{
    int32_t l = hi - lo, t;
    if (v >= lo && v <= hi)
        return v;
    t = (v - lo) % (2 * l);
    if (t < 0)
        t += 2 * l;
    return lo + (t <= l ? t : 2 * l - t);
}
static void mv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 200;
    while (guard--) {
        int32_t e2 = 2 * err;
        if (y0 >= MV_BY0 && y0 < MV_BY1)
            cv_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}
static uint16_t mv_col(int32_t pct, int32_t fade)
{
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    pct = clamp(pct, 0, 100);
    if (pl->hc)
        return pl->c[pct >= 50];
    return ux_mix(ux_mix(pl->c[0], pl->c[1], pct), T_BG, clamp(fade, 0, 92));
}
static int32_t mv_front(uint32_t c)
{
    return MV_BX1 - 1 + MV_SOFT - (int32_t)c * (MV_BX1 - 1 - MV_BX0 + 2 * MV_SOFT) / 127;
}
static void mv_field(int32_t y0, int32_t y1, uint32_t nl)
{
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    const mv_part_t *m = &mv_p;
    uint32_t c = morph_fader_of(), nj = 2u * nl - 1u, j, i;
    int32_t fx = mv_front(c), note = m->pit / 16, h = y1 - y0;
    int32_t cyc = clamp((note - 24) * 256 / 16, 192, 4 * 256);
    uint32_t inc = (uint32_t)(((uint64_t)(uint32_t)cyc << 24) / (uint32_t)(MV_BX1 - 1 - MV_BX0));
    int32_t ampA = (int32_t)m->act * 5 * 256 / 255, ampB = 384 + (int32_t)m->act * 11 * 256 / 255;
    int32_t rip = 64 + (int32_t)m->env * 160 / 255, sway = m->l1 * h / 2048;
    int32_t lf = clamp((int32_t)mv_lvl * 256 / 200, 0, 256), ym = (y0 + y1 - 1) / 2;
    uint32_t j0 = lf ? 0u : nj / 2u, j1 = lf ? nj : nj / 2u + 1u;
    uint8_t bq[MV_NC];
    for (i = 0; i < MV_NC; i++) {
        int32_t t = clamp(((int32_t)(MV_BX0 + 2 * i) - fx + MV_SOFT) * 256 / (2 * MV_SOFT), 0, 256);
        bq[i] = (uint8_t)(t * t * (768 - 2 * t) / 65536 * 255 / 256);
    }
    if (c && c < 127u && fx > MV_BX0 && fx < MV_BX1 - 1 && !pl->hc)
        for (i = (uint32_t)y0; i < (uint32_t)y1; i += 2u)
            cv_pset(fx, (int32_t)i, mv_col(50, 78));
    for (j = j0; j < j1; j++) {
        uint32_t bo = j & 1u, q;
        int32_t yl = y0 + (int32_t)(j + 1u) * h / (int32_t)(nj + 1u), px = 0, py = 0, pen = 0;
        int32_t tap = sine_i((j + 1u) * (0x80000000u / (nj + 1u))), fade = 34 + (32767 - tap) * 36 / 32767 + (int32_t)bo * 12 + (j == nj / 2u ? 0 : (256 - lf) * 56 >> 8);
        uint32_t lp = j * 0x15000000u + (uint32_t)(m->l2 * (int32_t)j * (1 << 18));
        uint16_t col[9];
        yl = ym + (yl - ym) * lf / 256;
        for (q = 0; q < 9u; q++)
            col[q] = mv_col((int32_t)q * 100 / 8, fade + (bo && q < 6u ? (6 - (int32_t)q) * 11 : 0));
        for (i = 0; i < MV_NC; i++) {
            int32_t b = bq[i], x = MV_BX0 + 2 * (int32_t)i, wa, wb, w, amp, y;
            uint32_t u;
            if (bo && (b < 48 || (pl->hc && b < 128))) {
                pen = 0;
                continue;
            }
            u = (uint32_t)x * inc + m->ph + lp;
            wa = sine_i(u);
            if (b) {
                uint32_t ub = u + j * 0x16000000u;
                wb = (sine_i(ub) * 3 + sine_i(2u * ub + m->ph) * 2 + sine_i(3u * ub - 2u * m->ph + j * 0x2A000000u)) / 5 +
                     ((sine_i(9u * ub + 3u * m->ph + j * 0x51000000u) >> 8) * rip >> 8);
                w = wa + ((wb - wa) * b >> 8);
            } else {
                w = wa;
            }
            amp = (ampA + ((ampB - ampA) * b >> 8)) * (tap >> 7) >> 8;
            y = yl + (int32_t)(((int64_t)w * amp) >> 23) + (sway * tap >> 15);
            y = mv_fold(y, y0, y1 - 1);
            if (pen)
                mv_line(px, py, x, y, col[(b + 16) >> 5]);
            px = x;
            py = y;
            pen = 1;
        }
    }
}
#define RG_CX 120
#define RG_CY 38
#define RG_H 32
#define RG_N 8u
#define RG_RX 112
#define RG_RMAX (RG_RX * 256)
#define RG_THR 300
#define RG_NS 9
typedef struct {
    int8_t w[2][RG_H];
    uint16_t r;
    uint8_t live, str, pl, pr, lv[2], bo, rg;
    uint8_t wd, ls;
} rg_t;
static rg_t rg_ring[RG_N];
static uint32_t rg_page[NVOICE], rg_fr;
static uint8_t rg_pact[NVOICE], rg_ready, rg_cnt;
static uint8_t rg_pk[NVOICE], rg_ps[NVOICE], rg_pz[NVOICE];
static int16_t rg_sn[RG_H + 1], rg_cs[RG_H + 1];
static int32_t rg_peak(int32_t *pk)
{
    uint32_t k;
    pk[0] = pk[1] = 0;
    for (k = 0; k < SCOPE_N; k += 4u) {
        int32_t l = scope_buf[k], r = scope_buf_r[k];
        if (l < 0) l = -l;
        if (r < 0) r = -r;
        if (l > pk[0]) pk[0] = l;
        if (r > pk[1]) pk[1] = r;
    }
    return pk[0] > pk[1] ? pk[0] : pk[1];
}
static int32_t rg_lfo(const track_t *t, int32_t *use)
{
    int32_t l1 = 0, l2 = 0, a, s;
    static const uint8_t D1[4] = {P_LD_PIT, P_LD_FLT, P_LD_TIMBRE, P_LD_AMP}, D2[3] = {P_L2PIT, P_L2FLT, P_L2_TIMBRE};
    for (s = 0; s < 4; s++) {
        a = t->p[D1[s]] < 0 ? -t->p[D1[s]] : t->p[D1[s]];
        if (a > l1) l1 = a;
        if (s < 3) {
            a = t->p[D2[s]] < 0 ? -t->p[D2[s]] : t->p[D2[s]];
            if (a > l2) l2 = a;
        }
        a = t->p[MSLOT_AMT(s)] < 0 ? -t->p[MSLOT_AMT(s)] : t->p[MSLOT_AMT(s)];
        if (t->p[MSLOT_ID(s)] == MS_LFO && a > l1) l1 = a;
        if (t->p[MSLOT_ID(s)] == MS_LFO2 && a > l2) l2 = a;
    }
    {
        static const uint8_t X2[3] = {X_L2_TW_RES, X_L2_MF_PAN, X_L2_BLEND};
        for (s = 0; s < 3; s++) {
            a = XV(t, X2[s]) < 0 ? -XV(t, X2[s]) : XV(t, X2[s]);
            if (a > l2) l2 = a;
        }
    }
    l1 = clamp(l1 * 6, 0, 255);
    l2 = clamp(l2 * 6, 0, 255);
    *use = l1 > l2 ? l1 : l2;
    return clamp((clamp(t->lfo_val, -32767, 32767) * l1 + clamp(t->lfo2.val, -32767, 32767) * l2) >> 15, -127, 127);
}
static const uint8_t RG_LK[RG_NS] = {12, 20, 7, 25, 29, 4, 28, 9, 23};
static void rg_src(const track_t *t, int8_t *xo, int8_t *lb)
{
    static const uint8_t LX[5] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL, X_SUBLVL};
    static const uint8_t PI[RG_NS] = {LS_O1, LS_O2, LS_NOISE, LS_RING, LS_N, LS_N + 1, LS_N + 2, LS_N + 3, LS_N + 4};
    int32_t i, l[RG_NS], p[RG_NS], sl = 0, sp = 0, m, lo = 0, hi = 0, wl = 0, wh = 0;
    for (i = 0; i < RG_NS; i++) {
        p[i] = clamp(lrry_pp.pan_now[PI[i]] * 100 >> 15, -100, 100);
        l[i] = i < 5 ? clamp(XV(t, LX[i]), 0, 127) : i == 5 ? 100 : i == 6 ? (t->p[P_TWTYPE] ? 100 : 0) : (XV(t, i == 7 ? X_DATYPE : X_DBTYPE) ? 100 : 0);
        lb[i] = (int8_t)clamp(p[i] * 127 * 3 / 100 * clamp(l[i], 0, 48) / 48, -127, 127);
    }
    for (i = 0; i < 5; i++) {
        sl += l[i];
        sp += l[i] * p[i];
    }
    if (!sl) {
        xo[0] = xo[1] = 0;
        return;
    }
    m = sp / sl;
    for (i = 0; i < 5; i++) {
        int32_t w;
        if (!l[i])
            continue;
        w = clamp(l[i] * 1024 / sl, 0, 256);
        if (!wl || p[i] < lo) {
            lo = p[i];
            wl = w;
        }
        if (!wh || p[i] > hi) {
            hi = p[i];
            wh = w;
        }
    }
    xo[0] = (int8_t)clamp(m + ((lo - m) * wl >> 8), -100, 100);
    xo[1] = (int8_t)clamp(m + ((hi - m) * wh >> 8), -100, 100);
}
static void rg_birth(const track_t *t, int32_t vel, int32_t strong)
{
    rg_t *g = &rg_ring[0];
    int16_t a[RG_H], b[RG_H];
    int32_t pk[2], pn = 400, p = t->p[P_PAN], cut = t->p[P_MF_CUTOFF], res = t->p[P_MF_RES], pm, lvl, cr, rmin, rt[2];
    int64_t sa = 0, sb = 0, sab = 0;
    uint32_t w = scope_w, k, i;
    for (i = 0; i < RG_N; i++) {
        if (!rg_ring[i].live) {
            g = &rg_ring[i];
            break;
        }
        if (rg_ring[i].r > g->r)
            g = &rg_ring[i];
    }
    rg_peak(pk);
    for (k = 0; k < RG_H; k++) {
        uint32_t ix = (w - 129u + k * 4u) & (SCOPE_N - 1u);
        a[k] = scope_buf[ix];
        b[k] = scope_buf_r[ix];
        if (a[k] > pn) pn = a[k]; else if (-a[k] > pn) pn = -a[k];
        if (b[k] > pn) pn = b[k]; else if (-b[k] > pn) pn = -b[k];
        sa += (int32_t)a[k] * a[k];
        sb += (int32_t)b[k] * b[k];
        sab += (int32_t)a[k] * b[k];
    }
    for (k = 0; k < RG_H; k++) {
        g->w[0][k] = (int8_t)(a[k] * 127 / pn);
        g->w[1][k] = (int8_t)(b[k] * 127 / pn);
    }
    vel = clamp(vel, 0, 127);
    g->str = (uint8_t)(strong ? 100 + vel * 155 / 127 : 80 + vel * 80 / 127);
    g->pl = (uint8_t)(g->str * (256 - clamp(2 * p, 0, 128)) >> 8);
    g->pr = (uint8_t)(g->str * (256 - clamp(-2 * p, 0, 128)) >> 8);
    pm = pk[0] > pk[1] ? pk[0] : pk[1];
    if (pm < 400) pm = 400;
    lvl = clamp(pm * 255 / 8000, 0, 255);
    lvl = (lvl + (lvl * lvl >> 8)) >> 1;
    for (k = 0; k < 2u; k++) {
        rt[k] = pk[k] * 255 / pm;
        g->lv[k] = (uint8_t)(((rt[k] * rt[k] >> 8) * lvl) >> 8);
    }
    g->ls = (uint8_t)(pk[1] > pk[0]);
    cr = (sa + sb) > 0 ? (int32_t)(sab * 512 / (sa + sb)) : 256;
    cr = clamp(cr, -256, 256);
    rmin = (pk[0] < pk[1] ? pk[0] : pk[1]) * 256 / pm;
    g->wd = (uint8_t)clamp(((256 - cr) / 2) * rmin >> 8, 0, 255);
    g->bo = (uint8_t)(strong != 0);
    g->rg = (uint8_t)clamp(clamp(cut, 0, UF_STEPS) * 170 / UF_STEPS + clamp(res, 0, 127) * 85 / 127, 0, 255);
    g->r = 256u;
    g->live = 1u;
}
static int32_t rg_fold(int32_t x)
{
    int32_t u = (x + 128) & 511;
    return u < 256 ? u - 128 : 384 - u;
}
static int32_t rg_dirt(int32_t v, uint32_t ty, int32_t dr)
{
    int32_t x = v * (384 + dr * 3) >> 8, y;
    switch (ty) {
    case 1: y = x * 127 / (127 + (x < 0 ? -x : x)) * 2; break;
    case 2: y = x; break;
    case 3: y = (rg_fold(x) * 2 + rg_fold(x * 2)) / 3; break;
    case 4: y = (x < 8 && x > -8) ? x * 15 : x > 0 ? 127 : -127; break;
    default: y = ((x + (x < 0 ? -18 : 18)) / 36) * 36; break;
    }
    return clamp(y, -127, 127);
}
static void graph_rings(void)
{
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    const track_t *t = &trk;
    uint32_t i, ri, ty[2] = {(uint32_t)XV(t, X_DATYPE), (uint32_t)XV(t, X_DBTYPE)};
    int32_t da, db, wa[2], wb[2], mp = (int32_t)t->mf * 100 / 127, pa = XV(t, X_DAPAN), pb = XV(t, X_DBPAN), rate = clamp(t->p[P_LRATE], 0, 127);
    int32_t lu, lw = rg_lfo(t, &lu);
    int8_t xo[2], lb[RG_NS];
    rg_src(t, xo, lb);
    uint16_t cc[4];
    if (!rg_sn[1]) {
        for (i = 0; i <= RG_H; i++) {
            rg_sn[i] = (int16_t)sine_i(i << 26);
            rg_cs[i] = (int16_t)sine_i((i << 26) + 0x40000000u);
        }
    }
    if (ty[0] > 5u) ty[0] = 0u;
    if (ty[1] > 5u) ty[1] = 0u;
    da = ty[0] == 5u ? 160 : clamp(t->p[P_DA_DRIVE], 0, 127) * 2;
    db = ty[1] == 5u ? 160 : clamp(XV(t, X_DBDRV), 0, 127) * 2;
    if (!ty[0]) da = 0;
    if (!ty[1]) db = 0;
    wa[0] = clamp(192 - 2 * pa, 32, 256);  wa[1] = clamp(192 + 2 * pa, 32, 256);
    wb[0] = clamp(192 - 2 * pb, 32, 256);  wb[1] = clamp(192 + 2 * pb, 32, 256);
    if (!rg_ready) {
        memset(rg_ring, 0, sizeof rg_ring);
        memset(rg_pz, 0, sizeof rg_pz);
        rg_cnt = 0;
        for (i = 0; i < NVOICE; i++) {
            rg_pact[i] = t->v[i].active;
            rg_page[i] = t->v[i].age;
        }
        rg_ready = 1u;
    }
    if (!(ui_prefs & PREF_ANIM_OFF) && ui.frame != rg_fr) {
        int32_t n = 14 - (rate * lu >> 8) * 8 / 127, step = RG_RMAX / (n * 7), pan = t->p[P_PAN], strong = 0, sp[2];
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            if (v->active && (!rg_pact[i] || v->age != rg_page[i]) && !strong) {
                rg_birth(t, v->vel ? v->vel : 100, 1);
                rg_cnt = (uint8_t)n;
                strong = 1;
            }
            rg_pact[i] = v->active;
            rg_page[i] = v->age;
            if (v->active) {
                rg_pk[i] = (uint8_t)clamp((96 * 16 - v->pitch_cur) * RG_H / (72 * 16), 0, RG_H);
                rg_ps[i] = (uint8_t)(pan < -21 ? 0 : pan > 21 ? 1 : 2);
                rg_pz[i] = (uint8_t)(rg_ps[i] == 2u ? 0 : 1 + clamp(v->env_out, 0, 32767) * 3 / 32767);
            } else {
                rg_pz[i] = 0;
            }
        }
        if (rg_peak(sp) <= RG_THR) {
            rg_cnt = 0;
            step *= 3;
        } else if (rg_cnt > 0u) {
            if (!strong)
                rg_cnt--;
        } else if (!strong) {
            int32_t vl = 100;
            for (i = 0; i < NVOICE; i++)
                if (t->v[i].active && t->v[i].vel) {
                    vl = t->v[i].vel;
                    break;
                }
            rg_birth(t, vl, 0);
            rg_cnt = (uint8_t)n;
        }
        for (ri = 0; ri < RG_N; ri++)
            if (rg_ring[ri].live) {
                rg_ring[ri].r = (uint16_t)(rg_ring[ri].r + step);
                if (rg_ring[ri].r >= RG_RMAX)
                    rg_ring[ri].live = 0;
            }
    }
    rg_fr = ui.frame;
    for (i = 0; i < 4u; i++)
        cc[i] = pl->hc ? pl->c[i + (mp >= 50 && i < 3u)] : ux_mix(pl->c[i], pl->c[i < 3u ? i + 1u : 3u], mp);
    for (ri = 0; ri < RG_N; ri++) {
        const rg_t *g = &rg_ring[ri];
        int32_t r = g->r, f = r * 255 / RG_RMAX, h, sd = r < 28 * 128 ? 2 : 1;
        int32_t drS[2], reachS[2];
        if (!g->live)
            continue;
        for (h = 0; h < 2; h++) {
            int32_t s = h ? g->pr : g->pl, dr = (wa[h] * da > wb[h] * db ? wa[h] * da : wb[h] * db) >> 8;
            int32_t reach = (2 * 256 + g->lv[h] * (38 * 256) / 255) * (192 + (s * 64 >> 8) + (g->bo ? 64 : 0)) >> 8;
            reach = reach * (256 + dr) >> 8;
            if (reach > (44 + (dr >> 3)) * 256)
                reach = (44 + (dr >> 3)) * 256;
            if (r < 24 * 256)
                reach = reach * r / (24 * 256);
            drS[h] = dr;
            reachS[h] = reach;
        }
        for (h = 0; h < 2; h++) {
            int32_t sg = h ? 1 : -1, o = 1 - h, rough = g->rg, px = 0, py = 0, k, j;
            int32_t st = clamp(f * 3 >> 8, 0, 2);
            int32_t gw = clamp(r / (RG_RMAX / 512), 0, 256), cx = RG_CX, pull = clamp(xo[h] * sg * 3, 0, 110) * gw / 256,     wd = g->wd, re = (rough >> 2) + ((rough * 3 >> 2) * wd >> 8), two = wd >= 64 && h == (int32_t)g->ls;
            int32_t off = (3 + (wd * 5 >> 8)) * 256, ipx = 0, ipy = 0;
            uint16_t col = cc[st];
            if (!pl->hc && f > 0)
                col = ux_mix(col, T_BG, f < 128 ? f * 25 / 128 : 25 + (f - 128) * 75 / 127);
            if (!pl->hc)
                col = ux_mix(col, T_BG, (255 - g->str) * 35 / 255);
            for (k = 0; k <= RG_H; k += sd) {
                int32_t ow = 128 + (rg_sn[k] >> 8), oo = 256 - ow;
                int32_t kk = k < RG_H ? k : RG_H - 1, k0 = k ? k - 1 : 0, k1 = k < RG_H - 1 ? k + 1 : RG_H - 1;
                int32_t raw = (g->w[h][kk] * ow + g->w[o][kk] * oo) >> 8, l = (g->w[h][k0] * ow + g->w[o][k0] * oo) >> 8, rr = (g->w[h][k1] * ow + g->w[o][k1] * oo) >> 8;
                int32_t dr = (drS[h] * ow + drS[o] * oo) >> 8, reach = (reachS[h] * ow + reachS[o] * oo) >> 8, heat = clamp((rough >> 1) + dr, 0, 255);
                int32_t jag = (re * re >> 12) + (wd * 40 >> 8) + (dr * 24 >> 8), wak = (wa[h] * ow + wa[o] * oo) >> 8, wbk = (wb[h] * ow + wb[o] * oo) >> 8;
                int32_t sm = (l + 2 * raw + rr) >> 2, v = sm + ((raw - sm) * re >> 8), q, qy, x, y, x2 = 0, y2 = 0, q2, tp;
                v += (kk & 1 ? 1 : -1) * jag;
                if (lu)
                    v += ((sine_i((uint32_t)k * (3u << 26) * (h ? 1u : 0xFFFFFFFFu) + t->lfo_ph) >> 7) * lu * (40 + (lw < 0 ? -lw : lw) * 50 / 127)) >> 16;
                if (ty[0])
                    v += ((rg_dirt(v, ty[0], da) - v) * wak) >> 8;
                if (ty[1])
                    v += ((rg_dirt(v, ty[1], db) - v) * wbk) >> 8;
                v = clamp(v, -127, 127);
                {
                    int32_t e = clamp(rg_sn[k] * 2, 0, 32767);
                    tp = (int32_t)((int64_t)e * e * (3 * 32767 - 2 * e) / ((int64_t)32767 * 32767));
                }
                q = ((v * reach >> 7) * rg_sn[k] >> 15) * tp >> 15;
                for (j = 0; j < RG_NS; j++) {
                    int32_t a = lb[j], d = k - RG_LK[j];
                    if (!a || (a < 0) != (h == 0) || d < -5 || d > 5)
                        continue;
                    q += (((a < 0 ? -a : a) * (40 * 256 / 127) * (6 - (d < 0 ? -d : d)) / 6 * (r < 24 * 256 ? r : 24 * 256) / (24 * 256)) * rg_sn[k] >> 15) * tp >> 15;
                }
                q = clamp(r + q, 0, RG_RMAX);
                qy = (r * 82 >> 8) + ((q - r) * 90 >> 8);
                q2 = clamp(q - (off * tp >> 15), 0, RG_RMAX);
                x2 = cx + sg * ((rg_sn[k] * q2 + (1 << 22)) >> 23) + sg * (rg_sn[k] * pull >> 15);
                y2 = clamp(RG_CY - ((rg_cs[k] * ((r * 82 >> 8) + ((q2 - r) * 90 >> 8)) + (1 << 22)) >> 23), 2, 74);
                x = cx + sg * ((rg_sn[k] * q + (1 << 22)) >> 23) + sg * (rg_sn[k] * pull >> 15);
                y = clamp(RG_CY - ((rg_cs[k] * qy + (1 << 22)) >> 23), 2, 74);
                if (k && !(pl->hc && (f >= 224 ? k % 3 != 0 : f >= 160 && k % 3 == 2)) && x >= 1 && x <= 232 && px >= 1 && px <= 232) {
                    int32_t av = v < 0 ? -v : v;
                    uint16_t sc = pl->hc ? col : ux_mix(col, pl->c[2], clamp(55 + av * (heat + 120) / 600, 0, 100));
                    cv_line(px, py, x, y, sc);
                    if (dr >= 64 || (av > 90 && g->str > 180) || (g->bo && f < 96))
                        cv_line(px + sg, py, x + sg, y, sc);
                    if (dr >= 160 && av > 40)
                        cv_line(px, py + 1, x, y + 1, sc);
                    if (two && x2 >= 1 && x2 <= 232 && ipx >= 1 && ipx <= 232)
                        cv_line(ipx, ipy, x2, y2, pl->hc ? cc[st < 3 ? st + 1 : 3] : ux_mix(sc, cc[st < 3 ? st + 1 : 3], tp * 100 >> 15));
                }
                ipx = x2;
                ipy = y2;
                px = x;
                py = y;
            }
        }
    }
    for (i = 0; i < NVOICE; i++) {
        int32_t rp = rg_pz[i], k = rg_pk[i], x, y, dx, dy;
        uint32_t s = rg_ps[i];
        uint16_t pc = s == 0u ? pl->c[2] : s == 1u ? pl->c[1] : pl->c[3];
        if (!rp)
            continue;
        x = s == 2u ? RG_CX : RG_CX + (s ? 1 : -1) * ((rg_sn[k] * RG_RMAX + (1 << 22)) >> 23);
        y = RG_CY -((rg_cs[k] * (RG_RMAX * 82 >> 8) + (1 << 22)) >> 23);
        x = clamp(x, rp, 233 - rp);
        y = clamp(y, 2 + rp, 74 - rp);
        for (dy = -rp; dy <= rp; dy++)
            for (dx = -rp; dx <= rp; dx++)
                if (dx * dx + dy * dy <= rp * rp + 1)
                    cv_pset(x + dx, y + dy, pc);
    }
}
static void graph_morph(void)
{
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    uint32_t f = morph_fader_of(), tk = mv_tick(), n;
    int32_t cx = MV_TX0 + (int32_t)(f * (uint32_t)(MV_TX1 - MV_TX0) / 127u), i;
    char b[8];
    khint_t kh[3];
    mv_levels(tk);
    n = mv_step == 0xFFFFFFFFu ? 0u : tk - mv_step;
    mv_listen(n > 4u ? 4u : n);
    mv_step = tk;
    if (grid_on) {
        graph_rings();
        {
            char mv[4];
            if (f == 0u)
                str_cpy(mv, "A", sizeof mv);
            else if (f >= 127u)
                str_cpy(mv, "B", sizeof mv);
            else
                fmt_int(mv, (int32_t)f);
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "morph value centred on the rings");
            cv_text_in(0, RG_CY + 13 - AF_X.asc, 240, &AF_X, mv, vt(T_THEME, T_BG), T_BG);
        }
        {
            cv_text_on(UT_GR_NOTE_X, UT_TY(S, UT_GR_NOTE_BASE - UT_GR_Y - 2), &AF_S, cur_page()->graph == GR_MACRO ? "MORPH" : "Hold SAVE = save patch", T_DIM, T_BG);
        }
        return;
    }
    mv_field(MV_BY0, MV_BY1, 5u);
    for (i = MV_TX0; i <= MV_TX1; i++) {
        int32_t p = (i - MV_TX0) * 100 / (MV_TX1 - MV_TX0);
        uint16_t col = pl->hc ? pl->c[p >= 50] : ux_mix(ux_mix(pl->c[0], pl->c[1], p), T_BG, 45);
        cv_rect(i, MV_TY - 1, 1, 2, col);
    }
    GFX_HOOK_ALIGN(0, MV_TY - 7, 0, MV_TY + 8, AL_V, "morph end letter on the track");
    cv_text_on(14, MV_TY - 7 + CAP_IN(S, 15), &AF_S, "A", T_MID, T_BG);
    GFX_HOOK_ALIGN(0, MV_TY - 7, 0, MV_TY + 8, AL_V, "morph end letter on the track");
    cv_text_r(226, MV_TY - 7 + CAP_IN(S, 15), &AF_S, "B", T_MID, T_BG);
    fmt_int(b, (int32_t)f);
    cv_rrect(cx - 14, MV_TY - 7, 29, 15, 7, T_PFILL, T_BG);
    GFX_HOOK_ALIGN(cx - 14, MV_TY - 7, cx + 15, MV_TY + 8, AL_HV, "morph value in its thumb");
    cv_text_in(cx - 14, MV_TY - 7 + CAP_IN(S, 15), 29, &AF_S, b, T_INK, T_PFILL);
    kh[0] = (khint_t){KC_K2, "ROLL A|B"};
    kh[1] = (khint_t){KC_K3, "UNDO A|B"};
    kh[2] = (khint_t){KC_K4, "AMT"};
    cv_key_row(12, 228, MV_KY, kh, 3, 7u, T_BG);
    GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "morph save line centred");
    cv_text_in(0, MV_SY, 240, &AF_S, "Hold SAVE = save patch", T_DIM, T_BG);
}
static void big_line(int32_t y, const char *name, const char *val, uint32_t on)
{
    cv_text_on(12, y, &AF_M, name, on ? T_TEXT : T_DIM, T_BG);
    if (val)
        cv_text_r(228, y, &AF_M, val, on ? vt(T_THEME, T_BG) : T_DIM, T_BG);
}
static void graph_midi(void)
{
    uint32_t sel = song.g[G_ROUTE] == 1, k;
    char v[12];
    for (k = 0; k < 1u; k++) {
        uint32_t on = 1;
        str_cpy(v, "CH ", sizeof v);
        fmt_int(v + 3, (int32_t)midi_ch_get() + 1);
        big_line(6 + 34 * (int32_t)k, "CHANNEL", v, on);
        cv_text_on(12, 24 + 34 * (int32_t)k, &AF_S, "STEREO OUTPUT", on ? T_MID : T_DIM, T_BG);
    }
    big_line(74, "MIDI IN", sel ? "ANY CHANNEL" : "OWN CHANNEL", 1);
    cv_text_on(12, 92, &AF_S, sel ? "ANY CHANNEL PLAYS THE SOUND" : "ONLY ITS OWN CHANNEL PLAYS", T_MID, T_BG);
}
static void dot_label(uint32_t c, int32_t dx, int32_t lx, int32_t base, const char *label, uint16_t dc, uint16_t lc, int32_t room, uint16_t under);
#define MOD_Y0 27
#define MOD_Y1 122
#define MOD_END 217
static void graph_mods(void)
{
    uint32_t m = mods_get(), k, s;
    uint16_t grey = ux_mix(T_BG, T_TEXT, UT_GREY_PCT), vc = vt(T_PTHEME, T_BG);
    for (s = 0; s < 2u; s++) {
        int32_t y0 = s ? MOD_Y1 : MOD_Y0;
        cv_begin(240, (uint32_t)((s ? MOD_END : MOD_Y1) - y0), T_BG);
        cv_bg = T_BG;
        cv_oy = 0;
        for (k = 2u * s; k < 2u * s + 2u && k < 3u; k++) {
            int32_t base = UT_MODS_BASE0 + UT_MODS_PITCH * (int32_t)k - y0;
            uint32_t rv = k < 2u ? mods_run_get(k) : ((m >> k) & 1u) ? 0u : 1u;
            int hot = k == ui.hot_col && ui.hot_t;
            dot_label(k, UT_MODS_DOT_X, UT_MODS_LBL_X, base, MODS_NAME[k], hot ? T_ACCENT : T_TEXT, hot ? T_ACCENT : grey, UT_MODS_VAL_X - UT_MODS_LBL_X - 4, T_BG);
            cv_text_on(UT_MODS_VAL_X, UT_TY(M, base), &AF_M, rv == 0u ? "OFF" : rv == 1u ? "ON" : "KEEPS RUNNING", vc, T_BG);
        }
        cv_blit(0, (uint32_t)y0);
    }
}
#define FXS_Y0 27
#define FXS_Y1 144
#define FXS_END 216
static void graph_fxsum(void)
{
    static const char *const NM[3] = {"CHORUS", "DELAY", "REVERB"};
    uint32_t c, n = 0, off[3], sends_off = (mods_off & MODS_SENDS) != 0u;
    char st[40], tm[PV_LEN], sz[PV_LEN];
    const char *unit2, *u1, *u2, *dm, *rt;
    uint16_t grey = ux_mix(T_BG, T_TEXT, UT_GREY_PCT);
    for (c = 0; c < 3u; c++) {
        off[c] = sends_off || morph_view(FXSUM_ID[c]) <= 0;
        n += off[c];
    }
    if (sends_off) {
        str_cpy(st, "EFFECTS OFF: SETTINGS > MODULES", sizeof st);
    } else if (!n) {
        str_cpy(st, "ALL THREE ACTIVE", sizeof st);
    } else if (n == 3u) {
        str_cpy(st, "ALL THREE INACTIVE", sizeof st);
    } else {
        st[0] = 0;
        for (c = 0; c < 3u; c++)
            if (off[c]) {
                if (st[0])
                    str_cpy(st + str_len(st), ", ", 3);
                str_cpy(st + str_len(st), NM[c], 8);
            }
        str_cpy(st + str_len(st), " INACTIVE", 10);
    }
    dm = N_DMODE_FULL[dly_mode_ui()];
    param_format(glob_desc(G_DTIME), song.g[G_DTIME], tm, &unit2);
    u1 = unit2 + (unit2[0] == ' ');
    rt = val_shown(glob_desc(G_RTYPE), N_RTYPE[rtype_run(song.g[G_RTYPE])]);
    param_format(glob_desc(G_RSIZE), song.g[G_RSIZE], sz, &unit2);
    u2 = unit2 + (unit2[0] == ' ');
    cv_begin(240, FXS_Y1 - FXS_Y0, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    cv_text_on(UT_T5_X, UT_TY(M, UT_T5_STATE_BASE - FXS_Y0), &AF_M, st, T_MID, T_BG);
    for (c = 1; c < 3u; c++) {
        int32_t b = (c == 1u ? UT_T5_ROW1_BASE : UT_T5_ROW2_BASE) - FXS_Y0;
        uint16_t vc = off[c] ? T_DIM : vt(T_THEME, T_BG);
        int32_t x;
        const char *u = c == 1u ? u1 : u2;
        cv_text_on(UT_T5_X, UT_TY(S, b), &AF_S, NM[c], T_MID, T_BG);
        cv_text_on(UT_T5_VAL_X, UT_TY(T, b), &AF_T, c == 1u ? dm : rt, vc, T_BG);
        cv_text_on(UT_T5_LBL2_X, UT_TY(S, b), &AF_S, c == 1u ? "TIME" : "SIZE", T_MID, T_BG);
        x = cv_text_on(UT_T5_VAL2_X, UT_TY(L, b), &AF_L, c == 1u ? tm : sz, vc, T_BG);
        if (u[0])
            cv_text_on(x, UT_TY(M, b), &AF_M, u, off[c] ? T_DIM : T_MID, T_BG);
    }
    cv_blit(0, FXS_Y0);
    cv_begin(240, FXS_END - FXS_Y1, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    cv_text_on(UT_T5_X, UT_TY(S, UT_T5_NOTE_BASE1 - FXS_Y1), &AF_S, "TURN A KNOB: JUMP TO GLOBAL", grey, T_BG);
    cv_text_on(UT_T5_X, UT_TY(S, UT_T5_NOTE_BASE2 - FXS_Y1), &AF_S, "EFFECT SETTINGS", grey, T_BG);
    for (c = 0; c < 3u; c++) {
        int32_t dx = UT_T5_KNOB_X0 + UT_T5_KNOB_DX * (int32_t)c;
        dot_label(c, dx, dx + UT_T5_KNOB_LBL_DX, UT_T5_KNOB_BASE - FXS_Y1, NM[c], T_TEXT, T_MID, 240 - 2 - dx - UT_T5_KNOB_LBL_DX, T_BG);
    }
    cv_blit(0, FXS_Y1);
}
static uint32_t off_wrap(const aafont_t *f, const char *s, char out[4][48])
{
    uint32_t n = 0, i = 0, w0 = 0;
    char cur[48];
    cur[0] = 0;
    while (s[i] && n < 4u) {
        char word[32], t[48];
        uint32_t k = 0;
        while (s[i] && s[i] != ' ' && k + 1u < sizeof word)
            word[k++] = s[i++];
        word[k] = 0;
        while (s[i] == ' ')
            i++;
        str_cpy(t, cur, sizeof t);
        if (t[0])
            str_cpy(t + str_len(t), " ", 2);
        str_cpy(t + str_len(t), word, (uint32_t)sizeof t - str_len(t));
        if (cur[0] && text_w(f, t) > UT_OFF_W) {
            str_cpy(out[n++], cur, 48);
            str_cpy(cur, word, sizeof cur);
        } else {
            str_cpy(cur, t, sizeof cur);
        }
    }
    (void)w0;
    if (cur[0] && n < 4u)
        str_cpy(out[n++], cur, 48);
    return n;
}
static void graph_off(uint32_t bit)
{
    char ml[4][48], nl[4][48];
    uint32_t nm, nn, i;
    int32_t base = UT_OFF_MSG_BASE;
    uint16_t grey = ux_mix(T_BG, T_TEXT, UT_GREY_PCT);
    nm = off_wrap(&AF_M, bit == MODS_ARP ? UT_OFF_TXT_ARP : bit == MODS_SEQ ? UT_OFF_TXT_SEQ : UT_OFF_TXT_SENDS, ml);
    nn = off_wrap(&AF_S, bit == MODS_ARP || bit == MODS_SEQ ? UT_OFF_NOTE_IT : UT_OFF_NOTE_THEM, nl);
    cv_begin(240, UT_OFF_H, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    for (i = 0; i < nm; i++, base += UT_OFF_MSG_PITCH)
        cv_text_on(UT_OFF_X, UT_TY(M, base - UT_OFF_Y0), &AF_M, ml[i], T_MID, T_BG);
    base += UT_OFF_NOTE_GAP - UT_OFF_MSG_PITCH;
    for (i = 0; i < nn; i++, base += UT_OFF_NOTE_PITCH)
        cv_text_on(UT_OFF_X, UT_TY(S, base - UT_OFF_Y0), &AF_S, nl[i], grey, T_BG);
    cv_blit(0, UT_OFF_Y0);
}
static void knob_mark(int32_t x, int32_t y, uint32_t n)
{
    char d[2] = {(char)('0' + n), 0};
    cv_rrect(x, y, 11, 11, 5, T_TEXT, T_BG);
    cv_text_in(x, y + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, d, T_BG, T_TEXT);
}
static void graph_mlearn(void)
{
    char a[56], b[32];
    if (!ui.ml.on) {
        knob_mark(12, 12, 1);
        cv_text(30, 10, &AF_M, "Turn right to start", T_TEXT);
        knob_mark(12, 34, 2);
        cv_text(30, 32, &AF_M, "Turn right to clear all", T_TEXT);
        fmt_int(b, (int32_t)ml_count());
        str_cpy(b + str_len(b), " CC learned", 14);
        cv_text(12, 62, &AF_M, b, T_MID);
    } else if (!ui.ml.pick) {
        cv_text(12, 10, &AF_M, "1. Turn any knob to pick it", T_TEXT);
        cv_text(12, 32, &AF_M, "2. Send a CC from your controller", T_TEXT);
    } else {
        ml_name(a);
        cv_text_grad(12, 8, &AF_L, a, 12);
        cv_text(12, 38, &AF_M, "Send a CC", T_TEXT);
        cv_free_hint(12, 60, "[OCT+] Done", T_TEXT, T_BG, 200);
        cv_free_hint(12, 80, "[OCT-] Clears its CC", T_TEXT, T_BG, 200);
    }
}
static void graph_morphset(void)
{
    const char *t = "Moves the sound";
    static const char *const K[4] = {"MORPH", "SMART", "ARP", "PITCH"};
    const char *v[4];
    uint32_t i;
    v[0] = t;
    v[1] = morph.cfg & MC_WILD ? "Anything may change" : "Nothing stupid";
    v[2] = morph.cfg & MC_ARP ? "On" : "Off";
    v[3] = morph.cfg & MC_PIT ? "On" : "Off";
    for (i = 0; i < 4u; i++) {
        cv_text(12, 2 + 18 * (int32_t)i, &AF_S, K[i], T_MID);
        cv_text(72, 2 + 18 * (int32_t)i, &AF_M, v[i], T_TEXT);
    }
}

#define T7_STRIP 101
static void graph_roll_t7(const track_t *t, uint16_t c)
{
    uint32_t p;
    for (p = 0; p < 2u; p++) {
        int32_t y0 = p ? T7_STRIP : UT_T7_Y, y1 = p ? UT_T7_Y + UT_T7_H : T7_STRIP;
        cv_begin(240, (uint32_t)(y1 - y0), T_BG);
        cv_bg = T_BG;
        cv_oy = -y0;
        graph_roll(t, c);
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
}
static void graph_seqhelp(void)
{
    static const char *const NAME[8] = {"PLAYS", "ACCENT", "TIE", "SLIDE", "LOCKED", "CURSOR", "SCALE", "KEYS"};
    static const char *const MEAN[8] = {"Sounds a pitch", "Played louder", "Holds on longer", "Glides into next", "Has its own values", "Where you edit", "Rows in the key", "Like a piano"};
    uint32_t p, k;
    uint16_t grey = ux_mix(T_BG, T_TEXT, UT_GREY_PCT), note = ux_mix(T_BASE, T_THEME, UT_T7_NOTE_PCT);
    for (p = 0; p < 2u; p++) {
        int32_t y0 = p ? 140 : H_HEAD, y1 = p ? 217 : 140;
        cv_begin(240, (uint32_t)(y1 - y0), T_BG);
        cv_bg = T_BG;
        cv_oy = -y0;
        for (k = 0; k < 8u; k++) {
            int32_t top = UT_T7_HELP_Y0 + UT_T7_HELP_PITCH * (int32_t)k, cy = top + 5, x0 = UT_T7_HELP_SYM_X, base = top + 11;
            switch (k) {
            case 0: cv_rect(x0, cy - 2, 12, 5, note); break;
            case 1: cv_rect(x0, cy - 3, 12, 7, T_TEXT); break;
            case 2: cv_rect(x0, cy - 2, 12, 5, note); cv_rect(x0 + 12, cy - 2, 3, 5, note); break;
            case 3: cv_line(x0, cy + 4, x0 + 12, cy - 4, T_TEXT); break;
            case 4: cv_rect(x0 + 1, cy - 1, 9, 3, T_THEME); break;
            case 5: cv_frame(x0, cy - 5, 12, 11, T_TEXT); break;
            case 6: cv_rect(x0, cy - 3, 14, 7, PR_LANE); break;
            default: cv_rect(x0, cy - 4, 12, 4, PR_KEYW); cv_rect(x0, cy + 1, 7, 4, PR_KEYB); break;
            }
            cv_text_on(UT_T7_HELP_WORD_X, UT_TY(S, base), &AF_S, NAME[k], T_MID, T_BG);
            cv_text_on(UT_T7_HELP_MEAN_X, UT_TY(M, base), &AF_M, MEAN[k], grey, T_BG);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
}
static void graph_osc_list(const track_t *t, const page_t *pg)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(pg, 0, &vp);
    int32_t m, k;
    cv_oy = 0;
    if (!d || !vp || !d->names)
        return;
    m = clamp(*vp, d->min, d->max);
    for (k = -1; k <= 1; k++) {
        int32_t i = m + k;
        list_row(LIST_Y((uint32_t)(k + 1)), k == 0, i >= d->min && i <= d->max ? val_shown(d, d->names[i]) : "", T_MID, "", T_MID, 232);
    }
    (void)t;
}
static void draw_graph(void)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint16_t c = ACC;
    uint32_t sig;
    sig = graph_signature();
    if (!ui.force && sig == ui.graph_sig) {
        return;
    }
    ui.graph_sig = sig;
#if FM1_BIG_SCREEN
    fm1bs_still(pg->graph == GR_MORPH || pg->graph == GR_MACRO ? (const void *)pg : 0, ui.force);
#endif
    if (grid_on == 2)
        return;
    if (grid_on == 14)
        return;
    if (grid_on == 13) {
        graph_off(off_module(pg));
        return;
    }
    if (grid_on == 12) {
        graph_mods();
        return;
    }
    if (grid_on == 17) {
        graph_tools();
        return;
    }
    if (grid_on == 4) {
        graph_mod_new(t);
        return;
    }
    if (AREA_PIC) {
        int32_t ay, ah;
        area_rect(&ay, &ah);
        cv_begin(240, (uint32_t)ah, T_BG);
        cv_bg = T_BG;
        cv_oy = -ay;
        if (pg->graph == GR_ARP) {
            if (arp_drawn(t))
                graph_arp(t, c);
            else
                cv_rect(0, ay + ah / 2, 240, 1, T_RAISE);
        } else if (pg->graph == GR_EVENTS)
            graph_events();
        else if (pg->graph == GR_ROLL)
            graph_roll(t, c);
        else if (pg->scope == SC_SCALE || pg->graph == GR_SCALE)
            graph_scale(t, c);
        else if (pg->graph == GR_CHORD)
            graph_chord(t, c);
        else if (pg->graph == GR_BROWSE)
            graph_browse();
        else if (pg->graph == GR_PATS)
            graph_pats();
        cv_oy = 0;
        cv_blit(0, (uint32_t)ay);
        return;
    }
    if (pg->graph == GR_ROLL && grid_on == 10) {
        graph_roll_t7(t, c);
        return;
    }
    if (pg->graph == GR_SEQHELP) {
        graph_seqhelp();
        return;
    }
    if (pg->graph == GR_FXSUM) {
        graph_fxsum();
        return;
    }
    cv_begin(240, H_GRAPH, T_BG);
    cv_bg = T_BG;
    cv_oy = GOY;
    switch (pg->graph) {
    case GR_ADSR:
        graph_adsr(t, c);
        break;
    case GR_LFO:
        graph_lfo(t, c);
        break;
    case GR_ROLL:
        cv_oy = 0;
        graph_roll(t, c);
        break;
    case GR_SCALE:
        graph_scale(t, c);
        break;
    case GR_CHORD:
        cv_oy = 0;
        graph_chord(t, c);
        break;
    case GR_FX:
        graph_fx(t, c);
        break;
    case GR_MOD:
        cv_oy = 0;
        graph_mod(t, c);
        break;
    case GR_BROWSE:
        cv_oy = 0;
        graph_browse();
        break;
    case GR_OSC:
        if (grid_on == 5 && ui.hot_t && ui.hot_col == 0u) {
            graph_osc_list(t, pg);
            break;
        }
        pic_osc(t, (uint32_t)(pg->id[0] - XW_BASE), c);
        break;
    case GR_PATS:
        cv_oy = 0;
        graph_pats();
        break;
    case GR_EVENTS:
        cv_oy = 0;
        graph_events();
        break;
    case GR_MORPH:
    case GR_MACRO:
        cv_oy = 0;
        graph_morph();
        break;
    case GR_MORPHSET:
        cv_oy = 0;
        graph_morphset();
        break;
    case GR_MIDI:
        cv_oy = 0;
        graph_midi();
        break;
    case GR_MLEARN:
        cv_oy = 0;
        graph_mlearn();
        break;
    case GR_MODS:
        cv_oy = 0;
        graph_mods();
        break;
    case GR_MSTG:
        cv_oy = 0;
        graph_mstg(c);
        break;
    case GR_FILT:
        graph_filt(t, c);
        break;
    case GR_SUB:
        graph_sub(t, c);
        break;
    case GR_CYCLE:
        graph_cycle(t, c);
        break;
    case GR_ARP:
        if (arp_drawn(t)) {
            cv_oy = 0;
            graph_arp(t, c);
        } else {
            cv_oy = 0;
            graph_scope(c);
        }
        break;
#if LRRY_TEST_MODE
    case GR_TEST:
        cv_oy = 0;
        graph_test();
        break;
#endif
    default:
        if (grid_on == 1) graph_calm(ui.page);
        else { cv_oy = 0; graph_scope(c); }
        break;
    }
    cv_oy = 0;
    cv_blit(0, Y_GRAPH);
}
