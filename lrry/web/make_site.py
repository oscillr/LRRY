#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Copyright (C) 2026 OSCILL/R (L/RRY)
"""{"version": "VER"} (VER is read from the file name; + LICENSE, LICENSING.md, LICENSES/: the
package holds JieLi SDK files under Apache-2.0, see LICENSING.md)"""
import argparse
import json
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE.parent
ROOT = BASE.parent
BLOCKS, BLK, KEEP = 20, 0x30, 0x2F

def product_of(raw):
    return "".join(chr((m - i - 1) & 0xFF) for i in range(BLOCKS) if (m := raw[i * BLK + KEEP]) != 0x7D)

PKG_NAME = re.compile(r"lrry-(\d+(?:\.\d+)+)(?:-beta|(-test\d+|-bench\d+|-BENCHV\d+|-(?:test|bench)-\d{4}-\d{2}-\d{2}(?:-[b-z])?))?\.fwsc")

def version_of(name):
    m = PKG_NAME.fullmatch(name)
    return tuple(int(x) for x in m[1].split(".")) if m else None

def newest_package(folder):
    found = [p for p in [*folder.glob("lrry-*.fwsc")] if version_of(p.name)]
    return max(found, key=lambda p: version_of(p.name), default=None)

def check_package(pkg):
    raw = pkg.read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_9\d{2,3}", product):
        raise SystemExit(f"{pkg}: identity {product!r} is not a L/RRY package (FM-1_9xx or FM-1_9xxx; L/RRY is FM-1_9177 from 2026-11-13)")
    if b"FELUCCA-LOADER-1" not in raw and b"L/RRY LOADER 1.0" not in raw:
        raise SystemExit(f"{pkg}: no L/RRY loader in it; the site ships only fm1pkg_make.py packages "
                         "(a package patched from an official one carries vendor files)")
    return raw, product

def main():
    ap = argparse.ArgumentParser(description="Make the L/RRY site folder")
    ap.add_argument("out", nargs="?", default=str(ROOT / "site"))
    ap.add_argument("--pkg")
    ap.add_argument("--emu")
    a = ap.parse_args()
    out = Path(a.out).resolve()
    pkg = Path(a.pkg) if a.pkg else (newest_package(BASE / "build") or BASE / "build" / "lrry-none.fwsc")
    emu = Path(a.emu) if a.emu else (BASE / "build" / "emu")
    if a.pkg and not pkg.is_file():
        raise SystemExit(f"--pkg {pkg}: no such file")
    if a.emu and not (emu / "index.html").is_file():
        raise SystemExit(f"--emu {emu}: no index.html in it")
    if out in (ROOT, BASE, HERE) or out == Path(out.anchor):
        raise SystemExit(f"refusing to use {out} as the output folder")
    if out.exists():
        shutil.rmtree(out)
    inst = out / "install"
    inst.mkdir(parents=True)
    (out / ".nojekyll").write_text("", encoding="utf-8")
    shutil.copy(HERE / "landing.html", out / "index.html")
    for js in ("fm1pkg.js", "fm1ota.js", "fm1backup.js", "installer_state.js", "brand.css", "header.css", "site.css", "site.js"):
        shutil.copy(HERE / js, out / js)

    for d in ("home", "manual"):
        shutil.copytree(HERE / d, out / d, ignore=shutil.ignore_patterns(".DS_Store"))
    shutil.copytree(HERE / "editor", out / "editor", ignore=shutil.ignore_patterns(".DS_Store"))
    shutil.copytree(HERE / "cheatsheet", out / "cheatsheet", ignore=shutil.ignore_patterns(".DS_Store"))

    html = (HERE / "install" / "index.html").read_text(encoding="utf-8")
    note = "no package: the installer says \"Build not yet attached\""
    if pkg.is_file():
        raw, product = check_package(pkg)
        ver = version_of(pkg.name)
        if not ver:
            raise SystemExit(f"{pkg.name}: the file name must be lrry-<version>.fwsc (the version is read from it)")
        vtxt = ".".join(map(str, ver)) + (PKG_NAME.fullmatch(pkg.name)[2] or "")
        shutil.copy(pkg, inst / pkg.name)
        if pkg.name != "lrry-latest.fwsc":
            shutil.copy(pkg, inst / "lrry-latest.fwsc")
        (inst / "lrry-version.json").write_text(json.dumps({"version": vtxt}) + "\n", encoding="utf-8")
        note = f"{pkg.name} ({len(raw)} B, {product}), version {vtxt}, also lrry-latest.fwsc + lrry-version.json"
    (inst / "index.html").write_text(html, encoding="utf-8")
    lic = BASE / "LICENSES"        # the package holds JieLi SDK files (Apache-2.0): the licence texts travel with it
    (inst / "LICENSES").mkdir()
    names = sorted(f.name for f in lic.glob("*.txt"))
    for n in names:
        shutil.copy(lic / n, inst / "LICENSES" / n)
    (inst / "LICENSES" / "index.html").write_text(
        '<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>L/RRY licences</title>'
        '<style>main { max-width: 600px; margin: 0 auto; padding: 0 16px 64px; }</style><link rel="stylesheet" href="../../brand.css">'
        '<header class="brandhead"><img class="logo" src="../../editor/img/lrry-logo-white.png" alt="L/RRY">'
        '<img class="desc" src="../../editor/img/stereo-field-morphing-white.png" alt="Stereo-Field Morphing Synthesizer by OSCILL/R"></header>'
        '<main><h1>Licence texts</h1><ul>'
        + "".join(f'<li><a href="{n}">{n}</a></li>' for n in names)
        + '</ul><p><a href="../LICENSING.md">LICENSING.md</a> · <a href="../LICENSE">LICENSE (GPL-3.0)</a> · '
          '<a href="https://github.com/oscillr/LRRY">Source code</a></p></main>\n', encoding="utf-8")
    for doc, src in (("LICENSE", ROOT / "LICENSE"), ("LICENSING.md", BASE / "LICENSING.md")):
        shutil.copy(src, inst / doc)

    if (BASE / "web" / "words").is_dir():
        shutil.copytree(BASE / "web" / "words", out / "words")

    if (emu / "index.html").is_file():
        shutil.copytree(emu, out / "emu", ignore=shutil.ignore_patterns("native.f32", "native_check*", ".DS_Store"))
        enote = f"from {emu}"
    else:
        (out / "emu").mkdir()
        (out / "emu" / "index.html").write_text(
            '<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">'
            "<title>L/RRY emulator</title>"
            '<body style="font:16px/1.6 -apple-system,Helvetica,Arial,sans-serif;max-width:600px;margin:48px auto;padding:0 16px">'
            "<h1>L/RRY</h1><p>Stereo-Field Morphing Synthesizer<br>by OSCILL/R</p>"
            "<p><b>The browser emulator is not attached yet.</b> It appears here when a release carries it.</p>"
            '<p><a href="../">Back</a> · <a href="https://github.com/oscillr/LRRY/releases">Releases</a> · '
            '<a href="https://github.com/oscillr/LRRY#try-it">Build it yourself</a></p></body>\n', encoding="utf-8")
        enote = "no emulator: placeholder page"
    print(f"site: {out}\n  installer: {note}\n  emu: {enote}")

if __name__ == "__main__":
    sys.exit(main())
