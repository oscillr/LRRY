/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY (SPEC 1.1 / 1.2 / 1.3 / 5): the SELECT knob is the select knob and never the tempo.
 *   SELECT     turned left / right on every screen (every page the UI has,
 *              stopped and playing; HOME; the menu; ABOUT and INFO; a dialog; NAME; with a layer button held): the tempo
 *              (song.g[G_BPM]) never changes. On a page of a family with sub-pages it steps to the previous / next
 *              sub-page (wrapping), the one the page button pressed again goes to; with one page it stays; HOME has
 *              its own round (HOME, its pages); in the menu it moves the row (continuously across the tabs, clamped, sweep_menu); in a dialog, NAME and a layer: nothing.
 *   TEMPO      GLO's TEMPO page: KNOB 1 is TEMPO (G_BPM) and sets it; with an external clock (CLK USB / TRS, set on the same page's
 *              KNOB 4) it is inert and shows EXT; KNOB 2 TAP: a detent either way is one tap, the BPM is the mean of the last taps.
 *   no BPM LOCK  the MENU has no such row (the tempo has no lock to keep).
 * Built and run by LRRY/host_tests.sh (name: select): the UI sources against ui_test.c's stub display and knobs. */
#define UI_TEST_NO_MAIN 1
#define UI_TEXT_CAPTURE 1                              /* (the grid cards are read from the texts drawn in them: ui_test.c card_match) */
#include "ui_test.c"

static int bad;
static int ncheck;
static uint32_t mtab_rows(uint32_t tab) { uint32_t i, n = 0; for (i = 0; i < MI_COUNT; i++) n += MI_TAB[i] == tab; return n; }   /* (the rows of a SETTINGS section: MI_TAB) */
static int expect(const char *what, int ok)
{
    ncheck++;
    if (!ok) {
        printf("select: FAIL %s\n", what);
        bad++;
    }
    return ok;
}

static int card_is(uint32_t c, const char *s)       /* the card c as drawn: its label, value and unit among the texts drawn in it (ui_test.c card_match; the cache key "LABEL|VALUE|UNIT|.." is a hash on the grid pages) */
{
    return card_match(c, s);
}

static uint32_t fam_count(uint32_t fam)             /* the visible pages of a family */
{
    uint32_t i, n = 0;
    for (i = 0; i < NPAGES; i++)
        n += PAGES[i].fam == fam && page_visible(i);
    return n;
}
static uint32_t fam_step(uint32_t from, int dir)    /* the table walk the page button's taps make (open_family) */
{
    uint32_t i = from, n;
    for (n = 0; n < NPAGES; n++) {
        i = dir > 0 ? (i + 1u) % NPAGES : (i + NPAGES - 1u) % NPAGES;
        if (PAGES[i].fam == PAGES[from].fam && page_visible(i))
            break;
    }
    return i;
}
/* HOME's round (SPEC 3.5): HOME's pages in table order (MORPH, MORPH SET, MODE, MIXER); 0.2.14: no OVERVIEW after them */
static uint32_t home_round(uint8_t *r)
{
    uint32_t i, m = 0;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_TRK && page_visible(i))
            r[m++] = (uint8_t)i;
    return m;
}
static uint32_t where(void) { return ui.page; }
static void enter(uint32_t i)
{
    ui.menu = 0; ui.confirm = 0; ui.layer = 0;
    ui.page = (uint8_t)i; page_entered();
    frames(48);
}
static void settle(void) { fm1_in.buttons = 0; frames(64); }

/* every page, stopped and playing */
static void sweep_pages(void)
{
    uint32_t i, pass, pages = 0, moved = 0, kept = 0;
    for (pass = 0; pass < 2u; pass++)
        for (i = 0; i < NPAGES; i++) {
            uint32_t n, nxt, prv;
            char w[96];
            ui_power_on();
            song.g[G_BPM] = 117;
            if (pass) song.playing = 1;
            if (!page_visible(i))
                continue;
            enter(i);
            n = fam_count(PAGES[i].fam);
            nxt = fam_step(i, 1);
            prv = fam_step(i, -1);
            pages++;
            snprintf(w, sizeof w, "%s%s", PAGES[i].title, pass ? " (playing)" : "");
            if (PAGES[i].fam == FAM_TRK) {                   /* HOME's pages: the round with HOME (sweep_home) */
                uint8_t r[8];
                uint32_t m = home_round(r), at = 0;
                while (at < m && r[at] != i)
                    at++;
                turn(EN_SELECT, 1);
                expect(w, song.g[G_BPM] == 117 && where() == r[(at + 1u) % m]);
                enter(i);
                turn(EN_SELECT, -1);
                expect(w, song.g[G_BPM] == 117 && where() == r[(at + m - 1u) % m]);
                kept++;
                continue;
            }

            turn(EN_SELECT, 1);
            expect(w, song.g[G_BPM] == 117 && !ui.menu);
            if (n > 1) {
                expect("SELECT right: the next sub-page", ui.page == nxt);
                moved++;
            } else {
                expect("SELECT right: one page only, it stays", ui.page == i);
                kept++;
            }
            turn(EN_SELECT, -1);
            expect("SELECT left: back", ui.page == i && song.g[G_BPM] == 117);
            turn(EN_SELECT, -1);
            expect("SELECT left: the previous sub-page", ui.page == (n > 1 ? prv : i) && song.g[G_BPM] == 117);
            turn(EN_SELECT, 3);                       /* several detents in a frame: still the tempo untouched */
            expect("SELECT 3 detents: tempo untouched", song.g[G_BPM] == 117);
            if (n > 1 && pass == 0u && ui.page != i) {   /* round the whole family: back where it began */
                uint32_t k;
                enter(i);
                for (k = 0; k < n; k++)
                    turn(EN_SELECT, 1);
                expect("SELECT right x pages: round the family", ui.page == i);
                for (k = 0; k < n; k++)
                    turn(EN_SELECT, -1);
                expect("SELECT left x pages: round the family", ui.page == i);
            }
        }
    printf("select: %u page screens (stopped and playing); %u stepped, %u single-page or HOME's\n", pages, moved, kept);
}

/* SELECT does what the page button pressed again does (taps of the button), family by family */
static void sweep_buttons(void)
{
    static const uint8_t BTN[] = {B_ENV, B_LFO, B_FX, B_SCL, B_EDIT, B_GLO, B_SAVE, B_ARP, B_SEQ};
    uint32_t b, i;
    for (b = 0; b < sizeof BTN; b++)
        for (i = 0; i < NPAGES; i++) {
            uint32_t sel_page;
            char w[64];
            ui_power_on();
            song.g[G_BPM] = 117;
            if (!page_visible(i) || FAM_BTN[PAGES[i].fam] != BTN[b] || fam_count(PAGES[i].fam) < 2u)
                continue;
            enter(i);
            turn(EN_SELECT, 1);
            sel_page = ui.page;
            enter(i);
            press(BTN[b]);
            snprintf(w, sizeof w, "SELECT right = the button again (%s)", PAGES[i].title);
            expect(w, ui.page == sel_page && song.g[G_BPM] == 117);
            settle();
        }
}

/* HOME has its own round (SPEC 3.5): MORPH, MORPH SET, MODE, MIXER, MORPH again (0.2.14: OVERVIEW, the old HOME screen, is no
 * longer on it); SELECT right and HOME's taps go round it the same way, SELECT left backwards */
static void sweep_home(void)
{
    static const char *const ORDER[1] = {"MORPH"};   /* (L/RRY: MORPH SET is SETTINGS > MORPH, no MODE page, one part; the MIXER is GLO's) */
    uint8_t r[8];
    uint32_t m, k, ok, c;
    ui_power_on();
    song.g[G_BPM] = 117;
    m = home_round(r);
    c = 0;
    ok = m == 1u;
    for (k = 0; ok && k < m; k++)
        ok &= str_eq(PAGES[r[k]].title, ORDER[k]);
    expect("HOME's round: MORPH alone (MORPH SET is in SETTINGS; no OVERVIEW, no MODE, no MIXER)", ok);
    {   /* ENV's last two pages are the matrix pages again (MOD 1 / MOD 2): the same slots and graph as LFO's */
        uint32_t e = 0, l = 0, n = 0, i, j;
        for (i = 0; i < NPAGES; i++) {
            n += PAGES[i].fam == FAM_ENV;
            if (PAGES[i].fam == FAM_ENV && PAGES[i].graph == GR_MOD) {
                for (j = 0; j < NPAGES; j++)
                    if (PAGES[j].fam == FAM_LFO && str_eq(PAGES[j].title, PAGES[i].title)) l = j;
                e = i;
                ok = PAGES[l].graph == GR_MOD && !memcmp(PAGES[e].id, PAGES[l].id, 4) &&
                     PAGES[e].id[1] == P_M1SRC;
                expect("ENV's MATRIX edits LFO's MATRIX slots (owner 2026-11-24: one page, slots 1..8)", ok);
            }
        }
        expect("ENV family: AMP ENV, AMP DEST, ENV 2, ENV 2 DEST, CYCLE ENV 1/2, 2/2, MATRIX (the last page)", n == 7u && str_eq(PAGES[fam_step(e, -1)].title, "CYCLE ENV 2/2"));
    }
    {   /* the classic arrangement (SPEC 2.4): each family's pages in this order (index order, the button's round) */
        static const char *const EF[] = {"AMP ENV", "AMP DEST", "ENV 2", "ENV 2 DEST", "CYCLE ENV 1/2", "CYCLE ENV 2/2", "MATRIX"};   /* (cloud job H: the CYCLE pages after ENV 2 DEST) */
        static const char *const LF[] = {"LFO 1", "LFO 1 TRIG", "LFO 1 DEST", "LFO 2", "LFO 2 TRIG", "LFO 2 DEST", "MATRIX"};
        uint32_t i, ne = 0, nl = 0, e2 = 0, l2 = 0;
        ok = 1;
        for (i = 0; i < NPAGES; i++) {
            e2 = str_eq(PAGES[i].title, "ENV 2 DEST") ? i : e2;
            l2 = str_eq(PAGES[i].title, "LFO 2 DEST") ? i : l2;
            if (PAGES[i].fam == FAM_ENV)
                ok &= ne < 7u && str_eq(PAGES[i].title, EF[ne++]);
            if (PAGES[i].fam == FAM_LFO)
                ok &= nl < 7u && str_eq(PAGES[i].title, LF[nl++]);
        }
        ok &= ne == 7u && nl == 7u && PAGES[e2].id[0] == P_E2FLT && PAGES[e2].id[1] == XW_BASE + X_ENV2 && PAGES[e2].id[2] == XW_BASE + X_E2PIT && PAGES[e2].id[3] == P_E2SHP &&   /* (owner 2026-11-23: MULTI CUTOFF, TWIN CUTOFF, PITCH, TIMBRE) */
              PAGES[l2].id[0] == XW_BASE + X_LFO2 && PAGES[l2].id[1] == XW_BASE + X_L2RES2 && PAGES[l2].id[2] == XW_BASE + X_L2FAPAN && PAGES[l2].id[3] == XW_BASE + X_L2BLD;   /* (L/RRY 1.1: the DEST pages carry the second filter's cards) */
        expect("ENV: AMP ENV, AMP DEST, ENV 2, ENV 2 DEST, CYCLE ENV 1/2, 2/2, MOD 1, MOD 2; LFO: LFO 1, 1 TRIG, 1 DEST, LFO 2, 2 TRIG, 2 DEST, MOD 1, MOD 2", ok);
    }
    expect("the harness starts on MORPH, the round's first", where() == r[0] && at_home());
    ok = 1;
    for (k = 1; k <= m; k++) {
        turn(EN_SELECT, 1);
        ok &= where() == r[(c + k) % m];
    }
    expect("SELECT right: the round of one page stays on MORPH", ok);
    for (ok = 1, k = 1; k <= m; k++) {
        turn(EN_SELECT, -1);
        ok &= where() == r[(c + m * 2u - k) % m];
    }
    expect("SELECT left: the round backwards, back to MORPH", ok && where() == r[c]);
    for (ok = 1, k = 1; k <= m; k++) {
        press(B_HOME);
        frames(64);
        ok &= where() == r[(c + k) % m];
    }
    expect("HOME tapped: the same round (MIXER, then MORPH)", ok);
    expect("HOME: tempo untouched", song.g[G_BPM] == 117);
}

