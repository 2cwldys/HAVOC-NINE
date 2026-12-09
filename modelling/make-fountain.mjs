// The drinking fountain of the cities, made with SMAK: models/h9/fountain.mdl (ARP_H9Fountains; export-map\fountainspots.mjs finds its places). It hangs
// on a wall: a worn steel plate 28 units wide, a round basin that stands 17 units off the wall at the height of the hips, a spout, a push plate, the pipe under it and
// a lit sign with a drop over it. Its front looks along +x and its back is flat. Its origin is on the
// floor 24 units before its back: the game lights a model by the floor under its origin, and at the foot of a wall that is often black.
//
//   node modelling/make-fountain.mjs [output folder, default H9XASH/ts/models/h9] [--look <folder>]     (needs the smak folder beside modelling)
//
// Sequence 0 stands still, sequence 1 runs: the water comes out of the spout for a second and a half. --look writes fountain_look.png there.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, textMask, workshop } from "../smak/src/index.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const args = process.argv.slice(2);
const looks = args.indexOf("--look");
const LOOK = looks < 0 ? "" : args.splice(looks, 2)[1];
if (looks >= 0 && !LOOK) throw new Error("--look needs a folder");
const OUT = args[0] ?? join(HERE, "..", "H9XASH", "ts", "models", "h9");
mkdirSync(OUT, { recursive: true });
const { fbm, bell, mix, step, times, noise, rivet } = workshop;

const [W, H] = [256, 256];
const PLATE = { x: 0, y: 0, w: 120, h: 192 }; // the plate on the wall, 4 pixels a unit across and 4 up
const BOWL = { x: 124, y: 0, w: 132, h: 64 }; // round the basin, its rim at the top
const HOLLOW = { x: 124, y: 68, w: 96, h: 96 }; // the basin from above
const PIPE = { x: 224, y: 68, w: 32, h: 96 };
const EDGE = { x: 124, y: 168, w: 132, h: 24 };
const DARK = { x: 0, y: 196, w: 64, h: 60 };
const CHROME = { x: 68, y: 196, w: 64, h: 60 };
const STEEL = [0.56, 0.58, 0.6];
const PAINT = [0.2, 0.22, 0.25];
const RUST = [0.4, 0.23, 0.13];
const canvas = workshop.sheet(W, H, PAINT);

