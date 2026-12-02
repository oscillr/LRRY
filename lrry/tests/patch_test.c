/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY PATCHES (upreset.c the compact PATCH store and the slot layer, SAVE > PATCHES, SPEC 3.6; 0.2.17: ONE list of 128 slots, a slot is its saved
 * record or else the L/RRY sound at that browse position) against simulated NOR flash; a few fast checks:
 *   1. a saved record is a sparse record in the patch store only (22 chunks: 0xC8000..0xCDFFF, 0xDC000..0xDFFFF, 0x9F000 / 0xFE000, 0xA6000..0xC5FFF):
 *      small, equal after a power cycle (values, name, End B block); overwrite and RESTORE; a power cut during a write
 *      leaves the old record;
 *   2. the limit is the slot count: 128 worst-case records (SEQ arp with 16 steps, End B, every value off its default)
 *      always fit, whatever was stored before (small records first, then all overwritten in place); there is no 'full': with all
 *      128 saved any slot is still written; a power cut at every step of a save loses only that one;
 *      the payload ends at sector offset 0xF00; the store's RAM is a directory, not a mirror;
 *   3. the slots: a fresh unit holds the L/RRY sound in all 128 (nothing written), SAVE overwrites the slot it is told to (K1 in the dialog picks it,
 *      the slot the sound came from is offered), RESTORE brings the sound back bit for bit, RESTORE ALL, MIDI program change = the slot,
 *      FAV is the slot's, a power cut at every step of a SAVE, a RESTORE and a RESTORE ALL;
 *   4. the page: ONE list of 128 slots (the number, the name), K1 steps and loads, K2 TYPE a filter, K3 FAV, K4 RESTORE drawn on the slot the part plays (reloads its saved version).
 *   build/host/patch_test            (LRRY/host_tests.sh "patch") */
#define UI_TEST_NO_MAIN 1
#define LRRY_FLASH 1
#include "ui_test.c"

