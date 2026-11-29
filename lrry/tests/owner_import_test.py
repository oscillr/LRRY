#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""L/RRY: tools/import_owner_edits.py against a synthetic PATCHES export made by the firmware's own code (tests/owner_export_gen.c).

  python3 tests/owner_import_test.py        (from lrry; needs build/gen from LRRY/gen_only.py; host_tests.sh runs it as `ownerimport`)

1. round trip: all 128 sounds saved and read back as PATCH_RAW reads them, imported: 128 equal to the recipe sounds (tools/lrry_sounds_128.py), nothing written;
2. three knobs turned in three slots: exactly three sounds change in the resulting sound data (and only the turned values), everything else identical;
3. the same import twice: the files are byte for byte the same; the unchanged export afterwards drops the entries again (undo);
5. refusals: a name another sound has is reported, not imported, exit code 1;
6. the editor's own parser (web/editor/patchfile.js) reads the synthetic export (when node is found).
L/RRY has no multis: nothing of them is imported or tested.
"""
import base64
import importlib.util
import json
import os
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"
fails = 0


def ok(c, what):
    global fails
    print("owner_import: %-110s %s" % (what, "ok" if c else "FAIL"))
    fails += not c


def load(p, n):
    spec = importlib.util.spec_from_file_location(n, p)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def run(*a):
    r = subprocess.run([sys.executable, str(TOOLS / "import_owner_edits.py"), *a], cwd=ROOT, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


imp = load(TOOLS / "import_owner_edits.py", "imp")
ctx = imp.Ctx()
gen = ROOT / "build" / "host" / "owner_export_gen"
FV = [l for l in (ROOT / "build/gen/lrry_version.h").read_text().splitlines() if "LRRY_VERSION_STR" in l][0].split('"')[1]
# (2026-11-27) the export is made from the recipes alone (lrry_sounds_128.py without tools/owner_sounds.py, which holds the owner's own entries since 2026-11): the test's
# round trip and its three turned knobs are against the recipes, so its unit must hold the recipes, as it did while his file was empty
rdir = ROOT / "build" / "host" / "owner_import_recipes"
rdir.mkdir(parents=True, exist_ok=True)
_d = ctx.gs.load_data(ctx.gs.SOUNDS_FILE)
_d.NO_OWNER = True
ctx.gs.emit(str(rdir / "lrry_sounds.h"), *ctx.gs.build(_d))
cc = ["cc", "-O1", "-w", "-DLRRY_TEST_MODE=1", "-I" + str(rdir), "-Ibuild/gen_test", "-Ibuild/gen", "-Ifirmware/src", "-Itests", '-DLRRY_VERSION_SHOWN="%s"' % FV, "-o", str(gen), "tests/owner_export_gen.c", "-lm"]
(ROOT / "build/gen_test").mkdir(parents=True, exist_ok=True)
ok(subprocess.run(cc, cwd=ROOT).returncode == 0, "tests/owner_export_gen.c compiles")
tmp = Path(tempfile.mkdtemp(prefix="owner_import_"))
P = ctx.ids
base = {}


def build(lst):
    return imp.build_list(ctx, lst)


# 1: round trip
a = tmp / "unchanged.json"
subprocess.run([str(gen), str(a)], cwd=ROOT, check=True, capture_output=True)
rc, out = run("--dry-run", "--out", str(tmp / "o1"), str(a))
ok(rc == 0 and "128 patches read (0 edited, 128 equal to the recipe sound)" in out, "round trip: the 128 sounds, saved and read back, import as equal to the recipe sounds, nothing edited")
j = json.loads(a.read_text())
ok(len(j["patches"]) == 128 and all(zlib.crc32(base64.b64decode(p["record"])) == int(p["crc32"], 16) for p in j["patches"]), "the synthetic export has 128 records, each with its checksum")

# 2: three knobs
edits = [(1, "P_REV", 33), (20, "P_CHOR", 11), (77, "P_DLY", 44)]
b = tmp / "turned.json"
subprocess.run([str(gen), str(b)] + [str(x) for s, n, v in edits for x in (s, P[n], v)], cwd=ROOT, check=True, capture_output=True)
o2 = tmp / "o2"
o2.mkdir()
rc, out = run("--out", str(o2), str(b))
ok(rc == 0 and "(3 edited, 125 equal" in out, "three knobs turned in three slots: three edited, 125 equal")
own = load(o2 / "owner_sounds.py", "own2").OWNER_SOUNDS
ok(len(own) == 3, "owner_sounds.py holds three sounds")
base_list = list(ctx.base.values())
snd = build(base_list)
merged = [dict(next((o for o in own if (0, o["idx"]) == k), s)) for k, s in ctx.base.items()]
new = build(merged)
diffs = {k: (snd[k], new[k]) for k in snd if dict(snd[k]["pairs"]) != dict(new[k]["pairs"]) or snd[k]["name"] != new[k]["name"] or snd[k]["bamt"] != new[k]["bamt"]}
ok(len(diffs) == 3, "the sound data built with the overlay differs from the recipes in exactly three sounds (%d)" % len(diffs))
hit = True
for slot, nm, v in edits:
    sound, idx = ctx.browse[slot - 1]
    f, n = diffs.get((sound, idx), (None, None))
    if not f:
        hit = False
        continue
    dflt = lambda pid: ctx.default(pid) if pid < 255 else None
    f = imp.chain_form(ctx, f)                           # (2026-11-27: the recipe as the unit holds it after a load, the effect chain's MIXes: the record is in that form)
    (pf, rf), (pn, rn) = imp.routes_of(ctx, dict(f["pairs"]), dflt), imp.routes_of(ctx, dict(n["pairs"]), dflt)   # (a route in a retired card or in a matrix slot: the same sound)
    ch = {k for k in set(pf) | set(pn) if pf.get(k, dflt(k)) != pn.get(k, dflt(k))}
    hit &= ch == {P[nm]} and pn[P[nm]] == v and rf == rn
ok(hit, "each changed sound differs in the turned value alone (REV 33 in #1, CHO 11 in #20, DLY 44 in #77)")
# 3: twice, then undo
before = (o2 / "owner_sounds.py").read_bytes()
run("--out", str(o2), str(b))
ok((o2 / "owner_sounds.py").read_bytes() == before, "the same import twice writes the same file")
rc, out = run("--out", str(o2), str(a))
ok(rc == 0 and "owner entry dropped" in out and load(o2 / "owner_sounds.py", "own3").OWNER_SOUNDS == [], "the unchanged export afterwards drops the entries (undo)")

# 5: refusals (slot 1 gets slot 2's record: a name another sound has)
j = json.loads(a.read_text())
j["patches"][0]["record"] = j["patches"][1]["record"]
j["patches"][0]["crc32"] = j["patches"][1]["crc32"]
(tmp / "bad.json").write_text(json.dumps(j))
rc, out = run("--dry-run", str(tmp / "bad.json"))
ok(rc == 1 and out.count("REFUSED") >= 1 and "already" in out, "a name another sound has is REFUSED with a reason, exit code 1")

# 6: the editor's own parser
node = next((str(n) for n in sorted(Path.home().glob("emsdk/node/*/bin/node"))), None)
if node:
    js = tmp / "parse.mjs"
    js.write_text('import {readFileSync} from "node:fs"; import {parseFile} from "%s/web/editor/patchfile.js"; const r = parseFile(readFileSync(process.argv[2], "utf8")); console.log(r.ok, r.items.length, r.problems.length);' % ROOT)
    r = subprocess.run([node, str(js), str(a)], capture_output=True, text=True)
    ok(r.stdout.split() == ["true", "128", "0"], "the editor's patchfile.js parseFile reads the synthetic export: 128 records, no problems (%s)" % (r.stdout.strip() or r.stderr.strip()[-80:]))
else:
    print("owner_import: (no emsdk node: the editor parser check skipped)")
print("owner_import: all ok" if not fails else "owner_import: FAILED (%d)" % fails)
sys.exit(1 if fails else 0)
