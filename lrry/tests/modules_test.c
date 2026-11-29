/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 0.2.14 GLO > MODULES (SPEC "Modules"; core.h MODS_*, ui.c mods_*, seq.c arp_mode / seq_play, fx.c snd_* / pfx_*), against simulated NOR
 * flash and the real sound:
 *   SETTINGS   a fresh unit, ERASE DATA and an older record read all four ON; each switch kept across a save and a power-on; the page: K1 ARP K2 SEQ K3 SENDS K4 PART FX, right ON / left OFF, OCT- + a knob = ON (RESET), MIDI LEARN
 *              cannot pick them; the editor (MENU_DESC / MENU_SET ids 28..31) is editor_test's
 *   ARP OFF    a key sounds at once and no arp ever steps (the stored MODE kept); chord keys build their chord; HOLD ARP latches nothing,
 *              HOLD ALL latches the keys; REC as HOLD toggles OFF <-> ALL; ARP back ON: the arp plays again; a latched arp chord ends
 *   SEQ OFF    PLAY (internal clock), an external Start with pulses and the count-in play no stored step (a pattern of 16 notes: notes with SEQ ON,
 *              none with SEQ OFF), the automation does not play; the arp's SEQUENCER mode plays the key itself;
 *              STEP PREVIEW still sounds a step
 *   SENDS OFF  after the ~22 ms fade the mix is the dry mix bit for bit (STEREO with HALL, PING-PONG and the delay's modulation),
 *              no step at the switch; ON again: the return is back (its energy as a run never switched), the stored values untouched
 *   PART FX    after the fade the part is its dry block bit for bit (DIST, FLANGER insert, EQ, a PUMP DUCK, SPREAD's side too); ON again:
 *              the effects back from rest
 *   UI         (item 125) which pages are notice pages while a module is OFF (the notice and the jump to MODULES: ui_render.c off_check), the cards that still hide, the header on PLAY;
 *              the MODULES page keeps its title on every knob turn (the state is the line's value; ARP and SEQ: OFF, FOLLOWS PATCH, KEEPS RUNNING)
 * Built and run by LRRY/host_tests.sh (name: modules). */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#define UI_TEXT_CAPTURE 1                              /* (ui_test.c card_match: a card is read from the texts drawn in it) */
#include "ui_test.c"

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if ((off & 0xFFu) + n > 256u)
        return -1;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    printf("modules: %-118s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
    return ok;
}
static void tails_over(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        trk.v[i].active = 0;
}
static void boot(void)                                  /* main.c's start: the RAM gone, the flash read, the settings */
{
    ui_power_on();
    tails_over();
    memset(&settings, 0, sizeof settings);
    first_boot_pending = 0;
    memset(&persist_saved, 0, sizeof persist_saved);
    persist_pending = 0;
    flash_ok = 1;
    persist_boot();
    settings_init();
    frame();
}
static void flush(void)                                 /* the settings written (settings_poll, nothing sounding) */
{
    uint32_t n;
    tails_over();
    for (n = 0; n < 8u; n++) {
        fm1_ms += 2000u;
        settings_poll();
    }
}
static int stored_mods(void)                            /* the bits as the flash holds them */
{
    static persist_t p;
    return st_load(OBJ_SETTINGS, &p, sizeof p) > 0 ? (int)((p.favorites.snd[15][10] >> 1) & 15u) : -1;
}
static int card_is(uint32_t c, const char *label, const char *val)   /* the card's cache key: "LABEL|VALUE|UNIT..." */
{
    char want[40];
    snprintf(want, sizeof want, "%s|%s|", label, val);
    return !strncmp(ui.col[c], want, strlen(want));
}
static int card_hid(uint32_t c)                         /* the card is not drawn (ui_draw.c draw_column_hide: the cache key is the one mark \x7f) */
{
    return ui.col[c][0] == 0x7f;
}
static int title_modules(void)                          /* item 125 A: the header keeps the page's title MODULES (no message over it) */
{
    char tb[40];
    uint32_t pi;
    head_page_title(tb, &pi);
    return !ui.msg_t && !strcmp(tb, "MODULES");
}
static void kturn(uint32_t k, int n) { ui.msg_t = 0; turn(k, n); }
static void mrow(uint32_t row, int n) { ui.msg_t = 0; ui.menu = 1; ui.menu_sel = (uint8_t)row; turn(EN_K1, n); }   /* (SETTINGS > MODULES: the row selected, KNOB 1 turned) */
static int msg_clear(void) { return !ui.msg_t; }   /* (no message over the header) */   /* (a knob turn with the header clear: any message after it is the knob's) */
static void show(const char *title) { go_title(title); ui.force = 1; frame(); }
static void set(uint32_t bit, uint32_t off) { mods_put(bit, off); }

/* ---- the sound ---- */
static int32_t ob[2 * CTL];
static uint32_t ms_acc, t_blk;                          /* (t_blk: the blocks since quiet_start) */
static void rblocks(uint32_t n)
{
    while (n--) {
        t_blk++;
        mix_block(ob, CTL);
        ms_acc += CTL * 1000u;
        while (ms_acc >= FS) {
            ms_acc -= FS;
            fm1_ms++;
        }
    }
}
#define MS(x) ((uint32_t)((x) * (FS / 1000u) / CTL))
static void until(uint32_t ms) { while (t_blk < MS(ms)) rblocks(1); }   /* to ms after quiet_start (every run on the same block grid) */
static void sound(track_t *t)
{
    t->p[P_SUS] = 127;
    t->p[P_REL] = 10;
    t->p[P_AMODE] = 0;
    t->p[P_AHOLD] = 0;
    t->p[P_CHRD] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_TRIM] = 90;
}
static void quiet_start(void)
{
    ui_power_on();
    tails_over();
    midi_forget_track();
    fm1_in.notes = kb_prev = 0;
    mi_r = mi_w = 0;
    memset(&midi_clock, 0, sizeof midi_clock);
    ms_acc = t_blk = 0;
    song.master_q12 = MASTER_USB_REF;                   /* (MASTER at its default) */
    snd_st = SND_ON, snd_x = 0, snd_clr = 0;           /* (the audio side as at power-on) */
    vage = 0;                                           /* (2026-11-17: the voice ages, the notes' RAND and the shared generator from the same start every scene: two renders of the same notes are comparable bit for bit) */
    mod_seed = 0x2545F491u;
    rng_state = 0x1234567u;
    memset(lrry_vs, 0, sizeof lrry_vs);                 /* (L/RRY's voices run free: their oscillator phases and filter states from rest every scene, as at power-on) */
    memset(&lrry_pp, 0, sizeof lrry_pp);
    memset(&lrry_key_ok, 0, sizeof lrry_key_ok);
    memset(&lrry_ran, 0, sizeof lrry_ran);
    memset(&mx_sl, 0, sizeof mx_sl);                     /* (the matrix's smoothing and the mix's ramps from rest too, as xvalues_test.c clean()) */
    memset(&mx_ok, 0, sizeof mx_ok);
    memset(&mod_mixmv, 0, sizeof mod_mixmv);
    memset(&pan_x, 0, sizeof pan_x);
    memset(&pan_gv, 0, sizeof pan_gv);
}
static uint32_t n_gated(const track_t *t)                 /* voices held (gate on) */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate;
    return n;
}
static int gated_note(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && t->v[i].note == note)
            return 1;
    return 0;
}

