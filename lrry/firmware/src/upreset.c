/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define UP_PMAX 72u
#define UP_USED 0xA5u
#define UP_VER 6u
typedef struct {
    uint8_t used, ver, rsv, np;
    char name[12];
    uint8_t packed[UP_PMAX * 2u];
    uint8_t note[16], flags[16];
    uint8_t xz[NX];
    xb_endb_t endb;
    uint8_t fxh;
    uint8_t fx[NFXP];
} up_rec_t;
_Static_assert(sizeof(up_rec_t) == 192u + NX + sizeof(xb_endb_t) + 1u + NFXP, "user preset record layout");
_Static_assert(P_COUNT <= UP_PMAX * 2u && P_COUNT < 128, "user preset record: P_COUNT");
#define UP_CAT_AT (UP_PMAX * 2u - 1u)
#include "category.c"
static uint32_t up_cat_of(const up_rec_t *r)
{
    uint32_t c = r->np <= UP_CAT_AT ? r->packed[UP_CAT_AT] : 0u;
    return c && c < CAT_N ? c : CAT_OTHER;
}
static void up_set_cat(up_rec_t *r, uint32_t c)
{
    if (c && c < CAT_N)
        r->packed[UP_CAT_AT] = (uint8_t)c;
}

static int up_valid(const up_rec_t *r)
{
    if (!(r->used == UP_USED && r->ver == UP_VER && r->endb.n <= XB_BV_MAX &&
          r->np >= 8u && r->np <= UP_PMAX * 2u && r->name[0])) return 0;
    for (uint32_t i = 0; i < r->np; i++) if (r->packed[i] > 191u) return 0;
    return 1;
}

static int16_t up_value(const up_rec_t *r, uint32_t k) { return (int16_t)r->packed[k] - 64; }
static int16_t up_xval(const up_rec_t *r, uint32_t k) { return (int16_t)(r->xz[k] ^ xb_def(k)) - 64; }
static void up_set_xval(up_rec_t *r, uint32_t k, int16_t v) { r->xz[k] = (uint8_t)(((v < -64 ? -64 : v > 127 ? 127 : v) + 64) ^ xb_def(k)); }
static void up_set_value(up_rec_t *r, uint32_t k, int16_t v) { r->packed[k] = (uint8_t)(v + 64); }
static void up_pat_norm(uint8_t *note, uint8_t *flags);

static int32_t up_def(uint32_t id)
{
    if (id == P_LEVEL)
        return 104;
    return id == P_LTRIG || id == P_L2TRIG || id == P_MF_CUTOFF || id == P_MF_SLOPE || id == P_KTRK ? 0 : param_desc_of(id)->def;
}

static int up_name_ok(const uint8_t *s, uint32_t n)
{
    uint32_t i;
    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 32u || s[i] > 126u)
            return 0;
    return 1;
}

static void up_pat_norm(uint8_t *note, uint8_t *flags)
{
    *note &= 127u;
    if (*flags & 4u) {
        *note = 0;
        *flags = 4;
    } else {
        *flags = *note ? (uint8_t)(*flags & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0u;
    }
}

static void up_pat_from(up_rec_t *r, const step_t *st)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        r->note[i] = st[i].time == ST_NOTE && st[i].n ? st[i].note[0] : 0u;
        r->flags[i] = st[i].time == ST_TIE ? 4u : (uint8_t)(st[i].flags & ~SF_NUDGE);
        up_pat_norm(&r->note[i], &r->flags[i]);
    }
}

static int up_pat_empty(const up_rec_t *r)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (r->note[i])
            return 0;
    return 1;
}

static int up_parse(const uint8_t *a, uint32_t na, up_rec_t *r, uint32_t *slot)
{
    uint32_t i, n, k, end;
    if (na < 3u)
        return 1;
    *slot = a[0];
    for (n = 0; 2u + n < na && a[2 + n]; n++)
        ;
    k = 3u + n;
    end = k + 2u * P_COUNT + 32u;
    if (a[0] >= UP_SLOTS || 2u + n >= na || !up_name_ok(a + 2, n) ||
        (na != end && ((na != end + 17u && na != end + 18u) || a[end] != 0u)) || (na == end + 18u && a[end + 17u] >= CAT_N))
        return 1;
    up_rec_t staged, *target = r;
    r = &staged;
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->np = P_COUNT;
    for (i = 0; i < n; i++)
        r->name[i] = (char)a[2 + i];
    for (i = 0; i < P_COUNT; i++, k += 2u)
        {
            int32_t value = (int32_t)((a[k] & 127u) | (a[k + 1] & 127u) << 7) - 8192;
            if (value < -64 || value > 127) return 1;
            up_set_value(r, i, (int16_t)value);
        }
    for (i = 0; i < 16u; i++, k += 2u) {
        r->note[i] = a[k];
        r->flags[i] = a[k + 1];
        up_pat_norm(&r->note[i], &r->flags[i]);
    }
    if (na == end + 18u)
        up_set_cat(r, a[end + 17u]);
    *target = *r;
    return 0;
}

#ifndef UP_HOST
static void up_values(const up_rec_t *r, int16_t *v)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)param_fit(param_desc_of(i), up_value(r, i));
}

