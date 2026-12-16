#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check world-space opaque prop pixels across real Chromium stress events."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    "venue_raster", Path(__file__).with_name("subway-venue-raster.py"))
raster = importlib.util.module_from_spec(spec)
spec.loader.exec_module(raster)


def world(f):
    return f["world"]-2048 if f["lap"] == 0 else f["world"]


def running(f):
    # Transport telemetry can flip before the next LCD paint. Use the
    # packed published word which was consumed by this paint.
    return bool(f["word"] & (1 << 22))


class Oracle:
    def __init__(self, path, fault):
        self.path = path
        data = json.loads(path.read_text())
        self.frames = data["frames"]
        self.height = data["height"]
        self.events = data["events"]
        self.fault = fault
        self.images = {}
        colors = set(self.image(next(i for i, f in enumerate(self.frames)
                                    if 180 <= world(f) <= 220)).getdata())
        self.inks, = [p for p in raster.PALETTES if p[0] in colors]
        # Event endpoints/interiors are held out of reference construction.
        held_out = {i for event in self.events.values()
                    for i in range(max(0,event["before"]-4),event["after"]+5)}
        training = [(f,world(f)) for i,f in enumerate(self.frames)
                    if i not in held_out and f["lap"] == 1]
        self.stable = {(x,y):c for x,y,c in
                       raster.reference(path,training,self.height,self.inks)}
        assert self.stable, (path, "no independent clear-view gear reference")

    def image(self, i):
        if i not in self.images:
            self.images[i] = raster.read_paint(self.path, self.frames[i])
        return self.images[i]

    def aperture(self, i):
        return raster.bounds(world(self.frames[i]), self.height)

    def pixels(self, i):
        """Use opaque gear and sparse contours, not flyer paper or floor rays."""
        l, r, t, b = self.aperture(i)
        w = world(self.frames[i])
        return {(w+x,y): self.stable[w+x,y]
                for y in range(max(44, t+2, 60*self.height//100),
                               min(b-2, 76*self.height//100))
                for x in range(l+2,r-2)
                if (w+x,y) in self.stable}

    def compare(self, source, i, shift=0):
        l, r, t, b = self.aperture(i)
        w = world(self.frames[i])
        im = self.image(i).load()
        pairs = [(x,y,c, im[x-w+shift,y] if 0 <= x-w+shift < 240 else None)
                 for (x,y),c in source.items()
                 if l+2 <= x-w < r-2 and t+2 <= y < b-2]
        return pairs

    def witness(self, name, pairs):
        count = len(pairs)
        errors = sum(a!=b for _,_,a,b in pairs)
        # Keep the same two-percent clip/rerasterization allowance as the
        # unstressed oracle. Never let agreeing telemetry waive raster evidence.
        assert count and errors*50 <= count, (name, count, errors)
        contours = sum(a == self.inks[0] and a == b for _,_,a,b in pairs)
        assert contours, (name, "no visible equipment contours")
        signature = hashlib.sha256(repr(pairs).encode()).hexdigest()[:16]
        print(f"{self.path}: {name} {count} pixels, {errors} mismatches, {contours} visible contours, sha256={signature}")

    def check(self):
        approach = [f for f in self.frames if f["lap"] == 0 and f["route"]>=46]
        encounter = [f for f in self.frames if f["lap"] == 1 and f["route"]<=17.65]
        assert approach and encounter and all(f["visit"] == 1 for f in approach+encounter)
        assert set(self.events) == {
            "visual-wrap", "k1-slow-playing", "music-wrap", "terminal-stop",
            "k1-fast-stopped", "resume", "hidden-reentry", "forced-repaint",
            "usb-loss", "usb-continue", "epoch-start",
        }
        for name, event in self.events.items():
            a,b = event["before"],event["after"]
            if name == "visual-wrap":
                # The control snapshot can lead the framebuffer delivery.
                b = next(i for i in range(a+1,b+4) if self.frames[i]["lap"] == 1)
                a = b-1
            elif name == "music-wrap":
                b = next(i for i in range(a+1,b+4) if self.frames[i]["phase"] < .2)
            elif name == "forced-repaint":
                # Ignore the preparatory transition to STOP; its own event
                # already checks terminal motion. Bracket the stationary redraw.
                a = max(i for i in range(a,b) if not running(self.frames[i]))
            assert b > a and all(f["visit"] == 1 for f in self.frames[a:b+1])
            assert self.frames[b]["paint"]-self.frames[a]["paint"] == b-a, (name,"LCD paint gap")
            f,g = self.frames[a],self.frames[b]
            if name == "visual-wrap":
                assert f["lap"] == 0 and g["lap"] == 1 and g["route"] < .2
            elif name == "music-wrap":
                assert f["phase"] > 63.7 and g["phase"] < .2 and f["lap"] == g["lap"]
            elif name == "terminal-stop":
                stop = next(i for i in range(a+1,b+1) if not running(self.frames[i]))
                last,terminal = self.frames[stop-1:stop+1]
                assert terminal["route"] > last["route"], ("terminal delta",last,terminal)
                assert all(not running(h) and h["route"] == terminal["route"]
                           for h in self.frames[stop:b+1])
            elif name == "epoch-start":
                assert f["word"] >> 25 != g["word"] >> 25 and g["phase"] == 0
                assert f["route"] == g["route"]
            elif name == "forced-repaint":
                assert not running(g) and f["route"] == g["route"]
            source = self.pixels(a)
            self.witness(name+"-before", self.compare(source,a))
            pairs = self.compare(source, b, shift=12 if name == self.fault else 0)
            self.witness(name, pairs)
            # Include event-interior paints too, not just a recovered endpoint.
            for i in range(a+1,b):
                intermediate = self.compare(source, i)
                if intermediate:
                    mismatches = sum(c!=d for _,_,c,d in intermediate)
                    assert mismatches*50 <= len(intermediate), (name, i, len(intermediate), mismatches)

        # Pick the receding portal by world geometry, never by a prop match.
        clipped = [i for i,f in enumerate(self.frames)
                   if f["lap"] == 1 and world(f) >= 510 and f["route"]<=17.65]
        assert clipped and any(0 < self.aperture(i)[1]-self.aperture(i)[0] < 240
                               for i in clipped)
        assert self.aperture(clipped[-1])[:2] == (0,0), "east portal never closed"
        # Accumulate stationary opaque interiors revealed during the clear
        # approach; test that the same columns survive the receding clip.
        reference = {}
        clear = [i for i,f in enumerate(self.frames[:clipped[0]])
                 if f["lap"] == 1 and 430 <= world(f) < 510]
        for i in clear:
            reference.update(self.pixels(i))
        # Require every selected world pixel to be stable in the clear-view
        # reference itself; reject moving rays and transient clipped lines
        # without inspecting any of the held-out exit raster.
        unstable = {(x,y) for i in clear for x,y,c,d in self.compare(reference,i) if c != d}
        reference = {xy:c for xy,c in reference.items() if xy not in unstable}
        pairs = [p for i in clipped for p in self.compare(reference,i)]
        self.witness("east-clip", pairs)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipts", type=Path, nargs="+")
    parser.add_argument("--shift-control", choices=["hidden-reentry"])
    args = parser.parse_args()
    for path in args.receipts:
        Oracle(path,args.shift_control).check()
