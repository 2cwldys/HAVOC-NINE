// The mining crystals of HAVOC 9 (the mining plugin), made with SMAK: a cluster of hexagonal crystals with pointed ends, of several heights and tilts,
// grown out of a rough rock, and a few broken pieces of one as they lie on the floor.
//   crystal.mdl    the crystal that stands in the world and is mined: about 44 x 44 across and 57 high, the origin the floor under the middle
//   w_crystal.mdl  the loose pieces after it breaks (an ARP item pack): four shards about 14 across and 4 high, the origin the floor under the middle
//
//   node modelling/make-crystals.mjs [output folder, default H9XASH/ts/models/h9] [--look <folder, default modelling/crystal-preview; "none": no pictures>]
// Imported, it builds nothing: the Crystal Lobber Mutant (msscript/models/monsters/lobber_mutant_crystal.mjs) takes its kinds, pictures and
// crystals from here, so that the crystal in its hand is the map's.
//
// Six skins, the same order in both (skin = kind): 0 Quartz (white, clear), 1 Azurite (blue), 2 Verdite (green), 3 Aurite (gold), 4 Pyrope (red),
// 5 Voidstone (dark violet, a bright violet core). The rock is the same grey-brown in all six.
// crystal.mdl has one bodypart, "stage", of five models: 0 whole; 1 first cracks; 2 more cracks and two crystals chipped; 3 badly cracked, glowing
// cracks, a crystal's top broken off; 4 the stump: the rock with short broken stubs (what stands while it grows again). One sequence, "idle".
// The faces are hard (each its own normal); the middle of each side of a crystal, its pointed end, glowing cracks and broken faces are drawn full bright
// (texture flag 4), so that it glows in the dark; the sides about that core are lit.
import { writeFileSync, mkdirSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, framing, workshop } from "../smak/src/index.mjs";
import { withFamilies } from "./skin-families.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const MAIN = Boolean(process.argv[1]) && resolve(process.argv[1]) === fileURLToPath(import.meta.url); // run, not imported
const args = MAIN ? process.argv.slice(2) : [];
const looks = args.indexOf("--look");
const LOOK = looks < 0 ? join(HERE, "crystal-preview") : args.splice(looks, 2)[1];
const OUT = args[0] ?? join(HERE, "..", "H9XASH", "ts", "models", "h9");
if (MAIN) mkdirSync(OUT, { recursive: true });
const { fbm, bell, mix, step, times } = workshop;

// ---- the kinds: from the deep of a crystal to its pale tip, and its core
const rgb = (r, g, b) => [r / 255, g / 255, b / 255];
export const KINDS = [
  { name: "Quartz", deep: rgb(92, 104, 130), mid: rgb(172, 186, 210), light: rgb(226, 234, 248), pale: rgb(246, 249, 255), glow: rgb(196, 220, 255), hot: rgb(255, 255, 255) },
  { name: "Azurite", deep: rgb(8, 22, 84), mid: rgb(26, 82, 206), light: rgb(96, 160, 255), pale: rgb(206, 230, 255), glow: rgb(70, 150, 255), hot: rgb(220, 240, 255) },
  { name: "Verdite", deep: rgb(4, 52, 24), mid: rgb(22, 142, 66), light: rgb(100, 230, 130), pale: rgb(214, 255, 220), glow: rgb(70, 250, 120), hot: rgb(225, 255, 230) },
  { name: "Aurite", deep: rgb(84, 44, 4), mid: rgb(206, 140, 18), light: rgb(255, 210, 80), pale: rgb(255, 245, 196), glow: rgb(255, 200, 60), hot: rgb(255, 250, 220) },
  { name: "Pyrope", deep: rgb(62, 2, 10), mid: rgb(176, 16, 30), light: rgb(255, 86, 86), pale: rgb(255, 206, 200), glow: rgb(255, 60, 60), hot: rgb(255, 226, 218) },
  { name: "Voidstone", deep: rgb(14, 3, 24), mid: rgb(46, 12, 72), light: rgb(98, 36, 140), pale: rgb(206, 150, 255), glow: rgb(184, 80, 255), hot: rgb(244, 220, 255) },
];

// ---- the pictures
// BODY (lit): the sides of the crystals, six of them that differ
const BW = 256, BH = 128;
const SIDES = Array.from({ length: 6 }, (_, k) => ({ x: k * 42 + 2, y: 2, w: 40, h: 124 }));
// GLOW (full bright): the cores of the sides, the pointed ends at six brightnesses, broken faces, cracks
const GW = 256, GH = 128;
const CORES = Array.from({ length: 6 }, (_, k) => ({ x: k * 18, y: 0, w: 16, h: 128 }));
const TIPS = Array.from({ length: 6 }, (_, k) => ({ x: 108 + (k % 4) * 37, y: Math.floor(k / 4) * 37, w: 36, h: 36 }));
const FRACS = [{ x: 108, y: 86, w: 40, h: 40 }, { x: 182, y: 37, w: 36, h: 36 }, { x: 219, y: 37, w: 36, h: 36 }]; // a break, at three brightnesses
const CRACKLIT = { x: 152, y: 86, w: 20, h: 40 };
const CRACKHOT = { x: 176, y: 86, w: 20, h: 40 };
// ROCK (lit, the same in every skin)
const RW = 512, RH = 256;
const RTOP = { x: 0, y: 0, w: 256, h: 256 };
const RSIDE = { x: 256, y: 0, w: 256, h: 256 };