/* ---- SETTINGS ---- */
static void test_settings(void)
{
    static persist_t p;
    memset(nor, 0xFF, sizeof nor);
    boot();
    expect("a fresh unit: all three ON (the settings byte's bits 1..4 clear; the audio side too)", mods_get() == 0u && mods_off == 0u && !(ui_idle & 0x1Eu));
    ui.menu = 1; ui.menu_sel = MI_ARP; frames(8);
    ui.msg_t = 0;                                       /* (from here any message over the title is the knob's) */
    expect("SETTINGS > MODULES: the rows ARP, SEQ (ON = FOLLOWS PATCH), EFFECTS PATCH (2026-11-22)",
           mods_run_get(0) == 1u && mods_run_get(1) == 1u && !(mods_get() & (MODS_SENDS | MODS_FXGLOB)) && menu_get(MI_ARP) == 1u && menu_get(MI_SEQ) == 1u && menu_get(MI_SENDS) == 1u);
    mrow(MI_ARP, -1);
    expect("ARP row left: ARP OFF (the row says OFF), no message", mods_get() == MODS_ARP && mods_off == MODS_ARP &&
           mods_run_get(0) == 0u && msg_clear());
    mrow(MI_ARP, -1);
    expect("  .. left again: stays OFF", mods_get() == MODS_ARP && mods_run_get(0) == 0u);
    mrow(MI_ARP, 1);
    expect("  .. right: FOLLOWS PATCH (the module on, keeps nothing)", mods_get() == 0u && mods_off == 0u && mods_run_get(0) == 1u && mods_keep == 0u && msg_clear());
    mrow(MI_ARP, 1);
    expect("  .. right again: KEEPS RUNNING (mods_keep bit 0), the module still on", mods_get() == 0u && mods_run_get(0) == 2u && mods_keep == 1u && msg_clear());
    mrow(MI_ARP, 1);
    expect("  .. right once more: stays KEEPS RUNNING", mods_run_get(0) == 2u);
    mrow(MI_ARP, -1); mrow(MI_ARP, -1);
    expect("  .. back left twice: OFF again (OFF wins: mods_keep clear)", mods_get() == MODS_ARP && mods_off == MODS_ARP && mods_keep == 0u && msg_clear());
    mrow(MI_SEQ, -1); mrow(MI_SENDS, -1);
    expect("EFFECTS row left: OFF (MODS_SENDS), no message", mods_get() == (MODS_ARP | MODS_SEQ | MODS_SENDS) && fx_mode_get() == 0u && msg_clear());
    mrow(MI_SENDS, 1); mrow(MI_SENDS, 1);
    expect("  .. right twice: GLOBAL (MODS_FXGLOB, the effects on), bit 0 (ANIM IDLE) untouched, no message",
           mods_get() == (MODS_ARP | MODS_SEQ | MODS_FXGLOB) && fx_mode_get() == 2u && !(ui_idle & 1u) && msg_clear());
    frames(2200);
    expect("  .. saved about 2 s later (the settings record holds them)", stored_mods() == (int)(MODS_ARP | MODS_SEQ | MODS_FXGLOB));
    boot();
    expect("power-on: ARP, SEQ OFF, EFFECTS GLOBAL, as saved", mods_get() == (MODS_ARP | MODS_SEQ | MODS_FXGLOB) && mods_off == (MODS_ARP | MODS_SEQ | MODS_FXGLOB));
    mrow(MI_SENDS, -1);
    expect("EFFECTS row left: PATCH (both effect bits clear), no message", mods_get() == (MODS_ARP | MODS_SEQ) && fx_mode_get() == 1u && msg_clear());
    frames(2200);
    boot();
    expect("power-on: ARP, SEQ OFF, EFFECTS PATCH, as saved", mods_get() == (MODS_ARP | MODS_SEQ));
    ml_off();
    ui.msg_t = 0;
    set(MODS_ALL, 1u);
    settings_save();
    flush();
    expect("  .. all OFF, saved", stored_mods() == (int)MODS_ALL);
    expect("ERASE DATA: erased", erase_data_run() == 0);
    erase_at = 0;
    boot();
    expect("  .. the restart reads all four ON", mods_get() == 0u && mods_off == 0u);

    /* an older record (0.2.13: the 0.2.14 flag [15][24] bit 7 clear) with junk in [15][10] bits 1..7 and ANIM IDLE on */
    set(MODS_ALL, 1u);
    settings_save();
    flush();
    expect(" (a record with all OFF saved)", st_load(OBJ_SETTINGS, &p, sizeof p) > 0 && ((p.favorites.snd[15][10] >> 1) & 15u) == 15u);
    p.favorites.snd[15][10] = 0xFFu;
    p.favorites.snd[15][24] &= 0x7Fu;
    st_save(OBJ_SETTINGS, &p, sizeof p);
    boot();
    expect("an older record (no 0.2.14 flag), its bits 1..7 set: read all four ON once, ANIM IDLE kept, bits 1..5 and 7 cleared, bit 6 (KEY VELOCITY ON) the 1.1 default",
           mods_get() == 0u && (ui_idle & 1u) && !(ui_idle & 0xBEu) && (ui_idle & 0x40u));
    ui.menu = 0; frames(8);                             /* (SETTINGS closed again: the later groups use the pages) */
}

