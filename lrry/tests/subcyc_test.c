/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY: the CYCLE envelope (cycle.c): what mx_step_test and xvalues_test cannot show. docs/design/SUB_AND_CYCLE_DESIGN.md. Every section runs in a child process (fork): a scene starts from the process's
 * own power-on state, and the counters and render buffers are shared memory.
 *   CYCLE   LOOP / ONCE, the curve, the times (the ATK table, SYNC's note values and CYCLE's own switch against ENV SYNC), a retrigger without a jump, legato keeps it, every voice from its
 *           own key-down, the read flag, unread = no tick
 * Built and run by host_tests.sh (name: subcyc) */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <sys/mman.h>

#define NB 800u
static struct { int ncheck, bad, sel; int32_t a[NB * CTL], b[NB * CTL], cyr[4][NB], cyr2[4][NB]; double rep[4]; } *sh;
static void ck(const char *what, int ok)
{
    sh->ncheck++;
    printf("subcyc: %-128s %s\n", what, ok ? "ok" : "FAIL");
    sh->bad += !ok;
}
static void in_child(void (*fn)(void))
{
    int st = 0;
    pid_t p;
    fflush(stdout);
    p = fork();
    if (p == 0) {
        fn();
        fflush(stdout);
        _exit(0);
    }
    waitpid(p, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st)) {
        printf("subcyc: FAIL a section or scene ended with signal/status %d\n", st);
        sh->bad++;
    }
}
static void fresh(void)
{
    memset(&trk, 0, sizeof trk);
    host_tracks_init();
    memset(&midi_bend_q8, 0, sizeof midi_bend_q8);
    memset(&midi_bend_target, 0, sizeof midi_bend_target);
}
/* the part: L/RRY's voice, dry, an instant attack, full sustain (the CYCLE is the voice's, whatever carries it) */
static void part_wave(uint32_t part, uint32_t table, int pos)
{
    track_t *t = &trk;
    (void)table; (void)pos;
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_ATK] = 0;
    t->p[P_SUS] = 127;
    t->p[P_REL] = 20;
    t->p[P_VOICE] = V_POLY;
    t->p[P_TRIM] = 104;
}
static int32_t *cur;
/* nb blocks of part 1's voices (the sum before pan, effects and the master: linear, the oscillator at unity is VOICE_FS) into cur, from block b0 */
static void rec_blocks(uint32_t b0, uint32_t nb)
{
    int32_t o[CTL];
    uint32_t b, k;
    for (b = 0; b < nb; b++) {
        mod_begin(&trk);
        track_render(&trk, o, CTL);
        if (MODW(&trk).on)
            mod_end(&trk);
        for (k = 0; k < CTL; k++)
            cur[(b0 + b) * CTL + k] = o[k];
    }
}

