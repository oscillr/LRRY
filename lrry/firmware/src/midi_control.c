/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI control contribution by ChanceTheMaker (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
typedef struct {
    int16_t bend;
    uint8_t wheel, pedal, targets;
    uint8_t owned;
    uint8_t ready, semis, cents;
    uint8_t rpn_msb, rpn_lsb;
    uint8_t bank_msb, bank_lsb;
} midi_channel_t;
static midi_channel_t midi_ch[16];
static uint8_t midi_sel_on[16][64];
static uint32_t midi_note_get(uint32_t ch, uint32_t note) { return (midi_sel_on[ch][note >> 1] >> ((note & 1u) << 2)) & 15u; }
static void midi_note_put(uint32_t ch, uint32_t note, uint32_t v)
{
    uint32_t sh = (note & 1u) << 2;
    midi_sel_on[ch][note >> 1] = (uint8_t)((midi_sel_on[ch][note >> 1] & ~(15u << sh)) | (v & 15u) << sh);
}
#define MIDI_OWNER(v) ((v) & 7u)
static uint16_t midi_owners;
#define MIDI_PEDAL_NOTE 8u

static midi_channel_t *midi_channel(uint32_t ch)
{
    midi_channel_t *c = &midi_ch[ch];
    if (!c->ready) {
        c->semis = 2;
        c->rpn_msb = c->rpn_lsb = 127;
        c->ready = 1;
    }
    return c;
}

static void midi_expression_1(track_t *t, const midi_channel_t *c)
{
    int32_t range = ((int32_t)c->semis * 100 + c->cents) * 256 / 100;
    midi_bend_target = (int32_t)c->bend * range / (c->bend < 0 ? 8192 : 8191);
}
static void midi_expression(track_t *t, const midi_channel_t *c)
{
    midi_expression_1(t, c);
}

static void midi_expression_channel(uint32_t ch)
{
    midi_expression(&trk, midi_channel(ch));
}

static int midi_note_held(const track_t *t, uint32_t note)
{
    uint32_t ch, id = 1u, own = id;
    for (ch = 0; ch < 16u; ch++)
        if (MIDI_OWNER(midi_note_get(ch, note)) == own && !mchord_of(ch, note, id))
            return 1;
    return mchord_held(id, note);
}

static int midi_local_held(const track_t *t, uint32_t note)
{
    uint32_t k, i;
    for (k = 0; k < 27u; k++) {
        if (kb_chn[k])
            for (i = 0; i < kb_chn[k]; i++)
                if (kb_chord[k][i] == note)
                    return 1;
    }
    return 0;
}

static void midi_release(uint32_t ch, uint32_t note)
{
    uint32_t id = MIDI_OWNER(midi_note_get(ch, note));
    midi_note_put(ch, note, 0);
    if (id) {
        midi_owners--;
        if (!--midi_ch[ch].owned)
            midi_ch[ch].targets &= (uint8_t)~(1u << (id - 1u));
    }
    if (id) {
        mchord_t *m = mchord_of(ch, note, id);
        uint8_t nn[CHORD_MAX];
        uint32_t n = 1, i;
        nn[0] = (uint8_t)note;
        if (m) {
            n = m->n;
            for (i = 0; i < n; i++)
                nn[i] = m->note[i];
            m->id = 0;
        }
        for (i = 0; i < n; i++)
            if (!midi_local_held(&trk, nn[i]))
                input_off(&trk, nn[i]);
    }
}

static void mchord_tone(mchord_t *m, uint32_t i)
{
    track_t *t = &trk;
    uint32_t x = m->note[i];
    if (!midi_note_held(t, x) && !midi_local_held(t, x))
        input_on(t, x, m->vel);
    m->n = (uint8_t)(i + 1u);
}

static uint32_t midi_trans(const track_t *t, uint32_t note)
{
    return (uint32_t)clamp((int32_t)note + t->p[P_TRANS], 0, 127);
}

static void midi_play(track_t *t, uint32_t ch, uint32_t note, uint32_t vel)
{
    uint8_t nn[CHORD_MAX];
    uint32_t n = chord_build(t, midi_trans(t, note), nn), i, f = 0, sb;
    if (n > 1u || nn[0] != note)
        for (f = 0; f < MCHORD_N && mchord[f].id; f++)
            ;
    if (f == MCHORD_N) {
        n = 1;
        nn[0] = (uint8_t)note;
    }
    sb = n > 1u ? strum_blocks(t) : 0u;
    if (sb) {
        mchord_t *m = &mchord[f];
        m->ch = (uint8_t)ch;
        m->src = (uint8_t)note;
        m->n = 0;
        m->tot = (uint8_t)n;
        m->vel = (uint8_t)vel;
        for (i = 0; i < n; i++)
            m->note[i] = nn[i];
        m->id = (uint8_t)1u;
        mchord_tone(m, 0);
        m->wait = (uint8_t)sb;
    } else {
        for (i = 0; i < n; i++)
            if (!midi_note_held(t, nn[i]) && !midi_local_held(t, nn[i]))
                input_on(t, nn[i], vel);
        if (n > 1u || nn[0] != note) {
            mchord_t *m = &mchord[f];
            m->ch = (uint8_t)ch;
            m->src = (uint8_t)note;
            m->n = m->tot = (uint8_t)n;
            m->wait = 0;
            m->vel = (uint8_t)vel;
            for (i = 0; i < n; i++)
                m->note[i] = nn[i];
            m->id = (uint8_t)1u;
        }
    }
}

static void midi_note_event(uint32_t ch, uint32_t note, uint32_t vel)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t id = MIDI_OWNER(midi_note_get(ch, note));
    if (vel) {
        track_t *t = midi_track(ch);
        if (id)
            midi_release(ch, note);
        midi_expression(t, c);
        if (t != TSEL)
            midi_hint = (uint8_t)1u;
        c->targets |= 1u;
        midi_play(t, ch, note, vel);
        midi_note_put(ch, note, 1u);
        midi_owners++;
        c->owned++;
    } else if (id) {
        if (c->pedal)
            midi_note_put(ch, note, midi_note_get(ch, note) | MIDI_PEDAL_NOTE);
        else
            midi_release(ch, note);
    }
}

