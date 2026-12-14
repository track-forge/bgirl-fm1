#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Run independent destructive raster fixtures after the web headers exist.

Usage: python3 tests/subway-cutaway-controls.py .powderline/cutaway-controls
"""
import os
from pathlib import Path
import subprocess
import sys

os.chdir(Path(__file__).resolve().parents[1])
out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
cc = os.environ.get("CC", "cc")
flags = ["-O2", "-w", "-ffp-contract=off", "-DBGIRL_SUBWAY_SPATIAL_TEST"]
includes = ["-I" + p for p in (
    "felucca/firmware/hal", "felucca/firmware/bsp/chip",
    "felucca/firmware/bsp/boards/fm1", "felucca/build/gen", "felucca/firmware/src")]
source = "tests/subway-render.c"
baseline = subprocess.check_output([cc, *flags, *includes, "-E", source], text=True)
fixtures = {
    "positive": None,
    "wall": ("int right=SW_WIDTH-1;", "int right=SW_WIDTH-1-24;", "tile"),
    "tile": ("sw_fill(0,y+6,right,y+42,SW_TILE);",
             "sw_fill(0,y+6,right,y+42,SW_TILE_LOW);", "tile"),
    "lower-tile": ("sw_fill(0,y+43,right,y+63,SW_TILE_LOW);",
                   "sw_fill(0,y+43,right,y+63,SW_TILE);", "lower tile"),
    "tile-joints": ("sw_art(&sw_cutaway_tile_recipe,tile.x,y+6,1,tile_ink);",
                    "(void)tile;", "tile joints missing"),
    "mortar": ("sw_fill(0,y+64,right,floor-1,SW_MORTAR);",
               "sw_fill(0,y+64,right,floor-1,SW_SHADOW);", "mortar"),
    "slab": ("sw_fill(0,floor,right,floor+3,SW_STEEL);",
             "sw_fill(0,floor,right,floor+3,SW_MORTAR);", "slab"),
    "foundation": ("sw_fill(0,floor+4,right,floor+21,SW_SHADOW);",
                   "sw_fill(0,floor+4,right,floor+21,SW_STEEL);", "foundation"),
    "upper-post": ("sw_art(&sw_cutaway_post_recipe,x,y-15,-a->facing,post_ink);",
                   "if (a->layer!=SW_UPPER) sw_art(&sw_cutaway_post_recipe,x,y-15,-a->facing,post_ink);",
                   "upper join"),
    "lower-post": ("sw_art(&sw_cutaway_post_recipe,x+span,y+rise-15,-b->facing,post_ink);",
                   "if (b->layer!=SW_LOWER) sw_art(&sw_cutaway_post_recipe,x+span,y+rise-15,-b->facing,post_ink);",
                   "lower join"),
    "tread": ("sw_line(left,p,right,p,SW_RAIL);", "(void)left;", "tread"),
    "closed-well": ("sw_fill(left,(p<q?p:q)-16,right-1,(p>q?p:q)+2,SW_SHADOW);",
                    "sw_fill(left,(p<q?p:q)-16,right-1,(p>q?p:q)+2,SW_TILE);", "open well"),
}

for name, mutation in fixtures.items():
    fixture = out / "fixture.i"
    exe = out / "render"
    if mutation:
        old, new, witness = mutation
        if baseline.count(old) != 1:
            raise RuntimeError(f"{name}: fixture source must match exactly once")
        fixture.write_text(baseline.replace(old, new))
    else:
        fixture.write_text(baseline)
    subprocess.run([cc, *flags, str(fixture), "-lm", "-o", str(exe)], check=True)
    result = subprocess.run([str(exe), str(out)], text=True, capture_output=True,
                            env={**os.environ, "BGIRL_NATIVE_MASK_ORACLE": "1"})
    (out / f"{name}.log").write_text(result.stdout + result.stderr)
    if mutation:
        if result.returncode != 1 or f"Cutaway {witness} " not in result.stderr:
            raise RuntimeError(f"{name}: expected {witness}; see {out / (name + '.log')}")
        print(f"{name}: rejected by {witness}", flush=True)
    else:
        result.check_returncode()
        print("positive: PASS", flush=True)
fixture.unlink()
exe.unlink()
