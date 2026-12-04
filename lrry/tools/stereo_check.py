#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""L/RRY stereo check (owner 2026-12-04, after the stereo research LRRY/research/stereo-bass-and-width_2026-12-04.md).

Every patch of tools/lrry_sounds_128.py is rendered by the host renderer (build/host/hostsim, tests/hostsim.c) with its own
effect settings (OWNFX), one C3 held 3.5 s, on the unit's real output (after STEREO WIDTH, BASS MONO and the master).
Measured over 0.05 .. 3.5 s (from the key, so a hit is in it):
  CORR   how alike left and right are: +1 the same (mono), 0 unrelated, below 0 one side upside down (phasey)
  MONO   how much level the patch loses when left and right are added to mono (dB)
Pass (the research's mark): CORR above 0 and MONO at most 3 dB.

  python3 tools/stereo_check.py            the patches as they are: the table, exit 1 on a FAIL
  python3 tools/stereo_check.py --pick     each patch's BASS MONO and WIDTH by its kind (KIND below, the owner's choice of
                                           2026-12-04): BASS MONO the kind's corner, WIDTH the highest of the kind's range
                                           (steps of 5 %) that passes; prints the values (--write puts them into the bank)
"""
import math, os, re, struct, subprocess, sys, tempfile, wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
BANK = HERE / "lrry_sounds_128.py"
SIM = Path(os.environ.get("STEREO_SIM", ROOT / "build" / "host" / "hostsim"))   # (STEREO_SIM: another build of the renderer, e.g. the bank before a change)
# BASS MONO is the unit's step (params.c N_BM): 0 OFF, 1 40, 2 50, 3 63, 4 80, 5 100, 6 125, 7 160, 8 200, 9 250, 10 315, 11 400 Hz
BM_HZ = ["OFF", 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400]
# the kinds (owner 2026-12-04, the research's table; BASS WIDTH 100 % "not up to 120 for now"): BASS MONO step, WIDTH from .. to.
# 120 Hz is no step of the unit: BASS takes 125 Hz. ARP, PLUCK and PERC are not in the research's table: they take KEYS' values.
KIND = {"BASS": (6, 100, 100), "PAD": (5, 125, 150), "KEYS": (5, 100, 130), "LEAD": (5, 100, 120), "FX": (4, 120, 160),
        "ARP": (5, 100, 130), "PLUCK": (5, 100, 130), "PERC": (5, 100, 130)}
CORR_MIN, MONO_MAX = 0.0, 3.0


def bank():
    """the bank as the build sees it: the recipe sounds, the owner's own (tools/owner_sounds.py) in their place, marked 'his'"""
    src = BANK.read_text()
    ns, on = {}, {}
    exec(compile(src, str(BANK), "exec"), ns)
    own = HERE / "owner_sounds.py"
    if own.exists():
        exec(compile(own.read_text(), str(own), "exec"), on)
    his = {o["idx"]: dict(o, his=True) for o in on.get("OWNER_SOUNDS", [])}
    return [his.get(s["idx"], s) for s in ns["SOUNDS"]], src


def render(k, bm=None, wd=None):
    env = dict(os.environ, OWNFX="1", SECS="4", NOTE="7", OCT="-1")
    if bm is not None:
        env["BM"] = str(bm)
    if wd is not None:
        env["WD"] = str(wd)
    with tempfile.NamedTemporaryFile(suffix=".wav") as f:
        subprocess.run([str(SIM), str(k), f.name], env=env, check=True, stderr=subprocess.DEVNULL)
        w = wave.open(f.name)
        n = w.getnframes()
        a = struct.unpack("<%dh" % (2 * n), w.readframes(n))
    fs = 44100
    L, R = a[2 * int(0.05 * fs)::2][: int(3.45 * fs)], a[2 * int(0.05 * fs) + 1::2][: int(3.45 * fs)]   # (from the key: a hit is over by 0.3 s)
    sl = sum(x * x for x in L); sr = sum(x * x for x in R); slr = sum(x * y for x, y in zip(L, R))
    if sl == 0 or sr == 0:
        return None
    corr = slr / math.sqrt(sl * sr)
    st = (sl + sr) / 2.0
    mono = sum(((x + y) / 2.0) ** 2 for x, y in zip(L, R))
    loss = 10 * math.log10(st / mono) if mono > 0 else 99.0
    lvl = 10 * math.log10(st / len(L) / 32768.0 ** 2)
    return corr, loss, lvl


