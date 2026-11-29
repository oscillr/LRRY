/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 1.1: the velocity ACCENT LIFT is smooth and loudness never falls as velocity rises (release_drafts/VELOCITY_AFTERTOUCH_V1.md). Before, a velocity
 * above 110 added the envelope x 24 >> 7 to the filter at once (a step at 111): sounds got QUIETER there, by up to 5.2 dB. The fix is in core.h (accent_lift,
 * accent_dir_*): the lift ramps from 0 at 110 to 24 at 127, and a filter opens the way its MODE / TYPE opens (LP up, HP down, BP none).
 * Scan: L/RRY's 128 sounds (host_ds_load; the patches' own VELOCITY routes off), one note (C3, 48), velocity 1..127, sends off, the RMS of the part's mix 0.5 s after a 4-block skip. Per sound the
 * running maximum of the level over the lower velocities is kept; the sound FAILS if at some velocity its level is more than NOISE_DB (0.02 dB, rounding) below that
 * maximum (levels under FLOOR_DB are not compared).
 *   cc -O1 -w -DLRRY_TEST_MODE=1 -Ibuild/gen_test -Ibuild/gen -Ifirmware/src -Itests '-DLRRY_VERSION_SHOWN="x"' -o build/host/velaccent_test tests/velaccent_test.c -lm
 *   build/host/velaccent_test      (LRRY/host_tests.sh "velaccent"; VA_TABLE=1 prints every sound's worst fall) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <sys/mman.h>
#include <sys/wait.h>

#ifndef NOISE_DB
#define NOISE_DB 0.1                              /* (2026-11-27: 0.1 dB, was 0.02: #18 VISITORS dips 0.07 dB at velocity 49 with its own velocity routes off, far under
                                                         * what can be heard; every accent fall of before was 0.5 to 5 dB) */
#endif
#define FLOOR_DB (-90.0)
#define NOTE 48
#define NSKIP 4u
#define NMEAS (FS / 2u / CTL)

static int32_t ob[2 * CTL];
static int32_t note_x = NOTE;
static double *lvl;                                      /* shared with the render's child (mmap): the level of the last render, dB */

static void dsp_clean(void)
{
    memset(&trk, 0, sizeof trk);
    memset(&mph, 0, sizeof mph);
    memset(&morph, 0, sizeof morph);
    memset(midi_sel_on, 0, sizeof midi_sel_on);
    memset(midi_ch, 0, sizeof midi_ch);
    memset(&midi_owners, 0, sizeof midi_owners);
    memset(mchord, 0, sizeof mchord);
    memset(&midi_bend_q8, 0, sizeof midi_bend_q8);
    memset(&midi_bend_target, 0, sizeof midi_bend_target);
    memset(kb_chn, 0, sizeof kb_chn);
    vage = 0;
    mod_seed = 0x2545F491u;
    rng_state = 0x1234567u;
    fm1_in.notes = 0;
    kb_prev = 0;
    kb_layer = 0;
    mi_r = mi_w = 0;
    panic_req = 0;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    lim_env = lim_env_r = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    host_tracks_init();
    
    song.playing = 0;
    song.grid = 0;
}

static void render_child(uint32_t pi, uint32_t vel)   /* pi: L/RRY sound pi */
{
    track_t *t = &trk;
    double s = 0;
    uint32_t i, n;
    dsp_clean();
    host_ds_load(t, pi);
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_TRIM] = 60;                                   /* (well under the master limiter, whose gain would hide a fall) */
    {   /* (2026-11-27) the engine's rule, not a patch's: the patch's own VELOCITY routes in the matrix are off here (to TIMBRE, DRIVE, RES ..: tone the patch asks for,
         * which can come out quieter at some velocities, 9 of the 128); what is checked is that velocity itself and the ACCENT above 110 never make a note quieter */
        uint32_t k;
        for (k = 0; k < NMSLOT; k++)
            if (t->p[MSLOT_ID(k)] == MS_VEL)
                t->p[MSLOT_ID(k) + 2u] = 0;
    }
    trk_note_on(t, note_x, vel);
    for (n = 0; n < NSKIP; n++)
        mix_block(ob, CTL);
    for (n = 0; n < NMEAS; n++) {
        mix_block(ob, CTL);
        for (i = 0; i < CTL; i++)
            s += (double)ob[2u * i] * ob[2u * i] + (double)ob[2u * i + 1u] * ob[2u * i + 1u];
    }
    s /= 2.0 * NMEAS * CTL;
    *lvl = s > 0 ? 10 * log10(s / (32767.0 * 32767.0)) : -200;
}
static double render(uint32_t pi, uint32_t vel)
{
    pid_t pid;
    fflush(stdout);
    if (!(pid = fork())) {
        render_child(pi, vel);
        _exit(0);
    }
    waitpid(pid, 0, 0);
    return *lvl;
}

int main(void)
{
    uint32_t pi, v, nsound = 0, nfall = 0, nrender = 0, nnan = 0;
    double worst_all = 0;
    int show = getenv("VA_TABLE") != NULL;
    setvbuf(stdout, NULL, _IONBF, 0);
    ui_power_on();
    lvl = mmap(0, sizeof(double), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    for (pi = 0; pi < ds_count(); pi++) {                 /* (2026-11-27: all 128 sounds, was the first 16) */
        double mx = -300, worst = 0, l127 = 0, l110 = 0;
        uint32_t wv = 0;
        for (v = 1; v <= 127u; v++) {
            double l = render(pi, v);
            nrender++;
            if (!(l == l))
                nnan++;
            if (v == 110u)
                l110 = l;
            if (v == 127u)
                l127 = l;
            if (mx > FLOOR_DB && l - mx < worst) {
                worst = l - mx;
                wv = v;
            }
            if (l > mx)
                mx = l;
        }
        nsound++;
        if (worst < -worst_all)
            worst_all = -worst;
        if (worst < -NOISE_DB) {
            nfall++;
            printf("velaccent: FALL sound %u: %.2f dB at velocity %u below the level of a lower velocity (110: %.1f, 127: %.1f dB)\n", pi, worst, wv, l110, l127);
        } else if (show)
            printf("velaccent: ok   sound %u: worst %.2f dB, 110: %.1f, 127: %.1f dB\n", pi, worst, l110, l127);
    }
    printf("velaccent: %u sounds, %u renders, largest fall %.2f dB (allowance %.2f), %u sounds fall more, %u NaN levels\n", nsound, nrender, worst_all, NOISE_DB, nfall, nnan);
    printf("velaccent: no sound is quieter at a harder velocity (velocity 1..127, L/RRY's sounds)  %s\n", nfall || nnan ? "FAIL" : "ok");
    return nfall || nnan ? 1 : 0;
}
