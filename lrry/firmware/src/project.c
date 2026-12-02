/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Projects: the music as one record, for the autosave (OBJ_AUTOSAVE) and the editor's backup / restore of the music
 * (editor_backup.c id 0). *
 * Format 11 ("FUNB", FUN11), revision 6: 3840 bytes (a whole storage object, storage.c ST_PAYLOAD_MAX), little endian, parts A and B
 * only. From byte 0: the magic, the size, the 27 globals (int16), the selected part (62), the part count (63),
 * PROJ_PHYS (64), BASS MONO (65: 0 OFF, 1..11 the corner; 0.2.19, was reserved), P_COUNT (66), the revision PROJ_REV (67); from byte 68 per part its P_COUNT values (+64, a byte
 * each), then nx and nx extension slots (+64), End B (PROJ_REV 8: AMOUNT + 1, 0 = none; the 24-byte bitmap; a byte a value, up_xb.h), a reserved byte (0), the sound and 64 steps of 9 bytes (notes with the NUDGE in bit 7, time / count / flags, velocity with RATCH bit 0, two
 * reserved bytes written 0 and ignored, chance with RATCH bit 1); then the motion (388 bytes: 128 records), the 12-byte name and the FNV-1a hash
 * (the _Static_assert at proj_pack keeps it inside).
 *
 * L/RRY 0.2.14: a project loads only if it is exactly this format: the magic, the hash, P_COUNT (127) at byte 66 and PROJ_REV 3 at
 * byte 67 (CRUSH's BITS in INS A on the curve of ins_bits.h; the delay MODE of 0.2.16; 0.2.19's MIXER LEVEL and PATCH TRIM) must all match, the part count and PROJ_PHYS at bytes 63 / 64. Anything else, in
 * particular a project of firmware before 0.2.14 (FUN1 .. FUN10 of the original firmware, a FUN11 of L/RRY up to 0.2.13: revision 0, fewer
 * parameters), is no project: proj_import returns 0, the autosave is ignored at power-on, a backup restore is refused (rc 2) and
 * nothing is changed. Their readers (the formats' conversions, the mapping by parameter count, the CRUSH BITS and multimode filter
 * migrations) are gone.
 *
 * Built on the Mac too (tests/project_test.c, -DPROJ_HOST): the part above the #ifndef
 * PROJ_HOST needs core.h, and params.c (TP). */
#define PROJ_MAGIC 0x46554E42u                 /* "FUNB" (FUN11, L/RRY): parts A and B only */
#define PROJ_PHYS 2u                           /* project_t.phys, byte 64: always written 2, a project that says otherwise is not one */
#define PROJ_REV 8u                            /* byte 67: 8 = End B as its values (2026-11-18: per part, after the extension slots, AMOUNT + 1, the 24-byte bitmap, a byte a value; up_xb.h); every older revision is refused (no project before the alpha needs to load) */
#define PROJ_NAME_LEN 12u                      /* the name: the reserved tail's end */
typedef struct {                               /* one track */
    int16_t p[P_COUNT];
    int16_t x[NX];                             /* the extension slots (ext.h XV), -64 .. +127 */
    uint8_t preset;                            /* the sound the part came from (sounds.c) */
    step_t step[NSTEP];
} proj_trk_t;
#define PROJ_NTRK 1u                            /* the tracks the record stores (byte 63: always 1) */
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t res;                               /* byte 62 (was the selected track): reserved, written 0, ignored on read */
    uint8_t parts;                             /* PROJ_NTRK (always 1; a stored project that says another number is refused) */
    uint8_t phys;                              /* PROJ_PHYS (always) */
    uint8_t bm;                                /* byte 65: bit 0 = the chorus's HISS OFF (2026-11-23, core.h G_CHS; 0 in every older store: ON). Was BASS MONO (0.2.19 .. 0.2.23), then written 0 */
    proj_trk_t t[PROJ_NTRK];
    xb_endb_t endb[PROJ_NTRK];                    /* each shown part's End B (up_xb.h; amt 0: none) */
    motion_store_t motion;
    char name[PROJ_NAME_LEN];                  /* the project's name: upper-case ASCII 32..126, 0-padded; "" = none */
    uint32_t sum;
} project_t;
/* Format 11 from PROJ_REV 8, per part: P_COUNT values, nx (= NX when written), nx extension values (+64; a reader takes min(nx, NX) and gives the rest their defaults, and
 * skips the extra bytes of a newer firmware's longer list), End B (AMOUNT + 1, 24-byte bitmap, a byte a value: up_xb.h), then a reserved byte (0), the sound and the steps. */
