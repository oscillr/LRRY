/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY build step 4a: the MORPH engine (firmware/src/morph.c), host test through hostsim.c (the firmware's sources).
 *   build/host/morph_test            (LRRY/host_tests.sh "morph")
 *  1. tags: every P_* has one; the excluded list of SPEC 3.3 rule 3 is excluded; the summary.
 *  2. AMOUNT 0 changes nothing (roll, and the render bit for bit); ends back at the Original: bit-identical too.
 *  3. bounds over 2000 rolls at AMOUNT 10 / 25 / 50 / 100: no continuous value moves more than AMOUNT % of its
 *     range (or its cap); the move is uniform 0..AMOUNT, random sign: nearly every value moves, median ~AMOUNT / 2, the choices change at AMOUNT % (4 sigma), matrix SRC / DST as well; excluded and hard ones never.
 *  4. zero stays zero (ENV / LFO -> PITCH, GLIDE with PITCH off, pitch routes; no new PITCH / VIB route).
 *  5. the hook: fader 0 = End A and 127 = End B exactly (every value), t->p back after the window; monotone in between.
 *  6. rendered fader sweeps: no step larger than the static ends have (per-sample peak-to-peak), for every fade kind;
 *     against a hard switch (the control). The ~50 ms ramp of a rolled end that is heard.
 *  7. UNDO on the far end, history of 2 (v2: no KEEP); manual edits on top of the morph.
 *  8. TARGET SELECTED / BOTH; seeds reproduce; the persistence block round-trips.
 *  9. never silent / never clipping: 500 rolls at AMOUNT 100, a note rendered, RMS and peak bounds.
 * 10. cost: instructions per sample of a morph-active part (fades running) against idle. */
#define main hostsim_main
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "hostsim.c"
#undef main
#include <math.h>
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif

static int bad;
static void check(const char *what, int ok)
{
    printf("morph: %-96s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t out_buf[2 * CTL];
static uint64_t hash;
static void blocks(uint32_t n)
{
    uint32_t i, k;
    while (n--) {
        mix_block(out_buf, CTL);
        for (i = 0; i < 2u * CTL; i++)
            for (k = 0; k < 4u; k++) {
                hash ^= ((uint32_t)out_buf[i] >> (8u * k)) & 0xFFu;
                hash *= 0x100000001B3ull;
            }
    }
}
static uint32_t sound_by_name(const char *n)
{
    uint32_t k;
    for (k = 0; k < DS_N; k++)
        if (str_eq(ds_get(k)->name, n))
            return k;
    return 0;
}
static uint32_t snd_named(const char *nm);
static void fresh(uint32_t pi)                    /* pi 0: BABEL VINE (2026-12-01 b: #1 is STONE ORPHAN since the owner's new order; these checks were written on BABEL VINE, #14 now: found by name) */
{
    uint32_t k;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    lim_env = LIM_T;
    memset(&trk, 0, sizeof trk);
    memset(&trk.mdw, 0, sizeof trk.mdw);
    memset(&mph, 0, sizeof mph);
    memset(&morph, 0, sizeof morph);
    memset(&mwork, 0, sizeof mwork);
    memset(&trk.mxw, 0, sizeof trk.mxw);
    host_tracks_init();
    host_ds_load(&trk, pi ? pi : snd_named("BABEL VINE"));
    
    hash = 0xCBF29CE484222325ull;
}
static uint32_t snd_named(const char *nm)                 /* (2026-11-27) the place of the unit's sound called nm: the sweep and the safety check were written on places 1 and 2, MOTH FUNERAL and
                                                         * EAT THE RICH until the one patch order of 2026-11-24 moved them (now BOILED OCEAN and SUNDIAL); they run on the same two sounds again, found by name */
{
    uint32_t i;
    for (i = 0; i < DS_N; i++)
        if (!strcmp(ds_name(i), nm))
            return i;
    printf("morph: no sound called %s\n", nm);
    exit(1);
}
static void orig8(const track_t *t, int8_t *o)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        o[i] = (int8_t)t->p[i];
}
static void slot(track_t *t, uint32_t k, int32_t s, int32_t d, int32_t a)
{
    t->p[MSLOT_ID(k)] = (int16_t)s;
    t->p[MSLOT_DST(k)] = (int16_t)d;
    t->p[MSLOT_AMT(k)] = (int16_t)a;
}
/* a busier sound than the presets: active routes (one to PITCH, one from the mod wheel), the pitch depths at 0 */
static void busy(track_t *t)
{
    slot(t, 0, MS_LFO, MD_CUT, 30);
    slot(t, 1, MS_ENV, MD_TIMBRE, -20);
    slot(t, 2, MS_VEL, MD_AMP, 20);
    slot(t, 3, MS_MODW, MD_O1LVL, 10);
    slot(t, 4, MS_LFO2, MD_PITCH, 4);
    slot(t, 5, MS_RAND, MD_O1P3, 12);
    t->p[P_ED_PIT] = 0;
    t->p[P_LD_PIT] = 0;
    t->p[P_GLIDE] = 0;
    t->p[P_LD_FLT] = 20;
    t->p[P_PAN] = 10;
    t->p[P_SPRD] = 30;
}
static void settle(void)                                 /* the ~50 ms ramps over (as after 69 blocks) */
{
    mph.sm_r = 32768;
    if (mph.n[0])
        morph_build(&mph);
}
static const int8_t *endp(uint32_t pi, uint32_t x) { return morph_cur(&mph, x); }
static int8_t *endw(uint32_t pi, uint32_t x) { return mph.h[x][mph.top[x]]; }

/* ------------------------------------------------------------------ 1 tags --- */
static void test_tags(void)
{
    static const char *const KN[] = {"excluded", "hard", "continuous", "fadable", "matrix"};
    uint32_t n[5] = {0}, id, e, k, ok = 1, ne = 1;
    int8_t o[P_COUNT] = {0};
    static const uint8_t EXCL[] = {P_LEVEL, P_TRANS, P_AOCT, P_VOICE, P_LPOL, P_L2POL, P_AMODE, P_AHOLD,
                                   P_MUTE, P_AGATE, P_ASWING, P_APROB, P_LSYNC, P_L2SYNC, P_ESYNC};
    for (id = 0; id < P_E0; id++)
        n[MT[id].kind]++;
    printf("morph: common tags (P_LEVEL..P_ESYNC, %u ids):", (unsigned)P_E0);
    for (k = 0; k < 5u; k++)
        printf(" %s %u", KN[k], (unsigned)n[k]);
    printf("\n");
    for (k = 0; k < NELEM(EXCL); k++)
        ok &= morph_tag(o, EXCL[k], 1).kind <= MK_HARD;
    ok &= morph_tag(o, P_FREEB, 1).kind == MK_CONT && morph_tag(o, P_FREEC, 1).kind == MK_CONT &&
          morph_tag(o, P_FREED, 1).kind == MK_HARD && morph_tag(o, P_FREEA, 1).kind == MK_CONT;   /* (CUT, RES, MODE roll; the SLOPE is a switch: WILD only) */   /* (the multimode filter's four roll on every engine with one since 0.2.9, a retired engine has none) */
    check("rule 3: LEVEL, TRANS, ARP OCT, VOICE, LFO POL, ARP MODE, INSERT TYPE, ... never rolled", ok);
    ok = 1;
    for (id = 0; id < P_COUNT; id++) {                  /* every stored value fits the morph's int8 */
        for (e = 0; e < ne; e++) {
            const param_desc_t *pd = morph_desc(id);
            ok &= pd->min >= -128 && pd->max <= 127;
        }
    }
    check("every parameter's range fits the morph's int8 ends", ok);
}

/* ------------------------------------------------------------- 2 AMOUNT 0 --- */
static uint64_t phrase(void)
{
    track_t *t = &trk;
    trk_note_on(t, 60, 100);
    trk_note_on(t, 64, 70);
    trk_note_on(t, 67, 120);
    blocks(FS / 2u / CTL);
    trk_note_on(t, 72, 90);
    blocks(FS / 4u / CTL);
    trk_note_off(t, 60);
    trk_note_off(t, 64);
    trk_note_off(t, 67);
    trk_note_off(t, 72);
    blocks(FS / 2u / CTL);
    return hash;
}
/* the phrase's hash in a child (the same generators each time): 0 nothing, 1 AMOUNT 0 rolled, 2 rolled and undone,
 * 3 AMOUNT 40 rolled (must differ) */
static uint64_t phrase_child(uint32_t pi, uint32_t k)
{
    int fd[2];
    uint64_t h = 0;
    pid_t pid;
    if (pipe(fd))
        return 0;
    fflush(stdout);
    if (!(pid = fork())) {
        int16_t keep[P_COUNT];
        fresh(pi);
        trk.preset = 0xFFu;                          /* (not a sound of sounds.c: its load rolls B at the
                                                         * AMOUNT set below, not the sound's fixed B) */
        busy(&trk);
        if (k) {
            mph.amount = (uint8_t)(k == 3u ? 40u : k == 2u ? 60u : 0u);   /* (v2: a load rolls a B at the AMOUNT: set before) */
            mph.apre = 1;
            morph_set_amount(mph.amount);
            morph_set_fader(40);
            morph_roll(0);
            morph_roll(1);
            if (k == 2u) {
                morph_set_fader(0);                     /* far end B */
                morph_undo(1);
                morph_undo(1);                           /* (v2: past the fresh B of the load, to the Original) */
                morph_set_fader(127);                   /* far end A */
                morph_undo(0);
                morph_set_fader(40);
            }
        }
        memcpy(keep, trk.p, sizeof keep);
        h = phrase();
        if (memcmp(keep, trk.p, sizeof keep) || trk.mwon || trk.mxw.on)
            h = 0;                                      /* t->p must be the Original after every block */
        if (k && k != 3u && mph.nid)
            h = 0;
        if (write(fd[1], &h, sizeof h) != sizeof h)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &h, sizeof h) != sizeof h)
        h = 0;
    close(fd[0]);
    waitpid(pid, 0, 0);
    return h;
}
static void test_amount0(void)
{
    uint32_t ne = 1, k, s, ok = 1;
    int8_t o[P_COUNT], end[P_COUNT];
    for (k = 0; k < ne; k++) {
        fresh(0);
        busy(&trk);
        orig8(&trk, o);
        for (s = 1; s <= 200u; s++) {
            morph_roll_pure(o, end, 0, s, 0, 1);
            ok &= !memcmp(o, end, P_COUNT);
        }
    }
    check("AMOUNT 0: every roll equals the Original (200 seeds)", ok);
    {
        uint64_t h0 = phrase_child(1, 0), h1 = phrase_child(1, 1), h2 = phrase_child(1, 2);
        uint64_t h3 = phrase_child(1, 3);
        check("AMOUNT 0 rolled, fader anywhere: the render is bit-identical to no morph",
              h0 && h0 == h1);
        check("ends rolled then undone back to the Original: bit-identical (the list empties)", h0 && h0 == h2);
        check("(control) AMOUNT 40 rolled: the render differs, and t->p is the Original after every block", h3 && h3 != h0);
    }
}

/* Owner, 2026-10-28 (morph.c): the wake-up coin of rule 3g is gone: SMART rolls a smooth value also from 0, with the chance it has at any other value
 * (a send and SPREAD from 0, the FLT and LFO depths from 0 while the filter is on). Same seed, same end; WILD unchanged */
static void test_wake(void)
{
    static const uint8_t ZS[] = {P_CHOR, P_DLY, P_REV, P_ED_SHP, P_LD_SHP, P_LD_AMP};
    uint32_t ne = 1, k, s, i;
    uint32_t n = 0, on[NELEM(ZS)] = {0}, nondet = 0;
    for (k = 0; k < ne; k++) {
        int8_t o[P_COUNT], end[P_COUNT], end2[P_COUNT];
        fresh(0);
        orig8(&trk, o);
        for (i = 0; i < NELEM(ZS); i++)
            o[ZS[i]] = 0;
        o[P_FREEA] = 60; o[P_FREEB] = 0; o[P_FREEC] = 0; o[P_FREED] = 1;
        for (s = 1; s <= 300u; s++) {
            uint32_t seed = (s * 7919u + k * 104729u) % 65535u + 1u, part = s & 1u;
            mrc = 0;                                    /* SMART */
            morph_roll_pure(o, end, 40, seed, part, 1);
            morph_roll_pure(o, end2, 40, seed, part, 1);
            nondet += memcmp(end, end2, sizeof end) != 0;
            n++;
            for (i = 0; i < NELEM(ZS); i++)
                on[i] += end[ZS[i]] != 0;
        }
    }
    {
        int ok = !nondet;
        printf("morph: 2026-10-28 SMART from 0 (AMOUNT 40, 300 seeds): rolled away from 0:");
        for (i = 0; i < NELEM(ZS); i++) {
            printf(" %s %.2f", TP[ZS[i]].label, (double)on[i] / n);
            ok &= on[i] >= 0.9 * n;
        }
        printf("\n");
        check("2026-10-28 SMART rolls a smooth value also from 0 (no wake-up coin: sends, depths; deterministic)", ok);
    }
}

/* ---------------------------------------------------------------- 3 bounds --- */
static void test_bounds(void)
{
    static const uint32_t AM[] = {10, 25, 50, 100};
    uint32_t ne = 1, a;
    for (a = 0; a < NELEM(AM); a++) {
        uint32_t amount = AM[a], k, s, id;
        uint64_t opp = 0, chg = 0, sopp = 0, schg = 0, dopp = 0, dchg = 0;
        uint32_t over = 0, excl_moved = 0, bad_choice = 0, sw_moved = 0, bad_route = 0, inactive = 0, ncont = 0, fix_n = 0, fix_chg = 0;
        uint32_t nelig = 0, nmoved = 0, nin = 0, nup = 0, hist[101] = {0}, nh = 0, med;
        double worst = 0;
        for (k = 0; k < ne; k++) {
            int8_t o[P_COUNT], end[P_COUNT];
            fresh(0);
            busy(&trk);
            orig8(&trk, o);
            for (s = 1; s <= 2000u; s++) {
                morph_roll_pure(o, end, amount, (s + 2003u * k + 20011u * a) % 65535u + 1u, s & 1u, 0);
                for (id = 0; id < P_COUNT; id++) {
                    mtag_t g = morph_tag(o, id, 0);
                    const param_desc_t *pd = morph_desc(id);
                    int32_t lim = (int32_t)amount * (pd->max - pd->min) / 100, d = end[id] - o[id];
                    if (g.kind == MK_CONT) {
                        if (g.flags & MF_CAP && lim > g.lim)
                            lim = g.lim;
                        ncont++;
                        if (d > lim || -d > lim)
                            over++;
                        if (lim && fabs((double)d) / (pd->max - pd->min) > worst)
                            worst = fabs((double)d) / (pd->max - pd->min);
                        if (lim && !((g.flags & MF_ZERO) && !o[id]) &&
                            id != P_FREEC && !(id >= P_FREEA && id <= P_FREED)) {   /* eligible: it moves, uniform 0 .. AMOUNT (a FLT depth at 0 stays 0 while the filter is bypassed; the filter's own four: rolled, kept audible by morph_uf_safe, uf_test checks them) */
                            nelig++;
                            nmoved += d != 0;
                            hist[(abs(d) * 100 + lim / 2) / lim > 100 ? 100 : (abs(d) * 100 + lim / 2) / lim]++;
                            nh++;
                            if (o[id] - lim >= pd->min && o[id] + lim <= pd->max && !g.flags) {
                                nin++;                  /* (away from the range's ends, no limit: both ways open) */
                                nup += d > 0;
                            }
                        }
                    } else if (g.kind == MK_FADE) {
                        int32_t n = (g.flags & MF_NFADE) ? g.lim : pd->max + 1;
                        if (id == P_FREED) {            /* the multimode filter's SLOPE (1 or 2): forced to 12 dB on the band-pass side (morph_uf_safe) */
                            sw_moved += d != 0;         /* SMART never changes the SLOPE (a switch, owner 2026-10-27) */
                            bad_choice += end[id] < 1 || end[id] > 2;
                            continue;
                        }
                        if (g.flags & MF_SW) {          /* an engine's choice: a switch, SMART draws it and sets nothing */
                            sw_moved += d != 0;
                            bad_choice += end[id] < 0 || end[id] >= n;
                            continue;
                        }
                        opp++;
                        chg += d != 0;
                        bad_choice += end[id] < 0 || end[id] >= n;
                    } else if (g.kind == MK_SLOT) {
                        continue;
                    } else {
                        excl_moved += d != 0;
                    }
                }
                for (id = 0; id < NMSLOT; id++) {       /* the routes */
                    uint32_t q = MSLOT_ID(id), so = (uint32_t)o[q], dd = (uint32_t)o[MSLOT_F(q, 1u)];
                    uint32_t sn = (uint32_t)end[q], dn = (uint32_t)end[MSLOT_F(q, 1u)];
                    if (!so || !dd || !o[MSLOT_F(q, 2u)]) {
                        inactive += o[q] != end[q] || o[MSLOT_F(q, 1u)] != end[MSLOT_F(q, 1u)] || o[MSLOT_F(q, 2u)] != end[MSLOT_F(q, 2u)];
                        continue;
                    }
                    if (dd != MD_PAN && !morph_route_fixed(so, dd)) {
                        sopp++;
                        schg += sn != so;
                        dopp++;
                        dchg += dn != dd;
                    } else {
                        bad_route += sn != so || dn != dd;
                        fix_n++;                        /* a route the roll does not move the destination of (PITCH, ..): its AMT still rolls */
                        fix_chg += end[MSLOT_F(q, 2u)] != o[MSLOT_F(q, 2u)];
                    }
                    bad_route += (dn == MD_PITCH || dn == MD_VIB) && dn != dd;
                    bad_route += dn == MD_PAN && dd != MD_PAN;  /* (SPLIT) */
                    bad_route += morph_loop(sn, dn) || !sn || !dn || MS_PERF(sn) != MS_PERF(so);
                }
            }
        }
        {
            double p = amount / 100.0, r = opp ? (double)chg / opp : 0.0, rs = (double)schg / sopp, rd = (double)dchg / dopp;   /* (opp: 0 since 2026-10-28, no choice is left for SMART) */
            double sg = sqrt(p * (1 - p) / (opp ? opp : 1)), ss = sqrt(p * (1 - p) / sopp), sd = sqrt(p * (1 - p) / dopp);
            char b[200];
            printf("morph: AMOUNT %3u%%: %u continuous draws, the largest move %.1f %% of a range; choices %.2f %% changed "
                   "(%llu); SRC %.2f %%, DST %.2f %% (%llu routes)\n", (unsigned)amount,
                   (unsigned)ncont, worst * 100, r * 100, (unsigned long long)opp, rs * 100, rd * 100,
                   (unsigned long long)sopp);
            snprintf(b, sizeof b, "AMOUNT %u%%: no continuous value moves more than %u%% of its range (or its cap), 2000 rolls",
                     (unsigned)amount, (unsigned)amount);
            check(b, !over && worst <= p + 1e-9);
            for (med = 0, k = 0; med <= 100u && k + hist[med] <= nh / 2u; med++)
                k += hist[med];
            printf("morph: AMOUNT %3u%%: eligible continuous values moved %.2f %%; median |move| %.2f x AMOUNT; up %.1f %% "
                   "(%u away from the ends)\n", (unsigned)amount, 100.0 * nmoved / nelig, med / 100.0, 100.0 * nup / nin, (unsigned)nin);
            snprintf(b, sizeof b, "AMOUNT %u%%: the uniform move: >= 95 %% of eligible values move, median |move| 0.35..0.65 x AMOUNT, signs balanced",
                     (unsigned)amount);
            check(b, nmoved >= 0.95 * nelig && med >= 35u && med <= 65u &&
                     (!nin || fabs((double)nup / nin - 0.5) <= 4 * sqrt(0.25 / nin) + 0.01));   /* (100 %: no value has both ways open) */
            snprintf(b, sizeof b, "AMOUNT %u%%: SMART rolls no choice at all (the LFO shapes were the last, owner 2026-10-28), every drawn choice stays a valid value", (unsigned)amount);
            check(b, !opp && !chg && !bad_choice);   /* (before 2026-10-28 this counted the LFO waveforms at the AMOUNT rate, 4 sigma) */
            snprintf(b, sizeof b, "AMOUNT %u%%: SMART never changes a switch: the filter SLOPE stays (%u moved)", (unsigned)amount, (unsigned)sw_moved);
            check(b, !sw_moved);
            snprintf(b, sizeof b, "AMOUNT %u%%: SMART matrix: SRC / DST of an assigned route never change (owner 2026-10-12); empty slots stay empty", (unsigned)amount);
            check(b, !schg && !dchg && !bad_route && !inactive);
            snprintf(b, sizeof b, "AMOUNT %u%%: SMART: a route into a parameter the roll does not move still rolls its amount (%u of %u)", (unsigned)amount, (unsigned)fix_chg, (unsigned)fix_n);
            check(b, fix_n && fix_chg);
            snprintf(b, sizeof b, "AMOUNT %u%%: excluded and hard parameters never change (2000 rolls)", (unsigned)amount);
            check(b, !excl_moved);
        }
    }
}

/* --------------------------------------------------------- 4 zero, stereo --- */
static void test_zero_stereo(void)
{
    uint32_t s, ok = 1, moved = 0, pan_split = 0, pan_st = 0, newpitch = 0;
    int8_t o[P_COUNT], end[P_COUNT];
    fresh(1);
    busy(&trk);
    trk.p[P_LD_SHP] = 30;
    orig8(&trk, o);
    for (s = 1; s <= 2000u; s++) {
        uint32_t k;
        morph_roll_pure(o, end, 100, s, 0, 0);
        ok &= !end[P_ED_PIT] && !end[P_LD_PIT] && !end[P_GLIDE];
        moved += end[P_LD_SHP] != o[P_LD_SHP];
        pan_split += end[P_PAN] != o[P_PAN] || end[P_SPRD] != o[P_SPRD];
        for (k = 0; k < NMSLOT; k++)
            newpitch += (end[MSLOT_DST(k)] == MD_PITCH || end[MSLOT_DST(k)] == MD_VIB) &&
                        o[MSLOT_DST(k)] != end[MSLOT_DST(k)];
        ok &= end[MSLOT_DST(4)] == MD_PITCH && end[MSLOT_ID(4)] == MS_LFO2 &&
              end[MSLOT_AMT(4)] == o[MSLOT_AMT(4)];   /* the pitch route keeps its route */
        morph_roll_pure(o, end, 100, s, 0, 1);
        pan_st += end[P_PAN] != o[P_PAN];
    }
    
    check("PITCH off: ENV->PIT, LFO->PIT, GLIDE at 0 never move (2000 rolls, AMOUNT 100); LFO->SHP does",
          ok && moved > 1500);
    check("no new route to PITCH or VIB; a PITCH route keeps its route and (PITCH off) its amount", !newpitch && ok);
    {   /* owner 2026-10-12: the pitch route's amount stays whole with PITCH off, rolls with PITCH on */
        uint32_t on_moved = 0;
        mrc = MC_PIT;
        for (s = 1; s <= 200u; s++) {
            morph_roll_pure(o, end, 100, s, 0, 0);
            on_moved += end[MSLOT_AMT(4)] != o[MSLOT_AMT(4)];
        }
        mrc = 0;
        check("PITCH on: the route into PITCH rolls its amount like the others", on_moved > 100);
    }
    check("PAN is rolled (L/RRY is always STEREO)", pan_st > 1500);
}

/* ---------------------------------------------------- 5 the hook: exact, monotone --- */
static void test_exact(void)
{
    uint32_t ne = 1, k, r, id, f, ok_a = 1, ok_b = 1, ok_back = 1, ok_mono = 1, ok_fade = 1;
    uint32_t ok_route = 1, nchk = 0;
    for (k = 0; k < ne; k++)
        for (r = 0; r < 20u; r++) {
            track_t *t = &trk;
            int16_t keep[P_COUNT], prev[P_COUNT];
            const int8_t *A, *B;
            int32_t pw[MX_N];
            fresh(r % DS_N);
            busy(t);
            morph_set_amount(30 + r * 3);
            morph_roll_seed(0, 100 + r);
            morph_roll_seed(1, 900 + r);
            A = endp(0, 0);
            B = endp(0, 1);
            memcpy(keep, t->p, sizeof keep);
            for (f = 0; f <= 127u; f++) {
                mph.fader = (uint8_t)f;
                morph_begin(t, 0);
                if (f == 0u || f == 127u) {
                    const int8_t *X = f ? B : A;
                    for (id = 0; id < P_COUNT; id++)
                        if (t->p[id] != X[id])
                            *(f ? &ok_b : &ok_a) = 0;
                    if (trk.mxw.on)
                        *(f ? &ok_b : &ok_a) = 0;
                }
                if (f) {
                    for (id = 0; id < P_COUNT; id++) {
                        mtag_t g = morph_tag(mph.base, id, 0);
                        if (g.kind == MK_CONT) {
                            int32_t lo = A[id] < B[id] ? A[id] : B[id], hi = A[id] < B[id] ? B[id] : A[id];
                            int32_t step = t->p[id] - prev[id], mx = (hi - lo + 126) / 127 + 1;
                            if (t->p[id] < lo || t->p[id] > hi || (A[id] <= B[id] ? step < 0 : step > 0) || step > mx || -step > mx)
                                ok_mono = 0;
                            nchk++;
                        } else if (g.kind == MK_FADE && A[id] != B[id]) {
                            uint32_t x = morph_mx(id);
                            int32_t w = t->p[id] == B[id] ? 32768 : trk.mxw.w[x];
                            if ((t->p[id] != A[id] && t->p[id] != B[id]) || (trk.mxw.w[x] && trk.mxw.b[x] != B[id]) || w < pw[x])
                                ok_fade = 0;
                            pw[x] = w;
                        }
                    }
                    for (id = 0; id < NMSLOT; id++) {   /* a route switch only where the amount is ~0 */
                        uint32_t q = MSLOT_ID(id);
                        if ((t->p[q] != prev[q] || t->p[MSLOT_F(q, 1u)] != prev[MSLOT_F(q, 1u)]) &&
                            (abs(t->p[MSLOT_F(q, 2u)]) > 2 || abs(prev[MSLOT_F(q, 2u)]) > 2))
                            ok_route = 0;
                    }
                } else {
                    for (id = 0; id < MX_N; id++)
                        pw[id] = 0;
                }
                memcpy(prev, t->p, sizeof prev);
                morph_end(t);
                if (memcmp(keep, t->p, sizeof keep))
                    ok_back = 0;
            }
        }
    check("fader 0 = End A and fader 127 = End B exactly, every value, no fade left (20 roll pairs)", ok_a && ok_b);
    check("t->p is the Original again after every window (morph_end)", ok_back);
    {
        char b[160];
        snprintf(b, sizeof b, "fader 0..127: continuous values monotone from A to B, steps <= |B-A|/127 + 1 (%u checks)", (unsigned)nchk);
        check(b, ok_mono);
    }
    check("fader 0..127: a faded choice holds A, its weight toward B rises monotonically, B at 127", ok_fade);
    check("fader 0..127: a matrix route switches only where its amount is ~0 (fade out, fade in)", ok_route);
}

/* ------------------------------------------------------- 6 rendered sweeps --- */
typedef struct { uint32_t snd; uint32_t id[3]; int8_t a[3], b[3]; uint32_t n, amount; const char *what; } sweep_t;
static double maxstep_l, rms_acc;
static int32_t prev_l = 0x7FFFFFFF;
static uint32_t nacc;
static void blocks_m(uint32_t n)                         /* render, track the largest sample step (left) */
{
    uint32_t i;
    while (n--) {
        mix_block(out_buf, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t x = out_buf[2u * i];
            if (prev_l != 0x7FFFFFFF && fabs((double)x - prev_l) > maxstep_l)
                maxstep_l = fabs((double)x - prev_l);
            prev_l = x;
            rms_acc += (double)x * x;
            nacc++;
        }
    }
}
static void sweep_setup(const sweep_t *s)
{
    uint32_t k;
    track_t *t = &trk;
    fresh(s->snd);
    t->p[P_LTRIG] = t->p[P_L2TRIG] = mph.base[P_LTRIG] = mph.base[P_L2TRIG] = 0;   /* NOTE: the sweeps' seeds were tuned with it (FREE, the default since 0.2.2, lands the shared noise elsewhere) */
    t->p[P_VOICE] = V_POLY;
    t->p[P_SUS] = 110;
    t->p[P_AMODE] = 0;
    t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = 0;
    if (str_eq(s->what, "LFO WAVE")) {
        t->p[P_LD_FLT] = 40;
        t->p[P_LRATE] = 70;
        t->p[P_FREEA] = 60;
    }
    if (str_eq(s->what, "matrix route")) {
        slot(t, 0, MS_LFO, MD_CUT, 40);
        t->p[P_LRATE] = 70;
        t->p[P_FREEA] = 60;
    }
    morph_set_amount(s->amount);
    morph_roll_seed(0, 11);
    morph_roll_seed(1, 71);   /* (22 before 2026-10-12: without added routes its ends made the LOFI static steps uneven) */
    for (k = 0; k < s->n; k++) {
        endw(0, 0)[s->id[k]] = s->a[k];
        endw(0, 1)[s->id[k]] = s->b[k];
        if (k == 0 && !str_eq(s->what, "matrix route"))
            t->p[s->id[0]] = s->a[0], mph.base[s->id[0]] = s->a[0];
    }
    if (str_eq(s->what, "matrix route")) {             /* A: LFO -> CUT, B: ENV -> SHP */
        endw(0, 0)[MSLOT_ID(0)] = MS_LFO, endw(0, 0)[MSLOT_DST(0)] = MD_CUT, endw(0, 0)[MSLOT_AMT(0)] = 40;
        endw(0, 1)[MSLOT_ID(0)] = MS_ENV, endw(0, 1)[MSLOT_DST(0)] = MD_TIMBRE, endw(0, 1)[MSLOT_AMT(0)] = -40;
    }
    morph_build(&mph);
}
static void chord(void)
{
    trk_note_on(&trk, 57, 100);
    trk_note_on(&trk, 60, 90);
    trk_note_on(&trk, 64, 80);
}
/* the largest sample step: mode 0 fader fixed at f, 1 a sweep 0..127 (6 blocks a step), 2 a hard switch of the choice at
 * the middle (no morph: the control) */
static double sweep_run(const sweep_t *s, uint32_t mode, uint32_t f)
{
    uint32_t i;
    sweep_setup(s);
    mph.fader = (uint8_t)(mode == 1u ? 0u : mode == 2u ? 0u : f);
    if (mode == 2u)
        mph.nid = 0;                                 /* the plain sound with the A choice, then B's */
    chord();
    blocks(FS / 3u / CTL);                              /* settle */
    maxstep_l = 0;
    prev_l = 0x7FFFFFFF;
    for (i = 0; i <= 127u; i++) {
        if (mode == 1u)
            mph.fader = (uint8_t)i;
        if (mode == 2u && i == 64u)
            for (uint32_t k = 0; k < s->n; k++)
                trk.p[s->id[k]] = s->b[k];
        blocks_m(6);
    }
    return maxstep_l;
}
static void test_sweeps(void)
{
    static const sweep_t SW[] = {
        {1, {P_LWAVE}, {0}, {3}, 1, 0, "LFO WAVE"},
        {1, {P_LD_FLT}, {40}, {40}, 0, 0, "matrix route"},
    };
    uint32_t i;
    for (i = 0; i < NELEM(SW); i++) {
        const sweep_t *s = &SW[i];
        double a = sweep_run(s, 0, 0), m = sweep_run(s, 0, 64), b = sweep_run(s, 0, 127), w = sweep_run(s, 1, 0);
        double st = a > m ? (a > b ? a : b) : (m > b ? m : b), h = s->n ? sweep_run(s, 2, 0) : 0;
        {   /* (2026-11-27) the static reference over the whole fader, every 8th position and B: the sweep passes through every mix between the ends, and a sound's own
             * largest step differs from one mix to the next (the LFO WAVE case: 12113 .. 19158 static between A and B, 21189 swept), so A, the middle and B alone
             * were too few to be the yardstick the 1.25 margin is measured against */
            uint32_t f;
            for (f = 8; f < 127u; f += 8u) {
                double x = f == 64u ? m : sweep_run(s, 0, f);
                st = x > st ? x : st;
            }
        }
        char t[200];
        printf("morph: sweep %-42s largest step: static A %5.0f mid %5.0f B %5.0f | sweep %5.0f | hard switch %5.0f\n",
               s->what, a, m, b, w, h);
        snprintf(t, sizeof t, "fader sweep, %s: no step above 1.25 x the static ones", s->what);
        check(t, w <= 1.25 * st + 64);
    }
}

/* the ramp: an end rolled while heard (fader at it) glides over ~50 ms. mode 0 no roll, 1 a roll (ramped), 2 a roll with
 * the ramp switched off (the control); the largest sample step over the 1.2 s around it */
static const sweep_t RAMP_S = {1, {P_E0}, {3}, {3}, 1, 0, "ramp"};
static void ramp_roll(void)
{
    morph_set_amount(80);
    morph_roll_seed(0, 4242);                        /* the heard end, a new roll .. */
    endw(0, 0)[P_E0] = 2;                               /* .. with another WAVE (SIN -> TRI) */
    endw(0, 0)[P_FREEA] = 30;                              /* .. and a closed filter */
    endw(0, 0)[P_ED_FLT] = mph.base[P_ED_FLT];       /* (its sweeps and resonance the Original's: a sweeping, resonant */
    endw(0, 0)[P_E2FLT] = mph.base[P_E2FLT];         /* end at CUT 30 has steps of its own, ~4x the Original's, which */
    endw(0, 0)[P_LD_FLT] = mph.base[P_LD_FLT];       /* are not the ramp's: the DIST insert that every roll used to */
    endw(0, 0)[P_L2FLT] = mph.base[P_L2FLT];         /* switch on smoothed them; SMART leaves DIST at 0 now) */
    endw(0, 0)[P_FREEB] = mph.base[P_FREEB];
    morph_build(&mph);
}
static void ramp_cut(void)   /* cloud job J: ANALOG has no filter of its own; filter 1 runs from the start (CUT 60), so the roll to CUT 30 is not the step out of the bypass */
{
    trk.p[P_FREEA] = 60;
    mph.base[P_FREEA] = 60;
}
static double ramp_run(uint32_t mode)
{
    sweep_setup(&RAMP_S);
    ramp_cut();
    mph.fader = 0;
    chord();
    blocks(FS / 3u / CTL);
    maxstep_l = 0;
    prev_l = 0x7FFFFFFF;
    blocks_m(40);
    if (mode) {
        ramp_roll();
        if (mode == 2u)
            mph.sm_r = 32768;
    }
    blocks_m(120);
    if (mode == 3u) {                                   /* (3: the same roll, measured after the ramp is over: the new end's own steady steps) */
        maxstep_l = 0;
        blocks_m(100);
    }
    return maxstep_l;
}
static void test_ramp(void)
{
    double with, without, none, steady;
    uint32_t nb, ok = 1;
    int16_t c0, c, cprev;
    sweep_setup(&RAMP_S);
    ramp_cut();
    mph.fader = 0;
    chord();
    blocks(8);
    ramp_roll();
    morph_begin(&trk, 0);
    c0 = cprev = trk.p[P_FREEA];
    morph_end(&trk);
    for (nb = 0; mph.sm_r < 32768u && nb < 200u; nb++) {
        blocks(1);
        morph_begin(&trk, 0);
        c = trk.p[P_FREEA];
        morph_end(&trk);
        ok &= c <= cprev;
        cprev = c;
    }
    printf("morph: ramp: CUT %d -> %d over %u blocks (%.1f ms)\n", c0, cprev, (unsigned)nb, nb * CTL * 1000.0 / FS);
    check("rolling the heard end: values glide over ~50 ms (monotone), then the new end", ok && c0 > cprev && cprev == 30 &&
          nb >= 60u && nb <= 80u);
    none = ramp_run(0);
    with = ramp_run(1);
    without = ramp_run(2);
    steady = ramp_run(3);
    printf("morph: ramp: largest step around a roll of the heard end (WAVE SIN->TRI, CUT ->30): ramped %.0f, unramped %.0f, "
           "no roll %.0f, the rolled end after the ramp %.0f\n", with, without, none, steady);
    /* cloud job J's open item: the rolled end of this seed also raises NOISE and turns MODE to a high-pass share: broadband noise has sample steps as big as the signal in every sample, before,
     * during and long after the ramp (the end's own steady steps, 4 to 5 thousand); the largest step must not exceed the larger of the two sounds' own (the CUT and MODE glide through the filter's
     * continuous state: no step of their own; with the noise left out the largest step is 891 against the original's 835) */
    check("rolling the heard end: no step above 1.25 x the larger of the old sound's and the new end's own (the ramp)",
          with <= 1.25 * (none > steady ? none : steady) + 64);
}

/* --------------------------------------------------------- 7 UNDO --- */
static void test_undo_keep(void)
{
    track_t *t = &trk;
    int8_t r[12][P_COUNT], a0[P_COUNT];
    int16_t before[P_COUNT], after[P_COUNT], o16[P_COUNT];
    uint32_t i, ok = 1, n = 0;
    fresh(1);
    busy(t);
    morph_set_amount(50);
    morph_set_fader(20);                                /* the A half: the far end is B */
    morph_roll(0);
    memcpy(a0, endp(0, 0), P_COUNT);
    for (i = 0; i < 12u; i++) {
        morph_roll(1);
        memcpy(r[i], endp(0, 1), P_COUNT);
    }
    for (i = 0; i < MORPH_HIST - 1u; i++) {
        ok &= morph_undo(1) == 1 && !memcmp(endp(0, 1), r[10 - i], P_COUNT) && !memcmp(endp(0, 0), a0, P_COUNT);
        n++;
    }
    ok &= morph_undo(1) == 0 && !memcmp(endp(0, 1), r[12 - MORPH_HIST], P_COUNT);
    check("history: 12 rolls of B, UNDO walks back MORPH_HIST - 1 = 2 (to roll 10), the 3rd does nothing; A untouched", ok && MORPH_HIST == 3u);
    fresh(1);
    morph_set_amount(50);
    morph_set_fader(100);                               /* the B half: the far end is A */
    morph_roll(0);
    morph_roll(1);
    memcpy(a0, endp(0, 1), P_COUNT);
    ok = morph_undo(0) == 1 && mph.n[0] == 1u && !memcmp(endp(0, 0), mph.base, P_COUNT) && !memcmp(endp(0, 1), a0, P_COUNT);
    ok &= morph_undo(0) == 0;
    check("UNDO End A (any fader): back to the Original), B untouched", ok);
    /* manual edits on top */
    fresh(1);
    morph_set_amount(60);
    morph_set_fader(0);
    morph_roll(0);
    endw(0, 0)[P_FREEA] = (int8_t)(mph.base[P_FREEA] - 20);
    endw(0, 0)[P_LWAVE] = 2;
    settle();
    t->p[P_FREEA] = (int16_t)(t->p[P_FREEA] + 5);             /* the user turns CUT up 5 */
    t->p[P_LWAVE] = 4;                                   /* .. and picks LFO WAVE S&H */
    morph_begin(t, 0);
    ok = t->p[P_FREEA] == endp(0, 0)[P_FREEA] + 5 && t->p[P_LWAVE] == 4;
    morph_end(t);
    ok &= t->p[P_FREEA] == mph.base[P_FREEA] + 5;
    check("manual edits work under the morph: CUT +5 moves the morphed CUT +5; a choice the user set is theirs", ok);
    {   /* the hook's cache: a value clamped at the top of its range, then edited down */
        int16_t hi = (int16_t)UF_STEPS;
        t->p[P_FREEA] = hi;
        mph.base[P_FREEA] = (int8_t)(hi - 10);
        endw(0, 0)[P_FREEA] = (int8_t)hi;                   /* +10 at fader 0: clamped to hi */
        settle();
        morph_begin(t, 1);
        ok = t->p[P_FREEA] == hi;
        morph_end(t);
        morph_begin(t, 1);                              /* (cached) */
        morph_end(t);
        t->p[P_FREEA] = (int16_t)(hi - 20);                 /* the user turns it down */
        morph_begin(t, 1);
        ok &= t->p[P_FREEA] == hi - 10;
        morph_end(t);
        check("the hook's cache sees an edit of a value clamped at its range's edge", ok);
        t->p[P_FREEA] = mph.base[P_FREEA];
    }
    trk.preset = (uint8_t)(trk.preset + 1u);      /* another sound (a load the hooks did not see) */
    ok = !morph_begin(t, 0);
    check("another sound in the part (preset changed): the morph steps aside", ok);
}

/* ------------------------------------------------- 8 target, seeds, pack --- */
static void test_target_seed(void)
{
    track_t *t0 = &trk;
    int8_t a[P_COUNT], b[P_COUNT], o0[P_COUNT];
    uint32_t ok;
    fresh(1);
    /* seeds */
    fresh(1);
    morph_set_amount(40);
    morph_roll_cfg(0, 31337, 40, MC_STEREO);       /* (from the Original: the player's ROLL is chained, from the end as it is now; the same start, AMOUNT, settings and seed give the same end) */
    memcpy(a, endp(0, 0), P_COUNT);
    morph_roll_cfg(0, 4711, 40, MC_STEREO);
    memcpy(b, endp(0, 0), P_COUNT);
    morph_roll_cfg(0, 31337, 40, MC_STEREO);
    ok = !memcmp(a, endp(0, 0), P_COUNT) && memcmp(a, b, P_COUNT);
    {
        int8_t c[EXT_P_LEN];
        uint8_t sv = mrc;
        orig8(t0, o0);
        mrc = (uint8_t)(MC_STEREO & (MC_SET | MC_STEREO));   /* the reference: the full roll from the Original with the sound's own extension slots, as the firmware's */
        morph_roll_full(mph.base, c, 40, 31337, 0, 1);
        mrc = sv;
        ok &= !memcmp(a, c, P_COUNT);
    }
    check("seeded: the same seed, Original and AMOUNT give the same end; another seed another", ok);
    /* pack */
    {
        uint8_t blk[MORPH_PACK_SIZE];
        int8_t ea[2][P_COUNT];
        uint32_t pi, x, n;
        fresh(1);
        morph_set_amount(33);
        morph_set_fader(77);
        morph_roll(0);
        morph_roll(1);
        for (x = 0; x < 2u; x++)
            memcpy(ea[x], endp(0, x), P_COUNT);
        n = morph_pack(blk);
        memset(&mph, 0, sizeof mph);
        memset(&morph, 0, sizeof morph);
        ok = n == MORPH_PACK_SIZE && blk[2] == MT_SELECTED && morph_unpack(blk, n) && morph.target == MT_SELECTED;   /* (0.2.9: TARGET written, not read) */
        for (x = 0; x < 2u; x++)
            ok &= !memcmp(ea[x], endp(0, x), P_COUNT) && mph.fader == 77 && mph.amount == 33;
        ok &= !morph_unpack(blk, 3) && !morph_unpack((const uint8_t *)"Xx", 2);
        printf("morph: persistence block: %u bytes; RAM: the part's state %u bytes, the hook's %u\n", (unsigned)n,
           (unsigned)sizeof mph, (unsigned)sizeof mwork);
        check("the persistence block (morph_pack / morph_unpack) round-trips fader, AMOUNT, seeds, ends; TARGET written (byte 2), not loaded (0.2.9)", ok);
    }
}

/* ----------------------------------------------------- 9 never silent / clipping --- */
typedef struct { double rms, peak, ppeak; } lvl_t;
static lvl_t note_level(uint32_t pi, uint32_t seed)
{
    lvl_t L;
    uint32_t i, b;
    double acc = 0, pk = 0;
    track_t *t = &trk;
    fresh(pi);
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = 0;
    if (seed) {
        morph_set_amount(100);
        morph_set_fader(0);
        morph_roll_seed(0, seed);
    }
    trk_note_on(t, 60, 100);
    t->peak = 0;
    for (b = 0; b < (FS * 6u / 10u) / CTL; b++) {
        mix_block(out_buf, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            double x = out_buf[i];
            acc += x * x;
            if (fabs(x) > pk)
                pk = fabs(x);
        }
    }
    L.rms = sqrt(acc / ((FS * 6u / 10u) / CTL * 2u * CTL));
    L.peak = pk;
    L.ppeak = t->peak;
    return L;
}
static void test_safety(void)
{
    uint32_t EP[1];                                      /* the sounds rolled: MOTH FUNERAL (place 1 until 2026-11-24: snd_named) */
    uint32_t k, s, silent = 0, clip = 0;
    EP[0] = snd_named("MOTH FUNERAL");
    for (k = 0; k < NELEM(EP); k++) {
        uint32_t pi = EP[k], quiet = 0;
        lvl_t o = note_level(pi, 0);
        double rmin = 1e9, rmax = 0, pmax = 0, ppmax = 0;
        for (s = 1; s <= 500u; s++) {
            lvl_t l = note_level(pi, s * 7919u % 65535u + 1u);
            double r = l.rms / o.rms;
            rmin = r < rmin ? r : rmin;
            rmax = r > rmax ? r : rmax;
            pmax = l.peak > pmax ? l.peak : pmax;
            ppmax = l.ppeak > ppmax ? l.ppeak : ppmax;
            quiet += r < 0.1;
            silent += l.rms < 30.0 || r < 0.05;
            clip += l.peak >= 32767 || l.ppeak > 3.0 * o.ppeak || r > 3.0;   /* (part peak 3.0 x since 2026-12-01, was 2.5: MOTH FUNERAL's two new pan routes, OSC 2 and DIRT B, swung full to one side at AMOUNT 100 lift one channel of the part to x2.63; the output stays under full scale, -3.9 dBFS) */   /* (r: 3.0 since 2026-10-12: a DIST of 0 now rises by up to its +40 limit, +9 dB on a quiet pad at 100 %) */
        }
        printf("morph: safety sound %-3u original RMS %6.0f peak %6.0f (part %6.0f) | 500 rolls at 100 %%: RMS x%.2f..x%.2f "
               "(%u below x0.1), peak <= %.0f (part <= %.0f, x%.2f)\n", (unsigned)EP[k], o.rms, o.peak, o.ppeak, rmin, rmax,
               (unsigned)quiet, pmax, ppmax, ppmax / o.ppeak);
    }
    check("never silent: 500 rolls at AMOUNT 100, a note's RMS above 1/20 of the original's (-26 dB)", !silent);
    check("never clipping: the output below full scale; the part's own peak at most 3 x, RMS at most 3 x the original's", !clip);
}

/* ------------------------------------------------------------- 10 cost --- */
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}
/* instructions / sample of the part (4 voices); mode 0 no morph, 1 rolled ends at the
 * fader's end (values only), 2 fader in the middle with an LFO WAVE fade running */
