#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reproduce the offline outline from the retained generated sheet input."""
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parent
source = Image.open(root / "sheet-input.png").convert("RGB")
flat = Image.new("RGB", source.size, "#aa00aa")
for y in range(153, 489):
    for x in range(40, 608):
        if 171 <= x <= 202 or 450 <= x <= 467:
            continue
        r, g, b = source.getpixel((x, y))
        if r < 66 and g < 87:
            flat.putpixel((x, y), (24, 36, 62))
        elif r < 110 and g < 141:
            flat.putpixel((x, y), (71, 98, 151))
        elif x > 472 and g > 180 and r > 145:
            flat.putpixel((x, y), (127, 228, 200))
flat = flat.resize((480, 480), Image.Resampling.NEAREST)
flat.save(root / "sheet-flat.png")
pixels = np.asarray(flat)
dark = (24, 36, 62)
paths = []
for (x0, y0, x1, y1), minimum in [
    ((34, 121, 124, 362), 2),   # pier
    ((152, 182, 335, 277), 2),  # skyline
    ((354, 223, 454, 280), 10), # tagged plinth
]:
    mask = np.uint8((pixels[y0:y1, x0:x1] == dark).all(axis=2))
    contours, _ = cv2.findContours(mask, cv2.RETR_LIST, cv2.CHAIN_APPROX_SIMPLE)
    for contour in sorted(contours, key=cv2.contourArea, reverse=True):
        if cv2.contourArea(contour) < minimum:
            break
        simplified = cv2.approxPolyDP(contour, 0.8, True).reshape((-1, 2))
        points = " L ".join(f"{x+x0} {y+y0}" for x, y in simplified)
        paths.append(f'<path d="M {points} Z" fill="none" stroke="#18243e"/>')
(root / "offline-outline.svg").write_text(
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 480">\n' +
    '\n'.join(paths) + '\n</svg>\n')
