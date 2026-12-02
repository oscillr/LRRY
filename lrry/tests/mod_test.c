/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the modulation matrix (firmware/src/mod.c), same sources as the firmware (through hostsim.c):
 *   build/host/mod_test      (run_tests.sh builds and runs it)
 * 1. off: slots that do nothing (SRC, DST or AMT at 0) render bit-identically to no matrix at all; the
 *    stored parameters are never left modulated after a block.
 * 2. the math: every source on each kind of destination (per voice: PITCH CUT SHP AMP; per block: PAN, the
 *    sends, RATE, VIB, a voice parameter), bipolar sources and amounts, sums, clamping to the ranges,
 *    per-voice sources on per-block destinations (the latest note-on), RAND without the shared rng.
 * 3. MIDI: CC1 / CC11 / CC121 and channel aftertouch over USB (packets) and TRS (bytes, running status) reach
 *    the matrix of the channel's track (ch 1..4 the parts, others ignored with ROUT CH1-4; with ROUT SEL every
 *    channel the selected track).
 * 4. cost: instructions per sample (kernel-counted) of the part with every slot active, against the same with the matrix off; fails above MOD_COST_MAX.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif

#define MOD_COST_MAX 9.2          /* % more instructions per sample with every slot active, at most (L/RRY: 8 slots, ENV2, LFO2, MORPH) */

static int bad;
static void check(const char *what, int ok)
{
    printf("mod: %-74s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t out_buf[2 * CTL];
static uint64_t hash;
static void blocks(uint32_t n)
{
    uint32_t i, k;
    while (n--) {
        mix_block(out_buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            for (k = 0; k < 4u; k++) {
                hash ^= ((uint32_t)out_buf[i] >> (8u * k)) & 0xFFu;
                hash *= 0x100000001B3ull;
            }
    }
}

static void slot(track_t *t, uint32_t k, int32_t s, int32_t d, int32_t a)
{
    t->p[P_M1SRC + 3u * k] = (int16_t)s;
    t->p[P_M1DST + 3u * k] = (int16_t)d;
    t->p[P_M1AMT + 3u * k] = (int16_t)a;
}

/* 0.2.25: the matrix's source slew (mod.c mx_slew) forgets the values of the block before: the next mod_begin takes every source at once */
static void unslew(void) { mx_sl.ok = 0; }

static uint32_t base_snd(void)                    /* (2026-12-01 b: #1 is STONE ORPHAN since the owner's new order; these checks were written on BABEL VINE, #14 now: found by name) */
{
    uint32_t i;
    for (i = 0; i < DS_N; i++)
        if (!strcmp(ds_name(i), "BABEL VINE"))
            return i;
    return 0;
}
static void fresh(uint32_t k_snd)                 /* the boot state (no FX tails), the part = L/RRY sound k_snd (0: BABEL VINE, base_snd) */
{
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    lim_env = LIM_T;
    memset(&trk, 0, sizeof trk);
    memset(&trk.mdw, 0, sizeof trk.mdw);
        unslew();
    host_tracks_init();
    host_ds_load(&trk, k_snd ? k_snd : base_snd());
    for (uint32_t k = 0; k < NMSLOT; k++)            /* an empty matrix (the sound's own routes and the load's preselected pairs gone): each test names all it uses */
        trk.p[MSLOT_ID(k)] = trk.p[MSLOT_DST(k)] = trk.p[MSLOT_AMT(k)] = 0;
    hash = 0xCBF29CE484222325ull;
}

/* a phrase on track 1: a chord, a note, releases; the hash of the output */
static uint64_t phrase(void)
{
    track_t *t = &trk;
    trk_note_on(t, 60, 100);
    trk_note_on(t, 64, 70);
    trk_note_on(t, 67, 120);
    blocks(FS / 2u / CTL);
    trk_note_on(t, 72, 90);
    blocks(FS / 4u / CTL);
    trk_note_off(t, 60);
    trk_note_off(t, 64);
    trk_note_off(t, 67);
    trk_note_off(t, 72);
    blocks(FS / CTL);
    return hash;
}

/* ------------------------------------------------------------------ 1 --- */
/* the phrase's hash in a fork()ed child (the seeds as they were: the same in each); setup k:
 * 0 no matrix, 1 slots that do nothing, 2 an active matrix. The child answers 0 when p[] was left changed */
static uint64_t phrase_child(uint32_t k)
{
    int fd[2];
    uint64_t h = 0;
    pid_t pid;
    if (pipe(fd))
        return 0;
    fflush(stdout);
    if (!(pid = fork())) {
        int16_t keep[P_COUNT];
        fresh(0);
        if (k == 1u) {
            slot(&trk, 0, MS_LFO, MD_CUT, 0);   /* AMT 0 */
            slot(&trk, 1, MS_OFF, MD_PAN, 40);  /* SRC OFF */
            slot(&trk, 2, MS_VEL, MD_OFF, -30); /* DST OFF */
        } else if (k == 2u) {
            slot(&trk, 0, MS_LFO, MD_CUT, 40);
            slot(&trk, 1, MS_MODW, MD_PAN, 63);
            slot(&trk, 2, MS_LFO, MD_O1P2, -50);
            slot(&trk, 3, MS_ENV, MD_O1LVL, 30);
            trk.mw = 100;
        }
        memcpy(keep, trk.p, sizeof keep);
        h = phrase();
        if (memcmp(keep, trk.p, sizeof keep) || trk.mdw.on)
            h = 0;
        if (write(fd[1], &h, sizeof h) != sizeof h)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &h, sizeof h) != sizeof h)
        h = 0;
    close(fd[0]);
    waitpid(pid, 0, 0);
    return h;
}

static void test_off(void)
{
    uint64_t h0 = phrase_child(0), h1 = phrase_child(1), h2 = phrase_child(2);
    check("slots that do nothing: bit-identical to the matrix off", h0 && h0 == h1);
    check("an active matrix changes the sound, and leaves no modulated value in p[]", h2 && h2 != h0);
}

/* ------------------------------------------------------------------ 2 --- */
static void lfo_at(track_t *t, int32_t v)          /* the LFO value the next block's matrix sees */
{
    t->lfo_val = v;
    t->lfo_fade = 32767;
}

static voice_t *vnote(track_t *t, uint32_t note)   /* the voice holding a note (L/RRY's voice order is its own) */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].note == note)
            return &t->v[i];
    return &t->v[0];
}

