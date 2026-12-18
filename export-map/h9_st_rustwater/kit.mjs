// The pure helpers the plan is made with: noise, easing, seeded dice, and `meshed` (a height on a grid, in whole steps, level over each
// triangle). The same as ../adv_space_asteroid/kit.mjs's, kept here without SMAK so that plan.mjs imports with nothing else installed (a
// plugin's tool, a test, the layout picture). Change them there and here together.
export const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));
export const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
export const lerp = (a, b, t) => a + (b - a) * t;
export function hash(a, b, s = 0) {
  let h = Math.imul(a | 0, 374761393) ^ Math.imul(b | 0, 668265263) ^ Math.imul(s + 1, 1274126177);
  h = Math.imul(h ^ (h >>> 13), 1274126177); h = Math.imul(h ^ (h >>> 15), 2246822519);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967296;
}
/** Smooth noise, -1 to 1. */
export function noise(x, y, s = 0) {
  const i = Math.floor(x), j = Math.floor(y), f = x - i, g = y - j, u = f * f * (3 - 2 * f), v = g * g * (3 - 2 * g);
  return lerp(lerp(hash(i, j, s), hash(i + 1, j, s), u), lerp(hash(i, j + 1, s), hash(i + 1, j + 1, s), u), v) * 2 - 1;
}
export const fbm = (x, y, s = 0, o = 4) => { let v = 0, k = 1, m = 0; for (let i = 0; i < o; i++) { v += k * noise(x, y, s + i * 17); m += k; k *= 0.5; x = x * 2.03 + 5.1; y = y * 2.03 - 3.7; } return v / m; };
/** A row of numbers that is the same every build. */
export const dice = (seed) => { let n = 0; return (a = 0, b = 1) => a + (b - a) * hash(n++, seed, 911); };
/**
 * A height as the map has it: fn's, taken at the grid's corners to whole steps of `step` from `base`, and level over each triangle between
 * them (the cell's diagonal alternates, (i + j) odd from its first corner to its third). The steps let facets share their planes.
 */
export function meshed(fn, { x0, y0, cell, step = 32, base = 0 }) {
  const kept = new Map();
  const corner = (i, j) => { const k = i * 4096 + j; let v = kept.get(k); if (v === undefined) kept.set(k, (v = base + Math.round((fn(x0 + i * cell, y0 + j * cell) - base) / step) * step)); return v; };
  const at = (x, y) => {
    const u = (x - x0) / cell, v = (y - y0) / cell, i = Math.floor(u + 1e-9), j = Math.floor(v + 1e-9), p = Math.max(0, u - i), q = Math.max(0, v - j);
    if (p < 1e-6 && q < 1e-6) return corner(i, j);
    const a = corner(i, j), b = corner(i + 1, j), c = corner(i + 1, j + 1), d = corner(i, j + 1);
    if ((i + j) % 2) return p >= q ? a + (b - a) * p + (c - b) * q : a + (c - d) * p + (d - a) * q;
    return p + q <= 1 ? a + (b - a) * p + (d - a) * q : c + (d - c) * (1 - p) + (b - c) * (1 - q);
  };
  at.corner = corner;
  return at;
}
