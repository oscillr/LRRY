/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

static __attribute__((noinline)) void BUS_FN(rev_room)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + song.g[G_RSIZE] * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    if (size > 32300)
        size = 32300;
    for (i = 0; i < n; i++) {
        int32_t a[2] = {0, 0}, in[2];
        int16_t *c = BUS_COMB;
        in[0] = mulq15((il[i] * 3 + ir[i]) >> 2, 2580);
        in[1] = mulq15((ir[i] * 3 + il[i]) >> 2, 2580);
        for (k = 0; k < 4u; k++) {
            int32_t o = c[BUS_FX.comb_i[k]];
            BUS_FX.comb_lp[k] = o + mulq15r(BUS_FX.comb_lp[k] - o, 32767 - damp);
            c[BUS_FX.comb_i[k]] = (int16_t)clamp(in[k & 1u] + sh_tz(BUS_FX.comb_lp[k] * size, 15), -32768, 32767);
            if (++BUS_FX.comb_i[k] >= REV_COMB[k])
                BUS_FX.comb_i[k] = 0;
            a[k & 1u] += o;
            c += REV_COMB[k];
        }
        c = BUS_U.ap;
        for (k = 0; k < 2u; k++) {
            int32_t x = a[k], o = c[BUS_FX.ap_i[k]], v = x + sh_tz(o, 1);
            c[BUS_FX.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
            x = o - x;
            if (++BUS_FX.ap_i[k] >= REV_AP[k])
                BUS_FX.ap_i[k] = 0;
            c += REV_AP[k];
            a[k] = 2 * x + ((x * 11469) >> 15);
        }
        ol[i] += a[0];
        orr[i] += a[1];
    }
}

static __attribute__((noinline)) void BUS_FN(hall_gains)(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < HL_NL; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        BUS_HL.g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
    BUS_HL.sz = (int16_t)(s + 1);
}

