#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Bake editor-selected edge landmarks from the raw SVG into LCD polylines.

Selections are in raw viewBox coordinates; the nearest real contour must be
within maxSnap. The selected contour is not silently replaced by the landmark.
"""
import argparse
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path

from svgpathtools import CubicBezier, Line, QuadraticBezier, parse_path

SVG = "{http://www.w3.org/2000/svg}"


def nearest(p, a, b):
    d = b - a
    t = ((p - a) * d.conjugate()).real / abs(d)**2 if d else 0
    return a + d * max(0, min(t, 1))


def flatten(curve, tolerance, depth=0):
    if isinstance(curve, Line):
        return [curve.start, curve.end]
    if not isinstance(curve, (CubicBezier, QuadraticBezier)):
        raise ValueError("only line and Bezier paths are supported")
    controls = curve.bpoints()[1:-1]
    if all(abs(p - nearest(p, curve.start, curve.end)) <= tolerance for p in controls):
        return [curve.start, curve.end]
    if depth == 16:
        raise ValueError("could not flatten within error bound")
    a, b = curve.split(0.5)
    return flatten(a, tolerance, depth + 1)[:-1] + flatten(b, tolerance, depth + 1)


def read_paths(source, tolerance):
    data = source.read_text()
    if re.search(r"<!|[&]", data):
        raise ValueError("unsupported SVG directives")
    root = ET.fromstring(data)
    if root.tag != SVG + "svg":
        raise ValueError("expected an SVG document")
    contours = []
    definitions = {child.get("id"): child for defs in root.findall(SVG + "defs")
                   for child in defs if child.tag == SVG + "g" and child.get("id")}
    allowed = {
        "svg": {"viewBox", "width", "height"}, "g": {"id", "opacity", "fill"},
        "path": {"d", "fill", "fill-rule", "stroke", "stroke-width", "opacity",
                 "fill-opacity", "stroke-opacity"},
        "defs": set(), "use": {"href", "x", "y"},
        "linearGradient": {"id", "x1", "x2", "y1", "y2"},
        "stop": {"offset", "stop-color", "stop-opacity"},
    }
    for el in root.iter():
        name = el.tag.removeprefix(SVG)
        if not el.tag.startswith(SVG) or name not in allowed:
            raise ValueError(f"unsupported SVG element: {el.tag}")
        extra = set(el.attrib) - allowed[name]
        if extra:
            raise ValueError(f"unsupported SVG attributes: {sorted(extra)}")

    def visit(el, offset=0j, expanding=False):
        if el.tag == SVG + "defs":
            return
        if el.tag == SVG + "use":
            href = el.get("href", "")
            if expanding or not href.startswith("#") or href[1:] not in definitions:
                raise ValueError("unsupported use target")
            d = complex(float(el.get("x", "0")), float(el.get("y", "0")))
            visit(definitions[href[1:]], offset + d, True)
            return
        if el.tag == SVG + "path":
            if not re.fullmatch(r"[MmLlHhVvCcQqZz0-9., +eE\s-]+", el.attrib["d"]):
                raise ValueError("unsupported path command")
            edges = []
            for curve in parse_path(el.attrib["d"]):
                pts = [p + offset for p in flatten(curve, tolerance)]
                edges.extend(zip(pts, pts[1:]))
            contours.append(edges)
            return
        for child in el:
            visit(child, offset, expanding)

    visit(root)
    return contours


def normalize(spec, source):
    x, y, sw, sh = spec["crop"]
    w, h = spec["size"]
    tolerance = 0.15 / max(w / sw, 2.2 * h / sh)
    contours = read_paths(source, tolerance)
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}">']
    for feature in spec["features"]:
        choices = [edge for i in feature["paths"] for edge in contours[i]]
        points = []
        for anchor in feature["points"]:
            p = complex(*anchor)
            q = min((nearest(p, a, b) for a, b in choices), key=lambda q: abs(p - q))
            if abs(p - q) > spec["maxSnap"]:
                raise ValueError(f'{spec["id"]}: {anchor} missed source contour by {abs(p-q):.2f}')
            px = round((q.real - x) * w / sw)
            py = round((q.imag - y) * h / sh)
            if not (0 <= px <= w and 0 <= py <= h):
                raise ValueError(f'{spec["id"]}: source edge outside crop')
            if not points or (px, py) != points[-1]:
                points.append((px, py))
        if len(points) < 2:
            raise ValueError("feature vanished at target scale")
        d = "M " + " L ".join(f"{px} {py}" for px, py in points)
        color = feature["stroke"]
        if not re.fullmatch(r"#[a-f0-9]{6}", color):
            raise ValueError("stroke must be opaque RGB")
        svg.append(f'  <path d="{d}" fill="none" stroke="{color}"/>')
    return "\n".join(svg + ["</svg>", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for spec in json.loads(args.manifest.read_text()):
        base = args.manifest.parent
        svg = normalize(spec, base / spec["source"])
        output = base / (spec["id"] + ".svg")
        if args.check:
            if svg != output.read_text():
                parser.error(f"derivative drift: {output}")
        else:
            output.write_text(svg)


if __name__ == "__main__":
    main()