export function bodyPicture(K) {
  const s = workshop.sheet(BW, BH, K.deep);
  SIDES.forEach((z, k) =>
    s.zone(z, (px, py) => {
      const u = px / z.w, h = 1 - py / z.h; // across the face; from the foot (0) to the end (1)
      let c = mix(K.deep, K.mid, step(0, 0.55, h + 0.12 * (fbm(u * 2, h * 3, 10 + k) - 0.5)));
      c = mix(c, K.light, 0.85 * step(0.6, 1, h));
      // growth: streaks along the crystal, and fine bands across it (a quartz's sides are banded so)
      c = times(c, 0.88 + 0.26 * fbm(u * 2.2 + k, h * 0.8, 20 + k));
      c = times(c, 1 + 0.035 * Math.sin(h * 60 + 6 * fbm(u * 2, h * 6, 30 + k)));
      // milky clouds inside, low down
      c = mix(c, K.pale, 0.35 * step(0.55, 0.8, fbm(u * 3, h * 5, 40 + k)) * (1 - h));
      // the light seen through it: brighter towards the middle
      c = times(c, 0.9 + 0.22 * bell(u - 0.5, 0.3));
      // the edges catch the light; a darker line just within them, as a bevel
      const e = Math.min(u, 1 - u);
      c = times(c, 1 - 0.3 * bell(e - 0.09, 0.04));
      c = mix(c, K.pale, 0.75 * bell(e, 0.035));
      return c;
    }, 2));
  return s.image();
}

export function glowPicture(K) {
  const s = workshop.sheet(GW, GH, K.glow);
  CORES.forEach((z, k) =>
    s.zone(z, (px, py) => {
      const u = px / z.w, h = 1 - py / z.h;
      const mid = bell(u - 0.5, 0.32) * (0.75 + 0.5 * fbm(u * 2, h * 3, 55 + k)); // the core's light, fading into the sides
      const up = step(0.05, 1, h); // brighter towards the end, dim where it leaves the rock
      let c = mix(times(K.mid, 0.9), K.glow, (0.25 + 0.75 * mid) * (0.45 + 0.55 * up));
      c = mix(c, K.hot, 0.45 * mid * mid * up);
      c = times(c, 0.88 + 0.22 * fbm(u * 2, h * 4, 50 + k));
      // sparks inside
      c = mix(c, K.hot, 0.7 * step(0.82, 0.9, fbm(u * 6, h * 22, 60 + k)));
      return mix(times(K.mid, 0.85), c, step(0.0, 0.3, Math.min(u, 1 - u)));
    }, 2));
  TIPS.forEach((z, k) => {
    const b = 0.62 + 0.1 * k; // baked light: the facets of an end differ
    s.zone(z, (px, py) => {
      const u = px / z.w, v = py / z.h; // the facet's foot along v = 1, its point at (0.5, 0)
      let c = mix(K.mid, K.light, step(1, 0.45, v));
      c = mix(c, K.pale, 0.9 * step(0.5, 0.05, v));
      c = mix(c, K.glow, 0.3 * bell(u - 0.5, 0.25) * (1 - v));
      c = times(c, b * (0.88 + 0.24 * fbm(u * 3, v * 3, 70 + k)));
      // its two edges catch the light
      const edge = Math.min(Math.abs(u - 0.5 + 0.5 * v), Math.abs(u - 0.5 - 0.5 * v));
      c = mix(c, K.hot, 0.6 * bell(edge, 0.045));
      return mix(c, K.hot, 0.6 * bell(v, 0.12));
    }, 2);
  });
  // a fresh break: shell-like rings about a point, pale and glowing
  FRACS.forEach((FRAC, level) => s.zone(FRAC, (px, py) => {
    const u = px / FRAC.w - 0.42, v = py / FRAC.h - 0.38;
    const r = Math.hypot(u, v) + 0.08 * (fbm(px / 8, py / 8, 80) - 0.5);
    let c = mix(mix(K.hot, K.glow, 0.35), K.glow, step(0.02, 0.4, r));
    c = mix(c, K.mid, step(0.35, 0.7, r));
    c = times(c, 0.92 + 0.08 * Math.sin(r * 45) + 0.2 * (fbm(px / 6, py / 6, 82) - 0.5));
    c = mix(c, K.pale, 0.35 * step(0.65, 0.8, fbm(px / 4, py / 4, 81)));
    return times(c, [0.72, 0.88, 1.04][level]);
  }, 2));
  // a crack seen across it (left to right): dark at its sides, pale in its middle; the glowing one wider and brighter
  const black = times(K.deep, 0.18);
  s.zone(CRACKLIT, (px) => mix(black, mix(K.light, K.hot, 0.7), Math.min(1, 1.2 * bell(px / (CRACKLIT.w - 1) - 0.5, 0.15))), 2);
  s.zone(CRACKHOT, (px) => mix(black, mix(K.glow, K.hot, 0.55), Math.min(1, 1.5 * bell(px / (CRACKHOT.w - 1) - 0.5, 0.24))), 2);
  return s.image();
}

