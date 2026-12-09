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

// Match native.h: integer pixel centers, half-open bounds, alpha in fifteenths.
export function lightAlpha({x, y, w, h, strength}, px, py) {
  if (w > 40 || h > 32 || px < x || px >= x+w || py < y || py >= y+h) return 0;
  const dx = (2*(px-x)+1-w)*h, dy = (2*(py-y)+1-h)*w;
  const distance = dx*dx+dy*dy, radius = w*w*h*h;
  const step = distance >= radius ? 0 : distance*4 >= radius*3 ? 1 :
    distance*2 >= radius ? 2 : distance*4 >= radius ? 3 : 5;
  return Math.min(step, strength);
}

export function paintLight(ctx, light, clipTop = 0, clipEnd = ctx.canvas.height) {
  if (light.w > 40 || light.h > 32 || light.strength === 0) return;
  ctx.save();
  ctx.fillStyle = css565(light.tint);
  const end = Math.min(ctx.canvas.width, light.x+light.w);
  for (let y = Math.max(0, clipTop, light.y);
       y < Math.min(ctx.canvas.height, clipEnd, light.y+light.h); y++) {
    let start = Math.max(0, light.x), previous = 0;
    for (let x = start; x <= end; x++) {
      const alpha = x < end ? lightAlpha(light, x, y) : 0;
      if (alpha === previous) continue;
      if (previous) {
        ctx.globalAlpha = previous/15;
        ctx.fillRect(start, y, x-start, 1);
      }
      start = x;
      previous = alpha;
    }
  }
  ctx.restore();
}
