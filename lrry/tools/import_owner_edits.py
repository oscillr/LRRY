#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""L/RRY: the owner's own edits of patches become L/RRY's own sounds (docs/OWNER_REFINE.md is the owner's guide).

    tools/import_owner_edits.py [--dry-run] [--audit] [--replace] FILE...

FILE is what the editor writes (any number, any mix):
  *.lrry-patches.json   the PATCHES tab's "Export bank": the patches the owner SAVED in his slots (each a stored record, whole)
  lrry-backup-*.json    the Backup page's file: the patch store (the same records)

What it does, with nothing of his changed (values are copied as they are; the audit is only REPORTED):
  a saved patch in slot N replaces L/RRY's sound at browse position N (tools/lrry_sounds_128.py, the sounds of every build, layout.json SOUNDS) when its
  values differ from that sound: written to tools/owner_sounds.py (OWNER_SOUNDS, in lrry_sounds_128.py's form, read by tools/gen_lrry_sounds.py with_owner:
  whole sounds, so the name, category, every value and End B come from his record). A patch equal to the sound writes nothing, and an earlier entry for that
  slot is dropped (he undid it).
  --audit then regenerates the sound table and runs the sound audit (tests/sound_audit.c) and prints the FAIL lines: the import never changes his values; a level FAIL is then fixed by his PATCH TRIM (OWNER_RULES C24, owner 2026-12-02: "I don't care if it's mine").
  --replace  start from nothing (the default merges: a slot not in the files keeps its earlier owner entry).