/* Serialized: params are biased bytes, steps pack n/time/flags. The reserved tail is zero and covered by the hash. The tail's last
 * 12 bytes (PROJ_NAME_OFF, just before the hash) are the project's name: ASCII 32..126 (upper case), 0-padded, all 0 = no name. */
#define PROJ_STORE_SIZE 3840u                  /* a whole storage object (storage.c ST_PAYLOAD_MAX) */
#define PROJ_NAME_OFF (PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN)
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_SIZE]; } project_store_t;
_Static_assert(G_COUNT == 27u, "FUN11 globals: 27");
_Static_assert(sizeof(project_store_t) == 3840u, "FUN11 size");

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q) && motion_valid(&q->motion); }

static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st);
/* n bytes of a stored project -> q; 0 = not a project (any other format, size, hash or revision: nothing is changed) */
static int proj_import(project_t *q, const void *b, int n)
{
    return n == (int)PROJ_STORE_SIZE && proj_unpack(q, b, PROJ_STORE_SIZE);
}

/* 12 stored name bytes -> d (PROJ_NAME_LEN + 1): up to the first 0, upper case; a byte outside 32..126 makes it
 * no name (a damaged tail never refuses the project) */
static uint32_t proj_name_get(char *d, const uint8_t *s)   /* its length */
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