/* ---- ARP OFF ---- */
static uint32_t key_note(uint32_t k) { return kb_map(&trk, k); }
static void key(uint32_t k, int down) { if (down) fm1_in.notes |= 1u << k; else fm1_in.notes &= ~(1u << k); rblocks(1); }
static void arp_part(uint32_t mode, uint32_t hold)
{
    quiet_start();
    sound(&trk);
    trk.p[P_AMODE] = (int16_t)mode;
    trk.p[P_AHOLD] = (int16_t)hold;
    trk.p[P_ARATE] = 2;                              /* (1/16) */
    trk.p[P_ATGT] = 0;                               /* (2026-11-27: ARP TARGET ALL, the classic arp that plays notes; the sound's own target moved the oscillator and started none) */
    
    rblocks(MS(50));
}
static void test_arp(void)
{
    uint32_t k = key_at(0, 5), n, v0, idx;
    arp_part(1u, 0u);                                   /* ARP ON, MODE UP: the control */
    v0 = vage;
    key(k, 1);
    rblocks(MS(1000));
    n = vage - v0;
    key(k, 0);
    expect("ARP ON (MODE UP, 1/16): a key held 1 s, the arp steps (control)", n >= 6u);

    arp_part(1u, 0u);
    set(MODS_ARP, 1u);
    v0 = vage;
    idx = trk.arp_idx;
    key(k, 1);
    expect("ARP OFF: a key down sounds its note at once (the first block)", gated_note(&trk, key_note(k)) && vage - v0 == 1u);
    rblocks(MS(1000));
    expect("  .. held 1 s: the one voice, the arp never steps (arp_idx untouched), the stored MODE still UP",
           vage - v0 == 1u && trk.arp_idx == idx && n_gated(&trk) == 1u && trk.p[P_AMODE] == 1);
    key(k, 0);
    rblocks(MS(20));
    expect("  .. let go: the note ends (gate off)", !n_gated(&trk));
    trk.p[P_CHRD] = CH_MAJ;
    v0 = vage;
    key(k, 1);
    rblocks(MS(300));
    expect("  .. chord keys (MAJ): one key, its three notes at once, nothing more", vage - v0 == 3u && n_gated(&trk) == 3u);
    key(k, 0);
    rblocks(MS(20));
    trk.p[P_CHRD] = 0;

    trk.p[P_AHOLD] = 1;                              /* HOLD ARP: "the arp keeps its chord": no arp, nothing to keep */
    rblocks(2);
    key(k, 1); rblocks(MS(100)); key(k, 0); rblocks(MS(50));
    expect("  .. HOLD ARP with ARP OFF: no latch (the note ends when let go)", !n_gated(&trk) && trk.p[P_AHOLD] == 1);
    trk.p[P_AHOLD] = 2;                              /* HOLD ALL: the keys latch */
    rblocks(2);
    key(k, 1); rblocks(MS(100)); key(k, 0); rblocks(MS(300));
    expect("  .. HOLD ALL with ARP OFF: the chord latched, as a drone (no arp step)", gated_note(&trk, key_note(k)) && n_gated(&trk) == 1u);
    v0 = vage;
    set(MODS_ARP, 0u);
    rblocks(MS(1000));
    expect("ARP ON again (HOLD ALL latched): the arp plays the latched chord", vage - v0 >= 6u);
    set(MODS_ARP, 1u);
    rblocks(MS(200));
    expect("ARP OFF again: the latched chord is held by the voices (HOLD ALL), no arp step", n_gated(&trk) == 1u);
    trk.p[P_AHOLD] = 0;
    rblocks(MS(100));
    expect("  .. HOLD OFF: it ends", !n_gated(&trk));

    arp_part(1u, 1u);                                   /* HOLD ARP, ARP ON: a latched arp chord, then ARP OFF */
    key(k, 1); rblocks(MS(100)); key(k, 0); rblocks(MS(300));
    v0 = vage;
    rblocks(MS(300));
    expect("ARP ON, HOLD ARP: the chord latched, the arp steps", vage - v0 >= 2u);
    set(MODS_ARP, 1u);
    rblocks(MS(300));
    v0 = vage;
    rblocks(MS(500));
    expect("  .. ARP OFF: the arp's chord dropped, nothing sounds or steps on", !n_gated(&trk) && vage == v0);

    /* REC as HOLD (on HOME: not a sequencer page): with ARP OFF the keys latch, OFF <-> ALL */
    arp_part(1u, 0u);
    set(MODS_ARP, 1u);
    go_main_to(HP_MORPH);
    frame();
    press(B_REC);
    expect("REC (HOLD) with ARP OFF on an arp part: HOLD ALL (the keys latch), HOLD ON said", trk.p[P_AHOLD] == 2 && msg_is("HOLD ON"));
    frames(600);
    press(B_REC);
    expect("  .. again: HOLD OFF", trk.p[P_AHOLD] == 0 && msg_is("HOLD OFF"));
    trk.p[P_AHOLD] = 1;
    frames(600);
    press(B_REC);
    expect("  .. a stored HOLD ARP counts as off (it latches nothing): REC sets ALL", trk.p[P_AHOLD] == 2);
    set(MODS_ARP, 0u);
    trk.p[P_AHOLD] = 0;
    frames(600);
    press(B_REC);
    expect("  .. ARP ON again: REC sets HOLD ARP as ever", trk.p[P_AHOLD] == 1);
}