static __attribute__((noinline)) void BUS_FN(rev_hall)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    int16_t *b = BUS_COMB, *a = BUS_U.ap, *ax = BUS_X;
    uint32_t i, k, s, m, d;
    int32_t kd = HL_KD(song.g[G_RDAMP]);
    int32_t xp = BUS_HL.x, hp = BUS_HL.hp, he = BUS_HL.he, mp = BUS_HL.m, sp = BUS_HL.s;
    int32_t xs = BUS_HL.xs, hps = BUS_HL.hps, hes = BUS_HL.hes;
    (void)n;
    if (BUS_HL.sz != song.g[G_RSIZE] + 1)
        BUS_FN(hall_gains)(song.g[G_RSIZE]);
    for (i = 0; i < HL_NC; i++) {
        int32_t m0 = (il[2u * i] + ir[2u * i]) >> 1, m1 = (il[2u * i + 1u] + ir[2u * i + 1u]) >> 1;
        int32_t s0 = (il[2u * i] - ir[2u * i]) >> 1, s1 = (il[2u * i + 1u] - ir[2u * i + 1u]) >> 1;
        int32_t x = (xp + 2 * m0 + m1) >> 2, y = (xs + 2 * s0 + s1) >> 2, v;
        xp = m1;
        xs = s1;
        x = mulq15(clamp(x, -262143, 262143), 2580);
        v = x - hp + he;
        he = v & 31;
        hp += v >> 5;
        BUS_HL.bx[i] = x - hp;
        y = mulq15(clamp(y, -262143, 262143), 2580);
        v = y - hps + hes;
        hes = v & 31;
        hps += v >> 5;
        BUS_HL.bs[i] = y - hps;
    }
    BUS_HL.x = xp, BUS_HL.hp = hp, BUS_HL.he = he;
    BUS_HL.xs = xs, BUS_HL.hps = hps, BUS_HL.hes = hes;
    for (k = 0; k < HL_NAP; k++) {
        d = BUS_HL.d[k];
        HL_RUNS(d, HL_AP[k], m, s, hall_ap(a + d, HL_APG[k], BUS_HL.bx + s, m));
        BUS_HL.d[k] = (uint16_t)d;
        a += HL_AP[k];
        d = BUS_HL.ds[k];
        HL_RUNS(d, HL_AP[k], m, s, hall_ap(ax + d, HL_APG[k], BUS_HL.bs + s, m));
        BUS_HL.ds[k] = (uint16_t)d;
        ax += HL_AP[k];
    }
    BUS_HL.ph += HL_LFO;
    for (k = 0; k < HL_NL; k++) {
        int32_t g = BUS_HL.g[k], f = 0;
        if ((HL_LPM >> k) & 1u)
            d = BUS_HL.i[k];
        else {
            uint32_t r = (uint32_t)(((HL_MOD + 2) << 8) +
                                    ((osc_sine(BUS_HL.ph * (1u + (k & 1u)) + k * 0x2C000000u) * HL_MOD) >> 7));
            f = (int32_t)(r & 255u);
            d = BUS_HL.i[k] + (r >> 8);
            d = d >= HL_LEN[k] ? d - HL_LEN[k] : d;
        }
        if ((HL_LPM >> k) & 1u) {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end_lp(b + d, BUS_HL.y[k] + s, m, g, &BUS_HL.lp[k], &BUS_HL.le[k], kd));
        } else {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end(b + d, f, BUS_HL.y[k] + s, m, g));
        }
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t y0 = BUS_HL.y[0][i], y1 = BUS_HL.y[1][i], y2 = BUS_HL.y[2][i], y3 = BUS_HL.y[3][i];
        int32_t y4 = BUS_HL.y[4][i], y5 = BUS_HL.y[5][i], y6 = BUS_HL.y[6][i], y7 = BUS_HL.y[7][i], x = BUS_HL.bx[i], sv = BUS_HL.bs[i];
        int32_t t, p0, p1, p2, p3, p4, p5, p6, xl = x + sv, xr = x - sv;
        BUS_HL.l[i] = y0 + y3 + y4 - y7;
        BUS_HL.r[i] = y1 + y2 + y5 + y6;
        t = y1 + y2 + y3 + y4 + y5 + y6 + y7;
        p0 = y2 + y3 + y5, p1 = y3 + y4 + y6, p2 = y4 + y5 + y7, p3 = y5 + y6 + y1;
        p4 = y6 + y7 + y2, p5 = y7 + y1 + y3, p6 = y1 + y2 + y4;
        y0 += t;
        BUS_HL.y[0][i] = (int16_t)clamp(t + xl, -32768, 32767);
        BUS_HL.y[1][i] = (int16_t)clamp(2 * p0 + y1 - y0 + xr, -32768, 32767);
        BUS_HL.y[2][i] = (int16_t)clamp(2 * p1 + y2 - y0 + xr, -32768, 32767);
        BUS_HL.y[3][i] = (int16_t)clamp(2 * p2 + y3 - y0 + xl, -32768, 32767);
        BUS_HL.y[4][i] = (int16_t)clamp(2 * p3 + y4 - y0 + xl, -32768, 32767);
        BUS_HL.y[5][i] = (int16_t)clamp(2 * p4 + y5 - y0 + xr, -32768, 32767);
        BUS_HL.y[6][i] = (int16_t)clamp(2 * p5 + y6 - y0 + xr, -32768, 32767);
        BUS_HL.y[7][i] = (int16_t)clamp(2 * p6 + y7 - y0 - xl, -32768, 32767);
    }
    b = BUS_COMB;
    for (k = 0; k < HL_NL; k++) {
        d = BUS_HL.i[k];
        HL_RUNS(d, HL_LEN[k], m, s, for (i = 0; i < m; i++) b[d + i] = BUS_HL.y[k][s + i]; if (!d) b[HL_LEN[k]] = b[0]);
        BUS_HL.i[k] = (uint16_t)d;
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t mm = (BUS_HL.l[i] + BUS_HL.r[i]) * HL_OUT, ss = (BUS_HL.l[i] - BUS_HL.r[i]) * HL_OUT;
        int32_t m0 = (mp + mm) >> 1, s0 = (sp + ss) >> 1;
        ol[2u * i] += m0 + s0;
        orr[2u * i] += m0 - s0;
        ol[2u * i + 1u] += mm + ss;
        orr[2u * i + 1u] += mm - ss;
        mp = mm;
        sp = ss;
    }
    BUS_HL.m = mp, BUS_HL.s = sp;
}

