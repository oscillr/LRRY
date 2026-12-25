#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import importlib.util
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"

ALIAS = {
    "ENV2 ATK": "FE_ATK", "ENV2 DEC": "FE_DEC", "ENV2 SUS": "FE_SUS", "ENV2 REL": "FE_REL",
    "ENV2 FLT": "FE_FLT", "ENV2 SHP": "FE_TIMBRE",
    "AMP FLT": "ED_FLT", "AMP PIT": "ED_PIT", "AMP SHP": "ED_TIMBRE",
    "LFO RATE": "LRATE", "LFO WAVE": "LWAVE", "LFO PHS": "LPHASE", "LFO FADE": "LFADE",
    "LFO TRIG": "LTRIG", "LFO POL": "LPOL", "LFO PIT": "LD_PIT", "LFO FLT": "LD_FLT", "LFO SHP": "LD_TIMBRE", "LFO AMP": "LD_AMP",
    "LFO2 RATE": "L2RATE", "LFO2 WAVE": "L2WAVE", "LFO2 PHS": "L2PHASE", "LFO2 FADE": "L2FADE",
    "LFO2 SYNC": "L2SYNC", "LFO2 TRIG": "L2TRIG", "LFO2 POL": "L2POL",
    "LFO2 PIT": "L2PIT", "LFO2 FLT": "L2FLT", "LFO2 SHP": "L2_TIMBRE",
    "ARP MODE": "AMODE", "ARP RATE": "ARATE", "ARP OCT": "AOCT", "ARP GATE": "AGATE", "ARP SWING": "ASWING",
    "ARP PROB": "APROB", "ARP HOLD": "AHOLD", "ARP ORDER": "AORDER",
    "SAT": "DIST", "DST": "DIST", "CHO": "CHOR", "INSERT": "ITYPE", "INS A": "IA", "INS B": "IB", "INS C": "IC", "INS MIX": "IMIX",
    "UF CUT": "MF_CUTOFF", "UF RES": "MF_RES", "UF MODE": "MF_MODE", "UF SLOPE": "MF_SLOPE",
    "STEREO SPRD": "SPRD", "REVERB": "REV",
}
TRACK_ONLY = {"LEVEL", "PAN", "MUTE", "QUANT", "SLEN", "SDIV", "SSWING", "SGATE", "SQNT"}
KEY_IDS = ["CHRD", "VOIC"]
ARP_IDS = ["AMODE", "ARATE", "AOCT", "AGATE", "ASWING", "APROB", "AHOLD", "AORDER"]
CATS = ["BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"]
BROWSE = ["PAD", "FX", "KEYS", "PLUCK", "ARP", "LEAD", "BASS", "PERC", "OTHER"]
MAX_PAIRS = 132
FX = [("CHO RATE", None, 0, 127, 40), ("CHO DEPTH", None, 0, 127, 60),
      ("DLY MODE", "N_DMODE", 0, 3, 0), ("DLY TIME", "N_DIV", 0, None, 1), ("DLY FDBK", None, 0, 120, 60), ("DLY COLOR", None, 0, 127, 70),
      ("DLY SPREAD", None, 0, 100, 100), ("DLY MRATE", None, 0, 80, 44), ("DLY MDEPTH", None, 0, 100, 0), ("DLY MIX", None, 0, 255, 90),
      ("REV TYPE", "N_RTYPE", 0, 5, 2), ("REV SIZE", None, 0, 127, 90), ("REV DAMP", None, 0, 127, 60), ("REV LOCUT", None, 0, 127, 75),
      ("REV PITCH", "N_SHP", 0, 1, 0), ("REV MOD", None, 0, 100, 0),
      ("BASS MONO", None, 0, 11, 8), ("WIDTH", None, 0, 200, 100)]
SOUNDS_FILE = Path(__file__).resolve().parent / "lrry_sounds_128.py"
CAT_BAMT = {"BASS": 7, "KEYS": 11, "PLUCK": 11, "PERC": 11, "LEAD": 17, "PAD": 27, "FX": 31, "OTHER": 17, "ARP": 17}