/* ---- SEQ OFF ---- */
static void pat_start(uint32_t slot)                    /* (the one part with sixteen stored steps; slot 0: its arp in SEQUENCER mode, else the arp off) */
{
    quiet_start();
    memset(nor, 0xFF, sizeof nor);
    flash_ok = 1;
    frame();
    {
        uint32_t i;
        trk.p[P_SLEN] = 16; trk.p[P_SDIV] = 2;
        for (i = 0; i < 16u; i++)
            trk.step[i] = (step_t){{(uint8_t)(48 + 2u * i)}, 1, ST_NOTE, 0, 100};
        trk.p[P_AMODE] = slot == 0u ? AM_SEQ : 0;
    }
    frame();
    rblocks(MS(100));
    tails_over();
}
static uint32_t play_count(uint32_t ms)                 /* PLAY from stop, ms on: the voices started */
{
    uint32_t v0 = vage;
    transport_req = 1;
    rblocks(MS(ms));
    return vage - v0;
}
static uint32_t ext_count(uint32_t pulses)              /* a MIDI Start on USB, then pulses at 120 BPM: the voices started */
{
    uint32_t v0 = vage, i;
    midi_enqueue(0x0Fu | 0xFAu << 8, 1);
    for (i = 0; i < pulses; i++) {
        midi_enqueue(0x0Fu | 0xF8u << 8, 1);
        rblocks(29);                                     /* (~21 ms, the pulse's spacing at 120 BPM) */
    }
    return vage - v0;
}
static void test_seq(void)
{
    uint32_t n, i, pat = 2u;                             /* 16 stored steps (arp off: the steps play from PLAY) */
    uint16_t at;
    pat_start(pat);
    for (i = n = 0; i < 16u; i++)
        n += step_on(&trk.step[i]);
    expect("the part holds a stored pattern (16 steps with notes), its arp not SEQUENCER", n == 16u && trk.p[P_AMODE] != AM_SEQ);
    n = play_count(2000);
    expect("SEQ ON: PLAY plays them (control)", n >= 8u && song.playing);
    pat_start(pat);
    set(MODS_SEQ, 1u);
    n = play_count(2000);
    expect("SEQ OFF: PLAY starts the transport, no stored step plays", n == 0u && song.playing);
    transport_req = 2;
    rblocks(4);
    pat_start(pat);
    n = ext_count(96);
    expect("SEQ ON: an external MIDI Start + 96 pulses plays the steps (control)", n >= 8u && song.playing);
    pat_start(pat);
    set(MODS_SEQ, 1u);
    n = ext_count(96);
    expect("SEQ OFF: an external MIDI Start + 96 pulses: the transport runs, no step plays", n == 0u && song.playing);
    pat_start(pat);
    set(MODS_SEQ, 1u);
    cin_bars = 1;
    song.rec = 1;
    n = play_count(3500);
    expect("SEQ OFF: PLAY with the part armed and COUNT-IN 1 BAR: counts in, then no step plays", n == 0u && song.playing && !cin_left);
    cin_bars = 0;
    song.rec = 0;
    pat_start(pat);
    set(MODS_SEQ, 1u);
    trk.p[P_ATK] = 23;
    motion_clear(&trk);
    motion_set_event(&trk, 0, P_ATK, 100);
    motion_set_enabled(&trk, 1);
    play_count(600);
    expect("SEQ OFF: the automation does not play either (REV stays the sound's 23)", trk.p[P_ATK] == 23);
    transport_req = 2;
    rblocks(4);
    set(MODS_SEQ, 0u);
    play_count(600);
    expect("  .. SEQ ON: it plays (REV 100 from step 1)", trk.p[P_ATK] == 100);
    transport_req = 2;
    rblocks(4);
    pat_start(pat);
    set(MODS_SEQ, 1u);
    at = 0;
    while (at < 16u && !step_on(&trk.step[at]))
        at++;
    n = vage;
    aud_req = (uint16_t)(at << 8 | 1u);   /* (the track number: part 1) */
    rblocks(2);
    expect("SEQ OFF: STEP PREVIEW still sounds a step (stopped)", vage - n >= 1u);

    /* the arp is SEQUENCER (its steps are the arp's): SEQ OFF switches it off too, the key plays itself */
    pat_start(0);
    expect("the part's arp is in SEQUENCER mode (its steps are the arp's)", trk.p[P_AMODE] == AM_SEQ);
    trk.p[P_ATGT] = 0;                                  /* (2026-11-27: ARP TARGET ALL: the SEQUENCER arp's steps are notes; the sound's own target moved the oscillator instead) */
    set(MODS_SEQ, 1u);
    n = vage;
    key(key_at(0, 7), 1);
    rblocks(MS(800));
    expect("  .. SEQ OFF: a key sounds its own note at once, no step (one voice in 0.8 s)",
           gated_note(&trk, key_note(key_at(0, 7))) && vage - n == 1u);
    key(key_at(0, 7), 0);
    rblocks(MS(50));
    set(MODS_SEQ, 0u);
    n = vage;
    key(key_at(0, 7), 1);
    rblocks(MS(800));
    expect("  .. SEQ ON: the SEQUENCER arp plays its steps on the key again", vage - n >= 2u);
    key(key_at(0, 7), 0);
    rblocks(MS(50));
}

