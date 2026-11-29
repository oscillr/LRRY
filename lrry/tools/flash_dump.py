#!/usr/bin/env python3
"""List the objects in a L/RRY emulator saved-data file (lrry-flash-*.bin, from the emulator page's
"Download saved data").

File: "LRRYFLASH1", u16 range count, per range u32 address + u32 length (little endian), then the bytes.
Objects (firmware/src/storage.c): A/B sector pairs; a sector = 32-byte commit record (magic "FELU", u16 type,
u16 slot = copy, u32 seq, u32 len, u32 crc, 2 x u32 reserved, u32 header crc), payload from offset 256. The valid
copy with the newest seq wins.

  flash_dump.py FILE
"""
import argparse, struct, sys, zlib

MAGIC = b"LRRYFLASH1"
SECTOR, PAYLOAD_OFF, PAYLOAD_MAX = 4096, 256, 4096 - 256
ST_MAGIC = 0x554C4546
OBJ_SETTINGS, OBJ_AUTOSAVE, OBJ_PATSLOT0, OBJ_PATCH0, OBJ_PATCHX0, OBJ_VELO, OBJ_COUNT = 0, 9, 10, 21, 33, 49, 50   # (storage.c: the ids between are retired)


def read_file(path):
    d = open(path, "rb").read()
    if d[:11] != MAGIC:
        sys.exit("%s: not a L/RRY saved-data file" % path)
    n, = struct.unpack_from("<H", d, 11)
    at = 13 + 8 * n
    flash = {}                                   # sector address -> 4096 bytes
    for i in range(n):
        addr, ln = struct.unpack_from("<II", d, 13 + 8 * i)
        if ln % SECTOR or addr % SECTOR or at + ln > len(d):
            sys.exit("%s: damaged ranges" % path)
        for o in range(0, ln, SECTOR):
            flash[addr + o] = d[at + o:at + o + SECTOR]
        at += ln
    if at != len(d):
        sys.exit("%s: extra bytes at the end" % path)
    return flash


def sector_addr(obj, copy):
    if obj == OBJ_SETTINGS:
        return 0xFC000 + copy * SECTOR
    if obj >= OBJ_PATCHX0:                       # L/RRY 0.2.15: the PATCH store's chunks 6..15, 0xA6000..0xB9FFF; the cloud plan's job A: chunks 16..21 (ids 43..48) to 0xC5FFF, OBJ_VELO (49) 0xC6000
        return 0xA6000 + (obj - OBJ_PATCHX0) * 2 * SECTOR + copy * SECTOR
    if obj >= OBJ_PATCH0:                        # the PATCH store: chunks 0..2 at 0xC8000, 3..4 at 0xDC000, 5 the pair 0x9F000 / 0xFE000
        c = obj - OBJ_PATCH0
        if c < 3:
            return 0xC8000 + c * 2 * SECTOR + copy * SECTOR
        if c < 5:
            return 0xDC000 + (c - 3) * 2 * SECTOR + copy * SECTOR
        return (0xFE000 if copy else 0x9F000) if c == 5 else None   # (ids 27..32: retired)
    if OBJ_PATSLOT0 <= obj < OBJ_PATSLOT0 + 3:
        return 0xD6000 + (obj - OBJ_PATSLOT0) * 2 * SECTOR + copy * SECTOR
    if obj == OBJ_AUTOSAVE:
        return 0xE5000 + copy * SECTOR
    return None


def head(flash, obj, copy):
    """(seq, payload) of a valid copy, else None (storage.c st_head + st_body)."""
    s = flash.get(sector_addr(obj, copy))
    if s is None:
        return None
    magic, typ, slot, seq, ln, crc, _r0, _r1, hcrc = struct.unpack_from("<IHHIIIIII", s, 0)
    if magic != ST_MAGIC or typ != obj or slot != copy or ln > PAYLOAD_MAX:
        return None
    if hcrc != zlib.crc32(s[:28]):
        return None
    pay = s[PAYLOAD_OFF:PAYLOAD_OFF + ln]
    if zlib.crc32(pay) != crc:
        return None
    return seq, pay


def current(flash, obj):
    """The newest valid copy (A on a tie; sequence compared with wrap), or None."""
    a, b = head(flash, obj, 0), head(flash, obj, 1)
    if a and b:
        d = (b[0] - a[0]) & 0xFFFFFFFF
        return (b if d and d < 0x80000000 else a) + ("B" if d and d < 0x80000000 else "A",)
    if a:
        return a + ("A",)
    if b:
        return b + ("B",)
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("file")
    args = ap.parse_args()
    flash = read_file(args.file)
    print("%s: %d sectors" % (args.file, len(flash)))
    names = {OBJ_SETTINGS: "settings", OBJ_AUTOSAVE: "autosave", OBJ_VELO: "velocity calibration"}
    for obj in range(OBJ_COUNT):
        if obj != OBJ_SETTINGS and sector_addr(obj, 0) is None:
            continue
        c = current(flash, obj)
        if c:
            label = names.get(obj) or ("patch store chunk %d" % (obj - OBJ_PATCHX0 + 6) if obj >= OBJ_PATCHX0 else
                                       "patch store chunk %d" % (obj - OBJ_PATCH0) if obj >= OBJ_PATCH0 else
                                       "pattern slots %d" % (obj - OBJ_PATSLOT0))
            print("  object %2d %-26s copy %s seq %d, %d bytes" % (obj, label, c[2], c[0], len(c[1])))


if __name__ == "__main__":
    main()