#define PT_NCH 22u
#define PT_CAP 3584u
#define PT_HDR 4u
#define PT_MAGIC 0x5450u
#define PT_FIX 20u
#define PT_VER 3u
#define PT_NONE 0xFFFFu
#define PT_NOCH 0xFFu
#define PT_FULL 4
#define PT_BMB 16u
#define PTF_PAT 1u
#define PTF_TR 2u
#define PTF_OLDB 8u
#define PTF_XB 16u
#define PTF_AK 32u
#define PTF_BM 64u
#define PTF_CB 128u
#define PTF_FX 4u
#define PTF_ALL 255u
#define AK_MAX 190u
#define AK_NS 16u
#define PS_STEP_N 9u
#define AK_WORST (2u + 1u + 2u + 16u + 2u + PS_STEP_N * AK_NS + 1u)
#define PT_W_SEQ (PT_FIX + XB_BLOCK_MAX + NFXP + PT_BMB + (P_COUNT - 17u) + AK_WORST)
#define PT_W_PLAIN (PT_FIX + XB_BLOCK_MAX + NFXP + PT_BMB + (P_COUNT - 1u) + 32u)
#define PT_WORST (PT_W_SEQ > PT_W_PLAIN ? PT_W_SEQ : PT_W_PLAIN)
#define PT_K ((PT_CAP - PT_HDR) / PT_WORST)
#define PT_MAX (PT_NCH * PT_K)
#if LRRY_FLASH
_Static_assert(PT_CAP + ST_PAYLOAD_OFF == ST_PAYLOAD_END && PT_CAP <= ST_PAYLOAD_MAX, "a patch chunk is one storage object whose payload ends at 0xF00");
#endif
_Static_assert(PT_K == 6u && PT_WORST * PT_K + PT_HDR <= PT_CAP && PT_MAX >= UP_SLOTS && AK_WORST <= AK_MAX, "the store's limit: 6 records of the worst size fit a chunk, and PT_MAX is at least the slot count (all 128 always fit)");
_Static_assert(PT_NCH == 22u, "pt_obj, the erase list (erase_data.c), the backup (editor_backup.c)");
_Static_assert(PT_FIX + XB_BLOCK_MAX + NFXP + 2u * P_COUNT + 32u + AK_MAX <= 768u, "pt_enc holds a record");
_Static_assert(P_COUNT <= PT_BMB * 8u, "PTF_BM's bitmap holds every parameter id");
typedef struct {
    uint16_t off, len;
    uint8_t ch, rev;
    uint8_t cat;
    char name[12];
} pt_ent_t;
static pt_ent_t pt_dir[UP_SLOTS] __attribute__((section(".pool")));
static uint16_t pt_len[PT_NCH] __attribute__((section(".pool")));
static uint8_t pt_n[PT_NCH] __attribute__((section(".pool")));
static int8_t pt_cur[PT_NCH] __attribute__((section(".pool")));
static uint8_t pt_work[PT_CAP] __attribute__((aligned(4), section(".pool")));
#if !LRRY_FLASH
static uint8_t pt_ram[PT_NCH][PT_CAP];
static uint16_t pt_ramlen[PT_NCH];
#endif
static uint8_t pt_enc[768] SCRATCH_BSS;
static const uint8_t *up_ak_in;
static uint32_t pt_rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t pt_layout_x(const uint8_t *p, uint32_t *xbo, uint32_t *pr, uint32_t *pat, uint32_t *ak)
{
    uint32_t f = p[4], o = PT_FIX;
    *xbo = o;
    if (f & PTF_XB) {
        if (o + 1u > pt_rd16(p))
            return o + (1u << 16);
        o += 1u + p[o];
    }
    o += f & PTF_OLDB ? 7u : 0u;
    o += f & PTF_FX ? NFXP : 0u;
    *pr = o;
    o += f & PTF_BM ? PT_BMB + p[19] : 2u * p[19];
    *pat = o;
    o += f & PTF_PAT ? 32u : 0u;
    *ak = o;
    if (f & PTF_AK) {
        if (o + 2u > pt_rd16(p))
            return o + (1u << 16);
        o += 2u + pt_rd16(p + o);
    }
    return o;
}
static uint32_t pt_layout(const uint8_t *p, uint32_t *xbo, uint32_t *pr, uint32_t *pat)
{
    uint32_t ak;
    return pt_layout_x(p, xbo, pr, pat, &ak);
}
static int pt_rec_ok(const uint8_t *p, uint32_t rl)
{
    uint32_t a, c, d, i, n = 0;
    if (rl < PT_FIX || rl > PT_WORST || pt_rd16(p) != rl || p[2] >= UP_SLOTS || (p[4] & ~PTF_ALL) || !(p[4] & PTF_CB) || !p[7])
        return 0;
    if (pt_layout(p, &a, &c, &d) != rl)
        return 0;
    if ((p[4] & PTF_XB) && xb_block_ok(p + a, rl - a) != 1u + p[a])
        return 0;
    if (p[4] & PTF_BM) {
        for (i = 0; i < PT_BMB * 8u; i++)
            if (p[c + i / 8u] >> (i % 8u) & 1u) {
                if (i >= P_COUNT)
                    return 0;
                n++;
            }
        return n == p[19];
    }
    return 1;
}
#if LRRY_FLASH
static uint32_t pt_obj(uint32_t c) { return c < 6u ? OBJ_PATCH0 + c : OBJ_PATCHX0 + (c - 6u); }
#else
static uint32_t pt_obj(uint32_t c) { return c; }
#endif
static int pt_ld(uint32_t c, uint8_t *dst)
{
#if LRRY_FLASH
    st_hdr_t h;
    int cur;
    pt_cur[c] = -1;
    if (!flash_ok || (cur = st_current(pt_obj(c), &h)) < 0 || h.len > PT_CAP)
        return -1;
    pt_cur[c] = (int8_t)cur;
    memcpy(dst, st_buf, h.len);
    return (int)h.len;
#else
    if (!pt_ramlen[c])
        return -1;
    memcpy(dst, pt_ram[c], pt_ramlen[c]);
    return (int)pt_ramlen[c];
#endif
}
static int pt_rd(uint32_t c, uint32_t off, uint32_t n, uint8_t *dst)
{
#if LRRY_FLASH
    if (!flash_ok || pt_cur[c] < 0 || off + n > PT_CAP)
        return -1;
    return st_read(st_sector(pt_obj(c), (uint32_t)pt_cur[c]) + ST_PAYLOAD_OFF + off, dst, n);
#else
    if (off + n > pt_ramlen[c])
        return -1;
    memcpy(dst, pt_ram[c] + off, n);
    return 0;
#endif
}
static int pt_sv(uint32_t c, const uint8_t *img, uint32_t len)
{
#if LRRY_FLASH
    int to = pt_cur[c] == 0 ? 1 : 0;
    if (!flash_ok || len > PT_CAP || st_save_to(pt_obj(c), img, len, to))
        return 2;
    pt_cur[c] = (int8_t)to;
    return 0;
#else
    memcpy(pt_ram[c], img, len);
    pt_ramlen[c] = (uint16_t)len;
    return 3;
#endif
}

