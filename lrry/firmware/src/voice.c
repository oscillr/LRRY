/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]); VPOOL (L/RRY 1.1: 2 x NVOICE, each part its own) of all the parts' voices sound at once: a part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * over one block (stage 4: the envelope goes to 0, the block's amplitude ramp
 * declicks it); one of the part's own is restarted in place, as before. Extra UNISON
 * voices only start when there is room. */
/* L/RRY phase 4.3a: the stereo voice. track_render's voice loop calls it (lrry_voice.c kernel, lrry_param.c decode) and the part's block is stereo
 * (pscr.buf = left, bufR = right) */
#include "lrry_param.c"
#if LRRY_BENCH                                           /* bench: where core 0's time of a block goes (ticks / 8 summed per stage; console `status`: stg_*). Stages in order: pre (events, blk_snap, tcr_begin), ctl (the voices' control
                                                          * work up to the render stage), post (weights, split choice, the post), own (core 0's voices), wait (core 1's job + its sums), pv (the rest of part_voice), fx (part_fx),
                                                          * mix (part_mix + part_end), gat (gather), snd (sends), mst (master + the output stage) */
static uint32_t stg_acc[24], stg_mx[24], stg_last;   /* stg_mx: the longest single block of each stage (console `bench stgmax`, PHASE62: where a note-on's spike is) */
static uint32_t nt_last, nt_mx[8];                       /* PHASE62: the stages of one note-on (console `bench stgmax`, second line) */
#define NT_RESET() (nt_last = TC_TICKS())
#define NT(i) do { uint32_t t_ = TC_TICKS(), d_ = (t_ - nt_last + 4u) >> 3; if (d_ > nt_mx[i]) nt_mx[i] = d_; nt_last = t_; } while (0)
#define STG_RESET() (stg_last = TC_TICKS())
#define STG(i) do { uint32_t t_ = TC_TICKS(), d_ = (t_ - stg_last + 4u) >> 3; stg_acc[i] += d_; if (d_ > stg_mx[i]) stg_mx[i] = d_; stg_last = t_; } while (0)
#else
#define NT_RESET() ((void)0)
#define NT(i) ((void)0)
#define STG_RESET() ((void)0)
#define STG(i) ((void)0)
#endif
#ifndef LRRY_NO_DECODE_CACHE
#define LRRY_NO_DECODE_CACHE 0                          /* 1 (host test only): the decode runs every block, as before the cache (the hashes of tests/lrry_split.sh must be the same) */
#endif
static int16_t lrry_key[EXT_P_LEN] __attribute__((aligned(4)));   /* the t->p the last decode was made from (the decode's cache key) */
static uint8_t lrry_key_ok;
/* PHASE62: t->p and the key compared a word (two values) at a time, four words a round: the compare ran every block (8 us on the unit, one value at a time) */
_Static_assert(EXT_P_LEN % 8 == 0 && __builtin_offsetof(track_t, p) % 4 == 0, "lrry_same reads t->p in words, eight values a round");
static inline uint32_t lrry_same(const int16_t *a, const int16_t *b, uint32_t n)
{
    typedef uint32_t __attribute__((may_alias)) word_t;
    const word_t *x = (const word_t *)a, *y = (const word_t *)b;
    uint32_t i, d = 0;
    for (i = 0; i < n / 2u; i += 4)
        d |= (x[i] ^ y[i]) | (x[i + 1] ^ y[i + 1]) | (x[i + 2] ^ y[i + 2]) | (x[i + 3] ^ y[i + 3]);
    return d == 0u;
}
static inline void lrry_copy(int16_t *dst, const int16_t *src, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        dst[i] = src[i];
}
static lrry_pp_t lrry_pp;                        /* the part's values of this block (lrry_decode; read only while its voices render) */
#if LRRY_PIPELINE
static uint32_t lrry_pp_ver;                     /* PIPELINE: +1 whenever lrry_pp changes (the decode ran, or the stage pans' ramp starts moved): the hand-over copies the patch only when this moved (twocore_run.c tcr_pipe_fill) */
#endif
static lrry_vs_t lrry_vs[NVOICE] __attribute__((section(".pool")));   /* (2026-11-12, 16 voices: in the zeroed pool beside the COMB lines; .bss had no room) one voice's state: written only while that voice renders (4.3b: voices 0-3 and 4-7 on two cores touch disjoint elements) */
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
/* MEASURED COST (owner 2026-11-26, "measured cost": the engine must work on any patch a user makes, so it uses what a voice REALLY costs, not only the fixed table). Every render of a voice is
 * timed on the core that does it (two reads of the free-running clock); the voice keeps its last time, its age and, once settled, a running mean (lrry_vs_t m_*). Core 0 turns these into the
 * sound's figures once a block (lrry_meas_block): a new voice's first and second block on each core, a settled voice; and its own work outside the voices (lrry_meas_fix). The core split
 * (lrry_weights, lrry_fix0) and the NOTES limit (budget.c bd_lr_peak) take them in place of the table where they have them. Macros: core 1 runs only from RAM, no call into the flash */
#ifndef LRRY_MCOST
#define LRRY_MCOST 1                                    /* (0: the figures stay 0 and the table decides, as before: tests/twocore_hal_host.h, whose clock does not run inside a render) */
#endif
#define LRRY_M_SETTLE 3u                                /* renders before a voice's time counts as settled (the probe of 2026-11-26: the first two blocks are dearer, on core 1 about double) */
#define LRRY_VMEAS(core, v_, a_, t_) do { uint32_t q_ = (t_) > 65535u ? 65535u : (t_); (v_)->m_last = (uint16_t)q_; (v_)->m_core = (uint8_t)(core); \
        if ((a_) >= LRRY_M_SETTLE) (v_)->m_ema = (v_)->m_ema ? (uint32_t)((int32_t)(v_)->m_ema + (((int32_t)(q_ * 16u) - (int32_t)(v_)->m_ema) >> 3)) : q_ * 16u; \
        if ((a_) < 65535u) (v_)->m_age = (uint16_t)((a_) + 1u); } while (0)
#if defined(LRRY_BENCH) && LRRY_BENCH
/* (bench probe 2026-11-26, console `bench vage`): each voice's render time by its age (0 1 2 3, 4-7, 8-15, 16-63, 64+), on core 0 and core 1, with the memo misses of lrry_voice */
#define VP_NB 8u
static volatile uint32_t vp_n[2][VP_NB], vp_t[2][VP_NB], vp_mx[2][VP_NB], vp_fm[2][VP_NB], vp_im[2][VP_NB], vp_ps[2][VP_NB][5];   /* vp_ps: the passes' ticks (set-up, 1 oscillators, 2 sources, 3-5 layout, 6 out) */
#define VP_BKT(a) ((a) < 4u ? (a) : (a) < 8u ? 4u : (a) < 16u ? 5u : (a) < 64u ? 6u : 7u)
#define LRRY_VCALL(core, V, call) do { lrry_vs_t *v_ = (V); uint32_t a_ = v_->m_age, b_ = VP_BKT(a_), t_; v_->b_fm = v_->b_im = 0; t_ = TC_TICKS(); call; t_ = TC_TICKS() - t_; \
        { uint32_t e_ = TC_TICKS(), p_; for (p_ = 0; p_ < 5u; p_++) vp_ps[core][b_][p_] += (p_ < 4u ? v_->b_ts[p_] : e_) - (p_ ? v_->b_ts[p_ - 1u] : e_ - t_); } \
        LRRY_VMEAS(core, v_, a_, t_); vp_n[core][b_]++; vp_t[core][b_] += t_; if (t_ > vp_mx[core][b_]) vp_mx[core][b_] = t_; vp_fm[core][b_] += v_->b_fm; vp_im[core][b_] += v_->b_im; } while (0)
#else
#define LRRY_VCALL(core, V, call) do { lrry_vs_t *v_ = (V); uint32_t a_ = v_->m_age, t_ = TC_TICKS(); call; t_ = TC_TICKS() - t_; LRRY_VMEAS(core, v_, a_, t_); } while (0)
#endif
#define LRRY_M_W(tk) (((tk) * 193u + 512u) >> 10)      /* ticks a block -> the split's unit, host instructions a sample (1 us = 24 ticks = 4.526) */
#define LRRY_EMA(e, x, sh) ((e) = (e) ? (uint32_t)((int32_t)(e) + (((int32_t)((x) * 16u) - (int32_t)(e)) >> (sh))) : (x) * 16u)
static uint32_t lrry_m_first[2], lrry_m_second[2], lrry_m_set;   /* the sound's: a voice's first and second render on core 0 / core 1, a settled voice; ticks x 16, 0 = not measured yet */
static uint32_t lrry_m_fix, lrry_m_fixk;               /* core 0's work a block outside the voices' audio (control, hand-over, mix, effects, master) and the voices sounding then */
static uint32_t lrry_m_snd = 0xFFFFFFFFu;              /* the sound the figures belong to (preset, user slot): another sound starts again from the table */
static uint32_t lrry_m_col, lrry_m_own, lrry_m_t0;     /* this block: the ticks in the job's collect (core 0 waits for core 1, or plays its job), in core 0's own voices; the block's start */
/* what the split reads (voice.c lrry_weights, lrry_fix0): the figures HELD, ticks; a held figure follows its measurement only when that has moved more than LRRY_M_HYS away. Without it the
 * running means moved a little every block, the chooser (lrry_pick) chose again every block, and its work (with the hand-over copy) grew from about 4 to 51 us a block (bench 1126-l) */
#define LRRY_M_HYS 288u                                 /* 12 us */
static uint32_t lrry_h_first[2], lrry_h_second[2], lrry_h_set, lrry_h_fix, lrry_h_fixk;
static uint32_t lrry_m_hold(uint32_t h, uint32_t m16)   /* m16: a running mean, ticks x 16 */
{
    uint32_t m = m16 / 16u;
    return !m16 ? 0u : (!h || m > h + LRRY_M_HYS || m + LRRY_M_HYS < h) ? (m ? m : 1u) : h;
}
static void lrry_meas_block(void)                       /* core 0, after the collect: the voices rendered up to now */
{
    uint32_t i, s = 0, n = 0, key = trk.preset | (uint32_t)trk.user << 8;
    if (!LRRY_MCOST)
        return;
    if (key != lrry_m_snd) {
        lrry_m_snd = key;
        lrry_m_first[0] = lrry_m_first[1] = lrry_m_second[0] = lrry_m_second[1] = lrry_m_set = lrry_m_fix = 0;
        lrry_h_first[0] = lrry_h_first[1] = lrry_h_second[0] = lrry_h_second[1] = lrry_h_set = lrry_h_fix = 0;
    }
    for (i = 0; i < NVOICE; i++) {
        const lrry_vs_t *v = &lrry_vs[i];
        if (!trk.v[i].active)
            continue;
        if (v->m_age == 1u)
            LRRY_EMA(lrry_m_first[v->m_core & 1u], v->m_last, 2);
        else if (v->m_age == 2u)
            LRRY_EMA(lrry_m_second[v->m_core & 1u], v->m_last, 2);
        else if (v->m_age > LRRY_M_SETTLE && v->m_ema)
            s += v->m_ema, n++;
    }
    if (n)
        LRRY_EMA(lrry_m_set, s / n / 16u, 3);
    for (i = 0; i < 2u; i++) {
        lrry_h_first[i] = lrry_m_hold(lrry_h_first[i], lrry_m_first[i]);
        lrry_h_second[i] = lrry_m_hold(lrry_h_second[i], lrry_m_second[i]);
    }
    lrry_h_set = lrry_m_hold(lrry_h_set, lrry_m_set);
    {   uint32_t h = lrry_m_hold(lrry_h_fix, lrry_m_fix);
        if (h != lrry_h_fix)
            lrry_h_fix = h, lrry_h_fixk = lrry_m_fixk;  /* (the voices it was measured at, held with it) */
    }
}
#else
#define LRRY_VCALL(core, V, call) call
#endif