/* A stable serialized schema (see the top). Parts A and B only */
_Static_assert(68u + PROJ_NTRK * (P_COUNT + 2u + NSTEP * 9u + 1u + 255u + 1u + XB_BM + XB_BV_MAX) + sizeof(motion_store_t) <= PROJ_NAME_OFF &&
               NX <= 255u && P_COUNT <= 127u,
               "FUN11: the parts' values, extension slots, End B, steps and motion fit before the name (else a save fails)");
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i; uint32_t magic = PROJ_MAGIC, size = PROJ_STORE_SIZE, sum;
    motion_store_t mo;
    if (!motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    memset(&mo, 0, sizeof mo);                          /* the motion of parts A and B  */
    mo.on = (uint8_t)(q->motion.on & ((1u << PROJ_NTRK) - 1u));
    for (i = 0; i < q->motion.count && i < MOTION_MAX; i++)
        if (MOTION_TRK(&q->motion.event[i]) < PROJ_NTRK)
            mo.event[mo.count++] = q->motion.event[i];
    memset(out, 0, sizeof *out); memcpy(b, &magic, 4); memcpy(b + 4, &size, 4);
    memcpy(b + 8, q->g, sizeof q->g); b[62] = 0u; b[63] = q->parts; b[64] = q->phys; b[65] = q->bm & 1u;
    b[66] = P_COUNT;
    b[67] = PROJ_REV;
    for (t = 0; t < PROJ_NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) {
            if (q->t[t].p[i] < -64 || q->t[t].p[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].p[i] + 64);
        }
        b[pos++] = NX;                                  /* the extension slots, dense, then End B */
        for (i = 0; i < NX; i++) {
            if (q->t[t].x[i] < -64 || q->t[t].x[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].x[i] + 64);
        }
        {   /* PROJ_REV 8: End B (amt 0: none, nothing follows) */
            const xb_endb_t *e = &q->endb[t];
            if (e->amt > 101u || e->n > XB_BV_MAX) return 0;
            b[pos++] = e->amt;
            if (e->amt) {
                {   /* (bits and values agree, no bit 127, values in range: checked on the section as stored, AMOUNT + 1, the bitmap, the values;
                     * the struct holds the count n between AMOUNT and the bitmap, so &e->amt is not that section) */
                    uint8_t d[1u + XB_BM + XB_BV_MAX];
                    d[0] = e->amt;
                    memcpy(d + 1u, e->bm, XB_BM);
                    memcpy(d + 1u + XB_BM, e->v, e->n);
                    if (!xb_endb_ok(d, 1u + XB_BM + e->n)) return 0;
                }
                memcpy(b + pos, e->bm, XB_BM);
                pos += XB_BM;
                memcpy(b + pos, e->v, e->n);
                pos += e->n;
            }
        }
        b[pos++] = 0; b[pos++] = q->t[t].preset;           /* (a reserved byte, then the sound) */
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = step_ratchet(s) - 1u;          /* RATCH: bit 7 of the velocity and chance bytes (see the top) */
            uint32_t nd = (uint32_t)step_nudge(s) & 15u;   /* NUDGE (FUN10): bit j in bit 7 of note j */
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_NUDGE)) || s->probability > 101u)
                return 0;
            for (uint32_t j = 0; j < 4u; j++)           /* what proj_unpack checks, so a saved project always loads: */
                b[pos++] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | (nd >> j & 1u) << 7);   /* notes and
                                                         * velocity 0..127, accents */
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5);   /* only on hits */
            b[pos++] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7);
            b[pos++] = 0; b[pos++] = 0;                 /* (the drum lane hits and accents: gone in 0.2.14, the two bytes stay) */
            b[pos++] = (uint8_t)(s->probability | (r >> 1) << 7);
        }
    }
    if (pos + sizeof mo > PROJ_NAME_OFF) return 0;
    memcpy(b + pos, &mo, sizeof mo);
    {   /* the name (0-padded; stops at the first 0) */
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
/* a stored FUN11 -> q. 0: not exactly this firmware's format (see the top) or damaged.
 */
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st)
{
    uint32_t pos = 68u, t, i, magic, size, sum;
    memcpy(&magic, b, 4); memcpy(&size, b + 4, 4); memcpy(&sum, b + st - 4u, 4);
    if (st != PROJ_STORE_SIZE || magic != PROJ_MAGIC || size != st || sum != proj_hash(b, st - 4u) ||
        b[66] != P_COUNT || b[67] != PROJ_REV || b[63] != PROJ_NTRK || b[64] != PROJ_PHYS)
        return 0;
    memset(q, 0, sizeof *q); q->magic = PROJ_MAGIC; q->size = sizeof *q;
    memcpy(q->g, b + 8, sizeof q->g); q->res = 0u; q->parts = b[63]; q->phys = b[64]; q->bm = b[65] & 1u;
    for (t = 0; t < PROJ_NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) { if (b[pos] > 191u) return 0; q->t[t].p[i] = (int16_t)b[pos++] - 64; }
        {   /* the extension slots: min(nx, NX) of them, the rest their defaults; a longer list's extra bytes are skipped (they cannot run past the buffer: the _Static_assert at proj_pack) */
            uint32_t nx = b[pos++];
            for (i = 0; i < nx; i++) if (b[pos + i] > 191u) return 0;
            for (i = 0; i < NX; i++) q->t[t].x[i] = (int16_t)(i < nx ? b[pos + i] : xb_def(i)) - 64;
            pos += nx;
        }
        {   /* PROJ_REV 8: End B */
            xb_endb_t *e = &q->endb[t];
            uint32_t c = 0;
            e->amt = b[pos++];
            if (e->amt) {
                for (i = 0; i < XB_BM; i++)
                    c += (uint32_t)__builtin_popcount(b[pos + i]);
                if (c > XB_BV_MAX || !xb_endb_ok(b + pos - 1u, 1u + XB_BM + c)) return 0;
                memcpy(e->bm, b + pos, XB_BM);
                pos += XB_BM;
                e->n = (uint8_t)c;
                memcpy(e->v, b + pos, c);
                pos += c;
            }
        }
        pos++; q->t[t].preset = b[pos++];                  /* (the reserved byte) */
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i]; uint32_t meta, nd = 0;
            for (uint32_t j = 0; j < 4u; j++) {         /* (bit 7 of note j is bit j of the NUDGE) */
                nd |= (uint32_t)(b[pos] >> 7) << j;
                s->note[j] = b[pos++] & 127u;
            }
            meta = b[pos++];
            s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
            s->vel = b[pos] & 127u; meta |= (b[pos++] & 128u) << 1;      /* (RATCH bit 0 at bit 8 of meta) */
            pos += 2u;                                  /* (two reserved bytes, written 0: ignored) */
            s->probability = b[pos] & 127u; meta |= (b[pos++] & 128u) << 2;   /* (bit 1 at bit 9) */
            if ((meta & 255u) > 127u || s->n > 4u || s->time > ST_REST || s->probability > 101u) return 0;
            step_set_ratchet(s, (meta >> 8) + 1u);
            step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
        }
    }
    memcpy(&q->motion, b + pos, sizeof q->motion);
    if (q->motion.count <= MOTION_MAX)
        motion_sanitize(&q->motion);                /* (L/RRY 1.1: an older firmware's events on targets that are no longer recorded: dropped, the project stays) */
    if (!motion_valid(&q->motion) || (q->motion.on >> PROJ_NTRK)) return 0;
    for (i = 0; i < q->motion.count; i++)
        if (MOTION_TRK(&q->motion.event[i]) >= PROJ_NTRK) return 0;
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(q->name, n, proj_name_get(n, b + PROJ_NAME_OFF));
    }
    q->sum = proj_sum(q);
    return 1;
}