static uint32_t pt_rgen __attribute__((section(".pool")));
static void pt_dir_chunk_out(uint32_t c)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (pt_dir[k].ch == c)
            pt_dir[k].ch = PT_NOCH;
}
static void pt_tally(void)
{
    uint32_t k, c;
    for (c = 0; c < PT_NCH; c++)
        pt_len[c] = pt_n[c] = 0;
    for (k = 0; k < UP_SLOTS; k++)
        if (pt_dir[k].ch != PT_NOCH) {
            pt_n[pt_dir[k].ch]++;
            pt_len[pt_dir[k].ch] = (uint16_t)(pt_len[pt_dir[k].ch] + pt_dir[k].len);
        }
    for (c = 0; c < PT_NCH; c++)
        if (pt_n[c])
            pt_len[c] = (uint16_t)(pt_len[c] + PT_HDR);
    pt_rgen++;
}
static void pt_scan_img(uint32_t c, const uint8_t *img, uint32_t len)
{
    uint32_t off;
    if (len < PT_HDR || pt_rd16(img) != PT_MAGIC || img[2] != PT_VER)
        return;
    for (off = PT_HDR; off + PT_FIX <= len;) {
        const uint8_t *p = img + off;
        uint32_t rl = pt_rd16(p);
        pt_ent_t *e;
        if (rl < PT_FIX || off + rl > len)
            break;
        if (pt_rec_ok(p, rl)) {
            e = &pt_dir[p[2]];
            if (e->ch == PT_NOCH || (uint8_t)(p[3] - e->rev) - 1u < 127u) {
                e->off = (uint16_t)off;
                e->len = (uint16_t)rl;
                e->ch = (uint8_t)c;
                e->rev = p[3];
                e->cat = p[6];
                memcpy(e->name, p + 7, 12);
            }
        }
        off += rl;
    }
}
static void pt_scan_all(void)
{
    uint32_t c, k;
    for (k = 0; k < UP_SLOTS; k++)
        pt_dir[k].ch = PT_NOCH;
    for (c = 0; c < PT_NCH; c++) {
        int n = pt_ld(c, pt_work);
        if (n > 0)
            pt_scan_img(c, pt_work, (uint32_t)n);
    }
    pt_tally();
}
static int up_used(uint32_t k) { return k < UP_SLOTS && pt_dir[k].ch != PT_NOCH; }
static uint8_t pt_rbuf[4][(PT_WORST + 3u) & ~3u] __attribute__((aligned(4), section(".bss.scr")));
static uint8_t pt_rslot[4] SCRATCH_BSS;
static uint32_t pt_rver[4] SCRATCH_BSS, pt_rn SCRATCH_BSS;
static const uint8_t *pt_raw(uint32_t k)
{
    const pt_ent_t *e;
    uint32_t i;
    if (!up_used(k))
        return 0;
    for (i = 0; i < 4u; i++)
        if (pt_rslot[i] == k && pt_rver[i] == pt_rgen)
            return pt_rbuf[i];
    e = &pt_dir[k];
    i = pt_rn++ & 3u;
    pt_rver[i] = 0;
    if (pt_rd(e->ch, e->off, e->len, pt_rbuf[i]) || pt_rd16(pt_rbuf[i]) != e->len || pt_rbuf[i][2] != k)
        return 0;
    pt_rslot[i] = (uint8_t)k;
    pt_rver[i] = pt_rgen;
    return pt_rbuf[i];
}

