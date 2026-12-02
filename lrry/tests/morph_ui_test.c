/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY build step 4b: the MORPH's page, its MIDI CCs, the matrix source, its settings (SPEC 3.4, 3.4a, 3.5, 4.4).
 *   ROUND      MORPH, MORPH SET, MODE, MIXER (v2, SPEC 3.5; 0.2.14: no OVERVIEW): HOME's taps and SELECT; MORPH is the main page
 *   KNOBS      MORPH (v3): KNOB 1 the fader, 2 ROLL A (left) / B (right), 3 UNDO A (left) / B (right) (no KEEP), 4 AMOUNT;
 *              SETTINGS > MORPH: KNOB 1 steps SMART, ARP, PITCH
 *   GESTURE    a nudge below the detent never acts (rested, reversed); one twist past it acts exactly once, however far
 *   UNDO END   the UNDO card shows A<>B (<A / B> while a twist builds); left undoes A, right B, whatever the fader
 *   MIDI       CC 20-23, 25 and 113-115 (CC 24 unassigned) through the real input path (USB packets and TRS bytes into the queue, events_block,
 *              then the main loop): the part's channel, the >= 64 triggers and their re-arm, ROUT SEL, a learned CC the user's
 *   MATRIX     the MORPH source (fader / 127), no feedback (a roll never makes a route from MORPH nor changes one)
 *   LOAD       a sound load: the fader at A, End A the sound, End B a fresh roll
 *   SAVE HELD  SAVE held (any page): the SAVE OVER dialog, OCT+ saves the patch with End B (a load gives it back); a press\n *              opens the SAVE pages
 *   SETTINGS   AMOUNT, SMART, ARP, PITCH kept in the settings bytes, back after a power cycle; the default writes nothing
 * Built and run by LRRY/host_tests.sh (name: morphui): the UI sources against ui_test.c's stub display and knobs. */
#define UI_TEST_NO_MAIN 1
#define UI_TEXT_CAPTURE 1                              /* (the grid cards are read from the texts drawn in them: ui_test.c card_match) */
#include "ui_test.c"

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    printf("morphui: %-100s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
    return ok;
}

static void settle(void) { frames(600); }               /* the knobs at rest (a gesture is over) */
static uint32_t where(void) { return ui.page; }
static uint32_t page_of(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    return i;
}
static void morph_page(void) { ui.menu = 0; go_title("MORPH"); frames(32); }
static uint32_t rolls(uint32_t pi, uint32_t e) { return mph.n[e]; }   /* the end's entries (1: the Original only) */
static uint32_t seed_now(uint32_t pi, uint32_t e) { return mph.seed[e][mph.top[e]]; }
static const int8_t *endp(uint32_t pi, uint32_t e) { return mph.h[e][mph.top[e]]; }
static uint32_t b_pins(uint32_t pi)                      /* the values set by hand at the B end (End B's own, pinned) */
{
    uint32_t w, n = 0;
    for (w = 0; w < EXT_P_LEN; w++)
        n += pin_get(morph_pins(&mph), w) ? 1u : 0u;
    return n;
}
static int eb_has(const xb_endb_t *e, uint32_t wid, int v)   /* End B holds value v at wide id wid */
{
    int16_t g;
    return xb_endb_get(e, wid, &g) && g == v;
}
static int eb_same(const xb_endb_t *a, const xb_endb_t *b)   /* the same AMOUNT + 1, the same ids, the same values */
{
    return a->amt == b->amt && a->n == b->n && !memcmp(a->bm, b->bm, XB_BM) && !memcmp(a->v, b->v, a->n);
}
static int end_is_base(uint32_t pi, uint32_t e) { return !memcmp(mph.h[e][mph.top[e]], mph.base, P_COUNT); }
static int card_is(uint32_t c, const char *label, const char *val)   /* the card as drawn: its label and value among the texts drawn in it (ui_test.c card_match) */
{
    char want[40];
    if (!*label && !*val)
        return card_hidden(c);
    if (str_eq(label, "MORPH"))                          /* (the fader card draws its value only: the page's name is the title) */
        return card_match(c, val);
    snprintf(want, sizeof want, "%s|%s", label, val);
    return card_match(c, want);
}
static void fresh(void)
{
    ui_power_on();
    ui_notes_off |= NOTES_OFF_BIT;                       /* (NOTES LEFT off: its digits would sit where the A / B cushion is read) */
    frame();                                            /* (morph_settings: the defaults read) */
}

/* ------------------------------------------------------------------ ROUND --- */
static void t_round(void)
{
    uint32_t ok;
    fresh();
    go_title("AMP ENV");                                 /* (from another page HOME opens MORPH) */
    press(B_HOME);
    frames(64);
    ok = str_eq(PAGES[ui.page].title, "MORPH");
    press(B_HOME);
    frames(64);
    expect("HOME tapped from another page: MORPH (the only page of HOME's round: MORPH SET is SETTINGS' MORPH section, MODE and MIXER are gone)", ok && str_eq(PAGES[ui.page].title, "MORPH"));
    turn(EN_SELECT, 1);
    expect("SELECT on MORPH: stays (a round of one)", str_eq(PAGES[ui.page].title, "MORPH"));
    {
        char nm[20], ct[12];
        page_parts(nm, ct);
        expect("footer title: MORPH", str_eq(nm, "MORPH") && !ct[0]);
    }
}

