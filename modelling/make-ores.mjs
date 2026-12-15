// The ore nodes of HAVOC 9 (the mining plugin, beside the crystals), made with SMAK: a rough faceted boulder with two lobes at its foot and a few
// stones about it, metal showing in it as streaks and veins and as nuggets standing out of the rock along the veins; and a few loose chunks of it
// as they lie on the floor. The sibling of make-crystals.mjs.
//   ore.mdl    the node that stands in the world and is mined: about 44 x 44 across and 50 high, the origin the floor under the middle
//   w_ore.mdl  the loose chunks (an ARP item pack): four chunks about 14 across, the origin the floor under the middle
//
//   node modelling/make-ores.mjs [output folder, default H9XASH/ts/models/h9] [--look <folder, default modelling/ore-preview; "none": no pictures>]
//
// Seven skins, the same order in both (skin = kind): 0 Iron (rust-red and brown streaks in dark grey rock), 1 Copper (copper-orange veins with green
// patina), 2 Tin (pale dull-grey metallic lumps), 3 Silver (bright silver veins), 4 Titanium (blue-grey metallic sheen), 5 Iridium (dark rock with a
// violet-silver shine), 6 Coal (black, slightly glossy rock with dark seams: its "nuggets" are glossy lumps, their full-bright facets near black, so
// that it never glows). The rock is coloured by the kind too.
// ore.mdl has one bodypart, "stage", of five models as crystal.mdl has: 0 whole; 1 first cracks; 2 more cracks and two chunks chipped off; 3 badly
// cracked, its top broken off and the boulder split in two, one half leaning away; 4 the stump: a low broken base (what stands while it grows again).
// One sequence, "idle".
// The faces are hard (each its own normal). The rock, its breaks and the nuggets' sides are lit; the nuggets' upper facets are full bright (texture
// flag 4) but dim, so that the metal catches the eye in the dark without glowing as a crystal does.
import { writeFileSync, mkdirSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, framing, workshop } from "../smak/src/index.mjs";
import { withFamilies } from "./skin-families.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const MAIN = Boolean(process.argv[1]) && resolve(process.argv[1]) === fileURLToPath(import.meta.url);
const args = MAIN ? process.argv.slice(2) : [];
const looks = args.indexOf("--look");
const LOOK = looks < 0 ? join(HERE, "ore-preview") : args.splice(looks, 2)[1];
const OUT = args[0] ?? join(HERE, "..", "H9XASH", "ts", "models", "h9");
if (MAIN) mkdirSync(OUT, { recursive: true });
const { fbm, bell, mix, step, times } = workshop;

// ---- the kinds
const rgb = (r, g, b) => [r / 255, g / 255, b / 255];
// rock: its dark and light; stain: streaks through the rock ([colour, how much]); vein: the metal's lines, edge: a halo about them; wide: how thick;
// blob: lumps of metal; sheen: a metallic sheen in broad patches (two colours); fleck: sparkles; metal: the nuggets' dark and light; glint: their
// full-bright facets (dim, it is metal)
export const KINDS = [
  { name: "Iron", rock: [rgb(48, 47, 47), rgb(90, 88, 86)], stain: [[rgb(118, 44, 26), 0.7], [rgb(84, 52, 32), 0.6]], vein: rgb(132, 52, 30), wide: 0.026,
    fleck: rgb(140, 132, 126), metal: [rgb(56, 46, 42), rgb(118, 98, 88)], rust: rgb(132, 58, 30), glint: rgb(150, 104, 84) },
  { name: "Copper", rock: [rgb(64, 58, 52), rgb(108, 98, 88)], vein: rgb(206, 108, 46), edge: rgb(62, 150, 116), wide: 0.032,
    fleck: rgb(220, 140, 80), metal: [rgb(120, 56, 26), rgb(220, 130, 70)], rust: rgb(70, 156, 120), glint: rgb(214, 124, 64) },
  { name: "Tin", rock: [rgb(70, 69, 66), rgb(114, 111, 106)], vein: rgb(160, 160, 154), wide: 0.018, blob: rgb(178, 178, 172),
    fleck: rgb(190, 190, 184), metal: [rgb(116, 116, 112), rgb(196, 196, 190)], glint: rgb(176, 176, 170) },
  { name: "Silver", rock: [rgb(46, 48, 54), rgb(84, 86, 94)], vein: rgb(226, 230, 238), wide: 0.024,
    fleck: rgb(236, 240, 248), metal: [rgb(132, 136, 146), rgb(238, 242, 250)], rust: rgb(60, 58, 64), glint: rgb(220, 226, 238) },
  { name: "Titanium", rock: [rgb(50, 52, 57), rgb(88, 90, 98)], vein: rgb(150, 172, 204), wide: 0.022, sheen: [rgb(76, 90, 112), rgb(140, 160, 190)],
    fleck: rgb(186, 206, 236), metal: [rgb(80, 96, 124), rgb(176, 198, 228)], glint: rgb(150, 178, 218) },
  { name: "Iridium", rock: [rgb(26, 24, 30), rgb(54, 50, 60)], vein: rgb(196, 176, 228), edge: rgb(98, 70, 140), wide: 0.026,
    fleck: rgb(232, 220, 255), metal: [rgb(92, 78, 120), rgb(222, 208, 246)], glint: rgb(190, 162, 236) },
  { name: "Coal", rock: [rgb(16, 16, 18), rgb(42, 42, 46)], vein: rgb(6, 6, 7), wide: 0.03, sheen: [rgb(30, 31, 35), rgb(66, 68, 76)],
    fleck: rgb(96, 98, 106), metal: [rgb(12, 12, 14), rgb(62, 64, 70)], glint: rgb(64, 66, 72) },
];

