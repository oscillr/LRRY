/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 0.2.25 (owner, the matrix round; release_drafts/MATRIX_DESTINATIONS.md): matrix moves without a step. A held sine (OSC 1 SINE) on the one part:
 *   SLEW   mod.c mx_slew: each slot's source value moves at most MX_SLEW a block. A MODW 0 -> 127 jump at a block boundary through the multimode filter (CUT, RES 40): the largest
 *          2nd difference after the jump, in 1/1000 of the peak, at most 60 (the study: 377 before, 21 with its 6-block slew; 5 blocks here). An LFO 1 sine at the top rate
 *          (index 127) and an ENV 2 with a 10 ms attack pass the slew unchanged
 *   RAMP   fx.c mix_ramp: the same jump on PAN (the left channel) and PATCH LEVEL (TRIM, from -12 dB): at most 40; an 8 Hz LFO on PAN: at most 10
 *   BACK   the route taken away while the value is up (SRC set to OFF, an edit): the way back to the stored value is a line over one block
 *   MORPH  (hunt1) the MORPH fader moves PAN / the sends by whole steps: the open morph window counts as a route for the mix ramp (mod.c mod_mixmv)
 *   LFO 1  (hunt1) the LFO's own depths move at most MX_SLEW a block like a matrix source
 *   AMP ENV, TWIN FILTER, SUB LEVEL, CYCLE: the matrix destinations without a step
 *   REST   a route that moves none of PAN / PATCH LEVEL leaves the plain mix alone (mod_mixmv stays 0)
 * Built and run by LRRY/host_tests.sh (name: mxstep) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    printf("mxstep: %-110s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
    return ok;
}
#define NB 400u
#define NS (NB * CTL)
#define JB 200u
static int32_t ra[NS], rb[NS];
static int l2_ov;                                       /* (hunt1: LFO 1 on its own TIMBRE depth (127) on a PULSE OSC 1, with this WAVE (1 TRI, 2 SAW, 3 SQR), ~8 Hz: the direct route, not the matrix's) */
static int mv_id = -1, mv_a, mv_b;                      /* (hunt1: a MORPH between two values of one parameter: its id, End A, End B; the fader jumps 0 -> 127 at JB) */
static int tw_on, tw_cut = -5;                                       /* cloud job E: the TWIN FILTER on (TYPE LP, filter 1 CUT 30): the matrix's TWIN destinations */
static int sus_ov = -1;                                 /* (T0229: the AMP ENV DECAY check: a sustain below full, so the decay is heard) */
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

enum { O_MIX, O_L, O_WET, O_SC, O_SD, O_SIDE };   /* (O_SC, O_SD: the chorus and delay sends, as the plain mix hands them to the buses) */
enum { S_JUMP, S_LFO8, S_BACK, S_CYC };
static int sub_wv = -1;                                 /* (cloud job F: >= 0 plays the SUB LAYER of that WAVE, OCTAVE 0, from LEVEL 0 and the route's) */
/* a held sine (PHASE, DCW 0) on part 1, one matrix route src -> dst at amt; base: the destination's stored value; S_JUMP: MODW 0 -> 127 at JB, S_LFO8 LFO 1
 * sine at ~8 Hz, S_BACK: MODW 127 all along and the route's SRC set to OFF at JB. send: the sends at 100 (else 0) */