#define AK_ARP 1u
#define AK_KEYS 2u
#define AK_SEQ 4u
#define AK_BM 8u
#define AK_DIR 16u
static void ps_pack_step(const step_t *s, uint8_t *b);
static int ps_unpack_step(const uint8_t *b, step_t *s);
#define AK_NOSCALE P_COUNT
static const uint8_t AK_KEYID[3] = {AK_NOSCALE, P_CHRD, P_VOIC};
static const uint8_t AK_SEQID[5] = {P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_SQNT};
static uint32_t ak_id(uint32_t o)
{
    return o < 8u ? P_AMODE + o : o < 11u ? AK_KEYID[o - 8u] : AK_SEQID[o - 11u];
}
static uint32_t ak_grp(uint32_t id)
{
    uint32_t i;
    if (id >= P_AMODE && id <= P_AORDER)
        return AK_ARP;
    for (i = 0; i < 3u; i++)
        if (id == AK_KEYID[i])
            return AK_KEYS;
    for (i = 0; i < 5u; i++)
        if (id == AK_SEQID[i])
            return AK_SEQ;
    if (id == P_SDIR)
        return AK_SEQ;
    return 0;
}
typedef struct {
    uint8_t g;
    int16_t arp[8], key[3], seq[5];
    int16_t dir;
    step_t st[AK_NS];
} ak_t;
static int16_t *ak_slot(ak_t *a, uint32_t id)
{
    uint32_t i;
    if (id >= P_AMODE && id <= P_AORDER)
        return &a->arp[id - P_AMODE];
    for (i = 0; i < 3u; i++)
        if (id == AK_KEYID[i])
            return &a->key[i];
    for (i = 0; i < 5u; i++)
        if (id == AK_SEQID[i])
            return &a->seq[i];
    return 0;
}
static int ak_step_empty(const step_t *s)
{
    uint8_t a[PS_STEP_N], b[PS_STEP_N];
    step_t z;
    memset(&z, 0, sizeof z);
    step_clear(&z);
    ps_pack_step(s, a);
    ps_pack_step(&z, b);
    return !memcmp(a, b, sizeof a);
}
static int ak_dec(const uint8_t *c, uint32_t n, ak_t *a)
{
    uint32_t np, at = 2u, i, map;
    int16_t *d;
    if (n < 2u || (c[0] & ~31u) || !(c[0] & 7u) || ((c[0] & AK_DIR) && !(c[0] & AK_SEQ)))
        return 0;
    if (c[0] & AK_BM) {
        uint32_t bm = (uint32_t)c[1] | (uint32_t)c[2] << 8;
        if (n < 3u)
            return 0;
        for (np = 0, i = 0; i < 16u; i++)
            np += bm >> i & 1u;
        if (3u + np > n)
            return 0;
        memset(a, 0, sizeof *a);
        a->g = c[0] & 7u;
        for (i = 0; i < 8u; i++)
            a->arp[i] = param_desc_of(P_AMODE + i)->def;
        for (i = 0; i < 3u; i++)
            a->key[i] = param_desc_of(AK_KEYID[i])->def;
        for (i = 0; i < 5u; i++)
            a->seq[i] = param_desc_of(AK_SEQID[i])->def;
        for (at = 3u, i = 0; i < 16u; i++)
            if (bm >> i & 1u) {
                uint32_t id = ak_id(i);
                if (!(ak_grp(id) & a->g) || c[at] > 191u)
                    return 0;
                *ak_slot(a, id) = (int16_t)param_fit(param_desc_of(id), (int16_t)c[at] - 64);
                at++;
            }
        np = 0;
        goto seq;
    }
    np = c[1];
    if (at + 2u * np > n)
        return 0;
    memset(a, 0, sizeof *a);
    a->g = c[0] & 7u;
    for (i = 0; i < 8u; i++)
        a->arp[i] = param_desc_of(P_AMODE + i)->def;
    for (i = 0; i < 3u; i++)
        a->key[i] = param_desc_of(AK_KEYID[i])->def;
    for (i = 0; i < 5u; i++)
        a->seq[i] = param_desc_of(AK_SEQID[i])->def;
    for (i = 0; i < np; i++, at += 2u) {
        if (c[at] >= P_COUNT || c[at] == P_SDIR || !(ak_grp(c[at]) & a->g) || c[at + 1u] > 191u)
            return 0;
        d = ak_slot(a, c[at]);
        *d = (int16_t)param_fit(param_desc_of(c[at]), (int16_t)c[at + 1u] - 64);
    }
seq:
    if (a->g & AK_SEQ) {
        if (at + 2u > n)
            return 0;
        map = (uint32_t)c[at] | (uint32_t)c[at + 1u] << 8;
        at += 2u;
        for (i = 0; i < AK_NS; i++) {
            if (map >> i & 1u) {
                if (at + PS_STEP_N > n || !ps_unpack_step(c + at, &a->st[i]))
                    return 0;
                at += PS_STEP_N;
            } else
                step_clear(&a->st[i]);
        }
        if (a->seq[0] > 16)
            a->seq[0] = 16;
        if (c[0] & AK_DIR) {
            if (at >= n || c[at] < 1u || c[at] >= SDIR_N)
                return 0;
            a->dir = (int16_t)c[at++];
        }
    }
    return at == n;
}
static uint32_t ak_build(const track_t *t, uint8_t *o)
{
    uint32_t g = AK_ARP | AK_KEYS, i, at = 4u, np = 0, map = 0;
    int32_t v;
    if (motion_base_value(t, P_AMODE) == AM_SEQ)
        g |= AK_SEQ;
    {
        uint8_t oid[16], ov[16];
        uint32_t bm = 0, j;
        for (j = 0; j < 16u; j++) {
            i = ak_id(j);
            if (!(ak_grp(i) & g) || i == AK_NOSCALE)
                continue;
            v = motion_base_value(t, i);
            if (i == P_SLEN && v > 16)
                v = 16;
            if (v != param_desc_of(i)->def) {
                oid[np] = (uint8_t)i;
                ov[np++] = (uint8_t)(v + 64);
                bm |= 1u << j;
            }
        }
        if (np > 2u) {
            g |= AK_BM;
            o[3] = (uint8_t)bm;
            o[4] = (uint8_t)(bm >> 8);
            at = 5u;
            for (j = 0; j < np; j++)
                o[at++] = ov[j];
        } else {
            o[3] = (uint8_t)np;
            for (j = 0; j < np; j++) {
                o[at++] = oid[j];
                o[at++] = ov[j];
            }
        }
        o[2] = (uint8_t)g;
    }
    if (g & AK_SEQ) {
        uint32_t m = at;
        at += 2u;
        for (i = 0; i < AK_NS; i++)
            if (!ak_step_empty(&t->step[i])) {
                map |= 1u << i;
                ps_pack_step(&t->step[i], o + at);
                at += PS_STEP_N;
            }
        o[m] = (uint8_t)map;
        o[m + 1u] = (uint8_t)(map >> 8);
        v = motion_base_value(t, P_SDIR);
        if (v > SDIR_FWD && v < SDIR_N) {
            o[2] |= AK_DIR;
            o[at++] = (uint8_t)v;
        }
    }
    o[0] = (uint8_t)(at - 2u);
    o[1] = (uint8_t)((at - 2u) >> 8);
    return at;
}
static const uint8_t *pt_ak_raw(uint32_t k)
{
    const uint8_t *p = pt_raw(k);
    uint32_t xbo, pr, pat, ak;
    if (!p || !(p[4] & PTF_AK))
        return 0;
    pt_layout_x(p, &xbo, &pr, &pat, &ak);
    return p + ak;
}
static int ak_get(uint32_t k, ak_t *a)
{
    const uint8_t *b = pt_ak_raw(k);
    return b && ak_dec(b + 2, pt_rd16(b), a);
}