static void test_math(void)
{
    track_t *t = &trk;
    int32_t lfo;
    vmod_t m;
    voice_t *v;
    uint32_t k_pw;

    /* per-track sources on per-voice destinations */
    fresh(0);
    lfo_at(t, 32767);
    lfo = mulq15(32767, 32767);
    slot(t, 0, MS_LFO, MD_CUT, 63);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("LFO -> CUT +63: +64 steps at the top of the LFO (63 acts as 64, 1.0)", trk.mdw.on && trk.mdw.cut == (lfo * 64) >> 7 && trk.mdw.cut / 256 == 63);   /* (1.0: AMT +63 acts as 64, a true 100 %: mod.c MX_AMT) */
    mod_end(t);
    slot(t, 0, MS_LFO, MD_PITCH, 63);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("LFO -> PITCH +63: +12 semitones (63 acts as 64, 1.0)", trk.mdw.pit == (lfo * 64 * 3) >> 15 && trk.mdw.pit == 191);
    mod_end(t);
    lfo_at(t, -32768);
    slot(t, 0, MS_LFO, MD_PITCH, 63);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("LFO bipolar: the bottom of the LFO pulls PITCH down", trk.mdw.pit < -100);
    mod_end(t);
    slot(t, 0, MS_LFO, MD_PITCH, -64);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("a negative AMT inverts it", trk.mdw.pit > 100);
    mod_end(t);
    lfo_at(t, 0);
    slot(t, 0, MS_MODW, MD_AMP, 64 - 1);
    t->mw = 0;
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("MODW -> AMP +63: the wheel down closes the amp (gain 0, 1.0: it was 1.6 % open)", trk.mdw.amp && trk.mdw.gain == 0);
    mod_end(t);
    t->mw = 127;
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("MODW -> AMP +63: the wheel up opens it fully", trk.mdw.gain >= 32760);
    mod_end(t);
    slot(t, 0, MS_AT, MD_AMP, -64);
    t->at = 127;
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("AT -> AMP -64: full pressure closes it", trk.mdw.gain < 200);
    mod_end(t);
    slot(t, 0, MS_EXPR, MD_AMP, 63);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("EXPR before any CC11 is full (the MIDI default): AMP open", trk.mdw.gain >= 32760);
    mod_end(t);
    slot(t, 0, MS_LFO, MD_AMP, 64 - 1);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("LFO -> AMP: bipolar as 0..1 (half way at an LFO of 0)", trk.mdw.gain > 16000 && trk.mdw.gain < 17000);
    mod_end(t);

    /* per-voice sources on per-voice destinations (mod_voice) */
    fresh(0);
    t->p[P_VOICE] = V_POLY;
    slot(t, 0, MS_KEY, MD_CUT, 63);
    slot(t, 1, MS_VEL, MD_AMP, 63);
    slot(t, 3, MS_RAND, MD_PITCH, 20);
    {
        uint32_t rs = rng_state;
        trk_note_on(t, 72, 127);
        trk_note_on(t, 48, 1);
        blocks(2);                                 /* (the note starts are staggered, 2 a block: both voices exist after it) */
        check("RAND per note-on: its own generator (the shared rng untouched)", rng_state == rs && vnote(t, 72)->mrnd != vnote(t, 48)->mrnd);
    }
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    memset(&m, 0, sizeof m);
    m.envq15 = 16384;
    m.shape = 64 << 8;
    m.pitch16 = 1000;
    m.inc = pitch_inc(1000);
    m.amp1 = 20000;
    v = vnote(t, 72);
    mod_voice(t, v, &m, 0);
    check("KEY -> CUT +63: an octave above C4 = +12 steps (key tracking 1:1; 63 acts as 64, 1.0)", m.cutoff == (12 * 512 * 64) >> 7 && m.cutoff / 256 == 12);
    check("VEL -> AMP +63: velocity 127 keeps the amplitude", m.amp1 == mulq15(20000, mulq15(32767, mod_gain(MS_VEL, 127 * 258, 64))) && m.amp1 > 19900 && v->env_out == m.amp1);
    check("RAND -> PITCH: the voice's own random offset", m.pitch16 == 1000 + ((v->mrnd * 20 * 3) >> 15) && m.inc == pitch_inc(m.pitch16));
    memset(&m, 0, sizeof m);
    m.amp1 = 20000;
    mod_voice(t, vnote(t, 48), &m, 0);
    check("KEY below C4 negative, VEL 1 -> AMP almost closed", m.cutoff == -((12 * 512 * 64) >> 7) && m.amp1 < 600);
    mod_end(t);

    /* clamping of the per-voice sums */
    fresh(0);
    lfo_at(t, 32767);
    for (k_pw = 0; k_pw < 4u; k_pw++)
        slot(t, k_pw, MS_LFO, k_pw < 2u ? MD_CUT : MD_PITCH, 63);
    trk_note_on(t, 120, 100);
    lfo_at(t, 32767);                              /* (a note-on restarts the LFO and its FADE) */
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    memset(&m, 0, sizeof m);
    m.cutoff = 100 << 8;
    m.pitch16 = 1920;
    mod_voice(t, &t->v[0], &m, 0);
    check("CUT sums clamp to what the fixed routings reach (+150), PITCH to 2047", m.cutoff == 150 * 256 && m.pitch16 == 2047);
    mod_end(t);

    /* per-block destinations: AMT 64 = the whole range, clamped, restored */
    fresh(0);
    t->p[P_PAN] = 0;
    t->mw = 127;
    slot(t, 0, MS_MODW, MD_PAN, 16);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("MODW -> PAN +16: a quarter of the range (+31)", t->p[P_PAN] == ((((127 * 258) * 16) >> 6) * 127 >> 15) && t->p[P_PAN] == 31);
    mod_end(t);
    check("PAN restored after the block", t->p[P_PAN] == 0);
    slot(t, 1, MS_MODW, MD_PAN, 16);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("two slots on PAN add up (+62)", t->p[P_PAN] == 62);
    mod_end(t);
    slot(t, 1, MS_MODW, MD_PAN, 63);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("PAN clamps to +63", t->p[P_PAN] == 63);
    mod_end(t);
    slot(t, 1, MS_OFF, MD_OFF, 0);
    slot(t, 0, MS_AT, MD_O1LVL, -64);
    t->at = 127;
    XV(t, X_O1LVL) = 50;
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("AT -> OSC 1 LEVEL -64: the level down to 0 (clamped)", XV(t, X_O1LVL) == 0);
    mod_end(t);
    lfo_at(t, -32768);
    slot(t, 0, MS_LFO, MD_O1LVL, 32);
    slot(t, 1, MS_LFO, MD_O2LVL, -32);
    slot(t, 2, MS_LFO, MD_RATE, 32);
    slot(t, 3, MS_LFO, MD_VIB, 32);
    XV(t, X_O1LVL) = XV(t, X_O2LVL) = 64;
    t->p[P_LRATE] = 100;
    t->p[P_LD_PIT] = 0;
    lfo = mulq15(-32768, 32767);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    {
        int32_t up = (((lfo * 33) >> 7) * 127) >> 15, dn = (((lfo * -32) >> 7) * 127) >> 15;
        check("LFO -> OSC 1 LEVEL / OSC 2 LEVEL (+-32), RATE, VIB: bipolar, a quarter of the range each way",
              up < -15 && dn > 15 && XV(t, X_O1LVL) == 64 + up && XV(t, X_O2LVL) == 64 + dn && t->p[P_LRATE] == 100 + up &&
              t->p[P_LD_PIT] == up);
    }
    mod_end(t);
    check("every per-block value restored", XV(t, X_O1LVL) == 64 && XV(t, X_O2LVL) == 64 && t->p[P_LRATE] == 100 && t->p[P_LD_PIT] == 0);

 /* an oscillator's own value: its descriptor's range */
    fresh(0);
    lfo_at(t, 32767);
    XV(t, X_O1LVL) = 100;
    slot(t, 0, MS_LFO, MD_O1LVL, 40);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("LFO -> OSC 1 LEVEL: clamped to its range (0..127)", XV(t, X_O1LVL) == 127);
    mod_end(t);
    XV(t, X_O1COARSE) = 0;                         /* -24..24 */
    slot(t, 0, MS_MODW, MD_O1CRS, -32);
    t->mw = 127;
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    check("MODW -> OSC 1 COARSE -32: half its range down (-24..24: -24)",
          XV(t, X_O1COARSE) == (((((127 * 258) * -32) >> 6) * 48) >> 15) && XV(t, X_O1COARSE) < -10);
    mod_end(t);
    check("the oscillator values restored", XV(t, X_O1LVL) == 100 && XV(t, X_O1COARSE) == 0);
    check("DST names: OSC 1 LEVEL and MULTI CUTOFF as the unit shows them", str_eq(mod_dst_name(t, MD_O1LVL), "OSC 1\nLEVEL") && str_eq(mod_dst_name(t, MD_CUT), "MULTI\nCUTOFF"));

    /* per-voice sources on a per-block destination: the latest note-on */
    fresh(0);
    t->p[P_ATK] = 0;                               /* (2026-11-27: the first patch is #1 BABEL VINE, whose slow ATTACK left ENV near 0 at the ENV -> PAN check below) */
    slot(t, 0, MS_VEL, MD_PAN, 63);
    trk_note_on(t, 60, 20);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    {
        int32_t p1 = t->p[P_PAN];
        mod_end(t);
        trk_note_on(t, 64, 127);
        {   /* (item 144: a second note-on in the same block starts with the next one: the note-start stagger) */
            int32_t o[2 * CTL];
            mix_block(o, CTL);
        }
        unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
        mod_begin(t);
        check("VEL -> PAN: the latest note-on's velocity", p1 == ((((20 * 258) * 63) >> 6) * 127 >> 15) && t->p[P_PAN] == 63);
        mod_end(t);
    }
    slot(t, 0, MS_KEY, MD_O1LVL, 63);
    XV(t, X_O1LVL) = 64;
    mod_begin(t);
    check("KEY -> OSC 1 LEVEL: the latest note (E4: +4 semitones)", XV(t, X_O1LVL) == 64 + ((((4 * 512) * 63) >> 7) * 127 >> 15));
    mod_end(t);
    slot(t, 0, MS_ENV, MD_PAN, 63);
    blocks(FS / 10u / CTL);
    mod_begin(t);
    check("ENV -> PAN: the latest note's envelope (sounding: > 0)", t->p[P_PAN] > 20 && t->m_env > 0);
    mod_end(t);
}

