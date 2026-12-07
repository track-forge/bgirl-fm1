// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { projectSegment } from '../project.mjs';
const c = {near_z:64,far_z:2048,w:240,h:100,cx:120,cy:45,fx:100,fy:45};
const lines = readFileSync(process.argv[2], 'utf8').trim().split('\n');
let emitted = 0;
for (const line of lines) {
  const values = line.split(' ').map(Number);
  const visible = values[6];
  assert.deepEqual(projectSegment(c,values.slice(0,3),values.slice(3,6)),
    visible ? values.slice(7) : null, line);
  emitted += visible;
}
assert.equal(lines.length,4102);
assert.ok(emitted > 500);
assert.equal(projectSegment({...c,near_z:0},[0,0,64],[0,0,64]),null);
assert.equal(projectSegment(c,[0,0,64],[0,0,64.1]),null);
console.log(`Projector parity: ${lines.length} segments, ${emitted} emitted`);
