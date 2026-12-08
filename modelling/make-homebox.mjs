// The storage container that stands in every owned property, made with SMAK: models/h9/homebox.mdl. An armoured locker 52 units wide,
// 28 deep and 30 high: a shell with a curved lid, three ribs round it, a latch with a lamp in it and a handle on each side. Its front looks
// along +x; its origin is the middle of its underside (export-map\homespots.mjs places it so).
//
//   node modelling/make-homebox.mjs [output folder, default H9XASH/ts/models/h9]     (needs the smak folder beside modelling)
//
// Sequences: 0 shut, 1 opens, 2 open, 3 shuts. It also writes out/homebox_sheet.png and out/homebox_open.png to look at.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, workshop } from "../smak/src/index.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const OUT = process.argv[2] ?? join(HERE, "..", "H9XASH", "ts", "models", "h9");
mkdirSync(OUT, { recursive: true });
mkdirSync(join(HERE, "out"), { recursive: true });
const { fbm, bell, step, mix, times, rivet } = workshop;

const W = 512;
const H = 256;
const SHELL = { x: 0, y: 0, w: 256, h: 112 }; // the front and the back, along the width
const LID = { x: 0, y: 112, w: 256, h: 144 }; // over the lid from its front edge to its back
const SIDE = { x: 256, y: 0, w: 128, h: 128 };
const RIB = { x: 384, y: 0, w: 32, h: 256 };
const PART = { x: 416, y: 0, w: 96, h: 96 }; // latch, handles, feet
const INSIDE = { x: 256, y: 128, w: 128, h: 128 };
const canvas = workshop.sheet(W, H);
const PAINT = [0.27, 0.29, 0.335];
const BARE = [0.5, 0.5, 0.52];
const DARK = [0.07, 0.07, 0.085];

/** Painted metal: a little uneven, scuffed to the bare metal where `wear` is high. */
function metal(u, v, seed, wear, base = PAINT) {
  const large = fbm(u / 26, v / 26, seed);
  const fine = fbm(u / 2.2, v / 5, seed + 3);
  const c = times(base, 0.82 + 0.3 * large + 0.1 * (fine - 0.5));
  const worn = step(0.56, 0.74, fbm(u / 7, v / 7, seed + 9) * 0.6 + wear * 0.62);
  return mix(c, times(BARE, 0.8 + 0.4 * fine), worn);
}
/** A groove pressed into a face round a rectangle: dark in it, light on its lower lip. */
function panel(c, u, v, x0, y0, x1, y1) {
  const dx = Math.max(x0 - u, u - x1);
  const dy = Math.max(y0 - v, v - y1);
  const d = Math.max(dx, dy);
  if (Math.abs(d) < 5) {
    c = times(c, 1 - 0.6 * bell(d, 1.3));
    const lip = dy >= dx ? (v > (y0 + y1) / 2 ? 1 : -0.5) : 0.25;
    c = times(c, 1 + 0.4 * lip * bell(d - 2.6, 1.1));
  }
  return d < 0 ? times(c, 0.93) : c;
}
const bolts = (c, u, v, at, r = 2.6) => {
  for (const [x, y] of at) {
    const mark = rivet(u, v, x, y, r);
    if (mark?.light) c = times(BARE, 0.85 * mark.light);
    else if (mark?.shadow) c = times(c, 1 - mark.shadow);
  }
  return c;
};
canvas.zone(SHELL, (u, v) => {
  const edge = Math.min(v, SHELL.h - 1 - v);
  let c = metal(u, v, 11, 0.55 * bell(edge, 5) + 0.1);
  for (const x of [26, 140]) c = panel(c, u, v, x, 26, x + 90, 92);
  c = bolts(c, u, v, [33, 109, 147, 223].flatMap((x) => [[x, 33], [x, 85]]));
  // the light falls from above, dirt gathers at the foot
  return times(c, 1.1 - 0.42 * (v / SHELL.h) ** 1.6 - 0.3 * bell(v, 4));
}, 0);
canvas.zone(LID, (u, v) => {
  const t = v / LID.h;
  let c = metal(u, v, 23, 0.5 * bell(Math.min(v, LID.h - 1 - v), 5) + 0.22 * bell(t - 0.3, 0.07) + 0.12);
  for (const x of [26, 140]) c = panel(c, u, v, x, 44, x + 90, 112);
  // long dents across the panels
  for (const y of [62, 78, 94]) for (const x of [38, 152]) if (u > x && u < x + 66) c = times(c, 1 - 0.4 * bell(v - y, 1.6) + 0.3 * bell(v - y - 3, 1.2));
  return times(c, 0.95 + 0.25 * bell(t - 0.42, 0.28));
}, 0);
canvas.zone(SIDE, (u, v) => {
  const edge = Math.min(u, v, 127 - u, 127 - v);
  let c = metal(u, v, 37, 0.5 * bell(edge, 4) + 0.1);
  c = panel(c, u, v, 24, 58, 104, 108);
  return times(c, 1.08 - 0.4 * (v / 128) ** 1.5);
}, 0);
canvas.zone(RIB, (u, v) => {
  const edge = Math.min(u, 31 - u);
  let c = metal(u, v, 51, 0.75 * bell(edge, 2.4) + 0.12, [0.15, 0.155, 0.18]);
  c = bolts(c, u, v, [18, 58, 98, 138, 178, 218, 246].map((y) => [16, y]), 3);
  return times(c, 0.95 + 0.2 * bell(u - 16, 9));
}, 0);
canvas.zone(PART, (u, v) => times(metal(u, v, 67, 0.6 * bell(Math.min(u, v, 95 - u, 95 - v), 5) + 0.15, [0.15, 0.155, 0.175]), 1.1 - 0.3 * (v / 96)), 0);
canvas.zone(INSIDE, (u, v) => times(mix(DARK, [0.16, 0.12, 0.2], fbm(u / 12, v / 12, 5) * 0.5), 1.1 - 0.5 * bell(Math.min(u, v, 127 - u, 127 - v), 16)), 0);

