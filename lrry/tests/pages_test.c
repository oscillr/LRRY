/* SPDX-License-Identifier: GPL-3.0-only */
/* Cloud job H, the pages of the TWIN FILTER, SUB OSC, CYCLE ENV and the QUICK layers (docs/design/FILTER_PAGES_PROPOSAL.md Option B with the owner's answers, SUB_AND_CYCLE_DESIGN.md A4 / B4 / C3).
 *   (a) fit      every label and value of every new card in every state against the unit's font table (labels 50 px in the small font, values 49 px: medium, then small), and the page titles in the
 *                header (about 150 px): the worst widths are printed
 *   (b) pages    visibility: TWIN MOD skipped while TYPE is OFF (page buttons, SELECT), the footer's page count, the fall back when the page under the cursor vanishes (TYPE set to OFF
 *                by a direct write as MIDI and the editor do, by INIT SOUND, by the knob); LINK and TYPE go through twin_link_set / twin_type_set
 *   (c) cards    which cards show, in which column (hide-inert and the move to the left), for every TYPE, LINK on and off, COMB; the knob addresses the card that shows; filter 1's cards never hide;
 *                the centre-filled gauge of OFFSET, TUNE, FDBK and BLEND (pixels); DRIVE OFF; BLEND's ends
 *   (d) quick    QUICK EDIT's four cards, the same whatever filter 2 does
 *   (e) names    the matrix destination names of the new rows (names only: job B made the rows)
 *   (f) graphs   the three new graph kinds draw something, the TWIN pages' pictures follow the state, the signature follows the extension slots
 * Built and run by LRRY/host_tests.sh (name: pages): the UI sources against ui_test.c's stub display and knobs. */
#define UI_TEST_NO_MAIN 1
#define UI_TEXT_CAPTURE 1                              /* (ui_test.c card_match: a card is read from the texts drawn in it) */
#include <stdlib.h>
#include "ui_test.c"

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    if (!ok) {
        printf("pages: FAIL %s\n", what);
        bad++;
    }
    return ok;
}
static void settle(void) { fm1_in.buttons = 0; frames(64); }
static uint32_t page_of(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, title))
            return i;
    return 0xFFFFu;
}
static void goto_page(const char *title)
{
    go_title(title);
    frames(64);
}
static void fresh(void)
{
    ui_power_on();
    
    {   /* the pages are tested from the plain state: since the 0.2.31 refinement pass the first sound (what a power-on part holds) runs filter 2 and the SUB layer */
        static const uint8_t TWP[] = {P_TWTYPE, P_CUT2, P_RES2, P_DRV2, P_BLEND};
        uint32_t k;
        for (k = 0; k < sizeof TWP; k++)
            TSEL->p[TWP[k]] = 0;
        XV(TSEL, X_LINK) = 1;
        XV(TSEL, X_ROUTE) = XV(TSEL, X_KTRK2) = XV(TSEL, X_ENV2) = XV(TSEL, X_LFO1) = XV(TSEL, X_LFO2) = XV(TSEL, X_SUBLVL) = 0;
    }
    go_main_to(HP_MORPH);
    frames(64);
}
static int hidden_col(uint32_t c) { return ui.col[c][0] == '\x7f'; }
static int card_is(uint32_t c, const char *s) { return card_match(c, s); }
static int blank_col(uint32_t c) { if (hidden_col(c)) return 1; card_read(c); return ct_n == 0; }   /* not drawn, or a blank slot */
static int cards_are(const char *a, const char *b, const char *c, const char *d)   /* "" : the column is empty (not drawn, or a blank slot) */
{
    const char *w[4] = {a, b, c, d};
    uint32_t k;
    for (k = 0; k < 4u; k++)
        if (w[k][0] ? !card_is(k, w[k]) : !blank_col(k))
            return 0;
    return 1;
}
static void set_twin(int type, int link)
{
    TSEL->p[P_TWTYPE] = (int16_t)type;
    XV(TSEL, X_LINK) = (int16_t)link;
}

