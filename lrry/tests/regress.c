/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Regression suite of L/RRY's DSP on the Mac (same sources as the firmware, through hostsim.c): ONE part.
 *   build/host/regress                      (host_tests.sh "regress" builds and runs it)
 *
 * 1. clean play: random parameter sets (tests/cleanplay.h). Each set rolls every part parameter and extension slot over its full range, the matrix,
 *    End B by a MORPH roll and the fader, then plays notes (chords, legato, fast repeats, held notes, velocity; the ARP and the sequencer in some sets)
 *    and checks the render for a crackle, clipping or broken output, a stuck note and the silence after the release. No stored answers: a set is
 *    right when it plays clean. The seed of the run is printed first (a fresh one each run); a failing set prints its own seed, the reasons and its whole
 *    parameter set, and CP_SEED=<that seed> CP_SETS=1 plays it again. Every set runs in its own fork()ed child of a process that never touched the
 *    DSP state, so all state starts as at boot (a crash is a failure of that set).
 * 2. health checks of the shipped sounds (sounds.c: sound/..), the voice modes (POLY / MONO / LEGATO / UNISON), the FX sends and a one-part sequencer run, each
 *    rendering a phrase (notes, an overlap, a chord, note-offs, the release tail): no sample beyond 16 bits, none near full scale, DC offset, the peak level,
 *    every voice free after the release, silence at the end. Fails with the numbers. The same sound rendered twice must give the same samples (determinism:
 *    two renders of today's code are compared with each other, nothing is stored).
 * 3. voices: the part's pool of NVOICE, stolen voices fade (no step), release frees voices, a live voice mode change keeps the budget, and
 *    no hanging note after the note-offs on any routing (USB channels, the keys, with ARP and the voice modes).
 * The CPU load against the firmware's own budget limits is tests/cpu_bench.c (host_tests.sh "bench").
 * env: CP_SEED=n the first set's seed (default: from the clock), CP_SETS=n sets (default 160), VERBOSE=1 prints every render's numbers,
 * JOBS=n children at once (default 8). */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "cleanplay.h"

/* ------------------------------------------------------------- limits --- */
#define LIM_NEAR 30000            /* |sample| at or above: "near full scale" (the limiter holds ~18000) */
#define LIM_DC 400                /* |mean| of the sounding part, 16-bit units (1.2 %; the master blocks DC) */
#define LIM_PEAK_MIN 250          /* quieter than this (-42 dBFS): something is missing */
#define LIM_TAIL 6                /* AC peak of the last 0.25 s, after the voices are free and the FX rang out */
#define LIM_TAIL_DC 2             /* its constant part: the master DC blocker settles to 0 (error feedback; it
                                   * used to leave up to +-31), what is left is the midpoint of the AC tail */
#define FREE_CAP_S 12             /* the voices must be free this long after the last note-off */
#ifndef TAIL_S
#define TAIL_S 3                  /* FX tail rendered after the voices are free */
#endif

/* ------------------------------------------------------------ results --- */
typedef struct {
    uint64_t hash;
    uint32_t frames, over, near, vmax, ok;     /* ok: a scenario's own checks passed */
    int32_t peak, tail_peak, tail_dc, tmin, tmax;
    double dc, free_s;
    uint32_t dcn;                              /* (2026-11-27) the samples the mean was taken over */                         /* free_s: s from the last note-off until all voices free, -1 never */
    char msg[512];
} res_t;

static res_t R;
static uint32_t fpos, rel_at, dc_end, tail_from;
static int64_t dcs[2];

static int parts_free(void)
{
    uint32_t p, i;
    for (i = 0; i < NVOICE; i++)
        if (trk.v[i].active)
            return 0;
    return 1;
}

static uint32_t sounding(void)                 /* part voices sounding (not the ones fading for another part) */
{
    uint32_t p, i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].active && trk.v[i].stage != 4u;
    return n;
}

/* one block of the mix into the hash and the numbers */
static int32_t last_out[2 * CTL];
static void blk(void)
{
    int32_t *o = last_out;
    uint32_t i, k;
    mix_block(o, CTL);
    for (i = 0; i < 2u * CTL; i++) {
        int32_t x = o[i], a = x < 0 ? -x : x;
        uint32_t u = (uint32_t)x;
        for (k = 0; k < 4u; k++) {
            R.hash ^= (u >> (8u * k)) & 0xFFu;
            R.hash *= 0x100000001B3ull;
        }
        if (a > R.peak)
            R.peak = a;
        R.over += a > 32767;
        R.near += a >= LIM_NEAR;
        if (fpos < dc_end)
            dcs[i & 1u] += x;
        if (tail_from && fpos >= tail_from) {
            R.tmin = x < R.tmin ? x : R.tmin;
            R.tmax = x > R.tmax ? x : R.tmax;
        }
    }
    k = busy_now();
    if (k > R.vmax)
        R.vmax = k;
    fpos += CTL;
}

