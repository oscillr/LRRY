/* SPDX-License-Identifier: GPL-3.0-only
 * L/RRY phase 4.3a: from the part's stored values (track_t.p[], after the matrix and MORPH have written the block's values: voice.c track_render calls this once a block) to what the
 * voice kernel (lrry_voice.c) reads. Integers only. The list of parameters, their ranges and defaults, and which old ids the voice keeps: LRRY/PARAM_LIST.md. The table of the new ones is
 * params.c XTP (ext.h X28 .. X63); the old ids keep their descriptors, with these meanings in the voice:
 *   P_FREEA CUT, P_FREEB RES, P_FREEC MODE (0..127: L/RRY's blend, 0 LP, 64 BP, 127 HP), P_FREED SLOPE, P_KTRK      FILTER A (the L/RRY "multimode filter", MODE and the kill zones as L/RRY's; MODE LP with CUT open does not run, as L/RRY's bypass)
 *   P_TWTYPE TYPE (OFF LP BP HP NOTCH LADDER COMB), P_CUT2, P_RES2, X_LINK, X_KTRK2,     FILTER B (the L/RRY "twin filter", the same machinery: LINK, the routes to CUTOFF 2)
 *   X_ENV2 / X_LFO1 / X_LFO2 (to CUTOFF 2), X_ROUTE (SERIES / PARALLEL)
 *   P_DRV2 DRIVE                                                                       DIRT A's drive (on CRUSH: the bit depth)
 *   P_BLEND                                                                            added to every source's A / B balance (L/RRY's FILTER BLEND, kept: its matrix routes live)
 *   X_SUBLVL, X_SUBOCT, X_SUBPAN (phase 50)                                            the SUB LAYER (X_SUBWAVE phase 57; X_SUBBAL: the SUB's A / B balance, owner 2026-11-23); X63 is retired (was SIDE)
 *   P_ATK .. P_REL, ENV 2, LFO 1 / 2, CYCLE, the matrix, P_LEVEL, P_TRIM, P_PAN, P_MUTE, glide, voice mode, arp, steps: L/RRY's, unchanged
 *   P_E2SHP, P_E0 .. P_E7 (retired slots), P_FREE_33 .. P_REV (SAT and the sends): nothing in the voice reads them (effects OFF). Phase 51: P_ED_SHP and P_LD_SHP (AMP DEST's and LFO 1 DEST's
 *   TIMBRE) and the matrix's TIMBRE move OSC 1 and OSC 2's P1 through the matrix (mod.c VR, MD_TIMBRE): this decode reads the block's P1 as any other value */
#ifndef LRRY_PARAM_C
#define LRRY_PARAM_C
#include "lrry_voice.c"
static int32_t lrry_lf1, lrry_lf2;                     /* (owner 2026-11-21, CELLAR's clicks) LFO 1 and LFO 2 for TWIN MOD's depths, as voice.c track_render slews them (mx_slew: a SAW's reset, a SQR's edge, an S&H step glide over a few ms, as every other LFO depth does) */
#ifndef UF_TOP
#define UF_TOP (UF_STEPS << 8)                          /* the open end of filter A's dial, Q8 (voice.c has the same line) */
#endif

