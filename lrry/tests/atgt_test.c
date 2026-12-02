/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY ARP TARGET (SPEC 2.3, P_ATGT; seq.c atg_fire, voice.c atg_voice), same sources as the firmware
 * (hostsim.c). build/host/atgt_test (host_tests.sh atgt):
 * 1. TARGET OSC 2: one voice for the held key, OSC 1 (MIX 0, sine) measured at the root on every arp step, OSC 2 (MIX 127)
 *    at the arp's note (zero crossings over each step).
 * 3. ALL: the classic arp (a voice per arp note, no root voice).
 * 4. the default ALL.
 * (TARGET ALL bit for bit as before: regress's golden renders.) */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("atgt: %-90s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static void fresh(void)
{
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    vage = 0;
    rng_state = 0x1234567u;
    memset(&trk, 0, sizeof trk);
    memset(&trk.mdw, 0, sizeof trk.mdw);
    host_tracks_init();
    {   /* (2026-12-01 b: #1 is STONE ORPHAN since the owner's new order; these checks were written on BABEL VINE, #14 now: found by name) */
        uint32_t i, b = 0;
        for (i = 0; i < DS_N; i++)
            if (!strcmp(ds_name(i), "BABEL VINE"))
                b = i;
        host_ds_load(&trk, b);
    }
    
    trk.p[P_CHOR] = trk.p[P_DLY] = trk.p[P_REV] = 0;
    {   /* (2026-11-27: the first patch is #1 BABEL VINE since the one numbering: its AMP ENV to PITCH, matrix routes and ANALOG DRIFT moved the pitch the test reads; a plain voice) */
        uint32_t k;
        trk.p[P_ED_PIT] = trk.p[P_LD_PIT] = trk.p[P_DRIFT] = trk.p[P_TRANS] = 0;
        XV(&trk, X_E2PIT) = 0;
        for (k = 0; k < NMSLOT; k++)
            trk.p[MSLOT_AMT(k)] = 0;
    }
}
static void arp_setup(track_t *t, int32_t mask)
{
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = AM_UP;
    t->p[P_AOCT] = 2;                                 /* one key: root, root + 12, root, ... */
    t->p[P_AGATE] = 127;
    t->p[P_APROB] = 127;
    t->p[P_ARATE] = 3;
    t->p[P_GLIDE] = 0;
    t->p[P_ATGT] = (int16_t)mask;
}

/* segments of one arp note: the frequency (Hz) by rising zero crossings, after 15 ms of the step */
#define NSEG 8
static uint32_t seg_note[NSEG], nseg;
static double seg_hz[NSEG];
static void measure(track_t *t, uint32_t nblocks)
{
    static int32_t o[2 * CTL];
    uint32_t b, i, note = 0, since = 0, cross = 0, samples = 0, first = 0, last = 0;
    int32_t prev = 0;
    nseg = 0;
    for (b = 0; b < nblocks; b++) {
        mix_block(o, CTL);
        if (t->atg_note != note) {
            if (note && nseg < NSEG && cross > 2u) {
                seg_note[nseg] = note;
                seg_hz[nseg++] = (double)(cross - 1u) * FS / (double)(last - first);
            }
            note = t->atg_note;
            since = cross = 0;
        }
        for (i = 0; i < CTL; i++, samples++) {
            int32_t x = o[2u * i];
            if (since > FS * 15u / 1000u && prev < 0 && x >= 0) {
                if (!cross)
                    first = samples;
                last = samples;
                cross++;
            }
            prev = x;
            since++;
        }
    }
}
static int near(double a, double b) { return a > b * 0.98 && a < b * 1.02; }
static double hz(uint32_t note) { return 440.0 * pow(2.0, ((double)note - 69.0) / 12.0); }

static void analog_b(void)
{
    uint32_t i, nv, ok, moves, mix;
    for (mix = 0; mix < 2u; mix++) {
        track_t *t = &trk;
        fresh();
        XV(t, X_O1MODEL) = LM_SINE; XV(t, X_O2MODEL) = LM_SINE;     /* L/RRY's voice: two SINE oscillators */
        XV(t, X_O1COARSE) = XV(t, X_O2COARSE) = 0; XV(t, X_O1FINE) = XV(t, X_O2FINE) = 0;
        XV(t, X_O1LVL) = mix ? 0 : 127;               /* OSC 1 alone / OSC 2 alone */
        XV(t, X_O2LVL) = mix ? 127 : 0;
        XV(t, X_SUBLVL) = 0; XV(t, X_NZLVL) = 0; XV(t, X_RGLVL) = 0;
        t->p[P_TWTYPE] = 0;
        t->p[P_SUS] = 127;
        arp_setup(t, 2);                              /* B */
        input_on(t, 60, 100);
        measure(t, FS * 3u / CTL);
        for (i = nv = 0; i < NVOICE; i++)
            nv += t->v[i].active && t->v[i].gate;
        for (i = 0, ok = nseg >= 4u, moves = 0; i < nseg; i++) {
            ok &= near(seg_hz[i], hz(mix ? seg_note[i] : 60));
            moves += seg_note[i] == 72u;
            if (!near(seg_hz[i], hz(mix ? seg_note[i] : 60)))
                printf("  seg %u note %u: %.1f Hz\n", i, seg_note[i], seg_hz[i]);
        }
        check(mix ? "TARGET OSC 2: OSC 2 on the arp's note every step (60 / 72)"
                  : "TARGET OSC 2: OSC 1 on the root (60) every step, one voice for the key",
              ok && moves >= 2u && (mix || (nv == 1u && t->v[0].note == 60)));
        input_off(t, 60);
    }
}

static void classic(void)
{
    uint32_t b, i, seen72 = 0, ok = 1;
    track_t *t = &trk;
    static int32_t o[2 * CTL];
    fresh();
    arp_setup(t, 0);                                  /* ALL */
    input_on(t, 60, 100);
    for (b = 0; b < FS * 2u / CTL; b++) {
        mix_block(o, CTL);
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active && t->v[i].gate) {
                seen72 |= t->v[i].note == 72;
                ok &= t->v[i].note == t->arp_note;
            }
        ok &= !t->atg_note;
    }
    check("ALL: the classic arp (the arp's notes as voices, no root voice held)", ok && seen72);
    input_off(t, 60);
}

static void stores(void)
{
    check("P_ATGT on id 86: default ALL (0), range 0..5 (ALL, OSC 1, OSC 2, NOISE, SUB, RING: params.c N_ATG)", P_ATGT == 86 && TP[P_ATGT].def == 0 && TP[P_ATGT].min == 0 && TP[P_ATGT].max == 5);
}

int main(void)
{
    analog_b();
    classic();
    stores();
    printf("atgt: %s\n", bad ? "FAIL" : "all ok");
    return bad != 0;
}