static uint32_t at(double s) { return (uint32_t)(s * FS) / CTL * CTL; }
static void run_to(uint32_t f) { while (fpos < f) blk(); }

/* after the last note-off (rel_at): until the voices are free, then the FX tail */
static void finish(void)
{
    uint32_t cap = rel_at + FREE_CAP_S * FS;
    dc_end = dc_end ? dc_end : fpos;
    while (!parts_free() && fpos < cap)
        blk();
    R.free_s = parts_free() ? (double)(fpos - rel_at) / FS : -1;
    tail_from = fpos + TAIL_S * FS - FS / 4u;
    R.tmin = 0x7FFFFFFF;
    R.tmax = -0x7FFFFFFF;
    run_to(fpos + TAIL_S * FS);
    R.tail_peak = (R.tmax - R.tmin + 1) / 2;
    R.tail_dc = (R.tmax + R.tmin) / 2;
    R.frames = fpos;
    R.dc = (double)(llabs(dcs[0]) > llabs(dcs[1]) ? dcs[0] : dcs[1]) / (double)(dc_end ? dc_end : 1);
    R.dcn = dc_end;
}

/* --------------------------------------------------------- the phrase --- */
/* notes (with an overlap: legato / steal), a 5-note chord, note-offs, the tail. Through input_on /
 * input_off (the keys' and MIDI's way in: a sound's ARP plays). */
static void phrase(track_t *t, uint32_t base)
{
    static const uint8_t CH[5] = {0, 7, 12, 16, 19};
    uint32_t i;
    input_on(t, base, 100);
    run_to(at(0.30));
    input_off(t, base);
    run_to(at(0.35));
    input_on(t, base + 4u, 80);
    run_to(at(0.60));
    input_on(t, base + 7u, 120);               /* overlaps: MONO / LEGATO hand over, POLY two voices */
    run_to(at(0.70));
    input_off(t, base + 4u);
    run_to(at(0.95));
    input_off(t, base + 7u);
    run_to(at(1.00));
    for (i = 0; i < 5u; i++)
        input_on(t, base - 12u + CH[i], 90 + 5 * i);
    run_to(at(1.80));
    for (i = 0; i < 5u; i++)
        input_off(t, base - 12u + CH[i]);
    rel_at = fpos;
    dc_end = fpos + FS / 2u;
    finish();
}

/* ------------------------------------------------------------- jobs --- */
enum { J_MODE, J_SENDS, J_SONG, J_CHECK, J_SOUND, J_CLEAN };
typedef struct {
    char name[64];
    uint8_t kind, pi, arg;                     /* pi: the sound */
    uint32_t seed;                             /* J_CLEAN: the set's seed */
    int (*check)(char *msg, uint32_t n);       /* J_CHECK */
    res_t r;
    int crashed;
} job_t;

static void job_sound(const job_t *j)           /* L/RRY sound pi (sounds.c), as the browser loads it */
{
    track_t *t = &trk;
    host_tracks_init();
    host_ds_load(t, j->pi);
    phrase(t, 60);
}

static void job_mode(const job_t *j)            /* arg: the voice mode, ARP off, glide on for MONO / LEGATO */
{
    track_t *t = &trk;
    host_tracks_init();
    host_ds_load(t, j->pi);
    t->p[P_VOICE] = j->arg;
    t->p[P_AMODE] = 0;
    t->p[P_GLIDE] = j->arg == V_MONO || j->arg == V_LEGATO ? 30 : 0;
    t->p[P_DETUNE] = 40;
    phrase(t, 60);
}

static void job_sends(const job_t *j)           /* arg: 0 dry, 1 chorus, 2 delay, 3 reverb, 4 all */
{
    static const int16_t S[5][3] = {{0, 0, 0}, {110, 0, 0}, {0, 110, 0}, {0, 0, 110},
                                    {80, 80, 80}};
    track_t *t = &trk;
    uint32_t i;
    host_tracks_init();
    host_ds_load(t, j->pi);
    t->p[P_AMODE] = 0;
    for (i = 0; i < 3u; i++)
        t->p[P_CHOR + i] = S[j->arg][i];
    phrase(t, 60);
}

