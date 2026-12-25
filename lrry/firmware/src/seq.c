/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#define ROOT 60
#define O(x) (ROOT + (x))
#define T_ 4
#define A_ 1
#define S_ 2
#define NPAT_STEPS 32u
static const struct {
    const char *name;
    uint8_t len, div;
    uint8_t note[NPAT_STEPS], flags[NPAT_STEPS];
} PATTERNS[] = {
    {"MORODER OCT", 16, 2, {O(0), O(12), O(0), O(12), O(0), O(12), O(0), O(12), O(0), O(12), O(0), O(12), O(0), O(12), O(7), O(10)},
     {A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0}},
    {"ACID LINE", 16, 2, {O(0), O(0), O(12), O(0), O(3), 0, O(0), O(10), O(0), 0, O(12), O(7), O(0), O(3), 0, O(5)},
     {A_, 0, A_ | S_, 0, S_, 0, 0, A_ | S_, 0, 0, A_, S_, 0, 0, 0, S_}},
    {"OFFBEAT", 16, 2, {0, 0, O(0), 0, 0, 0, O(0), 0, 0, 0, O(0), 0, 0, 0, O(12), 0},
     {0, 0, A_, 0, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0}},
    {"TECHNO RUMBL", 16, 2, {0, O(0), O(0), O(0), 0, O(0), O(0), O(0), 0, O(0), O(0), O(0), 0, O(0), O(0), O(-2)},
     {0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0}},
    {"TRANCE ROLL", 16, 2, {O(0), O(0), O(12), O(0), O(0), O(0), O(12), O(0), O(0), O(0), O(12), O(0), O(0), O(0), O(12), O(10)},
     {A_, 0, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0}},
    {"8TH PULSE", 16, 2, {O(0), 0, O(0), 0, O(0), 0, O(0), 0, O(0), 0, O(0), 0, O(0), 0, O(7), 0},
     {A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0}},
    {"GLASS LOOP", 16, 2, {O(0), O(7), O(3), O(7), O(0), O(7), O(3), O(7), O(0), O(8), O(3), O(8), O(0), O(8), O(3), O(8)},
     {A_, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"BERLIN RUN", 16, 2, {O(0), O(7), O(0), O(10), O(0), O(12), O(0), O(10), O(0), O(7), O(0), O(3), O(0), O(5), O(0), O(3)},
     {A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0}},
    {"DETROIT STAB", 16, 2, {O(0), 0, 0, O(3), 0, 0, O(7), 0, 0, 0, O(0), 0, 0, O(3), 0, 0},
     {A_, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"FUNK 16TH", 16, 2, {O(0), 0, O(0), O(12), 0, O(0), 0, O(10), 0, O(0), 0, O(0), O(12), 0, O(7), O(5)},
     {A_, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0}},
    {"DUB HALFTIME", 16, 2, {O(0), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, O(-5), 0, 0, 0},
     {A_, T_, T_, T_, T_, T_, T_, 0, 0, 0, 0, 0, 0, T_, T_, 0}},
    {"SKANK", 16, 2, {0, 0, 0, 0, 0, 0, O(0), 0, 0, 0, 0, O(7), 0, 0, O(0), 0},
     {0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0, A_, 0}},
    {"GALLOP", 16, 2, {O(0), 0, O(0), O(0), O(0), 0, O(0), O(0), O(0), 0, O(0), O(0), O(3), 0, O(3), O(3)},
     {A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0}},
    {"PENTA RIFF", 16, 2, {O(0), 0, O(3), O(5), 0, O(7), 0, O(5), O(3), 0, O(0), 0, O(-2), 0, O(0), 0},
     {A_, 0, 0, S_, 0, A_, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0}},
    {"BOOGIE BASS", 16, 2, {O(0), O(0), O(4), O(4), O(7), O(7), O(9), O(9), O(10), O(10), O(9), O(9), O(7), O(7), O(4), O(4)},
     {A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0}},
    {"DOTTED HOOK", 16, 2, {O(12), 0, 0, O(10), 0, 0, O(7), 0, 0, O(5), 0, 0, O(7), 0, 0, 0},
     {A_, 0, 0, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0}},
    {"SUB DROP", 16, 2, {O(0), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, O(-12), 0, 0, 0},
     {A_, T_, T_, T_, T_, T_, T_, 0, 0, 0, 0, 0, A_ | S_, T_, T_, T_}},
    {"TUMBAO", 16, 2, {0, 0, 0, 0, 0, 0, O(0), 0, 0, 0, 0, 0, O(7), 0, O(12), O(7)},
     {0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0, A_, 0}},
    {"MOTORIK", 16, 2, {O(0), 0, O(0), 0, O(12), 0, O(0), 0, O(0), 0, O(0), 0, O(12), 0, O(0), 0},
     {A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0}},
    {"WALK LINE", 8, 1, {O(0), O(3), O(5), O(6), O(7), O(5), O(3), O(2)},
     {A_, 0, 0, 0, A_, 0, 0, 0}},
    {"2-STEP SUB", 16, 2, {O(0), 0, 0, O(0), 0, 0, O(7), 0, 0, 0, O(0), 0, 0, O(3), 0, O(5)},
     {A_, 0, 0, 0, 0, 0, A_, 0, 0, 0, A_, 0, 0, 0, 0, 0}},
    {"GHOST FUNK", 16, 2, {O(0), 0, 0, O(12), 0, 0, 0, O(0), 0, 0, O(10), 0, 0, O(0), 0, 0},
     {A_, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"TRIPLET SWAY", 12, 4, {O(0), 0, O(7), O(3), 0, O(7), O(0), 0, O(7), O(5), 0, O(7)},
     {A_, 0, 0, A_, 0, 0, A_, 0, 0, A_, 0, 0}},
    {"TRANCE GATE", 16, 2, {O(0), 0, 0, O(0), 0, 0, O(0), 0, 0, O(0), 0, O(0), 0, O(0), 0, 0},
     {A_, 0, 0, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0}},
    {"RAVE STABS", 16, 2, {O(7), 0, 0, O(7), 0, 0, 0, O(10), 0, 0, 0, 0, O(7), 0, 0, O(12)},
     {A_, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, A_, 0, 0, A_}},
    {"EP COMP", 16, 2, {O(0), 0, 0, 0, O(7), 0, 0, 0, O(3), 0, 0, 0, O(10), 0, 0, 0},
     {A_, T_, 0, 0, 0, T_, 0, 0, A_, 0, 0, 0, 0, T_, 0, 0}},
    {"NEON HOOK", 16, 2, {O(12), 0, O(10), 0, O(7), 0, O(10), 0, O(12), 0, 0, 0, O(15), 0, O(12), 0},
     {A_, 0, 0, 0, 0, 0, 0, 0, A_, T_, T_, 0, 0, 0, 0, 0}},
    {"NIGHT CALL", 32, 2, {O(7), 0, O(7), O(10), 0, O(12), 0, O(10), O(7), 0, 0, 0, 0, 0, 0, 0, O(5), 0, O(5), O(8), 0, O(10), 0, O(8), O(3), 0, 0, 0, 0, 0, 0, 0},
     {A_, 0, 0, 0, 0, 0, 0, 0, A_, T_, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0, A_, T_, T_, T_, 0, 0, 0, 0}},
    {"PAD BREATH", 16, 2, {O(0), 0, 0, 0, 0, 0, 0, 0, O(7), 0, 0, 0, 0, 0, 0, 0},
     {A_, T_, T_, T_, T_, T_, T_, T_, A_, T_, T_, T_, T_, T_, T_, T_}},
    {"DX OSTINATO", 16, 2, {O(0), 0, O(12), 0, O(7), 0, O(12), 0, O(3), 0, O(12), 0, O(5), 0, O(12), 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"DX BELLS", 16, 2, {O(12), 0, 0, 0, O(19), 0, 0, 0, O(16), 0, 0, 0, O(24), 0, 0, 0},
     {A_, 0, 0, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, T_, 0, 0}},
    {"SEVEN EIGHT", 14, 2, {O(0), 0, O(0), 0, O(7), 0, O(3), 0, O(0), 0, O(10), 0, O(7), 0},
     {A_, 0, 0, 0, 0, 0, A_, 0, 0, 0, 0, 0, 0, 0}},
};
#undef S_
#undef A_
#undef T_
#undef O
#undef ROOT
#define NPATTERNS (sizeof PATTERNS / sizeof PATTERNS[0])

static const uint16_t SCALE_MASK[] = {
    0xFFF,
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 9) | (1 << 11),
};

#define KB_SILENT 255u
static uint32_t kb_prev;
static volatile uint8_t kb_boot_hold;
static uint8_t kb_note[27];
static uint8_t in_root;
static uint8_t in_key;
#if LRRY_VELO
#define KEY_VEL(k) sense_vel(k)
#define KEY_VELU(k) ((uint32_t)sense_vel(k))
#else
#define KEY_VEL(k) 100
#define KEY_VELU(k) 100u
#endif
static uint8_t held_key[16];
static int8_t held_dt[16];
static volatile uint8_t kb_asleep;
static uint8_t last_note = 60;
static volatile uint8_t transport_req;
static volatile uint8_t panic_req;
static volatile uint8_t panic_keep;
static volatile uint8_t midi_hint;

static volatile uint8_t midi_pch = {0};
static int32_t midi_part_of(uint32_t ch) { return ch == midi_pch ? 0 : -1; }
static uint32_t trk_midi_ch(void) { return midi_pch; }

static uint32_t kb_mo;
static uint32_t mo_bits[4];
static uint8_t mo_ch;
static void mo_flush(track_t *t)
{
    uint32_t w, b;
    for (w = 0; w < 4u; w++) {
        for (b = 0; mo_bits[w] && b < 32u; b++)
            if ((mo_bits[w] >> b) & 1u)
                midi_out_event(0x08u | (0x80u | mo_ch) << 8 | (w * 32u + b) << 16);
        mo_bits[w] = 0;
    }
}
static void mo_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t mc;
    if (note > 127u)
        return;
    mc = trk_midi_ch();
    if (mc != mo_ch) {
        mo_flush(t);
        mo_ch = (uint8_t)mc;
    }
    if ((mo_bits[note >> 5] >> (note & 31u)) & 1u)
        midi_out_event(0x08u | (0x80u | mc) << 8 | note << 16);
    mo_bits[note >> 5] |= 1u << (note & 31u);
    midi_out_event(0x09u | (0x90u | mc) << 8 | note << 16 | (vel < 1u ? 1u : vel > 127u ? 127u : vel) << 24);
}
static void mo_off(track_t *t, uint32_t note)
{
    if (note > 127u || !((mo_bits[note >> 5] >> (note & 31u)) & 1u))
        return;
    mo_bits[note >> 5] &= ~(1u << (note & 31u));
    midi_out_event(0x08u | (0x80u | mo_ch) << 8 | note << 16);
}
static void arp_note_on(track_t *t, uint32_t note, uint32_t vel) { trk_note_on(t, note, vel); mo_on(t, note, vel); }
static void arp_note_off(track_t *t, uint32_t note) { trk_note_off(t, note); mo_off(t, note); }

static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }
static uint32_t key_place(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++)
        n += (uint32_t)(key_black(i) == key_black(k));
    return n;
}
static const step_t *seq_steps(const track_t *t) { return t->step; }