// the lamp: full bright, the purple of the HAVOC 9 menus, hottest along its middle
const glow = workshop.sheet(32, 32);
glow.zone({ x: 0, y: 0, w: 32, h: 32 }, (u, v) => mix([0.42, 0.12, 0.72], [0.88, 0.66, 1], bell(v - 15.5, 6)), 0);

const mesh = workshop.shape(W, H);
const lamp = workshop.shape(32, 32);
const BODY = 0;
const TOP = 1; // the lid: its own bone
const uvIn = (zone, s, t) => [zone.x + 1 + Math.min(1, Math.max(0, s)) * (zone.w - 2), zone.y + 1 + Math.min(1, Math.max(0, t)) * (zone.h - 2)];

/** The outline, which is convex, moved inwards (or out, under 0). */
function inset(outline, by) {
  const n = outline.length;
  return outline.map((p, i) => {
    const a = outline[(i + n - 1) % n];
    const b = outline[(i + 1) % n];
    const normal = (f, t) => {
      const l = Math.hypot(t[0] - f[0], t[1] - f[1]) || 1;
      return [-(t[1] - f[1]) / l, (t[0] - f[0]) / l];
    };
    const m = normal(a, p);
    const k = normal(p, b);
    const d = 1 + m[0] * k[0] + m[1] * k[1];
    return [p[0] + ((m[0] + k[0]) / d) * by, p[1] + ((m[1] + k[1]) / d) * by];
  });
}
/**
 * An outline of (x, z) points, anticlockwise seen from -y, drawn out from y0 to y1 with its end edges cut off by `bevel`.
 * `wear(i)` gives the zone of the face after point i and its range across the zone; `cap` the zone of the two ends, `hole` how wide a rim of them is drawn.
 */
function extrude(outline, y0, y1, bevel, part, wear, cap, hole = 0) {
  const inner = inset(outline, bevel);
  const n = outline.length;
  const mid = outline.reduce((s, p) => [s[0] + p[0] / n, s[1] + p[1] / n], [0, 0]);
  const rings = [[inner, y0], [outline, y0 + bevel], [outline, y1 - bevel], [inner, y1]];
  const low = outline.map((p) => p[0]);
  const high = outline.map((p) => p[1]);
  const [x0, x1, z0, z1] = [Math.min(...low), Math.max(...low), Math.min(...high), Math.max(...high)];
  for (let r = 0; r < 3; r++)
    for (let i = 0; i < n; i++) {
      const j = (i + 1) % n;
      const w = wear(i);
      if (!w) continue;
      const [zone, t0, t1] = w;
      const V = (ring, k, t) => mesh.V([ring[0][k][0], ring[1], ring[0][k][1]], uvIn(zone, (ring[1] - y0) / (y1 - y0), t), part);
      mesh.quad(V(rings[r], i, t0), V(rings[r + 1], i, t0), V(rings[r + 1], j, t1), V(rings[r], j, t1), [mid[0], (y0 + y1) / 2, mid[1]]);
    }
  if (!cap) return;
  for (const [ring, y] of [rings[0], rings[3]]) {
    if (hole) {
      // a rib is a band round the shell: nothing of it stands inside
      const rimmed = inset(outline, hole);
      for (let i = 0; i < n; i++) {
        if (!wear(i)) continue;
        const j = (i + 1) % n;
        const V = (o, k, t) => mesh.V([o[k][0], y, o[k][1]], uvIn(cap, t, (z1 - o[k][1]) / (z1 - z0)), part);
        mesh.quad(V(ring, i, 0.1), V(ring, j, 0.1), V(rimmed, j, 0.3), V(rimmed, i, 0.3), [mid[0], (y0 + y1) / 2, mid[1]]);
      }
      continue;
    }
    const V = (k) => mesh.V([ring[k][0], y, ring[k][1]], uvIn(cap, (ring[k][0] - x0) / (x1 - x0), (z1 - ring[k][1]) / (z1 - z0)), part);
    for (let i = 1; i < n - 1; i++) mesh.tri(V(0), V(i), V(i + 1), [mid[0], (y0 + y1) / 2, mid[1]]);
  }
}