/* the screens that are not pages */
static void sweep_other(void)
{
    uint32_t r, k;
    /* the menu (SETTINGS, its rows): SELECT moves the row */
    ui_power_on();
    song.g[G_BPM] = 117;
    ui.menu = 1; ui.menu_sel = (uint8_t)mtab_first(MTAB_SYSTEM); frames(48);
    for (r = 0; r < MI_COUNT; r++)
        expect("the menu has no BPM LOCK row", strcmp(MI_NAME[r], "BPM LOCK") != 0);
    r = ui.menu_sel;
    turn(EN_SELECT, 1);
    expect("menu: SELECT right moves the row down", ui.menu_sel != r && ui.menu == 1u && song.g[G_BPM] == 117);
    turn(EN_SELECT, -1);
    expect("menu: SELECT left moves it back", ui.menu_sel == r && song.g[G_BPM] == 117);
    for (k = 0; k < MI_COUNT * 2u; k++)
        turn(EN_SELECT, k & 1u ? -2 : 3);
    expect("menu: any number of turns, tempo untouched", song.g[G_BPM] == 117 && ui.menu == 1u);
    ui.menu = 2; ui.menu_scroll = 0; frames(48);
    turn(EN_SELECT, 1);
    expect("ABOUT: SELECT goes to the next section, tempo untouched, stays in ABOUT", ui.menu == 2u && ui.menu_scroll > 0u && song.g[G_BPM] == 117);
    ui.menu = 3; frames(48);
    turn(EN_SELECT, 1); turn(EN_SELECT, -1);
    expect("TEST: tempo untouched, stays in TEST", ui.menu == 3u && song.g[G_BPM] == 117);
    ui.menu = 0; frames(16);
    /* a dialog: nothing, the dialog stays */
    ui_power_on();
    song.g[G_BPM] = 117;
    enter(0);
    confirm_open(CF_CLEAR_SEQ, 0); frames(16);
    turn(EN_SELECT, 1); turn(EN_SELECT, -1);
    expect("dialog: SELECT does nothing (it stays, tempo untouched)", ui.confirm == CF_CLEAR_SEQ && song.g[G_BPM] == 117);
    ui.confirm = 0; frames(16);
    /* NAME */
    ui_power_on();
    song.g[G_BPM] = 117;
    name_open(NK_USER_SAVE, 0); frames(16);
    expect("NAME opened", name_on());
    turn(EN_SELECT, 1); turn(EN_SELECT, -1);
    expect("NAME: SELECT does nothing (it stays, tempo untouched)", name_on() && song.g[G_BPM] == 117);
}

/* SETTINGS (its sections): the list of the sections (SELECT moves it, OCT+ opens one, OCT- closes SETTINGS), a section's rows (SELECT moves the row, clamped at both ends, a row
 * without a place passed by; OCT- back to the list); ALGORITHM and PRESETS do nothing there; KNOB 1 changes the selected row's value */
static void sweep_menu(void)
{
    uint32_t r, t, i, k, ok;
    static const uint8_t VR[] = {MI_ANIM, MI_HOLD, MI_ACCEL, MI_TUNE, MI_CLICK};
    ui_power_on();
    song.g[G_BPM] = 117;
    ui.menu = 6; ui.menu_sel = (uint8_t)mtab_first(MTAB_PLAYING); frames(48);
    expect("settings: the list of the sections, the first section selected", ui.menu == 6u && menu_tab() == MTAB_PLAYING);
    for (ok = 1, t = 0; t + 1u < MTAB_LIST; t++) {      /* forward, a detent at a time: every section in order */
        turn(EN_SELECT, 1);
        ok &= ui.menu == 6u && menu_sec() == t + 1u && ui.menu_sel == mtab_first(t + 1u) + ui.menu_row[t + 1u];
    }
    expect("settings list: SELECT right visits every section in order", ok && menu_sec() == MTAB_LIST - 1u);
    turn(EN_SELECT, 1); turn(EN_SELECT, 5);
    expect("settings list: SELECT right at the last section stays there (no wrap)", ui.menu == 6u && menu_sec() == MTAB_LIST - 1u);
    for (ok = 1, t = MTAB_LIST - 1u; t > 0; t--) {     /* and back */
        turn(EN_SELECT, -1);
        ok &= ui.menu == 6u && menu_sec() == t - 1u;
    }
    expect("settings list: SELECT left visits every section backwards", ok && menu_sec() == 0u);
    turn(EN_SELECT, -1); turn(EN_SELECT, -7);
    expect("settings list: SELECT left at the first section stays there (no jump to the last)", ui.menu == 6u && menu_sec() == 0u);
    turn(EN_SELECT, 3);
    expect("settings list: 3 detents in a frame move 3 sections", menu_sec() == 3u && song.g[G_BPM] == 117);
    press(B_OCTUP); frames(8);
    expect("settings list: OCT+ opens the section (its rows)", ui.menu == 1u && menu_tab() == MTAB_MODULES && menu_shown(ui.menu_sel));
    press(B_OCTDN); frames(8);
    expect("settings: OCT- from a section goes back to the list, the same section selected", ui.menu == 6u && menu_sec() == MTAB_MODULES);
    for (t = 0; t < MTAB_LIST; t++) {
        uint32_t f = mtab_first(t), e = mtab_end(t), nv = 0, vis[MI_COUNT];
        for (r = f; r < e; r++)
            if (menu_shown(r))
                vis[nv++] = r;
        ui.menu = 6; ui.menu_sel = (uint8_t)(f + ui.menu_row[t]);
        press(B_OCTUP); frames(8);
        ui.menu_sel = (uint8_t)vis[0]; ui.menu_row[t] = (uint8_t)(vis[0] - f);
        for (ok = 1, k = 0; k + 1u < nv; k++) {            /* forward, a detent at a time, every shown row of the section */
            turn(EN_SELECT, 1);
            ok &= ui.menu_sel == vis[k + 1u] && ui.menu == 1u && menu_tab() == t;
        }
        turn(EN_SELECT, 1); turn(EN_SELECT, 5);
        ok &= ui.menu_sel == vis[nv - 1u];                 /* the last row: no wrap, no next section */
        expect(MTAB_NAME[t], ok && menu_tab() == t);
        for (ok = 1, k = nv - 1u; k > 0; k--) {            /* and back */
            turn(EN_SELECT, -1);
            ok &= ui.menu_sel == vis[k - 1u] && ui.menu == 1u && menu_tab() == t;
        }
        turn(EN_SELECT, -1); turn(EN_SELECT, -7);
        expect("  .. SELECT right to the last row (stays), left to the first row (stays), each shown row in order, the section never left", ok && ui.menu_sel == vis[0]);
        if (nv > 3u) {
            turn(EN_SELECT, 3);
            expect("  .. 3 detents in a frame move 3 rows", ui.menu_sel == vis[3]);
        }
    }
    ui.menu = 1; ui.menu_sel = (uint8_t)mtab_first(MTAB_SYSTEM); frames(8);
    /* ALGORITHM and PRESETS: nothing in the menu, wherever the selection is */
    for (i = 0; i < 4u; i++) {
        static const uint8_t AT[4] = {0, MI_HOLD, MI_TEST, MI_COUNT - 1u};
        uint32_t sel = AT[i], prefs = ui_prefs, sk = 0u;
        if (MI_TAB[sel] >= MTAB_COUNT)
            continue;
        ui.menu = 1; ui.menu_sel = (uint8_t)sel; frames(4);
        turn(EN_ALGO, 1); turn(EN_ALGO, -1); turn(EN_ALGO, 3);
        turn(EN_PRESET, 1); turn(EN_PRESET, -1); turn(EN_PRESET, 4);
        expect("menu: ALGORITHM and PRESETS are inert (no row, no tab, no value, no part, no sound)",
               ui.menu_sel == sel && ui.menu == 1u && ui_prefs == prefs && 0u == sk && song.g[G_BPM] == 117);
    }
    /* KNOB 1 changes the selected row's value, and only that row's */
    for (i = 0; i < sizeof VR; i++) {
        uint32_t v, w[MI_COUNT], j, other = 1;
        ui.menu = 1; ui.menu_sel = VR[i]; frames(4);
        for (j = 0; j < MI_COUNT; j++)
            w[j] = menu_valued(j) ? menu_get(j) : 0u;
        v = menu_get(VR[i]);
        turn(EN_K1, 1);
        if (menu_get(VR[i]) == v)                              /* at its top: the other way */
            turn(EN_K1, -1);
        for (j = 0; j < MI_COUNT; j++)
            other &= j == VR[i] || !menu_valued(j) || menu_get(j) == w[j];
        expect(MI_NAME[VR[i]], menu_get(VR[i]) != v && other && ui.menu_sel == VR[i] && ui.menu == 1u);
    }
    ui.menu = 0; frames(16);
}

