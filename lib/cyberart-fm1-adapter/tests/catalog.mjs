// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {qualifyCatalog, paintMount} from '../catalog.mjs';

const art = new URL('../../../assets/subway/', import.meta.url);
const read = name => JSON.parse(readFileSync(new URL(name, art), 'utf8'));
const catalog = read('catalog.json');
const recipe = asset => read(asset.recipe + '.recipe.json');
const qualify = (input = catalog) => qualifyCatalog(input, recipe);
const [platform, street] = qualify();
assert.equal(platform.prop, street.prop);
assert.deepEqual(platform.variants.map(v => v.asset.id), ['bolt', 'crown', 'record']);
assert.deepEqual(platform.variants, street.variants);
assert.equal(platform.bytes, 150);
assert.deepEqual(qualify({...catalog, assets: [...catalog.assets].reverse(), slots: [...catalog.slots].reverse()}), qualify());
for (const [mutate, error] of [
  [data => { data.slots[0].parent = 'missing'; }, /mount parent/],
  [data => { data.parents[0].surface = 'water'; }, /mount parent/],
  [data => { data.slots[0].origin[0] += 5; }, /frame outside/],
  [data => { data.slots[0].rect[1] = 0; }, /frame outside/],
  [data => data.assets.push(data.assets[0]), /duplicate asset ID/],
  [data => { delete data.assets[0].id; }, /asset ID/],
  [data => { data.slots[0].prop = 'unknown'; }, /Unknown mount/],
  [data => { data.assets[0].palette = 'steel'; }, /surface or palette/],
  [data => { data.slots[0].surface = 'floor'; }, /Incompatible placement/],
  [data => { data.slots[0].layer = 'sky'; }, /Incompatible placement/],
  [data => { data.slots[0].scale = 1.5; }, /scale/],
  [data => { data.props[0].scale = [0, 2]; }, /scale/],
  [data => { data.assets.find(a => a.id === 'bolt').bounds[2] = 25; }, /aspect/],
  [data => { data.props[0].frame[3] = 13; }, /safe area/],
  [data => { data.props[0].maxAssetBytes = 149; }, /budget exceeded/],
  [data => { data.props[0].maxStrokes = 7; }, /budget exceeded/],
]) {
  const mutated = structuredClone(catalog);
  mutate(mutated);
  assert.throws(() => qualify(mutated), error);
}
assert.throws(() => qualifyCatalog(catalog, asset => {
  const value = recipe(asset);
  value.segments[0][0] = 'scroll';
  return value;
}), /Unsupported static operation/);

function draw(placement, variant) {
  const commands = [];
  const ctx = Object.fromEntries(['fillRect','beginPath','moveTo','lineTo','stroke']
    .map(method => [method, (...args) => commands.push([method, ...args])]));
  paintMount(ctx, placement, variant, 10, 20, ['navy','mint','pink','amber']);
  return commands;
}
const rendered = platform.variants.map((_, index) => draw(platform, index));
assert.equal(new Set(rendered.map(value => JSON.stringify(value))).size, 3);
for (let i = 0; i < rendered.length; i++) {
  assert.deepEqual(rendered[i], draw(street, i));
  assert.deepEqual(rendered[i][0], ['fillRect',8,18,29,21]);
}
console.log('Poster catalog: ordered shared mounts, distinct static Canvas geometry and negative cases PASS');
