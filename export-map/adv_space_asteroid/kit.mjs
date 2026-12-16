// Geometry the asteroid is made of, over SMAK's brushes (make/maps/source.mjs): noise, boxes with holes, rooms, and FIELDS: rock whose floor and
// ceiling are heights over a grid, so a cave has no straight wall and no seam (two triangles a cell share their corners with their neighbours).
import { S } from "./lib.mjs";
const { box, solid, prism } = S;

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

// a box is [x0, y0, z0, x1, y1, z1]
export const B = (b, texture) => box([b[0], b[1], b[2]], [b[3], b[4], b[5]], texture);
export const grown = (b, t) => [b[0] - t, b[1] - t, b[2] - t, b[3] + t, b[4] + t, b[5] + t];
const meets = (a, b) => [0, 1, 2].every((k) => a[k] < b[k + 3] && b[k] < a[k + 3]);

/** What is left of a box when others are taken out of it, as few boxes as a greedy join makes. */
export function minus(b, holes) {
  const cut = holes.filter((h) => meets(b, h));
  if (!cut.length) return [b];
  const marks = [0, 1, 2].map((k) => [...new Set([b[k], b[k + 3], ...cut.flatMap((h) => [h[k], h[k + 3]]).filter((v) => v > b[k] && v < b[k + 3])])].sort((p, q) => p - q));
  const [X, Y, Z] = marks, nx = X.length - 1, ny = Y.length - 1, nz = Z.length - 1, full = new Uint8Array(nx * ny * nz), at = (i, j, k) => (i * ny + j) * nz + k;
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) for (let k = 0; k < nz; k++) {
    const p = [(X[i] + X[i + 1]) / 2, (Y[j] + Y[j + 1]) / 2, (Z[k] + Z[k + 1]) / 2];
    full[at(i, j, k)] = cut.some((h) => [0, 1, 2].every((q) => p[q] > h[q] && p[q] < h[q + 3])) ? 0 : 1;
  }
  const out = [];
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) for (let k = 0; k < nz; k++) {
    if (!full[at(i, j, k)]) continue;
    let K = k, J = j, I = i;
    while (K + 1 < nz && full[at(i, j, K + 1)]) K++;
    const row = (jj) => { for (let q = k; q <= K; q++) if (!full[at(i, jj, q)]) return false; return true; };
    while (J + 1 < ny && row(J + 1)) J++;
    const slab = (ii) => { for (let jj = j; jj <= J; jj++) for (let q = k; q <= K; q++) if (!full[at(ii, jj, q)]) return false; return true; };
    while (I + 1 < nx && slab(I + 1)) I++;
    for (let ii = i; ii <= I; ii++) for (let jj = j; jj <= J; jj++) for (let q = k; q <= K; q++) full[at(ii, jj, q)] = 0;
    out.push([X[i], Y[j], Z[k], X[I + 1], Y[J + 1], Z[K + 1]]);
  }
  return out;
}

/** The six walls round an open box, `t` thick, with the boxes of `doors` (and any other) taken out. tex: { wall, floor, ceiling } */
export function room(inner, doors, tex, t = 16) {
  const [x0, y0, z0, x1, y1, z1] = inner, o = grown(inner, t), out = [];
  const put = (b, wears) => { for (const q of minus(b, doors)) out.push(B(q, wears)); };
  const rim = tex.rim ?? tex.wall;
  put([o[0], o[1], o[2], o[3], o[4], z0], { top: tex.floor, bottom: "NULL", sides: rim });
  put([o[0], o[1], z1, o[3], o[4], o[5]], { top: tex.roof ?? "NULL", bottom: tex.ceiling, sides: rim });
  put([o[0], o[1], z0, x0, o[4], z1], tex.wall); put([x1, o[1], z0, o[3], o[4], z1], tex.wall);
  put([x0, o[1], z0, x1, y0, z1], tex.wall); put([x0, y1, z0, x1, o[4], z1], tex.wall);
  return out;
}

/** A sloped tunnel along x from (x0, z0) to (x1, z1): floor heights at its ends; y0..y1 its inside, h high. */
export function decline(x0, z0, x1, z1, y0, y1, h, tex, t = 16) {
  const along = (a, b) => [[x0, z0 + a], [x1, z1 + a], [x1, z1 + b], [x0, z0 + b]];
  return [prism("y", along(-t, 0), y0 - t, y1 + t, { top: tex.floor, bottom: "NULL", sides: "NULL" }), prism("y", along(h, h + t), y0 - t, y1 + t, { top: "NULL", bottom: tex.ceiling, sides: "NULL" }),
    prism("y", along(0, h), y0 - t, y0, { top: "NULL", bottom: "NULL", sides: tex.wall }), prism("y", along(0, h), y1, y1 + t, { top: "NULL", bottom: "NULL", sides: tex.wall })];
}

