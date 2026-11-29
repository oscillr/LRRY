/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY release build (LRRY_TEST_MODE off, the default): no SETTINGS > SYSTEM > TEST row and no TEST page; Built WITHOUT -DLRRY_TEST_MODE=1 (host_tests.sh "release"). The test-mode side is select_test / erase_test / ui_test (built with the switch on).
 *   build/host/release_test            (LRRY/host_tests.sh "release") */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#define LRRY_CDC 0                                  /* (the product: no serial console, no MENU > USB SERIAL; src/lrry.c's default for a build without LRRY_TEST_MODE / LRRY_BENCH) */
#include "ui_test.c"

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int bad;
static void ck(const char *what, int ok)
{
    printf("release: %-100s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

int main(void)
{
    uint32_t k, ok, test_rows = 0, sys_rows = 0, last_sys = 0;
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    flash_ok = 1;
    frame();
    ck("the switch is off by default: no test mode", LRRY_TEST_MODE == 0);
    for (k = 0; k < MI_COUNT; k++) {
        test_rows += str_eq(MI_NAME[k], "TEST");
        if (MI_TAB[k] == MTAB_SYSTEM) {
            sys_rows++;
            last_sys = k;
        }
    }
    ck("SETTINGS has no TEST row and no USB SERIAL row (SYSTEM: COLOR .. RESTORE LAST, ABOUT, ERASE DATA last; BUTTON MAP has no row)", test_rows == 0u && sys_rows == 11u &&
       MI_TAB[MI_ABOUT] == MTAB_SYSTEM && MI_READONLY(MI_ABOUT) && !MI_READONLY(MI_RESTORE) && MI_TAB[MI_PANEL] != MTAB_SYSTEM &&
       str_eq(MI_NAME[MI_PANEL], "BUTTON MAP") && MI_ABOUT == MI_ERASE - 1u && last_sys == MI_ERASE);
    for (k = 0, ok = 1; k < MI_COUNT; k++)
        ok &= !str_eq(MI_NAME[k], "USB SERIAL");
    ck("memory trim 1: the product has no serial console: LRRY_CDC 0, no USB SERIAL row (the editor's list: tests/menu_product_test.c)", ok && LRRY_CDC == 0);
    for (k = 0, ok = 1; k < MTAB_COUNT; k++)            /* (every section fits one page, SYSTEM's 11 rows take two) */
        ok &= mtab_pages(k) == (k == MTAB_SYSTEM ? 2u : 1u);
    {
        uint32_t u;
        ok &= menu_place(MI_ERASE, &u) == 1u && u == 3u;   /* (ERASE DATA: the second SYSTEM page's last unit) */
    }
    ck("SETTINGS: every section one page, SYSTEM two with ERASE DATA the last row", ok);
    for (k = 0, ok = 1; k < NPAGES; k++)
        ok &= !str_eq(PAGES[k].title, "TEST");
    ck("no page is called TEST (the GLO round is untouched)", ok);
    printf(bad ? "release: FAILED (%d)\n" : "release: all ok\n", bad);
    return bad ? 1 : 0;
}