static up_rec_t up_ring[4] __attribute__((section(".pool")));
static uint32_t up_ring_n;
static up_rec_t *up_rec(uint32_t k)
{
    up_rec_t *r = &up_ring[up_ring_n++ & 3u];
    const uint8_t *p = pt_raw(k);
    uint32_t xbo, pr, pat, i;
    memset(r, 0, sizeof *r);
    if (!p)
        return r;
    pt_layout(p, &xbo, &pr, &pat);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->np = P_COUNT;
    memcpy(r->name, p + 7, 12);
    for (i = 0; i < P_COUNT; i++)
        up_set_value(r, i, (int16_t)up_def(i));
    if (p[4] & PTF_BM) {
        const uint8_t *bv = p + pr + PT_BMB;
        uint32_t j = 0;
        for (i = 0; i < P_COUNT; i++)
            if (p[pr + i / 8u] >> (i % 8u) & 1u)
                up_set_value(r, i, (int16_t)bv[j++] - 64);
    } else {
        for (i = 0; i < p[19]; i++)
            if (p[pr + 2u * i] < P_COUNT)
                up_set_value(r, p[pr + 2u * i], (int16_t)p[pr + 2u * i + 1u] - 64);
    }
    if (!(p[4] & PTF_TR)) {
        up_set_value(r, P_PATCH_LEVEL, up_value(r, P_LEVEL));
        up_set_value(r, P_LEVEL, (int16_t)up_def(P_LEVEL));
    }
    r->packed[UP_CAT_AT] = p[6];
    if (p[4] & PTF_XB) {
        uint8_t xv[NX];
        xb_defaults(xv);
        xb_block_read(p + xbo, xv, &r->endb);
        for (i = 0; i < NX; i++)
            r->xz[i] = (uint8_t)(xv[i] ^ xb_def(i));
    }
    if (p[4] & PTF_FX) {
        memcpy(r->fx, p + pr - NFXP, NFXP);
        r->fxh = 1;
    }
    if (p[4] & PTF_PAT) {
        memcpy(r->note, p + pat, 16);
        memcpy(r->flags, p + pat + 16u, 16);
    }
    if (p[4] & PTF_AK) {
        ak_t a;
        if (ak_get(k, &a)) {
            for (i = 0; i < 8u; i++)
                if (a.g & AK_ARP)
                    up_set_value(r, P_AMODE + i, a.arp[i]);
            for (i = 1; i < 3u; i++)
                if (a.g & AK_KEYS)
                    up_set_value(r, AK_KEYID[i], a.key[i]);
            if (a.g & AK_SEQ) {
                for (i = 0; i < 5u; i++)
                    up_set_value(r, AK_SEQID[i], a.seq[i]);
                up_set_value(r, P_SDIR, a.dir);
                up_pat_from(r, a.st);
            }
        }
    }
    return r;
}
static uint32_t pt_encode(uint32_t k, uint32_t rev, const up_rec_t *r)
{
    uint8_t *o = pt_enc, n = 0, f = 0, did[P_COUNT], dv[P_COUNT], xv[NX];
    uint32_t i, at, gm, xn;
    for (i = 0; i < NX; i++)
        xv[i] = (uint8_t)(r->xz[i] ^ xb_def(i));
    xn = xb_block_build(xv, &r->endb, o + PT_FIX);
    if (xn)
        f |= PTF_XB;
    if (r->fxh) {
        memcpy(o + PT_FIX + xn, r->fx, NFXP);
        xn += NFXP;
        f |= PTF_FX;
    }
    if (up_ak_in && pt_rd16(up_ak_in) && up_ak_in[2])
        f |= PTF_AK;
    else
        up_ak_in = 0;
    gm = f & PTF_AK ? up_ak_in[2] & 7u : 0u;
    if (!up_pat_empty(r) && !(gm & AK_SEQ))
        f |= PTF_PAT;
    for (i = 0; i < P_COUNT; i++) {
        int32_t v = i < r->np && i != P_LEVEL ? up_value(r, i) : up_def(i);
        if (v != up_def(i) && !(ak_grp(i) & gm) && i != P_SDIR) {
            did[n] = (uint8_t)i;
            dv[n++] = (uint8_t)(v + 64);
        }
    }
    if (n > PT_BMB)
        f |= PTF_BM;
    memset(o, 0, PT_FIX);
    o[2] = (uint8_t)k;
    o[3] = (uint8_t)rev;
    o[4] = f | PTF_CB | PTF_TR;
    o[5] = 0;
    o[6] = r->np <= UP_CAT_AT ? r->packed[UP_CAT_AT] : 0u;
    memcpy(o + 7, r->name, 12);
    at = PT_FIX + xn;
    if (f & PTF_BM) {
        memset(o + at, 0, PT_BMB);
        for (i = 0; i < n; i++)
            o[at + did[i] / 8u] |= (uint8_t)(1u << (did[i] % 8u));
        at += PT_BMB;
        for (i = 0; i < n; i++)
            o[at++] = dv[i];
    } else {
        for (i = 0; i < n; i++) {
            o[at++] = did[i];
            o[at++] = dv[i];
        }
    }
    o[19] = n;
    if (f & PTF_PAT) {
        memcpy(o + at, r->note, 16);
        memcpy(o + at + 16u, r->flags, 16);
        at += 32u;
    }
    if (f & PTF_AK) {
        uint32_t n2 = 2u + pt_rd16(up_ak_in);
        memcpy(o + at, up_ak_in, n2);
        at += n2;
    }
    o[0] = (uint8_t)at;
    o[1] = (uint8_t)(at >> 8);
    return at;
}

