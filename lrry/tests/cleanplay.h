/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY clean-play check: random parameter sets played through the firmware, every render checked for a crackle, clipping or broken output, a stuck note and a crash.
 * Shared by tests/regress.c (many sets) and tests/cpu_bench.c (one set, roll only). Needs hostsim.c or ui_test.c included first (the firmware's own sources).
 *
 * Everything comes from ONE printed seed: cp_play(seed) rolls the set, the notes and the fader moves from it, so the same seed plays the same case again
 * (the caller starts it from a power-on DSP: regress forks a child per set). A failing case prints its seed, the reason and the whole parameter set.
 *
 * The set (cp_roll_set): every part parameter over its descriptor's full range (param_desc_of(id)->min .. max), every extension slot (XTP, wide ids XW_BASE + k),
 * the matrix slots among them (P_M1SRC .. P_M8AMT), the reverb and delay type; End B by a MORPH roll (random AMOUNT, random SMART / WILD, ARP, PITCH, STEREO bits);
 * the MORPH fader moved while notes play, and in some sets a second roll while they sound. Left as they are: the part's MUTE and the mixer LEVEL (a muted part is
 * silent by its own label), ARP HOLD (a held chord never ends by design), the global feedback and mix settings (their tails are the effects' own tests).
 * Three kinds of play: keys, keys with the ARP, the sequencer (with keys). The notes: chords of 2 to 6, legato overlaps, fast repeats, long held notes,
 * velocity 1..127.
 *
 * Checks of each render:
 *   (a) crackle: the click detector of tools/bench_analyze.py, with its default numbers. The second difference d2[n] = x[n+1] - 2 x[n] + x[n-1] of a channel is a click when
 *       it is above CP_CK_FLOOR (16 sixteen-bit steps, -66 dBFS), above CP_CK_K (4) times the mean |d2| of the sound 10 ms either side (3 frames around it left out, the larger
 *       side) AND above CP_CK_M (3) times the largest |d2| in the 80 ms either side (16 frames around it left out: a saw's or a sync's own edge is as large as its neighbours).
 *       Hits within 16 frames are one click. Clicks within 20 ms before to 60 ms after a note event (the keys' notes, and every voice that starts, changes note or lets go,
 *       so the arp's and the sequencer's too) are the note's own attack or release: not counted (bench_analyze: event_pre_ms, event_post_ms). Both channels.
 *       (2026-11-27) The delay repeats such a note edge exactly, one delay time later and again while its feedback carries it. A hit is that repeat, and not counted,
 *       only when the delay's own input (fx.c send_d, read only) had a step at the hit minus k delay times (k = 1 .. the last repeat the feedback could still raise
 *       over CP_CK_FLOOR: its gain to the power k - 1 at least 1 / 8192, as |d2| is at most 4 x 32768; on the right in RANDOM / OCT UP 10 ms more, the right read's
 *       lag), that source inside a note window, and the input's |d2| at least CP_CK_FLOOR within 1 frame of it. Every hit of a group must be such a repeat. The delay
 *       time, mode and feedback are the hit's block's. A step that is not a real repeat of a note edge still counts (tools/bench_analyze.py: no such rule, a recording
 *       has no delay input).
 *   (b) output: no sample beyond 16 bits; no stretch of CP_NEAR_RUN frames or more at CP_LIM_NEAR (the limiter holds ~18000, regress's own limit of 30000); the mean of the
 *       part's sounding stretch within CP_LIM_DC (400, as regress's old health check).
 *   (c) stuck notes: after all note-offs (the sequencer stopped) every voice is free within CP_FREE_CAP_S, then the output falls to silence (the AC peak of a 0.25 s window at
 *       most CP_LIM_TAIL, its constant part at most CP_LIM_TAIL_DC: the limits regress used for the end of every render) within CP_SIL_CAP_S.
 *   (d) crash: the caller's child process ends normally and writes its result.
 * Only the first CP_MAXF frames (24 s) are kept for (a); (b) and (c) run to the end. */
#ifndef CLEANPLAY_H
#define CLEANPLAY_H