def ok(m):
    return m is not None and m[0] > CORR_MIN and m[1] <= MONO_MAX


def main():
    if not SIM.exists():
        sys.exit(f"stereo_check: build the host renderer first ({SIM})")
    sounds, src = bank()
    pick = "--pick" in sys.argv
    bad = 0
    out = []
    print("BASS MONO / WIDTH: the patch's own (an owner's patch: from tools/owner_sounds.py)")
    print(f"{'#':>3} {'NAME':15} {'KIND':5} {'BASS MONO':>9} {'WIDTH':>5} {'CORR':>6} {'MONO':>6} {'LEVEL':>6}  " + ("NEW BASS MONO / WIDTH  CORR   MONO" if pick else "RESULT"))
    for i, s in enumerate(sounds):
        fx = s.get("fx", {})
        bm0, wd0 = fx.get("BASS MONO", 8), fx.get("WIDTH", 100)
        m0 = render(s["idx"])
        line = f"{i + 1:3} {s['name']:15} {s['cat']:5} {str(BM_HZ[bm0]):>9} {wd0:>5} " + (f"{m0[0]:6.2f} {m0[1]:6.2f} {m0[2]:6.1f}" if m0 else "  silent      ")
        if pick:                                        # (owner 2026-12-04: "I don't want my own patches to keep its saved values. I want to update those as well")
            bm, lo, hi = KIND[s["cat"]]
            best = None
            for wd in range(hi, lo - 1, -5):
                m = render(s["idx"], bm, wd)
                if ok(m):
                    best = (wd, m)
                    break
            if best is None:
                best = (lo, render(s["idx"], bm, lo))
                bad += 1
                flag = "  FAIL at the lowest"
            else:
                flag = ""
            m = best[1]
            line += f"  {str(BM_HZ[bm]):>5} Hz / {best[0]:3} %   {m[0]:5.2f} {m[1]:6.2f}{flag}"
            out.append((s["name"], bm, best[0], bool(s.get("his"))))
        else:
            f = not ok(m0)
            bad += f
            line += ("  FAIL" if f else "  ok") + ("  (his)" if s.get("his") else "")
        print(line, flush=True)
    if pick and "--write" in sys.argv:
        own = HERE / "owner_sounds.py"
        osrc = own.read_text()
        for name, bm, wd, his in out:
            if his:                                     # his own patch (tools/owner_sounds.py): BASS MONO and WIDTH set, or added when his save left them at the default
                m = re.search(r"(dict\(idx=\d+, name='" + re.escape(name) + r"',.*?fx=\{)([^}]*)(\})", osrc, re.S)
                if not m:
                    sys.exit(f"stereo_check: {name}: not found in owner_sounds.py")
                body = m.group(2)
                for key, v in (("BASS MONO", bm), ("WIDTH", wd)):
                    body, n = re.subn(r"'" + key + r"': \d+", f"'{key}': {v}", body)
                    if not n:
                        body += f", '{key}': {v}"
                osrc = osrc[:m.start(2)] + body + osrc[m.end(2):]
                continue
            pat = re.compile(r"(dict\(idx=\d+, name='" + re.escape(name) + r"',.*?fx=\{[^}]*?'BASS MONO': )(\d+)(, 'WIDTH': )(\d+)", re.S)
            src, n = pat.subn(lambda mm: f"{mm.group(1)}{bm}{mm.group(3)}{wd}", src, count=1)
            if n != 1:
                sys.exit(f"stereo_check: {name}: BASS MONO / WIDTH not found in the bank")
        BANK.write_text(src)
        own.write_text(osrc)
        print(f"written: {len(out)} patches into {BANK.name}")
    print(f"{bad} FAIL")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
