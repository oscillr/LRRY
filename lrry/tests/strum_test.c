/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY 1.1 item 144: STRUM (the CHORD page's K3, ext slot X27; chord.c strum_acts / strum_blocks, seq.c key_on / strum_block, midi_control.c midi_play)
 * and the NOTE-START STAGGER (voice.c trk_note_on_1 / vs_block / vs_cancel: at most VS_MAX new voices a POLY part starts in one block), through the real
 * keyboard, MIDI IN, arp, HOLD and voice code, one events_block (seq.c) a block as the audio interrupt runs it:
 *   STRUM: the tones start low to high exactly STRUM apart (in blocks of CTL samples), the lowest with the key; 0 = OFF plays as before; the range and
 *          its blocks; MIDI OUT follows the tones; a release before a tone's turn cancels it (keys and MIDI), nothing stuck; a MIDI
 *          sustain pedal holds the strum on; HOLD ALL latches what started; ARP on / MONO / LEGATO / CHRD OFF: no strum and the card hidden;
 *          a panic / STOP ALL forgets the waiting tones; the card says OFF at 0, the MIDI map can reach it.
 *   STAGGER: a single key starts in its own block; a pair at once; a third tone (a triad's top) one block late; a fourth one block late too; a re-strike of sounding notes at once; 8 MIDI notes in one block start 2 + 2 + 2 + 2;
 *          a note-off of a held-back note cancels it; MONO is never held back; STOP ALL empties the queue;
 *          stealing at more notes than voices leaves nothing stuck.
 *   A random walk of presses, releases, MIDI notes, the pedal, HOLD, ARP, voice modes, STRUM values, then everything let go: no voice
 *          left with its gate open, no tone waiting, the queues empty.
 * host_tests.sh "strum". */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

#define K_C4 7u                                   /* keys from F3 (0): C4 7, D4 9, E4 11, G4 14 */
#define K_E4 11u
#define K_G4 14u

static int gate_note(const track_t *t, uint32_t note)
{
    for (uint32_t i = 0; i < NVOICE; i++) if (t->v[i].active && t->v[i].gate && t->v[i].note == note) return 1;
    return 0;
}
static uint32_t ngated(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate;
    return n;
}
static void blk(uint32_t n) { while (n--) events_block(CTL); }
static void silence(void)                         /* every voice faded out (a ringing note played again is a re-strike: never held back) */
{
    uint32_t p, i;
    for (i = 0; i < NVOICE; i++)
        if (trk.v[i].active)
            voice_kill(&trk.v[i]);
}
static void kpress(uint32_t k) { fm1_in.notes |= 1u << k; host_notes |= 1u << k; events_block(CTL); }
static void krelease(uint32_t k) { fm1_in.notes &= ~(1u << k); host_notes &= ~(1u << k); events_block(CTL); }
static void mq(uint32_t st, uint32_t d1, uint32_t d2) { midi_enqueue(st >> 4 | st << 8 | d1 << 16 | d2 << 24, 1); }
static void midi(uint32_t st, uint32_t d1, uint32_t d2) { mq(st, d1, d2); events_block(CTL); }
static uint32_t mo_ons(uint32_t from, uint32_t *notes)   /* note-ons in MIDI OUT since from, their notes in order */
{
    uint32_t n = 0, i;
    for (i = from; i != mo_w; i++) {
        uint32_t e = midi_out_q[i % NELEM(midi_out_q)];
        if ((e & 0xFFu) == 0x09u && ((e >> 24) & 0x7Fu))
            notes[n++ % 16u] = (e >> 16) & 0x7Fu;
    }
    return n;
}
static uint32_t mo_offs(uint32_t from)
{
    uint32_t n = 0, i;
    for (i = from; i != mo_w; i++) {
        uint32_t e = midi_out_q[i % NELEM(midi_out_q)];
        n += (e & 0xFFu) == 0x08u || ((e & 0xFFu) == 0x09u && !((e >> 24) & 0x7Fu));
    }
    return n;
}
static int quiet(void)                            /* nothing sounding with its gate open, nothing waiting */
{
    uint32_t p, k, f, w = 0;
    w |= ngated(&trk) | vs_qn;
    for (k = 0; k < 27u; k++)
        w |= kb_sw[k] | kb_chn[k];
    for (f = 0; f < MCHORD_N; f++)
        w |= mchord[f].id;
    return !w;
}
static void reset(void)
{
    uint32_t p;
    ui_power_on();
    fm1_in.notes = kb_prev = 0; host_notes = 0; mo_w = mo_r = 0; usb.config = 1;
    track_t *t = &trk;
    t->p[P_TRANS] = 0; t->p[P_VOICE] = V_POLY; t->p[P_CHRD] = CH_OFF; t->p[P_VOIC] = VC_CLOSE; t->p[P_AMODE] = 0; t->p[P_AHOLD] = 0;
    t->p[P_SUS] = 127; t->p[P_MUTE] = 0;
    XV(t, X_STRUM) = 0;
    scale_g = 0; root_g = 0; offscale_g = OS_PLAY; song.octave = 0;
    blk(8);
    XV(&trk, X_STRUM) = 0, trk.p[P_CHRD] = CH_OFF, trk.p[P_AMODE] = 0, trk.p[P_VOICE] = V_POLY;   /* (a preset's own keys / arp, if any) */
}
/* the block (0 = the press's) each note of want[] first sounds, within `blocks` blocks after a press of key k / a MIDI note-on (k >= 27: note k - 27 on part p's channel) */
static void when(track_t *t, uint32_t k, const uint8_t *want, uint32_t n, uint32_t blocks, int32_t *at)
{
    uint32_t b, i;
    for (i = 0; i < n; i++) at[i] = -1;
    if (k < 27u) kpress(k); else midi(0x90u | trk_midi_ch(), k - 27u, 100);
    for (b = 0; b <= blocks; b++) {
        for (i = 0; i < n; i++)
            if (at[i] < 0 && gate_note(t, want[i])) at[i] = (int32_t)b;
        events_block(CTL);
    }
}

static int strum(void)
{
    int bad = 0, ok;
    track_t *t = &trk;
    static const uint8_t CM7[4] = {60, 64, 67, 71};
    int32_t at[4];
    uint32_t m0, nn[16], i, sb;
    reset();
    /* the range, the steps, the blocks */
    bad += check("STRUM: slot X27, F_INT 0..100 ms, default 0 (OFF), on the CHORD page as K3, learnable like CHRD / VOIC",
                 X_STRUM == 27 && str_eq(XTP[X_STRUM].label, "STRUM") && XTP[X_STRUM].fmt == F_INT && XTP[X_STRUM].min == 0 && XTP[X_STRUM].max == 100 &&
                 XTP[X_STRUM].def == 0 && str_eq(XTP[X_STRUM].unit, "ms") && xb_def(X_STRUM) == 64u && map_code_ok(XW_BASE + X_STRUM) && map_code_ok(P_CHRD));
    {
        const page_t *pg = 0;
        for (i = 0; i < NELEM(PAGES); i++) if (str_eq(PAGES[i].title, "CHORD")) pg = &PAGES[i];
        bad += check("  the CHORD page: K1 CHRD, K2 VOIC, K3 STRUM, K4 none", pg && pg->id[0] == P_CHRD && pg->id[1] == P_VOIC && pg->id[2] == XW_BASE + X_STRUM && pg->id[3] == 0xFF);
    }
    t->p[P_CHRD] = CH_MAJ7;
    midi_xv_set(t, X_STRUM, 127); ok = XV(t, X_STRUM) == 100;
    midi_xv_set(t, X_STRUM, 64); ok &= XV(t, X_STRUM) == 50;
    midi_xv_set(t, X_STRUM, 0); ok &= XV(t, X_STRUM) == 0;
    {
        map_info_t mi;
        
        map_target_info(XW_BASE + X_STRUM, t, &mi);
        ok &= mi.kind == MAP_K_CONTINUOUS && mi.saved == MAP_S_PATCH && !mi.inert;
        t->p[P_AMODE] = 1; map_target_info(XW_BASE + X_STRUM, t, &mi); ok &= mi.inert; t->p[P_AMODE] = 0;
    }
    bad += check("  a CC on STRUM: 0..127 over 0..100 ms (127 -> 100, 64 -> 50); the map says continuous, saved with the patch, inert while the arp plays", ok);
    XV(t, X_STRUM) = 1; ok = strum_blocks(t) == 1u;
    XV(t, X_STRUM) = 10; ok &= strum_blocks(t) == 14u;      /* 10 ms x 44100 / 32 = 13.8 */
    XV(t, X_STRUM) = 100; ok &= strum_blocks(t) == 138u;
    XV(t, X_STRUM) = 0; ok &= strum_blocks(t) == 0u;
    XV(t, X_STRUM) = 127; ok &= strum_blocks(t) == 138u;    /* (a stored value past the range: 100 ms) */
    XV(t, X_STRUM) = -3; ok &= strum_blocks(t) == 0u;
    bad += check("  blocks between tones: 1 ms 1, 10 ms 14, 100 ms 138 (0.725 ms a block); 0 and below OFF; above 100 as 100", ok);
    /* timing */
    XV(t, X_STRUM) = 10; sb = strum_blocks(t);
    m0 = mo_w;
    when(t, K_C4, CM7, 4, 4 * sb, at);
    bad += check("CMAJ7, STRUM 10 ms: C at the press, E G B 14, 28, 42 blocks later (10.2 ms apart), low to high",
                 at[0] == 0 && at[1] == (int32_t)sb && at[2] == 2 * (int32_t)sb && at[3] == 3 * (int32_t)sb);
    ok = mo_ons(m0, nn) == 4u && nn[0] == 60 && nn[1] == 64 && nn[2] == 67 && nn[3] == 71;
    bad += check("  MIDI OUT: the four note-ons in that order (each as its tone starts)", ok);
    m0 = mo_w;
    krelease(K_C4);
    bad += check("  release: all four end, four MIDI note-offs, nothing waits", !ngated(t) && mo_offs(m0) == 4u && quiet());
    XV(t, X_STRUM) = 0;
    silence();
    when(t, K_C4, CM7, 4, 4, at);
    bad += check("STRUM OFF: as before (from silence the third and fourth tone one block late: the voices' start limit of VS_MAX a block, below)", at[0] == 0 && at[1] == 1 / (int32_t)VS_MAX && at[2] == 2 / (int32_t)VS_MAX && at[3] == 3 / (int32_t)VS_MAX);
    krelease(K_C4);
    /* cancel */
    XV(t, X_STRUM) = 20; sb = strum_blocks(t);
    m0 = mo_w;
    kpress(K_C4);
    blk(sb + 1u);
    ok = ngated(t) == 2u && gate_note(t, 60) && gate_note(t, 64);
    krelease(K_C4);
    blk(4u * sb);
    bad += check("released after two tones: those two end, the other two never start; MIDI OUT 2 on / 2 off", ok && !ngated(t) && quiet() && mo_ons(m0, nn) == 2u && mo_offs(m0) == 2u);
    kpress(K_C4); krelease(K_C4); blk(4u * sb);
    bad += check("  a tap shorter than one step: the lowest tone only, ended", !ngated(t) && quiet());
    /* STRUM changed while it runs, two keys strumming at once */
    XV(t, X_STRUM) = 30; sb = strum_blocks(t);
    kpress(K_C4); blk(2);
    XV(t, X_STRUM) = 0; blk(sb);
    bad += check("STRUM turned to OFF while a chord waits: the rest start at once at the next step", ngated(t) == 4u);
    krelease(K_C4);
    XV(t, X_STRUM) = 5; sb = strum_blocks(t);
    t->p[P_CHRD] = CH_MAJ;
    kpress(K_C4); kpress(K_G4);                     /* C E G and G B D: G shared */
    blk(3u * sb);
    ok = gate_note(t, 60) && gate_note(t, 64) && gate_note(t, 67) && gate_note(t, 71) && gate_note(t, 74) && ngated(t) == 5u;
    krelease(K_C4);
    ok &= !gate_note(t, 60) && !gate_note(t, 64) && gate_note(t, 67) && gate_note(t, 71);
    krelease(K_G4); blk(2);
    bad += check("two strummed chords sharing G: G sounds once, the C chord's release leaves G B D, then all end", ok && quiet());
    return bad;
}

static int strum_midi_hold(void)
{
    int bad = 0, ok;
    track_t *t = &trk;
    static const uint8_t CMAJ[3] = {60, 64, 67};
    int32_t at[4];
    uint32_t sb, f, n;
    reset();
    t->p[P_CHRD] = CH_MAJ; XV(t, X_STRUM) = 10; sb = strum_blocks(t);
    when(t, 27u + 60u, CMAJ, 3, 3 * sb, at);
    bad += check("MIDI IN note C: its chord strummed as a key's (0, 14, 28 blocks)", at[0] == 0 && at[1] == (int32_t)sb && at[2] == 2 * (int32_t)sb);
    midi(0x80, 60, 0);
    bad += check("  its note-off ends the three, the chord table empty", !ngated(t) && quiet());
    midi(0x90, 60, 100); blk(sb);
    ok = ngated(t) == 2u;
    midi(0x80, 60, 0); blk(3u * sb);
    bad += check("  a note-off after two tones: the third never starts, nothing stuck", ok && !ngated(t) && quiet());
    midi(0xB0, 64, 127);                           /* the sustain pedal */
    midi(0x90, 60, 100); midi(0x80, 60, 0);
    blk(3u * sb);
    ok = ngated(t) == 3u;
    midi(0xB0, 64, 0); blk(2);
    bad += check("  sustain pedal down: the note let go keeps strumming to its third tone; pedal up ends all", ok && !ngated(t) && quiet());
    /* HOLD ALL, the arp off: the keys latch */
    t->p[P_AHOLD] = 2;
    kpress(K_C4); blk(3u * sb); krelease(K_C4); blk(4);
    ok = ngated(t) == 3u;
    kpress(K_E4);
    ok &= !gate_note(t, 60) && !gate_note(t, 67) && gate_note(t, 64);
    blk(3u * sb); krelease(K_E4); blk(4);
    ok &= ngated(t) == 3u && gate_note(t, 64) && gate_note(t, 68) && gate_note(t, 71);
    bad += check("HOLD ALL: a strummed chord latches; the next key's chord replaces it (strummed too)", ok);
    t->p[P_AHOLD] = 0; blk(2);
    bad += check("  HOLD off: the latched chord ends", !ngated(t) && quiet());
    t->p[P_AHOLD] = 2;
    kpress(K_C4); blk(sb / 2u); krelease(K_C4); blk(3u * sb);
    ok = ngated(t) == 1u && gate_note(t, 60);
    t->p[P_AHOLD] = 0; blk(2);
    bad += check("  HOLD ALL, released before the second tone: the root alone latches, ends with HOLD off", ok && !ngated(t) && quiet());
    /* arp, mono: no strum, the card hidden */
    
    ok = !card_hidden_vp(&XV(t, X_STRUM));
    t->p[P_AMODE] = 1;                             /* UP */
    ok &= card_hidden_vp(&XV(t, X_STRUM)) && !strum_blocks(t);
    kpress(K_C4);
    ok &= t->nheld == 3u && !kb_sw[K_C4];
    krelease(K_C4); blk(2);
    t->p[P_AMODE] = 0;
    bad += check("ARP on: STRUM does nothing (the arp holds the three at once), its card hidden", ok && quiet());
    mods_off = MODS_ARP;
    bad += check("  MODULES ARP OFF: the keys play the chord again, STRUM acts and shows", (t->p[P_AMODE] = 1, !card_hidden_vp(&XV(t, X_STRUM)) && strum_blocks(t) == sb));
    mods_off = 0; t->p[P_AMODE] = 0;
    for (n = V_MONO; n <= V_LEGATO; n++) {
        t->p[P_VOICE] = (int16_t)n;
        ok = card_hidden_vp(&XV(t, X_STRUM)) && !strum_blocks(t);
        kpress(K_C4); blk(3u * sb);
        ok &= gate_note(t, 60) && !gate_note(t, 64) && !kb_sw[K_C4];
        krelease(K_C4); blk(2);
        bad += check(n == V_MONO ? "MONO: the root alone, no strum, card hidden; released clean" : "LEGATO: the same",
                     ok && !ngated(t) && quiet());
    }
    t->p[P_VOICE] = V_POLY;
    t->p[P_CHRD] = CH_OFF;
    bad += check("CHRD OFF: the card hidden", card_hidden_vp(&XV(t, X_STRUM)));
    t->p[P_CHRD] = CH_MAJ;
    /* the card's text */
    {
        char val[PV_LEN];
        const char *u;
        param_format(&XTP[X_STRUM], 25, val, &u);
        bad += check("  the card: '25' 'ms' (0 says OFF: ui_draw.c)", str_eq(val, "25") && str_eq(u, "ms"));
    }
    /* the panics */
    kpress(K_C4); blk(1);
    transport_req = 4; blk(3u * sb);               /* STOP ALL */
    ok = !ngated(t) && !kb_sw[K_C4];
    krelease(K_C4); blk(2);
    bad += check("STOP ALL while a chord strums: the same", ok && quiet());
    kpress(K_C4); blk(1);
    panic_req = 1; blk(3u * sb);                   /* a sound load's panic of part 1 */
    ok = !ngated(t) && !kb_sw[K_C4];
    krelease(K_C4); blk(2);
    bad += check("a sound load (panic of the part) while a chord strums: the same", ok && quiet());
    midi(0x90, 60, 100); blk(1);
    midi(0xB0, 123, 0); blk(3u * sb);              /* All Notes Off */
    for (f = 0, ok = 1; f < MCHORD_N; f++) ok &= !mchord[f].id;
    bad += check("  MIDI All Notes Off while a MIDI chord strums: forgotten", ok && !ngated(t));
    return bad;
}

static int stagger(void)
{
    int bad = 0, ok;
    track_t *t = &trk;
    uint32_t i, h0;
    reset();
    kpress(K_C4);
    bad += check("STAGGER: a single key starts in its own block (no added latency)", gate_note(t, 60));
    krelease(K_C4);
    t->p[P_CHRD] = CH_MAJ;
    silence();
    kpress(K_C4);
    ok = ngated(t) == VS_MAX;
    blk(3);
    bad += check("  a triad: VS_MAX voices in the key's block, one more each block (0.73 ms) after", ok && ngated(t) == 3u);
    krelease(K_C4);
    t->p[P_CHRD] = CH_MAJ7;
    silence();
    kpress(K_C4);
    ok = ngated(t) == VS_MAX && !gate_note(t, 71);
    blk(4);
    bad += check("  a four-note chord: VS_MAX voices at once, one more each block (0.73 ms) after", ok && ngated(t) == 4u);
    for (i = 0; i < 4u; i++) trk_note_on(t, 60u + (i == 3u ? 11u : 4u * i - (i == 2u ? 1u : 0u)), 90);   /* the same four again, sounding: a re-strike */
    bad += check("  a re-strike of the four sounding notes (an arp / sequencer step on a held chord): all at once, nothing held back", !vs_qn && ngated(t) == 4u);
    krelease(K_C4); blk(1);
    t->p[P_CHRD] = CH_OFF;
    silence();
    for (i = 0; i < 8u; i++) mq(0x90, 48u + 3u * i, 100);   /* 8 notes in one block */
    h0 = vs_held;
    for (i = 0, ok = 1; i < 8u; i++) { blk(1); ok &= ngated(t) == (i + 1u) * VS_MAX && !(ngated(t) > 8u); }
    ok &= !vs_qn;
    bad += check("8 MIDI notes in one block: they start VS_MAX a block (the last 7 blocks late), the rest held back", ok && vs_held - h0 == 8u - VS_MAX);
    for (i = 0; i < 8u; i++) mq(0x80, 48u + 3u * i, 0);
    blk(2);
    bad += check("  all eight end", !ngated(t) && quiet());
    silence();
    for (i = 0; i < 8u; i++) mq(0x90, 48u + 3u * i, 100);
    mq(0x80, 48u + 3u * 7u, 0);                     /* the eighth let go in the same block, before its turn */
    blk(10);
    bad += check("a note-off of a held-back note cancels it: 7 sound, the eighth never", ngated(t) == 7u && !gate_note(t, 48 + 21) && !vs_qn);
    for (i = 0; i < 8u; i++) mq(0x80, 48u + 3u * i, 0);
    blk(2);
    silence();
    for (i = 0; i < 8u; i++) mq(0x90, 48u + 3u * i, 100);
    blk(1);
    transport_req = 4; blk(10);                     /* STOP ALL with the rest waiting */
    bad += check("STOP ALL empties the queue: nothing starts after it", !ngated(t) && !vs_qn);
    for (i = 0; i < 8u; i++) mq(0x80, 48u + 3u * i, 0);
    blk(2);
    t->p[P_VOICE] = V_MONO;
    for (i = 0; i < 6u; i++) mq(0x90, 60u + i, 100);
    blk(1);
    ok = gate_note(t, 65) && !vs_qn;
    for (i = 0; i < 6u; i++) mq(0x80, 60u + i, 0);
    blk(2);
    bad += check("MONO: never held back (the last of 6 notes sounds at once)", ok && !ngated(t));
    t->p[P_VOICE] = V_POLY;
    for (i = 0; i < 12u; i++) mq(0x90, 40u + 2u * i, 100);   /* more notes than voices: stealing */
    blk(14);
    ok = ngated(t) <= NVOICE && gate_note(t, 40 + 22) && !vs_qn;
    for (i = 0; i < 12u; i++) mq(0x80, 40u + 2u * i, 0);
    blk(2);
    bad += check("12 notes at once on the voices: the latest sound (stealing as ever), all end", ok && quiet());
    return bad;
}

/* the random walk: anything, then everything let go; nothing may stay */
static int walk(void)
{
    int bad = 0;
    uint32_t seed = 0x1447u, it, k, worst = 0, run;
    for (run = 0; run < 3u; run++) {
        reset();
        for (it = 0; it < 6000u; it++) {
            uint32_t r;
            seed = seed * 1664525u + 1013904223u;
            r = seed >> 8;
            switch (r % 16u) {
            case 0: case 1: case 2: case 3:
                k = (r >> 4) % 27u;
                fm1_in.notes ^= 1u << k; host_notes = fm1_in.notes;
                break;
            case 4: case 5:
                mq((r & 0x100u ? 0x90u : 0x80u), 40u + (r >> 10) % 40u, 90);
                break;
            case 6: mq(0xB0u, 64, (r >> 10) & 1u ? 127u : 0u); break;
            case 7: XV(&trk, X_STRUM) = (int16_t)((r >> 6) % 4u == 0u ? 0 : (r >> 8) % 30u); break;
            case 8: trk.p[P_CHRD] = (int16_t)((r >> 6) % 10u); break;
            case 9: if ((r >> 6) % 8u == 0u) trk.p[P_VOICE] = (int16_t)((r >> 7) % 3u); break;
            case 10: if ((r >> 6) % 6u == 0u) trk.p[P_AHOLD] = (int16_t)((r >> 7) % 3u); break;
            case 11: if ((r >> 6) % 8u == 0u) trk.p[P_AMODE] = (int16_t)((r >> 7) % 3u); break;
            case 14: if ((r >> 6) % 4u == 0u) {     /* a burst: 4..9 MIDI note-ons (or offs) in one block */
                    uint32_t j, nb = 4u + (r >> 8) % 6u;
                    for (j = 0; j < nb; j++) mq((r & 0x10u ? 0x90u : 0x80u), 40u + ((r >> 10) + 5u * j) % 40u, 90);
                } break;
            default: break;
            }
            events_block(CTL);
            {
                uint32_t q = vs_qn;
                worst = q > worst ? q : worst;
            }
        }
        /* let go of everything */
        fm1_in.notes = host_notes = 0;
        for (k = 0; k < 1u; k++) {
            mq(0xB0u | k, 64, 0);
            trk.p[P_AHOLD] = 0;
            trk.p[P_AMODE] = 0;
        }
        events_block(CTL);
        for (k = 40; k < 80u; k++) { mq(0x80, k, 0); events_block(CTL); }
        blk(400);
        bad += check(run == 0 ? "random walk 1 (6000 blocks: keys, MIDI, pedal, STRUM, CHRD, VOICE, HOLD, ARP), all let go: nothing sounds or waits" :
                     run == 1 ? "random walk 2: the same" : "random walk 3: the same", quiet());
        if (!quiet())
            printf("   left: %u gated, queue %u\n", ngated(&trk), vs_qn);
    }
    printf("   (the most note-ons held back at once in the walks: %u)\n", worst);
    return bad;
}

int main(void)
{
    int bad = strum() + strum_midi_hold() + stagger() + walk();
    printf("%s\n", bad ? "STRUM TEST FAILED" : "strum / stagger test passed");
    return bad != 0;
}
