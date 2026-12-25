#define MK_GLOB 320u
#define MK_SCALE 360u
#define MK_MACRO 384u
#define MK_NONE 511u
_Static_assert(EXT_P_LEN <= MK_GLOB && MK_GLOB + G_COUNT + 7u <= MK_SCALE && MK_MACRO + MACRO_N < MK_NONE, "macro_knobs.c: the codes do not overlap");
static const char *const MACRO_NAME[MACRO_N] = {"WIDTH", "RES DRIVE", "PAN", "FILTER SWEEP", "OSC MIX", "MOVEMENT"};

#define MKB(i) (favorites.snd[15][(i)])
static const uint8_t MK_AT[5] = {1, 7, 9, 5, 6};

static const uint8_t MK_FAM[] = {FAM_EDIT, FAM_ENV, FAM_LFO, FAM_FX, FAM_ARP, FAM_SCL, FAM_SEQ, FAM_GLO};
#define MK_MACROS 0xFFu
static uint32_t mk_len(uint32_t pg)
{
    return pg == MK_MACROS ? MACRO_N : PAGES[pg].graph == GR_MOD ? NMSLOT * 3u : 4u;
}
static uint32_t mk_at(uint32_t pg, uint32_t e)
{
    const page_t *p = &PAGES[pg == MK_MACROS ? 0u : pg];
    const param_desc_t *d;
    int16_t *vp;
    uint32_t c;
    if (pg == MK_MACROS)
        return MK_MACRO + e;
    if (p->graph == GR_MOD)
        return MSLOT_TAB[e / 3u][e % 3u];
    if (p->scope == SC_SCALE)
        return e < 3u ? MK_SCALE + e : MK_NONE;
    d = page_desc(p, e, &vp);
    if (!d || !vp || vp == &TSEL->p[P_DETUNE])
        return MK_NONE;
    c = MK_GLOB + p->id[e];
    if (vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {
        c = (uint32_t)(vp - TSEL->p);
        d = param_desc_of(c);
    }
    return d->max == d->min || (d->label && d->label[0] == '-') ? MK_NONE : c;
}
static int mk_page(uint32_t pg)
{
    const page_t *p = &PAGES[pg];
    return p->graph != GR_FX && p->graph != GR_EVENTS && p->graph != GR_SEQHELP && !(p->graph == GR_MOD && p->fam != FAM_LFO) &&
           (p->scope == SC_TRACK || p->scope == SC_GLOBAL || p->scope == SC_SCALE);
}
static uint32_t mk_next(uint32_t pg)
{
    uint32_t f = 0, i = 0;
    if (pg != MK_MACROS) {
        while (f + 1u < sizeof MK_FAM && MK_FAM[f] != PAGES[pg].fam)
            f++;
        i = pg + 1u;
    }
    for (; f < sizeof MK_FAM; f++, i = 0)
        for (; i < NPAGES; i++)
            if (PAGES[i].fam == MK_FAM[f] && mk_page(i))
                return i;
    return MK_MACROS;
}
static uint32_t mk_find(uint32_t code, uint32_t *e)
{
    uint32_t pg = MK_MACROS;
    do {
        for (*e = 0; *e < mk_len(pg); ++*e)
            if (mk_at(pg, *e) == code)
                return pg;
        pg = mk_next(pg);
    } while (pg != MK_MACROS);
    return MK_NONE;
}

static struct { uint16_t code[4]; uint8_t pg[4], e[4], raw[5], ok; } mk;
static void mk_read(void)
{
    uint32_t k, j, hi, e, pg, c[4];
    int bad = 0;
    for (k = 0; k < 5u && mk.ok && mk.raw[k] == MKB(MK_AT[k]); k++)
        ;
    if (k == 5u)
        return;
    hi = MKB(6);
    if (hi & 0x80u) {
        for (k = 0; k < 4u; k++)
            c[k] = MK_MACRO + (MKB(5u + (k >> 1)) >> (k & 1u ? 3 : 0) & 7u);
    } else {
        for (k = 0; k < 3u; k++)
            c[k] = MKB(MK_AT[k]) | (hi >> k & 1u) << 8;
        c[3] = (MKB(5) & 127u) | (hi >> 3 & 3u) << 7;
    }
    bad = !(MKB(5) & 0x80u);
    for (k = 0; k < 4u && !bad; k++) {
        for (j = 0; j < k; j++)
            bad |= c[j] == c[k];
        if (mk.ok && mk.code[k] == c[k])
            continue;
        pg = mk_find(c[k], &e);
        bad |= pg == MK_NONE;
        mk.code[k] = (uint16_t)c[k];
        mk.pg[k] = (uint8_t)pg;
        mk.e[k] = (uint8_t)e;
    }
    for (k = 0; k < 4u && bad; k++) {
        mk.code[k] = (uint16_t)(MK_MACRO + k);
        mk.pg[k] = MK_MACROS;
        mk.e[k] = (uint8_t)k;
    }
    for (k = 0; k < 5u; k++)
        mk.raw[k] = MKB(MK_AT[k]);
    mk.ok = 1;
}
static uint32_t macro_knob_get(uint32_t k)
{
    mk_read();
    return mk.code[k & 3u] >= MK_MACRO ? mk.code[k & 3u] - MK_MACRO : MACRO_N;
}
static const page_t *macro_knob_page(uint32_t k, uint32_t *slot, uint32_t *ms)
{
    const page_t *p;
    mk_read();
    p = &PAGES[mk.pg[k & 3u]];
    *ms = p->graph == GR_MOD ? mk.e[k & 3u] / 3u : 0xFFu;
    *slot = p->graph == GR_MOD ? mk.e[k & 3u] % 3u + 1u : mk.e[k & 3u];
    return p;
}
static void mk_put(uint32_t k, uint32_t pg, uint32_t e)
{
    uint32_t i, code = mk_at(pg, e), hi = 0, seen = 0;
    mk_read();
    k &= 3u;
    if (code == MK_NONE)
        return;
    for (i = 0; i < 4u; i++)
        if (i != k && mk.code[i] == code) {
            mk.code[i] = mk.code[k];
            mk.pg[i] = mk.pg[k];
            mk.e[i] = mk.e[k];
        }
    mk.code[k] = (uint16_t)code;
    mk.pg[k] = (uint8_t)pg;
    mk.e[k] = (uint8_t)e;
    for (i = 0; i < 4u; i++) {
        uint32_t c = mk.code[i];
        if (c >= MK_MACRO)
            seen |= 1u << (c - MK_MACRO);
        mk.raw[i] = (uint8_t)(i == 3u ? 0x80u | (c & 127u) : c);
        hi |= i == 3u ? (c >> 7) << 3 : (c >> 8) << i;
    }
    mk.raw[4] = (uint8_t)hi;
    for (i = 0; i < 5u; i++)
        MKB(MK_AT[i]) = mk.raw[i];
    for (i = 0; i < MACRO_N; i++)
        if (!(seen >> i & 1u) && i != MACRO_FILTER_SWEEP)
            lrry_macro[i] = 0;
}
#define macro_knob_put(k, m) mk_put((k), MK_MACROS, (m))

static const struct { uint16_t code; const char *name; } MK_NAME[] = {
    {P_TWTYPE, "TWIN TYPE"}, {XW_BASE + X_LINK, "TWIN LINK"}, {XW_BASE + X_TW_KTRK, "TWIN KEY TRACK"}, {P_MF_SLOPE, "MULTI SLOPE"}, {P_KTRK, "MULTI KEY TRACK"},
    {P_AMODE, "ARP MODE"}, {P_AHOLD, "ARP HOLD"}, {P_AORDER, "ARP ORDER"}, {P_AOCT, "ARP OCT"}, {P_ARATE, "ARP RATE"}, {P_AGATE, "ARP GATE"}, {P_APROB, "ARP CHANCE"},
    {P_ATGT, "ARP TARGET"}, {P_SDIR, "ARP DIRECTION"}, {P_CHRD, "CHORD TYPE"}, {P_VOIC, "CHORD VOICING"}, {XW_BASE + X_STRUM, "STRUM"},
    {P_VOICE, "VOICE MODE"}, {P_PRIO, "VOICE PRIORITY"}, {P_GLMODE, "GLIDE MODE"}, {P_GLIDE, "GLIDE"}, {P_ESYNC, "AMP ENV SYNC"},
    {MK_GLOB + G_CLOCK, "CLOCK"}, {MK_GLOB + G_BPM, "TEMPO"}, {MK_GLOB + G_SWING, "SWING"}, {MK_GLOB + G_WD, "STEREO WIDTH"}, {MK_GLOB + G_BM, "BASS MONO"},
    {MK_SCALE, "SCALE"}, {MK_SCALE + 1u, "ROOT"}, {MK_SCALE + 2u, "OFF-SCALE"},
};
static const char *mk_name(uint32_t pg, uint32_t e)
{
    static char b[40];
    uint32_t i, code = mk_at(pg, e), d;
    if (pg == MK_MACROS)
        return MACRO_NAME[e % MACRO_N];
    if (PAGES[pg].graph == GR_MOD) {
        str_cpy(b, "MATRIX ", sizeof b);
        fmt_int(b + 7, (int32_t)(e / 3u) + 1);
        str_cpy(b + str_len(b), e % 3u == 0u ? " SOURCE" : e % 3u == 1u ? " DEST" : " AMOUNT", 12);
        return b;
    }
    for (i = 0; i < NELEM(MK_NAME); i++)
        if (MK_NAME[i].code == code)
            return MK_NAME[i].name;
    if (code >= MK_GLOB) {
        int16_t *vp;
        str_cpy(b, PAGES[pg].title, sizeof b);
        for (i = 0; b[i] && b[i] != ' '; i++)
            ;
        b[i++] = ' ';
        desc_said(page_desc(&PAGES[pg], e, &vp), b + i, sizeof b - i);
        return b;
    }
    d = mod_lock_dst(code);
    if (d && !(MD_OSCP(d) && mod_oscp_inert(TSEL, d)))
        str_cpy(b, mod_dst_name(TSEL, (int32_t)d), sizeof b);
    else if (code >= XW_BASE)
        str_cpy(b, MAP_X_NAME[code - XW_BASE], sizeof b);
    else
        ev_name(TSEL, code, b);
    for (i = 0; b[i]; i++)
        if (b[i] == '\n')
            b[i] = ' ';
    return b;
}
static const char *mk_break(const char *name, char *out)
{
    uint32_t i, at = 0;
    int32_t w, best = 9999;
    str_cpy(out, name, 40);
    for (i = 0; out[i]; i++)
        if (out[i] == ' ') {
            out[i] = 0;
            w = text_w(&AF_M, out);
            w = w > text_w(&AF_M, out + i + 1) ? w : text_w(&AF_M, out + i + 1);
            out[i] = ' ';
            if (w < best)
                best = w, at = i;
        }
    if (at)
        out[at] = '\n';
    return out;
}
static const char *macro_knob_name(uint32_t k)
{
    mk_read();
    return mk_name(mk.pg[k & 3u], mk.e[k & 3u]);
}

static int mk_free(uint32_t k, uint32_t pg, uint32_t e)
{
    uint32_t i, code = mk_at(pg, e);
    for (i = 0; i < 4u; i++)
        if (i != k && mk.code[i] == code)
            return 0;
    return code != MK_NONE;
}
static void macro_knob_step(uint32_t k, uint32_t what, int32_t s)
{
    uint32_t pg, q, e, to;
    mk_read();
    k &= 3u;
    if (what) {
        pg = mk.pg[k];
        for (e = mk.e[k]; s; s -= s > 0 ? 1 : -1) {
            for (to = e + (s > 0 ? 1u : ~0u); to < mk_len(pg) && !mk_free(k, pg, to); to += s > 0 ? 1u : ~0u)
                ;
            if (to >= mk_len(pg))
                break;
            e = to;
        }
        if (e != mk.e[k])
            mk_put(k, pg, e);
        return;
    }
    for (; s; s -= s > 0 ? 1 : -1) {
        uint32_t best = MK_NONE, be = 0;
        if (s > 0) {
            for (pg = mk_next(mk.pg[k]); pg != MK_MACROS && best == MK_NONE; pg = mk_next(pg))
                for (e = 0; e < mk_len(pg) && best == MK_NONE; e++)
                    if (mk_free(k, pg, e))
                        best = pg, be = e;
        } else if (mk.pg[k] != MK_MACROS) {
            for (q = MK_MACROS; q != mk.pg[k]; q = mk_next(q))
                for (e = 0; e < mk_len(q); e++)
                    if (mk_free(k, q, e)) {
                        best = q, be = e;
                        break;
                    }
        }
        if (best == MK_NONE)
            return;
        mk_put(k, best, be);
    }
}

static uint32_t mk_count;
static uint32_t mk_nth(uint32_t n, uint32_t *e)
{
    uint32_t pg = MK_MACROS, i = 0;
    do {
        for (*e = 0; *e < mk_len(pg); ++*e)
            if (mk_at(pg, *e) != MK_NONE && i++ == n)
                return pg;
        pg = mk_next(pg);
    } while (pg != MK_MACROS);
    mk_count = i;
    return MK_NONE;
}
static uint32_t macro_knob_n(void)
{
    uint32_t e;
    if (!mk_count)
        (void)mk_nth(MK_NONE, &e);
    return mk_count;
}
static uint32_t macro_knob_index(uint32_t k)
{
    uint32_t pg = MK_MACROS, e, i = 0;
    mk_read();
    k &= 3u;
    for (; pg != mk.pg[k]; pg = mk_next(pg))
        for (e = 0; e < mk_len(pg); e++)
            i += mk_at(pg, e) != MK_NONE;
    for (e = 0; e < mk.e[k]; e++)
        i += mk_at(pg, e) != MK_NONE;
    return i;
}