static uint32_t scale_mask(const track_t *t)
{
    (void)t;
    return SCALE_MASK[clamp(scale_g, 0, sizeof SCALE_MASK / sizeof SCALE_MASK[0] - 1)];
}

static int32_t scale_snap(const track_t *t, int32_t n)
{
    uint32_t mask = scale_mask(t), guard = 12;
    while (guard-- && !((mask >> (uint32_t)((n - root_g + 120) % 12)) & 1u))
        n--;
    return n;
}

static int32_t note_snap_to(const track_t *t, int32_t n, uint32_t force)
{
    uint32_t mask = scale_mask(t), d;
    if ((offscale_g != OS_SNAP && !force) || mask == 0xFFFu)
        return n;
    for (d = 0; d <= 6u; d++) {
        if ((mask >> (uint32_t)((n - (int32_t)d - root_g + 240) % 12)) & 1u)
            return n - (int32_t)d;
        if ((mask >> (uint32_t)((n + (int32_t)d - root_g + 240) % 12)) & 1u)
            return n + (int32_t)d;
    }
    return n;
}
static int32_t note_snap(const track_t *t, int32_t n) { return note_snap_to(t, n, 0u); }

static uint32_t kb_pitch(const track_t *t, uint32_t k, int32_t oct)
{
    int32_t n = 53 + (int32_t)k + 12 * oct + t->p[P_TRANS];
    return (uint32_t)clamp(note_snap_to(t, n, 0), 0, 127);
}

static uint32_t kb_map(const track_t *t, uint32_t k)
{
    return kb_pitch(t, k, song.octave);
}

#include "chord.c"

static __attribute__((noinline)) void atg_release(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->nheld; i++)
        trk_note_off(t, t->held[i]);
    t->atg_lat = 0;
}

static int hold_all_keys(const track_t *t) { return arp_hold(t) == 2 && !arp_mode(t); }

static int in_held(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return 1;
    return 0;
}

static void arp_add(track_t *t, uint32_t note)
{
    uint32_t i;
    if (arp_hold(t) && t->arp_phys == 0u) {
        if (t->atg_lat)
            atg_release(t);
        if (hold_all_keys(t))
            for (i = 0; i < t->nheld; i++)
                trk_note_off(t, t->held[i]);
        t->nheld = 0;
    }
    t->arp_phys++;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return;
    if (t->nheld < 16u) {
        uint8_t *hk = held_key;
        hk[t->nheld] = in_key
                           ? (uint8_t)(in_key | (uint32_t)(song.octave + 3) << 5) : 0u;
        held_dt[t->nheld] = (int8_t)(hk[t->nheld] ? (int32_t)note - (int32_t)in_root : 0);
        t->held[t->nheld++] = (uint8_t)note;
    }
    if (t->nheld == 1u) {
        t->arp_pos = 0xFFFFFFF;
        t->arp_idx = 0xFFFFFFFFu;
        t->atg_note = t->atg_vel = 0;
    }
}

static void arp_remove(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    uint8_t *hk = held_key;
    int8_t *dt = held_dt;
    if (t->arp_phys)
        t->arp_phys--;
    if (arp_hold(t))
        return;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] != note) {
            hk[k] = hk[i];
            dt[k] = dt[i];
            t->held[k++] = t->held[i];
        }
    t->nheld = (uint8_t)k;
}

