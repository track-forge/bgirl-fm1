#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
stage_out=${1:-local/stage-rollout/after/native}
mkdir -p "$stage_out/ppm" felucca/build/host
cc -O1 -w -ffp-contract=off -DFELUCCA_VERSION='"1.8.1"' \
 -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip \
 -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen \
 -Ifelucca/firmware/src -Ifelucca/tests \
 -o felucca/build/host/stage_full_render tests/stage-full-render.c -lm
felucca/build/host/stage_full_render "$stage_out"
python3 felucca/tests/ui_render.py "$stage_out"
mkdir -p "$stage_out/subway/ppm"
cc -DBGIRL_SUBWAY_SPATIAL_TEST -O1 -w -ffp-contract=off -DFELUCCA_VERSION='"1.8.1"' \
 -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip \
 -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen \
 -Ifelucca/firmware/src -Ifelucca/tests \
 -o felucca/build/host/subway_render tests/subway-render.c -lm
felucca/build/host/subway_render "$stage_out/subway"