function rockPicture() {
  const s = workshop.sheet(RW, RH, rgb(80, 72, 64));
  const rock = (u, v, seed) => {
    u /= 2, v /= 2;
    const big = fbm(u / 40, v / 40, seed), fine = fbm(u / 6, v / 6, seed + 1);
    let c = mix(rgb(70, 62, 56), rgb(118, 106, 92), big);
    c = times(c, 0.72 + 0.5 * fine);
    // dark crevices and pits
    const vein = Math.abs(fbm(u / 22, v / 22, seed + 2) - 0.5);
    c = times(c, 1 - 0.45 * step(0.04, 0.0, vein));
    c = times(c, 1 - 0.5 * step(0.7, 0.8, fbm(u / 4, v / 4, seed + 3)));
    // a reddish brown stain, and a few bright flecks of mica
    c = mix(c, rgb(92, 60, 40), 0.35 * step(0.55, 0.75, fbm(u / 30, v / 30, seed + 4)));
    return mix(c, rgb(190, 182, 170), 0.8 * step(0.86, 0.9, fbm(u / 1.5, v / 1.5, seed + 5)));
  };
  s.zone(RTOP, (u, v) => rock(u, v, 100), 2);
  s.zone(RSIDE, (u, v) => times(rock(u, v, 200), 0.95), 2);
  return s.image();
}

// ---- vectors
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
export function seeded(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
/** A direction tilted `deg` from straight up, towards the compass `toward` (degrees about z). */
export const tilted = (deg, toward) => {
  const a = (deg * Math.PI) / 180, b = (toward * Math.PI) / 180;
  return [Math.sin(a) * Math.cos(b), Math.sin(a) * Math.sin(b), Math.cos(a)];
};

// ---- triangles into meshes. Each face its own group: hard facets.
let GROUP = 1;
const uvIn = (zone, W, H, s, t) => [(zone.x + 1 + Math.max(0, Math.min(1, s)) * (zone.w - 2)) / W, (zone.y + 1 + Math.max(0, Math.min(1, t)) * (zone.h - 2)) / H];
/** A triangle facing `out`, into `list`; `uv(p)` gives each corner its place in the picture. */
function tri(list, a, b, c, out, uv, group) {
  const n = cross(sub(b, a), sub(c, a));
  if (len(n) < 1e-7) return;
  const order = dot(n, out) >= 0 ? [a, b, c] : [a, c, b];
  list.push(order.map((p) => ({ p: [...p], uv: uv(p), bone: 0, group })));
}
function polygon(list, pts, out, uv, group = GROUP++) {
  for (let i = 1; i + 1 < pts.length; i++) tri(list, pts[0], pts[i], pts[i + 1], out, uv, group);
}
/** The part of a polygon where dot(n, p) <= d, and the points where its edges cross. */
function clipPoly(pts, n, d) {
  const keep = [], crossed = [];
  for (let i = 0; i < pts.length; i++) {
    const p = pts[i], q = pts[(i + 1) % pts.length];
    const dp = dot(n, p) - d, dq = dot(n, q) - d;
    if (dp <= 0) keep.push(p);
    if (Math.abs(dp) < 1e-9) crossed.push(p);
    if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0)) {
      const x = lerp(p, q, dp / (dp - dq));
      keep.push(x);
      crossed.push(x);
    }
  }
  return { keep: keep.length >= 3 ? keep : null, crossed };
}

// ---- a crystal: a hexagonal prism with a pointed end of six facets, as a convex solid that planes cut
/**
 * `at` the foot of its axis (inside the rock), `dir` the axis, `r` its radius, `long` the prism's length, `tip` the point's, `seed` its own
 * irregularity. Returns { faces, ...the measures the pictures are laid by }.
 */
