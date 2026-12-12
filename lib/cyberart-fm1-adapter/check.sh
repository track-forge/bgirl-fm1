#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")"
work=$(mktemp -d "${TMPDIR:-/tmp}/cyberart-fm1-check.XXXXXX")
trap 'rm -rf "$work"' EXIT
node tests/recipe.mjs
node tests/catalog.mjs
node export.mjs --check examples/signal.json examples/signal.h signal
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I. -Iexamples tests/native.c -o "$work/native"
"$work/native"
echo 'Generated table and native callbacks PASS'
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I. tests/project.c -o "$work/project"
"$work/project" > "$work/project.txt"
node tests/project.mjs "$work/project.txt"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -I. tests/light.c -o "$work/light"
"$work/light" > "$work/light.txt"
node tests/light.mjs "$work/light.txt"