#define ND_NONE 0u
static void rec_note(track_t *t, uint32_t note, uint32_t vel);
static void rec_release(track_t *t, uint32_t note);
static int rec_on(const track_t *t) { return (song.rec & 1u) && song.playing; }

static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx);
#include "motion.c"

enum { AM_OFF, AM_UP, AM_DN, AM_UPDN, AM_RND, AM_ORD, AM_REPEAT, AM_DNUP, AM_UP8, AM_CONV, AM_DIVG, AM_PINKY,
       AM_THUMB, AM_WALK, AM_CHORD, AM_SEQ };
_Static_assert(AM_SEQ == AM_SEQ_ID, "core.h arp_mode: the SEQUENCER mode's value");

static void arp_forget(track_t *t)
{
    mo_flush(t);
    t->arp_note = t->arp_ch[0] = t->arp_ch[1] = t->arp_ch[2] = 0;
    t->atg_note = t->atg_vel = t->atg_lat = 0;
    t->arp_ph = 0;
}

static __attribute__((noinline)) void arp_chord_off(track_t *t, int rec)
{
    uint32_t i;
    for (i = 0; i < 3u; i++)
        if (t->arp_ch[i]) {
            if (rec)
                rec_release(t, t->arp_ch[i]);
            arp_note_off(t, t->arp_ch[i]);
            t->arp_ch[i] = 0;
        }
}

static __attribute__((noinline)) void arp_chord(track_t *t, const uint32_t *list, uint32_t n)
{
    uint32_t i, nt, top = 0, o = t->arp_idx % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
    if (n > 4u)
        n = 4u;
    for (i = 0; i < n; i++) {
        nt = (uint32_t)clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
        if (nt == 127u && top++)
            continue;
        if (!t->arp_note)
            t->arp_note = (uint8_t)nt;
        else
            t->arp_ch[i - 1u] = (uint8_t)nt;
        if (rec_on(t))
            rec_note(t, nt, 100);
        arp_note_on(t, nt, 100);
    }
}

static uint32_t arp_seq_pos(const track_t *t, uint32_t len, uint32_t *pass)
{
    uint32_t k = t->arp_idx, per = len, i;
    switch (t->p[P_SDIR]) {
    case SDIR_REV: i = len - 1u - k % len; break;
    case SDIR_PP:
        per = len > 1u ? 2u * len - 2u : 1u;
        i = k % per;
        i = i < len ? i : per - i;
        break;
    case SDIR_RND: i = t->arp_rs < len ? t->arp_rs : 0u; break;
    default: i = k % len; break;
    }
    if (pass)
        *pass = k / per;
    return i;
}

static uint32_t arp_seq_notes(track_t *t, const uint32_t *list, uint32_t n, uint8_t *out, uint32_t *vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, i, j, m = 0, nt, lo = 127, oc, ps;
    const step_t *s = &seq_steps(t)[arp_seq_pos(t, len, &ps)];
    int32_t off;
    if (s->time != ST_NOTE || !s->n)
        return 0;
    oc = ps % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
    off = (int32_t)s->note[0] - 60;
    for (i = 0; i < n; i++)
        lo = list[i] < lo ? list[i] : lo;
    for (i = 0; i < n; i++) {
        int32_t x = (int32_t)list[i] + off + 12 * (int32_t)oc;
        if (scale_of(t))
            x = scale_snap(t, x);
        nt = (uint32_t)clamp(x, 0, 127);
        for (j = 0; j < m && out[j] != nt; j++)
            ;
        if (j == m && m < 4u)
            out[m++] = (uint8_t)nt;
    }
    *vel = (s->flags & SF_ACCENT) ? 127u : 100u;
    return m;
}

static __attribute__((noinline)) void arp_seq(track_t *t, const uint32_t *list, uint32_t n, uint32_t period)
{
    uint8_t out[4];
    uint32_t vel, i, m = arp_seq_notes(t, list, n, out, &vel);
    if (!m)
        return;
    for (i = 0; i < m; i++) {
        if (!t->arp_note)
            t->arp_note = out[i];
        else
            t->arp_ch[i - 1u] = out[i];
        if (rec_on(t))
            rec_note(t, out[i], vel);
        arp_note_on(t, out[i], vel);
    }
    t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
}

static void arp_silence(track_t *t)
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, 0);
    arp_note_off(t, t->arp_note);
    t->arp_note = 0;
}

static void arp_off(track_t *t)
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, rec_on(t));
    arp_note_off(t, t->arp_note);
    if (rec_on(t))
        rec_release(t, t->arp_note);
    t->arp_note = 0;
}

static __attribute__((noinline)) uint32_t arp_pick(track_t *t, uint32_t *list, uint32_t len)
{
    uint32_t i = t->arp_idx, m = (uint32_t)t->p[P_AMODE], cyc, k, w;
    if (m == AM_UP8 && len < 64u)
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * t->p[P_AOCT], 0, 127);
    cyc = len > 1u ? 2u * len - 2u : 1u;
    k = i % cyc;
    switch (m) {
    case AM_DN:
        return len - 1u - i % len;
    case AM_UPDN:
        return k < len ? k : cyc - k;
    case AM_DNUP:
        return k < len ? len - 1u - k : k - (len - 1u);
    case AM_RND:
        return rng() % len;
    case AM_CONV:
    case AM_DIVG:
        k = i % len;
        if (m == AM_DIVG)
            k = len - 1u - k;
        return (k & 1u) ? len - 1u - k / 2u : k / 2u;
    case AM_PINKY:
        return len < 2u ? 0u : (k & 1u) ? len - 1u : k / 2u;
    case AM_THUMB:
        return len < 2u ? 0u : (k & 1u) ? 1u + k / 2u : 0u;
    case AM_WALK:
        w = t->arp_walk;
        if (!i)
            w = 0;
        else if (w >= len)
            w = len - 1u;
        else if (len > 1u)
            w = !w ? 1u : w == len - 1u ? w - 1u : (rng() >> 7) & 1u ? w + 1u : w - 1u;
        t->arp_walk = (uint8_t)w;
        return w;
    default:
        return i % len;
    }
}

static volatile uint32_t beat_pos, beat_n;

#define CLK_START 0xFFFFFFFFu
static uint32_t clk_pos = CLK_START, clk_step;
static volatile uint8_t cin_left, cin_total;
static volatile uint32_t cin_pos;
static uint8_t cin_flush;
static uint8_t cin_note[4], cin_vel[4], cin_n, cin_up;
static int seq_counting(void) { return cin_left != 0u; }
static uint32_t click_beat_len(void) { return 4u * div_samples(2); }
static int click_wanted(void)
{
    return click_mode == CLICK_ON || (click_mode == CLICK_REC && song.rec);
}
static uint32_t arp_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t i, j, n = 0, x, s, last = 0, len = 0, o;
    const uint8_t *hk = held_key;
    const int8_t *dt = held_dt;
    for (i = 0; i < t->nheld; i++) {
        x = t->held[i];
        if ((s = hk[i]) != 0u) {
            x = kb_pitch(t, (s & 31u) - 1u, (int32_t)(s >> 5) - 3);
            if (x == KB_SILENT)
                continue;
            x = (uint32_t)clamp((int32_t)x + dt[i], 0, 127);
        }
        last = x;
        for (j = 0; j < n && list[j] != x; j++)
            ;
        if (j == n)
            list[n++] = x;
    }
    *cnt = n;
    if (!t->p[P_AORDER] && t->p[P_AMODE] != AM_ORD)
        for (i = 1; i < n; i++)
            for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                x = list[j];
                list[j] = list[j - 1];
                list[j - 1] = x;
            }
    for (o = 0; o < (uint32_t)t->p[P_AOCT]; o++)
        for (i = 0; i < n && len < 64u; i++)
            list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
    if (n && t->p[P_AMODE] == AM_REPEAT) { list[0] = last; len = 1; }
    return len;
}

