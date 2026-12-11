#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reference contour extraction for comparing a whole scene with a spaced sheet."""
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

ART = Path(__file__).resolve().parents[1] / "assets" / "subway"
SHEET_COLORS = ("91f0d0", "fcf2c4", "cc7780", "041d40", "b9bba0")


def paths(mask, color):
    result = []
    for contour in cv2.findContours(mask.astype("uint8"), cv2.RETR_LIST,
                                    cv2.CHAIN_APPROX_SIMPLE)[0]:
        if cv2.contourArea(contour) < 100:
            continue
        points = cv2.approxPolyDP(contour, 1.5, True).reshape(-1, 2)
        commands = "M " + " L ".join(f"{x} {y}" for x, y in points) + " Z"
        result.append(f'<path fill="none" stroke="#{color}" d="{commands}"/>')
    return result


def write(file, width, height, contours):
    (ART / file).write_text("\n".join([
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}">',
        *contours, "</svg>",
    ]))


def main():
    sheet = np.array(Image.open(ART / "sheet-input.png").convert("RGB"))
    contours = []
    for color in SHEET_COLORS:
        rgb = tuple(bytes.fromhex(color))
        contours += paths(np.all(sheet == rgb, axis=2), color)
    write("sheet-local-outline.svg", *sheet.shape[:2][::-1], contours)

    # Isolate the coral crown from the whole concept (including its internal
    # pale lettering holes); window and platform yellow fails the coral mask.
    concept = np.array(Image.open(ART / "concept.jpg").convert("RGB")).astype("int16")
    r, g, b = np.moveaxis(concept, 2, 0)
    coral = (r > 180) & (r - g > 75) & (r - b > 65) & (g < 157)
    write("concept-local-outline.svg", *concept.shape[:2][::-1], paths(coral, "ff694e"))


if __name__ == "__main__":
    main()
