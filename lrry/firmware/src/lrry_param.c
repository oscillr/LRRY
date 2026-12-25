/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LRRY_PARAM_C
#define LRRY_PARAM_C
#include "lrry_voice.c"
static int32_t lrry_lf1, lrry_lf2;
#ifndef UF_TOP
#define UF_TOP (UF_STEPS << 8)
#endif

#define LRRY_K127 2113664
#define LRRY_PAN_Q15(v) ((((v) < -63 ? -63 : (v) > 63 ? 63 : (v)) * 8322) >> 4)
#define LRRY_PW_BASE ((uint32_t)(0.05 * 4294967296.0 + 0.5))
#define LRRY_PW_STEP ((uint32_t)(0.9 * 4294967296.0 / 127.0 + 0.5))
#define LRRY_SYR_STEP 3612
#define LRRY_FMR_BASE 32768
#define LRRY_FMR_STEP 3870
#define LRRY_FMI_STEP ((int64_t)(8.0 / 127.0 * 4294967296.0 / 6.283185307179586 + 0.5))
#define LRRY_FOLD_STEP ((int32_t)(7.0 * 16777216.0 / 127.0 + 0.5))
#define LRRY_DRV_STEP ((int32_t)(15.0 * 16777216.0 / 127.0 + 0.5))
#define LRRY_SUPDET_Q8 51603
#define LRRY_COMBFB ((int32_t)(0.95 * 2147483648.0 / 63.0 + 0.5))

