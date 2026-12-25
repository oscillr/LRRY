/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define PROJ_MAGIC 0x46554E42u
#define PROJ_PHYS 2u
#define PROJ_REV 8u
#define PROJ_NAME_LEN 12u
typedef struct {
    int16_t p[P_COUNT];
    int16_t x[NX];
    uint8_t preset;
    step_t step[NSTEP];
} proj_trk_t;
#define PROJ_NTRK 1u
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t res;
    uint8_t parts;
    uint8_t phys;
    uint8_t bm;
    proj_trk_t t[PROJ_NTRK];
    xb_endb_t endb[PROJ_NTRK];
    motion_store_t motion;
    char name[PROJ_NAME_LEN];
    uint32_t sum;
} project_t;
#define PROJ_STORE_SIZE 3840u
#define PROJ_NAME_OFF (PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN)
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_SIZE]; } project_store_t;
_Static_assert(G_COUNT == 27u, "FUN11 globals: 27");
_Static_assert(sizeof(project_store_t) == 3840u, "FUN11 size");

static uint32_t proj_hash(const void *p, uint32_t n)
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
static int proj_import(project_t *q, const void *b, int n)
{
    return n == (int)PROJ_STORE_SIZE && proj_unpack(q, b, PROJ_STORE_SIZE);
}

static uint32_t proj_name_get(char *d, const uint8_t *s)
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

_Static_assert(68u + PROJ_NTRK * (P_COUNT + 2u + NSTEP * 9u + 1u + 255u + 1u + XB_BM + XB_BV_MAX) + sizeof(motion_store_t) <= PROJ_NAME_OFF &&
               NX <= 255u && P_COUNT <= 127u,
               "FUN11: the parts' values, extension slots, End B, steps and motion fit before the name (else a save fails)");
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i; uint32_t magic = PROJ_MAGIC, size = PROJ_STORE_SIZE, sum;
    motion_store_t mo;
    if (!motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    memset(&mo, 0, sizeof mo);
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
        b[pos++] = NX;
        for (i = 0; i < NX; i++) {
            if (q->t[t].x[i] < -64 || q->t[t].x[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].x[i] + 64);
        }
        {
            const xb_endb_t *e = &q->endb[t];
            if (e->amt > 101u || e->n > XB_BV_MAX) return 0;
            b[pos++] = e->amt;
            if (e->amt) {
                {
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
        b[pos++] = 0; b[pos++] = q->t[t].preset;
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = step_ratchet(s) - 1u;
            uint32_t nd = (uint32_t)step_nudge(s) & 15u;
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_NUDGE)) || s->probability > 101u)
                return 0;
            for (uint32_t j = 0; j < 4u; j++)
                b[pos++] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | (nd >> j & 1u) << 7);
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5);
            b[pos++] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7);
            b[pos++] = 0; b[pos++] = 0;
            b[pos++] = (uint8_t)(s->probability | (r >> 1) << 7);
        }
    }
    if (pos + sizeof mo > PROJ_NAME_OFF) return 0;
    memcpy(b + pos, &mo, sizeof mo);
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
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
        {
            uint32_t nx = b[pos++];
            for (i = 0; i < nx; i++) if (b[pos + i] > 191u) return 0;
            for (i = 0; i < NX; i++) q->t[t].x[i] = (int16_t)(i < nx ? b[pos + i] : xb_def(i)) - 64;
            pos += nx;
        }
        {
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
        pos++; q->t[t].preset = b[pos++];
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i]; uint32_t meta, nd = 0;
            for (uint32_t j = 0; j < 4u; j++) {
                nd |= (uint32_t)(b[pos] >> 7) << j;
                s->note[j] = b[pos++] & 127u;
            }
            meta = b[pos++];
            s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
            s->vel = b[pos] & 127u; meta |= (b[pos++] & 128u) << 1;
            pos += 2u;
            s->probability = b[pos] & 127u; meta |= (b[pos++] & 128u) << 2;
            if ((meta & 255u) > 127u || s->n > 4u || s->time > ST_REST || s->probability > 101u) return 0;
            step_set_ratchet(s, (meta >> 8) + 1u);
            step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
        }
    }
    memcpy(&q->motion, b + pos, sizeof q->motion);
    if (q->motion.count <= MOTION_MAX)
        motion_sanitize(&q->motion);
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
static project_t proj_scratch
    SCRATCH_BSS;
static char proj_name[PROJ_NAME_LEN + 1u]
    __attribute__((section(".pool")));
static union {
    project_store_t s;
    uint8_t raw[3840];
} proj_wire_u __attribute__((section(".pool")));
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;