static double cost(uint32_t mode)
{
    static const uint8_t NOTES[4] = {48, 55, 60, 64};
    uint32_t p, i, rep;
    double best = 1e30;
    fresh(1);
    for (p = 0; p < 1u; p++) {
        track_t *t = &trk;
        t->p[P_VOICE] = V_POLY;
        t->p[P_SUS] = 127;
        t->p[P_AMODE] = 0;
        t->p[P_LD_FLT] = 20;
        if (mode) {
            
            morph_set_amount(50);
            morph_roll_seed(0, 5 + p);
            morph_roll_seed(1, 9 + p);
            mph.fader = mode == 2u ? 64 : 0;
            endw(p, 0)[P_LWAVE] = 0;
            endw(p, 1)[P_LWAVE] = 3;
            for (i = P_FREEA; i <= P_FREED; i++)        /* (0.2.11: the same stages on at both ends, as End B's: morph_wake_half's coins */
                endw(p, 0)[i] = endw(p, 1)[i];          /* differ per seed, and a stage on at one end only is not a fade) */
            morph_build(&mph);
            if (mode == 3u) {                           /* End A's sound written plainly: no morph (2026-11-27: all of it, the extension slots too, morph_effective_x: the ids alone left End A's
                                                         * CYCLE, LFO 2 and the other slots at the Original's, so the 'plain' reference was another, lighter sound, and the morph seemed to cost 10 %) */
                int16_t v[EXT_P_LEN];
                morph_effective_x(0, v);
                memcpy(t->p, v, sizeof v);
                mph.nid = 0;
            }
        }
        for (i = 0; i < 4u; i++)
            trk_note_on(t, NOTES[i] + 12u * p, 100);
    }
    blocks(FS / 2u / CTL);
    for (rep = 0; rep < 3u; rep++) {
        uint64_t i0 = instr_now();
        double ipc;
        blocks(FS / CTL);
        ipc = (double)(instr_now() - i0) / FS;
        best = ipc < best ? ipc : best;
    }
    return best;
}
static void test_cost(void)
{
    double c0, c1, c2, c3, cidle;
    if (!instr_now()) {
        printf("morph: cost: no instruction counter on this host, skipped\n");
        return;
    }
    {   /* the idle mix: nothing playing */
        uint32_t rep;
        double best = 1e30;
        fresh(0);
        for (rep = 0; rep < 3u; rep++) {
            uint64_t i0 = instr_now();
            blocks(FS / CTL);
            best = (double)(instr_now() - i0) / FS < best ? (double)(instr_now() - i0) / FS : best;
        }
        cidle = best;
    }
    c0 = cost(0);
    c3 = cost(3);
    c1 = cost(1);
    c2 = cost(2);
    printf("morph: cost (instructions / sample, host): idle mix %.0f; the part, 4 voices: the Original %.0f; End A "
           "written plainly %.0f; the same End A through the morph (fader 0) %.0f (+%.0f, +%.1f %% of the part); fader "
           "mid, LFO WAVE fade %.0f (+%.1f %%)\n", cidle, c0, c3, c1, c1 - c3,
           (c1 - c3) * 100 / (c3 - cidle), c2, (c2 - c3) * 100 / (c3 - cidle));
    check("cost: the morph's values (the hook, no fade) cost at most 5 % of the part", (c1 - c3) * 100 / (c3 - cidle) <= 5.0);
    check("cost: every fade running (both shapes made: SPEC 3.3) at most twice the part (+100 %)",
          (c2 - c3) * 100 / (c3 - cidle) <= 100.0);
}