/* ---------------------------------------------------------------- EDITABLE B (cloud job G) --- */
static uint32_t ink_cols(int32_t x0, int32_t x1)       /* header columns x0..x1 with anything not BG */
{
    uint32_t n = 0;
    int32_t x, y;
    for (x = x0; x <= x1; x++)
        for (y = 2; y < 22; y++)
            if (swap16(host_screen[(uint32_t)y * 240u + (uint32_t)x]) != T_BG) { n++; break; }
    return n;
}
static uint32_t knob_of(uint32_t id)                    /* the page that has id on one of its four cards: the page is opened, the knob (0..3) returned; 9: none */
{
    uint32_t i, k;
    for (i = 0; i < NPAGES; i++)
        for (k = 0; k < 4u; k++)
            if (PAGES[i].id[k] == id && PAGES[i].scope == SC_TRACK && PAGES[i].graph != GR_BROWSE) {
                ui.menu = 0;
                go_title(PAGES[i].title);
                frames(32);
                return k;
            }
    return 9u;
}
static void live_b(void)                                /* a morph that moves things: B rolled at AMOUNT 40, the fader at the B end */
{
    morph_set_amount(40);
    morph_roll(1);
    morph_set_fader(127);
    frames(32);
}
static void t_editb(void)
{
    int16_t pa[EXT_P_LEN];
    int8_t b0[EXT_P_LEN];
    static int16_t ef0[EXT_P_LEN], ef1[EXT_P_LEN];   /* End B as it sounds, before the save and after the load */
    uint32_t i, k, ok, n, sl, pos, total;
    static xb_endb_t eb0, eb1;
    char want[24], un[40];
    fresh();
    live_b();
    memcpy(pa, trk.p, sizeof pa);
    morph_set_fader(126);
    k = knob_of(P_ATK);
    turn(EN_K1 + k, 3);
    expect("EDITABLE B: the fader at 126: a knob turn edits A (the stored ATK moves), nothing is marked", k < 4u && trk.p[P_ATK] != pa[P_ATK] && b_pins(0) == 0u);
    trk.p[P_ATK] = pa[P_ATK];
    morph_set_fader(127);
    frames(32);
    memcpy(pa, trk.p, sizeof pa);
    turn(EN_K1 + k, 3);
    frame();
    n = b_pins(0);
    expect("  at 127 (a live morph): the same turn sets End B's ATK, A is untouched (every stored value)", n == 1u && pin_get(morph_pins(&mph), P_ATK) && !memcmp(pa, trk.p, sizeof pa) && morph_view(P_ATK) == *morph_bval(&mph, P_ATK));
    {
        const char *unit;
        param_format(&TP[P_ATK], (int16_t)morph_view(P_ATK), want, &unit);
    }
    snprintf(un, sizeof un, "ATTACK|%s|", want);
    expect("  the card shows B's value", card_match(k, un));
    expect("  the header letter is B and the page is a sound page", head_ab_on() && head_ab_b() == 1u);
    {
        /* (ui_draw.c head_ab, the cushion itself, has no caller on L/RRY: the letter is not drawn; its logic head_ab_on / head_ab_b is what is checked) */
        morph_set_fader(0);
        frames(32);
        expect("  .. A below the B end", head_ab_on() && head_ab_b() == 0u);
        morph_page();
        expect("  .. no letter on MORPH", !head_ab_on());
        open_family(FAM_GLO);
        ui.force = 1; draw_head(); ui.force = 0;
        expect("  .. nor on the global pages (GLO)", !head_ab_on());
        morph_set_fader(127);
    }
    k = knob_of(P_ATK);
    turn(EN_K1 + k, -2);
    n = b_pins(0);
    expect("  turning the same value again changes it, never counts again; A still untouched", n == 1u && !memcmp(pa, trk.p, sizeof pa));
    /* values both ends share */
    k = knob_of(P_VOICE);
    ui.msg_t = 0;
    memcpy(pa, trk.p, sizeof pa);
    turn(EN_K1 + k, 1);
    expect("a value both ends share (VOICE MODE): the knob works, A changes, nothing is marked, the line says SAME ON A AND B", k < 4u && trk.p[P_VOICE] != pa[P_VOICE] && b_pins(0) == 1u && msg_is("SAME ON A AND B"));
    ui.msg_t = 0;
    turn(EN_K1 + k, 1);
    expect("  .. once: the next turn of it says nothing", !ui.msg_t);
    /* no limit on the values set by hand (2026-11-18): End B holds every one */
    {
        uint32_t w, nk = 0;
        morph_set_fader(0);
        morph_set_fader(127);
        for (w = 0; w < EXT_P_LEN; w++)
            if (morph_b_mode(w) == 1u && w != P_SUS && w != P_ATK)
                morph_b_set(w, mph.base[w]);
        nk = knob_of(P_SUS);
        ui.msg_t = 0;
        memcpy(b0, endp(0, 1), P_COUNT);
        turn(EN_K1 + nk, 4);
        ok = b_pins(0) > 32u && pin_get(morph_pins(&mph), P_SUS) && memcmp(b0, endp(0, 1), P_COUNT) != 0;
        expect("a value past the 32nd: the knob still turns End B's value (no limit on the values set by hand)", ok);
        k = knob_of(P_ATK);
        memcpy(b0, endp(0, 1), P_COUNT);
        turn(EN_K1 + k, 2);
        expect("  .. a value already set still turns", memcmp(b0, endp(0, 1), P_COUNT) != 0);
    }
    /* automation: not recorded at the B end */
    fresh();
    live_b();
    k = knob_of(P_DEC);
    song.rec = 1u;
    song.playing = 1;
    ui.msg_t = 0;
    n = motion.count;
    turn(EN_K1 + k, 3);
    ok = motion.count == n && msg_is("B: NOT RECORDED") && b_pins(0) == 1u;
    ui.msg_t = 0;
    turn(EN_K1 + k, 1);
    expect("recording armed: a knob turn at the B end is not recorded as automation, the line says so once", ok && motion.count == n && !ui.msg_t);
    song.rec = 0;
    song.playing = 0;
    /* OCT- reset at the B end */
    fresh();
    live_b();
    k = knob_of(P_ATK);
    turn(EN_K1 + k, 6);
    memcpy(pa, trk.p, sizeof pa);
    ok = knob_reset(k) == 1 && morph_view(P_ATK) == TP[P_ATK].def && !memcmp(pa, trk.p, sizeof pa) && b_pins(0) == 1u;
    expect("OCT- reset at the B end: End B's value goes to the default, A is untouched", ok);
    /* a patch: edit A, edit B, save, load */
    fresh();
    pos = preset_pos(&total);
    preset_go(pos);
    frames(32);
    sl = slot_of(&trk);
    live_b();
    k = knob_of(P_ATK);
    turn(EN_K1 + k, 5);
    k = knob_of(P_SUS);
    turn(EN_K1 + k, -4);
    morph_set_fader(0);
    frames(32);
    trk.p[P_REL] = (int16_t)(trk.p[P_REL] > 60 ? 10 : 90);   /* edit A afterwards */
    hold(B_SAVE);
    press(B_OCTUP);
    morph_b_get(&eb0);                               /* End B as it sounds: every value where it differs from the Original, and AMOUNT + 1 */
    morph_effective_x(1u, ef0);
    memcpy(b0, endp(0, 1), P_COUNT);
    memcpy(pa, trk.p, sizeof pa);
    ok = up_used(sl) && !strncmp(ui.msg, "SAVED", 5) && eb0.n >= 2u && eb_same(&up_rec(sl)->endb, &eb0) && eb0.amt == mph.amount + 1u;
    turn(EN_PRESET, 1);
    frames(32);
    expect("(control) another sound: no hand-set values", b_pins(0) == 0u);
    turn(EN_PRESET, -1);
    frames(32);
    morph_b_get(&eb1);
    morph_effective_x(1u, ef1);                      /* End B as it sounds after the load (the raw end before the save had not followed the A edit yet) */
    expect("a patch saved with values set by hand: loading it gives A as saved, End B exactly as saved (every value, AMOUNT) with the two hand-set values among them, the fader at A",
           ok && trk.user == sl + 1u && mph.fader == 0u && !memcmp(pa, trk.p, sizeof pa) && !memcmp(ef0, ef1, sizeof ef0) && eb_same(&eb1, &eb0) &&
           mph.amount + 1u == eb0.amt && pin_get(morph_pins(&mph), P_ATK) && pin_get(morph_pins(&mph), P_SUS));
    /* undo of loads (SAVE held), both orders */
    fresh();
    live_b();
    k = knob_of(P_ATK);
    turn(EN_K1 + k, 4);                                 /* a B edit on sound 1 */
    memcpy(pa, trk.p, sizeof pa);
    turn(EN_PRESET, 1);
    frames(32);                                         /* sound 2: the undo copy is sound 1 */
    morph_set_fader(127);
    k = knob_of(P_ATK);
    turn(EN_K1 + k, 4);                                 /* a B edit on sound 2 */
    ok = b_pins(0) == 1u;
    undo_swap();
    frames(32);
    ok &= trk.p[P_ATK] == pa[P_ATK] && !memcmp(pa, trk.p, P_COUNT * sizeof pa[0]) && b_pins(0) == 0u;
    expect("undo of a load after a B edit on the sound loaded: sound 1 comes back exactly (A as it was, nothing of B in it), no stale mark", ok);
    undo_swap();
    frames(32);
    ok = b_pins(0) == 0u && trk.user == 0u;
    expect("  .. and redo: sound 2 (its A as loaded; the B edits belonged to the sound that was undone)", ok);
    fresh();
    live_b();
    k = knob_of(P_ATK);
    turn(EN_K1 + k, 4);
    n = morph_view(P_ATK);
    memcpy(pa, trk.p, sizeof pa);
    morph_set_fader(0);
    turn(EN_PRESET, 1);
    frames(32);
    undo_swap();
    frames(32);
    expect("undo of a load that came after a B edit: the sound as it was, A untouched by the B edit, the morph re-based (no mark of the other sound)",
           !memcmp(pa, trk.p, P_COUNT * sizeof pa[0]) && b_pins(0) == 0u && trk.p[P_ATK] == pa[P_ATK] && (uint32_t)morph_view(P_ATK) != n + 1000u);
}

