/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the project format (firmware/src/project.c, -DPROJ_HOST part). L/RRY reads one format only: FUN11 ("FUNB",
 * 3840 bytes, ONE part, P_COUNT parameters, revision 8: per part the NX extension slots, then End B as its values (AMOUNT + 1, the 24-byte bitmap, a byte a value; up_xb.h)). What it checks:
 *  - a project round trips (globals, selection, values, steps with RATCH / NUDGE / chance, locks and automation, the name, End B);
 *  - damaged ones are refused (hash, a byte of the name, ranges, End B's bitmap), and a step that cannot be packed is not packed;
 *  - every OLD revision is refused, with a valid hash, and so is a project whose P_COUNT, part count or PHYS byte is another; garbage.
 * Run by host_tests.sh "project". */
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#include "../firmware/src/project.c"

static int check(const char *what, int ok)
{
    printf("%-60s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}
static void rehash(project_store_t *st)       /* a damaged / altered image with the right hash: the format check, not the hash, must say no */
{
    uint32_t sum = proj_hash(st->raw, PROJ_STORE_SIZE - 4u);
    memcpy(st->raw + PROJ_STORE_SIZE - 4u, &sum, 4);
}
static void base_project(project_t *a)
{
    uint32_t t, i;
    memset(a, 0, sizeof *a);
    a->magic = PROJ_MAGIC; a->size = sizeof *a; a->parts = PROJ_NTRK; a->phys = PROJ_PHYS;
    for (i = 0; i < G_COUNT; i++)
        a->g[i] = (int16_t)(100 + i);
    a->g[G_RTYPE] = 1;
    a->res = 0;
    for (i = 0; i < P_COUNT; i++)
        a->t[0].p[i] = (int16_t)(param_desc_of(i)->def);
    a->t[0].preset = 3u;
    for (i = 0; i < NSTEP; i++)
        a->t[0].step[i].time = ST_REST;
    a->sum = proj_sum(a);
}

int main(void)
{
    int bad = 0, ok;
    uint32_t t, i, k;
    project_t a, c, d;
    static project_store_t st, st2, slot, st_e;

    bad += check("layout: name at 3824, P_COUNT 127 at byte 66, revision 8, one part, no song chain; a part with no End B (one byte) and the motion fit before the name",
                 PROJ_NAME_OFF == 3824u && PROJ_NTRK == 1u && P_COUNT == 127u && PROJ_REV == 8u &&
                 68u + PROJ_NTRK * (P_COUNT + 1u + NX + 1u + 1u + 1u + NSTEP * 9u) + sizeof(motion_store_t) <= PROJ_NAME_OFF);

    /* a round trip */
    base_project(&a);
    for (i = 0; i < P_COUNT; i++) a.t[0].p[i] = (int16_t)(i % 100u);
    for (k = 0; k < NSTEP; k++) {
        step_t *s = &a.t[0].step[k];
        s->note[0] = (uint8_t)(36u + k); s->note[1] = (uint8_t)(48u + k % 7u); s->n = (uint8_t)(1u + k % 2u); s->time = ST_NOTE;
        s->flags = (uint8_t)(k & 3u); s->vel = (uint8_t)(64u + k);
        step_set_ratchet(s, 1u + k % 4u);
        step_set_nudge(s, (int32_t)(k % 16u) - 8);
        step_set_chance(s, k % 3u ? 100u : 30u + k % 40u);
    }
    a.motion.count = 4; a.motion.on = 1;
    a.motion.event[0] = (motion_event_t){0u << 6 | 1u, P_ATK, 90};
    a.motion.event[1] = (motion_event_t){0u << 6 | 2u, (uint8_t)(P_ATK | MOTION_LOCK), 40};
    a.motion.event[2] = (motion_event_t){0u << 6 | 6u, (uint8_t)(P_DEC | MOTION_LOCK), -3};
    a.motion.event[3] = (motion_event_t){0u << 6 | 7u, P_SUS, 21};
    memcpy(a.name, "lofi jam", 8);
    a.sum = proj_sum(&a);
    ok = proj_pack(&st, &a) && ((uint32_t *)st.raw)[0] == 0x46554E42u && st.raw[66] == P_COUNT && st.raw[67] == PROJ_REV && proj_import(&c, &st, sizeof st);
    bad += check("FUN11 round trip: packs and imports", ok);
    ok = ok && c.res == 0 && !memcmp(c.g, a.g, sizeof a.g) && !memcmp(c.t, a.t, sizeof a.t) &&
         !memcmp(&c.motion, &a.motion, sizeof a.motion) &&
         !memcmp(c.name, "LOFI JAM\0\0\0\0", 12) && !memcmp(st.raw + PROJ_NAME_OFF, "LOFI JAM\0\0\0\0", 12) && proj_ok(&c);
    bad += check("  globals, selection, the part's values / steps (RATCH, NUDGE, chance), locks, automation, the name (upper case)", ok);
    bad += check("  one part exists and is stored (one part: no part B, no hidden tracks, no song chain)", sizeof c.t == sizeof c.t[0] && st.raw[63] == 1u);
    bad += check("  imported and packed again: the same bytes", proj_pack(&st2, &c) && !memcmp(&st, &st2, sizeof st));

    /* the name */
    memset(a.name, 0, sizeof a.name);
    a.sum = proj_sum(&a);
    ok = proj_pack(&st2, &a);
    for (i = 0, k = 1; i < PROJ_NAME_LEN; i++) k &= st2.raw[PROJ_NAME_OFF + i] == 0u;
    bad += check("no name: the tail all zero, it loads with no name", ok && k && proj_import(&c, &st2, sizeof st2) && !c.name[0]);
    memcpy(a.name, "ABCDEFGHIJKL", 12);
    a.sum = proj_sum(&a);
    bad += check("a name of 12 characters (no terminator)", proj_pack(&st2, &a) && proj_import(&c, &st2, sizeof st2) && !memcmp(c.name, "ABCDEFGHIJKL", 12));
    st2.raw[PROJ_NAME_OFF + 3] ^= 1u;
    bad += check("a name byte changed: the hash refuses the project", !proj_import(&c, &st2, sizeof st2));
    st2.raw[PROJ_NAME_OFF + 3] = 7u;                      /* not printable, the hash right */
    rehash(&st2);
    bad += check("a name byte outside 32..126: the project loads, no name", proj_import(&c, &st2, sizeof st2) && !c.name[0]);

    /* damage */
    st2 = st; st2.raw[100] ^= 1u;
    bad += check("a value byte changed: the hash refuses the project", !proj_import(&c, &st2, sizeof st2));
    base_project(&d);
    d.t[0].step[3].n = 1; d.t[0].step[3].time = ST_NOTE; d.t[0].step[3].note[0] = 200; d.t[0].step[3].note[2] = 128; d.t[0].step[3].vel = 255;
    d.sum = proj_sum(&d);
    ok = proj_pack(&st2, &d) && proj_import(&c, &st2, sizeof st2);
    bad += check("a step out of range packs inside it (note, velocity 127): it loads",
                 ok && c.t[0].step[3].note[0] == 127u && c.t[0].step[3].note[2] == 127u && c.t[0].step[3].vel == 127u);
    base_project(&d);
    d.t[0].p[P_LEVEL] = 300;
    d.sum = proj_sum(&d);
    bad += check("a value that does not fit a byte (-64..127) cannot be packed", !proj_pack(&st2, &d));
    st2 = st; st2.raw[68] = 250; rehash(&st2);
    bad += check("a value byte above 191 (hash right): refused", !proj_import(&c, &st2, sizeof st2));
    bad += check("one byte short, or none: refused", !proj_import(&c, &st, sizeof st - 1u) && !proj_import(&c, &st, 0));

    /* PROJ_REV 8: per part the NX extension slots (dense), then End B (AMOUNT + 1, the bitmap, a byte a value), after the values */
    {
        project_t e, c0;
        uint32_t at = 68u + P_COUNT, ins = at + 1u + NX, j;       /* the part: the byte nx, the NX slots, then End B's AMOUNT + 1 */
        base_project(&e);
        for (j = 0; j < NX; j++) { e.t[0].x[j] = (int16_t)((j * 7u) % 170u) - 50; }   /* (NX 28: j * 7 - 50 ran past 127 from slot 26 on) */
        e.t[0].x[3] = -64; e.t[0].x[4] = 127;
        e.endb[0].amt = 41;
        for (j = 0; j < XB_BV_MAX; j++)
            (void)xb_endb_add(&e.endb[0], j + (j >= 127u ? 1u : 0u), (int)((j * 5u) % 190u) - 63);   /* every value End B can hold (127 left out) */
        e.sum = proj_sum(&e);
        ok = proj_pack(&st, &e) && proj_import(&c0, &st, sizeof st);
        st_e = st;
        bad += check("the extension slots and an End B with every value round trip", ok && !memcmp(c0.t[0].x, e.t[0].x, sizeof e.t[0].x) &&
                     !memcmp(&c0.endb[0], &e.endb[0], sizeof e.endb[0]) && c0.endb[0].n == XB_BV_MAX && proj_ok(&c0));
        bad += check("  imported and packed again: the same bytes", proj_pack(&st2, &c0) && !memcmp(&st, &st2, sizeof st));
        bad += check("  nx on the wire is NX, End B starts with AMOUNT + 1", st.raw[at] == NX && st.raw[ins] == 41u);
        bad += check("End B of the part (the bitmap, then a byte a value) sits right after the AMOUNT + 1 byte", !memcmp(st.raw + ins + 1u, e.endb[0].bm, XB_BM) &&
                     !memcmp(st.raw + ins + 1u + XB_BM, e.endb[0].v, XB_BV_MAX));
        base_project(&e);
        ok = proj_pack(&st, &e) && proj_import(&c0, &st, sizeof st);
        for (j = 0; j < NX; j++) ok &= c0.t[0].x[j] == e.t[0].x[j];
        bad += check("  no slot set, no End B: round trips (the base project's slots), AMOUNT + 1 byte 0", ok && !c0.endb[0].amt && st.raw[ins] == 0u);
        /* a newer firmware's longer list: the extra bytes are ignored, everything after them is read from where it moved to */
        st2 = st;
        memmove(st2.raw + ins + 4u, st2.raw + ins, PROJ_NAME_OFF - ins - 4u);
        st2.raw[at] = NX + 4u;
        memset(st2.raw + ins, 0x6B, 4);
        rehash(&st2);
        bad += check("a longer slot list (nx = NX + 4, a newer firmware): loads, the extra bytes ignored, the rest as it was",
                     proj_import(&c, &st2, sizeof st2) && !memcmp(&c, &c0, sizeof c));
        /* an older, shorter list: the slots it does not hold are their defaults */
        st2 = st;
        memmove(st2.raw + at + 1u + 10u, st2.raw + ins, PROJ_NAME_OFF - ins);
        st2.raw[at] = 10u;
        for (j = 0; j < NX; j++) st2.raw[at + 1u + j] = (uint8_t)(j < 10u ? 64 + 20 + j : 0xEE);   /* (bytes past nx are the next fields now: overwritten below) */
        memcpy(st2.raw + at + 1u + 10u, st.raw + ins, PROJ_NAME_OFF - ins);
        memset(st2.raw + PROJ_NAME_OFF - (NX - 10u), 0, NX - 10u);
        rehash(&st2);
        ok = proj_import(&c, &st2, sizeof st2);
        for (j = 0; j < NX; j++) ok &= c.t[0].x[j] == (j < 10u ? (int16_t)(20 + j) : (int16_t)xb_def(j) - 64);
        bad += check("a shorter slot list (nx = 10, an older firmware): loads, the others are their defaults", ok);
        st2 = st_e; st2.raw[ins] = 102; rehash(&st2);
        bad += check("an End B AMOUNT + 1 above 101 (hash right): refused", !proj_import(&c, &st2, sizeof st2));
        st2 = st_e; st2.raw[ins + 1u + 127u / 8u] |= 0x80u; rehash(&st2);
        bad += check("wide id 127 in End B's bitmap (hash right): refused", !proj_import(&c, &st2, sizeof st2));
        st2 = st_e; st2.raw[ins + 1u + XB_BM] = 192; rehash(&st2);
        bad += check("an End B value byte above 191 (hash right): refused", !proj_import(&c, &st2, sizeof st2));
        st2 = st_e; st2.raw[at + 1u + 5u] = 192; rehash(&st2);
        bad += check("a slot value byte above 191 (hash right): refused", !proj_import(&c, &st2, sizeof st2));
        e.endb[0].amt = 102;
        bad += check("an End B AMOUNT + 1 above 101 cannot be packed", !proj_pack(&st2, &e));
        e.endb[0].amt = 41; e.endb[0].n = XB_BV_MAX + 1u;
        bad += check("an End B with more values than it can hold cannot be packed", !proj_pack(&st2, &e));
        xb_endb_clear(&e.endb[0]); e.endb[0].amt = 41; e.endb[0].bm[127 / 8] |= 0x80u; e.endb[0].n = 1; e.endb[0].v[0] = 70;
        bad += check("an End B with wide id 127 cannot be packed", !proj_pack(&st2, &e));
        xb_endb_clear(&e.endb[0]); e.t[0].x[2] = 128;
        bad += check("a slot value outside -64..127 cannot be packed", !proj_pack(&st2, &e));
    }

    /* every old format is refused (with a valid hash) and changes nothing */
    base_project(&a);
    a.res = 0;
    a.sum = proj_sum(&a);
    memset(&c, 0x5A, sizeof c);
    d = c;
    ok = proj_pack(&st, &a);
    st2 = st; st2.raw[67] = 0; rehash(&st2);
    bad += check("OLD: a FUN11 of 0.2.13 and before (revision 0, valid hash): refused", ok && !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 1; rehash(&st2);
    bad += check("  a FUN11 of 0.2.14 / 0.2.15 (revision 1: the PING switch, the old MODE values; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 2; rehash(&st2);
    bad += check("  a FUN11 of 0.2.16 .. 0.2.18 (revision 2: one level, P_TRIM's id was the legacy DUCK HOLD; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 3; rehash(&st2);
    bad += check("  a FUN11 of 0.2.19 .. 0.2.21 (revision 3: DUCK SRC 2..17 were the MIDI channels; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 4; rehash(&st2);
    bad += check("  a FUN11 of 0.2.22 .. 0.2.25 (revision 4: four parts, the song chain block, no extension slots; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 5; rehash(&st2);
    bad += check("  a FUN11 of revision 5 (valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 6; rehash(&st2);
    bad += check("  a FUN11 of revision 6 (job A's lists, no End B block; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 7; rehash(&st2);
    bad += check("  a FUN11 of revision 7 (the hand-set B edit list and the 7-byte block; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[67] = 9; rehash(&st2);
    bad += check("  a revision above this firmware's: refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[63] = 2; rehash(&st2);
    bad += check("  `parts` 2 (a two-part project; valid hash): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[66] = (uint8_t)(P_COUNT - 5u); rehash(&st2);
    bad += check("  a FUN11 of fewer parameters (122, 119, 113, 111 were mapped by count): refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[66] = (uint8_t)(P_COUNT + 1u); rehash(&st2);
    bad += check("  .. of more: refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[63] = 0; rehash(&st2);
    bad += check("  `parts` 0: refused", !proj_import(&c, &st2, sizeof st2));
    st2 = st; st2.raw[64] = 0; rehash(&st2);
    bad += check("  `phys` 0: refused", !proj_import(&c, &st2, sizeof st2));
    {
        memset(&slot, 0xA5, sizeof slot);
        bad += check("a slot of garbage is no project", !proj_import(&c, &slot, sizeof slot));
        memset(&slot, 0, sizeof slot);
        bad += check("a slot of zeros is no project", !proj_import(&c, &slot, sizeof slot));
    }
    bad += check("refused imports change nothing in the project they were given", !memcmp(&c, &d, sizeof c));
    bad += check("the in-RAM struct form is no stored project", !proj_import(&c, &a, (int)sizeof a));

    printf("%s\n", bad ? "PROJECT FORMAT TEST FAILED" : "project format test passed");
    return bad != 0;
}