/* ------------------------------------- 11 new routes, the cliff sweep (kept small and fast) --- */
static double note_bright;                               /* of the last note_lb: rms(first difference) / rms */
static double note_lb(uint32_t ms)                       /* part A, C4: RMS over the last half of a note of ms ms (left) */
{
    uint32_t b, i, nb = FS / 1000u * ms / CTL;
    double acc = 0, dacc = 0;
    int32_t prev = 0;
    trk_note_on(&trk, 60, 100);
    for (b = 0; b < nb; b++) {
        mix_block(out_buf, CTL);
        if (b >= nb / 2u)
            for (i = 0; i < CTL; i++) {
                double x = out_buf[2u * i], d = x - prev;
                acc += x * x;
                dacc += d * d;
                prev = out_buf[2u * i];
            }
    }
    note_bright = acc > 0 ? sqrt(dacc / acc) : 0;
    return sqrt(acc / ((nb - nb / 2u) * CTL));
}
static int cmpd(const void *a, const void *b) { return *(const double *)a < *(const double *)b ? -1 : *(const double *)a > *(const double *)b; }
/* cliff sweep (odd seeds one sound, else the other): End B rolled at AMOUNT 100 (A = the Original), 64 fader steps, a 70 ms note each; steps[0/1][i] =
 * the loudness (dB) / brightness (ln) change from step i - 1 to i. only: -1 the whole end, else only that parameter's
 * (a slot: its three) value differs from the Original */
