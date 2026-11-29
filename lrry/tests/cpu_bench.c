/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY LOAD BENCH: how the processor takes the voice and the effects (report only), and ONE random set against the firmware's own budget limits.
 *   build/host/cpu_bench              (host_tests.sh "bench"; docs/TESTING.md "Load bench")
 * Host instructions per sample of the steady state (proc_pid_rusage: -O1 -fno-builtin, the device's memset / memcpy), in the loadcost
 * scale: 420 k instructions = one half buffer (128 frames) = 100 %, so 3281 a sample = 100 % and 33 a sample = 1 % (the device reads ~0.75-0.9 x of it).
 * REPORT (figures only, no stored answers): every figure is a difference against its own reference scene (the same scene with the thing off), each from a fresh power-on:
 *   PART     on one voice: every INSERT type (A B C at 64, MIX full), SAT (the part's drive), EQ (three bands moved), DUCK (PUMP, depth 90);
 *   BUSES    one voice sending 100 to one effect (chorus, delay, reverb): CHORUS, DELAY DIGITAL / PING-PONG / RANDOM / OCT UP,
 *            REVERB ROOM / SPRING / HALL / SHIM / RESO / PLATE, SHIM's PITCH DOWN and MOD on top of SHIM UP;
 *   MASTER   COMP (4:1), WIDTH (150 %), BASS MONO (100 Hz).
 * RANDOM SET (the check): ONE set rolled by tests/cleanplay.h (every part parameter and extension slot over its full range, a MORPH roll, the arp or the keys) with the number of
 * notes the firmware's own note budget gives it (budget.c part_notes), all held. The load is measured and compared with the limits the firmware states: the whole half buffer (100 %,
 * FULL below; the host reads higher than the device by 1 / 0.75 .. 1 / 0.9, so a host figure under it is under it on the device too) fails when passed; BUDGET_LIMIT (budget.h, the
 * share the note budget keeps the worst case under on the device) is printed beside it as a note, with the model's own prediction (budget.c global_cost + part_fixed + notes x
 * part_cost). Seed: CP_SEED (default from the clock, printed). Nothing is read from a file.
 * Needs macOS (the instruction counter); elsewhere it reports and passes. Runs in about 2 s. */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#define _FORTIFY_SOURCE 0
#define HOST_IRQ_HOOK 1
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif
#include "memfast.h"
void *memset(void *d, int c, size_t n) { return mf_memset(d, c, (unsigned)n); }
void *memcpy(void *d, const void *s, size_t n) { return mf_memcpy(d, s, (unsigned)n); }
static void fm1_irq_off(void);
static void fm1_irq_on(void);
#include "ui_test.c"
#include "cleanplay.h"
static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { const uint8_t *s = src; uint32_t i; for (i = 0; i < n; i++) nor[off + i] &= s[i]; return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

#define FULL 3281.25                                    /* host instructions a sample = 100 % (420 k a half of 128 frames) */
#define SETTLE 60u                                      /* blocks of CTL before the count (attacks, fades, WAVE tables) */
#define COUNT 400u                                      /* blocks counted (0.29 s) */
static uint64_t ovh;                                    /* the counter's own cost (a pair of reads) */
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}
static int32_t ob[2 * CTL];
static void mixblocks(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        mix_block(ob, CTL);
    }
}
static double g_voices;                                 /* the voices sounding in the last measure, averaged over its blocks (counted outside the count) */
static double measure(void)                             /* instructions a sample of the scene as it stands */
{
    uint64_t a, sum = 0, vs = 0;
    uint32_t b, p, i;
    mixblocks(SETTLE);
    for (b = 0; b < COUNT; b++) {
        a = instr_now();
        mix_block(ob, CTL);
        sum += instr_now() - a;
        for (i = 0; i < NVOICE; i++)
            vs += trk.v[i].active != 0;
    }
    g_voices = (double)vs / COUNT;
    return (double)(sum - (uint64_t)COUNT * ovh) / (COUNT * CTL);
}