_Static_assert(MO_SAW == LM_SAW && MO_PULSE == LM_PULSE && MO_SUPER == LM_SUPER && MO_FM == LM_FM && MO_FOLD == LM_FOLD && MO_N == LM_N,
               "morph.c's copy of the MODEL numbers (4.4a)");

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
#define LRRY_RES_STEP (4 << 8)
static int32_t lrry_res_now[2];
static uint8_t lrry_res_snap = 1;
static int32_t lrry_res_glide(const track_t *t, lrry_pp_t *P, uint32_t i, uint32_t id)
{
    const mod_win_t *mod = &MODW(t);
    int32_t v = t->p[id], st = v, tg, d, j;
    if (mod->on)
        for (j = 0; j < (int32_t)mod->nk; j++)
            if (mod->kid[j] == id)
                st = mod->keep[j];
    tg = clamp(st, 0, 127) << 8, d = tg - lrry_res_now[i];
    lrry_res_now[i] = lrry_res_snap || (d >= -LRRY_RES_STEP && d <= LRRY_RES_STEP) ? tg : lrry_res_now[i] + (d > 0 ? (d + 3) / 4 : (d - 3) / 4);
    if (lrry_res_now[i] == tg)
        return clamp(v, 0, 127);
    P->pan_moving = 1;
    return clamp((lrry_res_now[i] >> 8) + v - st, 0, 127);
}
static void lrry_decode(const track_t *t, lrry_pp_t *P)
{
    const int16_t *p = t->p;
    uint32_t s, k, i;
    int32_t lev[LS_N], pan[LS_N], bal[LS_N], blend = clamp(p[P_BLEND], -64, 63), ty;
    uint8_t *z = (uint8_t *)P;
    lrry_pan_t k0[4];
    int32_t pn[LRRY_NPAN], pq[LRRY_NPAN];
    uint8_t live = P->pan_live;
    int32_t dg0[2] = {P->d_drive[0], P->d_drive[1]}, dl0[2] = {P->d_lvl[0], P->d_lvl[1]}, dd0[2] = {P->d_dry[0], P->d_dry[1]};
    k0[0] = P->pa; k0[1] = P->pb; k0[2] = P->pd[0]; k0[3] = P->pd[1];
    for (i = 0; i < LRRY_NPAN; i++)
        pn[i] = P->pan_now[i];
    for (i = 0; i < sizeof *P; i++)
        z[i] = 0;
    P->pa0 = k0[0]; P->pb0 = k0[1]; P->pd0[0] = k0[2]; P->pd0[1] = k0[3];
    for (i = 0; i < LRRY_NPAN; i++)
        P->pan_now[i] = pn[i];
    P->pan_live = live;
    P->layout = (uint8_t)clamp(XV(t, X_ROUTE), 0, LRRY_NLAYOUT - 1);
    P->f_serial = P->layout == LY_SANDWICH || P->layout == LY_CHAIN;
    lev[LS_O1] = clamp(XV(t, X_O1LVL), 0, 127) * LRRY_K127;
    lev[LS_O2] = clamp(XV(t, X_O2LVL), 0, 127) * LRRY_K127;
    lev[LS_NOISE] = clamp(XV(t, X_NZLVL), 0, 127) * LRRY_K127;
    lev[LS_RING] = clamp(XV(t, X_RGLVL), 0, 127) * LRRY_K127;
    pan[LS_O1] = XV(t, X_O1PAN); pan[LS_O2] = XV(t, X_O2PAN); pan[LS_NOISE] = XV(t, X_NZPAN); pan[LS_RING] = XV(t, X_RGPAN);
    bal[LS_O1] = XV(t, X_O1BUS); bal[LS_O2] = XV(t, X_O2BUS); bal[LS_NOISE] = XV(t, X_NZBUS); bal[LS_RING] = XV(t, X_RGBUS);
    for (s = 0; s < LS_N; s++)
        pq[s] = lrry_pan_slew(P, s, LRRY_PAN_Q15(pan[s]));
    pq[LS_N] = lrry_pan_slew(P, LS_N, LRRY_PAN_Q15(XV(t, X_SUBPAN)));
    pq[LS_N + 1] = lrry_pan_slew(P, LS_N + 1, LRRY_PAN_Q15(XV(t, X_MF_PAN)));
    pq[LS_N + 2] = lrry_pan_slew(P, LS_N + 2, LRRY_PAN_Q15(XV(t, X_TW_PAN)));
    pq[LS_N + 3] = lrry_pan_slew(P, LS_N + 3, LRRY_PAN_Q15(XV(t, X_DAPAN)));
    pq[LS_N + 4] = lrry_pan_slew(P, LS_N + 4, LRRY_PAN_Q15(XV(t, X_DBPAN)));
    P->pan_live = 1;
    for (s = 0; s < LS_N; s++) {
        int32_t b = LRRY_PAN_Q15(clamp(bal[s] + blend, -63, 63)) * 8192, gl, gr, ba, bb;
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
        if (s < 2u) {
            P->lvq[s][0] = P->lvp[s][0][0] = P->lvp[s][0][1] = MUL_Q28(lev[s], ba);
            P->lvq[s][1] = P->lvp[s][1][0] = P->lvp[s][1][1] = MUL_Q28(lev[s], bb);
            P->lvq_off[s][0] = P->lvp_off[s][0][0] = P->lvp_off[s][0][1] = lev[s];
        }
    }
    for (s = 0; s < 2u; s++) {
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
                int32_t o_q16 = ((int32_t)(2 * k) - (n - 1)) * inv_n1, x_q24 = (int32_t)(((int64_t)det_q8 * o_q16 * 13981) >> 24);
                int32_t pk = (int32_t)(((int64_t)(o_q16 >> 1) * spread) >> 15);
                P->sup_mul[s][k] = lt_pow2(x_q24);
                lt_pan_lr(pk, &P->sup_pl[s][k], &P->sup_pr[s][k]);
            }
            if (pq[s]) {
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
                            continue;
                        P->lvp[s][b2][c] = MUL_Q28(P->lvp[s][b2][c], g[c]);
                        P->lvp_off[s][b2][c] = MUL_Q28(P->lvp_off[s][b2][c], g[c]);
                    }
            }
        }
    }
    P->sub_g = clamp(XV(t, X_SUBLVL), 0, 127) * LRRY_K127;
    P->nz_type = (uint8_t)clamp(XV(t, X_NZTYPE), 0, 2);
    P->sub_wave = (uint8_t)(XV(t, X_SUBWAVE) & 3);
    P->sub_shift = (uint8_t)(2 - clamp(XV(t, X_SUBOCT), 0, 2));
    P->ms.identity = 1;
    P->sub_tg[0] = P->sub_tg[1] = LRRY_ONE;
    if (pq[LS_N])
        lrry_pan_mono(pq[LS_N], &P->sub_tg[0], &P->sub_tg[1]);
    {
        int32_t v = clamp(XV(t, X_SUBBUS), -64, 63);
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
    P->fa_mode = (uint8_t)clamp(p[P_MF_MODE], 0, UF_HP);
    P->fa_p24 = p[P_MF_SLOPE] == 2;
    P->bguard = p[P_BGUARD] != 0;
    P->fa_res = lrry_res_glide(t, P, 0, P_MF_RES);
    P->fa_always = P->fa_mode != 0 || P->fa_res > 0;
    lrry_pan_set(&P->pa, pq[LS_N + 1]);
    ty = clamp(p[P_TWTYPE], 0, 6);
    P->fb_kind = ty == 0 ? LB_OFF : ty <= 4 ? LB_SVF : ty == 5 ? LB_LADDER : LB_COMB;
    P->fb_mode = (uint8_t)(ty >= 1 && ty <= 4 ? ty - 1 : 0);
    P->fb_res = lrry_res_glide(t, P, 1, P_TW_RES);
    P->fb_comb_fb = clamp(p[P_TW_RES], -63, 63) * LRRY_COMBFB;
    P->comb_damp = Q31C(0.3);
    lrry_pan_set(&P->pb, pq[LS_N + 2]);
    for (s = 0; s < 2u; s++) {
        int32_t ds = s ? clamp(XV(t, X_DBDRV), 0, 127) : clamp(p[P_DA_DRIVE], 0, 127);
        int32_t dt = clamp(XV(t, s ? X_DBTYPE : X_DATYPE), 0, LD_CRUSH);
        P->d_type[s] = (uint8_t)dt;
        P->d_bits[s] = 24;
        P->d_drive[s] = 16777216;
        if (dt == LD_CRUSH)
            P->d_bits[s] = (uint8_t)(24 - (ds * 23 + 63) / 127);
        else if (dt)
            P->d_drive[s] = 16777216 + ds * LRRY_DRV_STEP;
        P->d_lvl[s] = clamp(XV(t, s ? X_DBLVL : X_DALVL), 0, 127) * LRRY_K127;
        P->d_dry[s] = !dt ? 0 : BYP(t, s ? BY_DIRTB : BY_DIRTA) ? (1 << 28)
                    : clamp(p[s ? P_DBDRY : P_DADRY], 0, 127) * LRRY_K127;
        lrry_pan_set(&P->pd[s], pq[LS_N + 3 + s]);
        P->any_dirt |= dt != 0;
    }
    for (s = 0; s < 2u; s++) {
        P->d_drive0[s] = dg0[s];
        P->d_lvl0[s] = dl0[s];
        P->d_dry0[s] = live ? dd0[s] : P->d_dry[s];
        P->d_ramp |= live && (dg0[s] != P->d_drive[s] || dl0[s] != P->d_lvl[s]);
    }
}