#ifndef PROJ_HOST
static project_t proj_scratch               /* decoded main-loop work, never audio ISR */
    SCRATCH_BSS;                             /* (ordinary RAM since memory trim 1, item 5) */
static char proj_name[PROJ_NAME_LEN + 1u]    /* the name of the music as it is now (loaded, saved, the editor's */
    __attribute__((section(".pool")));       /* runtime restore); "" = none. A save takes it unless one is given */
static union {                               /* serialized main-loop work; no retained expansion */
    project_store_t s;
    uint8_t raw[3840];                         /* (the staging of a backup object, up to a storage object: editor_backup.c) */
} proj_wire_u __attribute__((section(".pool")));
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */

static void proj_steps(step_t *s)            /* a loaded sequence stays inside its fixed fields */
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > 4u) s[i].n = 4;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < 4u; j++) s[i].note[j] &= 127u;
    }
}

/* an import may hold values the runtime cannot take: keep them inside the fields and ranges */
static void proj_bound(project_t *q)
{
    uint32_t i;
    {
        proj_steps(q->t[0].step);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[0].step[i];
            s->flags &= 3u | SF_RATCH | SF_NUDGE;
            s->vel &= 127u;
            if (s->probability > 101u) s->probability = 0;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(i);
            q->t[0].p[i] = (int16_t)param_fit(d, q->t[0].p[i]);
        }
        for (i = 0; i < NX; i++)                        /* (the extension slots: the byte range only, until the descriptors of job B fit them) */
            q->t[0].x[i] = (int16_t)(q->t[0].x[i] < -64 ? -64 : q->t[0].x[i] > 127 ? 127 : q->t[0].x[i]);
    }
    q->sum = proj_sum(q);
}

static void project_capture(project_t *p)
{
    uint32_t i;
    uint32_t f = motion_guard();
    memset(p, 0, sizeof *p);
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = song.g[i];
    p->res = 0u;
    p->parts = PROJ_NTRK;
    p->phys = PROJ_PHYS;
    p->bm = song.chs ? 0u : 1u;                         /* (byte 65: BASS MONO up to 0.2.23, written 0 from 0.2.24; 2026-11-23: 1 = the chorus's HISS OFF, core.h G_CHS) */
    {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[0].p[j] = motion_base_value(&trk, j);
        for (uint32_t j = 0; j < NX; j++) p->t[0].x[j] = (int16_t)(XV(&trk, j) < -64 ? -64 : XV(&trk, j) > 127 ? 127 : XV(&trk, j));
        p->t[0].preset = trk.preset;
        memcpy(p->t[0].step, trk.step, sizeof trk.step);
        if (mph.n[0])                            /* PROJ_REV 8: the part's End B as it sounds (a part whose morph was never used: none, the next use rolls one) */
            morph_b_get(&p->endb[0]);
    }
    p->motion = motion;
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    p->sum = proj_sum(p);
}

