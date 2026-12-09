// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { lightAlpha, paintLight } from '../canvas.mjs';

const lights = [
  [-6,-4,88,72,0xfe45,5], [14,13,23,17,0x77ff,2], [8,8,1,1,0xffff,20],
  [0,0,2,32,0,0], [0,0,89,72,0,5], [1,1,0,0,0,5],
].map(([x,y,w,h,tint,strength]) => ({x,y,w,h,tint,strength}));
const native = fs.readFileSync(process.argv[2],'utf8').trim().split('\n');
const steps = new Set();
for (const [i,light] of lights.entries()) {
  let vector = '';
  for (let y = -6; y < 80; y++) for (let x = -8; x < 92; x++) {
    const alpha = lightAlpha(light,x,y);
    vector += alpha;
    steps.add(alpha);
  }
  assert.equal(vector,native[i]);

  const canvas = {width:38,height:29};
  const pixels = new Map();
  const ctx = {canvas, globalAlpha:1,
    save() { assert.equal(this.globalAlpha,1); },
    restore() { this.globalAlpha = 1; },
    fillRect(x,y,w,h) {
      assert.equal(h,1);
      assert.ok(y >= 6 && y < 23 && x >= 0 && x+w <= canvas.width);
      for (let px = x; px < x+w; px++) {
        const index = y*canvas.width+px;
        assert.ok(!pixels.has(index));
        pixels.set(index,this.globalAlpha*15);
      }
    },
  };
  paintLight(ctx,light,6,23);
  for (let y = 0; y < canvas.height; y++) for (let x = 0; x < canvas.width; x++) {
    const alpha = y >= 6 && y < 23 ? lightAlpha(light,x,y) : 0;
    assert.equal(pixels.get(y*canvas.width+x) ?? 0,alpha);
  }
  assert.equal(ctx.globalAlpha,1);
}
assert.deepEqual([...steps].sort(),[0,1,2,4]);
console.log('Native/Canvas coverage, clipping and nonoverlapping spans PASS');

const bright = {x:0,y:0,w:88,h:72,tint:0x77ff,strength:4};
const dim = {...bright,strength:2};
const litWidth = y => Array.from({length:88},(_,x) => lightAlpha(bright,x,y)).filter(Boolean).length;
assert.ok(litWidth(3) < 10 && litWidth(47) >= 84 && litWidth(68) < 16);
assert.equal(lightAlpha(bright,44,47),4);
assert.equal(lightAlpha(bright,80,47),1);
assert.equal(lightAlpha(bright,44,58),2);
assert.equal(lightAlpha(dim,44,47),2);
assert.equal(lightAlpha(bright,88,47),0);
