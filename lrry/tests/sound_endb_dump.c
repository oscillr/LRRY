/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY (2026-11-27): each unit sound's MORPH End B as the unit holds it right after a load, in the bytes a saved patch stores (up_xb.h: AMOUNT + 1, the 24-byte bitmap of
 * wide ids, each value + 64). tools/import_owner_edits.py compares a patch read back from the unit (its End B as exact values) with the recipe (a sound whose End B is rolled
 * from its seed) through this: before, a recipe had no values to compare and every such patch read as "edited (End B only)".
 * One line per sound: <index> <byte> <byte> ... ; the load is the panel's (ui.c preset_go: the fader at A, End B the sound's own, the AMOUNT the sound's).
 * Built and run by tools/import_owner_edits.py (cc ... -o build/host/sound_endb_dump tests/sound_endb_dump.c -lm) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

int main(void)
{
    uint32_t i, k, tot;
    for (i = 0; i < DS_N; i++) {
        xb_endb_t eb;
        ui_power_on();
        frame();
        preset_pos(&tot);
        preset_go(i);
        frames(32);
        memset(&eb, 0, sizeof eb);
        morph_b_get(&eb);
        printf("%u %u", (unsigned)i, (unsigned)eb.amt);
        for (k = 0; k < XB_BM; k++)
            printf(" %u", (unsigned)eb.bm[k]);
        for (k = 0; k < eb.n; k++)
            printf(" %u", (unsigned)eb.v[k]);
        printf("\n");
    }
    return 0;
}
