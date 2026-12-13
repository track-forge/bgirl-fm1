#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Lossless, unscaled LCD motion and timing sidecars from SUBWAY captures."""
import argparse
import json
from pathlib import Path
from PIL import Image

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory', type=Path, help='matched receipt directory or native OUT/ppm')
parser.add_argument('--native', type=int, metavar='BPM')
args = parser.parse_args()
root = args.directory


def record(name, rows, width=240, height=220):
    images, durations = [], []
    for i, row in enumerate(rows):
        with Image.open(root / row['frame']) as image:
            images.append(image.crop((0, 0, width, height)).convert('RGB'))
        durations.append(round(rows[i+1]['ms']-row['ms']) if i+1 < len(rows) else durations[-1])
    images[0].save(root / (name+'.webp'), save_all=True, append_images=images[1:],
                   lossless=True, loop=0, duration=durations)
    (root / (name+'.json')).write_text(json.dumps({'width':width,'height':height,
        'durationMs':sum(durations),'frames':rows}, indent=2)+'\n')


windows = {'door':(-.5,2.05), 'descent':(2.65,4.75), 'water-up':(11.4,13.55),
           'bridge-west':(14.2,15.8), 'bridge-east':(16.2,17.8),
           'water-down':(18.65,20.75), 'street-up':(27.4,29.55)}
if args.native:
    for layout in ('normal','large'):
        files = sorted(root.glob(f'SUBWAY_{layout}-series-*.ppm'))
        assert len(files)==256, layout
        step = (4*60_000/args.native)/8
        for name,(lo,hi) in windows.items():
            rows = [{'frame':files[i%256].name,'route':(i%256)/8,'ms':i*step}
                    for i in range(int(lo*8),int(hi*8)+1)]
            record(f'{layout}-{name}',rows)
else:
    receipt = json.loads((root/'receipt.json').read_text())
    for name,(lo,hi) in windows.items():
        if lo<0:
            # Use the initial full crossing and a separate wrap clip; avoid
            # joining two different passes with fabricated timing.
            lo=0
        rows = [r for r in receipt['frames'] if lo <= r['route'] <= hi and r['phase'] < 32]
        record(name,rows,receipt['width'],receipt['height'])
    rows = [r for r in receipt['frames'] if r['phase'] >= 31.5]
    record('wrap',rows,receipt['width'],receipt['height'])
