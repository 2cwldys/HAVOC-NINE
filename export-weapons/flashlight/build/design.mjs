// The ARP Flashlight (weapon 46), our own design: a plain Maglite-style torch, drawn with SMAK's solids and painted textures.
//   node export-weapons/flashlight/build/design.mjs [--sheet <png>]
// writes ../source/torch.json (the parts with their uv, two levels of detail: "first" for the v_ model, "third" for p_ and w_),
// flashlight.png (256 x 256), flashlight_glow.png (64 x 64, fullbright) and a sheet of four views of the torch alone (default
// ../source/design.png). models.mjs puts it in the hand.
//
// A plain cylinder and nothing gun-like: a black rubber tail cap with its click button at the back; a long body of dark blue-grey
// anodised metal, knurled (rings of the dark metal) where the hand holds it; a cone out to the wider head, with grip rings, a bright
// bezel, a glass lens and a bulb that glows. Drawn in the torch's OWN space: the axis is +x, the lens at the +x end; the origin is
// where the middle of the fist holds it (a hand's length from the tail cap, so the thumb reaches the button); the beam runs along
// +x from the middle of the lens front, LENS_X.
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

// ---- the torch along +x, the fist's middle at 0 (about 13 units long: a three-cell torch at a unit an inch)
const LENS_X = 9.7;                        // the front of the lens and of the bulb: where the beam starts
const TAIL_X = -3.55;                      // the back of the tail cap's button

let parts = [];
const put = (paint, ...solids) => { for (const s of solids) parts.push({ paint, bone: "torch", tris: S.trisOf(s) }); };
const at = (x) => S.place([x, 0, 0], [1, 0, 0], [0, 0, 1]);

function make(first) {
  parts = [];
  const n = first ? 16 : 10;
  // the tail cap: rubber, its click button at the back (the thumb presses it)
  put("rubber", S.cyl(at(-3.2), 0.86, 0, 0.85, { n, bevel: 0.15 }));
  put("rubber", S.cyl(at(TAIL_X), 0.42, 0, 0.36, { n: first ? 10 : 6, r1: 0.48 }));
  // the body, knurled where the hand holds it: a ring of the dark metal every half unit
  put("metal", S.cyl(at(-2.35), 0.78, 0, 8.45, { n }));
  const rings = first ? 11 : 5;
  for (let i = 0; i < rings; i++) put("dark", S.cyl(at(-1.9 + i * (first ? 0.5 : 1.1)), 0.84, 0, 0.24, { n }));
  // the head: a cone out to the wide part, the wide part with its grip rings, the bright bezel round the lens
  put("metal", S.cyl(at(6.1), 0.78, 0, 1.2, { n, r1: 1.14 }));
  put("metal", S.cyl(at(7.3), 1.16, 0, 1.95, { n }));
  if (first) for (const x of [7.6, 8.05, 8.5]) put("dark", S.cyl(at(x), 1.22, 0, 0.22, { n }));
  put("chrome", S.cyl(at(9.25), 1.26, 0, 0.33, { n, bevel: 0.1 }));
  // the lens (glass, standing a little out of the bezel, which shows round it as a bright ring) and the bulb in its middle, glowing
  put("glass", S.cyl(at(9.5), 1.04, 0, 0.12, { n }));
  put("bulb", S.cyl(at(9.5), 0.42, 0, LENS_X - 9.5, { n: first ? 12 : 8 }));
  return parts;
}
const madeFirst = make(true), madeThird = make(false);

// ---- the paints, each in its own place of the picture; a face is laid on it along its main axis, at D texels a unit
const { fbm, noise, mix, times, step } = W;
const wear = (a, b, s) => 1 - 0.18 * step(0.5, 0.8, fbm(a * 0.6, b * 1.2, s + 70, 3)) - 0.06 * (fbm(a * 4, b * 4, s + 72, 2) - 0.5);
const PAINTS = {
  // dark blue-grey anodised metal, fine lines across the body (it is turned on a lathe), lighter where it is worn
  metal: (a, b) => {
    const line = 0.9 + 0.1 * Math.sin(a * 22);
    const worn = step(0.7, 0.85, fbm(a * 1.5, b * 3, 3, 3));
    return times(mix([0.3, 0.32, 0.36], [0.5, 0.52, 0.55], worn * 0.3), line * (0.92 + 0.1 * fbm(a * 5, b * 5, 4, 2)) * wear(a, b, 3));
  },
  dark: (a, b) => times([0.09, 0.095, 0.1], (0.85 + 0.3 * fbm(a * 6, b * 6, 5, 2)) * wear(a, b, 5)),
  rubber: (a, b) => times([0.07, 0.07, 0.07], (Math.sin(b * 9) > 0.6 ? 0.7 : 1) * (0.8 + 0.4 * fbm(a * 9, b * 9, 21, 2))),
  chrome: (a, b) => mix([0.55, 0.56, 0.58], [0.85, 0.86, 0.88], fbm(a * 2, b * 2, 13, 3)),
  glass: (a, b) => mix([0.22, 0.28, 0.33], [0.5, 0.58, 0.64], step(0.45, 0.75, fbm(a * 1.2, b * 1.2, 17, 2))),
  // the bulb: warm white, brightest in the middle of its picture
  bulb: (a, b) => mix([1, 0.93, 0.72], [1, 1, 0.95], fbm(a * 3, b * 3, 41, 2)),
};
const GLOWS = ["bulb"];
const MAIN = Object.keys(PAINTS).filter((k) => !GLOWS.includes(k));
// places: the main picture 256 x 256 in eight of 128 x 64; the glow picture 64 x 64 in one
const SHEETS = { main: { size: 256, w: 128, h: 64, cols: 2, D: 8, names: MAIN }, glow: { size: 64, w: 64, h: 64, cols: 1, D: 4, names: GLOWS } };
const sheetOf = (paint) => (GLOWS.includes(paint) ? "glow" : "main");