/* a layer button held: SELECT is nobody's (not the tempo, not the page) */
static void sweep_layers(void)
{
    static const uint8_t LB[] = {B_GLO, B_EDIT, B_SEQ, B_REC, B_LFO, B_ENV, B_ARP, B_FX};   /* (ui_layer.c LAYERS: the buttons that open a layer; SCL has none) */
    uint32_t l;
    for (l = 0; l < sizeof LB; l++) {
        uint32_t pg;
        ui_power_on();
        song.g[G_BPM] = 117;
        enter(page_first(FAM_ENV));
        pg = ui.page;
        btn_down(LB[l]);
        frames(1200);                                    /* held past the threshold: the layer is open */
        turn(EN_SELECT, 1); turn(EN_SELECT, -2);
        expect("layer held: tempo untouched", song.g[G_BPM] == 117);
        expect("layer held: SELECT turns no page", ui.page == pg);
        btn_up(LB[l]);
        frames(64);
        turn(EN_SELECT, 0);
        expect("layer let go: the held-back turns do not land later", song.g[G_BPM] == 117 && ui.page == pg);
        settle();
    }
}

/* TEMPO (0.2.18): the TEMPO page KNOB 1 CLK, KNOB 2 TEMPO, KNOB 3 TAP, KNOB 4 SWG */
static void test_tempo(void)
{
    char val[8];
    const char *unit;
    int16_t b0;
    uint32_t c, glo1 = page_first(FAM_GLO), ck = 0, i, g0;
    ui_power_on();
    for (i = 0; i < NPAGES; i++)
        ck = PAGES[i].fam == FAM_SEQ && str_eq(PAGES[i].title, "TEMPO") ? i : ck;   /* (owner 2026-11-24: SEQ's page after STEP, was GLO's) */
    {   /* (2026-11-27: layout A, owner 2026-11-24: "you select what route you use, and then you adjust how you use those routes"; the master stages last) */
        static const char *const G[] = {"ROUTING", "MIXER: OSC 1", "MIXER: OSC 2", "MIXER: SUB OSC", "MIXER: NOISE", "MIXER: RING", "MIXER: DIRT A", "MIXER: DIRT B",
                                        MASTER_PAGE_TITLE, "VOICE 1/2", "VOICE 2/2"};
        uint32_t m = 0, k, ok = 1, p = glo1;
        for (k = 0; k < sizeof G / sizeof G[0]; k++) {
            while (p < NPAGES && PAGES[p].fam != FAM_GLO)
                p++;                                  /* (the FX pages sit between in the table; each family is its own round) */
            ok &= p < NPAGES && str_eq(PAGES[p].title, G[k]);
            m += k >= 1u && k <= 7u && p < NPAGES && PAGES[p].graph == GR_SMIX && PAGES[p].scope == SC_TRACK;
            p++;
        }
        for (k = 0; k < NPAGES; k++)
            if (str_eq(PAGES[k].title, MASTER_PAGE_TITLE))
                ok &= PAGES[k].scope == SC_GLOBAL && PAGES[k].id[0] == GP_TPAN + 0u && PAGES[k].id[1] == GP_TPAN + 1u && PAGES[k].id[2] == G_WD && PAGES[k].id[3] == G_BM;
            else if (str_eq(PAGES[k].title, "MODULES") || str_eq(PAGES[k].title, "MIDI") || str_eq(PAGES[k].title, "MIDI LEARN"))
                ok &= PAGES[k].fam == FAM_GLO && !page_visible(k);
        expect("GLO's pages in order (layout A, owner 2026-11-24): ROUTING, MIXER: OSC 1, OSC 2, SUB OSC, NOISE, RING, DIRT A, DIRT B (the mixer graph), MIXER: FILTER + STEREO (GLOBAL: K1 K2 the filters' pans, K3 WIDTH, K4 BASS MONO), VOICE 1/2, VOICE 2/2; MODULES, MIDI, MIDI LEARN are SETTINGS rows (hidden); TEMPO is SEQ's page after STEP: CLK, TEMPO, TAP (K3), SWG",
               ok && m == 7u && ck == page_first(FAM_SEQ) + 1u && str_eq(PAGES[page_first(FAM_SEQ)].title, "STEP") && PAGES[ck].id[0] == G_CLOCK && PAGES[ck].id[1] == G_BPM &&
               PAGES[ck].id[TEMPO_TAP_SLOT] == 0xFFu && TEMPO_TAP_SLOT == 2u && PAGES[ck].id[3] == G_SWING && PAGES[ck].scope == SC_GLOBAL && PAGES[ck].graph == GR_TEMPO);
    }
    {
        uint32_t n = 0, gl = 0, fx = 0;
        for (i = 0; i < NPAGES; i++) {
            n += PAGES[i].graph == GR_GLO;
            gl += PAGES[i].fam == FAM_GLO && PAGES[i].scope == SC_GLOBAL;
            fx += PAGES[i].fam == FAM_FX && PAGES[i].scope == SC_GLOBAL;
        }
        expect("  .. no page draws GR_GLO (the hold-GLO layer only); GLO's one SC_GLOBAL page is MIXER: FILTER + STEREO; the effect pages are FX's (the patch's: CHORUS, DELAY x2, REVERB 1/2, REVERB 2/2 = 5)", n == 0u && gl == 1u && fx == 5u);
    }
    for (i = 0, g0 = 0; i < NPAGES; i++)
        g0 += PAGES[i].scope == SC_TEST || PAGES[i].graph == GR_TEST || str_eq(PAGES[i].title, "TEST");
    expect("  .. no page named TEST or of its kind is in the table at all", g0 == 0u);
    expect("the label is TEMPO", str_eq(GP[G_BPM].label, "TEMPO"));
    {
        uint32_t i, c, n = 0;
        for (i = 0; i < NPAGES; i++)
            for (c = 0; c < 4u; c++)
                n += PAGES[i].scope == SC_GLOBAL && PAGES[i].id[c] == G_BPM;
        expect("no other page holds G_BPM", n == 1u);
    }
    press(B_GLO);                                    /* the first tap of GLO */
    expect("GLO tapped from HOME: the first page of GLO, ROUTING", ui.page == glo1 && str_eq(cur_page()->title, "ROUTING"));
    settle();
    enter(ck);                                       /* the clock page */
    b0 = song.g[G_BPM];
    expect("CLK AUTO (the default since 0.2.14), no clock arriving: the internal clock", song.g[G_CLOCK] == CLK_AUTO && clock_src() == 0u);
    turn(EN_K2, 3);
    expect("KNOB 2 right x3: TEMPO +3", song.g[G_BPM] == b0 + 3);
    turn(EN_K2, -5);
    expect("KNOB 2 left x5: TEMPO -2 from the start", song.g[G_BPM] == b0 - 2);
    turn(EN_K2, 1000);
    expect("KNOB 2 clamps at 240", song.g[G_BPM] == 240);
    turn(EN_K2, -1000);
    expect("KNOB 2 clamps at 40", song.g[G_BPM] == 40);
    song.g[G_BPM] = 100;
    turn(EN_K4, 1); turn(EN_K3, 0);
    expect("KNOB 3, 3 are not the tempo", song.g[G_BPM] == 100);
    param_format(&GP[G_BPM], 100, val, &unit);
    expect("INT clock: the card shows 100 BPM", str_eq(val, "100") && str_eq(unit, "BPM"));
    for (c = 1; c <= 3u; c++) {              /* USB, TRS, AUTO locked on USB */
        song.g[G_CLOCK] = (int16_t)c;
        midi_clock.lock = (uint8_t)(c == CLK_AUTO);
        song.g[G_BPM] = 100;
        turn(EN_K2, 7); turn(EN_K2, -3);
        expect("external clock: KNOB 2 is inert", song.g[G_BPM] == 100);
        param_format(&GP[G_BPM], 100, val, &unit);
        expect("external clock: the card shows EXT", str_eq(val, "EXT") && str_eq(unit, ""));
        turn(EN_SELECT, 1); turn(EN_SELECT, -1);
        expect("external clock: SELECT leaves it", song.g[G_BPM] == 100);
        draw_columns();
    }
    midi_clock.lock = 0;
    param_format(&GP[G_BPM], 100, val, &unit);
    expect("AUTO, the clock gone: numbers again", str_eq(val, "100"));
    song.g[G_CLOCK] = 0;
    param_format(&GP[G_BPM], 100, val, &unit);
    expect("INT again: numbers", str_eq(val, "100"));
    turn(EN_K2, 1);
    expect("INT again: KNOB 2 edits", song.g[G_BPM] == 101);
    /* KNOB 3 TAP: each detent, either way, one tap; 2 s of rest start over; the tempo is the mean of the last 4 taps */
    song.g[G_BPM] = 90; song.g[G_SWING] = 0;
    frames(2200);
    turn(EN_K3, 1);
    expect("TAP: the first tap alone changes nothing", song.g[G_BPM] == 90 && ui.tap_n == 1u);
    fm1_ms += 484; turn(EN_K3, -1);                  /* 500 ms after the first, turned the other way */
    expect("TAP: a second tap (the other direction) 500 ms later: 120 BPM", song.g[G_BPM] == 120 && ui.tap_n == 2u);
    fm1_ms += 484; turn(EN_K3, 1);
    fm1_ms += 484; turn(EN_K3, 1);
    expect("TAP: four taps 500 ms apart: still 120", song.g[G_BPM] == 120 && ui.tap_n == 4u);
    fm1_ms += 384; turn(EN_K3, 1);                   /* 400 ms: the last four taps are 500, 500, 400 apart */
    expect("TAP: the fifth tap, 400 ms after the fourth: the mean of the last 4 taps (3 intervals in 1400 ms = 129 BPM)", song.g[G_BPM] == 129 && ui.tap_n == 4u);
    expect("  .. the card shows the BPM while tapping", tempo_tapping() == 4u);
    draw_columns();
    fm1_ms += 2100;
    expect("  .. 2 s later the card is TAP again", tempo_tapping() == 0u);
    b0 = song.g[G_BPM];
    turn(EN_K3, 1);
    expect("TAP: after the 2 s a new run starts, one tap changes nothing", song.g[G_BPM] == b0 && ui.tap_n == 1u);
    fm1_ms += 584; turn(EN_K3, 1);
    expect("  .. the next 600 ms later: 100 BPM", song.g[G_BPM] == 100 && ui.tap_n == 2u);
    turn(EN_K3, 40);
    expect("  .. a fast twist is one tap per frame, not one per detent", ui.tap_n == 3u);
    song.g[G_BPM] = 100; frames(2200);
    song.g[G_CLOCK] = 1;
    ui.msg_t = 0;
    turn(EN_K3, 1); fm1_ms += 484; turn(EN_K3, 1);
    draw_columns();
    expect("TAP with an external clock: the TEMPO and TAP cards are not drawn, CLOCK and SWING take K1 and K2; K3 does nothing and says nothing", song.g[G_BPM] == 100 && !ui.msg_t &&
           ui.col[2][0] == 0x7f && ui.col[3][0] == 0x7f && ui.col[0][0] != 0x7f && card_is(1, "SWING|"));   /* (T0227: CLOCK and SWING move left: K1, K2) */
    song.g[G_CLOCK] = 0;
    g0 = (uint32_t)song.g[G_SWING];
    turn(EN_K4, 4);
    expect("TEMPO KNOB 4 is SWING", (uint32_t)song.g[G_SWING] != g0);
    /* KNOB 1 CLK (moved here from the MIDI page): INT / USB / TRS, a detent a step, clamped; the tempo and the MIDI settings untouched */
    song.g[G_BPM] = 100; song.g[G_ROUTE] = 0; song.g[G_CLOCK] = 0;
    turn(EN_K1, 1);
    expect("TEMPO KNOB 1 CLK right: USB", song.g[G_CLOCK] == 1);
    turn(EN_K1, 1);
    expect("  .. right again: TRS", song.g[G_CLOCK] == 2);
    turn(EN_K1, 3);
    expect("  .. clamps at TRS", song.g[G_CLOCK] == 2);
    draw_columns();
    turn(EN_K1, -1);
    expect("  .. left: USB", song.g[G_CLOCK] == 1);
    turn(EN_K1, -4);
    expect("  .. left: INT (clamped), the tempo and MIDI IN untouched", song.g[G_CLOCK] == 0 && song.g[G_ROUTE] == 0 && song.g[G_BPM] == 100);
    /* the keys play notes on the TEMPO page (the page is not a layer) */
    frames(48);
    expect("TEMPO: the keys are notes (no layer, no kb_lock)", kb_lock == 0u && !ui.layer);
    key_down(3);
    expect("  .. a key held plays a note and is no layer key", !((kb_layer >> 3) & 1u) && kb_note[3] != KB_SILENT && gates() > 0u);
    key_up(3);
}