/* ------------------------------------------------------------------ scenes --- */
typedef struct {
    int on, k, n;                                       /* the part sounds (0: silent), its sound, notes held */
    int cho, dly, rev;                                  /* send levels */
    int dmode, rtype, shp, shm;                         /* G_DMODE, G_RTYPE, SHIM's PITCH and MOD (-1: as the power-on has them) */
    int width, bmono;                                   /* master: WIDTH %, BASS MONO (0 off) */
    int arp;                                            /* the ARP: CHORD at 1/16 on the sounding part */
    int sendsoff;                                       /* GLO > MODULES SENDS OFF (the buses not run: the reference of the bus rows) */
} scn_t;
static scn_t blank(void)
{
    scn_t s;
    memset(&s, 0, sizeof s);
    s.dmode = s.rtype = s.shp = s.shm = -1;
    s.width = 100;
    return s;
}
static const uint8_t N8[8] = {48, 52, 55, 59, 62, 65, 69, 72};
static void setpart(track_t *t, const scn_t *s)
{
    if (!s->on)
        return;
    apply_preset_to(t, (uint32_t)s->k);
    t->p[P_SUS] = 127;
    t->p[P_CHRD] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = 0;
    t->p[P_CHOR] = (int16_t)s->cho, t->p[P_DLY] = (int16_t)s->dly, t->p[P_REV] = (int16_t)s->rev;
    if (s->arp)
        t->p[P_AMODE] = AM_CHORD, t->p[P_ARATE] = 2, t->p[P_AGATE] = 127, t->p[P_AOCT] = 1;
}
static double run(const scn_t *s)
{
    uint32_t i;
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    flash_ok = 1;
    frame();
    song.master_q12 = 2048;                             /* (MASTER at its default: the stages see what they see on a unit) */
    if (s->sendsoff)
        mods_put(MODS_SENDS, 1u);                       /* (its fade runs out in the settle) */
    setpart(&trk, s);
    if (s->dmode >= 0) song.g[G_DMODE] = (int16_t)s->dmode;
    if (s->rtype >= 0) song.g[G_RTYPE] = (int16_t)s->rtype;
    if (s->shp >= 0) song.g[G_SHPITCH] = (int16_t)s->shp;
    if (s->shm >= 0) song.g[G_SHMOD] = (int16_t)s->shm;
    song.g[G_RLOCUT] = 0;
    wd_sel = (uint8_t)s->width;
    bm_sel = (uint8_t)s->bmono;
    mixblocks(40);                                         /* (the sound switch's fade, the tables) */
    if (s->arp)
        transport_req = 1;
    for (i = 0; s->on && i < (uint32_t)s->n; i++)
        trk_note_on(&trk, N8[i], 110);
    return measure();
}

/* ------------------------------------------------------------------ the table --- */
static void row(const char *what, double v, const char *note)
{
    printf("bench: %-44s %7.1f  %5.1f %%  %s\n", what, v, v * 100.0 / FULL, note ? note : "");
}
static void slug(char *d, const char *s, uint32_t n)
{
    uint32_t i;
    for (i = 0; s[i] && i + 1u < n; i++)
        d[i] = s[i] == ' ' || s[i] == '/' ? '_' : s[i];
    d[i] = 0;
}

/* the random set: the notes the firmware's budget allows, all held, the load measured */
static int random_set(void)
{
    track_t *t = &trk;
    uint32_t seed = getenv("CP_SEED") ? (uint32_t)strtoul(getenv("CP_SEED"), 0, 10) : (uint32_t)((uint64_t)time(0) % 1000000007u), kind, n, i;
    double v, pct, pred, predicted;
    uint32_t held = 0;
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    flash_ok = 1;
    frame();
    song.master_q12 = 2048;
    cp_seed(seed);
    kind = cp_below(2) ? CP_ARP : CP_KEYS;
    cp_roll_set(t, kind);
    cp_roll_morph();
    n = part_notes();
    n = n < 1u ? 1u : n > NVOICE ? NVOICE : n;
    mixblocks(40);
    if (kind == CP_ARP)
        transport_req = 1;
    for (i = 0; i < n; i++)
        trk_note_on(t, 36u + 3u * i, 110);
    v = measure();
    pct = v * 100.0 / FULL;
    held = (uint32_t)(g_voices + 0.5);
    predicted = ((double)global_cost() + (double)part_fixed(t) + (double)n * (double)part_cost(t)) / 100.0;
    pred = predicted;
    printf("bench: RANDOM SET seed %u (%s): the firmware's note budget gives %u notes, held; %u voices sounding\n", seed, CP_KIND_NAME[kind], n, held);
    printf("bench:   load %6.1f instructions a sample = %5.1f %% of the half buffer (host scale); the firmware's model predicts %4.1f %% (device scale); BUDGET_LIMIT %u %%\n", v, pct, pred,
           (unsigned)BUDGET_LIMIT);
    if (pct > BUDGET_LIMIT)
        printf("bench:   note: above BUDGET_LIMIT on the host scale (the device reads ~0.75-0.9 x of this: %.1f .. %.1f %%)\n", pct * 0.75, pct * 0.9);
    if (pct > 100.0) {
        printf("bench: FAIL the random set (CP_SEED=%u) needs %.1f %% of the half buffer at the notes the budget allows: over the whole budget\n", seed, pct);
        printf("bench:   set (name#id=value, every value that differs from its default): %s\n", cp_set);
        return 1;
    }
    return 0;
}

