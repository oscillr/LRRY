/* SPDX-License-Identifier: GPL-3.0-only */
/* Before / after sound check (2026-11-18, today's cleanup): the same random parameter sets rendered by two builds of the
 * firmware must give the same samples. tests/equiv_check.sh builds this file twice: against today's firmware, and against a saved
 * copy of the firmware from before the change (with its own tests/hostsim.c), then compares the two lists of hashes.
 *   equiv_render ranges          prints "id min max" for every parameter (the script keeps the ids both builds agree on)
 *   equiv_render render FILE N   rolls N sets over the ids in FILE (sound, values, End B, fader), plays keys, prints one hash a set
 * OLD_TREE: the firmware before the change (the part is trk[0], mph[0]); without it: today's (trk, mph). */
#define main hostsim_main
#include "hostsim.c"
#undef main
#ifdef OLD_TREE
#define EQ_TRK (&trk[0])
#define EQ_MPH (&mph[0])
#else
#define EQ_TRK (&trk)
#define EQ_MPH (&mph)
#endif

static uint32_t eq_s = 1u;
static uint32_t eq_next(void) { eq_s ^= eq_s << 13; eq_s ^= eq_s >> 17; eq_s ^= eq_s << 5; return eq_s; }
static int32_t eq_range(int32_t lo, int32_t hi) { return hi > lo ? lo + (int32_t)((eq_next() >> 7) % (uint32_t)(hi - lo + 1)) : lo; }

static int eq_id[EXT_P_LEN], eq_lo[EXT_P_LEN], eq_hi[EXT_P_LEN], eq_n;

int main(int argc, char **argv)
{
    uint32_t id, set, nsets, f;
    if (argc >= 2 && !strcmp(argv[1], "ranges")) {
        for (id = 0; id < EXT_P_LEN; id++) {
            const param_desc_t *d = param_desc_of(id);
            if (id == P_COUNT || (id > P_COUNT && id < XW_BASE))
                continue;
            printf("%u %d %d\n", id, d->min, d->max);
        }
        return 0;
    }
    if (argc < 4 || strcmp(argv[1], "render"))
        return 2;
    {
        FILE *fi = fopen(argv[2], "r");
        int a, b, c;
        if (!fi)
            return 2;
        while (eq_n < EXT_P_LEN && fscanf(fi, "%d %d %d", &a, &b, &c) == 3) {
            if (a == P_MUTE || a == P_LEVEL || a == P_AHOLD || c <= b)
                continue;
            eq_id[eq_n] = a, eq_lo[eq_n] = b, eq_hi[eq_n] = c, eq_n++;
        }
        fclose(fi);
    }
    nsets = (uint32_t)atoi(argv[3]);
    for (set = 0; set < nsets; set++) {
        track_t *t = EQ_TRK;
        uint64_t h = 1469598103934665603ull;
        int k;
        eq_s = 0x9E3779B9u ^ (set * 2654435761u) ^ 1u;
        host_tracks_init();
        host_ds_load(t, (uint32_t)eq_range(0, 127));
        for (k = 0; k < eq_n; k++)
            t->p[eq_id[k]] = (int16_t)eq_range(eq_lo[k], eq_hi[k]);
        t->p[P_AHOLD] = 0;
        t->p[P_AMODE] = 0;
#ifndef OLD_TREE
        if (getenv("EQ_BGUARD_OFF"))                     /* (2026-12-02) BASS GUARD OFF must be the stages before it, bit for bit: equiv_check against the tree before it with this set */
            t->p[P_BGUARD] = 0;
        else if (getenv("EQ_BGUARD_ON"))                 /* (and with it ON the sets that have a LADDER, a negative COMB or FOLD differ: the check can see it) */
            t->p[P_BGUARD] = 1;
#endif
        
        EQ_MPH->n[0] = 1;
#ifdef OLD_TREE
        morph_rebase_part(0);
#else
        morph_rebase_part();
#endif
        {
            uint32_t amt = (uint32_t)eq_range(0, 100), cfg = (uint32_t)eq_range(0, 31), seed = (uint32_t)eq_range(0, 65535);
            morph_set_amount(amt);
#ifdef OLD_TREE
            morph_roll_cfg(0, 1u, seed, amt, cfg);
#else
            morph_roll_cfg(1u, seed, amt, cfg);
#endif
            morph_set_fader((uint32_t)eq_range(0, 127));
        }
        for (f = 0; f < FS * 3u; f += CTL) {                /* 3 s: a chord 0.1 .. 1.2 s, single notes after, then the release */
            int32_t o[2 * CTL];
            uint32_t i, n = 0, fp = f % FS;
            if (f > FS / 10 && f < FS * 12 / 10)
                n = (1u << 7) | (1u << 11) | (1u << 14) | (eq_s & 1u ? 1u << 18 : 0u);
            else if (f >= FS * 12 / 10 && f < FS * 2u && fp % (FS / 4u) < FS / 8u)
                n = 1u << (7u + (f / (FS / 4u)) % 12u);
            fm1_in.notes = n;
            if (f == FS)                                    /* the fader moved while notes sound */
                morph_set_fader((uint32_t)eq_range(0, 127));
            mix_block(o, CTL);
            for (i = 0; i < 2u * CTL; i++)
                h = (h ^ (uint32_t)o[i]) * 1099511628211ull;
        }
        fm1_in.notes = 0;
        printf("SET %u %016llx\n", set, (unsigned long long)h);
    }
    return 0;
}