static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i;
    int16_t fit[P_COUNT];                         /* (the main loop's stack: ~0.5 KB) */
    if (!proj_ok(input)) return 1;
    if (p != input) memcpy(p, input, sizeof *p);
    transport_req = 2;
    panic_req = 1u;                      /* (every note off) */
    panic_keep = 0;                                     /* (a project load follows the old rules: nothing of the arp is kept) */
    /* the slow part first, interrupts on (a load with the audio running missed blocks): every value fitted to its range. The window then only copies */
    {
        const proj_trk_t *s = &p->t[0];
        for (i = 0; i < P_COUNT; i++) {                 /* every value back inside its range (param_fit) */
            const param_desc_t *d = param_desc_of(i);
            fit[i] = (int16_t)param_fit(d, s->p[i]);
        }
        proj_steps(p->t[0].step);                       /* (the steps inside their fields: p is the scratch copy) */
    }
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
    seq_stop();
    transport_req = 0;
    motion = p->motion;
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = (int16_t)(i == G_TUNE && (p->g[i] < TUNE_MIN || p->g[i] > TUNE_MAX) ? TUNE_DEF :
                              i == G_RTYPE ? (int32_t)rtype_run(p->g[i]) :   /* (2026-12-02: a stored SPRING loads as PLATE, SHIM and RESO as HALL: params.c rtype_run) */
                              i == G_SHPITCH && p->g[i] != SHP_DOWN ? SHP_UP :   /* (0.2.25: SHIM's PITCH BOTH is gone: a stored BOTH, or any value but DOWN, reads UP) */   /* (0.2.22: MASTER TUNE is A4 in 0.1 Hz: an older project's cents, or any value out of range, read 440.0, not the nearest end) */
                              clamp(p->g[i], GP[i].min, GP[i].max));
    song.chs = p->bm & 1u ? 0 : 1;                      /* (byte 65: the chorus's HISS, 1 = OFF; 0.2.24: BASS MONO is a device setting, ui.c ms_sync) */
    {
        track_t *t = &trk;
        const proj_trk_t *s = &p->t[0];
        t->user = 0;                                    /* (no user preset slot is saved) */
        memcpy(t->p, fit, sizeof fit);
        for (i = 0; i < NX; i++)                        /* the extension slots (already inside -64 .. 127: proj_bound) */
            XV(t, i) = s->x[i];
        t->preset = (uint8_t)(s->preset % ds_count());   /* (sounds.c) */
        memcpy(t->step, s->step, sizeof t->step);
        (void)mod_legacy_move(t);                       /* L/RRY 1.1: the retired DEST cards' routes into free matrix slots (same sound), then the preselected pairs at amount 0 (mod.c) */
        mod_preselect(t);
        mod_compact(t);
    }
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    undo.has = 0;                                       /* (ui.c) the undo copy belongs to the old project */
    undo_depth++;                                       /* and these loads take none */
    {
pat_sig = ~steps_sig(&trk);
}               /* a project's steps are the user's */
    undo_depth--;
    {
/* PROJ_REV 8: the part's End B as saved (the autosave, a backup); a project with none leaves the morph as it was (the next action re-bases it) */
        if (p->endb[0].amt)
            morph_load_part(&p->endb[0], morph_amount_of());
    }
    sync_reload = 1;
    ui.force = 1;
    ui_message("LOADED");
    return 0;
}
/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if LRRY_FLASH
static persist_head_t persist_saved __attribute__((section(".pool")));   /* the last saved record BEFORE the map, and a CRC-32 of its map (not a second copy of the 320 bytes: repair R1) */
static uint32_t persist_saved_map;
static uint32_t persist_map_crc(const uint16_t *map) { return st_crc32(map, 2u * MAP_N); }
static void persist_note(const persist_t *p)       /* p is the record now in the flash */
{
    memcpy(&persist_saved, p, sizeof persist_saved);
    persist_saved_map = persist_map_crc(p->map);
}
static void persist_base(persist_t *p)             /* p := the saved record's head (fields this build does not export survive); the map is the caller's export */
{
    memset(p, 0, sizeof *p);
    memcpy(p, &persist_saved, sizeof persist_saved);
}
static int persist_is_saved(const persist_t *p)    /* the exported p equals what is in the flash */
{
    return !memcmp(p, &persist_saved, sizeof persist_saved) && persist_map_crc(p->map) == persist_saved_map;
}
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;
#endif