/* the one-part run: L/RRY sound 4 plays a 16 step line at 120 BPM, 4 bars (the hostsim demo without the recording), stop, the tail */
static void job_song(const job_t *j)
{
    static const uint8_t ACID[16] = {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50};
    static const uint8_t ACIDF[16] = {1, 0, 2, 0, 0, 0, 1, 2, 0, 0, 1, 0, 0, 2, 0, 1};
    track_t *t1 = &trk;
    uint32_t i;
    (void)j;
    host_tracks_init();
    song.g[G_BPM] = 120;
    host_ds_load(t1, 4);
    for (i = 0; i < 16u; i++) {
        uint8_t n = ACID[i];
        put_step(t1, i, n ? 1u : 0u, &n, n ? ST_NOTE : ST_REST, ACIDF[i]);
    }
    transport_req = 1;
    run_to(8u * FS);
    transport_req = 2;
    blk();
    rel_at = fpos;
    dc_end = fpos;
    finish();
}

/* one random set (tests/cleanplay.h): R.ok, R.msg */
static void job_clean(const job_t *j)
{
    host_tracks_init();
    R.ok = (uint32_t)cp_play(j->seed, R.msg, sizeof R.msg, getenv("VERBOSE") != 0);
}

static int run_job_body(job_t *j)
{
    memset(&R, 0, sizeof R);
    switch (j->kind) {
    case J_MODE:
        job_mode(j);
        break;
    case J_SOUND:
        job_sound(j);
        break;
    case J_SENDS:
        job_sends(j);
        break;
    case J_SONG:
        job_song(j);
        break;
    case J_CLEAN:
        job_clean(j);
        break;
    case J_CHECK:
        R.ok = (uint32_t)j->check(R.msg, sizeof R.msg);
        break;
    }
    return 0;
}

/* run jobs [0, n) in children, up to nj at once; results come back through pipes */
static void run_jobs(job_t *jobs, uint32_t n, uint32_t nj)
{
    uint32_t i, k;
    for (i = 0; i < n; i += nj) {
        int fd[64];
        pid_t pid[64];
        uint32_t m = n - i < nj ? n - i : nj;
        for (k = 0; k < m; k++) {
            int p[2];
            if (pipe(p)) {
                perror("pipe");
                exit(2);
            }
            fflush(stdout);
            if (!(pid[k] = fork())) {
                close(p[0]);
                run_job_body(&jobs[i + k]);
                if (write(p[1], &R, sizeof R) != sizeof R)
                    _exit(1);
                _exit(0);
            }
            close(p[1]);
            fd[k] = p[0];
        }
        for (k = 0; k < m; k++) {
            size_t got = 0;
            ssize_t r;
            int st = 0;
            while (got < sizeof(res_t) && (r = read(fd[k], (char *)&jobs[i + k].r + got, sizeof(res_t) - got)) > 0)
                got += (size_t)r;
            close(fd[k]);
            waitpid(pid[k], &st, 0);
            jobs[i + k].crashed = got != sizeof(res_t) || !WIFEXITED(st) || WEXITSTATUS(st);
        }
    }
}

/* ------------------------------------------------- voice / routing checks --- */
static uint32_t lcg = 12345u;
static uint32_t rnd(uint32_t n)
{
    lcg = lcg * 1103515245u + 12345u;
    return (lcg >> 8) % n;
}
static int held_gates(char *who, size_t wn)
{
    uint32_t p, i, n = 0;
    who[0] = 0;
    if (trk.nheld) {                        /* a key the ARP still thinks is down: it plays on */
        if (!n)
            snprintf(who, wn, "the part ARP still holds %u notes (first %u)", trk.nheld, trk.held[0]);
        n++;
    }
    for (i = 0; i < NVOICE; i++)
        if (trk.v[i].active && trk.v[i].gate) {
            if (!n)
                snprintf(who, wn, "the part voice %u note %u", i, trk.v[i].note);
            n++;
        }
    return (int)n;
}
static void midi_pkt(uint32_t st, uint32_t d1, uint32_t d2)   /* as usb.c: the queue holds MQ packets */
{
    if (mi_w - mi_r >= MQ)
        blk();
    midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
}

/* the part's pool: one POLY part plays random notes on and off for 6 s, up to 24 held (more than NVOICE: voices are taken); after every block: at most NVOICE
 * voices active, none still fading (a stolen voice fades within its one block); then all off: every voice free */