/* ------------------------------------------------------------------ KNOBS --- */
static void t_knobs(void)
{
    uint32_t a0, s;
    char amt_txt[8];
    fresh();
    morph_page();
    /* (2026-11-27: KNOB 1 is CUTOFF since the owner's 2026-11-22 change, the MORPH fader is ALGORITHM's: ui_input.c morph_knob; the fader is set by its CC and the slider) */
    turn(EN_K1, 10);
    expect("KNOB 1: CUTOFF (+10 %), the fader untouched", lrry_mcut == 10 && mph.fader == 0u);
    turn(EN_K1, -3);
    expect("KNOB 1 left: CUTOFF back (+7 %)", lrry_mcut == 7);
    turn(EN_K1, -300);
    frame();
    expect("KNOB 1 clamps at -100 %, the card shows CUTOFF -100", lrry_mcut == -100 && card_is(0, "FILTER SWEEP", "-100"));
    turn(EN_K1, 400);
    frame();
    expect("KNOB 1 clamps at +100 %, the card shows CUTOFF +100", lrry_mcut == 100 && card_is(0, "CUTOFF", "+100"));
    turn(EN_K1, -100);
    expect("KNOB 1 back to 0 %: the card says CUTOFF 0 % as at every other value (2026-11-27: it showed a bare 0, no name)", lrry_mcut == 0);
    morph_set_fader(0);
    a0 = mph.amount;
    turn(EN_K4, 5);
    snprintf(amt_txt, sizeof amt_txt, "%u", (unsigned)(a0 + 5u));
    expect("KNOB 4: AMOUNT (+5)", mph.amount == a0 + 5u);
    frame();
    expect("  .. the cards in order: CUTOFF, ROLL, UNDO, AMOUNT (KNOB 4)", card_is(0, "CUTOFF", "0") && card_is(1, "ROLL", "A<>B") &&
           card_is(2, "UNDO", "A<>B") && card_is(3, "AMOUNT", amt_txt));
    {   /* the panel's ribbons: a new picture every 4th frame (signature), none with MENU > ANIM OFF */
        uint32_t s0 = graph_signature(), s1;
        ui.frame += 4u;
        s1 = graph_signature();
        ui_prefs |= PREF_ANIM_OFF;
        expect("the MORPH panel animates (~16 /s: a new signature every 4 frames); ANIM OFF: still",
               s0 != s1 && (ui.frame += 4u, graph_signature()) == graph_signature() && (ui.frame += 4u, s1 = graph_signature(), ui.frame += 4u, s1 == graph_signature()));
        ui_prefs &= ~PREF_ANIM_OFF;
    }
    turn(EN_K4, 200);
    expect("KNOB 4 clamps at 100 %", mph.amount == 100u);
    turn(EN_K4, -60);
    settle();
    turn(EN_K2, -MORPH_DET);
    s = seed_now(0, 0);
    expect("KNOB 2 left past the detent: ROLL A (end A rolled, a seed shown, B untouched: it is the load's fresh roll)",
           rolls(0, 0) == 2u && s && s == morph.seed && rolls(0, 1) == 2u && !end_is_base(0, 0) && msg_is("ROLLED A"));
    settle();
    turn(EN_K2, MORPH_DET);
    expect("KNOB 2 right past the detent: ROLL B", rolls(0, 1) == 3u && rolls(0, 0) == 2u && msg_is("ROLLED B"));
    settle();
    turn(EN_K2, MORPH_DET);
    expect("ROLL B again: B's history is full at MORPH_HIST = 3 entries (the oldest goes; UNDO can go back 2)", rolls(0, 1) == MORPH_HIST);
    settle();
    s = seed_now(0, 1);
    turn(EN_K3, MORPH_DET);
    expect("KNOB 3 right: UNDO B, A stays", rolls(0, 1) == 2u && seed_now(0, 1) != s &&
           rolls(0, 0) == 2u && msg_is("UNDO B"));
    settle();
    turn(EN_K3, -MORPH_DET);
    expect("KNOB 3 left: UNDO A, B stays; no KEEP", rolls(0, 0) == 1u && msg_is("UNDO A") && rolls(0, 1) == 2u);
    /* SETTINGS > MORPH (the three rows SMART, ARP, PITCH; MORPH SET is no page): KNOB 1 steps a row's value */
    settings_at(MI_RSMART);
    turn(EN_K1, -1);
    ui.menu = 0;
    settings_at(MI_RARP);
    turn(EN_K1, 1);
    ui.menu = 0;
    settings_at(MI_RPITCH);
    turn(EN_K1, 1);
    ui.menu = 0;
    frame();
    expect("SETTINGS > MORPH: SMART left: WILD, ARP right: ON, PITCH right: ON (morph.cfg, settings bits)",
           morph.cfg == (MC_WILD | MC_ARP | MC_PIT) && favorites.snd[15][8] == 7u);
    settings_at(MI_RSMART);
    turn(EN_K1, 1);
    ui.menu = 0;
    settings_at(MI_RARP);
    turn(EN_K1, -1);
    ui.menu = 0;
    settings_at(MI_RPITCH);
    turn(EN_K1, -1);
    ui.menu = 0;
    frame();
    expect("  .. and back: SMART, ARP OFF, PITCH OFF (the defaults)", !morph.cfg && !favorites.snd[15][8]);
}

