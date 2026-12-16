// The spice of HAVOC 9's deepest mines (the mining plugin), made with SMAK: a crusted mound of rust-orange and amber grains on dark rock, glowing
// hot amber in its cracks and pores, and a small lump of it as it lies on the floor. The sibling of make-crystals.mjs.
//   spice.mdl    the deposit that is mined: about 40 x 40 across and 32 high, the origin the floor under the middle
//   w_spice.mdl  a loose lump of it (an ARP item pack): about 12 across, the origin the floor under the middle
//
//   node modelling/make-spice.mjs [output folder, default H9XASH/ts/models/h9] [--look <folder, default modelling/crystal-preview; "none": no pictures>]
//
// One skin. spice.mdl has one bodypart, "stage", of five models as crystal.mdl has: 0 whole; 1 cracked (plates of the crust split, the glow showing
// in the splits); 2 chipped (more split, some plates and grains gone, the core bare under them); 3 broken (its top broken off, a glowing break, wide
// glowing cracks); 4 the stump: the dark rock with a little crust left. One sequence, "idle".
// The mound is a glowing core (full bright, texture flag 4) under a crust of thick plates with gaps between them; the plates' tops are lit, their
// edges full bright, so the cracks glow in the dark. Grains, some lit and some glowing, lie in clumps on it. Every face is hard.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, framing, workshop } from "../smak/src/index.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const args = process.argv.slice(2);
const looks = args.indexOf("--look");
const LOOK = looks < 0 ? join(HERE, "crystal-preview") : args.splice(looks, 2)[1];
const OUT = args[0] ?? join(HERE, "..", "H9XASH", "ts", "models", "h9");
mkdirSync(OUT, { recursive: true });
const { fbm, bell, mix, step, times } = workshop;
const rgb = (r, g, b) => [r / 255, g / 255, b / 255];

// ---- the colours
const CRUST = rgb(84, 36, 14), RUST = rgb(138, 58, 18), AMBER = rgb(214, 120, 26), GOLD = rgb(255, 196, 70), HOT = rgb(255, 236, 160), EMBER = rgb(120, 34, 6), SOOT = rgb(30, 14, 8);

// ---- the pictures
// CRUST (lit): the plates' tops, four that differ; the lit grains
const CW = 256, CH = 128;
const PLATES = Array.from({ length: 4 }, (_, k) => ({ x: k * 64, y: 0, w: 62, h: 62 }));
const GRAIN = { x: 0, y: 66, w: 60, h: 60 };
// GLOW (full bright): the core, hot and dim; the plates' edges, hot and dim; glowing grains at three brightnesses; a break
const GW = 256, GH = 128;
const CORE = { x: 0, y: 0, w: 62, h: 62 };
const COREHOT = { x: 64, y: 0, w: 62, h: 62 };
const COREDIM = { x: 128, y: 0, w: 62, h: 62 };
const WALL = { x: 192, y: 0, w: 30, h: 62 };
const WALLHOT = { x: 224, y: 0, w: 30, h: 62 };
const GRAINS = Array.from({ length: 3 }, (_, k) => ({ x: k * 42, y: 66, w: 40, h: 40 }));
// ROCK (lit): dark rock under it
const RW = 256, RH = 256;
const RTOP = { x: 0, y: 0, w: 256, h: 128 };
const RSIDE = { x: 0, y: 128, w: 256, h: 128 };