/* The velocity calibration (the cloud plan's job A for job D, docs/design/VELO_STUDY.md): up to VELO_CAL_MAX bytes of the owner's key calibration in their own
 * storage object (OBJ_VELO, an A/B pair, 0xC6000 / 0xC7000, commit record last: a power cut leaves the old record). The bytes are job D's: the store keeps
 * them whole and checks only the length. Without flash (host tests, the browser build) a RAM copy stands in, gone at power-off. Main loop only, and the transport
 * must be stopped for a save (the same flash erase as every store: the caller checks transport_busy).
 *   velo_cal_load(buf, n): the record into buf (n bytes of room); its length (1..VELO_CAL_MAX), or -1 when there is none, it is damaged or longer than n.
 *   velo_cal_save(buf, n): n bytes (1..VELO_CAL_MAX) as the record; 0 saved, -1 the length is wrong, else the flash driver's error (a write that failed leaves the old record). */
#define VELO_CAL_MAX 128u
#if !LRRY_FLASH
static uint8_t velo_ram[VELO_CAL_MAX];
static int velo_ram_n = -1;
#endif
#if LRRY_VELO
int velo_cal_load(uint8_t *buf, uint32_t n)       /* (sense.h declares it: external with KEY SENSE built in; static otherwise, so a build without it is byte for byte as before) */
#else
static int velo_cal_load(uint8_t *buf, uint32_t n)
#endif
{
    if (!buf || !n)
        return -1;
#if LRRY_FLASH
    return flash_ok ? st_load(OBJ_VELO, buf, n < VELO_CAL_MAX ? n : VELO_CAL_MAX) : -1;
#else
    if (velo_ram_n < 0 || (uint32_t)velo_ram_n > n)
        return -1;
    memcpy(buf, velo_ram, (uint32_t)velo_ram_n);
    return velo_ram_n;
#endif
}
#if LRRY_VELO
int velo_cal_save(const uint8_t *buf, uint32_t n)
#else
static int velo_cal_save(const uint8_t *buf, uint32_t n)
#endif
{
    if (!buf || !n || n > VELO_CAL_MAX)
        return -1;
#if LRRY_FLASH
    return flash_ok ? st_save(OBJ_VELO, buf, n) : -1;
#else
    memcpy(velo_ram, buf, n);
    velo_ram_n = (int)n;
    return 0;
#endif
}

#if LRRY_FLASH
static uint32_t flash_jedec;                      /* the flash's JEDEC ID read at boot (ota.c's identity reply), 0: not read */
#endif
static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if LRRY_FLASH
    persist_t p;
    uint32_t f = irq_save();
    flash_jedec = FL_FAR(fl_jedec_ram)();
    flash_ok = flash_jedec == 0x856014u              /* Puya P25Q80, the first FM-1s */
            || flash_jedec == 0xB36014u;             /* UC25HQ80, newer FM-1s (2026): same size and commands */
    irq_restore(f);
    if (!flash_ok) {
        settings_defaults(favorites.snd[15]);  /* (L/RRY 0.2.14: RAM only, as a new unit: the new defaults) */
        return;
    }
    fl_plain_window_init();                        /* flash above 0x93000 reads as plaintext through XIP (the stores' read-back) */
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n))
            persist_note(&p);
        else {
            first_boot_pending = 1;                    /* no valid settings: a new unit (ui_input.c first_boot_poll) */
            settings.magic = 0;                        /* L/RRY 1.1 (item 91, owner: the theme survived the installer's ERASE DATA, 1.0 too): `settings` (the colour */
            panel.magic = 0;                           /* theme) and `panel` (the button / knob map, panel.c) are .noinit RAM, and the erase's restart is a chip reset
                                                        * (fm1_reboot) that keeps RAM, so the old ones came back and the first start saved them again. No record =
                                                        * a new unit: the first theme and the built-in map (settings_init, panel_init; a BUTTON MAP calibration redoes it) */
            settings_defaults(favorites.snd[15]);  /* L/RRY 0.2.14: KNOB ACCEL ON, CLICK REC, USB SERIAL OFF (before usb_serial_apply) */
        }
    }
    up_boot();                                     /* user presets */
