/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Complete musical archive: no raw addresses are accepted. Small objects are staged
 * in main-loop RAM and fully validated before the existing A/B commit path writes.
 * The objects (2026-11-18: only what L/RRY has):
 *   id 0        the music (the project format, project.c), id 1 the settings record,
 *   ids 21..23  the pattern slots (OBJ_PATSLOT0..2: P01-11, P12-22, P23-32, 11 / 11 / 10 slots an object, magic PTS3, patslot.c), read from the RAM mirror ps_bank,
 *               which is the truth while a pattern write is pending; never empty (a PUT of length 0 gives its slots their defaults again). A restore replaces the
 *               mirror and clears its dirty bit, so a pending write cannot overwrite what was restored,
 *   id 40       the PATCH store, ONE PATCH AT A TIME as LOGICAL records (INFO 42 01 caps bit 5, value 32; lrrybackup.js): plus a SLOT byte, the stored record as
 *               PATCH_RAW moves it (up_raw_get: the slot and revision bytes zero, so the same sound is the same bytes in any slot; up_put_raw writes it back through
 *               the store's own placement), so an archive survives any later change of the store's geometry.
 *   LIST (no argument)        stops the transport, takes the snapshot, lists the objects 0, 1, 21..23
 *   LIST page                 (page 1 .. UP_SLOTS / ED_BK_PPAGE = 4; needs the LIST before) the saved patches of slots 32 (page - 1) .. 32 page - 1: count, then per saved
 *                             patch slot (the id byte), size u32, crc u32 (a slot that holds one of L/RRY's sounds is not listed: it has no record)
 *   GET 40 off count slot     (9 bytes: id, offset u32, count lo, count hi, slot) a piece of the record; the reply is the usual one with id 40
 *   PUT begin 40 size crc slot (13 bytes) / data / commit / abort as every object; the record goes in through up_put_raw (refused at commit, rc 2, when the store would not
 *                             read it: pt_rec_ok, the extension block's lengths included); size 0 = the slot's record removed (its sound is back, as RESTORE)
 * What a PUT restores must be of this firmware's formats: a project of another format or revision (2), a record the store would not read (2) are refused;
 * nothing is written or changed then. Any other id is refused (rc 1).
 */
#define ED_BK_PAT0 21u
#define ED_BK_PATCH 40u                         /* a patch record, with its slot (see the top) */
#define ED_BK_PPAGE 32u                         /* patch records a LIST page lists (32 x 11 bytes fit the reply) */
static const uint8_t ED_BK_IDS[5] = {0, 1, 21, 22, 23};
static uint8_t ed_bk_slot;                      /* the slot of the patch record a PUT is staging */
static int ed_bk_pat(uint32_t id) { return id >= ED_BK_PAT0 && id < ED_BK_PAT0 + PS_NOBJ ? (int)(id - ED_BK_PAT0) : -1; }
#define ED_BK_N ((uint32_t)sizeof ED_BK_IDS)
#define ED_BK_MAX ((uint32_t)sizeof proj_wire_u.raw)
#define ED_BK_RAW (proj_wire_u.raw)  /* reuse the existing serialized main-loop scratch */
_Static_assert(sizeof proj_wire_u.raw >= PT_CAP, "backup staging");
static uint8_t ed_bk_valid, ed_bk_put, ed_bk_id, ed_bk_gen;
static uint32_t ed_bk_len, ed_bk_crc, ed_bk_pos, ed_bk_ms, ed_bk_usb;
static void ed_bk_u32(uint32_t n) { for (uint32_t i = 0; i < 5u; i++) ed_b((n >> (i * 7u)) & 127u); }
static uint32_t ed_bk_r32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28;
}
static void ed_bk_pack(const uint8_t *p, uint32_t n)
{
    while (n) {
        uint32_t k = n > 7u ? 7u : n, mask = 0;
        for (uint32_t i = 0; i < k; i++) mask |= (uint32_t)(p[i] >> 7) << i;
        ed_b(mask);
        for (uint32_t i = 0; i < k; i++) ed_b(p[i]);
        p += k; n -= k;
    }
}
/* a PTS3 object (patslot.c): ps_obj_ok, the shape and every record (ranges, printable names, steps) */
static int ed_bk_pat_ok(uint32_t o, const uint8_t *b, uint32_t len) { return ps_obj_ok(o, b, len); }
/* the settings record as a backup holds it (id 1): built NOW, in proj_scratch (main loop; the caller uses it within the same command and keeps no pointer): the saved record's head, so
 * fields absent from this build survive, with the settings as they stand over it. No copy of its own in the pool (cloud job C, repair R1: the record grew by 320 bytes with the MIDI MAP);
 * a setting changed between two chunk reads shows in the CRC of the whole object, which the host checks */
_Static_assert(sizeof(project_t) >= sizeof(persist_t) && __alignof__(project_t) >= __alignof__(persist_t), "the settings record is built in proj_scratch");
static const uint8_t *ed_bk_settings_rec(void)
{
    persist_t *p = (persist_t *)(void *)&proj_scratch;
#if LRRY_FLASH
    persist_base(p);                                /* fields absent from this build survive */
#else
    memset(p, 0, sizeof *p);
#endif
    settings_export(p);
    return (const uint8_t *)p;
}
static const uint8_t *ed_bk_object(uint32_t id, uint32_t *len)
{
    *len = 0;
    if (ed_bk_pat(id) >= 0) {                       /* the pattern slots: the RAM mirror is the truth (a write may be pending) */
        uint32_t o = (uint32_t)ed_bk_pat(id);
        *len = ps_used_len(o);                      /* (no slot is empty: the object is always there, defaults included) */
        return ps_bank[o];
    }
    if (id == 0u) { *len = sizeof(project_store_t); return ED_BK_RAW; }
    if (id == 1u) { *len = sizeof(persist_t); return ed_bk_settings_rec(); }
    return 0;
}
/* slot k's stored record (up_raw_get, in pt_enc: the store's write scratch, free between writes, main loop only); *len 0: the slot holds one of L/RRY's sounds */
static const uint8_t *ed_bk_patch(uint32_t k, uint32_t *len)
{
    *len = k < UP_SLOTS ? up_raw_get(k, pt_enc) : 0u;
    return pt_enc;
}
static uint32_t ed_bk_capture(void)
{
    if (ed_flash_stop()) return 3;
    project_capture(&proj_scratch);
    if (!proj_pack((project_store_t *)ED_BK_RAW, &proj_scratch)) return 2;
    ed_bk_gen = ++proj_wire_gen;
    ed_bk_put = 0; ed_bk_valid = 1; ed_bk_usb = usb.resets;
    return 0;
}
static int ed_bk_panel_valid(const panel_t *p)
{
    uint32_t b = 0, e = 0;
    if (p->magic != PANEL_MAGIC) return 0;
    for (uint32_t i = 0; i < NB; i++) {
        if (p->btn[i] >= NB || (b & (1u << p->btn[i]))) return 0;
        b |= 1u << p->btn[i];
    }
    for (uint32_t i = 0; i < NE; i++) {
        if (p->enc[i] >= NE || (e & (1u << p->enc[i])) || (p->dir[i] != 1 && p->dir[i] != -1)) return 0;
        e |= 1u << p->enc[i];
    }
    return 1;
}
static uint32_t ed_bk_commit(void)
{
    uint8_t *raw = ED_BK_RAW;
    uint32_t obj;
    if (ed_bk_pos != ed_bk_len || st_crc32(raw, ed_bk_len) != ed_bk_crc) return 2;
    if (ed_bk_id == 0u) {
        if (ed_bk_len && !proj_import(&proj_scratch, raw, (int)ed_bk_len)) return 2;
        if (ed_bk_len) {                            /* the values inside their ranges, written back as FUN11 */
            proj_bound(&proj_scratch);
            if (!proj_pack((project_store_t *)raw, &proj_scratch)) return 2;
            ed_bk_len = sizeof(project_store_t);
        }
        if (!ed_bk_len) return 2;
        return project_restore_runtime(&proj_scratch) ? 2u : 0u;
    } else if (ed_bk_id == 1u) {
        persist_t *p = (persist_t *)(void *)raw;
        if (ed_bk_len == sizeof *p && p->magic == PERSIST_MAGIC_SHARED)
            p->magic = PERSIST_MAGIC;               /* a backup made with L/RRY 0.2.0 or older ("PER4"): restored on purpose, so taken, saved with L/RRY's own mark */
        if (ed_bk_len != sizeof *p || p->magic != PERSIST_MAGIC || !palette_stored_ok(p->palette) ||
            !leds_stored_ok(p->zoom) || !hold_stored_ok(p->bold) || p->favorites.filter > 1u || !ed_bk_panel_valid(&p->panel)) return 2;
        obj = OBJ_SETTINGS;
    } else if (ed_bk_pat(ed_bk_id) >= 0) {     /* L/RRY: a PATTERN object (11 or 10 slots, PTS3); length 0 = the defaults of its slots again */
        uint32_t o = (uint32_t)ed_bk_pat(ed_bk_id);
        if (!ed_bk_len) {
            ps_reset_obj(o);                        /* (marks the object dirty: the flash follows; a failed write is retried) */
            sync_reload = 1; ui.force = 1;
            return 0;
        }
        if (!ed_bk_pat_ok(o, raw, ed_bk_len)) return 2;
#if LRRY_FLASH
        if (!flash_ok || st_save(OBJ_PATSLOT0 + o, raw, ed_bk_len)) return 4;
#endif
        memcpy(ps_bank[o], raw, ed_bk_len);         /* the mirror is the restored object; no write of the old one is pending */
        ps_obj_check(o, (int)ed_bk_len);
        ps_dirty &= (uint8_t)~(1u << o);
        sync_reload = 1; ui.force = 1;
        return 0;
    } else if (ed_bk_id == ED_BK_PATCH) {     /* one patch record into its slot (the store places it); length 0: the slot's record removed */
        int r = ed_bk_len ? up_put_raw(ed_bk_slot, raw, ed_bk_len) : sl_restore(ed_bk_slot);
        sync_reload = 1; ui.force = 1;
        return r == 0 || r == 3 ? 0u : r == 1 ? 2u : song.playing ? 3u : 4u;   /* (3: no flash, kept in RAM; 1: no record the store would read; 2: the flash failed) */
    } else return 1;
#if LRRY_FLASH
    if (!flash_ok || st_save(obj, raw, ed_bk_len)) return 4;
#else
    (void)obj;
#endif
    {
        persist_t *q = (persist_t *)(void *)&proj_scratch;   /* (only id 1 is left here; the record is checked and applied in proj_scratch, no copy of its own) */
        memcpy(q, raw, sizeof *q);
        settings_import(q, sizeof *q);
        panel_init(); settings_init(); palette_set(settings.palette);
#if LRRY_FLASH
        persist_note(q); persist_pending = 0;
#endif
    }
    sync_reload = 1; ui.force = 1;
    return 0;
}
/* a project object's length: FUN11's (the older lengths, FUN7 .. FUN9, are no project since 0.2.14) */
static int proj_store_len(uint32_t len) { return len == sizeof(project_store_t); }
static uint32_t ed_bk_write(const uint8_t *a, uint32_t n)
{
    /* the arguments first: a malformed request never stops the transport */
    if (n < 2u || a[0] > 3u || (a[1] > 1u && a[1] != ED_BK_PATCH && ed_bk_pat(a[1]) < 0)) return 1;   /* (L/RRY's objects only) */
    if (a[0] == 0u) {
        if (n != (a[1] == ED_BK_PATCH ? 13u : 12u) || a[6] > 15u || a[11] > 15u) return 1;
        uint32_t len = ed_bk_r32(a + 2);
        if (len > ED_BK_MAX || (a[1] == 0u && !proj_store_len(len)) ||
            (a[1] == 1u && len != sizeof(persist_t)) ||
            (a[1] == ED_BK_PATCH && (a[12] >= UP_SLOTS || (len && (len < PT_FIX || len > PT_WORST)))) ||
            (ed_bk_pat(a[1]) >= 0 && len && (len < PS_HDR || len > PS_OBJ_MAX))) return 1;
        if (ed_flash_stop()) return 3;
        ed_bk_valid = 0; ed_bk_put = 1; ed_bk_id = a[1]; ed_bk_len = len; ed_bk_gen = ++proj_wire_gen;
        ed_bk_slot = a[1] == ED_BK_PATCH ? a[12] : 0u;
        ed_bk_crc = ed_bk_r32(a + 7); ed_bk_pos = 0;
        ed_bk_usb = usb.resets; ed_bk_ms = fm1_ms;
        return 0;
    }
    if (!ed_bk_put || ed_bk_id != a[1] || ed_bk_usb != usb.resets || fm1_ms - ed_bk_ms > 15000u ||
        ed_bk_gen != proj_wire_gen) {                 /* (a project save / load reused the staging RAM) */
        ed_bk_put = 0; return 5;
    }
    ed_bk_ms = fm1_ms;
    if (a[0] == 3u) { ed_bk_put = 0; return n == 2u ? 0u : 1u; }
    if (a[0] == 2u) {
        if (n != 2u) return 1;
        if (ed_flash_stop()) return 3;
        uint32_t rc = ed_bk_commit(); ed_bk_put = 0; return rc;
    }
    if (n < 9u || a[6] > 15u || ed_bk_r32(a + 2) != ed_bk_pos) return 1;
    uint32_t count = ed_unpack7(a + 7, n - 7u, ed_bk_buf, 256u);
    if (!count || count > ed_bk_len - ed_bk_pos) return 1;
    if (ed_flash_stop()) return 3;
    memcpy(ED_BK_RAW + ed_bk_pos, ed_bk_buf, count); ed_bk_pos += count;
    return 0;
}
static int ed_backup_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd == ED_BACKUP_LIST && n == 1u) {         /* a page of the saved patch records (see the top) */
        uint32_t pg = a[0], rc = pg >= 1u && pg <= UP_SLOTS / ED_BK_PPAGE ? 0u : 1u, k, cnt = 0;
        if (!rc && (!ed_bk_valid || ed_bk_usb != usb.resets))
            rc = 5u;
        else if (!rc && transport_busy())
            rc = 3u;
        if (!rc)
            for (k = (pg - 1u) * ED_BK_PPAGE; k < pg * ED_BK_PPAGE; k++)
                cnt += (uint32_t)up_used(k);
        ed_b(1); ed_b(rc); ed_b(rc ? 0u : cnt);
        if (!rc)
            for (k = (pg - 1u) * ED_BK_PPAGE; k < pg * ED_BK_PPAGE; k++)
                if (up_used(k)) {
                    uint32_t len;
                    const uint8_t *p = ed_bk_patch(k, &len);
                    ed_b(k); ed_bk_u32(len); ed_bk_u32(st_crc32(p, len));
                }
        return 1;
    }
    if (cmd == ED_BACKUP_LIST) {
        uint32_t rc = n ? 1u : ed_bk_capture();
        ed_b(1); ed_b(rc); ed_b(rc ? 0u : ED_BK_N);
        if (!rc) for (uint32_t i = 0; i < ED_BK_N; i++) {
            uint32_t len;
            const uint8_t *p = ed_bk_object(ED_BK_IDS[i], &len);
            ed_b(ED_BK_IDS[i]); ed_bk_u32(len); ed_bk_u32(st_crc32(p, len));
            fm1_wdt_feed();
        }
        return 1;
    }
    if (cmd == ED_BACKUP_GET) {
        uint32_t len = 0, off = n >= 6u ? ed_bk_r32(a + 1) : 0u;
        int isp = n && a[0] == ED_BK_PATCH;
        uint32_t count = n == (isp ? 9u : 8u) ? (uint32_t)a[6] | (uint32_t)a[7] << 7 : 0u;
        const uint8_t *p = !n ? 0 : isp ? (n == 9u && a[8] < UP_SLOTS ? ed_bk_patch(a[8], &len) : 0) : ed_bk_object(a[0], &len);
        uint32_t rc = (!ed_bk_valid || ed_bk_usb != usb.resets || (n && !a[0] && ed_bk_gen != proj_wire_gen)) ? 5u : transport_busy() ? 3u :
            n != (isp ? 9u : 8u) || a[5] > 15u || !p || !count || count > 256u || off > len || count > len - off ? 1u : 0u;
        ed_b(n ? a[0] : 127u); ed_b(rc); ed_bk_u32(off); ed_b(rc ? 0u : count & 127u); ed_b(rc ? 0u : count >> 7);
        if (!rc) ed_bk_pack(p + off, count);
        return 1;
    }
    if (cmd == ED_BACKUP_PUT) {
        uint32_t rc = ed_bk_write(a, n);
        ed_b(n ? a[0] : 127u); ed_b(n >= 2u ? a[1] : 127u); ed_b(rc);
        return 1;
    }
    return 0;
}
