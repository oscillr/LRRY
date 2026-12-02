#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""L/RRY sounds: validate tools/lrry_sounds_128.py (the 128 sounds of every build) and write build/gen/lrry_sounds.h.

    tools/gen_lrry_sounds.py build/gen/lrry_sounds.h      (tools/build.py generate(), LRRY/gen_only.py)
    tools/gen_lrry_sounds.py --check                       (validate and print the table only)

A sound is a SPARSE list of (parameter, value) pairs on top of INIT: the part parameters' defaults (params.c TP)
and the extension slots' (params.c XTP). The names an author writes are resolved here, from the sources:
  - the P_ ids of core.h without the P_ (ATK DEC SUS REL TRIM GLIDE VOICE CHOR DLY REV FTYPE E2FLT L2PIT ...);
  - the aliases in ALIAS below (ENV2 FLT, LFO2 RATE, ARP MODE, ...);
  - the extension slots' names (X_O1LVL ...);
  - MOD1..MOD12: a matrix slot (12 since 2026-12-01), (SRC, DST, AMT) with N_MSRC / N_MDST names.
Values: an int (range-checked against TP / the EDIT table), or a value name of that parameter (SAW, LP, LEG, UPDN, 1/16).
Errors (unknown name, value out of range, unknown value name, a parameter twice, a track-only parameter, MODW in the
matrix, a name over 12 characters, a bad category, indices not 0..n-1) stop the build.

