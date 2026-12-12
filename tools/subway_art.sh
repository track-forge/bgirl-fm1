#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
mode=${1:-}
case "$mode" in
    ''|--check) ;;
    *) echo 'Usage: tools/subway_art.sh [--check]' >&2; exit 2 ;;
esac
art=assets/subway
adapter=lib/cyberart-fm1-adapter
python3 tools/trace_subway.py $mode "$art/pieces.json"
pieces=$(node -e 'console.log(require("./" + process.argv[1]).map(piece => piece.id).join(" "))' "$art/pieces.json")
for piece in $pieces; do
    node --input-type=module - "$art/$piece" <<'JS'
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const path = process.argv[2];
assert.equal(JSON.parse(readFileSync(path + '.cart.json', 'utf8')).svg,
  readFileSync(path + '.svg', 'utf8'), 'Cart artwork does not match normalized SVG');
JS
    python3 "$adapter/cart_lines.py" $mode "$art/$piece.cart.json" "$art/$piece.recipe.json"
    node "$adapter/export.mjs" $mode "$art/$piece.recipe.json" \
        "felucca/firmware/src/subway_art_$piece.h" "sw_$piece"
done
node "$adapter/export-catalog.mjs" $mode "$art/catalog.json" \
    "felucca/firmware/src/subway_art_catalog.h" sw subway_art_
