/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY NOTES budget, the checks that need no cost table (firmware/src/budget.c; host_tests.sh "budget"). One part. The cost model against the bench rows and the unit's measurements is
 * tests/lrry_budget_test.c; the checks of the old two-part model are gone.
 *   (d) STEAL    12 note-ons on a part whose budget is 4 (and 1): at most that many voices at any block, and the largest sample step at a steal within 1.5 x the calm before it
 *                (the limit of regress.c's steal-fade check); a budget that drops while 8 notes are held: the next note-on fades the voices above it out in one block
 *   (e) PURE     the same settings give the same numbers in any order of calls, after any history (a setting switched on and off again); 2000 random settings
 */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#define _FORTIFY_SOURCE 0
#define HOST_IRQ_HOOK 1
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "memfast.h"
void *memset(void *d, int c, size_t n) { return mf_memset(d, c, (unsigned)n); }
void *memcpy(void *d, const void *s, size_t n) { return mf_memcpy(d, s, (unsigned)n); }
static void fm1_irq_off(void);
static void fm1_irq_on(void);
#include "ui_test.c"
static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { const uint8_t *s = src; uint32_t i; for (i = 0; i < n; i++) nor[off + i] &= s[i]; return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int fails;
static void bchk(const char *what, int ok)
{
    printf("budget: %-4s %s\n", ok ? "ok" : "FAIL", what);
    fails += !ok;
}

static void power(void)
{
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    flash_ok = 1;
    frame();
}
static void xfade_sine(track_t *t)              /* plain sines: OSC 1 alone, SINE, no sub, noise or ring, the filter open, no sends (as regress.c) */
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
    t->p[P_FREEB] = 0;                          /* (2026-11-26: no RESONANCE, so "the filter open" stays a filter that does not run: lrry_param.c fa_always runs a resonant filter A at the open end) */
}
static uint32_t rnd_state = 0x2545F491u;
static uint32_t rnd(void) { rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5; return rnd_state; }
/* a neutral part: the voice only (filter bypassed, nothing else on) */
static void neutral(track_t *t)
{
    memset(t->p, 0, sizeof t->p);
    t->p[P_FREEA] = (int16_t)UF_STEPS;
    t->p[P_FREED] = 1;
}
static void clean_globals(void)
{
    mods_off = 0;
    wd_sel = 100;
    bm_sel = 0;
    song.g[G_DMODE] = DMD_DIGITAL;
    song.g[G_RTYPE] = 2;
    song.g[G_SHPITCH] = SHP_UP;
    song.g[G_SHMOD] = 0;
    neutral(&trk);
    mph.nid = 0;
}
static void s_f24(track_t *t) { t->p[P_FREEA] = 52; t->p[P_FREEB] = 20; t->p[P_FREEC] = 0; t->p[P_FREED] = 2; }
static void s_mx(track_t *t) { t->p[P_M1SRC] = MS_LFO; t->p[P_M1DST] = MD_CUT; t->p[P_M1AMT] = 30; }
static void s_twin(track_t *t) { t->p[P_TWTYPE] = TT_COMB; t->p[P_DRV2] = 64; XV(t, X_ROUTE) = 3; XV(t, X_LFO1) = 20; }
static void g_rand(void) { song.g[G_DMODE] = DMD_PING; }   /* (2026-12-02: RANDOM is gone: the dearest delay left) */
static void g_shim(void) { song.g[G_RTYPE] = 5; }           /* (2026-12-02: SHIM is gone: the dearest reverb left, PLATE) */

/* ---- steal ---- */
static uint32_t held_voices(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active != 0;
    return n;
}
/* the part a plain sine pad (regress.c's steal-fade rig), one new note every 0.15 s up to 12 notes, none released; the budget of the part as bnotes holds it */
static void steal_run(const char *label, uint32_t want)
{
    const uint32_t frames = 3u * FS, gap = (uint32_t)(0.15 * FS) / CTL * CTL;
    int32_t *L = calloc(frames + CTL, sizeof *L);
    uint32_t f, i, k, nn = 0, vmax = 0, kills0 = voice_kills, take[16], nt = 0, bad = 0, steals = 0;
    double worst = 0;
    int32_t o[2 * CTL], wat = 0, wcalm = 0;
    power();
    host_tracks_init();                                             /* (regress.c's rig: the defaults, no sends, a plain sine) */
    xfade_sine(&trk);
    mods_off = 0;
    bnotes = (uint8_t)want;
    for (f = 0; f < frames; f += CTL) {
        if (f % gap == 0 && nn < 12u) {
            if (nn >= want && f >= FS / 2u && nt < NELEM(take))
                take[nt++] = f;
            trk_note_on(&trk, 48u + 3u * nn, 100);
            nn++;
        }
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            L[f + i] = o[2 * i];
        k = held_voices(&trk);
        vmax = k > vmax ? k : vmax;
    }
    for (k = 0; k < nt; k++) {
        int32_t calm = 1, a = 0;
        for (i = take[k] - FS / 4u; i < take[k] - 2u * CTL; i++)
            calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
        for (i = take[k]; i < take[k] + 2u * CTL; i++)
            a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
        if ((double)a / calm > worst) {
            worst = (double)a / calm;
            wat = a;
            wcalm = calm;
        }
        bad += a * 2 > calm * 3;
    }
    steals = nt;
    {
        char b[200];
        snprintf(b, sizeof b, "steal (%s): 12 note-ons on a part with %u notes: at most %u voices at any block, %u steals (%u fast kills), largest step at a steal %d vs %d before it (%.2f x, limit 1.50 x)",
                 label, want, vmax, steals, voice_kills - kills0, wat, wcalm, worst);
        bchk(b, vmax <= want && steals >= 4u && !bad);
    }
    free(L);
    bnotes = 0;
}
/* a part holds 8 notes, then its number drops to 3 (an item switched on): its next note-on fades the voices above 3 out in one block, and no more than 3 sound after */
static void trim_run(void)
{
    const uint32_t frames = 2u * FS;
    int32_t *L = calloc(frames + CTL, sizeof *L), o[2 * CTL], calm = 1, a = 0;
    uint32_t f, i, at = 0, k0, after = 99u, held0 = 0, kills = 0, sounding_after = 0, kept = 0;
    power();
    host_tracks_init();
    xfade_sine(&trk);
    bnotes = 0;
    for (f = 0; f < frames; f += CTL) {
        if (f == 0)
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk, 48u + 4u * i, 100);
        if (f == (uint32_t)(0.8 * FS) / CTL * CTL) {
            held0 = held_voices(&trk);
            bnotes = 3;                                          /* the budget drops: nothing is cut yet */
        }
        if (f == (uint32_t)(1.0 * FS) / CTL * CTL) {
            at = f;
            k0 = voice_kills;
            trk_note_on(&trk, 90, 100);
            kept = trk.v[0].active;
            kills = voice_kills - k0;
        }
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            L[f + i] = o[2 * i];
        if (at && f == at + 8u * CTL) {
            after = 0;
            for (i = 0; i < NVOICE; i++)
                after += trk.v[i].active && trk.v[i].stage != 4u;
            sounding_after = after;
        }
    }
    for (i = at - FS / 4u; i < at - 2u * CTL; i++)
        calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
    for (i = at; i < at + 3u * CTL; i++)
        a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
    {
        char b[200];
        snprintf(b, sizeof b, "trim: 8 notes held, the number drops to 3, the next note-on fades %u voices out (%u held before it, %u sound 8 blocks later), largest step %d vs %d before (%.2f x, limit 1.50 x)",
                 kills, held0, sounding_after, a, calm, (double)a / calm);
        bchk(b, held0 == 8u && kills == 5u && sounding_after <= 3u && a * 2 <= calm * 3 && kept);
    }
    free(L);
    bnotes = 0;
}
static void t_steal(void)
{
    steal_run("budget 4 given", 4u);
    steal_run("budget 1 given", 1u);
    trim_run();
}