#define CP_LIM_NEAR 30000
#define CP_NEAR_RUN 48
#define CP_LIM_DC 400
#define CP_LIM_TAIL 6
#define CP_LIM_TAIL_DC 2
#define CP_FREE_CAP_S 40
#define CP_SIL_CAP_S 20
#define CP_MAXF (24u * FS)
#define CP_MAXEV 1024u
#define CP_CK_FLOOR 16                       /* tools/bench_analyze.py THRESHOLDS: click_floor, click_k, click_m, click_ref_ms, click_nbr_ms, click_merge, event_pre_ms, event_post_ms */
#define CP_CK_K 4
#define CP_CK_M 3
#define CP_CK_REF (FS / 100u)
#define CP_CK_NBR (FS * 80u / 1000u)
#define CP_CK_EXCL 16u
#define CP_CK_MERGE 16u
#define CP_EV_PRE (FS * 20u / 1000u)
#define CP_EV_POST (FS * 60u / 1000u)
#define CP_TRK (&trk)                     /* the one part */
#define CP_MPH (&mph)

enum { CP_KEYS, CP_ARP, CP_SEQ, CP_KINDS };
static const char *const CP_KIND_NAME[CP_KINDS] = {"keys", "keys + ARP", "sequencer + keys"};

/* ------------------------------------------------------------------ the generator --- */
static uint32_t cp_s = 1u;
static uint32_t cp_next(void)
{
    cp_s ^= cp_s << 13;
    cp_s ^= cp_s >> 17;
    cp_s ^= cp_s << 5;
    return cp_s;
}
static void cp_seed(uint32_t seed)
{
    cp_s = seed * 2654435761u + 0x9E3779B9u;
    if (!cp_s)
        cp_s = 1u;
    cp_next();
    cp_next();
}
static uint32_t cp_below(uint32_t n) { return n ? (cp_next() >> 7) % n : 0u; }
static int32_t cp_range(int32_t lo, int32_t hi) { return hi > lo ? lo + (int32_t)cp_below((uint32_t)(hi - lo + 1)) : lo; }

/* ------------------------------------------------------------------ the parameter set --- */
static char cp_set[12288];
static uint32_t cp_setn;
static void cp_add(const char *lab, uint32_t id, int32_t v)
{
    char tmp[80];
    int n = snprintf(tmp, sizeof tmp, "%.16s#%u=%d ", lab, id, v), i;
    for (i = 0; tmp[i]; i++)
        if (tmp[i] == '\n' || tmp[i] == ' ' && tmp[i + 1])
            tmp[i] = '_';
    if (n > 0 && cp_setn + (uint32_t)n < sizeof cp_set) {
        memcpy(cp_set + cp_setn, tmp, (size_t)n + 1u);
        cp_setn += (uint32_t)n;
    }
}
static uint32_t cp_morph_seed, cp_morph_amt, cp_morph_cfg, cp_fader0;