End B (morph.c morph_rebase_part): 'bamt' (the AMOUNT %, default by category: CAT_BAMT) and 'bseed' (1..65535, chosen by
tests/sound_audit.c SOUND_BSEED=1 so End B keeps A's loudness and roughly its brightness; absent: the hash of idx).
End B AS VALUES (owner 2026-10-29, DUELL's rule, ported 2026-11-24: "a pre-loaded patch carries its End B exactly like a saved patch"): 'bend' {label: End B value},
every value where End B differs from the Original, absolute; a label is the P_ name without P_ (CUT, M1AMT) or an extension slot's X_ name (X_SUBLVL).
With 'bend', 'bamt' is the patch's AMOUNT knob exactly (0..100) and the sound loads that End B (morph.c morph_rebase_part); without it, End B is rolled from the seed.
Packed as a saved patch packs it (up_xb.h END B section: AMOUNT + 1, the 24-byte bitmap, a byte value + 64 each) into DS_ENDB / DS_ENDB_AT.

Output (firmware/src/sounds.c reads it): DS_PAIR (2 bytes a pair), DS_SOUNDS (sound k is DS_SOUNDS[k], k = its 'idx', the
identity favourites and the End B seed use), DS_LIST (the browse order: category, then name).
"""
import importlib.util
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"

ALIAS = {
    "ENV2 ATK": "E2ATK", "ENV2 DEC": "E2DEC", "ENV2 SUS": "E2SUS", "ENV2 REL": "E2REL",
    "ENV2 FLT": "E2FLT", "ENV2 SHP": "E2SHP",
    "AMP FLT": "ED_FLT", "AMP PIT": "ED_PIT", "AMP SHP": "ED_SHP",
    "LFO RATE": "LRATE", "LFO WAVE": "LWAVE", "LFO PHS": "LPHASE", "LFO FADE": "LFADE",
    "LFO TRIG": "LTRIG", "LFO POL": "LPOL", "LFO PIT": "LD_PIT", "LFO FLT": "LD_FLT", "LFO SHP": "LD_SHP", "LFO AMP": "LD_AMP",
    "LFO2 RATE": "L2RATE", "LFO2 WAVE": "L2WAVE", "LFO2 PHS": "L2PHASE", "LFO2 FADE": "L2FADE",
    "LFO2 SYNC": "L2SYNC", "LFO2 TRIG": "L2TRIG", "LFO2 POL": "L2POL",
    "LFO2 PIT": "L2PIT", "LFO2 FLT": "L2FLT", "LFO2 SHP": "L2SHP",
    "ARP MODE": "AMODE", "ARP RATE": "ARATE", "ARP OCT": "AOCT", "ARP GATE": "AGATE", "ARP SWING": "ASWING",
    "ARP PROB": "APROB", "ARP HOLD": "AHOLD", "ARP ORDER": "AORDER",
    "SAT": "DIST", "DST": "DIST", "CHO": "CHOR", "INSERT": "ITYPE", "INS A": "IA", "INS B": "IB", "INS C": "IC", "INS MIX": "IMIX",
    "UF CUT": "FREEA", "UF RES": "FREEB", "UF MODE": "FREEC", "UF SLOPE": "FREED",   # L/RRY 0.2.9: the multimode filter's CUT (0..82, 82 open: the default), RES, MODE
                                                # (0 LP .. 64 BP .. 127 HP), SLOPE (1 12 dB, 2 24 dB)
    "STEREO SPRD": "SPRD", "REVERB": "REV",
}
# a sound load leaves these to the track (ui.c param_kept), so a sound may not set them (0.2.19: nor the MIXER LEVEL, P_LEVEL: it is the player's);
# TRIM (the PATCH TRIM, its loudness), the arp (AMODE.. AORDER) and the chord keys (CHRD VOIC) are the exceptions: a unit sound sets its trim
# and may lend the arp and the keys (ui.c ds_arp, ds_keys)
TRACK_ONLY = {"LEVEL", "PAN", "MUTE", "QUANT", "SLEN", "SDIV", "SSWING", "SGATE", "SQNT"}   # (L/RRY 1.1, owner 2026-10-27: TRANS, the TRANSPOSE, is the sound's now: a sound may set it; ROOT and SCALE are the instrument's, no ids: 25 and 26 are the TWIN FILTER's RES 2 and DRIVE)
KEY_IDS = ["CHRD", "VOIC"]               # lent like the arp (ui.c ds_keys): a pad may set chord keys. No SCALE: the scale is the instrument's (core.h)
ARP_IDS = ["AMODE", "ARATE", "AOCT", "AGATE", "ASWING", "APROB", "AHOLD", "AORDER"]
CATS = ["BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"]
BROWSE = ["PAD", "FX", "KEYS", "PLUCK", "ARP", "LEAD", "BASS", "PERC", "OTHER"]   # (ARP after PLUCK: owner 2026-11-24, the new category) the PATCHES list order (owner 2026-11-21: start with the pads and effects that show the stereo field, not BASS and LEAD); CATS stays the category numbers
MAX_PAIRS = 132   # 2026-12-01 (owner: 12 matrix slots, 4 more routes = 12 more pairs): was 120. 2026-11-27 (owner: swap End A and End B of #15 MILK TEETH and #36 CURFEW: the rolled End B as End A sets ~115 values): was 96. 2026-11-22 (owner: the close sounds revised with more modulation and settings): was 84. 2026-11-22 (owner: all 8 matrix slots filled on every sound): was 72. 2026-11-13 (owner: the sounds get send effects): was 64, which left 31 of the 128 no room for even one send level. It is this file's guard, not the
                 # instrument's: sounds.c counts a sound's pairs in a byte, and the patch store reserves PT_WORST (every parameter off its default, upreset.c), so the
                 # promise that any 128 patches are always storable does not depend on it. 8 more pairs over 128 sounds is about 600 B of flash.
# the patch's effect settings (owner 2026-11-22: "effects saved with the patch"; core.h FXP_ID, the same order): a sound's 'fx' dict, key -> a value or a
# value name; a key it leaves out is the power-on setting (params.c GP: lo, hi and default here must match it; tests check the bank against the firmware)
FX = [("CHO RATE", None, 0, 127, 40), ("CHO DEPTH", None, 0, 127, 60),
      ("DLY MODE", "N_DMODE", 0, 3, 0), ("DLY TIME", "N_DIV", 0, None, 1), ("DLY FDBK", None, 0, 120, 60), ("DLY COLOR", None, 0, 127, 70),
      ("DLY SPREAD", None, 0, 100, 100), ("DLY MRATE", None, 0, 80, 44), ("DLY MDEPTH", None, 0, 100, 0), ("DLY MIX", None, 0, 255, 90),
      ("REV TYPE", "N_RTYPE", 0, 5, 2), ("REV SIZE", None, 0, 127, 90), ("REV DAMP", None, 0, 127, 60), ("REV LOCUT", None, 0, 127, 75),
      ("REV PITCH", "N_SHP", 0, 1, 0), ("REV MOD", None, 0, 100, 0),
      ("BASS MONO", None, 0, 11, 8), ("WIDTH", None, 0, 200, 100)]
SOUNDS_FILE = Path(__file__).resolve().parent / "lrry_sounds_128.py"   # the bank of every build: the 128 user sounds (no second set in the image)
# a unit sound's End B AMOUNT (%) by category (owner, 2026-10-11): conventional sounds move a little, pads (drones too)
# and effects more. A sound's own 'bamt' overrides it (by a small step, the reason in its recipe comment)
CAT_BAMT = {"BASS": 7, "KEYS": 11, "PLUCK": 11, "PERC": 11, "LEAD": 17, "PAD": 27, "FX": 31, "OTHER": 17, "ARP": 17}


def die(msg):
    raise SystemExit(f"gen_lrry_sounds: {msg}")


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"//[^\n]*", " ", s)


def name_arrays(text):
    """static const char *const N_X[] = {"A", "B", ...}; -> {N_X: [..]} (0-terminated lists end at the 0)"""
    out = {}
    for m in re.finditer(r"static const char \*const (\w+)\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S):
        body = strip_comments(m.group(2))
        if "#" in body:
            continue
        out[m.group(1)] = [x.replace("\\n", " ") for x in re.findall(r'"((?:[^"\\]|\\.)*)"', body)]   # (L/RRY 1.1: a shown name may break at a line: SOFT\nCLIP is SOFT CLIP)
    return out


def parse_ids():
    core = strip_comments((SRC / "core.h").read_text())
    m = re.search(r"enum\s*\{\s*P_LEVEL\b(.*?)P_COUNT", core, re.S)
    if not m:
        die("core.h: the P_ enum not found")
    ids = ["P_LEVEL"] + re.findall(r"\b(P_\w+)\b", m.group(1))
    return {n: i for i, n in enumerate(ids)}


XW_BASE = 128           # ext.h: the extension slots' wide ids (a pair of a unit sound names one as 128 + slot)
XGROUP = {"ROUTE": "TWIN", "LINK": "TWIN", "KTRK2": "TWIN", "ENV2": "TWIN", "LFO1": "TWIN", "LFO2": "TWIN",
          "SUBLVL": "SUB", "SUBOCT": "SUB", "SUBWAVE": "SUB", "SUBBAL": "SUB",
          "CYMODE": "CYCLE", "CYRISE": "CYCLE", "CYFALL": "CYCLE", "CYCURVE": "CYCLE", "CYSYNC": "CYCLE",
          # L/RRY 1.1: the DEST cards, the LFO LEVELs (ext.h X15..X26; X27 is STRUM, item 144: a chord-key setting, no sound sets it)
          "EDBDRV": "AMPENV", "E2BLD": "FILTERENV", "E2DADRV": "FILTERENV", "E2RES": "FILTERENV",   # (L/RRY phase 51: X15 AMP ENV to DIRT B DRIVE, X17 FILTER ENV to DIRT A DRIVE, X23 LFO 2 to MULTI FILTER PAN)
          "CYCUT2": "CYCLE", "CYPAN": "CYCLE", "CYPIT": "CYCLE", "L2RES2": "LFO2", "L2FAPAN": "LFO2", "L2BLD": "LFO2",
          "LFO1LVL": "LFO1", "LFO2LVL": "LFO2",
          "STRUM": "CHORD"}       # (item 144: X27, the CHORD page's STRUM; no sound sets it)
# L/RRY phase 4.3a: X28..X63, the stereo voice's slots (no sound sets them yet; the groups only name them)
XGROUP.update({f"O{o}{n}": f"OSC{o}" for o in (1, 2) for n in ("MODEL", "COARSE", "FINE", "LVL", "PAN", "BAL", "P1", "P2", "P3")})
XGROUP.update({"NZLVL": "NOISE", "NZPAN": "NOISE", "NZBAL": "NOISE", "RGLVL": "RING", "RGPAN": "RING", "RGBAL": "RING",
               "FAPAN": "FILTERA", "FBPAN": "FILTERB", "DATYPE": "DIRTA", "DAPAN": "DIRTA", "DALVL": "DIRTA",
               "DBTYPE": "DIRTB", "DBDRV": "DIRTB", "DBPAN": "DIRTB", "DBLVL": "DIRTB", "E2PIT": "FILTERENV", "SUBPAN": "SUB", "RETIRED63": "RETIRED"})   # (phase 50: X62 SUB PAN, X63 retired; were OUTPUT MID, SIDE)


def parse_xtp(names):
    """ext.h X_* enum and params.c XTP[]: {name: (wide id, label, lo, hi, default, names)} for each extension slot. A unit sound writes a slot as
    its enum name (X_SUBLVL), as "<group> <label>" (TWIN LINK, SUB LEVEL, SUB WAVE, CYCLE MODE, CYCLE SYNC ..) or, when no other name takes it, as the label (LINK, KTRK2, RISE)"""
    ext = strip_comments((SRC / "ext.h").read_text())
    m = re.search(r"enum\s*\{\s*(X_ROUTE.*?)\}", ext, re.S)
    if not m:
        die("ext.h: the X_ enum not found")
    slots = re.findall(r"\b(X_\w+)\b", m.group(1))
    text = (SRC / "params.c").read_text()
    body = text[text.index("static const param_desc_t XTP[NX]"):]
    body = body[:body.index("\n};")]
    out = {}
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*PD\(\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\)", body):
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        k = slots.index(m.group(1))
        n = names[m.group(3)]
        out[m.group(1)] = (XW_BASE + k, m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):   # the brace form (none today; the KEY OFFSET had it)
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    if len(out) != len(XGROUP):
        die(f"params.c XTP[]: {len(out)} slots read, {len(XGROUP)} expected")
    return out


XB_BM, XB_BV_MAX = 24, 156   # up_xb.h: the END B bitmap's bytes (wide ids 0..191), the most values End B can differ in


def bend_labels(ids, xtp):
    """{wide id: label} for 'bend': a P_ id by its name without P_ (the last name the id has, as tools/import_owner_edits.py names it), an extension slot by its X_ name"""
    out = {}
    for n, i in ids.items():
        if n.startswith("P_") and 0 <= i < 127:
            out[i] = n[2:]
    for xn, (wid, *_r) in xtp.items():
        out[wid] = xn
    return out


def xtp_names(xtp):
    """every spelling of a slot -> its enum name"""
    out = {}
    for xn, (wid, label, lo, hi, df, nl) in xtp.items():
        grp = XGROUP[xn[2:]]
        out[xn] = xn
        out[f"{grp} {label}"] = xn
        out.setdefault(label, xn)
    return out


_CORE_DEFINES = None


def core_defines():
    """core.h's plain number #defines (NAME 123 or 123u): what a params.c default may be written as"""
    global _CORE_DEFINES
    if _CORE_DEFINES is None:
        _CORE_DEFINES = {m.group(1): int(m.group(2)) for m in re.finditer(r"^#define\s+(\w+)\s+(-?\d+)u?\b", (SRC / "core.h").read_text(), re.M)}
    return _CORE_DEFINES


def parse_tp(ids):
    """params.c TP[]: {P_id: (label, lo, hi, default, names or None)}"""
    text = (SRC / "params.c").read_text()
    names = name_arrays(text)
    tp = {}
    body = text[text.index("static const param_desc_t TP[P_COUNT]"):]
    body = body[:body.index("\n};")]
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PD\(\"([^\"]*)\",\s*\w+,\s*(-?\w+),\s*(-?\w+),\s*(-?\w+)\)", body):
        def num(x):
            try:
                return int(x)
            except ValueError:
                v = {"NSTEP": 64, "UF_STEPS": 82, "UF_HP": 127}.get(x)
                return v if v is not None else core_defines().get(x)   # (2026-11-27: a default written as a core.h name, AW_DEF for ANALOG WARMTH: it read as None, and the owner import dropped his WARMTH)
        tp[m.group(1)] = (m.group(2), num(m.group(3)), num(m.group(4)), num(m.group(5)), None)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        n = names[m.group(3)]
        tp[m.group(1)] = (m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):
        tp[m.group(1)] = (m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for k in range(1, 13):   # (owner 2026-12-01: 12 slots)
        tp[f"P_M{k}SRC"] = (f"SRC{k}", 0, len(names["N_MSRC"]) - 1, 0, names["N_MSRC"])
        tp[f"P_M{k}DST"] = (f"DST{k}", 0, len(names["N_MDST"]) - 1, 0, names["N_MDST"])
        tp[f"P_M{k}AMT"] = (f"AMT{k}", -64, 63, 0, None)
    return tp, names


def parse_cats():
    text = strip_comments((SRC / "category.c").read_text())
    m = re.search(r"enum\s*\{\s*(CAT_NONE.*?)\}", text, re.S)
    lst = [x.strip() for x in m.group(1).split(",") if x.strip()]
    return {n[4:]: i for i, n in enumerate(lst) if n != "CAT_N"}


def load_data(path):
    spec = importlib.util.spec_from_file_location("lrry_sounds", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def with_owner(sounds, path=None):
    """L/RRY 0.2.24: the owner's own edits of sounds (docs/OWNER_REFINE.md). tools/owner_sounds.py, written by
    tools/import_owner_edits.py from what his unit saved, holds OWNER_SOUNDS: sound dicts in lrry_sounds_128.py's form; each replaces the
    sound of the same idx here, whole (its name, category, every value, End B). lrry_sounds.py keeps the recipes; the
    overlay is what the build sounds like. Absent: the list as it is. The result is what every consumer of the unit's list sees."""
    path = path or Path(__file__).resolve().parent / "owner_sounds.py"
    if not path.exists():
        return list(sounds)
    own = load_data(path).OWNER_SOUNDS
    by = {s["idx"]: s for s in sounds}
    out = list(sounds)
    for o in own:
        key = o.get("idx")
        if key not in by:
            die(f"owner_sounds.py: {o.get('name', '?')}: no sound {key} to replace")
        out[out.index(by[key])] = o
    return out


def resolve_value(where, label, v, lo, hi, names):
    if isinstance(v, bool):
        v = int(v)
    if isinstance(v, str):
        if not names or v not in names:
            die(f"{where}: {label}: no value named {v!r}" + (f" (one of {', '.join(names)})" if names else ""))
        v = names.index(v)
    if not isinstance(v, int):
        die(f"{where}: {label}: value {v!r} is not an int or a value name")
    if lo is None or hi is None:
        die(f"{where}: {label}: the range could not be read from the sources: cannot validate")
    if not lo <= v <= hi:
        die(f"{where}: {label}: {v} out of range {lo}..{hi}")
    if not -128 <= v <= 127:
        die(f"{where}: {label}: {v} does not fit a byte")
    return v


def build(data):
    ids = parse_ids()
    tp, names = parse_tp(ids)
    xtp = parse_xtp(names)
    xnames = xtp_names(xtp)
    cats = parse_cats()
    sounds = []
    seen = {}
    for n, s in enumerate(data.SOUNDS if getattr(data, "NO_OWNER", False) else with_owner(data.SOUNDS)):
        where = f"sound {n} ({s.get('name', '?')})"
        for key in ("idx", "name", "cat", "p"):
            if key not in s:
                die(f"{where}: no '{key}'")
        if not any(k in s["p"] for k in ("X_SUBBAL", "SUBBAL", "SUB BAL")):   # (owner 2026-11-29: the SUB BUS's new default is the middle, the patches stay as they are: bus A, -64)
            s = dict(s, p=dict(s["p"], X_SUBBAL=-64))
        unknown = set(s) - {"idx", "name", "cat", "p", "mono", "recipe", "bamt", "bseed", "fx", "bend"}
        if unknown:
            die(f"{where}: unknown keys {sorted(unknown)}")
        name = s["name"]
        if not 0 < len(name) <= 12 or not all(32 <= ord(c) < 127 for c in name) or '"' in name or "\\" in name:
            die(f"{where}: the name must be 1..12 plain characters")
        if s["cat"] not in CATS:
            die(f"{where}: category {s['cat']!r} not one of {CATS}")
        pairs = {}

        def put(pid, v, label):
            if pid in pairs:
                die(f"{where}: {label} set twice")
            pairs[pid] = v

        for label, v in s["p"].items():
            if re.fullmatch(r"M([1-9]|1[0-2])DST", label) and v in (5, "PAN"):
                die(f"{where}: {label}: no patch routes to PATCH PAN (owner 2026-12-02: \"we should never use it in any patch as a target\"): route to a source's pan")
            m = re.fullmatch(r"MOD([1-9]|1[0-2])", label)
            if m:
                k = int(m.group(1))
                if not (isinstance(v, tuple) and len(v) == 3):
                    die(f"{where}: {label} must be (SRC, DST, AMT)")
                src, dst, amt = v
                if dst == "PAN":
                    die(f"{where}: {label}: no patch routes to PATCH PAN (owner 2026-12-02: \"we should never use it in any patch as a target\"): route to a source's pan")
                if src == "MODW":
                    die(f"{where}: {label}: MODW moves the MORPH fader now: no MODW routes in sounds")
                put(ids[f"P_M{k}SRC"], resolve_value(where, label + " SRC", src, *tp[f"P_M{k}SRC"][1:3],
                                                     names["N_MSRC"]), label)
                put(ids[f"P_M{k}DST"], resolve_value(where, label + " DST", dst, *tp[f"P_M{k}DST"][1:3],
                                                     names["N_MDST"]), label)
                put(ids[f"P_M{k}AMT"], resolve_value(where, label + " AMT", amt, -64, 63, None), label)
                continue
            if label in xnames and f"P_{ALIAS.get(label, label)}" not in ids:   # an extension slot (ext.h): wide id 128 + slot
                wid, xl, lo, hi, df, nl = xtp[xnames[label]]
                if xnames[label] in ("X_E2BLD", "X_E2DADRV", "X_E2RES") and v:   # (owner 2026-11-23: FILTER ENV DEST lost these cards: a matrix route ENV2 > FBLND / FDRV / FRES instead)
                    die(f"{where}: {label!r} has no card since 2026-11-23: write a MODn ('ENV2', 'FBLND' / 'FDRV' / 'FRES', amount)")
                rv = resolve_value(where, label, v, lo, hi, nl)
                if rv != df:                                  # (2026-11-22: a value at its default is INIT's: no pair, sound-identical)
                    put(wid, rv, label)
                continue
            pname = "P_" + ALIAS.get(label, label)
            if pname not in ids or re.fullmatch(r"P_E\d", pname):
                die(f"{where}: unknown parameter {label!r}")
            if pname not in tp or tp[pname][1] == tp[pname][2] == 0 and tp[pname][0] == "-":
                die(f"{where}: {label!r} is a free / retired id")
            if pname[2:] in TRACK_ONLY:
                die(f"{where}: {label!r} belongs to the track (ui.c param_kept): a sound does not set it")
            lab, lo, hi, df, nl = tp[pname]
            rv = resolve_value(where, label, v, lo, hi, nl)
            if rv != df or pname in ("P_KTRK", "P_VOICE"):   # (2026-11-22: a value at its default is INIT's: no pair; KEY TRK and VOICE stay explicit, see below)
                put(ids[pname], rv, label)
        if s.get("mono"):
            vid = ids["P_VOICE"]
            if vid not in pairs:
                pairs[vid] = names["N_VOICE"].index("LEG")      # as the old presets' mono flag: LEGATO
        if (s["cat"] in ("BASS", "PERC") or "KICK" in name) and ids["P_KTRK"] not in pairs:
            pairs[ids["P_KTRK"]] = 0       # 0.2.22: KEY TRK defaults to +51 %; a bass, kick or percussion hit must not close its low notes: explicit 0
        if s["cat"] in ("BASS", "LEAD") and ids["P_BGUARD"] not in pairs:
            pairs[ids["P_BGUARD"]] = 1     # (owner 2026-12-02: "Bass Guard it's called. Default on for leads and basses."): ON in every LEAD and BASS patch, OFF (the default) in the others
        # 0.2.24 (owner): the matrix stays PACKED: a sound's used slots (SRC not OFF) move up in their order, the rest is left out
        # (sound-identical: the firmware sums the slots in slot order; it packs a sound with gaps as it loads anyway, mod.c mod_compact)
        slots = []
        for k in range(1, 13):   # (owner 2026-12-01: 12 slots)
            ks, kd, ka = ids[f"P_M{k}SRC"], ids[f"P_M{k}DST"], ids[f"P_M{k}AMT"]
            if pairs.get(ks, 0):
                slots.append((pairs[ks], pairs.get(kd), pairs.get(ka)))
            for i in (ks, kd, ka):
                pairs.pop(i, None)
        for i, (src, dst, amt) in enumerate(slots):
            k = i + 1
            pairs[ids[f"P_M{k}SRC"]] = src
            if dst is not None:
                pairs[ids[f"P_M{k}DST"]] = dst
            if amt:                                           # (2026-11-22: an AMOUNT of 0, a filled slot that does not move yet, is the default: no pair)
                pairs[ids[f"P_M{k}AMT"]] = amt
        if len(pairs) > MAX_PAIRS:
            die(f"{where}: {len(pairs)} pairs, at most {MAX_PAIRS}")
        idx = s["idx"]
        if idx in seen:
            die(f"{where}: idx {idx} also used by {seen[idx]}")
        seen[idx] = name
        arp = any(ids["P_" + a] in pairs for a in ARP_IDS)
        keys = any(ids["P_" + a] in pairs for a in KEY_IDS)
        bamt, bseed = s.get("bamt", CAT_BAMT[s["cat"]]), s.get("bseed", 0)
        if not isinstance(bamt, int) or isinstance(bamt, bool) or not (0 <= bamt <= 100 if "bend" in s else 1 <= bamt <= 40):
            die(f"{where}: bamt {bamt!r}: the End B AMOUNT is 1..40 (%); 0..100 for a sound with 'bend' (the AMOUNT knob exactly)")
        endb = None
        if "bend" in s:                                   # End B as exact values (owner 2026-10-29): the END B section of a saved patch, byte for byte
            if not isinstance(s["bend"], dict):
                die(f"{where}: bend: a dict {{label: value}}")
            wl = bend_labels(ids, xtp)
            lw = {v: k for k, v in wl.items()}
            got = {}
            for label, v in s["bend"].items():
                if label not in lw:
                    die(f"{where}: bend: unknown value {label!r}")
                if not isinstance(v, int) or isinstance(v, bool) or not -64 <= v <= 127:
                    die(f"{where}: bend: {label}: {v!r} is not an int in -64..127")
                got[lw[label]] = v
            if len(got) > XB_BV_MAX:
                die(f"{where}: bend: {len(got)} values, at most {XB_BV_MAX}")
            bm = [0] * XB_BM
            for wid in got:
                bm[wid >> 3] |= 1 << (wid & 7)
            endb = [bamt + 1] + bm + [got[w] + 64 for w in sorted(got)]
        if not isinstance(bseed, int) or isinstance(bseed, bool) or not 0 <= bseed <= 65535:
            die(f"{where}: bseed {bseed!r}: 1..65535 (0 / absent: the hash of idx)")
        fxd = s.get("fx", {})
        if not isinstance(fxd, dict) or set(fxd) - {k for k, *_ in FX}:
            die(f"{where}: fx: unknown keys {sorted(set(fxd) - {k for k, *_ in FX}) if isinstance(fxd, dict) else fxd!r}")
        fxv = []
        for key, nl, lo, hi, df in FX:
            nm = names[nl] if nl else None
            v = fxd.get(key, df)
            if hi is not None and hi > 127:                   # (WIDTH reaches 200: a byte 0..255 in DS_FX, past resolve_value's signed byte)
                if not isinstance(v, int) or isinstance(v, bool) or not lo <= v <= hi or (key == "DLY MIX" and 127 < v < 255):   # (DLY MIX 255: core.h FX_CHAIN, the sound's CHOR / DLY / REV are the chain's MIXes already, as the unit saves them; 0..127: an older sound, its sends converted at load)
                    die(f"{where}: fx {key}: {v!r} out of range {lo}..{hi}")
                fxv.append(v)
                continue
            fxv.append(resolve_value(where, "fx " + key, v, lo, len(nm) - 1 if hi is None else hi, nm))
        sounds.append({"fx": fxv, "idx": idx, "name": name, "cat": s["cat"], "mono": bool(s.get("mono")), "arp": arp,
                       "keys": keys, "pairs": sorted(pairs.items()), "recipe": s.get("recipe", ""), "bamt": bamt,
                       "bseed": bseed, "endb": endb})
    got = sorted(x["idx"] for x in sounds)
    if got != list(range(len(got))):
        die(f"idx must be 0..{len(got) - 1}, got {got}")
    if len(sounds) > 255:
        die("more than 255 sounds: widen DS_LIST")
    sounds.sort(key=lambda x: x["idx"])
    lst = list(range(len(sounds)))   # (owner 2026-11-25: "let's mix up the patches, and we can filter them with a category filter": the whole bank in one random order, the file's; PATCHES > TYPE filters by category. Was grouped by category in BROWSE order)
    idname = {v: k for k, v in ids.items()}
    for xn, (wid, *_rest) in xtp.items():
        idname[wid] = f"XW_BASE + {xn}"
    return sounds, lst, cats, idname


def emit(path, sounds, lst, cats, idname):
    L = ["/* generated by tools/gen_lrry_sounds.py from tools/lrry_sounds_128.py: L/RRY's sounds (read by",
         " * firmware/src/sounds.c). Do not edit: edit tools/lrry_sounds_128.py */", "#pragma once", "",
         f"#define DS_N {len(sounds)}u"]
    npairs = sum(len(s["pairs"]) for s in sounds)
    L += [f"#define DS_NPAIRS {npairs}u", "",
          "static const ds_pair_t DS_PAIR[DS_NPAIRS ? DS_NPAIRS : 1u] = {"]
    at = 0
    for s in sounds:
        s["at"] = at
        L.append(f"    /* {s['idx']} {s['name']} */")
        row = [f"{{{idname[i]}, {v}}}" for i, v in s["pairs"]]
        for i in range(0, len(row), 6):
            L.append("    " + ", ".join(row[i:i + 6]) + ",")
        at += len(s["pairs"])
    L += ["};", "", "/* sound k = DS_SOUNDS[k] */",
          "static const ds_sound_t DS_SOUNDS[DS_N ? DS_N : 1u] = {"]
    for s in sounds:
        fl = " | ".join(f for f, on in (("DSF_MONO", s["mono"]), ("DSF_ARP", s["arp"]), ("DSF_KEYS", s["keys"])) if on) or "0"
        L.append(f"    {{\"{s['name']}\", {cats[s['cat']]}, {fl}, {len(s['pairs'])}, {s['bamt']}, {s['at']}, "
                 f"{s['bseed']}u}},"
                 f"   /* {s['cat']}; {s['recipe']} */")
    L += ["};"]
    L += ["/* each sound's effect settings (core.h FXP_ID order; owner 2026-11-22) */",
          "static const uint8_t DS_FX[DS_N ? DS_N : 1u][NFXP] = {"]
    for s in sounds:
        L.append("    {" + ", ".join(map(str, s["fx"])) + f"}},   /* {s['idx']} {s['name']} */")
    L += ["};"]
    L += ["/* End B as exact values (owner 2026-10-29; 2026-11-24 for L/RRY): sound k's END B section (up_xb.h: AMOUNT + 1, the bitmap, the values + 64) is",
          " * DS_ENDB[DS_ENDB_AT[k] .. DS_ENDB_AT[k + 1]]; equal: the sound has none (its End B is rolled from its seed). Read by sounds.c ds_endb */"]
    offs, eb, at = [], [], 0
    for s in sounds:
        offs.append(at)
        eb += s["endb"] or []
        at += len(s["endb"] or [])
    offs.append(at)
    L += [f"#define DS_NENDB {at}u", "static const uint8_t DS_ENDB[DS_NENDB ? DS_NENDB : 1u] = {"]
    for i in range(0, len(eb), 24):
        L.append("    " + ", ".join(map(str, eb[i:i + 24])) + ",")
    L += ["};", "static const uint16_t DS_ENDB_AT[DS_N + 1u] = {" + ", ".join(map(str, offs)) + "};"]
    L += ["/* the browse order (owner 2026-11-25: the whole bank mixed, one random order; PATCHES > TYPE filters by category): DS_SOUNDS indices */",
          "static const uint8_t DS_LIST[DS_N ? DS_N : 1u] = {" + ", ".join(map(str, lst)) + "};", ""]
    Path(path).write_text("\n".join(L))
    return npairs


def table(sounds, lst):
    print(f"{'#':>3} {'NAME':<13}{'CAT':<6} {'IDX':>4} {'PAIRS':>5}  ARP MONO BAMT BSEED")
    for n, g in enumerate(lst):
        s = sounds[g]
        print(f"{n + 1:>3} {s['name']:<13}{s['cat']:<6} {s['idx']:>4} {len(s['pairs']):>5}"
              f"  {'ON ' if s['arp'] else '-  '} {'Y' if s['mono'] else '-'}    {s['bamt']:>4} {s['bseed'] or 'hash':>5}")


def main(argv):
    data = load_data(SOUNDS_FILE)
    sounds, lst, cats, idname = build(data)
    if lst != list(range(len(lst))):   # ONE ORDER (owner 2026-11-24): lrry_sounds_128.py is kept in the unit's PATCHES order, idx + 1 = the patch number everywhere
        k = next(n for n, g in enumerate(lst) if g != n)
        die(f"lrry_sounds_128.py is not in the PATCHES order (the file's order): number {k + 1} should be {sounds[lst[k]]['name']}, "
            f"the file has {sounds[k]['name']}; move the sound to its place and renumber idx")
    if len(argv) > 1 and argv[1] != "--check":
        n = emit(argv[1], sounds, lst, cats, idname)
        size = 2 * n + len(sounds) * (12 + 4) + sum(len(s["name"]) + 1 for s in sounds)
        print(f"gen_lrry_sounds: {len(sounds)} sounds, {n} pairs, ~{size} B flash -> {argv[1]}")
    else:
        table(sounds, lst)


if __name__ == "__main__":
    main(sys.argv)