static int pt_idle(void)
{
#if LRRY_FLASH
    return flash_ok ? 0 : 3;
#else
    return 3;
#endif
}
static int pt_room(uint32_t c, uint32_t n) { return (pt_len[c] ? pt_len[c] : PT_HDR) + n <= PT_CAP; }
static uint32_t pt_cnt(uint32_t c) { return pt_n[c]; }
static int pt_takes(uint32_t d, uint32_t n) { return pt_cnt(d) < PT_K && pt_room(d, n); }
static int pt_build(uint32_t c, uint32_t skip, uint32_t n)
{
    uint32_t off, w = PT_HDR;
    int len = pt_n[c] ? pt_ld(c, pt_work) : 0;
    if (len < 0 || (len > 0 && len < (int)PT_HDR))
        return -1;
    for (off = PT_HDR; (int)(off + PT_FIX) <= len;) {
        const uint8_t *p = pt_work + off;
        uint32_t rl = pt_rd16(p), i;
        if (rl < PT_FIX || off + rl > (uint32_t)len)
            break;
        if (p[2] < UP_SLOTS && p[2] != skip && pt_dir[p[2]].ch == c && pt_dir[p[2]].off == off) {
            for (i = 0; i < rl; i++)
                pt_work[w + i] = pt_work[off + i];
            w += rl;
        }
        off += rl;
    }
    pt_work[0] = (uint8_t)PT_MAGIC;
    pt_work[1] = (uint8_t)(PT_MAGIC >> 8);
    pt_work[2] = PT_VER;
    pt_work[3] = 0;
    if (w + n > PT_CAP)
        return -1;
    memcpy(pt_work + w, pt_enc, n);
    return (int)(w + n);
}
static int pt_write(uint32_t c, uint32_t skip, uint32_t n)
{
    int w = pt_build(c, skip, n), rc;
    if (w < 0)
        return 2;
    if ((rc = pt_sv(c, pt_work, (uint32_t)w)) == 2) {
        pt_scan_all();
        return 2;
    }
    pt_dir_chunk_out(c);
    pt_scan_img(c, pt_work, (uint32_t)w);
    pt_tally();
    return rc;
}
static uint32_t pt_next_rev(uint32_t k) { return pt_dir[k].ch != PT_NOCH ? (uint32_t)pt_dir[k].rev + 1u : 0u; }
static int pt_put_enc(uint32_t k, uint32_t n)
{
    uint32_t oc = PT_NCH, orl = 0, d;
    int rc;
    if (pt_dir[k].ch != PT_NOCH) {
        oc = pt_dir[k].ch;
        orl = pt_dir[k].len;
    }
    if (oc != PT_NCH && pt_len[oc] - orl + n <= PT_CAP)
        return pt_write(oc, k, n);
    for (d = 0; d < PT_NCH && (d == oc || !pt_takes(d, n)); d++)
        ;
    if (d == PT_NCH)
        return PT_FULL;
    rc = pt_write(d, UP_SLOTS, n);
    if (rc == 2 || oc == PT_NCH)
        return rc;
    pt_write(oc, k, 0);
    return rc;
}
static int pt_put(uint32_t k, const up_rec_t *r)
{
    if (!r) {
        if (pt_dir[k].ch == PT_NOCH)
            return pt_idle();
        return pt_write(pt_dir[k].ch, k, 0);
    }
    return pt_put_enc(k, pt_encode(k, pt_next_rev(k), r));
}
static int up_put_raw(uint32_t k, const uint8_t *rec, uint32_t n)
{
    uint8_t *o = pt_enc;
    uint32_t i, xbo, pr, pat;
    int rc;
    if (k >= UP_SLOTS || n < PT_FIX || n > PT_WORST || n > sizeof pt_enc)
        return 1;
    memcpy(o, rec, n);
    o[2] = (uint8_t)k;
    o[3] = (uint8_t)pt_next_rev(k);
    if (!pt_rec_ok(o, n))
        return 1;
    for (i = 0; i < 12u && o[7u + i]; i++)
        ;
    if (!up_name_ok(o + 7, i))
        return 1;
    for (; i < 12u; i++)
        if (o[7u + i])
            return 1;
    pt_layout(o, &xbo, &pr, &pat);
    if (o[4] & PTF_BM) {
        for (i = 0; i < o[19]; i++)
            if (o[pr + PT_BMB + i] > 191u)
                return 1;
    } else {
        for (i = 0; i < o[19]; i++)
            if (o[pr + 2u * i] >= P_COUNT || o[pr + 2u * i + 1u] > 191u)
                return 1;
    }
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 2;
    }
    rc = pt_put_enc(k, n);
    if (rc == 2 || rc == PT_FULL)
        return rc == PT_FULL ? 2 : rc;
    up_gen++;
    return rc;
}
static uint32_t up_raw_get(uint32_t k, uint8_t *out)
{
    const uint8_t *p = pt_raw(k);
    uint32_t n;
    if (!p)
        return 0;
    n = pt_rd16(p);
    if (n < PT_FIX || n > PT_WORST)
        return 0;
    memcpy(out, p, n);
    out[2] = 0;
    out[3] = 0;
    return n;
}

static int pt_wipe(uint32_t c)
{
    int rc;
    if (!pt_n[c])
        return pt_idle();
    pt_work[0] = (uint8_t)PT_MAGIC;
    pt_work[1] = (uint8_t)(PT_MAGIC >> 8);
    pt_work[2] = PT_VER;
    pt_work[3] = 0;
    if ((rc = pt_sv(c, pt_work, PT_HDR)) == 2) {
        pt_scan_all();
        return 2;
    }
    pt_dir_chunk_out(c);
    pt_tally();
    return rc;
}

static void up_name(uint32_t k, char *b)
{
    uint32_t i;
    for (i = 0; up_used(k) && i < 12u && pt_dir[k].name[i]; i++)
        b[i] = pt_dir[k].name[i] >= 'a' && pt_dir[k].name[i] <= 'z' ? (char)(pt_dir[k].name[i] - 32) : pt_dir[k].name[i];
    b[i] = 0;
}
static uint32_t up_cat(uint32_t k)
{
    uint32_t c = up_used(k) ? pt_dir[k].cat : 0u;
    return c && c < CAT_N ? c : CAT_OTHER;
}

static int up_put(uint32_t k, const up_rec_t *r);
#include "patslot.c"

static void pt_boot(void)
{
    uint32_t c;
    for (c = 0; c < PT_NCH; c++)
        pt_cur[c] = -1;
    for (c = 0; c < 4u; c++)
        pt_rver[c] = pt_rslot[c] = 0;
    pt_rn = 0;
    pt_rgen = 0;
    pt_scan_all();
    up_gen++;
}
static void up_boot(void)
{
    pt_boot();
    ps_boot();
    up_gen++;
}

static void up_ram_reset(void)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        pt_dir[k].ch = PT_NOCH;
#if !LRRY_FLASH
    memset(pt_ramlen, 0, sizeof pt_ramlen);
#endif
    pt_tally();
    up_gen++;
}

static int up_put(uint32_t k, const up_rec_t *r)
{
    int rc;
    if (k >= UP_SLOTS)
        return 1;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 2;
    }
    rc = pt_put(k, r);
    if (rc == 2 || rc == PT_FULL)
        return rc;
    up_gen++;
    return rc;
}

static void up_slot_label(char *b, uint32_t k)
{
    uint32_t n = k + 1u, i = 0;
    b[i++] = '#';
    if (n >= 100u)
        b[i++] = (char)('0' + n / 100u % 10u);
    if (n >= 10u)
        b[i++] = (char)('0' + n / 10u % 10u);
    b[i++] = (char)('0' + n % 10u);
    b[i] = 0;
}

static void up_auto_name(char *b, uint32_t k)
{
    char l[6];
    str_cpy(b, "PATCH", 9);
    up_slot_label(l, k);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), l + 1, 4);
}

static void up_set_name(up_rec_t *r, uint32_t k, const char *name)
{
    char b[16];
    uint32_t i;
    if (!name || !name[0]) {
        up_auto_name(b, k);
        name = b;
    }
    memset(r->name, 0, sizeof r->name);
    for (i = 0; i < 12u && name[i]; i++)
        r->name[i] = name[i];
}

static uint32_t track_cat(const track_t *t);

