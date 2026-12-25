/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 L/RRY contributors */
enum { ED_BYPASS = 89 };
static int ed_byp_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd != ED_BYPASS)
        return 0;
    if (n == 1u && a[0] == 0u) {
        ed_b(0);
        ed_b(byp_m);
        ed_b(byp_m >> 7);
        ed_b(0);
        ed_b(0);
        ed_b(byp_sh);
        return 1;
    }
    if (n == 4u && a[0] == 1u && a[1] == 0u) {
        byp_m = (uint16_t)((a[2] | (uint32_t)a[3] << 7) & BY_ALL);
        ui.force = 1;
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