static __attribute__((noinline)) void atg_fire(track_t *t, uint32_t *list, uint32_t cnt, uint32_t len, uint32_t period)
{
    uint32_t nt = 128, vel = 100, i, m, o;
    uint8_t out[4];
    if (t->arp_note)
        arp_off(t);
    if (t->p[P_AMODE] == AM_SEQ) {
        if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB])
            for (i = 0, m = arp_seq_notes(t, list, cnt, out, &vel); i < m; i++)
                nt = out[i] < nt ? out[i] : nt;
    } else if (t->p[P_AMODE] == AM_CHORD) {
        o = t->arp_idx % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
        for (i = 0; i < cnt; i++)
            nt = list[i] < nt ? list[i] : nt;
        nt = (uint32_t)clamp((int32_t)nt + 12 * (int32_t)o, 0, 127);
        if ((uint32_t)(rng() & 127u) > (uint32_t)t->p[P_APROB])
            nt = 128;
    } else {
        i = arp_pick(t, list, len);
        if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB])
            nt = list[i];
    }
    if (nt > 127u || !nt) {
        t->atg_vel = 0;
        return;
    }
    t->atg_note = (uint8_t)nt;
    t->atg_vel = (uint8_t)vel;
    t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
}

static __attribute__((noinline)) void arp_fire(track_t *t, uint32_t period)
{
    uint32_t cnt, list[64], len, j;
    if (!(len = arp_list(t, list, &cnt))) {
        if (t->arp_note)
            arp_off(t);
        return;
    }
    t->arp_idx++;
    if (t->p[P_SDIR] == SDIR_RND && t->p[P_AMODE] == AM_SEQ) {
        uint32_t sl = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
        t->arp_rs = (uint8_t)(rng() % sl);
    }
    if (atgt_bits(t)) {
        atg_fire(t, list, cnt, len, period);
        return;
    }
    t->atg_vel = 0;
    if (t->p[P_AMODE] == AM_SEQ) {
        if (t->arp_note)
            arp_off(t);
        if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB])
            arp_seq(t, list, cnt, period);
        return;
    }
    j = t->p[P_AMODE] == AM_CHORD ? 0u : arp_pick(t, list, len);
    if (t->arp_note)
        arp_off(t);
    if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB]) {
        t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
        if (t->p[P_AMODE] == AM_CHORD) {
            arp_chord(t, list, cnt);
            return;
        }
        t->arp_note = (uint8_t)list[j];
        if (rec_on(t))
            rec_note(t, t->arp_note, 100);
        arp_note_on(t, t->arp_note, 100);
    }
}

static inline int32_t sw_old(int32_t pct) { return pct <= 50 ? 0 : pct >= 75 ? 100 : (pct - 50) * 4; }
static void arp_step(track_t *t, uint32_t n, uint32_t gate_n)
{
    uint32_t period;
    int32_t sw;
    if (t->arp_note) {
        if (t->arp_off <= gate_n)
            arp_off(t);
        else
            t->arp_off -= gate_n;
    }
    if (t->atg_vel) {
        if (t->arp_off <= gate_n)
            t->atg_vel = 0;
        else
            t->arp_off -= gate_n;
    }
    if (!arp_mode(t) || !t->nheld) {
        t->arp_ph = 0;
        if (!t->nheld && t->arp_note)
            arp_off(t);
        return;
    }
    period = div_samples((uint32_t)t->p[P_ARATE]);
    sw = sw_old(song.g[G_SWING]) * (int32_t)period / 250;
    t->arp_pos += n;
    if (t->arp_pos < period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw) && t->arp_pos != 0xFFFFFFF + n)
        return;
    t->arp_pos = 0;
    arp_fire(t, period);
    if (t->arp_note)
        t->arp_ph = 1;
}

static void arp_tick(track_t *t, uint32_t n) { arp_step(t, n, n); }

static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx)
{
    int32_t sw = sw_old(song.g[G_SWING]);
    sw = (sw > 100 ? 100 : sw) * (int32_t)period / 250;
    return period + (uint32_t)((idx & 1u) ? -sw : sw);
}

static __attribute__((noinline)) int32_t rec_nudge(int32_t off, uint32_t period)
{
    return (off * NUDGE_DIV + (off < 0 ? -(int32_t)period / 2 : (int32_t)period / 2)) / (int32_t)(period ? period : 1u);
}

static void rec_note(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, idx = t->seq_idx % len, k;
    uint32_t period = div_samples((uint32_t)t->p[P_SDIV]), cur = step_samples(t, period, t->seq_idx);
    uint32_t next = t->seq_pos > cur / 2u, sounds;
    int32_t off = rec_nudge(t->seq_pos >= cur ? 0 : next ? -(int32_t)(cur - t->seq_pos) : (int32_t)t->seq_pos, period);
    step_t *s;
    uint32_t raw = (uint32_t)clamp((int32_t)note - t->p[P_TRANS], 0, 127);
    if (next)
        idx = (idx + 1u) % len;
    s = &t->step[idx];
    sounds = next ? t->nd_fired != idx + 1u : t->nd_late != ND_NONE;
    if (s->time != ST_NOTE || !s->n || trk_vmode(t) != V_POLY) {
        s->n = 0;
        s->flags = 0;
        s->vel = 0;
        step_set_nudge(s, off);
    }
    for (k = 0; k < s->n && s->note[k] != raw; k++)
        ;
    if (k == s->n) {
        if (s->n < 4u)
            s->n++;
        s->note[s->n - 1u] = (uint8_t)raw;
    }
    s->time = ST_NOTE;
    if (vel > 110)
        s->flags |= SF_ACCENT;
    if (vel > s->vel)
        s->vel = (uint8_t)vel;
    t->seq_active = 1;
    if (sounds) {
        if (t->rskip_idx != idx)
            t->rskip_n = 0;
        t->rskip_idx = (uint8_t)idx;
        if (t->rskip_n < 4u)
            t->rskip[t->rskip_n++] = (uint8_t)raw;
    }
    if (!t->rh_n || t->rh_start != idx) {
        t->rh_n = 0;
        t->rh_start = (uint8_t)idx;
        t->rh_ties = 0;
    }
    for (k = 0; k < t->rh_n && t->rh_note[k] != note; k++)
        ;
    if (k == t->rh_n && t->rh_n < 4u)
        t->rh_note[t->rh_n++] = (uint8_t)note;
}

static void rec_hold(track_t *t, uint32_t idx, uint32_t len)
{
    step_t *s;
    uint32_t k;
    if (!t->rh_n)
        return;
    if (!(song.rec & 1u) || t->rh_ties + 1u >= len) {
        t->rh_n = 0;
        return;
    }
    if (idx == t->rh_start)
        return;
    s = &t->step[idx];
    t->rh_bak = *s;
    t->rh_last = (uint8_t)idx;
    t->rh_ties++;
    for (k = 0; k < 4u; k++)
        s->note[k] = 0;
    s->n = 0;
    s->time = ST_TIE;
    s->flags = 0;
    s->vel = 0;
}

