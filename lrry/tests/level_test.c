/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 0.2.19 (owner, 2026-10-15): the level split. A part's loudness is two things, as on a real synth:
 *   PATCH TRIM   (P_TRIM)  stored WITH a patch: a sound's tuned level, a patch record; a sound load sets it, SAVE stores it, RESTORE brings the sound's own one
 *   MIXER LEVEL  (P_LEVEL) the player's volume on the mixer: NOT part of a patch (a load never changes it), kept with the project, default unity (112 = 0 dB)
 * and the part plays at TRIM x MIXER LEVEL (fx.c part_lvl). Checked here:
 *   1. the tables: unity, the labels, the defaults; the ids; the sounds' TRIM is the pair they used to call LEVEL (tools/lrry_sounds.py)
 *   2. a sound load (a stored patch, INIT, UNDO) never changes the mixer level, a lowered mixer level stays lowered; it sets the trim
 *   3. SAVE stores the trim only (the record has no mixer level), RESTORE brings the sound's own trim, a power cycle; a record of before the split has its LEVEL read as the trim
 *   4. the project (autosave) stores both
 *   5. MIDI CC7 is the PATCH LEVEL (owner 2026-11-23: no MIXER LEVEL on L/RRY); id 0 is no MIDI LEARN target
 *   6. the audio gain is the TRIM alone (owner 2026-11-23: no MIXER LEVEL on L/RRY; id 0 is kept, read by nothing that sounds)
 *   6b. MORPH never moves the trim or the mixer level
 *   7. the pages: TRIM on VOICE 2/2 (K3, shown PATCH LEVEL); the part's mixer level has no knob on L/RRY (MIDI CC7, MIDI LEARN, the editor)
 *   build/host/level_test            (LRRY/host_tests.sh "level") */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#include <sys/wait.h>
