#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LRRY-REF: the reference bench set (owner 2026-11-27: "make some that you can take out again and again to see if we change something,
then how does that compare ... a mix of both" real and random, "purposely intense stressing patches", the octopus test "fast and slow and
different speed"). The same 28 tests every time, so a change is judged better or worse on the same ground. About 6 minutes on the unit.

  python3 tools/gen_ref_suite.py      -> tools/bench_suites/LRRY-REF.txt (and REF_<name>_values.txt beside it: each made patch in full)

Every test: a chord of 2 or 3 keys, then the octopus at mixed speeds while it sounds:
  slow   MULTI CUTOFF (CC 74) and RESONANCE (CC 71) over 4.6 s
  medium DIRT A DRIVE (CC 26) up and down over 1.2 s each
  fast   TWIN CUTOFF (CC 21) back and forth every 0.3 s, PAN (CC 10) every 0.5 s
  MORPH  (CC 70) a slow sweep, then jumps (0 -> 127 -> 0 in 10 ms each)
  wheel  up and back
Made patches (stress and random) load #14 BABEL VINE first and set their values over it (the values files list them).
"""
import importlib.util
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("gen_random_suite", HERE / "gen_random_suite.py")
grs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(grs)

REAL = [(14, "BABEL VINE"), (126, "NIGHTSHADE"), (17, "PANOPTICON"), (96, "POCKET FROG"), (27, "MOTH FUNERAL"), (62, "UNDERTOW")]
RANDOM_SEEDS = [2611, 2633, 2659, 2671]
NOTES = ["C3", "E3", "G3", "B3", "D4", "F4", "A4", "C5"]
KEYS = (2, 3)

# matrix slot k (0..7): source id, destination id, amount at 49 + 3k, 50 + 3k, 51 + 3k
def mx(routes):
    p = {}
    for k, (src, dst, amt) in enumerate(routes):
        p[49 + 3 * k], p[50 + 3 * k], p[51 + 3 * k] = src, dst, amt
    return p

PANS = {160: -50, 169: 50, 190: -30, 175: 40, 178: -40, 180: -45, 181: 45, 183: -35, 187: 35}   # every stage pan off centre
EVERYTHING = {
    156: 5, 159: 127, 163: 127, 165: 5, 168: 110, 172: 127,      # OSC 1 and OSC 2: SUPER, the most saws
    134: 100, 174: 60, 177: 70,                                    # SUB, NOISE, RING
    45: 60, 46: 110, 47: 40, 48: 2,                                # MULTI FILTER: 24 dB, high RESONANCE, a mixed MODE
    96: 80, 97: 80, 182: 3, 185: 4,                                # DIRT A and B with DRY
    99: 47, 98: 57,                                                # ANALOG WARMTH, ANALOG DRIFT at their highest patch values
    34: 100, 35: 100, 36: 100,                                     # CHORUS, DELAY, REVERB MIX
    128: 8,                                                        # LAYOUT FOUR (the dearest)
    37: 0,                                                         # VOICE POLY
}
STRESS = {
    "STRESS ALL": {**EVERYTHING, **PANS, 43: 5, 106: 60, 25: 110, 26: 80,                       # TWIN LADDER, high RES 2
                   **mx([(1, 2, 50), (12, 51, -50), (14, 5, 63), (2, 38, 40), (1, 1, 10), (12, 5, -63), (14, 2, 30), (2, 51, 40)])},
    "STRESS COMB": {**EVERYTHING, 43: 6, 106: 0, 25: 120, 26: 60, 1: 0, 3: 127,                  # TWIN COMB, high FEEDBACK, a fast attack
                    **mx([(12, 51, 40), (1, 2, 40)])},
    "STRESS MOD": {**EVERYTHING, **PANS, 43: 2, 106: 40, 25: 90, 9: 120, 77: 110, 10: 4, 78: 4,  # TWIN BP, fast S&H LFOs on everything
                   **mx([(1, 2, 63), (12, 51, -63), (1, 5, 63), (12, 38, 50), (14, 2, -40), (1, 1, 20), (12, 5, -63), (2, 51, 63)])},
    "STRESS LIGHT FX": {**EVERYTHING, 43: 0, 182: 0, 185: 0, 96: 0, 97: 0, 156: 0, 165: 0, 128: 0},   # a plain voice, every effect and the master stages on: core 0's side
}


def octopus(k):
    return ["at 0.0  chord " + " ".join(NOTES[:k]) + " vel 100",
            "at 0.2  cc 74 20 120 over 4.6", "at 0.2  cc 71 10 110 over 4.6",
            "at 0.3  cc 26 0 127 over 1.2", "at 1.52  cc 26 127 0 over 1.18", "at 2.72  cc 26 0 127 over 1.18",
            *[f"at {0.4 + 0.3 * i:.1f}  cc 21 {100 if i % 2 == 0 else 20} {20 if i % 2 == 0 else 100} over 0.28" for i in range(15)],
            *[f"at {0.5 + 0.5 * i:.1f}  cc 10 {0 if i % 2 == 0 else 127} {127 if i % 2 == 0 else 0} over 0.48" for i in range(9)],
            "at 0.2  cc 70 0 127 over 2.0", "at 2.4  cc 70 127 0 over 0.01", "at 3.0  cc 70 0 127 over 0.01", "at 3.6  cc 70 127 0 over 0.01",
            "at 1.0  wheel 0 127 over 1.0", "at 2.1  wheel 127 0 over 1.0",
            "at 5.0  release", "tail 1", "measure 0.0 6.0", "expect report"]


def main():
    out = ["# LRRY-REF (tools/gen_ref_suite.py, 2026-11-27): the reference set, the same every run. Read per test: missed halves, peak, clicks; compare runs test by test.",
           "suite LRRY-REF", ""]
    made = {**STRESS, **{f"RANDOM {s}": grs.random_patch(s) for s in RANDOM_SEEDS}}
    for num, name in REAL:
        for k in KEYS:
            out += [f"test R{num:03d}_{k}  #{num} {name}, {k} keys, octopus at mixed speeds", f'load patch 1 #{num:02d} "{name}"', "tune core1 on", *octopus(k), ""]
    for name, vals in made.items():
        tag = name.replace(" ", "_")
        (HERE / "bench_suites" / f"REF_{tag}_values.txt").write_text(f"# {name} (LRRY-REF): id value, set over #14 BABEL VINE\n" + "".join(f"{i} {v}\n" for i, v in sorted(vals.items())))
        for k in KEYS:
            out += [f"test {tag}_{k}  {name}, {k} keys, octopus at mixed speeds", 'load patch 1 #14 "BABEL VINE"', *[f"set 1 {i} {v}" for i, v in sorted(vals.items())],
                    "tune core1 on", *octopus(k), ""]
    (HERE / "bench_suites" / "LRRY-REF.txt").write_text("\n".join(out) + "\n")
    print("LRRY-REF:", (len(REAL) + len(made)) * len(KEYS), "tests")


if __name__ == "__main__":
    main()