#define LRRY_K127 2113664               /* 2^28 / 127: a 0..127 level as Q28 (127 -> 0.9999995) */
#define LRRY_PAN_Q15(v) ((((v) < -63 ? -63 : (v) > 63 ? 63 : (v)) * 8322) >> 4)   /* -64..+63 -> Q15 -1..+1 (+-63 = +-32767 / -32768) */
#define LRRY_PW_BASE ((uint32_t)(0.05 * 4294967296.0 + 0.5))                      /* PULSE: P1 0..127 = width 0.05 .. 0.95 */
#define LRRY_PW_STEP ((uint32_t)(0.9 * 4294967296.0 / 127.0 + 0.5))
#define LRRY_SYR_STEP 3612              /* SYNC ratio Q16 = 1 + 7 P1 / 127 (65536 + P1 x 3612) */
#define LRRY_FMR_BASE 32768             /* FM ratio Q16 = 0.5 + 7.5 P1 / 127 */
#define LRRY_FMR_STEP 3870
#define LRRY_FMI_STEP ((int64_t)(8.0 / 127.0 * 4294967296.0 / 6.283185307179586 + 0.5))   /* FM index: 0 .. 8 radians over P2, in phase units of 2^32 a cycle */
#define LRRY_FOLD_STEP ((int32_t)(7.0 * 16777216.0 / 127.0 + 0.5))                      /* FOLD amount Q24 = 1 + 7 P1 / 127 */
#define LRRY_DRV_STEP ((int32_t)(15.0 * 16777216.0 / 127.0 + 0.5))                      /* drive gain Q24 = 1 + 15 drive / 127 */
#define LRRY_SUPDET_Q8 51603            /* SUPER: detune cents Q8 = P1 x 100 / 127 (x 51603 >> 8) */
#define LRRY_COMBFB ((int32_t)(0.95 * 2147483648.0 / 63.0 + 0.5))                       /* COMB feedback Q31 = FDBK / 63 x 0.95 (63 x this is 2.04e9, under 2^31) */

_Static_assert(MO_SAW == LM_SAW && MO_PULSE == LM_PULSE && MO_SUPER == LM_SUPER && MO_FM == LM_FM && MO_FOLD == LM_FOLD && MO_N == LM_N,
               "morph.c's copy of the MODEL numbers (4.4a)");

/* PAN SLEW (owner 2026-11-12, "pan jumps never click"; bench 1111J: a square LFO throwing the pans hard left / right clicked on a bass sound): a pan moves at most
 * LRRY_PAN_SLEW (Q15) a block, so the full swing (-1 .. +1, 65535) takes 7 blocks, 5.1 ms; inside each block the stage and source gains ramp sample by sample as before.
 * (2026-11-12, benches 1112A / 1112B: 15 ms tested worse than 5 ms. The clicks that stayed came from the MULTI and TWIN filter pans flipped together the opposite ways
 * by one square LFO: in SERIES each cuts one side, so the patch gates itself on and off; every route alone and every other pair was clean. the earlier firmware smooths its PAN knob
 * over a few ms and ramps matrix moves inside the block only, so 5 ms is already gentler than the earlier firmware.)
 * A pan that holds still is its value exactly (the same bits as without the slew); the first decode of a part starts at the targets. */
#ifndef LRRY_PAN_SLEW
#define LRRY_PAN_SLEW 9400
#endif
static int32_t lrry_pan_slew(lrry_pp_t *P, uint32_t i, int32_t target)
{
    int32_t now = P->pan_live ? P->pan_now[i] : target, d = target - now;
    if (d > LRRY_PAN_SLEW)
        now += LRRY_PAN_SLEW, P->pan_moving = 1;
    else if (d < -LRRY_PAN_SLEW)
        now -= LRRY_PAN_SLEW, P->pan_moving = 1;
    else
        now = target;
    P->pan_now[i] = now;
    return now;
}
/* the part's block: every value the voice reads from the stored ones, once a block */
/* RESONANCE and TWIN RES (SVF, LADDER) glide (2026-12-04, bench LRRY-CRACKLE A032: #32 IRIS SCAN's RESONANCE 67 -> 10 in one CC stepped filter A in one block and clicked,
 * 5 times in 5 on the unit). As the CUTOFF dials (lrry_dial_tick below): only the STORED value glides (a knob, MIDI, MORPH); the matrix's routes on it are added as they are,
 * so every patch's own modulation sounds exactly as before. A move of the stored value of more than 4 steps glides, 1/4 of what is left a block (~6 ms); a smaller one (a slow MORPH)
 * is taken at once. The decode is not skipped while one glides (pan_moving: voice.c's cache); at once after a silent block (lrry_res_snap, from lrry_dial_tick). A value that
 * holds still is itself exactly: the same bits as before */