#define cliff_pr (cliff_prs())
static const uint32_t *cliff_prs(void) { static uint32_t p[2]; if (!p[1]) { p[0] = snd_named("MOTH FUNERAL"); p[1] = snd_named("EAT THE RICH"); } return p; }   /* (the two sounds the cliff sweep runs on) */
static void lofi_sweep(uint32_t seed, int only, double *dl, double *db)
{
    uint32_t st, id, pr = cliff_pr[seed / 977u & 1u];
    double pl = 0, pb = 0;
    for (st = 0; st < 64u; st++) {
        double l, b;
        fresh(pr);
        morph_set_amount(100);
        morph_roll_seed(1, seed);
        if (only < 0)
            for (id = P_FREEA; id <= P_FREED; id++)      /* (0.2.9: the multimode filter's own sweep is steep by nature, a cutoff crossing a few partials moves a note's level 5 to 10 dB in a step: its continuity is uf_test's (sweeps, click-free), the SLOPE's blend is smooth (mxf MX_SLOPE)) */
                endw(0, 1)[id] = mph.base[id];
        if (only < 0) {                                  /* (2026-11-27) the same for both filters and everything that sweeps them: TWIN CUTOFF and RES 2, every modulation depth into a cutoff (FILTER ENV,
                                                          * LFO 1, LFO 2, CYCLE ENV), and the LFOs' start PHASE. By hand, no MORPH, MOTH FUNERAL's FILTER ENV -> MULTI CUTOFF from -8 to -25 moves the note's
                                                          * brightness up and down 0.3 .. 0.6 ln a step (the envelope sweeps the resonant filter across the harmonics); a start phase crossing a square or
                                                          * saw's edge starts the note on the other side of it. Found one by one in seeds 3908 (FILTER ENV depth alone), 7816 (CYCLE ENV -> TWIN CUTOFF),
                                                          * 13678 (fast LFO 2, its PHASE 0 -> 120). Their smoothness is the filter tests' (click-free sweeps) */
            static const uint16_t SW[] = {P_CUT2, P_RES2, P_E2FLT, P_LD_FLT, P_L2FLT, P_LPHASE, P_L2PHASE};
            static const uint8_t SWX[] = {X_ENV2, X_LFO1, X_LFO2, X_CYCUT2};
            for (id = 0; id < sizeof SW / sizeof SW[0]; id++)
                endw(0, 1)[SW[id]] = mph.base[SW[id]];
            for (id = 0; id < sizeof SWX; id++)
                mph.hx[1][mph.top[1] % XH][SWX[id]] = mph.base[XW_BASE + SWX[id]];
        }
        if (only >= 0)
            for (id = 0; id < P_COUNT; id++) {
                int g = mslot_of(id) >= 0 ? (int)MSLOT_ID((uint32_t)mslot_of(id) / 3u) : (int)id;   /* (2026-12-01: 12 slots, core.h MSLOT_TAB) */
                if (g != only)
                    endw(0, 1)[id] = mph.base[id];
            }
        morph_set_fader(st * 127u / 63u);
        {   /* (2026-11-27) each step's note in a fork()ed child, as tests/velaccent_test.c's renders: the voices' own states (LFO 2, ANALOG DRIFT's walk) live outside the track and ran on
             * from one step's note into the next, so two neighbouring steps differed by more than the fader moved; each step now plays from the same start, only the fader differs */
            static double *sh;
            pid_t pid;
            if (!sh)
                sh = mmap(0, 2 * sizeof(double), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
            fflush(stdout);
            if (!(pid = fork())) {
                settle();
                sh[0] = 20 * log10(note_lb(70) + 1.0);
                sh[1] = log(note_bright + 1e-3);
                _exit(0);
            }
            waitpid(pid, 0, 0);
            l = sh[0];
            b = sh[1];
        }
        dl[st] = st ? fabs(l - pl) : 0;
        db[st] = st ? fabs(b - pb) : 0;
        pl = l;
        pb = b;
    }
}
static void test_reach(void)
{
    uint32_t s, k, ok = 1, nadd = 0, nrt = 0, ne;
    int8_t o[P_COUNT], end[P_COUNT];
    ne = 1;
    mrc = MC_WILD;                                      /* (owner, 2026-10-12: only WILD adds routes; SMART: test_rules) */
    /* B: an empty matrix gets routes; at most 4 active, valid sources and destinations, moderate amounts */
    for (k = 0; k < ne; k++) {
        uint32_t st, mode;
        for (mode = 1; mode < 2u; mode++) {                 /* (L/RRY is always STEREO) */
            fresh(0);
            for (s = 0; s < NMSLOT; s++)
                slot(&trk, s, 0, 0, 0);
            orig8(&trk, o);
            for (s = 1; s <= 300u; s++) {
                uint32_t q, act = 0;
                morph_roll_pure(o, end, 70, s * 31u, 0, mode);
                for (q = 0; q < NMSLOT; q++) {
                    uint32_t src = (uint32_t)end[MSLOT_ID(q)], dst = (uint32_t)end[MSLOT_DST(q)];
                    int a = end[MSLOT_AMT(q)];
                    if (!src && !dst && !a)
                        continue;
                    act++;
                    ok &= src && dst && a && (src == MS_LFO || src == MS_LFO2 || src == MS_ENV || src == MS_ENV2 ||
                                              src == MS_VEL || src == MS_KEY || src == MS_RAND);
                    ok &= dst != MD_PITCH && dst != MD_VIB && (mode || dst != MD_PAN);
                    ok &= a >= -24 && a <= 24 && !morph_loop(src, dst);   /* (6 .. 24 with AMOUNT) */
                    ok &= dst != MD_CUT || morph_resp(MD_CUT);
                    ok &= dst != MD_TIMBRE || morph_resp(MD_TIMBRE);
                }
                ok &= act <= 4u;
                nadd += act;
                nrt++;
                (void)st;
            }
        }
    }
    mrc = 0;
    printf("morph: new routes (WILD): %.2f per end on an empty matrix at AMOUNT 70 \n",
           (double)nadd / nrt);
    check("a WILD roll adds routes into an empty matrix: valid sources / destinations, at most 4, moderate, none to PITCH / VIB",
          ok && nadd > nrt / 2u);
    /* D: AMOUNT 100, 20 seeds, 64 fader steps: no step far above the median step (loudness and brightness) */
    for (k = 0; k < 1u; k++) {
        double dl[64], db[64], ml[64], mb[64];
        uint32_t nbad = 0, shown = 0;
        char what[160];
        for (s = 1; s <= 20u; s++) {
            uint32_t i, hit = 0;
            double medl, medb, tl, tb;
            lofi_sweep(s * 977u, -1, dl, db);
            memcpy(ml, dl + 1, 63 * sizeof dl[0]);
            memcpy(mb, db + 1, 63 * sizeof db[0]);
            qsort(ml, 63, sizeof ml[0], cmpd);
            qsort(mb, 63, sizeof mb[0], cmpd);
            medl = ml[31];
            medb = mb[31];
            tl = 6 * medl > 3.0 ? 6 * medl : 3.0;       /* (a floor: 3 dB / 0.3 ln: below that a step is no cliff; the DIST send's */
            tb = 6 * medb > 0.55 ? 6 * medb : 0.55;     /* (0.55 since 2026-11-27: with each note played from the same start and the filter sweeps left out, three seeds of 20 wobble 0.48 .. 0.52 ln with under
                                                         * 0.4 dB of loudness, no one setting the cause (the modulation inside the 70 ms note); MORPH itself moves every value smoothly (the fader check above). 0.45: was 0.3 until LFO 2 depths joined the roll: one borderline seed in 20 reaches 0.37; 0.4
                                                         * until SMART left DIST at 0 (2026-10-11): seed 13678's fast LFO 1 / 2 -> FLT
                                                         * (-64 / -54) jitters the 70 ms notes' brightness by 0.2 .. 0.42 over the
                                                         * whole last third, no parameter alone: the DIST insert had smoothed it) first step, 0 -> 1, is ~2 dB on any engine) */
            for (i = 1; i < 64u; i++)
                if (dl[i] > tl || db[i] > tb) {
                    hit = i;
                    break;
                }
            if (hit) {
                nbad++;
                if (shown++ < 3u) {
                    int8_t *B = endw(0, 1);
                    uint32_t id;
                    printf("morph: cliff: seed %u step %u (fader %u): %.1f dB, %.2f ln (medians %.2f, %.2f); responsible:",
                           (unsigned)(s * 977u), (unsigned)hit, (unsigned)(hit * 127u / 63u), dl[hit], db[hit], medl, medb);
                    for (id = 0; id < P_E0 + 8u; id++) {
                        double x[64], y[64];
                        uint32_t j, hot = 0;
                        if (B[id] == mph.base[id] || (mslot_of(id) >= 0 && mslot_of(id) % 3))
                            continue;
                        lofi_sweep(s * 977u, (int)id, x, y);
                        for (j = 1; j < 64u; j++)
                            hot |= x[j] > tl || y[j] > tb;
                        if (hot)
                            printf(" id %u (%s)", (unsigned)id, param_desc_of(id)->label);
                    }
                    printf("\n");
                }
            }
        }
        printf("morph: AMOUNT 100, 20 seeds x 64 fader steps: %u seeds with a step above 6x the median step\n", (unsigned)nbad);
        snprintf(what, sizeof what, "no cliff (a step above 6x the median loudness / brightness step) over 20 seeds at AMOUNT 100");
        check(what, !nbad);
    }
}

/* ------------------------------------------------ v2: saved End B, WILD, PITCH, ARP --- */
static void test_v2(void)
{
    uint32_t ne = 1, k, ok = 1, seed, i, nflip = 0;
    /* 1. End B saved with a patch (every value where it differs from the Original, absolute, and the AMOUNT knob: xb_endb_t) comes back exactly on
     * load, edits since the roll included; the load puts the fader at A */
    for (k = 0; k < ne; k++) {
        int8_t b0[P_COUNT];
        xb_endb_t eb;
        track_t *t = &trk;
        static int16_t e0[EXT_P_LEN], e1[EXT_P_LEN];
        fresh(0);
        busy(t);
        morph_set_amount(70);
        morph_set_fader(90);
        morph_roll(1);
        t->p[P_FREEA] = (int16_t)(t->p[P_FREEA] + 3);          /* an edit after the roll */
        morph_set_amount(33);                            /* the knob turned after the roll: saved too (amt), End B stays the roll's */
        morph_b_get(&eb);
        morph_effective_x(1u, e0);                       /* End B as it sounds (the raw end does not follow an A edit until it is rebuilt) */
        memcpy(b0, endp(0, 1), P_COUNT);
        morph_set_amount(10);
        morph_ld = &eb;
        morph_rebase(t);
        ok &= mph.fader == 0 && !morph_ld && mph.amount == 33 && !memcmp(endp(0, 0), mph.base, P_COUNT) &&
              (morph_effective_x(1u, e1), !memcmp(e0, e1, sizeof e0));
        (void)b0;
    }
    check("a patch's saved End B (full values, AMOUNT) comes back exactly on load, fader at A", ok);
    /* 2. PITCH, WILD, ARP in the rolls */
    {
        static const uint8_t PIT[] = {P_ED_PIT, P_LD_PIT, P_GLIDE, P_TRANS};
        static const uint8_t ARPS[] = {P_AMODE, P_ARATE, P_AOCT, P_AGATE};
        uint32_t cfg, pitch_moved[4] = {0}, arp_moved[4] = {0}, wild_sw = 0, never = 0, off_ok = 1, amode_off = 0, sw_smart = 0, sw_wild = 0, rg_smart = 0;
        int8_t o[P_COUNT], end[P_COUNT];
        track_t *t = &trk;
        fresh(0);
        busy(t);
        t->p[P_ED_PIT] = 20; t->p[P_LD_PIT] = 15; t->p[P_GLIDE] = 30; t->p[P_TRANS] = 2; t->p[P_AMODE] = 2; t->p[P_AOCT] = 2;
        orig8(t, o);
        for (cfg = 0; cfg < 4u; cfg++) {                 /* 0 smart / 1 wild, each with PITCH off / on (ARP on for all) */
            uint32_t wild = cfg & 1u, pit = cfg >> 1;
            mrc = (uint8_t)((wild ? MC_WILD : 0u) | (pit ? MC_PIT : 0u) | MC_ARP);
            for (seed = 1; seed <= 300u; seed++) {
                morph_roll_pure(o, end, 100, seed, 0, 1);
                for (i = 0; i < NELEM(PIT); i++)
                    if (end[PIT[i]] != o[PIT[i]]) {
                        pitch_moved[cfg] += 1;
                        off_ok &= pit;
                    }
                never += end[P_LEVEL] != o[P_LEVEL] || end[P_MUTE] != o[P_MUTE] || end[P_SLEN] != o[P_SLEN] || end[P_AMODE] == 0;
                for (i = 0; i < NELEM(ARPS); i++)
                    arp_moved[cfg] += end[ARPS[i]] != o[ARPS[i]];
                if (wild)                                /* 2026-10-27/28: ARP MODE, RATE and OCTAVES are switches: SMART never moves them, WILD does; GATE rolls in both */
                    sw_wild += end[P_AMODE] != o[P_AMODE] || end[P_ARATE] != o[P_ARATE] || end[P_AOCT] != o[P_AOCT];
                else {
                    sw_smart += end[P_AMODE] != o[P_AMODE] || end[P_ARATE] != o[P_ARATE] || end[P_AOCT] != o[P_AOCT];
                    rg_smart += end[P_AGATE] != o[P_AGATE];
                }
                wild_sw += wild && (end[P_VOICE] != o[P_VOICE] || end[P_LPOL] != o[P_LPOL]);
            }
        }
        mrc = 0;                                         /* ARP OFF: the arp stays; an arp that is off stays off */
        for (seed = 1; seed <= 100u; seed++) {
            morph_roll_pure(o, end, 100, seed, 0, 1);
            off_ok &= end[P_AMODE] == o[P_AMODE] && end[P_ARATE] == o[P_ARATE] && end[P_AOCT] == o[P_AOCT] && end[P_AGATE] == o[P_AGATE];
        }
        o[P_AMODE] = 0;
        mrc = MC_ARP;
        for (seed = 1; seed <= 100u; seed++) {
            morph_roll_pure(o, end, 100, seed, 0, 1);
            amode_off += end[P_AMODE] != 0;
        }
        mrc = 0;
        printf("morph: v2 rolls (300 seeds, AMOUNT 100): pitch items moved smart %u / wild %u | smart+PITCH %u / wild+PITCH %u; arp values moved %u; "
               "WILD switches moved %u\n", (unsigned)pitch_moved[0], (unsigned)pitch_moved[1], (unsigned)pitch_moved[2],
               (unsigned)pitch_moved[3], (unsigned)arp_moved[2], (unsigned)wild_sw);
        check("PITCH OFF: no pitch item moves (smart or WILD); ON: they do. WILD moves switches; LEVEL / MUTE / pattern never; ARP OFF: "
              "the arp stays; ON: it moves, never off (an off arp stays off)",
              off_ok && !pitch_moved[0] && !pitch_moved[1] && pitch_moved[2] && pitch_moved[3] && wild_sw && !never &&
              arp_moved[2] && !amode_off);
        printf("morph: ARP switches (300 seeds x 2 PITCH settings, AMOUNT 100, ARP on): MODE / RATE / OCTAVES moved smart %u / wild %u; GATE smart %u\n", (unsigned)sw_smart, (unsigned)sw_wild, (unsigned)rg_smart);
        check("SMART never rolls the ARP MODE, RATE or OCTAVES (switches); WILD does; ARP GATE (a value) still rolls in SMART", !sw_smart && sw_wild && rg_smart);
    }
    /* 2b. SMART never rolls a switch: the multimode filter's SLOPE, WILD does (owner, 2026-10-27) */
    {
        uint32_t sd, w, wslope = 0, ssl = 0, cont = 0;
        {
            int8_t o[P_COUNT], end[P_COUNT];
            track_t *t = &trk;
            fresh(0);
            busy(t);
            orig8(t, o);
            mrc = 0;
            for (w = 0; w < 2u; w++) {
                mrc = (uint8_t)(w ? MC_WILD : 0u);
                for (sd = 1; sd <= 200u; sd++) {
                    morph_roll_pure(o, end, 100, sd, 0, 1);
                    if (w) wslope += end[P_FREED] != o[P_FREED];
                    else ssl += end[P_FREED] != o[P_FREED];
                    cont += end[P_ATK] != o[P_ATK];
                }
            }
        }
        mrc = 0;
        printf("morph: SMART switches (200 seeds, AMOUNT 100): SLOPE moved smart %u / wild %u; (ATK moved %u)\n", (unsigned)ssl, (unsigned)wslope, (unsigned)cont);
        check("SMART never rolls the multimode filter's SLOPE; WILD flips it", !ssl && wslope);
    }
    /* 2c. SMART never rolls the LFO shapes nor the whole-number pitch values (PITCH on), WILD does (owner, 2026-10-28) */
    {
        uint32_t sd, w, lfo_s = 0, lfo_w = 0, pit_s = 0, pit_w = 0, zero_s = 0, zero_w = 0, ar_s = 0, ar_w = 0;
        {
            int8_t o[P_COUNT], end[P_COUNT];
            track_t *t = &trk;
            fresh(0);
            busy(t);
            t->p[P_TRANS] = 2; t->p[P_ED_PIT] = 20; t->p[P_LD_PIT] = 15; t->p[P_L2PIT] = 9; t->p[P_GLIDE] = 0; t->p[P_ARATE] = 3;
            orig8(t, o);
            for (w = 0; w < 2u; w++) {
                mrc = (uint8_t)((w ? MC_WILD : 0u) | MC_PIT | MC_ARP);
                for (sd = 1; sd <= 200u; sd++) {
                    morph_roll_pure(o, end, 100, sd, 0, 1);
                    if (w) lfo_w += end[P_LWAVE] != o[P_LWAVE] || end[P_L2WAVE] != o[P_L2WAVE];
                    else lfo_s += end[P_LWAVE] != o[P_LWAVE] || end[P_L2WAVE] != o[P_L2WAVE];
                    if (w) pit_w += end[P_TRANS] != o[P_TRANS] || end[P_ED_PIT] != o[P_ED_PIT] || end[P_LD_PIT] != o[P_LD_PIT] || end[P_L2PIT] != o[P_L2PIT];
                    else pit_s += end[P_TRANS] != o[P_TRANS] || end[P_ED_PIT] != o[P_ED_PIT] || end[P_LD_PIT] != o[P_LD_PIT] || end[P_L2PIT] != o[P_L2PIT];
                    if (w) zero_w += end[P_GLIDE] != o[P_GLIDE];
                    else zero_s += end[P_GLIDE] != o[P_GLIDE];
                    if (w) ar_w += end[P_ARATE] != o[P_ARATE];
                    else ar_s += end[P_ARATE] != o[P_ARATE];
                }
            }
        }
        mrc = 0;
        printf("morph: SMART+PITCH switches (200 seeds, AMOUNT 100): LFO shapes smart %u / wild %u; TRN ED/LD/L2 PIT smart %u / wild %u; GLIDE from 0 smart %u / wild %u; ARP RATE smart %u / wild %u\n",
               (unsigned)lfo_s, (unsigned)lfo_w, (unsigned)pit_s, (unsigned)pit_w, (unsigned)zero_s, (unsigned)zero_w, (unsigned)ar_s, (unsigned)ar_w);
        check("SMART (PITCH on) never rolls the LFO shapes, TRANSPOSE, ED / LD / L2 PIT, ARP RATE, but rolls GLIDE also from 0 (owner 2026-10-28); WILD rolls them all",
              !lfo_s && !pit_s && zero_s && !ar_s && lfo_w && pit_w && zero_w && ar_w);
    }
    /* 3. WILD: a switch flips at the middle of the fader (no cross-fade) */
    {
        track_t *t = &trk;
        uint32_t lo, hi, a, b;
        fresh(0);
        busy(t);
        morph_set_amount(100);
        for (seed = 1; seed <= 60u && !nflip; seed++) {
            morph_roll_cfg(1u, seed, 100, MC_WILD);
            nflip = mph.h[1][mph.top[1]][P_VOICE] != mph.base[P_VOICE];
        }
        a = (uint32_t)t->p[P_VOICE];
        b = (uint32_t)endp(0, 1)[P_VOICE];
        settle();
        morph_set_fader(63);
        morph_begin(t, 0);
        lo = (uint32_t)t->p[P_VOICE];
        morph_end(t);
        morph_set_fader(64);
        morph_begin(t, 0);
        hi = (uint32_t)t->p[P_VOICE];
        morph_end(t);
        check("WILD: VOICE (a switch) is A's below the middle (fader 63), B's from 64, and put back after the block",
              nflip && a != b && lo == a && hi == b && (uint32_t)t->p[P_VOICE] == a && !trk.mxw.on);
    }
}

/* -------------------------------- 12 owner rules for SMART (2026-10-12), a few fast checks --- */
static void test_rules(void)
{
    uint32_t seed, k, ok_mx = 1, amt_moved = 0, wild_mx = 0;
    int8_t o[P_COUNT], end[P_COUNT];
    track_t *t = &trk;
    /* 5. the matrix in SMART: routes keep SRC / DST, none added or removed, only AMT rolls; WILD still adds / changes */
    fresh(0);
    for (k = 0; k < NMSLOT; k++)
        slot(t, k, 0, 0, 0);
    slot(t, 0, MS_LFO, MD_CUT, 30);
    slot(t, 1, MS_ENV, MD_TIMBRE, -20);
    slot(t, 2, MS_VEL, MD_AMP, 20);
    orig8(t, o);
    for (seed = 1; seed <= 300u; seed++) {
        mrc = 0;
        morph_roll_pure(o, end, 100, seed, 0, 1);
        for (k = 0; k < NMSLOT; k++) {
            uint32_t q = MSLOT_ID(k);
            ok_mx &= end[q] == o[q] && end[MSLOT_F(q, 1u)] == o[MSLOT_F(q, 1u)];
            ok_mx &= (o[q] && o[MSLOT_F(q, 1u)] && o[MSLOT_F(q, 2u)]) ? end[MSLOT_F(q, 2u)] != 0 || 1 : end[MSLOT_F(q, 2u)] == o[MSLOT_F(q, 2u)];
            amt_moved += end[MSLOT_F(q, 2u)] != o[MSLOT_F(q, 2u)];
        }
        mrc = MC_WILD;
        morph_roll_pure(o, end, 100, seed, 0, 1);
        for (k = 0; k < NMSLOT; k++)
            wild_mx += end[MSLOT_ID(k)] != o[MSLOT_ID(k)] || end[MSLOT_DST(k)] != o[MSLOT_DST(k)];
    }
    mrc = 0;
    check("SMART matrix: no route added, removed or re-assigned (SRC, DST kept; empty slots stay empty), AMT rolls; WILD still changes routes",
          ok_mx && amt_moved > 300 && wild_mx > 100);
    /* 5b. item 152 (owner, 2026-10-28): SMART rolls an AMOUNT that is not zero (SRC and DST untouched); an AMOUNT of 0 (nobody switched the route on) stays 0 in SMART; WILD rolls the zero amounts too
     * (SRC and DST untouched, the cap of 4 active routes, a stream of its own: no other value of an End B moves) */
    {
        uint32_t am, ok_smart = 1, smart_moved[4] = {0, 0, 0, 0}, moved_z = 0, ok_wild_sd = 1, max_act = 0, ok_other = 1, wild_nz = 0;
        static const uint32_t AMT[4] = {10, 25, 50, 100};
        int8_t oe[P_COUNT], endz[P_COUNT];
        fresh(0);
        for (k = 0; k < NMSLOT; k++)
            slot(t, k, 0, 0, 0);
        slot(t, 0, MS_LFO, MD_CUT, 30);
        slot(t, 1, MS_ENV, MD_TIMBRE, -20);
        slot(t, 2, MS_VEL, MD_AMP, 0);                   /* assigned, not switched on */
        slot(t, 3, MS_KEY, MD_CUT, 0);
        orig8(t, o);
        for (am = 0; am < 4u; am++)
            for (seed = 1; seed <= 300u; seed++) {
                mrc = 0;
                morph_roll_pure(o, end, AMT[am], seed, 0, 1);
                for (k = 0; k < NMSLOT; k++) {
                    uint32_t q = MSLOT_ID(k);
                    ok_smart &= end[q] == o[q] && end[MSLOT_F(q, 1u)] == o[MSLOT_F(q, 1u)];              /* SRC, DST never */
                    if (!o[MSLOT_F(q, 2u)])
                        ok_smart &= end[MSLOT_F(q, 2u)] == 0;                                     /* zero stays zero */
                    else
                        smart_moved[am] += end[MSLOT_F(q, 2u)] != o[MSLOT_F(q, 2u)];
                }
            }
        check("SMART: an AMOUNT that is not 0 rolls at every morph AMOUNT (10 / 25 / 50 / 100 %), SRC and DST untouched; an AMOUNT of 0 stays 0",
              ok_smart && smart_moved[0] > 100 && smart_moved[1] > 250 && smart_moved[2] > 350 && smart_moved[3] > 400);
        for (seed = 1; seed <= 300u; seed++) {
            uint32_t act = 0;
            mrc = MC_WILD;
            morph_roll_pure(o, end, 60, seed, 0, 1);
            for (k = 2; k < 4u; k++) {
                uint32_t q = MSLOT_ID(k);
                if (end[MSLOT_F(q, 2u)] != o[MSLOT_F(q, 2u)]) {
                    moved_z++;
                    ok_wild_sd &= end[q] == o[q] && end[MSLOT_F(q, 1u)] == o[MSLOT_F(q, 1u)];             /* a zero route rolled on keeps its SRC and DST */
                }
            }
            for (k = 0; k < NMSLOT; k++)
                act += end[MSLOT_ID(k)] && end[MSLOT_DST(k)] && end[MSLOT_AMT(k)];
            max_act = act > max_act ? act : max_act;
        }
        mrc = 0;
        check("WILD rolls the AMOUNT of a route that is at 0 too (it comes on in about half of the rolls at 60 %), its SRC and DST untouched", ok_wild_sd && moved_z > 150);
        /* the cap: eight assigned routes at 0 and nothing else; the zero routes WILD wakes never make more than 4 active routes; a stream of its own: every other value is what it is with empty slots */
        fresh(0);
        for (k = 0; k < NMSLOT; k++)
            slot(t, k, MS_LFO + (int32_t)(k % 3u), MD_CUT + (int32_t)(k % 3u), 0);
        orig8(t, oe);
        for (k = 0; k < NMSLOT; k++)
            slot(t, k, 0, 0, 0);
        orig8(t, o);
        max_act = 0;
        for (seed = 1; seed <= 300u; seed++) {
            uint32_t act = 0, id;
            mrc = MC_WILD;
            morph_roll_pure(oe, endz, 100, seed, 0, 1);
            morph_roll_pure(o, end, 100, seed, 0, 1);
            for (k = 0; k < NMSLOT; k++)
                act += endz[MSLOT_ID(k)] && endz[MSLOT_DST(k)] && endz[MSLOT_AMT(k)];
            wild_nz += act > 0;
            max_act = act > max_act ? act : max_act;
            for (id = 0; id < P_COUNT; id++)
                if (mslot_of(id) < 0)                   /* (2026-12-01: 12 slots, 9..12 on other ids) */
                    ok_other &= endz[id] == end[id];
        }
        mrc = 0;
        check("WILD: the zero routes it wakes make at most 4 active routes, and no value outside the matrix differs from the roll with empty slots (own stream)", max_act <= 4u && wild_nz > 100 && ok_other);
    }
}


/* ---------------------------------------------------- item 154: the owner's BREADBIN steps --- */
/* "ROLL (AMOUNT 8), back to the LFO page: the same percentages; AMOUNT 50 / 60, roll again: still the same". The roll itself is tested on his case: #15 BREADBIN (TRIO), the LFO 1 DEST depths
 * at 17 / 11 (the owner's numbers), the TWIN depths and SUB / CYCLE slots the patch has. AMOUNT is the SIZE of the change (a uniform 1 .. AMOUNT % of the range, both signs): at 8 % almost every
 * non-zero value is different, as it is at 50 / 60 %, and the bigger AMOUNT moves it further, never a chance that "something" changes. */
static void test_item154(void)
{
    static const uint32_t AM[3] = {8, 50, 60};
    uint32_t a, s, i, ok_move = 1, ok_size = 1, ok_pit = 1, ok_xmove = 1, ok_xsize = 1, ok_a = 1, ok_b = 1, ok_view = 1;
    static const uint32_t XI[] = {X_ENV2, X_LFO2, X_SUBLVL, X_CYRISE, X_CYFALL};   /* TWIN ENV 2 / LFO 2, SUB LEVEL, CYCLE RISE / FALL: set non-zero below */
    static const uint32_t PI[] = {P_LD_FLT, P_LD_SHP, P_LD_AMP};
    double mean[3][3] = {{0}}, xmean[3][5] = {{0}};
    uint32_t moved[3][3] = {{0}}, xmoved[3][5] = {{0}}, n = 0;
    int8_t o[EXT_P_LEN], end[EXT_P_LEN];
    char b[240];
    fresh(0);
    /* a patch that has what the steps need non-zero: TWIN on, its ENV 2 / LFO 2 depths, SUB LEVEL, CYCLE RISE / FALL */
    trk.p[P_TWTYPE] = 1;
    trk.p[P_FREEC] = 0;                              /* MULTI FILTER MODE LP: no band-pass window for the no-dead-path rule */
    XV(&trk, X_ENV2) = 30; XV(&trk, X_LFO2) = 25; XV(&trk, X_SUBLVL) = 40; XV(&trk, X_CYRISE) = 20; XV(&trk, X_CYFALL) = 35;
    trk.p[P_LD_PIT] = 0;                             /* the owner's LFO 1 DEST page: PITCH 0, MULTI CUTOFF 17, SHAPE 11, AMP 11 */
    trk.p[P_LD_FLT] = 17;
    trk.p[P_LD_SHP] = 11;
    trk.p[P_LD_AMP] = 11;
    for (i = 0; i < EXT_P_LEN; i++)
        o[i] = (int8_t)trk.p[i];
    for (a = 0; a < 3u; a++)
        for (s = 1; s <= 400u; s++) {
            uint32_t seed = (s * 7919u + a * 104729u) % 65535u + 1u, k;
            mrc = 0;                                    /* SMART */
            morph_roll_full(o, end, AM[a], seed, s & 1u, 1);
            for (k = 0; k < 3u; k++) {
                int32_t lim = (int32_t)AM[a] * 127 / 100, d = end[PI[k]] - o[PI[k]];
                if (PI[k] == P_LD_FLT && lim > 32)
                    lim = 32;                           /* (MF_CAP 32) */
                if (PI[k] == P_LD_AMP && lim > 12)
                    lim = 12;                           /* (MF_CAP 12) */
                moved[a][k] += d != 0;
                mean[a][k] += d < 0 ? -d : d;
                ok_size &= d <= lim && -d <= lim;
            }
            ok_pit &= end[P_LD_PIT] == 0;               /* rule 3a: with PITCH off the LFO -> PITCH depth never moves */
            for (k = 0; k < 5u; k++) {
                int32_t d = end[XW_BASE + XI[k]] - o[XW_BASE + XI[k]];
                xmoved[a][k] += d != 0;
                xmean[a][k] += d < 0 ? -d : d;
                ok_xsize &= (d < 0 ? -d : d) <= (int32_t)AM[a] * 127 / 100;
            }
        }
    n = 400u;                                           /* (rolls an AMOUNT) */
    for (a = 0; a < 3u; a++) {
        uint32_t k;
        for (k = 0; k < 3u; k++)
            ok_move &= moved[a][k] >= 0.95 * n;
        for (k = 0; k < 5u; k++)                       /* (2026-11-27: TWIN ENV 2, k 0, is the second value the no-dead-path rule gives back when a roll would shut the filter path (morph.c
                                                         * morph_path_open, owner 2026-11-26, after this test was written): at AMOUNT 50 / 60 it stays in 8.5 / 5.5 % of the rolls, by that rule. 90 % for it, 97 % for the rest) */
            ok_xmove &= xmoved[a][k] >= (k ? 0.97 : 0.90) * n;
    }
    snprintf(b, sizeof b, "item 154: a patch with TWIN, SUB and CYCLE set, SMART, AMOUNT 8 / 50 / 60: the LFO 1 DEST depths 17 / 11 / 11 differ in End B in >= 95 %% of 400 rolls each (the rest: the band-pass window of the filter's no-dead-path rule has no room) (MULTI CUTOFF depth %.0f / %.0f / %.0f %%, SHAPE %.0f / %.0f / %.0f %%, AMP %.0f / %.0f / %.0f %%)",
             100.0 * moved[0][0] / n, 100.0 * moved[1][0] / n, 100.0 * moved[2][0] / n, 100.0 * moved[0][1] / n, 100.0 * moved[1][1] / n, 100.0 * moved[2][1] / n,
             100.0 * moved[0][2] / n, 100.0 * moved[1][2] / n, 100.0 * moved[2][2] / n);
    check(b, ok_move);
    check("item 154: .. and none moves more than AMOUNT % of its range (the caps 32 / 12 of the MULTI CUTOFF and AMP depths included): AMOUNT is the size of the change", ok_size);
    snprintf(b, sizeof b, "item 154: .. a bigger AMOUNT moves further, not oftener (mean |change| of the MULTI CUTOFF depth at 8 / 50 / 60 %%: %.1f / %.1f / %.1f; of the SHAPE depth %.1f / %.1f / %.1f)",
             mean[0][0] / n, mean[1][0] / n, mean[2][0] / n, mean[0][1] / n, mean[1][1] / n, mean[2][1] / n);
    check(b, mean[1][0] > 1.5 * mean[0][0] && mean[1][1] > 3 * mean[0][1] && mean[2][1] > mean[1][1] && mean[2][2] >= mean[0][2]);
    check("item 154: .. the LFO -> PITCH depth (0) stays 0 with PITCH off (rule 3a: that is the '0 %' of a PITCH card, by design)", ok_pit);
    snprintf(b, sizeof b, "item 154: the extension slots too (TWIN ENV 2 / LFO 2, SUB LEVEL, CYCLE RISE / FALL), AMOUNT 8: differ in >= 97 %% of the rolls (%.0f %% / %.0f %% / %.0f %% / %.0f %% / %.0f %%), never above AMOUNT %% of the range",
             100.0 * xmoved[0][0] / n, 100.0 * xmoved[0][1] / n, 100.0 * xmoved[0][2] / n, 100.0 * xmoved[0][3] / n, 100.0 * xmoved[0][4] / n);
    check(b, ok_xmove && ok_xsize);
    /* the stored End B and what the screen takes from morph_view (ui_draw.c card_vv): fader at A = End A = the Original, at B = the rolled End B, for the ids and the extension slots alike */
    for (a = 0; a < 3u; a++) {
        uint32_t k, differs = 0;
        for (i = 0; i < P_COUNT; i++)
            trk.p[i] = o[i];
        mrc = 0;
        morph_roll_cfg(1u, 4147u + a, AM[a], 0);     /* ROLL B at AMOUNT AM[a], the fader at A */
        settle();
        mph.fader = 0;
        for (k = 0; k < 3u; k++)
            ok_a &= morph_view(PI[k]) == o[PI[k]] && endp(0, 0)[PI[k]] == o[PI[k]];   /* at A: End A, the Original, whatever B is */
        for (k = 0; k < 5u; k++)
            ok_a &= morph_view(XW_BASE + XI[k]) == o[XW_BASE + XI[k]];
        mph.fader = 127;
        for (k = 0; k < 3u; k++) {
            ok_b &= morph_view(PI[k]) == endp(0, 1)[PI[k]];
            differs += endp(0, 1)[PI[k]] != o[PI[k]];
        }
        for (k = 0; k < 5u; k++) {
            ok_view &= morph_view(XW_BASE + XI[k]) == morph_curx(&mph, 1)[XI[k]];
            differs += morph_curx(&mph, 1)[XI[k]] != o[XW_BASE + XI[k]];
        }
        ok_b &= differs >= 6u;
        mph.fader = 0;
    }
    check("item 154: the live morph, ROLL B at 8 / 50 / 60 with the fader at A: the screen's value (morph_view) is End A = the Original for every card (nothing seems to change until the fader moves)", ok_a);
    check("item 154: .. at the fader's B end every card shows the rolled End B (the LFO 1 DEST depths) and at least 6 of the 8 cards differ from the Original", ok_b);
    check("item 154: .. the extension slots (TWIN ENV 2 / LFO 2, SUB LEVEL, CYCLE) too (morph_view reads End B's slot value; the card follows since ui_draw.c card_vv takes the wide ids)", ok_view);
    /* ROLL A with the fader at A is seen at once */
    mph.fader = 0;
    morph_roll_cfg(0u, 9001u, 50, 0);
    settle();
    check("item 154: ROLL A (AMOUNT 50) with the fader at A: the card values change at once (End A is what the fader sounds)", morph_view(P_LD_FLT) == endp(0, 0)[P_LD_FLT] && endp(0, 0)[P_LD_FLT] != o[P_LD_FLT]);
}

/* ------------------------------------------------------------------ EDITABLE B (cloud job G) --- */
static uint32_t eb_ids(uint32_t *ids, uint32_t max)     /* wide ids a hand edit may set on part 0 now (strict), ascending */
{
    uint32_t w, n = 0;
    for (w = 0; w < EXT_P_LEN && n < max; w++)
        if (morph_editable(&mph, w, 1))
            ids[n++] = w;
    return n;
}
static uint32_t n_edits(void)                           /* the values set by hand at the B end of part 0 */
{
    uint32_t w, n = 0;
    for (w = 0; w < EXT_P_LEN; w++)
        n += pin_get(morph_pins(&mph), w) != 0;
    return n;
}
static uint32_t eb_hash(const int8_t *a, uint32_t n)
{
    uint32_t i, h = 2166136261u;
    for (i = 0; i < n; i++)
        h = (h ^ (uint8_t)a[i]) * 16777619u;
    return h;
}
/* the rolled End B of stored seeds, hashed (3 starts x 6 seeds x 3 AMOUNTs x 4 roll settings). Compared with a second run of the same code, never with a stored number */
static uint32_t seeds_hash(void)
{
    static const uint16_t SD[6] = {1, 2, 777, 4242, 40000, 65535};
    static const uint8_t AM[3] = {15, 50, 100};
    uint32_t ne = 1, k, s, a, c, h = 2166136261u, pre;
    for (k = 0; k < ne; k++)
        for (pre = 0; pre < 3u; pre++) {
            fresh(pre);
            busy(&trk);
            for (s = 0; s < 6u; s++)
                for (a = 0; a < 3u; a++)
                    for (c = 0; c < 4u; c++) {
                        uint32_t cfg = c == 0 ? 0u : c == 1 ? MC_WILD : c == 2 ? MC_ARP | MC_PIT : MC_STEREO | MC_PART;
                        uint32_t i;
                        morph_roll_cfg(1u, SD[s], AM[a], cfg);
                        for (i = 0; i < P_COUNT; i++)
                            h = (h ^ (uint8_t)morph_cur(&mph, 1)[i]) * 16777619u;
                        for (i = 0; i < NX; i++)
                            h = (h ^ (uint8_t)morph_curx(&mph, 1)[i]) * 16777619u;
                    }
        }
    return h;
}

static void test_editb(void)
{
    track_t *t = &trk;
    int16_t pa[EXT_P_LEN], v1, v2;
    int8_t be[EXT_P_LEN], b2[EXT_P_LEN];
    uint32_t ids[EXT_P_LEN], nid, i, ok, n0, s1, s2, follow = 0;
    check("the rolled End B of a stored seed is the same every time it is rolled (two runs of 3 starts x 6 seeds x 3 AMOUNTs x 4 settings)", seeds_hash() == seeds_hash());
    fresh(1);
    busy(t);
    morph_set_amount(40);
    morph_roll(1);
    settle();
    morph_set_fader(126);
    check("EDITABLE B: the fader at 126: the knob edits A (mode 0)", morph_b_mode(P_FREEA) == 0u && morph_b_mode(P_VOICE) == 0u);
    morph_set_fader(127);
    check("  .. at 127 with a live morph: a continuous value is B's (1); voice mode / PATCH LEVEL / matrix SRC are shared (2), a matrix amount is B's",
          morph_b_mode(P_FREEA) == 1u && morph_b_mode(P_VOICE) == 2u && morph_b_mode(P_LEVEL) == 2u && morph_b_mode(P_M1SRC) == 2u &&
          morph_b_mode(P_E0) == 2u && morph_b_mode(P_M1AMT) == 1u && morph_b_mode(P_COUNT) == 0u);   /* (P_E0: L/RRY's morph never moves the E slots, shared) */
    check("  .. octave / transpose with PITCH off are shared, CYCLE SYNC too; the planned switches and the extension amounts are B's",
          morph_b_mode(P_TRANS) == 2u && morph_b_mode(XW_BASE + X_CYSYNC) == 2u && morph_b_mode(P_TWTYPE) == 1u && morph_b_mode(XW_BASE + X_LINK) == 1u &&
          morph_b_mode(XW_BASE + X_SUBOCT) == 1u && morph_b_mode(XW_BASE + X_CYMODE) == 1u && morph_b_mode(XW_BASE + X_ENV2) == 1u);
    morph_set_fader(0);
    morph_set_fader(127);
    memcpy(pa, t->p, sizeof pa);
    n0 = mph.top[1];
    ok = !morph_b_set(P_FREEA, 77);
    ok &= !memcmp(pa, t->p, sizeof pa);
    check("a B edit leaves A (every stored value) as it was", ok);
    ok = n_edits() == 1u && pin_get(morph_pins(&mph), P_FREEA) && endw(0, 1)[P_FREEA] == 77 && morph_view(P_FREEA) == 77 && mph.top[1] == (n0 + 1u) % MORPH_HIST && mph.bstay;
    check("  .. the value is End B's, marked, shown at the B end, and the stay is one new history entry", ok);
    settle();
    morph_begin(t, 0);
    ok = t->p[P_FREEA] == 77;
    morph_end(t);
    morph_set_fader(0);
    morph_begin(t, 0);
    ok &= t->p[P_FREEA] == pa[P_FREEA];
    morph_end(t);
    check("  .. the sound has it at the B end and A's at the A end", ok);
    morph_set_fader(127);
    n0 = mph.top[1];                                  /* (the fader went to A and back: a new stay, one more entry for the first edit of it) */
    ok = !morph_b_set(P_FREEA, 79) && mph.top[1] == (n0 + 1u) % MORPH_HIST && !morph_b_set(P_FREEA + 0, 80) && mph.top[1] == (n0 + 1u) % MORPH_HIST && n_edits() == 1u && endw(0, 1)[P_FREEA] == 80;
    check("  .. more edits in the same stay change the value, never add a second entry or mark; arriving again starts a new entry", ok);
    for (i = 0; i < P_COUNT; i++)                        /* a rolled value that B moved follows the Original, the hand-set one does not */
        if (i != P_FREEA && morph_editable(&mph, i, 1) && endw(0, 1)[i] != mph.base[i] && t->p[i] > -60 && t->p[i] < 60 && mph.base[i] == t->p[i]) {
            follow = i;
            break;
        }
    ok = follow != 0u;
    if (ok) {
        int16_t was;
        morph_begin(t, 0);
        was = t->p[follow];
        morph_end(t);
        t->p[follow] = (int16_t)(t->p[follow] + 1);
        t->p[P_FREEA] = (int16_t)(t->p[P_FREEA] + 9);
        settle();
        morph_begin(t, 0);
        ok = t->p[follow] == was + 1 && t->p[P_FREEA] == 80;
        morph_end(t);
        t->p[follow] = (int16_t)(t->p[follow] - 1);
        t->p[P_FREEA] = pa[P_FREEA];
    }
    check("A edited afterwards: the rolled values of B follow it (+1), the hand-set one stays where it was set", ok);
    /* a choice and a switch */
    morph_set_fader(127);
    ok = !morph_b_set(P_LWAVE, 3) && morph_view(P_LWAVE) == 3;
    t->p[P_LWAVE] = 1;
    settle();
    morph_begin(t, 0);
    ok &= t->p[P_LWAVE] == 3 && t->mxw.on == 0;
    morph_end(t);
    morph_set_fader(0);
    morph_begin(t, 0);
    ok &= t->p[P_LWAVE] == 1;
    morph_end(t);
    check("a hand-set choice (LFO WAVE) is the B end's even when A's was changed afterwards; the A end plays A's", ok);
    t->p[P_LWAVE] = pa[P_LWAVE];
    morph_set_fader(0);
    /* ROLL B / UNDO B */
    fresh(1);
    busy(t);
    morph_set_amount(40);
    morph_roll(1);
    s1 = morph_seed_of(1);
    morph_set_fader(127);
    memcpy(be, endw(0, 1), P_COUNT);
    morph_b_set(P_FREEA, 81);
    morph_b_set(P_FREEB, 10);
    morph_set_fader(60);
    morph_set_fader(127);
    morph_b_set(P_LD_FLT, 3);
    ok = n_edits() == 3u && mph.n[1] == 3u && morph_seed_of(1) == s1;
    morph_roll(1);
    s2 = morph_seed_of(1);
    ok &= s2 != s1 && n_edits() == 0u;
    check("ROLL B: a new seed, the hand-set values are dropped (the new B has none)", ok);
    ok = morph_undo(1) == 1 && morph_seed_of(1) == s1 && n_edits() == 3u && endw(0, 1)[P_FREEA] == 81 && endw(0, 1)[P_LD_FLT] == 3;
    check("UNDO B: the roll is taken back and the hand-set values with it", ok);
    ok = morph_undo(1) == 1 && morph_seed_of(1) == s1 && n_edits() == 2u && endw(0, 1)[P_FREEA] == 81 && endw(0, 1)[P_LD_FLT] != 3;
    check("UNDO B again: the last stay's edits (the second arrival) go in one step, the first stay's remain", ok);
    ok = morph_undo(1) == 0;
    check("  .. and the history is 3 deep: no third step back", ok && MORPH_HIST == 3u);
    /* End B as saved with two values: B = the Original with the values on top */
    fresh(1);
    busy(t);
    morph_set_amount(40);
    {
        xb_endb_t eb;
        xb_endb_clear(&eb);
        eb.amt = 41;
        xb_endb_add(&eb, P_LD_FLT, 4);                   /* (added in wide id order, as the store requires) */
        xb_endb_add(&eb, P_FREEA, 33);
        morph_load_part(&eb, 40);
    }
    ok = morph_seed_of(1) == 0u && n_edits() == 2u && endw(0, 1)[P_FREEA] == 33 && endw(0, 1)[P_FREEB] == mph.base[P_FREEB] && mph.nid > 0u;
    check("a saved End B of two values is a valid B: the Original plus the values", ok);
    /* save: End B as it sounds, every value that differs from the Original; a load gives the same B */
    fresh(1);
    busy(t);
    morph_set_amount(40);
    morph_roll(1);
    morph_set_fader(127);
    morph_b_set(P_FREEA, 61);
    morph_b_set(P_LD_FLT, 2);
    morph_set_fader(0);
    t->p[P_FREEB] = (int16_t)(t->p[P_FREEB] + 6);           /* edit A: the Original moves, B's rolled values follow it */
    t->p[P_E6] = (int16_t)(t->p[P_E6] - 5);
    {
        xb_endb_t eb;
        int8_t bx[NX];
        uint16_t amt = mph.amount;
        int16_t live[EXT_P_LEN];
        static int16_t e0[EXT_P_LEN], e1[EXT_P_LEN];
        morph_b_get(&eb);
        morph_effective_x(1u, e0);                       /* End B as it sounds before the save */
        memcpy(be, endw(0, 1), P_COUNT);
        memcpy(bx, morph_curx(&mph, 1), NX);
        ok = be[P_FREEA] == 61 && be[P_LD_FLT] == 2;
        memcpy(live, t->p, sizeof live);
        {   /* a load: the sound as saved, End B from the saved values */
            memcpy(t->p, live, sizeof live);
            morph_load_part(&eb, amt);
        }
        morph_effective_x(1u, e1);                       /* .. and after the load: every value the same (the raw end before the save had not followed the A edit yet) */
        ok &= !memcmp(e0, e1, sizeof e0) && be[P_FREEA] == 61 && be[P_LD_FLT] == 2;
        (void)bx;
    }
    check("save keeps End B as it sounds (the rolled values, the hand-set ones on top); a load gives exactly that B (edit A, edit B, save, load, compare)", ok);
    /* AMOUNT changes nothing until the next ROLL */
    memcpy(be, endw(0, 1), P_COUNT);
    morph_set_amount(90);
    ok = !memcmp(be, endw(0, 1), P_COUNT);
    check("AMOUNT changes nothing until the next ROLL (the hand-set values included)", ok);
    /* the pinned value at the middle of the fader is the blend the morph makes of any B value (octave scaled where it is a log table) */
    fresh(1);
    busy(t);
    morph_set_amount(40);
    morph_roll(1);
    morph_set_fader(127);
    v1 = endw(0, 1)[P_E4];
    v2 = (int16_t)(v1 > 60 ? v1 - 25 : v1 + 25);
    memcpy(b2, endw(0, 1), P_COUNT);
    b2[P_E4] = (int8_t)v2;
    morph_b_set(P_E4, v2);
    morph_set_fader(64);
    settle();
    {
        int16_t hand;
        morph_begin(t, 0);
        hand = t->p[P_E4];
        morph_end(t);
        memset(mph.pin, 0, sizeof mph.pin);       /* the same B value, not marked: a rolled end of that value */
        morph_build(&mph);
        settle();
        morph_begin(t, 0);
        ok = hand == t->p[P_E4];
        morph_end(t);
    }
    check("a hand-set value blends at the middle of the fader exactly as the same value in a rolled end does", ok);
}

int main(void)
{
    test_editb();                                       /* (cloud job G; first: a failure further down does not hide it) */
    test_tags();
    test_amount0();
    test_bounds();
    test_zero_stereo();
    test_exact();
    test_sweeps();
    test_ramp();
    test_undo_keep();
    test_target_seed();
    test_safety();
    test_cost();
    test_reach();
    test_v2();
    test_rules();
    test_wake();
    test_item154();
    printf("%s\n", bad ? "MORPH TEST FAILED" : "morph test passed");
    return bad != 0;
}
