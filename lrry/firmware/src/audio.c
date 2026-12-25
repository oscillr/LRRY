/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define DAC_TICKS 544u
#define CPU_AVG (4096u / HALF_FRAMES)
#define OUT_SHIFT 7

static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));

#define DBG_MAGIC 0x44424731u
struct lrry_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage, page, home;
    uint32_t prev_stage, prev_page, prev_home, prev_rst, prev_frames;
    uint32_t erase_max_us, erase_last_us, prog_max_us, erases;
} lrry_dbg __attribute__((section(".noinit")));
static volatile uint32_t audio_halves, audio_max_us;
static volatile uint32_t t5_nested_ticks;
#if LRRY_BENCH
static volatile uint32_t t5_gap_max_us, t5_gaps_1ms, irqw_max_us[3];
static volatile uint32_t dac_zero_halves, dac_wakes, dac_wake_max, dac_zero_run;
static volatile uint32_t abuf_hits, abuf_hit_off, abuf_hit_val, abuf_hit_n;
static uint8_t abuf_was_zero[2];
#define IRQW_BEGIN() uint32_t irqw_t0 = fm1_ticks()
#define IRQW_END(k) do { uint32_t irqw_d = (fm1_ticks() - irqw_t0) / FM1_TICKS_PER_US; if (irqw_d > irqw_max_us[k]) irqw_max_us[k] = irqw_d; } while (0)
#else
#define IRQW_BEGIN() ((void)0)
#define IRQW_END(k) ((void)0)
#endif
static uint32_t audio_cpu_rem;

#ifdef LRRY_METER_EST
static uint32_t meter_est_us(void)
{
    uint32_t p, i, n = 0;
    {
for (i = 0; i < NVOICE; i++)
            n += trk.v[i].active != 0;
}
    return CPU_BUDGET_US * (16u + 10u * n) / 100u;
}
#endif

#ifndef MDAC_SHIFT
#define MDAC_SHIFT 9
#endif
static inline int32_t mdac_sat(int32_t v)
{
    int32_t s = v >> 31;
    return (v >> (15 + OUT_SHIFT)) != s ? s ^ ((1 << (15 + OUT_SHIFT)) - 1) : v;
}
static int32_t mdac_g = -1;
static inline int32_t mdac_apply(int32_t v, int32_t k, uint32_t s)
{
    return mdac_sat((v * k) >> (23u - s - OUT_SHIFT));
}
static __attribute__((noinline)) void master_dac(int32_t *out, uint32_t n)
{
    uint32_t i, s, q = song.master_q12, p = master_g16;
    int32_t t = (int32_t)((p >> 4) == q ? p << 8 : q << 12), g = mdac_g < 0 ? t : mdac_g;
    for (i = 0; i < n && g != t; i++) {
        int32_t d = t - g, k;
        g += d > 0 ? (d + ((1 << MDAC_SHIFT) - 1)) >> MDAC_SHIFT : d >> MDAC_SHIFT;
        s = g < (1 << 21) ? 6u : 9u;
        k = g >> s;
        out[2u * i] = mdac_apply(out[2u * i], k, s);
        out[2u * i + 1u] = mdac_apply(out[2u * i + 1u], k, s);
    }
    s = g < (1 << 21) ? 6u : 9u;
    for (; i < n; i++) {
        out[2u * i] = mdac_apply(out[2u * i], g >> s, s);
        out[2u * i + 1u] = mdac_apply(out[2u * i + 1u], g >> s, s);
    }
    mdac_g = g;
}

#if LRRY_UAC
static void uac_tap_ducked(const int32_t *out, uint32_t n);
#endif
static void audio_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    mix_block(out, n);
#if LRRY_UAC
    uac_tap_ducked(out, n);
#endif
    STG(18);
    master_dac(out, n);
    STG(19);
    if (!scope_mix)
        for (i = 1; i < n; i += 2u) {
            uint32_t sw = scope_w++ & (SCOPE_N - 1u);
            scope_buf[sw] = (int16_t)(out[2u * i] >> OUT_SHIFT);
            scope_buf_r[sw] = (int16_t)(out[2u * i + 1u] >> OUT_SHIFT);
        }
    click_render(out, n, OUT_SHIFT);
    STG(20);
