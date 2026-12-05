/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of firmware/src/ota.c: a fake M-UPGRADE serves a real .fwsc over
 * the SysEx protocol (pack7, cmd 0x30 reads, 0xE0000000 -> "success") and a
 * simulated NOR plays the flash.
 *   cc -o ota_test tests/ota_test.c && ./ota_test FILE.fwsc [UNIT.fwsc]
 * UNIT.fwsc (2026-11-29, GitHub #1 / #3; owner: "Same area only"): the unit's start-up area is that package's (a unit that came with official
 * V15 receiving FILE = official V16): an official package whose start-up area is not the unit's is refused (-5). For an official FILE the test
 * also builds the Open V14 workbench's kind of head (FILE's own with isd_config.ini rewritten, both CRCs right): let through; with a wrong data
 * CRC or one more byte changed elsewhere: refused.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)   /* (the sources' .pool sections: no Mach-O section names) */

#define LRRY_ID "FM-1_900"
#define LRRY_OTA_DRYRUN 0

static uint8_t nor[0x100000];
static uint8_t *logical;
static size_t logical_len;
static uint8_t rx[1024];                 /* one pending host frame (7-bit bytes) */
static uint32_t rx_len, rx_full;
static uint32_t now_ms, requests, head_reads, ident_replies, mute_after = 0xFFFFFFFFu, bad_erase;
static int committed;
static uint8_t committed_parm[112];
static int32_t last_code;
static uint8_t *corrupt_at;              /* flip a served byte (loader body) */
static uint8_t *unit_head;               /* the unit's start-up area [0, 0x4000), NULL = the package's own */

static uint32_t pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 8;
        while (nb >= 7) { out[o++] = acc & 0x7F; acc >>= 7; nb -= 7; }
    }
    if (nb) out[o++] = acc & 0x7F;
    return o;
}

static uint32_t unpack7h(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 7;
        if (nb >= 8) { out[o++] = (uint8_t)acc; acc >>= 8; nb -= 8; }
    }
    return o;
}

static void host_reply(const uint8_t *msg, uint32_t n)       /* queue msg as a device-bound frame */
{
    rx_len = pack7(msg, n, rx);
    rx_full = 1;
}

