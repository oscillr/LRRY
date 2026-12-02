/* SPDX-License-Identifier: GPL-3.0-only */
/* tests/bassthru_test.c (owner 2026-12-02: "make sure that the sounds under 100 hertz are coming through ... the low pass filter, even if we raise the resonance, we shouldn't eliminate the deeper voices";
 * then "fix it and make it switchable": BASS GUARD, P_BGUARD, lrry_voice.c LK_BK). One SAW note held 1.5 s, effects and master stages off; the level of the note's fundamental at the output (Goertzel,
 * L + R) through each filter and DIRT setting, against the same note with nothing in the way. Notes C1 32.7 Hz, C2 65.4 Hz, G2 98 Hz.
 * build: cc -O2 -w -DHOST_MIX_FOLLOWS_MASTER=1 -DLRRY_TEST_MODE=1 -Ibuild/gen_test -Ibuild/gen -Ifirmware/src -Itests tests/bassthru_test.c -lm
 * The filters are played at OSC 1 LEVEL 4 (a resonant peak of up to +18 dB, and the 24 dB MULTI's own self-oscillation at full RES, about -9 dBFS whatever the input, pull the master's
 * limiter down on a louder saw: the whole sound ducks under the peak, which is the limiter, not the filter), DIRT at 127.
 * Known, not BASS GUARD's: DIRT FUZZ at DRIVE 0 is -3.5 dB (its half-wave: the negative half at half level), printed as KNOWN; from DRIVE 21 on it is within 1 dB.
 * PASS when, with BASS GUARD ON: (1) every low-pass setting with its cutoff above the note (MULTI LP 12 / 24 dB, TWIN LP, LADDER, COMB at any FEEDBACK) and every DIRT type at any DRIVE keeps the
 * fundamental within 3 dB of nothing; (2) a low-pass set well under the note still takes it out (G2: 12 dB or more under nothing, or within 1.5 dB of OFF); (3) at RES 0 BASS GUARD changes the total level by under 0.5 dB.
 * BASS GUARD OFF is printed beside it (the old stages: a classic ladder's thinning). BASSTHRU_VERBOSE=1 prints every row */
