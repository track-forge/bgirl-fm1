#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare opaque warehouse art in actual lossless LCD paints, in world space."""
import argparse
import json
from pathlib import Path
from PIL import Image

PALETTES = (((197,202,74),(49,53,25)), ((214,162,107),(58,40,41)),
            ((107,202,206),(33,65,82)))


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


def check(path):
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
        static = {}
        sample = next(f for f,w in frames if 180 <= w <= 220)
        colors = set(read_paint(path,sample).getdata())
        palette, = [p for p in PALETTES if p[0] in colors]
        for frame, world in frames:
            if not 40 <= world <= 510:
                continue
            if world in static:
                continue
            pixels = read_paint(path,frame).load()
            # Use only opaque paint interiors. A one-pixel line may
            # legitimately rerasterize as its endpoints are clipped.
            static[world] = [(x+world,y,pixels[x,y]) for y in range(34*h//100,77*h//100)
                             for x in range(1,239) if pixels[x,y] in palette and
                             all(pixels[x+dx,y+dy]==pixels[x,y]
                                 for dx,dy in ((-1,0),(1,0),(0,-1),(0,1)))]
        expected = {pixel for row in static.values() for pixel in row}
        assert expected, (path,visit)
        by_column = {}
        for x,y,c in expected:
            by_column.setdefault(x,[]).append((y,c))
        counts = dict(west=0, entry=0, hold=0, exit=0)
        mismatches = dict.fromkeys(counts,0)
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
                    mismatches[phase] += pixels[x,y] != c
                    counts[phase] += 1
        assert all(counts[k] for k in ('entry','hold','exit')), (path,visit,counts)
        west_witnesses += counts['west']
        # Clipping can move a rasterized line into an otherwise flat
        # reference region; it cannot move or replace the prop itself.
        assert all(mismatches[k]*50 <= counts[k] for k in counts), (path,visit,counts,mismatches)
        print(path, 'visit', visit, counts, 'mismatches', mismatches)
    assert west_witnesses, (path,'no exposed west prop interiors in either visit')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipts',type=Path,nargs='+')
    for receipt_path in parser.parse_args().receipts:
        check(receipt_path)