/* ---- hooks ---- */
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    uint8_t u[64], m[600];
    uint32_t d, addr, len, i, s = 0;
    if (p[0] != 0xF0 || p[n - 1] != 0xF7) { printf("bad wire framing\n"); exit(1); }
    d = unpack7h(p + 1, n - 2, u);
    if (u[2] == 0x11) { ident_replies++; return 0; }
    if (d != 15 || u[2] != 0x30) { printf("unexpected device msg cmd %02x len %u\n", u[2], d); exit(1); }
    addr = u[7] | u[8] << 8 | u[9] << 16 | (uint32_t)u[10] << 24;
    len = u[11] | u[12] << 8 | u[13] << 16;
    if (++requests > mute_after)
        return 0;                                         /* host gone */
    if (addr >= 0x400u && addr < 0x4400u)
        head_reads++;                                     /* (flash.bin's first 16 KB: the start-up area) */
    memcpy(m, "\x00\x59\x30", 3);
    m[3] = (uint8_t)(len + 8); m[4] = (uint8_t)((len + 8) >> 8); m[5] = 0;
    m[6] = 0;
    memcpy(m + 7, &addr, 4);
    m[11] = (uint8_t)len; m[12] = (uint8_t)(len >> 8); m[13] = 0;
    if (addr == 0xE0000000u) {
        memset(m + 14, 0, len);
        memcpy(m + 14, "success", 8);
    } else {
        if (addr + len > logical_len) { printf("read past the package %#x\n", addr); exit(1); }
        memcpy(m + 14, logical + addr, len);
        if (corrupt_at && corrupt_at >= logical + addr && corrupt_at < logical + addr + len)
            m[14 + (corrupt_at - (logical + addr))] ^= 0x01;
    }
    for (i = 6; i < 14 + len; i++) s += m[i];
    m[14 + len] = (uint8_t)~s;
    host_reply(m, 15 + len);
    return 0;
}
static int ota_frame_get(const uint8_t **p, uint32_t *n)
{
    if (!rx_full) return 0;
    *p = rx; *n = rx_len;
    return 1;
}
static void ota_frame_done(void) { rx_full = 0; }
static uint32_t ota_now_ms(void) { return now_ms; }
static void ota_idle(void) { now_ms += 1; }
static int ota_erase(uint32_t off)
{
    if (!((off >= 0xE0000u && off < 0xE5000u) || (off >= 0xEA000u && off < 0xFC000u)) || (off & 0xFFFu)) { bad_erase++; return -8; }   /* (+ V15's USR region, ota_usr_restore) */
    memset(nor + off, 0xFF, 4096);
    return 0;
}
static int ota_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (!((off >= 0xE0000u && off + n <= 0xE5000u) || (off >= 0xEA000u && off + n <= 0xFC000u))) { bad_erase++; return -8; }
    for (i = 0; i < n; i++) nor[off + i] &= s[i];
    return 0;
}
static int ota_fread(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { if (step == 9) last_code = code; }
static void ota_commit(const uint8_t *parm) { committed = 1; memcpy(committed_parm, parm, 112); }

#include "../firmware/src/ota.c"

static uint32_t ota_body_off(void)                  /* ota.bin data + 0x20 in the logical image */
{
    uint8_t h[0x400];
    uint32_t i, n;
    memcpy(h, logical, sizeof h);
    ota_jl_enc(h, 0x40);
    n = ota_rd16(h + 8);
    for (i = 0; i < n; i++) {
        uint8_t *e = h + 0x40 + i * 0x50u;
        ota_jl_enc(e, 0x50);
        if (ota_rd16(e) == 100) return ota_rd32(e + 8) + 0x20u;
    }
    return 0;
}

static int check(const char *what, int ok)
{
    printf("%-52s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

static int area_erased(void)
{
    uint32_t i;
    for (i = 0xE0000; i < 0xE5000; i++) if (nor[i] != 0xFF) return 0;
    return 1;
}

static void reset_dev(void)
{
    memset(nor, 0xFF, sizeof nor);
    memcpy(nor, unit_head ? unit_head : logical + 0x400, 0x4000);   /* device flash head = package flash.bin head (or UNIT.fwsc's) */
    rx_full = 0; requests = 0; head_reads = 0; ident_replies = 0; committed = 0; last_code = 0;
    mute_after = 0xFFFFFFFFu; corrupt_at = NULL; bad_erase = 0;
}

int main(int argc, char **argv)
{
    FILE *f;
    uint8_t *raw;
    size_t n, i;
    int bad = 0, rc;
    if (argc < 2) { printf("usage: ota_test FILE.fwsc\n"); return 2; }
    f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    raw = malloc(0x200000);
    n = fread(raw, 1, 0x200000, f);
    fclose(f);
    if (n < 20 * 48 + 0x4400) { printf("%s: too short for a package\n", argv[1]); return 2; }
    logical = malloc(n);
    for (i = 0; i < 20; i++) memcpy(logical + i * 47, raw + i * 48, 47);   /* drop the marker bytes */
    memcpy(logical + 20 * 47, raw + 20 * 48, n - 20 * 48);
    logical_len = n - 20;

    /* handshake outside a session */
    reset_dev();
    {
        uint8_t m[7] = {0, 0x59, 0x11, 0, 0, 0, 0xFF};
        host_reply(m, 7);
        ota_service();
        bad += check("handshake answered", ident_replies == 1);
        bad += check("identity frame is " LRRY_ID,
                     ota_msg[2] == 0x11 && !memcmp(ota_msg + 6, LRRY_ID, sizeof LRRY_ID - 1));
    }

    /* full session */
    reset_dev();
    rc = ota_session();
    printf("  %u requests\n", requests);
    bad += check("session commits", rc == 0 && committed);
    {   /* (2026-11-29: was "10 .. 30 requests", stale since the loader grew (31): the point is the start-up area, read whole for the official loader only) */
        uint8_t b0[512];
        memcpy(b0, logical + ota_body_off() - 0x20u, 512);
        if ((b0[0] | b0[1] << 8) == OTA_LDR_HCRC)
            bad += check("official loader: the whole start-up area compared", head_reads == 0x4000u / 512u);
        else
            bad += check("own loader: no start-up area reads", head_reads == 0);
    }
    {
        uint8_t *h = nor + 0xE0000, *p = committed_parm;
        bad += check("staged body == the package's loader", !memcmp(nor + 0xE0020, logical + ota_body_off(), 64));
        bad += check("LOADER.BIN head CRC",
                     (h[0] | h[1] << 8) == ota_crc16(h + 2, 30, 0) && !memcmp(h + 16, "LOADER.BIN", 10));
        bad += check("record at 0xE4F00 == RAM record", !memcmp(nor + 0xE4F00, p, 112));
        bad += check("record CRC / type / magic / ota_addr",
                     (p[0] | p[1] << 8) == ota_crc16(p + 2, 78, 0) && (p[2] | p[3] << 8) == 0x5A0D &&
                     (p[6] | p[7] << 8) == 0x5441 && ota_rd32(p + 72) == 0xE0000);
        bad += check("nothing written outside 0xE0000..0xE4FFF", bad_erase == 0);
    }
    if (ota_usr_len) {                                     /* (2026-12-05) V15's package: its USR region written back */
        uint8_t blk[512];
        uint32_t at, same = 1;
        for (at = 0; at < 0xFC000u - 0xEA000u && same; at += 512u)
            same = !ota_usr_get(at, blk) && !memcmp(blk, nor + 0xEA000u + at, 512);
        printf("  V15 USR entry: %u bytes\n", ota_usr_len);
        bad += check("V15: USR region == the package's USR image", same);
    }
    /* boot cleanup erases it */
    bad += check("boot cleanup erases the area", ota_boot_cleanup() == 1 && area_erased());
    bad += check("second boot: nothing to do", ota_boot_cleanup() == 0);

    /* host disappears in the middle */
    reset_dev();
    mute_after = 4;
    rc = ota_session();
    bad += check("host gone -> no commit, area clean", rc < 0 && !committed && area_erased());

    /* host never confirms */
    reset_dev();
    mute_after = 0xFFFFFFFFu;
    {
        uint32_t total;
        rc = ota_session();
        total = requests;                                  /* requests of a full run incl. confirm */
        reset_dev();
        mute_after = total - 1;                            /* answer everything but the confirmation */
        rc = ota_session();
        bad += check("no 'success' -> -13, no commit, area clean", rc == -13 && !committed && area_erased());
    }

    if ((logical[ota_body_off() - 0x20u] | logical[ota_body_off() - 0x1Fu] << 8) == OTA_LDR_HCRC) {   /* (only the official loader writes the head) */
        static uint8_t uh[0x4000];
        uint8_t e[32];
        uint32_t at = 0, io, isz, k;
        memcpy(uh, logical + 0x400, 0x4000);              /* the package's own head ... */
        if (!ota_isd_find(uh, &at, e)) { bad += check("the package's head lists isd_config.ini", 0); goto done; }
        io = ota_rd32(e + 4); isz = ota_rd32(e + 8);
        for (k = 0; k < 34u && k < isz; k++)               /* ... with its chip settings rewritten, as the workbench does (fm1-x0x #55: 34 bytes) */
            uh[io + k] ^= 0x5Au;
        ota_wr16(e + 2, ota_crc16(uh + io, isz, 0));
        ota_wr16(e, ota_crc16(e + 2, 30, 0));
        ota_jl_enc(e, 32);
        memcpy(uh + at, e, 32);
        {   /* the hint for the installer page (ota_head_kind, INFO 5D 01): the package's own head and the workbench's give the same CRC */
            int32_t own_crc, wb_crc;
            reset_dev();
            own_crc = ota_head_crc();
            unit_head = uh;
            reset_dev();
            wb_crc = ota_head_crc();
            printf("  start-up area CRC (OTA_HEAD_V1x): 0x%04X\n", (unsigned)own_crc);
            bad += check("start-up area hint: valid, workbench head the same", own_crc >= 0 && wb_crc == own_crc);
            bad += check("start-up area hint names V15 or V16", own_crc == (int32_t)OTA_HEAD_V15 || own_crc == (int32_t)OTA_HEAD_V16);
        }
        unit_head = uh;
        reset_dev();
        rc = ota_session();
        bad += check("workbench chip settings on the unit: commits", rc == 0 && committed);
        uh[io + isz - 1u] ^= 0x01;                         /* the settings changed once more, their CRC not: damaged */
        reset_dev();
        rc = ota_session();
        bad += check("same, the settings' CRC wrong: -5, no commit", rc == -5 && !committed && area_erased());
        uh[io + isz - 1u] ^= 0x01;
        uh[0x1000] ^= 0x01;                                /* one more byte changed, in the boot program */
        reset_dev();
        rc = ota_session();
        bad += check("same, the boot program changed: -5, no commit", rc == -5 && !committed && area_erased());
        uh[0x1000] ^= 0x01;
        unit_head = NULL;
    }
    if (argc > 2) {                                       /* the unit's start-up area from another package */
        static uint8_t uh2[0x4000];
        uint8_t *u = malloc(0x200000);
        size_t un;
        int other;
        f = fopen(argv[2], "rb");
        if (!f) { perror(argv[2]); return 2; }
        un = fread(u, 1, 0x200000, f);
        fclose(f);
        if (un < 20 * 48 + 0x4400) { printf("%s: too short for a package\n", argv[2]); return 2; }
        memcpy(uh2, u + 20 * 48 + (0x400 - 20 * 47), 0x4000);   /* logical 0x400 = raw 0x400 + 20 (the 20 marker bytes are in the first 960) */
        other = memcmp(uh2, logical + 0x400, 0x4000) != 0;
        unit_head = uh2;
        reset_dev();
        rc = ota_session();
        printf("  unit head from %s: %d (%u requests)\n", argv[2], rc, requests);
        if ((logical[ota_body_off() - 0x20u] | logical[ota_body_off() - 0x1Fu] << 8) == OTA_LDR_HCRC && other)
            bad += check("official package, unit on another start-up area: -5", rc == -5 && !committed && area_erased());
        else
            bad += check("unit's start-up area kept by this package: commits", rc == 0 && committed);
        unit_head = NULL;
        free(u);
    }
done:
    printf("%s\n", bad ? "OTA TEST FAILED" : "ota test passed");
    return bad != 0;
}