/** Brushed steel: fine lines along u, dirt in patches. */
const brushed = (u, v, seed, light = 1) => {
  const k = 0.9 + 0.16 * (noise(u / 14, v * 1.7, seed) - 0.5) + 0.22 * (fbm(u / 22, v / 22, seed + 4) - 0.5);
  return times(mix(STEEL, [0.34, 0.31, 0.27], 0.5 * step(0.52, 0.75, fbm(u / 11, v / 11, seed + 8))), k * light);
};
canvas.zone(PLATE, (u, v) => {
  const edge = Math.min(u, PLATE.w - 1 - u, v, PLATE.h - 1 - v);
  // painted steel with the paint gone at the edges and behind the basin, where hands and water are
  let c = times(PAINT, 0.86 + 0.3 * fbm(u / 24, v / 24, 5));
  const worn = fbm(u / 8, v / 8, 17) * 0.7 + 0.4 * bell(edge, 4) + 0.22 * bell(v - 92, 18) * bell(u - 60, 34);
  c = mix(c, brushed(u, v, 3, 0.8), step(0.62, 0.76, worn));
  // the groove of the panel and its four bolts
  c = times(c, 1 - 0.5 * bell(edge - 9, 1.1) + 0.28 * bell(edge - 11.4, 1));
  for (const [x, y] of [[16, 16], [104, 16], [16, 176], [104, 176]]) {
    const mark = rivet(u, v, x, y, 3.4);
    if (mark?.light) c = times(STEEL, 0.9 * mark.light);
    else if (mark?.shadow) c = times(c, 1 - mark.shadow);
  }
  // water has run down under the basin
  if (v > 104) {
    const run = step(0.5, 0.72, noise(u / 5, v / 90, 41)) * bell(u - 60, 34) * step(104, 124, v);
    c = mix(c, times(RUST, 0.7 + 0.5 * fbm(u / 4, v / 9, 9)), 0.6 * run);
  }
  // the basin's shade
  return times(c, 1 - 0.45 * step(98, 106, v) * (1 - step(106, 150, v)) * bell(u - 60, 46));
}, 0);
canvas.zone(BOWL, (u, v) => {
  const t = v / BOWL.h;
  let c = brushed(u, v, 23, 1.08 - 0.5 * t);
  c = times(c, 1 + 0.25 * bell(t - 0.06, 0.05) - 0.4 * bell(t - 0.17, 0.02));
  return mix(c, times(RUST, 0.8), 0.45 * step(0.55, 0.75, noise(u / 4, v / 40, 61)) * t);
}, 0);
canvas.zone(HOLLOW, (u, v) => {
  const d = Math.hypot(u - 47.5, v - 47.5);
  let c = brushed(Math.atan2(v - 47.5, u - 47.5) * 20, d, 31, 0.66 + 0.4 * step(8, 44, d));
  // the drain, with its holes, and a dark ring of lime round it
  c = mix(c, times(RUST, 0.7), 0.4 * bell(d - 11, 3));
  if (d < 8) c = times(STEEL, 0.6);
  for (let k = 0; k < 6; k++) if (Math.hypot(u - 47.5 - 4.8 * Math.cos(k * 1.0472), v - 47.5 - 4.8 * Math.sin(k * 1.0472)) < 1.5) c = [0.04, 0.04, 0.05];
  return c;
}, 0);
canvas.zone(PIPE, (u, v) => times(brushed(v, u, 47, 0.72), 0.75 + 0.45 * bell(u - 10, 8) - (v % 32 < 5 ? 0.14 : 0)), 0);
canvas.zone(EDGE, (u, v) => times(PAINT, 0.7 + 0.5 * bell(v, 5) + 0.2 * fbm(u / 9, v / 9, 3)), 0);
canvas.zone(DARK, (u, v) => times([0.1, 0.105, 0.12], 0.8 + 0.4 * fbm(u / 8, v / 8, 2)), 0);
canvas.zone(CHROME, (u, v) => times([0.74, 0.77, 0.8], 0.6 + 0.5 * bell(v - 18, 12) + 0.06 * noise(u / 3, v, 5)), 0);

// what is lit: the sign with a drop and the word, and the light in the push plate
const [GW, GH] = [128, 64];
const SIGN = { x: 0, y: 0, w: 100, h: 44 };
const LIGHT = { x: 104, y: 0, w: 24, h: 24 };
const JET = { x: 104, y: 28, w: 24, h: 36 };
const glow = workshop.sheet(GW, GH, [0, 0, 0]);
const word = textMask("WATER", 3);
glow.zone(SIGN, (u, v) => {
  const edge = Math.min(u, v, SIGN.w - 1 - u, SIGN.h - 1 - v);
  let c = mix([0.02, 0.1, 0.17], [0.03, 0.2, 0.31], bell(v - 22, 20));
  // a drop: a circle with a point over it
  const [x, y] = [u - 18, v - 25];
  const half = y > -2 ? Math.sqrt(Math.max(0, 81 - y * y)) : Math.max(0, (y + 16) * 0.62);
  if (Math.abs(x) < half && y > -16) c = mix([0.24, 0.78, 1], [0.85, 0.98, 1], bell(Math.hypot(x + 3, y - 1), 4));
  if (word.at(u - 34, v - 15)) c = [0.72, 0.95, 1];
  if (edge >= 2 && edge < 4) c = [0.2, 0.66, 0.9];
  return c;
}, 0);
glow.zone(LIGHT, (u, v) => mix([0.1, 0.45, 0.7], [0.7, 0.95, 1], bell(Math.hypot(u - 11.5, v - 11.5), 6)), 0);
glow.zone(JET, (u, v) => mix([0.36, 0.62, 0.76], [0.86, 0.95, 1], bell(u % 8 - 3, 1.6) * (0.6 + 0.4 * noise(u, v / 5, 3))), 0);