static const xb_endb_t *up_endb_in;
static int up_store_trk(track_t *t, uint32_t k, const char *name, uint32_t cat)
{
    up_rec_t r;
    uint32_t i;
    memset(&r, 0, sizeof r);
    r.used = UP_USED;
    r.ver = UP_VER;
    r.np = P_COUNT;
    up_set_name(&r, k, name);
    for (i = 0; i < P_COUNT; i++)
        up_set_value(&r, i, motion_base_value(t, i));
    up_pat_from(&r, t->step);
    up_set_cat(&r, cat ? cat : track_cat(t));
    for (i = 0; i < NX; i++)
        up_set_xval(&r, i, XV(t, i));
    if (up_endb_in)
        r.endb = *up_endb_in;
    fxp_get(r.fx);
    r.fxh = 1;
    {
        uint8_t akb[AK_MAX];
        int rc;
        up_ak_in = ak_build(t, akb) ? akb : 0;
        rc = up_put(k, &r);
        up_ak_in = 0;
        return rc;
    }
}
static int up_store_cat(uint32_t k, const char *name, uint32_t cat) { return up_store_trk(TSEL, k, name, cat); }

static int up_store(uint32_t k, const char *name) { return up_store_cat(k, name, 0); }

static int up_rename_cat(uint32_t k, const char *name, uint32_t cat)
{
    up_rec_t r;
    int rc;
    if (!up_used(k))
        return 1;
    r = *up_rec(k);
    up_set_name(&r, k, name);
    up_set_cat(&r, cat);
    up_ak_in = pt_ak_raw(k);
    rc = up_put(k, &r);
    up_ak_in = 0;
    return rc;
}
static int up_rename(uint32_t k, const char *name) { return up_rename_cat(k, name, 0); }

static uint8_t ds_slent;
static step_t ds_st_was[AK_NS];
static int16_t ds_sq_was[6];
static uint32_t ds_sq_sig;
static uint32_t ds_sq_sig_of(const track_t *t)
{
    int16_t q[6];
    uint32_t i;
    for (i = 0; i < 5u; i++)
        q[i] = t->p[AK_SEQID[i]];
    q[5] = t->p[P_SDIR];
    return fnv(fnv(2166136261u, t->step, AK_NS * (uint32_t)sizeof(step_t)), q, sizeof q);
}
static void ds_seq_back(track_t *t)
{
    uint32_t k = 0u, i;
    if (k != 0u || !ds_slent)
        return;
    if (ds_sq_sig_of(t) == ds_sq_sig) {
        memcpy(t->step, ds_st_was, sizeof ds_st_was);
        for (i = 0; i < 5u; i++)
            t->p[AK_SEQID[i]] = ds_sq_was[i];
        t->p[P_SDIR] = ds_sq_was[5];
    }
    ds_slent = 0;
}
static void ds_seq_lend(track_t *t, const ak_t *a)
{
    uint32_t k = 0u, i;
    if (k != 0u)
        return;
    memcpy(ds_st_was, t->step, sizeof ds_st_was);
    for (i = 0; i < 5u; i++) {
        ds_sq_was[i] = t->p[AK_SEQID[i]];
        t->p[AK_SEQID[i]] = a->seq[i];
    }
    ds_sq_was[5] = t->p[P_SDIR];
    t->p[P_SDIR] = a->dir;
    memcpy(t->step, a->st, sizeof a->st);
    ds_sq_sig = ds_sq_sig_of(t);
    ds_slent = 1;
}

#ifndef IRQW_BEGIN
#define IRQW_BEGIN() ((void)0)
#define IRQW_END(k) ((void)0)
#endif
static int up_load(uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    track_t *t = TSEL;
    if (!up_used(k))
        return 1;
    r = up_rec(k);
    up_values(r, v);
    load_begin(t, UNDO_SOUND);
    panic_req |= 1u;
    panic_keep |= 1u;
    {
        IRQW_BEGIN();
        fm1_irq_off();
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept_on(t, i))
                t->p[i] = v[i];
        for (i = 0; i < NX; i++)
            XV(t, i) = up_xval(r, i);
        {
            uint8_t fx[NFXP];
            if (r->fxh)
                memcpy(fx, r->fx, NFXP);
            else
                fxp_defaults(fx);
            fx_chain_conv(t->p, fx, r->fxh);
            fxp_put(fx);
        }
        t->preset = 0;
        fm1_irq_on();
        IRQW_END(1);
    }
    {
        ak_t a;
        int has = ak_get(k, &a);
        int16_t darp[8], dkey[2];
        for (i = 0; i < 8u; i++)
            darp[i] = TP[P_AMODE + i].def;
        dkey[0] = TP[P_CHRD].def;
        dkey[1] = TP[P_VOIC].def;
        ds_arp(t, 0, has && (a.g & AK_ARP) ? a.arp : darp);
        ds_keys(t, 0, has && (a.g & AK_KEYS) ? a.key + 1 : dkey);
        if (!ds_kept && !(mods_keep & MODK_SEQ)) {
            ds_seq_back(t);
            if (has && (a.g & AK_SEQ))
                ds_seq_lend(t, &a);
        }
    }
    t->user = (uint8_t)(k + 1u);
    morph_ld = r->endb.amt ? &r->endb : 0;
    load_end(t);
    morph_ld = 0;
    sync_reload = 1;
    ui.force = 1;
    return 0;
}

static int up_has_pat(uint32_t k) { return up_used(k) && !up_pat_empty(up_rec(k)); }

__attribute__((unused)) static uint32_t up_pat_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_has_pat(k);
    return n;
}

__attribute__((unused)) static uint32_t up_pat_nth(uint32_t n)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_has_pat(k) && !n--)
            return k;
    return 0;
}

__attribute__((unused)) static uint32_t up_pat_rank(uint32_t slot)
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_has_pat(k);
    return n;
}

__attribute__((unused)) static void up_pat_load(track_t *t, uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    if (!up_has_pat(k))
        return;
    r = up_rec(k);
    up_values(r, v);
    load_pat16(t, r->note, r->flags);
    for (i = P_SDIV; i <= P_SGATE; i++)
        t->p[i] = v[i];
    t->p[P_SLEN] = (int16_t)clamp(v[P_SLEN], 1, 16);
}

__attribute__((unused)) static uint32_t up_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_used(k);
    return n;
}

