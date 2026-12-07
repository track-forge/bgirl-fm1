// SPDX-License-Identifier: GPL-3.0-only
export function validateRecipe(recipe) {
  const integer = (value, min, max) => Number.isInteger(value) && value >= min && value <= max;
  if (!recipe || Object.keys(recipe).sort().join() !== 'palette,segments,version' ||
      recipe.version !== 1 ||
      !Array.isArray(recipe.palette) || recipe.palette.length !== 4 ||
      !Array.from(recipe.palette).every(value => integer(value, 0, 65535)) ||
      !Array.isArray(recipe.segments) || !integer(recipe.segments.length, 1, 32)) {
    throw new Error('Unsupported recipe version, shape, palette or segment count');
  }
  for (const segment of recipe.segments) {
    if (!Array.isArray(segment) || segment.length !== 6 ||
        !['line', 'scroll'].includes(segment[0]) || !integer(segment[1], 1, 3) ||
        !Array.from(segment.slice(2)).every(value => integer(value, 0, 255))) {
      throw new Error('Unsupported segment operation or operand');
    }
  }
  return recipe;
}

// Q16 bars (64-bar cycle). The translation repeats across that wrap.
export function scrollOffset(seed, phase) {
  return (((Math.imul(seed, 1664525) + 1013904223) >>> 24) + (phase >>> 10)) & 255;
}

export function inkRole(role, phase, drop) {
  return role === 3 && !drop && (phase & 16383) >= 2048 ? 1 : role;
}
