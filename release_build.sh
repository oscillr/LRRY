#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
ver="$(tr -d '[:space:]' < VERSION)"
python3 -m pip install --quiet fonttools
rm -rf release
mkdir -p release
cd lrry
python3 tools/build.py --release
case "$ver" in 0.*) pkg="lrry-$ver-beta.fwsc" ;; *) pkg="lrry-$ver.fwsc" ;; esac
cp "build/$pkg" ../release/
cd ..
ls -l release
