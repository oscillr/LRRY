/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 2026-12-02: the effects are STEREO in and out (owner: "The whole unit has to be fucking stereo"; design studies/stereo-effects-plan_2026-12-02.md).
 *   build/host/stereofx_test   (LRRY/host_tests.sh "stereofx")
 * Each effect alone at MIX 127 (its wet only: the dry gain is 0 there) in the real send stage (fx.c mix_sends): CHORUS, DELAY DIGITAL and PING-PONG, REVERB ROOM,
 * HALL and PLATE. Into it a 50 ms noise burst on the LEFT only, then on the RIGHT only, then on both (the centre). Measured on the output: the energy of the
 * left and the right in the first window (CHORUS: the burst; DELAY: the first repeat, dl .. dl + 60 ms; REVERB: the first 80 ms) and over 2 s, as "L - R" in dB
 * (positive: more on the left). The table is the measurement (no pass mark of its own); the test FAILS only where the stereo is missing: a sound on one side
 * must come back louder on that side in the first window (the place of a sound is kept), and the centre must come back with both sides alike (within 1 dB)
 * for the effects whose two sides are built alike (CHORUS, DELAY, HALL, PLATE; ROOM's two sides are different combs). */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define NB ((uint32_t)(2.2 * FS / CTL))
static int fails;
static double db(double x) { return 10 * log10(x + 1e-9); }
typedef struct { const char *name; int cho, dly, rev, dmode, rtype; } cfg_t;
/* side 0 left, 1 right, 2 both; the early window's samples [w0, w1); returns L - R dB (early) and over the whole run (*whole) */
static double run(const cfg_t *c, int side, uint32_t w0, uint32_t w1, double *whole, double *lvl)
{
    uint32_t b, i, rng = 99, n = 0;
    double el = 0, er = 0, al = 0, ar = 0;
    host_tracks_init();
    memset(dly_buf, 0, sizeof dly_buf);                 /* (every run from silent lines: nothing of the run before) */
    snd_lines_clear();
    fx.dly_w = fx.cho_w = 0;
    song.g[G_DMODE] = (int16_t)c->dmode;
    song.g[G_DTIME] = 1;                                /* 1/8: 0.25 s at TEMPO 120 */
    song.g[G_DFDBK] = 60;
    song.g[G_DMDEP] = 0;
    song.g[G_PINGSPREAD] = 100;
    song.g[G_RTYPE] = (int16_t)c->rtype;
    song.g[G_RSIZE] = 90;
    song.g[G_RDAMP] = 60;
    song.g[G_RLOCUT] = 0;
    snd_st = SND_ON;
    byp_sh = 0;
    ch_on = 1;
    ch_fresh = 1;
    ch_v[0] = (int16_t)c->cho, ch_v[1] = (int16_t)c->dly, ch_v[2] = (int16_t)c->rev;
    for (b = 0; b < NB; b++) {
        for (i = 0; i < CTL; i++, n++) {
            int32_t x = 0;
            rng = rng * 1664525u + 1013904223u;
            if (n < FS / 20u)
                x = (int32_t)rng >> 19;                 /* (+-4096: a 50 ms burst) */
            mix_l[i] = side != 1 ? x : 0;
            mix_r[i] = side != 0 ? x : 0;
        }
        mix_sends(CTL);
        for (i = 0; i < CTL; i++) {
            uint32_t s = b * CTL + i;
            double l = (double)(mix_l[i] + wet[i]), r = (double)(mix_r[i] + wet[i]);
            if (s >= w0 && s < w1)
                el += l * l, er += r * r;
            al += l * l, ar += r * r;
        }
    }
    *whole = db(al) - db(ar);
    *lvl = db((al + ar) / 2 / (NB * CTL)) - db(32767.0 * 32767.0);
    return db(el) - db(er);
}
int main(void)
{
    static const cfg_t C[] = {
        {"CHORUS", 127, 0, 0, 0, 2},
        {"DELAY DIGITAL", 0, 127, 0, 0, 2},
        {"DELAY PING-PONG", 0, 127, 0, 1, 2},
        {"REVERB ROOM", 0, 0, 127, 0, 0},
        {"REVERB HALL", 0, 0, 127, 0, 2},
        {"REVERB PLATE", 0, 0, 127, 0, 5},
    };
    static const char *const SIDE[3] = {"LEFT ", "RIGHT", "BOTH "};
    uint32_t k, dl = FS * 60u / 120u / 2u;
    printf("stereofx: each effect alone at MIX 127, a 50 ms noise burst; L - R in dB (positive: more on the left), early window and 2 s\n");
    printf("  %-16s %-5s %8s %8s %8s\n", "EFFECT", "IN", "EARLY", "WHOLE", "LEVEL");
    for (k = 0; k < sizeof C / sizeof C[0]; k++) {
        uint32_t w0 = k == 0 ? 0u : k <= 2 ? dl : 0u, w1 = k == 0 ? FS / 20u : k <= 2 ? dl + FS * 60u / 1000u : FS * 80u / 1000u;
        double e[3], wh[3], lv[3];
        int s;
        for (s = 0; s < 3; s++) {
            e[s] = run(&C[k], s, w0, w1, &wh[s], &lv[s]);
            printf("  %-16s %s %+8.1f %+8.1f %7.1f dB\n", C[k].name, SIDE[s], e[s], wh[s], lv[s]);
        }
        if (!(e[0] > 3.0)) { printf("FAIL: %s: a sound on the left does not come back on the left\n", C[k].name); fails++; }
        if (!(e[1] < -3.0)) { printf("FAIL: %s: a sound on the right does not come back on the right\n", C[k].name); fails++; }
        if (k != 3 && fabs(wh[2]) > 1.0) { printf("FAIL: %s: a sound in the centre does not come back centred (%+.1f dB)\n", C[k].name, wh[2]); fails++; }
    }
    printf("stereofx: %s\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