/* ---------------------------------------------------------------- GESTURE --- */
static void t_gesture(void)
{
    uint32_t i;
    fresh();
    morph_page();
    turn(EN_K3, -2);
    turn(EN_K3, 2);
    expect("KNOB 3: no UNDO below the detent", rolls(0, 1) == 2u && !msg_is("NO UNDO B") && !msg_is("UNDO B") && !msg_is("UNDO A"));
    settle();
    turn(EN_K2, -1);
    expect("KNOB 2 ROLL: ONE detent left rolls A at once", rolls(0, 0) == 2u && rolls(0, 1) == 2u && msg_is("ROLLED A"));
    for (i = 0; i < 20u; i++)
        turn(EN_K2, -1);
    expect("  .. turning on without a rest (20 more detents): still one", rolls(0, 0) == 2u);
    settle();
    turn(EN_K2, -40);
    expect("one fast twist of 40 detents after a rest: exactly one more roll", rolls(0, 0) == 3u);
    settle();
    turn(EN_K2, 1);
    expect("ONE detent right rolls B at once", rolls(0, 1) == 3u && rolls(0, 0) == 3u && msg_is("ROLLED B"));
}

/* ---------------------------------------------------------------- FAR END --- */
static void t_far(void)
{
    fresh();
    morph_page();
    turn(EN_K2, -MORPH_DET); settle();
    turn(EN_K2, MORPH_DET); settle();
    turn(EN_K2, -MORPH_DET); settle();
    turn(EN_K2, MORPH_DET); settle();
    morph_set_fader(63);
    frame();
    frame();
    expect("UNDO card at rest: UNDO A<>B", card_is(2, "UNDO", "A<>B"));
    turn(EN_K3, -1);
    frame();
    expect("a twist left building up: <A", card_is(2, "UNDO", "<A"));
    settle();
    turn(EN_K3, 1);
    frame();
    expect("a twist right building up: B>", card_is(2, "UNDO", "B>"));
    settle();
    morph_set_fader(127);
    turn(EN_K3, -MORPH_DET);
    expect("fader 127: left still undoes A, B stays", rolls(0, 0) == 2u && rolls(0, 1) == MORPH_HIST && msg_is("UNDO A"));
    settle();
    morph_set_fader(0);
    turn(EN_K3, MORPH_DET);
    expect("fader 0: right still undoes B, A stays", rolls(0, 1) == 2u && rolls(0, 0) == 2u && msg_is("UNDO B"));
    settle();
    turn(EN_K3, MORPH_DET); settle();
    turn(EN_K3, MORPH_DET); settle();
    turn(EN_K3, MORPH_DET);
    expect("UNDO with nothing left: says so, nothing changes", rolls(0, 1) == 1u && msg_is("NO UNDO B"));
}