/* GLO's pages (layout A, owner 2026-11-24; re-based 2026-11-27): a tap of GLO opens ROUTING, the MIXER pages follow (one a source), then MIXER: FILTER + STEREO, VOICE 1/2, VOICE 2/2.
 * Hold GLO: QUICK GLO, the four levels (ui_layer.c LY_GLO: OSC 1, OSC 2, SUB, NOISE), over any page; its keys stay notes. TEMPO is SEQ's page */
static uint32_t pg_named(const char *t)                /* the page with this title (NPAGES: none) */
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, t); i++)
        ;
    return i;
}
static void test_glo_page(void)
{
    uint32_t glo1 = page_first(FAM_GLO), tp = page_first(FAM_SEQ) + 1u, mx1 = glo1 + 1u;
    int16_t lvl;
    ui_power_on();
    song.g[G_BPM] = 117;
    go_title("AMP ENV");
    frames(48);
    press(B_GLO);
    frames(48);
    expect("GLO tapped: its first page, ROUTING, no layer held, the keys are the page's (kb_lock 0)",
           ui.page == glo1 && !ui.layer && kb_lock == 0u && str_eq(cur_page()->title, "ROUTING"));
    enter(mx1);
    frames(48);
    expect("  .. MIXER: OSC 1 (the mixer graph): its three cards LEVEL, PAN, BUS", cur_page()->graph == GR_SMIX && !card_hidden(0) && !card_hidden(1) && !card_hidden(2));
    lvl = XV(TSEL, X_O1LVL);
    turn(EN_K1, -2);
    expect("  .. K1 on the page: OSC 1 LEVEL", XV(TSEL, X_O1LVL) == lvl - 2);
    XV(TSEL, X_O1LVL) = lvl;
    enter(tp);
    frames(48);
    expect("  .. TEMPO (SEQ's): the keys are notes", cur_page()->graph == GR_TEMPO && ui.page == tp);
    key_down(1);                                         /* F#3 plays a note */
    frames(48);
    expect("  .. F#3 held: it plays a note (no layer key)", !((kb_layer >> 1) & 1u) && kb_note[1] != KB_SILENT && gates() > 0u);
    key_up(1);
    frames(48);
    key_down(10);                                        /* D4: no MIDI LEARN */
    frames(48); key_up(10); frames(48);
    expect("  .. D4: no MIDI LEARN here", !ui.ml.on);
    /* the QUICK GLO layer (hold GLO) over TEMPO: K1 OSC 1 LEVEL, K2 OSC 2 LEVEL, K3 SUB LEVEL, K4 NOISE LEVEL (ui_layer.c LY_GLO) */
    btn_down(B_GLO); frames(640);
    expect("GLO held: the QUICK GLO layer over TEMPO", ui.layer == LAYER_GLO && cur_page()->graph == GR_TEMPO);
    expect("  .. the layer's cards are four LEVEL cards", !card_hidden(0) && !card_hidden(1) && !card_hidden(2) && !card_hidden(3));
    lvl = XV(TSEL, X_O1LVL);
    turn(EN_K1, -5);
    expect("KNOB 1: OSC 1 LEVEL, set from the panel", XV(TSEL, X_O1LVL) == lvl - 5);
    lvl = XV(TSEL, X_NZLVL);
    turn(EN_K4, 7);
    expect("KNOB 4: NOISE LEVEL", XV(TSEL, X_NZLVL) == lvl + 7);
    expect("  .. the layer is open, the tempo untouched, the keys still notes", ui.layer == LAYER_GLO && song.g[G_BPM] == 117 && kb_lock == 0u);
    frames(48);
    btn_up(B_GLO);
    frames(64);
    expect("  .. let go: the layer is closed, TEMPO is back", !ui.layer && ui.page == tp);
    frames(600);                                         /* (the layer's hold: the knobs are quiet a moment after it) */
    {   /* the round of the visible GLO pages: the table's GLO pages in order, the ones the patch hides left out (a DIRT unit OFF hides its MIXER page); MODULES, MIDI, MIDI LEARN never */
        uint32_t want[16], nw = 0, i, ok = 1;
        for (i = glo1; i < NPAGES; i++)
            if (PAGES[i].fam == FAM_GLO && page_visible(i) && nw < 16u)
                want[nw++] = i;
        for (i = 0; i < nw; i++)
            ok &= !str_eq(PAGES[want[i]].title, "MODULES") && !str_eq(PAGES[want[i]].title, "MIDI") && !str_eq(PAGES[want[i]].title, "MIDI LEARN");
        enter(glo1);
        for (i = 1; i <= nw; i++) {
            turn(EN_SELECT, 1);
            frames(48);
            ok &= ui.page == want[i % nw] && kb_lock == 0u && song.g[G_BPM] == 117;
        }
        expect("SELECT right round: ROUTING, the MIXER pages, MIXER: FILTER + STEREO, VOICE 1/2, VOICE 2/2, back to ROUTING; MODULES, MIDI, MIDI LEARN and the effect pages (FX's) are not in it",
               ok && nw >= 9u && str_eq(PAGES[want[nw - 1u]].title, "VOICE 2/2"));
        enter(pg_named("REVERB 1/2"));
        song.g[G_RTYPE] = 2;
        turn(EN_SELECT, 1);
        frames(48);
        expect("  .. in the FX family: REVERB 1/2, then REVERB 2/2 (always there since 2026-11-23: its MIX), whatever the TYPE", str_eq(cur_page()->title, "REVERB 2/2"));
        turn(EN_SELECT, 1);
        frames(48);
        expect("  .. then round to CHORUS (FX is only the effects)", str_eq(cur_page()->title, "CHORUS"));
        enter(tp);
    }
    ui.menu = 1;
    frames(48);
    expect("  .. the menu over it: the keys play", kb_lock == 0u);
    ui.menu = 0;
    frames(48);
}

/* L/RRY 0.1: TEST (was INFO) and ABOUT open with KNOB 1 turned right as well as OCT+; OCT- closes them (on TEST KNOB 1 is MORPH, both ways; in ABOUT, 0.2.9,
 * KNOB 1 scrolls and SELECT goes between its sections); CALIBRATION (a setup) still takes OCT+ only */