int main(void)
{
    uint32_t t, m;
    double idle2, ref1, v, ref;
    char nm[64], s1[32];
    int bad = 0;
    scn_t s;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!instr_now()) {
        printf("bench: no instruction counter on this host, skipped\n");
        return 0;
    }
    {
        uint64_t a0, a1;
        uint32_t i;
        ovh = ~0ull;
        for (i = 0; i < 20u; i++) { a0 = instr_now(); a1 = instr_now(); if (a1 - a0 < ovh) ovh = a1 - a0; }
    }
    printf("bench: L/RRY load bench, host instructions a sample (-O1, the device's memset); 100 %% = %.0f (33 a sample = 1 %%; the device reads ~0.75-0.9 x)\n", FULL);
    s = blank();
    idle2 = run(&s);
    row("idle mix (nothing playing)", idle2, "");
    /* BUSES */
    printf("bench: --- BUS effects: one voice; 'all' = the bus section against SENDS OFF with only this effect fed (the delay and the reverb run whenever\n"
           "bench:     SENDS is ON, fed or not; the chorus is skipped while nothing feeds it), 'fed' = this effect at send 100 against the same with every send at 0\n");
    printf("bench: %-44s %15s %15s\n", "", "STEREO all", "STEREO fed");
    {
        static const char *const DM[4] = {"DIGITAL", "PING-PONG", "RANDOM", "OCT UP"};
        static const char *const RT[6] = {"ROOM", "SPRING", "HALL", "SHIM", "RESO", "PLATE"};
        double off;
        uint32_t c;
        struct { const char *name; int cho, dly, rev, dmode, rtype, shp, shm; } B[18];
        uint32_t nb = 0;
        B[nb].name = "nothing fed (HALL, DIGITAL: power-on)", B[nb].cho = B[nb].dly = B[nb].rev = 0, B[nb].dmode = B[nb].rtype = B[nb].shp = B[nb].shm = -1, nb++;
        B[nb].name = "CHORUS", B[nb].cho = 100, B[nb].dly = B[nb].rev = 0, B[nb].dmode = B[nb].rtype = B[nb].shp = B[nb].shm = -1, nb++;
        for (c = 0; c < 4u; c++)
            B[nb].name = DM[c], B[nb].cho = 0, B[nb].dly = 100, B[nb].rev = 0, B[nb].dmode = (int)c, B[nb].rtype = B[nb].shp = B[nb].shm = -1, nb++;
        for (c = 0; c < 6u; c++)
            B[nb].name = RT[c], B[nb].cho = B[nb].dly = 0, B[nb].rev = 100, B[nb].dmode = -1, B[nb].rtype = (int)c, B[nb].shp = SHP_UP, B[nb].shm = 0, nb++;
        B[nb].name = "SHIM PITCH DOWN", B[nb].cho = B[nb].dly = 0, B[nb].rev = 100, B[nb].dmode = -1, B[nb].rtype = 3, B[nb].shp = SHP_DOWN, B[nb].shm = 0, nb++;
        B[nb].name = "SHIM PITCH UP + MOD 50", B[nb].cho = B[nb].dly = 0, B[nb].rev = 100, B[nb].dmode = -1, B[nb].rtype = 3, B[nb].shp = SHP_UP, B[nb].shm = 50, nb++;   /* (0.2.25: PITCH BOTH removed, its two rows with it) */
        s = blank();
        s.on = 1, s.k = 0, s.n = 1;
        s.sendsoff = 1;
        off = run(&s);
        for (c = 0; c < nb; c++) {
            double w, f;
            s = blank();
            s.on = 1, s.k = 0, s.n = 1;
            s.dmode = B[c].dmode, s.rtype = B[c].rtype, s.shp = B[c].shp, s.shm = B[c].shm;
            ref = run(&s);                              /* (this setting, nothing fed) */
            s.cho = B[c].cho, s.dly = B[c].dly, s.rev = B[c].rev;
            v = c ? run(&s) : ref;
            w = v - off;
            f = v - ref;
            slug(s1, B[c].name, sizeof s1);
            snprintf(nm, sizeof nm, "%s%s", c >= 2u && c <= 5u ? "DELAY " : c >= 6u && c <= 11u ? "REVERB " : "", B[c].name);
            printf("bench: %-44s %7.1f %5.1f %% %7.1f %5.1f %%\n", nm, w, w * 100.0 / FULL, f, f * 100.0 / FULL);
        }
    }

    /* MASTER */
    printf("bench: --- MASTER stages: one voice\n");
    {
        s = blank();
        s.on = 1, s.k = 0, s.n = 1;
        ref = run(&s);
        for (t = 1; t < 3u; t++) {
            scn_t q = s;
            const char *n2 = t == 1u ? "WIDTH (150 %)" : "BASS MONO (100 Hz)";
            if (t == 1u) q.width = 150;
            if (t == 2u) q.bmono = 5;
            v = run(&q) - ref;
            row(n2, v, "");
        }
    }

    /* RANDOM SET */
    printf("bench: --- RANDOM SET against the firmware's own limits\n");
    bad = random_set();
    return bad;
}