#define LRRY_RES_STEP (4 << 8)
static int32_t lrry_res_now[2];
static uint8_t lrry_res_snap = 1;
static int32_t lrry_res_glide(const track_t *t, lrry_pp_t *P, uint32_t i, uint32_t id)
{
    const mod_win_t *mod = &MODW(t);
    int32_t v = t->p[id], st = v, tg, d, j;
    if (mod->on)                                        /* (the matrix holds the stored value while it has written the block's into t->p: mod.c mod_begin / mod_end) */
        for (j = 0; j < (int32_t)mod->nk; j++)
            if (mod->kid[j] == id)
                st = mod->keep[j];
    tg = clamp(st, 0, 127) << 8, d = tg - lrry_res_now[i];
    lrry_res_now[i] = lrry_res_snap || (d >= -LRRY_RES_STEP && d <= LRRY_RES_STEP) ? tg : lrry_res_now[i] + (d > 0 ? (d + 3) / 4 : (d - 3) / 4);
    if (lrry_res_now[i] == tg)
        return clamp(v, 0, 127);                        /* (still: exactly as before) */
    P->pan_moving = 1;
    return clamp((lrry_res_now[i] >> 8) + v - st, 0, 127);
}
static void lrry_decode(const track_t *t, lrry_pp_t *P)
{
    const int16_t *p = t->p;
    uint32_t s, k, i;
    int32_t lev[LS_N], pan[LS_N], bal[LS_N], blend = clamp(p[P_BLEND], -64, 63), ty;
    uint8_t *z = (uint8_t *)P;
    lrry_pan_t k0[4];                                   /* (phase 56: the stage pans of the block before, kept for their ramp: lrry_voice.c lrry_pr_t) */
    int32_t pn[LRRY_NPAN], pq[LRRY_NPAN];               /* (the pan slew's state, kept; this block's pans, Q15, slewed) */
    uint8_t live = P->pan_live;
    int32_t dg0[2] = {P->d_drive[0], P->d_drive[1]}, dl0[2] = {P->d_lvl[0], P->d_lvl[1]}, dd0[2] = {P->d_dry[0], P->d_dry[1]};   /* (the dirt units' drive and level of the block before: their ramp, lrry_dirt_ramp) */
    k0[0] = P->pa; k0[1] = P->pb; k0[2] = P->pd[0]; k0[3] = P->pd[1];
    for (i = 0; i < LRRY_NPAN; i++)
        pn[i] = P->pan_now[i];
    for (i = 0; i < sizeof *P; i++)
        z[i] = 0;
    P->pa0 = k0[0]; P->pb0 = k0[1]; P->pd0[0] = k0[2]; P->pd0[1] = k0[3];
    for (i = 0; i < LRRY_NPAN; i++)
        P->pan_now[i] = pn[i];
    P->pan_live = live;
    P->layout = (uint8_t)clamp(XV(t, X_ROUTE), 0, LRRY_NLAYOUT - 1);   /* LAYOUT (owner 2026-11-22): lrry_voice.c LRRY_LAYOUT */
    P->f_serial = P->layout == LY_SANDWICH || P->layout == LY_CHAIN;   /* bus B joins bus A before filter B: the BALANCE sends a source to A, or partly on to B */
    lev[LS_O1] = clamp(XV(t, X_O1LVL), 0, 127) * LRRY_K127;
    lev[LS_O2] = clamp(XV(t, X_O2LVL), 0, 127) * LRRY_K127;
    lev[LS_NOISE] = clamp(XV(t, X_NZLVL), 0, 127) * LRRY_K127;
    lev[LS_RING] = clamp(XV(t, X_RGLVL), 0, 127) * LRRY_K127;
    pan[LS_O1] = XV(t, X_O1PAN); pan[LS_O2] = XV(t, X_O2PAN); pan[LS_NOISE] = XV(t, X_NZPAN); pan[LS_RING] = XV(t, X_RGPAN);
    bal[LS_O1] = XV(t, X_O1BAL); bal[LS_O2] = XV(t, X_O2BAL); bal[LS_NOISE] = XV(t, X_NZBAL); bal[LS_RING] = XV(t, X_RGBAL);
    for (s = 0; s < LS_N; s++)
        pq[s] = lrry_pan_slew(P, s, LRRY_PAN_Q15(pan[s]));
    pq[LS_N] = lrry_pan_slew(P, LS_N, LRRY_PAN_Q15(XV(t, X_SUBPAN)));
    pq[LS_N + 1] = lrry_pan_slew(P, LS_N + 1, LRRY_PAN_Q15(XV(t, X_FAPAN)));
    pq[LS_N + 2] = lrry_pan_slew(P, LS_N + 2, LRRY_PAN_Q15(XV(t, X_FBPAN)));
    pq[LS_N + 3] = lrry_pan_slew(P, LS_N + 3, LRRY_PAN_Q15(XV(t, X_DAPAN)));
    pq[LS_N + 4] = lrry_pan_slew(P, LS_N + 4, LRRY_PAN_Q15(XV(t, X_DBPAN)));
    P->pan_live = 1;
    for (s = 0; s < LS_N; s++) {                        /* the sources: pan law x level x the A / B balance (the host's rules, serial or parallel) */
        int32_t b = LRRY_PAN_Q15(clamp(bal[s] + blend, -63, 63)) * 8192, gl, gr, ba, bb;   /* Q28 */
        lrry_pan_mono(pq[s], &gl, &gr);
        ba = b <= 0 ? LRRY_ONE : LRRY_ONE - b;
        if (P->f_serial)
            bb = b > 0 ? b : 0;
        else
            bb = b >= 0 ? LRRY_ONE : LRRY_ONE + b;
        for (k = 0; k < 2; k++) {
            int32_t bk = k ? bb : ba;
            P->tg[s][k][0] = MUL_Q28(MUL_Q28(gl, lev[s]), bk);
            P->tg[s][k][1] = MUL_Q28(MUL_Q28(gr, lev[s]), bk);
        }
        P->tg_off[s][0][0] = MUL_Q28(gl, lev[s]);
        P->tg_off[s][0][1] = MUL_Q28(gr, lev[s]);
        if (s < 2u) {                                   /* (SUPER's pair gains: level x balance here, its pan below once the MODEL is known) */
            P->lvq[s][0] = P->lvp[s][0][0] = P->lvp[s][0][1] = MUL_Q28(lev[s], ba);
            P->lvq[s][1] = P->lvp[s][1][0] = P->lvp[s][1][1] = MUL_Q28(lev[s], bb);
            P->lvq_off[s][0] = P->lvp_off[s][0][0] = P->lvp_off[s][0][1] = lev[s];
        }
    }
    for (s = 0; s < 2u; s++) {                          /* the two oscillators */
        uint32_t o = s ? X_O2MODEL : X_O1MODEL;
        int32_t p1 = clamp(XV(t, o + 6), 0, 127), p2 = clamp(XV(t, o + 7), 0, 127), p3 = clamp(XV(t, o + 8), 0, 127);
        P->model[s] = (uint8_t)clamp(XV(t, o), 0, LM_N - 1);
        P->coarse[s] = (int8_t)clamp(XV(t, o + 1), -24, 24);
        P->fine[s] = (int8_t)clamp(XV(t, o + 2), -50, 50);
        P->pw[s] = LRRY_PW_BASE + (uint32_t)p1 * LRRY_PW_STEP;
        P->ratio[s] = P->model[s] == LM_FM ? (uint32_t)LRRY_FMR_BASE + (uint32_t)p1 * LRRY_FMR_STEP : 65536u + (uint32_t)p1 * LRRY_SYR_STEP;
        P->fmidx[s] = (int64_t)p2 * LRRY_FMI_STEP;
        P->fold[s] = 16777216 + p1 * LRRY_FOLD_STEP;
        if (P->model[s] == LM_SUPER) {
            int32_t n = 1 + (p2 * 6 + 63) / 127, det_q8 = (p1 * LRRY_SUPDET_Q8) >> 8, spread = p3 * 258, inv_n1 = n > 1 ? (65536 + (n - 1) / 2) / (n - 1) : 0;
            P->sup_n[s] = (uint8_t)n;
            for (k = 0; k < (uint32_t)n; k++) {
                int32_t o_q16 = ((int32_t)(2 * k) - (n - 1)) * inv_n1, x_q24 = (int32_t)(((int64_t)det_q8 * o_q16 * 13981) >> 24);   /* detune cents of saw k in octaves, Q24 */
                int32_t pk = (int32_t)(((int64_t)(o_q16 >> 1) * spread) >> 15);   /* the saw's pan: (offset in -1..1) x SPREAD, Q15 */
                P->sup_mul[s][k] = lt_pow2(x_q24);
                lt_pan_lr(pk, &P->sup_pl[s][k], &P->sup_pr[s][k]);
            }
            if (pq[s]) {                                /* OSC PAN on SUPER (phase 50): one saw or SPREAD 0 is a mono source (the pan law); else a stereo pair (the balance). At 0 no gain at all */
                int32_t ps = pq[s], g[2], b2, c;
                if (n > 1 && p3 > 0) {
                    int32_t f = lrry_pan_far(ps);
                    g[0] = ps > 0 ? f : LRRY_ONE;
                    g[1] = ps < 0 ? f : LRRY_ONE;
                } else
                    lrry_pan_mono(ps, &g[0], &g[1]);
                for (b2 = 0; b2 < 2; b2++)
                    for (c = 0; c < 2; c++) {
                        if (g[c] == LRRY_ONE)
                            continue;           /* (the near side of a balance: untouched, bit for bit) */
                        P->lvp[s][b2][c] = MUL_Q28(P->lvp[s][b2][c], g[c]);
                        P->lvp_off[s][b2][c] = MUL_Q28(P->lvp_off[s][b2][c], g[c]);
                    }
            }
        }
    }
    P->sub_g = clamp(XV(t, X_SUBLVL), 0, 127) * LRRY_K127;
    P->nz_type = (uint8_t)clamp(XV(t, X_NZTYPE), 0, 2);   /* NOISE TYPE: WHITE PINK BROWN */
    P->sub_wave = (uint8_t)(XV(t, X_SUBWAVE) & 3);       /* SUB WAVE: SINE TRIANGLE SQUARE PULSE */
    P->sub_shift = (uint8_t)(2 - clamp(XV(t, X_SUBOCT), 0, 2));
    P->ms.identity = 1;                                 /* (retired, see lrry_pp_t) */
    P->sub_tg[0] = P->sub_tg[1] = LRRY_ONE;             /* SUB PAN (phase 50): a mono source, the pan law; the centre applies no gain */
    if (pq[LS_N])
        lrry_pan_mono(pq[LS_N], &P->sub_tg[0], &P->sub_tg[1]);
    {                                                   /* SUB BUS (owner 2026-12-02: "one knob. That knob has on the left A, on the middle B, and on the right C. When you are in between A and B,
                                                         * it's a blend of A and B. When you are between B and C, it's a blend of C and B"): -64 bus A only, 0 bus B only, +63 bus C only (the clean bus:
                                                         * the SUB's share joins the voice after the whole LAYOUT, no filter, no DIRT: lrry_voice.c); in between a straight crossfade, the shares add to 1
                                                         * (the SUB's loudness is its LEVEL). SERIAL: bus A goes on through B, B's share enters B directly. FILTER BLEND does not move it. */
        int32_t v = clamp(XV(t, X_SUBBAL), -64, 63);
        P->sub_c = 0;
        if (v <= 0) {
            int32_t a = v <= -64 ? LRRY_ONE : (int32_t)(((int64_t)LRRY_ONE * -v) / 64);
            P->sub_ab[0] = a;
            P->sub_ab[1] = LRRY_ONE - a;
        } else {
            int32_t c = v >= 63 ? LRRY_ONE : (int32_t)(((int64_t)LRRY_ONE * v) / 63);
            P->sub_ab[0] = 0;
            P->sub_ab[1] = LRRY_ONE - c;
            P->sub_c = c;
        }
    }
    P->fa_mode = (uint8_t)clamp(p[P_FREEC], 0, UF_HP);   /* L/RRY's blend, 0 .. 127 */
    P->fa_p24 = p[P_FREED] == 2;
    P->bguard = p[P_BGUARD] != 0;                         /* BASS GUARD (owner 2026-12-02; lrry_voice.c LK_BK) */
    P->fa_res = lrry_res_glide(t, P, 0, P_FREEB);       /* (a jump of the stored value glides, 2026-12-04: lrry_res_glide) */
    P->fa_always = P->fa_mode != 0 || P->fa_res > 0;    /* (L/RRY's bypass: MODE LP with the effective cut at the open end. 2026-11-26, owner "yes, fix it": not with RESONANCE above 0:
                                                         * a resonant filter at the open end is not the same as none, and switching it off and on as the cut crossed the open end was a jump
                                                         * (#27 MOTH FUNERAL's note-start burst: ENV 2 threw the cut past the top in the note's first blocks, bench probe fprobe) */
    lrry_pan_set(&P->pa, pq[LS_N + 1]);
    ty = clamp(p[P_TWTYPE], 0, 6);
    P->fb_kind = ty == 0 ? LB_OFF : ty <= 4 ? LB_SVF : ty == 5 ? LB_LADDER : LB_COMB;
    P->fb_mode = (uint8_t)(ty >= 1 && ty <= 4 ? ty - 1 : 0);
    P->fb_res = lrry_res_glide(t, P, 1, P_RES2);        /* (the same; the COMB's FEEDBACK below has its own ramp, fault 7) */
    P->fb_comb_fb = clamp(p[P_RES2], -63, 63) * LRRY_COMBFB;
    P->comb_damp = Q31C(0.3);
    lrry_pan_set(&P->pb, pq[LS_N + 2]);
    for (s = 0; s < 2u; s++) {                          /* the dirt units */
        int32_t ds = s ? clamp(XV(t, X_DBDRV), 0, 127) : clamp(p[P_DRV2], 0, 127);
        int32_t dt = clamp(XV(t, s ? X_DBTYPE : X_DATYPE), 0, LD_CRUSH);
        P->d_type[s] = (uint8_t)dt;
        P->d_bits[s] = 24;
        P->d_drive[s] = 16777216;
        if (dt == LD_CRUSH)
            P->d_bits[s] = (uint8_t)(24 - (ds * 23 + 63) / 127);   /* on CRUSH the DRIVE is the bit depth (no slot for BITS: ext.h) */
        else if (dt)
            P->d_drive[s] = 16777216 + ds * LRRY_DRV_STEP;
        P->d_lvl[s] = clamp(XV(t, s ? X_DBLVL : X_DALVL), 0, 127) * LRRY_K127;
        P->d_dry[s] = !dt ? 0 : BYP(t, s ? BY_DIRTB : BY_DIRTA) ? (1 << 28)   /* BYPASS (owner 2026-12-03): DRY at exactly 1.0, the clean input alone; the DRY ramp makes the switch one block long, no click */
                    : clamp(p[s ? P_DBDRY : P_DADRY], 0, 127) * LRRY_K127;   /* DIRT A / B DRY (owner 2026-11-25; 2026-12-02 a true dry / wet: lrry_voice.c) */
        lrry_pan_set(&P->pd[s], pq[LS_N + 3 + s]);
        P->any_dirt |= dt != 0;
    }
    for (s = 0; s < 2u; s++) {
        P->d_drive0[s] = dg0[s];
        P->d_lvl0[s] = dl0[s];
        P->d_dry0[s] = live ? dd0[s] : P->d_dry[s];   /* (a new note starts at its DRY, no ramp) */
        P->d_ramp |= live && (dg0[s] != P->d_drive[s] || dl0[s] != P->d_lvl[s]);
    }
}