static __attribute__((noinline)) void BUS_FN(rev_plate)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    int16_t *ca = BUS_COMB, *cb = BUS_U.ap;
    int16_t *b0 = ca + PL_OFF[0], *b1 = cb + PL_OFF[1], *b2 = cb + PL_OFF[2], *b3 = cb + PL_OFF[3], *b4 = ca + PL_OFF[4];
    int16_t *b5 = ca + PL_OFF[5], *b6 = ca + PL_OFF[6], *b7 = cb + PL_OFF[7], *b8 = ca + PL_OFF[8], *b9 = ca + PL_OFF[9];
    int16_t *r0 = BUS_X + PL_XOFF0, *r1 = BUS_X + PL_XOFF1, *r2 = BUS_X + PL_XOFF2, *r3 = BUS_X + PL_XOFF3;
    uint32_t w0 = BUS_FX.pl_w[0], w1 = BUS_FX.pl_w[1], w2 = BUS_FX.pl_w[2], w3 = BUS_FX.pl_w[3], w4 = BUS_FX.pl_w[4];
    uint32_t w5 = BUS_FX.pl_w[5], w6 = BUS_FX.pl_w[6], w7 = BUS_FX.pl_w[7], w8 = BUS_FX.pl_w[8], w9 = BUS_FX.pl_w[9];
    uint32_t i, ph1 = BUS_FX.pl_ph1, ph2 = BUS_FX.pl_ph2;
    int32_t krt = plate_gain(song.g[G_RSIZE]), klp = plate_damp(song.g[G_RDAMP]), kap = PL_KAP;
    int32_t lp1 = BUS_FX.pl_lp[0], lp2 = BUS_FX.pl_lp[1], le1 = BUS_FX.pl_le[0], le2 = BUS_FX.pl_le[1];
    int32_t xp = BUS_HL.x, xq = BUS_HL.xs, mp = BUS_HL.m, sp = BUS_HL.s;
    for (i = 0; i < n / 2u; i++) {
        int32_t x = sh_tz(xp + 2 * il[2u * i] + il[2u * i + 1u], 2), xr = sh_tz(xq + 2 * ir[2u * i] + ir[2u * i + 1u], 2);
        int32_t acc, apl, apr, e, o1, o2, mm, ss;
        uint32_t q;
        xp = il[2u * i + 1u];
        xq = ir[2u * i + 1u];
        x = x < -262143 ? -262143 : x > 262143 ? 262143 : x;
        xr = xr < -262143 ? -262143 : xr > 262143 ? 262143 : xr;
        acc = pl_c16(sh_tz(x * PL_IN, 12));
        acc = pl_ap(b0, w0, PL_LEN[0], acc, kap, -kap);
        acc = pl_ap(b1, w1, PL_LEN[1], acc, kap, -kap);
        acc = pl_ap(b2, w2, PL_LEN[2], acc, kap, -kap);
        acc = pl_ap(b3, w3, PL_LEN[3], acc, kap, -kap);
        apl = pl_c16(acc);
        acc = pl_c16(sh_tz(xr * PL_IN, 12));
        acc = pl_ap(r0, w0, PL_LEN[0], acc, kap, -kap);
        acc = pl_ap(r1, w1, PL_LEN[1], acc, kap, -kap);
        acc = pl_ap(r2, w2, PL_LEN[2], acc, kap, -kap);
        acc = pl_ap(r3, w3, PL_LEN[3], acc, kap, -kap);
        apr = pl_c16(acc);
        ph2 += PL_INC2;
        q = (uint32_t)(PL_BASE2 + ((osc_sine(ph2 + 0x40000000u) * PL_DEP2) >> 15));
        e = pl_tap(b9, w9, q, PL_LEN[9]);
        acc = pl_c16(apl + sh_tz(e * krt, 15));
        e = (acc - lp1) * klp + le1, le1 = e & 32767, lp1 += e >> 15;
        acc = pl_ap(b4, w4, PL_LEN[4], lp1, -kap, kap);
        acc = pl_ap(b5, w5, PL_LEN[5], acc, kap, -kap);
        acc = pl_c16(acc);
        b6[w6] = (int16_t)acc;
        o1 = acc;
        ph1 += PL_INC1;
        q = (uint32_t)(PL_BASE1 + ((osc_sine(ph1 + 0x40000000u) * PL_DEP1) >> 15));
        e = pl_tap(b6, w6, q, PL_LEN[6]);
        acc = pl_c16(apr + sh_tz(e * krt, 15));
        e = (acc - lp2) * klp + le2, le2 = e & 32767, lp2 += e >> 15;
        acc = pl_ap(b7, w7, PL_LEN[7], lp2, kap, -kap);
        acc = pl_ap(b8, w8, PL_LEN[8], acc, -kap, kap);
        acc = pl_c16(acc);
        b9[w9] = (int16_t)acc;
        o2 = acc;
        w0 = w0 >= PL_LEN[0] ? 0u : w0 + 1u;
        w1 = w1 >= PL_LEN[1] ? 0u : w1 + 1u;
        w2 = w2 >= PL_LEN[2] ? 0u : w2 + 1u;
        w3 = w3 >= PL_LEN[3] ? 0u : w3 + 1u;
        w4 = w4 >= PL_LEN[4] ? 0u : w4 + 1u;
        w5 = w5 >= PL_LEN[5] ? 0u : w5 + 1u;
        w6 = w6 >= PL_LEN[6] ? 0u : w6 + 1u;
        w7 = w7 >= PL_LEN[7] ? 0u : w7 + 1u;
        w8 = w8 >= PL_LEN[8] ? 0u : w8 + 1u;
        w9 = w9 >= PL_LEN[9] ? 0u : w9 + 1u;
        mm = o1 + o2;
        ss = o1 - o2;
        {
            int32_t m0 = sh_tz(mp + mm, 1), s0 = sh_tz(sp + ss, 1);
            ol[2u * i] += m0 + s0;
            orr[2u * i] += m0 - s0;
            ol[2u * i + 1u] += mm + ss;
            orr[2u * i + 1u] += mm - ss;
        }
        mp = mm;
        sp = ss;
    }
    BUS_FX.pl_w[0] = (uint16_t)w0, BUS_FX.pl_w[1] = (uint16_t)w1, BUS_FX.pl_w[2] = (uint16_t)w2, BUS_FX.pl_w[3] = (uint16_t)w3, BUS_FX.pl_w[4] = (uint16_t)w4;
    BUS_FX.pl_w[5] = (uint16_t)w5, BUS_FX.pl_w[6] = (uint16_t)w6, BUS_FX.pl_w[7] = (uint16_t)w7, BUS_FX.pl_w[8] = (uint16_t)w8, BUS_FX.pl_w[9] = (uint16_t)w9;
    BUS_FX.pl_ph1 = ph1, BUS_FX.pl_ph2 = ph2;
    BUS_FX.pl_lp[0] = lp1, BUS_FX.pl_lp[1] = lp2, BUS_FX.pl_le[0] = le1, BUS_FX.pl_le[1] = le2;
    BUS_HL.x = xp, BUS_HL.xs = xq, BUS_HL.m = mp, BUS_HL.s = sp;
}

