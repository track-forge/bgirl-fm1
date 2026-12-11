#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compile a reviewed integer-polyline SVG cart into the adapter's V1 recipe."""
import argparse
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path

SVG = "{http://www.w3.org/2000/svg}"
PATH = re.compile(r"M (\d{1,3}) (\d{1,3})((?: L \d{1,3} \d{1,3})+)( Z)?")
RGB = re.compile(r"#[0-9a-f]{6}")


def rgb565(color):
    r, g, b = bytes.fromhex(color[1:])
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def compile_cart(cart):
    if set(cart) != {"format", "svg"} or cart["format"] != "svg-to-cyberart/1":
        raise ValueError("unknown cart format")
    svg = cart["svg"]
    if not isinstance(svg, str) or len(svg) > 65536 or re.search(r"[&]|<!|<\?", svg):
        raise ValueError("unsupported SVG data")
    root = ET.fromstring(svg)
    bounds = re.fullmatch(r"0 0 (\d{1,3}) (\d{1,3})", root.get("viewBox", ""))
    if root.tag != SVG + "svg" or set(root.attrib) != {"viewBox"} or not bounds:
        raise ValueError("expected a normalized SVG root and integer viewBox")
    w, h = map(int, bounds.groups())
    if not (1 <= w <= 255 and 1 <= h <= 255) or (root.text or "").strip():
        raise ValueError("invalid viewBox or root content")
    palette, segments = [0], []
    for shape in root:
        if (shape.tag != SVG + "path" or set(shape.attrib) != {"d", "fill", "stroke"}
                or list(shape) or (shape.text or "").strip() or (shape.tail or "").strip()
                or shape.get("fill") != "none" or not RGB.fullmatch(shape.get("stroke", ""))):
            raise ValueError("expected an opaque stroke-only normalized path")
        path = PATH.fullmatch(shape.get("d", ""))
        if not path:
            raise ValueError("expected explicit integer M/L/Z path")
        color = rgb565(shape.get("stroke"))
        if color not in palette[1:]:
            palette.append(color)
        role = palette.index(color, 1)
        coords = list(map(int, re.findall(r"\d+", path[0])))
        points = list(zip(coords[::2], coords[1::2]))
        if any(x > w or y > h for x, y in points):
            raise ValueError("path outside viewBox")
        if path[4]:
            points.append(points[0])
        for start, end in zip(points, points[1:]):
            if start == end:
                raise ValueError("degenerate segment")
            segments.append(["line", role, *start, *end])
    if len(palette) > 4 or not 1 <= len(segments) <= 32:
        raise ValueError("V1 palette or segment budget exceeded")
    return {"version": 1, "palette": palette + [0] * (4 - len(palette)), "segments": segments}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        if args.input.stat().st_size > 393344:
            raise ValueError("cart too large")
        recipe = compile_cart(json.loads(args.input.read_text()))
    except (ValueError, TypeError, ET.ParseError) as error:
        parser.error(str(error))
    output = json.dumps(recipe, separators=(",", ":")) + "\n"
    if args.check:
        if args.output.read_text() != output:
            parser.error("generated recipe is out of date")
    else:
        args.output.write_text(output)


if __name__ == "__main__":
    main()