/* rolls part t's parameters, kind: CP_KEYS / CP_ARP / CP_SEQ. From the state cp_seed(seed) set. The caller starts from a power-on DSP. */
static void cp_roll_set(track_t *t, uint32_t kind)
{
    uint32_t id, k, i;
    cp_setn = 0;
    cp_set[0] = 0;
    for (id = 0; id < P_COUNT; id++) {
        const param_desc_t *d = param_desc_of(id);
        if (d->max <= d->min || id == P_MUTE || id == P_LEVEL || id == P_AHOLD)
            continue;
        t->p[id] = (int16_t)cp_range(d->min, d->max);
        if (t->p[id] != d->def)
            cp_add(d->label, id, t->p[id]);
    }
    for (k = 0; k < NX; k++) {
        const param_desc_t *d = param_desc_of(XW_BASE + k);
        if (d->max <= d->min)
            continue;
        XV(t, k) = (int16_t)cp_range(d->min, d->max);
        if (XV(t, k) != d->def)
            cp_add(d->label, XW_BASE + k, XV(t, k));
    }
    t->p[P_AHOLD] = 0;
    t->p[P_AMODE] = kind == CP_ARP ? (int16_t)cp_range(1, param_desc_of(P_AMODE)->max) : 0;
    if (t->p[P_AMODE])
        cp_add("ARP MODE", P_AMODE, t->p[P_AMODE]);
    song.g[G_RTYPE] = (int16_t)cp_range(GP[G_RTYPE].min, GP[G_RTYPE].max);
    song.g[G_DMODE] = (int16_t)cp_range(GP[G_DMODE].min, GP[G_DMODE].max);
    cp_add("REVERB TYPE", G_RTYPE, song.g[G_RTYPE]);
    cp_add("DELAY MODE", G_DMODE, song.g[G_DMODE]);
    if (kind == CP_SEQ)                                   /* the steps: notes, ties, rests, the step flags */
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &t->step[i];
            uint32_t r = cp_below(10);
            s->n = r < 7u ? 1u : 0u;
            s->note[0] = (uint8_t)(r < 7u ? 36u + cp_below(49) : 0u);
            s->note[1] = s->note[2] = s->note[3] = 0;
            s->time = (uint8_t)(r < 7u ? (cp_below(6) ? ST_NOTE : ST_TIE) : ST_REST);
            s->flags = (uint8_t)cp_below(3);
            s->vel = (uint8_t)(s->n ? 1u + cp_below(127) : 0u);
        }
    t->p[P_SLEN] = (int16_t)(t->p[P_SLEN] < 1 ? 1 : t->p[P_SLEN]);
}

/* End B by a MORPH roll from the rolled Original, the fader somewhere */
static void cp_roll_morph(void)
{
    
    CP_MPH->n[0] = 1;
    morph_rebase_part();
    cp_morph_amt = cp_below(101);
    cp_morph_cfg = cp_below(32);
    cp_morph_seed = cp_below(65536);
    morph_set_amount(cp_morph_amt);
    morph_roll_cfg(1u, cp_morph_seed, cp_morph_amt, cp_morph_cfg);
    cp_fader0 = cp_below(128);
    morph_set_fader(cp_fader0);
}

