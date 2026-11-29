#!/usr/bin/env bash
# L/RRY release build: the FM-1 package from this repository's source, into release/. Used by .github/workflows/release.yml
# (the Firmware Hub's shared fm1-build workflow, which builds and signs the package on GitHub, so the Hub shows
# "Built from source on GitHub"); it runs the same on a computer with JIELI_TOOLCHAIN and AC79_SDK set. After DUELL's.
# The version is the VERSION file.
set -euo pipefail
cd "$(dirname "$0")"
ver="$(tr -d '[:space:]' < VERSION)"
python3 -m pip install --quiet fonttools        # the icon and font generators read the font files with it (the Hub's workflow installs only Pillow)
rm -rf release
mkdir -p release
cd lrry
python3 tools/build.py --release
cp "build/lrry-$ver-beta.fwsc" ../release/
cd ..
ls -l release