static void rec_release(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < t->rh_n; i++)
        if (t->rh_note[i] != note)
            t->rh_note[k++] = t->rh_note[i];
    if (k == t->rh_n || (t->rh_n = (uint8_t)k))
        return;
    if (t->rh_ties && t->seq_idx == t->rh_last &&
        t->seq_pos < step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx) / 2u)
        t->step[t->rh_last] = t->rh_bak;
}

static __attribute__((noinline)) void cin_keep(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i = 0u, k;
    if (cin_left != 1u || cin_pos < click_beat_len() / 2u || !((song.rec >> i) & 1u) || arp_mode(t))
        return;
    for (k = 0; k < cin_n && cin_note[k] != note; k++)
        ;
    if (k == cin_n) {
        if (k == 4u)
            return;
        cin_n++;
    }
    cin_note[k] = (uint8_t)note;
    cin_vel[k] = (uint8_t)vel;
    cin_up &= (uint8_t)~(1u << k);
}

static void input_on(track_t *t, uint32_t note, uint32_t vel)
{
    last_note = (uint8_t)note;
    if (cin_left)
        cin_keep(t, note, vel);
    if (rec_on(t) && !arp_mode(t))
        rec_note(t, note, vel);
    if (arp_mode(t)) {
        arp_add(t, note);
        if (atgt_bits(t))
            trk_note_on(t, note, vel);
    } else {
        if (arp_hold(t) == 2)
            arp_add(t, note);
        trk_note_on(t, note, vel);
    }
}

static uint32_t kb_raw(uint32_t k)
{
    return (uint32_t)clamp(53 + (int32_t)k + 12 * song.octave, 0, 127);
}
static int midi_note_held(const track_t *t, uint32_t note);
static int midi_local_held(const track_t *t, uint32_t note);
static void input_off(track_t *t, uint32_t note)
{
    if (midi_note_held(t, note))
        return;
    if (cin_left) {
        uint32_t k;
        for (k = 0; k < cin_n; k++)
            if (cin_note[k] == note)
                cin_up |= (uint8_t)(1u << k);
    }
    rec_release(t, note);
    arp_remove(t, note);
    if (hold_all_keys(t) && in_held(t, note))
        return;
    if (arp_hold(t) && atgt_bits(t))
        t->atg_lat = 1;
    else
        trk_note_off(t, note);
}

static void key_tone(uint32_t k, track_t *t, uint32_t i, uint32_t vel)
{
    uint32_t x = kb_chord[k][i], mc = trk_midi_ch();
    if (midi_local_held(t, x))
        return;
    input_on(t, x, vel);
    if (!(arp_mode(t) && !atgt_bits(t))) {
        midi_out_event(0x09u | (0x90u | mc) << 8 | x << 16 | vel << 24);
        kb_mo |= 1u << k;
    }
}
static void key_on(uint32_t k, track_t *t)
{
    uint32_t n = chord_build(t, kb_note[k], kb_chord[k]), i, m;
    uint32_t vel = KEY_VELU(k), sb;
#if LRRY_VELO_CAPTURE
    velocap_note(k, KEY_VELU(k));
#endif
    kb_chn[k] = 0;
    kb_sw[k] = 0;
    kb_svel[k] = (uint8_t)vel;
    kb_mo &= ~(1u << k);
    sb = n > 1u ? strum_blocks(t) : 0u;
    m = sb ? 1u : n;
    in_key = (uint8_t)(k + 1u);
    in_root = kb_note[k];
    for (i = 0; i < m; i++)
        key_tone(k, t, i, vel);
    kb_ctot[k] = (uint8_t)n;
    kb_sw[k] = (uint8_t)(m < n ? sb : 0u);
    in_key = 0;
    kb_chn[k] = (uint8_t)(sb && n > 1u ? 1u : n);
    last_note = kb_note[k];
}

static void key_off(uint32_t k, track_t *t)
{
    uint32_t n = kb_chn[k], i, mc = trk_midi_ch();
    kb_chn[k] = 0;
    kb_sw[k] = 0;
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_off(t, x);
        if ((kb_mo >> k) & 1u)
            midi_out_event(0x08u | (0x80u | mc) << 8 | x << 16);
    }
    kb_mo &= ~(1u << k);
}

#ifdef FM1_INPUT_LAT
static uint32_t kb_out_tick;
static __attribute__((noinline)) void kb_lat(uint32_t k)
{
    uint32_t t0 = fm1_in.note_t0[k], d = fm1_ticks() - t0, o = kb_out_tick - t0;
    fm1_in_stat.kb_n++;
    fm1_in_stat.kb_sum += d;
    fm1_in_stat.dac_sum += o;
    if (d > fm1_in_stat.kb_max)
        fm1_in_stat.kb_max = d;
    if (o > fm1_in_stat.dac_max)
        fm1_in_stat.dac_max = o;
}
#endif

static volatile uint32_t kb_mask;
static volatile uint8_t kb_lock;
static volatile uint32_t kb_layer;

static __attribute__((noinline)) void arp_rechord(void)
{
    uint32_t i, m, j;
    {
        track_t *t = &trk;
        const uint8_t *hk = held_key;
        int8_t *dt = held_dt;
        for (i = 0; i < t->nheld; i++) {
            uint32_t s = hk[i], n, root;
            uint8_t out[CHORD_MAX];
            int32_t r;
            uint16_t mask;
            if (!s)
                continue;
            for (m = 0; m < i && hk[m] != s; m++)
                ;
            if (m < i)
                continue;
            root = kb_pitch(t, (s & 31u) - 1u, (int32_t)(s >> 5) - 3);
            n = chord_make(t, root, out, &r, &mask);
            for (m = i, j = 0; m < t->nheld; m++)
                if (hk[m] == s) {
                    dt[m] = (int8_t)((int32_t)out[j < n ? j : n - 1u] - (int32_t)root);
                    j++;
                }
        }
    }
}

#if LRRY_VELO
static __attribute__((noinline)) void velo_at_block(void)
{
    static uint8_t sent, tm;
    uint32_t v = sense_at_value();
    uint32_t d = v > sent ? v - sent : sent - v;
    if (!tm) {
        tm = 1u;
        sent = 0;
        d = v;
    }
    if (d >= SC_AT_DEAD || (!v && sent)) {
        sent = (uint8_t)v;
        mod_midi(&trk, 0xD0u, v, 0);
    }
}
#endif

static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, ch, k;
    uint32_t lay, mute;
    static uint8_t gen_seen;
    if (gen_seen != scale_gen) {
        gen_seen = scale_gen;
        arp_rechord();
    }
#if LRRY_VELO
    cur = sense_gate(cur, kb_prev);
    velo_at_block();