/* L/RRY phase 4.3b: the split BY VOICE, DYNAMIC. track_render does the control work of every voice on core 0, in voice order, as before (envelope, glide, pitch, matrix, lrry_voice_ctl: it writes
 * track_t, so it is never split) and leaves each voice's pair of numbers in lrj (what lrry_voice reads: its lrry_vc_t and its vmod_t). The audio work, lrry_voice, is then done by
 * lrry_render_stage: all on core 0 (one core, or core 1 down / late / paused), or split in two sets for this block: the voices that sound are weighed (lrry_weights, an estimate of what each costs) and
 * lrry_split_choose picks the set for core 1 that makes the two cores' loads most equal, keeping a voice where it was unless moving it pays (LRRY_SP.stick). Any voice may go to either core in any
 * block: a voice's audio state (lrry_vs, its COMB lines) is touched by one core at a time, handed over with the job (acquire / release). The sum of the voices is integer addition, so it does not depend on
 * the order or on which core added what: every split gives the same samples. */
#if NVOICE > 8
#define LRRY_C1_MAX 8u                                  /* (bench build, 12 voices: core 1 may get up to 8; the chooser's own max1 stays 6 until a test raises it) */
#else
#define LRRY_C1_MAX 6u
#endif
#define LRRY_C1_MAX_DOC                                  /* the most voices one job carries (the job context holds this many) */
typedef struct {
    lrry_vc_t vc[NVOICE];
    vmod_t m[NVOICE];
    uint32_t mask;                                      /* bit i: voice i renders this block */
} lrry_job_t;
static lrry_job_t lrj;                                  /* core 0's: written by track_render's loop, read by the render stage */
#if LRRY_TWOCORE
/* twocore_run.c (included after this file): the hand-over of a set of voices to core 1 */
#if LRRY_PIPELINE
static uint32_t tcr_pipe_fill(uint32_t ti, uint32_t c1set);   /* the next job's block copy made (1) or refused (0) */
static void tcr_pipe_post(uint32_t n, uint32_t c1set);        /* the job posted */
static void tcr_pipe_collect(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n);   /* the job of the block before closed: its sums into the block before's */
static uint32_t tcr_pending(void);                            /* the block before's job is not closed yet */
static uint32_t tcr_go_post(void);                            /* a job may be posted now (after the block before's job is closed: core 1 still up, not parked, not paused) */
#else
static uint32_t tcr_voices_post(uint32_t ti, uint32_t n, uint32_t c1set);   /* 1: the job was posted */
static void tcr_voices_collect(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n);
#endif
static uint32_t tcr_open_set(void);                     /* the voices of a job that is open (core 1 may still write them), else 0 */
static uint32_t tcr_go_now(void);                       /* a job may be posted this block */
#endif
/* a new voice's audio state is cleared at its note-on (voice_start). While core 1 may still be writing that voice (it is in a job that is open: the job was late), the clear waits: lrry_pend */
static vmask_t lrry_pend; static uint8_t lrry_pend_note[NVOICE];
static void lrry_state_new(uint32_t vi, uint32_t note)
{
#if LRRY_TWOCORE
    if ((tcr_open_set() >> vi) & 1u) {
        lrry_pend |= (vmask_t)(1u << vi);
        lrry_pend_note[vi] = (uint8_t)note;
        return;
    }
#endif
    lrry_pend &= (vmask_t)~(1u << vi);
    lrry_state_clear(&lrry_vs[vi], note);
}

/* ---- the split's estimate and its choice. Tunable: the bench fine-tunes these (a runtime struct, so one build can try values). Units: host instructions a sample, the unit of budget.c's L/RRY rows.
 * w_*: what a voice costs (the same rows as budget.c BD_LR_*, without its margin); ho0 / ho1: what a job costs core 0 (copy + hash) and core 1 (start latency + hash + clear), charged only when core 1 gets
 * voices; stick: a voice is moved to the other core only if that lowers the longer core's load by more than this; max1: the most voices core 1 may get (<= LRRY_C1_MAX); min_total: with fewer sounding
 * voices than this everything stays on core 0. */
typedef struct {
    uint16_t base, osc2, noise, ring, sub, ms, dirt, super_saw, model_x[8];
    uint16_t fa12, fa24, fb_svf, fb_lad, fb_comb;
    uint16_t ho0, ho1, stick;
#if LRRY_PIPELINE
    uint16_t fix, fixk;                                 /* PIPELINE: what core 0 does in a block besides its own voices' audio (the idle mix and the part's fixed work, the hand-over ho0), and the control work of each voice */
#endif
    uint8_t max1, min_total;
} lrry_sp_t;
/* COST-BALANCED SPLIT (branch cores-balance). The numbers are budget.c's measured rows (PHASE62_VOICE_COST_REPORT.md section 10, BD_LR_*) through BD_LR_T (1 us a block = 4.526 units), so the split and the
 * counter use one cost. w_*: a voice's AUDIO work (budget's row less its control share BD_LR_CTL: the control runs on core 0 before the post, for every voice, whoever renders it). ho0: what a job costs core 0
 * BEFORE the post (copy, hash, the split's own work: 42.4 us, BD_LR_HO0); it is not time the two cores work side by side, so it is NOT charged to core 0's side of the balance, only to the question whether a split
 * pays at all (lrry_cost). ho1: core 1's head of its job (1.6 us, BD_LR_HO1), charged to core 1's side. Before: the stale Mac-era rows (a plain voice 280 = 62 us, ho0 40 = 8.8 us, ho1 45) with ho0 on core 0's side. */
/* 2026-11-12 (bench 1112M, FIT-PEAK): core 0's work that fix does not hold: the effect buses and the master stages (budget.c bd_global's fx, the same units), written by the budget's
 * poll (budget.c budget_poll, every frame). fix was measured with them off: with CHORUS / DELAY / REVERB on, the split kept core 0's voices as if they were not there (#03 SAW BASS poly, 4 keys: core 0 61 %,
 * core 1 28 %, a voice shed), while the counter assumed the cores balanced */
static volatile uint16_t lrry_sp_gx;
static lrry_sp_t LRRY_SP = {
    65, 43, 24, 29, 42, 9, 83, 36, {0, 0, 2, 6, 14, 0, 28, 0},    /* budget.c's rows through BD_LR_T (2026-11-27: brought to the 2026-11-23 refit, as the counter has them: base 22.8 us less the control share 8.5, OSC 2 9.6,
                                                         * NOISE 5.3, RING 6.4, SUB 9.2, dirt the mean of the five types 18.4 us; was 106, 38, 33, 16, 48, 63 from the rows before the refit. fb_svf: the mean of LP BP HP NOTCH,
                                                         * 25.7 us, no row of its own) */
    110, 183, 116, 158, 117,                            /* fa12 24.4, fa24 40.5, fb_svf (above), fb_lad 34.9, fb_comb 25.9 us (budget.c BD_LR_FA12 .. BD_LR_FB_COMB; was 98, 194, 229, 90) */
    235, 5, 0,
#if LRRY_PIPELINE
    794, 38,                                            /* fix: 123.5 + 52.0 us (measured fixed work of a block with #03 TEST SAW on the pipelined unit, BD_LR_HO0 as refitted) = 794 units; fixk: BD_LR_CTL 8.5 us = 38 units.
                                                         * (2026-11-12, benches 1112O / 1112P: a refit to the measured core loads (each core's real cost of a voice, core 0's work outside core 1's
                                                         * window) was tried and taken back: SBX 3 keys, effects ON, shed at the chord start in 3 of 4 runs where these values played it clean 3 of 3.
                                                         * The two sounds that still shed here, M1 9 keys and SB 4 keys effects ON, are the counter's: budget.c LRRY_FXCAP) */
#endif
    LRRY_C1_MAX, 1,                                     /* min_total 1 (2026-11-26, bench LRRY-CRACKLE: was 2): a lone voice (MONO, LEGATO, the ARP's one note) may go to core 1 too; with 2 every
                                                         * one-voice patch played on core 0 alone at 90..105 % while core 1 idled (33 of 150 tests missed halves). lrry_cost still keeps it on core 0 when the job does not pay */
};
/* the cost of each voice of the mask, from the patch of the block and the voice's own cutoffs (filters that do not run cost nothing). w[i] for the voices in the mask */
static int16_t lrry_w1d[NVOICE];                       /* MEASURED COST: what voice i costs more (or less) on core 1 than its weight w[i] (core 0); 0 without measurements (and in the tests) */
static void lrry_weights(const lrry_pp_t *P, const lrry_job_t *J, uint16_t *w)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t com = S->base, i, o;
    for (o = 0; o < 2u; o++) {
        uint32_t k, c, on = o == 0u;
        for (k = 0; k < 2u; k++)
            for (c = 0; c < 2u; c++)
                on |= o == 1u && P->tg[LS_O2][k][c] != 0;
        if (o == 1u)
            on |= P->lvq[1][0] != 0 || P->lvq[1][1] != 0;
        if (!on)
            continue;
        com += o ? S->osc2 : 0u;
        com += P->model[o] == LM_SUPER ? (uint32_t)P->sup_n[o] * S->super_saw : S->model_x[P->model[o] & 7u];
    }
    if (P->tg[LS_NOISE][0][0] | P->tg[LS_NOISE][0][1] | P->tg[LS_NOISE][1][0] | P->tg[LS_NOISE][1][1])
        com += S->noise;
    if (P->tg[LS_RING][0][0] | P->tg[LS_RING][0][1] | P->tg[LS_RING][1][0] | P->tg[LS_RING][1][1])
        com += S->ring;
    com += P->sub_g ? S->sub : 0u;
    com += (P->d_type[0] ? S->dirt : 0u) + (P->d_type[1] ? S->dirt : 0u);
    com += P->ms.identity ? 0u : S->ms;
    for (i = 0; i < NVOICE; i++) {
        uint32_t c = com;
        if (!((J->mask >> i) & 1u))
            continue;
        if (J->vc[i].pos_a >= 0)
            c += P->fa_p24 ? S->fa24 : S->fa12;
        if (P->fb_kind != LB_OFF && J->vc[i].pos_b >= 0 && (P->fb_kind != LB_COMB || J->vc[i].comb_d > 0))
            c += P->fb_kind == LB_LADDER ? S->fb_lad : P->fb_kind == LB_COMB ? S->fb_comb : S->fb_svf;
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
        {   /* MEASURED COST: what this voice's render will really cost, on core 0 and on core 1: a settled voice its own mean; a new one the sound's first or second block on each core; in between
             * the sound's settled voice. Rounded to 4 us (96 ticks) so a held chord keeps the same weights and the chooser's answer (lrry_pick) */
            const lrry_vs_t *v = &lrry_vs[i];
            uint32_t a = v->m_age, m0, m1;
            if (a == 0u)
                m0 = lrry_h_first[0], m1 = lrry_h_first[1];
            else if (a == 1u)
                m0 = lrry_h_second[0], m1 = lrry_h_second[1];
            else
                m0 = m1 = lrry_h_set;               /* (a settled voice: the sound's held figure; each voice's own mean moved every block) */
            if (!m0)
                m0 = m1 ? m1 : lrry_h_set;
            if (!m1)
                m1 = m0;
            if (m0) {
                c = LRRY_M_W(m0);
                lrry_w1d[i] = (int16_t)clamp((int32_t)LRRY_M_W(m1) - (int32_t)c, -30000, 30000);
            } else
                lrry_w1d[i] = 0;
        }
#endif
        w[i] = (uint16_t)(c > 65535u ? 65535u : c);
    }
}
/* MEASURED COST: core 0's side of the balance besides its own voices' audio: the table's (its fixed work, the effects and master stages, every voice's control), or what core 0 measured
 * (lrry_m_fix, at lrry_m_fixk voices: the control of each voice more or less) */