static void midi_pedal_up(uint32_t ch)
{
    uint32_t note;
    midi_channel(ch)->pedal = 0;
    for (note = 0; note < 128u; note++)
        if (midi_note_get(ch, note) & MIDI_PEDAL_NOTE)
            midi_release(ch, note);
}

static void __attribute__((noinline)) midi_forget_track(void)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        if (!(midi_ch[ch].targets & 1u))
            continue;
        for (note = 0; note < 128u; note++)
            if (MIDI_OWNER(midi_note_get(ch, note)) == 1u)
                midi_note_put(ch, note, 0);
        midi_ch[ch].targets &= (uint8_t)~1u;
        midi_ch[ch].owned = 0;
    }
    midi_owners = 0;
    mchord_forget();
    midi_bend_q8 = midi_bend_target = 0;
}

static void midi_silence_track(void)
{
    track_t *t = &trk;
    uint32_t i;
    trk_all_off(t);
    t->nheld = t->arp_phys = t->rh_n = 0;
    arp_forget(t);
    t->seq_n = t->seq_hold = t->slide_glide = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active)
            voice_kill(&t->v[i]);
    midi_forget_track();
}

static int midi_track_held(void)
{
    uint32_t k;
    if (midi_owners)
        return 1;
    for (k = 0; k < 27u; k++)
        if ((fm1_in.notes & (1u << k)))
            return 1;
    return 0;
}