static int sl_snd(uint32_t k, uint32_t *fk)
{
    if (k >= ds_list_n() || k >= UP_SLOTS)
        return 0;
    *fk = ds_list_at(k);
    return 1;
}
static void sl_name(uint32_t k, char *b)
{
    uint32_t fk;
    if (up_used(k) || !sl_snd(k, &fk)) {
        up_name(k, b);
        if (!b[0])
            str_cpy(b, "INIT", 13);
        return;
    }
    str_cpy(b, ds_name(fk), 13);
}
static uint32_t sl_cat(uint32_t k)
{
    uint32_t fk;
    if (up_used(k))
        return up_cat(k);
    return sl_snd(k, &fk) ? preset_cat(fk) : CAT_OTHER;
}
static int sl_load(uint32_t k)
{
    uint32_t fk;
    if (k >= UP_SLOTS)
        return 0;
    if (up_used(k) && !up_load(k))
        return 1;
    if (!sl_snd(k, &fk))
        fk = 0;
    apply_preset(fk);
    return 1;
}
static void sl_values(uint32_t k, int16_t *v)
{
    uint32_t fk, i;
    uint8_t fx[NFXP];
    if (up_used(k)) {
        const up_rec_t *r = up_rec(k);
        up_values(r, v);
        memcpy(fx, r->fx, NFXP);
        fx_chain_conv(v, fx, r->fxh);
        return;
    }
    if (!sl_snd(k, &fk))
        fk = 0;
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)param_desc_of(i)->def;
    if (ds_get(fk)) {
        ds_put(ds_get(fk), v, 0);
        ds_put(ds_get(fk), v, 1);
        ds_put(ds_get(fk), v, 2);
    }
    fx_chain_conv(v, fx, (uint32_t)ds_fx(fk, fx));
}

static void sl_reload_parts(uint32_t mask)
{
    if ((mask & 1u) && trk.user && !up_used((uint32_t)trk.user - 1u))
        sl_load((uint32_t)trk.user - 1u);
    sync_reload = 1;
    ui.force = 1;
}
static int sl_restore(uint32_t k)
{
    uint32_t m = 0;
    int rc;
    if (k >= UP_SLOTS)
        return 1;
    if (!up_used(k))
        return 0;
    m = (uint32_t)(trk.user == k + 1u);
    rc = up_put(k, 0);
    if (rc == 0 || rc == 3)
        sl_reload_parts(m);
    return rc;
}
static int sl_restore_all(void)
{
    uint32_t c, m;
    int rc = 0, r;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 2;
    }
    m = (uint32_t)(trk.user && up_used((uint32_t)trk.user - 1u));
    for (c = 0; c < PT_NCH; c++) {
        r = pt_wipe(c);
        if (r == 2) {
            rc = 2;
            break;
        }
        if (r == 3)
            rc = 3;
    }
    up_gen++;
    sl_reload_parts(m);
    return rc;
}

static uint32_t slot_of(const track_t *t)
{
    uint32_t r;
    if (t->user)
        return t->user - 1u < UP_SLOTS ? (uint32_t)t->user - 1u : UP_SLOTS;
    r = ds_list_rank(t->preset);
    return r < UP_SLOTS && !up_used(r) ? r : UP_SLOTS;
}
static uint32_t slot_home(const track_t *t)
{
    uint32_t r;
    if (slot_of(t) < UP_SLOTS)
        return slot_of(t);
    r = ds_list_rank(t->preset);
    return r < UP_SLOTS ? r : 0u;
}

static void up_adopt(uint32_t k)
{
    trk.user = (uint8_t)(k + 1u);
    mph.user = trk.user;
}
static int up_patch_save_part(uint32_t k)
{
    track_t *t = &trk;
    static xb_endb_t eb;
    char nm[16];
    int rc;
    if (k >= UP_SLOTS)
        return 1;
    if (save_nm[0])
        str_cpy(nm, save_nm, sizeof nm);
    else if (t->user)
        sl_name((uint32_t)t->user - 1u, nm);
    else
        str_cpy(nm, ds_name(t->preset), 13);
    if (!nm[0] || str_eq(nm, "INIT"))
        up_auto_name(nm, k);
    morph_b_get(&eb);
    up_endb_in = eb.amt ? &eb : 0;
    rc = up_store_trk(t, k, nm, 0);
    up_endb_in = 0;
    if (rc == 0 || rc == 3)
        up_adopt(k);
    return rc == 3 ? 0 : rc;
}
static void patch_save_do(void)
{
    char l[6];
    int rc;
    if (song.playing || transport_req == 1u) {
        ui_message("STOP TO SAVE");
        return;
    }
    rc = up_patch_save_part(ui.svs % UP_SLOTS);
    save_nm[0] = 0;
    up_slot_label(l, ui.svs % UP_SLOTS);
    if (rc)
        ui_message("SAVE ERROR");
    else
        ui_say("SAVED ", l);
    up_gen++;
    ui.force = 1;
}

static void patch_restore_do(uint32_t k)
{
    char l[6];
    if (k >= UP_SLOTS || k != slot_of(TSEL))
        return;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return;
    }
    up_slot_label(l, k);
    sl_load(k);
    ui_say("REVERTED ", l);
    ui.force = 1;
}
static void patch_restore_all_do(void)
{
    int rc = sl_restore_all();
    if (rc == 0)
        ui_message("ALL REVERTED");
    else if (rc == 3)
        ui_message("REVERTED (RAM)");
    else if (rc != 2)
        ui_message("REVERT ERROR");
    else if (!transport_busy())
        ui_message("REVERT ERROR");
    ui.force = 1;
}

static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat)
{
    char l[6];
    int rc;
    up_slot_label(l, k);
    if (op == 3u && !up_used(k)) {
        ui_message("SAVE IT FIRST");
        return;
    }
    if (op && (song.playing || transport_req == 1u)) {
        ui_message("STOP TO SAVE");
        return;
    }
    if (op == 0u) {
        sl_load(k);
        ui_say("LOADED ", l);
        return;
    }
    rc = op == 1u ? sl_restore(k) : op == 3u ? up_rename_cat(k, name, cat) : up_store_cat(k, name, cat);
    if (rc == 3)
        ui_message(op == 1u ? "REVERTED (RAM)" : op == 3u ? "RENAMED (RAM)" : "SAVED (RAM)");
    else if (rc)
        ui_message(op == 1u ? "REVERT ERROR" : "SAVE ERROR");
    else
        ui_say(op == 1u ? "REVERTED " : op == 3u ? "RENAMED " : "SAVED ", l);
    ui.force = 1;
}
static void up_ui(uint32_t op, uint32_t k) { up_ui_named(op, k, 0, 0); }
#endif
