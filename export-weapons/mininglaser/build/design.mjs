// The Mining Laser (weapon 45), our own design, drawn with SMAK's solids and painted textures in the M60's first-person space (the donor:
// its hands, bones and animations stay; ../../smartpistol/build/smartgun.mjs builds the models from what this writes).
//   node export-weapons/mininglaser/build/design.mjs [--sheet <png>]
// writes ../source/v_gun.json and p_gun.json (the parts, each on its donor bone, with its uv), mininglaser.png (512 x 512) and
// mininglaser_glow.png (128 x 128, fullbright), and a sheet of four views of the gun alone (default ../source/design.png).
//
// A heavy industrial cutter: worn, riveted gunmetal; armoured boxes along its sides with red lamps; a ribbed hose over the shooter's
// forearm from the back of the receiver to a short stock; a hooked lever on the top cover (it lifts in the reload); a power cell
// under the cover where the M60's belt was; a big drum with a glowing red grid window on each side, held from below by the left
// hand; a long barrel with cooling fins and a pointed emitter. Drawn in its own frame (x forward, y left, z up) and laid into the
// M60's by K and the shift below: the grip under the right hand, the drum over the left.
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

// ---- into the M60's space: the design's grip (x 0, z 0) goes under the right hand, its bore on the M60's line
const SCALE = 0.51, SHIFT = [4.2, -2.3, -5.1];
const toV = (p) => [p[0] * SCALE + SHIFT[0], p[1] * SCALE + SHIFT[1], p[2] * SCALE + SHIFT[2]];

// ---- the parts: paint, donor bone. FIRST: the first-person gun, which keeps what is near the eye low (no tall hook, no hose
// arcing over the back, a thinner cover, no plate under the drum where the left hand holds it); the gun others see has them all
let parts = [], FIRST = false;
const put = (paint, bone, ...solids) => { for (const s of solids) parts.push({ paint, bone, tris: S.trisOf(s) }); };
const P = (at, z = [0, 0, 1], x = [1, 0, 0]) => S.place(at, z, x);
const up = (x, y, z) => P([x, y, z]);
const fwd = (x, y, z) => P([x, y, z], [1, 0, 0], [0, 0, 1]);
const across = (x, y, z) => P([x, y, z], [0, 1, 0], [1, 0, 0]);
const B = (x0, y0, z0, x1, y1, z1, o = {}) => S.box(up((x0 + x1) / 2, (y0 + y1) / 2, z0), x1 - x0, y1 - y0, z1 - z0, { foot: true, ...o });
const CX = 2.75;   // the bore's height
const G = "m60", COVER = "cover", TRIGGER = "trigg";

