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
parser.add_argument('--manifest', type=Path, help='native capture metadata; omit for historical receipts')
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
if args.native and args.manifest:
    native=json.loads(args.manifest.read_text())
    for layout, metadata in native['layouts'].items():
        for name,(lo,hi) in native['windows'].items():
            rows=[row for row in metadata['frames'] if lo<=row['musicBar']<=hi]
            record(f'{layout}-{name}',rows,240,metadata['height'])
elif args.native:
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
    if receipt.get('windows'):
        frames=receipt['frames']
        def rgb565(image,x,y):
            r,g,b=image.getpixel((x,y))
            return (r>>3)<<11|(g>>2)<<5|b>>3
        def mix(c, tint, alpha):
            return sum((((c >> shift & mask)*(15-alpha) +
                         (tint >> shift & mask)*alpha + 7)//15) << shift
                       for shift,mask in ((11,31),(5,63),(0,31)))
        palettes=((0x29a9,0x41cd,0x8b78),  # #129 control
                  (0x2123,0x4207,0xc649),
                  (0x3105,0x51e7,0xd50d),
                  (0x1968,0x324c,0x6e59))
        beams={wall: {mix(wall,tint,alpha) for tint in (0x47fe,0xf81f)
                      for alpha in range(1,7)} - {wall}
               for wall,_,_ in palettes}
        interior=[]
        wall_beams=[]
        height=receipt['height']
        for row in frames:
            with Image.open(root / row['frame']) as source:
                image=source.convert('RGB')
                wall=next((wall for wall,floor,trim in palettes
                           if all(rgb565(image,x,0)==wall and rgb565(image,x,98*height//100)==floor
                                  for x in (0,239))
                           and any(rgb565(image,x,88*height//100)==trim for x in (116,120,124))),None)
                solid=wall is not None
                beam_colors=beams.get(wall,())
                detail=image.crop((0,52*height//100,240,52*height//100+1))
                interior.append((solid,detail.tobytes()))
                wall_beams.append(sum(rgb565(image,x,38*height//100) in beam_colors
                                      for x in range(240)))
        start=next(i for i,(solid,_) in enumerate(interior) if solid)
        end=next(i for i in range(start,len(interior)) if not interior[i][0])-1
        bars=frames[end]['musicBar']-frames[start]['musicBar']
        seconds=(frames[end]['ms']-frames[start]['ms'])/1000
        moving=sum(interior[i][1]!=interior[i-1][1] for i in range(start+1,end+1))
        assert 8<=bars<=16 and 15<=seconds<=30 and moving>(end-start)//3,(bars,seconds,moving)
        if receipt.get('version',0)>=3:
            lit=min(wall_beams[start:end+1])
            assert height==220 and lit>=12, ('Warehouse LCD wall beam',height,lit)
            print(f'Warehouse LCD wall beam: at least {lit} lit wall pixels per interior paint')
        print(f"Warehouse LCD {bars:.3f} music bars / {seconds:.3f} s / {moving} changed prop rows")
        for name,(lo,hi) in receipt['windows'].items():
            rows=[r for r in frames if lo<=r['musicBar']<=hi]
            assert len(rows)>2
            missed=sum(max(0,b['paint']-a['paint']-1) for a,b in zip(rows,rows[1:]))
            assert all(b['paint']==a['paint']+1 for a,b in zip(rows,rows[1:])), (name, missed)
            print(f'{name}: {len(rows)} frames, {missed} missed paints')
            record(name,rows,receipt['width'],height)
        raise SystemExit
    for name,(lo,hi) in windows.items():
        if lo<0:
            # Use the initial full crossing and a separate wrap clip; avoid
            # joining two different passes with fabricated timing.
            lo=0
        rows = [r for r in receipt['frames'] if lo <= r['route'] <= hi and r['phase'] < 32]
        record(name,rows,receipt['width'],receipt['height'])
    rows = [r for r in receipt['frames'] if r['phase'] >= 31.5]
    record('wrap',rows,receipt['width'],receipt['height'])
