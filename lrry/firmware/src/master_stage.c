/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#define LIM_T 18000
static int32_t lim_env = LIM_T;
#define LV4(g) (((g) + 2) >> 2)
#define MASTER_FULL 4096
#define MASTER_USB_REF 2048
#ifdef HOST_MIX_FOLLOWS_MASTER
int host_mix_follows_master = 1;
#define MIX_MG() (host_mix_follows_master ? (int32_t)song.master_q12 : (int32_t)MASTER_USB_REF)
#else
#define MIX_MG() ((int32_t)MASTER_USB_REF)
#endif
#define MASTER_TOP 2048u
static inline uint32_t master_of_pot(uint32_t k10)
{
    uint32_t g = (k10 * k10) >> 8;
    g = (g + (g >> 6)) >> 1;
    return g > MASTER_TOP ? MASTER_TOP : g;
}
static inline uint32_t master_of_knob16(uint32_t k16)
{
    uint32_t g = (k16 * k16) >> 12;
    g = (g + (g >> 6)) >> 1;
    return g > MASTER_TOP * 16u ? MASTER_TOP * 16u : g;
}
static volatile uint32_t master_g16;
static int32_t dc_l, dc_r, dce_l, dce_r;

static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static inline void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, a;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > lim_env)
        lim_env += (a - lim_env) >> 2;
    else if (lim_env > LIM_T)
        lim_env -= ((lim_env - LIM_T) >> 12) + 1;
    if (lim_env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);
        *l = ((*l >> 4) * g) >> 11;
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = softclip(*l);
    *r = softclip(*r);
}

static int32_t lim_env_r = LIM_T;
static inline int32_t lim_one(int32_t x, int32_t *env)
{
    int32_t a = x < 0 ? -x : x;
    if (a > *env)
        *env += (a - *env) >> 2;
    else if (*env > LIM_T)
        *env -= ((*env - LIM_T) >> 12) + 1;
    if (*env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)*env);
        x = ((x >> 4) * g) >> 11;
    }
    return x;
}