static inline void BUS_FN(rev_run)(uint32_t ty, const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    switch (ty) {
    case 2: BUS_FN(rev_hall)(il, ir, ol, orr, n); break;
    case 5: BUS_FN(rev_plate)(il, ir, ol, orr, n); break;
    default: BUS_FN(rev_room)(il, ir, ol, orr, n); break;
    }
}

static void BUS_FN(rev_clear)(void)
{
    uint32_t i;
    memset(BUS_COMB, 0, sizeof BUS_COMB);
    memset(&BUS_U, 0, sizeof BUS_U);
    memset(BUS_X, 0, sizeof BUS_X);
    for (i = 0; i < 4u; i++)
        BUS_FX.comb_lp[i] = 0;
    for (i = 0; i < HL_NL; i++)
        BUS_HL.lp[i] = BUS_HL.le[i] = 0;
    for (i = 0; i < 10u; i++)
        BUS_FX.pl_w[i] = 0;
    BUS_FX.pl_lp[0] = BUS_FX.pl_lp[1] = BUS_FX.pl_le[0] = BUS_FX.pl_le[1] = 0;
    BUS_FX.pl_ph1 = BUS_FX.pl_ph2 = 0;
    BUS_HL.x = BUS_HL.m = BUS_HL.s = BUS_HL.hp = BUS_HL.he = 0;
    BUS_HL.xs = BUS_HL.hps = BUS_HL.hes = 0;
}

static __attribute__((noinline)) void BUS_FN(rev_fade_out)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    int32_t *tl = pscr.buf, *tr = pscr.bufR, g = 65536, d = 65536 / (int32_t)n;
    uint32_t i;
    for (i = 0; i < n; i++)
        tl[i] = tr[i] = 0;
    BUS_FN(rev_run)(BUS_FX.rtype, il, ir, tl, tr, n);
    for (i = 0; i < n; i++, g -= d) {
        ol[i] += mulq16(tl[i], (uint32_t)g);
        orr[i] += mulq16(tr[i], (uint32_t)g);
    }
    BUS_FN(rev_clear)();
}
static __attribute__((noinline)) void BUS_FN(rev_switch)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n, int32_t rt)
{
    BUS_FN(rev_fade_out)(il, ir, ol, orr, n);
    BUS_FX.rtype = (uint8_t)rt;
}

static __attribute__((noinline)) uint32_t BUS_FN(rev_byp)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    if (!(byp_blk & BYS_REV)) {
        BUS_FX.byp = 0;
        return 0;
    }
    if (!BUS_FX.byp) {
        BUS_FN(rev_fade_out)(il, ir, ol, orr, n);
        BUS_FX.byp = 1;
    }
    return 1;
}