/* ------------------------------------------------------------------ 3 --- */
static void pkt(uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
}
/* fn() in a fork()ed child (the tests' state stays as it was); its result */
static int in_child(int (*fn)(void))
{
    int st = 0;
    pid_t pid;
    fflush(stdout);
    if (!(pid = fork()))
        _exit(fn() ? 0 : 1);
    waitpid(pid, &st, 0);
    return WIFEXITED(st) && WEXITSTATUS(st) == 0;
}
static int pan_e2e(void)                       /* MODW -> PAN moves the pan the mix uses */
{
    int64_t l = 0, r = 0;
    uint32_t i, k;
    fresh(0);
    slot(&trk, 0, MS_MODW, MD_PAN, 63);
    trk.p[P_CHOR] = trk.p[P_DLY] = trk.p[P_REV] = 0;   /* (the buses are in the middle) */
    pkt(0xB0, 1, 127);
    trk_note_on(&trk, 60, 100);
    blocks(FS / 10u / CTL);
    for (k = 0; k < FS / 10u / CTL; k++) {
        blocks(1);
        for (i = 0; i < CTL; i++) {
            l += labs(out_buf[2u * i]);
            r += labs(out_buf[2u * i + 1u]);
        }
    }
    return r > 20 * l && l > 0 && trk.p[P_PAN] == 0;
}