function crustPicture() {
  const s = workshop.sheet(CW, CH, RUST);
  PLATES.forEach((z, k) =>
    s.zone(z, (u, v) => {
      // grains packed together, each lit on its upper side, dark pores between them, flecks of gold dust
      const cell = fbm(u / 3.2, v / 3.2, 10 + k), big = fbm(u / 18, v / 18, 20 + k);
      let c = mix(CRUST, RUST, step(0.25, 0.8, big));
      c = mix(c, AMBER, 0.55 * step(0.62, 0.8, cell)); // the grains' lit tops
      c = times(c, 0.7 + 0.5 * cell);
      c = mix(c, SOOT, 0.8 * step(0.3, 0.2, cell) * step(0.35, 0.6, fbm(u / 7, v / 7, 30 + k)));
      c = mix(c, GOLD, 0.85 * step(0.84, 0.9, fbm(u / 1.3, v / 1.3, 40 + k)));
      // the crust is darker and burnt at its rim
      const rim = Math.min(u, v, z.w - u, z.h - v) / 10;
      return times(c, 0.6 + 0.4 * Math.min(1, rim));
    }, 2));
  s.zone(GRAIN, (u, v) => times(mix(RUST, AMBER, v / GRAIN.h), 0.8 + 0.3 * fbm(u / 3, v / 3, 51)), 2);
  return s.image();
}
function glowPicture() {
  const s = workshop.sheet(GW, GH, AMBER);
  const core = (u, v, seed, k) => {
    const cell = fbm(u / 3, v / 3, seed), big = fbm(u / 14, v / 14, seed + 1);
    let c = mix(AMBER, GOLD, step(0.3, 0.8, big));
    c = mix(c, HOT, step(0.6, 0.85, cell) * 0.8);
    c = mix(c, EMBER, 0.6 * step(0.32, 0.2, cell));
    return times(c, k);
  };
  s.zone(CORE, (u, v) => core(u, v, 60, 0.95), 2);
  s.zone(COREHOT, (u, v) => mix(core(u, v, 61, 1.05), HOT, 0.25), 2);
  s.zone(COREDIM, (u, v) => mix(times(core(u, v, 62, 0.8), 0.85), SOOT, 0.35 * step(0.55, 0.75, fbm(u / 8, v / 8, 63))), 2);
  // a plate's edge seen from the side: hot where it meets the core (the bottom), going to the crust's colour at its top
  const wall = (u, v, hot) => {
    const t = v / WALL.h;
    let c = mix(mix(RUST, AMBER, 0.4), hot ? HOT : GOLD, step(0.25, 0.95, t));
    return times(c, 0.85 + 0.3 * fbm(u / 3, v / 3, 70));
  };
  s.zone(WALL, (u, v) => wall(u, v, false), 2);
  s.zone(WALLHOT, (u, v) => wall(u, v, true), 2);
  GRAINS.forEach((z, k) => s.zone(z, (u, v) => times(mix(AMBER, GOLD, 1 - v / z.h), [0.72, 0.88, 1.02][k]), 2));
  return s.image();
}
function rockPicture() {
  const s = workshop.sheet(RW, RH, rgb(40, 34, 32));
  const rock = (u, v, seed) => {
    const big = fbm(u / 50, v / 50, seed), fine = fbm(u / 5, v / 5, seed + 1);
    let c = mix(rgb(30, 26, 26), rgb(66, 56, 50), big);
    c = times(c, 0.7 + 0.55 * fine);
    c = times(c, 1 - 0.5 * step(0.04, 0, Math.abs(fbm(u / 26, v / 26, seed + 2) - 0.5)));
    // rust-orange dust settled on it, and a few specks of gold
    c = mix(c, rgb(120, 56, 22), 0.4 * step(0.55, 0.8, fbm(u / 20, v / 20, seed + 3)));
    return mix(c, GOLD, 0.7 * step(0.88, 0.92, fbm(u / 1.4, v / 1.4, seed + 4)));
  };
  s.zone(RTOP, (u, v) => rock(u, v, 100), 2);
  s.zone(RSIDE, (u, v) => times(rock(u, v, 200), 0.9), 2);
  return s.image();
}

