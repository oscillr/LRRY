/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host-side render of L/RRY's sound (the voice, the matrix, the effects, the sequencer) to a WAV, for checking
 * sound without the unit. Same sources as the firmware, the one part (trk).
 *   build/host/hostsim SOUND OUT.wav     SOUND: an L/RRY sound number (sounds.c, 0..127)
 * env: SECS=n renders n s (the 2 s note pattern repeats), CHORD[=k] holds k keys (default 4, up to 8),
 * NOTE=k one key held, OCT=o, SENDS=c,d,r, PSET=id:v,..., PSWEEP=id:a:b, STEPS=n,n,... (a pattern, 0 = rest),
 * LEVEL=l (the TRIM), BENCH=1 prints the render time, VOICES=1 the most voices at once, OWNFX=1 the sound's own effect settings.
 * The other host tests include this file (with main renamed) for its helpers. */
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)
#define memset lrry_memset
#define memcpy lrry_memcpy
#define memcmp lrry_memcmp
#include "lrry_tables.h"
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
static struct { volatile uint32_t notes, buttons; } fm1_in;
#include "../firmware/src/core.h"
#if LRRY_TWOCORE                                       /* (only tests/twocore_sim.c builds the firmware with the second core's code) */
#include "twocore_hal_host.h"
#include "../firmware/src/twocore.c"
#endif
#include "../firmware/src/dsp.c"
#include "../firmware/src/sounds.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/morph.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
#include "../firmware/src/budget.c"
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#include "../firmware/src/usb.c"
#include "../firmware/src/midi_uart.c"                /* TRS MIDI IN: its parser (um_byte) feeds midi_in_q */
#include "../firmware/src/seq.c"
#define MIDI_NOTE_AT(ch, note) midi_note_get(ch, note)   /* a key's MIDI owner (track + 1, MIDI_PEDAL_NOTE): midi_control.c keeps 4 bits a key */
#define inst trk                        /* the part */

static void wav_hdr(FILE *f, uint32_t frames)
{
    uint32_t v;
    fwrite("RIFF", 1, 4, f); v = 36 + frames * 4; fwrite(&v, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f);
    uint16_t a = 1, ch = 2, ba = 4, bits = 16; uint32_t sr = FS, br = FS * 4;
    fwrite(&a, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
    fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); v = frames * 4; fwrite(&v, 4, 1, f);
}

static void wav_put(FILE *f, int32_t l, int32_t r)
{
    int16_t s[2] = {(int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l),
                    (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r)};
    fwrite(s, 2, 2, f);
}

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}
static void host_tracks_init(void)                /* as lrry_init: defaults, empty pattern */
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_RTYPE] = 0;                          /* ROOM: the renders (goldens) as before; HALL, the power-on default: reverb_test.c */
    for (i = 0; i < P_COUNT; i++)
        trk.p[i] = param_desc_of(i)->def;
    ext_defaults(&trk);
    for (i = 0; i < NSTEP; i++)
        trk.step[i].time = ST_REST;
    vs_qn = vs_n = 0;                             /* (nothing held back by the voices' start limit, as at power-on: .bss) */
    song.master_q12 = 4096;
}

/* L/RRY sound k (sounds.c) as ui.c apply_preset_to loads it: INIT (every parameter at its default), then its pairs,
 * the arp's and the chord keys' too (no UI here: nothing to lend them from) */
static void host_ds_load(track_t *t, uint32_t k)
{
    const ds_sound_t *s;
    uint32_t i;
    t->preset = (uint8_t)(DS_N ? k % DS_N : 0u);
    t->user = 0;
    s = ds_get(t->preset);
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = param_desc_of(i)->def;
    ext_defaults(t);
    if (s) {
        ds_put(s, t->p, 0);
        ds_put(s, t->p, 1);
        ds_put(s, t->p, 2);
    }
    {                                                    /* (2026-11-23: a sound written before the effect chain: its sends to MIXes, as the unit's load, ui.c apply_preset_to; the effect settings stay the rig's) */
        uint8_t fx[NFXP] = {0};
        fx_chain_conv(t->p, fx, (uint32_t)ds_fx(t->preset, fx));
    }
}

static void put_step(track_t *t, uint32_t i, uint32_t n, const uint8_t *notes, uint32_t time, uint32_t flags)
{
    step_t *s = &t->step[i];
    uint32_t k;
    s->n = (uint8_t)n;
    for (k = 0; k < 4u; k++)
        s->note[k] = k < n ? notes[k] : 0;
    s->time = (uint8_t)time;
    s->flags = (uint8_t)flags;
    s->vel = n ? 100 : 0;
}

static uint32_t busy_now(void)                   /* sounding voices (none fading after a block) */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].active;
    return n;
}