/* -------------------------------------------------------------------- MIDI --- */
static void cc(uint32_t ch, uint32_t n, uint32_t v)   /* a USB-MIDI CC packet, as the USB IN endpoint queues it */
{
    midi_in_event(0x0Bu | (0xB0u | ch) << 8 | n << 16 | v << 24);
}
static void run(void) { events_block(CTL); frame(); }  /* the audio ISR's events, then the main loop */
static void t_midi(void)
{
    uint32_t s;
    fresh();
    song.g[G_ROUTE] = 0;                                 /* (ROUT CH1-4) */
    cc(0, 20, 100); run();
    expect("CC 20 ch 1 -> the part's fader", mph.fader == 100u);
    cc(1, 20, 30); cc(2, 20, 77); cc(3, 20, 77); run();
    expect("CC 20 on ch 2 / 3 / 4 (L/RRY has one part): ignored", mph.fader == 100u);
    cc(0, 25, 127); run();
    expect("CC 25 AMOUNT: ch 1 127 -> 100 %", mph.amount == 100u);
    cc(0, 25, 64); run();
    expect("CC 25 64 -> 50 %", mph.amount == 50u);
    cc(0, 21, 127); run();
    s = seed_now(0, 0);
    expect("CC 21 ch 1 >= 64: ROLL A (ROLLED A)", rolls(0, 0) == 2u && s && msg_is("ROLLED A"));
    cc(0, 21, 100); cc(0, 21, 127); run();
    expect("CC 21 held up (100, 127 without a release): no second roll", rolls(0, 0) == 2u);
    cc(0, 21, 0); cc(0, 21, 64); run();
    expect("CC 21 released below 64, then 64: rolls again", rolls(0, 0) == 3u);
    cc(0, 22, 127); cc(0, 22, 0); run();
    expect("CC 22 ch 1: ROLL B", rolls(0, 1) == 3u);
    cc(0, 22, 127); cc(0, 22, 0); run();
    cc(0, 23, 127); cc(0, 23, 0); run();
    expect("CC 23 >= 64: UNDO on B", rolls(0, 1) == MORPH_HIST - 1u && msg_is("UNDO B"));
    cc(0, 23, 30); cc(0, 23, 100); run();
    expect("CC 23 1..63: UNDO A, fires once (100 without a release: no second)", rolls(0, 0) == 2u && msg_is("UNDO A"));
    cc(0, 23, 0); cc(0, 20, 0); run();
    cc(0, 24, 127); run();
    expect("CC 24: unassigned, ignored (no KEEP any more)", !msg_is("KEPT >B") && !msg_is("UNDO B") && rolls(0, 1) == MORPH_HIST - 1u);
    cc(0, 24, 10); run();
    cc(0, 113, 0); cc(0, 114, 100); cc(0, 115, 64); run();
    expect("CC 113 SMART (0 = WILD), CC 114 ARP, CC 115 PITCH (>= 64 on)", morph.cfg == (MC_WILD | MC_ARP | MC_PIT));
    cc(0, 113, 127); cc(0, 114, 0); cc(0, 115, 63); run();
    expect("  .. and back", !morph.cfg);
    {   /* TRS MIDI IN: the same path (midi_uart.c um_byte), running status */
        static const uint8_t B[] = {0xB0, 20, 44, 25, 127};
        uint32_t i;
        for (i = 0; i < sizeof B; i++)
            um_byte(B[i]);
        run();
        expect("TRS: CC 20 ch 1 (44) and, running status, CC 25 (127) -> the part", mph.fader == 44u && mph.amount == 100u);
    }
    song.g[G_ROUTE] = 1;                                 /* ROUT SEL: every channel the selected part */
    cc(6, 20, 101); run();
    expect("ROUT SEL: CC 20 on ch 7 -> the part", mph.fader == 101u);
    song.g[G_ROUTE] = 0;
    cc(0, 121, 0); cc(0, 21, 127); run();
    expect("CC 121 re-arms the triggers (CC 21 held at 127 before it: a roll now)", rolls(0, 0) == 3u);
    cc(0, 21, 0); run();
    {   /* MIDI LEARN: a CC learned is the user's (as for the standard map): CC 20 learned to the part's LEVEL */
        ml_learn_f(20, P_TRIM, 1, 0);                /* (CC 20 is the fader's: the learn takes it only forced now; PATCH LEVEL: L/RRY has no MIXER LEVEL to learn since 2026-11-23, midi_learn.c map_code_ok) */
        cc(0, 20, 0); run();
        expect("a learned CC 20 sets what it was learned to (PATCH LEVEL), not the fader", trk.p[P_TRIM] == 0 && mph.fader == 101u);
        ml_clear_all();                                   /* (the number is the fader's again) */
    }
    {   /* the queue: 16 fader values of one part in a block (0.2.11: the MIDI drain's limit a block, seq.c MIDI_DRAIN) take one slot (the last value wins) */
        uint32_t i;
        for (i = 0; i < 16u; i++)
            cc(0, 20, 24u + i);
        run();
        expect("a CC 20 stream in one block: one queue slot, the last value", mph.fader == 39u && !mq_lost);
    }
}

/* ------------------------------------------------------------------ MATRIX --- */
static int32_t blk[2u * CTL];
static void t_matrix(void)
{
    track_t *t = &trk;
    uint32_t k, ok = 1, from = 1;
    fresh();
    expect("the matrix's sources: MORPH right after LFO2 (append-only), then DUCK (the sidechain), N_MSRC 'MORPH'",
           MS_MORPH == MS_LFO2 + 1 && MS_N >= MS_MORPH + 1 && str_eq(N_MSRC[MS_MORPH], "MORPH"));
    morph_do(MQ_FADER, 127u);
    mix_block(blk, CTL);                            /* (a block: morph_begin puts each part's fader for the matrix) */
    expect("MORPH source: fader / 127 (127 -> 32766), as the block has it (t->mf)",
           mod_tsrc(&trk, MS_MORPH, 0) == 32766);
    t->p[P_PAN] = 0;
    t->p[P_M1SRC] = MS_MORPH; t->p[P_M1DST] = MD_PAN; t->p[P_M1AMT] = 63;
    mod_begin(t);
    k = (uint32_t)t->p[P_PAN];
    mod_end(t);
    morph_do(MQ_FADER, 0u);
    mix_block(blk, CTL);
    mx_sl.ok = 0;                          /* (0.2.25: a mapping probe: the fader's jump at once, not through the matrix's source slew) */
    mod_begin(t);
    ok = t->p[P_PAN] == 0;
    mod_end(t);
    expect("MORPH -> PAN +63: fader 127 pans fully right (+63), fader 0 not at all", k == 63u && ok && t->p[P_PAN] == 0);
    /* no feedback: rolls never make a route from MORPH, SMART rolls only a MORPH route's AMT (SRC DST kept) */
    t->p[P_M2SRC] = MS_LFO; t->p[P_M2DST] = MD_CUT; t->p[P_M2AMT] = 30;
    t->p[P_M3SRC] = MS_ENV; t->p[P_M3DST] = MD_TIMBRE; t->p[P_M3AMT] = -20;
    for (k = 1, ok = 1; k <= 400u; k++) {
        int8_t o[P_COUNT], end[P_COUNT];
        uint32_t id, j;
        for (id = 0; id < P_COUNT; id++)
            o[id] = (int8_t)clamp(t->p[id], -128, 127);
        morph_roll_pure(o, end, 100, k, 0, 0);
        for (j = 0; j < NMSLOT; j++)
            ok &= end[MSLOT_ID(j)] != MS_MORPH || o[MSLOT_ID(j)] == MS_MORPH;
        ok &= end[P_M1SRC] == MS_MORPH && end[P_M1DST] == MD_PAN;   /* (SMART 2026-10-12: its AMT rolls too, SRC DST kept) */
        from &= end[P_M2SRC] == MS_LFO && end[P_M2DST] == MD_CUT && end[P_M3SRC] == MS_ENV && end[P_M3DST] == MD_TIMBRE;   /* SMART (2026-10-12): SRC / DST kept */
        for (j = 3; j < NMSLOT; j++)
            from &= !end[MSLOT_ID(j)] == !o[MSLOT_ID(j)];   /* no route added */
    }
    expect("400 SMART rolls at 100 %: every assigned route keeps SRC / DST, none added; the MORPH route keeps SRC / DST (its AMT rolls)", ok && from);
}

