#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# to WebAssembly with Emscripten, plus the page. After X0X's web/emu/build.sh (charlesvestal/fm1-x0x, GPL-3.0).
set -e
cd "$(dirname "$0")/../.."
[ -f build/gen/lrry_tables.h ] || { echo "emu: run ./build.sh once first (build/gen)"; exit 1; }
command -v emcc >/dev/null 2>&1 || { echo "emu: no emcc (Emscripten)"; exit 1; }
python3 tools/gen_version.py build/gen/lrry_version.h
python3 tools/gen_words.py firmware/words.tsv web/words build/gen/ann_words.h
VERSION=$(sed -n 's/^#define LRRY_VERSION_STR "\(.*\)"/\1/p' build/gen/lrry_version.h)
mkdir -p build/emu/fonts
emcc ${EMU_OPT:--O2} -ffp-contract=off -std=gnu99 -w ${EMU_CFLAGS:-} \
    "-DLRRY_VERSION_SHOWN=\"$VERSION\"" "-DLRRY_TEST_MODE=${LRRY_TEST_MODE:-0}" -Ibuild/gen -Ifirmware/src \
    --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=33554432 -sFILESYSTEM=0 \
    -o build/emu/lrry.wasm web/emu/lrry_web.c
[ "${EMU_PREVIEW:-1}" = 0 ] && PREVIEW='' || PREVIEW=' (preview)'
sed -e "s|@VERSION@|$VERSION|g" -e "s|@PREVIEW@|$PREVIEW|g" web/emu/index.html > build/emu/index.html
cp web/emu/worklet.js build/emu/
cp web/emu/words.js build/emu/
rm -rf build/emu/reader && cp -R web/emu/reader build/emu/reader
cp web/emu/fonts/DotGothic16-subset.woff web/emu/fonts/OFL.txt build/emu/fonts/
mkdir -p build/emu/img && cp web/editor/img/lrry-logo-white.png web/editor/img/stereo-field-morphing-white.png build/emu/img/
echo "emu: build/emu ($(wc -c < build/emu/lrry.wasm | tr -d ' ') B wasm, $VERSION)"
