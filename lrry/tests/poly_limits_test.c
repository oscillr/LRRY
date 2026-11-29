/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 1.1 item 90 (HANDOFF_V2): the NOTES limits and the AVAILABLE VOICES counter, one core and two cores (host_tests.sh polylimits). One part.
 *   TABLE   L/RRY's first sound, cleaned: no matrix, SUB or TWIN; POLY, KEY SENSE on (+57, the device builds): MULTI off, MULTI 12 dB, MULTI 12 dB + TWIN LP; the notes the part may
 *           play on one core and on two cores
 *   STATES  (item 116) the table is printed twice: A = the erased unit's way (sends on, KEY SENSE on), B = SENDS OFF and KEY SENSE off
 *   CHECKS  (a) erased unit, POLY: one core >= 2, two cores >= 5 (item 116: were 3 and 6), and two cores >= one core everywhere in the table
 *           (b) the counter (item 117/125): with two-core numbers in force one key down shows the part's number less one, not 0; with the jobs paused (bd_one_now) the one-core number
 *           (c) 8 keys sound at once with the two-core number
 *           : the two-core number is the most notes with the globals, the part's stages and its voices within BUDGET_LIMIT (88 %): no hand-over charged
 *           (item 137) the same with BUDGET_MARGIN 1.00 and BUDGET_LIMIT 81 % (true model load + 6 points of measured peak fits core 0 and core 1); item 142: 84 %, the runner's wait limit at true cost */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#define _FORTIFY_SOURCE 0