static void test_midi(void)
{
    static const uint8_t TRS[] = {0xB0, 1, 0x40, 1, 0x7F, 0xF8, 11, 0x20, 0xD1, 0x33, 0x34, 0x90, 60, 0, 0xB4, 1, 9};
    uint32_t i;
    fresh(0);
    
    pkt(0xB0, 1, 100);                           /* ch 1 CC1 */
    pkt(0xB1, 11, 40);                           /* ch 2 CC11: L/RRY has one part, ignored */
    pkt(0xB2, 11, 99);                           /* ch 3 CC11: ignored */
    pkt(0xD3, 77, 0);                            /* ch 4 aftertouch: ignored */
    pkt(0xB6, 1, 55);                            /* ch 7: ignored with ROUT CH1-4 (#68) */
    pkt(0xB0, 7, 10);                            /* other CCs: ignored */
    blocks(1);
    check("USB: CC1 ch 1 -> the part; CC11 ch 2 and 3 and ch 4 AT ignored (one part)",
          trk.mw == 100 && trk.ex_off == 0 && trk.at == 0);
    check("USB: ROUT CH1-4: CC1 on ch 7 reaches no track", trk.mw == 100);
    song.g[G_ROUTE] = 1;
    pkt(0xB6, 1, 55);                            /* ROUT SEL: ch 7 -> the selected track */
    blocks(1);
    check("USB: ROUT SEL: CC1 on ch 7 -> the selected track", trk.mw == 55);
    song.g[G_ROUTE] = 0;
    pkt(0xB0, 121, 0);                           /* reset all controllers */
    blocks(1);
    check("CC121 resets MODW / AT / EXPR of the channel's track", trk.mw == 0);
    fresh(0);
    
    for (i = 0; i < sizeof TRS; i++)
        um_byte(TRS[i]);
    blocks(1);
    check("TRS: CC1, running status, realtime between, CC11 -> the part; AT on ch 2 (1 data byte, running status) ignored",
          trk.mw == 0x7F && trk.ex_off == 127 - 0x20 && trk.at == 0);
    check("TRS: ROUT CH1-4: channel 5 is ignored", trk.mw == 0x7F);
    song.g[G_ROUTE] = 1;
    for (i = 14; i < sizeof TRS; i++)           /* the ch 5 CC1 again with ROUT SEL */
        um_byte(TRS[i]);
    blocks(1);
    song.g[G_ROUTE] = 0;
    check("TRS: ROUT SEL: ch 5 -> the selected track", trk.mw == 9);
    check("MODW -> PAN +63 through MIDI: the part is on the right (fresh FX)", in_child(pan_e2e));
}
/* ------------------------------------------------------------------ 4 --- */
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}