#endif
    ch = cur ^ kb_prev;
    if (!ch)
        return;
    if (kb_boot_hold) {
        for (k = 0; k < 27u; k++)
            if ((ch & cur) >> k & 1u)
                kb_note[k] = KB_SILENT;
        kb_prev = cur;
        return;
    }
    lay = (fm1_in.buttons & kb_mask) || kb_lock;
    mute = song.grid == 2u ? ~0u : 0u;
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {
            if (kb_asleep) {
                kb_note[k] = KB_SILENT;
                continue;
            }
            if (lay) {
                kb_note[k] = KB_SILENT;
                kb_layer |= 1u << k;
                continue;
            }
            if ((mute >> k) & 1u)
                kb_note[k] = KB_SILENT;
            else
                kb_note[k] = (uint8_t)kb_map(&trk, k);
            if (kb_note[k] == KB_SILENT)
                continue;
            key_on(k, &trk);
#ifdef FM1_INPUT_LAT
            kb_lat(k);
#endif
        } else {
            if ((kb_layer >> k) & 1u) {
                kb_layer &= ~(1u << k);
                continue;
            }
            if (kb_note[k] == KB_SILENT)
                continue;
            key_off(k, &trk);
        }
    }
    kb_prev = cur;
}

static void seq_start(void)
{
    motion_begin();
    {
        track_t *t = &trk;
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        t->seq_pos = 0x7FFFFFFF;
        t->rskip_n = 0;
        t->rh_n = 0;
        t->rat_left = 0;
        t->nd_late = t->nd_early = ND_NONE;
        t->nd_fired = 0;
        if (t->p[P_LTRIG] && t->p[P_LSYNC])
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        if (t->p[P_L2TRIG] && t->p[P_L2SYNC])
            t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25;
    }
    song.tick = 0;
    beat_pos = 0; beat_n = 0;
    clk_pos = CLK_START;
    song.playing = 1;
}

static void seq_release(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->seq_n; i++)
        arp_note_off(t, t->seq_notes[i]);
    t->seq_n = 0;
    t->seq_hold = 0;
    t->slide_glide = 0;
}

static void seq_stop(void)
{
    song.playing = 0;
    cin_left = 0;
    cin_flush = 0;
    memset(&cin_n, 0, sizeof cin_n);
    if (clock_src())
        {
            if (trk.arp_note)
                arp_off(&trk);
}
    {
        seq_release(&trk);
        trk.rh_n = 0;
        trk.rat_left = 0;
        trk.nd_late = trk.nd_early = ND_NONE;
        trk.nd_fired = 0;
    }
    motion_end();
}

#define SEQ_REP (1u << 16)
#define SEQ_ROLLED (1u << 17)
#define SEQ_MISS (1u << 18)
static __attribute__((noinline)) void seq_step(track_t *t, const step_t *s, uint32_t idx, uint32_t period, uint32_t skip)
{
    uint32_t i, j, gate = period * (uint32_t)t->p[P_SGATE] / 128u;
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (s->vel ? s->vel : 96u);
    uint32_t slide_in = t->seq_hold && t->seq_n && !(skip & SEQ_REP);
    uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t next_tie = seq_steps(t)[(idx + 1u) % len].time == ST_TIE;
    uint32_t hits = step_ratchet(s);
    uint8_t nn[4], vv[4];
    uint32_t m = 0, sk = 0;
    if (!(skip & SEQ_REP)) {
        t->rat_left = 0;
        if ((skip & SEQ_MISS) ||
            (!(skip & SEQ_ROLLED) && step_chance(s) < 100u && rng() % 100u >= step_chance(s))) {
            seq_release(t);
            return;
        }
    }
    if (s->time == ST_TIE) {
        if (t->seq_n) {
            t->seq_off = gate + period / 2u;
            t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;
        }
        return;
    }
    if (s->time == ST_REST || !s->n) {
        seq_release(t);
        return;
    }
    if (hits > 1u) {
        gate = step_samples(t, period, idx) / hits * (uint32_t)t->p[P_SGATE] / 128u;
        if (!(skip & SEQ_REP))
            t->rat_left = (uint8_t)(hits - 1u);
    }
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t x = (uint32_t)clamp(note_snap(t, (int32_t)s->note[i] + t->p[P_TRANS]), 0, 127);
        nn[m] = (uint8_t)x;
        vv[m] = (uint8_t)vel;
        sk |= ((skip >> i) & 1u) << m;
        m++;
    }
    t->slide_glide = (uint8_t)slide_in;
    if (!slide_in)
        seq_release(t);
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            arp_note_on(t, nn[i], vv[i]);
    if (slide_in)
        for (i = 0; i < t->seq_n; i++) {
            for (j = 0; j < m && nn[j] != t->seq_notes[i]; j++)
                ;
            if (j == m)
                arp_note_off(t, t->seq_notes[i]);
        }
    t->seq_n = 0;
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            t->seq_notes[t->seq_n++] = nn[i];
    t->seq_off = gate;
    t->seq_hold = hits == 1u && ((s->flags & SF_SLIDE) != 0 || next_tie);
}

static volatile uint16_t aud_req;
static __attribute__((noinline)) void seq_audition(void)
{
    uint32_t r = aud_req, i = (r & 0xFFu) - 1u, idx = r >> 8;
    track_t *t;
    uint16_t at;
    aud_req = 0;
    if (song.playing || cin_left || i != 0u || idx >= NSTEP)
        return;
    t = &trk;
    at = t->seq_idx;
    t->seq_idx = (uint16_t)idx;
    seq_step(t, &t->step[idx], idx, div_samples(2), SEQ_ROLLED);
    t->seq_idx = at;
    t->seq_hold = 0;
    t->rat_left = 0;
}

static __attribute__((noinline)) void seq_ratchet(track_t *t, uint32_t period)
{
    const step_t *s = &seq_steps(t)[t->seq_idx];
    uint32_t hits = step_ratchet(s);
    if (t->rat_left >= hits) {
        t->rat_left = 0;
        return;
    }
    if (t->seq_pos < (hits - t->rat_left) * (step_samples(t, period, t->seq_idx) / hits))
        return;
    t->rat_left--;
    seq_step(t, s, t->seq_idx, period, SEQ_REP);
}

static int32_t seq_nudge(const track_t *t, const step_t *s)
{
    if (t->p[P_SQNT] || s->time != ST_NOTE || !s->n || step_ratchet(s) != 1u)
        return 0;
    return step_nudge(s);
}

static __attribute__((noinline)) void seq_mods_off(track_t *t)
{
    uint32_t k = 0u, w, any = 0;
    t->rskip_n = 0;
    t->rat_left = 0;
    if (t->seq_n)
        seq_release(t);
    for (w = 0; k == 0u && w < (P_COUNT + 31u) / 32u; w++)
        any |= motion_active[w];
    if (any)
        motion_restore(t);
}

static __attribute__((noinline)) void seq_play(track_t *t, uint32_t idx, uint32_t period)
{
    const step_t *s = &seq_steps(t)[idx];
    const motion_store_t *m = &motion;
    uint32_t skip = SEQ_ROLLED, i, k;
    if (mods_off & MODS_SEQ) {
        seq_mods_off(t);
        return;
    }
    if (step_chance(s) < 100u && rng() % 100u >= step_chance(s))
        skip = SEQ_MISS;
    motion_step(t, idx, m, skip == SEQ_ROLLED);
    if (t->p[P_AMODE] == AM_SEQ) {
        t->rskip_n = 0;
        return;
    }
    if (t->rskip_n && t->rskip_idx == idx) {
        for (k = 0; k < t->rskip_n; k++) {
            for (i = 0; i < s->n; i++)
                if (s->note[i] == t->rskip[k])
                    skip |= 1u << i;
        }
        t->rskip_n = 0;
    }
    seq_step(t, s, idx, period, skip);
}