const mesh = workshop.shape(W, H);
const lit = workshop.shape(GW, GH);
const STILL = 0;
const WATER = 1; // the jet: its own bone, inside the plate while nobody drinks
/** A face that looks along `out`: its corners [x, y, z] and their pixels. */
const face = (on, corners, pixels, out, part = STILL) => {
  for (let i = 1; i + 1 < corners.length; i++) {
    const three = [0, i, i + 1];
    const mid = [0, 1, 2].map((k) => three.reduce((s, c) => s + corners[c][k] / 3, 0));
    on.tri(...three.map((c) => on.V(corners[c], pixels[c], part)), mid.map((v, k) => v - out[k]));
  }
};
const inZone = (z, s, t) => [z.x + 1 + s * (z.w - 2), z.y + 1 + t * (z.h - 2)];

/** A plate on the wall: an outline of (y, z), its back open at x0 and its front at x1 with the edge cut by `cut`. `front(y, z)` is a place's pixel. */
function plate(outline, x0, x1, cut, front, on = mesh, edge = EDGE) {
  const n = outline.length;
  const mid = [0, 1].map((k) => outline.reduce((s, p) => s + p[k] / n, 0));
  const size = [0, 1].map((k) => Math.max(...outline.map((p) => Math.abs(p[k] - mid[k]))));
  const inner = outline.map((p) => p.map((v, k) => mid[k] + (v - mid[k]) * (1 - cut / size[k])));
  for (let i = 0; i < n; i++) {
    const j = (i + 1) % n;
    const out = [0, (outline[i][0] + outline[j][0]) / 2 - mid[0], (outline[i][1] + outline[j][1]) / 2 - mid[1]];
    const rim = [[i / n, 1], [(i + 1) / n, 1], [(i + 1) / n, 0.4], [i / n, 0.4]].map(([s, t]) => inZone(edge, s, t));
    const bevel = [[i / n, 0.4], [(i + 1) / n, 0.4], [(i + 1) / n, 0], [i / n, 0]].map(([s, t]) => inZone(edge, s, t));
    face(on, [[x0, ...outline[i]], [x0, ...outline[j]], [x1 - cut, ...outline[j]], [x1 - cut, ...outline[i]]], rim, out);
    face(on, [[x1 - cut, ...outline[i]], [x1 - cut, ...outline[j]], [x1, ...inner[j]], [x1, ...inner[i]]], bevel, [1, ...out.slice(1)]);
  }
  face(on, inner.map((p) => [x1, ...p]), inner.map((p) => front(...p)), [1, 0, 0]);
}
const cutRect = (y0, z0, y1, z1, c) => [[y0 + c, z0], [y1 - c, z0], [y1, z0 + c], [y1, z1 - c], [y1 - c, z1], [y0 + c, z1], [y0, z1 - c], [y0, z0 + c]];

const FOOT = 13;
const TOP = 61;
// seen from before it +y is to the right
const onPlate = (y, z) => [PLATE.x + PLATE.w / 2 + y * 4, PLATE.y + (TOP - z) * 4];
plate(cutRect(-14, FOOT, 14, TOP, 3), 0, 2, 0.6, onPlate);

// the basin: rings of one outline, round before and straight at the wall
const ROUND = 12;
const outline = [[2, -11.5], ...Array.from({ length: ROUND + 1 }, (_, i) => {
  const a = (i / ROUND - 0.5) * Math.PI;
  return [7 + 10 * Math.cos(a), 11.5 * Math.sin(a)];
}), [2, 11.5]];
const ring = (k, z) => outline.map(([x, y]) => [2 + (x - 2) * k, y * k, z]);
const within = (by, z) => outline.map(([x, y]) => [Math.max(2 + by * 0.5, 2 + (x - 2) * (1 - by / 15)), y * (1 - by / 11.5), z]);
const belly = [ring(0.42, 28.4), ring(0.7, 29.6), ring(0.9, 32), ring(0.97, 35), ring(1, 35.4), ring(1, 37)];
const high = [1, 0.8, 0.5, 0.2, 0.13, 0];
for (let r = 0; r + 1 < belly.length; r++)
  for (let i = 0; i + 1 < outline.length; i++) {
    const s = [i, i + 1].map((k) => k / (outline.length - 1));
    const corners = [belly[r][i], belly[r][i + 1], belly[r + 1][i + 1], belly[r + 1][i]];
    const mid = [0, 1].map((k) => corners.reduce((a, c) => a + c[k] / 4, 0));
    face(mesh, corners, [[s[0], high[r]], [s[1], high[r]], [s[1], high[r + 1]], [s[0], high[r + 1]]].map((p) => inZone(BOWL, ...p)), [mid[0] - 5, mid[1], r < 3 ? -4 : 0]);
  }