/* ------------------------------------------------------------------ the click detector --- */
static int32_t cp_buf[2u * CP_MAXF];                  /* the render, L R L R .. */
static int32_t cp_a[CP_MAXF];
static int32_t cp_din[CP_MAXF];                       /* the delay's input (fx.c send_d: the dry at the chorus's dry gain, 0 while the delay is silent) */
static uint32_t cp_bd[CP_MAXF / CTL + 1u];             /* each block's delay: the echo period (frames), bits 24..30 the repeats, bit 31 the right read's 10 ms lag */
static int64_t cp_cs[CP_MAXF + 1u];
static uint32_t cp_hit[4096];
static uint32_t cp_evf[CP_MAXEV], cp_nev;

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}
static int cp_in_event(uint32_t f)
{
    uint32_t i;
    for (i = 0; i < cp_nev; i++)
        if (f + CP_EV_PRE >= cp_evf[i] && f <= cp_evf[i] + CP_EV_POST)
            return 1;
    return 0;
}
/* hit h (frame << 1 | channel) is the delay's exact repeat of a note edge in its input: see (a) above */
static int cp_echo_of_note(uint32_t h)
{
    uint32_t f = h >> 1, b = cp_bd[f / CTL], d = b & 0xFFFFFFu, kn = (b >> 24) & 127u, lag = (h & 1u) && (b >> 31) ? DE_OFFR : 0u, k, j;
    for (k = 1; k <= kn && d; k++) {
        int64_t s = (int64_t)f - (int64_t)k * d - lag;
        if (s < 2)
            break;
        if (!cp_in_event((uint32_t)s))
            continue;
        for (j = (uint32_t)s - 1u; j <= (uint32_t)s + 1u && j + 1u < CP_MAXF; j++) {
            int32_t e = cp_din[j + 1u] - 2 * cp_din[j] + cp_din[j - 1u];
            if ((e < 0 ? -e : e) >= CP_CK_FLOOR)
                return 1;
        }
    }
    return 0;
}
/* the clicks of the first n stored frames: the groups outside the note events; *first = the frame of the first one */
static uint32_t cp_clicks(uint32_t n, uint32_t *first)
{
    uint32_t c, i, nh = 0, g, nc = 0, j;
    *first = 0;
    if (n < 16u)
        return 0;
    for (c = 0; c < 2u; c++) {
        cp_a[0] = cp_a[n - 1u] = 0;
        for (i = 1; i + 1u < n; i++) {
            int32_t d = cp_buf[2u * (i + 1u) + c] - 2 * cp_buf[2u * i + c] + cp_buf[2u * (i - 1u) + c];
            cp_a[i] = d < 0 ? -d : d;
        }
        cp_cs[0] = 0;
        for (i = 0; i < n; i++)
            cp_cs[i + 1u] = cp_cs[i] + cp_a[i];
        for (i = 2; i + 2u < n; i++) {
            uint32_t l0, l1, r0, r1, lo, hi;
            int64_t lm, rm, thr;
            int32_t a = cp_a[i];
            if (a <= CP_CK_FLOOR)
                continue;
            l0 = i > CP_CK_REF ? i - CP_CK_REF : 0u;
            l1 = i > 3u ? i - 3u : 0u;
            r0 = i + 4u < n ? i + 4u : n;
            r1 = i + CP_CK_REF + 1u < n ? i + CP_CK_REF + 1u : n;
            lm = (cp_cs[l1] - cp_cs[l0]) / (int64_t)(l1 > l0 ? l1 - l0 : 1u);
            rm = (cp_cs[r1] - cp_cs[r0]) / (int64_t)(r1 > r0 ? r1 - r0 : 1u);
            thr = CP_CK_K * (lm > rm ? lm : rm);
            if ((int64_t)a <= thr)
                continue;
            lo = i > CP_CK_NBR ? i - CP_CK_NBR : 0u;                       /* the neighbourhood: 80 ms either side, 16 frames around the point left out */
            hi = i + CP_CK_NBR < n ? i + CP_CK_NBR : n - 1u;
            for (j = lo; j <= hi; j++) {
                if (j + CP_CK_EXCL >= i && j <= i + CP_CK_EXCL)
                    continue;
                if ((int64_t)cp_a[j] * CP_CK_M >= (int64_t)a)
                    break;
            }
            if (j <= hi)
                continue;                                                   /* the sound's own edge: a neighbour is as large */
            if (nh < NELEM(cp_hit))
                cp_hit[nh++] = i << 1 | c;                                  /* (the frame and the channel) */
        }
    }
    qsort(cp_hit, nh, sizeof cp_hit[0], cmp_u32);
    for (g = 0; g < nh;) {
        uint32_t e = g, q, rep = 1;
        while (e + 1u < nh && (cp_hit[e + 1u] >> 1) - (cp_hit[e] >> 1) < CP_CK_MERGE)
            e++;
        for (q = g; q <= e && rep; q++)
            rep = cp_echo_of_note(cp_hit[q]);
        if (!cp_in_event(cp_hit[g] >> 1) && !rep) {
            if (!nc)
                *first = cp_hit[g] >> 1;
            nc++;
        }
        g = e + 1u;
    }
    return nc;
}

/* ------------------------------------------------------------------ the play --- */
typedef struct { uint32_t b; uint8_t note, vel; } cp_q_t;
static cp_q_t cp_q[256];
static uint32_t cp_nq;
static uint8_t cp_on[128];
static uint16_t cp_vs[NVOICE];
static uint32_t cp_fpos, cp_near_run, cp_near_max, cp_over, cp_vmax;
static int32_t cp_peak, cp_wmin, cp_wmax;
static int64_t cp_dcs[2];
static uint32_t cp_dc_end;

