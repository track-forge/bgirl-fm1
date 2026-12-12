// SPDX-License-Identifier: GPL-3.0-only
import {validateRecipe} from './recipe.mjs';

const id = value => typeof value === 'string' && /^[a-z][a-z0-9_]*$/.test(value);
const bounded = (value, low, high) => Number.isInteger(value) && value >= low && value <= high;
const bounds = b => Array.isArray(b) && b.length === 4 &&
  b.every(n => bounded(n, -127, 127)) && b[0] < b[2] && b[1] < b[3];
const contains = (outer, inner) => inner.every((n, i) => i < 2 ? n >= outer[i] : n <= outer[i]);
const require = (condition, message) => { if (!condition) throw new Error(message); };

function index(records, kind) {
  require(Array.isArray(records) && records.length > 0 && records.length <= 32, `Invalid ${kind} list`);
  const result = new Map();
  for (const row of records) {
    require(row && id(row.id) && !result.has(row.id), `Invalid or duplicate ${kind} ID: ${row?.id}`);
    result.set(row.id, row);
  }
  return result;
}

// The v1 static profile draws native one-pixel lines, without a scene clear,
// resampling, animation roles, or transparent palette entries.
export function qualifyCatalog(catalog, recipeFor) {
  require(catalog?.version === 1 && catalog.profile === 'static-line-1x', 'Unsupported catalog profile');
  const assets = index(catalog.assets, 'asset');
  const props = index(catalog.props, 'prop');
  const slots = index(catalog.slots, 'slot');
  const parents = catalog.parents === undefined ? undefined : index(catalog.parents, 'parent');
  const qualified = new Map();
  for (const asset of assets.values()) {
    require(asset.version === 1 && id(asset.family) && id(asset.surface) && id(asset.palette) &&
      bounds(asset.bounds) && asset.bounds[0] === 0 && asset.bounds[1] === 0 &&
      id(asset.recipe) && Array.isArray(asset.provenance) && asset.provenance.length >= 2 &&
      asset.provenance.every(file => typeof file.path === 'string' && /^[a-f0-9]{64}$/.test(file.sha256)),
    `Invalid asset contract: ${asset.id}`);
    const recipe = validateRecipe(recipeFor(asset));
    require(recipe.segments.every(([op, ink, x0, y0, x1, y1]) =>
      op === 'line' && recipe.palette[ink] !== 0 &&
      contains(asset.bounds, [x0, y0, x0, y0]) && contains(asset.bounds, [x1, y1, x1, y1])),
    `Unsupported static operation, ink or bounds: ${asset.id}`);
    qualified.set(asset.id, recipe);
  }
  for (const prop of props.values()) {
    require(bounds(prop.frame) && bounds(prop.content) && contains(prop.frame, prop.content) &&
      prop.content[0] === 0 && prop.content[1] === 0 && prop.anchor === 'top-left' &&
      prop.orientation === 'front' && prop.clip === 'surface-and-viewport' &&
      prop.scale?.length === 2 && prop.scale[0] === 1 && prop.scale[1] === 1 &&
      [prop.family, prop.surface, prop.palette, prop.layer].every(id) &&
      bounded(prop.maxStrokes, 2, 33) && bounded(prop.maxAssetBytes, 14, 65535),
    `Invalid mount bounds, safe area, scale or budget: ${prop.id}`);
  }
  return [...slots.values()].sort((a, b) => a.id < b.id ? -1 : 1).map(slot => {
    const prop = props.get(slot.prop);
    require(prop, `Unknown mount reference: ${slot.id}`);
    require(slot.scale === 1 && ['surface', 'layer', 'family', 'palette'].every(key => slot[key] === prop[key]),
      `Incompatible placement tags or scale: ${slot.id}`);
    if (catalog.parents !== undefined || slot.parent !== undefined) {
      const parent = parents?.get(slot.parent);
      require(parent && parent.surface === slot.surface && bounds(parent.bounds),
        `Missing or incompatible mount parent: ${slot.id}`);
      require(bounds(slot.rect) && contains(parent.bounds, slot.rect) &&
        Array.isArray(slot.origin) && slot.origin.length === 2 &&
        slot.origin.every(n => bounded(n, -127, 127)) &&
        contains(slot.rect, prop.frame.map((n, i) => n + slot.origin[i % 2])),
      `Mount frame outside parent slot: ${slot.id}`);
    }
    const family = [...assets.values()].filter(asset => asset.family === slot.family);
    require(family.length > 0, `Empty asset family: ${slot.family}`);
    let bytes = 0;
    let strokes = 0;
    const variants = family.map(asset => {
      require(asset.surface === slot.surface && asset.palette === slot.palette,
        `Incompatible asset surface or palette: ${asset.id}`);
      require(asset.bounds.every((n, i) => n === prop.content[i]), `Asset size/aspect mismatch: ${asset.id}`);
      const recipe = qualified.get(asset.id);
      bytes += 8 + recipe.segments.length * 6;
      strokes = Math.max(strokes, recipe.segments.length + 1);
      return {asset, recipe};
    }).sort((a, b) => a.asset.id < b.asset.id ? -1 : 1);
    require(strokes <= prop.maxStrokes && bytes <= prop.maxAssetBytes, `Family budget exceeded: ${slot.family}`);
    return {slot, prop, variants, bytes, strokes};
  });
}

export function paintMount(ctx, placement, variant, x, y, inks) {
  const {prop, variants} = placement;
  const [left, top, right, bottom] = prop.frame;
  ctx.fillStyle = inks[0];
  ctx.fillRect(x + left, y + top, right - left + 1, bottom - top + 1);
  for (const [, ink, x0, y0, x1, y1] of variants[variant].recipe.segments) {
    ctx.strokeStyle = inks[ink];
    ctx.beginPath();
    ctx.moveTo(x + x0 + 0.5, y + y0 + 0.5);
    ctx.lineTo(x + x1 + 0.5, y + y1 + 0.5);
    ctx.stroke();
  }
}