static uint32_t lrry_fix0(uint32_t k)
{
#if !LRRY_PIPELINE
    (void)k;
    return 0;                                           /* (the plain runner keeps its balance without it) */
#else
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t m = S->fix + lrry_sp_gx + S->fixk * k;
#if defined(LRRY_TWOCORE) && LRRY_TWOCORE
    if (lrry_h_fix) {
        int32_t f = (int32_t)LRRY_M_W(lrry_h_fix) + ((int32_t)k - (int32_t)lrry_h_fixk) * (int32_t)S->fixk;
        if (f > 0)
            m = (uint32_t)f;
    }
#endif
    return m;
#endif
}
static uint32_t lrry_load(uint32_t mask, uint32_t c1, const uint16_t *w, uint32_t *l0, uint32_t *l1)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t i, a = 0, b = 0;
    for (i = 0; i < NVOICE; i++)
        if ((mask >> i) & 1u) {
            if ((c1 >> i) & 1u)
                b += (uint32_t)((int32_t)w[i] + lrry_w1d[i] > 0 ? (int32_t)w[i] + lrry_w1d[i] : 0);
            else
                a += w[i];
        }
#if LRRY_PIPELINE
    /* PIPELINE: the two cores work side by side the whole block (core 1's voices of block N while core 0 does N-1's mix and master and N+1's control), so core 0's side holds everything core 0 does: its own voices'
     * audio, every voice's control, the idle mix and the part's fixed work, and the hand-over ho0 when there is a job. Core 1's side is its voices and its head. The cycle is the longer side. */
    {
        uint32_t k = (uint32_t)__builtin_popcount(mask);
        a += lrry_fix0(k) - (c1 ? 0u : (uint32_t)S->ho0);
    }
    if (c1)
        b += S->ho1;
#else
    if (c1)
        b += S->ho1;                                    /* (core 0 posts first: its hand-over work ho0 is before the time the cores share, in neither side) */
#endif
    *l0 = a;
    *l1 = b;
    return a > b ? a : b;
}
/* what core 0 spends on the block's voices with the set c1 for core 1: the longer side plus the hand-over ho0 when there is a job; no job: all voices on core 0. A split pays when this is below the no-job value */
static uint32_t lrry_cost(uint32_t mask, uint32_t c1, const uint16_t *w)
{
    uint32_t l0, l1, t = lrry_load(mask, c1, w, &l0, &l1);
#if LRRY_PIPELINE
    return t;                                           /* (ho0 is inside core 0's side) */
#else
    return c1 ? t + LRRY_SP.ho0 : t;
#endif
}
/* The set of voices for core 1. Starts from last block's set (prev) cut to the voices that sound, then moves one voice, or swaps two, while that lowers the longer core's load by more than stick
 * (a move that ties is not taken; the lowest voice number wins among equals). Nothing for core 1 if the split with its hand-over (lrry_cost: the longer side + ho0) is no better than everything on core 0, if fewer than min_total voices sound, or
 * if core 1 would get more than max1. Pure: the same mask, weights and prev give the same set. */
static uint32_t lrry_split_improve(uint32_t mask, const uint16_t *w, uint32_t c1)   /* moves and swaps while they pay */
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t it, i, j, l0, l1;
    for (it = 0; it < 16u; it++) {
        uint32_t best = lrry_load(mask, c1, w, &l0, &l1), bset = c1, cand, v, cur = best;
        for (i = 0; i < NVOICE; i++) {
            if (!((mask >> i) & 1u))
                continue;
            cand = c1 ^ (1u << i);                      /* move voice i to the other core */
            if ((uint32_t)__builtin_popcount(cand) <= S->max1) {
                v = lrry_load(mask, cand, w, &l0, &l1);
                if (v < best) { best = v; bset = cand; }
            }
            for (j = i + 1u; j < NVOICE; j++) {
                if (!((mask >> j) & 1u) || (((c1 >> i) ^ (c1 >> j)) & 1u) == 0u)
                    continue;
                cand = c1 ^ (1u << i) ^ (1u << j);      /* swap i and j (one on each core) */
                v = lrry_load(mask, cand, w, &l0, &l1);
                if (v < best) { best = v; bset = cand; }
            }
        }
        if (bset == c1 || cur - best <= S->stick)
            break;
        c1 = bset;
    }
    return c1;
}
/* (2026-11-27, owner "more voices") the best set for core 1 found by trying every one: with up to LRRY_SPLIT_ALL sounding voices there are at most 2^10 sets, gone through in Gray-code order (each next set
 * moves one voice, so each costs two sums and a compare). The search below (moves and swaps from two starts) ended a few percent off the best in a third of random cases (tests/lrry_split_test.c:
 * up to 6 % more on the longer core); this is the best by construction, and costs no more instructions than that search did. The same rules: at most max1 voices on core 1, last block's set kept
 * while it is within stick of the best (a voice stays where it is unless moving pays), nothing for core 1 when the job does not pay. Pure, as before */
#define LRRY_SPLIT_ALL 10u
static uint32_t lrry_split_all(uint32_t mask, const uint16_t *w, uint32_t prev)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t id[NVOICE], w0[NVOICE], w1[NVOICE], n = 0, i, g, set = 0, cnt = 0, a = 0, b = 0, fix = 0, best, bset = 0, c1, l0, l1;
    for (i = 0; i < NVOICE; i++)
        if ((mask >> i) & 1u) {
            id[n] = i;
            w0[n] = w[i];
            w1[n] = (uint32_t)((int32_t)w[i] + lrry_w1d[i] > 0 ? (int32_t)w[i] + lrry_w1d[i] : 0);   /* (as lrry_load) */
            a += w[i];
            n++;
        }
#if LRRY_PIPELINE
    fix = lrry_fix0(n);
#define LRRY_SA_LOAD(x, y, s) ((x) + fix - ((s) ? 0u : (uint32_t)S->ho0) > (y) + ((s) ? (uint32_t)S->ho1 : 0u) ? (x) + fix - ((s) ? 0u : (uint32_t)S->ho0) : (y) + ((s) ? (uint32_t)S->ho1 : 0u))
#else
#define LRRY_SA_LOAD(x, y, s) ((x) > (y) + ((s) ? (uint32_t)S->ho1 : 0u) ? (x) : (y) + ((s) ? (uint32_t)S->ho1 : 0u))
#endif
    (void)fix;
    best = LRRY_SA_LOAD(a, b, 0u);                     /* (lrry_load of the empty set) */
    for (g = 1; g < (1u << n); g++) {
        uint32_t j = (uint32_t)__builtin_ctz(g);
        set ^= 1u << j;
        if ((set >> j) & 1u)
            a -= w0[j], b += w1[j], cnt++;
        else
            a += w0[j], b -= w1[j], cnt--;
        if (cnt <= S->max1) {
            uint32_t v = LRRY_SA_LOAD(a, b, set);
            if (v < best) {
                best = v;
                bset = set;
            }
        }
    }
#undef LRRY_SA_LOAD
    for (c1 = 0, i = 0; i < n; i++)
        if ((bset >> i) & 1u)
            c1 |= 1u << id[i];
    prev &= mask;
    if ((uint32_t)__builtin_popcount(prev) <= S->max1 && lrry_load(mask, prev, w, &l0, &l1) <= best + S->stick)
        c1 = prev;                                      /* last block's set is as good (within stick): it stays */
    if (c1 && lrry_cost(mask, c1, w) >= lrry_cost(mask, 0, w))
        c1 = 0;                                         /* the job costs core 0 more than it saves: one core plays them all */
    return c1;
}
static uint32_t lrry_split_choose(uint32_t mask, const uint16_t *w, uint32_t prev)
{
    const lrry_sp_t *S = &LRRY_SP;
    uint32_t c1, lpt = 0, l0, l1, all0, a, b, k, o[NVOICE], n = 0, i;
    if ((uint32_t)__builtin_popcount(mask) < S->min_total)
        return 0;
    if ((uint32_t)__builtin_popcount(mask) <= LRRY_SPLIT_ALL)
        return lrry_split_all(mask, w, prev);
    c1 = lrry_split_improve(mask, w, prev & mask);      /* from last block's set */
    for (i = 0; i < NVOICE; i++)                        /* and from scratch: the dearest voice first, each to the core that is less loaded (longest processing time first) */
        if ((mask >> i) & 1u) {
            for (k = n++; k > 0 && w[o[k - 1u]] < w[i]; k--)
                o[k] = o[k - 1u];
            o[k] = i;
        }
#if LRRY_PIPELINE
    a = lrry_fix0(n);                                   /* core 0's load so far: its fixed work, the effects and master stages too (PIPELINE: it works while core 1 does; MEASURED COST: as measured) */
#else
    a = 0;                                              /* core 0's load so far; core 1 starts with its head (ho0 is before the post: not in the balance) */
#endif
    b = S->ho1;
    for (k = 0; k < n; k++) {
        if (a <= b || (uint32_t)__builtin_popcount(lpt) >= S->max1)
            a += w[o[k]];
        else {
            lpt |= 1u << o[k];
            b += (uint32_t)((int32_t)w[o[k]] + lrry_w1d[o[k]] > 0 ? (int32_t)w[o[k]] + lrry_w1d[o[k]] : 0);
        }
    }
    lpt = lrry_split_improve(mask, w, lpt);
    if (lrry_load(mask, lpt, w, &l0, &l1) + S->stick < lrry_load(mask, c1, w, &l0, &l1))
        c1 = lpt;                                       /* the fresh set wins only if it is better by more than stick: a voice keeps its core unless moving it pays */
    all0 = lrry_cost(mask, 0, w);
    if (c1 && lrry_cost(mask, c1, w) >= all0)
        c1 = 0;                                         /* the job costs core 0 more than it saves (few cheap voices): one core plays them all */
    return c1;
}
static uint32_t lrry_prev_c1;                           /* last block's set for core 1 (the chooser keeps voices where they are) */
/* the choice for this block. The chooser is a pure function and its own answer is a fixed point (lrry_split_choose(mask, w, answer) == answer: tests/lrry_split_test.c), so when the sounding voices and
 * their weights are the same as at the last call the answer is the last answer and nothing is computed: a held chord costs a compare of 9 words a block */