// ---- vectors and triangles (as make-crystals.mjs)
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const len = (a) => Math.hypot(...a);
const unit = (a) => mul(a, 1 / len(a));
const lerp = (a, b, t) => add(a, mul(sub(b, a), t));
const centroid = (pts) => mul(pts.reduce(add, [0, 0, 0]), 1 / pts.length);
const newell = (pts) => {
  let n = [0, 0, 0];
  for (let i = 0; i < pts.length; i++) n = add(n, cross(pts[i], pts[(i + 1) % pts.length]));
  return unit(n);
};
function seeded(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
let GROUP = 1;
// Full-bright faces are not lit, so their normals do not matter: they all share one group, smoothed whatever the bend, to keep within the engine's
// 2048 normals a submodel. A lit grain is smoothed over itself alone.
const SHARED = 0;
const uvIn = (zone, W, H, s, t) => [(zone.x + 1 + Math.max(0, Math.min(1, s)) * (zone.w - 2)) / W, (zone.y + 1 + Math.max(0, Math.min(1, t)) * (zone.h - 2)) / H];
function tri(list, a, b, c, out, uv, group, smooth) {
  const n = cross(sub(b, a), sub(c, a));
  if (len(n) < 1e-7) return;
  const order = dot(n, out) >= 0 ? [a, b, c] : [a, c, b];
  list.push(order.map((p) => ({ p: [...p], uv: uv(p), bone: 0, group, ...(smooth ? { smooth } : {}) })));
}
function polygon(list, pts, out, uv, group = GROUP++, smooth) {
  for (let i = 1; i + 1 < pts.length; i++) tri(list, pts[0], pts[i], pts[i + 1], out, uv, group, smooth);
}
const glowPolygon = (M, pts, out, uv) => polygon(M.glow, pts, out, uv, SHARED, 180);
function clipPoly(pts, n, d) {
  const keep = [];
  for (let i = 0; i < pts.length; i++) {
    const p = pts[i], q = pts[(i + 1) % pts.length];
    const dp = dot(n, p) - d, dq = dot(n, q) - d;
    if (dp <= 0) keep.push(p);
    if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0)) keep.push(lerp(p, q, dp / (dp - dq)));
  }
  return keep.length >= 3 ? keep : null;
}
/** A planar mapping of a face into a zone: about its middle, `size` units across the zone. */
function planar(zone, W, H, c, n, size, turn = 0) {
  const e1 = unit(cross(n, Math.abs(n[2]) > 0.9 ? [Math.cos(turn), Math.sin(turn), 0] : [0, 0, 1]));
  const e2 = cross(n, e1);
  return (p) => uvIn(zone, W, H, 0.5 + dot(sub(p, c), e1) / size, 0.5 + dot(sub(p, c), e2) / size);
}
const LIGHT = unit([0.45, -0.55, 0.7]);

// ---- the rock under it: a lump, as the crystal's
function rockUV(p, n) {
  if (n[2] > 0.55) return uvIn(RTOP, RW, RH, (p[0] + 23) / 46, (p[1] + 23) / 46);
  const s = Math.abs(n[0]) > Math.abs(n[1]) ? p[1] : p[0];
  return uvIn(RSIDE, RW, RH, (s + 23) / 46, 1 - p[2] / 12);
}
function lump(M, x, y, rings, sides, seed, rough, scale = 1) {
  const pts = rings.map(([z, r], i) =>
    Array.from({ length: sides }, (_, k) => {
      const a = (k / sides) * 2 * Math.PI + (i % 2) * (Math.PI / sides) + 0.3 * (fbm(k, i, seed) - 0.5);
      const g = r * (1 + rough * (fbm(Math.cos(a) * 2 + 5, Math.sin(a) * 2 + i * 0.7, seed + 1) - 0.5));
      return [x + g * Math.cos(a), y + g * Math.sin(a), i === 0 ? 0 : z + rough * 3 * scale * (fbm(k * 0.7, i, seed + 2) - 0.5)];
    }),
  );
  const mid = [x, y, rings.at(-1)[0] * 0.4];
  const top = [x, y, rings.at(-1)[0] + 0.3];
  const group = GROUP++;
  const put = (a, b, c) => {
    const n = cross(sub(b, a), sub(c, a));
    const out = sub(centroid([a, b, c]), mid);
    const nn = unit(dot(n, out) >= 0 ? n : mul(n, -1));
    tri(M.rock, a, b, c, out, (p) => rockUV(p, nn), group);
  };
  for (let i = 0; i + 1 < pts.length; i++)
    for (let k = 0; k < sides; k++) {
      const q = (k + 1) % sides;
      put(pts[i][k], pts[i][q], pts[i + 1][q]);
      put(pts[i][k], pts[i + 1][q], pts[i + 1][k]);
    }
  for (let k = 0; k < sides; k++) put(pts.at(-1)[k], pts.at(-1)[(k + 1) % sides], top);
}

// ---- the mound of spice: a core of facets, and a plate of crust on each
/**
 * The facets of a lumpy dome: rings of [height, radius] about the middle, `sides` round, its top a point. Each facet: { pts, n, ring }.
 * `cutAt`: the rings after that one are broken off, and the break is a facet of its own ({ cap: true }).
 */
