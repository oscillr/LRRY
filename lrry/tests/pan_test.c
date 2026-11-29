/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 0.2.24: PAN without a zipper (fx.c pan_follow, mix_part, mix_spread). The owner heard a crackle turning a part's PAN from the editor: the
 * pan gains were read once a block and jumped. Now the stored pan is followed (Q8, 5/16 of what is left a block, snapped under 1/16 of a step)
 * and the plain mix ramps its gains over the block.
 *   STEP      a sustained chord (L/RRY sound 1), PAN 0 -> +40 at block 60: the gain (this render over the same render at PAN 0, where it is loud) moves by no more
 *             than 1 % from one sample to the next (the un-smoothed step jumped 62 %); the same for -30 -> 0 and 63 -> -64. The SPREAD mix (hot code: no ramp
 *             in it) steps once a block, 1/8 of what is left (pan_follow): it moves and settles, no sample metric (its channels are no one gain each)
 *   SETTLES   60 ms after the step the render is bit for bit the render that had PAN +40 all along (the pan lands exactly on the value)
 *   REST      a silent part takes a new pan at once (its first sounding block is at the pan: no glide from centre)
 * Built and run by LRRY/host_tests.sh (name: pan) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "mode_scn.h"
#include <sys/mman.h>
#include <sys/wait.h>

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    if (!ok) {
        printf("pan: FAIL %s\n", what);
        bad++;
    }
    return ok;
}
#define NB 160u                                         /* blocks: 232 ms */
#define NS (NB * CTL)
static int32_t (*ra)[NS], (*rb)[NS], (*rz)[NS];        /* (shared with each render's child: mmap in main) */
static void clean(void)                                 /* the DSP as at power-on (bassmono_test.c dsp_clean), STEREO */
{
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
    vage = 0;
    mod_seed = 0x2545F491u;
    fm1_in.notes = 0;
    kb_prev = 0;
    mi_r = mi_w = 0;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    lim_env = lim_env_r = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    memset(&bm, 0, sizeof bm);
    memset(aw.lp, 0, sizeof aw - sizeof aw.a);   /* (ANALOG WARMTH, 2026-11-26: its filters from rest, as the bench reset) */
    host_tracks_init();
    song.g[G_RTYPE] = 0;
    
    song.playing = 0;
    song.grid = 0;
}
/* a sustained chord on the part (sound 1, POLY, no sends), its PAN p0, then p1 from block `at`; spread: SPREAD 100 (the spread mix).
 * (2026-11-27) Each render runs in a fork()ed child of a process that rendered nothing, as tests/velaccent_test.c's: the sounds now have parts that run on from one note to the
 * next (LFO 2, ANALOG DRIFT's walk, the master stages' states), so two renders in one process differed long before the pan moved (block 43, the pan at 60) and the test compared
 * renders that were not the same sound. The firmware is unchanged; each render now starts from power-on as the test meant */
static void render_in(int32_t (*out)[NS], int32_t p0, int32_t p1, uint32_t at, int spread);
static void render(int32_t (*out)[NS], int32_t p0, int32_t p1, uint32_t at, int spread)
{
    pid_t pid;
    fflush(stdout);
    if (!(pid = fork())) {
        render_in(out, p0, p1, at, spread);
        _exit(0);
    }
    waitpid(pid, 0, 0);
}
static void render_in(int32_t (*out)[NS], int32_t p0, int32_t p1, uint32_t at, int spread)
{
    static const uint8_t C1[4] = {48, 55, 60, 64};
    static int32_t o[2 * CTL];
    uint32_t b, i;
    clean();
    host_ds_load(&trk, 1);
    trk.p[P_VOICE] = V_POLY;
    trk.p[P_SPRD] = (int16_t)(spread ? 100 : 0);
    trk.p[P_PAN] = (int16_t)p0;
    trk.p[P_CHOR] = trk.p[P_DLY] = trk.p[P_REV] = 0;
    trk.p[P_TRIM] = 120;
    trk.p[P_SUS] = 127;
    trk.p[P_ATK] = 0;
    trk.p[P_WARMTH] = 0;                                /* (2026-11-27: ANALOG WARMTH, the patch's since 2026-11-26, saturates mix_l / mix_r in place, the very signal read here: a pan step through a
                                                         * saturator is no one gain, so the gain metric needs it off; the pan's own ramp is what is tested) */
    for (b = 0; b < NB; b++) {
        if (b == at)
            trk.p[P_PAN] = (int16_t)p1;
        if (b == 4u)
            for (i = 0; i < 4u; i++)
                trk_note_on(&trk, C1[i], 120);
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {                     /* the mix before the master (its limiter and DC blocker remember the history: they would differ for long) */
            out[0][b * CTL + i] = mix_l[i];
            out[1][b * CTL + i] = mix_r[i];
        }
    }
}
static int32_t peak_of(int32_t (*r)[NS])
{
    int32_t m = 0;
    uint32_t i, k;
    for (k = 0; k < 2u; k++)
        for (i = 0; i < NS; i++) {
            int32_t a = r[k][i] < 0 ? -r[k][i] : r[k][i];
            m = a > m ? a : m;
        }
    return m;
}
/* the largest jump of the GAIN from one sample to the next, in 1/1000 of unity: g[i] = b[i] / a[i] where a is loud (|a| > 1/4 of the peak: a quiet sample
 * says nothing); either channel. blocks: across a block boundary only (the spread mix steps there) */
