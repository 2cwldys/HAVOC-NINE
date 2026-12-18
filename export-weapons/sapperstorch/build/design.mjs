// The Sapper's Torch (weapon 47, Strategy's build tool), our own design, drawn with SMAK's solids and painted textures in the UMP's
// first-person space (the donor: its hands, bones and animations stay; ../../smartpistol/build/smartgun.mjs builds the models from
// what this writes).
//   node export-weapons/sapperstorch/build/design.mjs [--sheet <png>]
// writes ../source/v_gun.json and p_gun.json (the parts, each on its donor bone, with its uv), sapperstorch.png (512 x 512) and
// sapperstorch_glow.png (128 x 128, fullbright), and a sheet of four views of the tool alone (default ../source/design.png).
//
// A heavy field cutting-and-welding torch, HAVOC 9's own: a worn safety-orange gas bottle where a stock would be, strapped to a
// gunmetal valve body with riveted side plates, a brass valve wheel on top and two control knobs (fuel red, oxygen blue) and a
// green pilot lamp on its left; a rubber pistol grip with a long squeeze lever under the right hand; a brass mixing chamber, then
// a long steel lance and a thinner preheat pipe under it, clamped together, through a scorched heat shield; a padded fore-grip
// slung under the lance for the left hand; and a head bent down at the end with a copper nozzle and a tip that glows white-hot.
// Nothing copies a real product or another game. Drawn in the donor's frame (x forward, y left, z up), y measured from the UMP's
// bore (Y0) and laid in by SHIFT: the grip under the right hand, the fore-grip in the left.
import { writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const SRC = join(HERE, "../source");
const SMAK = join(HERE, "../../../SMAK");
const K = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
const W = await import(pathToFileURL(join(SMAK, "make/workshop.mjs")).href);
const S = K.solids;
const arg = (name, dflt) => { const i = process.argv.indexOf(name); return i > 0 ? process.argv[i + 1] : dflt; };
const SHEET = arg("--sheet", join(SRC, "design.png"));

// ---- into the UMP's space: the UMP's bore is at y -5.85 (its muzzle attachment, 26.6 -5.85 -4.84)
const SHIFT = [0, -5.9, 0];
const toV = (p) => [p[0] + SHIFT[0], p[1] + SHIFT[1], p[2] + SHIFT[2]];

let parts = [], FIRST = false;
const put = (paint, bone, ...solids) => { for (const s of solids) parts.push({ paint, bone, tris: S.trisOf(s) }); };
const P = (at, z = [0, 0, 1], x = [1, 0, 0]) => S.place(at, z, x);
const up = (x, y, z) => P([x, y, z]);
const fwd = (x, y, z) => P([x, y, z], [1, 0, 0], [0, 0, 1]);
const across = (x, y, z) => P([x, y, z], [0, 1, 0], [1, 0, 0]);
const B = (x0, y0, z0, x1, y1, z1, o = {}) => S.box(up((x0 + x1) / 2, (y0 + y1) / 2, z0), x1 - x0, y1 - y0, z1 - z0, { foot: true, ...o });
const G = "Box04"; // the UMP's gun bone: everything rides it
const LZ = -4.8;    // the lance's height
const BEND = (20 * Math.PI) / 180;
const HEAD = [31.5, 0, LZ];
const DIR = [Math.cos(BEND), 0, -Math.sin(BEND)];
const along = (p, d, t) => [p[0] + d[0] * t, p[1] + d[1] * t, p[2] + d[2] * t];

function make(first) {
parts = []; FIRST = first;
// the gas bottle where a stock would be: domed ends, two straps, a hazard band, a valve and a gauge on top
put("tank", G, S.lathe(fwd(-3.6, 0, -5.6), [[0.55, 0], [1.25, 0.25], [1.65, 0.85], [1.75, 1.5], [1.75, 8.6], [1.65, 9.25], [1.25, 9.85], [0.6, 10.1]], { n: 16 }));
put("hazard", G, S.cyl(fwd(-3.6, 0, -5.6), 1.79, 1.9, 2.9, { n: 16 }));
for (const x of [0.4, 4.7]) put("dark", G, S.cyl(fwd(-3.6, 0, -5.6), 1.84, x + 3.6, x + 3.95, { n: 16 }));
put("brass", G, S.cyl(up(5.3, 0, -4.1), 0.28, 0, 0.8, { n: 8 }), S.cyl(up(5.3, 0, -3.3), 0.48, 0, 0.2, { n: 10 }));
put("dark", G, S.cyl(P([2.2, 0.95, -4.25], [-0.25, 0.55, 0.8]), 0.62, 0, 0.32, { n: 12, bevel: 0.1 }));
put("gauge", G, S.cyl(P([2.2, 0.95, -4.25], [-0.25, 0.55, 0.8]), 0.5, 0.32, 0.36, { n: 12 }));
// the saddle that holds the bottle to the body
put("dark", G, B(4.2, -0.9, -4.6, 6.4, 0.9, -3.6, { bevel: 0.15 }));
// the valve body, its riveted side plates, the rail on top, the brass wheel, the two knobs and the pilot lamp
put("steel", G, B(6.0, -1.05, -7.3, 17.0, 1.05, -3.4, { bevel: 0.3, cut: 0.25 }));
for (const side of [-1, 1]) {
  put("plate", G, B(7.4, side > 0 ? 1.05 : -1.25, -6.8, 15.6, side > 0 ? 1.25 : -1.05, -3.9, { bevel: 0.08 }));
  for (const [x, z] of [[7.8, -6.4], [7.8, -4.3], [15.2, -6.4], [15.2, -4.3], [11.5, -6.4]])
    put("dark", G, S.cyl(across(x, side * 1.25, z), 0.17, side > 0 ? 0 : -0.12, side > 0 ? 0.12 : 0, { n: 6 }));
}
put("dark", G, B(7.0, -0.45, -3.4, 16.5, 0.45, -2.95, { bevel: 0.1 }));
put("brass", G, S.cyl(up(13.4, 0, -2.95), 0.22, 0, 0.55), S.cyl(up(13.4, 0, -2.45), 0.95, 0, 0.22, { n: 12, bevel: 0.06 }));
for (let k = 0; k < 4; k++) {
  const a = (k * Math.PI) / 4;
  put("brass", G, S.beam([13.4 - Math.cos(a) * 0.85, -Math.sin(a) * 0.85, -2.34], [13.4 + Math.cos(a) * 0.85, Math.sin(a) * 0.85, -2.34], 0.12, 0.14));
}
put("red", G, S.cyl(across(14.9, 1.25, -5.2), 0.36, 0, 0.42, { n: 10, bevel: 0.06 }));
put("blue", G, S.cyl(across(16.1, 1.25, -5.2), 0.36, 0, 0.42, { n: 10, bevel: 0.06 }));
put("pilot", G, S.cyl(across(9.2, 1.25, -4.2), 0.26, 0, 0.14, { n: 8 }));
// the grip, raked back, its butt, and the long squeeze lever in front of it
put("grip", G, S.beam([11.6, 0, -7.1], [9.0, 0, -12.2], 1.65, 2.4, [0, 1, 0]));
put("dark", G, S.beam([9.0, 0, -12.2], [8.8, 0, -12.75], 1.95, 2.7, [0, 1, 0]));
put("dark", G, S.beam([12.5, 0, -7.4], [13.3, 0, -10.8], 0.5, 0.65, [0, 1, 0]), S.beam([13.3, 0, -10.8], [12.7, 0, -11.4], 0.5, 0.6, [0, 1, 0]));
// the mixing chamber and its nut
put("brass", G, S.cyl(fwd(17.0, 0, LZ), 1.0, 0, 2.8, { n: 12, r1: 0.8 }));
put("dark", G, S.cyl(fwd(19.8, 0, LZ), 0.9, 0, 0.8, { n: 6 }));
// the lance and the preheat pipe, their clamps, the heat shield
put("steel", G, S.tube([20.6, 0, LZ], HEAD, 0.55, { n: 10, up: [0, 0, 1] }));
put("steel", G, S.tube([20.6, 0, LZ - 1.0], [30.4, 0, LZ - 1.0], 0.3, { n: 8 }));
put("steel", G, S.tube([30.4, 0, LZ - 1.0], [31.4, 0, LZ - 0.3], 0.3, { n: 8 }));
for (const x of [23.0, 28.2]) put("dark", G, B(x - 0.3, -0.75, LZ - 1.45, x + 0.3, 0.75, LZ + 0.7, { bevel: 0.1 }));
put("plate", G, S.cyl(fwd(29.0, 0, LZ - 0.4), 1.25, 0, 0.25, { n: 16, bevel: 0.06 }));
// the fore-grip slung under the lance, padded, with its end caps and two brackets
put("grip", G, S.cyl(fwd(19.8, 0, -8.6), 1.15, 0, 5.2, { n: 12 }));
for (const x of [19.5, 25.0]) put("dark", G, S.cyl(fwd(x, 0, -8.6), 1.3, 0, 0.35, { n: 12, bevel: 0.08 }));
for (const x of [20.4, 24.2]) put("dark", G, S.beam([x, 0, -7.55], [x, 0, LZ - 1.2], 0.5, 0.7, [0, 1, 0]));
// the head, bent down, the copper nozzle and the white-hot tip
put("brass", G, S.tube(HEAD, along(HEAD, DIR, 2.2), 0.68, { n: 10 }));
put("copper", G, S.tube(along(HEAD, DIR, 2.2), along(HEAD, DIR, 3.3), 0.58, { n: 10, r1: 0.36 }));
put("glow", G, S.tube(along(HEAD, DIR, 3.3), along(HEAD, DIR, 3.45), 0.36, { n: 10, r1: 0.26 }));
// the third person's extra: the hose from the bottle's valve into the body
if (!FIRST) hose([[5.3, 0.2, -3.2], [5.4, 0.7, -1.7], [7.6, 0.7, -1.8], [8.6, 0.25, -2.95]], 0.28);
return parts;
}
// a ribbed hose along a curve: rings of two sizes, one after another
function hose(points, r, steps = 14) {
  const at = (t) => { const u = 1 - t, k = [u * u * u, 3 * u * u * t, 3 * u * t * t, t * t * t]; return [0, 1, 2].map((c) => points.reduce((s, p, i) => s + p[c] * k[i], 0)); };
  for (let i = 0; i < steps; i++) put("hose", G, S.tube(at(i / steps), at((i + 1) / steps), i % 2 ? r : r * 1.2, { n: 8, up: [0, 1, 0] }));
}
const MUZZLE = toV(along(HEAD, DIR, 3.45));
const madeFirst = make(true), madeThird = make(false);

// ---- the paints, each in its own place of the picture; a face is laid on it along its main axis
const { fbm, noise, steel, iron, mix, times, step } = W;
const grime = (a, b, s) => 1 - 0.3 * step(0.45, 0.75, fbm(a * 0.35, b * 0.9, s + 70, 3)) - 0.08 * (fbm(a * 3, b * 3, s + 72, 2) - 0.5);
const scorch = (a, b, s) => 1 - 0.55 * step(0.35, 0.8, fbm(a * 0.5, b * 0.5, s + 90, 3));
const PAINTS = {
  steel: (a, b) => times(steel(a, b, 0.66, 3, -0.12), 0.85 * grime(a, b, 3)),
  plate: (a, b) => times(mix(steel(a, b, 0.6, 9, 0.02), [0.32, 0.25, 0.2], 0.3), grime(a, b, 9) * scorch(a, b, 9)),
  dark: (a, b) => times(iron(a, b, 0.95, 5, -0.05), grime(a, b, 5)),
  brass: (a, b) => times(mix([0.62, 0.46, 0.2], [0.4, 0.28, 0.12], fbm(a * 1.5, b * 1.5, 13, 3)), grime(a, b, 13) * (0.85 + 0.3 * fbm(a * 8, b * 8, 14, 2))),
  copper: (a, b) => times(mix([0.62, 0.3, 0.16], [0.28, 0.12, 0.08], fbm(a * 2, b * 2, 17, 3)), scorch(a, b, 17)),
  grip: (a, b) => times([0.15, 0.14, 0.14], (Math.sin(b * 14) > 0.55 ? 0.6 : 1) * (0.8 + 0.4 * fbm(a * 9, b * 9, 21, 2))),
  tank: (a, b) => {
    const chip = step(0.6, 0.78, fbm(a * 1.4, b * 2.2, 25, 4));
    return mix(times([0.86, 0.36, 0.06], grime(a, b, 25) * (0.9 + 0.2 * fbm(a * 6, b * 6, 26, 2))), steel(a, b, 0.5, 27, 0.1), chip * 0.85);
  },
  hazard: (a, b) => {
    const stripe = Math.floor((a + b) / 0.5) % 2 === 0, worn = step(0.55, 0.72, fbm(a * 2, b * 4, 31, 3));
    return mix(times(stripe ? [0.85, 0.66, 0.08] : [0.08, 0.08, 0.08], 0.9 + 0.2 * fbm(a * 8, b * 8, 32, 2)), steel(a, b, 0.55, 33, 0.2), worn * 0.8);
  },
  red: (a, b) => times([0.6, 0.08, 0.06], 0.8 + 0.3 * fbm(a * 5, b * 5, 35, 2)),
  blue: (a, b) => times([0.08, 0.2, 0.62], 0.8 + 0.3 * fbm(a * 5, b * 5, 36, 2)),
  gauge: (a, b) => {
    const r = Math.hypot((((a / 1.2) % 1) + 1) % 1 - 0.5, (((b / 1.2) % 1) + 1) % 1 - 0.5);
    return r > 0.45 ? [0.1, 0.1, 0.1] : Math.abs(r - 0.33) < 0.03 ? [0.25, 0.25, 0.25] : [0.86, 0.83, 0.72];
  },
  hose: (a, b) => times([0.13, 0.12, 0.12], 0.75 + 0.5 * fbm(a * 6, b * 6, 23, 2)),
  glow: (a, b) => mix([1, 0.95, 0.85], [1, 0.62, 0.25], fbm(a * 3, b * 3, 41, 2)),
  pilot: (a, b) => mix([0.2, 1, 0.35], [0.6, 1, 0.6], noise(a * 5, b * 5, 51)),
};
const GLOWS = ["glow", "pilot"];
const MAIN = Object.keys(PAINTS).filter((n) => !GLOWS.includes(n));
// places: the main picture 512 x 512 in sixteen of 256 x 64; the glow picture 128 x 128 in two of 128 x 64
const SHEETS = { main: { size: 512, w: 256, h: 64, cols: 2, D: 16, names: MAIN }, glow: { size: 128, w: 128, h: 64, cols: 1, D: 16, names: GLOWS } };
const sheetOf = (paint) => (GLOWS.includes(paint) ? "glow" : "main");

const inSpace = (list) => list.map((p) => ({ ...p, tris: p.tris.map((t) => t.map((c) => ({ p: toV(c.p) }))) }));
const vParts = inSpace(madeFirst), pParts = inSpace(madeThird);
const pts = pParts.flatMap((p) => p.tris.flat().map((c) => c.p));
const lo = [0, 1, 2].map((k) => Math.min(...pts.map((p) => p[k]))), hi = [0, 1, 2].map((k) => Math.max(...pts.map((p) => p[k])));
const axesOf = (n) => { const a = n.map(Math.abs), k = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2; return [[1, 2], [0, 2], [0, 1]][k]; };
const rgbOf = {};
for (const [key, sh] of Object.entries(SHEETS)) {
  const rgb = new Uint8Array(sh.size * sh.size * 3);
  sh.names.forEach((name, i) => {
    const ox = (i % sh.cols) * sh.w, oy = Math.floor(i / sh.cols) * sh.h;
    for (let y = 0; y < sh.h; y++) for (let x = 0; x < sh.w; x++) {
      const c = PAINTS[name](x / sh.D, y / sh.D);
      for (let k = 0; k < 3; k++) rgb[((oy + y) * sh.size + ox + x) * 3 + k] = Math.max(0, Math.min(255, Math.round(c[k] * 255)));
    }
  });
  rgbOf[key] = rgb;
}
// each paint's own box (of the third person's parts, which hold the first person's), so a small part takes as many texels as fit
const boxOfPaint = {};
for (const pt of pParts) {
  const b = (boxOfPaint[pt.paint] ??= { lo: [Infinity, Infinity, Infinity], hi: [-Infinity, -Infinity, -Infinity] });
  for (const t of pt.tris) for (const c of t) for (let k = 0; k < 3; k++) { b.lo[k] = Math.min(b.lo[k], c.p[k]); b.hi[k] = Math.max(b.hi[k], c.p[k]); }
}
const uvOf = (paint, t) => {
  const key = sheetOf(paint), sh = SHEETS[key], i = sh.names.indexOf(paint), ox = (i % sh.cols) * sh.w, oy = Math.floor(i / sh.cols) * sh.h;
  const { lo, hi } = boxOfPaint[paint];
  const n = S.cross(S.sub(t[1].p, t[0].p), S.sub(t[2].p, t[0].p)), [a, b] = axesOf(n);
  const span = [Math.max(hi[a] - lo[a], 0.5), Math.max(hi[b] - lo[b], 0.5)], fitA = Math.min(sh.D, (sh.w - 1) / span[0]), fitB = Math.min(sh.D, (sh.h - 1) / span[1]);
  return t.map((c) => ({ p: c.p, uv: [(ox + 0.5 + (c.p[a] - lo[a]) * fitA) / sh.size, (oy + 0.5 + (hi[b] - c.p[b]) * fitB) / sh.size] }));
};
const partsOf = (list) => {
  const merged = new Map();
  for (const p of list) {
    const key = `${p.bone}|${p.paint}`;
    if (!merged.has(key)) merged.set(key, { name: `ST_${p.bone}_${p.paint}`, bone: p.bone, texture: sheetOf(p.paint), tris: [] });
    merged.get(key).tris.push(...p.tris.map((t) => uvOf(p.paint, t)));
  }
  return [...merged.values()];
};
const vJson = { parts: partsOf(vParts), muzzle: MUZZLE }, json = { parts: partsOf(pParts), muzzle: MUZZLE };
mkdirSync(SRC, { recursive: true });
writeFileSync(join(SRC, "v_gun.json"), JSON.stringify(vJson));
writeFileSync(join(SRC, "p_gun.json"), JSON.stringify(json));
writeFileSync(join(SRC, "sapperstorch.png"), K.png(512, 512, rgbaOf(rgbOf.main, 512)));
writeFileSync(join(SRC, "sapperstorch_glow.png"), K.png(128, 128, rgbaOf(rgbOf.glow, 128)));
function rgbaOf(rgb, side) { const out = new Uint8Array(side * side * 4); for (let i = 0; i < side * side; i++) { out.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); out[i * 4 + 3] = 255; } return out; }