export function crystal({ at, dir, r, long, tip, seed, taper = 0.93, turn: given }) {
  const rnd = seeded(seed);
  const axis = unit(dir);
  const e1 = unit(cross(axis, Math.abs(axis[2]) > 0.95 ? [1, 0, 0] : [0, 0, 1]));
  const e2 = cross(axis, e1);
  const turn = given ?? rnd() * Math.PI;
  const radii = Array.from({ length: 6 }, () => r * (0.86 + 0.28 * rnd()));
  const angles = Array.from({ length: 6 }, (_, k) => turn + (k * Math.PI) / 3 + (rnd() - 0.5) * 0.22);
  const ring = (s, k) => add(add(at, mul(axis, s)), add(mul(e1, Math.cos(angles[k]) * radii[k] * k_(s)), mul(e2, Math.sin(angles[k]) * radii[k] * k_(s))));
  const k_ = (s) => 1 + (taper - 1) * (s / long);
  const B = Array.from({ length: 6 }, (_, k) => ring(0, k));
  const T = Array.from({ length: 6 }, (_, k) => ring(long, k));
  const A = add(add(at, mul(axis, long + tip)), add(mul(e1, (rnd() - 0.5) * r * 0.35), mul(e2, (rnd() - 0.5) * r * 0.35)));
  const faces = [];
  for (let k = 0; k < 6; k++) {
    const j = (k + 1) % 6;
    faces.push({ kind: "side", k, pts: [B[k], B[j], T[j], T[k]] });
    faces.push({ kind: "tip", k, pts: [T[k], T[j], A] });
  }
  faces.push({ kind: "foot", pts: [...B].reverse() });
  const mid = centroid([...B, ...T]);
  for (const f of faces) {
    f.n = newell(f.pts);
    if (dot(f.n, sub(centroid(f.pts), mid)) < 0) f.n = mul(f.n, -1);
  }
  return { faces, at, axis, e1, e2, r, long, tip, B, T, A, seed, mid, caps: [], coreWide: 0.36 + 0.08 * rnd() };
}
/** The crystal cut by a plane: what lies on the side away from `n` is gone, and the cut is a broken face (jagged when `rough`). */
export function cut(c, n, through, rough = 1) {
  n = unit(n);
  const d = dot(n, through);
  const faces = [], edge = [];
  for (const f of c.faces) {
    const { keep, crossed } = clipPoly(f.pts, n, d);
    edge.push(...crossed);
    if (keep) faces.push({ ...f, pts: keep });
  }
  const caps = c.caps.map((cap) => ({ ...cap, pts: cap.pts.filter((p) => dot(n, p) <= d + 1e-6) })).filter((cap) => cap.pts.length >= 3);
  // the cut's outline: the crossings, once each, in order about their middle
  const pts = [];
  for (const p of edge) if (!pts.some((q) => len(sub(p, q)) < 1e-5)) pts.push(p);
  if (pts.length >= 3) {
    const m = centroid(pts);
    const eu = unit(sub(pts[0], m)), ev = cross(n, eu);
    pts.sort((p, q) => Math.atan2(dot(sub(p, m), ev), dot(sub(p, m), eu)) - Math.atan2(dot(sub(q, m), ev), dot(sub(q, m), eu)));
    caps.push({ pts, n, m, eu, ev, R: Math.max(...pts.map((p) => len(sub(p, m)))), rough, seed: c.seed * 7 + caps.length });
  }
  return { ...c, faces, caps };
}
/** The meshes of a crystal: lit sides about a full-bright core, full-bright ends and broken faces. */
export function crystalMeshes(c, M) {
  const { B, T, A, axis, at, long } = c;
  const v = c.seed % 6;
  for (const f of c.faces) {
    if (f.kind === "foot") continue;
    const k = f.k, j = (k + 1) % 6;
    if (f.kind === "tip") {
      // barycentric in the facet as it was whole: its foot along the bottom of the picture, its point at the top
      const [P0, P1, P2] = [T[k], T[j], A];
      const n = cross(sub(P1, P0), sub(P2, P0)), nn = dot(n, n);
      const uv = (p) => {
        const w = sub(p, P0);
        const b1 = dot(cross(w, sub(P2, P0)), n) / nn, b2 = dot(cross(sub(P1, P0), w), n) / nn;
        return uvIn(TIPS[shadeOf(f.n)], GW, GH, b1 + 0.5 * b2, 1 - b2);
      };
      polygon(M.glow, f.pts, f.n, uv);
      continue;
    }
    // a side: u across it at its own height, h along the crystal
    const across = (p) => {
      const h = Math.max(0, Math.min(1, dot(sub(p, at), axis) / long));
      const L = lerp(B[k], T[k], h), R = lerp(B[j], T[j], h), w = sub(R, L);
      return [dot(sub(p, L), w) / dot(w, w), h];
    };
    if (c.r < 2) { // a small one: no core
      polygon(M.body, f.pts, f.n, (p) => { const [u, h] = across(p); return uvIn(SIDES[(k + v) % 6], BW, BH, u, 1 - h); });
      continue;
    }
    const a = c.coreWide;
    const line = (t) => {
      const q0 = lerp(B[k], B[j], t), q1 = lerp(T[k], T[j], t);
      let m = unit(cross(sub(q1, q0), f.n));
      if (dot(m, B[k]) - dot(m, q0) > 0) m = mul(m, -1); // dot(m, p) <= d on the side of u < t
      return { m, d: dot(m, q0) };
    };
    const l1 = line(a), l2 = line(1 - a);
    const left = clipPoly(f.pts, l1.m, l1.d).keep;
    const right = clipPoly(f.pts, mul(l2.m, -1), -l2.d).keep;
    const middle = clipPoly(f.pts, mul(l1.m, -1), -l1.d).keep;
    const core = middle && clipPoly(middle, l2.m, l2.d).keep;
    const group = GROUP++;
    const lit = (p) => { const [u, h] = across(p); return uvIn(SIDES[(k + v) % 6], BW, BH, u, 1 - h); };
    if (left) polygon(M.body, left, f.n, lit, group);
    if (right) polygon(M.body, right, f.n, lit, group);
    if (core) polygon(M.glow, core, f.n, (p) => { const [u, h] = across(p); return uvIn(CORES[(k + v) % 6], GW, GH, (u - a) / (1 - 2 * a), 1 - h); }, group);
  }
  for (const cap of c.caps) brokenFace(cap, M);
}
const LIGHT = unit([0.45, -0.55, 0.7]);
const shadeOf = (n) => Math.max(0, Math.min(5, Math.round(2.6 + 3 * dot(n, LIGHT))));
/** A broken face: a shallow cone of facets, the middle sunk or raised, so that it shines as a fresh break does. */
function brokenFace(cap, M) {
  const { pts, n, m, eu, ev, R, rough } = cap;
  const rnd = seeded(cap.seed);
  // each facet at the brightness the light would give it (they are full bright)
  const uvOf = (zone) => (p) => uvIn(zone, GW, GH, 0.5 + dot(sub(p, m), eu) / (2.2 * R), 0.5 + dot(sub(p, m), ev) / (2.2 * R));
  const facet = (a, b, c) => {
    let f = cross(sub(b, a), sub(c, a));
    if (dot(f, n) < 0) f = mul(f, -1);
    const level = Math.max(0, Math.min(2, Math.round(1 + 2.2 * dot(unit(f), LIGHT) - 0.6)));
    tri(M.glow, a, b, c, n, uvOf(FRACS[level]), GROUP++);
  };
  if (!rough) return polygon(M.glow, pts, n, uvOf(FRACS[1]));
  const centre = add(m, mul(n, (rnd() - 0.6) * R * 0.5 * rough));
  const inner = pts.map((p) => add(lerp(m, p, 0.45 + 0.2 * rnd()), mul(n, (rnd() - 0.45) * R * 0.35 * rough)));
  for (let i = 0; i < pts.length; i++) {
    const j = (i + 1) % pts.length;
    facet(centre, inner[i], inner[j]);
    facet(inner[i], pts[i], pts[j]);
    facet(inner[i], pts[j], inner[j]);
  }
}