// ---- the pictures
// LIT: the rock (its outside), a fresh break, the nuggets' metal, a crack across
const LW = 512, LH = 256;
const ROCK = { x: 0, y: 0, w: 256, h: 256 };
const BREAK = { x: 256, y: 0, w: 192, h: 192 };
const METAL = { x: 448, y: 0, w: 64, h: 64 };
const CRACK = { x: 448, y: 72, w: 24, h: 64 };
// GLINT (full bright): the nuggets' upper facets at three brightnesses
const GW = 64, GH = 64;
const GLINTS = [0, 1, 2].map((k) => ({ x: k * 21, y: 0, w: 20, h: 64 }));

/** The rock and its metal at (u, v) pixels; `fresh` for a break (paler, more metal), `seed` to differ. */
function rockAt(K, u, v, seed, fresh = 0) {
  const big = fbm(u / 40, v / 40, seed), fine = fbm(u / 5, v / 5, seed + 1);
  let c = mix(K.rock[0], K.rock[1], big);
  if (fresh) c = times(mix(c, K.rock[1], 0.4), 1.12);
  c = times(c, 0.7 + 0.5 * fine + (fresh ? 0.25 * (fbm(u / 14, v / 14, seed + 9) - 0.5) : 0));
  // dark crevices and pits
  const crev = Math.abs(fbm(u / 22, v / 22, seed + 2) - 0.5);
  c = times(c, 1 - (fresh ? 0.25 : 0.45) * step(0.04, 0.0, crev));
  c = times(c, 1 - 0.45 * step(0.7, 0.8, fbm(u / 4, v / 4, seed + 3)));
  // streaks of stain through it (iron's rust), along v: down the face of the rock
  for (const [k, [col, much]] of (K.stain ?? []).entries())
    c = mix(c, times(col, 0.75 + 0.5 * fine), much * step(0.58, 0.76, fbm(u / 14, v / 52, seed + 40 + k)) * (fresh ? 0.6 : 1));
  // a metallic sheen in broad patches (titanium)
  if (K.sheen) {
    const sh = step(0.56, 0.68, fbm(u / 26, v / 26, seed + 31));
    const band = 0.5 + 0.5 * Math.sin((u + v) / 11 + 5 * fbm(u / 30, v / 30, seed + 32));
    c = mix(c, times(mix(K.sheen[0], K.sheen[1], band), 0.85 + 0.3 * fine), (fresh ? 0.95 : 0.85) * sh);
  }
  // lumps of metal (tin), a dark rim about them and a light on their upper side
  if (K.blob) {
    const b = fbm(u / 9, v / 9, seed + 21) + (fresh ? 0.06 : 0);
    const hi = 0.78 + 0.5 * step(0.5, 0.75, fbm((u - 2) / 3, (v - 2) / 3, seed + 22));
    c = times(c, 1 - 0.45 * bell(b - 0.62, 0.02));
    c = mix(c, times(K.blob, hi), step(0.635, 0.665, b));
  }
  // the veins: a halo, the metal along their middle, and thinner branches
  const scale = fresh ? 0.6 : 1;
  const vf = Math.abs(fbm((u + 18 * fbm(u / 60, v / 60, seed + 17)) / (52 * scale), v / (26 * scale), seed + 11) - 0.5);
  const vf2 = Math.abs(fbm(u / (20 * scale), v / (30 * scale), seed + 12) - 0.5);
  const w = K.wide * (fresh ? 1.4 : 1);
  if (K.edge) c = mix(c, times(K.edge, 0.65 + 0.5 * fbm(u / 4, v / 4, seed + 13)), 0.75 * step(w * 2.6, w * 1.2, vf) * step(0.38, 0.6, fbm(u / 9, v / 9, seed + 14)));
  const metalHere = times(K.vein, 0.72 + 0.5 * fbm(u / 2.5, v / 2.5, seed + 15));
  c = mix(c, metalHere, step(w, w * 0.35, vf));
  c = mix(c, metalHere, 0.85 * step(w * 0.6, w * 0.2, vf2) * step(0.45, 0.6, fbm(u / 24, v / 24, seed + 16)));
  // sparkles of it
  return mix(c, K.fleck, (fresh ? 0.85 : 0.6) * step(0.84, 0.9, fbm(u / 1.6, v / 1.6, seed + 5)));
}

