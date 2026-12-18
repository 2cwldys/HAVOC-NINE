// The construction kit (weapon 48, Strategy's field planner), our own design, drawn with SMAK's solids and painted textures in the MP5K's
// first-person space (the donor: its hands, bones and animations stay; ../../smartpistol/build/smartgun.mjs builds the models from
// what this writes).
//   node export-weapons/buildkit/build/design.mjs [--sheet <png>]
// writes ../source/v_gun.json and p_gun.json (the parts, each on its donor bone, with its uv), buildkit.png (512 x 512) and
// buildkit_glow.png (256 x 256, fullbright), and a sheet of four views of the kit alone (default ../source/design.png).
//
// A rugged builder's field planner, HAVOC 9's own: a flat olive polymer case with orange rubber bumpers on its corners, held in two
// hands by a rubber pistol grip under the right and an upright handle under the front for the left. On its top, tilted toward the
// holder's eye, a bezel with a small screen that glows a cyan site plan (a grid, plots and a footprint being placed); on its left a
// keypad and three status lights; on its front a projector lens in a hood, cyan, which throws the plan onto the ground (the
// placement ghost). The third person's has a stub antenna with a red lamp. Nothing copies a real product or another game. Drawn in the
// donor's frame (x forward, y left, z up), y measured from the MP5K's bore (Y0) and laid in by SHIFT.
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

// ---- into the MP5K's space: its bore is at y -6.18 (its muzzle attachment, 21.2 -6.18 -5.09)
const SHIFT = [0, -6.15, 0];
const toV = (p) => [p[0] + SHIFT[0], p[1] + SHIFT[1], p[2] + SHIFT[2]];

let parts = [], FIRST = false;
const put = (paint, bone, ...solids) => { for (const s of solids) parts.push({ paint, bone, tris: S.trisOf(s) }); };
const P = (at, z = [0, 0, 1], x = [1, 0, 0]) => S.place(at, z, x);
const fwd = (x, y, z) => P([x, y, z], [1, 0, 0], [0, 0, 1]);
const across = (x, y, z) => P([x, y, z], [0, 1, 0], [1, 0, 0]);
const B = (x0, y0, z0, x1, y1, z1, o = {}) => S.box(P([(x0 + x1) / 2, (y0 + y1) / 2, z0]), x1 - x0, y1 - y0, z1 - z0, { foot: true, ...o });
const G = "mp5"; // the MP5K's gun bone: everything rides it
const LZ = -5.1;  // the lens's height
// the screen faces the holder's eye: up, back and to his side (the eye is at the origin, the kit low on his right)
const NORMAL = S.unit([-0.3, 0.42, 0.86]);
const SCREEN_AT = [13.4, 0.15, -3.1];