static int chk_budget(char *msg, uint32_t n)
{
    uint8_t held[128] = {0};
    uint32_t k, worst = 0, fading = 0, nheld = 0;
    host_tracks_init();
    host_ds_load(&trk, 1);
    trk.p[P_VOICE] = V_POLY;
    trk.p[P_AMODE] = 0;
    trk.p[P_SUS] = 100;
    for (k = 0; k < 6u * FS / CTL; k++) {
        uint32_t i, a = 0;
        if (k % 4u == 0u) {
            uint32_t note = 36u + rnd(48);
            if (held[note] || nheld >= 24u) {
                note = held[note] ? note : 36u;
                while (!held[note])
                    note++;
                trk_note_off(&trk, note);
                held[note] = 0;
                nheld--;
            } else {
                trk_note_on(&trk, note, 60u + rnd(60));
                held[note] = 1;
                nheld++;
            }
        }
        blk();
        for (i = 0; i < NVOICE; i++) {
            a += trk.v[i].active;
            fading += trk.v[i].active && trk.v[i].stage == 4u;
        }
        worst = a > worst ? a : worst;
    }
    for (k = 0; k < 128u; k++)
        if (held[k])
            trk_note_off(&trk, k);
    rel_at = fpos;
    finish();
    snprintf(msg, n, "one POLY part, random notes (steals within it): at most %u voices active (pool %u), %u still fading after their block, all free %.2f s after the note-offs",
             worst, NVOICE, fading, R.free_s);
    return worst <= NVOICE && worst >= NVOICE - 2u && !fading && R.free_s >= 0;
}

/* MIDI packets in one audio block can reuse a voice before its stolen tail fades: with every voice of the part busy, a key released and struck again */
static int chk_retrigger_budget(char *msg, uint32_t n)
{
    uint32_t round, i, bad = 0, worst = 0;
    for (round = 0; round < 2u; round++) {
        voice_t *old = 0;
        host_tracks_init();
        memset(trk.v, 0, sizeof trk.v);
        host_ds_load(&trk, 0);
        trk.p[P_VOICE] = V_POLY;
        trk.p[P_AMODE] = 0;
        trk.p[P_SUS] = 127;
        for (i = 0; i < NVOICE; i++)
            trk_note_on(&trk, 36u + 2u * i, 100);
        for (i = 0; i < NVOICE + 4u && voices_busy() < NVOICE; i++)   /* (one new voice a block: the note-start stagger) */
            blk();
        bad += voices_busy() != NVOICE;
        for (i = 0; i < NVOICE; i++)
            if (trk.v[i].active && trk.v[i].note == 52u)
                old = &trk.v[i];
        trk_note_off(&trk, 52);
        /* Same pitch, then a new pitch with every slot still active. */
        trk_note_on(&trk, round ? 91u : 52u, 100);
        i = voices_busy();
        worst = i > worst ? i : worst;
        bad += !old || i > NVOICE;
        blk();
        bad += voices_busy() > NVOICE;
        trk_all_off(&trk);
        for (i = 0; i < 4u * FS / CTL && !parts_free(); i++)
            blk();
        bad += !parts_free();
    }
    snprintf(msg, n, "same-note retrigger and a new note with every voice busy before the fade: at most %u voices, all released", worst);
    return !bad;
}

/* Voices held before a mode change must remain reclaimable except for the lead. */
static int chk_cap_mode_budget(char *msg, uint32_t n)
{
    static const uint8_t MODE[3] = {V_MONO, V_LEGATO, V_UNISON};
    uint32_t round, i, bad = 0, worst = 0;
    for (round = 0; round < NELEM(MODE); round++) {
        host_tracks_init();
        memset(trk.v, 0, sizeof trk.v);
        host_ds_load(&trk, 0);
        trk.p[P_VOICE] = V_POLY;
        trk.p[P_AMODE] = 0;
        trk.p[P_SUS] = 127;
        for (i = 0; i < NVOICE; i++)
            trk_note_on(&trk, 48u + i * 2u, 100);
        for (i = 0; i < NVOICE + 2u; i++)             /* (the chord starts one voice a block) */
            blk();
        trk.p[P_VOICE] = MODE[round];
        i = voices_busy();
        worst = i > worst ? i : worst;
        bad += i > NVOICE || !trk.v[0].gate || trk.v[0].note != 48u;
        blk();
        bad += voices_busy() > NVOICE || !trk.v[0].gate;
        trk_all_off(&trk);
        for (i = 0; i < 4u * FS / CTL && !parts_free(); i++)
            blk();
        bad += !parts_free();
    }
    snprintf(msg, n, "POLY -> MONO / LEGATO / UNISON: at most %u voices, the lead kept, all released", worst);
    return !bad;
}

/* A live mode change can leave an old chord in slots above the new lead. */
static int chk_mode_budget(char *msg, uint32_t n)
{
    uint32_t mode, initial, i, bad = 0;
    for (initial = 0; initial < 2u; initial++)
        for (mode = V_MONO; mode <= V_UNISON; mode++) {
            host_tracks_init();
            memset(trk.v, 0, sizeof trk.v);
            host_ds_load(&trk, 0);
            trk.p[P_VOICE] = initial ? V_UNISON : V_POLY;
            trk.p[P_AMODE] = 0;
            if (initial)
                trk_note_on(&trk, 48, 100);
            else
                for (i = 0; i < NVOICE; i++) trk_note_on(&trk, 48u + 2u * i, 100);
            for (i = 0; i < NVOICE + 2u; i++)
                blk();
            bad += voices_busy() > NVOICE;
            trk.p[P_VOICE] = (int16_t)mode;
            trk_note_on(&trk, 73, 100);
            bad += voices_busy() > NVOICE || !trk.v[0].gate;
            blk();
            bad += voices_busy() > NVOICE;
            trk_all_off(&trk);
        }
    snprintf(msg, n, "POLY / UNISON chord -> MONO / LEGATO / UNISON and a new note: extra voices reclaimed, a lead sounding, pool %u", NVOICE);
    return !bad;
}

