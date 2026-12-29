// Curves and turns for keyed view-model clips. Plain JS, no dependency.
//
// ORIGIN AND LICENCE: clampedKeys (the easing: Blender's Bezier with auto-clamped handles) is ported from FreeMSC's
// assets/src/lib/curves.js (the same author's game, GPL-3.0). This file and the folder's others that use it are
// GPL-3.0-or-later (tools/LICENSE-GPLV3.txt). Tool side only: nothing here may go into reTS/ (Half-Life SDK licence).

export const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
export const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const mul = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
export const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
export const len = (a) => Math.hypot(a[0], a[1], a[2]);
export const unit = (a) => mul(a, 1 / (len(a) || 1));
/** a with its part along the unit n taken out, made a unit. */
export const across = (a, n) => unit(sub(a, mul(n, dot(a, n))));

/**
 * Keys [[t, number or array], ...] as Blender eases them: smooth through each key, flat at a peak or a dip and at the
 * ends, never past a key. Returns value(t).
 */
export function clampedKeys(points) {
  const pts = points.slice().sort((a, b) => a[0] - b[0]);
  const n = pts.length;
  const flat = !Array.isArray(pts[0][1]);
  const V = pts.map(([, v]) => (flat ? [v] : v));
  const T = pts.map(([t]) => t);
  const slope = V[0].map((_, c) =>
    V.map((_, i) => {
      if (i === 0 || i === n - 1) return 0;
      const a = V[i - 1][c], b = V[i][c], d = V[i + 1][c];
      if ((b - a) * (d - b) <= 0) return 0;
      const m = (d - a) / (T[i + 1] - T[i - 1]);
      const lim = 3 * Math.min(Math.abs(b - a) / (T[i] - T[i - 1]), Math.abs(d - b) / (T[i + 1] - T[i]));
      return Math.sign(m) * Math.min(Math.abs(m), lim);
    }),
  );
  return (t) => {
    if (n === 1 || t <= T[0]) return flat ? V[0][0] : V[0].slice();
    if (t >= T[n - 1]) return flat ? V[n - 1][0] : V[n - 1].slice();
    let i = 0;
    while (T[i + 1] < t) i++;
    const h = T[i + 1] - T[i], u = (t - T[i]) / h, u2 = u * u, u3 = u2 * u;
    const out = V[i].map((p0, c) =>
      (2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * slope[c][i] * h + (-2 * u3 + 3 * u2) * V[i + 1][c] + (u3 - u2) * slope[c][i + 1] * h);
    return flat ? out[0] : out;
  };
}

/** The value at one time t only (for keys whose values themselves move with time). */
export const keyedAt = (points, t) => clampedKeys(points)(t);

/** Quaternions [w, x, y, z] keyed: each turned to the near side of the one before, eased as numbers, made a unit. */
export function keyedTurnAt(points, t) {
  const pts = points.map(([u, q]) => [u, q.slice()]);
  for (let i = 1; i < pts.length; i++)
    if (pts[i][1].reduce((s, v, k) => s + v * pts[i - 1][1][k], 0) < 0) pts[i][1] = pts[i][1].map((v) => -v);
  const q = clampedKeys(pts)(t);
  const l = Math.hypot(...q);
  return q.map((v) => v / l);
}

/** A struck thing's answer: a damped swing from the moment `at` (frames), its first peak about 1. */
export const ring = (at, { period, decay }) => (f) => {
  if (f <= at) return 0;
  const u = f - at;
  return Math.exp(-u / decay) * Math.sin((2 * Math.PI * u) / period) * 1.35;
};