function litPicture(K) {
  const s = workshop.sheet(LW, LH, K.rock[0]);
  s.zone(ROCK, (u, v) => rockAt(K, u, v, 100), 2);
  s.zone(BREAK, (u, v) => rockAt(K, u, v, 300, 1), 2);
  s.zone(METAL, (u, v) => {
    let c = mix(K.metal[0], K.metal[1], step(0.25, 0.8, fbm(u / 10, v / 10, 400)));
    c = times(c, 0.8 + 0.35 * fbm(u / 2.5, v / 2.5, 401));
    if (K.rust) c = mix(c, K.rust, 0.7 * step(0.55, 0.7, fbm(u / 8, v / 8, 402)));
    return times(c, 1 - 0.4 * step(0.66, 0.74, fbm(u / 5, v / 5, 403)));
  }, 2);
  // a crack across it, from its left side to its right: the rock's colour at the sides, black in the middle
  const black = times(K.rock[0], 0.08);
  s.zone(CRACK, (u) => mix(times(K.rock[0], 0.75), black, Math.min(1, 1.5 * bell(u / (CRACK.w - 1) - 0.5, 0.3))), 2);
  return s.image();
}

function glintPicture(K) {
  const s = workshop.sheet(GW, GH, times(K.glint, 0.6));
  GLINTS.forEach((z, level) =>
    s.zone(z, (u, v) => {
      let c = times(K.glint, [0.42, 0.55, 0.68][level] * (0.85 + 0.3 * fbm(u / 4, v / 4, 500 + level)));
      c = mix(c, K.metal[0], 0.35 * step(0.6, 0.75, fbm(u / 6, v / 6, 510)));
      return mix(c, mix(K.glint, [1, 1, 1], 0.3), 0.6 * step(0.86, 0.92, fbm(u / 1.5, v / 1.5, 520 + level)));
    }, 2));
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
/** A direction tilted `deg` from straight up, towards the compass `toward` (degrees about z). */
const tilted = (deg, toward) => {
  const a = (deg * Math.PI) / 180, b = (toward * Math.PI) / 180;
  return [Math.sin(a) * Math.cos(b), Math.sin(a) * Math.sin(b), Math.cos(a)];
};

// ---- triangles into meshes. Each face its own group: hard facets.
let GROUP = 1;
const uvIn = (zone, W, H, s, t) => [(zone.x + 1 + Math.max(0, Math.min(1, s)) * (zone.w - 2)) / W, (zone.y + 1 + Math.max(0, Math.min(1, t)) * (zone.h - 2)) / H];
function tri(list, a, b, c, out, uv, group) {
  const n = cross(sub(b, a), sub(c, a));
  if (len(n) < 1e-7) return;
  const order = dot(n, out) >= 0 ? [a, b, c] : [a, c, b];
  list.push(order.map((p) => ({ p: [...p], uv: uv(p), bone: 0, group })));
}
function polygon(list, pts, out, uv, group = GROUP++) {
  for (let i = 1; i + 1 < pts.length; i++) tri(list, pts[0], pts[i], pts[i + 1], out, uv, group);
}
/** A zone of the lit picture laid flat on a face of normal `n`: `span` units across the zone, about `mid`. */
function planar(zone, W, H, n, mid, span) {
  const e1 = unit(cross(n, Math.abs(n[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1])), e2 = cross(n, e1);
  return (p) => { const d = sub(p, mid); return uvIn(zone, W, H, 0.5 + dot(d, e1) / span, 0.5 + dot(d, e2) / span); };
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

// ---- convex solids: faces { pts, n (outward), kind: "box" | "outer" | "floor" | "break" }
function cube(R, mid = [0, 0, 0]) {
  const faces = [];
  for (let axis = 0; axis < 3; axis++)
    for (const s of [-1, 1]) {
      const [a, b] = [(axis + 1) % 3, (axis + 2) % 3];
      const pts = [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([i, j]) => { const p = [0, 0, 0]; p[axis] = s * R; p[a] = i * R; p[b] = j * R; return add(p, mid); });
      const n = [0, 0, 0];
      n[axis] = s;
      faces.push({ pts, n, kind: "box" });
    }
  return faces;
}
/** The solid cut by a plane: what lies beyond (dot(n, p) > d) is gone; the cut is a face of `kind`. */
function cutSolid(faces, n, d, kind = "break", extra = {}) {
  const out = [], edge = [];
  for (const f of faces) {
    const { keep, crossed } = clipPoly(f.pts, n, d);
    edge.push(...crossed);
    if (keep) out.push({ ...f, pts: keep });
  }
  const pts = [];
  for (const p of edge) if (!pts.some((q) => len(sub(p, q)) < 1e-5)) pts.push(p);
  if (pts.length >= 3 && out.length) {
    const m = centroid(pts);
    const eu = unit(sub(pts[0], m)), ev = cross(n, eu);
    pts.sort((p, q) => Math.atan2(dot(sub(p, m), ev), dot(sub(p, m), eu)) - Math.atan2(dot(sub(q, m), ev), dot(sub(q, m), eu)));
    out.push({ pts, n, kind, ...extra });
  }
  return out;
}
/** A rough rock: the half-spaces about an ellipsoid of radii (a, a, c) about `mid`, its long axis `axis`, each face pushed in by up to `rough`, on the floor. */
function boulder(mid, a, c, count, seed, rough = 0.12, axis = [0, 0, 1]) {
  const rnd = seeded(seed);
  let faces = cube(Math.max(a, c) * 2 + 4, mid);
  const golden = Math.PI * (3 - Math.sqrt(5));
  for (let i = 0; i < count; i++) {
    const z = 1 - (2 * (i + 0.5)) / count, r = Math.sqrt(1 - z * z), t = i * golden + rnd() * 0.5;
    const n = unit([r * Math.cos(t) + (rnd() - 0.5) * 0.25, r * Math.sin(t) + (rnd() - 0.5) * 0.25, z + (rnd() - 0.5) * 0.2]);
    if (n[2] < -0.6) continue; // the floor is under it
    const k = dot(n, axis), reach = Math.sqrt(a * a * (1 - k * k) + c * c * k * k);
    faces = cutSolid(faces, n, dot(n, mid) + reach * (1 - rough * rnd()), "outer");
  }
  faces = cutSolid(faces, [0, 0, -1], 0, "floor");
  return { faces, mid };
}
/** Where a ray from `from` along `dir` leaves a convex solid, and the normal of the face there. */
function surface(faces, from, dir) {
  let best = { t: Infinity };
  for (const f of faces) {
    const k = dot(f.n, dir);
    if (k <= 1e-6) continue;
    const t = (dot(f.n, f.pts[0]) - dot(f.n, from)) / k;
    if (t > 0 && t < best.t) best = { t, n: f.n, kind: f.kind };
  }
  return { p: add(from, mul(dir, best.t)), n: best.n, kind: best.kind };
}

// ---- the boulder
const MID = [0, 0, 22]; // the middle the pictures are laid about
// a wide base, a rock leaning on it that makes the top, and two lobes at its foot
const BASE = boulder([0, 0, 9], 21, 21, 30, 7001, 0.2);
const UPPER = boulder([2, -1.5, 28.5], 14, 21.5, 24, 7004, 0.2, tilted(13, 200));
const LOBES = [boulder([10.5, -9, 4], 10.5, 12, 16, 7002, 0.22), boulder([-11, 8, 3], 9.5, 10, 14, 7003, 0.22)];
const BODIES = [BASE, UPPER, ...LOBES];
const STONES = [[18.5, 8.5, 3.6, 3.6, 7011], [-17, -10, 4.2, 4.4, 7012], [-2.5, -19.5, 3.2, 3, 7013], [-19, 5, 2.6, 2.4, 7014], [13, 15.5, 2.4, 2.2, 7015]]
  .map(([x, y, r, h, seed]) => boulder([x, y, h * 0.35], r, h * 0.75, 10, seed, 0.22));

/** A path over a solid's face from `dir`: [{ p, n }], `steps` of `size` units, turning by `wander`, drawn towards `pull` (a direction). */
function walk(body, dir, steps, size, wander, pull, seed) {
  const rnd = seeded(seed);
  let { p, n } = surface(body.faces, body.mid, unit(dir));
  let t = unit(sub(pull, mul(n, dot(pull, n))));
  t = unit(add(t, mul(cross(n, t), (rnd() - 0.5) * 1.2)));
  const path = [{ p, n }];
  for (let i = 0; i < steps; i++) {
    const turn = (rnd() - 0.5) * wander;
    t = unit(add(mul(t, Math.cos(turn)), mul(cross(n, t), Math.sin(turn))));
    t = unit(add(t, mul(sub(pull, mul(n, dot(pull, n))), 0.25)));
    const q = add(p, mul(t, size));
    const s = surface(body.faces, body.mid, unit(sub(q, body.mid)));
    if (s.kind === "floor" || s.p[2] < 0.6) break;
    t = unit(sub(s.p, p));
    t = unit(sub(t, mul(s.n, dot(t, s.n))));
    p = s.p;
    n = s.n;
    path.push({ p, n });
  }
  return path;
}

// the veins: paths of nuggets over the rock. body, from (tilt, compass), steps, the way it is drawn, seed, size
const VEINS = [
  [1, [45, 10], 7, [0.2, -0.3, -1], 801, 1.5],
  [0, [62, 60], 6, [-0.6, 0.5, 0.3], 802, 1.35],
  [0, [70, 235], 7, [0.3, -0.6, -0.4], 803, 1.4],
  [1, [20, 300], 5, [0.7, -0.5, -0.2], 804, 1.2],
  [0, [75, 150], 5, [0.4, 0.4, -0.6], 805, 1.1],
  [2, [50, -40], 4, [0.8, 0.2, -0.4], 806, 1.1],
  [3, [45, 130], 3, [-0.3, 1, -0.2], 807, 1.0],
];
const NUGGETS = VEINS.flatMap(([b, [deg, toward], steps, pull, seed, size]) => {
  const rnd = seeded(seed + 50);
  return walk(BODIES[b], tilted(deg, toward), steps, 3.1, 0.9, unit(pull), seed).map(({ p, n }, i, all) => {
    const ends = Math.min(i, all.length - 1 - i);
    return { at: p, n, b, r: size * (0.55 + 0.25 * Math.min(2, ends) + 0.35 * rnd()), seed: seed * 31 + i };
  });
});

// the cracks: body, from (tilt, compass), the way they run, seed, the stage they first show at, and their steps at each stage from then
const CRACKS = [
  { b: 1, from: [40, 45], pull: [0.1, 0.1, -1], seed: 901, at: 1, steps: [12, 20, 26] },
  { b: 0, from: [55, 10], pull: [0.2, -0.3, -1], seed: 902, at: 1, steps: [8, 13, 17] },
  { b: 1, from: [60, 190], pull: [0, 0.3, -1], seed: 903, at: 1, steps: [10, 16, 22] },
  { b: 0, from: [60, 280], pull: [-0.3, 0, -1], seed: 904, at: 1, steps: [7, 12, 16] },
  { b: 1, from: [70, -20], pull: [0.5, -0.4, -1], seed: 905, at: 2, steps: [12, 18] },
  { b: 0, from: [55, 80], pull: [0.1, 0.6, -0.7], seed: 906, at: 2, steps: [11, 16] },
  { b: 2, from: [40, -30], pull: [0.5, -0.2, -1], seed: 907, at: 2, steps: [7, 10] },
  { b: 1, from: [30, 120], pull: [-0.4, 0.4, -1], seed: 908, at: 2, steps: [12, 18] },
  { b: 0, from: [50, 120], pull: [0.6, -0.3, -0.6], seed: 909, at: 3, steps: [14] },
  { b: 3, from: [40, 140], pull: [-0.3, 0.6, -1], seed: 910, at: 3, steps: [8] },
  { b: 1, from: [50, 330], pull: [0, 0.5, -1], seed: 911, at: 3, steps: [14] },
  { b: 0, from: [65, 220], pull: [0.3, 0.2, -1], seed: 912, at: 3, steps: [12] },
].map((k) => {
  const path = walk(BODIES[k.b], tilted(...k.from), Math.max(...k.steps), 1.5, 0.85, unit(k.pull), k.seed);
  // a branch off it, from its fourth point, the other way about
  const at = path[Math.min(4, path.length - 1)].p, body = BODIES[k.b];
  const branch = walk(body, sub(at, body.mid), Math.max(...k.steps) >> 1, 1.4, 0.9, unit([-k.pull[1] - 0.3, k.pull[0] + 0.3, k.pull[2]]), k.seed + 100);
  return { ...k, path, branch };
});

/** A plane that takes a chunk off the boulder where `dir` (from its middle) meets it: `depth` units deep, leaning by `lean` towards the face's normal. */
function chunk(body, dir, depth, lean = 0.5) {
  const s = surface(body.faces, body.mid, unit(dir));
  const n = unit(add(mul(unit(dir), 1 - lean), mul(s.n, lean)));
  return { n, d: dot(n, s.p) - depth, b: BODIES.indexOf(body) };
}
const CHIPS = [chunk(UPPER, tilted(62, 70), 3.2, 0.6), chunk(BASE, tilted(72, -15), 3, 0.6), chunk(UPPER, tilted(10, -40), 7.5, 0.3)];
// the split: a plane nearly upright through the middle, across the view from compass 30; the half beyond it leans away
const SPLIT = (() => { const a = (118 * Math.PI) / 180, n = unit([Math.cos(a), Math.sin(a), 0.1]); return { n, d: dot(n, [1.5, 0, 0]) }; })();
// the stump: the boulder broken across low down, unevenly
const STUMP = [[tilted(22, 30), 15.5], [tilted(26, 150), 11], [tilted(20, 260), 13], [tilted(14, 340), 17.5]].map(([n, z]) => ({ n, d: dot(n, [0, 0, z]) }));

/** A broken face: a shallow cone of facets, its middle sunk or raised, so that it reads as a fresh break. */
function breakFace(M, f, rough, seed, span = 50, mid = MID) {
  const { pts, n } = f;
  const rnd = seeded(seed);
  const m = centroid(pts);
  const R = Math.max(...pts.map((p) => len(sub(p, m))));
  const uv = planar(BREAK, LW, LH, n, mid, span);
  if (!rough || pts.length < 3) return polygon(M.rock, pts, n, uv);
  const deep = Math.min(R * 0.3, 3) * rough;
  // rings of points within the outline, each pushed in or out: the large breaks have two
  const rings = [pts];
  for (const f of R > 9 ? [0.7, 0.38] : [0.48]) rings.push(pts.map((p) => add(lerp(m, p, f * (0.85 + 0.3 * rnd())), mul(n, (rnd() - 0.5) * deep))));
  const centre = add(m, mul(n, (rnd() - 0.6) * deep));
  for (let k = 0; k + 1 < rings.length; k++)
    for (let i = 0; i < pts.length; i++) {
      const j = (i + 1) % pts.length, [o, q] = [rings[k], rings[k + 1]];
      tri(M.rock, q[i], o[i], o[j], n, uv, GROUP++);
      tri(M.rock, q[i], o[j], q[j], n, uv, GROUP++);
    }
  const last = rings.at(-1);
  for (let i = 0; i < pts.length; i++) tri(M.rock, centre, last[i], last[(i + 1) % pts.length], n, uv, GROUP++);
}
function solidMeshes(M, faces, rough, seed, span = 60, mid = MID) {
  faces.forEach((f, i) => {
    if (f.kind === "outer") polygon(M.rock, f.pts, f.n, planar(ROCK, LW, LH, f.n, mid, span));
    else if (f.kind === "break") breakFace(M, f, f.rough ?? rough, seed + i, span * 0.85, mid);
  });
}
const LIGHT = unit([0.45, -0.55, 0.7]);
/** A nugget of metal standing out of the rock at `at`: a small rough solid, half sunk; its upper facets full bright. */
function nugget(M, { at, n, r, seed }, scale = 1) {
  const rnd = seeded(seed);
  const e1 = unit(cross(n, Math.abs(n[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1])), e2 = cross(n, e1);
  const world = (q) => add(at, add(add(mul(e1, q[0]), mul(e2, q[1])), mul(n, q[2])));
  const dirOf = (q) => unit(add(add(mul(e1, q[0]), mul(e2, q[1])), mul(n, q[2])));
  let faces = cube(r * 3);
  const count = 9;
  for (let i = 0; i < count; i++) {
    const z = 1 - (2 * (i + 0.5)) / count, w = Math.sqrt(1 - z * z), t = i * 2.4 + rnd();
    const q = unit([w * Math.cos(t), w * Math.sin(t), z]);
    const reach = Math.sqrt(r * r * (q[0] ** 2 + q[1] ** 2) + (r * 0.42) ** 2 * q[2] ** 2) * (0.9 + 0.1 * rnd());
    faces = cutSolid(faces, q, reach, "outer");
  }
  const sink = -0.22 * r;
  for (const f of faces) {
    if (f.kind !== "outer" || f.n[2] < -0.25) continue; // what is in the rock is not seen
    const pts = f.pts.map((q) => world([q[0] * scale, q[1] * scale, (q[2] + sink) * scale]));
    const out = dirOf(f.n);
    if (f.n[2] > 0.5) {
      const level = Math.max(0, Math.min(2, Math.round(1 + 1.6 * dot(out, LIGHT))));
      polygon(M.glint, pts, out, planar(GLINTS[level], GW, GH, out, at, 3 * r * scale));
    } else polygon(M.rock, pts, out, planar(METAL, LW, LH, out, at, 4 * r * scale));
  }
}
/** A crack along `path` ([{ p, n }]), a dark strip a little off the rock, pointed at both ends. `move` places it. */
function crack(M, given, width, move = (p) => p) {
  const path = given.filter((q, i) => i === 0 || len(sub(q.p, given[i - 1].p)) > 0.05);
  if (path.length < 3) return;
  const group = GROUP++;
  let across = null;
  const edges = path.map(({ p, n }, i) => {
    const dir = sub(path[Math.min(path.length - 1, i + 1)].p, path[Math.max(0, i - 1)].p);
    const c = cross(n, dir);
    if (len(c) > 1e-6) across = unit(c);
    const ends = Math.min(i, path.length - 1 - i);
    const w = (width / 2) * Math.min(1, 0.15 + ends * 0.22) * (0.8 + 0.4 * Math.abs(Math.sin(i * 1.7)));
    const side = mul(across ?? unit(cross(n, [0, 0, 1])), w);
    const lifted = add(p, mul(n, 0.14));
    return [sub(lifted, side), add(lifted, side), n];
  });
  const uvL = () => uvIn(CRACK, LW, LH, 0, 0.5), uvR = () => uvIn(CRACK, LW, LH, 1, 0.5);
  for (let m = 0; m + 1 < edges.length; m++) {
    const [a, b, n] = edges[m], [c, d] = edges[m + 1];
    const left = new Set([a, c]);
    const uv = (p) => (left.has(p) ? uvL() : uvR());
    for (const [x, y, z] of [[a, c, d], [a, d, b]]) {
      const N = cross(sub(y, x), sub(z, x));
      if (len(N) < 1e-7) continue;
      const order = dot(N, n) >= 0 ? [x, y, z] : [x, z, y];
      M.rock.push(order.map((p) => ({ p: move(p), uv: uv(p), bone: 0, group })));
    }
  }
}

function stage(s) {
  const M = { rock: [], glint: [] };
  for (const [i, st] of STONES.entries()) solidMeshes(M, st.faces, 0, 60 + i);
  // what is gone: chips off it, or all above the stump's break
  const gone = s === 2 ? CHIPS.slice(0, 2) : s === 3 ? CHIPS : s === 4 ? STUMP : [];
  // a chip is off one body (b), the stump's break goes through them all
  const kept = (p, margin, body) => gone.every(({ n, d, b }) => (b !== undefined && b !== body) || dot(n, p) <= d - margin);
  let bodies = BODIES.map((b) => b.faces);
  for (const { n, d, b } of gone) bodies = bodies.map((f, i) => (b !== undefined && b !== i ? f : cutSolid(f, n, d, "break", { rough: s === 4 ? 1.3 : 1 })));
  bodies = bodies.filter((f) => f.length);
  // the split: the half beyond the plane leans away, its foot on the floor (a shear: at five degrees it is a turn to the eye)
  let move = () => (p) => p;
  if (s === 3) {
    const { n, d } = SPLIT;
    const away = unit([n[0], n[1], 0]);
    const lean = (p) => add(p, mul(away, 0.5 + 0.085 * p[2]));
    move = (p) => (dot(n, p) > d ? lean : (q) => q);
    const near = bodies.map((f) => cutSolid(f, n, d, "break", { rough: 0.7 })).filter((f) => f.length);
    const far = bodies.map((f) => cutSolid(f, mul(n, -1), -d, "break", { rough: 0.7 })).filter((f) => f.length);
    near.forEach((f, i) => solidMeshes(M, f, 1, 100 + i * 10));
    const B = { rock: [], glint: [] };
    far.forEach((f, i) => solidMeshes(B, f, 1, 200 + i * 10));
    for (const list of ["rock", "glint"]) for (const t of B[list]) M[list].push(t.map((q) => ({ ...q, p: lean(q.p) })));
  } else bodies.forEach((f, i) => solidMeshes(M, f, 1, 100 + i * 10));
  // the nuggets that are left, moved with their half
  for (const g of NUGGETS) {
    if (!kept(g.at, g.r * 0.6, g.b)) continue;
    if (s === 3 && Math.abs(dot(SPLIT.n, g.at) - SPLIT.d) < g.r * 1.2) continue;
    const N = { rock: [], glint: [] };
    nugget(N, g);
    const at = move(g.at);
    for (const list of ["rock", "glint"]) for (const t of N[list]) M[list].push(t.map((q) => ({ ...q, p: at(q.p) })));
  }
  // the cracks: the same cracks grow, and more come; a crack stops where the rock is gone, and goes with its half
  if (s >= 1 && s <= 3)
    for (const k of CRACKS) {
      if (s < k.at) continue;
      const steps = k.steps[s - k.at];
      for (const path of [k.path.slice(0, steps + 1), ...(s >= 2 && steps > 10 ? [k.branch.slice(0, (steps - 6) >> 1)] : [])]) {
      let run = [], side = null;
      const flush = () => { crack(M, run, [0, 1.3, 1.6, 2][s], move(run[0]?.p ?? [0, 0, 0])); run = []; };
      for (const q of path) {
        const here = s === 3 ? dot(SPLIT.n, q.p) > SPLIT.d : false;
        const ok = kept(q.p, 0.5, k.b) && !(s === 3 && Math.abs(dot(SPLIT.n, q.p) - SPLIT.d) < 0.6);
        if (!ok || (side !== null && here !== side)) flush();
        side = here;
        if (ok) run.push(q);
      }
      flush();
      }
    }
  return M;
}

// ---- the loose chunks: four lying together
function chunks() {
  const M = { rock: [], glint: [] };
  const list = [
    // where it lies, its radius across and up, turned (degrees), seed, the break on it (tilt, compass), a nugget or two
    { at: [-3.2, -1.6], r: 4, h: 2.9, turn: 20, seed: 61, cut: [50, 210], nuggets: 2 },
    { at: [3.6, 1.8], r: 3.4, h: 2.6, turn: 75, seed: 62, cut: [55, 40], nuggets: 2 },
    { at: [-1.4, 4.4], r: 2.6, h: 2.1, turn: 140, seed: 63, cut: [40, 120], nuggets: 1 },
    { at: [4.2, -3.8], r: 2.1, h: 1.6, turn: 200, seed: 64, cut: [60, 300], nuggets: 1 },
  ];
  for (const c of list) {
    const mid = [c.at[0], c.at[1], c.h * 0.55];
    const rock = boulder(mid, c.r, c.h, 13, c.seed, 0.25);
    const cutN = tilted(...c.cut);
    const s = surface(rock.faces, mid, cutN);
    const faces = cutSolid(rock.faces, cutN, dot(cutN, s.p) - c.r * 0.35, "break");
    solidMeshes(M, faces, 0.6, c.seed * 10, 16, [c.at[0], c.at[1], 2]);
    const rnd = seeded(c.seed + 7);
    for (let i = 0; i < c.nuggets; i++) {
      const dir = tilted(25 + 40 * rnd(), c.turn + 160 * i + 60 * rnd());
      const at = surface(faces, mid, dir);
      if (at.kind === "floor") continue;
      nugget(M, { at: at.p, n: at.n, r: 0.55 + 0.35 * rnd(), seed: c.seed * 13 + i });
    }
  }
  // the middle of the pile over the origin
  const corners = [...M.rock, ...M.glint].flat();
  const mid = [0, 1].map((i) => (Math.min(...corners.map((q) => q.p[i])) + Math.max(...corners.map((q) => q.p[i]))) / 2);
  for (const q of corners) { q.p[0] -= mid[0]; q.p[1] -= mid[1]; }
  return M;
}

// ---- the files
/** A picture at half its size (the loose chunks are small: their pictures need not be as fine). */
function half({ width, height, rgb }) {
  const w = width >> 1, h = height >> 1, out = new Uint8Array(w * h * 3);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++)
      for (let k = 0; k < 3; k++) {
        const at = (dx, dy) => rgb[((2 * y + dy) * width + 2 * x + dx) * 3 + k];
        out[(y * w + x) * 3 + k] = Math.round((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1)) / 4);
      }
  return { width: w, height: h, rgb: out };
}
const picturesOf = (prefix, shrink) => KINDS.map((K, i) => ({
  rock: indexed(shrink(litPicture(K)), `${prefix}_rock${i || ""}.bmp`),
  glint: { ...indexed(glintPicture(K), `${prefix}_glint${i || ""}.bmp`), flags: 4 },
}));
const meshesOf = (M, P) => [
  ...(M.rock.length ? [{ tris: M.rock, texture: P[0].rock }] : []),
  ...(M.glint.length ? [{ tris: M.glint, texture: P[0].glint }] : []),
];
const skins = (P, prefix) => P.slice(1).map((Q) => ({ [`${prefix}_rock.bmp`]: Q.rock, [`${prefix}_glint.bmp`]: { ...Q.glint } }));

function finish(name, models, bodypart, families) {
  const mdl = withFamilies(
    buildMdl({
      name: `${name}.mdl`,
      bones: [{ name: "ore", parent: -1 }],
      bodyparts: [{ name: bodypart, models }],
      sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }],
      smooth: 40,
    }),
    families,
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
  const STAGES = ["whole", "cracked", "chipped", "split", "stump"];
  const BIG = picturesOf("ore", (x) => x), SMALL = picturesOf("w_ore", half);
  const stageModels = STAGES.map((name, n) => ({ name, meshes: meshesOf(stage(n), BIG) }));
  stageModels.forEach((m, n) => console.log(`stage ${n} ${m.name}: ${m.meshes.reduce((s, x) => s + x.tris.length, 0)} triangles, bounds ${JSON.stringify(bounds([m]))}`));
  const big = finish("ore", stageModels, "stage", skins(BIG, "ore"));
  const pieceModels = [{ name: "chunks", meshes: meshesOf(chunks(), SMALL) }];
  console.log(`w_ore: ${pieceModels[0].meshes.reduce((s, x) => s + x.tris.length, 0)} triangles, bounds ${JSON.stringify(bounds(pieceModels))}`);
  const small = finish("w_ore", pieceModels, "body", skins(SMALL, "w_ore"));

  // ---- the pictures to look at
  if (LOOK !== "none") {
    mkdirSync(LOOK, { recursive: true });
    const save = (file, img) => writeFileSync(join(LOOK, file), png(img.width, img.height, img.rgba));
    const names = KINDS.map((K, i) => `${i} ${K.name}`);
    const frame = framing(big, [{ body: 0 }]);
    save("ore_skins.png", tile(KINDS.map((_, skin) => render(big, { skin, body: 0, yaw: 30, pitch: 14, width: 380, height: 400, within: frame, zoom: 1.3 })), 4, names));
    for (const skin of [0, 1, 5, 6]) save(`ore_stages_${KINDS[skin].name.toLowerCase()}.png`, tile(STAGES.map((_, body) => render(big, { skin, body, yaw: 30, pitch: 14, width: 300, height: 340, within: frame, zoom: 1.3 })), 5, STAGES.map((s, i) => `${i} ${s}`)));
    save("ore_sides.png", tile([0, 90, 180, 270].map((yaw) => render(big, { skin: 3, body: 3, yaw, pitch: 8, width: 300, height: 340, within: frame, zoom: 1.3 })), 4, ["front", "left", "back", "right"]));
    const pf = framing(small, [{ body: 0 }]);
    save("w_ore_skins.png", tile(KINDS.map((_, skin) => render(small, { skin, yaw: 35, pitch: 35, width: 300, height: 240, within: pf, zoom: 1.2 })), 4, names));
  }
}
