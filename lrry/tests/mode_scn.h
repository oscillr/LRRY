/* SPDX-License-Identifier: GPL-3.0-only */
/* A busy STEREO render on the DSP of hostsim.c (returns a hash of its samples, to compare two renders of today's code with each other; no number is stored).
 * The one part: L/RRY sound 1 with SPREAD 100 (POLY), a PAN, the matrix's LFO -> PAN, every send up; HALL, the delay with
 * feedback. A chord, released, the tails. Must run
 * from the process's own power-on state (the first render of the process) */
static uint64_t mode_stereo_scenario(void)
{
    static const uint8_t C1[4] = {48, 55, 60, 64};
    static int32_t o[2 * CTL];
    uint64_t h = 0xCBF29CE484222325ull;
    uint32_t i, b, nb = 3u * FS / CTL;
    host_tracks_init();
    host_ds_load(&trk, 1);
    song.g[G_RTYPE] = 2;                          /* HALL (stereo) */
    song.g[G_RLOCUT] = 0;                         /* (the reverb low cut is tests/locut_test.c) */
    song.g[G_DFDBK] = 90;
    song.g[G_DMIX] = 110;
    song.g[G_CDEPTH] = 100;
    trk.p[P_VOICE] = V_POLY;
    trk.p[P_SPRD] = 100;
    trk.p[P_PAN] = -30;
    trk.p[P_LTRIG] = 0;                        
    trk.p[P_M1SRC] = MS_LFO;
    trk.p[P_M1DST] = MD_PAN;
    trk.p[P_M1AMT] = 50;
    trk.p[P_TRIM] = 120;
    trk.p[P_CHOR] = 100;
    trk.p[P_DLY] = 90;
    trk.p[P_REV] = 110;
    trk.p[P_SUS] = 110;
    trk.p[P_REL] = 70;
    for (b = 0; b < nb; b++) {
        if (b == 10u) {
            for (i = 0; i < 4u; i++)
                trk_note_on(&trk, C1[i], 120);
        }
        if (b == nb / 2u) {
            for (i = 0; i < 4u; i++)
                trk_note_off(&trk, C1[i]);
        }
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            h ^= (uint32_t)o[i];
            h *= 0x100000001B3ull;
        }
    }
    return h;
}