/* ------------------------------------------------------------------- VIEW --- */
/* the parameter pages show the blended value (morph_view) and a mark on the moved cards */
static void t_view(void)
{
    uint32_t j, k, pg = 0, slot = 0, id = 0, ex = 0xFFFFu, i;
    int found = 0, ok;
    int32_t before, vb, pb;
    fresh();
    morph_page();
    turn(EN_K2, -MORPH_DET); settle();
    turn(EN_K2, MORPH_DET); settle();
    for (j = 0; j < mph.nid && !found; j++) {         /* a continuous value on a plain page, away from its range's edge */
        const param_desc_t *d;
        id = mph.ent[j].id;
        if ((mph.ent[j].kind & 0x7Fu) != MK_CONT || id >= P_COUNT)
            continue;
        d = track_desc(&trk, id);
        if (trk.p[id] <= d->min + 2 || trk.p[id] >= d->max - 2)
            continue;
        for (i = 0; i < NPAGES && !found; i++)
            for (k = 0; k < 4u; k++)
                if (PAGES[i].scope == SC_TRACK && PAGES[i].graph != GR_MOD && PAGES[i].id[k] == id && !found) {
                    pg = i; slot = k; found = 1;
                }
    }
    for (i = 2; i < P_COUNT && ex == 0xFFFFu; i++) {      /* an untouched one: no entry at i, i - 1 or i - 2 */
        for (j = 0, k = 0; j < mph.nid; j++)
            k |= mph.ent[j].id >= i - 2u && mph.ent[j].id <= i;
        if (!k)
            ex = i;
    }
    expect("a rolled continuous value on a plain page found", found);
    if (!found)
        return;
    mph.fader = 127;
    ok = morph_view(id) == endp(0, 1)[id] && (morph_view_moved(id) == (endp(0, 1)[id] != trk.p[id]));
    mph.fader = 0;
    ok &= morph_view(id) == endp(0, 0)[id] && (morph_view_moved(id) == (endp(0, 0)[id] != trk.p[id]));
    mph.fader = 127;
    expect("(a) fader 127: the card value is End B's (marked if it differs from the Original); fader 0: End A's", ok);
    ui.menu = 0; go_title(PAGES[pg].title); frames(32);
    mph.fader = 126; frames(8);                       /* (cloud job G: at 127 the knob is End B's, below it the Original's) */
    vb = morph_view(id); pb = trk.p[id];
    turn(EN_K1 + slot, 1); frames(8);
    before = trk.p[id] - pb;
    ok = before != 0 && (morph_view(id) - vb) - before >= -1 && (morph_view(id) - vb) - before <= 1 && trk.p[id] == pb + before && !b_pins(0);
    expect("(b) below the B end a knob turn edits the Original by one step; the shown value follows it", ok);
    mph.fader = 127; frames(8);
    vb = morph_view(id); pb = trk.p[id];
    turn(EN_K1 + slot, 1); frames(8);
    ok = trk.p[id] == pb && morph_view(id) != vb && morph_view(id) == endp(0, 1)[id] && pin_get(morph_pins(&mph), id);
    expect("(b2) at the B end (127) the same turn sets End B's value (the Original is as it was), the shown value is B's", ok);
    if (ex != 0xFFFFu)
        expect("(c) a value the morph never moves: shown as stored, no mark", morph_view(ex) == trk.p[ex] && !morph_view_moved(ex));
}

/* -------------------------------------------------------------------- LOAD --- */
static void t_load(void)
{
    fresh();
    morph_page();
    turn(EN_K2, -MORPH_DET); settle();
    turn(EN_K2, MORPH_DET); settle();
    morph_set_fader(50);                                 /* (KNOB 1 is CUTOFF since 2026-11-22) */
    expect("rolled: both ends differ from the Original, the fader at 50", !end_is_base(0, 0) && !end_is_base(0, 1) && mph.nid &&
           mph.fader == 50u);
    turn(EN_PRESET, 1);
    frames(32);
    expect("a sound load (PRESETS): the fader back at A, End A the sound, End B a fresh roll (seeded, the AMOUNT), no history",
           mph.fader == 0u && end_is_base(0, 0) && !end_is_base(0, 1) && rolls(0, 0) == 1u && rolls(0, 1) == 2u &&
           !seed_now(0, 0) && seed_now(0, 1) && mph.nid && mph.preset == trk.preset);
    expect("AMOUNT follows the patch: the loaded sound's own AMOUNT shows on KNOB 4 (the rolled one's too)",
           !trk.user && mph.amount == ds_amount(trk.preset) && mph.ramt[1][mph.top[1]] == mph.amount);
    turn(EN_K4, 7);
    expect("  .. turning KNOB 4 changes the AMOUNT", mph.amount != ds_amount(trk.preset));
    turn(EN_PRESET, 1);
    frames(32);
    expect("  .. the next sound load sets it to that sound's AMOUNT again",
           mph.amount == ds_amount(trk.preset));
}