static void proj_steps(step_t *s)
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > 4u) s[i].n = 4;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < 4u; j++) s[i].note[j] &= 127u;
    }
}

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
        for (i = 0; i < NX; i++)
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
    p->bm = song.chs ? 0u : 1u;
    {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[0].p[j] = motion_base_value(&trk, j);
        for (uint32_t j = 0; j < NX; j++) p->t[0].x[j] = (int16_t)(XV(&trk, j) < -64 ? -64 : XV(&trk, j) > 127 ? 127 : XV(&trk, j));
        p->t[0].preset = trk.preset;
        memcpy(p->t[0].step, trk.step, sizeof trk.step);
        if (mph.n[0])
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
    int16_t fit[P_COUNT];
    if (!proj_ok(input)) return 1;
    if (p != input) memcpy(p, input, sizeof *p);
    transport_req = 2;
    panic_req = 1u;
    panic_keep = 0;
    {
        const proj_trk_t *s = &p->t[0];
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(i);
            fit[i] = (int16_t)param_fit(d, s->p[i]);
        }
        proj_steps(p->t[0].step);
    }
    fm1_irq_off();
    seq_stop();
    transport_req = 0;
    motion = p->motion;
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = (int16_t)(i == G_TUNE && (p->g[i] < TUNE_MIN || p->g[i] > TUNE_MAX) ? TUNE_DEF :
                              i == G_RTYPE ? (int32_t)rtype_run(p->g[i]) :
                              i == G_SHPITCH && p->g[i] != SHP_DOWN ? SHP_UP :    
                              clamp(p->g[i], GP[i].min, GP[i].max));
    song.chs = p->bm & 1u ? 0 : 1;
    {
        track_t *t = &trk;
        const proj_trk_t *s = &p->t[0];
        t->user = 0;
        memcpy(t->p, fit, sizeof fit);
        for (i = 0; i < NX; i++)
            XV(t, i) = s->x[i];
        t->preset = (uint8_t)(s->preset % ds_count());
        memcpy(t->step, s->step, sizeof t->step);
        (void)mod_legacy_move(t);
        mod_preselect(t);
        mod_compact(t);
    }
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    undo.has = 0;
    undo_depth++;
    {
pat_sig = ~steps_sig(&trk);
}
    undo_depth--;
    {
        if (p->endb[0].amt)
            morph_load_part(&p->endb[0], morph_amount_of());
    }
    sync_reload = 1;
    ui.force = 1;
    ui_message("LOADED");
    return 0;
}
#include "settings_persist.c"
#if LRRY_FLASH
static persist_head_t persist_saved __attribute__((section(".pool")));
static uint32_t persist_saved_map;
static uint32_t persist_map_crc(const uint16_t *map) { return st_crc32(map, 2u * MAP_N); }
static void persist_note(const persist_t *p)
{
    memcpy(&persist_saved, p, sizeof persist_saved);
    persist_saved_map = persist_map_crc(p->map);
}
static void persist_base(persist_t *p)
{
    memset(p, 0, sizeof *p);
    memcpy(p, &persist_saved, sizeof persist_saved);
}
static int persist_is_saved(const persist_t *p)
{
    return !memcmp(p, &persist_saved, sizeof persist_saved) && persist_map_crc(p->map) == persist_saved_map;
}
static uint8_t persist_pending;
static uint32_t persist_retry_ms;
#endif

#define VELO_CAL_MAX 128u
#if !LRRY_FLASH
static uint8_t velo_ram[VELO_CAL_MAX];
static int velo_ram_n = -1;
#endif
#if LRRY_VELO
int velo_cal_load(uint8_t *buf, uint32_t n)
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
static uint32_t flash_jedec;
#endif
static void persist_boot(void)
{
#if LRRY_FLASH
    persist_t p;
    uint32_t f = irq_save();
    flash_jedec = FL_FAR(fl_jedec_ram)();
    flash_ok = flash_jedec == 0x856014u
            || flash_jedec == 0xB36014u;
    irq_restore(f);
    if (!flash_ok) {
        settings_defaults(favorites.snd[15]);
        return;
    }
    fl_plain_window_init();
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n))
            persist_note(&p);
        else {
            first_boot_pending = 1;
            settings.magic = 0;
            panel.magic = 0;
            settings_defaults(favorites.snd[15]);
        }
    }
    up_boot();
#else
    settings_defaults(favorites.snd[15]);
#endif
}

static int erase_busy(void);
static int autosave_quiet(void);
static void settings_poll(void)
{
#if LRRY_FLASH
    persist_t p;
    if (erase_busy())
        return;
    ps_poll();
    if (!persist_pending || !flash_ok || !autosave_quiet() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    persist_base(&p);
    settings_export(&p);
    if (persist_is_saved(&p)) {
        persist_pending = 0;
        return;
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

#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;
    uint32_t t, last, poll;
    uint32_t writes;
    uint8_t wrote, err;
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    {
        const track_t *t = &trk;
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        for (j = 0; j < NX; j++)
            h = as_mix(h, &XV(t, j), 2u);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, t->step, sizeof t->step);
    }
    for (i = 0; i < G_COUNT; i++)
        h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, &song.chs, sizeof song.chs);
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &(uint32_t){morph_sig()}, 4u);
    return as_mix(h, proj_name, sizeof proj_name);
}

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

static void autosave_hold(void) { as.t = fm1_ms; }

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

static void boot_unmute(void)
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

#include "erase_data.c"
#if LRRY_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
#endif
