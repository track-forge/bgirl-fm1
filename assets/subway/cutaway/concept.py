#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Deterministic 240-pixel concept; asymmetric station bays, ochre stair lighting."""
from pathlib import Path
from PIL import Image, ImageDraw


def frame(height, pan, lift):
    im = Image.new('RGB', (240, height), '#131a29')
    d = ImageDraw.Draw(im)
    def rect(x, y, w, h, ink):
        d.rectangle((x, y-lift, x+w-1, y+h-1-lift), fill=ink)
    def line(points, ink):
        d.line([(x, y-lift) for x,y in points], fill=ink)

    for x in range(-pan-32, 240, 34):
        rect(x, 3, 30, 26, '#263443')
        for dx in (4, 15):
            rect(x+dx, 8, 5, 10, '#54617a')
    rect(0, 28, 240, 4, '#a66d4d')
    rect(0, 32, 240, 3, '#483341')
    rect(0, 40, 240, 32, '#334d57')
    for y in (42, 50, 58, 66):
        rect(0, y, 240, 1, '#1a333e')
        for x in range(-pan+(y%16), 240, 16):
            rect(x, y, 1, 8, '#1a333e')
    rect(0, 72, 240, 3, '#d1b58b')
    rect(0, 75, 240, 14, '#383144')
    rect(0, 87, 240, 1, '#625568')
    a, b = 54-pan, 150-pan
    d.polygon([(a, 34-lift), (b, 65-lift), (b+18, 71-lift),
               (a, 71-lift)], fill='#26343e')
    for i in range(8):
        x, y = a+12*i, 35+4*i
        rect(x, y, 12, 4, '#826043')
        rect(x, y, 12, 1, '#efd494')
    rect(b, 67, 18, 5, '#efd494')
    line([(a-12,25),(a,25),(b,57),(b+18,57)], '#ffd58c')
    for i in range(0,9,2):
        x = a+12*i
        line([(x,25+4*i),(x,34+4*i)], '#c89868')
    line([(b+18,57),(b+18,71)], '#c89868')
    rect(b+22, 54, 23, 8, '#26343e')
    rect(b+24, 56, 18, 1, '#c5dcc7')
    for x in range(b+24,b+42,4):
        rect(x, 58, 2, 2, '#bd9b66')
    return im


if __name__ == '__main__':
    for label, height in [('normal', 64), ('large', 96)]:
        for phase, pan, lift in [('entry', 0, 0), ('mid', 16, 12), ('exit', 32, 24)]:
            frame(height, pan, lift if height == 64 else lift-6).save(
                Path(__file__).with_name(f'{label}-{phase}.png'))