static __attribute__((noinline)) void seq_nd_due(track_t *t, uint32_t period, uint32_t len, uint32_t cur_len, uint32_t n)
{
    if (t->nd_late != ND_NONE && (t->seq_pos >= t->nd_late - 1u || t->seq_pos >= cur_len)) {
        t->nd_late = ND_NONE;
        seq_play(t, t->seq_idx, period);
    }
    if (t->nd_early != ND_NONE && t->seq_pos >= t->nd_early - 1u && t->seq_pos != 0x7FFFFFFFu + n) {
        uint32_t nx = (t->seq_idx + 1u) % len;
        t->nd_early = ND_NONE;
        t->nd_fired = (uint8_t)(nx + 1u);
        seq_play(t, nx, period);
    }
}

static __attribute__((noinline)) void seq_nd_start(track_t *t, uint32_t period, uint32_t len)
{
    uint32_t nx = (t->seq_idx + 1u) % len;
    int32_t d;
    t->nd_early = ND_NONE;
    if (t->nd_fired == t->seq_idx + 1u)
        ;
    else if ((d = seq_nudge(t, &seq_steps(t)[t->seq_idx])) > 0)
        t->nd_late = (uint32_t)d * period / NUDGE_DIV + 1u;
    else
        seq_play(t, t->seq_idx, period);
    t->nd_fired = 0;
    if ((d = seq_nudge(t, &seq_steps(t)[nx])) < 0) {
        uint32_t at = step_samples(t, period, t->seq_idx), back = (uint32_t)-d * period / NUDGE_DIV;
        at = (at > back ? at - back : 0u) + 1u;
        t->nd_early = at < t->nd_late ? t->nd_late : at;
    }
}

static void seq_tick(track_t *t, uint32_t n)
{
    uint32_t period, len;
    if (t->seq_n && !t->seq_hold) {
        if (t->seq_off <= n)
            seq_release(t);
        else
            t->seq_off -= n;
    }
    if (!song.playing)
        return;
    period = div_samples((uint32_t)t->p[P_SDIV]);
    len = (uint32_t)t->p[P_SLEN];
    len = len ? len : 1u;
    t->seq_pos += n;
    for (;;) {
        uint32_t cur_len = step_samples(t, period, t->seq_idx);
        if (t->nd_late | t->nd_early)
            seq_nd_due(t, period, len, cur_len, n);
        if (t->seq_pos < cur_len && t->seq_pos != 0x7FFFFFFFu + n)
            break;
        t->seq_pos = t->seq_pos >= 0x7FFFFFFFu ? 0u : t->seq_pos - cur_len;
        t->seq_idx = (uint16_t)((t->seq_idx + 1u) % len);
        rec_hold(t, t->seq_idx, len);
        if (t->p[P_SQNT] && !t->nd_fired)
            seq_play(t, t->seq_idx, period);
        else
            seq_nd_start(t, period, len);
    }
    if (t->rat_left) {
        if (mods_off & MODS_SEQ)
            t->rat_left = 0;
        else
            seq_ratchet(t, period);
    }
}

static uint16_t midi_route = 32;
static uint32_t midi_route_key(void) { return (song.g[G_ROUTE] == 1) | (uint32_t)midi_pch << 1; }
static int midi_in_block(uint32_t ch)
{
    return song.g[G_ROUTE] != 1 && midi_part_of(ch) >= 0;
}
static track_t *midi_track(uint32_t ch)
{
    return midi_in_block(ch) ? &trk : TSEL;
}

#include "midi_control.c"
#include "midi_clock.c"

static __attribute__((noinline)) void cin_begin(void)
{
    cin_total = cin_left = (uint8_t)(4u * cin_bars);
    cin_pos = 0;
    memset(&cin_n, 0, sizeof cin_n);
    click_req = 2;
}
static __attribute__((noinline)) void cin_block(uint32_t n)
{
    uint32_t b = click_beat_len();
    cin_pos += n;
    if (cin_pos < b)
        return;
    cin_pos -= b;
    cin_pos = cin_pos < b ? cin_pos : 0u;
    if (--cin_left) {
        click_req = (uint8_t)((cin_total - cin_left) % 4u ? 1u : 2u);
        return;
    }
    seq_start();
    cin_flush = 1;
}
static __attribute__((noinline)) void cin_record(void)
{
    uint32_t k;
    cin_flush = 0;
    {
        track_t *t = &trk;
        for (k = 0; k < cin_n; k++)
            if (rec_on(t)) {
                rec_note(t, cin_note[k], cin_vel[k]);
                if ((cin_up >> k) & 1u)
                    rec_release(t, cin_note[k]);
            }
        cin_n = 0;
    }
}
static void click_tick(uint32_t adv)
{
    uint32_t p = div_samples(2), beat = 0;
    if (clk_pos == CLK_START) {
        clk_pos = 0;
        clk_step = 0;
        beat = 2;
    } else {
        clk_pos += adv;
        while (clk_pos >= p) {
            clk_pos -= p;
            clk_step = (clk_step + 1u) & 15u;
            if (!(clk_step & 3u))
                beat = clk_step ? 1u : 2u;
        }
    }
    if (beat && click_wanted())
        click_req = (uint8_t)beat;
}
static int32_t click_beat_now(void)
{
    if (cin_left)
        return (int32_t)((uint32_t)(cin_total - cin_left) % 4u);
    if (!song.playing)
        return -1;
    return clk_pos == CLK_START ? 0 : (int32_t)(clk_step >> 2);
}

static __attribute__((noinline)) void stop_all(void)
{
    uint32_t k, ch;
    seq_stop();
#if LRRY_FX_SENDS
    snd_panic = 1;
#endif
    {
        track_t *t = &trk;
        midi_forget_track();
        if (t->atg_lat)
            atg_release(t);
        trk_all_off(t);
        for (k = 0; k < NVOICE; k++)
            if (t->v[k].active)
                voice_kill(&t->v[k]);
        t->nheld = 0;
        t->arp_phys = 0;
        t->arp_idx = 0;
        arp_forget(t);
        t->seq_n = t->seq_hold = t->slide_glide = t->rat_left = 0;
    }
    memset(kb_chn, 0, sizeof kb_chn);
    kb_mo = 0;
    memset(kb_sw, 0, sizeof kb_sw);
    memset(mchord, 0, sizeof mchord);
    {
        ch = trk_midi_ch();
        midi_out_event(0x0Bu | (0xB0u | ch) << 8 | 120u << 16);
        midi_out_event(0x0Bu | (0xB0u | ch) << 8 | 123u << 16);
    }
}

#ifndef MIDI_DRAIN
#define MIDI_DRAIN 16u
#endif
#define MIDI_TAKEN 0u
static int midi_all_off(uint32_t pkt)
{
    uint32_t d1 = (pkt >> 16) & 0x7Fu;
    return ((pkt >> 8) & 0xF0u) == 0xB0u && (d1 == 123u || d1 == 120u);
}
static void midi_in_take(uint32_t at)
{
    uint32_t pkt = midi_in_q[at], status = (pkt >> 8) & 0xFFu;
    uint32_t source = midi_in_source[at] ? midi_in_source[at] : 1u, ms = midi_in_ms[at];
    if (pkt == MIDI_TAKEN)
        return;
    if (status >= 0xF8u) {
        if (song.g[G_CLOCK] == CLK_AUTO)
            clock_auto(source, status, ms);
        else if ((uint32_t)song.g[G_CLOCK] == source) {
            if (status == 0xF8u)
                midi_clock_pulse(ms);
            else
                midi_clock_transport(status, ms);
        }
    } else
        midi_event(status & 0xF0u, status & 0x0Fu, (pkt >> 16) & 0x7Fu, (pkt >> 24) & 0x7Fu);
}