/* ------------------------------------------------------------------------------------------ scenes with events --- */
enum { EV_ON, EV_OFF, EV_P, EV_X, EV_BEND, EV_CB, EV_XA, EV_END };   /* EV_XA: an XV change in the first run of a pair only (the one with the sub) */
static int scn_a;
typedef struct { uint32_t blk; int kind, a, b; void (*cb)(int); } ev_t;
static ev_t EV[24];
static uint32_t nev, scn_nb;
static void ev_clear(void) { nev = 0; scn_nb = 200; }
static void ev_add(uint32_t blk, int kind, int a, int b) { EV[nev].blk = blk; EV[nev].kind = kind; EV[nev].a = a; EV[nev].b = b; EV[nev].cb = 0; nev++; }
static void ev_cb(uint32_t blk, void (*cb)(int), int a) { EV[nev].blk = blk; EV[nev].kind = EV_CB; EV[nev].a = a; EV[nev].cb = cb; nev++; }
static void ev_apply(uint32_t b)
{
    uint32_t i;
    vs_block();                                          /* (a block starts, as seq.c events_block: the note-start count starts again and the held-back note-ons start, voice.c VS_MAX) */
    for (i = 0; i < nev; i++)
        if (EV[i].blk == b)
            switch (EV[i].kind) {
            case EV_ON: trk_note_on(&trk, (uint32_t)EV[i].a, (uint32_t)EV[i].b); break;
            case EV_OFF: trk_note_off(&trk, (uint32_t)EV[i].a); break;
            case EV_P: trk.p[EV[i].a] = (int16_t)EV[i].b; break;
            case EV_X: XV(&trk, EV[i].a) = (int16_t)EV[i].b; break;
            case EV_XA: if (scn_a) XV(&trk, EV[i].a) = (int16_t)EV[i].b; break;
            case EV_BEND: midi_bend_target = EV[i].a; break;
            case EV_CB: EV[i].cb(EV[i].a); break;
            default: break;
            }
}
/* ========================================================================================================= CYCLE === */
static struct { int mode, rise, fall, curve, sync, bpm, esync, read, vmode, uni; } CY;
static void cy_default(void)
{
    CY.mode = 0; CY.rise = 40; CY.fall = 50; CY.curve = 0; CY.sync = 0; CY.bpm = 120; CY.esync = 0; CY.read = 1; CY.vmode = V_POLY; CY.uni = 0;
}
static void cy_setup(void)
{
    track_t *t;
    fresh();
    part_wave(0, 0, 30);
    t = &trk;
    t->p[P_VOICE] = (int16_t)CY.vmode;
    t->p[P_ESYNC] = (int16_t)CY.esync;
    t->p[P_REL] = 40;
    song.g[G_BPM] = (int16_t)CY.bpm;
    XV(t, X_CYMODE) = (int16_t)CY.mode;
    XV(t, X_CYRISE) = (int16_t)CY.rise;
    XV(t, X_CYFALL) = (int16_t)CY.fall;
    XV(t, X_CYCURVE) = (int16_t)CY.curve;
    XV(t, X_CYSYNC) = (int16_t)CY.sync;
    t->p[P_M1SRC] = (int16_t)(CY.read ? MS_CYCLE : MS_LFO);        /* (the matrix on either way: another source reads nothing of CYCLE) */
    t->p[P_M1DST] = MD_PAN;
    t->p[P_M1AMT] = CY.read == 2 ? 0 : 20;
}
/* the scene's events, then the value of voices 0..3 after each block, into sh->cyr (the end state of the cycle in sh->rep) */
static void cy_scene_body(int32_t (*out)[NB], uint32_t nb)
{
    uint32_t b, i;
    cy_setup();
    cur = sh->a;
    for (b = 0; b < nb; b++) {
        ev_apply(b);
        rec_blocks(b, 1);
        for (i = 0; i < 4u; i++)
            out[i][b] = cycle_value(&trk, &trk.v[i]);
    }
}
static void cy_run(uint32_t nb, int32_t (*out)[NB])        /* in a child; the result copied out of the child by shared memory */
{
    pid_t p;
    int st = 0;
    fflush(stdout);
    p = fork();
    if (p == 0) {
        cy_scene_body(out, nb);
        sh->rep[0] = (double)cy_lin[0];
        sh->rep[1] = (double)cy_st[0];
        sh->rep[2] = (double)trk.cy;
        sh->rep[3] = (double)trk.m_cycle;
        fflush(stdout);
        _exit(0);
    }
    waitpid(p, &st, 0);
}
/* the reference model: the generator as the design has it (doubles) */
static double cy_f(double x, double c) { return x + c * (x * x - x); }
static void cy_model(double *y, uint32_t nb, int rise, int fall, int curve, int once)
{
    double lin = 0, kr = (double)ENV_LIN[rise] / 16777216.0, kf = (double)ENV_LIN[fall] / 16777216.0, c = curve / 64.0;
    int st = 1;
    uint32_t b;
    for (b = 0; b < nb; b++) {
        if (!st) {
            y[b] = 0;
            continue;
        }
        if (st == 1) {
            lin += kr;
            if (lin >= 1) { lin = 1; st = 2; }
        } else {
            lin -= kf;
            if (lin <= 0) { lin = 0; st = once ? 0 : 1; }
        }
        y[b] = !st ? 0 : st == 2 ? 1 - cy_f(1 - lin, c) : cy_f(lin, c);
        y[b] *= 32768.0;
    }
}
static int cy_cmp(const int32_t *got, const double *want, uint32_t nb, double tol, double *worst)
{
    uint32_t b;
    int ok = 1;
    *worst = 0;
    for (b = 0; b < nb; b++) {
        double w = want[b] > 32767 ? 32767 : want[b], d = fabs((double)got[b] - w);
        *worst = d > *worst ? d : *worst;
        ok &= d <= tol;
    }
    return ok;
}
static double MOD_Y[NB];
static uint32_t cy_first_at(const int32_t *y, uint32_t nb, int32_t v)   /* the first block where y reaches v */
{
    uint32_t b;
    for (b = 0; b < nb; b++)
        if (y[b] >= v)
            return b;
    return nb;
}
static void cy_shapes(void)
{
    static const int CU[5] = {0, -40, 32, 63, -64};
    uint32_t i, hump = 0, b, per = 0, last = 0, n = 0;
    double worst;
    char m[240];
    int ok = 1, ok1 = 1;
    for (i = 0; i < 5u; i++) {
        cy_default();
        CY.curve = CU[i];
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        cy_run(500, sh->cyr);
        cy_model(MOD_Y, 500, CY.rise, CY.fall, CY.curve, 0);
        ok &= cy_cmp(sh->cyr[0], MOD_Y, 500, 4.0, &worst);
        if (getenv("SUBCYC_VERBOSE"))
            printf("  cycle curve %d: worst %.1f\n", CU[i], worst);
    }
    snprintf(m, sizeof m, "LOOP, RISE 40 FALL 50, CURVE 0 / -40 / +32 / +63 / -64: the value block by block is the generator's model (y = x + c (x^2 - x); the fall the rise's shape flipped in value) within 4 of 32768 (Q15 rounding)");
    ck(m, ok);
    {   /* the period and the ends: LOOP keeps cycling, a peak of 32767 each time */
        cy_default();
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        cy_run(500, sh->cyr);
        for (b = 1; b < 500u; b++)
            if (sh->cyr[0][b] >= 32767 && sh->cyr[0][b - 1u] < 32767) {
                if (n)
                    per += b - last;
                last = b;
                n++;
            }
        {
            uint32_t rb = (uint32_t)ceil(16777216.0 / ENV_LIN[40]), fb = (uint32_t)ceil(16777216.0 / ENV_LIN[50]);
            snprintf(m, sizeof m, "LOOP: %u peaks in 500 blocks, a cycle every %.1f blocks (rise %u + fall %u: RISE 40 / FALL 50 of the ATK table)", n, n > 1u ? (double)per / (n - 1u) : 0.0, rb, fb);
            ck(m, n >= 5u && fabs((double)per / (n - 1u) - (double)(rb + fb)) < 1.5);
        }
    }
    {   /* ONCE: one hump, then rest at 0 */
        cy_default();
        CY.mode = 1;
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        cy_run(500, sh->cyr);
        cy_model(MOD_Y, 500, CY.rise, CY.fall, CY.curve, 1);
        for (b = 1, hump = 0; b < 500u; b++)
            hump += sh->cyr[0][b] >= 32767 && sh->cyr[0][b - 1u] < 32767;
        {
            uint32_t end = 0;
            for (b = 0; b < 500u; b++)
                if (sh->cyr[0][b] > 0)
                    end = b;
            snprintf(m, sizeof m, "ONCE: one hump (%u peak), at rest at 0 from block %u on (the rise %u and fall %u blocks)", hump, end + 1u, (unsigned)ceil(16777216.0 / ENV_LIN[40]), (unsigned)ceil(16777216.0 / ENV_LIN[50]));
            ck(m, hump == 1u && cy_cmp(sh->cyr[0], MOD_Y, 500, 4.0, &worst) && sh->cyr[0][499] == 0 && end < 100u);
        }
    }
    {   /* the sign of CURVE: + slow start of the rise, the fall starts slow too (stays high); - fast first */
        double lo[2], hi[2];
        for (i = 0; i < 2u; i++) {
            cy_default();
            CY.curve = i ? -40 : 40;
            ev_clear();
            ev_add(0, EV_ON, 48, 100);
            cy_run(200, sh->cyr);
            b = cy_first_at(sh->cyr[0], 200, 32767) / 2u;           /* half way up */
            lo[i] = sh->cyr[0][b];
            b = cy_first_at(sh->cyr[0], 200, 32767) + (unsigned)ceil(16777216.0 / ENV_LIN[50]) / 2u;   /* half way down */
            hi[i] = sh->cyr[0][b];
        }
        snprintf(m, sizeof m, "CURVE +40: half way up the value is %.0f (below the straight 16384: a slow start), half way down %.0f (above it: the fall stays high first); CURVE -40: %.0f and %.0f (fast first)", lo[0], hi[0], lo[1], hi[1]);
        ck(m, lo[0] < 14000 && hi[0] > 18500 && lo[1] > 18500 && hi[1] < 14000);
    }
    (void)ok1;
}
static void cy_times(void)
{
    uint32_t b, rb, ra = 0, vr;
    char m[240];
    int ok = 1;
    for (vr = 0; vr < 4u; vr++) {
        static const int RV[4] = {10, 30, 50, 70};
        int r = RV[vr];
        cy_default();
        CY.rise = r;
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        ev_add(0, EV_P, P_ATK, r);
        {   /* the AMP ENV with ATK = the same value: the block where its attack ends */
            pid_t p;
            int st = 0;
            fflush(stdout);
            p = fork();
            if (p == 0) {
                uint32_t e = 0;
                cy_setup();
                trk.p[P_ATK] = (int16_t)r;
                cur = sh->a;
                for (b = 0; b < 400u; b++) {
                    ev_apply(b);
                    rec_blocks(b, 1);
                    if (!e && trk.v[0].stage >= 2u)
                        e = b;
                    sh->cyr[0][b] = cycle_value(&trk, &trk.v[0]);
                }
                sh->rep[0] = (double)e;
                _exit(0);
            }
            waitpid(p, &st, 0);
        }
        ra = (uint32_t)sh->rep[0];
        rb = cy_first_at(sh->cyr[0], 400, 32767);
        ok &= ra == rb;
    }
    snprintf(m, sizeof m, "RISE 10 / 30 / 50 / 70 takes as many blocks as ATK of the same value (the ATK table: ENV_LIN): the cycle's peak and the AMP ENV's end of attack at the same block (last: %u / %u)", rb, ra);
    ck(m, ok);
}
/* SYNC: CYCLE's own switch, note values of the tempo; ENV SYNC stays the envelopes'. RISE 42 = 1/16, FALL 42 */
static void cy_sync(void)
{
    uint32_t pk[6];
    char m[260];
    int ci;
    static const struct { int sync, esync, bpm; } C[6] = {{0, 0, 120}, {0, 0, 60}, {0, 1, 120}, {1, 0, 120}, {1, 0, 60}, {1, 1, 240}};
    for (ci = 0; ci < 6; ci++) {
        cy_default();
        CY.rise = 42;
        CY.fall = 42;
        CY.sync = C[ci].sync;
        CY.esync = C[ci].esync;
        CY.bpm = C[ci].bpm;
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        cy_run(NB, sh->cyr);
        pk[ci] = cy_first_at(sh->cyr[0], NB, 32767);
    }
    snprintf(m, sizeof m, "SYNC: the rise (blocks to the peak) at BPM 120 / 60 with CYCLE SYNC off: %u / %u (the table's, tempo-free); ENV SYNC alone changes nothing: %u", pk[0], pk[1], pk[2]);
    ck(m, pk[0] == pk[1] && pk[2] == pk[0]);
    snprintf(m, sizeof m, "  .. CYCLE SYNC on (1/16 at 120 BPM = 5512 samples: %u blocks, at 60 BPM %u, at 240 BPM with ENV SYNC on %u): follows the tempo", pk[3], pk[4], pk[5]);
    ck(m, fabs((double)pk[3] - 5512.5 / CTL) < 2.0 && fabs((double)pk[4] / pk[3] - 2.0) < 0.03 && fabs((double)pk[5] / pk[3] - 0.5) < 0.04 && pk[3] != pk[0]);
}
/* a retrigger: the rise starts where the generator stands */
static void cy_retrigger(void)
{
    static const int CU[3] = {0, 40, -40};
    uint32_t i, at, ok = 1;
    char m[260];
    int32_t worst = 0;
    for (i = 0; i < 3u; i++)
        for (at = 0; at < 4u; at++) {
            static const uint32_t B[4] = {12, 28, 40, 90};          /* rising, near the peak, falling, falling (RISE 40: 25 blocks, FALL 60: 15) */
            int32_t before, after, lim;
            cy_default();
            CY.curve = CU[i];
            CY.vmode = V_MONO;
            ev_clear();
            ev_add(0, EV_ON, 48, 100);
            ev_add(B[at], EV_ON, 52, 100);                          /* MONO: the same voice, retriggered */
            cy_run(130, sh->cyr);
            before = sh->cyr[0][B[at] - 1u];
            after = sh->cyr[0][B[at]];
            lim = (int32_t)(1.15 * (1 + abs(CU[i]) / 64.0) * ENV_LIN[40] / 16777216.0 * 32768.0) + 8;   /* one rise step of the steepest point */
            worst = abs(after - before) > worst ? abs(after - before) : worst;
            ok &= abs(after - before) <= lim;
        }
    snprintf(m, sizeof m, "a MONO retrigger on a voice that cycles (rising, at the top, falling; CURVE 0 / +40 / -40): the value changes by at most a step (%d of the limit %d): no jump", worst, (int)(1.15 * 2 * ENV_LIN[40] / 16777216.0 * 32768.0) + 8);
    ck(m, ok);
    {   /* LEGATO: no restart: the series is the one of the single note; a MONO second note differs */
        static int32_t single[NB];
        cy_default();
        CY.vmode = V_LEGATO;
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        cy_run(300, sh->cyr);
        memcpy(single, sh->cyr[0], sizeof single);
        ev_add(33, EV_ON, 55, 100);
        ev_add(70, EV_ON, 50, 100);
        cy_run(300, sh->cyr);
        ck("a LEGATO note keeps the cycle running: the value of every block is the single note's (a legato step is no voice_start)", !memcmp(single, sh->cyr[0], 300u * sizeof(int32_t)));
        CY.vmode = V_MONO;
        cy_run(300, sh->cyr);
        ck("  .. a MONO second note restarts the rise from where it stands: the series differs after it", memcmp(single, sh->cyr[0], 300u * sizeof(int32_t)) != 0 && !memcmp(single, sh->cyr[0], 33u * sizeof(int32_t)));
    }
}
/* every voice from its own key-down */
static void cy_voices(void)
{
    uint32_t b, ok = 1, diff = 0;
    char m[240];
    cy_default();
    ev_clear();
    ev_add(0, EV_ON, 48, 100);
    ev_add(20, EV_ON, 52, 100);
    ev_add(45, EV_ON, 55, 100);
    cy_run(300, sh->cyr);
    for (b = 0; b < 250u; b++) {
        ok &= b + 20u >= 300u || sh->cyr[1][b + 20u] == sh->cyr[0][b];
        ok &= b + 45u >= 300u || sh->cyr[2][b + 45u] == sh->cyr[0][b];
    }
    for (b = 100; b < 300u; b++)
        diff += sh->cyr[0][b] != sh->cyr[1][b] && sh->cyr[1][b] != sh->cyr[2][b] && sh->cyr[0][b] != sh->cyr[2][b];
    snprintf(m, sizeof m, "a chord struck in three blocks (0, 20, 45): each voice's cycle is the first one's, shifted by its own key-down (exact); the three differ at %u of 200 blocks (they pulse unevenly)", diff);
    ck(m, ok && diff > 150u);
    ck("  .. nothing is ticked for the voices that do not sound (voice 3: at rest, 0)", sh->cyr[3][299] == 0 || sh->cyr[3][299] == (int32_t)cy_y[3]);
}
/* the read flag, unread = no tick, the release, the matrix value */
static void cy_read(void)
{
    char m[260];
    cy_default();
    ev_clear();
    ev_add(0, EV_ON, 48, 100);
    cy_run(200, sh->cyr);
    ck("a slot with SRC CYCLE (AMT set) sets the read flag (t->cy), the cycle runs (the state moved); t->m_cycle is the latest note's value", sh->rep[2] == 1.0 && sh->rep[0] != 0.0 && (int32_t)sh->rep[3] == sh->cyr[0][199]);
    CY.read = 0;
    cy_run(200, sh->cyr);
    snprintf(m, sizeof m, "the matrix on with another source (LFO): t->cy is 0 and nothing is ticked: the progress stays %.0f, the stage %.0f (a note start), the value reads %d", sh->rep[0], sh->rep[1], sh->cyr[0][199]);
    ck(m, sh->rep[2] == 0.0 && sh->rep[0] == 0.0 && sh->rep[1] == 1.0 && sh->cyr[0][199] == 0);
    CY.read = 2;
    cy_run(200, sh->cyr);
    ck("  .. a CYCLE slot with AMT 0 is no active slot: not read either", sh->rep[2] == 0.0 && sh->rep[0] == 0.0);
    {   /* the release: the cycle goes on until the AMP ENV ends the note, ONCE never repeats */
        uint32_t b, moved = 0, last = 0;
        cy_default();
        ev_clear();
        ev_add(0, EV_ON, 48, 100);
        ev_add(60, EV_OFF, 48, 0);
        ev_add(0, EV_P, P_REL, 60);
        cy_run(400, sh->cyr);
        for (b = 61; b < 400u; b++) {
            moved += sh->cyr[0][b] != sh->cyr[0][b - 1u];
            if (sh->cyr[0][b] != sh->cyr[0][b - 1u])
                last = b;
        }
        snprintf(m, sizeof m, "the release: the cycle keeps going after the note-off (block 60) until the voice ends (REL 60): %u blocks of movement, the last at block %u", moved, last);
        ck(m, moved > 40u && last > 100u && last < 399u);
    }
}
static void t_cycle(void)
{
    cy_shapes();
    cy_times();
    cy_sync();
    cy_retrigger();
    cy_voices();
    cy_read();
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    sh = mmap(0, sizeof *sh, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    in_child(t_cycle);
    printf("subcyc: %d checks, %d %s\n", sh->ncheck, sh->bad, sh->bad ? "FAILED" : "failed (all ok)");
    return sh->bad != 0;
}