static __attribute__((noinline)) void BUS_FN(rev_locut)(const int32_t **pl, const int32_t **pr, uint32_t n)
{
    const int32_t *inl = *pl, *inr = *pr;
    int32_t *x = lo_buf, *y = lo_bufr;
    int32_t v = song.g[G_RLOCUT], k = BUS_FX.lo_k, g = BUS_FX.lo_g, lp = BUS_FX.lo_lp, lq = BUS_FX.lo_lpr, kt, gt;
    uint32_t i;
    v = v < 0 ? 0 : v > 127 ? 127 : v;
    gt = v ? 4096 : 0;
    if (!v && !g)
        return;
    kt = v ? (int32_t)LOCUT_K[v] << 5 : k;
    if (!g)
        k = kt, lp = lq = 0;
    if (k == kt && g == gt) {
        int32_t k15 = k >> 5;
        for (i = 0; i < n; i++) {
            int32_t t = inl[i] - (lp >> 12), u = inr[i] - (lq >> 12);
            lp += (t * k15) >> 3;
            lq += (u * k15) >> 3;
            x[i] = inl[i] - (lp >> 12);
            y[i] = inr[i] - (lq >> 12);
        }
    } else {
        int32_t dk = kt - k, lim = (k >> 3) + 64, kst, gs = g < gt ? 4 : g > gt ? -4 : 0, k1;
        dk = dk < -lim ? -lim : dk > lim ? lim : dk;
        k1 = k + dk;
        kst = dk / (int32_t)n;
        for (i = 0; i < n; i++) {
            int32_t t = inl[i] - (lp >> 12), u = inr[i] - (lq >> 12);
            k += kst;
            g += gs;
            g = g < 0 ? 0 : g > 4096 ? 4096 : g;
            lp += (t * (k >> 5)) >> 3;
            lq += (u * (k >> 5)) >> 3;
            x[i] = inl[i] - (((lp >> 12) * g) >> 12);
            y[i] = inr[i] - (((lq >> 12) * g) >> 12);
        }
        k = k1;
        if (!g && !gt)
            k = lp = lq = 0;
    }
    BUS_FX.lo_k = k, BUS_FX.lo_g = g, BUS_FX.lo_lp = lp, BUS_FX.lo_lpr = lq;
    *pl = x;
    *pr = y;
}

static inline void BUS_FN(cho_glide)(int32_t cdepth, int32_t *cdq, int32_t *cst)
{
    int32_t t = cdepth << 8, q = BUS_FX.cho_on ? BUS_FX.cho_dq : t;
    *cdq = q;
    *cst = (t - q) >> CTL_LOG2;
    BUS_FX.cho_dq = t;
    BUS_FX.cho_on = 1;
}

#ifndef CHO_OFF
#define CHO_OFF 0x80000000u
#endif
#define CHO_BASE (75 << 8)
#define CHO_SWK 7237
#define CHO_LPK 23700
#define CHO_SAT 5461
_Static_assert(((((32767 * ((127 * 6 * 256) >> 4)) >> 11) * CHO_SWK) >> 14) + CHO_BASE + 512 < (int)(CHO_HALF << 8), "fx_bus.c: the chorus's longest read fits a side's line");
static inline int16_t BUS_FN(cho_put)(int32_t in, int32_t *bl)
{
    int32_t x = clamp(in >> 1, -32768, 32767), b = *bl;
    b += ((x - b) * CHO_LPK + 16384) >> 15;
    *bl = b;
    x = b - (((((b * b) >> 15) * b) >> 15) * CHO_SAT >> 15);
    if ((in >> 1) && song.chs) {
        BUS_FX.cho_n = BUS_FX.cho_n * 1664525u + 1013904223u;
        x += (int32_t)BUS_FX.cho_n >> 28;
    }
    return (int16_t)clamp(x, -32768, 32767);
}
static inline int32_t BUS_FN(cho_tap)(uint32_t ph, int32_t cdq, uint32_t cw, int32_t *lp, const int16_t *line)
{
    uint32_t t = ph >> 16;
    int32_t tri = (int32_t)(t < 32768u ? t : 65535u - t);
    int32_t r = CHO_BASE + ((((tri * (cdq >> 4)) >> 11) * CHO_SWK) >> 14);
    uint32_t ri = (uint32_t)r >> 8;
    int32_t f = r & 255, c0 = line[(cw - ri) & (CHO_HALF - 1u)];
    int32_t c1 = line[(cw - ri - 1u) & (CHO_HALF - 1u)], v = c0 + (((c1 - c0) * f) >> 8);
    *lp += ((v - *lp) * CHO_LPK + 16384) >> 15;
    return *lp << 1;
}
_Static_assert(CTL < 75, "fx_bus.c cho_write: a block must be shorter than the chorus's shortest read");
static __attribute__((noinline)) void BUS_FN(cho_write)(const int32_t *inl, const int32_t *inr, uint32_t n, uint32_t cw)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        BUS_CHO[(cw + i) & (CHO_HALF - 1u)] = BUS_FN(cho_put)(inl[i], &BUS_FX.cho_bl);
        BUS_CHO[CHO_HALF + ((cw + i) & (CHO_HALF - 1u))] = BUS_FN(cho_put)(inr[i], &BUS_FX.cho_br);
    }
}

