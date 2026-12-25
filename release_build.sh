#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
ver="$(tr -d '[:space:]' < VERSION)"
python3 -m pip install --quiet fonttools
rm -rf release
mkdir -p release
cd lrry
python3 tools/build.py --release
cp "build/lrry-$ver-beta.fwsc" ../release/
cd ..
ls -l release
