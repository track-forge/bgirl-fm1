#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Each source tree must have its own generated headers from ./build.sh --web.
set -eu
cd "$(dirname "$0")/.."
candidate=$PWD
base=de8787ef16c3818ed81aed0a2d51a8cf40d47774
if [ "${3:-}" = --historical ]; then
    base=85e3c00950c68ae645cbc36f69663578eb388b69
fi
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
    viewport=-DSUBWAY_VIEWPORT_COMPARE
    if [ "$variant" = parent ]; then
        viewport=''
        root=$parent
    fi
    # cost.c includes the selected tree's harness via -Itests, whose
    # quoted paths then resolve the selected tree's own firmware.
    (
        cd "$root"
        cc -O2 -w -ffp-contract=off -DBGIRL_SUBWAY_COMPARE $viewport \
            -Itests -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip \
            -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen -Ifelucca/firmware/src \
            "$candidate/examples/cyberart-spike/cost.c" -lm -o "$out/$variant"
    )
done
for large in 0 1; do
    for mode in 0 1; do
        "$out/parent" "$mode" "$large" "$out/parent-$mode-$large"
        "$out/candidate" "$mode" "$large" "$out/candidate-$mode-$large"
        if [ "$mode" = 1 ] && [ "${3:-}" != --historical ]; then
            BGIRL_SUBWAY_GESTURES=1 "$out/candidate" "$mode" "$large" "$out/gestures-$mode-$large"
        fi
        for format in pcm project; do
            cmp "$out/parent-$mode-$large.$format" "$out/candidate-$mode-$large.$format"
            cmp "$out/parent-0-$large.$format" "$out/candidate-$mode-$large.$format"
            if [ "$mode" = 1 ] && [ "${3:-}" != --historical ]; then
                cmp "$out/parent-$mode-$large.$format" "$out/gestures-$mode-$large.$format"
            fi
        done
    done
done
for format in pcm project; do
    wc -c "$out"/*."$format"
    sha256sum "$out"/*."$format"
done
size -A "$out/parent" "$out/candidate" | awk '$1 ~ /^\.(text|data|bss|rodata)$/ || $0 ~ /file format/'
wc -c "$parent/felucca/build/emu/felucca.wasm" "$candidate/felucca/build/emu/felucca.wasm"