#if LRRY_PIPELINE
    {
        uint32_t tot = TC_TICKS() - lrry_m_t0, k = 0, i;
        for (i = 0; i < NVOICE; i++)
            k += trk.v[i].active;
        if (LRRY_MCOST && k && tot > lrry_m_col + lrry_m_own) {
            LRRY_EMA(lrry_m_fix, tot - lrry_m_col - lrry_m_own, 3);
            lrry_m_fixk = k;
        }
    }
#endif
}

#define DUCK_STEP (32768u / HALF_FRAMES)
static volatile uint8_t duck_on;
static volatile uint8_t duck_zero;
static uint32_t duck_g = 32768u;
static __attribute__((noinline)) void duck_half(int32_t *o)
{
    uint32_t i, g0 = duck_g;
    for (i = 0; i < 2u * HALF_FRAMES; i += 2u) {
        if (duck_on)
            duck_g = duck_g > DUCK_STEP ? duck_g - DUCK_STEP : 0u;
        else
            duck_g = duck_g + DUCK_STEP < 32768u ? duck_g + DUCK_STEP : 32768u;
        o[i] = (int32_t)((int64_t)o[i] * duck_g >> 15);
        o[i + 1u] = (int32_t)((int64_t)o[i + 1u] * duck_g >> 15);
    }
    if (!duck_on)
        duck_zero = 0;
    else if (!g0 && duck_zero < 2u)
        duck_zero++;
}
#if LRRY_UAC
static volatile uint32_t uduck_g = 32768u;
static volatile uint8_t uduck_slow;
#define UDUCK_SLOW_STEP (1638400u / FS)
static void uac_tap_ducked(const int32_t *out, uint32_t n)
{
    int32_t tmp[2u * CTL];
    uint32_t i, g = uduck_g, st = uduck_slow ? UDUCK_SLOW_STEP : DUCK_STEP;
    if (!duck_on && g >= 32768u) {
        uduck_slow = 0;
        uac_tap(out, n);
        return;
    }
    for (i = 0; i < n; i++) {
        if (duck_on)
            g = g > st ? g - st : 0u;
        else
            g = g + st < 32768u ? g + st : 32768u;
        tmp[2u * i] = (int32_t)((int64_t)out[2u * i] * g >> 15);
        tmp[2u * i + 1u] = (int32_t)((int64_t)out[2u * i + 1u] * g >> 15);
    }
    uduck_g = g;
    uac_tap(tmp, n);
}
#endif
#ifndef AUDIO_DUCK_IDLE
#define AUDIO_DUCK_IDLE() ((void)0)
#endif
#define DUCK_WAIT_TICKS (20000u * FM1_TICKS_PER_US)
static void audio_duck(void)
{
    uint32_t t0 = fm1_ticks();
    duck_on = 1;
    while (duck_zero < 2u && audio_halves && fm1_ticks() - t0 < DUCK_WAIT_TICKS)
        AUDIO_DUCK_IDLE();
}
#if LRRY_UAC
#define DUCK_WAIT_SLOW_TICKS (60000u * FM1_TICKS_PER_US)
static __attribute__((unused)) void audio_duck_slow(void)
{
    uint32_t t0 = fm1_ticks();
    uduck_slow = 1;
    duck_on = 1;
    while ((duck_zero < 2u || uduck_g) && audio_halves && fm1_ticks() - t0 < DUCK_WAIT_SLOW_TICKS)
        AUDIO_DUCK_IDLE();
}
#else
#define audio_duck_slow() audio_duck()
#endif
static void audio_unduck(void) { duck_on = 0; }

#define SHED_LONG_N 3u
#define SHED_OVER_PCT 92u
#define SHED_HELD 1u
#define SHED_FAST 2u
#define SHED_FAST_N 2u
static volatile uint8_t shed_req;
static uint32_t shed_lag;
static uint32_t shed_seen;
#define SHED_FULL_TICKS ((HALF_FRAMES * 1000000u / FS) * FM1_TICKS_PER_US)
#define SHED_LAG_TICKS (SHED_FULL_TICKS / 4u)
#define SHED_HELD_LAG_TICKS (SHED_FULL_TICKS / 2u)
static uint8_t shed_long;
static uint32_t shed_count;
#if LRRY_NOLIMIT
static uint32_t shed_would;
#endif

