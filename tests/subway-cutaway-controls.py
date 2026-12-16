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

door_fixtures = {
    "frozen-warehouse": (
        "int world=sw_room_world(route);\n    sw_geometry.left=left;",
        "int world=32;\n    sw_geometry.left=left;", "Warehouse duration/motion raster failure"),
    "short-warehouse": (
        "sw_fill(left,0,right-1,100,SW_ROOM_WALL);",
        "sw_fill(left,0,right-1,100,world>200?SW_SHADOW:SW_ROOM_WALL);",
        "Warehouse duration/motion raster failure"),
    "detached-exit": (
        "sw_line(left-p.trim,SW_FLOOR,right+p.trim,SW_FLOOR,SW_RAIL);",
        "if (!p.exit) sw_line(left-p.trim,SW_FLOOR,right+p.trim,SW_FLOOR,SW_RAIL);",
        "Warehouse portal sill raster failure portal=1"),
}
light_fixtures = {
    "oversize-beam": (
        "int beam_height=clamp(sw_screen_y(70)-beam_top,1,CA_FM1_LIGHT_H);",
        "int beam_height=sw_screen_y(70)-beam_top;", "Warehouse wall beam raster failure"),
    "flat-beat": (
        "drop?0xf81f:0x47fe,2+beat+2*drop);",
        "drop?0xf81f:0x47fe,2+2*drop);", "Warehouse wall beam raster failure"),
    "flat-drop": (
        "drop?0xf81f:0x47fe,2+beat+2*drop);",
        "0x47fe,2+beat);", "Warehouse wall beam raster failure"),
    "beam-over-mask": (
        "sw_fill(left-p.trim,bottom,right+p.trim,100,SW_MORTAR);",
        "sw_fill(left-p.trim,bottom,right+p.trim,100,SW_MORTAR); sw_lighting.before[2]=sw_geometry.count;",
        "Warehouse portal beam occlusion failure"),
}
attachment_fixtures = {
    "deck-detached": ("sw_art(&sw_venue_deck_recipe,deck,59,1,structure);",
                       "sw_art(&sw_venue_deck_recipe,deck+7,59,1,structure);",
                       "fan-attach", "fan-attach"),
    "emitter-detached": ("sw_fill(deck+16,76,deck+20,SW_EMITTER_Y,SW_EMITTER);",
                          "sw_fill(deck+23,76,deck+27,SW_EMITTER_Y,SW_EMITTER);",
                          "fan-attach", "fan-attach"),
    "wash-detached": ("sw_receive_light(2,lamp,beam_top,64,beam_height,",
                      "sw_receive_light(2,lamp+8,beam_top,64,beam_height,", "wash-attach", "wash attachment"),
    "fan-detached": ("sw_line(emitter,SW_EMITTER_Y,emitter+swing+ray,97,SW_LASER);",
                     "sw_line(emitter+7,SW_EMITTER_Y,emitter+7+swing+ray,97,SW_LASER);",
                     "fan-attach", "fan-attach"),
    "fan-frozen": ("unsigned cycle=word&(SW_BAR-1);", "unsigned cycle=0;",
                   "fan-motion", "fan-motion"),
    "fan-over-mask": ("sw_line(emitter,SW_EMITTER_Y,emitter+swing+ray,97,SW_LASER);",
                      "{ sw_geometry.left=0; sw_geometry.right=SW_WIDTH; "
                      "sw_line(emitter,SW_EMITTER_Y,emitter+swing+ray,97,SW_LASER); "
                      "sw_geometry.left=left; sw_geometry.right=right; }",
                      "fan-mask", "fan-mask"),
}
mount_fixture = (
    "if (!i) sw_observe_rect(SW_OBS_MOTIF,parent.x,x,sw_screen_y(y),xx,sw_screen_y(yy));",
    "if (parent.x==120 && face.top==22 && face.right==247) { x+=25; xx+=25; } "
    "if (!i) sw_observe_rect(SW_OBS_MOTIF,parent.x,x,sw_screen_y(y),xx,sw_screen_y(yy));",
    "Warehouse flyer mount raster failure",
)
all_fixtures = {"flyer-mount": mount_fixture, **fixtures, **door_fixtures, **light_fixtures,
                **{k: (old, new, f"Warehouse {witness} failure")
                   for k, (old, new, _, witness) in attachment_fixtures.items()}}
for name in sys.argv[2:] or all_fixtures:
    mutation = all_fixtures[name]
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
    env = ({"BGIRL_NATIVE_VENUE_MOUNT": "1"} if name == "flyer-mount" else
           {"BGIRL_NATIVE_DOOR_ORACLE": attachment_fixtures[name][2]} if name in attachment_fixtures else
           {"BGIRL_NATIVE_DOOR_ORACLE": "lights"} if name in light_fixtures else
           {"BGIRL_NATIVE_DOOR_ORACLE": "path"} if name in door_fixtures else
           {"BGIRL_NATIVE_MASK_ORACLE": "1"})
    result = subprocess.run([str(exe), str(out)], text=True, capture_output=True,
                            env={**os.environ, **env})
    (out / f"{name}.log").write_text(result.stdout + result.stderr)
    if mutation:
        message = witness if name in door_fixtures or name in light_fixtures or name in attachment_fixtures or name == "flyer-mount" else f"Cutaway {witness} "
        if result.returncode != 1 or message not in result.stderr:
            raise RuntimeError(f"{name}: expected {witness}; see {out / (name + '.log')}")
        print(f"{name}: rejected by {witness}", flush=True)
    else:
        result.check_returncode()
        print("positive: PASS", flush=True)
fixture.unlink()
exe.unlink()