// ---- the tool alone, four views (one model, its two pictures)
const tex = (key, flags) => ({ ...K.indexed({ width: SHEETS[key].size, height: SHEETS[key].size, rgb: rgbOf[key] }, `st_${key}.bmp`), flags });
const textures = { main: tex("main", 0), glow: tex("glow", 4) };
const meshes = ["main", "glow"].map((key) => ({ texture: textures[key], tris: json.parts.filter((p) => p.texture === key).flatMap((p) => p.tris) }));
const mdl = K.buildMdl({ name: "sapperstorch_design.mdl", bodyparts: [{ name: "gun", models: [{ name: "gun", meshes }] }], smooth: 50, quiet: true });
const views = [["left side", { view: "side", yaw: 0 }], ["three quarters, front", { view: "orbit", yaw: 32, pitch: 14 }], ["right side", { view: "side", yaw: 180 }], ["from behind, above", { view: "orbit", yaw: 212, pitch: 24 }]];
const shots = views.map(([, o]) => K.render(mdl, { ...o, width: 800, height: 420, background: [104, 100, 96] }));
const sheet = K.tile(shots, 2, views.map(([n]) => n));
writeFileSync(SHEET, K.png(sheet.width, sheet.height, sheet.rgba));
console.log(`${madeThird.length} solids (${madeFirst.length} first person), ${json.parts.length} parts, ${meshes.reduce((s, m) => s + m.tris.length, 0)} triangles, ${(hi[0] - lo[0]).toFixed(1)} units long in the UMP's space; ${SHEET}`);