static int32_t jump_of(int32_t (*a)[NS], int32_t (*b)[NS], int blocks)
{
    int32_t m = 0, pk = peak_of(a) / 4;
    uint32_t i, k;
    for (k = 0; k < 2u; k++) {
        double gp = -1.0;
        for (i = 0; i < NS; i++) {
            int32_t x = a[k][i] < 0 ? -a[k][i] : a[k][i];
            double g;
            if (x < pk) {
                gp = -1.0;
                continue;
            }
            g = (double)b[k][i] / (double)a[k][i];
            if (gp >= 0.0 && (!blocks || !(i % CTL))) {
                int32_t d = (int32_t)(fabs(g - gp) * 1000.0 + 0.5);
                m = d > m ? d : m;
            }
            gp = g;
        }
    }
    return m;
}
static int same_from(int32_t (*a)[NS], int32_t (*b)[NS], uint32_t from)
{
    uint32_t i, k;
    for (k = 0; k < 2u; k++)
        for (i = from; i < NS; i++)
            if (a[k][i] != b[k][i])
                return 0;
    return 1;
}
static int differ_in(int32_t (*a)[NS], int32_t (*b)[NS], uint32_t b0, uint32_t b1)
{
    uint32_t i, k;
    for (k = 0; k < 2u; k++)
        for (i = b0 * CTL; i < b1 * CTL; i++)
            if (a[k][i] != b[k][i])
                return 1;
    return 0;
}
static void step_case(const char *name, int32_t p0, int32_t p1, int spread)
{
    char what[160];
    int32_t pk, j, jb;
    uint32_t settle = spread ? 130u : 100u;             /* blocks: the plain mix lands within ~26 ms, the spread mix (1/8 a block) within ~70 ms */
    render(ra, p0, p0, 60u, spread);
    render(rb, p0, p1, 60u, spread);
    render(rz, p1, p1, 60u, spread);
    pk = peak_of(ra);
    j = jump_of(ra, rb, 0);
    jb = jump_of(ra, rb, 1);
    if (!spread) {                                      /* (the spread mix is no one gain a channel: L = x glm + side gld; its steps are pan_follow's 1/8 of what is left a block, checked by the settle time) */
        snprintf(what, sizeof what, "%s: PAN %d -> %d at block 60: the largest gain jump from one sample to the next is %d/1000 (the un-smoothed step: %d/1000)", name, p0, p1, j,
                 (p1 > p0 ? p1 - p0 : p0 - p1) * 1000 / 64);
        expect(what, j <= 10);
    }
    snprintf(what, sizeof what, "%s: the pan moves (blocks 60..63 differ from both the start pan and the end pan)", name);
    expect(what, differ_in(rb, ra, 60u, 64u) && differ_in(rb, rz, 60u, 64u));
    snprintf(what, sizeof what, "%s: settled: from block %u on bit for bit the render at PAN %d all along", name, settle, p1);
    expect(what, same_from(rb, rz, settle * CTL));
    printf("pan: %s %d -> %d%s: peak %d, largest gain jump %d/1000 a sample, %d/1000 at block boundaries\n", name, p0, p1, spread ? " (spread)" : "", pk, j, jb);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    ra = mmap(0, 3 * sizeof(int32_t[2][NS]), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    rb = ra + 2;
    rz = ra + 4;
    step_case("plain", 0, 40, 0);
    step_case("plain", -30, 0, 0);
    step_case("plain", 63, -64, 0);
    step_case("spread", 0, 40, 1);
    step_case("spread", -30, 0, 1);
    {   /* a silent part takes a new pan at once: its first sounding block is at the pan (no glide from the centre: the render at +40 from the start equals one where +40 was set a block before the notes) */
        render(ra, 40, 40, 60u, 0);
        render(rb, 0, 40, 2u, 0);
        expect("a pan set while the part is silent: the notes start at it, bit for bit", same_from(ra, rb, 0u));
    }
    printf("pan: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