static void sweep_readonly(void)
{
    ui_power_on();
    ui.menu = 1; ui.menu_sel = MI_TEST; frames(8);
    expect("the item is called TEST", str_eq(MI_NAME[MI_TEST], "TEST") && MI_TAB[MI_TEST] == MTAB_SYSTEM);
    turn(EN_K1, 1);
    expect("TEST: KNOB 1 right does not open it (the knobs only change values)", ui.menu == 1u && ui.menu_sel == MI_TEST);
    press(B_OCTUP);
    expect("TEST: OCT+ opens it", ui.menu == 3u);
    turn(EN_K1, 2);
    expect("  .. KNOB 1 right: stays (it is MORPH there)", ui.menu == 3u);
    turn(EN_K1, -1);
    expect("  .. KNOB 1 left: stays too (MORPH goes both ways); OCT- is the way back", ui.menu == 3u);
    press(B_OCTDN);
    expect("  .. OCT-: back to the section, TEST still the row", ui.menu == 1u && ui.menu_sel == MI_TEST);
    press(B_OCTUP);
    expect("  .. OCT+ still opens it", ui.menu == 3u);
    press(B_OCTDN);
    expect("  .. OCT- closes it", ui.menu == 1u);
    ui.menu_sel = MI_ABOUT; frames(4);
    turn(EN_K1, 1);
    expect("ABOUT: KNOB 1 right does not open it", ui.menu == 1u && ui.menu_sel == MI_ABOUT);
    press(B_OCTUP);
    expect("ABOUT: OCT+ opens it", ui.menu == 2u && ui.menu_scroll == 0u);
    {   /* 0.2.9 (the owner): KNOB 1 scrolls down and up, SELECT right / left the next / previous section, PRESETS and KNOB 2..4 nothing */
        uint32_t s1, s2, s3, s4, max = (uint32_t)menu_scroll_max(), ok = 1;
        turn(EN_K1, 2);
        s1 = ui.menu_scroll;
        turn(EN_K1, -1);
        ok &= ui.menu == 2u && s1 == 36u && ui.menu_scroll == 18u;
        turn(EN_K1, -5);
        ok &= ui.menu == 2u && ui.menu_scroll == 0u;     /* (at the top: the animation; KNOB 1 left stays in ABOUT) */
        turn(EN_K1, 2000);
        ok &= ui.menu_scroll == max;                      /* (bounded) */
        expect("  .. KNOB 1 scrolls: right down 18 px a detent, left up, bounded at the top (the animation) and the end; it never leaves ABOUT", ok);
        ui.menu_scroll = 0;
        turn(EN_SELECT, 1); s1 = ui.menu_scroll;
        turn(EN_SELECT, 1); s2 = ui.menu_scroll;
        turn(EN_SELECT, 1); s3 = ui.menu_scroll;
        turn(EN_SELECT, 1); s4 = ui.menu_scroll;
        ok = s1 == 1u && (int32_t)s2 == (about_sec[0] < (int32_t)max ? about_sec[0] : (int32_t)max) &&
             (int32_t)s3 == (about_sec[1] < (int32_t)max ? about_sec[1] : (int32_t)max) && s4 == s3 && s3 > s2;
        turn(EN_SELECT, -1);
        ok &= ui.menu_scroll == s2;
        turn(EN_SELECT, -3);
        ok &= ui.menu_scroll == 0u && ui.menu == 2u;
        expect("  .. SELECT right: the information, CREDITS, LICENSES (then stays); left back to the animation, no wrap", ok);
        ui.menu_scroll = s2;
        turn(EN_PRESET, 3); turn(EN_K2, 2); turn(EN_K3, -2); turn(EN_K4, 1); turn(EN_ALGO, 1);
        expect("  .. PRESETS, ALGORITHM, KNOB 2..4: nothing (no scroll, no way back)", ui.menu == 2u && ui.menu_scroll == s2);
    }
    press(B_OCTDN);
    expect("  .. OCT-: back to the section", ui.menu == 1u && ui.menu_sel == MI_ABOUT);
    press(B_OCTUP);
    expect("  .. OCT+ still opens it", ui.menu == 2u && ui.menu_scroll == 0u);
    press(B_OCTDN);
    ui.menu = 0; frames(8);
}

/* 0.2.9 (the owner: "hide the step strip except on sequencer pages"): the footer's step bars only on SEQ's pages (STEP, AUTOMATION) and the SEQ TOOLS
 * layer; elsewhere the footer is not redrawn for a changed step or the playhead */
#define SEQ_STRIP(pg) (PAGES[pg].fam == FAM_SEQ && PAGES[pg].graph != GR_ROLL && PAGES[pg].graph != GR_SEQHELP)
static void sweep_footstrip(void)
{
    uint32_t pg, ok = 1, seq = 0;
    ui_power_on();
    for (pg = 0; pg < NPAGES; pg++) {
        ui.page = (uint8_t)pg;
        ok &= foot_steps() == SEQ_STRIP(pg);
        seq += foot_steps();
    }
    go_main_to(HP_MORPH);
    ok &= !foot_steps();
    ui.layer = LAYER_SEQ;
    ok &= foot_steps() != 0;
    ui.layer = 0;
    expect("footer: the step strip on SEQ's PARAMETER LOCKS and TEMPO pages (TEMPO is SEQ's since layout A, 2026-11-24; item 118: not on STEP, whose roll shows its steps, nor SEQUENCER HELP) and SEQ TOOLS; not on HOME, not on any other page", ok && seq == 2u);
    {   /* 0.2.9: the ARP pages show it too, while the part's arp MODE is SEQUENCER (AM_SEQ); the playhead is the arp's own step */
        uint32_t arp = 0, none = 1, five = 1;
        TSEL->p[P_AMODE] = AM_SEQ;
        TSEL->p[P_SLEN] = 16;
        for (pg = 0; pg < NPAGES; pg++) {
            ui.page = (uint8_t)pg;
            ok &= foot_steps() == (SEQ_STRIP(pg) || PAGES[pg].fam == FAM_ARP);
            arp += PAGES[pg].fam == FAM_ARP && foot_steps();
        }
        go_main_to(HP_MORPH);
        ok &= !foot_steps();
        TSEL->p[P_AMODE] = AM_UP;
        for (pg = 0; pg < NPAGES; pg++) {
            ui.page = (uint8_t)pg;
            ok &= foot_steps() == SEQ_STRIP(pg);
        }
        go_title("ARP 1/3");
        TSEL->p[P_AMODE] = AM_SEQ;
        TSEL->nheld = 0; TSEL->arp_idx = 0xFFFFFFFFu; song.playing = 0; TSEL->seq_idx = 9;
        none &= foot_playhead(TSEL) == 0xFFu;                          /* no key held: no playhead (the sequencer's seq_idx is not it) */
        TSEL->nheld = 1; TSEL->arp_idx = 21;
        five &= foot_playhead(TSEL) == 5u;                              /* 21 % 16: the arp's own step, with PLAY stopped */
        song.playing = 1;
        five &= foot_playhead(TSEL) == 5u;                              /* (seq_idx 9 is not what the arp plays) */
        go_title("STEP");
        none &= foot_playhead(TSEL) == 9u;                              /* SEQ's pages: the sequencer's step, as before */
        song.playing = 0;
        none &= foot_playhead(TSEL) == 0xFFu;
        TSEL->nheld = 0; TSEL->p[P_AMODE] = AM_OFF;
        expect("footer: the ARP pages show the strip only with MODE SEQUENCER, and mark the arp's own step (arp_idx % LEN)", ok && arp == 3u && none && five);
    }
    go_title("AMP ENV");
    frame();
    {
        uint32_t s0 = ui.foot_sig;
        TSEL->step[3].time = TSEL->step[3].time == ST_REST ? ST_NOTE : ST_REST;   /* (a step changed) */
        ui.force = 0;
        draw_foot();
        expect("  AMP ENV: a changed step does not redraw the footer (its signature has no steps there)", ui.foot_sig == s0);
        go_title("STEP");
        frame();
        s0 = ui.foot_sig;
        TSEL->step[3].time = TSEL->step[3].time == ST_REST ? ST_NOTE : ST_REST;
        ui.force = 0;
        draw_foot();
        expect("  STEP (item 118: the roll shows its steps itself, the footer is the shared one): a changed step does not redraw the footer", ui.foot_sig == s0);
        go_page(GR_EVENTS);
        frame();
        s0 = ui.foot_sig;
        TSEL->step[3].time = TSEL->step[3].time == ST_REST ? ST_NOTE : ST_REST;
        ui.force = 0;
        draw_foot();
        expect("  PARAMETER LOCKS (a SEQ page with the step strip): a changed step redraws it", ui.foot_sig != s0);
    }
}

/* 0.2.9: REC is the HOLD switch on every page but the sequencer's (arp on: OFF <-> ARP; arp off: OFF <-> ALL); on SEQ's pages (STEP, AUTOMATION) it records as ever */
static void sweep_rec_hold(void)
{
    ui_power_on();
    song.rec = 0;
    go_title("AMP ENV");
    TSEL->p[P_AMODE] = AM_OFF;
    TSEL->p[P_AHOLD] = 0;
    press(B_REC);
    frames(600);
    expect("REC, arp off, an ordinary page: HOLD switch OFF -> ALL, nothing armed", rec_is_hold() && TSEL->p[P_AHOLD] == 2 && msg_is("HOLD ON") && song.rec == 0u);
    press(B_REC);
    frames(600);
    expect("  .. ALL -> OFF", TSEL->p[P_AHOLD] == 0 && msg_is("HOLD OFF"));
    song.rec = 1u;
    press(B_REC);
    frames(600);
    expect("  .. an armed recording stays armed while REC switches HOLD", song.rec == (1u) && TSEL->p[P_AHOLD] == 2);
    press(B_REC);
    frames(600);
    song.rec = 0; song.playing = 0; transport_req = 0;
    TSEL->p[P_AHOLD] = 0;
    TSEL->p[P_AMODE] = AM_UP;
    press(B_REC);
    frames(600);
    expect("REC, arp on: HOLD ARP, the message says it, no recording armed", TSEL->p[P_AHOLD] == 1 && msg_is("HOLD ON") && song.rec == 0u && rec_is_hold());
    press(B_REC);
    frames(600);
    expect("  .. again: HOLD OFF", TSEL->p[P_AHOLD] == 0 && msg_is("HOLD OFF"));
    TSEL->p[P_AHOLD] = 2;
    press(B_REC);
    frames(600);
    expect("  .. HOLD ALL with the arp on: off", TSEL->p[P_AHOLD] == 0);
    go_title("STEP");
    press(B_REC);
    frames(600);
    expect("  .. the sequencer's page (STEP), arp on: REC records, HOLD untouched", song.rec != 0u && TSEL->p[P_AHOLD] == 0 && !rec_is_hold());
    press(B_REC);
    frames(600);
    song.rec = 0; song.playing = 0; transport_req = 0;
    TSEL->p[P_AMODE] = AM_OFF;
    ui_power_on();
    {   /* VOICE 2/2 (0.2.19): the glide, SPREAD (step-lockable) and the sound's TRIM last (a patch setting: no step lock); PAN (a mixer setting) and MUTE are on no VOICE page */
        uint32_t p, vp = 0, mute = 0, ok = 0;
        for (p = 0; p < NPAGES; p++) {
            vp += str_eq(PAGES[p].title, "VOICE 2/2");
            mute += PAGES[p].fam == FAM_EDIT && (PAGES[p].id[0] == P_MUTE || PAGES[p].id[1] == P_MUTE || PAGES[p].id[2] == P_MUTE || PAGES[p].id[3] == P_MUTE);
            if (str_eq(PAGES[p].title, "VOICE 2/2")) {
                go_title("VOICE 2/2");
                ok = PAGES[p].id[2] == P_TRIM;   /* (L/RRY 1.1 ui.c lock_id: a step lock only for what the matrix offers: PATCH LEVEL is MD_LEVEL, SPREAD is no destination) */
            }
        }
        for (p = 0; p < NPAGES; p++)
            mute += PAGES[p].fam == FAM_EDIT && (PAGES[p].id[0] == P_PAN || PAGES[p].id[1] == P_PAN || PAGES[p].id[2] == P_PAN || PAGES[p].id[3] == P_PAN);
        expect("VOICE: two pages, TRIM on VOICE 2/2 K3, PAN and MUTE on no EDIT page", vp == 1u && mute == 0u && ok);
    }
}


