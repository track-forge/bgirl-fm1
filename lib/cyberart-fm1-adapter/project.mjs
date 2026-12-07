// SPDX-License-Identifier: GPL-3.0-only
// Integer camera-space projector; see native.h for the shared contract.
const between = (v, min, max) => Number.isInteger(v) && v >= min && v <= max;
const lerp = (a, b, n, d) => a + Math.trunc((b - a) * n / d);

export function projectSegment(c, start, end) {
  if (!c || !Array.isArray(start) || !Array.isArray(end)) return null;
  const {near_z, far_z, w, h, cx, cy, fx, fy} = c;
  if (!between(near_z, 1, 4095) || !between(far_z, near_z + 1, 4096) ||
      !between(w, 1, 256) || !between(h, 1, 256) ||
      !between(cx, 0, w - 1) || !between(cy, 0, h - 1) ||
      !between(fx, 1, 256) || !between(fy, 1, 256) ||
      [start, end].some(p => p.length !== 3 ||
        ![...p].every(v => between(v, -4096, 4096)))) return null;
  const depth = (a, b, z) => [
    lerp(a[0], b[0], z - a[2], b[2] - a[2]),
    lerp(a[1], b[1], z - a[2], b[2] - a[2]),
    z,
  ];
  let a = start, b = end;
  if ((a[2] < near_z && b[2] < near_z) || (a[2] > far_z && b[2] > far_z)) return null;
  if (a[2] < near_z) a = depth(a, b, near_z);
  if (b[2] < near_z) b = depth(b, a, near_z);
  if (a[2] > far_z) a = depth(a, b, far_z);
  if (b[2] > far_z) b = depth(b, a, far_z);

  const x = [a, b].map(p => cx + Math.trunc(p[0] * fx / p[2]));
  const y = [a, b].map(p => cy + Math.trunc(p[1] * fy / p[2]));
  const code = i => (x[i] < 0 ? 1 : x[i] >= w ? 2 : 0) |
                    (y[i] < 0 ? 4 : y[i] >= h ? 8 : 0);
  for (let pass = 0; pass < 8; pass++) {
    const left = code(0), right = code(1);
    if (!(left | right)) return [x[0], y[0], x[1], y[1]];
    if (left & right) return null;
    const i = left ? 0 : 1, j = i ^ 1, edge = left || right;
    if (edge & 12) {
      const bound = edge & 4 ? 0 : h - 1;
      x[i] = lerp(x[i], x[j], bound - y[i], y[j] - y[i]);
      y[i] = bound;
    } else {
      const bound = edge & 1 ? 0 : w - 1;
      y[i] = lerp(y[i], y[j], bound - x[i], x[j] - x[i]);
      x[i] = bound;
    }
  }
  return null;
}
