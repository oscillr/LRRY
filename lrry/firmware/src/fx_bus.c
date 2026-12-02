/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The effect chain (chorus, tempo delay, reverb: ROOM, HALL, PLATE), included by fx.c on its globals.
 * The includer defines BUS_FX BUS_HL BUS_COMB BUS_U BUS_X BUS_CHO BUS_DLY BUS_FN.
 * L/RRY 2026-12-02 (owner: "The whole unit has to be fucking stereo"; design studies/stereo-effects-plan_2026-12-02.md): every effect takes the left and the
 * right of the mix and gives back a left and a right (no mono sum anywhere). SPRING, SHIM and RESO (reverbs) and RANDOM, OCT UP (delay modes) are gone
 * (a stored one plays its replacement: fx.c rtype_run, dly_mode_run). */

/* ROOM (G_RTYPE 0): Freeverb-like, STEREO (2026-12-02): its four combs and two allpasses are split between the sides: combs 0 and 2 and allpass 0 the
 * left, combs 1 and 3 and allpass 1 the right. Each side's combs take their own side of the send and a quarter of the other (a room's walls hear both),
 * each side's output x 2.35 (two combs and one allpass where the mono ROOM had four and two in series: measured, the same tail energy as the mono ROOM
 * for a sound in the centre, 2026-12-02). Added to ol / orr */
static __attribute__((noinline)) void BUS_FN(rev_room)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + song.g[G_RSIZE] * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    if (size > 32300)
        size = 32300;                                   /* (SPACE's largest: 0.986, the combs' loop below 1) */
    for (i = 0; i < n; i++) {
        int32_t a[2] = {0, 0}, in[2];
        int16_t *c = BUS_COMB;
        in[0] = mulq15((il[i] * 3 + ir[i]) >> 2, 2580); /* 1/8 at -4 dB: level as before the allpass fix */
        in[1] = mulq15((ir[i] * 3 + il[i]) >> 2, 2580);
        for (k = 0; k < 4u; k++) {
            int32_t o = c[BUS_FX.comb_i[k]];
            BUS_FX.comb_lp[k] = o + mulq15r(BUS_FX.comb_lp[k] - o, 32767 - damp);   /* (L/RRY 1.1 REVERB_FIX: rounded to the nearest, no constant offset; the write below and the all-pass towards zero: a tail only gets smaller, and ends in exact silence) */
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
            x = o - x;                                  /* Freeverb: out = buf - in (o - v is a notch comb) */
            if (++BUS_FX.ap_i[k] >= REV_AP[k])
                BUS_FX.ap_i[k] = 0;
            c += REV_AP[k];
            a[k] = 2 * x + ((x * 11469) >> 15);         /* x 2.35 (|x| < 2^17: in 32 bits) */
        }
        ol[i] += a[0];
        orr[i] += a[1];
    }
}

/* the lines' gains for SIZE s: RT60 = 0.5 s * 2^(s / 30); a line of D samples (22.05 kHz) loses 60 dB in
 * RT60 * 22050 / D passes: g = 2^(-D * 3 log2(10) / (22050 * RT60)) = 2^(-D * 59.2 / 65536 * 2^(-s / 30)),
 * at most 0.99, over sqrt(7) (the matrix's rows have 7 entries of +-1: / sqrt(7) makes it orthogonal) */
static __attribute__((noinline)) void BUS_FN(hall_gains)(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < HL_NL; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        BUS_HL.g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
    BUS_HL.sz = (int16_t)(s + 1);
}

/* HALL (see fx.c): a block of the send (n = CTL samples: audio.c), left il and right ir. At half the rate (HL_NC samples) in passes over the block, each with
 * few states (every line is longer than a block: what the lines give in this block was written before it): the send's middle (L + R) / 2 and its side
 * (L - R) / 2, every other sample, each through its own low cut and its own two diffusers (the side's in BUS_X); the lines' ends at their drifting taps,
 * low-passed, scaled (BUS_HL.y); the outputs and the matrix, the middle into every line, the side into the left lines (0 3 4, and 7 with its sign) and out of
 * the right ones (1 2 5 6); back into the lines; the outputs back to 44.1 kHz, left = mid + side, right = mid - side, added to ol / orr. A sound in the
 * centre has no side: bit for bit the HALL of before */