function make(first) {
parts = []; FIRST = first;
// the receiver, its spine and the plates bolted on it
put("steel", G, B(0, -2.4, 0, 16, 2.4, 5.5, { bevel: 0.45, cut: 0.35 }));
put("dark", G, B(1, -1.0, 5.5, 15, 1.0, 6.1, { bevel: 0.2 }));
for (const x of [9, 11, 14]) put("dark", G, B(x - 0.35, -1.25, 5.45, x + 0.35, 1.25, 6.3));
put("steel", G, B(-1.6, -2.1, 0.6, 0, 2.1, 5.0, { bevel: 0.35 }));
// the top cover with its hooked lever, and the power cell under it (where the M60's belt went in)
put("plate", COVER, B(0.4, -2.2, 6.1, 8.2, 2.2, FIRST ? 6.5 : 6.9, { bevel: 0.2 }));
put("dark", COVER, S.cyl(across(0.9, 0, FIRST ? 7.0 : 7.6), FIRST ? 0.5 : 0.75, -1.3, 1.3, { n: 12, bevel: 0.15 }));
const hook = FIRST ? [[0.9, 7.0], [2.2, 7.3], [3.4, 7.0]] : [[0.9, 7.6], [0.1, 8.6], [-0.1, 9.8], [0.6, 10.8], [1.8, 11.1], [2.9, 10.7], [3.3, 9.9]];
for (let i = 0; i + 1 < hook.length; i++) put("dark", COVER, S.beam([hook[i][0], 0, hook[i][1]], [hook[i + 1][0], 0, hook[i + 1][1]], 0.85, 0.9, [0, 1, 0]));
put("hazard", G, B(2.2, 2.4, 1.2, 7.4, 3.1, 5.0, { bevel: 0.2 }));
put("lamp", G, B(6.2, 3.1, 3.9, 6.9, 3.25, 4.6));
// the grip, raked, its butt, the guard and the trigger
put("grip", G, S.beam([1.2, 0, 0.2], [-1.0, 0, -6.2], 2.5, 1.7, [0, 1, 0]));
put("dark", G, S.beam([-1.0, 0, -6.2], [-1.25, 0, -6.85], 2.8, 2.0, [0, 1, 0]));
const guard = [[2.4, -0.1], [2.6, -2.3], [3.6, -2.9], [6.0, -2.9], [6.6, -1.8], [6.4, -0.1]];
for (let i = 0; i + 1 < guard.length; i++) put("dark", G, S.beam([guard[i][0], 0, guard[i][1]], [guard[i + 1][0], 0, guard[i + 1][1]], 0.45, 0.55, [0, 1, 0]));
put("dark", TRIGGER, S.beam([4.4, 0, -0.1], [4.0, 0, -1.6], 0.4, 0.5, [0, 1, 0]), S.beam([4.0, 0, -1.6], [4.6, 0, -2.1], 0.4, 0.5, [0, 1, 0]));

// a ribbed hose along a curve: rings of two sizes, one after another, a collar at each end
function hose(points, r, steps = 30) {
  const at = (t) => { const u = 1 - t, k = [u * u * u, 3 * u * u * t, 3 * u * t * t, t * t * t]; return [0, 1, 2].map((c) => points.reduce((s, p, i) => s + p[c] * k[i], 0)); };
  for (let i = 0; i < steps; i++) put("hose", G, S.tube(at(i / steps), at((i + 1) / steps), i % 2 ? r : r * 1.22, { n: 10, up: [0, 1, 0] }));
  put("dark", G, S.tube(at(0), at(0.03), r * 1.5, { n: 10, up: [0, 1, 0] }), S.tube(at(0.97), at(1), r * 1.5, { n: 10, up: [0, 1, 0] }));
}
// the stock behind it, over the forearm, and the hose that arcs into it
put("steel", G, B(-10.5, -1.6, -0.4, -6.2, 1.6, 3.6, { bevel: 0.4 }));
put("dark", G, B(-11.0, -1.8, -0.8, -10.3, 1.8, 4.0, { bevel: 0.2 }));
put("dark", G, B(-6.4, -0.7, 1.0, -1.5, 0.7, 2.4));
if (!FIRST) hose([[-1.6, 0.0, 4.4], [-3.5, 0.0, 8.0], [-7.5, 0.0, 7.0], [-8.4, 0.0, 3.6]], 0.62);
// under the receiver: a coolant hose from the front box down and into the drum
hose([[12.6, 2.75, 0.4], [13.4, 3.2, -1.6], [15.6, 2.2, -1.8], [16.6, 1.4, -0.4]], 0.45);

// the armoured boxes along both sides, each with its lamp and rivets
for (const side of [-1, 1]) {
  for (const [x0, x1] of side > 0 ? [[8.2, 11.8], [12.2, 15.8]] : [[1.0, 5.0], [5.4, 9.4], [9.8, 13.8]]) {
    const y0 = side * 2.4, y1 = side * 3.0;
    put("plate", G, B(x0, Math.min(y0, y1), 0.3, x1, Math.max(y0, y1), 4.4, { bevel: 0.22 }));
    put("lamp", G, S.cyl(across(x1 - 0.75, side * 3.0, 3.6), 0.32, side > 0 ? 0 : -0.25, side > 0 ? 0.25 : 0, { n: 8 }));
    for (const [x, z] of [[x0 + 0.5, 0.8], [x0 + 0.5, 3.9], [x1 - 0.5, 0.8]]) put("dark", G, S.cyl(across(x, side * 3.0, z), 0.2, side > 0 ? 0 : -0.14, side > 0 ? 0.14 : 0, { n: 6 }));
  }
}

// the drum: flanges, a glowing grid window framed on each side, a pipe up from it, the hazard plate under it
put("steel", G, S.cyl(fwd(16, 0, CX), 3.0, 0, 8, { n: 18 }));
for (const x of [0, 7.4]) put("brass", G, S.cyl(fwd(16, 0, CX), 3.35, x, x + 0.6, { n: 18, bevel: 0.15 }));
put("brass", G, S.cyl(fwd(16, 0, CX), 3.2, 3.7, 4.3, { n: 18 }));
for (const side of [-1, 1]) {
  put("glow", G, B(17.0, side > 0 ? 2.6 : -3.1, CX - 1.4, 23.0, side > 0 ? 3.1 : -2.6, CX + 1.4));
  for (const [x0, z0, x1, z1] of [[16.8, CX - 1.8, 23.2, CX - 1.5], [16.8, CX + 1.5, 23.2, CX + 1.8], [16.8, CX - 1.5, 17.1, CX + 1.5], [22.9, CX - 1.5, 23.2, CX + 1.5], [19.85, CX - 1.5, 20.15, CX + 1.5]])
    put("dark", G, B(x0, side > 0 ? 2.8 : -3.25, z0, x1, side > 0 ? 3.25 : -2.8, z1));
}
if (!FIRST) put("hazard", G, B(16.6, -1.7, CX - 3.4, 23.4, 1.7, CX - 2.85));
put("dark", G, S.cyl(up(19.2, 0, CX + 3.1), 0.45, 0, 2.2, { n: 10 }), S.cyl(up(19.2, 0, CX + 5.3), 0.75, 0, 0.6, { n: 10, bevel: 0.12 }));
put("dark", G, S.beam([19.2, 0, CX + 5.6], [15.0, 0, 6.6], 0.6, 0.6, [0, 1, 0]));

// the barrel: a coupling, the tube, two sets of fins, a rod under it, the pointed emitter and its lens
put("dark", G, S.cyl(fwd(24, 0, CX), 2.3, 0, 2.2, { n: 16, bevel: 0.2 }));
put("steel", G, S.cyl(fwd(26, 0, CX), 1.5, 0, 13, { n: 16 }));
for (const x of [2.2, 3.1, 4.0, 4.9, 9.0, 9.8]) put("dark", G, S.cyl(fwd(26, 0, CX), x < 6 ? 2.35 : 2.0, x, x + 0.4, { n: 16, bevel: 0.1 }));
put("dark", G, S.tube([24.2, 0, CX - 2.1], [36.5, 0, CX - 2.1], 0.45, { n: 8 }), S.beam([35.8, 0, CX - 2.1], [35.8, 0, CX - 1.0], 0.6, 0.9, [1, 0, 0]));
put("steel", G, S.cyl(fwd(39, 0, CX), 1.7, 0, 1.2, { n: 16, bevel: 0.15 }));
put("steel", G, S.cyl(fwd(40.2, 0, CX), 1.5, 0, 3.6, { n: 16, r1: 0.5 }));
put("glow", G, S.cyl(fwd(43.8, 0, CX), 0.5, 0, 0.3, { n: 12, r1: 0.25 }));
return parts;
}
const MUZZLE = toV([44.1, 0, CX]);
const madeFirst = make(true), madeThird = make(false);

