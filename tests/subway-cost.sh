#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Each source tree must have its own generated headers from ./build.sh --web.
set -eu
cd "$(dirname "$0")/.."
candidate=$PWD
base=8adbff81138a2277b218df53e070cb68e4a0bcaf
parent=$(cd "$1" && pwd)
out=$2
mkdir -p "$out"
out=$(cd "$out" && pwd)
test "$parent" != "$candidate"
test "$(git -C "$parent" rev-parse HEAD)" = "$base"
test -z "$(git -C "$parent" status --porcelain --untracked-files=no)"
test -z "$(git status --porcelain --untracked-files=no)"
for variant in parent candidate; do
    root=$candidate
    macro=
    if [ "$variant" = parent ]; then
        root=$parent
        macro=-DBGIRL_SUBWAY_PARENT
    fi
    (
        cd "$root"
        cc -O2 -w -ffp-contract=off -DBGIRL_SUBWAY_COMPARE $macro \
            -Itests -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip \
            -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen -Ifelucca/firmware/src \
            "$candidate/examples/cyberart-spike/cost.c" -lm -o "$out/$variant"
    )
done
for large in 0 1; do
    "$out/parent" 0 "$large" "$out/parent-$large"
    for mode in 0 1; do
        "$out/candidate" "$mode" "$large" "$out/candidate-$mode-$large"
        for format in pcm project; do
            cmp "$out/parent-$large.$format" "$out/candidate-$mode-$large.$format"
        done
    done
done
sha256sum "$out"/parent-*.* "$out"/candidate-*.*
size -A "$out/parent" "$out/candidate" | awk '$1 ~ /^\.(text|data|bss|rodata)$/ || $0 ~ /file format/'
wc -c "$parent/felucca/build/emu/felucca.wasm" "$candidate/felucca/build/emu/felucca.wasm"