function make(first) {
parts = []; FIRST = first;
// the case and its rubber bumpers, a deep one at the front and a thin one at the back (not in first person: it would fill
// the corner of the screen)
put("case", G, B(6.4, -2.1, -6.6, 21.0, 2.1, -3.6, { bevel: 0.35, cut: 0.3 }));
put("rubber", G, B(19.8, -2.35, -6.85, 21.3, 2.35, -3.35, { bevel: 0.25, cut: 0.4 }));
if (!FIRST) put("rubber", G, B(6.1, -2.3, -6.8, 7.0, 2.3, -3.5, { bevel: 0.2, cut: 0.35 }));
put("hazard", G, B(21.25, -1.7, -6.55, 21.4, 1.7, -6.0));
// the bezel on top, tilted to the eye, deep enough to stand in the case, and the screen in it
put("dark", G, S.box(S.place(SCREEN_AT, NORMAL, [1, 0, 0]), 10.2, 3.5, 2.0, { bevel: 0.2 }));
put("screen", G, S.box(S.place(S.add(SCREEN_AT, S.mul(NORMAL, 1.0)), NORMAL, [1, 0, 0]), 9.2, 2.9, 0.08));
// a sun hood along the bezel's far edge
put("rubber", G, S.box(S.place(S.add(S.add(SCREEN_AT, S.mul(NORMAL, 1.15)), [0, -1.75, -0.1]), NORMAL, [1, 0, 0]), 10.2, 0.35, 0.8));
// the left side: a keypad and three status lights; the right side: a latch
put("keys", G, B(8.0, 2.1, -6.0, 12.6, 2.22, -4.2));
for (let k = 0; k < 3; k++) put(k === 2 ? "lamp" : "led", G, S.cyl(across(14.0 + k * 0.8, 2.1, -4.5), 0.2, 0, 0.14, { n: 8 }));
put("dark", G, B(13.0, -2.25, -5.6, 15.0, -2.1, -4.6, { bevel: 0.05 }));
// the grips: a rubber pistol grip under the right hand with its trigger, an upright handle under the front for the left
put("grip", G, S.beam([10.3, 0, -6.4], [8.4, 0, -11.3], 1.6, 2.3, [0, 1, 0]));
put("dark", G, S.beam([8.4, 0, -11.3], [8.25, 0, -11.8], 1.9, 2.6, [0, 1, 0]));
put("dark", G, S.beam([11.3, 0, -6.7], [11.6, 0, -8.2], 0.45, 0.55, [0, 1, 0]));
put("grip", G, S.beam([18.9, 0, -6.5], [18.4, 0, -10.7], 1.5, 1.9, [0, 1, 0]));
put("dark", G, S.beam([18.4, 0, -10.7], [18.35, 0, -11.15], 1.8, 2.2, [0, 1, 0]));
// the projector: its hood and the lens
put("dark", G, S.cyl(fwd(20.9, 0, LZ), 1.3, 0, 1.0, { n: 14, bevel: 0.12 }));
put("dark", G, S.cyl(fwd(21.9, 0, LZ), 1.45, 0, 0.35, { n: 14, r1: 1.55 }));
put("lens", G, S.cyl(fwd(21.75, 0, LZ), 0.95, 0, 0.12, { n: 14 }));
// the third person's antenna with its lamp
if (!FIRST) {
  put("dark", G, S.tube([7.3, 1.7, -3.6], [7.0, 1.7, -0.6], 0.14, { n: 6 }));
  put("lamp", G, S.ball([7.0, 1.7, -0.45], 0.24, [0, 0, 1], { n: 6 }));
}
return parts;
}
const MUZZLE = toV([21.9, 0, LZ]);
const SCREEN = toV(S.add(SCREEN_AT, S.mul(NORMAL, 1.1)));
const madeFirst = make(true), madeThird = make(false);