#else
    settings_defaults(favorites.snd[15]);      /* (L/RRY 0.2.14: no flash, as a new unit: the new defaults) */
#endif
}

static int erase_busy(void);                      /* erase_data.c (included below): ERASE DATA done, the restart pending */
static int autosave_quiet(void);                  /* below: transport stopped, no key / button down, no voice sounding */
static void settings_poll(void)
{
#if LRRY_FLASH
    persist_t p;
    if (erase_busy())
        return;                                    /* L/RRY 0.2.2: nothing is written over the erased flash */
    ps_poll();                                     /* L/RRY: pattern slots saved / erased (patslot.c) */
    /* L/RRY 0.2.11: a flash erase stops the audio ~40 ms, so the write waits until nothing sounds (autosave_quiet: transport
     * stopped, no key or button down, no voice, release tails included), not only for the transport: the one-time "layer seen"
     * bit, set on the first open of a layer while a patch is played by hand, clicked and spiked the CPU bar (0.2.10) */
    if (!persist_pending || !flash_ok || !autosave_quiet() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    persist_base(&p);
    settings_export(&p);
    if (persist_is_saved(&p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_note(&p);
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if LRRY_FLASH
    persist_pending = 1;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the automation and locks, End B, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B at 0xE5000 / 0xE6000, never one of the four project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy; not the
 *     selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (10 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (60 s) after the one before (AS_RETRY_MS after a failed write).
 * So at most one write a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, a write a minute for 8 hours a day for over a year, far more with real pauses.
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR) */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last write, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a write since power-on (last is valid); the last one failed */
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    {
        const track_t *t = &trk;
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        for (j = 0; j < NX; j++)                    /* (cloud plan, job A: the extension slots are part of the music) */
            h = as_mix(h, &XV(t, j), 2u);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, t->step, sizeof t->step);
    }
    for (i = 0; i < G_COUNT; i++)
        h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, &song.chs, sizeof song.chs);          /* (the chorus's HISS, project byte 65: a change of it alone is saved too) */
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &(uint32_t){morph_sig()}, 4u);        /* (cloud job G: End B's roll and the values set by hand are part of the music) */
    return as_mix(h, proj_name, sizeof proj_name);
}

/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static int autosave_quiet(void)
{
    uint32_t i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    {
for (i = 0; i < NVOICE; i++)
            if (trk.v[i].active)
                return 0;
}
    return 1;
}

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
static void autosave_poll(void)
{
#if LRRY_FLASH
    uint32_t sig;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || (ui_prefs & PREF_RESTORE_OFF) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    project_capture(&proj_scratch);
    proj_wire_gen++;
    as.err = !proj_pack(&proj_wire, &proj_scratch) || st_save(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * L/RRY 0.2.2: a part never starts muted (MUTE is a part's setting, kept in the autosave while editing, but
 * power-on is audible, see boot_unmute); a restored autosave is cleared of it.
 * The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
static void boot_unmute(void)                     /* power-on is audible: no part starts muted (L/RRY 0.2.2) */
{
    {
trk.p[P_MUTE] = 0;
}
}

static int autosave_boot(int allowed)
{
    int rc = 0;
#if LRRY_FLASH
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n)) {
            proj_bound(&proj_scratch);
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                rc = 1;
                boot_unmute();
            }
        }
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    return rc;
}

#include "erase_data.c"                          /* L/RRY 0.2.2: ERASE DATA (MENU > SYSTEM, editor cmd 80) */
#if LRRY_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
#endif /* PROJ_HOST */
