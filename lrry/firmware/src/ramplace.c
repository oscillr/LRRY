/* SPDX-License-Identifier: GPL-3.0-only */
extern uint32_t _rx_start[], _rx_end[], _rx_load[], _rz_start[], _rz_end[], _rz_load[];

#define RP_VAR __attribute__((section(".bss.ramplace")))
static uint8_t rp_boot_copies RP_VAR;
static uint8_t rp_state RP_VAR;
static uint32_t rp_about_t RP_VAR;

static void rp_copy1(uint32_t *d, uint32_t *e, const uint32_t *s)
{
    while (d < e)
        *d++ = *s++;
}

static uint32_t rp_same(const uint32_t *d, const uint32_t *e, const uint32_t *s)
{
    while (d < e)
        if (*d++ != *s++)
            return 0;
    return 1;
}

static void ramplace_copy(void)
{
    rp_copy1(_rx_start, _rx_end, _rx_load);
    rp_copy1(_rz_start, _rz_end, _rz_load);
}

static uint32_t ramplace_check(void)
{
    uint32_t bad = 0;
    if (!rp_same(_rx_start, _rx_end, _rx_load))
        bad |= 1u;
    if (!rp_same(_rz_start, _rz_end, _rz_load))
        bad |= 2u;
    return bad;
}

static void ramplace_boot(void)
{
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        rp_state = (uint8_t)ramplace_check();
        if (!rp_state)
            break;
        rp_boot_copies++;
        ramplace_copy();
    }
    if (rp_state) {
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
}

static uint32_t ramplace_bytes(void)
{
    return (uint32_t)((uintptr_t)_rx_end - (uintptr_t)_rx_start) + (uint32_t)((uintptr_t)_rz_end - (uintptr_t)_rz_start);
}