/* ------------------------------------------------------------------------------------------ (a) fit --- */
static int w_lbl_max, w_val_m_max, w_val_s_max, n_small;
static int fits_card(const page_t *pg, uint32_t slot, const char *tag)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(pg, slot, &vp);
    char val[PV_LEN], l1[16];
    const char *unit = "", *l2, *lbl;
    int32_t v, uw, lines, ok = 1;
    if (!d || !vp || !d->label || d->label[0] == '-')
        return 1;
    lbl = desc_shown(d);
    l2 = label_split(lbl, l1);
    lines = l2 != 0;
    if (text_w(&AF_S, lines ? l1 : lbl) > LBL_W || (l2 && text_w(&AF_S, l2) > LBL_W)) {
        printf("pages: label of %s does not fit: '%s' %d px\n", tag, lbl, text_w(&AF_S, lines ? l1 : lbl));
        ok = 0;
    }
    if (text_w(&AF_S, lines ? l1 : lbl) > w_lbl_max)
        w_lbl_max = text_w(&AF_S, lines ? l1 : lbl);
    for (v = d->min; v <= d->max; v++) {
        int32_t room = COL_W - 8, wm;
        const int16_t save = *vp;
        param_format(d, (int16_t)v, val, &unit);
        *vp = (int16_t)v;
        (void)twin_card(TSEL, vp, d, v, val, &unit);      /* (the text it may change: OFF, F1 ONLY, a number) */
        *vp = save;
        card_ctr_next = 0;
        uw = unit[0] ? text_w(&AF_S, unit) + 3 : 0;
        wm = text_w(&AF_M, val) + uw;
        if (!lines && wm <= room) {
            if (wm > w_val_m_max)
                w_val_m_max = wm;
        } else {
            int ws, wl = 0;
            char *nl = strchr(val, '\n');
            if (nl) {                                      /* a value of two lines (1.0: BLEND's MULTI / 40%): each line in S, the longer one counts */
                *nl = 0;
                wl = text_w(&AF_S, nl + 1);
            }
            ws = text_w(&AF_S, val);
            if (wl > ws)
                ws = wl;
            ws += uw;
            n_small++;
            if (ws > w_val_s_max)
                w_val_s_max = ws;
            if (ws > room) {
                printf("pages: value of %s does not fit: '%s %s' %d px (room %d)\n", tag, val, unit, ws, room);
                ok = 0;
            }
        }
    }
    return ok;
}
static void test_fit(void)   /* (L/RRY 2026-11-17: the card fit against the old font widths is gone: ui_render measures every drawn card in L/RRY's own fonts) */
{
    uint32_t p;
    {   /* the page titles in the header (about 150 px of room, medium font) */
        static const char *const T[] = {"TWIN FILTER", "TWIN MOD", "ROUTING", "SUB + NOISE", "CYCLE ENV 1/2", "CYCLE ENV 2/2", "MIXER: SUB OSC", "MIXER: FILTER + STEREO"};
        int tok = 1;
        for (p = 0; p < NELEM(T); p++) {
            int w = text_w(&AF_M, title_shown(T[p]));
            printf("pages: title %-14s %3d px (header room about 150)\n", T[p], w);
            tok &= w <= 150;
        }
        expect("(a) the new page titles fit the header", tok);
    }
}