static __attribute__((noinline)) void BUS_FN(rev_stage)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    int32_t rt = (int32_t)rtype_run(song.g[G_RTYPE]);
    BUS_FN(rev_locut)(&il, &ir, n);
    if (BUS_FN(rev_byp)(il, ir, ol, orr, n))
        return;
    if (rt != BUS_FX.rtype)
        BUS_FN(rev_switch)(il, ir, ol, orr, n, rt);
    else
        BUS_FN(rev_run)((uint32_t)rt, il, ir, ol, orr, n);
}

#ifndef CHO_ZRUN
#define CHO_ZRUN (CHO_LEN + 32u)
#endif
#ifdef CHO_SKIP_STATS
static uint32_t BUS_FN(cho_skipped);
#endif
static __attribute__((noinline)) void BUS_FN(cho_zrun)(const int32_t *inl, const int32_t *inr, uint32_t n)
{
    uint32_t i, nz = 0, z = BUS_FX.cho_z;
    for (i = 0; i < n && !nz; i++)
        nz = (uint32_t)(inl[i] >> 1) | (uint32_t)(inr[i] >> 1);
#ifdef CHO_NOSKIP
    BUS_FX.cho_zs = 0;
#else
    BUS_FX.cho_zs = (uint8_t)(!nz && z >= CHO_ZRUN);
#endif
    z = nz ? 0u : (z + n < CHO_ZRUN ? z + n : CHO_ZRUN);
    BUS_FX.cho_z = (uint16_t)z;
}

