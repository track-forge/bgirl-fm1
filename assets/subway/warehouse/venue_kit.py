#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Original integer linework and an offline, native-scale layout study."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
KIT = {
    'sub': (40, 13, ['0,13 0,0 40,0 40,13', '4,4 35,4', '5,9 34,9']),
    'twin': (32, 15, ['0,15 0,0 32,0 32,15', '3,7 8,3 13,7 8,11 3,7',
                      '19,7 24,3 29,7 24,11 19,7']),
    'horn': (24, 9, ['0,9 0,0 24,0 24,9', '3,2 10,4 14,4 21,2', '3,7 10,4 14,4 21,7']),
    'mid': (26, 12, ['0,12 0,0 26,0 26,12', '3,3 22,3', '3,6 22,6', '3,9 22,9']),
    'crate': (32, 10, ['0,10 0,0 32,0 32,10', '2,1 30,9', '2,9 30,1']),
    'steel': (28, 12, ['0,11 9,1 27,1', '6,11 13,4 27,4', '13,11 19,7 27,7']),
    'acid': (24, 16, ['4,8 12,1 21,8 12,15 4,8', '8,6 9,6', '15,6 16,6', '9,10 15,10']),
    'crownfly': (24, 16, ['3,4 8,8 12,3 16,8 21,4 18,13 6,13 3,4']),
    'abstract': (24, 16, ['3,12 8,3 12,12 17,3 21,12', '5,8 19,8']),
    'cassette': (24, 16, ['3,4 21,4 21,13 3,13 3,4', '7,10 9,7 15,7 17,10']),
    'pirate': (24, 16, ['12,13 12,6', '6,10 3,6 6,2', '18,10 21,6 18,2', '7,14 17,14']),
    'raven': (24, 16, ['3,13 9,8 11,3 17,3 23,8 16,9 12,14', '15,5 16,5']),
}
# Keep each flyer within the existing seven-line + backing budget.
# Use a diamond silhouette to reserve strokes for the face.
STACKS = (
    (('sub', 'mid'), ('sub', 'twin')),
    (('sub', 'twin', 'mid', 'horn'), ('sub', 'crate', 'mid', 'horn')),
    (('crate', 'horn'), ('sub', 'horn')),
)

def paths(key):
    return [[tuple(map(int, p.split(','))) for p in s.split()] for s in KIT[key][2]]


def vectors():
    for key, (w, h, _) in KIT.items():
        ink = '#ffe096' if w == 24 and h == 16 else '#a29cbe'
        lines = ['M ' + ' L '.join(f'{x} {y}' for x, y in line) for line in paths(key)]
        svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}">\n'
        svg += ''.join(f'  <path d="{line}" fill="none" stroke="{ink}"/>\n' for line in lines)
        (HERE / f'venue_{key}.svg').write_text(svg + '</svg>\n')


def sheet():
    from PIL import Image, ImageDraw
    im = Image.new('RGB', (736, 464), '#171922')
    d = ImageDraw.Draw(im)
    for i, key in enumerate(KIT):
        x, y = 12 + i * 60, 20
        w, h, _ = KIT[key]
        if h == 16:
            d.rectangle((x-2,y-2,x+26,y+18), fill='#413d45', outline='#8b7283')
        d.rectangle((x,y,x+w,y+h), outline='#4e555d')
        for line in paths(key):
            d.line([(x+a,y+b) for a,b in line], fill='#f8dc91')
        d.text((x,y+24), key, fill='#e4dae6')
    for j, (name, colors) in enumerate(zip(('ACID BASEMENT','DUB TEMPLE','CHROME FACTORY'),
            (('#282a1c','#bcbe54'),('#2e2019','#d2a368'),('#1a2d37','#83c0c7')))):
        x = 4 + 244*j
        d.text((x+6, 76), name, fill=colors[1])
        for y, height in ((97,130),(240,220)):
            def pos(v):
                return y+v*height//100
            d.rectangle((x,y,x+239,y+height-1), fill=colors[0])
            d.line((x,pos(77),x+239,pos(77)), fill=colors[1])
            for k, modules in enumerate(STACKS[j]):
                at = 77
                for key in modules:
                    w,h,_ = KIT[key]
                    at -= h
                    xx = x+27+116*k-w//2
                    d.rectangle((xx,pos(at),xx+w,pos(at+h)), fill='#111219')
                    for line in paths(key):
                        d.line([(xx+a,pos(at+b)) for a,b in line], fill=colors[1])
                xx = x+60+116*k
                yy = 31+k*4
                d.rectangle((xx-2,pos(yy-2),xx+26,pos(yy+18)), fill='#423d43')
                for line in paths(('acid','cassette','raven')[j]):
                    d.line([(xx+a,pos(yy+b)) for a,b in line], fill=colors[1])
                d.rectangle((xx,pos(60),xx+36,pos(77)), fill='#111219')
                d.line((xx,pos(60),xx+36,pos(60)), fill=colors[1])
    im.save(HERE / 'venue-sheet.png')


if __name__ == '__main__':
    vectors()
    sheet()