/* instructions per sample: part = {unused, sound, notes}; on: every slot of every sounding part active
 * (LFO -> TIMBRE, VEL -> AMP, MODW -> VIB, LFO -> OSC 1 P3: per voice and per block) */
static double cost(const uint8_t part[3], int on)
{
    static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    uint32_t i, rep;
    double best = 1e30;
    fresh(0);
    {
        track_t *t = &trk;
        host_ds_load(t, part[1]);
        t->p[P_VOICE] = V_POLY;
        t->p[P_SUS] = 127;
        t->p[P_AMODE] = 0;
        t->mw = 90;
        if (on && part[2]) {
            /* (a route to CUT runs the multimode filter even at CUT OFF, costing what uf_test measures; the matrix's own cost is measured on TIMBRE) */
            slot(t, 0, MS_LFO, MD_TIMBRE, 30);
            slot(t, 1, MS_VEL, MD_AMP, 40);
            slot(t, 2, MS_MODW, MD_VIB, 8);
            slot(t, 3, MS_LFO, MD_O1P3, 20);
        }
        for (i = 0; i < part[2]; i++)
            trk_note_on(t, NOTES[i], 100);
    }
    blocks(FS / 2u / CTL);
    for (rep = 0; rep < 3u; rep++) {
        uint64_t i0 = instr_now();
        double ipc;
        blocks(FS / CTL);
        ipc = (double)(instr_now() - i0) / FS;
        best = ipc < best ? ipc : best;
    }
    return best;
}