static int32_t lrry_dial[3];
static void lrry_dial_tick(const int16_t *p, int snap)
{
    int32_t tg[3], k, d;
    tg[0] = clamp(p[P_MF_CUTOFF], 0, UF_STEPS) << 8;
    tg[1] = clamp(p[P_TW_CUTOFF], 0, UF_STEPS) << 8;
    tg[2] = clamp(p[P_TW_CUTOFF], -24, 24) * 256;
    for (k = 0; k < 3; k++) {
        d = tg[k] - lrry_dial[k];
        lrry_dial[k] = snap ? tg[k] : lrry_dial[k] + (d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4));
    }
    lrry_res_snap = (uint8_t)(snap != 0);
}

static void lrry_voice_ctl(const track_t *t, const voice_t *v, const vmod_t *m, const lrry_pp_t *P, int32_t ucut0, uint32_t vi, lrry_vc_t *C)
{
    const int16_t *p = t->p;
    uint32_t k;
    int32_t kt = p[P_KTRK] ? UF_KT(p[P_KTRK], v->pitch_cur) : 0, uc = clamp(ucut0 + m->cutoff + kt, 0, UF_TOP), ucn = clamp(ucut0 + m->cutoff - m->acc1 + kt, 0, UF_TOP);
    C->vi = vi;
    for (k = 0; k < 2u; k++) {
        uint32_t inc = pitch_inc((uint32_t)clamp(m->pitch16 + ((m->amask >> k) & 1u ? m->adelta : 0) + P->coarse[k] * 16, 0, 2047));
        if (P->fine[k])
            inc = lt_scale_inc(inc, lt_pow2(P->fine[k] * 13981));
        if (m->fine)
            inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
        C->inc[k] = inc;
    }
    C->amask = (uint8_t)(m->amask & ATG_ALL);
    C->ag = m->again;
    if (m->amask & ATG_SUB) {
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
    if (P->fb_kind != LB_OFF && !BYP(t, BY_TWIN)) {
        const mod_win_t *mod = &MODW(t);
        int32_t ms = (E2Q(t, v) * DEP_AMT(XV(t, X_TW_FE))) >> 7, c, link = XV(t, X_LINK) != 0;
        ms += (lrry_lf1 * DEP_AMT(XV(t, X_TW_LFO1))) >> 7;
        if (XV(t, X_TW_LFO2))
            ms += (lrry_lf2 * DEP_AMT(XV(t, X_TW_LFO2))) >> 7;
        if (mod->on)
            ms += mod_f2_voice((track_t *)t, (voice_t *)v);
        if (P->fb_kind == LB_COMB) {
            int32_t tune0 = lrry_dial[2] / 16, tune = clamp(tune0 + ((ms * 2711) >> 15), -768, 768);
            uint32_t incc = pitch_inc((uint32_t)clamp(m->pitch16 + tune, 0, 2047)), inc0 = pitch_inc((uint32_t)clamp(m->pitch16 + tune0, 0, 2047)), dq, d0, h = 0;
            if (m->fine) {
                incc += (uint32_t)((int32_t)(incc >> 12) * m->fine);
                inc0 += (uint32_t)((int32_t)(inc0 >> 12) * m->fine);
            }
            d0 = (uint32_t)((lt_inv56(inc0) + (1u << 23)) >> 24);
            while (d0 >= LRRY_COMB_LEN && h < 8u) {
                d0 >>= 1;
                h++;
            }
            dq = (uint32_t)((lt_inv56(incc) + (1u << 15)) >> 16) >> h;
            if (dq > (LRRY_COMB_LEN - 2u) << 8)
                dq = (LRRY_COMB_LEN - 2u) << 8;
            if (dq < 2u << 8)
                dq = 2u << 8;
            C->comb_d = (int32_t)((dq + 255u) >> 8);
            C->comb_f = (int32_t)(((uint32_t)C->comb_d << 8) - dq);
            C->pos_b = 0;
        } else {
            c = link ? ucn + TW_OFF_Q8(clamp(p[P_TW_CUTOFF], -TW_OFF_MAX, TW_OFF_MAX)) : lrry_dial[1];
            if (XV(t, X_TW_KTRK))
                c += UF_KT(XV(t, X_TW_KTRK), v->pitch_cur);
            c = clamp(c + ms, 0, UF_TOP);
            C->pos_b = 40 + ((c * 99) >> 6);
        }
    }
}
#endif