// ---- the paints, each in its own place of the picture; a face is laid on it along its main axis, at D texels a unit (in the M60's space)
const { fbm, noise, steel, iron, mix, times, step } = W;
const grime = (a, b, s) => 1 - 0.32 * step(0.45, 0.75, fbm(a * 0.35, b * 0.9, s + 70, 3)) - 0.08 * (fbm(a * 3, b * 3, s + 72, 2) - 0.5);
const PAINTS = {
  steel: (a, b) => times(steel(a, b, 0.7, 3, -0.15), 0.82 * grime(a, b, 3)),
  plate: (a, b) => times(mix(steel(a, b, 0.62, 9, 0.02), [0.3, 0.27, 0.22], 0.25), grime(a, b, 9)),
  dark: (a, b) => times(iron(a, b, 0.95, 5, -0.05), grime(a, b, 5)),
  brass: (a, b) => times(mix([0.52, 0.38, 0.2], [0.33, 0.22, 0.12], fbm(a * 1.5, b * 1.5, 13, 3)), grime(a, b, 13) * (0.85 + 0.3 * fbm(a * 8, b * 8, 14, 2))),
  grip: (a, b) => times([0.16, 0.15, 0.15], (Math.sin(b * 15) > 0.55 ? 0.62 : 1) * (0.8 + 0.4 * fbm(a * 9, b * 9, 21, 2))),
  hose: (a, b) => times([0.14, 0.13, 0.13], 0.75 + 0.5 * fbm(a * 6, b * 6, 23, 2)),
  hazard: (a, b) => {
    const stripe = Math.floor((a + b) / 0.55) % 2 === 0, worn = step(0.55, 0.72, fbm(a * 2, b * 4, 31, 3));
    return mix(times(stripe ? [0.82, 0.62, 0.08] : [0.08, 0.08, 0.08], 0.9 + 0.2 * fbm(a * 8, b * 8, 32, 2)), steel(a, b, 0.55, 33, 0.2), worn * 0.8);
  },
  glow: (a, b) => {
    const gx = Math.abs((((a / 0.5) % 1) + 1) % 1 - 0.5), gy = Math.abs((((b / 0.5) % 1) + 1) % 1 - 0.5);
    return Math.max(gx, gy) > 0.4 ? [0.25, 0.03, 0.02] : mix([1, 0.2, 0.08], [1, 0.55, 0.25], fbm(a * 3, b * 3, 41, 2));
  },
  lamp: (a, b) => mix([1, 0.12, 0.08], [1, 0.5, 0.4], noise(a * 5, b * 5, 51)),
};
const GLOWS = ["glow", "lamp"];
const MAIN = Object.keys(PAINTS).filter((n) => !GLOWS.includes(n));
// places: the main picture 512 x 512 in eight of 256 x 128; the glow picture 128 x 128 in two of 128 x 64
const SHEETS = { main: { size: 512, w: 256, h: 128, cols: 2, D: 8, names: MAIN }, glow: { size: 128, w: 128, h: 64, cols: 1, D: 3.5, names: GLOWS } };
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
// a face's corners: on its main axis's plane, in its paint's place
const uvOf = (paint, t) => {
  const key = sheetOf(paint), sh = SHEETS[key], i = sh.names.indexOf(paint), ox = (i % sh.cols) * sh.w, oy = Math.floor(i / sh.cols) * sh.h;
  const n = S.cross(S.sub(t[1].p, t[0].p), S.sub(t[2].p, t[0].p)), [a, b] = axesOf(n);
  const span = [hi[a] - lo[a], hi[b] - lo[b]], fitA = Math.min(sh.D, (sh.w - 1) / span[0]), fitB = Math.min(sh.D, (sh.h - 1) / span[1]);
  return t.map((c) => ({ p: c.p, uv: [(ox + 0.5 + (c.p[a] - lo[a]) * fitA) / sh.size, (oy + 0.5 + (hi[b] - c.p[b]) * fitB) / sh.size] }));
};
// one part for each paint and bone, as the builder wants them
const partsOf = (list) => {
  const merged = new Map();
  for (const p of list) {
    const key = `${p.bone}|${p.paint}`;
    if (!merged.has(key)) merged.set(key, { name: `ML_${p.bone}_${p.paint}`, bone: p.bone, texture: sheetOf(p.paint), tris: [] });
    merged.get(key).tris.push(...p.tris.map((t) => uvOf(p.paint, t)));
  }
  return [...merged.values()];
};
const vJson = { parts: partsOf(vParts), muzzle: MUZZLE }, json = { parts: partsOf(pParts), muzzle: MUZZLE };
mkdirSync(SRC, { recursive: true });
writeFileSync(join(SRC, "v_gun.json"), JSON.stringify(vJson));
writeFileSync(join(SRC, "p_gun.json"), JSON.stringify(json));
writeFileSync(join(SRC, "mininglaser.png"), K.png(512, 512, rgbaOf(rgbOf.main, 512)));
writeFileSync(join(SRC, "mininglaser_glow.png"), K.png(128, 128, rgbaOf(rgbOf.glow, 128)));
function rgbaOf(rgb, side) { const out = new Uint8Array(side * side * 4); for (let i = 0; i < side * side; i++) { out.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); out[i * 4 + 3] = 255; } return out; }