// seen from -y, +x to the right and +z up: anticlockwise
const FRONT = 12.6;
const BACK = -13;
const SEAM = 19;
const HALF = 25;
const shell = [[BACK, 1.6], [FRONT - 1.6, 1.6], [FRONT, 3.2], [FRONT, SEAM], [BACK, SEAM]];
const curve = [];
for (let k = 0; k <= 7; k++) {
  const a = (k / 7) * Math.PI * 0.5;
  curve.push([FRONT - 9 + 9 * Math.cos(a), SEAM + 3.4 + 6.6 * Math.sin(a)]);
}
for (let k = 1; k <= 4; k++) {
  const a = Math.PI * 0.5 + (k / 4) * Math.PI * 0.5;
  curve.push([BACK + 5 + 5 * Math.cos(a), SEAM + 4.6 + 5.4 * Math.sin(a)]);
}
const lid = [[BACK, SEAM + 0.5], [FRONT, SEAM + 0.5], ...curve.slice(0, -1), [BACK, SEAM + 4.6]];
const lengths = (o) => o.map((p, i) => Math.hypot(o[(i + 1) % o.length][0] - p[0], o[(i + 1) % o.length][1] - p[1]));
const lidLen = lengths(lid);
const lidAll = lidLen.slice(1).reduce((a, b) => a + b, 0);
const lidAt = (i) => lidLen.slice(1, i).reduce((a, b) => a + b, 0) / lidAll;

// the shell: its underside, chamfer, front, open top, back
extrude(shell, -HALF, HALF, 0.7, BODY, (i) => [[INSIDE, 0, 1], [SHELL, 1, 0.92], [SHELL, 0.92, 0], null, [SHELL, 0, 1]][i], SIDE);
extrude(lid, -HALF, HALF, 0.7, TOP, (i) => (i ? [LID, lidAt(i), lidAt(i + 1)] : null), SIDE);
// what is seen with the lid up: the hollow of the shell, the lid's lining
const hollow = [[BACK + 1.6, SEAM], [FRONT - 1.6, SEAM], [FRONT - 1.6, 6], [BACK + 1.6, 6]];
const IN = HALF - 1.6;
const quadOf = (points, zone, part, away) =>
  mesh.quad(...points.map((p, i) => mesh.V(p, uvIn(zone, [0, 1, 1, 0][i], [0, 0, 1, 1][i]), part)), away);
const [hb, hf, hd] = [hollow[0][0], hollow[1][0], 6];
quadOf([[hb, -IN, hd], [hb, IN, hd], [hf, IN, hd], [hf, -IN, hd]], INSIDE, BODY, [0, 0, -100]);
quadOf([[hb, -IN, SEAM], [hb, IN, SEAM], [hb, IN, hd], [hb, -IN, hd]], INSIDE, BODY, [-100, 0, 12]);
quadOf([[hf, -IN, SEAM], [hf, IN, SEAM], [hf, IN, hd], [hf, -IN, hd]], INSIDE, BODY, [100, 0, 12]);
quadOf([[hb, -IN, SEAM], [hf, -IN, SEAM], [hf, -IN, hd], [hb, -IN, hd]], INSIDE, BODY, [0, -100, 12]);
quadOf([[hb, IN, SEAM], [hf, IN, SEAM], [hf, IN, hd], [hb, IN, hd]], INSIDE, BODY, [0, 100, 12]);
const rim = (a, b, c, d) => quadOf([a, b, c, d], PART, BODY, [0, 0, 0]);
rim([BACK, -HALF, SEAM], [BACK, HALF, SEAM], [hb, IN, SEAM], [hb, -IN, SEAM]);
rim([FRONT, -HALF, SEAM], [FRONT, HALF, SEAM], [hf, IN, SEAM], [hf, -IN, SEAM]);
rim([BACK, -HALF, SEAM], [FRONT, -HALF, SEAM], [hf, -IN, SEAM], [hb, -IN, SEAM]);
rim([BACK, HALF, SEAM], [FRONT, HALF, SEAM], [hf, IN, SEAM], [hb, IN, SEAM]);
quadOf([[BACK, -HALF, SEAM + 0.5], [BACK, HALF, SEAM + 0.5], [FRONT, HALF, SEAM + 0.5], [FRONT, -HALF, SEAM + 0.5]], INSIDE, TOP, [0, 0, 60]);