/* L/RRY 0.2.9, the QUICK EDIT layers (SPEC 1.2 "Quick edit layers"): EDIT, LFO, ENV, ARP held past HOLD open their layer over the page shown,
 * the selected part's four (ly_page); a tap opens the page as before (two quick taps: the next page, no lock, for LFO ENV ARP); the keys
 * play notes in all four (none is the layer's, a key is no combo; 0.2.11: QUICK FILTER has no INIT key); the knobs edit the ids
 * with motion; QUICK GLO (0.2.11, hold GLO: the GLO page's MUTE / LEVEL cards over any page, the keys play); in a quick layer the header lights the
 * selected part alone (GLO's and SCL's: both); every layer's header is "QUICK <PAGE>" with the bolt, in the accent, in M */
static int head_has(uint16_t c)                      /* a pixel of colour c in the header's rows */
{
    uint32_t k;
    uint16_t w = (uint16_t)((c >> 8) | (c << 8));
    for (k = 0; k < 240u * 24u; k++)
        if (host_screen[k] == w)
            return 1;
    return 0;
}
static void sweep_quick(void)
{
    static const uint8_t QB[4] = {B_EDIT, B_LFO, B_ENV, B_ARP}, QL[4] = {LAYER_EDIT, LAYER_LFO, LAYER_ENV, LAYER_ARP};
    static const uint8_t QF[4] = {FAM_EDIT, FAM_LFO, FAM_ENV, FAM_ARP};
    static const char *const QH[4] = {"QUICK EDIT", "QUICK LFO", "QUICK ENV", "QUICK ARP"};   /* (layout A, owner 2026-11-24: hold EDIT is QUICK EDIT, the filters and DIRT) */
    static const uint16_t QID[4][4] = {{P_FREEA, P_CUT2, P_DRV2, XW_BASE + X_DBDRV}, {P_LRATE, P_LD_FLT, P_L2RATE, XW_BASE + X_LFO2},   /* (L/RRY 1.1: QUICK LFO K4 is LFO 2's TWIN CUTOFF depth) */
                                      {P_ATK, P_REL, P_E2FLT, P_E2DEC}, {P_AMODE, P_ARATE, P_AGATE, P_AOCT}};
    uint32_t q, k, l;
    char w[96];
    for (q = 0; q < 4u; q++) {
        const page_t *qp;
        uint32_t pg, first;
        ui_power_on();
        go_title("MIXER: OSC 1");
        pg = ui.page;
        /* a tap: the family's page, as before; the second tap soon after: its next page (no lock) */
        press(QB[q]);
        first = ui.page;
        snprintf(w, sizeof w, "%s tap: its page when let go, no layer", QH[q]);
        expect(w, cur_page()->fam == QF[q] && !ui.layer && !ui.lock);
        if (q) {
            frames(96);                                  /* (within the 300 ms of a double tap) */
            press(QB[q]);
            snprintf(w, sizeof w, "  %s: a second quick tap, the next page as before (no lock)", QH[q]);
            expect(w, ui.page != first && cur_page()->fam == QF[q] && !ui.lock && !ui.layer);
        }
        settle(); frames(400);
        /* held past HOLD: the layer over the page, the page stays */
        go_title("MIXER: OSC 1");
        btn_down(QB[q]);
        frames(240);
        expect("  held 0.24 s: no layer yet", !ui.layer);
        frames(400);
        snprintf(w, sizeof w, "  %s held past HOLD: its layer, the page under it unchanged", QH[q]);
        expect(w, ui.layer == QL[q] && ui.page == pg);
        snprintf(w, sizeof w, "  header \"%s\"", QH[q]);
        expect(w, str_eq(layer_head(), QH[q]));
        frame();
        expect("  .. drawn in the text colour, not the accent (item 119: a title is never coloured, a quick layer's label too)", head_has(vt(T_TEXT, T_BG)) && !head_has(vt(T_ACCENT, T_BG)));
        qp = ly_page(QL[q]);
        for (k = 0; k < 4u; k++) {
            snprintf(w, sizeof w, "  %s KNOB %u: id %u", QH[q], k + 1u, QID[q][k]);
            expect(w, qp->id[k] == QID[q][k]);
        }
        btn_up(QB[q]); frames(64);
        expect("  let go: no page, no layer", !ui.layer && ui.page == pg);
        settle(); frames(400);
        /* a knob with the button held: the layer at once (a combo), the id edited and recorded as a knob move; let go: no tap */
        {
            uint32_t id = QID[q][1], mc;
            int16_t v0;
            go_title("MIXER: OSC 1");
            song.rec = 1u; song.playing = 1;
            mc = motion_count(TSEL);
            v0 = TSEL->p[id];
            btn_down(QB[q]); frame();
            turn(EN_K2, -3);
            turn(EN_K2, 5);
            snprintf(w, sizeof w, "  %s + KNOB 2: the layer at once, its id turned (and recorded)", QH[q]);
            expect(w, ui.layer == QL[q] && TSEL->p[id] != v0 && (!motion_param(id) || motion_count(TSEL) > mc));
            btn_up(QB[q]); frames(64);
            expect("  .. let go: no page (a combo)", ui.page == pg);
            song.rec = 0; song.playing = 0; transport_req = 0;
            settle(); frames(400);
        }
        /* the keys: notes in all four (no combo: a quick tap is still a tap) */
        {
            ui_power_on();
            usb.config = 1;
            go_title("MIXER: OSC 1");
            btn_down(QB[q]); key_down(white(3));
            frame();
            snprintf(w, sizeof w, "  %s held + a key: the note plays, the key is not the layer's", QH[q]);
            expect(w, gates() > 0 && !((kb_layer >> white(3)) & 1u) && !ui.layer);
            frames(400);
            expect("  .. held on: the layer opens over the note", ui.layer == QL[q] && gates() > 0 && !(key_leds(0) == 0u));
            key_up(white(3)); btn_up(QB[q]); frames(64);
            settle(); frames(400);
            btn_down(QB[q]); key_down(white(5)); frame(); key_up(white(5)); frame(); btn_up(QB[q]); frame();
            snprintf(w, sizeof w, "  %s + a quick key, let go soon: still a tap (its page)", QH[q]);
            expect(w, cur_page()->fam == QF[q]);
            usb.config = 0;
        }
    }
    /* QUICK OSC: F3 plays, it does not INIT (0.2.11, owner: playing an F erased the sound) */
    ui_power_on();
    usb.config = 1;
    go_title("MIXER: OSC 1");
    {
        int16_t e0 = TSEL->p[P_E0];
        uint32_t kk, ok = 1;
        btn_down(B_EDIT);
        for (kk = 0; kk < 27u; kk++) {
            key_down(kk); frame();
            ok &= gates() > 0 && !ui.confirm && !((kb_layer >> kk) & 1u);
            key_up(kk); frame(); frames(8);
        }
        btn_up(B_EDIT); frames(64);
        expect("QUICK EDIT (EDIT held): all 27 keys play notes, none opens INIT's dialog or is the layer's", ok && TSEL->p[P_E0] == e0);
    }
    /* QUICK GLO (0.2.11): hold GLO over a page, the page stays under it and comes back; a tap is GLO's page as before */
    ui_power_on();
    usb.config = 1;
    go_title("AMP ENV"); frames(48);
    {
        uint8_t pg = ui.page;
        int16_t p0[4], p1[4];
        static const uint8_t PX[4] = {X_O1LVL, X_O2LVL, X_SUBLVL, X_NZLVL};   /* (layout A: hold GLO is the four levels, ui_layer.c LY_GLO) */
        btn_down(B_GLO); frames(240);
        expect("QUICK GLO: held 0.24 s, no layer yet", !ui.layer);
        frames(400);
        expect("QUICK GLO: held past HOLD, the layer over the page", ui.layer == LAYER_GLO && ui.page == pg);
        expect("  .. header \"QUICK GLO\"", str_eq(layer_head(), "QUICK GLO"));
        frame();
        expect("  .. drawn in the text colour, not the accent (item 119: a title is never coloured, a quick layer's label too)", head_has(vt(T_TEXT, T_BG)) && !head_has(vt(T_ACCENT, T_BG)));
        for (k = 0; k < 4u; k++) XV(TSEL, PX[k]) = 64;   /* (mid-range: a turn either way moves it; a level at its top would not go up) */
        for (k = 0; k < 4u; k++) p0[k] = XV(TSEL, PX[k]);
        turn(EN_K1, 5); turn(EN_K2, -5); turn(EN_K3, 5); turn(EN_K4, -5);
        for (k = 0; k < 4u; k++) p1[k] = XV(TSEL, PX[k]);
        expect("  .. K1 OSC 1 LEVEL, K2 OSC 2 LEVEL, K3 SUB LEVEL, K4 NOISE LEVEL", p1[0] != p0[0] && p1[1] != p0[1] && p1[2] != p0[2] && p1[3] != p0[3]);
        key_down(white(3)); frame();
        expect("  .. the keys are not the layer's", !((kb_layer >> white(3)) & 1u) && ui.layer == LAYER_GLO);
        key_up(white(3)); frame();
        btn_up(B_GLO); frames(64);
        expect("  .. let go: closed, the page back, no GLO page", !ui.layer && ui.page == pg && cur_page()->graph != GR_GLO);
        settle(); frames(400);
    }
    usb.config = 0;
    ui_power_on();
    go_title("AMP ENV");
    press(B_GLO);
    expect("GLO tap: GLO's first page, ROUTING", str_eq(cur_page()->title, "ROUTING") && !ui.layer);
    press(B_GLO);
    expect("  .. a second tap: the next GLO page, MIXER: OSC 1", str_eq(cur_page()->title, "MIXER: OSC 1") && cur_page()->fam == FAM_GLO);
    /* OCT- in QUICK OSC puts its four back; in QUICK LFO it is the octave */
    ui_power_on();
    go_title("MIXER: OSC 1");
    {
        int16_t c0 = TSEL->p[P_FREEA];
        btn_down(B_EDIT); frames(640);
        turn(EN_K1, -4);
        k = TSEL->p[P_FREEA] != c0;
        press(B_OCTDN);
        expect("QUICK EDIT: OCT- puts MULTI CUTOFF back, no octave", k && TSEL->p[P_FREEA] == c0 && song.octave == 0 && msg_is("VALUES PUT BACK"));
        btn_up(B_EDIT); frames(64);
    }
    settle(); frames(400);
    btn_down(B_LFO); frames(640);
    press(B_OCTUP);
    expect("QUICK LFO: OCT+ is the octave (no put back)", ui.layer == LAYER_LFO && song.octave != 0);
    btn_up(B_LFO); frames(64);
    song.octave = 0;
    ui_power_on();
    TSEL->p[P_LSYNC] = 5;
    expect("QUICK LFO: LFO 1 synced, KNOB 1 is its SYNC; LFO 2 free, KNOB 3 RATE2", ly_page(LAYER_LFO)->id[0] == P_LSYNC &&
           ly_page(LAYER_LFO)->id[2] == P_L2RATE);
    TSEL->p[P_LSYNC] = 0; TSEL->p[P_L2SYNC] = 3;
    expect("  LFO 2 synced: KNOB 3 its SYNC2, KNOB 1 RATE", ly_page(LAYER_LFO)->id[0] == P_LRATE && ly_page(LAYER_LFO)->id[2] == P_L2SYNC);
    /* every quick layer's header fits in M with the bolt (and the lock) */
    for (l = LAYER_SCL; l < LAYER_N; l++) {
        int32_t b[4];
        icon_ink(12, ICON_X_QUICK, b);
        snprintf(w, sizeof w, "header \"%s\": QUICK, fits in M with the bolt and the lock", LAYERS[l].head);
        expect(w, !strncmp(LAYERS[l].head, "QUICK ", 6) && text_w(&AF_M, LAYERS[l].head) + b[2] - b[0] + KH_GAP + 15 <= HEAD_MSG_W);
    }
}