// ---- cracks: lines drawn over a crystal's sides, a little off them, dark with a pale line in the middle (glowing in the last stage)
/** A crack's path over the sides: [[s, h]], s going round (one a face), h along the axis in units. */
function crackPath(c, seed, { s0, h0, steps, down = 1 }) {
  const rnd = seeded(seed);
  const path = [[s0, h0]];
  let [s, h] = [s0, h0];
  const way = rnd() < 0.5 ? -1 : 1;
  let angle = 0.35 + 0.5 * rnd(); // from along the crystal, towards going round it
  for (let i = 0; i < steps * 2; i++) {
    angle = Math.max(0.05, Math.min(1.35, angle + (rnd() - 0.5) * 0.7));
    const step = 0.8 + 0.7 * rnd();
    s += (way * Math.sin(angle) * step) / c.r;
    h += down * Math.cos(angle) * step;
    path.push([s, h]);
  }
  return path;
}
/** The point at [s, h] on the crystal's sides, and the face it is on. */
function onSides(c, s, h) {
  const k = ((Math.floor(s) % 6) + 6) % 6, j = (k + 1) % 6, t = s - Math.floor(s);
  const f = Math.max(0, Math.min(1, h / c.long));
  const p = lerp(lerp(c.B[k], c.T[k], f), lerp(c.B[j], c.T[j], f), t);
  return { p, k, n: c.faces.find((x) => x.kind === "side" && x.k === k)?.n ?? newell([c.B[k], c.B[j], c.T[j]]) };
}
/** A crack along `path`: a dark line and a pale (or glowing) one in it, each a strip laid on the faces it crosses, pointed at both ends. */
function crack(c, M, path, { hot, width }) {
  const top = c.cutBelow ?? c.long;
  // the path with a point where it goes over an edge of the prism
  const pts = [path[0]];
  for (let i = 0; i + 1 < path.length; i++) {
    const [[s0, h0], [s1, h1]] = [path[i], path[i + 1]];
    const marks = [];
    for (let e = Math.ceil(Math.min(s0, s1)); e <= Math.floor(Math.max(s0, s1)); e++) if (e !== s0 && e !== s1) marks.push((e - s0) / (s1 - s0));
    marks.sort((a, b) => a - b);
    for (const m of marks) pts.push([s0 + (s1 - s0) * m, h0 + (h1 - h0) * m, true]);
    pts.push(path[i + 1]);
  }
  const total = pts.length;
  // runs of points on one face, within the crystal's whole height
  const runs = [];
  let run = [];
  pts.forEach(([s, h, edge], i) => {
    const ok = h < top - 0.8 && h > 2.8;
    if (!ok) { if (run.length > 1) runs.push(run); run = []; return; }
    const face = ((Math.floor(edge ? s + (i > 0 && pts[i - 1][0] > s ? 0.5 : -0.5) : s) % 6) + 6) % 6;
    run.push({ s, h, i, face });
    if (edge && i + 1 < total) {
      // the edge ends this run and begins the next, on the face the path goes on to
      if (run.length > 1) runs.push(run);
      const next = pts[i + 1][0] > s ? s + 0.5 : s - 0.5;
      run = [{ s, h, i, face: ((Math.floor(next) % 6) + 6) % 6 }];
    }
  });
  if (run.length > 1) runs.push(run);
  const layers = [{ list: M.glow, zone: hot ? CRACKHOT : CRACKLIT, W: GW, H: GH, wide: width, off: 0.08 }];
  for (const r of runs) {
    const k = r[0].face, j = (k + 1) % 6;
    const n = c.faces.find((x) => x.kind === "side" && x.k === k)?.n ?? newell([c.B[k], c.B[j], c.T[j]]);
    const at = r.map(({ s, h }) => {
      const t = Math.max(0, Math.min(1, s - k - 6 * Math.floor((s - k) / 6)));
      const f = Math.max(0, Math.min(1, h / c.long));
      return lerp(lerp(c.B[k], c.T[k], f), lerp(c.B[j], c.T[j], f), t);
    });
    for (const L of layers) {
      const group = GROUP++;
      const edges = at.map((p, m) => {
        const dir = unit(sub(at[Math.min(at.length - 1, m + 1)], at[Math.max(0, m - 1)]));
        const ends = Math.min(r[m].i, total - 1 - r[m].i); // pointed at both ends
        const w = (L.wide / 2) * Math.min(1, 0.15 + ends * 0.3);
        const side = mul(unit(cross(n, dir)), w);
        const lifted = add(p, mul(n, L.off));
        return [sub(lifted, side), add(lifted, side)];
      });
      const left = new Set(edges.map((e) => e[0]));
      const uv = (p) => uvIn(L.zone, L.W, L.H, left.has(p) ? 0 : 1, 0.5);
      for (let m = 0; m + 1 < edges.length; m++) polygon(L.list, [edges[m][0], edges[m + 1][0], edges[m + 1][1], edges[m][1]], n, uv, group);
    }
  }
}