static __attribute__((noinline)) void strum_block(void)
{
    uint32_t k, f;
    for (k = 0; k < 27u; k++) {
        if (kb_sw[k] && !--kb_sw[k]) {
            track_t *t = &trk;
            in_key = (uint8_t)(k + 1u);
            in_root = kb_note[k];
            do {
                key_tone(k, t, kb_chn[k], kb_svel[k]);
                kb_chn[k]++;
                kb_sw[k] = (uint8_t)(kb_chn[k] < kb_ctot[k] ? strum_blocks(t) : 0u);
            } while (!kb_sw[k] && kb_chn[k] < kb_ctot[k]);
            in_key = 0;
        }
    }
    for (f = 0; f < MCHORD_N; f++) {
        mchord_t *m = &mchord[f];
        if (m->id && m->wait && !--m->wait) {
            do {
                mchord_tone(m, m->n);
                m->wait = (uint8_t)(m->n < m->tot ? strum_blocks(&trk) : 0u);
            } while (!m->wait && m->n < m->tot);
        }
    }
}

static void events_block(uint32_t n)
{
    uint32_t i, pr, pk, seq_n = n, arp_n = n, arp_gate = n;
    uint32_t clock_mode;
    if (midi_clock.mode != (uint32_t)song.g[G_CLOCK])
        clock_choice((uint32_t)song.g[G_CLOCK]);
    clock_mode = clock_src();
    if (cin_left && !clock_mode)
        cin_block(n);
    if (transport_req == 1u) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);
        else if (cin_left)
            ;
        else if (cin_bars && song.rec && !song.playing)
            cin_begin();
        else
            seq_start();
        transport_req = 0;
    } else if (transport_req == 2u) {
        if (clock_mode)
            midi_clock.stopped = 1;
        seq_stop();
        transport_req = 0;
    } else if (transport_req == 4u) {
        stop_all();
        transport_req = 0;
    } else if (transport_req == 3u) {
        if (!clock_mode) {
            seq_stop();
            seq_start();
        }
        transport_req = 0;
    }
    if (midi_route != (uint16_t)midi_route_key()) {
        midi_route = (uint16_t)midi_route_key();
        if (!(midi_route & 1u))
            midi_route_block();
    }
    pr = panic_req;
    pk = panic_keep;
    panic_req = 0;
    panic_keep = 0;
    if (midi_in_overflow) {
        mi_r = mi_w;
        memset(midi_sel_on, 0, sizeof midi_sel_on);
        memset(midi_ch, 0, sizeof midi_ch);
        memset(midi_morph_fired, 0, sizeof midi_morph_fired);
        memset(&midi_owners, 0, sizeof midi_owners);
        memset(mchord, 0, sizeof mchord);
        midi_hint = 0;
        {
            trk.rh_n = trk.rskip_n = 0;
            trk.seq_n = trk.seq_hold = trk.slide_glide = trk.rat_left = 0;
        }
        pr |= 1u;
        pk = 0;
        RING_PUBLISH();
        midi_in_overflow = 0;
    }
    {
        track_t *t = &trk;
        if (pr & 1u) {
            midi_forget_track();
            strum_forget();
            trk_all_off(t);
            t->m_cycle = t->m_env = t->m_env2 = 0;
            if ((pk & 1u) && (mods_keep & MODK_ARP) && arp_mode(t)) {
                mo_flush(t);
                t->arp_note = t->arp_ch[0] = t->arp_ch[1] = t->arp_ch[2] = 0;
                t->atg_note = t->atg_vel = t->atg_lat = 0;
            } else {
                t->nheld = 0;
                t->arp_phys = 0;
                arp_forget(t);
            }
        }
        int32_t am = arp_mode(t), ah = arp_hold(t);
        if (t->aholdp == 2 && ah != 2 && !t->armp) {
            uint32_t j;
            for (j = 0; j < t->nheld; j++)
                trk_note_off(t, t->held[j]);
            t->nheld = 0;
        }
        if (ah == 2 && t->aholdp == 2 && t->armp != am) {
            uint32_t j;
            if (am)
                for (j = 0; j < t->nheld; j++)
                    trk_note_off(t, t->held[j]);
            else {
                if (t->atg_lat)
                    atg_release(t);
                if (t->arp_note)
                    arp_silence(t);
                for (j = 0; j < t->nheld; j++)
                    trk_note_on(t, t->held[j], 100);
            }
        }
        if ((t->armp && !am && ah != 2) || (t->aholdp && !ah && !t->arp_phys)) {
            if (t->atg_lat)
                atg_release(t);
            t->nheld = 0;
            if (!am)
                t->arp_phys = 0;
            if (t->arp_note)
                arp_silence(t);
        }
        t->armp = (int16_t)am;
        t->aholdp = (int16_t)ah;
    }
    vs_block();
    strum_block();
    keyboard_block();
    {
        uint32_t w = mi_w, end = w - mi_r > MIDI_DRAIN ? mi_r + MIDI_DRAIN : w, j;
        for (j = end; j != w; j++)
            if (midi_all_off(midi_in_q[j % MQ]))
                end = j + 1u;
        while (mi_r != end)
            midi_in_take(mi_r++ % MQ);
        for (j = mi_r; j != w; j++)
            if (((midi_in_q[j % MQ] >> 8) & 0xFFu) >= 0xF8u) {
                midi_in_take(j % MQ);
                midi_in_q[j % MQ] = MIDI_TAKEN;
            }
    }
    if (song.g[G_CLOCK] == CLK_AUTO && midi_clock.lock && (int32_t)(fm1_ms - midi_clock.last_ms) >= (int32_t)AUTO_DROP_MS)
        clock_unlock();
    clock_mode = clock_src();
    if (clock_mode) {
        uint32_t fixed = song.g[G_CLOCK] != CLK_AUTO;
        seq_n = arp_n = 0;
        if (song.playing) {
            uint32_t last = midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms;
            if (fixed && fm1_ms - last > 500u) {
                seq_stop();
                midi_clock.tempo_valid = 0;
            } else
                seq_n = arp_n = arp_gate = midi_clock_advance(fm1_ms);
        } else if (!midi_clock.stopped && midi_clock.have_pulse) {
            if (fixed && (int32_t)(fm1_ms - midi_clock.last_ms) > 500) {
                midi_clock.have_pulse = 0;
                midi_clock.pos = midi_clock.rendered = midi_clock.rem = 0;
            } else
                arp_n = arp_gate = midi_clock_advance(fm1_ms);
        }
    }
    if (aud_req)
        seq_audition();
    {
        seq_tick(&trk, seq_n);
}
    if (cin_flush)
        cin_record();
    if (song.playing)
        click_tick(seq_n);
    {
arp_step(&trk, arp_n, arp_gate);
}
    beat_pos += arp_n;
    if (beat_pos >= beat_samples()) {
        beat_pos -= beat_samples();
        beat_pos = beat_pos < beat_samples() ? beat_pos : 0u;
        beat_n = (beat_n + 1u) & 3u;
    }
    if (song.playing)
        song.tick++;
}
