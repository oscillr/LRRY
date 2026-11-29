/* SPDX-License-Identifier: GPL-3.0-only */
/* Cloud job B (the values): small helpers of tests/xvalues_test.c (a hash step, a generator, the five ids the TWIN FILTER took over). The two reference scenarios whose
 * hashes were made on cloud/base3 are gone: no number made by another firmware is compared with any more. Needs hostsim.c included first. */
static uint64_t xv_fnv(uint64_t h, uint32_t x)
{
    h ^= x;
    return h * 0x100000001B3ull;
}
static uint32_t xv_lcg(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return *s >> 8;
}
static int xv_five(uint32_t id) { return id == 25u || id == 26u || id == 43u || id == 101u || id == 106u; }
