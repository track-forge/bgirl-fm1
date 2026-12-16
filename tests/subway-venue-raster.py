#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare opaque warehouse art in actual lossless LCD paints, in world space."""
import argparse
import json
from pathlib import Path
from PIL import Image

# RGB565 SW_ROOM_TRIM and SW_SHADOW (0x1928), not SW_ROOM_PAPER.
PALETTES = (((197,202,74),(25,36,66)), ((214,162,107),(25,36,66)),
            ((107,202,206),(25,36,66)))


def bounds(world, h):
    east = world >= 288
    socket, half = (552,15) if east else (24,18)
    depth = socket-world if east else world-socket
    near = min(32,max(0,depth))
    half += 5*near
    center = 120+socket-world
    if depth >= 32 or (near >= 22 and center-half <= 0 and center+half >= 239):
        return 0,240,0,h
    if east and depth < 0:
        half += depth
        if half <= 0:
            return 0,0,0,0
    return max(0,center-half),min(240,center+half+1),(42-near*2)*h//100,(78+near)*h//100


def read_paint(path, frame):
    with Image.open(path.parent/frame['frame']) as png:
        return png.convert('RGB')


def reference(path, frames, h, palette):
    """Train only on alternate clear-view paints; never learn from the doors.

    Gear is opaque at nominal y60..76. This excludes flyers, wall/truss,
    the emitter and moving floor rays. Keep stable thin source contours too:
    sparse generated faces do not necessarily have five-pixel ink interiors.
    Compare every observed color, including non-palette colors, so a transient
    shadow cannot become a permanent prop. Require three distinct camera poses.
    """
    values, unstable, support = {}, set(), {}
    clear = list(dict((w, f) for f,w in frames if 60 <= w < 510).items())[::2]
    for w, frame in clear:
        pixels = read_paint(path, frame).load()
        for y in range(60*h//100, 76*h//100):
            for x in range(2, 238):
                key, color = (x+w, y), pixels[x,y]
                if key in values and values[key] != color:
                    unstable.add(key)
                values[key] = color
                support[key] = support.get(key, 0)+1
    return {(x,y,c) for (x,y),c in values.items()
            if (x,y) not in unstable and support[x,y] >= 3 and c in palette}


def check(path, shift=0):
    receipt = json.loads(path.read_text())
    assert receipt['missed'] == 0, path
    h = receipt['height']
    west_witnesses = 0
    for visit in (1,2):
        frames = [(f, f['world']-2048 if f['lap'] == visit-1 else f['world'])
                  for f in receipt['frames'] if
                  (f['lap'] == visit-1 and f['route'] >= 46) or
                  (f['lap'] == visit and f['route'] <= 17.3)]
        assert frames and all(f['visit'] == visit for f,_ in frames), (path,visit)
        sample = next(f for f,w in frames if 180 <= w <= 220)
        colors = set(read_paint(path,sample).getdata())
        palette, = [p for p in PALETTES if p[0] in colors]
        expected = reference(path, frames, h, palette)
        assert expected, (path,visit)
        by_column = {}
        for x,y,c in expected:
            by_column.setdefault(x,[]).append((y,c))
        counts = dict(west=0, entry=0, hold=0, exit=0)
        mismatches = dict.fromkeys(counts,0)
        outlines = dict.fromkeys(counts,0)
        for frame,world in frames:
            l,r,t,b = bounds(world,h)
            if r-l < 5:
                continue
            phase = 'west' if world < 0 else 'entry' if world < 60 else 'exit' if world >= 510 else 'hold'
            pixels = read_paint(path,frame).load()
            for x in range(l+2,r-2):
                for y,c in by_column.get(x+world,()):
                    if not t+2 <= y < b-2:
                        continue
                    actual = pixels[x+shift,y] if 0 <= x+shift < 240 else None
                    mismatches[phase] += actual != c
                    outlines[phase] += c == palette[0] and actual == c
                    counts[phase] += 1
        assert all(counts[k] for k in ('entry','hold','exit')), (path,visit,counts)
        west_witnesses += counts['west']
        # Clipping can move a rasterized line into an otherwise flat
        # reference region; it cannot move or replace the prop itself.
        assert all(mismatches[k]*50 <= counts[k] for k in counts), (path,visit,counts,mismatches)
        assert all(outlines[k] for k in counts), (path,visit,'no visible equipment contours',outlines)
        print(path, 'visit', visit, counts, 'mismatches', mismatches, 'visible contours', outlines)
    assert west_witnesses, (path,'no exposed west prop interiors in either visit')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipts',type=Path,nargs='+')
    parser.add_argument('--shift-control', action='store_true',
                        help='shift held-out raster by 12px; must fail the same gate')
    args = parser.parse_args()
    for receipt_path in args.receipts:
        check(receipt_path, 12 if args.shift_control else 0)
