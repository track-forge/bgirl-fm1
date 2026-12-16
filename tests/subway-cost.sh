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
parent_route_place=''
paint_gate=0
comparison_mode=${3:-}
unset BGIRL_SUBWAY_GESTURES
if [ "$comparison_mode" = --lighting ]; then
    base=8a39ef07cac8c7fe985650b998b0522435011770
    lighting=-DSUBWAY_LIGHTING_COMPARE
elif [ "$comparison_mode" = --warehouse-equipment ] || [ "$comparison_mode" = --warehouse-venues ] || [ "$comparison_mode" = --warehouse-repair ] || [ "$comparison_mode" = --warehouse ] || [ "$comparison_mode" = --generated ] || [ "$comparison_mode" = --waterfront ] ||
     [ "$comparison_mode" = --posters ] || [ "$comparison_mode" = --grounded ] ||
       { [ "$comparison_mode" = --transitions ] || [ "$comparison_mode" = --cutaway ]; }; then
    paint_gate=1
    base=4a9d49b8c2ac810ca08e9954942cf1a8a039ccf3
    lighting=-DSUBWAY_LIGHTING_COMPARE
    if [ "$comparison_mode" = --waterfront ]; then
        base=aa0268130312f1576199c06da9616d6442729ebf
        route_profile=-DSUBWAY_WATERFRONT_COMPARE
    fi
    if [ "$comparison_mode" = --warehouse-equipment ] || [ "$comparison_mode" = --warehouse-venues ] || [ "$comparison_mode" = --warehouse-repair ] || [ "$comparison_mode" = --warehouse ] || [ "$comparison_mode" = --posters ] || [ "$comparison_mode" = --grounded ] ||
       { [ "$comparison_mode" = --transitions ] || [ "$comparison_mode" = --cutaway ]; }; then
        base=8ddba226c233d396673c34e1d5a95f4dda10ded0
        if [ "$comparison_mode" = --grounded ]; then
            base=dadbe81b55f023c6f7df7a4e7407a7d6d1a09f2e
        fi
        if { [ "$comparison_mode" = --transitions ] || [ "$comparison_mode" = --cutaway ]; }; then
            base=3ad4d2f3d5d5d3d1e09b8b9ddb5015acefffa15d
        fi
        if [ "$comparison_mode" = --cutaway ]; then
            base=ff40cef67adb047bd2033abf5cc1f314ddc69662
        fi
        route_profile=-DSUBWAY_WATERFRONT_COMPARE
        parent_route_place=-DSUBWAY_ROUTE_PLACE
    fi
    if [ "$comparison_mode" = --warehouse ]; then
        base=c7bb1e5ba5ee8ca4736a6a684c16d0362ae43a7b
        route_profile="-DSUBWAY_WATERFRONT_COMPARE -DSUBWAY_WAREHOUSE_COMPARE"
        parent_route_place="-DSUBWAY_ROUTE_PLACE -DSUBWAY_WAREHOUSE_PARENT"
    fi
    if [ "$comparison_mode" = --warehouse-equipment ] || [ "$comparison_mode" = --warehouse-venues ]; then
        base=b2c962c4db0885e9176f948c076b48c84eeac97a
        route_profile="-DSUBWAY_WATERFRONT_COMPARE -DSUBWAY_WAREHOUSE_COMPARE"
        parent_route_place=-DSUBWAY_ROUTE_PLACE
    fi
    if [ "$comparison_mode" = --warehouse-equipment ]; then
        base=de8d8fda74d3132e12673079d5bc1a46114825a7
        route_profile="-DSUBWAY_WATERFRONT_COMPARE -DSUBWAY_WAREHOUSE_COMPARE"
        parent_route_place=-DSUBWAY_ROUTE_PLACE
    fi
    if [ "$comparison_mode" = --warehouse-repair ]; then
        base=82f69a6773f3c3717572486ebd1c8830aee3d1d4
        route_profile="-DSUBWAY_WATERFRONT_COMPARE -DSUBWAY_WAREHOUSE_COMPARE"
        parent_route_place=-DSUBWAY_ROUTE_PLACE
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
if [ "$comparison_mode" = --warehouse-equipment ] || [ "$comparison_mode" = --warehouse-venues ] || [ "$comparison_mode" = --warehouse-repair ] || [ "$comparison_mode" = --warehouse ] || [ "$comparison_mode" = --posters ] || [ "$comparison_mode" = --grounded ] ||
       { [ "$comparison_mode" = --transitions ] || [ "$comparison_mode" = --cutaway ]; }; then
    test -z "$(git -C "$parent" status --porcelain)"
    test -z "$(git status --porcelain)"
fi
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
        route_place=$parent_route_place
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
if [ "$comparison_mode" = --warehouse ] || [ "$comparison_mode" = --warehouse-repair ] || [ "$comparison_mode" = --warehouse-equipment ] || [ "$comparison_mode" = --warehouse-venues ]; then
    "$out/parent" --retained-grid > "$out/parent.route"
    "$out/candidate" --retained-grid > "$out/candidate.route"
    cmp "$out/parent.route" "$out/candidate.route"
    cat "$out/candidate.route"
fi
grep -hE "draw_subway|sw_scene|sw_warehouse" "$out"/*.su || :
rounds=1
if [ -n "$lighting" ]; then rounds=5; fi
run_cost() {
    name=$1
    shift
    if [ "$paint_gate" = 1 ]; then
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

if [ "$paint_gate" = 1 ]; then
    python3 tests/subway-paint-gate.py "$out"
fi