#include "midi_map.h"
#include "midi_map_defaults.h"
static uint16_t midi_map[MAP_N] __attribute__((section(".pool")));
static uint8_t midi_map_ready;
static void map_defaults(void)
{
    memcpy(midi_map, MIDI_MAP_DEFAULTS, sizeof midi_map);
    midi_map_ready = 1;
}
static uint32_t map_line(uint32_t cc)
{
    if (!midi_map_ready)
        map_defaults();
    return midi_map[cc & 127u];
}
static void midi_cc_set(track_t *t, uint32_t id, uint32_t value)
{
    const param_desc_t *d = param_desc_of(id);
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    if (d->max <= d->min || t->p[id] == v)
        return;
    t->p[id] = (int16_t)v;
    (void)motion_capture(t, id, (int16_t)v);
}
static const int8_t MAP_XRANGE[NX][2] = {
    {0, 1}, {0, 1}, {-63, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {0, 127}, {0, 2}, {0, 3}, {0, 127}, {0, 1}, {0, 127}, {0, 127}, {-64, 63}, {0, 1},
    {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {0, 127}, {0, 127}, {0, 100},
    {0, 7}, {-24, 24}, {-50, 50}, {0, 127}, {-64, 63}, {-64, 63}, {0, 127}, {0, 127}, {0, 127},
    {0, 7}, {-24, 24}, {-50, 50}, {0, 127}, {-64, 63}, {-64, 63}, {0, 127}, {0, 127}, {0, 127},
    {0, 127}, {-64, 63}, {-64, 63}, {0, 127}, {-64, 63}, {-64, 63},
    {-64, 63}, {-64, 63},
    {0, 5}, {-64, 63}, {0, 127}, {0, 5}, {0, 127}, {-64, 63}, {0, 127},
    {0, 1}, {0, 127}, {0, 127},
};
static void midi_xv_set(track_t *t, uint32_t slot, uint32_t value)
{
    int32_t lo = MAP_XRANGE[slot][0], hi = MAP_XRANGE[slot][1], v = lo + ((int32_t)value * (hi - lo) + 63) / 127;
    if (hi > lo)
        XV(t, slot) = (int16_t)v;
}
static void midi_glob_set(uint32_t g, uint32_t value)
{
    const param_desc_t *d = &GP[g];
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    if (d->max > d->min)
        song.g[g] = (int16_t)v;
}

static volatile uint8_t *const ml_io;
#define ml_arm (ml_io[0])
#define ml_heard (ml_io[1])
#define ml_free_cc(cc) (!MAP_LOCKED_CC(cc))

static uint8_t midi_morph_fired[16];
static void __attribute__((noinline)) midi_morph(uint32_t ch, uint32_t code, uint32_t value)
{
    uint32_t b;
    if (code == MAP_T_MORPH) {
        morph_push(MQ_FADER, value);
    } else if (code == MAP_T_AMOUNT) {
        morph_push(MQ_AMOUNT, (value * 100u + 63u) / 127u);
    } else if (code == MAP_T_ROLL) {
        uint32_t za = 1u << (MAP_T_ROLL - MAP_T_ROLL_A), zb = za << 1;
        if (value >= 43u)
            midi_morph_fired[ch] &= (uint8_t)~za;
        else if (!(midi_morph_fired[ch] & za)) {
            midi_morph_fired[ch] |= (uint8_t)za;
            morph_push(MQ_ROLL, 0u);
        }
        if (value < 85u)
            midi_morph_fired[ch] &= (uint8_t)~zb;
        else if (!(midi_morph_fired[ch] & zb)) {
            midi_morph_fired[ch] |= (uint8_t)zb;
            morph_push(MQ_ROLL, 1u);
        }
    } else if (code >= MAP_T_SMART) {
        morph_push(code == MAP_T_SMART ? MQ_SMART : code == MAP_T_ARP ? MQ_ARP : MQ_PITCH, value >= 64u);
    } else {
        b = 1u << (code - MAP_T_ROLL_A);
        if (code == MAP_T_UNDO) {
            if (!value) {
                midi_morph_fired[ch] &= (uint8_t)~b;
            } else if (!(midi_morph_fired[ch] & b)) {
                midi_morph_fired[ch] |= (uint8_t)b;
                morph_push(MQ_UNDO, value >= 64u);
            }
        } else if (value < 64u) {
            midi_morph_fired[ch] &= (uint8_t)~b;
        } else if (!(midi_morph_fired[ch] & b)) {
            midi_morph_fired[ch] |= (uint8_t)b;
            morph_push(MQ_ROLL, code == MAP_T_ROLL_B);
        }
    }
}

static int __attribute__((noinline)) midi_glob_act(uint32_t code, uint32_t value)
{
    if (code >= MAP_T_G0 && code < MAP_T_G0 + G_COUNT)
        midi_glob_set(code - MAP_T_G0, value);
    else
        return 0;
    return 1;
}
static int __attribute__((noinline)) midi_map_global(uint32_t cc, uint32_t value)
{
    uint32_t l = map_line(cc);
    if (MAP_RULE(l) != MAP_R_GLOBAL || MAP_WHO(l) == MAP_W_LOCKED || MAP_WHO(l) == MAP_W_LEARNED || (ml_io && ml_arm))
        return 0;
    return midi_glob_act(MAP_TARGET(l), value);
}

static void __attribute__((noinline)) midi_map_cc(uint32_t ch, track_t *ct, uint32_t cc, uint32_t value)
{
    uint32_t l = map_line(cc), code = MAP_TARGET(l), rule = MAP_RULE(l);
    track_t *t;
    if (MAP_IS_LOCKED(l))
        return;
    if (ml_io && ml_arm) {
        if (!ml_heard)
            ml_heard = (uint8_t)(cc + 1u);
        return;
    }
    if (MAP_IS_EMPTY(l))
        return;
    if (MAP_WHO(l) == MAP_W_LEARNED)
        t = &trk;
    else if (rule == MAP_R_PART1 || rule == MAP_R_FREE2)
        t = &trk;
    else
        t = ct;
    if (code < P_COUNT) {
        midi_cc_set(t, code, value);
    } else if (code >= XW_BASE && code < XW_BASE + NX) {
        midi_xv_set(t, code - XW_BASE, value);
    } else if (code == MAP_T_CUTOFF_SMART || code == MAP_T_RES_SMART) {
        midi_cc_set(t, code == MAP_T_CUTOFF_SMART ? P_MF_CUTOFF : P_MF_RES, value);
    } else if (code >= MAP_T_MORPH && code <= MAP_T_PITCH) {
        midi_morph(ch, code, value);
    } else {
        (void)midi_glob_act(code, value);
    }
}

static void midi_control(uint32_t ch, uint32_t cc, uint32_t value)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t i;
    switch (cc) {
    case 1:
        c->wheel = (uint8_t)value;
        morph_push(MQ_FADER, value);
        break;
    case 0:
        c->bank_msb = (uint8_t)value;
        break;
    case 32:
        c->bank_lsb = (uint8_t)value;
        break;
    case 120:
        midi_silence_track();
        break;
    case 123:
        for (i = 0; i < 128u; i++)
            if (midi_note_get(ch, i))
                midi_note_event(ch, i, 0);
        if (!midi_track_held()) {
            trk_all_off(&trk);
            trk.nheld = trk.arp_phys = trk.rh_n = 0;
            arp_forget(&trk);
        }
        break;
    case 121:
        c->bend = 0;
        c->wheel = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_morph_fired[ch] = 0;
        midi_expression_channel(ch);
        midi_pedal_up(ch);
        break;
    case 64:
        if (value >= 64u)
            c->pedal = 1;
        else
            midi_pedal_up(ch);
        break;
    case 101: c->rpn_msb = (uint8_t)value; break;
    case 100: c->rpn_lsb = (uint8_t)value; break;
    case 99: case 98:
        c->rpn_msb = c->rpn_lsb = 127;
        break;
    case 6: case 38:
        if (!c->rpn_msb && !c->rpn_lsb) {
            if (cc == 6u)
                c->semis = (uint8_t)(value > 24u ? 24u : value);
            else
                c->cents = (uint8_t)(value > 99u ? 99u : value);
            midi_expression_channel(ch);
        }
        break;
    default:
        midi_map_cc(ch, midi_track(ch), cc, value);
        break;
    }
}

#define PCQ_N 8u
static volatile uint32_t pcq_buf[PCQ_N];
static volatile uint8_t pcq_w, pcq_r;
static void __attribute__((noinline)) midi_pc(uint32_t ch, uint32_t prog)
{
    const midi_channel_t *c = midi_channel(ch);
    uint32_t bank = (uint32_t)c->bank_msb << 7 | c->bank_lsb, w = pcq_w;
    if (bank > 1u || (bank && prog >= UP_SLOTS)) {
        return;
    }
    if ((uint8_t)(w - pcq_r) >= PCQ_N)
        return;
    pcq_buf[w % PCQ_N] = prog << 8 | bank << 16;
    pcq_w = (uint8_t)(w + 1u);
}

static void __attribute__((noinline)) midi_route_block(void)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        midi_channel_t *c = midi_channel(ch);
        if (midi_in_block(ch)) {
            midi_expression(midi_track(ch), c);
            continue;
        }
        for (note = 0; note < 128u; note++)
            if (midi_note_get(ch, note))
                midi_release(ch, note);
        c->pedal = c->wheel = 0;
        c->bend = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_morph_fired[ch] = 0;
    }
}

static void __attribute__((noinline)) midi_event(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    if (st == 0xB0u && midi_map_global(d1, d2))
        return;
    if (song.g[G_ROUTE] != 1 && !midi_in_block(ch))
        return;
    if (st == 0x90u || st == 0x80u)
        midi_note_event(ch, d1, st == 0x90u ? d2 : 0);
    else if (st == 0xE0u) {
        midi_channel(ch)->bend = (int16_t)((int32_t)(d1 | (d2 << 7)) - 8192);
        midi_expression_channel(ch);
        mod_midi(midi_track(ch), st, d1, d2);
    } else if (st == 0xB0u) {
        mod_midi(midi_track(ch), st, d1, d2);
        midi_control(ch, d1, d2);
    } else if (st == 0xC0u) {
        midi_pc(ch, d1);
    } else if (st == 0xD0u) {
        mod_midi(midi_track(ch), st, d1, d2);
    }
}
