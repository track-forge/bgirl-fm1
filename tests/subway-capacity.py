#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Instrument a preprocessed native renderer; never edit firmware in place."""

import argparse
import os
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("out", type=Path)
args = parser.parse_args()
os.chdir(Path(__file__).resolve().parents[1])
out = args.out.resolve()
out.mkdir(parents=True, exist_ok=True)
cc = os.environ.get("CC", "cc")
includes = ["-I" + p for p in (
    "felucca/firmware/hal", "felucca/firmware/bsp/chip",
    "felucca/firmware/bsp/boards/fm1", "felucca/build/gen", "felucca/firmware/src")]
source = subprocess.check_output(
    [cc, *includes, "-E", "tests/subway-capacity.c"], text=True)


def replace(old, new):
    if source.count(old) != 1:
        raise SystemExit(f"Capacity instrumentation requires exactly one anchor: {old}")
    return source.replace(old, new, 1)


source = replace("int main(int argc, char **argv)",
                 "int subway_render_main(int argc, char **argv)")

# The test tags additive submissions, does not replace projection or mounting,
# and makes discarded strokes/washes observable before their production caps.
source = replace("static void sw_receive_light(", """
enum { FIXED, GEAR, FLYER = GEAR+7, LAMP = FLYER+7, GROUPS = LAMP+4 };
static unsigned group, accepted[GROUPS], wash[SW_LIGHT_LAYERS][GROUPS];
static unsigned cast_bits, flyer_bits, lamp_bits;
static int poster_bay, poster_variant, rare_all;
static void sw_receive_light(""")
source = replace("if (sw_lighting.count[layer] == SW_LIGHTS_PER_LEVEL)",
                 "wash[layer][group]++;\n    if (sw_lighting.count[layer] == SW_LIGHTS_PER_LEVEL)")
source = replace("sw_stroke stroke[SW_CAP];", "sw_stroke stroke[1024];")
source = replace("if (sw_geometry.count == SW_CAP)",
                 "accepted[group]++;\n    if (sw_geometry.count == 1024)")
source = replace("sw_posters.street = sw_cast_poster(SW_STREET,&sw_slot_street);",
                 "sw_posters.street = (sw_cast){poster_bay,poster_variant,SW_LIGHT};")
source = replace("int x = p.x+35+(int)(sw_detail(SW_STREET,p.cell,4,91)&31);",
                 "group=LAMP+((unsigned)p.cell&3);\n        int x=p.x+35+(int)lamp_bits;")
source = replace("sw_line(x+9,y+38,x+15,y+38,SW_LIGHT);",
                 "sw_line(x+9,y+38,x+15,y+38,SW_LIGHT);\n        group=FIXED;")
source = replace("sw_waterfront(phase,-eye);",
                 "capacity_unexpected_exterior();")
source = replace("sw_platform(local,phase % (8u*SW_BAR),SW_RISE-eye);",
                 "capacity_unexpected_exterior();")
source = replace("static void sw_upper(", """
static void capacity_unexpected_exterior(void) {
    fputs("Unbounded exterior builder in warehouse pose\\n", stderr);
    abort();
}
static void sw_upper(""")
source = replace("int emitter=sw_deck(base,sw_venue_hash(room.visit,cell,23))+18;",
                 "int emitter=sw_deck(base,cast_bits)+18;")
source = replace("for (int ray=-12; ray<=12; ray+=12)\n            sw_line(emitter,SW_EMITTER_Y,emitter+swing+ray,97,SW_LASER);",
                 """/* The extreme toward the aperture dominates every intervening
                  * ray: both endpoint heights lie strictly inside the viewport. */
        swing=emitter<left ? 28 : emitter>=right ? -28 : 0;
        group=GEAR+cell+1;
        for (int ray=-12; ray<=12; ray+=12)
            sw_line(emitter,SW_EMITTER_Y,emitter+swing+ray,97,SW_LASER);
        group=FIXED;""")
source = replace("uint32_t cast=sw_venue_hash(room.visit,cell,23);", "uint32_t cast=cast_bits;")
source = replace("sw_line(lamp,20,lamp,SW_LENS_TOP,SW_ROOM_TRIM);",
                 "group=GEAR+cell+1;\n        sw_line(lamp,20,lamp,SW_LENS_TOP,SW_ROOM_TRIM);")
source = replace("uint32_t flyer=sw_venue_hash(room.visit,cell,41);",
                 "group=FLYER+cell+1;\n        uint32_t flyer=flyer_bits;")
source = replace("int raven=cell==room.raven;", "int raven=rare_all || cell==room.raven;")
source = replace("flyer&512 ? SW_SHADOW : SW_ROOM_PAPER);",
                 "flyer&512 ? SW_SHADOW : SW_ROOM_PAPER);\n        group=FIXED;")

instrumented = out / "capacity.i"
instrumented.write_text(source)
binary = out / "capacity"
subprocess.run([cc, "-O2", "-w", "-ffp-contract=off", str(instrumented),
                "-lm", "-o", str(binary)], check=True)
subprocess.run([str(binary)], check=True)