/* The two CUTOFF dials, smoothed (2026-11-26, bench LRRY-CRACKLE: a knob or MIDI jump of CUTOFF or TWIN CUTOFF, alone or with the DRIVE, moved the filters'
 * coefficients in one step and clicked). Q8 of the cards' values, ~6 ms as the pitch bend (voice.c track_render), set at once while nothing sounded the block before.
 * Only the dials: the envelopes, LFOs, KEY TRK and the per-note routes (m->cutoff, ms) are not smoothed. TWIN CUTOFF with LINK on (an offset) is not smoothed; on COMB (the TUNE, lrry_dial[2]) it is (2026-11-26, the same bench) */
static int32_t lrry_dial[3];                     /* [2]: TWIN CUTOFF as the COMB's TUNE (-24..24 semitones), Q8 */
static void lrry_dial_tick(const int16_t *p, int snap)
{
    int32_t tg[3], k, d;
    tg[0] = clamp(p[P_FREEA], 0, UF_STEPS) << 8;
    tg[1] = clamp(p[P_CUT2], 0, UF_STEPS) << 8;
    tg[2] = clamp(p[P_CUT2], -24, 24) * 256;
    for (k = 0; k < 3; k++) {
        d = tg[k] - lrry_dial[k];
        lrry_dial[k] = snap ? tg[k] : lrry_dial[k] + (d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4));
    }
    lrry_res_snap = (uint8_t)(snap != 0);              /* (the RESONANCE glide, lrry_res_glide: at once after a silent block, as the dials) */
}

