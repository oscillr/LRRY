/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LRRY_MAC_H
#define LRRY_MAC_H
#include <stdint.h>

#define LRRY_FS 8388608
#define LRRY_COEF_Q 28

#if defined(__PI32V2__)
#include "../hal/fm1_cc.h"
static inline __attribute__((always_inline)) int32_t lrry_mulh(int32_t a, int32_t b)
{
    int32_t h = (int32_t)(((int64_t)a * (int64_t)b) >> 32);
    FM1_HIDE(h);
    return h;
}
#define LRRY_MULH(a, b) lrry_mulh((int32_t)(a), (int32_t)(b))
#else
#define LRRY_MULH(a, b) ((int32_t)(((int64_t)(int32_t)(a) * (int64_t)(int32_t)(b)) >> 32))
#endif
#define LRRY_RING_PRE 64
#define MUL_Q28(a, c) (LRRY_MULH((a), (c) * 4) * 4)
#define MAC2_Q28(a, c, b, d) ((LRRY_MULH((a), (c) * 4) + LRRY_MULH((b), (d) * 4)) * 4)
#define MUL_Q23(a, b) (LRRY_MULH((a) * LRRY_RING_PRE, (b)) * 8)
#define MUL_Q24(a, c) (LRRY_MULH((a) * 64, (c)) * 4)
#define MUL_Q15(a, c) (LRRY_MULH((a), (c) * 65536) * 2)

#define LRRY_TO_FW(x) ((x) >> 8)
#define LRRY_FROM_FW(x) ((x) * 256)

#define Q28C(x) ((int32_t)((x) * 268435456.0 + ((x) < 0 ? -0.5 : 0.5)))
#define Q24C(x) ((int32_t)((x) * 16777216.0 + ((x) < 0 ? -0.5 : 0.5)))
#define Q31C(x) ((int32_t)((x) >= 1.0 ? 2147483647.0 : (x) * 2147483648.0 + ((x) < 0 ? -0.5 : 0.5)))
#endif