#if LRRY_BENCH
static uint32_t shp_h0, shp_n, shp_ev[8][5], shp_us[2];
#define SHP_NOTE(held) do { if (shp_n < 8u) { uint32_t a_ = 0, j_; for (j_ = 0; j_ < NVOICE; j_++) a_ += trk.v[j_].active; \
        shp_ev[shp_n][0] = audio_halves - shp_h0; shp_ev[shp_n][1] = (held); shp_ev[shp_n][2] = a_; shp_ev[shp_n][3] = shp_us[1]; shp_ev[shp_n][4] = shp_us[0]; } shp_n++; } while (0)
#else
#define SHP_NOTE(held) ((void)0)
#endif
static uint32_t shed_over(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].active && trk.v[i].stage != 4u;
    if (!bnotes || n < 2u)
        return 0;
    return n > trk_nvoice(&trk) || n > budget_notes_fresh();
}
#define MORPH_ROOM_PCT 95u
#ifdef FM1_IRQ_TARGET
static void morph_room(const int16_t *q)
{
    uint32_t t0 = fm1_ticks(), h, i, n;
    if (LRRY_NOLIMIT || !bnotes)
        return;
    for (;;) {
        for (i = 0, n = 0; i < NVOICE; i++)
            n += trk.v[i].active && trk.v[i].stage != 4u;
        if (n < 2u || budget_peak_at(q, n) < MORPH_ROOM_PCT * 100u)
            return;
        h = audio_halves;
        shed_req |= SHED_FAST | SHED_HELD;
        while (audio_halves - h < 2u)
            if (fm1_ticks() - t0 > 12000u * FM1_TICKS_PER_US)
                return;
    }
}
#endif
static __attribute__((noinline)) uint32_t shed_check(uint32_t all)
{
    uint32_t lag, held;
#if LRRY_BENCH
    shp_us[1] = shp_us[0];
    shp_us[0] = all / FM1_TICKS_PER_US;
#endif
    lag = shed_lag + all > SHED_FULL_TICKS ? shed_lag + all - SHED_FULL_TICKS : 0u;
    held = lag > SHED_HELD_LAG_TICKS && lag > shed_lag && (shed_seen == shed_count + vage || lag > SHED_FULL_TICKS * 5u / 8u);
    shed_long = all > SHED_FULL_TICKS ? (uint8_t)(shed_long + (shed_long < SHED_LONG_N)) : 0u;
    if (shed_seen == shed_count + vage)
        held |= shed_long >= SHED_LONG_N || (all > SHED_FULL_TICKS / 100u * SHED_OVER_PCT && shed_over());
    shed_seen = shed_count + vage;
    shed_lag = lag;
#if LRRY_NOLIMIT
    shed_would += held;
#else
    if (lag > SHED_LAG_TICKS || held)
        shed_req |= held ? SHED_FAST | SHED_HELD : SHED_FAST;
#endif
    ovl_step(lag > SHED_LAG_TICKS, song.cpu_q8);
    return (all - t5_nested_ticks) / FM1_TICKS_PER_US;
}

static uint32_t shed_released(uint32_t n)
{
    uint32_t i, k;
    for (k = 0; k < n; k++) {
        voice_t *best = 0;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk.v[i];
            if (v->active && !v->gate && v->stage != 4u && (!best || v->age < best->age))
                best = v;
        }
        if (!best)
            break;
        voice_kill(best);
        shed_count++;
    }
    return k;
}