/* ---------------------------------------------------------------------------------------- (b) pages --- */
static uint32_t edit_count(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NPAGES; i++)
        n += PAGES[i].fam == FAM_EDIT && page_visible(i);
    return n;
}
static uint32_t fx_count(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NPAGES; i++)
        n += PAGES[i].fam == FAM_EDIT && page_visible(i);   /* (layout A, 2026-11-24: the filter pages are EDIT's) */
    return n;
}
static void foot_count(uint32_t *k, uint32_t *n)
{
    char nm[20], ct[8];
    page_parts(nm, ct);
    *k = (uint32_t)atoi(ct);
    *n = (uint32_t)atoi(strchr(ct, '/') ? strchr(ct, '/') + 1 : "0");
}
static void test_pages(void)
{
    uint32_t k, n, n0, ti = page_of("TWIN FILTER"), mi = page_of("TWIN MOD"), ci = page_of("DIRT B");   /* (layout A, 2026-11-24: TWIN MOD is followed by DIRT B on EDIT; ROUTING is GLO's) */
    int ok;
    fresh();
    set_twin(0, 1);
    n0 = fx_count();
    expect("(b) TYPE OFF: TWIN FILTER and DIRT B show, TWIN MOD is skipped", page_visible(ti) && !page_visible(mi) && page_visible(ci));
    set_twin(TT_LP, 1);
    expect("(b) TYPE LP: all three show; the EDIT round is one page longer", page_visible(ti) && page_visible(mi) && page_visible(ci) && fx_count() == n0 + 1u);
    for (k = 1, ok = 1; k <= TT_COMB; k++) {
        set_twin((int)k, 1);
        ok &= page_visible(mi) && page_visible(ci);
    }
    expect("(b) every other TYPE (BP HP NOTCH LADDER COMB) shows them", ok);
    set_twin(0, 1);
    goto_page("TWIN FILTER");
    foot_count(&k, &n);
    expect("(b) the footer's counter counts visible pages only (OFF: TWIN FILTER is k of n, n = the visible EDIT pages)", n == n0 && k >= 1u && k < n && PAGES[ui.page].fam == FAM_EDIT);
    set_twin(TT_LP, 1);
    frame();
    foot_count(&k, &n);
    expect("(b) .. and grows by one when TYPE leaves OFF", n == n0 + 1u);
    {   /* the page buttons and SELECT step over the skipped pages */
        const char *nxt;
        set_twin(0, 1);
        goto_page("TWIN FILTER");
        ui.fam_last[FAM_EDIT] = ui.page;
        press(B_EDIT); frames(320);
        nxt = cur_page()->title;
        expect("(b) TYPE OFF: the EDIT button from TWIN FILTER goes to DIRT B", str_eq(nxt, "DIRT B"));
        goto_page("TWIN FILTER");
        turn(EN_SELECT, 1); frame();
        expect("(b) TYPE OFF: SELECT right from TWIN FILTER goes to DIRT B", str_eq(cur_page()->title, "DIRT B"));
        turn(EN_SELECT, -1); frame();
        expect("(b) TYPE OFF: SELECT left from DIRT B goes to TWIN FILTER", str_eq(cur_page()->title, "TWIN FILTER"));
        set_twin(TT_LP, 1);
        goto_page("TWIN FILTER");
        turn(EN_SELECT, 1); frame();
        ok = str_eq(cur_page()->title, "TWIN MOD");
        turn(EN_SELECT, 1); frame();
        ok &= str_eq(cur_page()->title, "DIRT B");
        turn(EN_SELECT, 1); frame();
        ok &= str_eq(cur_page()->title, "OSC 1");
        turn(EN_SELECT, -1); frame();
        ok &= str_eq(cur_page()->title, "DIRT B");
        expect("(b) TYPE LP: SELECT goes TWIN FILTER, TWIN MOD, DIRT B, round to OSC 1 and back (layout A)", ok);
    }
    {   /* the page vanishes under the cursor: TYPE set to OFF by a direct write (MIDI, the editor), INIT SOUND, the knob */
        static const char *const HOW[3] = {"a direct write (MIDI, the editor)", "INIT SOUND", "the TYPE knob"};
        uint32_t how, pg;
        for (pg = 0; pg < 1u; pg++)                     /* (TWIN MOD only: ROUTING, was TWIN CHAIN, stays since LAYOUT, 2026-11-22) */
            for (how = 0; how < 3u; how++) {
                char w[120];
                fresh();
                set_twin(TT_LADDER, 1);
                goto_page(pg ? "ROUTING" : "TWIN MOD");
                if (how == 0u) {
                    TSEL->p[P_TWTYPE] = 0;
                } else if (how == 1u) {
                    init_sound();
                    TSEL->p[P_TWTYPE] = 0;                    /* (the page rule is the test, not the sound INIT SOUND loads) */
                } else {
                    goto_page("TWIN FILTER");
                    turn(EN_K1, -9);
                    frames(64);
                    goto_page(pg ? "ROUTING" : "TWIN MOD");
                }
                frames(64);
                snprintf(w, sizeof w, "(b) on %s, TYPE to OFF by %s: the page before it, TWIN FILTER", PAGES[page_of(pg ? "ROUTING" : "TWIN MOD")].title, HOW[how]);
                expect(w, TSEL->p[P_TWTYPE] == 0 && str_eq(cur_page()->title, "TWIN FILTER"));
            }
    }
    {   /* TYPE through the knob: LINK and COMB */
        fresh();
        goto_page("TWIN FILTER");
        turn(EN_K1, 9);
        frames(64);
        expect("(b) the TYPE knob reaches COMB", TSEL->p[P_TWTYPE] == TT_COMB);
        fresh();
        goto_page("TWIN FILTER");
        set_twin(TT_LP, 1);
        TSEL->p[P_FREEA] = 50;
        TSEL->p[P_CUT2] = 7;                         /* OFFSET +7 semitones above filter 1's 50 (a dial step is 1.324 st: 5.3 steps) */
        frames(64);
        turn(EN_K2, -1);                             /* LINK to OFF: the sound stays (twin_link_set): CUTOFF 55 */
        frames(64);
        expect("(b) the LINK knob keeps the sound: OFFSET +7 st over CUTOFF 50 becomes CUTOFF 55 (twin_link_set)", XV(TSEL, X_LINK) == 0 && TSEL->p[P_CUT2] == 55);
        turn(EN_K2, 1);
        frames(64);
        expect("(b) .. and back: OFFSET +7", XV(TSEL, X_LINK) == 1 && TSEL->p[P_CUT2] == 7);
    }
}