face(mesh, belly[0], belly[0].map((_, i) => inZone(BOWL, i / outline.length, 1)), [0, 0, -1]);
const above = ([x, y]) => [HOLLOW.x + 48 + y * 4, HOLLOW.y + 48 + (x - 9) * 5.6];
const cup = [belly.at(-1), within(1.3, 37.1), within(2, 35.4), within(4.4, 33.8)];
for (let r = 0; r + 1 < cup.length; r++)
  for (let i = 0; i < outline.length; i++) {
    const j = (i + 1) % outline.length;
    const corners = [cup[r][i], cup[r][j], cup[r + 1][j], cup[r + 1][i]];
    const mid = [0, 1].map((k) => corners.reduce((a, c) => a + c[k] / 4, 0));
    face(mesh, corners, r ? corners.map(above) : [[i, 0.02], [i + 1, 0.02], [i + 1, 0.12], [i, 0.12]].map(([s, t]) => inZone(BOWL, s / outline.length, t)), r ? [(8 - mid[0]) * 0.4, -mid[1] * 0.4, 3] : [0, 0, 1]);
  }
face(mesh, cup.at(-1), cup.at(-1).map(above), [0, 0, 1]);

/** A rod along a line of places, its far end closed. */
function rod(line, radius, zone, sides = 8, on = mesh, part = STILL) {
  const rings = line.map((p, i) => {
    const [a, b] = [line[Math.max(0, i - 1)], line[Math.min(line.length - 1, i + 1)]];
    const d = b.map((v, k) => v - a[k]);
    const l = Math.hypot(...d);
    // every rod lies in a plane of x and z: y is across it
    const up = [-d[2] / l, 0, d[0] / l];
    const r = Array.isArray(radius) ? radius[i] : radius;
    return Array.from({ length: sides }, (_, k) => {
      const t = (k / sides) * 2 * Math.PI;
      return [p[0] + r * Math.sin(t) * up[0], p[1] + r * Math.cos(t), p[2] + r * Math.sin(t) * up[2]];
    });
  });
  for (let i = 0; i + 1 < line.length; i++)
    for (let k = 0; k < sides; k++) {
      const corners = [rings[i][k], rings[i + 1][k], rings[i + 1][(k + 1) % sides], rings[i][(k + 1) % sides]];
      const axis = [0, 1, 2].map((c) => (line[i][c] + line[i + 1][c]) / 2);
      const mid = [0, 1, 2].map((c) => corners.reduce((s, p) => s + p[c] / 4, 0));
      const [t0, t1, s0, s1] = [i / (line.length - 1), (i + 1) / (line.length - 1), k / sides, (k + 1) / sides];
      face(on, corners, [inZone(zone, s0, t0), inZone(zone, s0, t1), inZone(zone, s1, t1), inZone(zone, s1, t0)], mid.map((v, c) => v - axis[c]), part);
    }
  const [last, before] = [line.at(-1), line.at(-2)];
  face(on, rings.at(-1), rings.at(-1).map((_, k) => inZone(zone, k / sides, 0.95)), last.map((v, c) => v - before[c]), part);
}
// the pipe: out of the basin, round a bend and into the wall, with a collar and a valve
rod([[7, 0, 29], [7, 0, 22.4], [6, 0, 20], [3.6, 0, 18.8], [1.6, 0, 18.6]], 1.5, PIPE, 8);
rod([[7, 0, 25.6], [7, 0, 23.8]], 2.1, CHROME, 8);
rod([[2, 8, 19.5], [5, 8, 19.5]], 0.8, PIPE, 6);
rod([[5, 8, 19.5], [5.8, 8, 19.5]], [2, 1.8], DARK, 8);
// the spout: up out of a foot on the plate and over the basin
rod([[2, 0, 40.6], [3.2, 0, 40.6]], 2, CHROME, 8);
rod([[3, 0, 40.6], [5.4, 0, 41.6], [7, 0, 41.4], [8, 0, 40]], [0.95, 0.9, 0.85, 0.75], CHROME, 8);
// the push plate on the front of the basin, its light in the middle
const PUSH = 17;
plate(cutRect(-4.4, 31.9, 4.4, 35.7, 0.8), 15, PUSH + 0.6, 0.4, (y, z) => inZone(CHROME, 0.5 + y / 10, (36 - z) / 5), mesh, CHROME);
face(lit, [[PUSH + 0.66, 2.4, 34.8], [PUSH + 0.66, -2.4, 34.8], [PUSH + 0.66, -2.4, 32.9], [PUSH + 0.66, 2.4, 32.9]], [[0, 0.2], [1, 0.2], [1, 0.8], [0, 0.8]].map((p) => inZone(LIGHT, ...p)), [1, 0, 0]);
// the sign in its frame
plate(cutRect(-11.6, 46.4, 11.6, 58.2, 1), 1.8, 3.2, 0.5, (y, z) => inZone(DARK, 0.5 + y / 26, (59 - z) / 14), mesh, DARK);
face(lit, [[3.26, -10.4, 57.1], [3.26, 10.4, 57.1], [3.26, 10.4, 47.5], [3.26, -10.4, 47.5]], [[0, 0], [1, 0], [1, 1], [0, 1]].map((p) => inZone(SIGN, ...p)), [1, 0, 0]);
// the water
rod([[8, 0, 40.2], [8.8, 0, 38.8], [9.1, 0, 36.6], [9.2, 0, 33.9]], [0.4, 0.5, 0.5, 0.7], JET, 6, lit, WATER);

