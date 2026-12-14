#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Original LCD storyboard. Usage: concept.py OUTPUT_DIRECTORY."""
from pathlib import Path
import random
import sys
from PIL import Image, ImageDraw


def paint(seed, view, drop):
    rng = random.Random(seed)
    image = Image.new("RGB", (240, 100), "#141d30")
    d = ImageDraw.Draw(image)
    d.rectangle((0, 78, 239, 99), fill="#374756")
    d.rectangle((0, 14, 239, 77), fill="#393847")
    d.line((0, 78, 239, 78), fill="#91a6a8")
    room = Image.new("RGB", image.size, "#261c37")
    r = ImageDraw.Draw(room)
    accent = "#f783c6" if drop else "#7ad7bb"
    r.rectangle((0, 69, 239, 99), fill="#423453")
    r.line((0, 78, 239, 78), fill="#8c72aa")
    for x in range(0, 240, 20):
        r.line((x, 20, x+20, 12, x+20, 20), fill="#707591")
    r.line((0, 12, 239, 12), fill="#a29cbe")
    for x in (44, 121, 195):
        r.line((x, 20, x, 31), fill="#707591")
        r.polygon((x-4, 30, x+4, 30, x+19, 69, x-19, 69), fill="#593e73" if drop else "#294951")
        r.rectangle((x-6, 30, x+6, 33), fill=accent)
    for x in (32+rng.randrange(16), 164+rng.randrange(16)):
        r.rectangle((x, 43, x+21, 77), fill="#111122", outline="#8c72aa")
        for y in (49, 64):
            r.ellipse((x+4, y, x+17, y+10), outline="#b097c9")
    x = 88+rng.randrange(18)
    r.rectangle((x, 59, x+42, 77), fill="#181626", outline="#8c72aa")
    for dx in (4, 28):
        r.ellipse((x+dx, 56, x+dx+10, 61), outline=accent)
    r.line((x+11, 49, x+8, 40, x+14, 44, x+20, 37, x+26, 44, x+32, 40, x+29, 49, x+11, 49), fill=accent)
    r.line((211, 41, 224, 39, 217, 46, 222, 46, 210, 54, 213, 47, 209, 47, 211, 41), fill=accent)
    if view == "hold":
        return room
    left, top, right = {"entry": (143, 43, 184), "mixed": (18, 12, 190),
                        "exit": (16, 35, 74)}[view]
    d.rectangle((left-9, top-9, right+9, 77), fill="#29243b", outline="#7a7888")
    image.paste(room.crop((left, top, right+1, 78)), (left, top))
    d.line((left-2, 78, left-2, top-2, right+2, top-2, right+2, 78), fill=accent, width=2)
    d.line((left-6, 78, right+6, 78), fill=accent)
    return image


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    sheet = Image.new("RGB", (960, 400))
    for row, (seed, drop) in enumerate(((0x106, False), (0x106, True), (0x107, False), (0x107, True))):
        for col, view in enumerate(("entry", "mixed", "hold", "exit")):
            sheet.paste(paint(seed, view, drop), (col*240, row*100))
    sheet.save(out / "storyboard.png")