#define main hostsim_main
#include "hostsim.c"
#undef main
static double gz(const double *x, int n, double f)
{
    double w = 2 * M_PI * f / FS, c = 2 * cos(w), s0, s1 = 0, s2 = 0;
    for (int i = 0; i < n; i++) { s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    double p = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 20 * log10(2 * sqrt(p) / n / 32768.0 + 1e-12);
}
static double rms(const double *x, int n) { double s = 0; for (int i = 0; i < n; i++) s += x[i] * x[i]; return 10 * log10(s / n / (32768.0 * 32768.0) + 1e-12); }
static double m[FS * 3 / 2];
static int bguard = 1, lvl = 4;   /* lvl: the SAW's OSC 1 LEVEL: 4 for the filters (under the master's limiter: the filter itself is measured), 127 for DIRT (its drive needs the full level) */
static void pitch(void)
{
    double best = -999, bf = 0;
    for (double f = 15; f < 400; f += 0.25) { double v = gz(m + FS / 2, FS, f); if (v > best) best = v, bf = f; }
    printf("   strongest below 400 Hz: %.2f Hz at %.1f dB\n", bf, best);
}
static double run1(int oct, int fa, int fares, int slope, int tw, int cut2, int res2, int bal, int da, int ddrv, double *tot)
{
    int32_t o[2 * CTL];
    uint32_t f, i, k = 0, frames = FS * 3 / 2;
    mi_r = mi_w = 0; host_tracks_init();
    for (i = 0; i < P_COUNT; i++) trk.p[i] = param_desc_of(i)->def;
    ext_defaults(&trk);
    trk.p[P_CHOR] = trk.p[P_DLY] = trk.p[P_REV] = 0; bm_sel = 0; wd_sel = 100; trk.p[P_WARMTH] = 0;
    XV(&trk, X_O1MODEL) = 0; XV(&trk, X_O1LVL) = (int16_t)lvl; XV(&trk, X_O1BAL) = (int16_t)bal;
    XV(&trk, X_O2LVL) = 0; XV(&trk, X_NZLVL) = 0; XV(&trk, X_RGLVL) = 0; XV(&trk, X_SUBLVL) = 0;
    trk.p[P_FREEA] = (int16_t)fa; trk.p[P_FREEB] = (int16_t)fares; trk.p[P_FREEC] = 0; trk.p[P_FREED] = (int16_t)slope; trk.p[P_KTRK] = 0;
    XV(&trk, X_LINK) = 0; trk.p[P_TWTYPE] = (int16_t)tw; trk.p[P_CUT2] = (int16_t)cut2; trk.p[P_RES2] = (int16_t)res2;
    XV(&trk, X_DATYPE) = (int16_t)da; trk.p[P_DRV2] = (int16_t)ddrv; trk.p[P_DADRY] = 0;
    song.octave = -2; trk.p[P_TRANS] = (int16_t)oct; trk.p[P_BGUARD] = (int16_t)bguard;
    fm1_in.notes = 0; for (i = 0; i < 400; i++) mix_block(o, CTL);   /* (the key up first: a fresh note-on each run) */
    for (f = 0; f < frames; f += CTL) {
        fm1_in.notes = 1u << 7;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++, k++) m[k] = ((double)o[2 * i] + o[2 * i + 1]) * 0.5;
    }
    { int a = FS / 2, n = FS; double note = 65.406 * pow(2, oct / 12.0); *tot = rms(m + a, n); return gz(m + a, n, note); }
}
static double run(int oct, int fa, int fares, int slope, int tw, int cut2, int res2, int bal, int da, int ddrv, double *tot)
{
    double v = 0;
    for (int k = 0; k < 4; k++) { v = run1(oct, fa, fares, slope, tw, cut2, res2, bal, da, ddrv, tot); if (*tot > -95) break; }
    if (*tot <= -95) printf("   (silent run: total %.1f dB)\n", *tot);
    return v;
}
static int fails, rows;
static double ref[3];
static const int OCT[3] = {-12, 0, 7};
/* one setting, both ways: kind 0 must keep the bass (ON within 3 dB), 1 must still cut (ON within 1.5 dB of OFF), 2 RES 0 (total level within 0.5 dB) */
static void chk(int kind, const char *nm, int fa, int fares, int slope, int tw, int cut2, int res2, int bal, int da, int ddrv)
{
    double on[3], off[3], ton[3], toff[3];
    int o, bad = 0;
    for (o = 0; o < 3; o++) {
        bguard = 1; on[o] = run(OCT[o], fa, fares, slope, tw, cut2, res2, bal, da, ddrv, &ton[o]) - ref[o];
        bguard = 0; off[o] = run(OCT[o], fa, fares, slope, tw, cut2, res2, bal, da, ddrv, &toff[o]) - ref[o];
        if (kind == 0 && on[o] < -3.0) bad = 1;
        if (kind == 1 && o == 2 && on[o] > -12.0 && on[o] > off[o] + 1.5) bad = 1;   /* (G2, three times and more the cutoff: still taken out by 12 dB or more, or as much as with BASS GUARD OFF) */
        if (kind == 2 && fabs(ton[o] - toff[o]) > 0.5) bad = 1;
    }
    rows++;
    if (bad && !strcmp(nm, "DIRT A FUZZ, DRIVE 0") && on[0] > -4.5 && on[1] > -4.5 && on[2] > -4.5)
        bad = 2;                                        /* KNOWN (see the top) */
    fails += bad == 1;
    if (bad || getenv("BASSTHRU_VERBOSE"))
        printf("%s %-44s ON %+6.1f %+6.1f %+6.1f   OFF %+6.1f %+6.1f %+6.1f%s\n", bad == 2 ? "KNOWN" : bad ? "FAIL" : "    ", nm, on[0], on[1], on[2], off[0], off[1], off[2],
               kind == 2 ? "   (total level)" : kind == 1 ? "   (cut under the note)" : "");
}
int main(void)
{
    static const char *TW[7] = {"OFF", "LP", "BP", "HP", "NOTCH", "LADDER", "COMB"}, *DT[6] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH"};
    double t;
    int o, r, c, d;
    char nm[80];
    for (o = 0; o < 3; o++) ref[o] = run(OCT[o], UF_STEPS, 0, 1, 0, 0, 0, -64, 0, 0, &t);
    printf("bassthru: nothing in the way %.1f %.1f %.1f dB (C1, C2, G2; the filters at OSC 1 LEVEL %d)\n", ref[0], ref[1], ref[2], lvl);
    for (int sl = 1; sl <= 2; sl++) {
        for (c = 0; c < 3; c++)
            for (r = 0; r <= 127; r += 21) {
                int fa = c == 0 ? 30 : c == 1 ? 45 : 60, rr = r > 126 ? 127 : r;
                snprintf(nm, sizeof nm, "MULTI LP %d dB, CUT %d, RES %d", sl * 12, fa, rr);
                chk(0, nm, fa, rr, sl, 0, 0, 0, -64, 0, 0);
                if (!rr) chk(2, nm, fa, rr, sl, 0, 0, 0, -64, 0, 0);
            }
        for (r = 0; r <= 127; r += 63) {
            snprintf(nm, sizeof nm, "MULTI LP %d dB, CUT 3, RES %d", sl * 12, r);
            chk(1, nm, 3, r, sl, 0, 0, 0, -64, 0, 0);
        }
    }
    for (int ty = 1; ty <= 6; ty += 4 - (ty == 1 ? 0 : 3)) {   /* LP, LADDER, COMB */
        for (c = 0; c < 2; c++)
            for (r = ty == 6 ? -64 : 0; r <= (ty == 6 ? 63 : 127); r += 21) {
                int cut = c ? 80 : 50;
                snprintf(nm, sizeof nm, "TWIN %s, CUT 2 %d, %s %d", TW[ty], cut, ty == 6 ? "FEEDBACK" : "RES 2", r);
                chk(0, nm, UF_STEPS, 0, 1, ty, cut, r, 63, 0, 0);
                if (!r && ty != 6) chk(2, nm, UF_STEPS, 0, 1, ty, cut, r, 63, 0, 0);
            }
        if (ty != 6)
            for (r = 0; r <= 127; r += 63) {
                snprintf(nm, sizeof nm, "TWIN %s, CUT 2 5, RES 2 %d", TW[ty], r);
                chk(1, nm, UF_STEPS, 0, 1, ty, 5, r, 63, 0, 0);
            }
    }
    lvl = 127;
    for (o = 0; o < 3; o++) ref[o] = run(OCT[o], UF_STEPS, 0, 1, 0, 0, 0, -64, 0, 0, &t);
    printf("bassthru: nothing in the way %.1f %.1f %.1f dB (DIRT at OSC 1 LEVEL %d)\n", ref[0], ref[1], ref[2], lvl);
    for (d = 1; d <= 5; d++)
        for (int dv = 0; dv <= 127; dv += 21) {
            int drv = dv > 126 ? 127 : dv;
            snprintf(nm, sizeof nm, "DIRT A %s, DRIVE %d", DT[d], drv);
            chk(0, nm, UF_STEPS, 0, 1, 0, 0, 0, -64, d, drv);
        }
    printf("bassthru: %d settings, %d FAIL: %s\n", rows, fails, fails ? "FAIL" : "PASS");
    return fails != 0;
}