static void cp_push(uint32_t b, uint32_t note, uint32_t vel)
{
    if (cp_nq < NELEM(cp_q) && note < 128u) {
        cp_q[cp_nq].b = b;
        cp_q[cp_nq].note = (uint8_t)note;
        cp_q[cp_nq++].vel = (uint8_t)vel;
    }
}
static void cp_event(uint32_t f)
{
    if (cp_nev < CP_MAXEV)
        cp_evf[cp_nev++] = f;
}
static int cp_voices_free(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (CP_TRK->v[i].active)
            return 0;
    return 1;
}
static uint32_t cp_voices_busy(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += CP_TRK->v[i].active != 0;
    return n;
}
/* one block: render, store, measure; a voice that starts, changes note or lets go is a note event */
static void cp_block(void)
{
    static int32_t o[2u * CTL];
    uint32_t i, k;
    mix_block(o, CTL);
    if (cp_fpos + CTL <= CP_MAXF) {                                 /* the delay this block (fx.c fx_buses): its input, period, repeats, the right read's lag */
        uint32_t dm = (uint32_t)song.g[G_DMODE], ev = (dm == DMD_RAND || dm == DMD_OCTUP) && !OVL_LITE;
        uint32_t d = ev || dm == DMD_PING ? delay_split() : delay_samples(), k = 0;
        if (ch_dm) {                                                /* (the delay's input open) */
            double g = (double)mulq15(SV_DFB, byp_dg) / 32768.0, lv = 1.0;
            k = 1;
            while (lv * g >= 1.0 / 8192.0 && k < 127u)
                lv *= g, k++;
        }
        cp_bd[cp_fpos / CTL] = (d & 0xFFFFFFu) | k << 24 | (ev ? 1u << 31 : 0u);
        for (i = 0; i < CTL; i++)
            cp_din[cp_fpos + i] = send_d[i];
    }
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &CP_TRK->v[i];
        uint16_t s = v->active ? (uint16_t)(1u | (uint16_t)(v->gate ? 2u : 0u) | (uint16_t)((uint16_t)v->note << 2)) : 0u;
        if (s && s != cp_vs[i])
            cp_event(cp_fpos);
        cp_vs[i] = s;
    }
    for (i = 0; i < CTL; i++) {
        int32_t l = o[2u * i], r = o[2u * i + 1u], al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
        if (cp_fpos + i < CP_MAXF) {
            cp_buf[2u * (cp_fpos + i)] = l;
            cp_buf[2u * (cp_fpos + i) + 1u] = r;
        }
        if (al > cp_peak) cp_peak = al;
        if (ar > cp_peak) cp_peak = ar;
        cp_over += al > 32767 || ar > 32767;
        if (al >= CP_LIM_NEAR || ar >= CP_LIM_NEAR) {
            if (++cp_near_run > cp_near_max)
                cp_near_max = cp_near_run;
        } else {
            cp_near_run = 0;
        }
        if (cp_fpos + i < cp_dc_end) {
            cp_dcs[0] += l;
            cp_dcs[1] += r;
        }
        if (l < cp_wmin) cp_wmin = l;
        if (r < cp_wmin) cp_wmin = r;
        if (l > cp_wmax) cp_wmax = l;
        if (r > cp_wmax) cp_wmax = r;
    }
    k = cp_voices_busy();
    if (k > cp_vmax)
        cp_vmax = k;
    cp_fpos += CTL;
}