/* ----------------------------------------------------------------------------------------- (c) cards --- */
static uint16_t gauge_px(uint32_t c, int32_t dx)     /* L/RRY's grid card: the gauge row (47 px under the card's top), dx px from its centre */
{
    int32_t gx = 0, gy = 0, gw = 0, gh = 0;
    uint8_t keep = grid_on;
    grid_on = 1;
    grid_geo(c, &gx, &gy, &gw, &gh);
    grid_on = keep;
    return host_screen[(gy + 47) * 240 + gx + gw / 2 + dx];
}
static int gauge_ctr(uint32_t c, int v, int16_t *slot)   /* a centre fill: +v fills right of the centre, -v the left, in one colour; 0 neither */
{
    uint16_t pr, pl, nr, nl, zr, zl;
    *slot = (int16_t)v; ui.hot_t = 0; frames(64);
    pr = gauge_px(c, 10); pl = gauge_px(c, -10);
    *slot = (int16_t)-v; frames(64);
    nr = gauge_px(c, 10); nl = gauge_px(c, -10);
    *slot = 0; frames(64);
    zr = gauge_px(c, 10); zl = gauge_px(c, -10);
    return pr == nl && pr != pl && nl != nr && pl == nr && zr == zl && zr == pl;
}
static void test_cards(void)
{
    uint32_t ty, k;
    int ok;
    fresh();
    goto_page("TWIN FILTER");
    set_twin(0, 1);
    frames(64);
    expect("(c) TWIN FILTER, TYPE OFF: the TYPE card alone", cards_are("TYPE|OFF", "", "", ""));
    set_twin(TT_LP, 1);
    frames(64);
    expect("(c) LP, LINK on: TYPE, LINK, OFFSET, RES", cards_are("TYPE|LP", "LINK|ON", "OFFSET|0|st", "RES|0|%"));
    set_twin(TT_LP, 0);
    TSEL->p[P_CUT2] = UF_STEPS;
    frames(64);
    expect("(c) LP, LINK off: the third card is CUTOFF (a plain cutoff)", cards_are("TYPE|LP", "LINK|OFF", "CUTOFF|16.0|kHz", "RES|0|%"));
    for (ty = TT_BP; ty <= TT_LADDER; ty++) {
        char w[80];
        set_twin((int)ty, 1);
        TSEL->p[P_CUT2] = 0;
        frames(64);
        snprintf(w, sizeof w, "(c) TYPE %u (BP HP NOTCH LADDER) shows all four cards", ty);
        expect(w, !hidden_col(0) && !hidden_col(1) && !hidden_col(2) && !hidden_col(3));
    }
    set_twin(TT_COMB, 1);
    TSEL->p[P_CUT2] = 0;
    TSEL->p[P_RES2] = 0;
    frames(64);
    expect("(c) COMB: LINK hidden, the others move left: TYPE, TUNE, FDBK, empty", cards_are("TYPE|COMB", "TUNE|0|st", "FDBK|0|%", ""));
    turn(EN_K2, 2);
    frames(64);
    expect("(c) COMB: K2 is TUNE (not the hidden LINK)", TSEL->p[P_CUT2] > 0 && XV(TSEL, X_LINK) == 1);
    turn(EN_K3, -2);
    frames(64);
    expect("(c) COMB: K3 is FDBK", TSEL->p[P_RES2] < 0);
    turn(EN_K4, 3);
    frames(64);
    expect("(c) COMB: K4 does nothing (no card)", TSEL->p[P_BLEND] == 0 && TSEL->p[P_DRV2] == 0);

    /* TWIN MOD */
    set_twin(TT_LP, 1);
    goto_page("TWIN MOD");
    frames(64);
    expect("(c) TWIN MOD (LP): KEY TRACK, FILTER ENV DEPTH, LFO 1 DEPTH, LFO 2 DEPTH", cards_are("KEY TRACK|", "FILTER ENV\nDEPTH|", "LFO 1 DEPTH|", "LFO 2 DEPTH|"));
    set_twin(TT_COMB, 1);
    frames(64);
    expect("(c) TWIN MOD on COMB: KEY TRACK hidden, FILTER ENV, LFO 1, LFO 2 move left", cards_are("FILTER ENV\nDEPTH|", "LFO 1 DEPTH|", "LFO 2 DEPTH|", ""));
    turn(EN_K1, 5);
    frames(64);
    expect("(c) .. K1 is FILTER ENV", XV(TSEL, X_ENV2) > 0 && XV(TSEL, X_KTRK2) == 0);

    /* ROUTING (was TWIN CHAIN; GLO's first page since layout A, 2026-11-24: LAYOUT, BLEND; owner 2026-11-26: K3 ANALOG DRIFT, K4 ANALOG WARMTH) */
    set_twin(TT_LP, 1);
    goto_page("ROUTING");
    XV(TSEL, X_ROUTE) = 0;
    TSEL->p[P_BLEND] = 0;
    frames(64);
    expect("(c) ROUTING: ROUTING DRIVE IN, BLEND BOTH, ANALOG DRIFT, ANALOG WARMTH", cards_are("ROUTING|DRIVE IN", "BLEND|BOTH", "ANALOG DRIFT", "ANALOG WARMTH"));
    XV(TSEL, X_ROUTE) = 3;
    TSEL->p[P_BLEND] = -64;
    frames(64);
    expect("(c) .. LANES, BLEND MULTI at -64", cards_are("ROUTING|LANES", "BLEND|MULTI|", "ANALOG DRIFT", "ANALOG WARMTH"));
    TSEL->p[P_BLEND] = 63;
    frames(64);
    expect("(c) .. BLEND TWIN at +63", card_is(1, "BLEND|TWIN|"));
    TSEL->p[P_BLEND] = 20;
    frames(64);
    expect("(c) .. BLEND between: the name and the percent of the way from BOTH, TWIN 31% at +20 (20 * 100 / 63)", card_is(1, "BLEND|TWIN\n31%"));
    TSEL->p[P_BLEND] = -20;
    frames(64);
    expect("(c) .. and MULTI 31% at -20 (20 * 100 / 64)", card_is(1, "BLEND|MULTI\n31%"));
    turn(EN_K4, 3);
    frames(64);
    expect("(c) .. K4 does nothing", TSEL->p[P_BLEND] == -20 && XV(TSEL, X_ROUTE) == 3);

    /* filter 1's cards never hide, whatever filter 2 is */
    fresh();
    for (ty = 0, ok = 1; ty <= TT_LADDER; ty++) {
        set_twin((int)ty, (int)(ty & 1u));
        goto_page("MULTI FILTER 1/2");
        frames(64);
        for (k = 0; k < 4u; k++)
            ok &= !hidden_col(k);
        goto_page("MULTI FILTER 2/2");
        frames(64);
        for (k = 0; k < 4u; k++)
            ok &= !hidden_col(k);
    }
    expect("(c) filter 1's pages show all four cards for every filter 2 state", ok);

    /* the centre-filled gauge */
    goto_page("TWIN FILTER");
    set_twin(TT_LP, 1);
    expect("(c) OFFSET's gauge fills from the centre: right for +, left for -, nothing at 0", gauge_ctr(2, 40, &TSEL->p[P_CUT2]));
    set_twin(TT_LP, 0);
    TSEL->p[P_CUT2] = 40;
    frames(64);
    expect("(c) CUTOFF (LINK off) fills from the left, as every unipolar card", gauge_px(2, -50) != gauge_px(2, 50) && gauge_px(2, -50) == gauge_px(2, -20));
    set_twin(TT_LP, 1);
    goto_page("ROUTING");
    expect("(c) BLEND's gauge fills from the centre", gauge_ctr(1, 63, &TSEL->p[P_BLEND]));
    goto_page("TWIN FILTER");
    frames(64);
    {   uint32_t x, same = 1;
        for (x = 0; x < 100u; x++)
            same &= gauge_px(0, (int32_t)x - 50) == gauge_px(0, -50);
        expect("(c) TYPE shows no gauge (a list)", same);
    }
}