// the three ribs, round shell and lid alike
const ribShell = [[BACK - 0.6, 0], [FRONT - 1.6, 0], [FRONT + 0.8, 2.6], [FRONT + 0.8, SEAM], [BACK - 0.6, SEAM]];
const ribLid = inset(lid, -0.8).map(([x, z]) => [Math.max(x, BACK - 0.6), Math.max(z, SEAM + 0.5)]);
for (const y of [-21, 0, 21]) {
  const w = 2.6;
  extrude(ribShell, y - w, y + w, 0.5, BODY, (i) => [[RIB, 0.9, 1], [RIB, 0.48, 0.52], [RIB, 0.05, 0.48], null, [RIB, 0.05, 0.48]][i], RIB, 2);
  extrude(ribLid, y - w, y + w, 0.5, TOP, (i) => (i ? [RIB, lidAt(i), lidAt(i + 1)] : null), RIB, 2);
}
// the latch: a plate of the lid that reaches over the seam, the lamp in it
const box = (x0, x1, z0, z1, bevel) => [[x0, z0], [x1 - bevel, z0], [x1, z0 + bevel], [x1, z1 - bevel], [x1 - bevel, z1], [x0, z1]];
const part = () => [PART, 0, 1];
extrude(box(FRONT, 14, SEAM - 4.4, SEAM + 4.2, 0.5), -5.4, 5.4, 0.5, TOP, part, PART);
const shine = (x, y0, y1, z0, z1, p) => lamp.quad(...[[x, y0, z1], [x, y1, z1], [x, y1, z0], [x, y0, z0]].map((q, i) => lamp.V(q, [[1, 31, 31, 1][i], [1, 1, 31, 31][i]], p)), [x - 10, 0, (z0 + z1) / 2]);
shine(14.06, -3.6, 3.6, SEAM - 2.1, SEAM - 0.5, TOP);
// a thin line of light under the lid, between the ribs
for (const [a, b] of [[-18, -6], [6, 18]]) shine(FRONT + 0.06, a, b, SEAM - 1.9, SEAM - 1.1, BODY);
// handles and feet
for (const side of [-1, 1]) {
  const y = side * HALF;
  const out = side * (HALF + 1);
  const bar = [[-5.6, 11], [5.6, 11], [5.6, 13.2], [-5.6, 13.2]];
  extrude(bar, Math.min(y, out), Math.max(y, out), 0.35, BODY, part, PART);
}

const PIVOT = [BACK + 0.5, 0, SEAM + 0.5];
const bones = [{ name: "box", parent: -1 }, { name: "lid", parent: 0, pos: PIVOT }];
const texture = indexed(canvas.image(), "homebox.bmp");
const light = { ...indexed(glow.image(), "homebox_lamp.bmp"), flags: 4 };
const on = (tris) => tris.map((t) => t.map((p) => ({ ...p, bone: p.part ?? p.bone ?? 0 })));
// the lid turns about the width: its front edge goes up
const swing = (k) => [[0, 0, 0, 0, 0, 0], [...PIVOT, 0, -k * 1.2, 0]];
const ease = (t) => t * t * (3 - 2 * t);
const opens = Array.from({ length: 13 }, (_, i) => swing(ease(i / 12)));
const mdl = buildMdl({
  name: "homebox.mdl",
  bones,
  bodyparts: [{ name: "body", models: [{ name: "homebox", meshes: [{ tris: on(mesh.tris), texture }, { tris: on(lamp.tris), texture: light }] }] }],
  sequences: [
    { name: "shut", fps: 10, loops: true, frames: [swing(0)] },
    { name: "opens", fps: 20, loops: false, frames: opens },
    { name: "open", fps: 10, loops: true, frames: [swing(1)] },
    { name: "shuts", fps: 20, loops: false, frames: [...opens].reverse() },
  ],
  smooth: 34,
});
const report = check(mdl, "goldsrc");
for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(line);
if (report.errors.length) process.exit(1);
writeFileSync(join(OUT, "homebox.mdl"), mdl);
const shots = [];
for (const [seq, yaw, pitch] of [[0, 35, 20], [0, 0, 8], [0, -50, 30], [2, 35, 25], [2, 0, 35], [0, 180, 15]]) shots.push(render(mdl, { seq, frame: 0, yaw, pitch, width: 480, height: 360 }));
const views = tile(shots, 3, []);
writeFileSync(join(HERE, "out", "homebox_sheet.png"), png(views.width, views.height, views.rgba));
console.log(`${join(OUT, "homebox.mdl")} (${mdl.length} bytes, ${mesh.tris.length + lamp.tris.length} triangles)`);