// ---- the gun alone, four views (one model, its two pictures)
const tex = (key, flags) => ({ ...K.indexed({ width: SHEETS[key].size, height: SHEETS[key].size, rgb: rgbOf[key] }, `ml_${key}.bmp`), flags });
const textures = { main: tex("main", 0), glow: tex("glow", 4) };
const meshes = ["main", "glow"].map((key) => ({ texture: textures[key], tris: json.parts.filter((p) => p.texture === key).flatMap((p) => p.tris) }));
const mdl = K.buildMdl({ name: "mininglaser_design.mdl", bodyparts: [{ name: "gun", models: [{ name: "gun", meshes }] }], smooth: 50, quiet: true });
const views = [["left side", { view: "side", yaw: 0 }], ["three quarters, front", { view: "orbit", yaw: 32, pitch: 14 }], ["right side", { view: "side", yaw: 180 }], ["from behind, above", { view: "orbit", yaw: 212, pitch: 24 }]];
const shots = views.map(([, o]) => K.render(mdl, { ...o, width: 800, height: 420, background: [104, 100, 96] }));
const sheet = K.tile(shots, 2, views.map(([n]) => n));
writeFileSync(SHEET, K.png(sheet.width, sheet.height, sheet.rgba));
console.log(`${madeThird.length} solids (${madeFirst.length} first person), ${json.parts.length} parts, ${meshes.reduce((s, m) => s + m.tris.length, 0)} triangles, ${(hi[0] - lo[0]).toFixed(1)} units long in the M60's space; ${SHEET}`);