static uint32_t lrry_pick(uint32_t mask, const uint16_t *w)
{
    static uint32_t cmask = 0xFFFFFFFFu;
    static uint16_t cw[NVOICE], cgx;
    static int16_t cd[NVOICE];
    static uint32_t cfx;
    uint32_t i, fx = lrry_fix0((uint32_t)__builtin_popcount(mask)), same = mask == cmask && cgx == lrry_sp_gx && cfx == fx;   /* (the effects switched, or core 0's measured work moved: choose again) */
    for (i = 0; i < NVOICE && same; i++)
        same = !((mask >> i) & 1u) || (cw[i] == w[i] && cd[i] == lrry_w1d[i]);
    if (!same) {
        lrry_prev_c1 = lrry_split_choose(mask, w, lrry_prev_c1);
        cmask = mask;
        cgx = lrry_sp_gx;
        cfx = fx;
        for (i = 0; i < NVOICE; i++) {
            cw[i] = ((mask >> i) & 1u) ? w[i] : 0u;
            cd[i] = ((mask >> i) & 1u) ? lrry_w1d[i] : 0;
        }
    }
    return lrry_prev_c1;
}

static uint32_t vage;                                   /* voice ages: one clock for every part */
/* an LFO's WAVE (N_LWAVE) at phase ph; rnd: its S&H value of the cycle */
static int32_t lfo_wave_of(int32_t wave, uint32_t rnd, uint32_t ph)
{
    switch (wave) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

/* the S&H value of a new LFO cycle (the previous value is a part's own state) */
static uint32_t lfo_rand(track_t *t)
{
    return part_rand(t, &t->lfo_rnd);
}

/* LFO 2 (1.2, #154; params.c N_LSYNC): with SYNC on, one cycle lasts the note value of the tempo (fx.c div_samples:
 * BPM, or the external clock's measured tempo while it runs), whatever RATE says (the matrix's RATE too): the phase
 * advances 2^32 x CTL / cycle a block (two 32-bit divides; the 1-bit truncation of 0xFFFFFFFF drifts by less than a
 * millionth of a cycle a cycle). OFF: RATE's table, as before */
static uint32_t div_samples(uint32_t div);         /* (fx.c) */
static __attribute__((noinline)) uint32_t lfo_sync_inc(uint32_t sync)   /* (not inlined: its divides stay out of
                                                                       * the audio ISR's loop over the tracks) */
{
    uint32_t cyc, q, r;
    cyc = div_samples(LSYNC_DIV[sync % NELEM(LSYNC_DIV)]);
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

/* LFO 2's S&H draws: its own xorshift on every part (the shared rng, and so the golden renders, never see LFO 2) */
static uint32_t lfo2_rand(uint32_t s)
{
    s = s ? s : 0x7F4A7C15u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

/* one control tick of an LFO l of track t (L/RRY: LFO 1, t->lfo1, and LFO 2, t->lfo2, share it): r its RATE (WAVE PHS FADE
 * follow), s its SYNC (TRIG POL follow); lfo1: LFO 1's S&H generator, else LFO 2's.
 * LFO 1's numbers are the ones track_lfo_tick made before (the same operations in the same order) */
static void lfo_value(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1);
static void lfo_tick(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1)
{
    const int16_t *p = t->p;
    uint32_t old = l->ph;
    l->ph += p[s] ? lfo_sync_inc((uint32_t)p[s]) : LFO_INC[p[r] & 127];
    if (l->ph < old) {
        l->prev = (int16_t)(l->rnd ? (int32_t)(l->rnd >> 16) - 32768 : 0);   /* (mod.c mod_sh: SLEW glides on from there) */
        l->rnd = lfo1 ? lfo_rand(t) : lfo2_rand(l->rnd);
    }
    lfo_value(t, l, r, s, lfo1);
    if (l->fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[p[r + 3u] & 127] >> 9);
        l->fade = p[r + 3u] ? clamp(l->fade + (step ? step : 1), 0, 32767) : 32767;
    }
}
/* the LFO's value at its phase now (lfo_tick's numbers, the same operations in the same order); also at a note's restart of LFO 1 (trk_note_on_x), so the
 * block that starts the note reads the restarted value, not the one before (owner 2026-12-02 on #105 RIB LADDER: "it's clicking": LFO 1 on AMP, TRIG NOTE: the note's first
 * block read the old value at fade 0, the gate open; the new note then glided into the gate over ~4 ms, a full-level burst before the gate closed) */
static void lfo_value(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1)
{
    const int16_t *p = t->p;
    l->val = lfo_wave_of(p[r + 1u], l->rnd, l->ph);
    if (MXF(t).on && MXF(t).w[lfo1 ? MX_LWAVE : MX_L2WAVE]) {   /* L/RRY MORPH: the other end's WAVE runs too, cross-faded */
        uint32_t x = lfo1 ? MX_LWAVE : MX_L2WAVE;
        l->val += ((lfo_wave_of(MXF(t).b[x], l->rnd, l->ph) - l->val) * (int32_t)MXF(t).w[x]) >> 15;
    }
    if (p[s + 2u])                                      /* UNI: 0..+1 (the depths reach as far, one way only) */
        l->val = (l->val + 32768) >> 1;
    {                                                   /* L/RRY 1.1 LFO LEVEL (X_LFO1LVL / X_LFO2LVL, 0..127, 127 = full): the LFO's master depth, applied where the value is made so that every reader (the DEST depths, the matrix source, the TWIN depth, the meter) sees it; 127 skips this, the value as before */
        int32_t lv = XV(t, lfo1 ? X_LFO1LVL : X_LFO2LVL);
        if (lv < 127)
            l->val = mulq15(l->val, lv < 0 ? 0 : lv * 258);
    }
    if (BYP(t, lfo1 ? BY_LFO1 : BY_LFO2))               /* L/RRY 1.1 BYPASS: the LFO keeps running (in step when it comes back) but sends 0 */
        l->val = 0;
}
static void track_lfo_tick(track_t *t) { lfo_tick(t, &t->lfo1, P_LRATE, P_LSYNC, 1); }

static uint8_t bnotes;                            /* L/RRY NOTES budget (budget.c budget_poll): the notes of the part, 0: none yet (the budget is not asked) */
static uint8_t bnotes1;                           /* L/RRY 1.1 item 90: the one-core numbers, always (bnotes holds the two-core ones while that rule is in force) */
static volatile uint8_t bd_one_now;                     /* L/RRY 1.1 item 90: 1 = the audio plays the part on core 0 alone right now (core 1 down, paused, or a flash park: twocore_run.c tcr_begin sets it
                                                         * every block): the note-on path and the counter use bnotes1. 0 in every one-core build */
#define VPOOL NVOICE                                    /* the voices that may sound at once; the NOTES budget holds the CPU */
/* voices the part may use (POLY and UNISON): its NOTES (budget.c), else all of them; a new note over it steals within the part */
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t b = bd_one_now ? bnotes1 : bnotes;
#if LRRY_NOLIMIT                                        /* bench1: no budget gate: the pool only */
    (void)b;
    return NVOICE;
#endif
    return b && b < NVOICE ? b : NVOICE;
}
/* the voices the screen promises part t (ui_draw.c head_notes): trk_nvoice's own rule without the bench's open gate. In every build but a LRRY_NOLIMIT bench build it IS
 * trk_nvoice; in such a build the audio plays past it (the bench measures beyond the limit) but the number shown stays the real one (owner 2026-11-11: the number is
 * always real, on every build he plays) */
static uint32_t trk_nvoice_shown(const track_t *t)
{
    uint32_t b = bd_one_now ? bnotes1 : bnotes;
    return b && b < NVOICE ? b : NVOICE;
}

/* the part's voice mode: P_VOICE */
static uint32_t trk_vmode(const track_t *t)
{
    return (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
static uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t i, n = 0;
    {
for (i = 0; i < NVOICE; i++)
            n += trk.v[i].active && trk.v[i].stage != 4u;
}
    return n;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change).
 * Returns its index, *pp its part; NVOICE = none */
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t i, best = NVOICE, cat = 4;
    {
        track_t *t = &trk;
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE;
        if (!(soft && t == self)) {
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u)
                continue;
            if (!v->gate)
                c = 1;                                  /* released */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 3;                                  /* held, not the bass */
            else
                continue;
            if (c < cat || (c == cat && v->age < (*pp)->v[best].age)) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
        }
    }
    return best;
}

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
static void voice_kill(voice_t *v)                      /* fade out over the next block (env_tick stage 4) */
{
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
}

/* L/RRY NOTES budget (budget.c): a part whose number dropped while its notes sounded (an item was switched on) keeps them until its next note-on; then the
 * voices above its number fade out (voice_kill: the one-block fade, never a cut), so a part never sounds more than part_notes() voices past that note.
 * Only while the budget is on (bnotes set by budget_poll); a part within its number loses nothing */
static void voice_trim(track_t *t)
{
    uint32_t i, np;
    if (!bnotes)
        return;
    np = trk_nvoice(t);
    for (i = np; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u)
            voice_kill(&t->v[i]);
}

#if LRRY_TWOCORE
/* L/RRY TWO-CORE stage 1 (twocore_run.c tc_trim_poll): the jobs paused or core 1 stopped, so the part plays alone. Voices above the part's number fade out AT ONCE
 * (voice_kill: the one-block fade), the released ones first (the oldest), then the oldest held: not at the next note-on as voice_trim does. Only while the budget is on
 * (bnotes set); called by the audio interrupt at a block's start for a part core 1 does not hold. Returns how many it faded. In stage 1 the numbers are the
 * one-core ones, so a part within its number loses nothing */
static uint32_t voice_trim_now(track_t *t)
{
    uint32_t i, np, n = 0, k = 0;
    if (!bnotes)
        return 0;
    np = trk_nvoice(t);
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].stage != 4u;
    for (; n > np; n--, k++) {
        voice_t *best = 0;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &t->v[i];
            if (v->active && v->stage != 4u && (!best || (!v->gate && best->gate) || (!v->gate == !best->gate && v->age < best->age)))
                best = v;
        }
        if (!best)
            break;
        voice_kill(best);
    }
    return k;
}
#endif

/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    if (voices_busy() < VPOOL)
        return 1;
    k = voice_victim(t, soft, &vp);
    if (k == NVOICE)
        return !soft;                                   /* hard: over the budget (cannot happen: each of the
                                                         * one part protects one voice at most) */
    voice_kill(&vp->v[k]);
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);                               /* its budget was taken before this block */
    return v;
}