#define HOST_IRQ_HOOK 1
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "memfast.h"
void *memset(void *d, int c, size_t n) { return mf_memset(d, c, (unsigned)n); }
void *memcpy(void *d, const void *s, size_t n) { return mf_memcpy(d, s, (unsigned)n); }
static void fm1_irq_off(void);
static void fm1_irq_on(void);
#include "ui_test.c"
static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { const uint8_t *s = src; uint32_t i; for (i = 0; i < n; i++) nor[off + i] &= s[i]; return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}
static int fails;
static void chk(const char *w, int ok) { printf("polylimits: %-4s %s\n", ok ? "ok" : "FAIL", w); fails += !ok; }
static void boot(void) { memset(nor, 0xFF, sizeof nor); ui_power_on(); flash_ok = 1; frame(); }
enum { V_OFF, V_M12, V_TW, V_N };
static void clean(track_t *t, int va)
{
    uint32_t i;
    for (i = 0; i < NMSLOT; i++)
        t->p[MSLOT_ID(i)] = t->p[MSLOT_ID(i) + 1] = t->p[MSLOT_ID(i) + 2] = 0;
    t->p[P_TWTYPE] = TT_OFF, t->p[P_DRV2] = 0;
    for (i = 0; i < NX; i++)
        if (i != X_LINK && i != X_LFO1LVL && i != X_LFO2LVL)
            XV(t, i) = 0;
    t->p[P_KTRK] = 0, t->p[P_LD_FLT] = t->p[P_E2FLT] = t->p[P_ED_FLT] = t->p[P_L2FLT] = 0;
    t->p[P_VOICE] = V_POLY, t->p[P_AMODE] = 0;
    t->p[P_FREEA] = va == V_OFF ? UF_STEPS : 50, t->p[P_FREEC] = 0, t->p[P_FREED] = 1;
    if (va == V_TW)
        t->p[P_TWTYPE] = TT_LP, t->p[P_CUT2] = 10;
}
static uint32_t ks_on = 1;                          /* KEY SENSE counted (+57 host instructions a sample, as the device builds do): state A; state B has it off */
static void numbers(uint32_t *one, uint32_t *two)   /* the part numbers by both rules */
{
    bd_t b;
    bd_build(&b);
    b.fx += ks_on ? 57u : 0u;
#ifdef OLD
    budget_solve(&b, one);
    two[0] = two[1] = 0;
#else
    budget_solve2(&b, one, 0);
    budget_solve2(&b, two, 1);
#endif
}
static uint32_t held(const track_t *t) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate && t->v[i].stage != 4u; return n; }
static uint32_t sounding(const track_t *t) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].stage != 4u; return n; }
int main(void)
{
    static const char *const VN[V_N] = {"MULTI off", "MULTI 12 dB", "MULTI + TWIN LP"};
    uint32_t va, one[2], two[2], okt = 1, st;
    int32_t o[2 * CTL];
    printf("polylimits: notes of the part (L/RRY's voice, its first sound cleaned), KEY SENSE on: one core / two cores\n");
    for (st = 0; st < 2u; st++) {   /* state A: the erased unit's way (sends on, KEY SENSE / velocity on); state B: effects (SENDS) and KEY SENSE off (item 116) */
        ks_on = st == 0;
        printf("polylimits: --- state %s\n", st == 0 ? "A (sends on, key sense on)" : "B (SENDS OFF, key sense off)");
        printf("polylimits: %-8s %18s %18s %18s\n", "voice", VN[0], VN[1], VN[2]);
        printf("polylimits: %-8s", "L/RRY");
        for (va = 0; va < V_N; va++) {
            boot();
            apply_preset_to(&trk, 0);
            clean(&trk, (int)va);
            mph.nid = 0;
            frame();
            mods_off = st ? MODS_SENDS : 0;   /* (after the frame: it puts the module state back) */
            numbers(one, two);
            if (two[0])
                printf("   %8u / %-6u", one[0], two[0]);
            else
                printf("   %8u / %-6s", one[0], "-");
            okt &= !two[0] || two[0] >= one[0];
        }
        printf("\n");
    }
    mods_off = 0;
    ks_on = 1;
    chk("two cores give the voice at least the one-core number", okt);
    /* (a) the erased unit, POLY, the first sound cleaned (MULTI off) */
    boot();
    apply_preset_to(&trk, 0);
    clean(&trk, V_OFF);
    mph.nid = 0;
    frame();
    numbers(one, two);
    printf("polylimits: erased unit, the first sound cleaned, POLY, KEY SENSE on: one core %u, two cores %u\n", one[0], two[0]);
    chk("(a) erased unit: one core at least 2 notes", one[0] >= 2u);
    chk("(a) .. two cores at least 5 notes and at least the one-core number", two[0] >= 5u && two[0] >= one[0]);
    /* (b) the counter, (c) the voices: the two-core numbers in force as budget_poll leaves them on the unit */
    budget_poll();
    bnotes1 = (uint8_t)one[0], bnotes = (uint8_t)two[0];
    bd_one_now = 0;
    {
        uint8_t n[2];
        uint32_t c, i;
        fm1_in.notes |= 1u << 12; host_notes |= 1u << 12;  /* one key down, through the key path */
        for (i = 0; i < 6; i++) { mix_block(o, CTL); frame(); bnotes1 = (uint8_t)one[0], bnotes = (uint8_t)two[0]; }
        c = head_notes(n);
        printf("polylimits: counter, two cores, one key down: %u capsules, %u (number %u, keys held %u)\n", c, n[0], two[0], held(&trk));
        chk("(b) counter with one key down on two cores = the part's number less its one key (not 0)", c == 1u && held(&trk) == 1u && n[0] == two[0] - 1u);
        bd_one_now = 1;
        c = head_notes(n);
        printf("polylimits: counter, jobs paused (one core), one key down: %u\n", n[0]);
        chk("(b) .. with the jobs paused the counter follows the one-core number at once", c == 1u && n[0] == one[0] - 1u);
        bd_one_now = 0;
        for (i = 1; i < 8u; i++) {
            fm1_in.notes |= 1u << (12 + i); host_notes |= 1u << (12 + i);
            for (c = 0; c < 3; c++) { mix_block(o, CTL); frame(); }
            bnotes1 = (uint8_t)one[0], bnotes = (uint8_t)two[0];
        }
        printf("polylimits: 8 keys with the two-core number: %u sound\n", sounding(&trk));
        chk("(c) 8 keys: the part sounds all of them, or its whole two-core number if that is lower", sounding(&trk) == (two[0] < 8u ? two[0] : 8u));
        bd_one_now = 1;
        voice_trim(&trk);   /* (the one-core build has no voice_trim_now; voice_trim fades the same voices: twocore_sim.c checks the instant one) */
        for (i = 0; i < 4; i++) mix_block(o, CTL);
        printf("polylimits: the jobs pause: %u left after the one-block fade\n", sounding(&trk));
        chk("(c) .. the jobs pause: the notes above the one-core number fade at once", sounding(&trk) <= one[0]);
        bd_one_now = 0;
    }
    printf("polylimits: %s\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