function dome(rings, sides, seed, rough, cutAt, at = [0, 0]) {
  const rnd = seeded(seed);
  const P = rings.map(([z, r], i) =>
    Array.from({ length: sides }, (_, k) => {
      const a = ((k + (i % 2) * 0.5) / sides) * 2 * Math.PI + 0.25 * (rnd() - 0.5);
      const g = r * (1 + rough * (rnd() - 0.5));
      return [at[0] + g * Math.cos(a), at[1] + g * Math.sin(a), z + (i ? rough * 2.5 * (rnd() - 0.5) : 0)];
    }),
  );
  const top = [at[0] + 0.6 * (rnd() - 0.5), at[1] + 0.6 * (rnd() - 0.5), rings.at(-1)[0] + 1.2];
  const last = cutAt ?? rings.length - 1;
  const facets = [];
  const mid = [at[0], at[1], rings[0][0]];
  const face = (pts, ring, extra = {}) => {
    let n = newell(pts);
    if (dot(n, sub(centroid(pts), mid)) < 0) n = mul(n, -1);
    facets.push({ pts, n, ring, ...extra });
  };
  for (let i = 0; i < last; i++)
    for (let k = 0; k < sides; k++) {
      const q = (k + 1) % sides;
      const quad = [P[i][k], P[i][q], P[i + 1][q], P[i + 1][k]];
      // a skew quad is two triangles; some flat ones stay whole, for plates of two sizes
      if (rnd() < 2) face(quad, i); // (the draw is kept so that the numbers after it stay as they were)
      else if (rnd() < 0.5) { face([quad[0], quad[1], quad[2]], i); face([quad[0], quad[2], quad[3]], i); }
      else { face([quad[0], quad[1], quad[3]], i); face([quad[1], quad[2], quad[3]], i); }
    }
  if (cutAt === undefined) for (let k = 0; k < sides; k++) face([P[last][k], P[last][(k + 1) % sides], top], last);
  else face([...P[last]], last, { cap: true });
  return facets;
}
/** A break: a shallow cone of facets over the outline, its middle sunk, each at the brightness the light would give it. */
function brokenTop(M, pts, n, rnd, zone) {
  const m = centroid(pts);
  const R = Math.max(...pts.map((p) => len(sub(p, m))));
  const centre = add(m, mul(n, -R * 0.28));
  const inner = pts.map((p) => add(lerp(m, p, 0.4 + 0.3 * rnd()), mul(n, (rnd() - 0.55) * R * 0.4)));
  const uv = planar(zone, GW, GH, m, n, 2.2 * R);
  for (let i = 0; i < pts.length; i++) {
    const j = (i + 1) % pts.length;
    for (const [a, b, c] of [[centre, inner[i], inner[j]], [inner[i], pts[i], pts[j]], [inner[i], pts[j], inner[j]]]) tri(M.glow, a, b, c, n, uv, SHARED, 180);
  }
}
/**
 * A plate of crust on a facet: its top the facet drawn smaller about its middle and raised by `thick`, lit; its edges slope down to the facet's own
 * corners and glow, so that between two plates is a glowing groove (and the plates share the facets' corners: few points).
 */