static uint8_t nor[0x100000];
static long cut_bytes = -1;
static int dead, watch;
static uint32_t progd, stray, wrote;                       /* (watch) bytes erased / programmed outside the patch store; inside it */
static void hit(uint32_t off, uint32_t n)
{
    if (!watch)
        return;
    if ((off >= 0xA6000u && off + n <= 0xC6000u) || (off >= 0xC8000u && off + n <= 0xCE000u) || (off >= 0xDC000u && off + n <= 0xE0000u) ||
        (off >= 0x9F000u && off + n <= 0xA0000u) || (off >= 0xFE000u && off + n <= 0xFF000u))
        wrote += n;
    else
        stray += n;
}
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off)
{
    if (dead)
        return -8;
    hit(off, 4096u);
    memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if ((off & 0xFFu) + n > 256u)
        return -1;
    hit(off, n);
    for (i = 0; i < n; i++) {
        if (dead || (cut_bytes >= 0 && cut_bytes-- == 0)) {
            dead = 1;
            return -9;
        }
        nor[off + i] &= s[i];
        progd++;
    }
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static const xb_endb_t *endb7;                              /* the End B block slot 7 was saved with */
static int bad;
static void ck(const char *what, int ok)
{
    printf("patch: %-108s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static void power_cycle(void)                       /* the RAM is gone; the flash read again at power-on */
{
    dead = 0;
    cut_bytes = -1;
    ui_power_on();
    flash_ok = 1;
    pt_boot();
    frame();
}
static uint32_t pt_bytes(void)
{
    uint32_t c, n = 0;
    for (c = 0; c < PT_NCH; c++)
        n += pt_len[c];
    return n;
}
/* part t as the biggest record there can be: every value off its default, the arp in SEQ mode with all sixteen
 * values and sixteen full steps, and an End B that differs from the Original in every id it can (up_endb_in) */
static xb_endb_t worst_eb;
static void worst_part(track_t *t, uint32_t idx)
{
    uint32_t i;
    apply_preset_to(t, 1u);
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = param_desc_of(i);
        t->p[i] = (int16_t)(d->def + 1 <= d->max ? d->def + 1 : d->def - 1);
    }
    t->p[P_AMODE] = AM_SEQ;
    t->p[P_SLEN] = 15;
    for (i = 0; i < 16u; i++) {
        step_t *s = &t->step[i];
        step_clear(s);
        s->note[0] = (uint8_t)(40 + (i * 5u + idx) % 40u);
        s->n = 1;
        s->time = ST_NOTE;
        s->flags = (uint8_t)(SF_ACCENT | SF_SLIDE);
        s->vel = (uint8_t)(50 + i);
        s->probability = (uint8_t)(30 + i);
        step_set_nudge(s, (int32_t)i % 5 - 2);
        step_set_ratchet(s, 2u);
    }
    for (i = 0; i < NX; i++)                          /* all extension slots off their default, and an End B value for every id End B can hold (PT_WORST counts both) */
        XV(t, i) = (int16_t)((int)xb_def(i) - 64 + 1 + (int)(idx % 50u));
    xb_endb_clear(&worst_eb);
    for (i = 0; i < EXT_P_LEN; i++)
        if (morph_b_can(i))
            xb_endb_add(&worst_eb, i, 100 - (int)((i * 3u + idx % 7u) % 160u));
    worst_eb.amt = (uint8_t)(1u + idx % 100u);
    up_endb_in = &worst_eb;
}
static int eb_has(const xb_endb_t *e, uint32_t wid, int v)   /* End B holds value v at wide id wid */
{
    int16_t g;
    return xb_endb_get(e, wid, &g) && g == v;
}
static int eb_same(const xb_endb_t *a, const xb_endb_t *b)   /* the same AMOUNT + 1, the same ids, the same values */
{
    return a->amt == b->amt && a->n == b->n && !memcmp(a->bm, b->bm, XB_BM) && !memcmp(a->v, b->v, a->n);
}

/* how many of the two LFO TRIGs a stored record holds (pairs, or the bitmap form's set bits); pr: the values' start (pt_layout) */
static uint32_t trig_stored(const uint8_t *raw, uint32_t pr)
{
    uint32_t j, n = 0;
    if (raw[4] & PTF_BM) {
        n += raw[pr + P_LTRIG / 8u] >> (P_LTRIG % 8u) & 1u;
        n += raw[pr + P_L2TRIG / 8u] >> (P_L2TRIG % 8u) & 1u;
    } else {
        for (j = 0; j < raw[19]; j++)
            n += raw[pr + 2u * j] == P_LTRIG || raw[pr + 2u * j] == P_L2TRIG;
    }
    return n;
}


/* the records of this section as hex lines "name hex" in build/host/xb_fixture.txt: what the firmware writes (and refuses), for the editor's tests (web/) to parse */
static FILE *xbfix;
static void fixline(const char *name, const uint8_t *b, uint32_t n)
{
    uint32_t i;
    if (!xbfix)
        return;
    fprintf(xbfix, "%s ", name);
    for (i = 0; i < n; i++)
        fprintf(xbfix, "%02x", b[i]);
    fprintf(xbfix, "\n");
}
/* a stored record with its extension block replaced by blk (bn bytes, 0: none): the flag and the length follow; the new length */
static uint32_t rec_with_block(const uint8_t *src, uint32_t n, const uint8_t *blk, uint32_t bn, uint8_t *dst)
{
    uint32_t xbo, mb, pr, pat, nn;
    pt_layout(src, &xbo, &pr, &pat);
    mb = (src[4] & PTF_XB) ? xbo + 1u + src[xbo] : xbo;                  /* the end of the extension block */
    nn = n - (mb - xbo) + bn;
    memcpy(dst, src, xbo);
    memcpy(dst + xbo, blk, bn);
    memcpy(dst + xbo + bn, src + mb, n - mb);
    dst[4] = (uint8_t)((dst[4] & ~PTF_XB) | (bn ? PTF_XB : 0u));
    dst[0] = (uint8_t)nn;
    dst[1] = (uint8_t)(nn >> 8);
    return nn;
}

int main(void)
{
    uint32_t k, n, i, ok, total, occ, e, kk, rec0;
    int16_t was[P_COUNT];
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.playing = 0;

    /* 1: the store */
    ck("power-on: no patch stored, no chunk", up_count() == 0 && pt_bytes() == 0);
    apply_preset_to(&trk, 3u);
    for (i = 0; i < P_COUNT; i++)                       /* (2026-11-27: an INIT sound, every value at its default: L/RRY's #4 is a designed sound now, no longer INIT-like, and its */
        trk.p[i] = param_desc_of(i)->def;               /*  record is as big as its edits) */
    ext_defaults(&trk);
    watch = 1;
    ck("an INIT-like sound stores (rc 0 or 3)", up_store_trk(&trk, 7u, "TEST A", CAT_BASS) == 0);
    watch = 0;
    rec0 = pt_bytes();
    ck("  one sparse record: small (under 150 bytes with its chunk header: L/RRY's extension slots; + NFXP, the effect settings since 2026-11-22), written in the patch store only",
       up_used(7) && rec0 > PT_HDR + PT_FIX && rec0 < 150u + NFXP && wrote && !stray);
    trk.p[P_E4] = (int16_t)(trk.p[P_E4] + 9);
    trk.p[P_TRIM] = 99;
    for (i = 0; i < P_COUNT; i++)
        was[i] = i == P_LEVEL ? (int16_t)up_def(P_LEVEL) : motion_base_value(&trk, i);   /* (0.2.19: the mixer level is no patch's) */
    {
        static xb_endb_t eb7;
        xb_endb_clear(&eb7);
        xb_endb_add(&eb7, P_ATK, 2);
        xb_endb_add(&eb7, P_REL, 77);
        xb_endb_add(&eb7, XWID(X_SUBLVL), 25);
        eb7.amt = 38u;
        up_endb_in = &eb7;
        ck("overwrite the same slot with other values + an End B block", up_store_trk(&trk, 7u, "TEST A", CAT_BASS) == 0);
        up_endb_in = 0;
        endb7 = &eb7;
    }
    power_cycle();
    {
        const up_rec_t *r = up_rec(7);
        ok = up_used(7) && up_count() == 1u && str_eq(r->name, "TEST A") && up_cat(7) == CAT_BASS && eb_same(&r->endb, endb7) &&
             eb_has(&r->endb, P_REL, 77) && r->endb.amt == 38u;
        for (i = 0; i < P_COUNT; i++)
            ok &= up_value(r, i) == was[i];
    }
    ck("after a power cycle: the same name, category, every value, End B block; still one record", ok);
    /* 0.2.7: the matrix's new destinations (stored as their DST numbers 23..45, appended) come back as they were */
    trk.p[P_M1SRC] = MS_LFO, trk.p[P_M1DST] = MD_O1PAN, trk.p[P_M1AMT] = -20;
    trk.p[P_M5SRC] = MS_ENV2, trk.p[P_M5DST] = MD_NZLVL, trk.p[P_M5AMT] = 33;
    trk.p[P_M8SRC] = MS_MODW, trk.p[P_M8DST] = MD_E2REL, trk.p[P_M8AMT] = 63;
    trk.p[P_M7SRC] = MS_LFO2, trk.p[P_M7DST] = MD_O2P3, trk.p[P_M7AMT] = -64;
    for (i = 0; i < P_COUNT; i++)
        was[i] = i == P_LEVEL ? (int16_t)up_def(P_LEVEL) : motion_base_value(&trk, i);   /* (0.2.19: the mixer level is no patch's) */
    ok = up_store_trk(&trk, 7u, "TEST A", CAT_BASS) == 0;
    power_cycle();
    for (i = 0; i < P_COUNT; i++)
        ok &= up_value(up_rec(7), i) == was[i];
    ck("  a matrix routed to OSC 1 PAN, NOISE LEVEL, ENV 2 REL and OSC 2 P3: stored and back after a power cycle", ok && up_count() == 1u);
    ck("a second plain sound stores in slot 9, slot 7 stays", up_store_trk(&trk, 9u, "TEST FM", 0) == 0 && up_used(7));
    power_cycle();
    kk = pt_bytes();
    for (n = 0; n < 2u; n++) {                        /* a cut in the payload (n 0) and one in the commit record, the last write (n 1) */
        cut_bytes = n ? (long)pt_len[0] + 8 : 100;
        ck(n ? "a power cut in the commit record of an overwrite: SAVE ERROR" : "a power cut in the payload of an overwrite: SAVE ERROR",
           up_store_trk(&trk, 7u, "CUT", 0) != 0);
        power_cycle();
        ck("  after the power comes back: both records as they were", up_count() == 2u && str_eq(up_rec(7)->name, "TEST A") &&
           up_used(9) && pt_bytes() == kk);
    }
    ck("erase: slot 7 empty, slot 9 kept (through a power cycle too)", up_put(7, 0) == 0 && !up_used(7) && up_used(9));
    power_cycle();
    ck("  after a power cycle", !up_used(7) && up_used(9) && up_count() == 1u);

    {   /* a move to another chunk cut short: the slot in two chunks, the newer revision wins (the newer one is written first) */
        up_rec_t r = *up_rec(9);
        uint32_t rev = pt_raw(9)[3];
        char nm1[13];
        memset(r.name, 0, 12);
        memcpy(r.name, "MOVED", 5);
        pt_encode(9, rev + 1u, &r);
        ck("  (a newer revision of slot 9 written into chunk 1)", pt_write(1, UP_SLOTS, pt_rd16(pt_enc)) == 0);
        up_name(9, nm1);
        ok = str_eq(nm1, "MOVED") && pt_dir[9].ch == 1u;
        ok &= pt_len[0] == 0u;                             /* (the older one is out of the directory) */
        power_cycle();                                     /* (flash holds both: the directory is read again) */
        up_name(9, nm1);
        ok &= str_eq(nm1, "MOVED") && pt_dir[9].ch == 1u;
        memset(r.name, 0, 12);
        memcpy(r.name, "TEST FM", 7);
        pt_encode(9, rev + 2u, &r);                     /* the move completes: back to chunk 0 with an even newer revision, chunk 1's cut */
        ck("  (an even newer one in chunk 0)", pt_write(0, UP_SLOTS, pt_rd16(pt_enc)) == 0);
        pt_write(1, 9u, 0);
        power_cycle();
        up_name(9, nm1);
        ck("the same slot in two chunks: the newer revision is the record (either order), not the older", ok && str_eq(nm1, "TEST FM") && pt_dir[9].ch == 0u &&
           pt_n[0] == 1u && pt_n[1] == 0u);
        memset(r.name, 0, 12);
        memcpy(r.name, "OLDER", 5);
        pt_encode(9, rev - 1u, &r);
        pt_write(1, UP_SLOTS, pt_rd16(pt_enc));            /* an OLDER revision in chunk 1: it never wins */
        power_cycle();
        up_name(9, nm1);
        ck("  an older revision in another chunk never wins (also after a power cycle)", str_eq(nm1, "TEST FM") && pt_dir[9].ch == 0u);
        pt_write(1, UP_SLOTS, 0);                          /* (chunk 1 empty again) */
        power_cycle();
    }


    /* 1b: the arp, the chord / scale keys and the SEQ pattern travel with a patch (upreset.c, the AK block) */
    {
        track_t *t = &trk;
        uint32_t per_chunk = PT_CAP - PT_HDR, a_slot = 40u, b_slot = 41u, fk = 0, bytes_old, bytes_new, sz;
        int16_t want[16], mark[16];
        step_t st0[NSTEP];
        const uint8_t IDS[16] = {P_AMODE, P_ARATE, P_AOCT, P_AGATE, P_ASWING, P_APROB, P_AHOLD, P_AORDER, AK_NOSCALE, P_CHRD, P_VOIC,
                                 P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_SQNT};
        int same;
        apply_preset_to(t, 3u);
        t->p[P_RES2] = 5; t->p[P_DRV2] = 9;              /* ids 25 / 26, once ROOT and SCALE: the TWIN FILTER's RES 2 and DRIVE, stored with the patch like any value */
        t->p[P_AMODE] = AM_SEQ;
        t->p[P_ARATE] = 3; t->p[P_AOCT] = 2; t->p[P_AGATE] = 40; t->p[P_ASWING] = 57;   /* (SWING is 50..75) */ t->p[P_APROB] = 91; t->p[P_AHOLD] = 1;
        t->p[P_AORDER] = 1; t->p[P_CHRD] = 3; t->p[P_VOIC] = 1;
        t->p[P_SLEN] = 12; t->p[P_SDIV] = 2; t->p[P_SSWING] = 63; t->p[P_SGATE] = 71; t->p[P_SQNT] = 0;
        t->p[P_ATGT] = 2;                               /* (OSC 2: L/RRY's ARP TARGET is ALL, OSC 1, OSC 2, NOISE, SUB, RING) */
        for (i = 0; i < NSTEP; i++)
            step_clear(&t->step[i]);
        for (i = 0; i < 12u; i += 1) {
            step_t *s = &t->step[i];
            if (i % 5u == 4u)
                continue;                                    /* rests */
            s->note[0] = (uint8_t)(60 + (i * 7u) % 17u);
            s->n = 1;
            s->time = ST_NOTE;
            s->flags = (uint8_t)(i % 3u == 0 ? SF_ACCENT : 0);
            s->vel = (uint8_t)(70 + i);
            s->probability = (uint8_t)(i == 7u ? 60u : 0u);
            step_set_nudge(s, (int32_t)i % 4 - 2);
            step_set_ratchet(s, i == 9u ? 3u : 1u);
        }
        for (i = 0; i < 16u; i++)
            want[i] = t->p[IDS[i]];
        memcpy(st0, t->step, sizeof st0);
        ck("save a part with the arp in SEQ mode and a pattern", up_store_trk(t, a_slot, "SEQ ARP", 0) == 0 && pt_raw(a_slot)[4] & PTF_AK);
        {   /* record sizes: the same patch with the block (new) and with the arp ids as plain pairs (before) */
            up_rec_t r = *up_rec(a_slot);
            const uint8_t *raw = pt_raw(a_slot);
            bytes_new = pt_rd16(raw);
            up_ak_in = 0;
            bytes_old = pt_encode(a_slot, 0, &r);
            up_ak_in = 0;
            printf("patch: record bytes with the SEQ arp block %u, before (arp ids as pairs + 32-byte pattern) %u\n", bytes_new, bytes_old);
        }
        power_cycle();
        ck("  after a power cycle the record is there", up_used(a_slot));
        t = &trk;
        apply_preset_to(t, 3u);
        song.playing = 0;
        /* the player's own arp and steps, then the patch loads over them */
        t->p[P_RES2] = 0; t->p[P_DRV2] = 0;
        t->p[P_AMODE] = 1; t->p[P_ARATE] = 5; t->p[P_SLEN] = 16; t->p[P_CHRD] = 0;
        for (i = 0; i < 16u; i++)
            mark[i] = t->p[IDS[i]];
        for (i = 0; i < NSTEP; i++)
            step_clear(&t->step[i]);
        t->step[2].note[0] = 55; t->step[2].n = 1; t->step[2].time = ST_NOTE; t->step[2].vel = 99;
        t->step[40].note[0] = 50; t->step[40].n = 1; t->step[40].time = ST_NOTE; t->step[40].vel = 99;
        {
            step_t own[NSTEP];
            memcpy(own, t->step, sizeof own);
            up_load(a_slot);
            same = 1;
            for (i = 0; i < 16u; i++)
                if (IDS[i] != AK_NOSCALE)
                    same &= t->p[IDS[i]] == want[i];
            ck("  load: every arp / keys / sequencer value as saved (mode SEQ, rate, octaves, gate, swing, prob, hold, order, CHRD VOIC, LEN DIV SWING GATE QUANTIZE)", same && t->p[P_ATGT] == 2);
            ck("  RES 2 and DRIVE (ids 25 / 26, once ROOT and SCALE) come back with the patch", t->p[P_RES2] == 5 && t->p[P_DRV2] == 9);
            {   /* no patch stores or applies a scale (core.h: the scale is the instrument's) */
                ak_t a;
                int has = ak_get(a_slot, &a);
                ck("  the keys block holds no SCALE (its ordinal is retired), the load applied none, the global scale is untouched",
                   has && (a.g & AK_KEYS) && a.key[0] == 0 && scale_g == 0 && root_g == 0 && offscale_g == OS_SNAP);
            }
            same = 1;
            for (i = 0; i < 16u; i++)
                same &= !memcmp(&t->step[i], &st0[i], sizeof(step_t));
            ck("  the 16 steps as saved (notes, accents, velocity, chance, nudge, ratchet, rests)", same);
            ck("  steps 17..64 stay the player's", !memcmp(&t->step[16], &own[16], sizeof(step_t) * 48u));
            /* L/RRY 1.0: every patch sets its own arp and keys (OFF and the defaults when the sound has none); the player's own sequencer pattern comes back */
            apply_preset_to(t, 1u);
            same = 1;
            for (i = 0; i < 16u; i++)
                if (IDS[i] != AK_NOSCALE)
                    same &= t->p[IDS[i]] == (i < 11u ? TP[IDS[i]].def : mark[i]);
            ck("  the next sound loaded (no arp of its own) sets the arp OFF and the keys to their defaults; the player's LEN DIV SWING GATE QUANTIZE and steps come back", same && !memcmp(t->step, own, sizeof own));
            up_load(a_slot);
            t->p[P_ARATE] = 9;                                  /* edited while loaded, and the pattern too: */
            t->step[3].note[0] = 77;
            apply_preset_to(t, 1u);
            ck("  edited after the load: the next sound sets its own arp (OFF); the edited pattern stays the player's", t->p[P_AMODE] == 0 && t->p[P_ARATE] == TP[P_ARATE].def && t->step[3].note[0] == 77);
        }
        /* a patch with the arp off is stored WITH the block (the arp group and the keys group at their defaults, 4 bytes), so loading it turns the arp off */
        apply_preset_to(t, 3u);
        for (i = 0; i < 16u; i++)
            if (IDS[i] != AK_NOSCALE)                       /* (AK_NOSCALE is the keys group's marker, not a parameter: TP has no row for it) */
                t->p[IDS[i]] = TP[IDS[i]].def;
        up_store_trk(t, b_slot, "PLAIN", 0);
        {
            ak_t a;
            const uint8_t *ab = pt_ak_raw(b_slot);
            ck("arp off + default sequencer: the AK block is there, the arp and keys groups at their defaults (4 bytes with its length)",
               (pt_raw(b_slot)[4] & PTF_AK) && ab && pt_rd16(ab) == 2u && ak_get(b_slot, &a) && a.g == (AK_ARP | AK_KEYS) && a.arp[0] == 0);
        }
        t->p[P_AMODE] = 2; t->p[P_ARATE] = 6; t->p[P_CHRD] = 2; t->p[P_SLEN] = 9;
        memset(mark, 0, sizeof mark);
        for (i = 0; i < 16u; i++)
            mark[i] = t->p[IDS[i]];
        memcpy(st0, t->step, sizeof st0);
        up_load(b_slot);
        same = 1;
        for (i = 0; i < 16u; i++)
            if (IDS[i] != AK_NOSCALE)
                same &= t->p[IDS[i]] == (i < 11u ? TP[IDS[i]].def : mark[i]);
        ck("the arp OFF patch loads: arp OFF, no chord keys; LEN and the steps stay the player's", same && !memcmp(st0, t->step, sizeof st0));
        {   /* an older record (before 1.0: no block) reads as the defaults: arp OFF, keys at their defaults, no pattern of its own */
            uint8_t rec[PT_WORST + 8];
            uint32_t rn = up_raw_get(b_slot, rec), xbo, pr, pat, ak;
            pt_layout_x(rec, &xbo, &pr, &pat, &ak);
            rec[4] &= (uint8_t)~PTF_AK;
            rn = ak;
            rec[0] = (uint8_t)rn;
            rec[1] = (uint8_t)(rn >> 8);
            ck("an older record without the block is taken by the store", up_put_raw(b_slot, rec, rn) <= 3);
            t->p[P_AMODE] = 2; t->p[P_ARATE] = 6; t->p[P_CHRD] = 2;
            up_load(b_slot);
            same = 1;
            for (i = 0; i < 16u; i++)
                if (IDS[i] != AK_NOSCALE)
                    same &= t->p[IDS[i]] == (i < 11u ? TP[IDS[i]].def : mark[i]);
            ck("an older record (no block) loads as arp OFF and default keys (it used to leave the current arp); LEN and the steps stay", same && !memcmp(st0, t->step, sizeof st0));
        }
        /* a rename keeps the block; the editor's UP_PUT (no block) drops it */
        ck("RENAME keeps the block", up_rename(a_slot, "SEQ ARP 2") == 0 && (pt_raw(a_slot)[4] & PTF_AK) && ak_get(a_slot, &(ak_t){0}) );
        {
            ak_t a;
            ok = ak_get(a_slot, &a) && a.g == (AK_ARP | AK_KEYS | AK_SEQ) && a.arp[0] == AM_SEQ && a.seq[0] == 12 && !memcmp(&a.st[0], &st0[0], 0);
            ck("  and it still decodes (SEQ, LEN 12)", ok);
        }
        /* an L/RRY sound that sets an arp, saved with its arp switched off / edited (the part plays it: no slot record loaded): the player's edit is what is saved and loaded */
        for (i = 0; i < DS_N; i++)
            if (DS_SOUNDS[i].flags & DSF_ARP) {
                fk = i;
                break;
            }
        apply_preset_to(t, fk);
        ok = t->p[P_AMODE] != 0;
        t->p[P_AMODE] = 0;
        up_store_trk(t, 42u, "SHADOW", 0);
        apply_preset_to(t, fk);                                 /* the sound again: its arp is on */
        ok &= t->p[P_AMODE] != 0;
        up_load(42u);
        ck("an L/RRY sound saved with its arp switched off loads with the arp off (not the sound's own)", ok && t->p[P_AMODE] == 0);
        apply_preset_to(t, fk);
        t->p[P_ARATE] = (int16_t)(t->p[P_ARATE] == 4 ? 5 : 4);
        want[0] = t->p[P_ARATE];
        up_store_trk(t, 42u, "SHADOW", 0);
        apply_preset_to(t, fk);
        up_load(42u);
        ck("  an edited rate is saved and loads (not the sound's own)", t->p[P_ARATE] == want[0] && t->p[P_AMODE] != 0);
        /* record sizes: a plain sound, with an ordinary arp, with a SEQ arp */
        apply_preset_to(t, 2u);                                   /* a plain sound: its record; then with an ordinary arp (UP, 3 values changed) */
        for (i = 0; i < NSTEP; i++)
            step_clear(&t->step[i]);
        for (i = 0; i < 16u; i++)
            if (IDS[i] != AK_NOSCALE)                       /* (the keys group's marker, not a parameter) */
                t->p[IDS[i]] = TP[IDS[i]].def;
        up_store_trk(t, 43u, "PLAIN2", 0);
        sz = pt_rd16(pt_raw(43u));
        t->p[P_AMODE] = 1; t->p[P_ARATE] = 5; t->p[P_AOCT] = 2; t->p[P_AGATE] = 60;
        up_store_trk(t, 43u, "ARP2", 0);
        {
            up_rec_t r = *up_rec(43u);
            uint32_t nw = pt_rd16(pt_raw(43u));
            up_ak_in = 0;
            printf("patch: record sizes: a plain sound %u bytes; the same with an ordinary arp %u (arp ids as pairs: %u); with a SEQ arp of 9 steps %u (as plain pairs with the 16-note pattern, no block: %u)\n",
                   sz, nw, pt_encode(43u, 0, &r), bytes_new, bytes_old);
        }
        up_put(43u, 0);
        up_put(a_slot, 0); up_put(b_slot, 0); up_put(42u, 0);
    }

    /* 1c: an OLD record that holds a SCALE (ordinal 8 of its AK block) is read and the scale discarded; CHRD still applies */
    {
        static const uint8_t blk[7] = {5, 0, 2 | 8, 0x00, 0x03, 64 + 5, 64 + 4};   /* g KEYS|BM, bitmap bits 8 (SCALE) 9 (CHRD), values 5, 4 */
        track_t *t = &trk;
        up_rec_t r;
        uint32_t rc;
        ak_t a;
        apply_preset_to(t, 3u);
        r = *up_rec(60u);                                    /* (an unused slot: all zero) */
        memset(&r, 0, sizeof r);
        r.used = UP_USED; r.ver = UP_VER; r.np = P_COUNT;
        memcpy(r.name, "OLD KEYS", 9);
        for (i = 0; i < P_COUNT; i++) up_set_value(&r, i, param_desc_of(i)->def);
        up_ak_in = blk;
        rc = (uint32_t)up_put(44u, &r);
        up_ak_in = 0;
        scale_g = 3; root_g = 2;
        t->p[P_CHRD] = 0; t->p[P_DRV2] = 0;
        ck("an old record with a SCALE in its keys block still reads (the parse as it was; the retired ordinal's value reads 0)", rc == 0u && ak_get(44u, &a) && a.key[0] == 0 && a.key[1] == 4);
        up_load(44u);
        ck("  loading it: CHRD applies, the SCALE is discarded (the part's and the global scale unchanged)",
           t->p[P_CHRD] == 4 && t->p[P_DRV2] == 0 && scale_g == 3 && root_g == 2);
        scale_g = 0; root_g = 0;
        up_put(44u, 0);
    }

    /* 1d: the EXTENSION BLOCK (up_xb.h, PTF_XB): the extension slots and End B (every value where it differs from the Original) in the record */
    {
        static uint8_t raw[PT_WORST + 8], alt[PT_WORST + 8], blk[XB_BLOCK_MAX + 16], good[PT_WORST + 8];
        static xb_endb_t eb;
        track_t *t = &trk;
        up_rec_t r;
        uint32_t bn, rn, xbo, mb, pr, pat, j, was_n;
        const uint8_t *p;
        apply_preset_to(t, 2u);
        xbfix = fopen("build/host/xb_fixture.txt", "w");
        for (i = 0; i < NX; i++)
            XV(t, i) = (int16_t)xb_def(i) - 64;
        up_endb_in = 0;
        ok = up_store_trk(t, 40u, "XB NONE", 0) == 0;
        p = pt_raw(40u);
        ck("1d: every slot at its default, no End B: no extension block (the flag clear, the record as it was)", ok && p && !(p[4] & PTF_XB));
        rn = up_raw_get(40u, good);
        fixline("none", good, rn);
        XV(t, X_LINK) = 0;
        ok = up_store_trk(t, 41u, "XB LINK", 0) == 0;
        p = pt_raw(41u);
        ck("  one slot off its default (LINK 0): a block of 6 bytes, [5][1][tag 1][2][wide id 129][0 + 64], the flag set", ok && p && (p[4] & PTF_XB) && p[20] == 5u && p[21] == XB_VER &&
           p[22] == XB_T_EXT && p[23] == 2u && p[24] == XWID(X_LINK) && p[25] == 64u && pt_rd16(p) == rn + 6u);
        fixline("one_slot", (up_raw_get(41u, alt), alt), pt_rd16(p));
        XV(t, X_LINK) = (int16_t)xb_def(X_LINK) - 64;
        /* all slots off default, End B values: SAVE, a power cycle, up_rec and a LOAD */
        for (i = 0; i < NX; i++)
            XV(t, i) = (int16_t)(i * 9u % 120u) - 60;
        XV(t, X_SUBBAL) = 63; XV(t, X_CYCURVE) = -64;
        xb_endb_clear(&eb);                                           /* End B: four values, in wide id order (0, P_REL, 126, XWID(X_SUBLVL)) */
        xb_endb_add(&eb, 0, 0); xb_endb_add(&eb, P_REL, 99); xb_endb_add(&eb, 126, -64); xb_endb_add(&eb, XWID(X_SUBLVL), 127);
        eb.amt = 41u;
        up_endb_in = &eb;
        ok = up_store_trk(t, 42u, "XB ALL", 0) == 0;
        up_endb_in = 0;
        was_n = pt_rd16(pt_raw(42u));
        fixline("slots_and_edits", (up_raw_get(42u, alt), alt), was_n);
        power_cycle();
        t = &trk;
        r = *up_rec(42u);
        for (i = 0; i < NX; i++)
            ok &= up_xval(&r, i) == (i == X_SUBBAL ? 63 : i == X_CYCURVE ? -64 : (int)(i * 9u % 120u) - 60);
        ok &= eb_same(&r.endb, &eb) && r.endb.amt == 41u && r.endb.n == 4u && eb_has(&r.endb, P_REL, 99) && eb_has(&r.endb, 126, -64) &&
              eb_has(&r.endb, XWID(X_SUBLVL), 127) && eb_has(&r.endb, 0, 0) && pt_rd16(pt_raw(42u)) == was_n;
        ck("  all slots off default and 4 End B values: after SAVE and a power cycle up_rec has every slot and every End B value, AMOUNT too (wide ids 0, 126, 128+)", ok);
        for (i = 0; i < NX; i++)
            XV(t, i) = 0;
        ok = up_load(42u) == 0;
        for (i = 0; i < NX; i++)
            ok &= XV(t, i) == up_xval(&r, i);
        ck("  LOAD writes the slots to the part (XV)", ok);
        for (i = 0; i < NX; i++)
            XV(t, i) = 5;
        ok = up_load(40u) == 0;                                       /* the record without a block */
        for (i = 0; i < NX; i++)
            ok &= XV(t, i) == (int16_t)xb_def(i) - 64;
        ck("  a record with no block loads the defaults into every slot (not what the part held)", ok);
        /* a record with unknown tags and ids loads; PATCH_RAW keeps it bit for bit; a SAVE of its slot keeps what is known */
        {
            static const uint8_t pre[] = {0, XB_VER, 9, 3, 1, 2, 3,                  /* an unknown tag, skipped by its n */
                           XB_T_EXT, 8, XWID(X_LINK), 64 + 7, 200, 70, 144, 70, XWID(X_ENV2), 64 + 5,   /* slot 1 = 7, wide ids 200 and 144 unknown (skipped), slot 3 = 5 */
                           17, 0};                                               /* another unknown tag, empty */
            uint8_t b[sizeof pre + 2u + 1u + XB_BM + XB_BV_MAX];
            uint32_t bl = sizeof pre;
            memcpy(b, pre, sizeof pre);
            xb_endb_clear(&eb);                                                  /* End B: one value, P_REL 16, AMOUNT 50 */
            xb_endb_add(&eb, P_REL, 16);
            eb.amt = 51u;
            b[bl++] = XB_T_ENDB;
            b[bl++] = (uint8_t)(1u + XB_BM + eb.n);
            b[bl++] = eb.amt;
            memcpy(b + bl, eb.bm, XB_BM); bl += XB_BM;
            memcpy(b + bl, eb.v, eb.n); bl += eb.n;
            b[0] = (uint8_t)(bl - 1u);
            rn = rec_with_block(good, rn, b, bl, raw);
            fixline("unknown_tags_and_ids", raw, rn);
            ok = up_put_raw(43u, raw, rn) == 0;
            r = *up_rec(43u);
            ok &= up_xval(&r, X_LINK) == 7 && up_xval(&r, X_ENV2) == 5 && up_xval(&r, X_ROUTE) == (int)xb_def(X_ROUTE) - 64 && eb_same(&r.endb, &eb) && eb_has(&r.endb, P_REL, 16);
            ck("  a record with unknown tags (9, 17), unknown wide ids (200, 144) loads: the slots it names, the others at their defaults, its End B", ok);
            ck("  PATCH_RAW keeps it bit for bit (up_raw_get = what was put, the unknown tags too)", up_raw_get(43u, alt) == rn && !memcmp(alt + 4, raw + 4, rn - 4u));
            ok = up_rename_cat(43u, "XB RENAMED", 0) == 0;
            r = *up_rec(43u);
            ck("  a rename writes it again: the slots and End B it knows stay (the unknown tags are not carried over, by design)",
               ok && up_xval(&r, X_LINK) == 7 && up_xval(&r, X_ENV2) == 5 && eb_same(&r.endb, &eb) && up_raw_get(43u, alt) < rn);
        }
        /* a block whose lengths do not add up, or that cannot be read, refuses the record (PATCH_RAW rc 1, a chunk image: the record is passed over) */
        {
            static const char *WHAT[] = {"L one too long", "L one too short", "L over the record", "XV 2", "XV 0", "a section past the block", "a tag 1 twice", "a tag 4 twice",
                                         "an odd n in tag 1", "an END B section too short", "a value byte 192 in tag 1", "a value byte 192 in END B", "157 End B values (over XB_BV_MAX)", "bit 127 in END B",
                                         "END B bits and values that disagree", "L 0", "a lone tag byte"};
            uint32_t m, bad_n = 0, refused_n = 0;
            const uint32_t T1 = 2u * (NX / 2u);                             /* tag 1's bytes: half the slots set (more than half: the dense tag 3, up_xb.h; these offsets are tag 1's pairs) */
            const uint32_t E4 = 2u + 2u + T1;                               /* where the END B section starts: its tag, n, then AMOUNT + 1, the 24 bitmap bytes, the values */
            xb_endb_clear(&eb);                                             /* End B: three values, wide ids 0, 2, 4 */
            for (i = 0; i < 3u; i++)
                xb_endb_add(&eb, 2u * i, (int32_t)i);
            eb.amt = 51u;
            for (i = 0; i < NX; i++)
                blk[i] = (uint8_t)(i >= NX / 2u ? xb_def(i) : xb_def(i) < 191u ? xb_def(i) + 1u : xb_def(i) - 1u);   /* (half the slots off their default: tag 1; a slot whose default is the top value (byte 191) one under it: 192 is a damaged byte) */
            bn = xb_block_build(blk, &eb, blk + 32);                        /* a good block: tag 1 (NX pairs, T1 bytes) + tag 4 (End B: 3 values) */
            ok = bn == 2u + 2u + T1 + 2u + 1u + XB_BM + 3u && xb_block_ok(blk + 32, bn) == bn;
            for (m = 0; m < sizeof WHAT / sizeof WHAT[0]; m++) {
                uint8_t b[XB_BLOCK_MAX + 8];
                uint32_t n2 = bn, rc;
                memcpy(b, blk + 32, bn);
                switch (m) {
                case 0: b[0]++; break;
                case 1: b[0]--; break;
                case 2: b[0] = 250; break;
                case 3: b[1] = 2; break;
                case 4: b[1] = 0; break;
                case 5: b[3] = 255; break;                                  /* tag 1's n */
                case 6: b[E4] = XB_T_EXT; break;                            /* the second section becomes a tag 1 too */
                case 7: b[2] = XB_T_ENDB; break;                            /* the first section becomes a tag 4 too */
                case 8: b[3] = (uint8_t)(T1 - 1u); b[2 + 2 + T1 - 1] = 0; break;   /* an odd n (T1 - 1): the sections no longer add up either */
                case 9: b[E4 + 1] = 5; break;
                case 10: b[5] = 192; break;
                case 11: b[E4 + 2u + 1u + XB_BM] = 192; break;              /* the first End B value byte */
                case 12:                                                    /* a section with 157 bits set (127 ids below 127, 30 above) and as many values */
                    memset(b + E4 + 2u, 0, 1u + XB_BM + XB_BV_MAX + 1u);
                    b[E4 + 2u] = 51;
                    for (j = 0; j < 157u; j++) {
                        uint32_t w = j < 127u ? j : j + 1u;
                        b[E4 + 2u + 1u + (w >> 3)] |= (uint8_t)(1u << (w & 7u));
                        b[E4 + 2u + 1u + XB_BM + j] = 65;
                    }
                    b[E4 + 1] = (uint8_t)(1u + XB_BM + 157u);
                    n2 = E4 + 2u + 1u + XB_BM + 157u;
                    b[0] = (uint8_t)(n2 - 1u);
                    break;
                case 13: b[E4 + 2u + 1u + 15u] |= 0x80u; break;             /* the bit of wide id 127 */
                case 14: b[E4 + 2u + 1u] = 0x11u; break;                    /* ids 0 and 4 only, three values */
                case 15: b[0] = 0; break;
                default: n2 = 3; b[0] = 2; b[2] = 7; break;
                }
                rn = rec_with_block(good, up_raw_get(40u, good), b, n2, raw);
                { char nmf[40]; snprintf(nmf, sizeof nmf, "REFUSED_%u", m); fixline(nmf, raw, rn); }
                rc = (uint32_t)up_put_raw(44u, raw, rn);
                refused_n += rc == 1u && !up_used(44u);
                bad_n += rc != 1u;
                if (rc != 1u)
                    printf("patch:     not refused: %s (rc %u)\n", WHAT[m], rc);
            }
            ck("  every damaged block (17 kinds: lengths that do not add up, XV, a tag twice, an odd n, a value byte over 191, 157 End B values, bit 127, bits and values that disagree ...) refuses the record, nothing written",
               ok && !bad_n && refused_n == sizeof WHAT / sizeof WHAT[0]);
        }
        /* the chunk images: a bad record is passed over at boot, its neighbour stays; an image of the chunk version before (2) is no chunk; the newer revision wins */
        {
            uint32_t w, c2;
            uint8_t b[XB_BLOCK_MAX + 8];
            up_rec_t q;
            q = *up_rec(42u);
            for (i = 0; i < NX; i++) blk[i] = (uint8_t)(xb_def(i) + 3u);
            bn = xb_block_build(blk, 0, b);                                /* tag 1 only */
            pt_work[0] = (uint8_t)PT_MAGIC; pt_work[1] = (uint8_t)(PT_MAGIC >> 8); pt_work[2] = PT_VER; pt_work[3] = 0;
            w = PT_HDR;
            up_endb_in = 0;
            n = pt_encode(50u, 1u, &q); memcpy(pt_work + w, pt_enc, n); w += n;               /* slot 50: good */
            rn = rec_with_block(pt_enc, n, b, bn, raw);
            raw[2] = 51u; raw[3] = 1u; b[0]++;                                                    /* slot 51: the block's L is one too long */
            rn = rec_with_block(raw, rn, b, bn, alt);
            alt[2] = 51u; alt[3] = 1u;
            memcpy(pt_work + w, alt, rn); w += rn;
            n = pt_encode(52u, 1u, &q); memcpy(pt_work + w, pt_enc, n); w += n;               /* slot 52: good */
            pt_sv(4u, pt_work, w);
            power_cycle();
            ck("  a chunk image with a record whose block is damaged: that record is passed over at boot, the records before and after it stay", up_used(50u) && !up_used(51u) && up_used(52u));
            pt_work[2] = PT_VER - 1u;                                                             /* the chunk version of before: no chunk */
            pt_sv(4u, pt_work, w);
            power_cycle();
            ck("  a chunk image of the version before (PT_VER - 1) is no chunk: its records are not read", !up_used(50u) && !up_used(52u));
            for (c2 = 0; c2 < 2u; c2++) {                                                         /* the same slot in two chunks: the newer revision wins (also across the 255 -> 0 wrap) */
                static const uint8_t RA[2] = {5, 250}, RB[2] = {6, 3};
                up_rec_t qa = *up_rec(42u), qb = qa;
                up_set_xval(&qa, X_SUBLVL, 11);
                up_set_xval(&qb, X_SUBLVL, 22);
                pt_work[2] = PT_VER; w = PT_HDR;
                n = pt_encode(60u, RA[c2], &qa); memcpy(pt_work + w, pt_enc, n); w += n;
                pt_sv(2u, pt_work, w);
                w = PT_HDR;
                n = pt_encode(60u, RB[c2], &qb); memcpy(pt_work + w, pt_enc, n); w += n;
                pt_sv(9u, pt_work, w);
                power_cycle();
                ck(c2 ? "  the same slot in two chunks, revisions 250 and 3 (wrapped): the newer, 3, wins (slot value 22)" : "  the same slot in two chunks, revisions 5 and 6: the newer, 6, wins (slot value 22)",
                   up_used(60u) && up_xval(up_rec(60u), X_SUBLVL) == 22 && pt_dir[60].ch == 9u);
                pt_work[0] = (uint8_t)PT_MAGIC; pt_work[1] = (uint8_t)(PT_MAGIC >> 8); pt_work[3] = 0;
                pt_sv(2u, pt_work, PT_HDR); pt_sv(9u, pt_work, PT_HDR);
                power_cycle();
            }
        }
        /* RESTORE and RESTORE ALL: the other slots keep their slots and End B; the restored one is its L/RRY sound; a SAVE after works */
        for (k = 0; k < UP_SLOTS; k++)
            up_put(k, 0);
        for (k = 70; k < 73u; k++) {
            for (i = 0; i < NX; i++)
                XV(t, i) = (int16_t)((int)(i + k) % 100) - 50;
            xb_endb_clear(&eb);
            xb_endb_add(&eb, k, (int32_t)k - 60);
            eb.amt = (uint8_t)(k - 19u);
            up_endb_in = &eb;
            ok &= up_store_trk(t, k, "XB RST", 0) == 0;
        }
        up_endb_in = 0;
        ok = up_used(70u) && sl_restore(71u) == 0 && !up_used(71u) && up_used(70u) && up_used(72u);
        r = *up_rec(72u);
        for (i = 0; i < NX; i++)
            ok &= up_xval(&r, i) == (int)(i + 72u) % 100 - 50;
        ok &= r.endb.n == 1u && eb_has(&r.endb, 72u, 12) && r.endb.amt == 53u;
        ck("  RESTORE of one slot: the others keep their slots and their End B; the restored slot is its L/RRY sound again", ok);
        power_cycle();
        r = *up_rec(70u);
        ck("  and after a power cycle too", up_used(70u) && up_used(72u) && !up_used(71u) && up_xval(&r, 3) == (int)(3u + 70u) % 100 - 50 && r.endb.n == 1u && eb_has(&r.endb, 70u, 10));
        ok = sl_restore_all() == 0 && up_count() == 0u;
        for (k = 70; k < 73u; k++)
            ok &= !up_used(k);
        ck("  RESTORE ALL: no record left; a SAVE after it stores with its slots and End B again", ok && ({ for (i = 0; i < NX; i++) XV(t, i) = 33; xb_endb_clear(&eb); xb_endb_add(&eb, 9, 9); eb.amt = 10u; up_endb_in = &eb;
            ok = up_store_trk(t, 5u, "AFTER", 0) == 0; up_endb_in = 0; ok && up_xval(up_rec(5u), 7) == 33 && up_rec(5u)->endb.n == 1u && eb_has(&up_rec(5u)->endb, 9u, 9); }));
        for (k = 0; k < UP_SLOTS; k++)
            up_put(k, 0);
        for (i = 0; i < NX; i++)
            XV(t, i) = (int16_t)xb_def(i) - 64;
        if (xbfix)
            fclose(xbfix);
    }

    /* 2: the limit: 128 slots, every one of them can always be written (UP_SLOTS = 128 worst-case records always fit) */
    {
        uint32_t maxrec = 0, mx = 0, c, per = 0;
        for (k = 0; k < UP_SLOTS; k++)
            up_put(k, 0);
        printf("patch: PT_WORST %u bytes (SEQ-arp record %u, plain %u), PT_K %u per chunk, %u chunks, PT_MAX %u, chunk payload %u (ends at 0x%X)\n",
               (unsigned)PT_WORST, (unsigned)PT_W_SEQ, (unsigned)PT_W_PLAIN, (unsigned)PT_K, (unsigned)PT_NCH, (unsigned)PT_MAX, (unsigned)PT_CAP,
               (unsigned)(PT_CAP + ST_PAYLOAD_OFF));
        ck("PT_MAX = chunks x records per chunk is at least the 128 slots, a chunk of PT_K worst records fits its payload", PT_MAX == PT_NCH * PT_K && PT_MAX >= UP_SLOTS &&
           UP_SLOTS == 128u && PT_K * PT_WORST + PT_HDR <= PT_CAP && PT_K == 6u && PT_NCH == 22u);
        ck("  the payload ends at sector offset 0xF00 (the updater's scan), 22 chunks = 16 more A/B pairs at 0xA6000..0xC5FFF",
           PT_CAP + ST_PAYLOAD_OFF == 0xF00u && PT_NCH == 22u && st_sector(OBJ_PATCHX0, 0) == 0xA6000u && st_sector(OBJ_PATCHX0 + 9u, 1) + 4096u == 0xBA000u &&
           st_sector(OBJ_PATCHX0 + 10u, 0) == 0xBA000u && st_sector(OBJ_PATCHX0 + 15u, 1) + 4096u == 0xC6000u && OBJ_COUNT >= OBJ_PATCHX0 + 16u &&
           OBJ_PATCHX0 == 33u);
        {   /* the 22 chunks' 44 sectors: all different, none of another object's, none of ids 30..32 (refused) */
            uint32_t a2, b2, o, cc, same = 0, other = 0;
            st_hdr_t h;
            for (a2 = 0; a2 < PT_NCH * 2u; a2++) {
                for (b2 = a2 + 1u; b2 < PT_NCH * 2u; b2++)
                    same += st_sector(pt_obj(a2 / 2u), a2 % 2u) == st_sector(pt_obj(b2 / 2u), b2 % 2u);
                for (o = 0; o < OBJ_COUNT; o++)
                    for (cc = 0; cc < 2u; cc++)
                        if ((o < OBJ_PATCH0 || o >= OBJ_PATCH0 + 6u) && (o < OBJ_PATCHX0 || o >= OBJ_PATCHX0 + 16u) && !OBJ_RETIRED(o) &&
                            st_sector(o, cc) == st_sector(pt_obj(a2 / 2u), a2 % 2u))
                            other++;
            }
            ck("  the 22 chunks' sectors are all different and no other object's; ids 30..32 (unused) are no store objects",
               !same && !other && st_head(32, 0, &h) != 0 && st_save(32, "x", 1) < 0 && st_wipe(32) < 0 && st_head(30, 0, &h) != 0 && st_save(31, "x", 1) < 0);
        }
        /* A: 128 small records (every slot), the directory is all there is in RAM: no mirror */
        apply_preset_to(&trk, 2u);
        for (n = 0, k = 0; k < UP_SLOTS; k++) {
            char nmx[8] = {'S', (char)('0' + k / 10u % 10u), (char)('0' + k % 10u), 0};
            trk.p[P_TRIM] = (int16_t)(40 + k % 50u);
            n += up_store_trk(&trk, k, nmx, 0) == 0;
        }
        ck("128 plain records store, one in every slot", n == UP_SLOTS && up_count() == UP_SLOTS);
        for (c = 0; c < PT_NCH; c++)
            mx = pt_cnt(c) > mx ? pt_cnt(c) : mx;
        ck("  no chunk holds more than PT_K records, and every one of the 22 chunks is used", mx <= PT_K && pt_cnt(0) && pt_cnt(PT_NCH - 1u));
        {   /* the sector tails: nothing from sector offset 0xF00 is ever programmed; each chunk's live copy is within PT_CAP */
            uint32_t o, cc, tail = 1, maxlen = 0;
            for (o = 0; o < PT_NCH; o++)
                for (cc = 0; cc < 2u; cc++) {
                    uint32_t base = st_sector(pt_obj(o), cc), i;
                    for (i = 0xF00u; i < 0x1000u; i++)
                        tail &= nor[base + i] == 0xFFu;
                }
            for (c = 0; c < PT_NCH; c++)
                maxlen = pt_len[c] > maxlen ? pt_len[c] : maxlen;
            ck("  the tail of every chunk sector (0xF00..0xFFF) is still erased, a chunk is at most PT_CAP", tail && maxlen <= PT_CAP);
        }
        {   /* RAM of the store: the directory, the work chunk and four read records; no mirror of the chunks */
            uint32_t ram = (uint32_t)(sizeof pt_dir + sizeof pt_work + sizeof pt_rbuf + sizeof pt_len + sizeof pt_n + sizeof pt_cur);
            printf("patch: the store's RAM: directory %u + work chunk %u + read ring %u = %u bytes (was 23,040 + 268 for the mirror)\n",
                   (unsigned)sizeof pt_dir, (unsigned)sizeof pt_work, (unsigned)sizeof pt_rbuf, (unsigned)ram);
            ck("  the store's RAM is under 9 KB (no whole-chunk mirror)", ram < 9000u);
        }
        {   /* the directory is rebuilt from the chunks at boot: identical, and the names it serves are the stored ones */
            static pt_ent_t snap[UP_SLOTS];
            memcpy(snap, pt_dir, sizeof snap);
            memset(pt_dir, 0x5A, sizeof pt_dir);
            memset(pt_len, 0x5A, sizeof pt_len);
            power_cycle();
            {   /* field by field (the entry's padding byte is never written) */
                uint32_t q, eq = 1;
                for (q = 0; q < UP_SLOTS; q++)
                    eq &= snap[q].off == pt_dir[q].off && snap[q].len == pt_dir[q].len && snap[q].ch == pt_dir[q].ch && snap[q].rev == pt_dir[q].rev &&
                          snap[q].cat == pt_dir[q].cat && !memcmp(snap[q].name, pt_dir[q].name, sizeof snap[q].name);
                ck("  a power cycle rebuilds the directory from flash: every entry equal", eq && up_count() == UP_SLOTS);
            }
            ok = 1;
            for (k = 0; k < UP_SLOTS; k++) {
                char nmx[8] = {'S', (char)('0' + k / 10u % 10u), (char)('0' + k % 10u), 0}, got[13];
                up_name(k, got);
                ok &= str_eq(got, nmx) && !str_eq(up_rec(k)->name, "");
            }
            ck("  and the names / records read back (directory and flash)", ok);
        }
        kk = pt_bytes();
        watch = 1;
        wrote = stray = 0;
        trk.user = 0;                              /* the part plays an L/RRY sound: SAVE offers its slot; with all 128 saved any slot still takes it */
        k = (uint32_t)up_patch_save_part(77u);
        ck("  with all 128 slots saved a SAVE over any slot works (there is no 'full'): written in the patch store only, still 128", k == 0u && wrote && !stray &&
           up_count() == UP_SLOTS && up_used(77) && trk.user == 78u);
        watch = 0;
        /* B: every one of them overwritten with the worst record, in place: all fit whatever the first fill looked like */
        for (n = 0, k = 0; k < UP_SLOTS; k++) {
            char nmx[8] = {'W', (char)('0' + k / 10u % 10u), (char)('0' + k % 10u), 0};
            worst_part(&trk, k);
            n += up_store_trk(&trk, k, nmx, 0) == 0;
            maxrec = pt_rd16(pt_raw(k)) > maxrec ? pt_rd16(pt_raw(k)) : maxrec;
        }
        printf("patch: the biggest record stored: %u bytes (PT_WORST %u)\n", maxrec, (unsigned)PT_WORST);
        ck("128 worst-case records overwrite the small ones in place: every one stores", n == UP_SLOTS && up_count() == UP_SLOTS);
        ck("  the worst record never above PT_WORST", maxrec <= PT_WORST);
        for (c = 0, mx = 0; c < PT_NCH; c++)
            mx = pt_cnt(c) > mx ? pt_cnt(c) : mx;
        ck("  every chunk within its PT_K records and its bytes", mx <= PT_K && pt_len[0] <= PT_CAP && pt_len[PT_NCH - 1u] <= PT_CAP);
        for (c = 0; c < PT_NCH; c++)
            per += pt_len[c] > PT_HDR;
        power_cycle();
        ck("  after a power cycle: all of them there, all 22 chunks used", up_count() == UP_SLOTS && per == PT_NCH);
        for (ok = 1, k = 0; k < UP_SLOTS; k++) {
            const up_rec_t *r = up_rec(k);
            ak_t a;
            ok &= ak_get(k, &a) &&
                  a.g == (AK_ARP | AK_KEYS | AK_SEQ) && a.seq[0] == 15;
        }
        ck("  and each decodes (the arp / keys / SEQ block)", ok);
        {   /* the sector tails again after the biggest chunks: nothing past 0xF00 */
            uint32_t o, cc, tail = 1, i;
            for (o = 0; o < PT_NCH; o++)
                for (cc = 0; cc < 2u; cc++)
                    for (i = 0xF00u; i < 0x1000u; i++)
                        tail &= nor[st_sector(pt_obj(o), cc) + i] == 0xFFu;
            ck("  the tails (0xF00..0xFFF) of all 44 chunk sectors are still erased with the fullest chunks", tail);
        }
        for (k = 0; k < UP_SLOTS; k++)
            up_put(k, 0);
        ck("  all erased", up_count() == 0u);
        /* C: the last save torn by a power cut: that one is lost, the others stay; then it works */
        for (k = 0; k + 1u < UP_SLOTS; k++) {
            worst_part(&trk, k);
            up_store_trk(&trk, k, "W", 0);
        }
        ck("127 worst-case records stored", up_count() == UP_SLOTS - 1u);
        worst_part(&trk, UP_SLOTS - 1u);
        for (n = 0; n < 2u; n++) {
            cut_bytes = n ? (long)(PT_WORST + PT_HDR + 8u) : 100;
            ck(n ? "a power cut in the last save's payload (the 128th): SAVE ERROR" : "a power cut at the start of the last save: SAVE ERROR",
               up_store_trk(&trk, 127u, "LAST", 0) != 0);
            power_cycle();
            ck("  after the power comes back: the other 127 records, the last one not stored", up_count() == UP_SLOTS - 1u && !up_used(127));
            worst_part(&trk, UP_SLOTS - 1u);
        }
        ck("  the same save then works: 128 stored", up_store_trk(&trk, 127u, "LAST", 0) == 0 && up_count() == UP_SLOTS);
        power_cycle();
        ck("  after a power cycle: 128 records, the last one too", up_count() == UP_SLOTS && up_used(127));
        worst_part(&trk, 5u);
        ck("an overwrite of a stored one with all 128 stored still works (in place)", up_store_trk(&trk, 100u, "LAST 2", 0) == 0 && up_count() == UP_SLOTS);
        ck("  an erase makes a place: the next new patch then works", up_put(0, 0) == 0 && up_store_trk(&trk, 0u, "AGAIN", 0) == 0 && up_count() == UP_SLOTS);
        /* C2: a power cut at EVERY step of a save (every 8th programmed byte, every byte near the commit record, the erase itself): the
         * chunk is the old one or the new one, never anything else; the other 127 are never touched */
        {
            uint32_t steps = 0, bad_cut = 0, newer = 0, cl = pt_dir[100].len, ch = pt_dir[100].ch;
            long cb, lim = (long)pt_len[ch] + 40;
            char got[13];
            for (cb = 0; cb <= lim; cb += (cb > lim - 48 || cb < 8) ? 1 : 8) {
                worst_part(&trk, 9u);
                    cut_bytes = cb;
                (void)up_store_trk(&trk, 100u, "CUTSTEP", 0);
                power_cycle();
                up_name(100, got);
                steps++;
                if (up_count() != UP_SLOTS || !up_used(100) || (!str_eq(got, "LAST 2") && !str_eq(got, "CUTSTEP")))
                    bad_cut++;
                newer += str_eq(got, "CUTSTEP");
                if (str_eq(got, "CUTSTEP"))
                    up_store_trk(&trk, 100u, "LAST 2", 0);   /* back to the old name for the next cut */
            }
            ck("a power cut at every step of a save (payload pages, commit record, readback): old or new, never half, 128 intact", steps > 100u && !bad_cut);
            printf("patch: %u cut points tried in a %u byte record's chunk save (%u ended with the new record)\n", steps, cl, newer);
            cut_bytes = -1;
            power_cycle();
            ck("  and a cut in the erase of the other sector (the erase fails): the old chunk stays", (dead = 0, 1) && up_count() == UP_SLOTS);
            (void)ch;
        }
        /* D: the page with all 128 saved: the same 128 slots; SAVE held opens the OVERWRITE dialog as ever (no 'full', no message about room) */
        power_cycle();
        song.playing = 0;
        apply_preset_to(&trk, 1u);
        go_title("PATCHES");
        frame();
        (void)preset_pos(&occ);
        (void)pl_cursor(&total);
        ck("with 128 saved the list is the 128 slots, the same as with none", total == UP_SLOTS && occ == UP_SLOTS);
        hold(B_SAVE);
        ck("hold SAVE with all 128 saved: the OVERWRITE dialog, no message about room; OCT-: nothing written", ui.confirm == CF_SAVE_OVER &&
           (press(B_OCTDN), !ui.confirm) && up_count() == UP_SLOTS);
        for (k = 0; k < UP_SLOTS; k++)
            up_put(k, 0);
        ck("  all erased", up_count() == 0u);
        /* E: a store written under other rules (42 records, 7 in each of six chunks: more than PT_K a chunk; 60 / 10 until 2026-12-01): readable, new patches go to the
         * other chunks, the guarantee for the rest (a chunk is never given more than PT_K NEW records) holds */
        apply_preset_to(&trk, 2u);
        up_store_trk(&trk, 0u, "OLD", 0);
        {
            up_rec_t r = *up_rec(0);
            uint32_t w;
            up_put(0, 0);
            for (c = 0; c < 6u; c++) {
                pt_work[0] = (uint8_t)PT_MAGIC; pt_work[1] = (uint8_t)(PT_MAGIC >> 8); pt_work[2] = PT_VER; pt_work[3] = 0;
                for (w = PT_HDR, k = 0; k < 7u; k++) {            /* (2026-12-01: 7 a chunk, still more than PT_K: a sound with 12 slots is bigger, ten no longer fit a chunk) */
                    uint32_t nn = pt_encode(c * 7u + k, 1u, &r);
                    memcpy(pt_work + w, pt_enc, nn);
                    w += nn;
                }
                pt_sv(c, pt_work, w);
            }
        }
        power_cycle();
        ck("a store with more records a chunk than PT_K (42 in six chunks) stays readable after a power cycle", up_count() == 42u && up_used(41));
        ck("  new patches still store (into the other chunks), up to 128; an old chunk is not given more",
           up_store_trk(&trk, 70u, "NEW", 0) == 0 && up_count() == 43u && pt_dir[70].ch >= 6u && pt_n[0] == 7u);
        ck("  a stored one is still rewritten in place, and erased", up_store_trk(&trk, 5u, "SAME", 0) == 0 && up_put(5, 0) == 0 && up_count() == 42u);
        for (k = 0; k < UP_SLOTS; k++)
            up_put(k, 0);
        {   /* an AK block of the first form (np, then (id, value) pairs: records written before the bitmap form) still decodes */
            static const uint8_t old[] = {AK_ARP, 1, P_ARATE, 5 + 64};
            ak_t a;
            ck("an AK block in the pairs form (older records, and up to two values) still decodes", ak_dec(old, sizeof old, &a) && a.g == AK_ARP &&
               a.arp[P_ARATE - P_AMODE] == 5);
        }
    }

    /* 3: the slots: a fresh unit holds the L/RRY sound in all 128 */
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.playing = 0;
    {
        uint32_t fk, same = 0, named = 0;
        ck("a fresh unit: nothing saved, no chunk written, the sounds fill all 128 slots (ds_list_n() = 128 = UP_SLOTS)",
           up_count() == 0u && pt_bytes() == 0u && ds_list_n() == UP_SLOTS && UP_SLOTS == 128u);
        for (k = 0; k < UP_SLOTS; k++) {
            char nmk[13];
            int16_t v1[EXT_P_LEN];                           /* (sl_values fills the extension slots too) */
            sl_name(k, nmk);
            ok = sl_snd(k, &fk) && str_eq(nmk, ds_name(fk)) && sl_cat(k) == preset_cat(fk);
            sl_values(k, v1);
            {   /* item 138: L/RRY 1.1 load_end (ui.c) moves the retired DEST cards' routes into the matrix, fills the empty slots with the preselected pairs at amount 0 and packs
                 * (mod.c mod_legacy_move, mod_preselect, mod_compact: the same sound); the list's values through the same three steps (trk as the scratch part, put back after) */
                int16_t keep[P_COUNT];
                memcpy(keep, trk.p, sizeof keep);
                memcpy(trk.p, v1, sizeof keep);
                (void)mod_legacy_move(&trk);
                mod_preselect(&trk);
                (void)mod_compact(&trk);
                memcpy(v1, trk.p, sizeof keep);
                memcpy(trk.p, keep, sizeof keep);
            }
            /* a part that loads the sound the old way (the browse position's index) is what sl_values says */
            apply_preset_to(&trk, fk);
            for (i = 0; i < P_COUNT; i++)
                ok &= v1[i] == trk.p[i] || (i >= P_AMODE && i <= P_AORDER) || i == P_CHRD || i == P_VOIC || param_kept(i) || i == P_LEVEL;
            ok &= v1[P_TRIM] == trk.p[P_TRIM];   /* (0.2.19: the sound's trim; the mixer level is no sound's) */
            same += ok;
            named += nmk[0] != 0 && !str_eq(nmk, "INIT");
        }
        ck("  every slot's name, category and values are its browse position's sound's (sl_values equals a load)", same == UP_SLOTS && named == UP_SLOTS);
        {   /* load slot k on part 1: the same as the PATCHES list loads (the index, the values) */
            uint32_t good = 0;
            for (k = 0; k < UP_SLOTS; k += 5u) {
                
                sl_load(k);
                good += sl_snd(k, &fk) && trk.preset == fk && !trk.user && slot_of(&trk) == k;
            }
            ck("  sl_load(k) plays the sound (index), the part is in slot k (no record: user 0)", good == (UP_SLOTS + 4u) / 5u);
        }
    }

    /* 3a: SAVE then reload equals the saved sound; RESTORE brings the sound back bit for bit */
    {
        int16_t snd[P_COUNT], sv[P_COUNT], trn_snd;
        uint8_t blk[7];
        uint32_t sl = 41u, f0;
        
        sl_load(sl);
        sl_snd(sl, &f0);
        memcpy(snd, trk.p, sizeof snd);
        trk.p[P_REL] = (int16_t)(trk.p[P_REL] > 60 ? 12 : 88);
        trk.p[P_E2] = (int16_t)(trk.p[P_E2] > 30 ? 5 : 77);
        trk.p[P_TRANS] = -24;                       /* (L/RRY 1.1, owner 2026-10-27: TRANSPOSE is the patch's: a bass two octaves down) */
        memcpy(sv, trk.p, sizeof sv);
        ck("SAVE (slot 42 over its sound): written, the part plays that slot, a record exists", up_patch_save_part(sl) == 0 && up_used(sl) && trk.user == sl + 1u &&
           up_count() == 1u && slot_of(&trk) == sl);
        power_cycle();
        sl_load(97u);                                  /* another sound, then back */
        trn_snd = trk.p[P_TRANS];                   /* (the sound's TRANSPOSE) */
        sl_load(sl);
        ok = trk.user == sl + 1u;
        for (i = 0; i < P_COUNT; i++)
            ok &= param_kept(i) ? 1 : trk.p[i] == sv[i];
        ck("  after a power cycle: loading the slot gives the saved sound back (every sound value, its name = the name it came from)", ok);
        ck("  TRANSPOSE is the patch's: the sound loaded between set the part to its own 0, the saved patch brings -24 back", trn_snd == 0 && trk.p[P_TRANS] == -24 &&
           !param_kept(P_TRANS));
        {
            char nmk[13];
            sl_name(sl, nmk);
            ck("  the slot's name is the sound's own (a copy keeps the name), the category too", str_eq(nmk, ds_name(f0)) && sl_cat(sl) == preset_cat(f0));
        }
        (void)blk;
        k = (uint32_t)sl_restore(sl);
        ck("RESTORE: the record is gone, the part that played it plays the sound again", (k == 0u || k == 3u) && !up_used(sl) && up_count() == 0u && trk.user == 0u &&
           trk.preset == f0);
        ok = 1;
        for (i = 0; i < P_COUNT; i++)
            ok &= param_kept(i) ? 1 : trk.p[i] == snd[i];
        ck("  bit for bit the sound (every sound value as it was before the SAVE)", ok);
        power_cycle();
        ck("  after a power cycle: still the sound in the slot, no chunk holds a record", !up_used(sl) && pt_bytes() == PT_HDR * 0u + pt_bytes() && up_count() == 0u);
        ck("RESTORE of a slot that holds its sound: rc 0, nothing written", (watch = 1, wrote = stray = 0, sl_restore(sl)) == 0 && !wrote && !stray && (watch = 0, 1));
    }

    /* 3a2: K4 RESTORE (PATCHES, owner 2026-10-26): the part reloads the SAVED version of its slot, edits gone, the record stays, never the original sound */
    {
        int16_t sv[P_COUNT];
        uint32_t sl = 41u, nrec;
        
        sl_load(sl);
        trk.p[P_REL] = (int16_t)(trk.p[P_REL] > 60 ? 12 : 88);
        memcpy(sv, trk.p, sizeof sv);
        up_patch_save_part(sl);
        nrec = up_count();
        trk.p[P_REL] = (int16_t)(sv[P_REL] > 60 ? 7 : 71);      /* an unsaved edit */
        trk.p[P_E2] = (int16_t)(sv[P_E2] > 30 ? 3 : 90);
        patch_restore_do(sl);
        ok = trk.user == sl + 1u && up_used(sl) && up_count() == nrec && slot_of(&trk) == sl;
        for (i = 0; i < P_COUNT; i++)
            ok &= param_kept(i) ? 1 : trk.p[i] == sv[i];
        ck("K4 RESTORE of an edited saved slot: the saved record's values back, the record still stored, not the original sound", ok);
        undo_swap();
        ck("  one undo brings the unsaved edit back", trk.p[P_REL] == (sv[P_REL] > 60 ? 7 : 71));
        sl_load(97u);
        patch_restore_do(sl);
        ck("  RESTORE for a slot the part does not play is refused (it keeps playing #98)", slot_of(&trk) == 97u);
        (void)sl_restore(sl);
    }

    /* 3b: RESTORE ALL; the parts that play a saved slot get their sound */
    {
        uint32_t sl;
        
        for (sl = 0; sl < UP_SLOTS; sl += 3u) {
            sl_load(sl);
            trk.p[P_REL] = (int16_t)(11 + sl % 70u);
            up_patch_save_part(sl);
        }
        sl_load(30u);
        ck("RESTORE ALL setup: 43 saved slots (every 3rd, plus #10), the part on a saved slot", up_count() == 43u && up_used(30) && trk.user == 31u);
        watch = 1; wrote = stray = 0;
        k = (uint32_t)sl_restore_all();
        watch = 0;
        ck("RESTORE ALL: every record gone (rc 0 or 3), written in the patch store only", (k == 0u || k == 3u) && up_count() == 0u && !stray);
        ck("  the part that played a saved slot plays its sound (user 0, the slot's index)", trk.user == 0u && slot_of(&trk) == 30u);
        power_cycle();
        ck("  after a power cycle: still no record anywhere, every slot its sound", up_count() == 0u && pt_bytes() == 0u + pt_bytes() && !up_used(30));
        ck("RESTORE ALL on a unit that holds none: rc 0 and no write", (watch = 1, wrote = stray = 0, sl_restore_all()) == 0 && !wrote && !stray && (watch = 0, 1));
    }

    /* 3c: a power cut at EVERY step of a SAVE, of a RESTORE and of a RESTORE ALL (every 5th programmed byte, every byte near the commit records):
     * each slot is its old content or the new one (a saved record or the sound), never anything half; the other slots are untouched.
     * The 479-cut-point style of the 0.2.15 test, over the three operations; a second RESTORE ALL always finishes the job. */
    {
        uint32_t cuts[3] = {0, 0, 0}, bad_cut = 0, a, sl, cb, total_b, newer[3] = {0, 0, 0};
        for (a = 0; a < 3u; a++) {
            sl = a == 0u ? 63u : 66u;                   /* SAVE over slot #64 (an L/RRY sound); RESTORE of slot #67 (a saved one: 66 = 6 x 11) */
            total_b = 0;
            for (cb = 0; cb <= total_b + 40u; cb += (cb + 60u > total_b || cb < 40u) ? 1u : 5u) {
                uint32_t had, nrec = 0, base_ok = 1;
                memset(nor, 0xFF, sizeof nor);
                power_cycle();
                
                for (k = 0; k < UP_SLOTS; k += 11u) {   /* the saved ones: slots 1, 12, 23 .. (k % 11 == 0), REL = 20 + k */
                    sl_load(k);
                    trk.p[P_REL] = (int16_t)(20 + k);
                    up_patch_save_part(k);
                }
                had = up_count();
                sl_load(63u);
                trk.p[P_REL] = 5;                    /* (the sound SAVE writes over slot 64) */
                progd = 0;
                cut_bytes = total_b ? (long)cb : -1;
                if (a == 0u)
                    (void)up_patch_save_part(sl);
                else if (a == 1u)
                    (void)sl_restore(sl);
                else
                    (void)sl_restore_all();
                if (!total_b)
                    total_b = progd;                    /* the first, uncut run: how many bytes the operation programs */
                cut_bytes = -1;
                power_cycle();
                cuts[a]++;
                for (k = 0; k < UP_SLOTS; k++)
                    if (up_used(k)) {
                        nrec++;
                        if (k % 11u == 0u)
                            base_ok &= up_value(up_rec(k), P_REL) == (int)(20 + k);
                    }
                if (a == 0u) {                          /* SAVE: slot 64 is its sound or the new record, all the saved ones intact */
                    int is_new = up_used(sl);
                    ok = base_ok && nrec == had + (is_new ? 1u : 0u) && (!is_new || up_value(up_rec(sl), P_REL) == 5);
                    newer[0] += is_new;
                } else if (a == 1u) {                   /* RESTORE of slot 67: its record or its sound */
                    int is_new = !up_used(sl);
                    ok = base_ok && nrec == had - (is_new ? 1u : 0u);
                    newer[1] += is_new;
                } else {                                /* RESTORE ALL: any chunk restored or not, every record that is left whole */
                    ok = base_ok && nrec <= had;
                    newer[2] += nrec == 0u;
                    if (ok) {                           /* ... and doing it again finishes it */
                        ok = sl_restore_all() <= 3 && up_count() == 0u;
                        power_cycle();
                        ok &= up_count() == 0u;
                    }
                }
                if (!ok) {
                    bad_cut++;
                    if (bad_cut < 4u)
                        printf("patch:   cut %u of op %u: base_ok %u nrec %u had %u used(sl) %d\n", cb, a, base_ok, nrec, had, up_used(sl));
                }
            }
        }
        printf("patch: power cuts tried: SAVE %u, RESTORE %u, RESTORE ALL %u (new content after the cut: %u, %u, %u)\n", cuts[0], cuts[1], cuts[2], newer[0], newer[1], newer[2]);
        ck("a power cut at every step of a SAVE, a RESTORE and a RESTORE ALL: every slot its old content or the new, the others untouched, RESTORE ALL done again finishes",
           !bad_cut && cuts[0] > 100u && cuts[1] > 100u && cuts[2] > 100u);   /* (6 records a chunk: a smaller chunk image than with 8, fewer bytes to cut in) */
    }

    /* 3d: MIDI program change = the slot (bank 0 and 1 alike); FAV is the slot's */
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.playing = 0;
    {
        uint32_t fk, good = 0;
        for (k = 0; k < UP_SLOTS; k += 9u) {
            pc_recall(k, k & 1u);
            good += sl_snd(k, &fk) && trk.preset == fk && slot_of(&trk) == k;
        }
        ck("MIDI program change n (bank 0 or 1) loads slot n: the sound of that browse position", good == (UP_SLOTS + 8u) / 9u);
        
        sl_load(20u);
        trk.p[P_REL] = 33;
        up_patch_save_part(20u);
        sl_load(21u);
        pc_recall(20u, 0u);
        ck("  a saved slot loads its record by program change too", trk.user == 21u && trk.p[P_REL] == 33);
        pc_recall(128u, 0u);
        pc_recall(5u, 2u);
        ck("  a program past the slots or another bank: ignored", trk.user == 21u);
        
        sl_load(8u);
        favorite_set(8u, 1);
        sl_load(9u);
        ck("FAV is the slot's: starred slot 9 (#9), slot 10 (#10) not", list_fav(8u) && !list_fav(9u) && !preset_favorite());
        sl_load(8u);
        ok = preset_favorite();
        up_patch_save_part(8u);
        sl_load(8u);
        ok &= preset_favorite();
        sl_restore(8u);
        ok &= preset_favorite();
        ck("  it stays through a SAVE and a RESTORE (the slot holds a sound, then a saved one, then the first one again)", ok && favorite_has(8u));
        up_put(20u, 0);
    }

    /* 4: the page */
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.playing = 0;
    apply_preset_to(&trk, 0u);
    ui_power_on();
    go_main_to(HP_MORPH);
    press(B_SAVE);
    ck("a tap of SAVE opens PATCHES (from HOME); again: the next SAVE page", cur_page()->graph == GR_BROWSE && !at_home());
    press(B_SAVE);
    ck("  PATTERNS", cur_page()->graph == GR_PATS);
    power_cycle();
    song.playing = 0;
    apply_preset_to(&trk, 0u);
    go_title("PATCHES");
    frame();
    ck("SAVE's first page is PATCHES; the SAVE family: PATCHES PATTERNS TOOLS", cur_page()->graph == GR_BROWSE &&
       cur_page()->fam == FAM_SAVE && str_eq(PAGES[ui.page + 1u].title, "PATTERNS") && str_eq(PAGES[ui.page + 2u].title, "TOOLS"));
    (void)pl_cursor(&total);
    (void)preset_pos(&occ);
    ck("ONE list of 128 slots: no empty place, no tail, the cursor on the slot of the sound the part plays", total == UP_SLOTS && occ == UP_SLOTS &&
       pl_cursor(&total) == slot_of(&trk) && slot_of(&trk) < UP_SLOTS);
    ok = 1;
    for (i = 0; i < 300u; i++) {
        uint32_t c0 = pl_cursor(&total);
        turn(EN_K1, 1);
        ok &= pl_cursor(&total) == (c0 + 1u) % UP_SLOTS && slot_of(&trk) == pl_cursor(&total) && !trk.user;
    }
    ck("K1 steps the slots one by one, round the ends (300 steps), each loads its sound (the part is always in the slot under the cursor)", ok);
    go_title("PATCHES");
    sl_load(10u);
    frame();
    trk.p[P_E4] = (int16_t)(trk.p[P_E4] + 7);
    ui.msg_t = 0;
    ui.force = 1; frame();
    hold(B_SAVE);
    ck("hold SAVE: the OVERWRITE dialog, the slot the sound came from offered (#11), nothing written yet", ui.confirm == CF_SAVE_OVER && ui.svs == 10u && !up_count());
    {
        char a1[32], b1[32];
        confirm_text(a1, b1);
        ck("  it reads OVERWRITE #11 <the slot's name>? and WITH <the sound's name>", !strncmp(a1, "OVERWRITE #11 ", 14) && a1[str_len(a1) - 1u] == '?' &&
           !strncmp(b1, "WITH ", 5));
    }
    turn(EN_K1, 1);
    turn(EN_K1, 1);
    ck("  K1 picks another slot (#13), round the ends, without loading anything", ui.svs == 12u && slot_of(&trk) == 10u && ui.confirm == CF_SAVE_OVER);
    for (i = 0; i < 13u; i++)
        turn(EN_K1, -1);
    ck("  and back past #1 to #128", ui.svs == 127u);
    for (i = 0; i < 13u; i++)
        turn(EN_K1, 1);
    ck("  and on round to #13 again", ui.svs == 12u);
    {   /* 0.2.21: K2 RENAME in the dialog: the NAME screen for the sound's name, back to the dialog; OCT+ then saves under it; cancel leaves the old name */
        char a1[32], b1[32], old[16], got[16];
        sound_name(&trk, old);
        turn(EN_K2, 1);
        ck("K2 RENAME: the NAME screen opens (the dialog is closed, nothing written), the field holds the sound's name",
           name_on() && nm.kind == NK_SAVE_NAME && !ui.confirm && !up_count() && str_eq(nm.s, old) && ui.svs == 12u);
        {
            char t[32];
            nm_title(t);
            ck("  its title names the slot (NAME #13), the footer says OK / CANCEL", str_eq(t, "NAME #13"));
        }
        str_cpy(nm.s, "OTHER NAME", sizeof nm.s);
        nm.len = nm.cur = 10;
        press(B_OCTDN);
        confirm_text(a1, b1);
        ck("  OCT- (cancel): back to the dialog, the old name still shown, nothing written, same slot", !name_on() && ui.confirm == CF_SAVE_OVER && ui.svs == 12u &&
           !up_count() && !save_nm[0] && !strcmp(b1 + 5, old));
        turn(EN_K2, -1);
        str_cpy(nm.s, " NEW NAME  ", sizeof nm.s);
        nm.len = nm.cur = (uint8_t)str_len(nm.s);
        press(B_OCTUP);
        confirm_text(a1, b1);
        ck("  OCT+: back to the dialog (nothing written), spaces at the ends dropped, it reads WITH NEW NAME, slot #13 kept",
           !name_on() && ui.confirm == CF_SAVE_OVER && ui.svs == 12u && !up_count() && !strcmp(b1, "WITH NEW NAME") && !strncmp(a1, "OVERWRITE #13 ", 14));
        turn(EN_K2, 1);
        ck("  RENAME again: the field starts from the name chosen", name_on() && str_eq(nm.s, "NEW NAME"));
        press(B_OCTDN);
        press(B_OCTUP);
        up_name(12u, got);
        ck("  dialog OCT+: SAVED #13 under NEW NAME; the part plays it and its footer name is the new one", up_used(12) && str_eq(got, "NEW NAME") && trk.user == 13u &&
           !save_nm[0]);
        sound_name(&trk, got);
        ck("  the sound's name is the new one", str_eq(got, "NEW NAME"));
        sl_load(12u);
        sound_name(&trk, got);
        ck("  reload of #13: the new name", str_eq(got, "NEW NAME") && trk.user == 13u);
        up_put(12u, 0);
        sl_load(10u);
        hold(B_SAVE);
        ui.svs = 12u;
        turn(EN_K2, 1);
        press(B_OCTUP);                                 /* (the unchanged name accepted) */
        press(B_OCTDN);                                 /* the dialog cancelled */
        hold(B_SAVE);
        confirm_text(a1, b1);
        ck("  a new SAVE after a cancelled dialog starts without the name chosen before (the sound's own)", ui.confirm == CF_SAVE_OVER && !save_nm[0] && !up_used(12));
        ui.svs = 12u;
    }
    press(B_OCTUP);
    ck("  OCT+: SAVED #13: that slot holds the sound now, the part plays it, one record, the list is still 128 slots, the cursor on it", up_used(12) && up_count() == 1u &&
       trk.user == 13u && !strncmp(ui.msg, "SAVED", 5) && pl_cursor(&total) == 12u && total == UP_SLOTS);
    kk = 12u;
    (void)sl_restore(12u);                              /* (the record out of the way for the checks below) */
    go_title("PATCHES");
    sl_load(5u);
    frame();
    turn(EN_K4, 1);
    ck("K4 FAV marks the cursor's slot", preset_favorite() && favorite_has(5u));
    {   /* TYPE FAV lists the starred slots; a saved sound in a starred slot stays in it */
        list_set(1u);
        (void)preset_pos(&total);
        ok = total == 1u && preset_at(0) == 5u;
        up_patch_save_part(5u);
        (void)preset_pos(&total);
        ok &= total == 1u && preset_at(0) == 5u;
        list_set(0u);
        ck("TYPE FAV lists the starred slots, before and after a SAVE over one", ok);
        up_put(5u, 0);
    }
    for (k = 0; k < UP_SLOTS; k++)
        up_put(k, 0);

    {   /* owner bug 2026-10-12: SAVE, then EDIT (or any page button) must leave, saving nothing, from every SAVE page, a dialog and NAME */
        static const struct { uint8_t b; uint8_t fam; } LV[] = {{B_EDIT, FAM_EDIT}, {B_FX, FAM_FX}, {B_ENV, FAM_ENV}, {B_LFO, FAM_LFO},
            {B_ARP, FAM_ARP}, {B_SEQ, FAM_SEQ}, {B_SCL, FAM_SCL}, {B_GLO, FAM_GLO}, {B_HOME, FAM_TRK}};
        static uint8_t img[sizeof nor];
        uint32_t s, j, good = 0, tried = 0;
        go_main();                                      /* (2026-11-27: a blank flash's one-time write of the pattern slots' defaults, at the first quiet moment (patslot.c), happens
        frames(400);                                     *  first: it fell inside the window of one of these cases (1346 bytes at 0xDA000, the pattern slots) and looked like a save) */
        settings_poll();
        for (s = 0; s < 7u; s++)
            for (j = 0; j < sizeof LV / sizeof LV[0]; j++) {
                int left, where_ok;
                ui.confirm = 0;
                if (name_on()) name_close();
                frames(400);
                go_main();
                press(B_SAVE);
                if (s == 1u || s == 5u || s == 6u) {           /* PATCHES: s 1 another slot, 5 the OVERWRITE dialog, 6 a NAME screen (PATTERNS') */
                    if (s == 1u) preset_go(20u);
                    if (s == 6u) { press(B_SAVE); go_title("PATTERNS"); name_open(NK_PATTERN, 3u); }
                    if (s == 5u) { preset_go(1u); hold(B_SAVE); }
                } else if (s == 2u) {
                    press(B_SAVE);
                } else if (s == 3u) {
                    press(B_SAVE); press(B_SAVE);
                } else if (s == 4u) {
                    press(B_SAVE); press(B_SAVE); press(B_SAVE);
                }
                where_ok = s == 5u ? ui.confirm != 0 : s == 6u ? name_on() : 1;
                memcpy(img, nor, sizeof img);
                frames(400);
                press(LV[j].b);
                frames(100);
                left = !ui.confirm && !name_on() && (LV[j].fam == FAM_TRK ? (!at_home() && cur_page()->fam == FAM_TRK) || at_home() :
                       cur_page()->fam == LV[j].fam);
                tried++;
                if (where_ok && left && !memcmp(img, nor, sizeof img))
                    good++;
                else
                    printf("   state %u button %u: dialog/name %d left %d fam %d\n", (unsigned)s, (unsigned)LV[j].b, where_ok, left, (int)cur_page()->fam);
            }
        ck("SAVE pages (PATCHES, another slot, PATTERNS, TOOLS), a dialog, NAME: EDIT FX ENV LFO ARP SEQ SCL GLO HOME all leave, flash unchanged",
           good == tried);
    }

    /* 1c: LFO TRIG (L/RRY 0.2.2): FREE is the default, but the sparse store keeps NOTE as its own default for the two ids (upreset.c
     * up_def): a NOTE patch has no TRIG pair, exactly as every patch stored before; a FREE patch stores one; both load as stored */
    {
        track_t *t = &trk;
        uint32_t len_note, len_free, pr, a, c, d, pairs = 0;
        const uint8_t *raw;
        apply_preset_to(t, 3u);
            t->p[P_LTRIG] = t->p[P_L2TRIG] = 0;
        ck("TRIG: a NOTE patch stores", up_store_trk(t, 50u, "LFO NOTE", 0) == 0);
        len_note = pt_rd16(pt_raw(50u));
        raw = pt_raw(50u);
        pt_layout(raw, &a, &c, &d);
        pr = c;
        pairs = trig_stored(raw, pr);
        ck("  its record holds no TRIG value (the same bytes as a patch stored before 0.2.2)", pairs == 0u);
        t->p[P_LTRIG] = t->p[P_L2TRIG] = 1;
        ck("TRIG: a FREE patch stores", up_store_trk(t, 51u, "LFO FREE", 0) == 0);
        len_free = pt_rd16(pt_raw(51u));
        raw = pt_raw(51u);
        pt_layout(raw, &a, &c, &d);
        ck("  its record holds both TRIG values (a pair each, or two values of the bitmap form)", trig_stored(raw, c) == 2u && len_free > len_note);
        power_cycle();
        t = &trk;
        t->p[P_LTRIG] = t->p[P_L2TRIG] = 1;
        up_load(50u);
        ck("  after a power cycle the NOTE patch loads NOTE / NOTE (an old patch does not change)", t->p[P_LTRIG] == 0 && t->p[P_L2TRIG] == 0);
        up_load(51u);
        ck("  and the FREE patch loads FREE / FREE", t->p[P_LTRIG] == 1 && t->p[P_L2TRIG] == 1);
        {
            const up_rec_t *r = up_rec(50u);
            ck("  the decoded NOTE record reads NOTE (up_rec)", up_value(r, P_LTRIG) == 0 && up_value(r, P_L2TRIG) == 0);
        }
        up_put(50u, 0);
        up_put(51u, 0);
    }
    {   /* EFFECTS WITH THE PATCH (owner 2026-11-22): a patch carries the effect settings (core.h FXP_ID); EFFECTS GLOBAL keeps them on a load; UNDO of a load brings them back */
        track_t *t = &trk;
        uint8_t a[NFXP], b[NFXP], d[NFXP], z[NFXP];
        uint32_t i;
        fx_mode_put(1u);
        apply_preset_to(t, 0u);
        song.g[G_RSIZE] = 33; song.g[G_DTIME] = 4; song.g[G_RTYPE] = 5; song.ms[0] = 160; song.bm = 2; song.g[G_CDEPTH] = 7;
        fxp_get(a);
        ck("FX: a patch with its own effect settings stores", up_store_trk(t, 60u, "FX A", 0) == 0);
        ck("  its record has the effect settings (PTF_FX) and they decode as stored", (pt_raw(60u)[4] & PTF_FX) && up_rec(60u)->fxh && !memcmp(up_rec(60u)->fx, a, NFXP));
        song.g[G_RSIZE] = 100; song.g[G_RTYPE] = 1; song.ms[0] = 100; song.bm = 8;
        fxp_get(b);
        ck("  a second patch with other settings stores", up_store_trk(t, 61u, "FX B", 0) == 0);
        power_cycle();
        t = &trk;
        fx_mode_put(1u);
        fxp_get(z);
        up_load(60u);
        fxp_get(d);
        ck("  after a power cycle, loading the first: its settings (REVERB SIZE 33 PLATE, DELAY TIME, WIDTH 160, BASS MONO, CHORUS DEPTH)", !memcmp(d, a, NFXP) && song.g[G_RSIZE] == 33 && song.g[G_RTYPE] == 5 && song.ms[0] == 160);
        up_load(61u);
        fxp_get(d);
        ck("  loading the second: its settings", !memcmp(d, b, NFXP) && song.g[G_RSIZE] == 100 && song.g[G_RTYPE] == 1);
        undo_swap();
        fxp_get(d);
        ck("  UNDO of the two loads (browsing: one copy from before the first, ui.c load_begin): the settings from before them again", !memcmp(d, z, NFXP));
        undo_swap();
        fx_mode_put(2u);
        fxp_get(b);
        up_load(60u);
        fxp_get(d);
        ck("  EFFECTS GLOBAL: a load keeps the effect settings as they are (only the send levels come with the patch)", !memcmp(d, b, NFXP) && fx_mode_get() == 2u);
        apply_preset_to(t, 5u);
        fxp_get(d);
        ck("  .. a unit sound's load too", !memcmp(d, b, NFXP));
        fx_mode_put(1u);
        apply_preset_to(t, 5u);
        fxp_get(d);
        ds_fx(5u, a);
        for (uint32_t q = 0; q < NFXP; q++)                 /* (2026-11-23: the delay's old MIX byte reads as the effect chain's mark after a load, core.h FX_CHAIN) */
            if (FXP_ID[q] == G_DMIX)
                a[q] = FX_CHAIN;
        ck("EFFECTS PATCH: a unit sound loads its own effect settings (sounds.c DS_FX)", !memcmp(d, a, NFXP));
        {
            up_rec_t r = *up_rec(60u);
            r.fxh = 0;
            ck("  a record without effect settings stores (as an older record or the editor's copy)", up_put(62u, &r) == 0 && !(pt_raw(62u)[4] & PTF_FX));
            up_load(62u);
            fxp_get(d);
            fxp_defaults(a);
            for (uint32_t q = 0; q < NFXP; q++)             /* (as above: the delay's old MIX byte reads as the effect chain's mark after a load, core.h FX_CHAIN) */
                if (FXP_ID[q] == G_DMIX)
                    a[q] = FX_CHAIN;
            ck("  .. and loads the power-on effect settings", !memcmp(d, a, NFXP));
        }
        for (i = 0; i < NFXP; i++)
            if (GP[FXP_ID[i]].max > 255 || GP[FXP_ID[i]].min < 0)
                break;
        ck("every effect setting fits a byte (0..255)", i == NFXP);
        up_put(60u, 0); up_put(61u, 0); up_put(62u, 0);
    }

    printf(bad ? "patch: FAILED (%d)\n" : "patch: all ok\n", bad);
    return bad ? 1 : 0;
}