/* POLY allocation (within the voice cap): the same note again reuses its voice.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    NT(2);
    voice_trim(t);
    NT(2);
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note)
            return voice_reuse(t, &t->v[i]);
        nfree += !t->v[i].active;
    }
    NT(2);
    if (nfree && voices_busy() >= VPOOL) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t)
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k < NVOICE)
            voice_kill(&vp->v[k]);
    }
    if (t->p[P_GLIDE]) {                                /* (T0227, owner: the stored VOICE ALLOCATION is ignored: ROTATE always; with GLIDE the free voice nearest in pitch, as ever) */
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)                             /* the lowest held note is protected */
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)                             /* oldest released (not one fading out for another part) */
        if (!t->v[i].gate && t->v[i].stage != 4u && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    if (best == np)
        for (i = 0; i < np; i++)                         /* oldest held, not the bass */
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

/* glide: RATE = a fixed speed, TIME = the same time for any interval */
static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = d < 0 ? -d : d;
        v->gstep = d / ticks > 0 ? d / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

static void cycle_start(track_t *t, voice_t *v, int sounding);   /* (cycle.c) */
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    int sounding = v->active && v->stage != 0;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, glide);
    v->apitch = t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch16;   /* ARP TARGET: at the arp's note now */
    v->again = v->again1 = t->atg_vel * 258;
    v->stage2 = 1;                                      /* ENV 2 (L/RRY): an attack, from where it is (as ENV) */
    NT(3);
    cycle_start(t, v, sounding);                        /* CYCLE: a rise, from where the generator stands (cycle.c) */
    NT(4);
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->env2 = 0;
        v->vg_out = accent_gain(v->vel);                /* (a new voice starts silent: its accent from its first block, nothing to glide) */
    }                                                   /* sounding: the attack starts from the current level */
    v->lraw = (uint8_t)!sounding;                       /* (owner 2026-11-27: a new note starts from LFO 1's restart, not from where the smoothed value still is; a sounding voice keeps the glide) */
    NT(5);
    if (!sounding)                                      /* L/RRY: a new voice starts from rest; a retrigger or steal keeps its phases and filter states (resetting them clicks) */
        lrry_state_new((uint32_t)(v - t->v), note);
}

/* MONO / LEGATO / UNISON: one note on one voice (UNISON: the part's voices, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;
    voice_trim(t);
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);      /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

static void trk_note_on_x(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = trk_vmode(t);
    if (t->p[P_MUTE])
        return;
    mod_note(t, note, vel);                             /* the matrix's VEL / KEY / RAND */
    NT(1);
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any && !t->arp_ph) {                       /* fresh phrase: the LFO restarts at PHS only with TRIG NOTE (FREE, the default since 0.2.2, never restarts the phase), and its FADE starts over with either (an arp is one phrase: its steps after the first are not fresh) */
        if (!t->p[P_LTRIG])
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        t->lfo_fade = t->p[P_LFADE] ? 0 : 32767;   /* (FADE 0: full at once, as lfo_tick makes it; was 0 for the note's first block: the gate open) */
        if (!t->p[P_LTRIG])
            lfo_value(t, &t->lfo1, P_LRATE, P_LSYNC, 1);   /* (2026-12-02: the restarted value for the note's first block, lfo_value) */
        if (!t->p[P_L2TRIG])                            /* L/RRY: LFO 2 the same */
            t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25;
        t->lfo2.fade = 0;
    }
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        NT(2);
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

/* a note-on of part t: what the voice and the engine read as it starts (DTUNE, LFO PHASE, GLIDE, an engine's note-on
 * values) with the MORPH fader's values (morph.c), as its block will have them */
static void trk_note_on_now(track_t *t, uint32_t note, uint32_t vel)
{
    int mo;
    NT_RESET();
    mo = morph_begin(t, 0);
    NT(0);
    trk_note_on_x(t, note, vel);
    NT(6);
    if (mo)
        morph_end(t);
    NT(7);
}

/* NOTE-START STAGGER (L/RRY 1.1 item 144; owner: internal, not a setting). A burst of new voices in ONE block (a chord, several keys or MIDI notes at once)
 * is what made core 1's job late on the unit (HANDOFF item 129 / 139: every POLY-MAX failure at 7..8 voices a part came 7..15 ms into the note-on burst; the
 * steady load at the same count was fine). So a POLY part starts at most VS_MAX voices in one block; the next note-ons of that block wait in the part's queue
 * (vs_q, in order) and start in the following blocks, VS_MAX a block (vs_block, at the head of events_block): 8 voices at once start 2 + 2 + 2 + 2, the last
 * 3 blocks (2.18 ms) late; a pair starts as before, a third tone (a triad's top) 1 block (0.73 ms) late; a single key is never held back unless a burst is still
 * waiting. VS_MAX = 2 (was 3 in test8 / BENCHV6, item 144; scratch probe of item 144) costs ~940..2000 host instructions for the
 * note-on itself (0.15..0.35 of one voice's block) and its first blocks render within +-2 % of the steady ones, so the unit's burst is not the start code
 * but the fresh voices' first blocks (cache, inferred from v4: +60..+360 us over steady at 8 voices = ~7..45 us a fresh voice); 2 fresh voices a block keeps a
 * part's burst well below what POLY-MAX showed clean at 6 voices starting together (a triad's third tone is one block late). A test build may set another.
 * Only POLY parts are held back (MONO / LEGATO / UNISON: one note-on is one gesture; UNISON's voices start together as before, they are counted), and only a
 * note that starts a voice from rest: a re-strike of a note the part sounds already (an arp or sequencer step on a held chord) restarts its voice in place
 * with its states kept, as cheap as any note-on, so it plays at once and is not counted.
 * The queue lives in events_block's context only: every note-on and note-off of a part comes from there (keys, MIDI, arp, sequencer, STRUM, an engine
 * one core). A note-off of a waiting note cancels it (trk_note_off), a panic / STOP ALL / MODE change empties it (trk_all_off). Starting later through
 * trk_note_on_x, a waiting note meets the voice cap, stealing and the NOTES budget exactly as one played then would. */
#ifndef VS_MAX
#define VS_MAX 1u                                       /* new voices a part starts in one block (2026-11-12: 1, since 2026-11-03: bench 1112F/G, a 1 .. 1.5 ms gap at the start of
                                                         * a 4 to 6 voice chord of a heavy sound at 2 a block; L/RRY's voices are dear) */
#endif
#define VS_QN 16u                                       /* note-ons a part may hold back (full: the next one starts at once; nothing is ever dropped) */
typedef struct { uint8_t note, vel; } vs_ent_t;
static vs_ent_t vs_q[VS_QN];
static uint8_t vs_qn, vs_n;                 /* waiting; started this block */
static uint32_t vs_held;                                /* note-ons held back since power-on (tests, console) */
/* note sounds on part t already (a re-strike: voice_alloc restarts that voice in place, its states kept: no start from rest, nothing to stagger) */
static int vs_sounding(const track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t);
    for (i = 0; i < np; i++)
        if (t->v[i].active && t->v[i].stage != 4u && t->v[i].note == note)
            return 1;
    return 0;
}
static void trk_note_on_1(track_t *t, uint32_t note, uint32_t vel)
{
    if (!t->p[P_MUTE] && !(trk_vmode(t) == V_POLY && vs_sounding(t, note))) {
        if (trk_vmode(t) == V_POLY && (vs_qn || vs_n >= VS_MAX) && vs_qn < VS_QN) {
            vs_ent_t *e = &vs_q[vs_qn++];         /* (in order behind the ones already waiting) */
            e->note = (uint8_t)note;
            e->vel = (uint8_t)vel;
            vs_held++;
            return;
        }
        vs_n = (uint8_t)(vs_n + (trk_vmode(t) == V_UNISON ? trk_nvoice(t) : 1u));
    }
    trk_note_on_now(t, note, vel);
}
/* a block starts (seq.c events_block, before its keys, MIDI, arp and steps): the counts start again, the waiting note-ons start, VS_MAX a part, oldest first */
static __attribute__((noinline)) void vs_block(void)
{
    uint32_t i, k;
    {
        track_t *t = &trk;
        vs_n = 0;
        for (k = 0; k < vs_qn && vs_n < VS_MAX; k++) {
            vs_n++;
            trk_note_on_now(t, vs_q[k].note, vs_q[k].vel);
        }
        for (i = 0; k + i < vs_qn; i++)
            vs_q[i] = vs_q[k + i];
        vs_qn = (uint8_t)i;
    }
}
/* a note-off: the same note waiting in part t's queue never starts */
static void vs_cancel(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < vs_qn; i++)
        if (vs_q[i].note != note)
            vs_q[k++] = vs_q[i];
    vs_qn = (uint8_t)k;
}

/* L/RRY step 5, SPEC 5b.1 LAYER: nothing here. midi_play / midi_release: each part's own input_on / input_off, chord and arp), so every part sounds what its own arp
 * (or its direct play) asks, one voice per note from the shared budget (NVOICE) */
#define trk_note_on trk_note_on_1
static void trk_note_off_1(track_t *t, uint32_t note);
#define trk_note_off trk_note_off_1

static void trk_note_off_1(track_t *t, uint32_t note)
{
    uint32_t i, mode = trk_vmode(t);
    vs_cancel(t, note);                                 /* (item 144: held back by the start limit: it never starts) */
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)                        /* a fallback above already has its new pitch */
        if (t->v[i].note == note && t->v[i].gate) {
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
}

static void trk_all_off_1(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = !t->v[i].active ? 0 : t->v[i].stage == 4u ? 4 : 3;   /* (item 135: a voice already fading out (voice_kill: STOP ALL, CC120, a steal, the NOTES trim) keeps
                                                                             * its one-block fade; made a release it sounded on for its whole RELEASE, e.g. STOP ALL and a load in one block) */
    }
    t->nmono = 0;
    t->mono_note = 0;
    vs_qn = 0;                             /* (item 144: nothing held back by the start limit starts after it) */
}
#define trk_all_off trk_all_off_1

/* ENV SYNC (1.5, #175; P_ESYNC, params.c ESYNC_NAMES): ATK DEC REL as note values of the tempo (BPM, or the external
 * clock's measured tempo: fx.c beat_samples, as LFO 2 SYNC). The part's three steps, made once a block before its
 * voices, as gen_tables.py makes ENV_LIN / ENV_EXP for a time in ms:
 * the attack's linear step 2^24 CTL / T (rounded), the decay's and release's 1 - e^-x (x = 4.6 CTL / T: ~99 % of the way
 * after T), here as x - x^2/2 + x^3/6 - x^4/24 (x <= 0.33 at the shortest, 1/64T at 240 BPM: under 0.04 % off). The
 * coefficient is Q16 as ENV_EXP's: past ~2 s it is a few units, the time within half of one (4BAR at 90 BPM: 2.5 %).
 * Value 0 (and a time below a block) takes the tables' 0, as with SYNC OFF. OFF: the tables' values, as before (looked
 * up once a block here instead of once a voice in env_tick: the same numbers) */