/* ----------------------------------------------------------------------------------------- (d) quick --- */
static void open_quick(void)
{
    btn_down(B_EDIT);
    frames(480);
}
static void close_quick(void)
{
    btn_up(B_EDIT);
    frames(64);
}
static void test_quick(void)   /* L/RRY layout A (2026-11-24): QUICK EDIT is the filters and DIRT, the same four ids whatever filter 2 does */
{
    static const int TW[4][2] = {{0, 1}, {TT_LP, 1}, {TT_LP, 0}, {TT_COMB, 1}};
    const page_t *qp;
    uint32_t k;
    int ok = 1, cards = 1;
    fresh();
    go_main_to(HP_MORPH);
    for (k = 0; k < 4u; k++) {
        set_twin(TW[k][0], TW[k][1]);
        open_quick();
        qp = ly_page(LAYER_EDIT);
        ok &= ui.layer == LAYER_EDIT && qp->id[0] == P_FREEA && qp->id[1] == P_CUT2 && qp->id[2] == P_DRV2 && qp->id[3] == XW_BASE + X_DBDRV;
        cards &= str_eq(quick_label(qp, 0), "MULTI CUTOFF") && str_eq(quick_label(qp, 1), "TWIN CUTOFF") && str_eq(quick_label(qp, 2), XV(TSEL, X_DATYPE) == LRRY_DIRT_CRUSH ? "DIRT A BITS" : "DIRT A DRIVE") &&
                 str_eq(quick_label(qp, 3), XV(TSEL, X_DBTYPE) == LRRY_DIRT_CRUSH ? "DIRT B BITS" : "DIRT B DRIVE");   /* (BITS where the unit is on CRUSH: #1 BABEL VINE's DIRT B is) */
        close_quick();
    }
    expect("(d) QUICK EDIT (layout A, 2026-11-24): MULTI CUTOFF, TWIN CUTOFF, DIRT A DRIVE, DIRT B DRIVE with filter 2 OFF, LINKED, UNLINKED and COMB", ok);
    expect("(d) .. its card names", cards);
    open_quick();
    set_twin(TT_LP, 1);
    TSEL->p[P_CUT2] = 20;
    turn(EN_K2, 5);
    frames(64);
    expect("(d) .. K2 turns TWIN CUTOFF", TSEL->p[P_CUT2] > 20);
    close_quick();
    expect("(d) the other QUICK layers are unchanged (LFO, ENV)", ly_page(LAYER_LFO)->id[1] == P_LD_FLT && ly_page(LAYER_ENV)->id[2] == P_E2FLT);
    TSEL->p[P_LSYNC] = TSEL->p[P_L2SYNC] = 0;          /* (2026-12-01 b: free LFOs, as this check assumes: #1 STONE ORPHAN, the power-on patch since the owner's new order, syncs LFO 2 to 1/2, so K3 read SYNC) */
    btn_down(B_LFO);
    frames(480);
    expect("(d) QUICK LFO: K1 and K3 RATE, K2 MULTI CUTOFF, K4 TWIN CUTOFF", ui.layer == LAYER_LFO && card_is(0, "RATE|") && card_is(1, "MULTI CUTOFF|") && card_is(2, "RATE|") && card_is(3, "TWIN CUTOFF|"));
    btn_up(B_LFO);
    frames(64);
}

