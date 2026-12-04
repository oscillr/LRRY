/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 L/RRY contributors */
/* BYPASS for the editor (web/EDITOR_PROTOCOL.md "BYPASS"; INFO 5B 01 caps, bit 0 = command 89). Temporary switches for sound design, RAM only (core.h byp_m, byp_sh): no parameter id, not in DUMP,
  *              1, part, lo, hi   SET the part (part 0 only; part 1 is reserved and gets no reply; reserved bits 8, 9 and bits above 10 dropped; bit 6 DIRT A, bit 7 DIRT B since 2026-12-03): replies 1, part, lo, hi as held
 *              2, mask           SET the shared mask (bits above 3 dropped): replies 2, mask as held
 *              anything else     no reply */
enum { ED_BYPASS = 89 };
static int ed_byp_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd != ED_BYPASS)
        return 0;
    if (n == 1u && a[0] == 0u) {
        ed_b(0);
        ed_b(byp_m);                                    /* part 1 */
        ed_b(byp_m >> 7);
        ed_b(0);                                        /* reserved, always 0 (the reply keeps its shape) */
        ed_b(0);
        ed_b(byp_sh);
        return 1;
    }
    if (n == 4u && a[0] == 1u && a[1] == 0u) {
        byp_m = (uint16_t)((a[2] | (uint32_t)a[3] << 7) & BY_ALL);
        ui.force = 1;                                   /* (the pages draw BYPASS in place of the values) */
        ed_b(1); ed_b(0); ed_b(byp_m); ed_b(byp_m >> 7);
        return 1;
    }
    if (n == 2u && a[0] == 2u) {
        byp_sh = (uint8_t)(a[1] & BYS_ALL);
        ui.force = 1;
        ed_b(2); ed_b(byp_sh);
        return 1;
    }
    return 0;
}