static uint32_t beat_samples(void);                /* (fx.c) */
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
/* t->esk[3]: ATK's step, DEC's and REL's coefficient (Q16): the part's, this block (env_tick); t->esk2[3] .. ENV 2's (L/RRY, env2_tick; made only while the matrix reads it).
 * Fields of track_t */
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;   /* T: samples */
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;                        /* 4.6 CTL (CTL 32), Q16, rounded */
    if (x > 49152u)                                     /* (below ~200 samples: 0.75, the series 0.3 % low) */
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
/* the steps of the envelope whose ATK DEC REL are ids a, d, r of t into k (ENV 1: P_ATK..; L/RRY's ENV 2: P_E2ATK..) */
static void esync_coefs(const track_t *t, uint32_t a, uint32_t d, uint32_t r, uint32_t *k)
{
    const int16_t *p = t->p;
    if (p[P_ESYNC]) {
        uint32_t q = beat_samples();
        k[0] = esync_one(q, p[a], 0);
        k[1] = esync_one(q, p[d], 1);
        k[2] = esync_one(q, p[r], 2);
    } else {                                            /* OFF: the tables, as always */
        k[0] = ENV_LIN[p[a] & 127];
        k[1] = ENV_EXP[p[d] & 127];
        k[2] = ENV_EXP[p[r] & 127];
    }
}
static __attribute__((noinline)) void esync_coef(const track_t *t)   /* (not inlined: its divides stay out of the
                                                                    * audio ISR's loop over the voices) */
{
    esync_coefs(t, P_ATK, P_DEC, P_REL, ((track_t *)t)->esk);
}
static __attribute__((noinline)) void esync2_coef(const track_t *t)
{
    esync_coefs(t, P_E2ATK, P_E2DEC, P_E2REL, ((track_t *)t)->esk2);
}

#include "cycle.c"                                      /* the CYCLE envelope (cloud job F): cycle_start, cycle_tick, cycle_value */
/* ENV 2 (L/RRY, SPEC 2.4): a second ADSR per voice, ENV 1's stages and times (ENV SYNC too: esync2_coef): the filter
 * envelope of the classic arrangement (ENV 2 DEST: FLT, SHP, track_render) and a matrix source (mod.c MS_ENV2). It follows the gate: an attack as the voice starts (voice_start; a legato note keeps it), the
 * release from its level when the key is let go; at 0 it stays there. It never ends the voice (ENV 1 does). Ticked once
 * per control tick of a voice while an active matrix slot reads it (mod.e2) or an ENV 2 DEST depth is set: otherwise no
 * cost, no change to the sound */
static void env2_tick(const track_t *t, voice_t *v)
{
    int32_t sus = (int32_t)t->p[P_E2SUS] << 17;         /* Q24 */
    if (!v->gate && v->stage2 && v->stage2 < 3u)
        v->stage2 = 3;
    switch (v->stage2) {
    case 1:
        v->env2 += (int32_t)t->esk2[0];
        if (v->env2 >= (1 << 24)) {
            v->env2 = 1 << 24;
            v->stage2 = 2;
        }
        break;
    case 2:
        v->env2 += mulq16(sus - v->env2, t->esk2[1]);
        break;
    case 3:
        v->env2 -= mulq16(v->env2, t->esk2[2]);
        if (v->env2 < (1 << 12)) {
            v->env2 = 0;
            v->stage2 = 0;
        }
        break;
    default:
        v->env2 = 0;
        break;
    }
}

/* ANALOG DRIFT (owner 2026-11-26, from DUELL 1.4 voice.c, unchanged in its sound): ROUTING K3, the patch's P_DRIFT, 0..127; 0 = not run (every path as before, bit for bit).
 * Each voice its own small tuning, filter cutoff and envelope times, fixed for the note (from the note's random v->mrnd and the voice's slot), like the voice cards of the old
 * polysynths, and a slow wander of the tuning (value noise per voice: a new target every 0.74 .. 1.1 s, a smoothstep between). At 127: tuning +-6 cents fixed and +-6 cents
 * wandering, cutoff +-10 % (+-320 in the Q8 dial), envelope times +-16 %. No state per voice: the part's block clock drift_clk and hashes. The tuning goes into the voice's
 * fine factor (m.fine), the cutoff into m.cutoff (MULTI FILTER's routes), the times into env_tick (the AMP ENV's ATTACK step, DECAY and RELEASE coefficients, about / factor) */
static uint32_t drift_clk;
static inline uint32_t dr_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
static inline int32_t dr_s(uint32_t x) { return (int32_t)(dr_hash(x) >> 16) - 32768; }   /* -32768 .. 32767 */
static inline uint32_t dr_sc(uint32_t a, uint32_t k) { return (a >> 12) * k + (((a & 4095u) * k) >> 12); }   /* a x k / 4096 without overflow (k < 8192) */
/* voice v (slot `slot`) this block at DRIFT amt (1..127): *fine (1/4096 of the increment), *cut (Q8 dial), *ef (the envelope times' factor, Q12). (DUELL's part index ti is 0: one part) */
static __attribute__((noinline)) void drift_voice(const voice_t *v, uint32_t slot, int32_t amt, int32_t *fine, int32_t *cut, int32_t *ef)
{
    uint32_t s = ((uint32_t)(uint16_t)v->mrnd << 8 | slot << 1) * 0x9E3779B9u, vs = slot * 2u;
    uint32_t len = 1024u + (dr_hash(vs + 7u) & 511u), tt = drift_clk + (dr_hash(vs + 101u) & 1023u);
    uint32_t k = tt / len, x = ((tt - k * len) << 12) / len, sm = (((x * x) >> 12) * (3u * 4096u - 2u * x)) >> 12;
    int32_t a = dr_s(vs * 0x85EBCA6Bu + k * 0xC2B2AE35u), b = dr_s(vs * 0x85EBCA6Bu + (k + 1u) * 0xC2B2AE35u);
    int32_t w = a + (((b - a) * (int32_t)sm) >> 12);
    *fine = (dr_s(s + 1u) + w) * amt * 14 / 4161536;    /* (+-65536 x 127 x 14 / (32768 x 127): +-28, 1 cent = 2.367) */
    *cut = dr_s(s + 2u) * amt * 320 / 4161536;
    *ef = 4096 + (dr_s(s + 3u) >> 2) * amt * 655 / 1040384;   /* (+-0.16 x 4096) */
}

/* one control tick (CTL samples) of the amplitude envelope; returns Q15. ef: ANALOG DRIFT's factor of the times (Q12; 4096: none, the steps as ever) */
static int32_t env_tick(track_t *t, voice_t *v, int32_t ef)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17;              /* Q24 */
    switch (v->stage) {
    case 1:
        v->env += (int32_t)(ef == 4096 ? t->esk[0] : dr_sc(t->esk[0], (uint32_t)(8192 - ef)));   /* ATK's step (esync_coef: the table's, or ENV SYNC's; ANALOG DRIFT: about / ef) */
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, ef == 4096 ? t->esk[1] : dr_sc(t->esk[1], (uint32_t)(8192 - ef)));
        break;
    case 3:
        v->env -= mulq16(v->env, ef == 4096 ? t->esk[2] : dr_sc(t->esk[2], (uint32_t)(8192 - ef)));
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: this block fades it */
        v->env = 0;
        v->stage = 0;
        v->active = 0;
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

/* ARP TARGET (SPEC 2.3, seq.c atg_fire): the voice's arp pitch towards the arp's note now (the root's while there is none),
 * with the part's GLIDE as a note's (RATE: GLD's speed; 0: a jump), as the offset adelta over the root's pitch16 (so
 * TUNE, bend, LFO, ENV and the matrix move both alike); its level towards the step's gate (velocity, 0 off) in ~3 ms */
static __attribute__((noinline)) void atg_voice(const track_t *t, voice_t *v, vmod_t *m)
{
    int32_t want = t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch_cur, d = want - v->apitch, g;
    if (d && !t->p[P_GLIDE]) {
        v->apitch = want;
    } else if (d) {
        int32_t st = (int32_t)(ENV_LIN[t->p[P_GLIDE] & 127] >> 14);
        if (st < 1)
            st = 1;
        v->apitch += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
    }
    m->adelta = v->apitch - v->pitch_cur;
    g = t->atg_vel * 258 - v->again1;                   /* (2026-11-26, owner "smooth ARP TARGET": two smoothing stages, a quarter a block each (about 3 ms each). One stage opened a gate with a
                                                         * jump of a quarter of its level in the first block, a corner that clicked (#11 ONE WITNESS, ARP TARGET SUB; the clean-play seed 889790868);
                                                         * two start and end at rest, the same speed overall) */
    v->again1 += g > -4 && g < 4 ? g : g / 4;
    g = v->again1 - v->again;
    v->again += g > -4 && g < 4 ? g : g / 4;
    m->again = v->again;
}

/* FILTER A, the multimode filter (lrry_voice.c lrry_fa_*; the numbers of 0.2.9's MULTIMODE FILTER): K1 CUT (P_FREEA, 0..UF_STEPS: 30 Hz .. 16 kHz), K2 RES
 * (P_FREEB), K3 MODE (P_FREEC: 0 LP, 64 BP, 127 HP and every blend between), K4 SLOPE (P_FREED: 12 dB or 24 dB). The EFFECTIVE cut = CUT + every cutoff
 * route + KEY TRK (core.h UF_KT), per voice and block, clamped to 0..UF_STEPS. Within the last 4 dial steps at an end (UF_KZ) the share that end closes fades
 * to 0, so a filter fully closed is silent. The constants below are also the response picture's (ui_graph.c) */
#define UF_TOP (UF_STEPS << 8)                          /* the open end, Q8 dial steps */
#define UF_KZ (4 << 8)                                  /* the kill zones: 4 dial steps (= 1.0 in Q10, the weights' unit) */
#define UF_K(res) (8192 - (res) * 7600 / 127)           /* damping, Q12: 12 dB. 2.0 down to 0.145 */
#define UF_K24A 7568                                    /* 24 dB: the first stage's (1.848), the second's from 0.765 down with RES */
#define UF_K24B(res) (3135 - (((res) * 2731) >> 7))   /* (0.765 down to 0.104) */
/* MASTER TUNE (L/RRY 0.2.22): G_TUNE is the frequency of A4 in 0.1 Hz (TUNE_MIN 4153 .. TUNE_MAX 4662, TUNE_DEF 4400 = 440.0 Hz); a value outside the range (an older
 * project's cents, a stray write) reads as 440.0. The offset 1200 log2(f / 440) is worked out ONCE, when the value changes (tune_get: the last value is kept), in the form
 * the voice already adds: whole 1/16 semitones (*u) and a rest in 1/4096 of the increment (*f; 1 ct = 2.367), both towards zero as the cents were. log2 by repeated squaring
 * (Q30, 24 bits), integers only. The rest is on the 1/4096 grid, so the pitch is within 0.21 ct of the exact one (440.0 is exactly 0 / 0: the sound of TUNE 0). */