/**
 * A height as the rock has it: fn's, taken at the grid's corners to whole steps of `step` from `base`, and level over each triangle between them. The
 * steps let facets share their planes: without them 23,000 triangles overran the compiler's 262,144 (each has four planes a hull). Lamps, crystals
 * and posts stand on this, so nothing floats.
 */
export function meshed(fn, { x0, y0, cell, step = 32, base = 0 }) {
  const kept = new Map();
  const corner = (i, j) => { const k = i * 4096 + j; let v = kept.get(k); if (v === undefined) kept.set(k, (v = base + Math.round((fn(x0 + i * cell, y0 + j * cell) - base) / step) * step)); return v; };
  return (x, y) => {
    const u = (x - x0) / cell, v = (y - y0) / cell, i = Math.floor(u + 1e-9), j = Math.floor(v + 1e-9), p = Math.max(0, u - i), q = Math.max(0, v - j);
    if (p < 1e-6 && q < 1e-6) return corner(i, j);
    const a = corner(i, j), b = corner(i + 1, j), c = corner(i + 1, j + 1), d = corner(i, j + 1);
    if ((i + j) % 2) return p >= q ? a + (b - a) * p + (c - b) * q : a + (c - d) * p + (d - a) * q;
    return p + q <= 1 ? a + (b - a) * p + (d - a) * q : c + (d - c) * (1 - p) + (b - c) * (1 - q);
  };
}

/**
 * Rock over a grid: { x0, y0, x1, y1, cell, zlo, zhi, floor(x, y), ceiling(x, y) or null (open to the sky), skip: [[x0, y0, x1, y1]] (left to others),
 * tex: { ground, rock, scale } }. Returns { detail, fill }: the triangles' prisms (for a func_detail), and boxes for what is rock from bottom to top (world
 * brushes: they seal and hide what lies behind them).
 */
export function field(f) {
  const { x0, y0, cell, zlo, zhi, tex } = f, nx = Math.round((f.x1 - x0) / cell), ny = Math.round((f.y1 - y0) / cell), detail = [], fill = [];
  const F = new Float64Array((nx + 1) * (ny + 1)), C = new Float64Array((nx + 1) * (ny + 1)), id = (i, j) => i * (ny + 1) + j;
  for (let i = 0; i <= nx; i++) for (let j = 0; j <= ny; j++) {
    const x = x0 + i * cell, y = y0 + j * cell;
    F[id(i, j)] = Math.round(clamp(f.floor(x, y), zlo + 8, zhi - 8));
    C[id(i, j)] = f.ceiling ? Math.round(clamp(f.ceiling(x, y), zlo + 16, zhi - 4)) : Infinity;
  }
  const skipped = (i, j) => (f.skip ?? []).some((r) => { const x = x0 + (i + 0.5) * cell, y = y0 + (j + 0.5) * cell; return x > r[0] && x < r[2] && y > r[1] && y < r[3]; });
  const edge = (i, j) => i < 0 || j < 0 || i >= nx || j >= ny || skipped(i, j);
  const closed = (i, j) => [[i, j], [i + 1, j], [i, j + 1], [i + 1, j + 1]].every(([a, b]) => F[id(a, b)] >= C[id(a, b)]);
  const solidCell = new Uint8Array(nx * ny);
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) {
    if (skipped(i, j)) continue;
    if (f.ceiling && closed(i, j)) { solidCell[i * ny + j] = 1; continue; }
    const P = (a, b) => [x0 + a * cell, y0 + b * cell, a, b];
    const c = [P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1)];
    const tris = (i + j) % 2 ? [[c[0], c[1], c[2]], [c[0], c[2], c[3]]] : [[c[0], c[1], c[3]], [c[1], c[2], c[3]]];
    // a side that meets what is not this field's (a room, the edge) may be seen where the two do not fit: it wears rock
    const open = edge(i - 1, j) || edge(i + 1, j) || edge(i, j - 1) || edge(i, j + 1);
    const side = open ? { name: tex.rock, scale: tex.scale } : "NULL";
    for (const t of tris) {
      const low = t.map(([x, y]) => [x, y, zlo]), high = t.map(([x, y]) => [x, y, zhi]);
      const faces = [[0, 1, 2], [3, 4, 5], [0, 1, 3], [1, 2, 4], [2, 0, 5]];
      const worn = (way, slope) => (n) => {
        if (Math.abs(n[2]) < 1e-6) return side;
        if (Math.sign(n[2]) !== way) return { name: "NULL", scale: 1 };
        return { name: way > 0 && n[2] > slope ? tex.ground : tex.rock, scale: tex.scale, align: n[2] * way > 0.7 ? "world" : "auto" };
      };
      const ft = t.map(([x, y, a, b]) => [x, y, F[id(a, b)]]);
      detail.push(solid([...low, ...ft], worn(1, f.slope ?? 0.8), { faces }));
      if (f.ceiling) detail.push(solid([...t.map(([x, y, a, b]) => [x, y, C[id(a, b)]]), ...high], worn(-1, 2), { faces }));
    }
  }
  // the cells that are all rock, joined into boxes
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) {
    if (!solidCell[i * ny + j]) continue;
    let J = j, I = i;
    while (J + 1 < ny && solidCell[i * ny + J + 1]) J++;
    const row = (ii) => { for (let q = j; q <= J; q++) if (!solidCell[ii * ny + q]) return false; return true; };
    while (I + 1 < nx && row(I + 1)) I++;
    for (let ii = i; ii <= I; ii++) for (let q = j; q <= J; q++) solidCell[ii * ny + q] = 0;
    fill.push([x0 + i * cell, y0 + j * cell, zlo, x0 + (I + 1) * cell, y0 + (J + 1) * cell, zhi]);
  }
  return { detail, fill };
}

