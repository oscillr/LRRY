#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LRRY_HOTRAM (bench builds R1..R3 only): which audio functions run from on-chip RAM, and how they get there.

  hot_fns.py IN.o OUT.o LEVEL      (build.py calls hot_place(); this command line is for a look by hand)

The hypothesis (2026-10-15): the audio code runs from the flash (XIP) through a 32 KB instruction cache, and where the
linker happens to put it changes the missed halves 2-4x (bench A / D-off / C). The official M-VAVE firmware keeps all its
audio code in SRAM. These builds move the hottest functions to RAM and nothing else: the compiled code is the same.

How (and why not a section attribute in C): the JieLi clang 4 never inlines a function into a caller of another section
(tried: a two-line static helper stays a call when the caller has __attribute__((section)), and a callee with a section is
not inlined into a .text caller either). A HOT attribute would change the code it marks. So the C is
left alone: lrry.c is compiled exactly as for bench A (-ffunction-sections: a function f is section .text.f), then the
listed sections are renamed .text.f -> .hotx.f in lrry.o (the same length: the section-name bytes are edited in place;
a tail-merged name such as .rela.text.f becomes .rela.hotx.f with it, relocations follow their section by index), and
firmware/app_hot.ld links .hotx.* after the flash driver in .ram_text (the top of RAM, in direct-call reach of the flash).

The groups (the hottest audio functions, in the order they are laid out in RAM):
  1 the per-voice inner loop: the multimode filter
  2 + the effects: EQ, inserts, DIST, DUCK, voice spread, reverb ROOM / SHIM, the modulated delay
  3 + what else is hot and fits: the sine, mod, morph, PERFORM stages
Only functions that exist in firmware/src are listed; a name that is inlined everywhere has no section and is reported as missing.
The shares come from host sampling and are not the device's own cost per function.
The RAM it may use: app_hot.ld RAMCODE, 15,436 B (0x01C7C100..0x01C7FD4C), of it the flash driver 2,924 B: 12,512 B for these
(R3 uses 12,320). Other free RAM is out of a direct call's reach of the flash (below 0x01C6E6C6) or not RAM without a cache
setup L/RRY does not do (the 28 KB of D-cache ways at 0x01F28000 the vendor's SDK frees in closed code).
A function inlined everywhere on the device has no section of its own: it goes where its callers go (listed as missing).
Only functions that the audio interrupt runs are listed; the interrupt entry, USB, MIDI, the update path stay in the flash.
"""
import struct
import sys

GROUPS = {
    1: ["uf_run"],
    2: ["eq_run", "ins_swept", "track_dist", "duck_run", "mix_spread", "track_insert",
        "rev_room", "dly_mod", "fx_buses_mod"],   # (2026-12-02: SHIM is gone, rev_shim with it)
    3: ["sine_i", "osc_sine", "mod_voice", "mod_voice_add", "morph_end", "perf_flanger", "perf_drive"],
}
# The set is 12,512 B at most (RAMCODE above); elfcheck checks that it fits.
# Bisection builds (2026-10-15, after the unit's R1..R3 bench: BASE 75.0 -> 89.5 with R2's functions in RAM, 88.7 with R3's): levels
# 4..6 are R3's set (group 1..3) without the functions named here, to find which of R2's functions raise the idle load.
# The host cannot tell (all of them run every block in the bench scene: eq_run 9 x, ins_swept 2 x, rev_room / rev_shim / dly_mod 1 x a block).
# R4 = R3 minus eq_run (the biggest R2 share in the bench scene, 10.7 % of mix_block's samples, 64-bit state in memory)
# R5 = R3 minus the per-track chain (EQ, INSERT, DIST, DUCK, SPREAD)
# R6 = R3 minus the bus effects (ROOM, SHIM, the modulated delay)
WITHOUT = {
    4: ["eq_run"],
    5: ["eq_run", "ins_swept", "track_insert", "track_dist", "duck_run", "mix_spread"],
    6: ["rev_room", "dly_mod", "fx_buses_mod"],
}
# Layout bisection builds (2026-10-15, after R4..R6 showed that no single group removes the high BASE):
# R7 = ONLY group 1 (R1's functions, same addresses as in R1 and R3: group 1 comes first) in RAM, the hot block padded with zeros at its
#      end to R3's size (PAD[7] bytes, app_hot.ld _hot_pad): hot block, stack, data, pool addresses as R3's. High BASE = layout, not code.
# R8 = R3's set minus group 1 (the functions R2 and R3 added; no filter). BASE ~75 = the culprit is
#      an interaction with group 1 or the amount.
WITHOUT[7] = []
WITHOUT[8] = GROUPS[1]
ONLY = {7: [1]}                                 # level -> the groups it takes (default: 1..3)
PAD = {7: 12320}                                # level -> the hot block's size (bytes after _hot_start; R3's: 12,320 B)
OLD, NEW = b".text.", b".hotx."                # the same length: renamed in place


def names(level):
    """the functions of groups 1..level (levels 4..6: groups 1..3 without WITHOUT[level]), in group order (the order they are laid out in RAM)"""
    if level in ONLY:
        return [f for g in ONLY[level] for f in GROUPS[g]]
    top, skip = (3, WITHOUT[level]) if level in WITHOUT else (level, [])
    return [f for g in range(1, top + 1) for f in GROUPS[g] if f not in skip]


def hot_place(obj, level):
    """-> (the object with the hot functions' sections renamed, [renamed names], [names without a section])"""
    d = bytearray(obj)
    if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
        raise SystemExit("hot_fns: not a 32-bit little-endian ELF")
    shoff, = struct.unpack_from("<I", d, 32)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 46)
    sh = [struct.unpack_from("<IIIIIIIIII", d, shoff + i * shentsize) for i in range(shnum)]
    base = sh[shstrndx][4]

    def name(off):
        return bytes(d[base + off:d.index(b"\0", base + off)])
    by_name = {name(s[0]): s for s in sh}
    done, missing = [], []
    for f in names(level):
        s = by_name.get(OLD + f.encode())
        if s is None or s[1] != 1:              # SHT_PROGBITS
            missing.append(f)
            continue
        at = base + s[0]
        d[at:at + len(OLD)] = NEW
        done.append(f)
    left = {name(s[0]) for s in sh}
    if any(n.startswith(OLD) and n[len(OLD):].decode() in done for n in left):
        raise SystemExit("hot_fns: a renamed section kept its old name (a shared string?)")
    return bytes(d), done, missing


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__.strip().splitlines()[2])
        sys.exit(2)
    out, done, missing = hot_place(open(sys.argv[1], "rb").read(), int(sys.argv[3]))
    open(sys.argv[2], "wb").write(out)
    print(f"hot_fns: {len(done)} renamed .text.* -> .hotx.*; no section (inlined): {missing}")