/* L/RRY: the MIXER is GLO's first three pages (MIXER 1/3: OSC 1 and OSC 2 LEVEL and PAN, 2/3: SUB and NOISE, 3/3: RING): GLO's own first page, the part's stored values. A page that is
 * not drawn again while nothing changes (the panel's signature) */
static uint16_t mx_px(int32_t x, int32_t y) { return swap16(host_screen[(uint32_t)y * 240u + (uint32_t)x]); }
static void sweep_mixer(void)
{
    uint32_t k;
    int16_t l0, l1;
    ui_power_on();
    go_title("MIXER: OSC 1");
    frames(48);
    expect("MIXER: OSC 1: GLO's second page, after ROUTING (graph GR_SMIX), three cards LEVEL, PAN, BUS (layout A)", cur_page()->graph == GR_SMIX && ui.page == page_first(FAM_GLO) + 1u &&
           !card_hidden(0) && !card_hidden(1) && !card_hidden(2) && card_hidden(3));
    l0 = XV(TSEL, X_O1LVL); l1 = XV(TSEL, X_O1PAN);
    turn(EN_K1, -3); frame();
    expect("MIXER: OSC 1: K1 turns OSC 1 LEVEL only", XV(TSEL, X_O1LVL) != l0 && XV(TSEL, X_O1PAN) == l1);
    l0 = XV(TSEL, X_O1LVL);
    turn(EN_K2, 2); frame();
    expect("MIXER: OSC 1: K2 turns OSC 1 PAN only", XV(TSEL, X_O1PAN) != l1 && XV(TSEL, X_O1LVL) == l0);
    frames(600);                                         /* (past the knob's accent) */
    frames(80);
    host_blit_rows = 0;
    for (k = 0; k < 8u; k++) { frame(); }
    expect("MIXER: OSC 1: nothing changes, nothing is drawn (8 frames, no blit)", host_blit_rows == 0u);
}

/* L/RRY 0.2.10: PLAY's two LEDs (stopped: green; playing or counting in: red) and REC's (outside the sequencer: HOLD, lit when on, the idle level
 * when off; on the sequencer's pages: armed). The armed mark is in the footer on every page; the header has none */
static void sweep_leds_play_rec(void)
{
    uint8_t qp, qr;
    ui_power_on();
    settings_leds = LEDS_DIM;
    ui_leds();
    memset(led_pos, 0xFF, sizeof led_pos);              /* (the host's stub key map has none: PLAY and REC in column 0) */
    led_pos[panel.btn[B_PLAY]] = 0u << 3 | 3u; led_pos[panel.btn[B_REC]] = 0u << 3 | 4u;
    song.rec = 0; song.playing = 0;
    go_title("AMP ENV");
    TSEL->p[P_AMODE] = AM_OFF; TSEL->p[P_AHOLD] = 0;
    ui_leds();
    qp = led_pos[panel.btn[B_PLAY]]; qr = led_pos[panel.btn[B_REC]];
    expect("PLAY stopped: green lit, its red LED not", (fm1_led[LED_PLAY_GREEN >> 3] >> (LED_PLAY_GREEN & 7u) & 1u) && !(fm1_led[qp >> 3] >> (qp & 7u) & 1u));
    expect("REC outside the sequencer, HOLD off: not lit", !(fm1_led[qr >> 3] >> (qr & 7u) & 1u));
    TSEL->p[P_AHOLD] = 2;
    ui_leds();
    expect("  .. HOLD on: lit (the idle level when off is 1 frame in 4)", fm1_led[qr >> 3] >> (qr & 7u) & 1u);
    song.rec = 1u;
    TSEL->p[P_AHOLD] = 0;
    ui_leds();
    expect("  .. armed recording is not shown on REC's LED here (HOLD is)", !(fm1_led[qr >> 3] >> (qr & 7u) & 1u));
    song.playing = 1;
    ui_leds();
    expect("PLAY running: red lit, green dark", !(fm1_led[LED_PLAY_GREEN >> 3] >> (LED_PLAY_GREEN & 7u) & 1u) && (fm1_led[qp >> 3] >> (qp & 7u) & 1u));
    song.playing = 0; song.rec = 0;
    open_family(FAM_SEQ);
    song.rec = 1u;
    ui_leds();
    expect("STEP / AUTOMATION: REC's LED shows the armed recording (lit)", !rec_is_hold() && (fm1_led[qr >> 3] >> (qr & 7u) & 1u));
    song.rec = 0;
    ui_power_on();
}

/* 0.2.18, the page-order audit (docs/PAGE_ORDER_AUDIT.md), the UI-only reorders: top-down (a mode or type first, an amount next, a level or mix last). The stored ids never move */
static const page_t *pg_titled(const char *t)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, t))
            return &PAGES[i];
    return &PAGES[0];
}
static void test_page_order(void)
{
    const page_t *a1 = pg_titled("ARP 1/3"), *a2 = pg_titled("ARP 2/3"), *a3 = pg_titled("ARP 3/3"), *v1 = pg_titled("VOICE 1/2"), *v2 = pg_titled("VOICE 2/2");
    const page_t *mf = pg_titled("MULTI FILTER 1/2"), *mf2 = pg_titled("MULTI FILTER 2/2");
    uint32_t k, ok = 1;
    expect("ARP: 1/3 MODE HOLD ORD OCT, 2/3 RATE GATE PROB (no SWING: the one swing is TEMPO's, owner 2026-11-24), 3/3 TRGT",
           a1->id[0] == P_AMODE && a1->id[1] == P_AHOLD && a1->id[2] == P_AORDER && a1->id[3] == P_AOCT &&
           a2->id[0] == P_ARATE && a2->id[1] == P_AGATE && a2->id[2] == P_APROB && a2->id[3] == 0xFFu && a3->id[0] == P_ATGT);
    expect("VOICE: 1/2 MODE PRIORITY DETUNE TRANSPOSE (T0227: no ALLOCATION; L/RRY 1.1: TRANSPOSE is the patch's), 2/2 GLIDE MODE, GLIDE, PATCH LEVEL, K4 empty (ANALOG DRIFT is ROUTING's K3, 2026-11-26)",
           v1->id[0] == P_VOICE && v1->id[1] == P_PRIO && v1->id[2] == P_DETUNE && v1->id[3] == P_TRANS &&
           v2->id[0] == P_GLMODE && v2->id[1] == P_GLIDE && v2->id[2] == P_TRIM && v2->id[3] == 0xFFu && pg_titled("ROUTING")->id[2] == P_DRIFT && pg_titled("ROUTING")->id[3] == P_WARMTH);
    expect("CHORD: CHRD VOIC STRUM, K4 none (L/RRY 1.1: TRANSPOSE moved to VOICE 1/2, the KEY OFFSET is gone; item 144: K3 STRUM, ext slot X27)", pg_titled("CHORD")->id[0] == P_CHRD && pg_titled("CHORD")->id[1] == P_VOIC &&
           pg_titled("CHORD")->id[2] == XW_BASE + X_STRUM && pg_titled("CHORD")->id[3] == 0xFFu);
    expect("MULTI FILTER 1/2: CUT RES MODE SLOPE", mf->id[0] == P_FREEA && mf->id[1] == P_FREEB && mf->id[2] == P_FREEC && mf->id[3] == P_FREED);
    expect("MULTI FILTER 2/2 (0.2.22; L/RRY 1.1): KTRK, ENV 2, LFO 1, K4 PAN (the LFO 2 cutoff depth no longer acts; the DEST pages' P_E2FLT, P_LD_FLT: one stored value each, shown on both; no AMP ENV card)",
           mf2 != &PAGES[0] && mf2 == mf + 1 && mf2->id[0] == P_KTRK && mf2->id[1] == P_E2FLT && mf2->id[2] == P_LD_FLT && mf2->id[3] == XW_BASE + X_FAPAN);
    /* every id of a reordered page is still on exactly that page set (nothing lost or doubled) */
    {
        static const uint8_t ARPIDS[8] = {P_AMODE, P_AHOLD, P_AORDER, P_AOCT, P_ARATE, P_AGATE, P_APROB, P_ATGT};
        uint32_t n[8] = {0}, i, c;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].fam == FAM_ARP)
                for (c = 0; c < 4u; c++)
                    for (k = 0; k < 8u; k++)
                        n[k] += PAGES[i].id[c] == ARPIDS[k];
        for (k = 0; k < 8u; k++)
            ok &= n[k] == 1u;
        expect("ARP: each of the eight cards is on exactly one page", ok);
    }
}