function plate(M, pts, n, { shrink, thick, rnd, hot }) {
  const c = centroid(pts);
  const base = pts;
  // the plate tilts a little, and its top is a little smaller than its foot
  const tiltDir = unit(sub(base[Math.floor(rnd() * base.length)], c));
  const tops = base.map((p) => add(lerp(c, p, shrink), mul(n, thick * (1 + 0.35 * dot(unit(sub(p, c)), tiltDir) * rnd()))));
  const tc = centroid(tops);
  polygon(M.body, tops, n, planar(PLATES[Math.floor(rnd() * 4)], CW, CH, tc, n, 9, rnd() * 6));
  for (let j = 0; j < base.length; j++) {
    const q = (j + 1) % base.length;
    const out = sub(centroid([base[j], base[q]]), c);
    const wallUV = (p) => {
      const u = p === base[j] || p === tops[j] ? 0 : 1;
      const v = p === base[j] || p === base[q] ? 1 : 0;
      return uvIn(hot ? WALLHOT : WALL, GW, GH, u, v);
    };
    glowPolygon(M, [base[j], base[q], tops[q], tops[j]], add(out, mul(n, 0.01)), wallUV);
  }
  return tops;
}
/** A grain: a little crystal of five or six sides pointed at both ends, lying on `at` along `axis`, lit or glowing. */
function grain(M, at, axis, r, h, rnd, glowing) {
  axis = unit(axis);
  const e1 = unit(cross(axis, Math.abs(axis[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1]));
  const e2 = cross(axis, e1);
  const n = rnd() < 0.5 ? 5 : 6;
  const turn = rnd() * 6;
  const ring = Array.from({ length: n }, (_, k) => {
    const a = turn + (k / n) * 2 * Math.PI, g = r * (0.8 + 0.4 * rnd());
    return add(at, add(mul(e1, Math.cos(a) * g), mul(e2, Math.sin(a) * g)));
  });
  const own = glowing ? SHARED : GROUP++;
  const ends = [add(at, mul(axis, h * (0.8 + 0.4 * rnd()))), add(at, mul(axis, -h * (0.6 + 0.3 * rnd())))];
  for (let k = 0; k < n; k++)
    for (const end of ends) {
      const a = ring[k], b = ring[(k + 1) % n];
      const out = sub(centroid([a, b, end]), at);
      const f = unit(cross(sub(b, a), sub(end, a)));
      const level = Math.max(0, Math.min(2, Math.round(1 + 1.6 * Math.abs(dot(f, LIGHT)) - 0.3)));
      const zone = glowing ? GRAINS[level] : GRAIN;
      const W = glowing ? GW : CW, H = glowing ? GH : CH;
      const uv = (p) => (p === end ? uvIn(zone, W, H, 0.5, 0.05) : uvIn(zone, W, H, p === a ? 0.1 : 0.9, 0.9));
      tri(glowing ? M.glow : M.body, a, b, end, out, uv, own, 180);
    }
}
/** A clump of grains about a point on the mound, standing out of it along `n`. */
function clump(M, at, n, rnd, count, size, glowShare) {
  const e1 = unit(cross(n, [0.3, 0.2, 1]));
  const e2 = cross(n, e1);
  for (let i = 0; i < count; i++) {
    const a = rnd() * 6.3, d = size * 1.2 * Math.sqrt(rnd());
    const p = add(at, add(mul(e1, Math.cos(a) * d), mul(e2, Math.sin(a) * d)));
    const axis = add(n, add(mul(e1, (rnd() - 0.5) * 1.4), mul(e2, (rnd() - 0.5) * 1.4)));
    const r = size * (0.35 + 0.35 * rnd());
    grain(M, add(p, mul(n, r * 0.4)), axis, r, r * (1.4 + rnd()), rnd, rnd() < glowShare);
  }
}

const ROCK = [[0, 19.8], [2, 20.2], [4.5, 18.6], [6.5, 15.8], [7.6, 11], [8.2, 5]];
const HEAP = [[3.2, 14.6], [8, 14.4], [13, 13], [18, 11], [22.5, 8.6], [26, 5.6], [28.2, 2.4]];
// the deposit is a large mound and three smaller ones grown against it; [where, rings, sides, seed]
const HEAPS = [
  [[0, 0], HEAP, 7, 500],
  [[9.6, -6.8], [[3, 8.6], [9, 8.4], [15, 6.2], [18.5, 2.4]], 5, 510],
  [[-10, 5], [[3, 7.6], [8, 7.4], [13, 5.2], [16, 2]], 5, 520],
  [[3.4, 11], [[3, 6.2], [7, 5.8], [10.6, 3.8], [12.6, 1.4]], 5, 530],
];
/** A stage of the deposit: n from 0 (whole) to 4 (the stump). */
function deposit(n) {
  const M = { body: [], glow: [], rock: [] };
  lump(M, 0, 0, ROCK, 11, 400, 0.24);
  for (const [x, y, r, h, seed] of [[15.5, -10, 4.6, 4.4, 410], [-14.5, 11, 4.2, 3.8, 420], [-6, -17, 3.8, 3.4, 430]])
    lump(M, x, y, [[0, r], [h * 0.55, r * 0.9], [h, r * 0.45]], 6, seed, 0.35);
  let facets = [];
  HEAPS.forEach(([at, rings, sides, seed], h) => {
    if (n === 4) {
      // the stump: a low crust where the large mound was, and nothing of the others
      if (h === 0) dome([[3.2, 14.6], [6, 13.4], [8.2, 9], [9.4, 3.6]], sides, seed, 0.25, undefined, at).forEach((f, i) => facets.push({ ...f, id: 3000 + i }));
      return;
    }
    // broken: the large mound's top is off, and the second mound's
    const cutAt = n === 3 ? [4, 2, undefined, undefined][h] : undefined;
    const base = h * 1000;
    dome(rings, sides, seed, 0.3, cutAt, at).forEach((f, i) => facets.push({ ...f, id: base + i }));
  });
  const look = {
    shrink: [0.86, 0.85, 0.83, 0.76, 0.8][n],
    hot: n === 3,
  };
  const tops = [];
  for (const f of facets) {
    // what each facet is: its own numbers, the same in every stage
    const own = seeded(700 + f.id);
    const [split, gone, thick, angle, tight] = [own(), own(), 0.7 + 1.6 * own() ** 2, own() * 6.3, own()];
    if (f.cap) {
      brokenTop(M, f.pts, f.n, own, n === 4 ? COREDIM : COREHOT);
      continue;
    }
    // broken away: the glowing core bare
    if (gone < [0, 0, 0.14, 0.3, 0.3][n]) {
      glowPolygon(M, f.pts, f.n, planar(n === 3 ? COREHOT : n === 4 ? COREDIM : CORE, GW, GH, centroid(f.pts), f.n, 7, angle));
      continue;
    }
    // split: two plates with a glowing crack between them
    let parts = [f.pts];
    if (split < [0, 0.3, 0.5, 0.75, 0.4][n]) {
      const c = centroid(f.pts);
      const t = unit(cross(f.n, [Math.cos(angle), Math.sin(angle), 0.3]));
      const a = clipPoly(f.pts, t, dot(t, c)), b = clipPoly(f.pts, mul(t, -1), -dot(t, c));
      if (a && b) parts = [a, b];
    }
    parts.forEach((p, k) => tops.push({ pts: plate(M, p, f.n, { ...look, shrink: look.shrink + 0.06 * (tight - 0.5), thick, rnd: own }), n: f.n, id: f.id * 2 + k }));
  }
  // clumps of grains on the plates; more of them gone at each stage
  tops.forEach((t) => {
    const own = seeded(9000 + t.id);
    if (own() > 0.2) return;
    if (own() < [0, 0, 0.2, 0.45, 0.5][n]) return;
    clump(M, centroid(t.pts), t.n, own, 2 + Math.floor(own() * 2), 0.9 + 0.7 * own(), 0.45);
  });
  // gold dust and loose grains on the rock about its foot
  const loose = seeded(950);
  for (let i = 0; i < 9; i++) {
    const a = loose() * 6.3, d = 16.5 + 2.2 * loose();
    const x = Math.cos(a) * d, y = Math.sin(a) * d;
    const z = d < 18 ? 4.6 - (d - 16.5) * 1.1 : 2.6;
    if (loose() < [0, 0, 0.1, 0.3, 0.6][n] && i % 2) continue;
    grain(M, [x, y, Math.max(0.6, z)], [Math.cos(a) * 0.6, Math.sin(a) * 0.6, 0.6], 0.7 + 0.4 * loose(), 1.2 + loose(), loose, loose() < 0.6);
  }
  return M;
}

/** The loose lump: a small heap of the same crust and grains, and a few grains beside it. */
function lumpOfSpice() {
  const M = { body: [], glow: [], rock: [] };
  const facets = dome([[0, 4.6], [1.8, 4.4], [3.4, 3.2], [4.6, 1.4]], 8, 1500, 0.22);
  // the core, lit to the floor
  facets.forEach((f, i) => {
    const own = seeded(1600 + i);
    const angle = own() * 6;
    if (own() < 0.12) return glowPolygon(M, f.pts, f.n, planar(CORE, GW, GH, centroid(f.pts), f.n, 5, angle));
    const t = plate(M, f.pts, f.n, { shrink: 0.8, thick: 0.45 + 0.35 * own(), rnd: own, hot: false });
    if (own() < 0.3) clump(M, centroid(t), f.n, own, 2, 0.55, 0.5);
  });
  const rnd = seeded(1700);
  for (const [x, y] of [[5.6, 1.4], [-4.8, 3.6], [1.2, -5.6], [-3.6, -4.4]]) grain(M, [x, y, 0.55], [x * 0.15, y * 0.15, 0.8], 0.6 + 0.3 * rnd(), 1 + 0.6 * rnd(), rnd, rnd() < 0.6);
  return M;
}

// ---- the files
const BODY = indexed(crustPicture(), "spice_crust.bmp");
const GLOW = { ...indexed(glowPicture(), "spice_glow.bmp"), flags: 4 };
const ROCKTEX = indexed(rockPicture(), "spice_rock.bmp");
const meshesOf = (M) => [
  ...(M.rock.length ? [{ tris: M.rock, texture: ROCKTEX }] : []),
  ...(M.body.length ? [{ tris: M.body, texture: BODY }] : []),
  ...(M.glow.length ? [{ tris: M.glow, texture: GLOW }] : []),
];
/** Lowest point on the floor, the middle over the origin. */
function settle(M) {
  const corners = [...M.rock, ...M.body, ...M.glow].flat();
  const lo = [0, 1, 2].map((i) => Math.min(...corners.map((q) => q.p[i])));
  const hi = [0, 1].map((i) => Math.max(...corners.map((q) => q.p[i])));
  const mid = [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2];
  for (const q of corners) q.p = [q.p[0] - mid[0], q.p[1] - mid[1], Math.max(0, q.p[2] - lo[2])];
  return M;
}
function bounds(models) {
  const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9];
  for (const m of models) for (const mesh of m.meshes) for (const t of mesh.tris) for (const { p } of t) for (let i = 0; i < 3; i++) { lo[i] = Math.min(lo[i], p[i]); hi[i] = Math.max(hi[i], p[i]); }
  return [lo, hi].map((v) => v.map((x) => Math.round(x * 100) / 100));
}
function finish(name, models, bodypart) {
  const mdl = buildMdl({
    name: `${name}.mdl`,
    bones: [{ name: "spice", parent: -1 }],
    bodyparts: [{ name: bodypart, models }],
    sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }],
    smooth: 40,
  });
  const report = check(mdl, "goldsrc", { name, kind: "props" });
  for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(`${name}: ${line}`);
  if (report.errors.length) process.exit(1);
  writeFileSync(join(OUT, `${name}.mdl`), mdl);
  console.log(`${join(OUT, `${name}.mdl`)} (${mdl.length} bytes)`);
  return mdl;
}

