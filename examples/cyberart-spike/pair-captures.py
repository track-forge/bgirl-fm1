#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pair eight real target frames captured from the same recipe tape."""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

native, browser, output = map(Path, sys.argv[1:])
frames = []
for step in range(8):
    paired = Image.new("RGB", (960, 290), "#101923")
    labels = ImageDraw.Draw(paired)
    labels.text((10, 8), "Chromium + CyberArt 0.0.12", fill="white")
    labels.text((494, 8), "Host LCD NORMAL", fill="white")
    labels.text((734, 8), "Host LCD LARGE", fill="white")
    phase = step * 1024
    labels.text((10, 273), f"Street Signal | seed 102 | phase {phase}/65536 bar | 120 BPM replay",
                fill="white")
    with Image.open(browser / f"replay-{step}.png") as art:
        paired.paste(art.resize((478, 240), Image.Resampling.LANCZOS), (8, 24))
    for x, mode in ((486, "normal"), (726, "large")):
        with Image.open(native / "ppm" / f"STREET_{mode}-{step}.ppm") as lcd:
            paired.paste(lcd, (x, 24))
    frames.append(paired)
frames[0].save(output, save_all=True, append_images=frames[1:], duration=60, loop=0)