const texture = indexed(canvas.image(), "fountain.bmp");
const light = { ...indexed(glow.image(), "fountain_lit.bmp"), flags: 4 };
const on = (tris) => tris.map((t) => t.map((p) => ({ ...p, bone: p.part ?? 0 })));
const ORIGIN = 24; // the parts are made with the wall at x 0
// the jet waits inside the plate
const pose = (runs) => [[-ORIGIN, 0, 0, 0, 0, 0], runs ? [0, 0, 0, 0, 0, 0] : [-7.9, 0, 0, 0, 0, 0]];
const mdl = buildMdl({
  name: "fountain.mdl",
  bones: [{ name: "fountain", parent: -1 }, { name: "water", parent: 0 }],
  bodyparts: [{ name: "body", models: [{ name: "fountain", meshes: [{ tris: on(mesh.tris), texture }, { tris: on(lit.tris), texture: light }] }] }],
  sequences: [
    { name: "still", fps: 10, loops: true, frames: [pose(false)] },
    { name: "runs", fps: 10, loops: false, frames: Array.from({ length: 16 }, (_, i) => pose(i < 15).map((b, k) => (k && i < 15 ? [0, 0, (i % 2) * 0.12, 0, 0, 0] : b))) },
  ],
  smooth: 38,
});
const report = check(mdl, "goldsrc");
for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(line);
if (report.errors.length) process.exit(1);
writeFileSync(join(OUT, "fountain.mdl"), mdl);
console.log(`${join(OUT, "fountain.mdl")} (${mdl.length} bytes, ${mesh.tris.length + lit.tris.length} triangles)`);
if (LOOK) {
  mkdirSync(LOOK, { recursive: true });
  const shots = [[0, 30, 18], [0, 0, 5], [1, -48, 42], [0, 75, -12]].map(([seq, yaw, pitch]) => render(mdl, { seq, frame: 2, yaw, pitch, width: 480, height: 560 }));
  const views = tile(shots, 4, ["SIDE", "FRONT", "IT RUNS", "FROM BELOW"]);
  writeFileSync(join(LOOK, "fountain_look.png"), png(views.width, views.height, views.rgba));
  console.log(join(LOOK, "fountain_look.png"));
}