static void mode_release_reset(uint32_t mode)
{
    uint32_t p = 0;
    memset(&trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    host_ds_load(&trk, 0);
    trk.p[P_VOICE] = mode;
    trk.p[P_AMODE] = trk.p[P_REL] = 0;
    trk.p[P_SUS] = 127;
}

static uint32_t mode_release_gates(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += trk.v[i].gate != 0;
    return n;
}

/* A key-up must release its voices even after a live VCE change. */
static int chk_mode_release(char *msg, uint32_t n)
{
    uint32_t from, to, order, i, mode, priority, bad = 0, cases = 0;
    {
        for (from = V_POLY; from <= V_UNISON; from++)
            for (to = V_POLY; to <= V_UNISON; to++)
                for (order = 0; order < 2u; order++) {
                    mode_release_reset(from);
                    trk_note_on(&trk, 60, 100);
                    trk_note_on(&trk, 64, 100);
                    for (i = 0; i < 8u; i++) blk();
                    trk.p[P_VOICE] = (int16_t)to;
                    trk_note_off(&trk, order ? 60u : 64u);
                    trk_note_off(&trk, order ? 64u : 60u);
                    bad += mode_release_gates() != 0 || trk.nmono != 0 || voices_busy() > NVOICE;
                    for (i = 0; i < FS / CTL && !parts_free(); i++) blk();
                    bad += !parts_free();
                    cases++;
                }
    }
    for (mode = V_MONO; mode <= V_UNISON; mode++) {
        mode_release_reset(mode);
        trk_note_on(&trk, 60, 100);
        trk_note_on(&trk, 64, 100);
        trk.p[P_VOICE] = V_POLY;
        trk_note_off(&trk, 64);
        trk.p[P_VOICE] = (int16_t)mode;
        trk_note_off(&trk, 60);
        trk_note_on(&trk, 72, 100);
        trk_note_off(&trk, 72);
        bad += mode_release_gates() != 0 || trk.nmono != 0;
        cases++;
        for (priority = 0; priority < 3u; priority++) {
            uint32_t lead = priority == 1u ? 72u : 80u, other = priority == 1u ? 80u : 72u;
            uint32_t want = mode == V_UNISON ? NVOICE : 1u;
            mode_release_reset(V_POLY);
            trk_note_on(&trk, 48, 100);
            trk_note_on(&trk, 64, 100);
            trk.p[P_VOICE] = (int16_t)mode;
            trk.p[P_PRIO] = (int16_t)priority;
            trk_note_on(&trk, 72, 100);
            trk_note_on(&trk, 76, 100);
            trk_note_on(&trk, 80, 100);
            trk_note_off(&trk, 48);
            trk_note_off(&trk, 64);
            trk_note_off(&trk, other);
            bad += mode_release_gates() != want || trk.v[0].note != lead || trk.mono_note != lead;
            trk_note_off(&trk, lead);
            bad += mode_release_gates() != want || trk.v[0].note != 76u || trk.mono_note != 76u;
            trk_note_off(&trk, 76);
            bad += mode_release_gates() != 0 || trk.nmono != 0 || voices_busy() > NVOICE;
            cases++;
        }
    }
    snprintf(msg, n, "%u cases: all 16 VCE pairs, both key-up orders; no stale fallback, "
             "MONO / LEGATO / UNISON priority leads and fallback preserved", cases);
    return !bad;
}

static void xfade_sine(track_t *t)              /* plain sines: OSC 1 alone, SINE, no sub, noise or ring, the filter open, no sends */
{
    host_ds_load(t, 0);
    XV(t, X_O1MODEL) = LM_SINE;
    XV(t, X_O1COARSE) = 0; XV(t, X_O1FINE) = 0;
    XV(t, X_O1LVL) = 127; XV(t, X_O2LVL) = 0;
    XV(t, X_SUBLVL) = 0; XV(t, X_NZLVL) = 0; XV(t, X_RGLVL) = 0;
    t->p[P_TWTYPE] = 0;
    t->p[P_AMODE] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_SUS] = 127;
}
/* a stolen voice fades: plain sines (filter open, no sends); the part holds NVOICE notes, then a new note every 0.5 s takes a voice in turn. The largest
 * sample step in the 2 blocks of each take must stay within 1.5 x the largest one in the 0.25 s before it (a hard cut is several times larger) */