int main(int argc, char **argv)
{
    uint32_t snd = argc > 1 ? (uint32_t)atoi(argv[1]) : 0u;
    const char *out = argc > 2 ? argv[2] : "out.wav";
    uint32_t i, frames = FS * 2u, f, nk = 0;
    clock_t c0;
    FILE *w = fopen(out, "wb");
    if (!w)
        return 1;
    if (getenv("SECS"))
        frames = FS * (uint32_t)atoi(getenv("SECS"));
    if (getenv("CHORD"))
        nk = atoi(getenv("CHORD")) > 4 ? (uint32_t)atoi(getenv("CHORD")) : 4u;
    host_tracks_init();
    host_ds_load(&inst, snd);
    if (getenv("OWNFX")) {                               /* OWNFX=1 (2026-12-02): the sound's own effect settings (REVERB TYPE, DELAY MODE, .., BASS MONO, WIDTH), as the unit loads them */
        uint8_t fxb[NFXP] = {0};
        uint32_t q;
        if (ds_fx(inst.preset, fxb))
            for (q = 0; q < NFXP; q++) {
                if (FXP_ID[q] == G_BM)
                    bm_sel = fxb[q];
                else if (FXP_ID[q] == G_WD)
                    wd_sel = fxb[q];
                else if (FXP_ID[q] != G_DMIX)
                    song.g[FXP_ID[q]] = (int16_t)param_fit(&GP[FXP_ID[q]], fxb[q]);
            }
    }
    if (getenv("BM"))                                    /* BM=n (2026-12-04, the stereo check): BASS MONO 0 OFF .. BM_N, over the sound's own */
        bm_sel = (uint8_t)atoi(getenv("BM"));
    if (getenv("WD"))                                    /* WD=n: STEREO WIDTH 0..200 %, over the sound's own */
        wd_sel = (uint8_t)atoi(getenv("WD"));
    if (getenv("SENDS"))                                 /* SENDS=chorus,delay,reverb */
        sscanf(getenv("SENDS"), "%hd,%hd,%hd", &inst.p[P_CHOR], &inst.p[P_DLY], &inst.p[P_REV]);
    if (getenv("OCT"))                                   /* OCT=o: keyboard octave shift (key 7 = C4 + 12 o) */
        song.octave = (int8_t)atoi(getenv("OCT"));
    if (getenv("PSET")) {                               /* PSET=id:value,... (parameter ids) */
        const char *s = getenv("PSET");
        int id, val, k;
        while (sscanf(s, "%d:%d%n", &id, &val, &k) == 2) {
            if (id >= 0 && id < P_COUNT)
                inst.p[id] = (int16_t)val;
            s += k;
            if (*s == ',')
                s++;
        }
    }
    if (getenv("XSET")) {                               /* XSET=slot:value,... (the extension slots, ext.h X_*: X_ROUTE is 0, the LAYOUT) */
        const char *s = getenv("XSET");
        int id, val, k;
        while (sscanf(s, "%d:%d%n", &id, &val, &k) == 2) {
            if (id >= 0 && id < NX)
                XV(&inst, id) = (int16_t)val;
            s += k;
            if (*s == ',')
                s++;
        }
    }
    if (getenv("STEPS")) {                              /* STEPS=n,n,...: a pattern (0 = rest) played by the sequencer */
        const char *s = getenv("STEPS");
        int nt, k, c = 0;
        while (c < NSTEP && sscanf(s, "%d%n", &nt, &k) == 1) {
            uint8_t u = (uint8_t)nt;
            put_step(&inst, (uint32_t)c++, nt ? 1u : 0u, &u, nt ? ST_NOTE : ST_REST, 0);
            s += k;
            if (*s == ',')
                s++;
        }
        inst.p[P_SLEN] = (int16_t)c;
        transport_req = 1;
    }
    wav_hdr(w, frames);
    c0 = clock();
    for (f = 0; f < frames; f += CTL) {
        int32_t o[2 * CTL];
        uint32_t fp = f % (2u * FS);    /* position in the repeating 2 s pattern */
        {   /* C4 0.1-0.5 s, E4 0.45-0.8 s (overlap: legato / steal), G4 0.9-1.2 s */
            uint32_t n = 0;
            if (fp > FS / 10 && fp < FS / 2) n |= 1u << 7;
            if (fp > FS * 45 / 100 && fp < FS * 8 / 10) n |= 1u << 11;
            if (fp > FS * 9 / 10 && fp < FS * 12 / 10) n |= 1u << 14;
            fm1_in.notes = getenv("STEPS") ? 0u : n;   /* STEPS: only the sequencer plays */
        }
        if (nk) {                       /* keys held 0.1-1.5 s (C E G B, then D F A C) */
            static const uint8_t K[8] = {7, 11, 14, 18, 9, 12, 16, 19};
            uint32_t n = 0, k;
            for (k = 0; k < nk && k < 8u; k++)
                n |= 1u << K[k];
            fm1_in.notes = (fp > FS / 10 && fp < FS * 3 / 2) ? n : 0;
        }
        if (getenv("CKEYS")) {          /* CKEYS=k,k,..: these keys held 0.1 .. 1.5 s (2026-12-04, the IRIS SCAN click: the bench's D3 F3 A3 C4 = 9,12,16,19 with OCT=-1) */
            const char *s = getenv("CKEYS");
            uint32_t n = 0;
            int k, c;
            while (sscanf(s, "%d%n", &k, &c) == 1) {
                if (k >= 0 && k < 32)
                    n |= 1u << k;
                s += c;
                if (*s == ',')
                    s++;
            }
            fm1_in.notes = (f > FS / 10 && f < FS * 3 / 2) ? n : 0;
        }
        if (getenv("LEVEL"))
            inst.p[P_TRIM] = (int16_t)atoi(getenv("LEVEL"));
        if (getenv("NOTE"))             /* NOTE=k: one key (7 = C4, see OCT) held to 0.5 s before the end */
            fm1_in.notes = (f > FS / 20 && f + FS / 2 < frames) ? 1u << atoi(getenv("NOTE")) : 0;
        if (getenv("PSWEEP")) {         /* PSWEEP=id:from:to: a parameter from .. to over the render */
            int id, a, b;
            if (sscanf(getenv("PSWEEP"), "%d:%d:%d", &id, &a, &b) == 3 && id >= 0 && id < P_COUNT)
                inst.p[id] = (int16_t)(a + (int64_t)(b - a) * f / frames);
        }
        if (getenv("PSTEP")) {          /* PSTEP=secs/id:cc,id:cc (2026-12-04, the IRIS SCAN click): at secs, set each parameter as a CC of value cc would (midi_control.c midi_cc_set) */
            static int done;
            const char *s = getenv("PSTEP");
            double at = atof(s);
            if (!done && f >= (uint32_t)(at * FS) && (s = strchr(s, '/')) != 0) {
                int id, cc, k;
                s++;
                while (sscanf(s, "%d:%d%n", &id, &cc, &k) == 2) {
                    if (id >= 0 && id < P_COUNT) {
                        const param_desc_t *d = param_desc_of((uint32_t)id);
                        inst.p[id] = (int16_t)(d->min + (cc * (d->max - d->min) + 63) / 127);
                    }
                    s += k;
                    if (*s == ',')
                        s++;
                }
                done = 1;
            }
        }
        if (getenv("MRAMP")) {          /* MRAMP=t0:t1:from:to (2026-12-04, the IRIS SCAN click): the MORPH fader from .. to between t0 and t1 s, as MIDI CC 70 moves it (morph_do MQ_FADER) */
            double t0, t1, tn = (double)f / FS;
            int a, b;
            static int last = -1;
            if (sscanf(getenv("MRAMP"), "%lf:%lf:%d:%d", &t0, &t1, &a, &b) == 4 && tn >= t0 && t1 > t0) {
                int v = tn >= t1 ? b : a + (int)((b - a) * (tn - t0) / (t1 - t0));
                if (v != last)
                    (void)morph_do(MQ_FADER, (uint32_t)v), last = v;
            }
        }
        mix_block(o, CTL);
        {   /* VOICES=1: report the most voices active at once */
            static uint32_t vmax, hi;
            uint32_t k, a = 0;
            for (k = 0; k < NVOICE; k++)
                if (inst.v[k].active) {
                    a++;
                    hi |= 1u << k;
                }
            if (a > vmax)
                vmax = a;
            if (getenv("VOICES") && f + CTL >= frames)
                fprintf(stderr, "voices: at most %u active, slots used 0x%04X\n", vmax, hi);
        }
        for (i = 0; i < 2 * CTL; i++) {
            int16_t s = (int16_t)(o[i] > 32767 ? 32767 : o[i] < -32768 ? -32768 : o[i]);
            fwrite(&s, 2, 1, w);
        }
    }
    if (getenv("NOTES"))                                 /* NOTES=1 (2026-12-04): the screen's NOTES after the render and the VOICE mode (0 POLY 1 MONO 2 LEGATO 3 UNISON) */
        fprintf(stderr, "NOTES %u VOICE %d\n", (unsigned)trk_nvoice_shown(&trk), (int)trk.p[P_VOICE]);
    if (getenv("BENCH"))
        fprintf(stderr, "%.1f s audio in %.1f ms (%.2f %% of real time)\n", (double)frames / FS,
                (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC,
                (double)(clock() - c0) * 100.0 / CLOCKS_PER_SEC / ((double)frames / FS));
    fclose(w);
    return 0;
}
