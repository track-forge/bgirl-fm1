#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/../.."
out=${1:-local/cyberart-spike}
mkdir -p "$out/ppm" felucca/build/host
cc -O1 -ffp-contract=off -w -DFELUCCA_VERSION='"1.8.1"' \
  -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip -Ifelucca/firmware/bsp/boards/fm1 \
  -Ifelucca/build/gen -Ifelucca/firmware/src -Ifelucca/tests \
  examples/cyberart-spike/native-test.c -lm -o felucca/build/host/street-test
felucca/build/host/street-test "$out"