Refused with a reason (never silently): a record that does not read, a name that
another sound already has, SEQUENCER steps (not representable in lrry_sounds_128.py: only the values are imported).
Run from anywhere; exit 1 on a refusal.
"""
import argparse
import base64
import importlib.util
import json
import re
import subprocess
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"
CATS = ["", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"]        # category.c (record byte; 0: none)
PTF = dict(PAT=1, TR=2, FX=4, MB=8, XB=16, AK=32, BM=64, CB=128)   # FX (2026-11-22, upreset.c PTF_FX): the patch's effect settings, NFXP bytes before the values   # XB (PT_VER 3): the extension block sits where the retired shadow marker was
AK_NAMES = ["P_AMODE", "P_ARATE", "P_AOCT", "P_AGATE", "P_ASWING", "P_APROB", "P_AHOLD", "P_AORDER", "P_SCALE", "P_CHRD", "P_VOIC", "P_SLEN", "P_SDIV", "P_SSWING", "P_SGATE", "P_SQNT"]
STORE_ZERO = ["P_KTRK", "P_FREEA", "P_FREED", "P_L2TRIG", "P_LTRIG", "P_DKCRV", "P_DKSRC"]       # upreset.c up_def: the stored default is 0 (0.2.24: DUCK SRC too, its stored default stays PUMP)
RETIRED_ID = 127            # the SCALE (ordinal 8 of a record's keys group) is retired, its id 25 is the TWIN FILTER's RES 2 now (cloud job B): the value is read and dropped (no name for 127)
SKIP_NAMES = {"LEVEL", "PAN", "MUTE", "ROOT", "QUANT", "SLEN", "SDIV", "SSWING", "SGATE", "SQNT", "SCALE"}   # the track's own (gen_lrry_sounds TRACK_ONLY)


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


class Ctx:
    """the firmware's tables, read from its sources by the generators' own parsers"""

    def __init__(self):
        self.gs = load(TOOLS / "gen_lrry_sounds.py", "gen_lrry_sounds")
        self.ids = self.gs.parse_ids()
        self.name_of = {v: k for k, v in self.ids.items()}
        self.tp, _ = self.gs.parse_tp(self.ids)
        self.e0 = self.ids["P_E0"]
        sounds = json.loads((ROOT / "web" / "editor" / "layout.json").read_text())["SOUNDS"]   # (editordump.c: [name, category] in slot order)
        order = list(range(len(sounds)))   # the browse order (sounds.c DS_LIST): since 2026-11-25 (owner: "let's mix up the patches, and we can filter them with a category filter") the file's own order, gen_lrry_sounds.py lst = range(N); it was grouped by category (BROWSE) before, and this line still grouped them: every slot met another sound's name
        self.browse = [[0, k] for k in order]                   # slot N is the sound at browse position N (the 0 is only the first half of the key)
        base = load(self.gs.SOUNDS_FILE, "lrry_sounds_128").SOUNDS   # (the sounds of every build: gen_lrry_sounds.py SOUNDS_FILE)
        self.base = {(0, s["idx"]): s for s in base}      # (0, idx): L/RRY has one sound source; the 0 is only the first half of the key
        _, names = self.gs.parse_tp(self.ids)
        self.xnames = set(self.gs.xtp_names(self.gs.parse_xtp(names)))      # every spelling of an extension slot (SUB LEVEL, TWIN LINK, X_SUBLVL ..)
        self.xdef = {x[0]: x[4] for x in self.gs.parse_xtp(names).values()}  # wide id -> the extension slot's default (params.c XTP)

    def default(self, pid):
        """the value a sound has before its pairs (params.c, an extension slot's XTP default); None: unknown"""
        if pid in self.xdef:
            return self.xdef[pid]
        if pid >= self.e0:
            return None
        t = self.tp.get(self.name_of[pid])
        return t[3] if t else None

    def store_default(self, pid):
        if pid == 0:
            return 104
        if self.name_of[pid] in STORE_ZERO:
            return 0
        return self.default(pid)


def parse_record(ctx, b):
    """a stored record (firmware upreset.c / web/editor/patchrecord.js) -> dict(cat, name, values{id: v}, mb, steps) or raises ValueError"""
    if len(b) < 20 or len(b) > 440 or b[0] | b[1] << 8 != len(b):
        raise ValueError("wrong size or length field")
    f = b[4]
    if not f & PTF["CB"]:
        raise ValueError("a record of a firmware before 0.2.14")
    if b[5] != 0:                                        # (byte 5 is always 0 in an L/RRY record; flag 4 is PTF_FX since 2026-11-22, no longer a refusal)
        raise ValueError("not an L/RRY record")
    name = b[7:19].split(b"\0")[0].decode("ascii", "replace")
    if not name or any(not 32 <= c <= 126 for c in b[7:19].split(b"\0")[0]):
        raise ValueError("no usable name")
    o = 20 + (1 + b[20] if f & PTF["XB"] else 0)          # (the extension block: [L][XV][sections]; L/RRY 1.0: its slots (tag 1) ARE read: they are the sound's twin filter, SUB and CYCLE values)
    ext, endb = {}, None
    if f & PTF["XB"]:
        p = 22
        while p < o:
            tag, n = b[p], b[p + 1]
            p += 2
            if tag == 1:
                for i in range(0, n, 2):
                    ext[b[p + i] - 128] = b[p + i + 1] - 64
            elif tag == 3:                                # (the slots dense, value + 64 each, slot 0 first)
                for i in range(n):
                    ext[i] = b[p + i] - 64
            elif tag == 4:                                # End B as saved (up_xb.h): AMOUNT + 1, the 24-byte bitmap of wide ids, a byte value + 64 each
                bm, vs = b[p + 1:p + 25], iter(b[p + 25:p + n])
                endb = (b[p] - 1, {w: next(vs) - 64 for w in range(192) if bm[w >> 3] >> (w & 7) & 1})
            p += n
    mb = bytes(b[o:o + 7]) if f & PTF["MB"] else None
    o += 7 if f & PTF["MB"] else 0
    nfx = len(ctx.gs.FX)                                 # (NFXP, core.h FXP_ID order = gen_lrry_sounds FX)
    fx = list(b[o:o + nfx]) if f & PTF["FX"] else None
    o += nfx if f & PTF["FX"] else 0
    n = b[19]
    vals = {}
    if f & PTF["BM"]:
        j = 0
        for i in range(128):
            if b[o + (i >> 3)] >> (i & 7) & 1:
                vals[i] = b[o + 16 + j] - 64
                j += 1
        o += 16 + n
    else:
        for i in range(n):
            vals[b[o + 2 * i]] = b[o + 2 * i + 1] - 64
        o += 2 * n
    o += 32 if f & PTF["PAT"] else 0
    steps = 0
    if f & PTF["AK"]:
        ln = b[o] | b[o + 1] << 8
        c = b[o + 2:o + 2 + ln]
        g = c[0]
        grp = g & 7
        ak = {}
        for k, nm in enumerate(AK_NAMES):
            og = 1 if k < 8 else 2 if k < 11 else 4
            if og & grp:
                ak[ctx.ids.get(nm, RETIRED_ID)] = 0 if k == 8 else ctx.default(ctx.ids[nm])
        p = 2
        if g & 8:
            bm = c[1] | c[2] << 8
            p = 3
            for k in range(16):
                if bm >> k & 1:
                    ak[ctx.ids.get(AK_NAMES[k], RETIRED_ID)] = c[p] - 64
                    p += 1
        else:
            for _ in range(c[1]):
                ak[c[p]] = c[p + 1] - 64
                p += 2
        if grp & 4:
            m = c[p] | c[p + 1] << 8
            steps = bin(m).count("1")
            if g & 16:                                   # AK_DIR (upreset.c, owner 2026-11-22): the SEQUENCE's DIRECTION after the steps (PS_STEP_N 9 bytes each), only when not FORWARD
                q = p + 2 + steps * 9                    # (2026-11-27: was not read, so a patch with a DIRECTION read as edited against its recipe)
                if q < len(c):
                    ak[ctx.ids["P_SDIR"]] = c[q]
        vals.update(ak)
    full = {}
    for pid in range(ctx.e0 + 8):
        d = ctx.store_default(pid)
        if d is not None:
            full[pid] = d
    full.update(vals)
    if not f & PTF["TR"]:                            # before 0.2.19: the LEVEL was the trim
        full[ctx.ids["P_TRIM"]] = full.get(0, 104)
    return dict(cat=b[6], name=name, values=full, mb=mb, steps=steps, ext=ext, fx=fx, endb=endb)


def sound_from_record(ctx, rec, orig):
    """the lrry_sounds_128.py form of a record: p = every value off the INIT defaults (not the track's own), End B from the block"""
    p = {}
    vals = mx_quiet(ctx, rec["values"], lambda pid: ctx.default(pid))
    for pid in sorted(vals):
        nm = ctx.name_of.get(pid)
        if nm is None or (pid < ctx.e0 and nm[2:] in SKIP_NAMES):
            continue
        d = ctx.default(pid)
        if d is None:
            continue
        if vals[pid] != d:
            p[("E%d" % (pid - ctx.e0 + 1)) if pid >= ctx.e0 else nm[2:]] = vals[pid]
    xtp = ctx.gs.parse_xtp(ctx.gs.parse_tp(ctx.ids)[1])   # L/RRY 1.0: the extension slots come from the RECORD (this used to copy the recipe's, which lost the owner's BEHIVE and every other changed slot)
    for slot, v in sorted(rec.get("ext", {}).items()):
        xn = next(n for n, x in xtp.items() if x[0] == 128 + slot)
        wid, label, lo, hi, df, nl = xtp[xn]
        if v != df:
            p["%s %s" % (ctx.gs.XGROUP[xn[2:]], label)] = v
    cat0 = CATS[rec["cat"]] if rec["cat"] else orig["cat"]       # (a BASS / PERC / KICK sound without KEY TRK gets 0 from the generator: write the record's value, 32 included)
    if (cat0 in ("BASS", "PERC") or "KICK" in rec["name"]) and "KTRK" not in p:
        p["KTRK"] = rec["values"][ctx.ids["P_KTRK"]]
    s = dict(idx=orig["idx"], name=rec["name"], cat=CATS[rec["cat"]] if rec["cat"] else orig["cat"], p=p)
    if rec.get("fx") is not None:                         # the patch's effect settings as the record holds them (a key left out is the power-on setting)
        fx = {k: v for (k, _nm, _lo, _hi, df), v in zip(ctx.gs.FX, rec["fx"]) if v != df}
        if fx:
            s["fx"] = fx
    if rec.get("endb"):                                  # End B as exact values (owner 2026-10-29: a pre-loaded patch carries its End B exactly like a saved patch)
        wl = ctx.gs.bend_labels(ctx.ids, xtp)
        s["bamt"], s["bend"] = rec["endb"][0], {wl[w]: v for w, v in sorted(rec["endb"][1].items()) if w in wl}
    elif rec["mb"] and rec["mb"][0] == ord("M"):
        seed, amt = rec["mb"][1] | rec["mb"][2] << 8, rec["mb"][3]
        if seed:
            s["bseed"] = seed
        if 1 <= amt <= 40:
            s["bamt"] = amt
    return s


def mx_slots(ctx):
    """the matrix slots' (SRC, DST, AMT) ids: M1..M8"""
    return [tuple(ctx.ids["P_M%d%s" % (k, f)] for f in ("SRC", "DST", "AMT")) for k in range(1, 13) if "P_M%dSRC" % k in ctx.ids]   # (owner 2026-12-01: 12 slots)


def mx_quiet(ctx, vals, default):
    """a copy of vals {id: v} where a matrix slot at AMOUNT 0 reads as empty (L/RRY 1.1 load_end fills the empty slots with preselected pairs at
    AMOUNT 0, mod.c mod_preselect: a saved patch carries them, and they change nothing)"""
    v = dict(vals)
    for src, dst, amt in mx_slots(ctx):
        if v.get(amt, default(amt)) == 0:
            for i in (src, dst, amt):
                v.pop(i, None)
    return v


LEGACY = [("P_ED_FLT", 2, 2), ("P_E2SHP", 11, 3), ("P_L2PIT", 12, 1), ("P_L2FLT", 12, 2), ("P_L2SHP", 12, 3)]   # mod.c mod_legacy_move: (card, MS_*, MD_*)


def routes_of(ctx, vals, default):
    """-> (vals without the matrix slots and the retired cards, the sorted routes (SRC, DST, AMT)): a retired depth card's value is the route L/RRY 1.1 moves it
    into as the sound loads (mod.c mod_legacy_move), and a slot's place in the matrix does not change the sound"""
    v = dict(vals)
    r = []
    for src, dst, amt in mx_slots(ctx):
        a = v.pop(amt, default(amt))
        s_, d_ = v.pop(src, default(src)), v.pop(dst, default(dst))
        if a:
            r.append((s_, d_, a))
    for card, ms, md in LEGACY:
        pid = ctx.ids.get(card)
        if pid is None:
            continue
        a = v.pop(pid, default(pid))
        if a:
            r.append((ms, md, a))
    return v, sorted(r)


def build_list(ctx, lst):
    """gen_lrry_sounds.build over a whole sound list without the owner overlay -> {(0, idx): built sound}"""
    sounds = ctx.gs.build(type("D", (), {"SOUNDS": lst, "NO_OWNER": True}))[0]
    return {(0, x["idx"]): x for x in sounds}


def chain_form(ctx, x):
    """the sound as the unit holds it after a load (2026-11-27): a recipe from before the effect chain (its DLY MIX byte is not 255, FX_CHAIN) has its send levels
    turned into the chain's MIXes on every load, as the firmware's fx_chain_conv (params.c, owner 2026-11-23): CHORUS and REVERB MIX = send / 2, DELAY MIX =
    send x the old DLY MIX / 127 / 2, the mark set. A record read from the unit is in this form already, so a recipe is compared in it, else every patch read as edited"""
    fx = x.get("fx")
    i = [f[0] for f in ctx.gs.FX].index("DLY MIX")
    if fx is not None and fx[i] == 255:
        return x
    dm = 90 if fx is None else min(fx[i], 127)
    pairs = dict(x["pairs"])
    val = lambda pid: max(0, min(127, pairs.get(pid, ctx.default(pid))))
    ch, dl, rv = ctx.ids["P_CHOR"], ctx.ids["P_DLY"], ctx.ids["P_REV"]
    conv = {ch: (val(ch) + 1) >> 1, dl: (val(dl) * dm + 127) // 254, rv: (val(rv) + 1) >> 1}
    pairs.update(conv)
    y = dict(x)
    y["pairs"] = sorted(pairs.items()) if isinstance(x["pairs"], list) else pairs
    if fx is not None:
        y["fx"] = list(fx[:i]) + [255] + list(fx[i + 1:])
    return y


_ENDB = {}
def recipe_endb(ctx, idx, owner=False):
    """(2026-11-27) sound idx's End B as the unit holds it right after a load, in a saved patch's bytes (up_xb.h: AMOUNT + 1, the bitmap, values + 64): the firmware's own
    load and roll (tests/sound_endb_dump.c), built once over the recipes alone (owner False: what the import compares against) or with his entries (owner True:
    tools/owner_sounds.py, as the unit's build). A patch read back carries its End B as these values; a recipe without 'bend' only its seed"""
    if owner not in _ENDB:
        d = ROOT / "build" / "host" / ("endb_own" if owner else "endb_recipe")
        d.mkdir(parents=True, exist_ok=True)
        data = ctx.gs.load_data(ctx.gs.SOUNDS_FILE)
        if not owner:
            data.NO_OWNER = True
        sounds, lst, cats, idname = ctx.gs.build(data)
        ctx.gs.emit(str(d / "lrry_sounds.h"), sounds, lst, cats, idname)
        fv = re.search(r'#define LRRY_VERSION_STR "(.*)"', (ROOT / "build" / "gen" / "lrry_version.h").read_text()).group(1)
        exe = d / "sound_endb_dump"
        subprocess.run(["cc", "-O2", "-w", "-DHOST_MIX_FOLLOWS_MASTER=1", "-DLRRY_TEST_MODE=1", "-I" + str(d), "-Ibuild/gen_test", "-Ibuild/gen", "-Ifirmware/src", "-Itests",
                        '-DLRRY_VERSION_SHOWN="%s"' % fv, "-o", str(exe), "tests/sound_endb_dump.c", "-lm"], cwd=ROOT, check=True)
        out = subprocess.run([str(exe)], cwd=ROOT, check=True, capture_output=True, text=True).stdout
        _ENDB[owner] = {int(l.split()[0]): [int(x) for x in l.split()[1:]] for l in out.splitlines() if l.strip()}
    return _ENDB[owner][idx]


def endb_form(ctx, x, owner=False):
    """a sound whose End B is rolled from its seed, as the unit holds it after a load: its End B as values and the AMOUNT the load sets (recipe_endb); a sound with 'bend' as it is"""
    if x.get("endb"):
        return x
    eb = recipe_endb(ctx, x["idx"], owner)
    y = dict(x)
    y["endb"], y["bamt"], y["bseed"] = eb, eb[0] - 1, 0
    return y


def same_sound(ctx, a, b):
    """equal as sounds: the same values (a pair equal to the default counts as absent), name, category, End B AMOUNT; a stored seed of 0 (the hash) matches any"""
    dflt = lambda pid: ctx.default(pid) if pid < 255 else None
    (pa, ra), (pb, rb) = routes_of(ctx, dict(a["pairs"]), dflt), routes_of(ctx, dict(b["pairs"]), dflt)
    if ra != rb:
        return False
    for pid in set(pa) | set(pb):
        d = dflt(pid)
        if pa.get(pid, d) != pb.get(pid, d):
            return False
    return (a["name"], a["cat"], a["idx"], a["bamt"], a.get("fx"), a.get("endb")) == (b["name"], b["cat"], b["idx"], b["bamt"], b.get("fx"), b.get("endb")) and \
        (not a["bseed"] or not b["bseed"] or a["bseed"] == b["bseed"])


def read_files(paths):
    """-> (patch records {slot: bytes}, notes)"""
    patches, notes = {}, []
    for path in paths:
        try:
            j = json.loads(Path(path).read_text())
        except Exception as e:
            notes.append("%s: not a JSON file (%s)" % (path, e))
            continue
        if j.get("format") == "lrry-patches":
            for it in j.get("patches", []):
                if not isinstance(it.get("record"), str):
                    notes.append("%s: %s is a copy of a built-in sound (values only, never saved): skipped" % (Path(path).name, it.get("name", "?")))
                    continue
                b = base64.b64decode(it["record"])
                if it.get("crc32") is not None and "%08x" % zlib.crc32(b) != str(it["crc32"]).lower().zfill(8):
                    notes.append("%s: %s fails its checksum: skipped" % (Path(path).name, it.get("name", "?")))
                    continue
                if not isinstance(it.get("number"), int):
                    notes.append("%s: %s has no slot number: skipped" % (Path(path).name, it.get("name", "?")))
                    continue
                patches[it["number"] - 1] = b
        elif j.get("format") == "lrry-backup":
            for o in j.get("objects", []):
                if o.get("id") != 40 or not isinstance(o.get("slot"), int):      # the patches are records, id 40 + slot
                    continue
                b = base64.b64decode(o.get("data", ""))
                if b and zlib.crc32(b) != o.get("crc"):
                    notes.append("%s: patch slot %s fails its checksum: skipped" % (Path(path).name, o.get("slot")))
                    continue
                if b:
                    patches[o["slot"]] = b
        else:
            notes.append("%s: neither a lrry-patches nor a lrry-backup file: skipped" % path)
    return patches, notes


def py(v, ind=0):
    if isinstance(v, dict):
        return "{" + ", ".join("%r: %s" % (k, py(x)) for k, x in v.items()) + "}"
    return repr(v)


def write_sounds(entries, path):
    lines = ['# SPDX-License-Identifier: GPL-3.0-only',
             '"""L/RRY: the owner\'s own edits of L/RRY\'s sounds, written by tools/import_owner_edits.py from what his unit saved (docs/OWNER_REFINE.md).',
             'Each entry replaces the sound with the same idx in tools/lrry_sounds_128.py as the build sees it (tools/gen_lrry_sounds.py with_owner).',
             'Do not edit by hand: import again, or delete an entry to go back to the recipe sound."""', "", "OWNER_SOUNDS = ["]
    for s in sorted(entries.values(), key=lambda s: s["idx"]):
        lines.append("    dict(idx=%d, name=%r, cat=%r%s%s,%s\n         p=%s%s)," % (
            s["idx"], s["name"], s["cat"], ", bseed=%d" % s["bseed"] if "bseed" in s else "", ", bamt=%d" % s["bamt"] if "bamt" in s else "",
            "\n         fx=%s," % py(s["fx"]) if "fx" in s else "", py(s["p"]), ",\n         bend=%s" % py(s["bend"]) if "bend" in s else ""))
    lines.append("]")
    Path(path).write_text("\n".join(lines) + "\n")


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--dry-run", action="store_true", help="report only, write nothing")
    ap.add_argument("--audit", action="store_true", help="then run the sound audit and print the FAIL lines")
    ap.add_argument("--replace", action="store_true", help="start from no owner entries instead of merging")
    ap.add_argument("--out", default=str(TOOLS), help="where owner_sounds.py is written (default tools/)")
    a = ap.parse_args(argv)
    ctx = Ctx()
    out = Path(a.out)
    refused, report = [], []
    patches, notes = read_files(a.files)
    report += notes
    # ---- sounds
    own = {} if a.replace or not (out / "owner_sounds.py").exists() else {(0, s["idx"]): s for s in load(out / "owner_sounds.py", "os_old").OWNER_SOUNDS}
    base_by_name = {s["name"]: k for k, s in ctx.base.items()}
    steps_seen = unchanged = changed = 0
    cand = {}
    for slot in sorted(patches):
        if slot >= len(ctx.browse):
            refused.append("slot #%d: there are 128 slots" % (slot + 1))
            continue
        sound, idx = ctx.browse[slot]
        snd = ctx.base.get((sound, idx))
        try:
            rec = parse_record(ctx, patches[slot])
        except (ValueError, IndexError, KeyError) as e:
            refused.append("slot #%d: the record does not read (%s)" % (slot + 1, e))
            continue
        s = sound_from_record(ctx, rec, snd)
        other = base_by_name.get(s["name"])
        if other and other != (sound, idx):
            refused.append("slot #%d: the name %s is #%d's already: not imported" % (slot + 1, s["name"], ctx.browse.index([other[0], other[1]]) + 1))
            continue
        steps_seen += bool(rec["steps"])
        cand[(sound, idx)] = (slot, s)
    base_list = list(ctx.base.values())
    snd_built = build_list(ctx, base_list)
    good = dict(cand)
    try:
        new_built = build_list(ctx, [cand[k][1] if k in cand else v for k, v in ctx.base.items()])
    except SystemExit:                                   # one of them breaks the build: find it, refuse it with the generator's own words
        good = {}
        for k, (slot, s) in cand.items():
            try:
                build_list(ctx, [s if kk == k else v for kk, v in ctx.base.items()])
                good[k] = (slot, s)
            except SystemExit as e:
                refused.append("slot #%d %s: %s" % (slot + 1, s["name"], e))
        new_built = build_list(ctx, [good[k][1] if k in good else v for k, v in ctx.base.items()])
    ekey = lambda k: k
    own_built = build_list(ctx, [own[k] if k in own else v for k, v in ctx.base.items()]) if own else {}   # (2026-11-27: his earlier entries built, to compare as sounds)
    for k, (slot, s) in sorted(good.items(), key=lambda kv: kv[1][0]):
        e_new, e_snd = new_built[ekey(k)], snd_built[ekey(k)]
        e_cmp = chain_form(ctx, e_snd)                   # (the recipe as the unit holds it after a load: chain_form, and End B as values where the record has them: endb_form)
        if e_new.get("endb"):
            e_cmp = endb_form(ctx, e_cmp)
        if same_sound(ctx, e_new, e_cmp):
            if k in own:
                del own[k]
                report.append("#%d %s: equals the recipe sound again, owner entry dropped" % (slot + 1, s["name"]))
            unchanged += 1
        else:
            fp = dict(e_snd["pairs"])
            diff = ["%s %s>%s" % (ctx.name_of[pid][2:] if pid in ctx.name_of else "id %d" % pid, fp.get(pid, ctx.default(pid)), v) for pid, v in e_new["pairs"]
                    if v != fp.get(pid, ctx.default(pid))]   # (an extension slot's pair id has no P_ name: its number)
            if e_new.get("fx") != e_snd.get("fx"):
                diff += ["%s %s>%s" % (k, a_, b_) for (k, *_), a_, b_ in zip(ctx.gs.FX, e_snd.get("fx") or [], e_new.get("fx") or []) if a_ != b_]
            if e_new["name"] != e_snd["name"]:
                diff.append("name %s>%s" % (e_snd["name"], e_new["name"]))
            same_own = False
            if k in own:                                 # (2026-11-27: his entry as stored and the one read now can differ in form only (End B as values or a seed, the effect chain's form): equal as sounds is no edit)
                e_own = chain_form(ctx, own_built[ekey(k)])
                same_own = own[k] == s or same_sound(ctx, e_new, endb_form(ctx, e_own, True) if e_new.get("endb") else e_own)
            if not same_own:
                changed += 1
                report.append("#%d %s: edited (%s)" % (slot + 1, s["name"], ", ".join(diff[:8]) + (" ..." if len(diff) > 8 else "") if diff else "End B only"))
            own[k] = s
    if steps_seen:
        report.append("note: %d patch(es) carry SEQUENCER steps: not imported" % steps_seen)
    # ---- write
    print("import_owner_edits: %d patches read (%d edited, %d equal to the recipe sound)" % (len(patches), changed, unchanged))
    for line in report:
        print("  " + line)
    for line in refused:
        print("  REFUSED: " + line)
    if not a.dry_run:
        write_sounds(own, out / "owner_sounds.py")
        print("  wrote %s (%d sounds)" % (out / "owner_sounds.py", len(own)))
    if a.audit and not a.dry_run and out == TOOLS:
        base = ROOT.parent
        py_ = sys.executable
        subprocess.run([py_, str(TOOLS / "gen_lrry_sounds.py"), str(ROOT / "build/gen/lrry_sounds.h")], cwd=ROOT, check=True)
        cc = ["cc", "-O2", "-w", "-DLRRY_TEST_MODE=1", "-Ibuild/gen_test", "-Ibuild/gen", "-Ifirmware/src", "-Itests", "-o", "build/host/sound_audit", "tests/sound_audit.c", "-lm"]
        if subprocess.run(cc, cwd=ROOT).returncode == 0:
            r = subprocess.run(["build/host/sound_audit"], cwd=ROOT, capture_output=True, text=True)
            fails = [l for l in r.stdout.splitlines() if "FAIL" in l]
            print("  sound audit: %s" % ("%d line(s) with FAIL (reported, his values are not changed):" % len(fails) if fails else "no FAIL"))
            for l in fails:
                print("    " + l)
    return 1 if refused else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
