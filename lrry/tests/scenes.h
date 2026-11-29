/* SPDX-License-Identifier: GPL-3.0-only */
/* The TEST SCENES of the host tests, kept as records:
 * scene_put(k, NAME) stores the record in slot k (0..15) as a SAVED multi (multi.c's own store: flash or the host RAM store);
 * scene_load(k, NAME) does that and loads it as the MULTI page does, with the MODE, XFADE and SPLIT it holds applied (as the
 * CPU TEST multis always did, and as MODE RECALL ON does). A test loads a scene into the slot it used to load, so what it measures and
 * hashes is what it was. The files are read relative to lrry (host_tests.sh runs there). */
#include <stdio.h>
static uint32_t scene_rec(const char *name, uint8_t *rec, uint32_t max)
{
    char path[160];
    FILE *f;
    uint32_t n;
    snprintf(path, sizeof path, "tests/scenes/%s.bin", name);
    f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "scenes.h: %s missing (run from lrry)\n", path);
        exit(2);
    }
    n = (uint32_t)fread(rec, 1, max, f);
    fclose(f);
    return n;
}
static void scene_put(uint32_t k, const char *name)
{
    static uint8_t rec[2048];
    uint32_t n = scene_rec(name, rec, sizeof rec), cut, len;
    k %= MU_SLOTS;
    mu_obj_read(k / 2u);
    len = mu_put_rec(k & 1u, 1, 0, &cut, rec, n);
    if (mu_obj_write(k / 2u, len)) {
        fprintf(stderr, "scenes.h: %s not stored in M%02u\n", name, k + 1u);
        exit(2);
    }
    mu_note(k / 2u);
}
static void scene_load(uint32_t k, const char *name)
{
    uint8_t keep = ui_prefs2;
    scene_put(k, name);
    ui_prefs2 |= PREF_MODE_RECALL >> 16;
    project_load(k);
    ui_prefs2 = keep;
}