// ---- the rock
const ROCK = [[0, 20.5], [2.5, 21], [5.5, 18.6], [8.5, 14.6], [11, 9.6], [12.6, 4.6], [13.4, 0]]; // [height, radius] of the mound
/** How high the mound is at a distance from the middle (its outline without the noise). */
function rockTop(r) {
  for (let i = 0; i + 1 < ROCK.length; i++) {
    const [[z0, r0], [z1, r1]] = [ROCK[i], ROCK[i + 1]];
    if (r <= r0 && r >= r1) return z0 + ((z1 - z0) * (r0 - r)) / (r0 - r1);
  }
  return r > ROCK[0][1] ? 0 : ROCK.at(-1)[0];
}
function rockUV(p, n) {
  if (n[2] > 0.55) return uvIn(RTOP, RW, RH, (p[0] + 23) / 46, (p[1] + 23) / 46);
  const s = Math.abs(n[0]) > Math.abs(n[1]) ? p[1] : p[0];
  return uvIn(RSIDE, RW, RH, (s + 23) / 46, 1 - p[2] / 16);
}
/** A lump of rock: rings of [height, radius] about (x, y), each point pushed in or out by noise. */
function lump(M, x, y, rings, sides, seed, rough) {
  const pts = rings.map(([z, r], i) =>
    Array.from({ length: sides }, (_, k) => {
      const a = (k / sides) * 2 * Math.PI + (i % 2) * (Math.PI / sides) + 0.3 * (fbm(k, i, seed) - 0.5);
      const g = r * (1 + rough * (fbm(Math.cos(a) * 2 + 5, Math.sin(a) * 2 + i * 0.7, seed + 1) - 0.5));
      return [x + g * Math.cos(a), y + g * Math.sin(a), i === 0 ? 0 : z + rough * 3 * (fbm(k * 0.7, i, seed + 2) - 0.5)];
    }),
  );
  const top = [x, y, rings.at(-1)[0] + 0.4];
  const mid = [x, y, rings.at(-1)[0] * 0.4];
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
function rockBase(M) {
  lump(M, 0, 0, ROCK.slice(0, -1), 12, 300, 0.26);
  // boulders about its foot
  for (const [x, y, r, h, seed] of [[14.5, 10.5, 5.5, 5.5, 310], [-15, 9, 4.6, 4.4, 320], [-11, -15.5, 5, 5, 330], [16, -10.5, 4, 3.6, 340], [3, 17.5, 3.6, 3.2, 350]])
    lump(M, x, y, [[0, r], [h * 0.55, r * 0.92], [h, r * 0.5]], 6, seed, 0.35);
}

// ---- the cluster
/** A crystal rising from the rock at (x, y), `deg` from upright towards `toward`, its foot `sunk` under the rock's face. */
function grow(x, y, deg, toward, r, long, tip, seed, sunk = 3) {
  const dir = tilted(deg, toward);
  const at = add([x, y, rockTop(Math.hypot(x, y))], mul(dir, -sunk));
  return crystal({ at, dir, r, long: long + sunk, tip, seed });
}
const CLUSTER = [
  // x, y, tilt, toward, radius, prism, point, seed
  [1.5, 0.5, 5, 20, 5.2, 31, 12.5, 11], // 0 the tall one
  [-4.2, 4.2, 21, 140, 4.1, 22, 9.5, 12], // 1
  [4.5, -4.8, 25, -50, 3.7, 19, 8.5, 13], // 2
  [-5.5, -4.2, 33, -145, 3.2, 14, 7, 14], // 3
  [6.5, 4.8, 37, 40, 2.9, 12, 6.2, 15], // 4
  [-0.8, -8.2, 46, -95, 2.4, 8.5, 5.2, 16], // 5
  [-9, 1.6, 50, 172, 2.3, 7.5, 4.8, 17], // 6
  [9.5, -1.4, 52, -8, 2.1, 6.5, 4.4, 18], // 7
  [1.5, 9, 44, 95, 2.4, 8, 5, 19], // 8
  // small ones on the boulders and the slope
  [12.5, -7.5, 40, -35, 1.6, 4, 3.2, 20],
  [-11.5, -11.2, 36, -120, 1.7, 4.2, 3.4, 21],
  [13.5, 9.5, 28, 30, 1.5, 3.6, 3, 22],
  [-13.2, 7.6, 34, 160, 1.4, 3.2, 2.8, 23],
  // more between them, so that it is a cluster
  [-2.5, -2.5, 14, -125, 3.6, 23, 8.5, 24],
  [3.2, 3.6, 16, 65, 3.2, 19, 7.5, 25],
  [-7, 6.5, 42, 128, 2.5, 9.5, 5, 26],
  [6.8, -8.5, 44, -62, 2.3, 8, 4.4, 27],
  [-3.5, 9.8, 48, 100, 1.9, 5.5, 3.6, 28],
];
const crystals = () => CLUSTER.map(([x, y, deg, toward, r, long, tip, seed]) => grow(x, y, deg, toward, r, long, tip, seed));

// the cracks of each stage: the same cracks grow, and more come
const CRACKS = [
  // crystal, seed, start round, start height (over the rock), which way along it (-1 down), the stage it first shows at, and its steps at each stage from then
  { c: 0, seed: 501, s0: 0.3, h0: 30, down: -1, from: 1, steps: [5, 7, 9] },
  { c: 0, seed: 502, s0: 3.5, h0: 10, down: 1, from: 1, steps: [5, 7, 9] },
  { c: 0, seed: 513, s0: 1.8, h0: 18, down: 1, from: 1, steps: [4, 6, 8] },
  { c: 1, seed: 503, s0: 1.4, h0: 19, down: -1, from: 1, steps: [4, 6, 7] },
  { c: 2, seed: 514, s0: 2.6, h0: 6, down: 1, from: 1, steps: [3, 5, 6] },
  { c: 0, seed: 504, s0: 2.2, h0: 24, down: -1, from: 2, steps: [5, 7] },
  { c: 2, seed: 505, s0: 4.6, h0: 17, down: -1, from: 2, steps: [5, 6] },
  { c: 3, seed: 506, s0: 0.5, h0: 12, down: -1, from: 2, steps: [4, 5] },
  { c: 1, seed: 507, s0: 4.2, h0: 7, down: 1, from: 2, steps: [4, 5] },
  { c: 13, seed: 515, s0: 1.2, h0: 18, down: -1, from: 2, steps: [4, 6] },
  { c: 0, seed: 508, s0: 5.1, h0: 4, down: 1, from: 3, steps: [8] },
  { c: 4, seed: 509, s0: 2.5, h0: 11, down: -1, from: 3, steps: [5] },
  { c: 3, seed: 510, s0: 3.3, h0: 4, down: 1, from: 3, steps: [5] },
  { c: 2, seed: 511, s0: 1.6, h0: 6, down: 1, from: 3, steps: [5] },
  { c: 0, seed: 512, s0: 4.0, h0: 31, down: -1, from: 3, steps: [6] },
  { c: 14, seed: 516, s0: 3.6, h0: 14, down: -1, from: 3, steps: [5] },
];
/** A plane that takes off a crystal's end on one side: a chip. `side` is the angle about the axis it is taken from. */
function chip(c, along, side, slant = 0.8, offset = 0.35) {
  const out = add(mul(c.e1, Math.cos(side)), mul(c.e2, Math.sin(side)));
  const n = unit(add(mul(c.axis, 1 - slant), mul(out, slant)));
  const cutOff = cut(c, n, add(add(c.at, mul(c.axis, along)), mul(out, c.r * offset)), 0.6);
  cutOff.cutBelow = Math.min(c.cutBelow ?? c.long, along - c.r * 0.9);
  return cutOff;
}
/** A plane across a crystal, leaning: what is above is broken off. */
function snap(c, along, lean, toward, rough = 1) {
  const n = unit(add(c.axis, add(mul(c.e1, lean * Math.cos(toward)), mul(c.e2, lean * Math.sin(toward)))));
  const out = cut(c, n, add(c.at, mul(c.axis, along)), rough);
  out.cutBelow = Math.min(c.cutBelow ?? c.long, along - lean * c.r);
  return out;
}

function stage(n) {
  const M = { body: [], glow: [], rock: [] };
  rockBase(M);
  let all = crystals();
  if (n === 4) {
    // the stump: each crystal broken a little over the rock
    all = all.map((c, i) => snap(c, 3 + (i < 9 ? 2.2 + 3.6 * seeded(c.seed)() : 0.8), 0.35, i * 1.7, 1.2));
  } else {
    if (n >= 2) {
      all[2] = chip(all[2], all[2].long + all[2].tip * 0.3, 0.6);
      all[0] = chip(all[0], all[0].long, 2.4, 0.8, 0.75);
    }
    if (n >= 3) {
      all[1] = snap(all[1], all[1].long * 0.62, 0.45, 1.2);
      all[5] = snap(all[5], 4.6, 0.5, 2.8);
      all[0] = chip(all[0], all[0].long + all[0].tip * 0.3, 4.6, 0.55, 0.3);
    }
  }
  all.forEach((c) => crystalMeshes(c, M));
  if (n >= 1 && n <= 3)
    for (const k of CRACKS) {
      if (n < k.from) continue;
      const c = all[k.c];
      const steps = k.steps[n - k.from];
      const path = crackPath(c, k.seed, { s0: k.s0, h0: k.h0 + 3, steps, down: k.down });
      const look = { hot: n === 3, width: [0, 1, 1.1, 1.25][n] };
      crack(c, M, path, look);
      // a branch off it
      if (steps >= 4) crack(c, M, crackPath(c, k.seed + 100, { s0: path[2][0], h0: path[2][1], steps: steps >> 1, down: -k.down * 0.6 }), look);
    }
  return M;
}

// ---- the loose pieces: four shards lying together
function shards() {
  const M = { body: [], glow: [], rock: [] };
  // two long ones side by side, pointing opposite ways, a shorter one beyond, a chip: each lying on one of its faces
  const list = [
    // where its broken foot is, the compass it points to, how much its point is raised, radius, prism, point, seed, broken at (along the prism)
    { foot: [-5.2, -2.4], toward: 8, up: 0.04, r: 2.1, long: 6.2, tip: 3.6, seed: 41, cutAt: 1.4 },
    { foot: [5.2, 3.3], toward: 193, up: 0.06, r: 1.7, long: 5.2, tip: 3, seed: 42, cutAt: 1.2 },
    { foot: [-2.6, 3.6], toward: 112, up: 0.1, r: 1.4, long: 4.2, tip: 2.6, seed: 43, cutAt: 1 },
    { foot: [5.6, -2.6], toward: 305, up: 0.02, r: 1, long: 2.4, tip: 1.8, seed: 44, cutAt: 0.6 },
  ];
  for (const s of list) {
    const a = (s.toward * Math.PI) / 180;
    const dir = unit([Math.cos(a), Math.sin(a), s.up]);
    const at = sub([...s.foot, 0], mul(dir, s.cutAt));
    // broken across near its foot: the part with the point is kept
    let c = crystal({ ...s, at, dir, taper: 0.95, turn: Math.PI / 3 });
    c = cut(c, mul(snapNormal(c, 0.4, s.seed), -1), add(c.at, mul(c.axis, s.cutAt)), 1.1);
    // lay it on the floor: its lowest point at 0
    const low = Math.min(...c.faces.flatMap((f) => f.pts.map((p) => p[2])), ...c.caps.flatMap((k) => k.pts.map((p) => p[2])));
    const lift = (p) => [p[0], p[1], p[2] - low];
    c = { ...c, at: lift(c.at), B: c.B.map(lift), T: c.T.map(lift), A: lift(c.A), faces: c.faces.map((f) => ({ ...f, pts: f.pts.map(lift) })), caps: c.caps.map((k) => ({ ...k, pts: k.pts.map(lift), m: lift(k.m) })) };
    crystalMeshes(c, M);
  }
  // the middle of the pile over the origin
  const corners = [...M.body, ...M.glow].flat();
  const mid = [0, 1].map((i) => (Math.min(...corners.map((q) => q.p[i])) + Math.max(...corners.map((q) => q.p[i]))) / 2);
  for (const q of corners) { q.p[0] -= mid[0]; q.p[1] -= mid[1]; }
  return M;
}
const snapNormal = (c, lean, toward) => unit(add(c.axis, add(mul(c.e1, lean * Math.cos(toward)), mul(c.e2, lean * Math.sin(toward)))));

// ---- the files
export const PICTURES = KINDS.map((K, i) => ({
  body: indexed(bodyPicture(K), i ? `crystal_body${i}.bmp` : "crystal_body.bmp"),
  glow: { ...indexed(glowPicture(K), i ? `crystal_glow${i}.bmp` : "crystal_glow.bmp"), flags: 4 },
}));
const ROCKTEX = indexed(rockPicture(), "crystal_rock.bmp");
const meshesOf = (M) => [
  ...(M.rock.length ? [{ tris: M.rock, texture: ROCKTEX }] : []),
  ...(M.body.length ? [{ tris: M.body, texture: PICTURES[0].body }] : []),
  ...(M.glow.length ? [{ tris: M.glow, texture: PICTURES[0].glow }] : []),
];
export const skins = () => PICTURES.slice(1).map((P) => ({ "crystal_body.bmp": P.body, "crystal_glow.bmp": { ...P.glow } }));

function finish(name, models, bodypart) {
  const mdl = withFamilies(
    buildMdl({
      name: `${name}.mdl`,
      bones: [{ name: "crystal", parent: -1 }],
      bodyparts: [{ name: bodypart, models }],
      sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }],
      smooth: 40,
    }),
    skins(),
  );
  const report = check(mdl, "goldsrc", { name, kind: "props" });
  for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(`${name}: ${line}`);
  if (report.errors.length) process.exit(1);
  writeFileSync(join(OUT, `${name}.mdl`), mdl);
  console.log(`${join(OUT, `${name}.mdl`)} (${mdl.length} bytes)`);
  return mdl;
}
function bounds(models) {
  const lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9];
  for (const m of models) for (const mesh of m.meshes) for (const t of mesh.tris) for (const { p } of t) for (let i = 0; i < 3; i++) { lo[i] = Math.min(lo[i], p[i]); hi[i] = Math.max(hi[i], p[i]); }
  return [lo, hi].map((v) => v.map((x) => Math.round(x * 100) / 100));
}