const vParts = madeFirst.map((p) => ({ ...p, tris: p.tris.map((t) => t.map((c) => ({ p: c.p }))) }));
const pParts = madeThird.map((p) => ({ ...p, tris: p.tris.map((t) => t.map((c) => ({ p: c.p }))) }));
const pts = vParts.flatMap((p) => p.tris.flat().map((c) => c.p));
const lo = [0, 1, 2].map((k) => Math.min(...pts.map((p) => p[k]))), hi = [0, 1, 2].map((k) => Math.max(...pts.map((p) => p[k])));
const axesOf = (nrm) => { const a = nrm.map(Math.abs), k = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2; return [[1, 2], [0, 2], [0, 1]][k]; };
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
  const nrm = S.cross(S.sub(t[1].p, t[0].p), S.sub(t[2].p, t[0].p)), [a, b] = axesOf(nrm);
  const span = [hi[a] - lo[a], hi[b] - lo[b]], fitA = Math.min(sh.D, (sh.w - 1) / span[0]), fitB = Math.min(sh.D, (sh.h - 1) / span[1]);
  return t.map((c) => ({ p: c.p, uv: [(ox + 0.5 + (c.p[a] - lo[a]) * fitA) / sh.size, (oy + 0.5 + (hi[b] - c.p[b]) * fitB) / sh.size] }));
};
// one part for each paint, as the builder wants them
const partsOf = (list) => {
  const merged = new Map();
  for (const p of list) {
    if (!merged.has(p.paint)) merged.set(p.paint, { name: `FL_${p.paint}`, texture: sheetOf(p.paint), tris: [] });
    merged.get(p.paint).tris.push(...p.tris.map((t) => uvOf(p.paint, t)));
  }
  return [...merged.values()];
};
const round = (v) => Math.round(v * 1e5) / 1e5;
const tidy = (json) => JSON.stringify(json, (k, v) => (typeof v === "number" ? round(v) : v));
const torch = { lens: [LENS_X, 0, 0], tail: TAIL_X, first: partsOf(vParts), third: partsOf(pParts) };
mkdirSync(SRC, { recursive: true });
writeFileSync(join(SRC, "torch.json"), tidy(torch));
function rgbaOf(rgb, side) { const out = new Uint8Array(side * side * 4); for (let i = 0; i < side * side; i++) { out.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); out[i * 4 + 3] = 255; } return out; }
writeFileSync(join(SRC, "flashlight.png"), K.png(256, 256, rgbaOf(rgbOf.main, 256)));
writeFileSync(join(SRC, "flashlight_glow.png"), K.png(64, 64, rgbaOf(rgbOf.glow, 64)));

// ---- the torch alone, four views (the first-person model, its two pictures)
const tex = (key, flags) => ({ ...K.indexed({ width: SHEETS[key].size, height: SHEETS[key].size, rgb: rgbOf[key] }, `fl_${key}.bmp`), flags });
const textures = { main: tex("main", 0), glow: tex("glow", 4) };
const meshes = ["main", "glow"].map((key) => ({ texture: textures[key], tris: torch.first.filter((p) => p.texture === key).flatMap((p) => p.tris) }));
const mdl = K.buildMdl({ name: "flashlight_design.mdl", bodyparts: [{ name: "torch", models: [{ name: "torch", meshes }] }], smooth: 40, quiet: true });
const views = [["left side", { view: "side", yaw: 0 }], ["three quarters, front", { view: "orbit", yaw: 32, pitch: 14 }], ["right side", { view: "side", yaw: 180 }], ["from behind, above", { view: "orbit", yaw: 212, pitch: 24 }]];
const shots = views.map(([, o]) => K.render(mdl, { ...o, width: 800, height: 420, background: [104, 100, 96] }));
const sheet = K.tile(shots, 2, views.map(([nm]) => nm));
writeFileSync(SHEET, K.png(sheet.width, sheet.height, sheet.rgba));
console.log(`${madeFirst.length} solids, ${meshes.reduce((s, m) => s + m.tris.length, 0)} triangles first person, ${torch.third.reduce((s, p) => s + p.tris.length, 0)} for others; ${(hi[0] - lo[0]).toFixed(1)} units long; ${SHEET}`);
