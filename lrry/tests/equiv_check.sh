#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Before / after sound check: tests/equiv_render.c built against today's firmware and against OLD (a folder holding the firmware
# from before a change as firmware/ and its tests/ as tests/), the same random sets rendered by both, every hash equal.
#   tests/equiv_check.sh OLD [SETS]        (from lrry; SETS default 60, 3 s of sound each)
OLD=$1; SETS=${2:-60}
[ -d "$OLD/firmware/src" ] && [ -f "$OLD/tests/hostsim.c" ] || { echo "equiv: OLD needs firmware/src and tests/hostsim.c"; exit 2; }
OUT=build/host/equiv; mkdir -p "$OUT"
cp tests/equiv_render.c "$OLD/tests/equiv_render.c"
F="-O2 -w -DHOST_MIX_FOLLOWS_MASTER=1 -DLRRY_TEST_MODE=1 -Ibuild/gen_test -Ibuild/gen"
cc $F -Ifirmware/src -Itests -DLRRY_VERSION_SHOWN='"x"' -o $OUT/new tests/equiv_render.c -lm || { echo "equiv: today's build does not compile"; exit 1; }
cc $F -DOLD_TREE -I"$OLD/firmware/src" -I"$OLD/tests" -DLRRY_VERSION_SHOWN='"x"' -o $OUT/old "$OLD/tests/equiv_render.c" -lm || { echo "equiv: the old build does not compile"; exit 1; }
$OUT/new ranges > $OUT/new.r; $OUT/old ranges > $OUT/old.r
sort $OUT/new.r > $OUT/new.s; sort $OUT/old.r > $OUT/old.s
comm -12 $OUT/new.s $OUT/old.s > $OUT/common.r
echo "equiv: $(wc -l < $OUT/common.r | tr -d ' ') parameters with the same range in both builds ($(comm -3 $OUT/new.s $OUT/old.s | wc -l | tr -d ' ') differ and are left at their sound's value)"
$OUT/new render $OUT/common.r $SETS > $OUT/new.h || { echo "equiv: today's render failed"; exit 1; }
$OUT/old render $OUT/common.r $SETS > $OUT/old.h || { echo "equiv: the old render failed"; exit 1; }
if cmp -s $OUT/new.h $OUT/old.h; then echo "equiv: all $SETS sets give the same samples: PASS"; exit 0; fi
echo "equiv: $(diff $OUT/new.h $OUT/old.h | grep -c '^<') of $SETS sets differ: FAIL"; diff $OUT/new.h $OUT/old.h | head -10; exit 1