/* ------------------------------------------------------------ item 154: BREADBIN --- */
/* The owner's steps: #15 BREADBIN on part 1, the LFO 1 DEST page, ROLL (AMOUNT 8), back to the page; again at AMOUNT 50 / 60. What the cards show (ui_draw.c card_vv = morph_view) is what the FADER sounds:
 * at A that is End A = the Original, so a roll of B changes nothing on a card until the fader moves; ROLL A (the end the fader is at) shows at once. The extension slots (TWIN ENV 2 / LFO 1 / LFO 2, SUB,
 * CYCLE: the LFO 2 DEST page's TWIN CUTOFF, the TWIN MOD page) were not taken by card_vv (ids >= 128): at B they showed the Original although the sound was End B's. */
static void pump_audio(void)
{
    int32_t o[2u * CTL];
    uint32_t b;
    for (b = 0; b < 300u; b++) {                        /* (the engine switch and the ~50 ms ramp of a roll run in the audio blocks) */
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
    }
}
static void t_item154(void)
{
    static const uint32_t AM[3] = {8, 50, 60};
    uint32_t n, tot, a, k, ok_a = 1, ok_b = 1, ok_x = 1, ok_msg = 1, ok_mark = 1, moved_b = 0;
    int ok_load = 0;
    static const uint32_t XI[3] = {X_ENV2, X_LFO1, X_LFO2};    /* TWIN ENV 2 / LFO 1 / LFO 2 (set above: TWIN on) */
    static const uint32_t PI[3] = {P_LD_FLT, P_LD_SHP, P_LD_AMP};
    fresh();
    preset_pos(&tot);
    (void)n;
    trk.p[P_TWTYPE] = 1;                             /* a patch with TWIN on and its ENV 2 / LFO 1 / LFO 2 depths set (the morph's ends rebased on it) */
    XV(&trk, X_ENV2) = 30; XV(&trk, X_LFO1) = 20; XV(&trk, X_LFO2) = 25;
    morph_rebase(&trk);
    ok_load = trk.p[P_TWTYPE] != 0;
    expect("item 154: a patch with TWIN on is on the part", ok_load);
    trk.p[P_LD_PIT] = trk.p[P_LD_FLT] = trk.p[P_LD_SHP] = trk.p[P_LD_AMP] = 0;   /* (2026-11-27: his steps start from depths at 0; the power-on patch #1 BABEL VINE has MULTI CUTOFF -11) */
    morph_rebase(&trk);
    go_title("LFO 1 DEST");
    frames(64);
    turn(EN_K2, 17); frames(64); turn(EN_K3, 11); frames(64); turn(EN_K4, 11); frames(64);       /* the owner's page: MULTI CUTOFF 17 %, AMP 11 % */
    expect("  .. the LFO 1 DEST page: MULTI CUTOFF 17 %, AMP 11 % (his numbers)", trk.p[P_LD_FLT] == 17 && trk.p[P_LD_AMP] == 11);
    for (a = 0; a < 3u; a++) {
        int8_t o[P_COUNT];
        morph_page();
        morph_set_fader(0); settle(); pump_audio();      /* the fader at A */
        turn(EN_K4, (int32_t)AM[a] - (int32_t)mph.amount); settle(); pump_audio();
        memcpy(o, mph.base, P_COUNT);
        turn(EN_K2, MORPH_DET); settle(); pump_audio();    /* ROLL B */
        ok_msg &= !strncmp(ui.msg, "ROLLED B", 8);
        go_title("LFO 1 DEST"); frames(64);
        for (k = 0; k < 3u; k++)                        /* the page after the roll, the fader at A: End A = the Original */
            ok_a &= card_vv(&trk.p[PI[k]]) == trk.p[PI[k]] && endp(0, 0)[PI[k]] == trk.p[PI[k]];
        morph_page();
        morph_set_fader(127); settle(); pump_audio();       /* the fader to B */
        go_title("LFO 1 DEST"); frames(64);
        for (k = 0; k < 3u; k++) {
            ok_b &= card_vv(&trk.p[PI[k]]) == endp(0, 1)[PI[k]];
            moved_b += card_vv(&trk.p[PI[k]]) != trk.p[PI[k]];
        }
        for (k = 0; k < 3u; k++)                        /* the extension slots (LFO 2 DEST's TWIN CUTOFF, TWIN MOD's depths): End B's value at B */
            ok_x &= card_vv(&XV(&trk, XI[k])) == morph_curx(&mph, 1)[XI[k]] && morph_view(XW_BASE + XI[k]) == morph_curx(&mph, 1)[XI[k]];
        ok_mark &= card_vv(&XV(&trk, X_ENV2)) == XV(&trk, X_ENV2) || card_mk_next;   /* a moved card carries the morph mark */
    }
    expect("item 154: ROLL B (AMOUNT 8, 50, 60) with the fader at A: the LFO 1 DEST cards still show the Original (End A): nothing to see until the fader moves", ok_a);
    expect("item 154: the fader at B: the cards show the rolled End B, and a rolled value differs from the Original (cards moved: at least 6 of 9)", ok_b && moved_b >= 6u);
    expect("item 154: .. the extension cards too (TWIN ENV 2 / LFO 1 / LFO 2) show End B at B (card_vv takes the wide ids)", ok_x);
    expect("item 154: .. and a card the morph moves carries the morph mark", ok_mark);
    expect("item 154: the roll says ROLLED B on the header (the only sign of it with the fader at A)", ok_msg);
    morph_page();
    morph_set_fader(0); settle(); pump_audio();
    turn(EN_K2, -MORPH_DET); settle(); pump_audio();    /* ROLL A with the fader at A */
    go_title("LFO 1 DEST"); frames(64);
    {
        uint32_t seen = 0;
        for (k = 0; k < 3u; k++)
            seen += card_vv(&trk.p[PI[k]]) != trk.p[PI[k]];
        expect("item 154: ROLL A with the fader at A: the cards change at once (the end the fader is at)", seen >= 2u);
    }
}

/* ---------------------------------------------------------------- SAVE HELD --- */
/* 0.2.17: ONE list of 128 slots (a slot is its saved record, else its sound). Hold SAVE: OVERWRITE #NN, the slot the part's sound came from,
 * K1 picks another; OCT+ writes it, End B and AMOUNT with it. There is no 'new' sound, no shadow copy and no NAME screen. */