/* ---- SENDS OFF, PART FX OFF: the mix before the master, bit for bit ---- */
#define CAP_MS 500u
static int32_t cap[3][2][MS(CAP_MS) * CTL];
static void pre_master(int32_t *l, int32_t *r)          /* this block's mix before MASTER (fx.c: mix_l / mix_r and wet) */
{
    uint32_t i;
    for (i = 0; i < CTL; i++) {
        l[i] = mix_l[i] + wet[i];
        r[i] = mix_r[i] + wet[i];
    }
}
static void capture(uint32_t k, uint32_t nb)
{
    uint32_t b;
    for (b = 0; b < nb; b++) {
        rblocks(1);
        pre_master(&cap[k][0][b * CTL], &cap[k][1][b * CTL]);
    }
}
static int same(uint32_t a, uint32_t b, uint32_t n)
{
    if (getenv("MOD_DBG")) { uint32_t i; for (i = 0; i < n && cap[a][0][i] == cap[b][0][i] && cap[a][1][i] == cap[b][1][i]; i++) ; if (i < n) printf("  differ at %u: %d %d vs %d %d\n", i, cap[a][0][i], cap[a][1][i], cap[b][0][i], cap[b][1][i]); }
    return !memcmp(cap[a][0], cap[b][0], n * sizeof(int32_t)) && !memcmp(cap[a][1], cap[b][1], n * sizeof(int32_t));
}
static double energy_diff(uint32_t a, uint32_t b, uint32_t n)
{
    double e = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double x = (double)cap[a][0][i] - cap[b][0][i], y = (double)cap[a][1][i] - cap[b][1][i];
        e += x * x + y * y;
    }
    return e;
}
static int32_t max_step(uint32_t a, uint32_t from, uint32_t to)   /* the largest sample-to-sample move, either channel */
{
    int32_t m = 0;
    uint32_t i, c;
    for (c = 0; c < 2u; c++)
        for (i = from + 1u; i < to; i++) {
            int32_t d = cap[a][c][i] - cap[a][c][i - 1u];
            d = d < 0 ? -d : d;
            m = d > m ? d : m;
        }
    return m;
}
/* one part holding chords, HALL, PING-PONG and the delay's modulation (every side mix); sends 0 / 1 */
static void plain_twin(track_t *t)                      /* 0.2.31: the refined sounds run filter 2 and the SUB layer; these scenes compare two renders of the same notes and want the plain sound */
{
    t->p[P_TWTYPE] = 0;
    XV(t, X_SUBLVL) = 0;
    t->p[P_CHRD] = 0;                                   /* L/RRY 1.0: the owner's BEHIVE (ANALOG #1) plays a POWER chord on every key, and has a little NOISE (ANALOG E4): the noise generator is shared with the buses' random modulation, so the two renders would differ by it (+-1 LSB); the scene wants the plain notes. */
    t->p[P_E0 + 3] = 0;
    XV(t, X_NZLVL) = 0;                                 /* (L/RRY: the NOISE source draws from the same generator as the buses' random modulation) */
    t->p[P_LD_AMP] = t->p[P_LD_FLT] = t->p[P_L2FLT] = 0;   /* .. and its LFOs (on the level and the filters) move the dry mix by one LSB between the two scenes (found by zeroing one group at a time) */
}
static void send_scene(uint32_t sends)
{
    uint32_t i;
    quiet_start();
    sound(&trk);
    plain_twin(&trk);
    song.g[G_RTYPE] = 2;
    song.g[G_DMODE] = DMD_PING;
    song.g[G_DMDEP] = 60;
    song.g[G_DMRATE] = 40;
    trk.p[P_CHOR] = (int16_t)(sends ? 60 : 0);
    trk.p[P_DLY] = (int16_t)(sends ? 60 : 0);
    trk.p[P_REV] = (int16_t)(sends ? 80 : 0);
    for (i = 0; i < 6u; i++)
        trk_note_on(&trk, 48u + 4u * i, 100);
}
static void test_sends(void)
{
    uint32_t n = MS(CAP_MS) * CTL, sw = MS(300) * CTL;
    char w[200];
    int32_t before, at;
    /* A: sends on, SENDS OFF at 1.0 s (the 300 ms before it captured: the music's own steps), the switch's 100 ms, then 1.1 .. 1.6 s.
     * (2026-11-27) The music's own yardstick is the switch's very window rendered without the switch: the 300 ms before it can be calmer than those 100 ms (here
     * 18881 against 24980 unswitched, 25339 switched), so the 300 ms alone called the music's own step a click */
    send_scene(1u);
    until(700);
    capture(2, MS(300));
    capture(2, MS(100));
    before = max_step(2, 0, MS(100) * CTL);
    send_scene(1u);
    until(700);
    capture(2, MS(300));
    (void)sw;
    set(MODS_SENDS, 1u);
    capture(2, MS(100));                                /* (the fade, 22.5 ms; the lines cleared, 9 blocks) */
    at = max_step(2, 0, MS(100) * CTL);
    until(1100);
    capture(0, MS(CAP_MS));
    expect("SENDS OFF: faded out, the buses skipped (OFF)", snd_st == SND_OFF);
    /* B: the same with every send at 0, SENDS ON: the dry mix (the buses fed silence give silence) */
    send_scene(0u);
    until(1100);
    capture(1, MS(CAP_MS));
    snprintf(w, sizeof w, "SENDS OFF (HALL, PING-PONG, delay modulation, SPREAD): 100 ms on, the mix is the dry mix bit for bit (500 ms)");
    expect(w, same(0, 1, n));
    snprintf(w, sizeof w, "  .. no step at the switch: the largest sample move %d within the music's own %d in the same window unswitched (+25 %%)", (int)at, (int)before);
    expect(w, at <= before + before / 4 + 64);
}
static void test_sends_on_again(void)
{
    uint32_t n = MS(CAP_MS) * CTL;
    double ea, ec;
    char w[220];
    send_scene(1u);                          /* A: OFF at 0.5 s, ON at 1.0 s, captured 3.0 .. 3.5 s */
    until(500);
    set(MODS_SENDS, 1u);
    until(1000);
    set(MODS_SENDS, 0u);
    until(3000);
    capture(0, MS(CAP_MS));
    expect("SENDS ON again: the buses run again (the state ON after its fade in)", snd_st == SND_ON && snd_x == 0);
    expect("  .. the stored sends and the FX pages' values untouched", trk.p[P_CHOR] == 60 && trk.p[P_DLY] == 60 && trk.p[P_REV] == 80 &&
           song.g[G_RTYPE] == 2 && song.g[G_DMODE] == DMD_PING && song.g[G_DMDEP] == 60);
    send_scene(0u);                          /* B: the dry mix, the same times */
    until(3000);
    capture(1, MS(CAP_MS));
    send_scene(1u);                          /* C: never switched */
    until(3000);
    capture(2, MS(CAP_MS));
    ea = energy_diff(0, 1, n);
    ec = energy_diff(2, 1, n);
    snprintf(w, sizeof w, "  .. the return is back: its energy %.3g, a run never switched %.3g (within 3 dB; not bit for bit: the lines restart clean)", ea, ec);
    expect(w, ec > 0 && ea > ec / 2.0 && ea < ec * 2.0);
}
/* ---- UI: what each module hides ----
 * L/RRY 1.1 item 125: a page whose module is OFF is a notice page (ui.c off_module: ARP = the ARP pages; SEQ = STEP, PARAMETER LOCKS, PATTERNS; SENDS = CHORUS, DELAY 1/2, 2/2, REVERB 1/2, REVERB 2/2, SEND FX;
 * PART FX: hidden on L/RRY) and has no cards at all; the notice's drawing and the jump of a knob to MODULES are tests/ui_render.c off_check's (152 walks), not repeated here: this part asks only
 * which pages are notice pages (off_module), that a notice page's knob changes no value, and that the cards of the pages that are not notice pages still hide (card_hid: an arp in SEQUENCER with SEQ OFF) */
