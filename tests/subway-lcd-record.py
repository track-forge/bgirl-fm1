#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prepare a loopback-only telemetry copy of a frozen web build."""
import argparse
from pathlib import Path
from shutil import copytree

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('build', type=Path)
parser.add_argument('copy', type=Path)
args = parser.parse_args()
copytree(args.build, args.copy)
for worklet in args.copy.rglob('worklet.js'):
    source = worklet.read_text()
    marker = 'transfer.push(msg.fb.buffer);'
    assert source.count(marker) == 1, worklet
    worklet.write_text(source.replace(marker, marker +
        '\n        msg.lcd = Array.from({length:11},(_,i)=>ex.web_bgirl_subway_paint_info(i));\n        msg.lcdLive = [6,26,27,28,29,30,31,32,33,34,35].map(i=>ex.web_bgirl_crew_info(i));'))