static int chk_steal_fade(char *msg, uint32_t n)
{
    const uint32_t frames = 4u * FS;
    int32_t *L = calloc(frames + CTL, sizeof *L);
    uint32_t f, i, k, ev[8], nev = 0, bad = 0;
    double worst = 0;
    int32_t wat = 0, wcalm = 0;
    host_tracks_init();
    xfade_sine(&trk);
    for (f = 0; f < frames; f += CTL) {
        uint32_t ms = f * 1000u / FS;
        if (f == 0)
            for (i = 0; i < NVOICE; i++)
                trk_note_on(&trk, 36u + 3u * i, 60);
        if (ms >= 1000u && f % (FS / 2u) < CTL && ms < 3500u) {   /* every voice is busy: this note takes one */
            trk_note_on(&trk, 76u + ms / 250u, 60);
            if (nev < 8u)
                ev[nev++] = f;
        }
        blk();
        for (i = 0; i < CTL; i++)
            L[f + i] = last_out[2 * i];
    }
    for (k = 0; k < nev; k++) {
        int32_t calm = 1, a = 0;
        for (i = ev[k] - FS / 4u; i < ev[k] - 2u * CTL; i++)
            calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
        for (i = ev[k]; i < ev[k] + 2u * CTL; i++)
            a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
        if ((double)a / calm > worst) {
            worst = (double)a / calm;
            wat = a;
            wcalm = calm;
        }
        bad += a * 2 > calm * 3;
    }
    free(L);
    snprintf(msg, n, "%u takes; largest sample step at a take %d vs %d before it (%.2f x, limit 1.50 x)", nev, wat,
             wcalm, worst);
    return nev >= 4u && !bad;
}

/* no hanging notes: 6 s of random MIDI note-ons / offs on channels 1..4 (the parts), 5, 10 and 16 (ignored
 * with ROUT CH1-4, the selected track with SEL), and keys, while the selected track changes; round 1 with ROUT
 * CH1-4, round 2 SEL, round 3 switching ROUT every 0.5 s (CH1-4 lets go of channels 5..16's notes,
 * seq.c events_block); the parts in random voice modes,
 * some with ARP, SUS 127 (a hanging note keeps sounding). A channel's note-off goes to the same channel
 * as its note-on. Then every held note off: no gate may stay on, no ARP may still hold a key, every voice
 * must be free (also the same note held on two "selected track" channels across a selection change). */
static int chk_hang(char *msg, uint32_t n)
{
    static const uint8_t CHS[7] = {0, 1, 2, 3, 4, 9, 15};
    uint8_t on[7][128] = {{0}};
    uint32_t keys = 0, k, c, ev = 0, round;
    char who[96] = "";
    int bad = 0;
    for (round = 0; round < 3u && !bad; round++) {
        host_tracks_init();
        song.g[G_ROUTE] = round ? 1 : 0;
        host_ds_load(&trk, rnd(4));
        trk.p[P_VOICE] = (int16_t)rnd(4);
        trk.p[P_AMODE] = rnd(3) == 0 ? (int16_t)(1 + rnd(4)) : 0;
        trk.p[P_AHOLD] = 0;
        trk.p[P_SUS] = 127;
        for (k = 0; k < 6u * FS / CTL; k++) {
            uint32_t r = rnd(16);
            if (round == 2u && k % (FS / CTL / 2u) == 0u)
                song.g[G_ROUTE] ^= 1;              /* ROUT changed with notes held */
            if (r < 6u) {                          /* MIDI */
                uint32_t ci = rnd(7), note = 36u + rnd(36);
                if (on[ci][note]) {
                    midi_pkt(rnd(2) ? 0x80u | CHS[ci] : 0x90u | CHS[ci], note, 0);
                    on[ci][note] = 0;
                } else {
                    midi_pkt(0x90u | CHS[ci], note, 1u + rnd(127));
                    on[ci][note] = 1;
                }
                ev++;
            } else if (r < 9u) {                   /* a key down or up */
                keys ^= 1u << rnd(27);
                fm1_in.notes = keys;
                ev++;
            } else if (r == 9u) {
                /* (the one part stays selected) */
            }
            blk();
        }
        fm1_in.notes = keys = 0;                   /* everything off */
        for (c = 0; c < 7u; c++)
            for (k = 0; k < 128u; k++)
                if (on[c][k]) {
                    midi_pkt(0x80u | CHS[c], k, 64);
                    on[c][k] = 0;
                }
        run_to(fpos + FS / 2u);                    /* (an ARP note-off: within its gate) */
        if (held_gates(who, sizeof who))
            bad = 1;
        rel_at = fpos;
        {
            uint32_t cap = fpos + FREE_CAP_S * FS;
            while (!parts_free() && fpos < cap)
                blk();
            for (c = 0; c < NVOICE && !parts_free() && !bad; c++) {
                const voice_t *v = &trk.v[c % NVOICE];
                if (v->active) {
                    bad = 2;
                    snprintf(who, sizeof who, "the part voice %u note %u still active %d s after the note-offs (gate %u "
                             "stage %u)", c % NVOICE, v->note, FREE_CAP_S, v->gate, v->stage);
                }
            }
        }
    }
    snprintf(msg, n, "%u random MIDI / key events on ch 1-4, 5, 10, 16 and the keys, "
             "3 rounds (MIDI IN both ways, switching): %s", ev, bad ? who : "no gate left on, every voice free");
    return !bad;
}