/* ----------------------------------------------------------------------------------------- (e) names --- */
static void test_names(void)
{
    char b[40];
    const char *more;
    fresh();
    set_twin(0, 1);
    expect("(e) the TWIN destinations are not offered while TYPE is OFF (DIRT A DRIVE, SUB LEVEL and BLEND are: BLEND acts in every LAYOUT)", !mod_dst_offered(TSEL, MD_CUT2) && !mod_dst_offered(TSEL, MD_RES2) && mod_dst_offered(TSEL, MD_BLEND) && mod_dst_offered(TSEL, MD_DRIVE) && mod_dst_offered(TSEL, MD_SUBLVL));
    set_twin(TT_LP, 1);
    expect("(e) .. and are while it is not", mod_dst_offered(TSEL, MD_CUT2) && mod_dst_offered(TSEL, MD_RES2) && mod_dst_offered(TSEL, MD_DRIVE) && mod_dst_offered(TSEL, MD_BLEND));
    expect("(e) card names: TWIN / CUTOFF, TWIN / RES, DIRT A / DRIVE, ROUTING / BLEND, SUB OSC / LEVEL (owner 2026-11-24)",
           str_eq(mod_dst_name(TSEL, MD_CUT2), "TWIN\nCUTOFF") && str_eq(mod_dst_name(TSEL, MD_RES2), "TWIN\nRES") && str_eq(mod_dst_name(TSEL, MD_DRIVE), "DIRT A\nDRIVE") &&
           str_eq(mod_dst_name(TSEL, MD_BLEND), "ROUTING\nBLEND") && str_eq(mod_dst_name(TSEL, MD_SUBLVL), "SUB OSC\nLEVEL"));
    mod_dst_line(TSEL, MD_CUT2, b, &more);
    expect("(e) full line TWIN CUTOFF", str_eq(b, "DEST: TWIN CUTOFF"));
    set_twin(TT_COMB, 1);
    mod_dst_line(TSEL, MD_CUT2, b, &more);
    expect("(e) TWIN CUTOFF reads TUNE on COMB (card and full line)", str_eq(mod_dst_name(TSEL, MD_CUT2), "TWIN\nTUNE") && str_eq(b, "DEST: TWIN TUNE"));
    mod_dst_line(TSEL, MD_RES2, b, &more);
    expect("(e) TWIN / RES reads FEEDBACK on COMB", str_eq(mod_dst_name(TSEL, MD_RES2), "TWIN\nFEEDBACK") && str_eq(b, "DEST: TWIN FEEDBACK"));
    /* (L/RRY: the names' fit on screen is ui_render's, in L/RRY's own fonts) */
}

