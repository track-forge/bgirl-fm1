#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/../.."
out=${1:-local/cyberart-spike/cost}
mkdir -p "$out"
flags="-O2 -ffp-contract=off -w -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen -Ifelucca/firmware/src"
cc $flags examples/cyberart-spike/cost.c -lm -o "$out/control"
cc $flags -DBGIRL_CYBERART_SPIKE examples/cyberart-spike/cost.c -lm -o "$out/candidate"
for large in 0 1; do
    "$out/control" 0 "$large" "$out/control-$large"
    for mode in 0 1 2; do
        "$out/candidate" "$mode" "$large" "$out/candidate-$mode-$large"
        for suffix in pcm project; do
            cmp "$out/control-$large.$suffix" "$out/candidate-$mode-$large.$suffix"
        done
    done
done
sha256sum "$out/control-"*.*
size -A "$out/control" "$out/candidate" | awk '$1 ~ /^\.(text|data|bss|rodata)$/ || $0 ~ /file format/'