static int16_t tune_key = TUNE_DEF;
static int16_t tune_u, tune_f;
static void tune_get(int32_t *u, int32_t *f)
{
    int32_t g = song.g[G_TUNE];
    if (g != tune_key) {
        int32_t su = 0, sf = 0;
        if (g >= TUNE_MIN && g <= TUNE_MAX && g != TUNE_DEF) {
            uint64_t x = ((uint64_t)(g > TUNE_DEF ? g : TUNE_DEF) << 30) / (uint64_t)(g > TUNE_DEF ? TUNE_DEF : g);   /* the ratio >= 1, Q30 */
            uint32_t l = 0, i, w, r;
            for (i = 0; i < 24u; i++) {
                x = (x * x) >> 30;
                l <<= 1;
                if (x >= (2ull << 30)) {
                    x >>= 1;
                    l |= 1u;
                }
            }
            w = l * 192u;                              /* 1/16 semitones, Q24 (a 1/16 semitone = 6.25 ct) */
            r = (uint32_t)((((uint64_t)(w & 0xFFFFFFu)) * 14794u / 1000u + (1u << 23)) >> 24);   /* the rest: 6.25 ct x 2.367 = 14.794 per 1/16 semitone */
            su = (int32_t)(w >> 24);
            sf = (int32_t)r;
            if (g < TUNE_DEF)
                su = -su, sf = -sf;
        }
        tune_key = (int16_t)g;
        tune_u = (int16_t)su;
        tune_f = (int16_t)sf;
    }
    *u = tune_u;
    *f = tune_f;
}

/* voices first..last-1 of the mask, from lrj: the kernel adds each pair to out / outR */
static void lrry_render_set(uint32_t ti, uint32_t set, int32_t *out, int32_t *outR, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (((lrj.mask & set) >> i) & 1u)
            LRRY_VCALL(0, &lrry_vs[i], lrry_voice(&lrry_pp, &lrj.vc[i], &lrry_vs[i], &lrj.m[i], out, outR, n));
}
#if LRRY_PIPELINE
/* L/RRY cores-pipeline: THE VOICE SUM IS ONE BLOCK LATE, in every mode (one core, two cores, core 1 paused, parked, failed), so a switch between modes never changes the latency: nothing is inserted or dropped.
 * Block N's voices are rendered (core 0's share into lrry_pl[cur], core 1's by the job posted here) and handed to the rest of the part (insert, mix, gather, master) in block N+1: out of this call comes
 * block N-1's sum. The job of block N-1 is closed here first (twocore_run.c tcr_pipe_collect: its sums added to block N-1's), before this block's job is posted, so core 1 runs block N's voices while core 0 does
 * the rest of block N (mix, master, the DAC write), block N+1's events and control. Returns the voice count to report (the part sounds when block N-1 had voices) */