/* ---- pure ---- */
static void t_pure(void)
{
    uint32_t p, bad = 0, it;
    for (it = 0; it < 2000u; it++) {                             /* random settings: asked in four orders */
        uint32_t x[4], y[4];
        clean_globals();
        p = 0;
        neutral(&trk);
        if (rnd() % 4u == 0) trk.p[P_MUTE] = 1;
        if (rnd() % 2u) s_f24(&trk);
        if (rnd() % 2u) s_mx(&trk);
        if (rnd() % 2u) s_twin(&trk);
        if (rnd() % 3u == 0) g_rand();
        if (rnd() % 3u == 0) g_shim();
        x[0] = part_notes();
        y[0] = part_notes();
        x[1] = part_notes_shown();
        y[1] = part_notes_reason();
        bad += x[0] != y[0] || x[1] != x[0] || part_notes_reason() != y[1];
    }
    bchk("pure: 2000 random settings, asked in several orders, the same", !bad);
    {   /* the history: settings switched on and off again, and budget_poll */
        int16_t keep[sizeof trk.p / sizeof(int16_t)];
        int16_t g0[G_COUNT];
        uint32_t a0, r0;
        clean_globals();
        a0 = part_notes(), r0 = part_notes_reason();
        memcpy(keep, trk.p, sizeof keep);
        memcpy(g0, song.g, sizeof g0);
        s_f24(&trk), s_twin(&trk), g_rand(), g_shim();
        (void)part_notes();
        memcpy(trk.p, keep, sizeof keep);
        memcpy(song.g, g0, sizeof g0);
        bad = part_notes() != a0 || part_notes_reason() != r0;
        budget_poll();
        bad += bnotes != a0;
        budget_poll();
        bad += bnotes != a0;
        bnotes = 0;
        bchk("pure: after a setting is switched on and off again, and in budget_poll, the same number and reason", !bad);
    }
    {   /* sanity of the numbers */
        clean_globals();
        trk.p[P_MUTE] = 1;
        bchk("sanity: the part muted: nothing is limited", part_notes() == NVOICE);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("budget: NOTES budget: limit %u %% of the time budget, margin %u %%, NOTES_MAX %u, voice pool %u\n", BUDGET_LIMIT, BUDGET_MARGIN, NOTES_MAX, (unsigned)NVOICE);
    t_steal();
    t_pure();
    printf("budget: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
