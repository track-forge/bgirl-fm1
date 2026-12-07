// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { validateRecipe } from '../recipe.mjs';
import { paint } from '../canvas.mjs';

const recipe = JSON.parse(readFileSync(new URL('../examples/signal.json', import.meta.url)));
assert.equal(validateRecipe(recipe), recipe);
for (const change of [
  r => { r.version = 2; },
  r => { r.segments[0][0] = 'gradient'; },
  r => { r.segments[0][2] = 256; },
  r => { r.segments[0][1] = 4; },
  r => { r.palette[0] = -1; },
  r => { r.segments = Array(33).fill(r.segments[0]); },
  r => { r.modules = ['module.js']; },
  r => { delete r.palette[0]; },
  r => { delete r.segments[0][2]; },
]) {
  const fixture = structuredClone(recipe);
  change(fixture);
  assert.throws(() => validateRecipe(fixture), /Unsupported/);
}

const calls = [];
const ctx = {
  canvas: { width: 256, height: 256 },
  fillRect(...args) { calls.push(['fill', this.fillStyle, ...args]); },
  beginPath() {},
  moveTo(...args) { calls.push(['move', ...args]); },
  lineTo(...args) { calls.push(['line', ...args]); },
  stroke() { calls.push(['stroke', this.strokeStyle]); },
};
paint(ctx, recipe, 0, 2048, false);
assert.deepEqual(calls, [
  ['fill', 'rgb(0,0,0)', 0, 0, 256, 256],
  ['move', 0, 0], ['line', 255, 255], ['stroke', 'rgb(0,255,0)'],
  ['move', -62, 128], ['line', 193, 128],
  ['move', 194, 128], ['line', 449, 128], ['stroke', 'rgb(255,255,255)'],
  ['move', 64, 192], ['line', 192, 192], ['stroke', 'rgb(255,255,255)'],
]);
calls.length = 0;
paint(ctx, recipe, 0, 2048, true);
assert.deepEqual(calls.at(-1), ['stroke', 'rgb(255,0,0)']);
console.log('Recipe rejection and Canvas commands PASS');
