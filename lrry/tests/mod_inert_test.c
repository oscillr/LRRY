/* SPDX-License-Identifier: GPL-3.0-only */
/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY: the table of what an OSC MODEL leaves without effect (mod.c mod_shp_inert, mod_oscp_inert, mod_dst_removed), proved by rendering. For every pair of OSC 1 and OSC 2 MODELs
 * (SAW TRIANGLE SINE PULSE SYNC SUPER FM FOLD), a held note:
 *   TIMBRE  the TIMBRE inputs moved (AMP DEST TIMBRE 63 and LFO 1 DEST TIMBRE 63, the LFO running) against none: the render is bit for bit the same exactly where mod_shp_inert says TIMBRE
 *           does nothing (neither MODEL has a P1), and differs everywhere else
 *   CONTROL an oscillator's P1 P2 P3 turned from 0 to 100: the same exactly where mod_oscp_inert says the MODEL has no such control, different elsewhere
 *   LIST    mod_dst_removed: the LFO depths MD_DEPTH / MD_DEPTH2 and the spare numbers, and no other destination
 * Built and run by LRRY/host_tests.sh (name: modinert) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    if (!ok || getenv("MODINERT_ALL"))
        printf("modinert: %-110s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
    return ok;
}
#define NB 160u
static void clean(void)
{
    uint32_t i;
    memset(&trk, 0, sizeof trk);
    memset(&trk.mdw, 0, sizeof trk.mdw);
    memset(&mph, 0, sizeof mph);
    memset(&morph, 0, sizeof morph);
    memset(&trk.mxw, 0, sizeof trk.mxw);
    memset(midi_sel_on, 0, sizeof midi_sel_on);
    memset(midi_ch, 0, sizeof midi_ch);
    memset(&midi_owners, 0, sizeof midi_owners);
    memset(mchord, 0, sizeof mchord);
    memset(&midi_bend_q8, 0, sizeof midi_bend_q8);
    memset(&midi_bend_target, 0, sizeof midi_bend_target);
    memset(kb_chn, 0, sizeof kb_chn);
    memset(&pan_x, 0, sizeof pan_x);
    memset(pan_g, 0, sizeof pan_g);
    memset(&pan_gv, 0, sizeof pan_gv);
    mx_sl.ok = 0, mx_ok = 0;
    memset(&mod_mixmv, 0, sizeof mod_mixmv);
        vage = 0;
    mod_seed = 0x2545F491u;
    fm1_in.notes = 0;
    kb_prev = 0;
    mi_r = mi_w = 0;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    lim_env = lim_env_r = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    memset(&bm, 0, sizeof bm);
    memset(aw.lp, 0, sizeof aw - sizeof aw.a);   /* (ANALOG WARMTH, 2026-11-26: its filters from rest, as the bench reset) */
    host_tracks_init();
    song.g[G_RTYPE] = 0;
    song.g[G_RLOCUT] = 0;
    
    song.playing = 0;
    song.grid = 0;
}


/* a held note with OSC 1 on model m1, OSC 2 on m2; control k (0..2 = O1P1..O2P3 index, -1: none) of oscillator o at v (v < 0: none); tim: the TIMBRE inputs moved; the hash */
static uint64_t render(int m1, int m2, int o, int k, int v, int tim)
{
    static int32_t o_[2 * CTL];
    track_t *t = &trk;
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i;
    clean();
    host_tracks_init();
    XV(t, X_O1MODEL) = (int16_t)m1;
    XV(t, X_O2MODEL) = (int16_t)m2;
    XV(t, X_O1LVL) = 70;
    XV(t, X_O2LVL) = 70;
    XV(t, X_O1P1) = XV(t, X_O1P2) = XV(t, X_O1P3) = 40;
    XV(t, X_O2P1) = XV(t, X_O2P2) = XV(t, X_O2P3) = 40;
    if (k >= 0)
        XV(t, (o ? X_O2P1 : X_O1P1) + k) = (int16_t)v;
    t->p[P_VOICE] = V_MONO;
    t->p[P_ATK] = 0;
    t->p[P_SUS] = 127;
    t->p[P_ED_SHP] = (int16_t)(tim ? 63 : 0);
    t->p[P_LD_SHP] = (int16_t)(tim ? 63 : 0);
    t->p[P_LRATE] = 70;
    t->p[P_LFADE] = 0;
    t->p[P_LSYNC] = 0;
    for (b = 0; b < NB; b++) {
        if (b == 2u)
            trk_note_on(t, 57, 110);
        mix_block(o_, CTL);
        if (b >= 8u)
            for (i = 0; i < CTL; i++) { h ^= (uint32_t)(mix_l[i] + mix_r[i]); h *= 1099511628211ull; }
    }
    return h;
}

int main(void)
{
    static const char *const MN[8] = {"SAW", "TRIANGLE", "SINE", "PULSE", "SYNC", "SUPER", "FM", "FOLD"};
    char line[200];
    uint32_t ntim = 0, nctl = 0, okall;
    int m1, m2, o, k;
    setvbuf(stdout, NULL, _IONBF, 0);
    ui_power_on();
    for (m1 = 0; m1 < 8; m1++)
        for (m2 = 0; m2 < 8; m2++) {
            track_t q;
            int inert;
            uint64_t a, b;
            memset(&q, 0, sizeof q);
            XV(&q, X_O1MODEL) = (int16_t)m1;
            XV(&q, X_O2MODEL) = (int16_t)m2;
            inert = mod_shp_inert(&q);
            a = render(m1, m2, 0, -1, 0, 0);
            b = render(m1, m2, 0, -1, 0, 1);
            snprintf(line, sizeof line, "TIMBRE OSC 1 %s, OSC 2 %s: the table says %s, the render %s", MN[m1], MN[m2], inert ? "no effect" : "an effect", a == b ? "the same" : "different");
            expect(line, inert == (a == b));
            ntim++;
            for (o = 0; o < 2; o++)
                for (k = 0; k < 3; k++) {
                    uint32_t d = (uint32_t)((o ? MD_O2P1 : MD_O1P1) + k);
                    inert = mod_oscp_inert(&q, d);
                    a = render(m1, m2, o, k, 0, 0);
                    b = render(m1, m2, o, k, 100, 0);
                    snprintf(line, sizeof line, "CONTROL OSC 1 %s, OSC 2 %s: OSC %d P%d: the table says %s, the render %s", MN[m1], MN[m2], o + 1, k + 1, inert ? "no effect" : "an effect",
                             a == b ? "the same" : "different");
                    expect(line, inert == (a == b));
                    nctl++;
                }
        }
    printf("modinert: TIMBRE checked on %u model pairs, the controls on %u\n", ntim, nctl);
    {   /* LIST */
        int32_t d;
        for (d = 0, okall = 1; d < MD_N; d++)
            okall &= mod_dst_removed(0, d) == 0;   /* (2026-11-24: the LFO LEVELs are offered again; 2026-11-25: 56 and 62 are DIRT A / B DRY: no spare numbers; the host has the effects) */
        expect("LIST: nothing removed on the unit (the LFO LEVELs offered again, no spare numbers since 56 / 62 became DIRT A / B DRY)", okall);
    }
    printf("modinert: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