static int32_t lrry_pl[2][2][CTL];                      /* [buffer][left, right][frame]: core 0's own sums of a block (+ core 1's, added at the collect) */
/* the stage pans' ramp starts = the pans of this block (the decode was cached): the same assignments as the plain build, and the version moves only if one of them changed a value */
static void lrry_pp_ramps(lrry_pp_t *pp, uint32_t ti)
{
    if (pp->pa0.g != pp->pa.g || pp->pa0.side != pp->pa.side || pp->pa0.c != pp->pa.c || pp->pb0.g != pp->pb.g || pp->pb0.side != pp->pb.side || pp->pb0.c != pp->pb.c ||
        pp->pd0[0].g != pp->pd[0].g || pp->pd0[0].side != pp->pd[0].side || pp->pd0[0].c != pp->pd[0].c || pp->pd0[1].g != pp->pd[1].g || pp->pd0[1].side != pp->pd[1].side ||
        pp->pd0[1].c != pp->pd[1].c || pp->d_ramp || pp->d_dry0[0] != pp->d_dry[0] || pp->d_dry0[1] != pp->d_dry[1])
        lrry_pp_ver++;
    pp->pa0 = pp->pa; pp->pb0 = pp->pb; pp->pd0[0] = pp->pd[0]; pp->pd0[1] = pp->pd[1]; pp->d_ramp = 0;
    pp->d_dry0[0] = pp->d_dry[0]; pp->d_dry0[1] = pp->d_dry[1];   /* (DIRT DRY's ramp done: owner 2026-11-25) */
}
static uint32_t lrry_pl_nr[2];                          /* the voices each buffer holds */
static uint32_t lrry_pl_cur;
static uint32_t lrry_render_stage(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n, uint32_t nr)
{
    int32_t *cl = lrry_pl[lrry_pl_cur][0], *cr = lrry_pl[lrry_pl_cur][1], *pl = lrry_pl[lrry_pl_cur ^ 1u][0], *pr = lrry_pl[lrry_pl_cur ^ 1u][1];
    uint32_t open, c1 = 0, c1pre = 0, prep = 0, i, ret;
#ifdef LRRY_MASK_HOOK
    LRRY_MASK_HOOK(ti, &lrj.mask);                      /* (a test may silence voices in chosen blocks; not defined in the firmware) */
#endif
#ifdef LRRY_STAGE_HOOK
    LRRY_STAGE_HOOK(0);                                 /* (a test acts here as the main loop could between two blocks: not defined in the firmware; the same at 1 and 2) */
#endif
    if (!nr && !lrj.mask && !lrry_pl_nr[lrry_pl_cur ^ 1u] && !tcr_open_set() && !tcr_pending()) {   /* idle: nothing now, nothing a block ago, no job */
        lrry_pl_nr[lrry_pl_cur] = 0;
        lrry_pl_cur ^= 1u;
        return 0;
    }
    STG(1);
    if (lrj.mask && tcr_go_now()) {                     /* the choice and the block copy first: core 1 must find the next job ready the moment it is free */
        uint16_t w[NVOICE];
        lrry_weights(&lrry_pp, &lrj, w);
        c1pre = lrry_pick(lrj.mask, w);
#ifdef LRRY_SPLIT_PROBE
        LRRY_SPLIT_PROBE(ti, lrj.mask, w, c1pre);
#endif
        if (c1pre)
            prep = tcr_pipe_fill(ti, c1pre);
    }
    STG(2);
    {   uint32_t t_ = TC_TICKS();
        tcr_pipe_collect(ti, pl, pr, n);                /* block N-1's job: wait for core 1 up to the deadline, take it back, or play it here (from its own block copy) */
        lrry_m_col = TC_TICKS() - t_;                   /* (MEASURED COST: not core 0's own work) */
    }
    lrry_meas_block();                                  /* (MEASURED COST: block N-1's renders are all in now) */
    STG(3);
#ifdef LRRY_STAGE_HOOK
    LRRY_STAGE_HOOK(1);
#endif
    open = tcr_open_set();
    if (lrry_pend & ~open)
        for (i = 0; i < NVOICE; i++)
            if (((lrry_pend & ~open) >> i) & 1u) {
                lrry_pend &= (vmask_t)~(1u << i);
                lrry_state_clear(&lrry_vs[i], lrry_pend_note[i]);
            }
    if (prep && tcr_go_post() && !open) {
        c1 = c1pre;
        tcr_pipe_post(n, c1);
    }
#ifdef LRRY_STAGE_HOOK
    LRRY_STAGE_HOOK(2);
#endif
    for (i = 0; i < CTL; i++)
        cl[i] = cr[i] = 0;
    {   uint32_t t_ = TC_TICKS();
        lrry_render_set(ti, ~(c1 | open), cl, cr, n);   /* core 0's share of block N: every voice that sounds, but core 1's and the ones of a job still open */
        lrry_m_own = TC_TICKS() - t_;
    }
    STG(4);
    for (i = 0; i < n; i++) {                           /* block N-1's sum is the part's voice sum now */
        out[i] = pl[i];
        outR[i] = pr[i];
    }
    ret = lrry_pl_nr[lrry_pl_cur ^ 1u];
    lrry_pl_nr[lrry_pl_cur] = nr;
    lrry_pl_cur ^= 1u;
    return ret;
}
#else
static void lrry_render_stage(uint32_t ti, int32_t *out, int32_t *outR, uint32_t n)
{
#ifdef LRRY_MASK_HOOK
    LRRY_MASK_HOOK(ti, &lrj.mask);                      /* (a test may silence voices in chosen blocks; not defined in the firmware) */
#endif
    STG(1);
#if LRRY_TWOCORE
    uint32_t open = tcr_open_set(), c1 = 0, i;
    if (lrry_pend & ~open)
        for (i = 0; i < NVOICE; i++)
            if (((lrry_pend & ~open) >> i) & 1u) {
                lrry_pend &= (vmask_t)~(1u << i);
                lrry_state_clear(&lrry_vs[i], lrry_pend_note[i]);
            }
    if (tcr_go_now()) {
        uint16_t w[NVOICE];
        lrry_weights(&lrry_pp, &lrj, w);
        c1 = lrry_pick(lrj.mask, w);
#ifdef LRRY_SPLIT_PROBE
        LRRY_SPLIT_PROBE(ti, lrj.mask, w, c1);
#endif
        if (c1 && !tcr_voices_post(ti, n, c1))
            c1 = 0;                                     /* (the half is too far gone: core 0 plays everything) */
    }
    STG(2);
    lrry_render_set(ti, ~(c1 | open), out, outR, n);    /* core 0's: every voice that sounds, but core 1's and the ones of a job still open */
    STG(3);
    tcr_voices_collect(ti, out, outR, n);               /* core 1's sums added, or core 0 plays them */
    STG(4);
#else
#ifdef LRRY_SPLIT_PROBE
    {
        uint16_t w[NVOICE];
        uint32_t c1;
        lrry_weights(&lrry_pp, &lrj, w);
        c1 = lrry_pick(lrj.mask, w);
        LRRY_SPLIT_PROBE(ti, lrj.mask, w, c1);
    }
#endif
    lrry_render_set(ti, ~0u, out, outR, n);
#endif
}
#endif
/* render one block of a part into out (cleared here); returns the voices rendered */
static uint8_t lrry_ran;                         /* phase 56: the part's voices rendered in the block before (its stage pans ramp from that block's; when nothing sounded they start where they are) */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8, midi_bend_target;
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const int16_t *p = t->p;
    uint32_t i;
    const mod_win_t *mod = &MODW(t);
    const part_scr_t *scr = &pscr;          /* (this part's scratch) */
    int32_t *outR = (int32_t *)scr->bufR;
    uint32_t lrry_dec = 0;
    const int32_t damt = clamp(p[P_DRIFT], 0, 127);   /* ANALOG DRIFT (2026-11-26; drift_voice): 0 = not run */
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* L/RRY (SPEC 2.4, the classic arrangement): ENV 2 DEST / LFO 2 DEST, their own depths: either set, that one runs
     * (as when the matrix reads it); all 0, neither costs anything (every sound of before) */
    uint32_t e2on = (mod->on && mod->e2) || p[P_E2FLT] || XV(t, X_E2PIT) || (p[P_TWTYPE] && XV(t, X_ENV2));   /* (2026-11-23: and FILTER ENV DEST's PITCH) */   /* (TWIN FILTER: filter 2's ENV 2 amount) */
    uint32_t l2on = (mod->on && mod->l2) || (p[P_TWTYPE] && XV(t, X_LFO2)) || p[P_L2FLT];   /* (owner 2026-11-21: P_L2FLT is the MULTI FILTER's LFO 2 DEPTH again, as the TWIN's; LFO 2 DEST's old PITCH / TIMBRE cards still reach the voice only through the matrix) */   /* (.. and its LFO 2 amount) */
    int32_t tune, tune_fine;                           /* MASTER TUNE (tune_get above): whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
    int32_t bend, bend16, bend_fine;
    tune_get(&tune, &tune_fine);
    uint32_t lrry_ran0 = lrry_ran;
    lrry_ran = 0;
    lrry_dial_tick(p, !lrry_ran0);                      /* the CUTOFF dials' ~6 ms (2026-11-26; at once after a silent block) */
    {
        int32_t d = midi_bend_target - midi_bend_q8;
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8 += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8;
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    STG(12);                                            /* (bench: before the part's control: morph_begin, part_voice's start) */
    uint32_t nr = 0, abits = atgt_bits(t);
    for (i = 0; i < n; i++)
        out[i] = outR[i] = 0;
    lrj.mask = 0;
    if (mod->on && mod->ldep < 32767)                     /* the matrix's DEPTH (mod.c) */
        lfo = mulq15(lfo, mod->ldep);
    int32_t lfo_raw = lfo;                              /* (LFO 1 as it is: a new note reads it until the smoothed value reaches it, v->lraw) */
    lfo = mx_slew(t, NMSLOT, lfo);                      /* (2026-11-21: TWIN MOD's LFO 1 depth reads it too, lrry_lf1) (hunt1: LFO 1's value for its own depths (VIB, CUT, SHP, AMP) moves at most MX_SLEW a block like a matrix source's: a saw's or a square's edge, an S&H step or
                                                         * a restart of the LFO glides over 5 to 10 blocks (3.6 to 7.3 ms) instead of stepping the pitch / cutoff / shape at one block boundary; an LFO that moves less passes unchanged) */
    track_lfo_tick(t);
    lrry_lf1 = lfo;
    const int32_t lfo_s = lfo;                          /* (the smoothed LFO 1: the voices' loop reads it, or lfo_raw for a new note) */
    if (l2on) {                                         /* L/RRY: LFO 2, read by the matrix or LFO 2 DEST */
        int32_t l2;
        lfo_tick(t, &t->lfo2, P_L2RATE, P_L2SYNC, 0);
        l2 = mulq15(t->lfo2.val, t->lfo2.fade);
        if (mod->on && mod->ldep2 < 32767)
            l2 = mulq15(l2, mod->ldep2);
        lrry_lf2 = mx_slew(t, NMSLOT + 1u, l2);         /* (owner 2026-11-21, CELLAR's clicks: TWIN MOD's LFO 2 depth slewed as LFO 1's own depths are; it stepped the TWIN cutoff at a SAW's reset) */
    }
    esync_coef(t);                                      /* this block's envelope steps for env_tick (ENV SYNC) */
    if (damt)                                           /* ANALOG DRIFT's clock: the part's blocks while it is on */
        drift_clk++;
    if (e2on)                                           /* L/RRY: ENV 2, read by the matrix or ENV 2 DEST */
        esync2_coef(t);
    STG(13);                                            /* (bench: the part's LFOs, envelope steps) */
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch, dfine = 0, dcut = 0, def = 4096, lfo = lfo_s;
        if (!v->active)
            continue;
        if (v->lraw) {                                  /* a new note: LFO 1 as it restarted (its own depths: AMP, PITCH, MULTI CUTOFF, TIMBRE) until the smoothed value meets it; the
                                                         * notes still sounding keep the glide (2026-11-27, owner "start from restart": the smoothed value held the note before's LFO for ~3 ms,
                                                         * #27 MOTH FUNERAL started with the filter wide open) */
            if (lfo_raw == lfo_s)
                v->lraw = 0;
            lfo = lfo_raw;
        }
        {
            if (damt)                                   /* ANALOG DRIFT (2026-11-26): this voice's tuning, cutoff and times */
                drift_voice(v, i, damt, &dfine, &dcut, &def);
            env = env_tick(t, v, def);
            if (e2on)                                   /* L/RRY: ENV 2 (read by the matrix or ENV 2 DEST) */
                env2_tick(t, v);
            if (t->cy)                                  /* CYCLE (cycle.c), read by an active matrix slot: ticked here, not in mod_voice (hot RAM) */
                cycle_tick(t, v);
            m.envq15 = env;
            m.amp1 = mulq15(env, v->vel * 258);
            if (p[P_LD_AMP] && !BYP(t, BY_LFO1))
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16) {               /* glide */
            int32_t d = v->pitch16 - v->pitch_cur;
            int32_t st = v->gstep ? v->gstep : (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] >> 14);   /* slide: ~45 ms */
            if (st < 1)
                st = 1;
            v->pitch_cur += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
        }
        if (!env && !m.amp0 && v->stage == 2)
            continue;                                   /* held at a silent sustain (SUS 0): nothing to render */
        pitch = v->pitch_cur + tune + bend16 + ((lfo * DEP_AMT(p[P_LD_PIT]) * 3) >> 15) + ((m.envq15 * DEP_AMT(p[P_ED_PIT]) * 3) >> 15) +
                (XV(t, X_E2PIT) ? (E2Q(t, v) * DEP_AMT(XV(t, X_E2PIT)) * 3) >> 15 : 0);   /* (owner 2026-11-23: FILTER ENV DEST's PITCH, the same scale as AMP ENV DEST's) */
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = pitch_inc(m.pitch16);
        m.fine = v->fine + tune_fine + bend_fine + dfine;   /* (ANALOG DRIFT's tuning with the rest: dfine 0 when off) */
        if (m.fine)                                      /* residual below 1/16 semitone */
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        m.cutoff = ((lfo * DEP_AMT(p[P_LD_FLT])) >> 7) + (p[P_L2FLT] ? (lrry_lf2 * DEP_AMT(p[P_L2FLT])) >> 7 : 0) +
                   (((E2Q(t, v)) * DEP_AMT(p[P_E2FLT])) >> 7); /* (FILTER ENV, LFO 1 and LFO 2 to MULTI CUTOFF; owner 2026-11-21: LFO 2's acts again, slewed as the TWIN's LFO 2 depth. AMP ENV's still only through the matrix) */
        m.acc1 = 0;                                     /* (2026-11-27: the accent no longer opens filter A: it is the voice's level, m.vg, core.h accent_gain) */
        m.vg = accent_gain(v->vel);
        m.vg0 = v->vg_out;                              /* (2026-11-27: a sounding voice struck again at another velocity: the accent glides over this block, no step; the random clean-play sets clicked) */
        v->vg_out = m.vg;
        m.cutoff += dcut;                               /* ANALOG DRIFT's cutoff (0 when off) */
        m.shape = (64 << 8) + ((lfo * DEP_AMT(p[P_LD_SHP])) >> 7) + ((m.envq15 * DEP_AMT(p[P_ED_SHP])) >> 7);   /* (L/RRY 1.1: FILTER ENV's and LFO 2's TIMBRE depths no longer act) */
        m.amask = abits;                                /* ARP TARGET (SPEC 2.3): 0, every unit on the root */
        if (abits)
            atg_voice(t, v, &m);
        STG(17);                                        /* (bench: a voice's envelope, glide, pitch, cutoff sums) */
        if (mod->on) {                                   /* the modulation matrix (mod.c) */
            mod_voice(t, v, &m, m.fine);
            if (t->cy)                                   /* its second list (cloud job B, mod.c): CYCLE's per-note routes, after mod_voice .. */
                mod_cycle_voice(t, v, &m, m.fine);
            t->venv = m.envq15;                          /* .. and this voice's ENV for filter B's sum (mod_f2_voice) */
        }
        STG(15);                                        /* (bench: the matrix for a voice) */
        m.ucut = m.ucn = UF_TOP;                        /* (core.h vmod_t: the voice works filter A's own cut out, lrry_voice_ctl) */
        {   /* the L/RRY stereo voice: its block decoded once, then each voice adds its pair to out (left) and outR (right) */
            lrry_vc_t lc;
            if (!lrry_dec) {
                lrry_pp_t *pp = &lrry_pp;
                /* the patch decode is a pure function of t->p (every value it reads, the extension slots included) and of the stage pans of the block before, which it keeps as the ramps' start: when t->p is
                 * the same as at the last decode the result is the same, and the ramps' start is the pan it already holds (pa0 = pa ..): the decode is skipped (same bits, ~29 us a block on the unit) */
                if (!LRRY_NO_DECODE_CACHE && lrry_key_ok && !pp->pan_moving && lrry_same(t->p, lrry_key, EXT_P_LEN)) {   /* (a pan still sliding to its target: decode again) */
#if LRRY_PIPELINE
                    lrry_pp_ramps(pp, 0u);
#else
                    pp->pa0 = pp->pa; pp->pb0 = pp->pb; pp->pd0[0] = pp->pd[0]; pp->pd0[1] = pp->pd[1]; pp->d_ramp = 0;
                    pp->d_dry0[0] = pp->d_dry[0]; pp->d_dry0[1] = pp->d_dry[1];
#endif
                } else {
#if LRRY_PIPELINE
                    lrry_pp_ver++;
#endif
                    lrry_decode(t, pp);
                    lrry_copy(lrry_key, t->p, EXT_P_LEN);
                    lrry_key_ok = 1;
                }
                if (!lrry_ran0) {                       /* (phase 56: nothing sounded in the block before: no stage pan to ramp from) */
#if LRRY_PIPELINE
                    lrry_pp_ramps(pp, 0u);
#else
                    pp->pa0 = pp->pa; pp->pb0 = pp->pb; pp->pd0[0] = pp->pd[0]; pp->pd0[1] = pp->pd[1]; pp->d_ramp = 0;
                    pp->d_dry0[0] = pp->d_dry[0]; pp->d_dry0[1] = pp->d_dry[1];
#endif
                }
                lrry_ran = 1;
                lrry_dec = 1;
                STG(14);                                /* (bench: the patch decode, once a block) */
            }
            lrry_voice_ctl(t, v, &m, &lrry_pp, lrry_dial[0], i, &lc);   /* (filter A's dial, smoothed: lrry_param.c lrry_dial_tick) */
            STG(16);                                    /* (bench: a voice's control for the kernel) */
            lrj.vc[i] = lc;                             /* 4.3b: the audio work comes after the loop (lrry_render_stage), on one core or two */
            lrj.m[i] = m;
            lrj.mask |= 1u << i;
            nr++;
            continue;
        }
    }
#if LRRY_PIPELINE
    nr = lrry_render_stage(0u, out, outR, n, nr);       /* (every block: the sum of the block before is handed on, and the job of the block before closed, whether or not a voice sounds now) */
#else
    if (lrj.mask)
        lrry_render_stage(0u, out, outR, n);
#endif
    return nr;
}