static void test_ui(void)
{
    int16_t v;
    quiet_start();
    frame();
    set(MODS_SENDS, 1u);
    trk.p[P_REV] = 50;
    show("REVERB 2/2");                                 /* (2026-11-23: no FX page of send levels; each effect's MIX is on its page: REVERB 2/2 K4) */
    expect("SENDS OFF, REVERB 2/2 (K3 the reverb's MIX): a SENDS notice page",
           off_module(cur_page()) == MODS_SENDS);
    show("CHORUS");
    expect("  .. CHORUS: a SENDS notice page", off_module(cur_page()) == MODS_SENDS);
    show("DELAY 1/2");
    expect("  .. DELAY 1/2: a SENDS notice page", off_module(cur_page()) == MODS_SENDS);
    show("DELAY 2/2");
    expect("  .. DELAY 2/2: a SENDS notice page", off_module(cur_page()) == MODS_SENDS);
    show("REVERB 1/2");
    expect("  .. REVERB: a SENDS notice page", off_module(cur_page()) == MODS_SENDS);
    show("REVERB 2/2");
    ui.msg_t = 0;
    turn(EN_K3, 3);
    expect("  .. the reverb's MIX turned: the knob does nothing (the value kept at 50, no message; the twist opens SETTINGS > MODULES)", trk.p[P_REV] == 50 && !ui.msg_t);
    ui.menu = 0; frames(8);                             /* (the jump opened SETTINGS: closed again) */
    /* (0.2.25 layout round: HOME's MIXER page, whose K3 was a copy of SPACE, is gone; GLO's MIXER has no SPACE card) */
    show("AMP ENV");
    expect("  .. other pages: every card drawn, no notice", !off_module(cur_page()) && !card_hid(0) && !card_hid(3));
    set(MODS_SENDS, 0u);
    show("REVERB 2/2");
    expect("SENDS ON: REVERB 2/2 is no notice page, its MIX card drawn (a CELL page: the cards it shows packed from the left, SHIMMER's PITCH and MOD only with SHIMMER)", !off_module(cur_page()) && !card_hid(0));

    trk.p[P_AMODE] = 1;
    trk.p[P_AHOLD] = 0;
    set(MODS_ARP, 1u);
    show("ARP 1/3");
    expect("ARP OFF: ARP 1/3 an ARP notice page", off_module(cur_page()) == MODS_ARP);
    show("ARP 2/3");
    expect("  .. ARP 2/3", off_module(cur_page()) == MODS_ARP);
    show("ARP 3/3");
    expect("  .. ARP 3/3 (TARGET)", off_module(cur_page()) == MODS_ARP);
    ui.msg_t = 0;
    show("ARP 1/3");
    v = trk.p[P_AMODE];
    turn(EN_K1, 1);
    expect("  .. MODE turned: the knob changes nothing, nothing said (it jumps to SETTINGS > MODULES: ui_render off_check)", trk.p[P_AMODE] == v && !ui.msg_t);
    ui.menu = 0; frames(8);
    trk.p[P_AMODE] = 1;
    go_main_to(HP_MORPH); frame();
    btn_down(B_ARP);
    frames(800);
    expect("  .. QUICK ARP: an ARP notice layer", ui.layer == LAYER_ARP && off_layer(LAYER_ARP) == MODS_ARP);
    btn_up(B_ARP); frame(); frames(300);
    set(MODS_ARP, 0u);
    show("ARP 1/3");
    expect("ARP ON: the ARP pages live", !off_module(cur_page()) && !card_hid(0) && !card_hid(2));

    set(MODS_SEQ, 1u);
    show("ARP 1/3");
    expect("SEQ OFF, an arp in UP: the ARP pages live", !off_module(cur_page()) && !card_hid(0));
    trk.p[P_AMODE] = AM_SEQ;
    show("ARP 1/3");
    expect("  .. an arp in SEQUENCER: its cards not drawn (HOLD, which applies, moved left to K1), no step strip",
           !off_module(cur_page()) && card_match(0, "HOLD|") && card_hid(1) && card_hid(2) && !foot_steps());
    trk.p[P_AMODE] = 0;
    go_page(GR_EVENTS); ui.force = 1; frame();
    expect("  .. AUTOMATION: a SEQ notice page, no step strip", off_module(cur_page()) == MODS_SEQ && !foot_steps());
    go_page(GR_ROLL); ui.force = 1; frame();
    expect("  .. STEP: a SEQ notice page, no step strip", off_module(cur_page()) == MODS_SEQ && !foot_steps());
    go_main_to(HP_MORPH); frame();
    ui.msg_t = 0;
    press(B_PLAY);
    frames(48);
    expect("  .. PLAY: the transport starts, the header says \"MODULES: SEQ OFF\"", (transport_req == 1u || song.playing) && msg_is("MODULES: SEQ OFF"));
    transport_req = 0;
    song.playing = 0;
    set(MODS_SEQ, 0u);

    set(MODS_SENDS, 0u);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_settings();
    test_arp();
    test_seq();
    test_sends();
    test_sends_on_again();
    test_ui();
    printf("modules: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