static void test_cost(void)
{
    uint8_t one[3] = {0, 0, 8}, idle[3] = {0};
    double c_idle, c0, c1;
    if (!instr_now()) {
        printf("mod: cost: no instruction counter on this host (proc_pid_rusage), skipped\n");
        return;
    }
    c_idle = cost(idle, 0);
    c0 = cost(one, 0);
    c1 = cost(one, 1);
    printf("mod: cost: the part (8 voices asked): %.0f -> %.0f instructions / sample with 4 slots (+%.0f, +%.1f %% of the part over the idle mix %.0f)\n",
           c0, c1, c1 - c0, (c1 - c0) * 100 / (c0 - c_idle), c_idle);
    check("cost: four active slots add at most a few percent of the part", (c1 - c0) * 100 / (c0 - c_idle) <= MOD_COST_MAX);
}

/* a sine LFO (1 or 2) on PAN sweeps: the stereo balance of a held note reaches both sides within a few LFO periods */
static void pan_sweep(const char *what, int32_t src, int32_t amt, uint32_t lfo2dest, int32_t *minb, int32_t *maxb)
{
    track_t *t = &trk;
    uint32_t b, i;
    int32_t lo = 1000, hi = -1000;
    fresh(0);
    t->p[P_PAN] = 0;
    {   /* (2026-11-27: a centred mono voice with no effects, so the balance is the PAN route's alone; the first patch, #1 BABEL VINE, has its own stage pans, DRIFT and effects) */
        static const uint8_t pans[] = {X_O1PAN, X_O2PAN, X_SUBPAN, X_NZPAN, X_RGPAN, X_FAPAN, X_FBPAN, X_DAPAN, X_DBPAN};
        uint32_t k;
        for (k = 0; k < sizeof pans; k++)
            XV(t, pans[k]) = 0;
        t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = t->p[P_DRIFT] = 0;
    }
    t->p[P_LRATE] = t->p[P_L2RATE] = 60;
    t->p[P_LFADE] = t->p[P_L2FADE] = 0;
    if (lfo2dest)
        t->p[P_L2PIT] = 0;
    slot(t, 0, src, MD_PAN, amt);
    trk_note_on(t, 60, 100);
    for (b = 0; b < 6u * FS / CTL; b++) {
        int64_t l = 0, r = 0;
        mix_block(out_buf, CTL);
        for (i = 0; i < CTL; i++) {
            l += out_buf[2u * i] < 0 ? -out_buf[2u * i] : out_buf[2u * i];
            r += out_buf[2u * i + 1u] < 0 ? -out_buf[2u * i + 1u] : out_buf[2u * i + 1u];
        }
        if (b > FS / CTL / 4u && l + r > 1000) {
            int32_t bal = (int32_t)((r - l) * 100 / (l + r));
            lo = bal < lo ? bal : lo;
            hi = bal > hi ? bal : hi;
        }
    }
    *minb = lo;
    *maxb = hi;
    printf("mod: %s balance %d..%d\n", what, lo, hi);
}

static void test_pan_lfo(void)
{
    int32_t a, b, c, d;
    track_t *t = &trk;
    fresh(0);                                   /* the swing itself: PAN +-62 (not pinned at the ends) around its centre */
    slot(t, 0, MS_LFO, MD_PAN, 63);
    t->p[P_PAN] = 0;
    lfo_at(t, 32767);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    a = t->p[P_PAN];
    mod_end(t);
    lfo_at(t, -32768);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    b = t->p[P_PAN];
    mod_end(t);
    check("LFO -> PAN +63 swings -63..+62 around the centre (full left to full right)", a >= 60 && a <= 63 && b <= -60 && b >= -64);
    slot(t, 0, MS_LFO, MD_PAN, -64);
    t->p[P_PAN] = 20;                              /* a base off the centre: the swing follows it */
    lfo_at(t, 16384);
    unslew();                                      /* (0.2.25: a mapping probe: the value at once, not the source slew) */
    mod_begin(t);
    c = t->p[P_PAN];
    mod_end(t);
    check("LFO -> PAN -64: inverted phase around the base value (20 - 32 = -12)", c == -12 && t->p[P_PAN] == 20);
    pan_sweep("LFO1 -> PAN +63", MS_LFO, 63, 0, &a, &b);
    check("LFO 1 sine -> PAN +63: sweeps full left to full right", a < -80 && b > 80);
    pan_sweep("LFO2 -> PAN +63", MS_LFO2, 63, 0, &a, &b);
    check("LFO 2 sine -> PAN +63: sweeps full left to full right", a < -80 && b > 80);
    pan_sweep("LFO1 -> PAN -64", MS_LFO, -64, 0, &c, &d);
    check("LFO 1 sine -> PAN -64: sweeps both ways too (inverted phase)", c < -80 && d > 80);
}