static void slug(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for (; *s && i + 1 < n; s++)
        d[i++] = (*s == ' ' || *s == '/') ? '_' : *s;
    d[i] = 0;
}

/* ------------------------------------------------------------- main --- */
#define MAXJ 512
static job_t J[MAXJ];
static uint32_t nj;
static job_t *add(uint32_t kind, const char *name)
{
    job_t *j = &J[nj++];
    memset(j, 0, sizeof *j);
    j->kind = (uint8_t)kind;
    snprintf(j->name, sizeof j->name, "%s", name);
    return j;
}

int main(void)
{
    int verbose = getenv("VERBOSE") != 0;
    uint32_t jobs_at_once = getenv("JOBS") ? (uint32_t)atoi(getenv("JOBS")) : 8u;
    static const char *const MN[4] = {"POLY", "MONO", "LEGATO", "UNISON"};
    static const char *const SN[5] = {"dry", "chorus", "delay", "reverb", "all"};
    static const uint8_t MODE_SND = 0, SEND_SND = 3;   /* the sounds the voice modes and the sends are rendered with */
    uint32_t pi, i, g0, g1, k0, p0, p1, nsets, seed0;
    uint32_t h_fail = 0, c_fail = 0, k_fail = 0, crash = 0;
    uint64_t t_start = now_ns();
    char name[64], s[64];
    if (jobs_at_once < 1u || jobs_at_once > 64u)
        jobs_at_once = 8;
    nsets = getenv("CP_SETS") ? (uint32_t)atoi(getenv("CP_SETS")) : 160u;
    if (nsets > MAXJ / 2u)
        nsets = MAXJ / 2u;
    seed0 = getenv("CP_SEED") ? (uint32_t)strtoul(getenv("CP_SEED"), 0, 10) : (uint32_t)(now_ns() / 1000u) % 1000000007u;
    printf("regress: clean-play seed %u (%u sets, seeds %u .. %u; CP_SEED=%u CP_SETS=%u plays them again)\n", seed0, nsets, seed0, seed0 + nsets - 1u, seed0, nsets);
    fflush(stdout);

    /* 2: the shipped sounds, the voice modes, the sends, the one-part run: health checks */
    g0 = nj;
    for (pi = 0; pi < DS_N; pi++) {                 /* L/RRY: the sounds the browser lists (sounds.c) */
        job_t *j;
        slug(s, ds_name(pi), sizeof s);
        snprintf(name, sizeof name, "sound/%02u_%s", pi, s);
        j = add(J_SOUND, name);
        j->pi = (uint8_t)pi;
    }
    for (k0 = 0; k0 < 4u; k0++) {
        job_t *j;
        snprintf(name, sizeof name, "mode/%s", MN[k0]);
        j = add(J_MODE, name);
        j->pi = MODE_SND;
        j->arg = (uint8_t)k0;
    }
    for (k0 = 0; k0 < 6u; k0++) {
        job_t *j;
        snprintf(name, sizeof name, "sends/%s", SN[k0]);
        j = add(J_SENDS, name);
        j->pi = SEND_SND;
        j->arg = (uint8_t)k0;
    }
    add(J_SONG, "song/one_part_sequence");
    g1 = nj;
    {   /* determinism: the first sound render once more, its samples must be the same */
        job_t *j = add(J_SOUND, "repeat");
        *j = J[g0];
        snprintf(j->name, sizeof j->name, "repeat");
    }

    /* 3: the voice checks */
    k0 = nj;
    add(J_CHECK, "voices: the part's pool")->check = chk_budget;
    add(J_CHECK, "voices: reuse before the stolen tail fades")->check = chk_retrigger_budget;
    add(J_CHECK, "voices: budget after a live mode change")->check = chk_mode_budget;
    add(J_CHECK, "voices: budget after voice mode changes")->check = chk_cap_mode_budget;
    add(J_CHECK, "voices: note-offs after live voice mode changes")->check = chk_mode_release;
    add(J_CHECK, "voices: a stolen voice fades")->check = chk_steal_fade;
    add(J_CHECK, "routing: no hanging notes")->check = chk_hang;

    /* 1: the random sets */
    p0 = nj;
    for (i = 0; i < nsets; i++) {
        job_t *j;
        snprintf(name, sizeof name, "clean play seed %u", seed0 + i);
        j = add(J_CLEAN, name);
        j->seed = seed0 + i;
    }
    p1 = nj;
    run_jobs(J, nj, jobs_at_once);

    /* ---- report: health ---- */
    for (i = g0; i < g1; i++) {
        job_t *j = &J[i];
        const res_t *r = &j->r;
        char why[256] = "";
        if (j->crashed) {
            printf("regress: CRASH  %s\n", j->name);
            crash++;
            continue;
        }
        if (r->over)
            snprintf(why + strlen(why), sizeof why - strlen(why), " %u samples beyond 16 bits;", r->over);
        if (r->near)
            snprintf(why + strlen(why), sizeof why - strlen(why), " %u samples >= %d;", r->near, LIM_NEAR);
        {   /* (2026-11-27) the master's DC blocker (master_stage.c, ~2 Hz: time constant 4096 samples) takes out any steady offset; what stays in the mean of a part
             * that plays is its settling after each change, at most about the time constant x the peak / the length measured. A set of 871 notes in 4 s with very lopsided
             * shapes reached 496 against the fixed 400 and was no fault: the limit is that bound (x 1.3) where it is above 400; the constant part is LIM_TAIL_DC's */
            double lim = r->dcn ? 1.3 * 4096.0 * (double)r->peak / (double)r->dcn : 0.0;
            lim = lim > LIM_DC ? lim : LIM_DC;
            if (fabs(r->dc) > lim)
                snprintf(why + strlen(why), sizeof why - strlen(why), " DC %.1f (limit %.0f);", r->dc, lim);
        }
        if (r->peak < LIM_PEAK_MIN)
            snprintf(why + strlen(why), sizeof why - strlen(why), " peak %d (min %d);", r->peak, LIM_PEAK_MIN);
        if (r->free_s < 0)
            snprintf(why + strlen(why), sizeof why - strlen(why), " voices not free %d s after the note-offs;", FREE_CAP_S);
        if (abs(r->tail_dc) > LIM_TAIL_DC)
            snprintf(why + strlen(why), sizeof why - strlen(why), " DC %d left at the end (limit %d);", r->tail_dc,
                     LIM_TAIL_DC);
        if (r->tail_peak > LIM_TAIL)
            snprintf(why + strlen(why), sizeof why - strlen(why), " not silent at the end: peak %d (limit %d);",
                     r->tail_peak, LIM_TAIL);
        if (r->vmax > NVOICE)
            snprintf(why + strlen(why), sizeof why - strlen(why), " %u voices (budget %u);", r->vmax, NVOICE);
        if (why[0]) {
            printf("regress: HEALTH FAIL  %s:%s\n", j->name, why);
            h_fail++;
        }
        if (verbose)
            printf("  %-44s  %5.1f s  peak %5d  dc %6.1f  free %5.2f s  tail %3d dc %3d  voices %u\n", j->name,
                   (double)r->frames / FS, r->peak, r->dc, r->free_s, r->tail_peak, r->tail_dc, r->vmax);
    }
    if (J[g1].r.hash != J[g0].r.hash || J[g1].crashed) {
        printf("regress: NOT DETERMINISTIC  %s rendered twice: %016llx, %016llx\n", J[g0].name,
               (unsigned long long)J[g0].r.hash, (unsigned long long)J[g1].r.hash);
        h_fail++;
    }

    /* ---- voices ---- */
    for (i = k0; i < p0; i++) {
        int ok = !J[i].crashed && J[i].r.ok;
        printf("regress: %s: %s %s\n", J[i].name, J[i].crashed ? "crashed" : J[i].r.msg, ok ? "ok" : "FAIL");
        k_fail += !ok;
    }

    /* ---- the random sets (a failing one has printed its seed and parameter set already) ---- */
    for (i = p0; i < p1; i++) {
        if (J[i].crashed) {
            printf("regress: CRASH  %s (CP_SEED=%u CP_SETS=1 plays it again)\n", J[i].name, J[i].seed);
            crash++;
        } else if (!J[i].r.ok) {
            c_fail++;
        }
    }
    printf("regress: %u clean-play sets (seed %u): %u failed; %u health failures, %u voice / routing checks failed, %u crashes; %.1f s\n",
           nsets, seed0, c_fail, h_fail, k_fail, crash, (double)(now_ns() - t_start) / 1e9);
    return c_fail || h_fail || k_fail || crash;
}