// ---- the paints, each in its own place of the picture; a face is laid on it along its main axis
const { fbm, noise, steel, iron, mix, times, step } = W;
const grime = (a, b, s) => 1 - 0.3 * step(0.45, 0.75, fbm(a * 0.35, b * 0.9, s + 70, 3)) - 0.08 * (fbm(a * 3, b * 3, s + 72, 2) - 0.5);
const fract = (x) => x - Math.floor(x);
const PAINTS = {
  case: (a, b) => {
    const scuff = step(0.62, 0.8, fbm(a * 1.2, b * 2.0, 61, 4));
    return mix(times([0.27, 0.3, 0.2], grime(a, b, 61) * (0.88 + 0.24 * fbm(a * 7, b * 7, 62, 2))), [0.5, 0.5, 0.44], scuff * 0.5);
  },
  rubber: (a, b) => times([0.78, 0.33, 0.06], grime(a, b, 63) * (0.8 + 0.3 * fbm(a * 6, b * 6, 64, 2))),
  dark: (a, b) => times(iron(a, b, 0.9, 5, -0.08), grime(a, b, 5)),
  grip: (a, b) => times([0.14, 0.14, 0.13], (Math.sin(b * 14) > 0.55 ? 0.6 : 1) * (0.8 + 0.4 * fbm(a * 9, b * 9, 21, 2))),
  hazard: (a, b) => {
    const stripe = Math.floor((a + b) / 0.5) % 2 === 0;
    return times(stripe ? [0.85, 0.66, 0.08] : [0.08, 0.08, 0.08], 0.9 + 0.2 * fbm(a * 8, b * 8, 32, 2));
  },
  keys: (a, b) => {
    const kx = fract(a / 0.75), ky = fract(b / 0.6);
    return kx > 0.15 && kx < 0.85 && ky > 0.15 && ky < 0.85 ? times([0.62, 0.62, 0.58], 0.85 + 0.2 * noise(a * 9, b * 9, 66)) : [0.08, 0.08, 0.08];
  },
  // the site plan: a dark blue ground, a fine grid and a coarse one, a road, plots, and a footprint being placed (brighter)
  screen: (a, b) => {
    const g1 = Math.min(fract(a / 0.5), 1 - fract(a / 0.5), fract(b / 0.5), 1 - fract(b / 0.5)) < 0.06;
    const g2 = Math.min(fract(a / 2), 1 - fract(a / 2), fract(b / 2), 1 - fract(b / 2)) < 0.03;
    const plot = (x0, y0, x1, y1) => a > x0 && a < x1 && b > y0 && b < y1 && (a - x0 < 0.12 || x1 - a < 0.12 || b - y0 < 0.12 || y1 - b < 0.12);
    const ghost = (a > 9.5 && a < 11.6 && b > 1.2 && b < 2.8);
    let c = [0.02, 0.07, 0.14];
    if (g1) c = [0.05, 0.2, 0.3];
    if (g2) c = [0.1, 0.42, 0.55];
    if (Math.abs(b - 2.0 - 0.15 * a) < 0.18) c = [0.25, 0.55, 0.65];
    if (plot(1.5, 0.6, 4.0, 2.2) || plot(5.0, 2.6, 7.2, 3.6) || plot(13.0, 0.5, 15.0, 2.5)) c = [0.35, 0.95, 1];
    if (ghost) c = mix(c, [0.4, 1, 0.55], 0.75);
    return c;
  },
  lens: (a, b) => mix([0.55, 0.95, 1], [0.15, 0.6, 0.95], Math.min(1, Math.hypot(fract(a / 2) - 0.5, fract(b / 2) - 0.5) * 2)),
  led: (a, b) => mix([0.25, 1, 0.35], [0.6, 1, 0.6], noise(a * 5, b * 5, 51)),
  lamp: (a, b) => mix([1, 0.15, 0.08], [1, 0.5, 0.4], noise(a * 5, b * 5, 53)),
};
const GLOWS = ["screen", "lens", "led", "lamp"];
const MAIN = Object.keys(PAINTS).filter((n) => !GLOWS.includes(n));
// places: the main picture 512 x 512 in eight of 256 x 128; the glow picture 256 x 256 in four of 256 x 64 (the screen's plan whole)
const SHEETS = { main: { size: 512, w: 256, h: 128, cols: 2, D: 16, names: MAIN }, glow: { size: 256, w: 256, h: 64, cols: 1, D: 24, names: GLOWS } };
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
// the screen lies in its own plane: its corners take the plan whole, along the screen's own width and height
const SX = S.unit(S.orth([1, 0, 0], NORMAL)), SY = S.cross(NORMAL, SX);
const uvOf = (paint, t) => {
  const key = sheetOf(paint), sh = SHEETS[key], i = sh.names.indexOf(paint), ox = (i % sh.cols) * sh.w, oy = Math.floor(i / sh.cols) * sh.h;
  if (paint === "screen") {
    const c0 = toV(S.add(SCREEN_AT, S.mul(NORMAL, 1.0)));
    return t.map((c) => {
      const d = S.sub(c.p, c0), u = S.dot(d, SX) + 4.6, v = 1.45 - S.dot(d, SY);
      return { p: c.p, uv: [(ox + 0.5 + Math.max(0, u) * ((sh.w - 1) / 9.2)) / sh.size, (oy + 0.5 + Math.max(0, v) * ((sh.h - 1) / 2.9)) / sh.size] };
    });
  }
  const { lo, hi } = boxOfPaint[paint];
  const n = S.cross(S.sub(t[1].p, t[0].p), S.sub(t[2].p, t[0].p)), [a, b] = axesOf(n);
  const span = [Math.max(hi[a] - lo[a], 0.5), Math.max(hi[b] - lo[b], 0.5)], fitA = Math.min(sh.D, (sh.w - 1) / span[0]), fitB = Math.min(sh.D, (sh.h - 1) / span[1]);
  return t.map((c) => ({ p: c.p, uv: [(ox + 0.5 + (c.p[a] - lo[a]) * fitA) / sh.size, (oy + 0.5 + (hi[b] - c.p[b]) * fitB) / sh.size] }));
};
const partsOf = (list) => {
  const merged = new Map();
  for (const p of list) {
    const key = `${p.bone}|${p.paint}`;
    if (!merged.has(key)) merged.set(key, { name: `BK_${p.bone}_${p.paint}`, bone: p.bone, texture: sheetOf(p.paint), tris: [] });
    merged.get(key).tris.push(...p.tris.map((t) => uvOf(p.paint, t)));
  }
  return [...merged.values()];
};
const vJson = { parts: partsOf(vParts), muzzle: MUZZLE, screen: SCREEN }, json = { parts: partsOf(pParts), muzzle: MUZZLE, screen: SCREEN };
mkdirSync(SRC, { recursive: true });
writeFileSync(join(SRC, "v_gun.json"), JSON.stringify(vJson));
writeFileSync(join(SRC, "p_gun.json"), JSON.stringify(json));
writeFileSync(join(SRC, "buildkit.png"), K.png(SHEETS.main.size, SHEETS.main.size, rgbaOf(rgbOf.main, SHEETS.main.size)));
writeFileSync(join(SRC, "buildkit_glow.png"), K.png(SHEETS.glow.size, SHEETS.glow.size, rgbaOf(rgbOf.glow, SHEETS.glow.size)));
function rgbaOf(rgb, side) { const out = new Uint8Array(side * side * 4); for (let i = 0; i < side * side; i++) { out.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); out[i * 4 + 3] = 255; } return out; }