/* ------------------------------------------------------------------ 6 --- */
/* L/RRY 0.2.7: the destinations added (owner: "the matrix does not have enough destinations") */
static int32_t want_off(uint32_t s, int32_t x, int32_t a, int32_t range)   /* mod_begin's per-block offset */
{
    if (a > 0)
        a += (a + 32) >> 6;                              /* (1.0: mod.c MX_AMT, +63 acts as 64) */
    return (((x * a) >> (MS_BIPOLAR(s) ? 7 : 6)) * range) >> 15;
}
static void test_dest027(void)
{
    static const uint8_t PART[] = {MD_LEVEL, MD_E2ATK, MD_E2DEC, MD_E2SUS, MD_E2REL, MD_E2FLT, MD_RES};
    track_t *t = &trk;
    uint32_t k, ok;
    int16_t keep[P_COUNT];
    check("  the editor's DESC lists every DST name (the limit is 80 since 2026-12-01, editor.c)", MD_N <= 80);
    {   /* the DEST line: every offered destination has words (none empty), a few by name */
        char b[32];
        const char *more;
        int32_t v;
        fresh(0);
        for (v = 0, ok = 1; v < MD_N; v++) {
            if (MD_SPARE(v))
                continue;
            mod_dst_line(&trk, v, b, &more);
            ok &= str_len(b) > 6u;
        }
        mod_dst_line(&trk, MD_LEVEL, b, &more);
        ok &= str_eq(b, "DEST: PATCH LEVEL");   /* (0.2.25 layout round: TRIM is shown PATCH LEVEL) */
        mod_dst_line(&trk, MD_DEPTH, b, &more);   /* (the retired master depth, named by the LFO LEVEL card) */
        ok &= str_eq(b, "DEST: LFO 1 LEVEL");
        check("  the MATRIX page's DEST line names every offered destination in words (\"DEST: PATCH LEVEL\")", ok);
    {   /* 0.2.25: FILTER MODE (MD_FMODE 46): the multimode filter's MODE per block, put back after; named FMODE, "DEST: FILTER 1 MODE" */
        char b2[32];
        const char *more2;
        int16_t fm;
        fresh(0);
        trk.p[P_FREEC] = 0;
        trk.mw = 127;
        slot(&trk, 0, MS_MODW, MD_FMODE, 63);
        unslew();
        mod_begin(&trk);
        fm = trk.p[P_FREEC];
        mod_end(&trk);
        mod_dst_line(&trk, MD_FMODE, b2, &more2);
        check("0.2.25 FILTER MODE: MODW -> FMODE +63 moves the filter's MODE (LP 0 -> 125, near HP), the stored MODE back after; DEST: MULTI MODE (L/RRY 1.1: the card MULTI / MODE, the line MULTI MODE)",
              fm == ((((127 * 258) * 64) >> 6) * 127 >> 15) && trk.p[P_FREEC] == 0 && str_eq(mod_dst_name(&trk, MD_FMODE), "MULTI\nMODE") &&
              str_eq(b2, "DEST: MULTI MODE") && !mod_dst_why(&trk, MD_FMODE));
        slot(&trk, 0, 0, 0, 0);
    }
    }

    /* every per-block part destination moves its own parameter by the rule (MODW 127 at AMT +40), in the block only */
    for (k = 0, ok = 1; k < sizeof PART; k++) {
        uint32_t d = PART[k], id = mod_param(d);
        const param_desc_t *pd = &TP[id];
        int32_t base = (pd->min + pd->max) / 2, w;
        fresh(0);
        t->mw = 127;
        t->p[id] = (int16_t)base;
        slot(t, 0, MS_MODW, (int32_t)d, 40);
        memcpy(keep, t->p, sizeof keep);
        w = clamp(base + want_off(MS_MODW, 127 * 258, 40, pd->max - pd->min), pd->min, pd->max);
        mod_begin(t);
        ok &= t->p[id] == w && w != base;
        if (t->p[id] != w || w == base)
            printf("mod:   DST %u (%s, id %u): %d, want %d\n", d, N_MDST[d], id, t->p[id], w);
        mod_end(t);
        ok &= !memcmp(keep, t->p, sizeof keep);
    }
    check("LEVEL, ENV 2 ATK..REL FLT, RES: each moves its own value, by the rule", ok);

    /* the morph: WILD rolls a route among 0.2.6's destinations and (owner 2026-12-01) the pans, ANALOG DRIFT / WARMTH and the detunes; a route into another new one rolls its AMT */
    {
        int8_t o[P_COUNT], end[P_COUNT];
        uint32_t sd, nn = 0, kept = 1, newd = 0;
        uint8_t sv = mrc;
        memset(o, 0, sizeof o);
        for (sd = 0; sd < 400u; sd++) {
            uint32_t rs = morph_state(sd, 0), rz = morph_state(sd, 2);
            o[MSLOT_ID(0)] = MS_LFO;
            o[MSLOT_DST(0)] = (int8_t)(sd & 1u ? MD_CUT : MD_LEVEL);
            o[MSLOT_AMT(0)] = 40;
            memcpy(end, o, sizeof end);
            mrc = MC_WILD | MC_PIT;
            morph_slot(&rs, &rz, o, o, o, end, 0, 100, 1);
            newd += (sd & 1u) && (uint8_t)end[MSLOT_DST(0)] >= MD_N_026 && !morph_new_dst((uint8_t)end[MSLOT_DST(0)]);   /* (owner 2026-12-01: the pans, ANALOG DRIFT / WARMTH and the detunes are reached too) */
            nn += end[MSLOT_DST(0)] != o[MSLOT_DST(0)];
            rs = morph_state(sd, 1);
            mrc = MC_PIT;
            memcpy(end, o, sizeof end);
            morph_slot(&rs, &rz, o, o, o, end, 0, 100, 1);
            kept &= end[MSLOT_ID(0)] == o[MSLOT_ID(0)] && end[MSLOT_DST(0)] == o[MSLOT_DST(0)];
        }
        mrc = sv;
        check("MORPH WILD: a rolled route never lands past the first 23 but on the pans, ANALOG DRIFT / WARMTH, the detunes; SMART: a route into PATCH LEVEL keeps SRC and DST",
              !newd && nn > 100u && kept);
    }
}

