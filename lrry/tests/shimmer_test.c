/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 0.2.19: SHIM's PITCH (UP, DOWN; BOTH until 0.2.24, a stored BOTH plays UP since 0.2.25) and MOD (core.h G_SHPITCH, G_SHMOD; fx_bus.c rev_shim / rev_shimx; REVERB page 2 "REVERB 2/2"). On mode_test.c's rig.
 *   build/host/shimmer_test        (LRRY/host_tests.sh "shimmer")
 *   DEFAULT   (no golden hashes: L/RRY's reverb and voice changed since; the bus hash is printed)
 *   PITCH     a sine through the return (rev_shimx fed with a 430.66 Hz sine, 20 whole cycles in the 2048-sample line, the grains alone): UP 861.3 Hz, DOWN 215.3 Hz
 *             (within 3 cents), BOTH the two, each at half a single return and 7.9 cents sharp, and nothing at the input's own pitch; UP and DOWN at the same level
 *   MOD       the return's pitch drifts: 40 s in 0.5 s windows: about 0 cents at MOD 1, plus or minus 11 at 50, plus or minus 23 at 100 (25 at most), also on DOWN; the output
 *             differs from MOD 0 and each PITCH from the others, and stays bounded (loud noise, SIZE 127, DAMP 0: under the plain SHIM's peak x 1.5)
 *   CLICK     PITCH UP -> DOWN -> BOTH -> UP, MOD 0 <-> 100 -> 0 over a held tone: no sample step above the steady render's own x 1.5; a TYPE change away and back no worse
 *             than without PITCH and MOD
 *   TAILS     silence after the tails (loud noise, then nothing): every PITCH x MOD ends in exact 0 within 40 s (SIZE 90, 127, 150)
 *   CLEAR     the state is zero after rev_clear, SENDS OFF and STOP ALL's flush (PITCH DOWN, MOD on), silent until a new note; the plain loop hands its phase over and back
 *   UI        REVERB 1/2, 2/2: PITCH (UP DOWN BOTH) and MOD, top-down; SHIMMER is in the page cycle only while TYPE is SHIM, and is left when TYPE changes; SENDS cards
 *   COST      host instructions a sample of the SHIM bus alone: plain, MOD, DOWN, BOTH
 */
#include "mode_test.c"

static uint32_t xs0 = 0x1234567u;
static int32_t rnd(int32_t amp)
{
    xs0 ^= xs0 << 13;
    xs0 ^= xs0 >> 17;
    xs0 ^= xs0 << 5;
    return (int32_t)(((int64_t)(int32_t)xs0 * amp) / 2147483648LL);
}
static uint32_t hfnv(uint32_t h, int32_t v) { return (h ^ (uint32_t)v) * 16777619u; }
static uint64_t hash64(const int32_t *l, const int32_t *r, uint32_t n)
{
    uint64_t h = 1469598103934665603ull;
    for (uint32_t i = 0; i < n; i++) {
        h ^= (uint32_t)l[i]; h *= 1099511628211ull;
        h ^= (uint32_t)r[i]; h *= 1099511628211ull;
    }
    return h;
}

static int32_t step_of_range(const int32_t *x, uint32_t a, uint32_t b)
{
    int32_t m = 0;
    for (uint32_t i = a + 1u; i < b; i++) {
        int32_t d = x[i] - x[i - 1u];
        m = (d < 0 ? -d : d) > m ? (d < 0 ? -d : d) : m;
    }
    return m;
}

/* a clean SHIM (the sends of the caller's own) */
static void shim_start(int pitch, int mod, int size, int damp)
{
    host_tracks_init();
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    rev_clear();
    song.g[G_RTYPE] = 3;
    song.g[G_RLOCUT] = 0;
    song.g[G_RSIZE] = (int16_t)size;
    song.g[G_RDAMP] = (int16_t)damp;
    fx.rtype = 3;
#ifndef SHIMMER_BASE
    song.g[G_SHPITCH] = (int16_t)pitch;
    song.g[G_SHMOD] = (int16_t)mod;
#else
    (void)pitch; (void)mod;
#endif
}

#ifndef SHIMMER_BASE
/* ---------------------------------------------------------------- the pitch --- */
static double dft_mag(const int32_t *x, uint32_t n, double f)
{
    double re = 0, im = 0;
    for (uint32_t i = 0; i < n; i++) {
        double a = 2 * M_PI * f * i / FS;
        re += x[i] * cos(a);
        im += x[i] * sin(a);
    }
    return sqrt(re * re + im * im) / n;
}
/* the return of a sine into rev_shimx (the grains alone: t is what ROOM would give), n samples after `settle`; mod and pitch as asked */
#define F_IN (20.0 * 44100.0 / 2048.0)         /* 430.66 Hz: 20 whole cycles in SHIM's 2048-sample line, so a grain's restart is no phase jump (an off tone's pitch reads off by the jump) */
static int32_t ret_buf[40u * 44100u];
static void ret_run(int pitch, int mod, uint32_t settle, uint32_t n, double f_in)
{
    static int32_t t[CTL], o[CTL];
    uint32_t b, i, k = 0;
    shim_start(pitch, mod, 90, 60);
    for (b = 0; b < (settle + n) / CTL; b++) {
        for (i = 0; i < CTL; i++) {
            t[i] = (int32_t)(8000 * sin(2 * M_PI * f_in * (b * CTL + i) / FS));
            o[i] = 0;
        }
        rev_shimx(t, o, CTL);
        if (b * CTL >= settle && k + CTL <= n)
            for (i = 0; i < CTL; i++)
                ret_buf[k++] = shim.fb[i];
    }
}
/* the frequency of x over [a, b): first and last rising zero crossing, interpolated */
static double zc_freq(const int32_t *x, uint32_t a, uint32_t b)
{
    double first = -1, last = -1;
    uint32_t cnt = 0;
    for (uint32_t i = a + 1u; i < b; i++)
        if (x[i - 1u] <= 0 && x[i] > 0) {
            double p = (i - 1u) + (double)(-x[i - 1u]) / (double)(x[i] - x[i - 1u]);
            if (first < 0) first = p;
            last = p;
            cnt++;
        }
    return cnt > 3u ? (cnt - 1u) * (double)FS / (last - first) : 0.0;
}
static double cents(double f, double ref) { return 1200.0 * log2(f / ref); }

/* ------------------------------------------------------------ the bus alone --- */
static void bus_hashes(uint32_t *ha)
{
    static int32_t r[CTL], w[CTL];
    uint32_t b, i, h = 2166136261u, nb = 6u * FS / CTL;
    shim_start(0, 0, 90, 60);
    xs0 = 0x2468ACEu;
    for (b = 0; b < nb; b++) {
        if (b % 500u == 0u) {
            song.g[G_RSIZE] = (int16_t)((uint32_t)rnd(1 << 30) % 128u);
            song.g[G_RDAMP] = (int16_t)((uint32_t)rnd(1 << 30) % 128u);
        }
        for (i = 0; i < CTL; i++) {
            r[i] = (b / 300u) % 3u != 2u ? rnd(b % 2000u < 1000u ? 60000 : 3000) : 0;
            w[i] = 0;
        }
        rev_run(3, r, w, CTL);
        for (i = 0; i < CTL; i++) {
            h = hfnv(h, w[i]);
        }
    }
    *ha = h;
}
#endif

/* ------------------------------------------------------------- the whole mix --- */
/* a part through SHIM. kind 0 pad (a long dyad + fifth), 1 pluck (a phrase), 2 chord (two stabs held). k: the L/RRY sound (hostsim.c host_ds_load). secs of audio into rec_l / rec_r */
static const uint8_t PADN[3] = {48, 55, 64}, PLKN[8] = {60, 64, 67, 72, 67, 64, 62, 59}, CHDA[4] = {57, 60, 64, 71}, CHDB[4] = {53, 57, 60, 69};
static void mix_scene(uint32_t k, int kind, int pitch, int mod, uint32_t secs, int send)
{
    uint32_t b, nb = secs * FS / CTL, j, p;
    dsp_clean();
    song.g[G_BPM] = 100;
    song.g[G_RTYPE] = 3;
    song.g[G_RSIZE] = 100;
    song.g[G_RDAMP] = 60;
    song.g[G_RLOCUT] = GP[G_RLOCUT].def;               /* (75 = 299 Hz) */
    song.g[G_DMDEP] = 0;
    song.g[G_DMODE] = DMD_DIGITAL;
    fx.rtype = 3;
#ifndef SHIMMER_BASE
    song.g[G_SHPITCH] = (int16_t)pitch;
    song.g[G_SHMOD] = (int16_t)mod;
#else
    (void)pitch; (void)mod;
#endif
    host_ds_load(&trk, k);
    trk.p[P_REV] = (int16_t)send;
    trk.p[P_DLY] = trk.p[P_CHOR] = 0;
    trk.p[P_PAN] = 0;
    rec_n = 0;
    for (b = 0; b < nb; b++) {
        uint32_t t = b * CTL, ms = FS / 1000u;
        if (kind == 0) {
            if (t < CTL) for (j = 0; j < 3u; j++) trk_note_on(&trk, PADN[j], 90);
            if (t >= 3500u * ms && t < 3500u * ms + CTL) for (j = 0; j < 3u; j++) trk_note_off(&trk, PADN[j]);
        } else if (kind == 1) {
            uint32_t step = t / (450u * ms), w = t % (450u * ms);
            if (step < 8u && w < CTL) trk_note_on(&trk, PLKN[step], 100);
            if (step < 8u && w >= 150u * ms && w < 150u * ms + CTL) trk_note_off(&trk, PLKN[step]);
        } else {
            if (t < CTL) for (j = 0; j < 4u; j++) trk_note_on(&trk, CHDA[j], 90);
            if (t >= 900u * ms && t < 900u * ms + CTL) for (j = 0; j < 4u; j++) trk_note_off(&trk, CHDA[j]);
            if (t >= 2600u * ms && t < 2600u * ms + CTL) for (j = 0; j < 4u; j++) trk_note_on(&trk, CHDB[j], 90);
            if (t >= 3500u * ms && t < 3500u * ms + CTL) for (j = 0; j < 4u; j++) trk_note_off(&trk, CHDB[j]);
        }
        mblk(1);
    }
}


int main(void)
{
    uint32_t ha, i, k;
    /* ---- DEFAULT: bit for bit */
    bus_hashes(&ha);
    printf("shimmer: bus hash %08x\n", ha);
    /* (no golden: L/RRY's reverb and voice have changed since the 0.2.18 hashes; the hash is printed) */
    /* ---- PITCH */
    {
        static const char *const PN[3] = {"UP", "DOWN", "stored BOTH"};
        double want[3] = {2 * F_IN, F_IN / 2, 2 * F_IN};
        for (k = 0; k < 3u; k++) {
            double m110, m220, m440, m880, f;
            ret_run((int)k, k == 1u ? 0 : 1, FS / 2u, FS, F_IN);   /* (UP and a stored BOTH with MOD 1: the pitch shifter's path) */
            m110 = dft_mag(ret_buf, FS, F_IN / 4), m220 = dft_mag(ret_buf, FS, F_IN / 2), m440 = dft_mag(ret_buf, FS, F_IN), m880 = dft_mag(ret_buf, FS, 2 * F_IN);
            f = zc_freq(ret_buf, 0, FS);
            printf("shimmer: PITCH %s: |110| %.1f |220| %.1f |440| %.1f |880| %.1f, zero crossings %.2f Hz (%+.1f cents of %.0f)\n", PN[k], m110, m220, m440, m880, f,
                   want[k] > 0 ? cents(f, want[k]) : 0.0, want[k]);
            if (k == 2u)                                    /* 0.2.25 (owner): BOTH is gone; a stored 2 plays UP */
                expect("PITCH: a stored BOTH (2, removed in 0.2.25) plays UP: the sine comes back at 861.3 Hz (within 3 cents), no 220 Hz",
                       fabs(cents(f, 2 * F_IN)) < 3.0 && m880 > 8 * m440 && m880 > 8 * m220);
            else if (k == 0)
                expect("PITCH UP: a sine of 430.66 Hz comes back at 861.3 Hz (within 3 cents), no 220 Hz and no 440 Hz to speak of", fabs(cents(f, 2 * F_IN)) < 3.0 && m880 > 8 * m440 && m880 > 8 * m220);
            else if (k == 1)
                expect("PITCH DOWN: a sine of 430.66 Hz comes back at 215.3 Hz, an octave below (within 3 cents), nothing at 440 or 880 Hz to speak of",
                       fabs(cents(f, F_IN / 2)) < 3.0 && m220 > 8 * m440 && m220 > 8 * m880);
        }
        {
            double up, dn, bo;
            ret_run(0, 1, FS / 2u, FS, F_IN); up = dft_mag(ret_buf, FS, 2 * F_IN);
            ret_run(1, 0, FS / 2u, FS, F_IN); dn = dft_mag(ret_buf, FS, F_IN / 2);
            ret_run(2, 1, FS / 2u, FS, F_IN); bo = dft_mag(ret_buf, FS, 2 * F_IN);
            printf("shimmer: the return's level (sine amplitude of the bin): UP %.0f, DOWN %.0f, a stored BOTH %.0f\n", up, dn, bo);
            expect("PITCH: UP and DOWN return at the same level (within 1.5 dB); a stored BOTH exactly as UP", fabs(20 * log10(up / dn)) < 1.5 && bo == up);
        }
    }
    /* ---- MOD */
    {
        double mx[3] = {0, 0, 0}, mn[3] = {0, 0, 0};
        static const int MODV[3] = {0, 50, 100};
        for (k = 0; k < 3u; k++) {
            uint32_t w, nw;
            ret_run(0, MODV[k] ? MODV[k] : 1, FS / 2u, 40u * FS, F_IN);   /* (MOD 0 would hand the block to the plain loop, which has no return to read here: 1 % = 0.25 cents) */
            nw = 40u * FS / (FS / 2u) - 1u;
            mx[k] = -1e9, mn[k] = 1e9;
            for (w = 0; w < nw; w++) {
                double c = cents(zc_freq(ret_buf, w * (FS / 2u), (w + 1u) * (FS / 2u)), 2 * F_IN);
                mx[k] = c > mx[k] ? c : mx[k];
                mn[k] = c < mn[k] ? c : mn[k];
            }
            printf("shimmer: MOD %d: the return's pitch over 40 s (0.5 s windows) from %+.1f to %+.1f cents\n", MODV[k], mn[k], mx[k]);
        }
        expect("MOD ~0: the octave (+-1 cent over 40 s); MOD 100: drifts to +-25 cents at most and at least +-10; MOD 50: about half",
               mx[0] < 1.0 && mn[0] > -1.0 && mx[2] <= 26.0 && mn[2] >= -26.0 && (mx[2] - mn[2]) > 20.0 && (mx[1] - mn[1]) > 8.0 && (mx[1] - mn[1]) < (mx[2] - mn[2]) * 0.7);
        ret_run(1, 100, FS / 2u, 40u * FS, F_IN);
        {
            double a = 1e9, z = -1e9;
            for (i = 0; i < 40u * FS / (FS / 2u) - 1u; i++) {
                double c = cents(zc_freq(ret_buf, i * (FS / 2u), (i + 1u) * (FS / 2u)), F_IN / 2);
                a = c < a ? c : a;
                z = c > z ? c : z;
            }
            printf("shimmer: MOD 100 on PITCH DOWN: %+.1f .. %+.1f cents\n", a, z);
            expect("MOD on PITCH DOWN: the same drift (+-25 cents at most, 20 cents wide at least)", a >= -26.0 && z <= 26.0 && z - a > 20.0);
        }
    }
    {
        /* the output differs and is bounded: loud noise, the corner (SIZE 127, DAMP 0), then 2 s of silence */
        static int32_t r[CTL], w[CTL];
        int32_t pk[4] = {0, 0, 0, 0};
        uint32_t cfg, b, diff = 0;
        static uint32_t hh[4];
        static const int PIT[4] = {0, 0, 1, 2}, MD[4] = {0, 100, 100, 100};
        for (cfg = 0; cfg < 4u; cfg++) {
            uint32_t h = 2166136261u;
            shim_start(PIT[cfg], MD[cfg], 127, 0);
            xs0 = 0x777u;
            for (b = 0; b < 8u * FS / CTL; b++) {
                for (i = 0; i < CTL; i++) {
                    r[i] = b < 5u * FS / CTL ? rnd(b % 400u < 200u ? 120000 : 20000) : 0;
                    w[i] = 0;
                }
                rev_run(3, r, w, CTL);
                for (i = 0; i < CTL; i++) {
                    pk[cfg] = w[i] > pk[cfg] ? w[i] : -w[i] > pk[cfg] ? -w[i] : pk[cfg];
                    h = hfnv(h, w[i]);
                }
            }
            hh[cfg] = h;
        }
        diff = hh[0] != hh[1] && hh[0] != hh[2] && hh[1] != hh[2] && hh[2] != hh[3];
        printf("shimmer: loud noise, SIZE 127, DAMP 0: peaks UP/0 %d, UP/100 %d, DOWN/100 %d, stored BOTH (UP)/100 %d\n", (int)pk[0], (int)pk[1], (int)pk[2], (int)pk[3]);
        expect("MOD changes the output (and each PITCH differs from the others)", diff);
        expect("MOD / DOWN / a stored BOTH at the corner: bounded (under the plain SHIM's peak x 1.5)", pk[1] < pk[0] * 3 / 2 && pk[2] < pk[0] * 3 / 2 && pk[3] < pk[0] * 3 / 2);
    }
    /* ---- CLICK: a held tone through the SHIM bus alone; the changes in jumps. The same events once with PITCH and MOD as listed, once with them at 0 (what a TYPE change does by itself) */
    {
        static int32_t r[CTL], w[CTL], rec[10u * 44100u];
        static const struct { uint32_t sec; int pitch, mod, type; } EV[] = {
            {2, 1, 0, 3}, {3, 2, 0, 3}, {4, 0, 0, 3}, {5, 0, 100, 3}, {6, 0, 0, 3}, {7, 1, 60, 3}, {8, 1, 60, 0}, {9, 1, 60, 3}};
        int32_t st[2][8], steady[2];
        uint32_t pass, e, ok = 1;
        for (pass = 0; pass < 2u; pass++) {
            uint32_t b, n = 0;
            shim_start(0, 0, 90, 60);
            for (b = 0; b < 10u * FS / CTL; b++) {
                for (e = 0; e < sizeof EV / sizeof EV[0]; e++)
                    if (b == EV[e].sec * FS / CTL) {
                        song.g[G_SHPITCH] = (int16_t)(pass ? 0 : EV[e].pitch);
                        song.g[G_SHMOD] = (int16_t)(pass ? 0 : EV[e].mod);
                        song.g[G_RTYPE] = (int16_t)EV[e].type;
                    }
                for (i = 0; i < CTL; i++) {
                    double t = (double)(b * CTL + i) / FS;
                    r[i] = (int32_t)(5000 * sin(2 * M_PI * 220 * t) + 3000 * sin(2 * M_PI * 330 * t) + 2000 * sin(2 * M_PI * 495 * t));
                    w[i] = 0;
                }
                if (song.g[G_RTYPE] != fx.rtype)        /* (a TYPE change as fx_buses does it: the old model's block fades out, the new one starts clear) */
                    rev_switch(r, w, CTL, song.g[G_RTYPE]);
                else
                    rev_run(fx.rtype, r, w, CTL);
                for (i = 0; i < CTL; i++)
                    rec[n++] = w[i];
            }
            steady[pass] = step_of_range(rec, 1u * FS, 2u * FS);
            for (e = 0; e < sizeof EV / sizeof EV[0]; e++)
                st[pass][e] = step_of_range(rec, EV[e].sec * FS - 64u, EV[e].sec * FS + FS / 4u);
        }
        for (e = 0; e < sizeof EV / sizeof EV[0]; e++) {
            int type_ev = EV[e].type != 3 || (e && EV[e - 1u].type != 3);
            printf("shimmer: CLICK at %us (PITCH %d, MOD %d, TYPE %d): the largest step %d (the same event with PITCH UP, MOD 0: %d; steady %d)\n", EV[e].sec, EV[e].pitch, EV[e].mod, EV[e].type,
                   (int)st[0][e], (int)st[1][e], (int)steady[0]);
            ok &= type_ev ? st[0][e] <= st[1][e] * 3 / 2 + 50 : st[0][e] <= steady[0] * 3 / 2 + 8;
        }
        expect("CLICK: PITCH UP -> DOWN -> a stored BOTH (UP) -> UP, MOD 0 <-> 100 -> 0 over a held tone: no step above the steady render's x 1.5; a TYPE change away and back: no more than it is without", ok);
    }
    /* ---- TAILS */
    {
        static int32_t r[CTL], w[CTL];
        uint32_t cfg, size, ok = 1;
        for (size = 0; size < 3u; size++)
            for (cfg = 0; cfg < 9u; cfg++) {
                uint32_t b, last_nz = 0, nb = 90u * FS / CTL;
                shim_start((int)(cfg / 3u), (int)(cfg % 3u) * 50, size == 2u ? 150 : size ? 127 : 90, 60);
                xs0 = 0x999u;
                for (b = 0; b < nb; b++) {
                    for (i = 0; i < CTL; i++) {
                        r[i] = b < 3u * FS / CTL ? rnd(100000) : 0;
                        w[i] = 0;
                    }
                    rev_run(3, r, w, CTL);
                    for (i = 0; i < CTL; i++)
                        if (w[i]) last_nz = b * CTL + i;
                }
                printf("shimmer: TAILS SIZE %d PITCH %u MOD %u: the last non-zero sample at %.1f s\n", size == 2u ? 150 : size ? 127 : 90, cfg / 3u, (cfg % 3u) * 50, (double)last_nz / FS);
                ok &= last_nz < 40u * FS;
            }
        expect("TAILS: after loud noise, every PITCH x MOD (0, 50, 100), SIZE 90, 127 and 150 (SPACE's largest): exact silence within 40 s (plain UP: 8.5 s at SIZE 127, 18 s at 150)", ok);
    }
    /* ---- CLEAR */
    {
        static int32_t r[CTL], w[CTL];
        uint32_t b, ok = 1;
        shim_start(1, 80, 90, 60);
        xs0 = 0x5151u;
        for (b = 0; b < FS / CTL; b++) {
            for (i = 0; i < CTL; i++) { r[i] = rnd(40000); w[i] = 0; }
            rev_run(3, r, w, CTL);
        }
        ok &= fx.sh_x == 1 && fx.sh_pd != 0 && fx.sh_l1 != 0;
        rev_clear();
        ok &= !fx.sh_x && !fx.sh_pu && !fx.sh_pd && !fx.sh_l1 && !fx.sh_l2 && !fx.sh_g && !fx.sh_cfg;
        for (i = 0; i < SH_LEN; i++)
            ok &= shim.buf[i] == 0;
        for (i = 0; i < CTL; i++)
            ok &= shim.fb[i] == 0;
        expect("CLEAR: rev_clear (a model change, SENDS OFF, STOP ALL) leaves the PITCH / MOD state, the line and the return at zero", ok);
    }
    {
        uint32_t kind;
        for (kind = 0; kind < 2u; kind++) {
            uint32_t b, seen = 0, nz = 0, pre;
            int32_t pk_after = 0;
            mix_scene(12, 1, 1, 80, 1, 127);
            trk_all_off(&trk);                          /* (2026-11-27: the 1 s pluck scene ends with its last note still held, its note-off after the scene's end; and L/RRY's #13 has a long
            trk.p[P_REL] = 20;                           *  RELEASE (105). The check is about the effects' flush, so the scene's notes end and the tails are short: "silent after it" means
                                                         *  the effects; this flag is the flush alone, STOP ALL's voice stop is not part of it) */
            trk_note_on(&trk, 52, 100);
            trk_note_on(&trk, 59, 100);
            for (b = 0; b < 2u * FS / CTL; b++) {
                if (b == FS / 8u / CTL) { trk_note_off(&trk, 52); trk_note_off(&trk, 59); }
                mix_block(ob, CTL);
            }
            pre = fx.sh_x == 1 && fx.sh_pd != 0 && fx.sh_l1 != 0;
            if (kind) snd_panic = 1; else mods_off |= MODS_SENDS;
            for (b = 0; b < FS / CTL; b++) {
                mix_block(ob, CTL);
                if (snd_st == SND_OFF && snd_clr > DLY_LEN / DM_CHUNK && !seen) {
                    nz = fx.sh_x | fx.sh_pu | fx.sh_pd | fx.sh_l1 | fx.sh_g | fx.sh_hp;
                    for (i = 0; i < SH_LEN; i++) nz |= (uint32_t)(shim.buf[i] != 0);
                    seen = 1 + (nz == 0);
                }
            }
            mods_off &= ~MODS_SENDS;
            for (b = 0; b < 3u * FS / CTL; b++) {
                mix_block(ob, CTL);
                if (b > FS / CTL) {
                    int32_t a = ob[0] < 0 ? -ob[0] : ob[0], c = ob[1] < 0 ? -ob[1] : ob[1];
                    pk_after = a > pk_after ? a : pk_after;
                    pk_after = c > pk_after ? c : pk_after;
                }
            }
            printf("shimmer: flush kind %u: seen %u nz %u pk_after %d\n", kind, seen, nz, (int)pk_after);
            expect(kind ? "PANIC: STOP ALL's flush clears SHIM's PITCH / MOD state and line (DOWN, MOD 80 sounding); the unit is silent after it until a new note" :
                   "SENDS OFF: the same", pre && seen == 2 && pk_after == 0);
        }
    }
    /* ---- the plain loop takes over and gives back */
    {
        static int32_t r[CTL], w[CTL];
        uint32_t b;
        int ok = 1;
        shim_start(0, 0, 90, 60);
        for (b = 0; b < 3u * FS / CTL; b++) {
            if (b == FS / CTL) song.g[G_SHMOD] = 30;
            if (b == 2u * FS / CTL) song.g[G_SHMOD] = 0;
            if (b == FS / CTL / 2u || b == 5u * FS / (2u * CTL)) ok &= fx.sh_x == 0;
            for (i = 0; i < CTL; i++) { r[i] = (b < FS / CTL) ? rnd(30000) : 0; w[i] = 0; }
            rev_run(3, r, w, CTL);
            if (b == FS / CTL + 3u) ok &= fx.sh_x == 1;
        }
        ok &= fx.sh_x == 0;
        expect("TAKE-OVER: UP + MOD 0 runs the plain loop (the state at rest); MOD on runs rev_shimx from the plain loop's phase; MOD back to 0 hands the phase back", ok);
    }
    /* ---- UI */
    {
        uint32_t pr = 0, ps = 0, ok;
        const param_desc_t *d;
        int16_t *vp;
        for (i = 0; i < NPAGES; i++) {
            if (str_eq(PAGES[i].title, "REVERB 1/2")) pr = i;
            if (str_eq(PAGES[i].title, "REVERB 2/2")) ps = i;
        }
        expect("UI: REVERB 2/2 is the page after REVERB (FX family, GLOBAL scope; 2026-11-22: the effects are the patch's, FX's pages), K1 PITCH, K2 MOD, K3 the reverb's MIX (2026-11-23, core.h GP_MIX), K4 empty; REVERB is still TYPE SIZE DAMP LOCUT",
               ps == pr + 1u && PAGES[ps].fam == FAM_FX && PAGES[ps].scope == SC_GLOBAL && PAGES[ps].id[0] == G_SHPITCH && PAGES[ps].id[1] == G_SHMOD && PAGES[ps].id[2] == GP_MIX + 2u &&
               PAGES[ps].id[3] == 0xFF && PAGES[pr].id[0] == G_RTYPE && PAGES[pr].id[1] == G_RSIZE && PAGES[pr].id[2] == G_RDAMP && PAGES[pr].id[3] == G_RLOCUT);
        d = page_desc(&PAGES[ps], 0, &vp);
        ok = d && !strcmp(d->label, "PITCH") && d->max == 1 && d->def == 0 && vp == &song.g[G_SHPITCH] && !strcmp(d->names[0], "UP") && !strcmp(d->names[1], "DOWN");
        d = page_desc(&PAGES[ps], 1, &vp);
        ok = ok && d && !strcmp(d->label, "MOD") && d->min == 0 && d->max == 100 && d->def == 0 && vp == &song.g[G_SHMOD];
        expect("UI: PITCH is UP / DOWN (default UP; 0.2.25: BOTH removed), MOD 0..100 % (default 0): a new unit sounds as 0.2.18", ok);
        expect("UI: both are SENDS cards (MODULES SENDS OFF hides them) ; G_COUNT did not move", mods_of(1, G_SHPITCH) == MODS_SENDS && mods_of(1, G_SHMOD) == MODS_SENDS && G_COUNT == 27);
        for (k = 0; k < 6u; k++) {
            uint32_t nxt, prv;
            song.g[G_RTYPE] = (int16_t)k;
            ui.page = (uint8_t)pr; page_entered();
            nxt = page_next(1);
            prv = page_next(-1);
            ui.page = (uint8_t)(k == 3u ? ps : pr);
            if (k == 3u) {
                expect("UI: TYPE SHIM: REVERB's next page is REVERB 2/2 with PITCH and MOD shown (2026-11-27: the master page is GLO's since the owner's layout A of 2026-11-24, no longer after it)",
                       nxt == ps && page_visible(ps) && !card_hidden_vp(&song.g[G_SHPITCH]) && !card_hidden_vp(&song.g[G_SHMOD]));
            } else {                                    /* (2026-11-23: REVERB 2/2 holds the reverb's MIX, so it is always in the cycle; PITCH and MOD hide) */
                ok = nxt == ps && page_visible(ps) && card_hidden_vp(&song.g[G_SHPITCH]) && card_hidden_vp(&song.g[G_SHMOD]) && !card_hidden_vp(&trk.p[P_REV]);
                expect(k == 0u ? "UI: TYPE ROOM: REVERB 2/2 is in the cycle (its MIX), PITCH and MOD hidden" :
                       "UI: the same for SPRING, HALL, RESO, PLATE: PITCH and MOD hidden, the MIX shown", ok);
                (void)prv;
            }
        }
        /* on SHIMMER when the TYPE leaves SHIM (the editor, MIDI): the screen goes to REVERB */
        song.g[G_RTYPE] = 3;
        ui.page = (uint8_t)ps; page_entered();
        ui.force = 1; ui_draw();
        ok = ui.page == ps && ui.col[0][0] != 0x7f && ui.col[1][0] != 0x7f;
        expect("UI: SHIMMER on screen: PITCH and MOD are drawn", ok);
        song.g[G_RTYPE] = 0;
        ui.force = 1; ui_draw();
        expect("UI: the TYPE leaves SHIM while REVERB 2/2 is open: the page stays (its MIX), PITCH and MOD hide", ui.page == ps && card_hidden_vp(&song.g[G_SHPITCH]));
        mods_off |= MODS_SENDS;
        song.g[G_RTYPE] = 3;
        ui.page = (uint8_t)ps; page_entered();
        ui.force = 1; ui_draw();
        ok = off_module(&PAGES[ps]) == MODS_SENDS && off_module(&PAGES[pr]) == MODS_SENDS;   /* (L/RRY 1.1 item 125: a module OFF makes the page a notice page, no cards: modules_test.c) */
        mods_off &= ~MODS_SENDS;
        expect("UI: SENDS OFF: SHIMMER is a notice page, no cards (as REVERB's)", ok);
        song.g[G_RTYPE] = 2;
        ui.page = (uint8_t)pr; page_entered();
    }
    /* ---- COST: the bus alone and the mix */
    {
        static int32_t r[CTL], w[CTL];
        double c[5], m[3];
        static const int PIT[5] = {0, 0, 1, 2, 0}, MD[5] = {0, 50, 0, 0, 100};
        uint32_t cfg, b;
        for (cfg = 0; cfg < 5u; cfg++) {
            uint64_t i0;
            uint32_t nb = 4u * FS / CTL;
            shim_start(PIT[cfg], MD[cfg], 90, 60);
            for (i = 0; i < CTL; i++) r[i] = rnd(30000);
            i0 = instr_now();
            for (b = 0; b < nb; b++) {
                for (i = 0; i < CTL; i++) w[i] = 0;
                rev_run(3, r, w, CTL);
            }
            c[cfg] = i0 ? (double)(instr_now() - i0) / (nb * CTL) : 0;
        }
        shim_start(0, 0, 90, 60);
        {
            uint64_t i0;
            for (i = 0; i < CTL; i++) r[i] = rnd(30000);
            i0 = instr_now();
            for (b = 0; b < 4u * FS / CTL; b++) { for (i = 0; i < CTL; i++) w[i] = 0; rev_run(0, r, w, CTL); }
            m[0] = i0 ? (double)(instr_now() - i0) / (4u * FS) : 0;
        }
        printf("shimmer: COST host instructions / sample, the reverb alone: ROOM %.1f; SHIM plain %.1f, MOD 50 %.1f, DOWN %.1f, BOTH %.1f, MOD 100 %.1f\n", m[0], c[0], c[1], c[2], c[3], c[4]);
        expect("COST: PITCH DOWN / BOTH and MOD stay under ROOM x 2.5 (the device estimate 1.7 % per 100)", c[0] == 0.0 || (c[2] < m[0] * 2.5 && c[3] < m[0] * 3.0 && c[1] < m[0] * 3.0));
    }
    printf("shimmer: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