#ifndef DLY_PP_K
#define DLY_PP_K(c) ((c) * 50926 >> 15 > 32767 ? 32767 : (c) * 50926 >> 15)
#endif
static inline void BUS_FN(dly_spread)(int32_t *l, int32_t *r, int32_t k)
{
    int32_t md = (*l + *r) >> 1, sd = (*l - *r) >> 1;
    sd = ((sd >> 4) * (k >> 3)) >> 8;
    *l = md + sd;
    *r = md - sd;
}
#define DM_STEP 128
static __attribute__((noinline)) void BUS_FN(dly_mod)(uint32_t dl, const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr,
                                                      uint32_t n, uint32_t pp)
{
    const uint32_t m = DLY_HALF - 1u;
    int16_t *la = BUS_DLY, *lb = BUS_DLY + DLY_HALF;
    uint32_t i, pl = BUS_FX.dm_pl, pr = BUS_FX.dm_pr + 0x80000000u;
    uint32_t inc = LFO_INC[clamp(song.g[G_DMRATE], 0, 127)], w = BUS_FX.dly_w, ppos, qpos, pstep, qstep;
    int32_t dda = ch_ddl << CTL_LOG2, dds = ch_dd - ch_ddl, dd;
    ch_ddl = ch_dd;
    int32_t dma = ch_mx << CTL_LOG2, dms, dmix = mulq15(ch_wd, byp_dg);
    dms = dmix - ch_mx;
    ch_mx = dmix;
    int32_t fbs, fb = dfb_glide(&fbs), col = 2000 + song.g[G_DCOLOR] * 240;
    int32_t sk = pp ? clamp(song.g[G_PINGSPREAD], 0, 100) * 32768 / 100 : 32768;
    if (pp)
        col = DLY_PP_K(col);
    int32_t cdepth = SV_CDEP, dev = clamp(song.g[G_DMDEP], 0, 100) * 1129, cap = (int32_t)(dl << 6);
    int32_t xl = BUS_FX.dm_xl, xr = BUS_FX.dm_xr, el, er, sl, sr, cdq, cst, fa = BUS_FX.dly_lp, fbb = BUS_FX.dly_lpr;
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL, cw = BUS_FX.cho_w, cph = BUS_FX.cho_ph;
    int32_t room = (int32_t)(m - 2u - dl) << 8;
    cap = cap > room ? (room > 0 ? room : 0) : cap;
    dev = dev > cap ? cap : dev;
    BUS_FX.dm_dev += clamp(dev - BUS_FX.dm_dev, -DM_STEP, DM_STEP);
    dev = BUS_FX.dm_dev > cap ? cap : BUS_FX.dm_dev;
    BUS_FX.dm_dev = dev;
    BUS_FN(cho_glide)(cdepth, &cdq, &cst);
    el = ((sine_i(pl + inc) * (dev >> 3)) >> 12) << 8;
    er = ((sine_i(pr + inc + (inc >> 4)) * (dev >> 3)) >> 12) << 8;
    sl = (el - xl) >> CTL_LOG2;
    sr = (er - xr) >> CTL_LOG2;
    BUS_FX.dm_pl += inc;
    BUS_FX.dm_pr += inc + (inc >> 4);
    BUS_FN(cho_write)(chl, chr, n, cw);
    ppos = (w << 16) - (dl << 16) - (uint32_t)(xl + sl);
    pstep = 65536u - (uint32_t)sl;
    qpos = (w << 16) - (dl << 16) - (uint32_t)(xr + sr);
    qstep = 65536u - (uint32_t)sr;
    for (i = 0; i < n; i++) {
        int32_t yl, yr, a, b, ol, orr;
        cph += cinc;
        cdq += cst;
        yl = BUS_FN(cho_tap)(cph, cdq, cw, &BUS_FX.cho_lpl, BUS_CHO);
        yr = BUS_FN(cho_tap)(cph + CHO_OFF, cdq, cw, &BUS_FX.cho_lpr, BUS_CHO + CHO_HALF);
        cw++;
        dda += dds; dd = dda >> CTL_LOG2;
            mix_l[i] += CH_G(yl, dd);
        mix_r[i] += CH_G(yr, dd);
        a = dly_tap(la, m, ppos);
        b = dly_tap(lb, m, qpos);
        fa += mulq15(a - fa, col);
        fbb += mulq15(b - fbb, col);
        fb += fbs;
        if (pp) {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
        } else {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
        }
        w++;
        ppos += pstep;
        qpos += qstep;
        dma += dms; dmix = dma >> CTL_LOG2;
        ol = mulq15(a << 1, dmix);
        orr = mulq15(b << 1, dmix);
        if (sk < 32768)
            BUS_FN(dly_spread)(&ol, &orr, sk);
        mix_l[i] += ol;
        mix_r[i] += orr;
    }
    BUS_FX.cho_w = cw;
    BUS_FX.cho_ph = cph;
    BUS_FX.dly_w = w;
    BUS_FX.dly_lp = fa;
    BUS_FX.dly_lpr = fbb;
    BUS_FX.dm_xl = xl + sl * (int32_t)n;
    BUS_FX.dm_xr = xr + sr * (int32_t)n;
}

static inline void BUS_FN(fx_buses_m)(uint32_t dl, const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr, uint32_t n, uint32_t pp)
{
    const uint32_t m = DLY_HALF - 1u;
    int16_t *la = BUS_DLY, *lb = BUS_DLY + DLY_HALF;
    uint32_t i, w = BUS_FX.dly_w;
    int32_t fbs, fb = dfb_glide(&fbs), col = 2000 + song.g[G_DCOLOR] * 240;
    int32_t dda = ch_ddl << CTL_LOG2, dds = ch_dd - ch_ddl, dd;
    ch_ddl = ch_dd;
    int32_t dma = ch_mx << CTL_LOG2, dms, dmix = mulq15(ch_wd, byp_dg);
    dms = dmix - ch_mx;
    ch_mx = dmix;
    int32_t sk = pp ? clamp(song.g[G_PINGSPREAD], 0, 100) * 32768 / 100 : 32768;
    int32_t cdepth = SV_CDEP, cdq, cst, fa = BUS_FX.dly_lp, fbb = BUS_FX.dly_lpr;
    if (pp)
        col = DLY_PP_K(col);
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
    uint32_t cw = BUS_FX.cho_w, cph = BUS_FX.cho_ph, cz = BUS_FX.cho_zs;
    BUS_FN(cho_glide)(cdepth, &cdq, &cst);
    if (!cz)
        BUS_FN(cho_write)(chl, chr, n, cw);
    for (i = 0; i < n; i++) {
        int32_t yl = 0, yr = 0, a, b, ol, orr;
        if (!cz) {
            cph += cinc;
            cdq += cst;
            yl = BUS_FN(cho_tap)(cph, cdq, cw, &BUS_FX.cho_lpl, BUS_CHO);
            yr = BUS_FN(cho_tap)(cph + CHO_OFF, cdq, cw, &BUS_FX.cho_lpr, BUS_CHO + CHO_HALF);
            cw++;
            dda += dds; dd = dda >> CTL_LOG2;
            mix_l[i] += CH_G(yl, dd);
            mix_r[i] += CH_G(yr, dd);
        }
        a = la[(w - dl) & m];
        b = lb[(w - dl) & m];
        fa += mulq15(a - fa, col);
        fbb += mulq15(b - fbb, col);
        fb += fbs;
        if (pp) {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
        } else {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
        }
        w++;
        dma += dms; dmix = dma >> CTL_LOG2;
        ol = mulq15(a << 1, dmix);
        orr = mulq15(b << 1, dmix);
        if (sk < 32768)
            BUS_FN(dly_spread)(&ol, &orr, sk);
        mix_l[i] += ol;
        mix_r[i] += orr;
    }
    if (cz) {
        cw += n;
        cph += cinc * n;
#ifdef CHO_SKIP_STATS
        BUS_FN(cho_skipped)++;
#endif
    }
    BUS_FX.cho_zs = 0;
    BUS_FX.cho_w = cw;
    BUS_FX.cho_ph = cph;
    BUS_FX.dly_w = w;
    BUS_FX.dly_lp = fa;
    BUS_FX.dly_lpr = fbb;
}