def die(msg):
    raise SystemExit(f"gen_lrry_sounds: {msg}")

def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"//[^\n]*", " ", s)

def name_arrays(text):
    out = {}
    for m in re.finditer(r"static const char \*const (\w+)\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S):
        body = strip_comments(m.group(2))
        if "#" in body:
            continue
        out[m.group(1)] = [x.replace("\\n", " ") for x in re.findall(r'"((?:[^"\\]|\\.)*)"', body)]
    return out

def parse_ids():
    core = strip_comments((SRC / "core.h").read_text())
    m = re.search(r"enum\s*\{\s*P_LEVEL\b(.*?)P_COUNT", core, re.S)
    if not m:
        die("core.h: the P_ enum not found")
    ids = ["P_LEVEL"] + re.findall(r"\b(P_\w+)\b", m.group(1))
    return {n: i for i, n in enumerate(ids)}

XW_BASE = 128
XGROUP = {"ROUTE": "TWIN", "LINK": "TWIN", "TW_KTRK": "TWIN", "TW_FE": "TWIN", "TW_LFO1": "TWIN", "TW_LFO2": "TWIN",
          "SUBLVL": "SUB", "SUBOCT": "SUB", "SUBWAVE": "SUB", "SUBBUS": "SUB",
          "CYMODE": "CYCLE", "CYRISE": "CYCLE", "CYFALL": "CYCLE", "CYCURVE": "CYCLE", "CYSYNC": "CYCLE",
          "EDBDRV": "AMPENV", "FE_BLEND": "FILTERENV", "FE_DADRV": "FILTERENV", "FE_MF_RES": "FILTERENV",
          "CY_TW_CUTOFF": "CYCLE", "CYPAN": "CYCLE", "CYPIT": "CYCLE", "L2_TW_RES": "LFO2", "L2_MF_PAN": "LFO2", "L2_BLEND": "LFO2",
          "LFO1LVL": "LFO1", "LFO2LVL": "LFO2",
          "STRUM": "CHORD"}
XGROUP.update({f"O{o}{n}": f"OSC{o}" for o in (1, 2) for n in ("MODEL", "COARSE", "FINE", "LVL", "PAN", "BUS", "P1", "P2", "P3")})
XGROUP.update({"NZLVL": "NOISE", "NZPAN": "NOISE", "NZBUS": "NOISE", "RGLVL": "RING", "RGPAN": "RING", "RGBUS": "RING",
               "MF_PAN": "FILTERA", "TW_PAN": "FILTERB", "DATYPE": "DIRTA", "DAPAN": "DIRTA", "DALVL": "DIRTA",
               "DBTYPE": "DIRTB", "DBDRV": "DIRTB", "DBPAN": "DIRTB", "DBLVL": "DIRTB", "FE_PIT": "FILTERENV", "SUBPAN": "SUB", "NZTYPE": "NOISE"})

def parse_xtp(names):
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
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    if len(out) != len(XGROUP):
        die(f"params.c XTP[]: {len(out)} slots read, {len(XGROUP)} expected")
    return out

XB_BM, XB_BV_MAX = 24, 156

def bend_labels(ids, xtp):
    out = {}
    for n, i in ids.items():
        if n.startswith("P_") and 0 <= i < 127:
            out[i] = n[2:]
    for xn, (wid, *_r) in xtp.items():
        out[wid] = xn
    return out

def xtp_names(xtp):
    out = {}
    for xn, (wid, label, lo, hi, df, nl) in xtp.items():
        grp = XGROUP[xn[2:]]
        out[xn] = xn
        out[f"{grp} {label}"] = xn
        out.setdefault(label, xn)
    return out

_CORE_DEFINES = None

def core_defines():
    global _CORE_DEFINES
    if _CORE_DEFINES is None:
        _CORE_DEFINES = {m.group(1): int(m.group(2)) for m in re.finditer(r"^#define\s+(\w+)\s+(-?\d+)u?\b", (SRC / "core.h").read_text(), re.M)}
    return _CORE_DEFINES

def parse_tp(ids):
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
                return v if v is not None else core_defines().get(x)
        tp[m.group(1)] = (m.group(2), num(m.group(3)), num(m.group(4)), num(m.group(5)), None)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        n = names[m.group(3)]
        tp[m.group(1)] = (m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):
        tp[m.group(1)] = (m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for k in range(1, 13):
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
        if not any(k in s["p"] for k in ("X_SUBBUS", "SUBBUS", "SUB BUS")):
            s = dict(s, p=dict(s["p"], X_SUBBUS=-64))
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
                die(f"{where}: {label}: no patch routes to PATCH PAN: route to a source's pan")
            m = re.fullmatch(r"MOD([1-9]|1[0-2])", label)
            if m:
                k = int(m.group(1))
                if not (isinstance(v, tuple) and len(v) == 3):
                    die(f"{where}: {label} must be (SRC, DST, AMT)")
                src, dst, amt = v
                if dst == "PAN":
                    die(f"{where}: {label}: no patch routes to PATCH PAN: route to a source's pan")
                if src == "MODW":
                    die(f"{where}: {label}: MODW moves the MORPH fader now: no MODW routes in sounds")
                put(ids[f"P_M{k}SRC"], resolve_value(where, label + " SRC", src, *tp[f"P_M{k}SRC"][1:3],
                                                     names["N_MSRC"]), label)
                put(ids[f"P_M{k}DST"], resolve_value(where, label + " DST", dst, *tp[f"P_M{k}DST"][1:3],
                                                     names["N_MDST"]), label)
                put(ids[f"P_M{k}AMT"], resolve_value(where, label + " AMT", amt, -64, 63, None), label)
                continue
            if label in xnames and f"P_{ALIAS.get(label, label)}" not in ids:
                wid, xl, lo, hi, df, nl = xtp[xnames[label]]
                if xnames[label] in ("X_FE_BLEND", "X_FE_DADRV", "X_FE_MF_RES") and v:
                    die(f"{where}: {label!r} has no card since 2026-11-23: write a MODn ('FENV', 'FBLND' / 'DADRV' / 'MFRES', amount)")
                rv = resolve_value(where, label, v, lo, hi, nl)
                if rv != df:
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
            if rv != df or pname in ("P_KTRK", "P_VOICE"):
                put(ids[pname], rv, label)
        if s.get("mono"):
            vid = ids["P_VOICE"]
            if vid not in pairs:
                pairs[vid] = names["N_VOICE"].index("LEG")
        if (s["cat"] in ("BASS", "PERC") or "KICK" in name) and ids["P_KTRK"] not in pairs:
            pairs[ids["P_KTRK"]] = 0
        if s["cat"] in ("BASS", "LEAD") and ids["P_BGUARD"] not in pairs:
            pairs[ids["P_BGUARD"]] = 1
        slots = []
        for k in range(1, 13):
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
            if amt:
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
        if "bend" in s:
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
            if hi is not None and hi > 127:
                if not isinstance(v, int) or isinstance(v, bool) or not lo <= v <= hi or (key == "DLY MIX" and 127 < v < 255):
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
    lst = list(range(len(sounds)))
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
    L += ["/* each sound's effect settings (core.h FXP_ID order) */",
          "static const uint8_t DS_FX[DS_N ? DS_N : 1u][NFXP] = {"]
    for s in sounds:
        L.append("    {" + ", ".join(map(str, s["fx"])) + f"}},   /* {s['idx']} {s['name']} */")
    L += ["};"]
    L += ["/* End B as exact values: sound k's END B section (up_xb.h: AMOUNT + 1, the bitmap, the values + 64) is",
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
    L += ["/* the browse order (the whole bank mixed, one random order; PATCHES > TYPE filters by category): DS_SOUNDS indices */",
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
    if lst != list(range(len(lst))):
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