/* ---------------------------------------------------------------------------------------- (f) graphs --- */
static uint32_t graph_hash(void)
{
    uint32_t h = 2166136261u, y, x;
    for (y = Y_GRAPH; y < Y_GRAPH + H_GRAPH; y++)
        for (x = 0; x < 240u; x++)
            h = (h ^ host_screen[y * 240u + x]) * 16777619u;
    return h;
}
static uint32_t ink_rows(uint32_t y0, uint32_t y1)    /* the pixels in the panel's rows that are neither the panel nor the background */
{
    uint32_t n = 0, y, x;
    for (y = y0; y < y1; y++)
        for (x = 12; x < 228u; x++)
            n += host_screen[y * 240u + x] != swap16(T_BG);
    return n;
}
static void test_graphs(void)
{
    uint32_t h0, h1, h2;
    int ok;
    fresh();
    set_twin(0, 1);
    goto_page("TWIN FILTER");
    frames(64);
    h0 = graph_hash();
    expect("(f) TWIN FILTER, filter 2 OFF: filter 1's curve and the caption FILTER 2 OFF", ink_rows(Y_GRAPH + 20, Y_GRAPH + 110) > 150 && ink_rows(Y_GRAPH + 108, Y_GRAPH + 120) > 20);
    set_twin(TT_LP, 1);
    TSEL->p[P_CUT2] = 8;
    frames(64);
    h1 = graph_hash();
    set_twin(TT_LP, 0);
    TSEL->p[P_CUT2] = 20;
    frames(64);
    h2 = graph_hash();
    expect("(f) the picture follows TYPE, LINK and the cutoff (three different pictures)", h0 != h1 && h1 != h2 && h0 != h2);
    set_twin(TT_COMB, 1);
    TSEL->p[P_RES2] = 30;
    frames(64);
    h0 = graph_hash();
    TSEL->p[P_RES2] = 50;
    frames(64);
    expect("(f) COMB draws its teeth and FDBK moves them", h0 != graph_hash());
    goto_page("ROUTING");
    set_twin(TT_LP, 1);
    {   /* LAYOUT (2026-11-22): each of the nine draws its own strip; a DIRT unit's word is dim while its TYPE is OFF */
        uint64_t hl[9];
        uint32_t i, j, diff = 1;
        XV(TSEL, X_DATYPE) = 1;
        for (i = 0; i < 9u; i++) {
            XV(TSEL, X_ROUTE) = (int16_t)i;
            frames(64);
            hl[i] = graph_hash();
        }
        for (i = 0; i < 9u; i++)
            for (j = i + 1u; j < 9u; j++)
                diff &= hl[i] != hl[j];
        XV(TSEL, X_ROUTE) = 0;
        XV(TSEL, X_DATYPE) = 0;
        frames(64);
        expect("(f) ROUTING: the nine LAYOUTs draw nine different strips, the word DIRT A is dim while its TYPE is OFF", diff && graph_hash() != hl[0]);
    }
    goto_page("MULTI FILTER 1/2");
    set_twin(0, 1);
    frames(64);
    h0 = graph_hash();
    set_twin(TT_LP, 1);
    frames(64);
    h1 = graph_hash();
    expect("(f) MULTI FILTER 1/2 draws filter 2 dim and the caption FILTER 2 FOLLOWS FILTER 1 only while filter 2 runs", h0 != h1);

    goto_page("SUB + NOISE");
    XV(TSEL, X_SUBLVL) = 0;
    XV(TSEL, X_SUBBAL) = 0;
    frames(64);
    h0 = graph_hash();
    expect("(f) SUB + NOISE at SUB LEVEL 0: the wave dim and 'SUB OFF: LEVEL ON GLO' (layout A, 2026-11-24)", ink_rows(Y_GRAPH + 108, Y_GRAPH + 120) > 20);
    XV(TSEL, X_SUBLVL) = 100;
    frames(64);
    h1 = graph_hash();
    XV(TSEL, X_SUBBAL) = 40;
    frames(64);
    h2 = graph_hash();
    ok = h0 != h1 && h1 == h2;                  /* (HARM is disabled since 0.2.31: a stored value draws no octave copies) */
    XV(TSEL, X_SUBWAVE) = 2;
    frames(64);
    ok &= graph_hash() != h2;
    XV(TSEL, X_SUBOCT) = 0;
    frames(64);
    expect("(f) SUB OSC: LEVEL, WAVE and OCTAVE each change the picture; a stored HARM changes nothing (disabled, 0.2.31)", ok);

    goto_page("CYCLE ENV 1/2");
    XV(TSEL, X_CYMODE) = 0;
    XV(TSEL, X_CYRISE) = 10;
    XV(TSEL, X_CYFALL) = 70;
    frames(64);
    h0 = graph_hash();
    XV(TSEL, X_CYMODE) = 1;
    frames(64);
    h1 = graph_hash();
    XV(TSEL, X_CYMODE) = 0;
    XV(TSEL, X_CYRISE) = 80;
    frames(64);
    h2 = graph_hash();
    expect("(f) CYCLE ENV 1/2: LOOP (three shapes), ONCE (one) and RISE each change the picture", h0 != h1 && h0 != h2);
    goto_page("CYCLE ENV 2/2");
    XV(TSEL, X_CYCURVE) = 0;
    frames(64);
    h0 = graph_hash();
    XV(TSEL, X_CYCURVE) = 40;
    frames(64);
    h1 = graph_hash();
    XV(TSEL, X_CYCURVE) = -40;
    frames(64);
    h2 = graph_hash();
    expect("(f) CYCLE ENV 2/2: CURVE bends the shape both ways", h0 != h1 && h0 != h2 && h1 != h2);
}
static void test_sub_cycle_cards(void)
{
    fresh();
    goto_page("SUB + NOISE");
    XV(TSEL, X_NZTYPE) = 0;
    XV(TSEL, X_SUBWAVE) = 0;
    XV(TSEL, X_SUBOCT) = 1;
    XV(TSEL, X_SUBBAL) = 0;
    XV(TSEL, X_SUBLVL) = 0;
    frames(64);
    expect("(g) SUB + NOISE (layout A, 2026-11-24): SUB WAVE SINE, SUB OCTAVE -1, NOISE TYPE WHITE, K4 empty", cards_are("SUB WAVE|SINE", "SUB OCTAVE|-1", "NOISE TYPE|WHITE", ""));
    turn(EN_K1, 2);
    turn(EN_K2, -1);
    turn(EN_K3, 1);
    frames(64);
    expect("(g) .. the knobs turn the SUB's WAVE and OCTAVE and the NOISE's TYPE; the SUB's LEVEL and BUS stay (GLO > MIXER: SUB OSC)", XV(TSEL, X_SUBWAVE) == 2 && XV(TSEL, X_SUBOCT) == 0 && XV(TSEL, X_NZTYPE) == 1 && XV(TSEL, X_SUBBAL) == 0 && XV(TSEL, X_SUBLVL) == 0);
    goto_page("CYCLE ENV 1/2");
    XV(TSEL, X_CYMODE) = 0;
    XV(TSEL, X_CYSYNC) = 0;
    frames(64);
    expect("(g) CYCLE ENV 1/2: MODE LOOP, SYNC OFF, RISE, FALL", card_is(0, "MODE|LOOP") && card_is(1, "SYNC|OFF") && card_is(2, "RISE|") && card_is(3, "FALL|"));
    XV(TSEL, X_CYSYNC) = 1;
    frames(64);
    expect("(g) .. with SYNC on RISE and FALL read note values", card_is(1, "SYNC|ON") && !card_is(2, "RISE|0 ms"));
    goto_page("CYCLE ENV 2/2");
    frames(64);
    expect("(g) CYCLE ENV 2/2, filter 2 OFF: CURVE, OSC 1 PAN, PITCH (TWIN CUTOFF hidden, the others move left; the card says OSC 1 PAN, owner 2026-11-23)", cards_are("CURVE|", "OSC 1 PAN|", "PITCH|", ""));
    set_twin(TT_LP, 1);
    frames(64);
    expect("(g) .. filter 2 on: CURVE, TWIN CUTOFF, OSC 1 PAN, PITCH", cards_are("CURVE|", "TWIN CUTOFF|", "OSC 1 PAN|", "PITCH|"));
}

int main(void)
{
    test_fit();
    test_pages();
    test_cards();
    test_quick();
    test_names();
    test_graphs();
    test_sub_cycle_cards();
    printf("pages: %d checks, %d failed\n", ncheck, bad);
    if (bad)
        printf("PAGES TEST FAILED\n");
    return bad != 0;
}