if (MAIN) {
  const STAGES = ["whole", "cracked", "chipped", "broken", "stump"];
  const stageModels = STAGES.map((name, n) => ({ name, meshes: meshesOf(stage(n)) }));
  stageModels.forEach((m, n) => console.log(`stage ${n} ${m.name}: ${m.meshes.reduce((s, x) => s + x.tris.length, 0)} triangles, bounds ${JSON.stringify(bounds([m]))}`));
  const big = finish("crystal", stageModels, "stage");
  const pieceModels = [{ name: "shards", meshes: meshesOf(shards()) }];
  console.log(`w_crystal: ${pieceModels[0].meshes.reduce((s, x) => s + x.tris.length, 0)} triangles, bounds ${JSON.stringify(bounds(pieceModels))}`);
  const small = finish("w_crystal", pieceModels, "body");

  // ---- the pictures to look at
  if (LOOK !== "none") {
    mkdirSync(LOOK, { recursive: true });
    const save = (file, img) => writeFileSync(join(LOOK, file), png(img.width, img.height, img.rgba));
    const names = KINDS.map((K, i) => `${i} ${K.name}`);
    const frame = framing(big, [{ body: 0 }]);
    save("crystal_skins.png", tile(KINDS.map((_, skin) => render(big, { skin, body: 0, yaw: 30, pitch: 14, width: 380, height: 440, within: frame, zoom: 1.3 })), 3, names));
    for (const skin of [1, 5, 4]) save(`crystal_stages_${KINDS[skin].name.toLowerCase()}.png`, tile(STAGES.map((_, body) => render(big, { skin, body, yaw: 30, pitch: 14, width: 300, height: 380, within: frame, zoom: 1.3 })), 5, STAGES.map((s, i) => `${i} ${s}`)));
    save("crystal_sides.png", tile([0, 90, 180, 270].map((yaw) => render(big, { skin: 2, body: 3, yaw, pitch: 8, width: 300, height: 380, within: frame, zoom: 1.3 })), 4, ["front", "left", "back", "right"]));
    const pf = framing(small, [{ body: 0 }]);
    save("w_crystal_skins.png", tile(KINDS.map((_, skin) => render(small, { skin, yaw: 35, pitch: 35, width: 300, height: 240, within: pf, zoom: 1.2 })), 3, names));
  }
}