static void shed_voice(void)
{
    uint32_t i;
    voice_t *best = 0;
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &trk.v[i];
        if (v->active && !v->gate && v->stage != 4u && (!best || v->env < best->env))
            best = v;
    }
    if (best) {
        SHP_NOTE(0u);
        voice_kill(best);
        shed_count++;
        return;
    }
    {
        const track_t *t = &trk;
        uint32_t mode = trk_vmode(t), low = mode == V_POLY ? lowest_held(t) : 0u;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk.v[i];
            if (v->active && v->gate && v->stage != 4u &&
                ((mode == V_POLY && i != low) || (mode != V_POLY && i > 0u))) {
                if (!best || v->age < best->age)
                    best = v;
            }
        }
    }
    if (best) {
        SHP_NOTE(1u);
        voice_kill(best);
        shed_count++;
    }
}

void fm1_alnk0_irq(void)
{
    uint8_t p;
    uint32_t t0;
    lrry_dbg.in_audio = 1;
    p = fm1_audio_pending();
#if LRRY_BENCH
    if (bench_tl_on && (p & FM1_AUDIO_HALF))
        bench_half();
#endif
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us, late;
        int32_t *o = &abuf[half * HALF_WORDS];
        fm1_audio_ack_half();
#if LRRY_BENCH
        if (abuf_was_zero[half]) {
            uint32_t i, n = 0, first = 0xFFFFFFFFu;
            for (i = 0; i < HALF_WORDS; i++)
                if (o[i]) {
                    if (first == 0xFFFFFFFFu)
                        first = i;
                    n++;
                }
            if (n) {
                abuf_hits++;
                abuf_hit_off = (half * HALF_WORDS + first) * 4u;
                abuf_hit_val = (uint32_t)o[first];
                abuf_hit_n = n;
            }
        }
#endif
        if (shed_req) {
            uint32_t r = shed_req;
            shed_req = 0;
            if (r & SHED_FAST) {
                const uint32_t deep = shed_lag > SHED_HELD_LAG_TICKS, want = deep ? 2u * SHED_FAST_N : SHED_FAST_N;
                if (shed_released(want) < (deep ? want : 1u) && (r & SHED_HELD))
                    shed_voice();
            }
        }
#if LRRY_UAC
        uac_render_start();
#endif
#if LRRY_TWOCORE
        tc_half_begin(t0);
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL) {
#ifdef FM1_INPUT_LAT
            kb_out_tick = t0 + (HALF_FRAMES + b) * DAC_TICKS;
#endif
            audio_block(o + 2u * b, CTL);
        }
        if (duck_on || duck_g < 32768u)
            duck_half(o);
#if LRRY_BENCH
        {
            uint32_t i, mx = 0;
            for (i = 0; i < 2u * HALF_FRAMES; i++) {
                uint32_t a = (uint32_t)(o[i] < 0 ? -o[i] : o[i]);
                if (a > mx)
                    mx = a;
            }
            abuf_was_zero[half] = (uint8_t)!mx;
            if (!mx) {
                dac_zero_halves++;
                if (dac_zero_run < 0xFFFFu)
                    dac_zero_run++;
            } else {
                if (dac_zero_run >= 8u) {
                    dac_wakes++;
                    if (mx > dac_wake_max)
                        dac_wake_max = mx;
                }
                dac_zero_run = 0;
            }
        }
#endif
        audio_halves++;
        us = shed_check(fm1_ticks() - t0);
#ifdef LRRY_METER_EST
        us = meter_est_us();
#endif
        if (us > audio_max_us)
            audio_max_us = us;
        cpu_sum += us;
        cpu_n++;
        if (us > cpu_pk)
            cpu_pk = us;
        {
            uint32_t load = song.cpu_q8 * (CPU_AVG - 1u) + (us * 256u) / (HALF_FRAMES * 1000000u / FS) + audio_cpu_rem;
            song.cpu_q8 = load / CPU_AVG;
            audio_cpu_rem = load % CPU_AVG;
        }
        late = fm1_audio_free_half() != half;
        cpu_miss += (us > CPU_BUDGET_US) | late;
        if (late)
            lrry_dbg.late++;
        lrry_dbg.halves++;
        lrry_dbg.last_us = us;
        if (us > lrry_dbg.max_us)
            lrry_dbg.max_us = us;
        lrry_dbg.cpu_q8 = song.cpu_q8;
    }
    lrry_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}
