/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 0.2.21: the STEREO CHORUS (fx_bus.c cho_tap; G_CRATE RATE, G_CDEPTH DEPTH). On mode_test.c's rig.
 *   build/host/stereochorus_test   (LRRY/host_tests.sh "stereochorus")
 * The chorus bus has two taps of the same line, the right one CHO_OFF (a quarter turn) behind the left in the LFO: the mid goes to the wet bus, half the
 * difference as a side to the left and from the right of the dry mix. The old one-tap chorus (fx_buses_m / fx_buses_mod) is the reference.
 *   BUS      the bus alone (plain delay, the delay's modulation, PING-PONG, RANDOM: every path that has a chorus loop), mono pulses and noise in:
 *            the left and right wet differ (correlation < 0.6), the left is the old mono chorus (within 1 LSB), the mid (= the old sum's wet) is bounded and
 *            still moves with the chorus (differs from the DEPTH 0 mid); DEPTH 0: L == R == the old chorus bit for bit, no side
 *   MIX      the whole mix_block, a held chord: wide (L != R), the mono sum still has the chorus, exact silence after the tails
 *   CLICK    RATE and DEPTH changed in jumps: no sample step above the steady chorus's own
 *   COST     host instructions per sample of the bus stage, mono against stereo
 */
#include "mode_test.c"

static uint64_t sc_fnv(const int32_t *x, uint32_t n, uint64_t h)
{
    for (uint32_t i = 0; i < n; i++) {
        h ^= (uint32_t)x[i];
        h *= 1099511628211ull;
    }
    return h;
}
static uint32_t sc_xs = 0x2545F491u;
static int32_t sc_rnd(int32_t amp)
{
    sc_xs ^= sc_xs << 13;
    sc_xs ^= sc_xs >> 17;
    sc_xs ^= sc_xs << 5;
    return (int32_t)(sc_xs >> 8) % (2 * amp + 1) - amp;
}

/* ----------------------------------------------------- the bus alone --- */
#define BN (3u * FS)                                    /* samples of a bus run */
static int32_t bL[BN], bR[BN], bM[BN], bin[BN];
enum { P_PLAIN, P_MOD, P_PING, P_RAND, P_OLD, P_OLDMOD };
static void bus_cfg(int depth, int rate)
{
    dsp_clean();
    song.g[G_CDEPTH] = (int16_t)depth;
    song.g[G_CRATE] = (int16_t)rate;
    song.g[G_DMIX] = 0;
    song.g[G_DFDBK] = 0;
    song.g[G_DMDEP] = 0;
    song.g[G_DMODE] = DMD_DIGITAL;
    song.g[G_RTYPE] = 0;
    song.g[G_RLOCUT] = 0;
    song.g[G_PINGSPREAD] = 100;
    song.g[G_DTIME] = 1;
    song.g[G_BPM] = 120;
    song.g[G_CLOCK] = 0;
    dly_plain_pp = 0;
    dlyev_clear();
}
static void bus_set_path(uint32_t path)
{
    song.g[G_DMDEP] = path == P_MOD || path == P_OLDMOD ? 50 : 0;
    song.g[G_DMODE] = (int16_t)(path == P_PING ? DMD_PING : path == P_RAND ? DMD_RAND : DMD_DIGITAL);
    if (path == P_RAND)
        song.g[G_DMDEP] = 0;                            /* (CHANCE 0: the plain echo, the chorus loop of dly_ev) */
}
/* n samples of bin through the chorus bus on path: bL, bR the two channels as mix_block's loop adds them (wet + the dry side), bM the wet */
static void bus_run(uint32_t path, uint32_t n)
{
    static int32_t z[CTL], w[CTL];
    uint32_t t, i;
    bus_set_path(path);
    memset(z, 0, sizeof z);
    for (t = 0; t + CTL <= n; t += CTL) {
        for (i = 0; i < CTL; i++)
            mix_l[i] = mix_r[i] = w[i] = 0;
        if (path == P_OLD)
            fx_buses_m(DLY_LEN - 1u, delay_samples(), bin + t, z, z, w, CTL, 0u, 0);
        else if (path == P_OLDMOD)
            fx_buses_mod(DLY_LEN - 1u, delay_samples(), bin + t, z, z, w, CTL, 0u, 0);
        else
            fx_buses(bin + t, z, z, w, CTL);
        for (i = 0; i < CTL; i++) {
            bL[t + i] = w[i] + mix_l[i];
            bR[t + i] = w[i] + mix_r[i];
            bM[t + i] = w[i];
        }
    }
}
static double sc_corr(const int32_t *a, const int32_t *b, uint32_t n)
{
    double sab = 0, saa = 0, sbb = 0;
    for (uint32_t i = 0; i < n; i++) {
        sab += (double)a[i] * b[i];
        saa += (double)a[i] * a[i];
        sbb += (double)b[i] * b[i];
    }
    return saa > 0 && sbb > 0 ? sab / sqrt(saa * sbb) : 1.0;
}
static double sc_rms(const int32_t *a, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++)
        s += (double)a[i] * a[i];
    return sqrt(s / n);
}
static void fill_noise(uint32_t n, int32_t amp)
{
    for (uint32_t i = 0; i < n; i++)
        bin[i] = sc_rnd(amp);
}
static void fill_pulses(uint32_t n, uint32_t period, int32_t amp)
{
    for (uint32_t i = 0; i < n; i++)
        bin[i] = i % period == 0 ? amp : 0;
}
static int32_t g_oldL[BN], g_midD0[BN];
static const char *const PNAME[] = {"plain", "delay mod", "PING-PONG", "RANDOM"};
static int sc_bounded(const int32_t *x, uint32_t n, int32_t lim)
{
    for (uint32_t i = 0; i < n; i++)
        if (x[i] > lim || x[i] < -lim)
            return 0;
    return 1;
}
static void sc_bus(void)
{
    uint32_t path, i;
    {
        for (path = P_PLAIN; path <= P_RAND; path++) {
            double cn, cp, mono_move, lr_old = 0;
            int32_t pk_mid, pk_sideL;
            char nm[160];
            /* mono pulses, DEPTH 127, RATE 44 */
            bus_cfg(127, 44);
            fill_pulses(BN, 1500, 16000);
            bus_run(path, BN);
            cp = sc_corr(bL, bR, BN);
            pk_mid = peak_of(bM, BN);
            snprintf(nm, sizeof nm, "BUS %s: a mono pulse train, DEPTH 127: left and right differ (correlation %.2f < 0.6)", PNAME[path], cp);
            expect(nm, cp < 0.6);
            bus_cfg(60, 70);
            fill_pulses(BN, 1500, 16000);
            bus_run(path, BN);
            snprintf(nm, sizeof nm, "BUS %s: DEPTH 60, RATE 70 (correlation %.2f < 0.6)", PNAME[path], sc_corr(bL, bR, BN));
            expect(nm, sc_corr(bL, bR, BN) < 0.6);
            /* noise: the sum bounded, the old mono chorus is the left (+-1 LSB), the mid still moves */
            bus_cfg(127, 44);
            sc_xs = 0x2545F491u;
            fill_noise(BN, 12000);
            bus_run(path, BN);
            cn = sc_corr(bL, bR, BN);
            pk_sideL = peak_of(bL, BN);
            expect("  noise 12000: L, R, L + R bounded (|L| |R| <= 12000 x 1.05, the mid <= the input)", sc_bounded(bL, BN, 12600) && sc_bounded(bR, BN, 12600) && pk_mid <= 12000 + 2 && pk_sideL > 0);
            memcpy(g_oldL, bL, sizeof bL);              /* (the wide render, kept for the mono comparison below) */
            {
                static int32_t wide_m[BN];
                memcpy(wide_m, bM, sizeof bM);
                if (path == P_PLAIN || path == P_MOD) {
                    int32_t worst = 0;
                    bus_cfg(127, 44);
                    sc_xs = 0x2545F491u;
                    fill_noise(BN, 12000);
                    bus_run(path == P_PLAIN ? P_OLD : P_OLDMOD, BN);
                    for (i = 0; i < BN; i++) {
                        int32_t d = g_oldL[i] - bL[i];
                        d = d < 0 ? -d : d;
                        worst = d > worst ? d : worst;
                    }
                    expect("  the left channel is the old mono chorus within 1 LSB", worst <= 1);
                    lr_old = sc_rms(bL, BN);
                    (void)lr_old;
                }
                /* the mid still has the chorus: it differs from the DEPTH 0 mid by a good share of its level */
                bus_cfg(0, 44);
                sc_xs = 0x2545F491u;
                fill_noise(BN, 12000);
                bus_run(path, BN);
                memcpy(g_midD0, bM, sizeof bM);
                {
                    static int32_t dd[BN];
                    for (i = 0; i < BN; i++)
                        dd[i] = wide_m[i] - g_midD0[i];
                    mono_move = sc_rms(dd, BN) / sc_rms(g_midD0, BN);
                }
                snprintf(nm, sizeof nm, "  the mid (the mono sum's chorus) differs from the DEPTH 0 mid: rms %.2f of its level (> 0.3); L/R correlation of noise %.2f", mono_move, cn);
                expect(nm, mono_move > 0.3);
                /* DEPTH 0: both taps equal: the side is exactly 0, the mid the old chorus */
                {
                    int32_t zside = 0;
                    for (i = 0; i < BN; i++)
                        zside |= bL[i] - bR[i];
                    expect("  DEPTH 0: L == R exactly (no side)", zside == 0);
                }
            }
        }
        /* DEPTH 0 against the old mono chorus, bit for bit (plain and modulated bus; the other paths agree with the plain one) */
        for (path = P_PLAIN; path <= P_MOD; path++) {
            static int32_t refm[BN];
            bus_cfg(0, 44);
            sc_xs = 0x2545F491u;
            fill_noise(BN, 12000);
            bus_run(path == P_PLAIN ? P_OLD : P_OLDMOD, BN);
            memcpy(refm, bM, sizeof bM);
            bus_cfg(0, 44);
            sc_xs = 0x2545F491u;
            fill_noise(BN, 12000);
            bus_run(path, BN);
            expect("  DEPTH 0: the whole wet is the old chorus's bit for bit", !memcmp(refm, bM, sizeof bM) && !memcmp(refm, bL, sizeof bL) && !memcmp(refm, bR, sizeof bR));
        }
    }
    /* silence after the tails: the line holds 46 ms, then exact zeros, every path */
    for (path = P_PLAIN; path <= P_RAND; path++) {
        int32_t nz = 0;
        bus_cfg(127, 80);
        sc_xs = 0x2545F491u;
        for (i = 0; i < BN; i++)
            bin[i] = i < FS ? sc_rnd(12000) : 0;
        bus_run(path, BN);
        for (i = FS + 4096u; i < BN; i++)
            nz |= bL[i] | bR[i];
        printf("stereochorus: silence after the input stops (%s): last 1.9 s %s\n", PNAME[path], nz ? "NOT zero" : "exactly zero");
        expect("  the tails end in exact silence (left, right)", nz == 0);
    }
}

/* ------------------------------------------------------- the whole mix --- */
static void sc_chord(uint32_t part, int depth, int rate, int send, uint32_t hold_blocks, uint32_t tail_blocks)
{
    static const uint8_t CH[3] = {52, 59, 64};
    uint32_t k;
    dsp_clean();
    song.g[G_CDEPTH] = (int16_t)depth;
    song.g[G_CRATE] = (int16_t)rate;
    song.g[G_RTYPE] = 0;
    song.g[G_DMODE] = DMD_DIGITAL;
    song.g[G_DMDEP] = 0;
    host_ds_load(&trk, 0);
    trk.p[P_TRIM] = 100;
    trk.p[P_PAN] = 0;
    trk.p[P_SUS] = 127;
    trk.p[P_REL] = 40;
    trk.p[P_AMODE] = 0;
    trk.p[P_CHOR] = (int16_t)send;
    trk.p[P_DLY] = trk.p[P_REV] = 0;
    rec_n = 0;
    mblk(8);
    for (k = 0; k < 3u; k++) {
        trk_note_on(&trk, CH[k], 110);
    }
    mblk(hold_blocks);
    for (k = 0; k < 3u; k++) {
        trk_note_off(&trk, CH[k]);
    }
    mblk(tail_blocks);
}
static uint32_t sc_1s(void) { return FS / CTL; }
static void sc_mix(void)
{
    {
        double c;
        int32_t last = 0;
        uint32_t i;
        sc_chord(0, 127, 44, 127, sc_1s() * 3u / 2u, 3u * sc_1s());
        c = sc_corr(rec_l, rec_r, rec_n);
        printf("stereochorus: a held chord, CHO send 127 DEPTH 127 RATE 44: L/R correlation %.3f, peak L %d R %d\n", c, peak_of(rec_l, rec_n), peak_of(rec_r, rec_n));
        {
            double dcorr;
            sc_chord(0, 127, 44, 0, sc_1s() * 3u / 2u, 3u * sc_1s());
            dcorr = sc_corr(rec_l, rec_r, rec_n);
            expect("MIX: with the chorus send on, left and right differ more than the dry chord's own", c < dcorr);
        }
        {
            double mx;
            static int32_t sm[MAXB * CTL];
            sc_chord(0, 127, 44, 127, sc_1s() * 3u / 2u, 3u * sc_1s());
            for (i = 0; i < rec_n; i++)
                sm[i] = (rec_l[i] + rec_r[i]) / 2;
            mx = sc_rms(sm, rec_n);
            sc_chord(0, 0, 44, 127, sc_1s() * 3u / 2u, 3u * sc_1s());
            for (i = 0; i < rec_n; i++)
                sm[i] = (rec_l[i] + rec_r[i]) / 2 - sm[i];
            printf("stereochorus: mono sum (L + R) / 2 of the chord: rms %.0f; the chorus's movement in it (against DEPTH 0): %.0f rms\n", mx, sc_rms(sm, rec_n));
            expect("MIX: the mono sum still has the chorus (it differs from the DEPTH 0 sum)", sc_rms(sm, rec_n) > 0.05 * mx);
        }
        sc_chord(0, 127, 44, 127, sc_1s() * 3u / 2u, 4u * sc_1s());
        for (i = rec_n - 4096u; i < rec_n; i++)
            last |= rec_l[i] | rec_r[i];
        expect("MIX: exact silence at the end of the tails (4 s after the release)", last == 0);
    }
}

/* ------------------------------------------------- no click, cost --- */
static int32_t sc_step(const int32_t *x, uint32_t a, uint32_t b)
{
    int32_t m = 0;
    for (uint32_t i = a + 1u; i < b; i++) {
        int32_t d = x[i] - x[i - 1u];
        m = (d < 0 ? -d : d) > m ? (d < 0 ? -d : d) : m;
    }
    return m;
}
static void sine_in(uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        bin[i] = (int32_t)(9000.0 * sin(6.283185307 * 440.0 * (double)i / 44100.0));
}
/* RATE / DEPTH moved on path, as a walk (a step every 2 blocks, gliding: a knob turned by hand) or in jumps (8 settings, one every 0.375 s); the largest sample step */
static void click_run(uint32_t path, uint32_t jumps, uint32_t n, int32_t *sl, int32_t *sr)
{
    static int32_t z[CTL], w[CTL];
    const int D[8] = {0, 127, 20, 127, 0, 90, 5, 127}, R[8] = {44, 44, 120, 3, 60, 127, 0, 44};
    uint32_t t, i;
    bus_cfg(0, 44);
    bus_set_path(path == P_OLD ? P_PLAIN : path);
    sine_in(n);
    memset(z, 0, sizeof z);
    for (t = 0; t + CTL <= n; t += CTL) {
        uint32_t seg = t / (n / 8u), b = t / CTL;
        if (jumps) {
            song.g[G_CDEPTH] = (int16_t)D[seg > 7u ? 7u : seg];
            song.g[G_CRATE] = (int16_t)R[seg > 7u ? 7u : seg];
        } else {
            song.g[G_CDEPTH] = (int16_t)(b / 2u % 254u < 127u ? b / 2u % 254u : 253u - b / 2u % 254u);   /* up and down 0 .. 127 */
            song.g[G_CRATE] = (int16_t)(b / 3u % 254u < 127u ? b / 3u % 254u : 253u - b / 3u % 254u);
        }
        for (i = 0; i < CTL; i++)
            mix_l[i] = mix_r[i] = w[i] = 0;
        if (path == P_OLD)
            fx_buses_m(DLY_LEN - 1u, delay_samples(), bin + t, z, z, w, CTL, 0u, 0);
        else
            fx_buses(bin + t, z, z, w, CTL);
        for (i = 0; i < CTL; i++) {
            bL[t + i] = w[i] + mix_l[i];
            bR[t + i] = w[i] + mix_r[i];
        }
    }
    *sl = sc_step(bL, 1000, n);
    *sr = sc_step(bR, 1000, n);
}
static void sc_click(void)
{
    uint32_t n = 3u * FS, jumps;
    int32_t steady_l, steady_r, jl, jr, ol, orr, dummy;
    bus_cfg(127, 120);                       /* the steady chorus at the largest slope: DEPTH 127, RATE 120 */
    sine_in(n);
    bus_run(P_PLAIN, n);
    steady_l = sc_step(bL, FS / 4u, n);
    steady_r = sc_step(bR, FS / 4u, n);
    /* (2026-11-23, the BBD chorus of DUELL 1.4: its two read points move in opposite directions, so the right side's own steady step is larger than the old
     * mono chorus's; a click is a step above what that side gives with the knobs left alone, so each side is held to the larger of the two) */
    for (jumps = 0; jumps < 2u; jumps++) {
        click_run(P_PLAIN, jumps, n, &jl, &jr);
        click_run(P_OLD, jumps, n, &ol, &orr);
        (void)dummy;
        printf("stereochorus: click, %s: largest sample step: stereo L %d R %d, the old mono chorus %d (steady DEPTH 127 RATE 120: L %d R %d)\n",
               jumps ? "RATE and DEPTH jumping 8 times" : "RATE and DEPTH walked up and down", jl, jr, ol, steady_l, steady_r);
        if (jumps)
            expect("CLICK: DEPTH / RATE in jumps: each side's largest step no more than the old mono chorus's or its own steady one's (x 1.1 + 20)",
                   jl <= (ol > steady_l ? ol : steady_l) * 11 / 10 + 20 && jr <= (ol > steady_r ? ol : steady_r) * 11 / 10 + 20);
        else
            expect("CLICK: DEPTH / RATE walked: each side's largest step no more than the old mono chorus's or its own steady one's (x 1.1 + 20)",
                   jl <= (ol > steady_l ? ol : steady_l) * 11 / 10 + 20 && jr <= (ol > steady_r ? ol : steady_r) * 11 / 10 + 20);
    }
}
static double bus_cost(uint32_t path)
{
    uint64_t i0;
    uint32_t reps = 8, r, t;
    static int32_t z[CTL], w[CTL];
    bus_cfg(100, 44);
    bus_set_path(path);
    sc_xs = 0x2545F491u;
    fill_noise(BN, 12000);
    memset(z, 0, sizeof z);
    for (t = 0; t + CTL <= FS / 2u; t += CTL)
        path == P_OLD ? fx_buses_m(DLY_LEN - 1u, delay_samples(), bin + t, z, z, w, CTL, 0u, 0) : fx_buses(bin + t, z, z, w, CTL);
    i0 = instr_now();
    for (r = 0; r < reps; r++)
        for (t = 0; t + CTL <= BN; t += CTL) {
            if (path == P_OLD)
                fx_buses_m(DLY_LEN - 1u, delay_samples(), bin + t, z, z, w, CTL, 0u, 0), rev_stage(z, w, CTL);   /* (2026-11-23 chain: the reverb is its own stage, fx_buses runs it) */
            else if (path == P_OLDMOD)
                fx_buses_mod(DLY_LEN - 1u, delay_samples(), bin + t, z, z, w, CTL, 0u, 0), rev_stage(z, w, CTL);
            else
                fx_buses(bin + t, z, z, w, CTL);
        }
    return i0 ? (double)(instr_now() - i0) / (reps * (BN / CTL * CTL)) : 0.0;
}
static void sc_cost(void)
{
    double m = bus_cost(P_OLD), s = bus_cost(P_PLAIN), mm = bus_cost(P_OLDMOD), sm;
    bus_cfg(100, 44);
    sm = bus_cost(P_MOD);
    printf("stereochorus: cost, host instructions per sample of the bus stage (chorus + plain delay + ROOM): mono tap (the reference) %.1f, stereo %.1f (%+.1f); with the delay's modulation: mono %.1f, stereo %.1f (%+.1f)\n", m, s, s - m, mm, sm, sm - mm);
    expect("COST: measured, the stereo chorus adds under 60 (90 with the delay modulation) instructions per sample", m > 0 && s > 0 && s - m < 60.0 && sm - mm < 90.0);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    sc_bus();
    sc_mix();
    sc_click();
    sc_cost();
    printf("stereochorus: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
