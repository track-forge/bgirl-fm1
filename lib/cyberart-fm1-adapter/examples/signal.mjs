// SPDX-License-Identifier: GPL-3.0-only
import { validateRecipe } from '../recipe.mjs';
import { paint } from '../canvas.mjs';

const response = await fetch(new URL('./signal.json', import.meta.url));
if (!response.ok) throw new Error('Could not load signal recipe');
const recipe = validateRecipe(await response.json());
const ctx = document.querySelector('canvas').getContext('2d');
let start;
function frame(time) {
  start ??= time;
  paint(ctx, recipe, 102, Math.floor((time - start) * 65536 / 2000) & 0x3fffff, false);
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