// ---- the kit alone, four views (one model, its two pictures)
const tex = (key, flags) => ({ ...K.indexed({ width: SHEETS[key].size, height: SHEETS[key].size, rgb: rgbOf[key] }, `bk_${key}.bmp`), flags });
const textures = { main: tex("main", 0), glow: tex("glow", 4) };
const meshes = ["main", "glow"].map((key) => ({ texture: textures[key], tris: json.parts.filter((p) => p.texture === key).flatMap((p) => p.tris) }));
const mdl = K.buildMdl({ name: "buildkit_design.mdl", bodyparts: [{ name: "gun", models: [{ name: "gun", meshes }] }], smooth: 50, quiet: true });
const views = [["left side", { view: "side", yaw: 0 }], ["three quarters, front", { view: "orbit", yaw: 32, pitch: 14 }], ["right side", { view: "side", yaw: 180 }], ["from behind, above", { view: "orbit", yaw: 212, pitch: 34 }]];
const shots = views.map(([, o]) => K.render(mdl, { ...o, width: 800, height: 420, background: [104, 100, 96] }));
const sheet = K.tile(shots, 2, views.map(([n]) => n));
writeFileSync(SHEET, K.png(sheet.width, sheet.height, sheet.rgba));
console.log(`${madeThird.length} solids (${madeFirst.length} first person), ${json.parts.length} parts, ${meshes.reduce((s, m) => s + m.tris.length, 0)} triangles, ${(hi[0] - lo[0]).toFixed(1)} units long in the MP5K's space; ${SHEET}`);
