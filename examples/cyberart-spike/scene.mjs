// SPDX-License-Identifier: GPL-3.0-only
import { inkRole, scrollOffset } from './recipe.mjs';

export function paint(ctx, recipe, seed, phase, drop) {
  const width = ctx.canvas.width, height = ctx.canvas.height;
  const scaleX = (width - 1) / 255, scaleY = (height - 1) / 255;
  ctx.fillStyle = css565(recipe.palette[0]);
  ctx.fillRect(0, 0, width, height);
  ctx.lineWidth = Math.max(1, height / 145);
  ctx.lineJoin = 'round';
  const offset = scrollOffset(seed, phase);
  for (const [op, role, x0, y0, x1, y1] of recipe.segments) {
    ctx.strokeStyle = css565(recipe.palette[inkRole(role, phase, drop)]);
    ctx.beginPath();
    if (op === 'scroll') {
      ctx.moveTo((x0 - offset) * scaleX, y0 * scaleY);
      ctx.lineTo((x1 - offset) * scaleX, y1 * scaleY);
      ctx.moveTo((x0 - offset + 256) * scaleX, y0 * scaleY);
      ctx.lineTo((x1 - offset + 256) * scaleX, y1 * scaleY);
    } else {
      ctx.moveTo(x0 * scaleX, y0 * scaleY);
      ctx.lineTo(x1 * scaleX, y1 * scaleY);
    }
    ctx.stroke();
  }
}

function css565(word) {
  return `rgb(${Math.round((word >>> 11) * 255 / 31)},${Math.round((word >>> 5 & 63) * 255 / 63)},${Math.round((word & 31) * 255 / 31)})`;
}

export function validSnapshot(sample, epoch, sequence) {
  const integer = (value, min, max) => Number.isSafeInteger(value) && value >= min && value <= max;
  return sample?.version === 1 && sample.epoch === epoch &&
    integer(sample.sequence, sequence + 1, Number.MAX_SAFE_INTEGER) &&
    integer(sample.phase, 0, 0x3fffff) &&
    typeof sample.playing === 'boolean' && typeof sample.drop === 'boolean' &&
    (sample.bpm === null || integer(sample.bpm, 40, 240)) &&
    (sample.section === null || integer(sample.section, 0, 15));
}