/* 8 slots, every kind (per voice, per block, a voice slot, the part's mix, a bus value): instructions per sample over the matrix off,
 * slot by slot. The EQ and the INSERT are run in both (a stored EQ MID gain, INSERT SOFT): what a route switches ON costs what that
 * effect costs (eq / insert tests), the matrix's own cost is the rest; PHYS has no filter of its own, so slot 1 is SHP, not CUT (a CUT
 * route runs the universal filter, +122 / sample here: uf_test's cost, as test_cost notes) */
static void test_cost8(void)
{
    static const int16_t R[8][3] = {{MS_LFO, MD_TIMBRE, 30}, {MS_VEL, MD_AMP, 40}, {MS_MODW, MD_VIB, 8}, {MS_LFO, MD_O1P3, 20},
                                    {MS_LFO2, MD_LEVEL, 20}, {MS_ENV, MD_O1LVL, 20}, {MS_LFO, MD_O2PAN, 20}, {MS_MODW, MD_NZPAN, 20}};
    uint32_t b, rep, i, k;
    double c[9];
    if (!instr_now())
        return;
    for (i = 0; i < 9u; i++) {
        double best = 1e30;
        fresh(0);
        trk.p[P_VOICE] = V_POLY;
        trk.p[P_SUS] = 127;
        trk.mw = 90;
        for (k = 0; k < i; k++)
            slot(&trk, k, R[k][0], R[k][1], R[k][2]);
        for (b = 0; b < 4u; b++)
            trk_note_on(&trk, 48 + 7 * b, 100);
        blocks(FS / 2u / CTL);
        for (rep = 0; rep < 3u; rep++) {
            uint64_t i0 = instr_now();
            double ipc;
            blocks(FS / CTL);
            ipc = (double)(instr_now() - i0) / FS;
            best = ipc < best ? ipc : best;
        }
        c[i] = best;
    }
    printf("mod: cost: 4 voices, slots added one by one, instructions / sample:");
    for (i = 0; i < 9u; i++)
        printf(" %.0f", c[i]);
    printf("\nmod: cost: 8 slots of every kind (TIMBRE AMP VIB OSC 1 P3 LEVEL OSC 1 LEVEL OSC 2 PAN NOISE PAN): +%.0f / sample (+%.1f %%), "
           "%.0f per %u-sample block\n", c[8] - c[0], (c[8] - c[0]) * 100 / c[0], (c[8] - c[0]) * CTL, (unsigned)CTL);
    check("cost: 8 slots of every kind add at most MOD_COST_MAX % to the part", (c[8] - c[0]) * 100 / c[0] <= MOD_COST_MAX);
}

int main(void)
{
    test_off();
    test_math();
    test_pan_lfo();
    test_midi();
    test_dest027();
    test_cost();
    test_cost8();
    printf("%s\n", bad ? "MOD MATRIX TEST FAILED" : "mod matrix test passed");
    return bad != 0;
}