static void t_save(void)
{
    int8_t b0[P_COUNT];
    int16_t snd[P_COUNT];
    uint32_t sd, am, pos, total, t2, sl;
    static xb_endb_t ebs, ebl;
    fresh();
    morph_page();
    press(B_SAVE);
    frames(32);
    expect("a press of SAVE on the MORPH page opens the SAVE pages (PATCHES) as everywhere; nothing saved, no dialog",
           !at_home() && str_eq(cur_page()->title, "PATCHES") && !up_count() && !ui.confirm);
    morph_page();
    pos = preset_pos(&total);
    preset_go(pos);                                     /* (a sound, as the browser loads it) */
    frames(32);
    sl = slot_of(&trk);
    memcpy(snd, trk.p, sizeof snd);
    trk.p[P_REL] = (int16_t)(trk.p[P_REL] > 60 ? 10 : 90);   /* (the user's edit) */
    turn(EN_K4, 20);
    turn(EN_K2, MORPH_DET); settle();                   /* ROLL B at AMOUNT 45 */
    morph_set_fader(70);                                /* (KNOB 1 is CUTOFF since 2026-11-22) */
    expect("a sound is in its slot (the browse position), the list is the 128 slots", sl == pos && total == UP_SLOTS && sl < UP_SLOTS);
    hold(B_SAVE);
    expect("SAVE held on MORPH: the OVERWRITE dialog for part 1, offering the slot the sound came from (nothing saved yet); OCT- cancels",
           ui.confirm == CF_SAVE_OVER && ui.confirm_trk == 0u && ui.svs == sl && !up_count() && (press(B_OCTDN), !ui.confirm && !up_count()));
    hold(B_SAVE);
    press(B_OCTUP);
    memcpy(b0, endp(0, 1), P_COUNT);
    morph_b_get(&ebs);                               /* End B as saved: every value, AMOUNT + 1 */
    sd = seed_now(0, 1);
    am = mph.amount;
    expect("  OCT+: SAVED #NN, still on MORPH; one record, in that slot; the part plays that slot now",
           up_count() == 1u && up_used(sl) && !strncmp(ui.msg, "SAVED", 5) && str_eq(cur_page()->title, "MORPH") && trk.user == sl + 1u &&
           eb_same(&up_rec(sl)->endb, &ebs) && up_value(up_rec(sl), P_REL) == trk.p[P_REL]);
    expect("the browser: the slot stays in its place (same position, same length 128)", preset_pos(&t2) == pos && t2 == UP_SLOTS && preset_at(pos) == sl);
    turn(EN_K4, -30);                                   /* AMOUNT 15, another B, another sound */
    turn(EN_PRESET, 1);
    frames(32);
    expect("(control) another sound: End B is another roll", memcmp(endp(0, 1), b0, P_COUNT) != 0);
    turn(EN_PRESET, -1);
    frames(32);
    morph_b_get(&ebl);
    (void)sd;
    expect("PRESETS back one: the saved slot loads: fader at A, the saved sound, End B exactly as saved (every value, AMOUNT)",
           trk.user == sl + 1u && mph.fader == 0u && end_is_base(0, 0) && trk.p[P_REL] != snd[P_REL] &&
           !memcmp(endp(0, 1), b0, P_COUNT) && eb_same(&ebl, &ebs) && mph.amount == am);
    hold(B_SAVE);
    press(B_OCTUP);
    expect("SAVE held over it again: the same slot (no second one)", up_count() == 1u && up_used(sl) && !strncmp(ui.msg, "SAVED", 5) && preset_pos(&t2) == pos);
    up_ui(1u, sl);                                      /* RESTORE */
    preset_go(pos);
    frames(32);
    expect("RESTORE: the sound back in the slot; loading it gives the sound",
           !up_count() && preset_at(pos) == sl && trk.user == 0u && slot_of(&trk) == sl && !memcmp(trk.p, snd, sizeof snd));
    confirm_open(CF_INIT_SOUND, 0u);
    press(B_OCTUP);
    hold(B_SAVE);
    press(B_OCTUP);                                     /* (INIT SOUND: SAVE offers the slot it belongs to; OCT+ writes) */
    expect("after INIT SOUND: SAVE held offers the slot of the first sound; OCT+ saves it there (no NAME screen)",
           up_count() == 1u && !name_on() && !strncmp(ui.msg, "SAVED", 5) && trk.user != 0u && up_used(trk.user - 1u));
}

/* ---------------------------------------------------------------- SETTINGS --- */
static void power_cycle(void)                           /* the morph's RAM gone, the settings bytes kept (flash) */
{
    uint8_t keep[3] = {favorites.snd[15][12], favorites.snd[15][13], favorites.snd[15][8]};
    ui_power_on();
    favorites.snd[15][12] = keep[0];
    favorites.snd[15][13] = keep[1];
    favorites.snd[15][8] = keep[2];
    frame();
}
static void t_settings(void)
{
    fresh();
    frames(2500);
    expect("the default AMOUNT writes nothing (the byte stays 0, no flash write at power-on)",
           !favorites.snd[15][12] && !ui.mset_dirty);
    morph_page();
    turn(EN_K4, 40 - (int)mph.amount);
    settings_at(MI_RARP);
    turn(EN_K1, 1);
    settings_at(MI_RPITCH);
    turn(EN_K1, 1);
    ui.menu = 0;
    frame();
    expect("AMOUNT 40 into the settings byte (1 + %), a save queued", favorites.snd[15][12] == 41u && ui.mset_dirty);
    frames(2200);
    expect("  .. saved once the knob rested ~2 s (settings_save)", !ui.mset_dirty);
    power_cycle();
    expect("after a power cycle: the part's AMOUNT = its sound's (the settings keep 40 as the player's own), ARP and PITCH ON; the ends' rolls and the fader not kept",
           mph.amount == ds_amount(trk.preset) && favorites.snd[15][12] == 41u && rolls(0, 0) == 1u && !mph.fader &&
           morph.cfg == (MC_ARP | MC_PIT) && !trk.user);
    favorites.snd[15][12] = 0xFF;
    frame();
    expect("an unknown code reads as the default (15 %)", mph.amount == MORPH_AMOUNT_DEF);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    t_round();
    t_knobs();
    t_gesture();
    t_far();
    t_midi();
    t_matrix();
    t_view();
    t_load();
    t_item154();
    t_save();
    t_settings();
    t_editb();
    printf("morphui: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