const STAGES = ["whole", "cracked", "chipped", "broken", "stump"];
const stageModels = STAGES.map((name, n) => ({ name, meshes: meshesOf(deposit(n)) }));
stageModels.forEach((m, n) => console.log(`stage ${n} ${m.name}: ${m.meshes.reduce((s, x) => s + x.tris.length, 0)} triangles, bounds ${JSON.stringify(bounds([m]))}`));
const big = finish("spice", stageModels, "stage");
const pieceModels = [{ name: "lump", meshes: meshesOf(settle(lumpOfSpice())) }];
console.log(`w_spice: ${pieceModels[0].meshes.reduce((s, x) => s + x.tris.length, 0)} triangles, bounds ${JSON.stringify(bounds(pieceModels))}`);
const small = finish("w_spice", pieceModels, "body");

if (LOOK !== "none") {
  mkdirSync(LOOK, { recursive: true });
  const save = (file, img) => writeFileSync(join(LOOK, file), png(img.width, img.height, img.rgba));
  const frame = framing(big, [{ body: 0 }]);
  save("spice_stages.png", tile(STAGES.map((_, body) => render(big, { body, yaw: 30, pitch: 18, width: 340, height: 340, within: frame, zoom: 1.25 })), 5, STAGES.map((s, i) => `${i} ${s}`)));
  const pf = framing(small, [{ body: 0 }]);
  save("w_spice.png", tile([[35, 30], [215, 30], [100, 60]].map(([yaw, pitch]) => render(small, { yaw, pitch, width: 320, height: 260, within: pf, zoom: 1.2 })), 3, []));
}