/** A cave's shape from its parts: chambers { at: [x, y], r, h } and tunnels { from, to, r, h }. Gives open(x, y): how far inside (over 0) or in the rock
 *  (under 0) a spot is, and the height there. */
export function cave(parts, { rough = 46, size = 420, seed = 1 } = {}) {
  return (x, y) => {
    let best = -1e9, w = 0, h = 0;
    for (const p of parts) {
      let d;
      if (p.at) d = p.r - Math.hypot(x - p.at[0], y - p.at[1]);
      else {
        const [ax, ay] = p.from, [bx, by] = p.to, dx = bx - ax, dy = by - ay, t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy));
        d = p.r - Math.hypot(x - ax - t * dx, y - ay - t * dy);
      }
      best = Math.max(best, d);
      const k = Math.exp(clamp(d, -600, 900) / 90); w += k; h += k * p.h;
    }
    return { inside: best + rough * fbm(x / size, y / size, seed, 3), h: h / w };
  };
}

/** Nothing the compiler would refuse. */
const sound = (b) => {
  const f = S.csgFaults(b), { faces, faults } = S.shapeOf(b);
  if (f.open.length || f.outside.length || faults.length) return false;
  // nor what it makes a hair out of: an edge under 2 units, or two facets that all but lie in one plane
  return faces.every((a, i) => a.polygon.every((p, k) => Math.hypot(...p.map((v, n) => v - a.polygon[(k + 1) % a.polygon.length][n])) > 2) && faces.every((c, k) => k <= i || a.normal.reduce((s, v, n) => s + v * c.normal[n], 0) < 0.996));
};
/** Makes a brush again until it is sound: the dice have moved on, so the next one differs. */
function tried(make) {
  for (let k = 0; k < 400; k++) { try { const b = make(); if (sound(b)) return b; } catch { /* not a solid: the next throw */ } }
  throw new Error("no sound brush in 400 throws");
}

/** A boulder: the hull of points on a squashed ball, its foot sunk. */
export const boulder = (at, size, r, texture) => tried(() => {
  const pts = [], n = 11, k = [size * r(0.75, 1.25), size * r(0.75, 1.25), size * r(0.5, 0.95)];
  for (let i = 0; i < n; i++) {
    const z = 1 - (2 * (i + 0.5)) / n, a = i * 2.39996 + r(-0.3, 0.3), q = Math.sqrt(1 - z * z), s = r(0.82, 1.1);
    pts.push([at[0] + Math.cos(a) * q * k[0] * s, at[1] + Math.sin(a) * q * k[1] * s, at[2] + z * k[2] * s + k[2] * 0.35].map(Math.round));
  }
  return solid(pts, texture);
});

/** One crystal: a five-sided shaft that leans along `lean` and ends in a point. */
export function shard(at, r, height, lean, turn, texture) {
  const ring = (z, k) => Array.from({ length: 5 }, (_, i) => { const a = turn + (i * 2 * Math.PI) / 5; return [at[0] + lean[0] * z + Math.cos(a) * r * k, at[1] + lean[1] * z + Math.sin(a) * r * k, at[2] + z]; });
  return [S.solid([...ring(-r, 0.8), ...ring(height * 0.72, 1)], texture), S.solid([...ring(height * 0.72, 1), [at[0] + lean[0] * height, at[1] + lean[1] * height, at[2] + height]], texture)];
}
/** A cluster of them round a foot. */
export function cluster(at, size, r, texture) {
  const out = [], n = Math.round(r(4, 7));
  for (let i = 0; i < n; i++) {
    const a = (i * 2 * Math.PI) / n + r(-0.4, 0.4), far = i ? r(0.35, 0.8) : 0, h = size * (i ? r(0.45, 0.95) : 1.35);
    out.push(...shard([at[0] + Math.cos(a) * far * size * 0.45, at[1] + Math.sin(a) * far * size * 0.45, at[2]], size * r(0.10, 0.17), h, [Math.cos(a) * far * 0.6, Math.sin(a) * far * 0.6], r(0, 6), texture));
  }
  return out;
}