static __attribute__((noinline)) void BUS_FN(rev_hall)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    int16_t *b = BUS_COMB, *a = BUS_U.ap, *ax = BUS_X;
    uint32_t i, k, s, m, d;
    int32_t kd = HL_KD(song.g[G_RDAMP]);
    int32_t xp = BUS_HL.x, hp = BUS_HL.hp, he = BUS_HL.he, mp = BUS_HL.m, sp = BUS_HL.s;
    int32_t xs = BUS_HL.xs, hps = BUS_HL.hps, hes = BUS_HL.hes;
    (void)n;
    if (BUS_HL.sz != song.g[G_RSIZE] + 1)
        BUS_FN(hall_gains)(song.g[G_RSIZE]);                   /* (SPACE: its SIZE; the lines' gains stay at most 0.99) */
    for (i = 0; i < HL_NC; i++) {
        int32_t m0 = (il[2u * i] + ir[2u * i]) >> 1, m1 = (il[2u * i + 1u] + ir[2u * i + 1u]) >> 1;
        int32_t s0 = (il[2u * i] - ir[2u * i]) >> 1, s1 = (il[2u * i + 1u] - ir[2u * i + 1u]) >> 1;
        int32_t x = (xp + 2 * m0 + m1) >> 2, y = (xs + 2 * s0 + s1) >> 2, v;   /* every other sample, 1 2 1 */
        xp = m1;
        xs = s1;
        x = mulq15(clamp(x, -262143, 262143), 2580);    /* (ROOM's level) */
        v = x - hp + he;                                /* the low cut, its step's remainder kept */
        he = v & 31;
        hp += v >> 5;
        BUS_HL.bx[i] = x - hp;
        y = mulq15(clamp(y, -262143, 262143), 2580);    /* (the side: the same) */
        v = y - hps + hes;
        hes = v & 31;
        hps += v >> 5;
        BUS_HL.bs[i] = y - hps;
    }
    BUS_HL.x = xp, BUS_HL.hp = hp, BUS_HL.he = he;
    BUS_HL.xs = xs, BUS_HL.hps = hps, BUS_HL.hes = hes;
    for (k = 0; k < HL_NAP; k++) {                      /* the diffusers: the middle's, the side's */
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
    for (k = 0; k < HL_NL; k++) {                       /* the lines' ends */
        int32_t g = BUS_HL.g[k], f = 0;
        if ((HL_LPM >> k) & 1u)
            d = BUS_HL.i[k];                                /* (low-passed: the line's end) */
        else {                                          /* (drifting: HL_MOD + 2 +- HL_MOD samples short of it) */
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
        BUS_HL.l[i] = y0 + y3 + y4 - y7;                    /* the outputs */
        BUS_HL.r[i] = y1 + y2 + y5 + y6;
        /* the matrix: C = [0 1; -1 Q], Q (7 x 7) = chi(j - i), the quadratic character mod 7 (+1 at distances
         * 1 2 4, -1 at 3 5 6): row 1 + i of Q y = 2 (the three at +1) - (the sum of the 7) + y_1+i */
        t = y1 + y2 + y3 + y4 + y5 + y6 + y7;
        p0 = y2 + y3 + y5, p1 = y3 + y4 + y6, p2 = y4 + y5 + y7, p3 = y5 + y6 + y1;
        p4 = y6 + y7 + y2, p5 = y7 + y1 + y3, p6 = y1 + y2 + y4;
        y0 += t;
        BUS_HL.y[0][i] = (int16_t)clamp(t + xl, -32768, 32767);   /* (+ the send: the middle's signs spread over the rows, the side + into the left lines, - into the right) */
        BUS_HL.y[1][i] = (int16_t)clamp(2 * p0 + y1 - y0 + xr, -32768, 32767);
        BUS_HL.y[2][i] = (int16_t)clamp(2 * p1 + y2 - y0 + xr, -32768, 32767);
        BUS_HL.y[3][i] = (int16_t)clamp(2 * p2 + y3 - y0 + xl, -32768, 32767);
        BUS_HL.y[4][i] = (int16_t)clamp(2 * p3 + y4 - y0 + xl, -32768, 32767);
        BUS_HL.y[5][i] = (int16_t)clamp(2 * p4 + y5 - y0 + xr, -32768, 32767);
        BUS_HL.y[6][i] = (int16_t)clamp(2 * p5 + y6 - y0 + xr, -32768, 32767);
        BUS_HL.y[7][i] = (int16_t)clamp(2 * p6 + y7 - y0 - xl, -32768, 32767);
    }
    b = BUS_COMB;
    for (k = 0; k < HL_NL; k++) {                       /* back into the lines (and the mirror after a wrap) */
        d = BUS_HL.i[k];
        HL_RUNS(d, HL_LEN[k], m, s, for (i = 0; i < m; i++) b[d + i] = BUS_HL.y[k][s + i]; if (!d) b[HL_LEN[k]] = b[0]);
        BUS_HL.i[k] = (uint16_t)d;
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {                       /* back to 44.1 kHz, between samples */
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

/* PLATE (see fx.c above plate_gain): a block of the send, left il and right ir (n samples), added to ol / orr. STEREO (2026-12-02): the left goes through
 * the four diffusers into the tank's first half (whose output is the left), the right through four of its own (in BUS_X, the same lengths) into the second
 * half (the right); the two halves feed each other as ever. A sound in the centre: both halves get what they got before, bit for bit. On the bus's own
 * state and lines (BUS_FX, BUS_HL, BUS_COMB, BUS_U.ap, BUS_X), as every model: handed over as pointers to a shared function it made ROOM's loop slower
 * (the host compiler no longer knew rev_comb from fx: ROOM 94 -> 119 instructions a sample) */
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
        int32_t x = sh_tz(xp + 2 * il[2u * i] + il[2u * i + 1u], 2), xr = sh_tz(xq + 2 * ir[2u * i] + ir[2u * i + 1u], 2);   /* (towards 0: a floor is an offset the loops keep) */
        int32_t acc, apl, apr, e, o1, o2, mm, ss;
        uint32_t q;
        xp = il[2u * i + 1u];
        xq = ir[2u * i + 1u];
        x = x < -262143 ? -262143 : x > 262143 ? 262143 : x;
        xr = xr < -262143 ? -262143 : xr > 262143 ? 262143 : xr;
        acc = pl_c16(sh_tz(x * PL_IN, 12));
        acc = pl_ap(b0, w0, PL_LEN[0], acc, kap, -kap);                     /* the left's four diffusers */
        acc = pl_ap(b1, w1, PL_LEN[1], acc, kap, -kap);
        acc = pl_ap(b2, w2, PL_LEN[2], acc, kap, -kap);
        acc = pl_ap(b3, w3, PL_LEN[3], acc, kap, -kap);
        apl = pl_c16(acc);
        acc = pl_c16(sh_tz(xr * PL_IN, 12));
        acc = pl_ap(r0, w0, PL_LEN[0], acc, kap, -kap);                     /* the right's (their lines in BUS_X, the same write points) */
        acc = pl_ap(r1, w1, PL_LEN[1], acc, kap, -kap);
        acc = pl_ap(r2, w2, PL_LEN[2], acc, kap, -kap);
        acc = pl_ap(r3, w3, PL_LEN[3], acc, kap, -kap);
        apr = pl_c16(acc);
        ph2 += PL_INC2;                                                     /* half 1 (the left): line 9 at its drifting read -> line 6 */
        q = (uint32_t)(PL_BASE2 + ((osc_sine(ph2 + 0x40000000u) * PL_DEP2) >> 15));
        e = pl_tap(b9, w9, q, PL_LEN[9]);
        acc = pl_c16(apl + sh_tz(e * krt, 15));
        e = (acc - lp1) * klp + le1, le1 = e & 32767, lp1 += e >> 15;       /* (its step's remainder kept) */
        acc = pl_ap(b4, w4, PL_LEN[4], lp1, -kap, kap);
        acc = pl_ap(b5, w5, PL_LEN[5], acc, kap, -kap);
        acc = pl_c16(acc);
        b6[w6] = (int16_t)acc;
        o1 = acc;
        ph1 += PL_INC1;                                                     /* half 2 (the right): line 6 at its drifting read -> line 9 */
        q = (uint32_t)(PL_BASE1 + ((osc_sine(ph1 + 0x40000000u) * PL_DEP1) >> 15));
        e = pl_tap(b6, w6, q, PL_LEN[6]);
        acc = pl_c16(apr + sh_tz(e * krt, 15));
        e = (acc - lp2) * klp + le2, le2 = e & 32767, lp2 += e >> 15;
        acc = pl_ap(b7, w7, PL_LEN[7], lp2, kap, -kap);
        acc = pl_ap(b8, w8, PL_LEN[8], acc, -kap, kap);
        acc = pl_c16(acc);
        b9[w9] = (int16_t)acc;
        o2 = acc;
        w0 = w0 >= PL_LEN[0] ? 0u : w0 + 1u;                                /* the write points on */
        w1 = w1 >= PL_LEN[1] ? 0u : w1 + 1u;
        w2 = w2 >= PL_LEN[2] ? 0u : w2 + 1u;
        w3 = w3 >= PL_LEN[3] ? 0u : w3 + 1u;
        w4 = w4 >= PL_LEN[4] ? 0u : w4 + 1u;
        w5 = w5 >= PL_LEN[5] ? 0u : w5 + 1u;
        w6 = w6 >= PL_LEN[6] ? 0u : w6 + 1u;
        w7 = w7 >= PL_LEN[7] ? 0u : w7 + 1u;
        w8 = w8 >= PL_LEN[8] ? 0u : w8 + 1u;
        w9 = w9 >= PL_LEN[9] ? 0u : w9 + 1u;
        mm = o1 + o2;                                                       /* left = 2 o1, right = 2 o2: the mid and the difference */
        ss = o1 - o2;
        {
            int32_t m0 = sh_tz(mp + mm, 1), s0 = sh_tz(sp + ss, 1);        /* back to 44.1 kHz, between samples */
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

/* the model ty's block (rtype_run's: 0 ROOM, 2 HALL, 5 PLATE), added to ol / orr */
static inline void BUS_FN(rev_run)(uint32_t ty, const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    switch (ty) {
    case 2: BUS_FN(rev_hall)(il, ir, ol, orr, n); break;
    case 5: BUS_FN(rev_plate)(il, ir, ol, orr, n); break;
    default: BUS_FN(rev_room)(il, ir, ol, orr, n); break;
    }
}

/* the reverb's buffers and states to silence (the model changed) */
static void BUS_FN(rev_clear)(void)
{
    uint32_t i;
    memset(BUS_COMB, 0, sizeof BUS_COMB);               /* (memset: libc.c a word at a time; element loops here cost ~50 k instructions */
    memset(&BUS_U, 0, sizeof BUS_U);                    /* a bus in the audio interrupt) */
    memset(BUS_X, 0, sizeof BUS_X);                     /* (HALL's side diffusers, PLATE's right diffusers) */
    for (i = 0; i < 4u; i++)
        BUS_FX.comb_lp[i] = 0;
    for (i = 0; i < HL_NL; i++)
        BUS_HL.lp[i] = BUS_HL.le[i] = 0;
    for (i = 0; i < 10u; i++)                           /* PLATE: its lines' write points, low-passes, read points' sines */
        BUS_FX.pl_w[i] = 0;
    BUS_FX.pl_lp[0] = BUS_FX.pl_lp[1] = BUS_FX.pl_le[0] = BUS_FX.pl_le[1] = 0;
    BUS_FX.pl_ph1 = BUS_FX.pl_ph2 = 0;
    BUS_HL.x = BUS_HL.m = BUS_HL.s = BUS_HL.hp = BUS_HL.he = 0;
    BUS_HL.xs = BUS_HL.hps = BUS_HL.hes = 0;
}

/* the model changed (to rt): the old one's block fades out, its buffers are cleared, the new one starts from silence. The old block is run into pscr.buf /
 * pscr.bufR (the parts' scratch, free in the send stage) */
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

/* L/RRY 1.1 BYPASS of the REVERB (byp_blk & BYS_REV, fx.c): the bus is skipped, no wet sound, the tail stops. The block where it goes on, the model runs one more block and its return fades out over the block (the way
 * rev_switch fades a model), then the buffers are cleared and the model is not run (the CPU is saved). When it goes off, the model starts again from silence. Returns 1: nothing more to run */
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

/* The REVERB LOW CUT (0.2.14, G_RLOCUT, REVERB K4): a one-pole high-pass on the reverb's input, both sides (2026-12-02), in front of every model. lp += k (x - lp);
 * out = x - lp (-3 dB at about LOCUT_HZ, 6 dB an octave below it, unity above). Q12 low-pass states (lo_lp left, lo_lpr right), k = LOCUT_K (Q15) in a Q20 variable
 * that glides: a block moves it at most 1/8 (+ a little), as a linear ramp over the block's samples, so a turned knob is no zipper. 0 = OFF: the share g (Q12) of the
 * low-pass that is subtracted glides to 0 over 1024 samples, then the states are dropped and the block is left alone (bit for bit the input); ON from there: the
 * low-passes from 0, g glides in. The results in lo_buf / lo_bufr (fx.c), the inputs are not changed; off: the inputs themselves (*pl, *pr untouched) */
static __attribute__((noinline)) void BUS_FN(rev_locut)(const int32_t **pl, const int32_t **pr, uint32_t n)
{
    const int32_t *inl = *pl, *inr = *pr;
    int32_t *x = lo_buf, *y = lo_bufr;
    int32_t v = song.g[G_RLOCUT], k = BUS_FX.lo_k, g = BUS_FX.lo_g, lp = BUS_FX.lo_lp, lq = BUS_FX.lo_lpr, kt, gt;
    uint32_t i;
    v = v < 0 ? 0 : v > 127 ? 127 : v;
    gt = v ? 4096 : 0;
    if (!v && !g)
        return;                                         /* (off and at rest: the blocks themselves, untouched) */
    kt = v ? (int32_t)LOCUT_K[v] << 5 : k;
    if (!g)
        k = kt, lp = lq = 0;                            /* (switched on: from rest) */
    if (k == kt && g == gt) {                           /* steady: the one loop */
        int32_t k15 = k >> 5;
        for (i = 0; i < n; i++) {
            int32_t t = inl[i] - (lp >> 12), u = inr[i] - (lq >> 12);
            lp += (t * k15) >> 3;
            lq += (u * k15) >> 3;
            x[i] = inl[i] - (lp >> 12);
            y[i] = inr[i] - (lq >> 12);
        }
    } else {                                            /* gliding: k to kt, g to gt */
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
            k = lp = lq = 0;                            /* (faded out: rest) */
    }
    BUS_FX.lo_k = k, BUS_FX.lo_g = g, BUS_FX.lo_lp = lp, BUS_FX.lo_lpr = lq;
    *pl = x;
    *pr = y;
}

/* the chorus's DEPTH over a block (0.2.9): from the depth the last block reached (*cdq, Q8) to this block's (cdepth), *cst a sample
 * (the read point's sweep is the triangle x depth: a depth that jumped at a block's start jumped the read point, up to ~3 samples a block
 * while PERFORM's SPACE or the matrix moved it: a click a block, a buzz at 1.4 kHz). The loops read (sine + 32768) x (cdq >> 4) >> 12: a
 * depth that holds (cst 0, cdq = cdepth << 8) gives (sine + 32768) x cdepth >> 8 exactly, as before (bit for bit). What a block cannot
 * reach (under 32 / 256 of a sample of depth) the next one starts from */
static inline void BUS_FN(cho_glide)(int32_t cdepth, int32_t *cdq, int32_t *cst)
{
    int32_t t = cdepth << 8, q = BUS_FX.cho_on ? BUS_FX.cho_dq : t;
    *cdq = q;
    *cst = (t - q) >> CTL_LOG2;
    BUS_FX.cho_dq = t;
    BUS_FX.cho_on = 1;
}

/* The chorus (L/RRY, from DUELL 1.4, the owner's choice 2026-11-23, DUELL research/chorus-study_2026-11-22.html A): a bucket-brigade (BBD) chorus
 * after the Juno-60 / 106: a line per side, read at a point each moved by one triangle LFO in opposite directions (no stop at the ends: the pitch
 * shift is steady, then turns), each read 1.7 ms + the sweep: DEPTH 60 (the default) sweeps 1.7 .. 5.3 ms as the Juno, DEPTH 127 up to 9.3 ms.
 * Before each line (cho_put) a one-pole low-pass (~9 kHz) and a soft saturation (x - x^3 / 6: -1.6 dB at full scale, none when quiet)
 * and a very faint hiss (~ -78 dBFS, only while a sound is sent: silence stays exactly 0); after it (cho_tap) the same low-pass on each
 * read point (*lp, the left's and the right's own state). RATE and DEPTH are the knobs they were.
 * STEREO (2026-12-02, owner: "I definitely want the chorus to be full stereo"): the left of the mix goes into the left line (BUS_CHO's first half), the
 * right into the right line (its second half); the left output reads the left line, the right output the right line half a turn (CHO_OFF) on. A
 * sound in the centre: both lines alike, the two outputs as the one-line stereo chorus gave them. The longest read is 413 samples (DEPTH 127), so a half of
 * 1024 holds it. DEPTH 0: both points at 1.7 ms */
#ifndef CHO_OFF
#define CHO_OFF 0x80000000u                             /* half a turn: the triangle's opposite (see SPEC: the chorus) */
#endif
#define CHO_BASE (75 << 8)                              /* the shortest read, Q8 samples (1.7 ms) */
#define CHO_SWK 7237                                    /* the sweep per DEPTH, Q14: DEPTH 60 (cdepth 360) sweeps 159 samples (3.6 ms) */
#define CHO_LPK 23700                                   /* the BBD's low-passes, Q15 (one pole, ~9 kHz at 44.1 kHz) */
#define CHO_SAT 5461                                    /* the soft saturation x - x^3 / 6, Q15 (1/6) */
_Static_assert(((((32767 * ((127 * 6 * 256) >> 4)) >> 11) * CHO_SWK) >> 14) + CHO_BASE + 512 < (int)(CHO_HALF << 8), "fx_bus.c: the chorus's longest read fits a side's line");
static inline int16_t BUS_FN(cho_put)(int32_t in, int32_t *bl)
{
    int32_t x = clamp(in >> 1, -32768, 32767), b = *bl;
    b += ((x - b) * CHO_LPK + 16384) >> 15;             /* (rounded: a low-pass that settles to exactly 0 on silence, see cho_zrun) */
    *bl = b;
    x = b - (((((b * b) >> 15) * b) >> 15) * CHO_SAT >> 15);
    if ((in >> 1) && song.chs) {                        /* the hiss, while a sound is sent and HISS is ON (core.h G_CHS) */
        BUS_FX.cho_n = BUS_FX.cho_n * 1664525u + 1013904223u;
        x += (int32_t)BUS_FX.cho_n >> 28;
    }
    return (int16_t)clamp(x, -32768, 32767);
}
static inline int32_t BUS_FN(cho_tap)(uint32_t ph, int32_t cdq, uint32_t cw, int32_t *lp, const int16_t *line)
{
    uint32_t t = ph >> 16;
    int32_t tri = (int32_t)(t < 32768u ? t : 65535u - t);   /* the triangle, 0 .. 32767 */
    int32_t r = CHO_BASE + ((((tri * (cdq >> 4)) >> 11) * CHO_SWK) >> 14);
    uint32_t ri = (uint32_t)r >> 8;
    int32_t f = r & 255, c0 = line[(cw - ri) & (CHO_HALF - 1u)];
    int32_t c1 = line[(cw - ri - 1u) & (CHO_HALF - 1u)], v = c0 + (((c1 - c0) * f) >> 8);
    *lp += ((v - *lp) * CHO_LPK + 16384) >> 15;
    return *lp << 1;
}
/* a block of the chorus's input into the lines (cho_put each sample), from cw on: written before the loop that reads the block, not sample by sample in it
 * (DUELL 1.4): a read is never nearer than 75 samples (CHO_BASE) and a block is CTL (32), so every read finds the same samples; this keeps the BBD's
 * low-pass, saturation and hiss out of the fast RAM block (dly_mod, fx_buses_mod: they run there) and in the flash */
_Static_assert(CTL < 75, "fx_bus.c cho_write: a block must be shorter than the chorus's shortest read");
static __attribute__((noinline)) void BUS_FN(cho_write)(const int32_t *inl, const int32_t *inr, uint32_t n, uint32_t cw)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        BUS_CHO[(cw + i) & (CHO_HALF - 1u)] = BUS_FN(cho_put)(inl[i], &BUS_FX.cho_bl);
        BUS_CHO[CHO_HALF + ((cw + i) & (CHO_HALF - 1u))] = BUS_FN(cho_put)(inr[i], &BUS_FX.cho_br);
    }
}

/* The REVERB, the chain's last stage (owner 2026-11-23: CHORUS -> DELAY -> REVERB, each with one MIX): il / ir the left and the right of what the delay stage
 * gives (the dry through the chorus and the delay, at the reverb's wet gain: fx.c mix_sends), the model adds its left and right to ol / orr */
static __attribute__((noinline)) void BUS_FN(rev_stage)(const int32_t *il, const int32_t *ir, int32_t *ol, int32_t *orr, uint32_t n)
{
    int32_t rt = (int32_t)rtype_run(song.g[G_RTYPE]);
    BUS_FN(rev_locut)(&il, &ir, n);                     /* (0.2.14: the reverb's low cut, before every model) */
    if (BUS_FN(rev_byp)(il, ir, ol, orr, n))
        return;                                         /* (L/RRY 1.1 BYPASS of the REVERB) */
    if (rt != BUS_FX.rtype)
        BUS_FN(rev_switch)(il, ir, ol, orr, n, rt);
    else
        BUS_FN(rev_run)((uint32_t)rt, il, ir, ol, orr, n);
}

/* L/RRY 0.2.21: the chorus loop is left out of a block that cannot give anything. The loops (fx_buses_m, dly_mod) write the inputs >> 1 (clamped to
 * 16 bits) into the lines BUS_CHO; cho_zrun, called by fx.c fx_chain before the loops run, counts the samples in a row where both inputs were 0
 * (cho_z, saturating at CHO_ZRUN: both lines are 0; L/RRY 1.4 chorus: CHO_LEN + 32, the BBD's low-pass before the line settles to
 * exactly 0 within a few samples of silence, those writes are overwritten by then). If this block's inputs are all 0 as well and both lines were 0 before it, every tap reads 0
 * whatever the depth, so the chorus adds exactly 0 to the mix: fx_buses_m (the plain bus) then leaves the chorus out (cho_zs), only its
 * state moving on (write index, LFO phase; the depth glide's state in cho_glide), the same values as the loop leaves; nothing else changes (bit for bit:
 * tests/chorusskip_test.c, built with -DCHO_NOSKIP for the loop as it was). dly_mod (hot RAM) runs the chorus always. */
#ifndef CHO_ZRUN
#define CHO_ZRUN (CHO_LEN + 32u)
#endif
#ifdef CHO_SKIP_STATS
static uint32_t BUS_FN(cho_skipped);                    /* (tests/chorusskip_test.c: the blocks fx_buses_m left the chorus out of) */
#endif
static __attribute__((noinline)) void BUS_FN(cho_zrun)(const int32_t *inl, const int32_t *inr, uint32_t n)
{
    uint32_t i, nz = 0, z = BUS_FX.cho_z;
    for (i = 0; i < n && !nz; i++)                      /* (a sounding bus ends the scan at its first samples) */
        nz = (uint32_t)(inl[i] >> 1) | (uint32_t)(inr[i] >> 1);   /* (what the loops write: 0 for an input of 0 or 1) */
#ifdef CHO_NOSKIP
    BUS_FX.cho_zs = 0;
#else
    BUS_FX.cho_zs = (uint8_t)(!nz && z >= CHO_ZRUN);
#endif
    z = nz ? 0u : (z + n < CHO_ZRUN ? z + n : CHO_ZRUN);
    BUS_FX.cho_z = (uint16_t)z;
}

/* The DELAY, STEREO (2026-12-02): two lines, the left in dly_buf's first half, the right in its second (DLY_HALF each, 0.74 s: a longer time halves until it
 * fits, fx.c delay_split), each with its own feedback low-pass (COLOR: dly_lp, dly_lpr). Their inputs: the left and the right of the mix at the chorus's dry
 * gain (dyl, dyr) plus the chorus's left and right output (the chain). DIGITAL: each line feeds itself back, the left return is the left line, the right
 * the right line. PING-PONG: the lines feed each other (the left's end through its low-pass into the right, the right's end through its own into the left:
 * FDBK squared a round trip, as the one-line PING-PONG had; each low-pass a little more open, DLY_PP_K, so the two of a round trip are as dark as the one
 * low-pass of the one-line PING-PONG, and a sound starting on the right is the mirror of one starting on the left), so a sound on the left bounces left,
 * right, left ..., one on the right starts on the right; a sound in the centre echoes in both at once (owner's yes 2026-12-02 to the true stereo PING-PONG). SPREAD (PING-PONG) scales the
 * returns' left-right difference: 100 % as it is, 0 % centred. The returns, at the delay's MIX (dmix), and the chorus's output at the delay's dry
 * gain (dd) are added to the mix (mix_l, mix_r) */
#ifndef DLY_PP_K
#define DLY_PP_K(c) ((c) * 50926 >> 15 > 32767 ? 32767 : (c) * 50926 >> 15)   /* PING-PONG's two low-passes a round trip: each at 1.55 x the coefficient (two poles there are -3 dB where the one was) */
#endif
static inline void BUS_FN(dly_spread)(int32_t *l, int32_t *r, int32_t k)
{
    int32_t md = (*l + *r) >> 1, sd = (*l - *r) >> 1;
    sd = ((sd >> 4) * (k >> 3)) >> 8;
    *l = md + sd;
    *r = md - sd;
}
/* The delay's MODULATION (L/RRY 0.2.5, SPEC 5c.2): the delay time wobbles, a tape / chorus-like movement, with its own small LFO (not
 * LFO 1 / 2, not the matrix): G_DMDEP DEPTH (0 off .. 100: the time swings +- 10 ms, never more than a quarter of the delay time, so a short
 * delay keeps its feel) and G_DMRATE RATE (the chorus's rates, 0.05 .. 3.4 Hz). DEPTH 0 and at rest: fx_buses_m runs the loop below it
 * as ever (no cost); this runs while DEPTH > 0 and while the depth glides back to 0.
 * The left line is read at dl + oL, the right line at dl + oR (linear interpolation, dly_tap): oL = dev sin(pl), oR = dev sin(pr + 1/2 turn), pr
 * running 1/16 faster than pl, so they start in opposite phase and drift: the two sides never wobble together. Each line is fed back as in
 * fx_buses_m (DIGITAL: itself, PING-PONG: the other). Per sample two interpolated reads (the read positions run on, one add each); the LFOs once a
 * block: the offsets run on a straight line between the block's two sine values from where they were (so a change of DEPTH, RATE or the delay time
 * never jumps), and the depth reached glides at most half a sample a block (0.6 s from 0 to the top): no click turning DEPTH. */
#define DM_STEP 128                                     /* the depth glides at most 0.5 sample (Q8) a block */
static __attribute__((noinline)) void BUS_FN(dly_mod)(uint32_t dl, const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr,
                                                      uint32_t n, uint32_t pp)
{
    const uint32_t m = DLY_HALF - 1u;
    int16_t *la = BUS_DLY, *lb = BUS_DLY + DLY_HALF;
    uint32_t i, pl = BUS_FX.dm_pl, pr = BUS_FX.dm_pr + 0x80000000u;
    uint32_t inc = LFO_INC[clamp(song.g[G_DMRATE], 0, 127)], w = BUS_FX.dly_w, ppos, qpos, pstep, qstep;
    const int32_t dd = ch_dd;                           /* (the delay's dry gain: fx.c ch_dd) */
    int32_t fb = mulq15(SV_DFB, byp_dg), col = 2000 + song.g[G_DCOLOR] * 240, dmix = mulq15(ch_wd, byp_dg);   /* (byp_dg: the BYPASS of the DELAY, 32768 = on) */
    int32_t sk = pp ? clamp(song.g[G_PINGSPREAD], 0, 100) * 32768 / 100 : 32768;
    if (pp)
        col = DLY_PP_K(col);
    int32_t cdepth = SV_CDEP, dev = clamp(song.g[G_DMDEP], 0, 100) * 1129, cap = (int32_t)(dl << 6);
    int32_t xl = BUS_FX.dm_xl, xr = BUS_FX.dm_xr, el, er, sl, sr, cdq, cst, fa = BUS_FX.dly_lp, fbb = BUS_FX.dly_lpr;
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL, cw = BUS_FX.cho_w, cph = BUS_FX.cho_ph;
    int32_t room = (int32_t)(m - 2u - dl) << 8;         /* the line's end: a tap never reads past the oldest sample */
    cap = cap > room ? (room > 0 ? room : 0) : cap;
    dev = dev > cap ? cap : dev;                        /* (the target, Q8 samples: 100 % = 441 samples = 10 ms, 1129 a percent) */
    BUS_FX.dm_dev += clamp(dev - BUS_FX.dm_dev, -DM_STEP, DM_STEP);
    dev = BUS_FX.dm_dev > cap ? cap : BUS_FX.dm_dev;
    BUS_FX.dm_dev = dev;
    BUS_FN(cho_glide)(cdepth, &cdq, &cst);
    el = ((sine_i(pl + inc) * (dev >> 3)) >> 12) << 8;  /* where the offsets are to be at the block's end (Q16) */
    er = ((sine_i(pr + inc + (inc >> 4)) * (dev >> 3)) >> 12) << 8;
    sl = (el - xl) >> CTL_LOG2;
    sr = (er - xr) >> CTL_LOG2;
    BUS_FX.dm_pl += inc;
    BUS_FX.dm_pr += inc + (inc >> 4);
    BUS_FN(cho_write)(chl, chr, n, cw);                 /* (the chorus's block into its lines first: cho_write) */
    /* the read positions (Q16): w - delay; a sample on they move by 1 less the offset's step */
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
        mix_l[i] += CH_G(yl, dd);                       /* (the chain: the chorus's output out at the delay's dry gain, and into the delay) */
        mix_r[i] += CH_G(yr, dd);
        a = dly_tap(la, m, ppos);
        b = dly_tap(lb, m, qpos);
        fa += mulq15(a - fa, col);
        fbb += mulq15(b - fbb, col);
        if (pp) {                                       /* PING-PONG: each line's end (low-passed) into the other */
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
        } else {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
        }
        w++;
        ppos += pstep;
        qpos += qstep;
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

/* the chorus and the delay for one block (the delay time dl, pp: PING-PONG); the returns are added to the mix. While the delay's modulation runs, fx_buses_mod
 * (below) is called instead */
static inline void BUS_FN(fx_buses_m)(uint32_t dl, const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr, uint32_t n, uint32_t pp)
{
    const uint32_t m = DLY_HALF - 1u;
    int16_t *la = BUS_DLY, *lb = BUS_DLY + DLY_HALF;
    uint32_t i, w = BUS_FX.dly_w;
    int32_t fb = mulq15(SV_DFB, byp_dg), col = 2000 + song.g[G_DCOLOR] * 240;   /* (byp_dg: the BYPASS of the DELAY) */
    int32_t dmix = mulq15(ch_wd, byp_dg), dd = ch_dd;   /* (the delay's MIX: its wet and dry gains, fx.c ch_wd / ch_dd) */
    int32_t sk = pp ? clamp(song.g[G_PINGSPREAD], 0, 100) * 32768 / 100 : 32768;
    int32_t cdepth = SV_CDEP, cdq, cst, fa = BUS_FX.dly_lp, fbb = BUS_FX.dly_lpr;
    if (pp)
        col = DLY_PP_K(col);
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
    uint32_t cw = BUS_FX.cho_w, cph = BUS_FX.cho_ph, cz = BUS_FX.cho_zs;
    BUS_FN(cho_glide)(cdepth, &cdq, &cst);
    if (!cz)
        BUS_FN(cho_write)(chl, chr, n, cw);             /* (the chorus's block into its lines first: cho_write) */
    for (i = 0; i < n; i++) {
        int32_t yl = 0, yr = 0, a, b, ol, orr;
        /* chorus: the BBD, 1.7 .. 9.3 ms (cz: the lines and this block's inputs are 0, the chorus gives 0: see cho_zrun) */
        if (!cz) {
            cph += cinc;
            cdq += cst;
            yl = BUS_FN(cho_tap)(cph, cdq, cw, &BUS_FX.cho_lpl, BUS_CHO);
            yr = BUS_FN(cho_tap)(cph + CHO_OFF, cdq, cw, &BUS_FX.cho_lpr, BUS_CHO + CHO_HALF);
            cw++;
            mix_l[i] += CH_G(yl, dd);                   /* (the chain: the chorus's output out at the delay's dry gain, and into the delay) */
            mix_r[i] += CH_G(yr, dd);
        }
        /* delay with a low-passed feedback */
        a = la[(w - dl) & m];
        b = lb[(w - dl) & m];
        fa += mulq15(a - fa, col);
        fbb += mulq15(b - fbb, col);
        if (pp) {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
        } else {
            la[w & m] = (int16_t)clamp(((dyl[i] + (yl & ch_dm)) >> 1) + mulq15r(fa, fb), -32768, 32767);
            lb[w & m] = (int16_t)clamp(((dyr[i] + (yr & ch_dm)) >> 1) + mulq15r(fbb, fb), -32768, 32767);
        }
        w++;
        ol = mulq15(a << 1, dmix);
        orr = mulq15(b << 1, dmix);
        if (sk < 32768)
            BUS_FN(dly_spread)(&ol, &orr, sk);
        mix_l[i] += ol;
        mix_r[i] += orr;
    }
    if (cz) {                                           /* (the loop left the chorus out: its write index and LFO run on as they would have, a sample each) */
        cw += n;
        cph += cinc * n;
#ifdef CHO_SKIP_STATS
        BUS_FN(cho_skipped)++;
#endif
    }
    BUS_FX.cho_zs = 0;                                  /* (the flag is for one block: a call that did not come through cho_zrun never skips) */
    BUS_FX.cho_w = cw;
    BUS_FX.cho_ph = cph;
    BUS_FX.dly_w = w;
    BUS_FX.dly_lp = fa;
    BUS_FX.dly_lpr = fbb;
}

/* the chorus alone, while the DELAY is idle (fx.c fx_chain: its MIX at 0 or its BYPASS on, nothing in or out; owner 2026-12-02: "if I bypass the fx or put the mix
 * on 0 ... the voice number doesn't grow"): the chorus's part of fx_buses_m, the same numbers in the same order (cz: the chorus left out as there); the delay's lines
 * are not read or written (fx.c clears them a piece a block, so it starts again from silence) */
static __attribute__((noinline)) void BUS_FN(cho_only)(const int32_t *chl, const int32_t *chr, uint32_t n)
{
    uint32_t i, cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL, cw = BUS_FX.cho_w, cph = BUS_FX.cho_ph;
    int32_t cdepth = SV_CDEP, cdq, cst, dd = ch_dd;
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
            mix_l[i] += CH_G(yl, dd);
            mix_r[i] += CH_G(yr, dd);
        }
    }
    BUS_FX.cho_zs = 0;
    BUS_FX.cho_w = cw;
    BUS_FX.cho_ph = cph;
}

/* the delay's MODULATION moving on while the delay is idle (fx.c fx_chain): dly_mod's own state steps, the same numbers (its depth's glide, the two phases,
 * the offsets at the block's end), so when the delay comes back its wobble is where it would have been */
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

/* the same as fx_buses_m while the delay's MODULATION runs: a function of its own, so the plain path above is not touched by it (DEPTH 0: no cost) */
static __attribute__((noinline)) void BUS_FN(fx_buses_mod)(uint32_t dl, const int32_t *chl, const int32_t *chr, const int32_t *dyl, const int32_t *dyr,
                                                           uint32_t n, uint32_t pp)
{
    BUS_FN(dly_mod)(dl, chl, chr, dyl, dyr, n, pp);
}