static void render(int32_t *out, int dst, int amt, int src, int base, int send, int o, int filt)
{
    static int32_t ob[2 * CTL];
    track_t *t = &trk;
    uint32_t b, i;
    clean();
    XV(t, X_O1MODEL) = (int16_t)(l2_ov ? 3 : 2);        /* OSC 1 SINE (PULSE while LFO 1 acts on its TIMBRE), nothing else sounding */
    XV(t, X_O1LVL) = 100;
    XV(t, X_O1P1) = 64;
    t->p[P_ED_FLT] = t->p[P_ED_SHP] = t->p[P_ED_PIT] = 0;
    t->p[P_LD_PIT] = t->p[P_LD_FLT] = t->p[P_LD_SHP] = t->p[P_LD_AMP] = 0;
    t->p[P_VOICE] = V_MONO;
    t->p[P_PAN] = 0;
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = (int16_t)(send ? 100 : 0);
    t->p[P_TRIM] = 100;
    t->p[P_ATK] = 0;
    t->p[P_SUS] = (int16_t)(sus_ov >= 0 ? sus_ov : 127);
    t->p[P_GLIDE] = 0;
    if (filt) {                                         /* the multimode filter: CUT low, RES 40, LP 12 dB */
        t->p[P_FREEA] = 30;
        t->p[P_FREEB] = 40;
        t->p[P_FREEC] = 0;
        t->p[P_FREED] = 1;
    }
    if (tw_on) {
        t->p[P_TWTYPE] = (int16_t)tw_on;                /* filter 2 on filter 1's CUT 30: RES 40, OFFSET tw_cut, SERIES, BLEND 0, DRIVE 20 */
        t->p[P_RES2] = 40;
        t->p[P_CUT2] = (int16_t)tw_cut;
        t->p[P_DRV2] = 20;
        XV(t, X_LINK) = 1;
    }
    if (dst > MD_AMP && dst != MD_CUT)
        t->p[mod_param((uint32_t)dst)] = (int16_t)base;
    if (sub_wv >= 0) {
        XV(t, X_SUBWAVE) = (int16_t)sub_wv;
        XV(t, X_SUBOCT) = 2;
        XV(t, X_SUBLVL) = (int16_t)base;
    }
    if (src == S_CYC) {                                 /* CYCLE LOOP, RISE / FALL 2 blocks and 5 */
        XV(t, X_CYMODE) = 0;
        XV(t, X_CYRISE) = 0;
        XV(t, X_CYFALL) = 20;
    }
    t->p[P_M1SRC] = (int16_t)(src == S_LFO8 ? MS_LFO : src == S_CYC ? MS_CYCLE : MS_MODW);
    t->p[P_M1DST] = (int16_t)dst;
    t->p[P_M1AMT] = (int16_t)amt;
    if (l2_ov) {
        uint32_t k, best = 0;
        int32_t bd = 1 << 30;
        for (k = 0; k < 128u; k++) {
            int32_t dd = (int32_t)LFO_HZ_X100[k] - 800;
            dd = dd < 0 ? -dd : dd;
            if (dd < bd)
                bd = dd, best = k;
        }
        t->p[P_LWAVE] = (int16_t)l2_ov, t->p[P_LRATE] = (int16_t)best, t->p[P_LD_SHP] = 127, t->p[P_LFADE] = 0, t->p[P_LSYNC] = 0, t->p[P_LTRIG] = 1, t->p[P_LPOL] = 0;
    }
    if (src == S_LFO8) {
        uint32_t k, best = 0;
        int32_t bd = 1 << 30;
        for (k = 0; k < 128u; k++) {
            int32_t dd = (int32_t)LFO_HZ_X100[k] - 800;
            dd = dd < 0 ? -dd : dd;
            if (dd < bd)
                bd = dd, best = k;
        }
        t->p[P_LRATE] = (int16_t)best;
        t->p[P_LWAVE] = 0, t->p[P_LFADE] = 0, t->p[P_LSYNC] = 0, t->p[P_LPOL] = 0, t->p[P_LTRIG] = 1;
    }
    if (mv_id >= 0) {                                   /* (hunt1) a MORPH of one value: End A = the Original, End B = the Original with mv_id at mv_b */
        int8_t *eb;
        t->p[mv_id] = (int16_t)mv_a;
        morph_rebase(t);                                /* both ends the Original (every value, the extension slots too) */
        morph_rebase(t);
        morph_set_amount(100);
        eb = mph.h[1][mph.top[1]];
        memcpy(eb, mph.h[0][mph.top[0]], P_COUNT);      /* (2026-11-27: End B rolls since the MORPH rules of 2026-11-26: here B is the Original exactly, then the one value) */
        memcpy(mph.hx[1][mph.top[1] % XH], mph.hx[0][mph.top[0] % XH], NX);
        eb[mv_id] = (int8_t)mv_b;
        mph.sm_r = 32768;
        morph_build(&mph);
    }
    for (b = 0; b < NB; b++) {
        if (b == 4u)
            trk_note_on(t, 57, 110);
        if (mv_id >= 0)
            mph.fader = (uint8_t)(b >= JB ? 127 : 0);
        t->mw = (uint8_t)(src == S_JUMP ? (b >= JB ? 127 : 0) : src == S_BACK ? 127 : 0);
        if (src == S_BACK && b == JB)
            t->p[P_M1SRC] = 0;
        mix_block(ob, CTL);
        for (i = 0; i < CTL; i++)
            out[b * CTL + i] = o == O_WET ? wet[i] : o == O_SC ? send_c[i] : o == O_SD ? send_d[i] : o == O_SIDE ? mix_l[i] - mix_r[i] : o == O_L ? mix_l[i] : mix_l[i] + mix_r[i];
    }
}
static int32_t d2(const int32_t *x, uint32_t i) { int32_t v = x[i] - 2 * x[i - 1] + x[i - 2]; return v < 0 ? -v : v; }
/* the largest |2nd difference| of x in blocks k0..k1, in 1/1000 of x's peak there */
static int32_t d2max(const int32_t *x, uint32_t k0, uint32_t k1)
{
    int32_t m = 0, pk = 1;
    uint32_t i;
    for (i = k0 * CTL; i < k1 * CTL; i++) {
        int32_t a = x[i] < 0 ? -x[i] : x[i];
        pk = a > pk ? a : pk;
        if (i >= 2u) {
            int32_t v = d2(x, i);
            m = v > m ? v : m;
        }
    }
    return (int32_t)((int64_t)m * 1000 / pk);
}
/* the recorder's click rule on x[lo..hi): hits merged within 16 samples are one click */
static int32_t clicks(const int32_t *x, uint32_t lo, uint32_t hi)
{
    uint32_t i, j, last = 0;
    int32_t n = 0, w = 1764;
    for (i = lo > (uint32_t)w ? lo : (uint32_t)w; i + (uint32_t)w < hi; i++) {
        int32_t a = d2(x, i), m = 0;
        if (a <= 16)
            continue;
        for (j = i - (uint32_t)w; j < i - 16u; j++)
            m = d2(x, j) > m ? d2(x, j) : m;
        for (j = i + 17u; j <= i + (uint32_t)w; j++)
            m = d2(x, j) > m ? d2(x, j) : m;
        if (a > 3 * m) {
            if (!last || i - last > 16u)
                n++;
            last = i;
        }
    }
    return n;
}
/* the largest 2nd difference at a block boundary (the first two samples of a block) in x[lo..hi), in 1/1000 of the mean |2nd difference| in the block (the other samples) around it */
static int32_t seams(const int32_t *x, uint32_t lo, uint32_t hi)
{
    uint32_t k, i;
    int64_t best = 0;
    for (k = lo / CTL + 1u; k + 1u < hi / CTL; k++) {
        int64_t sum = 0, sm = d2(x, k * CTL) > d2(x, k * CTL + 1u) ? d2(x, k * CTL) : d2(x, k * CTL + 1u);
        for (i = (k - 1u) * CTL + 2u; i < (k + 1u) * CTL; i++)
            if (i != k * CTL && i != k * CTL + 1u)
                sum += d2(x, i);
        sum = sum / (2 * CTL - 4) + 1;
        if (sm * 1000 / sum > best)
            best = sm * 1000 / sum;
    }
    return (int32_t)best;
}
static int same(const int32_t *a, const int32_t *b)
{
    uint32_t i;
    for (i = 0; i < NS; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}

int main(void)
{
    char line[160];
    int32_t v;
    setvbuf(stdout, NULL, _IONBF, 0);
    ui_power_on();
    /* SLEW on the filter's cutoff (a per-voice destination) */
    render(rb, MD_CUT, 63, S_JUMP, 0, 0, O_MIX, 1);
    v = d2max(rb, JB, JB + 60u);
    snprintf(line, sizeof line, "SLEW: MODW 0 -> 127 at a block boundary -> CUT +63 (RES 40): 2nd difference %d / 1000 of the peak (<= 60; 377 before)", v);
    expect(line, v <= 60);
    {   /* the slew passes an LFO and an envelope: the values a full sine at the top rate and a 10 ms attack take a block move less than MX_SLEW */
        uint32_t k, ok = 1;
        int32_t x, y, prev = 0;
        double inc = 2.0 * 3.14159265358979 * (LFO_HZ_X100[127] / 100.0) * CTL / FS;
        clean();
        for (k = 0; k < 2000u; k++) {
            x = (int32_t)(32767.0 * sin(inc * k));
            y = mx_slew(&trk, 0, x);
            ok &= y == x;
        }
        snprintf(line, sizeof line, "SLEW: a full sine LFO at the top rate (%.1f Hz) passes unchanged, 2000 blocks", LFO_HZ_X100[127] / 100.0);
        expect(line, ok);
        clean();
        for (k = 0, ok = 1, prev = 0; k < 40u; k++) {    /* a 10 ms attack: 0 -> 32767 over ~14 blocks */
            x = clamp((int32_t)(32767.0 * k * CTL * 1000.0 / FS / 10.0), 0, 32767);
            y = mx_slew(&trk, 1, x);
            ok &= y == x;
            prev = x;
        }
        expect("SLEW: an envelope with a 10 ms attack passes unchanged", ok && prev == 32767);
        y = mx_slew(&trk, 1, 0);
        expect("SLEW: a jump of a whole swing glides: MX_SLEW a block (5 blocks for 0..1)", y == 32767 - MX_SLEW);
    }
    /* RAMP: PAN, PATCH LEVEL, the sends */
    render(rb, MD_PAN, 63, S_JUMP, 0, 0, O_L, 0);
    v = d2max(rb, JB, JB + 60u);
    snprintf(line, sizeof line, "RAMP: the jump -> PAN +63 (left channel): %d (<= 40; 613 before)", v);
    expect(line, v <= 40);
    render(rb, MD_PAN, 63, S_LFO8, 0, 0, O_L, 0);
    v = d2max(rb, 100u, NB);
    snprintf(line, sizeof line, "RAMP: an 8 Hz LFO -> PAN +63: %d (<= 10; 47 before)", v);
    expect(line, v <= 10);
    render(rb, MD_LEVEL, 63, S_JUMP, 88, 0, O_MIX, 0);
    v = d2max(rb, JB, JB + 60u);
    snprintf(line, sizeof line, "RAMP: the jump -> PATCH LEVEL +63 (from -12 dB): %d (<= 40; 575 before)", v);
    expect(line, v <= 40);
    /* BACK: the route taken away while it is up */
    render(rb, MD_PAN, 63, S_BACK, 0, 0, O_L, 0);
    v = d2max(rb, JB, JB + 60u);
    snprintf(line, sizeof line, "BACK: PAN's route switched off while up: the way back %d (<= 40)", v);
    expect(line, v <= 40);
    render(rb, MD_LEVEL, 63, S_BACK, 88, 0, O_MIX, 0);
    v = d2max(rb, JB, JB + 60u);
    snprintf(line, sizeof line, "BACK: PATCH LEVEL's route switched off while up (+7.5 -> -12 dB in one block's line): %d (<= 80; 575 as a step)", v);
    expect(line, v <= 80);
    /* T0229 (owner, MATRIX_LIST_PREVIEW.md): the AMP ENV times as destinations (MD_AATK .. MD_AREL: P_ATK .. P_REL per block, voice.c esync_coef): the
     * envelope stays continuous, only its slope or its sustain target moves. Measured as the study did: a held sine, an 8 Hz LFO and the MODW jump,
     * against the same render without the route (the floor) */
    {
        int32_t fl, lf, jm;
        render(ra, MD_ASUS, 0, S_LFO8, 64, 0, O_MIX, 0);
        fl = d2max(ra, 100u, NB);
        render(rb, MD_ASUS, 63, S_LFO8, 64, 0, O_MIX, 0);
        lf = d2max(rb, 100u, NB);
        render(rb, MD_ASUS, 63, S_JUMP, 64, 0, O_MIX, 0);
        jm = d2max(rb, JB, JB + 60u);
        snprintf(line, sizeof line, "AMP ENV SUSTAIN: an 8 Hz LFO %d (floor %d, <= floor + 5), the jump %d (<= 40)", lf, fl, jm);
        expect(line, lf <= fl + 5 && jm <= 40);
        render(ra, MD_AATK, 0, S_LFO8, 90, 0, O_MIX, 0);
        fl = d2max(ra, 5u, 100u);
        render(rb, MD_AATK, 63, S_LFO8, 90, 0, O_MIX, 0);
        lf = d2max(rb, 5u, 100u);
        snprintf(line, sizeof line, "AMP ENV ATTACK: an 8 Hz LFO during a slow attack %d (floor %d, <= floor + 5)", lf, fl);
        expect(line, lf <= fl + 5);
        sus_ov = 40;
        render(ra, MD_ADEC, 0, S_LFO8, 90, 0, O_MIX, 0);
        fl = d2max(ra, 5u, NB);
        render(rb, MD_ADEC, 63, S_LFO8, 90, 0, O_MIX, 0);
        lf = d2max(rb, 5u, NB);
        sus_ov = -1;
        snprintf(line, sizeof line, "AMP ENV DECAY (SUSTAIN 40): an 8 Hz LFO %d (floor %d, <= floor + 5)", lf, fl);
        expect(line, lf <= fl + 5);
        expect("AMP ENV times: the four ids are P_ATK .. P_REL, named AMP / ATTACK .. on the unit, and offered",
               mod_param(MD_AATK) == P_ATK && mod_param(MD_AREL) == P_REL && str_eq(mod_dst_name(&trk, MD_ASUS), "AMP ENV\nSUSTAIN") && mod_dst_offered(&trk, MD_AATK) && mod_dst_offered(&trk, MD_AREL));
    }
    /* hunt1: the LFO's own depths (VIB, CUT, TIMBRE of LFO 1) move at most MX_SLEW a block like a matrix source: LFO 1 as a SAW (the reset every cycle) or a SQUARE on a PULSE
     * OSC 1's TIMBRE depth (the pulse width; 127 = the whole range at the edge), ~8 Hz. Measured at the block boundaries: the largest 2nd difference there in
     * thousandths of the mean around it (a triangle LFO: the floor) */
    {
        int32_t fl, c1, c2;
        l2_ov = 1;
        render(rb, MD_PITCH, 0, S_JUMP, 0, 0, O_MIX, 0);
        fl = seams(rb, 100u * CTL, NS);
        l2_ov = 2;
        render(rb, MD_PITCH, 0, S_JUMP, 0, 0, O_MIX, 0);
        c1 = seams(rb, 100u * CTL, NS);
        l2_ov = 3;
        render(rb, MD_PITCH, 0, S_JUMP, 0, 0, O_MIX, 0);
        c2 = seams(rb, 100u * CTL, NS);
        l2_ov = 0;
        snprintf(line, sizeof line, "LFO 2 on TIMBRE (PULSE, ~8 Hz), the seam ratio: SAW %d, SQUARE %d, a triangle LFO %d (the floor; SAW and SQUARE within 10 %% of it)", c1, c2, fl);
        expect(line, c1 <= fl + fl / 10 && c2 <= fl + fl / 10);   /* (2026-11-27: against the triangle's own floor, which the first patch now sets near 94,000; the fixed 30,000 was this test's old patch) */
    }
    /* hunt1: the MORPH fader moves PAN and the sends by whole steps (a morph B end with CHORUS or DELAY at 100): the open morph window is a route for the mix ramp */
    {
        static const struct { const char *nm; int id, a, b, o, lim; } MV[] = {   /* (lim: the sends are the mono sum (L + R) times the send, a straight line over one block of 32: its two kinks are at most 2 x 1 / 32 of the peak = 62 / 1000; PAN: 40) */
            {"CHORUS MIX 0 -> 100", P_CHOR, 0, 100, O_MIX, 70}, {"DELAY MIX 0 -> 100", P_DLY, 0, 100, O_MIX, 70}, {"DELAY MIX 1 -> 2", P_DLY, 1, 2, O_MIX, 70}, {"PAN 0 -> 40", P_PAN, 0, 40, O_L, 40}};
        /* (2026-11-27: no sends since the effect chain of 2026-11-23: CHOR and DLY are the chain's MIXes, read on the output the listener hears; the send taps hold the units' own inputs) */
        uint32_t k;
        for (k = 0; k < NELEM(MV); k++) {
            mv_id = MV[k].id, mv_a = MV[k].a, mv_b = MV[k].b;
            render(rb, MD_PITCH, 0, S_JUMP, 0, 0, MV[k].o, 0);
            mv_id = -1;
            v = d2max(rb, JB, JB + 60u);
            snprintf(line, sizeof line, "MORPH: the fader 0 -> 127 at a block boundary moves %s: %d (<= %d)", MV[k].nm, v, MV[k].lim);
            expect(line, v <= MV[k].lim);
        }
    }
    /* TWIN FILTER (cloud job E): the matrix's CUTOFF 2, RES 2, DRIVE and BLEND jumped by MODW 0 -> 127 with filter 2 on (the cutoff through the second list and the source slew, the others per block as RES) */
    {
        static const struct { int dst, amt, base, end; const char *nm; } TW[] = {
            {MD_CUT2, 63, -5, 58, "CUTOFF 2"}, {MD_RES2, 63, 0, 125, "RES 2"}, {MD_DRIVE, 63, 0, 63, "DRIVE"}, {MD_BLEND, 63, -64, -1, "BLEND"}};   /* (end: where the route takes the stored value) */
        static const uint8_t TYS[5] = {1, 2, 5, 6, 3};   /* LP BP LADDER COMB, then HP: a high-pass of a driven sine is a train of edges (a high 2nd difference of its own) and its k x band-pass term steps with RES: reported, not a gate. COMB's TUNE is a pitch: a jump of 83 semitones clicks by nature (reported) */
        uint32_t k, tyi, ty;
        for (tyi = 0; tyi < 5u; tyi++)
            for (ty = TYS[tyi], k = 0; k < sizeof TW / sizeof TW[0]; k++) {
                int32_t fl, fl2;
                tw_on = (int)ty;
                tw_cut = TW[k].dst == MD_CUT2 ? -5 : 20;      /* (the cutoff above the sine: a resonance at 220 Hz would clip the test's 16-bit capture, not click) */
                render(ra, TW[k].dst, 0, S_JUMP, TW[k].base, 0, O_MIX, 1);   /* the floor: the same render with the route at 0, at the value before the jump and at the one after (a high-pass leaves only the harmonics: a high 2nd difference of its own) */
                fl = d2max(ra, JB, JB + 60u);
                render(ra, TW[k].dst, 0, S_JUMP, TW[k].end, 0, O_MIX, 1);
                fl2 = d2max(ra, JB, JB + 60u);
                fl = fl2 > fl ? fl2 : fl;
                render(rb, TW[k].dst, TW[k].amt, S_JUMP, TW[k].base, 0, O_MIX, 1);
                v = d2max(rb, JB, JB + 60u);
                tw_on = 0;
                tw_cut = -5;
                {
                    int info = ty == 3u || (ty == 6u && TW[k].dst == MD_CUT2);
                    snprintf(line, sizeof line, "TWIN %s, TYPE %u%s: the jump -> %s +%d: %d (steady renders' %d; <= 60 or <= 1.6 x that + 10)", TW[k].nm, ty, info ? " (reported)" : "", TW[k].nm, TW[k].amt, v, fl);
                    expect(line, info || v <= 60 || v <= (fl * 8) / 5 + 10);
                }
            }
        tw_on = 1;
        render(rb, MD_DRIVE, 63, S_LFO8, 0, 0, O_MIX, 1);
        v = d2max(rb, 100u, NB);
        tw_on = 0;
        snprintf(line, sizeof line, "TWIN DRIVE: an 8 Hz LFO -> DRIVE +63 on a held sine: %d (<= 30)", v);
        expect(line, v <= 30);
    }
    /* cloud job F: the SUB LEVEL route (job B's destination 55) moves the sub's gain per sample (chain_sub.c glides it from the block before's), and CYCLE is a source like another */
    {
        int32_t fl, w, sq, tr;
        sub_wv = 0;
        render(ra, MD_SUBLVL, 0, S_LFO8, 0, 0, O_MIX, 0);
        render(rb, MD_SUBLVL, 63, S_JUMP, 0, 0, O_MIX, 0);
        v = d2max(rb, JB, JB + 60u);
        snprintf(line, sizeof line, "SUB LEVEL: the jump MODW 0 -> 127 -> SUB LEVEL +63 (a SINE sub under the sine, from 0): %d (<= 40; the gain glides per sample)", v);
        expect(line, v <= 40 && !same(ra, rb));
        render(rb, MD_SUBLVL, 63, S_LFO8, 40, 0, O_MIX, 0);
        w = d2max(rb, 100u, NB);
        sub_wv = -1;
        render(ra, MD_SUBLVL, 0, S_LFO8, 40, 0, O_MIX, 0);
        fl = d2max(ra, 100u, NB);
        sub_wv = 0;
        snprintf(line, sizeof line, "SUB LEVEL: an 8 Hz LFO around LEVEL 40, AMT 63: %d (the sine alone %d: <= 2 x + 10)", w, fl);
        expect(line, w <= 2 * fl + 10);
        sub_wv = 2;                                     /* a SQUARE sub: its edges are steep by nature, the route may not make them steeper (against the same sub held) */
        render(ra, MD_SUBLVL, 0, S_LFO8, 90, 0, O_MIX, 0);
        sq = d2max(ra, 100u, NB);
        render(rb, MD_SUBLVL, 63, S_LFO8, 40, 0, O_MIX, 0);
        tr = d2max(rb, 100u, NB);
        snprintf(line, sizeof line, "SUB LEVEL: the same LFO on a SQUARE sub: %d (the held SQUARE at LEVEL 90: %d; <= 1.25 x + 10)", tr, sq);
        expect(line, tr <= sq * 5 / 4 + 10);
        sub_wv = -1;
        render(rb, MD_PAN, 63, S_CYC, 0, 0, O_L, 0);
        v = d2max(rb, 20u, NB);
        snprintf(line, sizeof line, "CYCLE -> PAN +63 (LOOP, a rise of 2 blocks, a fall of 53): %d (<= 40: the mix ramp makes the per-block value a line)", v);
        expect(line, v <= 40);
    }
    /* REST: a route that moves none of the six leaves the plain mix alone (mod_mixmv stays 0: the old loop, bit for bit; pan_test's and mrender's hashes) */
    render(rb, MD_PITCH, 63, S_LFO8, 0, 1, O_MIX, 0);
    expect("REST: a route to PITCH (not PAN, PATCH LEVEL or a send): the mix ramp is never asked for (mod_mixmv 0)", !mod_mixmv);
    printf("mxstep: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