static __attribute__((noinline)) void BUS_FN(cho_only)(const int32_t *chl, const int32_t *chr, uint32_t n)
{
    uint32_t i, cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL, cw = BUS_FX.cho_w, cph = BUS_FX.cho_ph;
    int32_t cdepth = SV_CDEP, cdq, cst;
    int32_t dda = ch_ddl << CTL_LOG2, dds = ch_dd - ch_ddl, dd;
    ch_ddl = ch_dd;
    BUS_FN(cho_glide)(cdepth, &cdq, &cst);
    if (BUS_FX.cho_zs) {
        cw += n;
        cph += cinc * n;
    } else {
        BUS_FN(cho_write)(chl, chr, n, cw);
        for (i = 0; i < n; i++) {
            int32_t yl, yr;
            cph += cinc;
            cdq += cst;
            yl = BUS_FN(cho_tap)(cph, cdq, cw, &BUS_FX.cho_lpl, BUS_CHO);
            yr = BUS_FN(cho_tap)(cph + CHO_OFF, cdq, cw, &BUS_FX.cho_lpr, BUS_CHO + CHO_HALF);
            cw++;
            dda += dds; dd = dda >> CTL_LOG2;
            mix_l[i] += CH_G(yl, dd);
            mix_r[i] += CH_G(yr, dd);
        }
    }
    BUS_FX.cho_zs = 0;
    BUS_FX.cho_w = cw;
    BUS_FX.cho_ph = cph;
}

static __attribute__((noinline)) void BUS_FN(dly_mod_skip)(uint32_t dl, uint32_t n)
{
    const uint32_t m = DLY_HALF - 1u;
    uint32_t pl = BUS_FX.dm_pl, pr = BUS_FX.dm_pr + 0x80000000u, inc = LFO_INC[clamp(song.g[G_DMRATE], 0, 127)];
    int32_t dev = clamp(song.g[G_DMDEP], 0, 100) * 1129, cap = (int32_t)(dl << 6), xl = BUS_FX.dm_xl, xr = BUS_FX.dm_xr, el, er;
    int32_t room = (int32_t)(m - 2u - dl) << 8;
    cap = cap > room ? (room > 0 ? room : 0) : cap;
    dev = dev > cap ? cap : dev;
    BUS_FX.dm_dev += clamp(dev - BUS_FX.dm_dev, -DM_STEP, DM_STEP);
    dev = BUS_FX.dm_dev > cap ? cap : BUS_FX.dm_dev;
    BUS_FX.dm_dev = dev;
    el = ((sine_i(pl + inc) * (dev >> 3)) >> 12) << 8;
    er = ((sine_i(pr + inc + (inc >> 4)) * (dev >> 3)) >> 12) << 8;
    BUS_FX.dm_pl += inc;
    BUS_FX.dm_pr += inc + (inc >> 4);
    BUS_FX.dm_xl = xl + ((el - xl) >> CTL_LOG2) * (int32_t)n;
    BUS_FX.dm_xr = xr + ((er - xr) >> CTL_LOG2) * (int32_t)n;
}

static __attribute__((noinline)) void BUS_FN(fx_buses_mod)(uint32_t dl, const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr,
                                                           uint32_t n, uint32_t pp)
{
    BUS_FN(dly_mod)(dl, chl, chr, dyl, dyr, n, pp);
}