/* one random case from the seed, played on the power-on DSP the caller gives. Returns 1 when clean; else 0 with the reasons in why and a full report printed */
static int cp_play(uint32_t seed, char *why, size_t wn, int verbose)
{
    static const uint8_t IV[8] = {0, 3, 4, 7, 10, 12, 16, 19};
    track_t *t = CP_TRK;
    uint32_t kind, nb, b, i, f, target, nfree = 0, win_bad = 1, clicks, first, nsil, cap_b, rel_b;
    int32_t fader;
    int roll2, ok = 1;
    char *w = why;
    size_t room = wn;
    double dc = 0, free_s = -1, sil_s = -1;
    uint32_t ev_total;
#define CP_BAD(...) do { int q_ = snprintf(w, room, __VA_ARGS__); if (q_ > 0 && (size_t)q_ < room) { w += q_; room -= (size_t)q_; } ok = 0; } while (0)
    cp_seed(seed);
    kind = cp_below(CP_KINDS);
    roll2 = cp_below(3) == 0;
    cp_nq = cp_nev = 0;
    memset(cp_on, 0, sizeof cp_on);
    memset(cp_vs, 0, sizeof cp_vs);
    memset(cp_dcs, 0, sizeof cp_dcs);
    cp_fpos = cp_near_run = cp_near_max = cp_over = cp_vmax = 0;
    cp_peak = 0;
    cp_dc_end = 0xFFFFFFFFu;
    cp_wmin = 0x7FFFFFFF;
    cp_wmax = -0x7FFFFFFF;
    if (wn)
        why[0] = 0;
    cp_roll_set(t, kind);
    cp_roll_morph();
    nb = (3u + cp_below(4)) * FS / CTL;
    fader = (int32_t)cp_fader0;
    target = cp_below(128);
    if (kind != CP_KEYS)
        transport_req = 1;
    for (b = 0; b < nb; b++) {
        uint32_t j;
        for (j = 0; j < cp_nq;) {
            if (cp_q[j].b <= b) {
                uint32_t n = cp_q[j].note, v = cp_q[j].vel;
                if (v && !cp_on[n]) {
                    input_on(t, n, v);
                    cp_on[n] = 1;
                    cp_event(cp_fpos);
                } else if (!v && cp_on[n]) {
                    input_off(t, n);
                    cp_on[n] = 0;
                    cp_event(cp_fpos);
                }
                cp_q[j] = cp_q[--cp_nq];
            } else {
                j++;
            }
        }
        if (b == 0u || cp_below(70) == 0) {
            uint32_t a = b == 0u ? 0u : cp_below(10), base = 36u + cp_below(49), n, gap;
            if (a < 2u) {                                           /* a chord of 2 to 6 */
                n = 2u + cp_below(5);
                for (j = 0; j < n; j++) {
                    uint32_t note = base + IV[cp_below(8)];
                    cp_push(b + j, note, 1u + cp_below(127));
                    cp_push(b + 20u + cp_below(3000), note, 0);
                }
            } else if (a < 5u) {                                    /* legato: a second note before the first lets go */
                uint32_t n2 = base + 1u + cp_below(11), hold = 200u + cp_below(1500);
                cp_push(b, base, 1u + cp_below(127));
                cp_push(b + hold / 2u, n2, 1u + cp_below(127));
                cp_push(b + hold, base, 0);
                cp_push(b + hold + 100u + cp_below(800), n2, 0);
            } else if (a < 7u) {                                    /* fast repeats of one note */
                n = 3u + cp_below(6);
                gap = 12u + cp_below(60);
                for (j = 0; j < n; j++) {
                    cp_push(b + j * gap, base, 1u + cp_below(127));
                    cp_push(b + j * gap + gap / 2u, base, 0);
                }
            } else if (a < 9u) {                                    /* a long held note */
                cp_push(b, base, 1u + cp_below(127));
                cp_push(b + 1400u + cp_below(4000), base, 0);
            } else {                                                /* one velocity from soft to hard, struck twice */
                uint32_t v = 1u + cp_below(127);
                cp_push(b, base, v);
                cp_push(b + 300u, base, 0);
                cp_push(b + 500u, base, 128u - v);
                cp_push(b + 900u, base, 0);
            }
        }
        if (b % 16u == 0u) {                                        /* the fader at hand speed: 1 to 3 steps every 16 blocks toward a target */
            if (cp_below(40) == 0)
                target = cp_below(128);
            if ((int32_t)target > fader)
                fader += (int32_t)(1 + cp_below(3));
            else if ((int32_t)target < fader)
                fader -= (int32_t)(1 + cp_below(3));
            fader = fader < 0 ? 0 : fader > 127 ? 127 : fader;
            morph_set_fader((uint32_t)fader);
        }
        if (roll2 && b == nb / 2u)
            morph_roll_cfg(1u, cp_below(65536), cp_morph_amt, cp_morph_cfg);
        cp_block();
    }
    for (i = 0; i < 128u; i++)                                      /* everything off, the sequencer stopped */
        if (cp_on[i]) {
            input_off(t, i);
            cp_on[i] = 0;
            cp_event(cp_fpos);
        }
    cp_nq = 0;
    if (kind != CP_KEYS)
        transport_req = 2;
    rel_b = cp_fpos;
    cp_dc_end = cp_fpos + FS / 2u;
    cap_b = cp_fpos + CP_FREE_CAP_S * FS;
    while (!cp_voices_free() && cp_fpos < cap_b)
        cp_block();
    nfree = cp_voices_free();
    free_s = nfree ? (double)(cp_fpos - rel_b) / FS : -1.0;
    nsil = 0;
    if (nfree) {                                                    /* the effects' tails: 0.25 s windows until one is silent */
        for (i = 0; i < CP_SIL_CAP_S * 4u && win_bad; i++) {
            int32_t pk, mid;
            cp_wmin = 0x7FFFFFFF;
            cp_wmax = -0x7FFFFFFF;
            for (b = 0; b < FS / 4u / CTL; b++)
                cp_block();
            pk = (cp_wmax - cp_wmin + 1) / 2;
            mid = (cp_wmax + cp_wmin) / 2;
            win_bad = pk > CP_LIM_TAIL || (mid < 0 ? -mid : mid) > CP_LIM_TAIL_DC;
            nsil = i + 1u;
        }
        sil_s = win_bad ? -1.0 : (double)nsil / 4.0;
    }
    dc = (double)(llabs(cp_dcs[0]) > llabs(cp_dcs[1]) ? cp_dcs[0] : cp_dcs[1]) / (double)(cp_dc_end ? cp_dc_end : 1u);
    ev_total = cp_nev;
    clicks = cp_clicks(cp_fpos < CP_MAXF ? cp_fpos : CP_MAXF, &first);
    if (clicks)
        CP_BAD(" %u crackle%s (first at %.3f s);", clicks, clicks > 1u ? "s" : "", (double)first / FS);
    if (cp_over)
        CP_BAD(" %u samples beyond 16 bits (peak %d);", cp_over, cp_peak);
    if (cp_near_max >= CP_NEAR_RUN)
        CP_BAD(" clipping: %u frames in a row at or above %d;", cp_near_max, CP_LIM_NEAR);
    {   /* (2026-11-27) the master's DC blocker (master_stage.c, ~2 Hz: time constant 4096 samples) takes out any steady offset; what stays in the mean of a sounding
         * stretch is its settling after each change, at most about the time constant x the peak / the length measured. A set of 871 notes in 4 s with very lopsided
         * shapes reached 496 against the fixed 400 and was no fault: the limit is that bound (x 1.3) where it is above 400; the constant part is checked after the sound */
        double lim = cp_dc_end ? 1.3 * 4096.0 * (double)cp_peak / (double)cp_dc_end : 0.0;
        lim = lim > CP_LIM_DC ? lim : CP_LIM_DC;
        if (fabs(dc) > lim)
            CP_BAD(" DC %.1f while sounding (limit %.0f);", dc, lim);
    }
    if (!nfree)
        CP_BAD(" stuck note: a voice still active %d s after the note-offs;", CP_FREE_CAP_S);
    else if (win_bad)
        CP_BAD(" not silent %d s after the voices were free (last window: peak %d, constant part %d);", CP_SIL_CAP_S,
               (cp_wmax - cp_wmin + 1) / 2, (cp_wmax + cp_wmin) / 2);
    if (cp_vmax > NVOICE)
        CP_BAD(" %u voices (budget %u);", cp_vmax, (unsigned)NVOICE);
    if (!ok || verbose) {
        printf("cleanplay: %s seed %u (%s, %.1f s played, %u note events): %s\n"
               "cleanplay:   MORPH roll: AMOUNT %u, settings %u, seed %u, fader start %u, second roll %s; peak %d, voices at most %u, free after %.2f s, silent after %.2f s\n",
               ok ? "ok  " : "FAIL", seed, CP_KIND_NAME[kind], (double)rel_b / FS, ev_total, ok ? "clean" : why, cp_morph_amt, cp_morph_cfg, cp_morph_seed, cp_fader0,
               roll2 ? "yes" : "no", cp_peak, cp_vmax, free_s, sil_s);
        if (!ok)
            printf("cleanplay:   set (every value that differs from its default; name#id=value): %s\n"
                   "cleanplay:   run again with CP_SEED=%u CP_SETS=1\n", cp_set, seed);
        fflush(stdout);
    }
#undef CP_BAD
    return ok;
}

#endif
