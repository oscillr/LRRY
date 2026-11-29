/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY: the helper library of the host tests that render sound (dlymod, dlyev, chorusskip, stereochorus, shimmer, duck, velo hook,
 * locut demo): expect(), the DSP reset (dsp_clean), mblk() renders into rec_l / rec_r, peak_of, midi().
 * It has no tests of its own. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif
#include <sys/wait.h>

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    printf("mode: %-104s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
    return ok;
}
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}

/* ------------------------------------------------------------------ the DSP --- */
static int32_t ob[2 * CTL];
#define MAXB (12u * FS / CTL)
static int32_t rec_l[MAXB * CTL], rec_r[MAXB * CTL];   /* a render, both channels */
static uint32_t rec_n;

static void dsp_clean(void)                              /* the DSP as at power-on (silence everywhere) */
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
    vage = 0;                                            /* (the voice clock and the note RAND: from power-on, so two */
    mod_seed = 0x2545F491u;                              /* renders of the same notes are the same) */
    rng_state = 0x1234567u;                              /* (the shared generator: the LFO's S&H draws from it) */
    fm1_in.notes = 0;
    kb_prev = 0;
    kb_layer = 0;
    mi_r = mi_w = 0;
    memset(dly_buf, 0, sizeof dly_buf);
    dlyev_clear();                                       /* (the delay modes' state and the PING-PONG flag: not inside fx) */
    dly_plain_pp = 0;
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    lim_env = lim_env_r = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    memset(&mx_sl, 0, sizeof mx_sl);                     /* (the matrix's source slews and mix ramps, the pan ramps, L/RRY's voice state, BASS MONO, */
    memset(&mx_ok, 0, sizeof mx_ok);                     /*  the chorus and reverb lines: from power-on too, as matrix_pack_test.c and bassmono_test.c clean them) */
    memset(&mod_mixmv, 0, sizeof mod_mixmv);
    memset(&pan_x, 0, sizeof pan_x);
    memset(&pan_gv, 0, sizeof pan_gv);
    memset(lrry_vs, 0, sizeof lrry_vs);
    memset(&bm, 0, sizeof bm);
    memset(aw.lp, 0, sizeof aw - sizeof aw.a);   /* (ANALOG WARMTH, 2026-11-26: its filters from rest, as the bench reset) */
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(cy_lin, 0, sizeof cy_lin);                    /* (CYCLE's per-voice state, the decode cache, the note-start queue, the stage pans' "rendered before") */
    memset(cy_y, 0, sizeof cy_y);
    memset(cy_st, 0, sizeof cy_st);
    lrry_key_ok = 0;
    memset(&lrry_pend, 0, sizeof lrry_pend);
    memset(lrry_pend_note, 0, sizeof lrry_pend_note);
    lrry_ran = 0;
    lrry_prev_c1 = 0;
    host_tracks_init();
    song.playing = 0;
    song.grid = 0;
}
static void mblk(uint32_t n)
{
    while (n--) {
        mix_block(ob, CTL);
        if (rec_n < MAXB * CTL)
            for (uint32_t i = 0; i < CTL; i++) {
                rec_l[rec_n] = ob[2u * i];
                rec_r[rec_n++] = ob[2u * i + 1u];
            }
    }
}
static double dbfs(int32_t a) { return a ? 20.0 * log10((double)a / 32768.0) : -999.0; }
static int32_t peak_of(const int32_t *x, uint32_t n)
{
    int32_t m = 0;
    for (uint32_t i = 0; i < n; i++)
        m = x[i] < 0 && -x[i] > m ? -x[i] : x[i] > m ? x[i] : m;
    return m;
}
static uint32_t vgated(const track_t *t, uint32_t note)   /* voices of t gated on note */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate && t->v[i].note == note;
    return n;
}
static uint32_t gated_any(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate;
    return n;
}
static uint32_t active_any(void)
{
    uint32_t p, i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].active;
    return n;
}
static void midi(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)   /* a USB-MIDI packet, as the IN endpoint queues it */
{
    midi_in_event((st >> 4) | (st | ch) << 8 | d1 << 16 | d2 << 24);
}