/* one voice's block: its pitch and cutoffs (the voice's own: pitch with glide, bend, LFO and ENV to pitch, the per-note cutoff routes m->cutoff, KEY TRK, filter B's routes).
 * ucut0: filter A's dial (Q8). m: the voice's modulation as track_render built it. */
static void lrry_voice_ctl(const track_t *t, const voice_t *v, const vmod_t *m, const lrry_pp_t *P, int32_t ucut0, uint32_t vi, lrry_vc_t *C)
{
    const int16_t *p = t->p;
    uint32_t k;
    int32_t kt = p[P_KTRK] ? UF_KT(p[P_KTRK], v->pitch_cur) : 0, uc = clamp(ucut0 + m->cutoff + kt, 0, UF_TOP), ucn = clamp(ucut0 + m->cutoff - m->acc1 + kt, 0, UF_TOP);
    C->vi = vi;
    for (k = 0; k < 2u; k++) {                          /* pitch: the 1/16 semitone table (the voice's glide, bend, LFO, ENV to PITCH are in m->pitch16), then COARSE and the cents exactly (2^x table) and the voice's own residual m->fine (UNISON, TUNE, bend) */
        uint32_t inc = pitch_inc((uint32_t)clamp(m->pitch16 + ((m->amask >> k) & 1u ? m->adelta : 0) + P->coarse[k] * 16, 0, 2047));   /* (ARP TARGET, fault 4: a followed oscillator at the arp's note, voice.c atg_voice) */
        if (P->fine[k])
            inc = lt_scale_inc(inc, lt_pow2(P->fine[k] * 13981));   /* cents / 1200 octaves in Q24 (13981.0 a cent) */
        if (m->fine)
            inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
        C->inc[k] = inc;
    }
    C->amask = (uint8_t)(m->amask & ATG_ALL);           /* ARP TARGET (fault 4, 2026-11-18; NOISE, SUB, RING 2026-11-22): the unit, core.h ATG_* (params.c atgt_bits) */
    C->ag = m->again;
    if (m->amask & ATG_SUB) {                           /* ARP TARGET SUB: the sub at the arp's note (as a followed oscillator, its own octave below) */
        uint32_t si = pitch_inc((uint32_t)clamp(m->pitch16 + m->adelta, 0, 2047));
        if (m->fine)
            si += (uint32_t)((int32_t)(si >> 12) * m->fine);
        C->incs = si >> P->sub_shift;
    } else
        C->incs = m->inc >> P->sub_shift;
    C->pos_a = -1;
    C->uc = uc;
    if ((P->fa_always || uc < UF_TOP) && !BYP(t, BY_MULTI))
        C->pos_a = 40 + ((uc * 99) >> 6);
    C->pos_b = -1;
    C->comb_d = 0;
    C->comb_f = 0;
    if (P->fb_kind != LB_OFF && !BYP(t, BY_TWIN)) {     /* filter B: the cutoff as chain_f2.c f2_cut makes it (LINK, the three routes, the matrix's, KEY TRK 2), without the accent and the glide of a LINK switch */
        const mod_win_t *mod = &MODW(t);
        int32_t ms = (E2Q(t, v) * DEP_AMT(XV(t, X_ENV2))) >> 7, c, link = XV(t, X_LINK) != 0;
        ms += (lrry_lf1 * DEP_AMT(XV(t, X_LFO1))) >> 7;   /* (the slewed LFOs, with the fade and the matrix's DEPTH in them: track_render) */
        if (XV(t, X_LFO2))
            ms += (lrry_lf2 * DEP_AMT(XV(t, X_LFO2))) >> 7;
        if (mod->on)
            ms += mod_f2_voice((track_t *)t, (voice_t *)v);
        if (P->fb_kind == LB_COMB) {                    /* tuned to the note: CUTOFF 2 is the TUNE (semitones) */
            int32_t tune0 = lrry_dial[2] / 16, tune = clamp(tune0 + ((ms * 2711) >> 15), -768, 768);
            uint32_t incc = pitch_inc((uint32_t)clamp(m->pitch16 + tune, 0, 2047)), inc0 = pitch_inc((uint32_t)clamp(m->pitch16 + tune0, 0, 2047)), dq, d0, h = 0;
            if (m->fine) {
                incc += (uint32_t)((int32_t)(incc >> 12) * m->fine);
                inc0 += (uint32_t)((int32_t)(inc0 >> 12) * m->fine);
            }
            /* owner 2026-11-23 (a moving comb clicked): the period in 1/256 samples, read between two cells (C->comb_f), not rounded to whole samples; and the octave a
             * note the line cannot hold is folded to comes from the TUNE without its modulation, so a sweep never flips it an octave (a modulated period beyond the
             * line is held at its end). A steady comb (no modulation) keeps its octave rule as before */
            d0 = (uint32_t)((lt_inv56(inc0) + (1u << 23)) >> 24);
            while (d0 >= LRRY_COMB_LEN && h < 8u) {
                d0 >>= 1;
                h++;
            }
            dq = (uint32_t)((lt_inv56(incc) + (1u << 15)) >> 16) >> h;    /* the period, Q8 samples: 2^32 / inc, folded by the TUNE's octaves */
            if (dq > (LRRY_COMB_LEN - 2u) << 8)
                dq = (LRRY_COMB_LEN - 2u) << 8;
            if (dq < 2u << 8)
                dq = 2u << 8;
            C->comb_d = (int32_t)((dq + 255u) >> 8);   /* the read: comb_d whole samples back, then comb_f / 256 towards the younger cell */
            C->comb_f = (int32_t)(((uint32_t)C->comb_d << 8) - dq);
            C->pos_b = 0;
        } else {
            c = link ? ucn + TW_OFF_Q8(clamp(p[P_CUT2], -TW_OFF_MAX, TW_OFF_MAX)) : lrry_dial[1];   /* (LINK off: the smoothed dial, lrry_dial_tick) */
            if (XV(t, X_KTRK2))
                c += UF_KT(XV(t, X_KTRK2), v->pitch_cur);
            c = clamp(c + ms, 0, UF_TOP);
            C->pos_b = 40 + ((c * 99) >> 6);
        }
    }
}
#endif