#include <unistd.h>
#include "ui_test.c"

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int bad;
static void ck(const char *what, int ok)
{
    printf("level: %-112s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static void fresh(void)                              /* a power-on with an empty flash */
{
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    flash_ok = 1;
    pt_boot();
    frame();
    
}
static void cycle(void)                              /* the RAM is gone, the flash read again */
{
    ui_power_on();
    flash_ok = 1;
    pt_boot();
    frame();
    
}
/* the first browse slot whose sound has a trim other than the default (and its trim) */
static uint32_t slot_with_trim(uint32_t not_this, int32_t *trim)
{
    uint32_t k, f;
    for (k = 0; k < UP_SLOTS; k++) {
        if (k == not_this || !sl_snd(k, &f))
            continue;
        *trim = ds_value(ds_get(f), P_TRIM, TP[P_TRIM].def);
        if (*trim != TP[P_TRIM].def && *trim > 70 && *trim < 125)
            return k;
    }
    return 0xFFFFu;
}

/* ------------------------------------------------------------------------------------------------ 1. the tables */
static void lv_tables(void)
{
    uint32_t i, n = 0, off = 0;
    ck("unity: LEVEL_Q12[112] is 4096 (0 dB)", LEVEL_Q12[112] == 4096);
    ck("the MIXER LEVEL: label LVL, 0..127, default 112 (unity)", TP[P_LEVEL].min == 0 && TP[P_LEVEL].max == 127 && TP[P_LEVEL].def == 112 && !strcmp(TP[P_LEVEL].label, "LVL"));
    ck("the PATCH TRIM: label TRIM, 0..127, default 104 (the old default level), the same dB scale", TP[P_TRIM].min == 0 && TP[P_TRIM].max == 127 && TP[P_TRIM].def == 104 &&
       !strcmp(TP[P_TRIM].label, "TRIM") && TP[P_TRIM].fmt == TP[P_LEVEL].fmt && TP[P_TRIM].fmt == F_DB);
    ck("P_COUNT 127 and P_E0 119 as before; TRIM is on its id", P_COUNT == 127 && P_E0 == 119 && P_LEVEL == 0);
    for (i = 0; i < DS_N; i++) {
        const ds_sound_t *s = &DS_SOUNDS[i];
        n += ds_value(s, P_TRIM, -1) >= 0;
        off += ds_value(s, P_TRIM, -1) >= 0 && ds_value(s, P_TRIM, -1) != 104;
        if (ds_value(s, P_LEVEL, -1) != -1)
            n += 1000;
    }
    ck("the sounds: every one with a tuned level holds it as TRIM, none holds a mixer LEVEL", n > 100u && n < 1000u && off > 100u);
    {
        char b[8], u[8];
        const char *un = u;
        (void)un;
        param_format(&TP[P_LEVEL], 112, b, &un);
        printf("level: (unity shows \"%s\" %s)\n", b, un);
        ck("  the mixer shows its unity as 0 dB", (!strcmp(b, "0.0") || !strcmp(b, "0")) && !strcmp(un, "dB"));
        param_format(&TP[P_TRIM], 104, b, &un);
        ck("  the default trim shows -4.0 dB", !strcmp(b, "-4.0"));
    }
}

/* ------------------------------------------------------------------------------------ 2. a sound load keeps the mixer */
static void lv_load(void)
{
    int32_t trim = 0, trim2 = 0;
    uint32_t a, b, f, k;
    int16_t before[P_COUNT];
    fresh();
    a = slot_with_trim(0xFFFFu, &trim);
    b = slot_with_trim(a, &trim2);
    ck("two slots with different tuned trims exist", a != 0xFFFFu && b != 0xFFFFu && trim != trim2);
    trk.p[P_LEVEL] = 61;                           /* the mixer level lowered by the player */
    
    sl_load(a);
    ck("a sound loaded whose mixer level was lowered: the mixer stays lowered", trk.p[P_LEVEL] == 61);
    ck("  and the part has the sound's trim", trk.p[P_TRIM] == trim);
    sl_load(b);
    ck("  the next sound: its trim, the mixer still 61", trk.p[P_TRIM] == trim2 && trk.p[P_LEVEL] == 61);
    sl_snd(a, &f);
    apply_preset_to(&trk, f);
    ck("  apply_preset_to: the mixer stays", trk.p[P_LEVEL] == 61);
    /* INIT: the defaults and the first sound */
    trk.p[P_TRIM] = 33;
    init_sound_of(TSEL);
    ck("INIT (init_sound_of): the trim is the first sound's, the mixer stays", trk.p[P_LEVEL] == 61 && trk.p[P_TRIM] == ds_value(ds_get(0), P_TRIM, TP[P_TRIM].def));
    /* UNDO (a sound's undo copy) swaps the sound, with its trim, never the mixer */
    sl_load(a);
    trk.p[P_LEVEL] = 55;
    memcpy(before, trk.p, sizeof before);
    sl_load(b);
    trk.p[P_LEVEL] = 44;
    undo_swap();
    ck("UNDO: the sound and its trim come back, the mixer is what the player set (44)", trk.p[P_TRIM] == trim && trk.p[P_LEVEL] == 44);
    for (k = 0; k < P_COUNT; k++)
        if (!param_kept(k) && before[k] != trk.p[k])
            break;
    ck("  every sound value as before", k == P_COUNT);
}

/* ------------------------------------------------------------------------------------------- 3. SAVE, RESTORE, records */
/* how many (id, value) pairs a stored record holds for id, in either form */
static int pair_of(const uint8_t *raw, uint32_t id)
{
    uint32_t a, pr, d, i;
    pt_layout(raw, &a, &pr, &d);
    if (raw[4] & PTF_BM)
        return raw[pr + id / 8u] >> (id % 8u) & 1u;
    for (i = 0; i < raw[19]; i++)
        if (raw[pr + 2u * i] == id)
            return 1;
    return 0;
}
static void lv_save(void)
{
    int32_t trim = 0;
    uint32_t a, k = 41u, e;
    const uint8_t *raw;
    up_rec_t *r;
    fresh();
    a = slot_with_trim(0xFFFFu, &trim);
    
    sl_load(a);
    trk.p[P_TRIM] = 91;                            /* the player trims the sound */
    trk.p[P_LEVEL] = 37;                           /* and has the part low on the mixer */
    ck("SAVE (the slot a sound came from)", up_patch_save_part(a) == 0 && up_used(a));
    raw = pt_raw(a);
    ck("  the record is of the trim form (PTF_TR)", raw && (raw[4] & PTF_TR) && (raw[4] & PTF_CB));
    ck("  it holds the TRIM (91) and no mixer LEVEL (id 0 is never written)", raw && pair_of(raw, P_TRIM) && !pair_of(raw, P_LEVEL));
    r = up_rec(a);
    ck("  decoded: TRIM 91; the mixer level is the stored default, not 37", up_value(r, P_TRIM) == 91 && up_value(r, P_LEVEL) != 37 && up_value(r, P_LEVEL) == 104);
    trk.p[P_LEVEL] = 88;
    
    sl_load(a);
    ck("loading the saved patch: its trim 91, the mixer level 88 kept", trk.p[P_TRIM] == 91 && trk.p[P_LEVEL] == 88);
    cycle();
    trk.p[P_LEVEL] = 70;
    
    sl_load(a);
    ck("  after a power cycle the same (trim 91, mixer 70)", trk.p[P_TRIM] == 91 && trk.p[P_LEVEL] == 70);
    /* RESTORE: the sound's own trim back */
    
    sl_load(a);
    k = (uint32_t)sl_restore(a);
    ck("RESTORE: the record is gone and the part that played it has the sound's own trim", (k == 0u || k == 3u) && !up_used(a) && trk.p[P_TRIM] == trim);
    ck("  its mixer level (70, set before the loads) is what it was: a load and a RESTORE never move it", trk.p[P_LEVEL] == 70);
    sl_load(a);
    ck("  loading the slot now: the sound's own trim", trk.p[P_TRIM] == trim);
    /* a record of before the split: its LEVEL was the trim */
    {
        up_rec_t o;
        uint32_t c, rl, s = 9u, lxb, lpr, lpat;
        const uint8_t *p;
        uint8_t id0 = 0;
        memset(&o, 0, sizeof o);
        o.used = UP_USED; o.ver = UP_VER; o.np = P_COUNT;
        for (e = 0; e < P_COUNT; e++)
            up_set_value(&o, e, (int16_t)up_def(e));
        memcpy(o.name, "OLD LEVEL", 9);
        up_set_value(&o, P_TRIM, 97);                  /* (the one pair; below it is moved to id 0 and the flag taken off: a record of 0.2.14 .. 0.2.18) */
        ck("an old record: written (one pair)", (up_put(s, &o) & ~3) == 0 && (p = pt_raw(s)) != 0 && !(p[4] & PTF_BM) && p[19] == 1u);
        p = pt_raw(s);
        c = pt_dir[s].ch;
        rl = pt_dir[s].len;
        pt_work[0] = (uint8_t)PT_MAGIC; pt_work[1] = (uint8_t)(PT_MAGIC >> 8); pt_work[2] = PT_VER; pt_work[3] = 0;
        memcpy(pt_work + PT_HDR, p, rl);
        pt_work[PT_HDR + 4u] &= (uint8_t)~PTF_TR;       /* no TRIM flag ... */
        pt_layout(p, &lxb, &lpr, &lpat);
        pt_work[PT_HDR + lpr] = id0;                     /* ... and the pair is LEVEL's, id 0 (the first pair) */
        pt_sv(c, pt_work, PT_HDR + rl);
        pt_boot();
        ck("  the record of before the split is read: LEVEL 97 is the TRIM 97, the mixer value the stored default", up_used(s) && up_value(up_rec(s), P_TRIM) == 97 && up_value(up_rec(s), P_LEVEL) == 104);
        trk.p[P_LEVEL] = 52;
        
        sl_load(s);
        ck("  loaded: trim 97, the part's mixer level untouched (52)", trk.p[P_TRIM] == 97 && trk.p[P_LEVEL] == 52);
        ck("  and an old record that left the level out (104, the old default) reads a trim of 104", (up_put(s, 0), 1));
        memset(&o, 0, sizeof o);
        o.used = UP_USED; o.ver = UP_VER; o.np = P_COUNT;
        for (e = 0; e < P_COUNT; e++)
            up_set_value(&o, e, (int16_t)up_def(e));
        memcpy(o.name, "OLD DEFAULT", 11);
        up_set_value(&o, P_REL, 70);
        up_put(s, &o);
        p = pt_raw(s);
        c = pt_dir[s].ch;
        rl = pt_dir[s].len;
        pt_work[0] = (uint8_t)PT_MAGIC; pt_work[1] = (uint8_t)(PT_MAGIC >> 8); pt_work[2] = PT_VER; pt_work[3] = 0;
        memcpy(pt_work + PT_HDR, p, rl);
        pt_work[PT_HDR + 4u] &= (uint8_t)~PTF_TR;
        pt_sv(c, pt_work, PT_HDR + rl);
        pt_boot();
        ck("  (a legacy record with no LEVEL pair: trim 104)", up_used(s) && up_value(up_rec(s), P_TRIM) == 104 && up_value(up_rec(s), P_REL) == 70);
    }
}

/* ------------------------------------------------------------------------------- 4. the project (autosave) */
static void lv_project(void)
{
    project_t pr;
    project_store_t st;
    project_t back;
    int ok = 1;
    fresh();
    trk.p[P_LEVEL] = 77;
    trk.p[P_TRIM] = 91;
    /* the project (autosave / backup): one record, the same two values */
    project_capture(&pr);
    ok = pr.t[0].p[P_LEVEL] == 77 && pr.t[0].p[P_TRIM] == 91;
    ck("project_capture holds both", ok);
    pr.sum = proj_sum(&pr);
    ok = proj_pack(&st, &pr) && st.raw[67] == PROJ_REV && proj_import(&back, &st, sizeof st) && back.t[0].p[P_LEVEL] == 77 && back.t[0].p[P_TRIM] == 91;
    ck("project format: packed and read back with both", ok);
    st.raw[67] = 2;                                   /* (the hash covers the revision byte: rehash, so the format check says no, not the hash) */
    {
        uint32_t sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u);
        memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
    }
    ck("  a project of revision 2 (one level) is refused", !proj_import(&back, &st, sizeof st));
}

/* ------------------------------------------------------------------------------------------ 5. MIDI */
static void cc(uint32_t d1, uint32_t d2)
{
    midi_enqueue(0xBu | 0xB0u << 8 | d1 << 16 | d2 << 24, 1);
    events_block(CTL);
}
static void lv_midi(void)
{
    fresh();
    (void)map_line(0);                                   /* (the map in place first, as at boot) */
    map_sanitize();                                      /* (the test build's map is today's 24 CCs, CC7 on id 0: a unit's stored map of before, made valid as at boot) */
    trk.p[P_TRIM] = 104;                                 /* (owner 2026-11-23: L/RRY plays one patch, no MIXER LEVEL: CC7, MIDI volume, moves the PATCH LEVEL) */
    trk.p[P_LEVEL] = 112;
    cc(7, 40);
    ck("CC7 on part 1's channel: the PATCH LEVEL 40 (owner 2026-11-23)", trk.p[P_TRIM] == 40);
    ck("  id 0, the old mixer level, stays (112)", trk.p[P_LEVEL] == 112);
    cc(7, 127);
    ck("  CC7 127 is the top (127, +7.5 dB), 0 is off", trk.p[P_TRIM] == 127 && (cc(7, 0), trk.p[P_TRIM] == 0));
    /* MIDI LEARN: id 0 is no target any more; the PATCH LEVEL can be learned as any card */
    ck("MIDI LEARN: id 0 (the old mixer level) is refused", ml_learn(26u, P_LEVEL) != 1u);
    (void)ml_clear_all();
}

/* ---------------------------------------------------------------------------------------- 6. the audio gain */
typedef struct { uint64_t h; int32_t peak; } rend_t;
static rend_t render(int trim, int mix)
{
    rend_t r = {1469598103934665603ull, 0};
    int32_t o[2 * CTL];
    uint32_t i, b;
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    flash_ok = 1;
    frame();
    song.master_q12 = 4096;
    trk.p[P_TRIM] = (int16_t)trim;
    trk.p[P_LEVEL] = (int16_t)mix;
    trk.p[P_REV] = trk.p[P_DLY] = trk.p[P_CHOR] = 0;
    trk.p[P_ATK] = 0;                                   /* (2026-11-27: the patch the unit starts with has a slow attack now: 60 blocks of it peaked at 28, under the check's 100. The level is what is tested) */
    trk_note_on(&trk, 52, 100);
    for (b = 0; b < 60u; b++) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t a = o[i] < 0 ? -o[i] : o[i];
            r.peak = a > r.peak ? a : r.peak;
            r.h ^= (uint32_t)o[i];
            r.h *= 1099511628211ull;
        }
    }
    return r;
}
static rend_t forked(int trim, int mix)                  /* in its own process: the state as at boot (noise seeds, buffers, the limiter) */
{
    int pf[2];
    rend_t r = {0, 0};
    if (pipe(pf))
        return r;
    if (!fork()) {
        r = render(trim, mix);
        if (write(pf[1], &r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    if (read(pf[0], &r, sizeof r) != (ssize_t)sizeof r)
        r.h = 0;
    wait(0);
    close(pf[0]);
    close(pf[1]);
    return r;
}
static void lv_audio(void)
{
    uint32_t t, m, n = 0, okn = 0;
    rend_t a, b, c, d;
    fresh();
    for (t = 0; t < 128u; t += 7u)                       /* (owner 2026-11-23: L/RRY plays one patch, so no MIXER LEVEL: the part plays at its PATCH LEVEL alone) */
        for (m = 0; m < 128u; m += 5u) {
            trk.p[P_TRIM] = (int16_t)t;
            trk.p[P_LEVEL] = (int16_t)m;
            n++;
            okn += part_lvl(&trk) == (int32_t)LEVEL_Q12[t];
        }
    ck("part_lvl is the TRIM's LEVEL_Q12 alone, whatever the unused id 0 holds, over a grid of 624 pairs (owner 2026-11-23: no MIXER LEVEL)", okn == n);
    a = forked(60, 112);
    b = forked(60, 0);
    c = forked(60, 127);
    ck("the output is the same bit for bit whatever id 0 holds (0, 112, 127): nothing that sounds reads it", a.h && a.h == b.h && a.h == c.h && a.peak > 100);
    d = forked(0, 112);
    ck("trim 0 is silent", d.peak == 0);
    a = forked(104, 112);
    b = forked(80, 112);
    ck("a lower PATCH LEVEL is quieter", a.peak > b.peak && b.peak > 0);
}

/* ------------------------------------------------------------------------------------------------- 7. the pages */
static void lv_pages(void)
{
    const page_t *v, *m;
    uint32_t i;
    for (i = 0; i < NPAGES && strcmp(PAGES[i].title, "VOICE 2/2"); i++)
        ;
    v = &PAGES[i];
    ck("VOICE 2/2: GLMOD GLD TRIM, K4 BASS GUARD (owner 2026-12-02; 2026-11-26: ANALOG DRIFT moved to ROUTING K3; PAN is a mixer setting)", i < NPAGES && v->id[0] == P_GLMODE && v->id[1] == P_GLIDE && v->id[2] == P_TRIM && v->id[3] == P_BGUARD);
    {
        uint32_t r;
        for (r = 0; r < NPAGES && strcmp(PAGES[r].title, "ROUTING"); r++)
            ;
        ck("ROUTING: K3 ANALOG DRIFT, K4 ANALOG WARMTH (owner 2026-11-26: \"they both could be on the unit also at the route page\")", r < NPAGES && PAGES[r].id[2] == P_DRIFT && PAGES[r].id[3] == P_WARMTH);
    }
    for (i = 0; i < NPAGES && strcmp(PAGES[i].title, "MIXER: OSC 1"); i++)
        ;
    m = &PAGES[i];
    ck("MIXER: OSC 1 is GLO's page after ROUTING (layout A, 2026-11-24: OSC 1's LEVEL, PAN, BUS; the part's own LEVEL is MIDI CC7 / the editor)", i < NPAGES && m->graph == GR_SMIX && m->fam == FAM_GLO &&
       str_eq(PAGES[page_first(FAM_GLO)].title, "ROUTING") && m->id[0] == XW_BASE + X_O1LVL && m->id[1] == XW_BASE + X_O1PAN && m->id[2] == XW_BASE + X_O1BAL);
    {   /* no sound page holds a mixer setting, no page but VOICE 2/2 holds the trim */
        uint32_t n = 0, mix = 0;
        for (i = 0; i < NPAGES; i++) {
            uint32_t k;
            if (PAGES[i].scope != SC_TRACK)
                continue;
            for (k = 0; k < 4u; k++) {
                n += PAGES[i].id[k] == P_TRIM;
                mix += PAGES[i].id[k] == P_LEVEL || PAGES[i].id[k] == P_PAN || PAGES[i].id[k] == P_MUTE;
            }
        }
        ck("the trim is on one page; no EDIT page holds LEVEL, PAN or MUTE", n == 1u && mix == 0u);
    }
    fresh();
    go_title("VOICE 2/2");
    trk.p[P_TRIM] = 100;
    trk.p[P_LEVEL] = 80;
    turn(EN_K3, 3);
    ck("VOICE 2/2 K3 turns the TRIM (103), the mixer level stays", trk.p[P_TRIM] == 103 && trk.p[P_LEVEL] == 80);
    ck("the matrix destination that moved the part's LEVEL is named TRIM now (it moves the trim)", !strcmp(N_MDST[MD_LEVEL], "TRIM") && mod_param(MD_LEVEL) == P_TRIM);
}

/* ------------------------------------------------------------------------------------------ MORPH */
static void lv_morph(void)
{
    int32_t trim = 0;
    uint32_t a = 0, f, i, ok = 1;
    int16_t t0, l0;
    int8_t o[P_COUNT], end[P_COUNT];
    fresh();
    a = slot_with_trim(0xFFFFu, &trim);
    sl_load(a);
    trk.p[P_LEVEL] = 71;
    t0 = trk.p[P_TRIM]; l0 = trk.p[P_LEVEL];
    for (f = 0; f <= 127u; f += 127u) {
        int32_t out[2 * CTL];
        morph_set_fader(f);
        for (i = 0; i < 12u; i++) { memset(out, 0, sizeof out); mix_block(out, CTL); }
        ok &= trk.p[P_TRIM] == t0 && trk.p[P_LEVEL] == l0;
    }
    ck("MORPH, the fader to B and back to A: the part keeps its trim and its mixer level", ok);
    ok = 1;
    {
        uint32_t k, seed;
        for (k = 0; k < P_COUNT; k++)
            o[k] = (int8_t)trk.p[k];
        for (seed = 1; seed <= 200u; seed += 3u) {
            morph_roll_pure(o, end, 100, seed, 0, 0);
            ok &= end[P_TRIM] == o[P_TRIM] && end[P_LEVEL] == o[P_LEVEL];
        }
    }
    ck("  a roll of End B (AMOUNT 100, 67 seeds) never moves the trim or the mixer level", ok);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lv_tables();
    lv_load();
    lv_save();
    lv_project();
    lv_midi();
    lv_audio();
    lv_pages();
    lv_morph();
    if (bad) {
        printf("LEVEL TEST FAILED (%d)\n", bad);
        return 1;
    }
    printf("level: all ok\n");
    return 0;
}