/* T0227 (owner): CONTROLS MOVE LEFT. A page with a hidden card in the middle: the cards that show take K1, K2, .. in the page's order, the columns after
 * them are empty, the knobs address the visible cards in order (and OCT- + a knob resets that card), the stored ids stay; MIDI LEARN picks the control */
static void test_move_left(void)
{
    int16_t tr;
    int32_t g, mx;
    ui_power_on();
    TSEL->p[P_VOICE] = V_MONO;                           /* VOICE 2/2: GLIDE MODE, GLIDE, PATCH LEVEL */
    go_title("VOICE 2/2"); frames(48);
    expect("move left: VOICE 2/2 in MONO: GLIDE MODE, GLIDE, PATCH LEVEL on K1..K3, K4 empty", card_is(0, "GLIDE MODE|") && card_is(1, "GLIDE|") &&
           card_is(2, "PATCH\nLEVEL|") && card_hidden(3));
    tr = TSEL->p[P_TRIM];
    turn(EN_K3, -3);
    expect("  .. K3 turns PATCH LEVEL", TSEL->p[P_TRIM] == tr - 3);
    tr = TSEL->p[P_TRIM];
    turn(EN_K4, 5);
    expect("  .. K4 (no card) does nothing", TSEL->p[P_TRIM] == tr && TSEL->p[P_GLIDE] == 0);
    btn_down(B_OCTDN); frame(); turn(EN_K3, 1); btn_up(B_OCTDN); frames(400);
    expect("  .. OCT- + K3 resets PATCH LEVEL (said in full)", TSEL->p[P_TRIM] == TP[P_TRIM].def);
    ui.ml.on = 1; ui.ml.pick = 0;
    turn(EN_K3, 1);
    expect("  .. MIDI LEARN picks the control under K3 (PATCH LEVEL), not the knob's slot", ui.ml.pick && ui.ml.id == P_TRIM);
    ui.ml.on = 0; ui.ml.pick = 0;
    /* DELAY 2/2 in RANDOM: SPREAD, MOD RATE (hidden: the event modes have no modulation), CHANCE, MIX -> SPREAD, CHANCE, MIX on K1..K3 */
    song.g[G_DMODE] = DMD_RAND;
    go_title("DELAY 2/2"); frames(48);
    expect("move left: DELAY 2/2 in RANDOM: SPREAD, CHANCE, MIX on K1..K3", card_is(0, "SPREAD|") && card_is(1, "CHANCE|") && card_is(2, "MIX|") && str_eq(ui.col[3], "\x7f"));
    g = song.g[G_DMDEP]; mx = TSEL->p[P_DLY];
    turn(EN_K2, 4);
    expect("  .. K2 is CHANCE (MOD RATE untouched)", song.g[G_DMDEP] == g + 4 && TSEL->p[P_DLY] == mx);
    turn(EN_K3, -4);
    expect("  .. K3 is MIX (the patch's DELAY MIX since the effect chain, 2026-11-23)", TSEL->p[P_DLY] == mx - 4);
    song.g[G_DMODE] = DMD_DIGITAL;
    frames(48);
    expect("  .. DIGITAL: SPREAD hidden, MOD RATE back: MOD RATE, MOD DEPTH, MIX on K1..K3", card_is(0, "MOD RATE|") && card_is(1, "MOD DEPTH|") && card_is(2, "MIX|"));
}

/* 0.2.25 (owner: the hide rule applies to modulation): the SHAPE depth cards hide with a wave that has no shape input (they move left), and the
 * matrix's DEST knob passes the removed destinations and the ones the current wave leaves without effect; a stored route to one stays */
static void dst_walk(uint8_t *seen)
{
    int32_t i;
    memset(seen, 0, MD_N);
    TSEL->p[P_M1DST] = 0;
    for (i = 0; i < 2 * MD_N; i++) {
        turn(EN_K3, 1);
        seen[clamp(TSEL->p[P_M1DST], 0, MD_N - 1)] = 1;
    }
    for (i = 0; i < 2 * MD_N; i++) {
        turn(EN_K3, -1);
        seen[clamp(TSEL->p[P_M1DST], 0, MD_N - 1)] = 1;
    }
}
static void test_mod_hide(void)
{
    uint8_t vis[4], seen[MD_N];
    uint32_t n, d, ok;
    ui_power_on();
    XV(TSEL, X_O1MODEL) = LM_SAW; XV(TSEL, X_O2MODEL) = LM_SAW;   /* SAW: no first model control (TIMBRE acts on neither oscillator) */
    TSEL->p[P_TWTYPE] = TT_OFF; XV(TSEL, X_DATYPE) = 0; XV(TSEL, X_DBTYPE) = 0;   /* one filter, no dirt units */
    go_title("LFO 1 DEST"); frames(48);
    n = page_cards(cur_page(), vis);
    expect("mod hide: SAW + SAW: LFO 1 DEST shows PITCH, CUTOFF, AMP (TIMBRE hidden, the cards moved left)", n == 3u && vis[0] == 0u && vis[1] == 1u && vis[2] == 3u);
    go_title("ENV 2 DEST"); frames(48);
    n = page_cards(cur_page(), vis);
    expect("mod hide: ENV 2 DEST (twin filter off, SAW + SAW) shows MULTI CUTOFF and PITCH (TWIN CUTOFF and TIMBRE hidden, the cards moved left; the page since 2026-11-23)", n == 2u && vis[0] == 0u && vis[1] == 2u);
    XV(TSEL, X_O1MODEL) = LM_PULSE;                      /* PULSE: the pulse width is its first control */
    go_title("LFO 1 DEST"); frames(48);
    n = page_cards(cur_page(), vis);
    expect("mod hide: OSC 1 PULSE: LFO 1 DEST shows all four (TIMBRE is the width)", n == 4u);
    XV(TSEL, X_O1MODEL) = LM_SAW;
    go_title("MATRIX"); frames(48);
    mod_ui_slot = 0;
    TSEL->p[P_M1SRC] = MS_LFO;
    TSEL->p[P_M1AMT] = 30;
    dst_walk(seen);
    for (d = 1, ok = 1; d < (uint32_t)MD_N; d++)
        ok &= !seen[d] || mod_dst_offered(TSEL, (int32_t)d);
    expect("mod hide: SAW + SAW, TWIN OFF: the DEST knob stops on offered destinations only", ok);
    expect("  .. not TIMBRE (no model control), not TWIN CUTOFF / RES (TWIN OFF); FILTER BLEND and the A / B balances are offered (they act with TWIN OFF too, the two buses: 2026-11-22), the LFO LEVELs too (offered again, owner 2026-11-24)",
           !seen[MD_TIMBRE] && !seen[MD_CUT2] && !seen[MD_RES2] && seen[MD_BLEND] && seen[MD_O1BAL] && seen[MD_DEPTH] && seen[MD_DEPTH2]);
    expect("  .. PITCH, MULTI CUTOFF, PAN, AMP LEVEL, PATCH LEVEL, MULTI RES and MULTI MODE are offered", seen[MD_PITCH] && seen[MD_CUT] && seen[MD_PAN] && seen[MD_AMP] && seen[MD_LEVEL] && seen[MD_RES] && seen[MD_FMODE] && seen[0]);
    XV(TSEL, X_O1MODEL) = LM_PULSE;
    dst_walk(seen);
    expect("mod hide: OSC 1 PULSE: TIMBRE is offered", seen[MD_TIMBRE]);
    TSEL->p[P_TWTYPE] = TT_LP;                           /* the TWIN FILTER on: its values are offered */
    dst_walk(seen);
    expect("mod hide: TWIN FILTER on: TWIN CUTOFF and TWIN RES are offered", seen[MD_CUT2] && seen[MD_RES2]);
    TSEL->p[P_TWTYPE] = 0;
    TSEL->p[P_M1DST] = MD_CUT2;                          /* a stored route to a destination the selection makes inert (TWIN OFF) */
    frames(8);
    expect("mod hide: a stored route to TWIN CUTOFF stays (the value is kept, the route plays)", TSEL->p[P_M1DST] == MD_CUT2);
    turn(EN_K3, 1);
    d = (uint32_t)TSEL->p[P_M1DST];
    turn(EN_K3, -1);
    expect("  .. the knob leaves it for an offered one and does not come back to it", d != MD_CUT2 && mod_dst_offered(TSEL, (int32_t)d) && TSEL->p[P_M1DST] != MD_CUT2 &&
           mod_dst_offered(TSEL, TSEL->p[P_M1DST]));
    TSEL->p[P_M1SRC] = TSEL->p[P_M1DST] = TSEL->p[P_M1AMT] = 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    sweep_readonly();
    sweep_pages();
    sweep_buttons();
    sweep_home();
    sweep_other();
    sweep_menu();
    sweep_layers();
    test_tempo();
    test_glo_page();
    sweep_footstrip();
    sweep_rec_hold();
    sweep_quick();
    sweep_mixer();
    test_page_order();
    sweep_leds_play_rec();
    test_move_left();
    test_mod_hide();
    printf("select: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
