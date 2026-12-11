#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Each source tree must have its own generated headers from ./build.sh --web.
set -eu
cd "$(dirname "$0")/.."
candidate=$PWD
base=de8787ef16c3818ed81aed0a2d51a8cf40d47774
lighting=''
negative_control=''
route_profile=''
comparison_mode=${3:-}
unset BGIRL_SUBWAY_GESTURES
if [ "$comparison_mode" = --lighting ]; then
    base=8a39ef07cac8c7fe985650b998b0522435011770
    lighting=-DSUBWAY_LIGHTING_COMPARE
elif [ "$comparison_mode" = --generated ] || [ "$comparison_mode" = --waterfront ]; then
    base=4a9d49b8c2ac810ca08e9954942cf1a8a039ccf3
    lighting=-DSUBWAY_LIGHTING_COMPARE
    if [ "$comparison_mode" = --waterfront ]; then
        base=aa0268130312f1576199c06da9616d6442729ebf
        route_profile=-DSUBWAY_WATERFRONT_COMPARE
    fi
    if [ "${4:-}" = --paint-negative-control ]; then
        negative_control=-DBGIRL_PAINT_NEGATIVE_CONTROL
        echo "Negative control: adding 100 us to each candidate SUBWAY paint"
    fi
elif [ "${3:-}" = --historical ]; then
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
if [ -n "$lighting" ]; then git merge-base --is-ancestor "$base" HEAD; fi
for variant in parent candidate; do
    root=$candidate
    paint_probe=$negative_control
    viewport=-DSUBWAY_VIEWPORT_COMPARE
    route_place=-DSUBWAY_ROUTE_PLACE
    if [ "$variant" = parent ]; then
        if [ -z "$lighting" ]; then viewport=''; fi
        root=$parent
        paint_probe=''
        route_place=''
    fi
    # cost.c includes the selected tree's harness via -Itests, whose
    # quoted paths then resolve the selected tree's own firmware.
    (
        cd "$root"
        cc -O2 -w -ffp-contract=off -DBGIRL_SUBWAY_COMPARE $viewport $lighting $route_profile $route_place $paint_probe -fstack-usage \
            -Itests -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip \
            -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen -Ifelucca/firmware/src \
            "$candidate/examples/cyberart-spike/cost.c" -lm -o "$out/$variant"
    )
done
rounds=1
if [ -n "$lighting" ]; then rounds=5; fi
run_cost() {
    name=$1
    shift
    if [ "$comparison_mode" = --generated ] || [ "$comparison_mode" = --waterfront ]; then
        log="$out/round-$round-$name.log"
        "$@" >"$log"
        cat "$log"
    else
        "$@"
    fi
}
round=1
while [ "$round" -le "$rounds" ]; do
    echo "round=$round"
    for large in 0 1; do
        for mode in 0 1; do
            if [ $((round % 2)) = 0 ]; then variants='candidate parent'; else variants='parent candidate'; fi
            for variant in $variants; do
                echo "$variant standard mode=$mode large=$large"
                run_cost "$variant-$mode-$large" "$out/$variant" "$mode" "$large" "$out/$variant-$mode-$large"
                if [ "$mode" = 1 ] && [ -n "$lighting" ]; then
                    echo "$variant gestures mode=$mode large=$large"
                    run_cost "$variant-gestures-$mode-$large" env BGIRL_SUBWAY_GESTURES=1 \
                        "$out/$variant" "$mode" "$large" "$out/$variant-gestures-$mode-$large"
                fi
            done
            if [ "$mode" = 1 ] && [ "${3:-}" != --historical ] && [ -z "$lighting" ]; then
                BGIRL_SUBWAY_GESTURES=1 "$out/candidate" "$mode" "$large" "$out/gestures-$mode-$large"
            fi
            for format in pcm project; do
                test -s "$out/parent-$mode-$large.$format"
                if [ "$mode" = 1 ] && [ -n "$lighting" ]; then
                    for variant in parent candidate; do
                        cmp "$out/parent-$mode-$large.$format" "$out/$variant-gestures-$mode-$large.$format"
                    done
                fi
                cmp "$out/parent-$mode-$large.$format" "$out/candidate-$mode-$large.$format"
                cmp "$out/parent-0-$large.$format" "$out/candidate-$mode-$large.$format"
                if [ "$mode" = 1 ] && [ "${3:-}" != --historical ] && [ -z "$lighting" ]; then
                    cmp "$out/parent-$mode-$large.$format" "$out/gestures-$mode-$large.$format"
                fi
            done
        done
    done
    round=$((round+1))
done
for format in pcm project; do
    wc -c "$out"/*."$format"
    sha256sum "$out"/*."$format"
done
size -A "$out/parent" "$out/candidate" | awk '$1 ~ /^\.(text|data|bss|rodata)$/ || $0 ~ /file format/'
wc -c "$parent/felucca/build/emu/felucca.wasm" "$candidate/felucca/build/emu/felucca.wasm"

if [ "$comparison_mode" = --generated ] || [ "$comparison_mode" = --waterfront ]; then
    python3 tests/subway-paint-gate.py "$out"
fi
