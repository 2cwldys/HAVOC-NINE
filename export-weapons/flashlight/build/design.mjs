// The ARP Flashlight (weapon 46), our own design: a plain Maglite-style torch, drawn with SMAK's solids and painted textures.
//   node export-weapons/flashlight/build/design.mjs [--sheet <png>]
// writes ../source/torch.json (the parts with their uv, two levels of detail: "first" for the v_ model, "third" for p_ and w_),
// flashlight.png (512 x 512), flashlight_glow.png (64 x 64, fullbright) and a sheet of four views of the torch alone (default
// ../source/design.png). models.mjs puts it in the hand.
//
// A heavy duty torch and nothing gun-like, with no name or logo on it: a ribbed black rubber tail cap with its click button at the
// back; a long body of matte black anodised aluminium with a faint sheen, worn to bare metal at its edges, diamond knurled where the
// hand holds it; a cone out to the wider head, smooth, with grip rings; a polished bezel, and under the glass a faceted silver
// reflector round a bulb that glows. Grime in the seams. (The mesh is the first design's; on 2026-12-16 only its pictures and
// their uv were made again.) Drawn in the torch's OWN space: the axis is +x, the lens at the +x end; the origin is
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
// ---- the pictures. The main one is 512 x 512, as the other h9 weapons' are, in four places:
//   the sides (rows 0 to 255): every face along the torch, wrapped round it. Across is the place along the axis (X0 to X1), down
//     the turn round it (from -PI - M to PI + M, so a face over the seam stays in one piece). It is painted by the place along the
//     axis, so both levels of detail use it: the tail cap, the knurled grip, the smooth body, the head and the bezel.
//   the front (columns 0 to 255, rows 256 to 511): the lens and the bezel's front, seen down the axis
//   the tail (256 to 383, rows 256 to 383): the tail cap's end and its click button
//   the ends (384 to 511, rows 256 to 383): the ends of the metal's steps and rings
// The bulb's own picture (64 x 64, fullbright) is laid on as before, along a face's main axis.
const { fbm, mix, times, step } = W;
const TAU = 2 * Math.PI;
const frac = (v) => v - Math.floor(v);
const wrap = (t) => ((t % TAU) + TAU) % TAU;
const near = (v, at, w) => Math.max(0, 1 - Math.abs(v - at) / w);
// noise that joins up round the torch (t in radians)
const ring = (x, t, sx, st, seed, oct = 3) => { const u = wrap(t), w = u / TAU; return (1 - w) * fbm(x * sx, u * st, seed, oct) + w * fbm(x * sx, (u - TAU) * st, seed, oct); };
const hash = (k) => frac(Math.sin(k * 127.1 + 311.7) * 43758.5453);

// the colours: black anodised aluminium (a very dark charcoal), the bare metal its wear shows, grime, rubber, polished chrome
const ANOD = [0.105, 0.108, 0.118], BARE = [0.6, 0.61, 0.63], GRIME = [0.035, 0.032, 0.03], RUBBER = [0.055, 0.055, 0.058];
const chromeOf = (k) => { const v = Math.max(0.3, Math.min(1, k)); return [v * 0.97, v * 0.98, v]; };

// where things are along the axis (the solids above)
const BUTTON = -3.2, TAILEND = -2.35, KNURL0 = -2.08, KNURL1 = 3.48, CONE = 6.1, HEAD = 7.3, BEZEL = 9.25;
// the diamond knurling: two sets of grooves crossing at 45 degrees on the grip, KN diamonds round it
const KN = 14, KR = 0.8, KP = (TAU * KR) / KN;

// the anodised finish: a faint sheen (fine lathe lines and a soft cloud), patches of wear near an edge
function anodised(x, t, edge) {
  const sheen = 0.94 + 0.05 * Math.sin(x * 95) * Math.sin(x * 7.3) + 0.12 * (ring(x, t, 1.4, 1.6, 3) - 0.5);
  let c = times(ANOD, sheen);
  const worn = edge * step(0.42, 0.62, ring(x, t, 5, 4, 9, 3));
  c = mix(c, BARE, worn * 0.85);
  // a few faint scuffs along the body
  const scuff = step(0.78, 0.86, ring(x * 0.35, t, 2, 9, 31, 2)) * step(0.6, 0.7, ring(x, t, 9, 1.5, 33, 2));
  return mix(c, times(BARE, 0.55), scuff * 0.35);
}
function knurl(x, t) {
  const s = t * KR, g1 = frac((x + s) / KP), g2 = frac((x - s) / KP);
  const t1 = 1 - Math.abs(2 * g1 - 1), t2 = 1 - Math.abs(2 * g2 - 1), h = Math.min(t1, t2);
  // each diamond is a little pyramid: its four faces lit from the lens's side and above
  const face = t1 < t2 ? (g1 < 0.5 ? 1.35 : 0.72) : (g2 < 0.5 ? 1.05 : 0.85);
  let c = times(ANOD, face * (0.95 + 0.1 * (ring(x, t, 3, 3, 5) - 0.5)));
  c = mix(c, BARE, step(0.62, 0.92, h) * (0.25 + 0.55 * step(0.35, 0.65, ring(x, t, 2.5, 2.5, 7))));   // the tips worn bright
  return mix(c, GRIME, (1 - step(0.06, 0.22, h)) * 0.85);                                             // grime in the grooves
}
function side(x, t) {
  if (x < BUTTON) return times(RUBBER, 1.5 + 0.2 * (ring(x, t, 6, 6, 21) - 0.5));                       // the click button
  if (x < TAILEND) {                                                                                  // the rubber tail cap, ribbed
    const rib = 0.5 + 0.5 * Math.cos(t * 18), lip = near(x, BUTTON, 0.12) + near(x, TAILEND, 0.1);
    const c = times(RUBBER, (0.78 + 0.4 * rib) * (0.9 + 0.2 * ring(x, t, 8, 8, 23)));
    return mix(c, [0.13, 0.13, 0.13], Math.min(1, lip) * 0.6);
  }
  if (x >= BEZEL) {                                                                                   // the polished bezel
    const k = 0.66 + 0.24 * Math.cos(t * 2 + 0.6) + 0.18 * Math.cos((x - BEZEL) * 18) + 0.06 * (fbm(x * 30, t * 6, 13, 2) - 0.5);
    return mix(chromeOf(k), GRIME, near(x, BEZEL, 0.035) * 0.9);
  }
  // the metal: edges worn, grime where parts meet (the tail cap's thread, the bezel), the knurl on the grip
  const edge = Math.max(near(x, TAILEND, 0.16), near(x, HEAD, 0.12), near(x, BEZEL, 0.14), near(x, CONE, 0.08) * 0.5);
  let c;
  if (x > KNURL0 + 0.1 && x < KNURL1 - 0.1) c = knurl(x, t);
  else c = anodised(x, t, edge);
  // the plain bands each side of the knurl, a groove at its ends
  c = mix(c, GRIME, Math.max(near(x, KNURL0 + 0.1, 0.03), near(x, KNURL1 - 0.1, 0.03)) * 0.8);
  return mix(c, GRIME, Math.max(near(x, TAILEND, 0.04), near(x, BEZEL, 0.05)) * 0.8);
}
// the front, seen down the axis (y right, z up, r out from the middle): a faceted silver reflector under the glass, the bulb's
// socket in its middle, the glass's dark edge, the bezel's polished front round it
function front(y, z) {
  const r = Math.hypot(y, z), a = wrap(Math.atan2(z, y));
  if (r > 1.04) {
    const k = 0.72 + 0.2 * Math.cos(a * 2 - 0.8) + 0.16 * near(r, 1.2, 0.08) - 0.35 * near(r, 1.05, 0.025);
    return chromeOf(k);
  }
  if (r < 0.45) return mix([0.62, 0.6, 0.55], [0.16, 0.15, 0.14], step(0.3, 0.44, r));
  const n = 12, f = a / (TAU / n), k = Math.floor(f), local = frac(f);
  let v = (0.5 + 0.42 * (1 - r / 1.04)) * (0.8 + 0.3 * hash(k) + 0.14 * (local - 0.5)) * (0.92 + 0.08 * Math.cos(r * 70));
  v *= 1 - 0.35 * (1 - step(0.015, 0.06, Math.min(local, 1 - local)));                           // the line between two facets
  let c = mix([v, v, v * 1.03], [0.24, 0.3, 0.34], 0.2);                                             // seen through the glass
  c = mix(c, [1, 1, 1], 0.7 * Math.exp(-(((y + 0.42) ** 2 + (z - 0.5) ** 2) / 0.03)));                 // a highlight on the glass
  c = mix(c, [1, 1, 1], 0.25 * Math.exp(-(((y - 0.5) ** 2 + (z + 0.35) ** 2) / 0.012)));
  return mix(c, GRIME, step(0.96, 1.03, r) * 0.9);                                                   // the glass's seal
}
// the tail cap's end: the rubber click button in the middle, rings round it
function tail(y, z) {
  const r = Math.hypot(y, z);
  if (r < 0.48) return times(RUBBER, 1.55 + 0.6 * (1 - r / 0.48) ** 2 - 0.5 * near(r, 0.3, 0.03) + 0.15 * (fbm(y * 12, z * 12, 25, 2) - 0.5));
  const c = times(RUBBER, (0.95 - 0.35 * near(r, 0.62, 0.03) - 0.35 * near(r, 0.74, 0.03)) * (0.85 + 0.3 * fbm(y * 10, z * 10, 27, 2)));
  return mix(c, [0.14, 0.14, 0.14], step(0.78, 0.9, r) * 0.5);
}
// the ends of the metal's steps and rings: anodised, worn at the edges
function ends(y, z) {
  const r = Math.hypot(y, z), a = Math.atan2(z, y);
  const c = times(ANOD, 0.9 + 0.2 * fbm(y * 6, z * 6, 29, 2));
  return mix(c, BARE, 0.35 * step(0.5, 0.7, ring(r * 3, a, 4, 3, 35, 2)));
}

const SIZE = 512, SS = 3;                         // the main picture's side, and samples a texel each way
const X0 = -3.62, X1 = 9.72, M = 0.7;
const PLACES = {
  side: { ox: 0, oy: 0, w: 512, h: 256 },
  front: { cx: 128, cy: 384, half: 128, R: 1.3, paint: front },
  tail: { cx: 320, cy: 320, half: 64, R: 0.92, paint: tail },
  ends: { cx: 448, cy: 320, half: 64, R: 1.3, paint: ends },
};
const capOf = { glass: "front", chrome: "front", rubber: "tail", metal: "ends", dark: "ends" };
const sideUV = (x, t) => [PLACES.side.ox + 0.5 + ((x - X0) / (X1 - X0)) * (PLACES.side.w - 1), PLACES.side.oy + 0.5 + ((t + Math.PI + M) / (TAU + 2 * M)) * (PLACES.side.h - 1)];
const capUV = (pl, y, z) => [pl.cx + (y / pl.R) * (pl.half - 1), pl.cy - (z / pl.R) * (pl.half - 1)];

// the bulb's picture, as before
const bulb = (a, b) => mix([1, 0.93, 0.72], [1, 1, 0.95], fbm(a * 3, b * 3, 41, 2));
const GLOWS = ["bulb"];
const SHEETS = { main: { size: SIZE }, glow: { size: 64, w: 64, h: 64, D: 4 } };
const sheetOf = (paint) => (GLOWS.includes(paint) ? "glow" : "main");

const vParts = madeFirst.map((p) => ({ ...p, tris: p.tris.map((t) => t.map((c) => ({ p: c.p }))) }));
const pParts = madeThird.map((p) => ({ ...p, tris: p.tris.map((t) => t.map((c) => ({ p: c.p }))) }));
const pts = vParts.flatMap((p) => p.tris.flat().map((c) => c.p));
const lo = [0, 1, 2].map((k) => Math.min(...pts.map((p) => p[k]))), hi = [0, 1, 2].map((k) => Math.max(...pts.map((p) => p[k])));
const axesOf = (nrm) => { const a = nrm.map(Math.abs), k = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2; return [[1, 2], [0, 2], [0, 1]][k]; };
const toByte = (v) => Math.max(0, Math.min(255, Math.round(v * 255)));
const rgbOf = {};
{
  const rgb = new Uint8Array(SIZE * SIZE * 3);
  const put = (col, row, paint, at) => {
    const acc = [0, 0, 0];
    for (let i = 0; i < SS; i++) for (let j = 0; j < SS; j++) {
      const c = paint(...at(col + (i + 0.5) / SS, row + (j + 0.5) / SS));
      acc[0] += c[0]; acc[1] += c[1]; acc[2] += c[2];
    }
    for (let k = 0; k < 3; k++) rgb[(row * SIZE + col) * 3 + k] = toByte(acc[k] / (SS * SS));
  };
  // what is left over: the anodised black
  for (let i = 0; i < SIZE * SIZE; i++) rgb.set(ANOD.map(toByte), i * 3);
  const sd = PLACES.side;
  for (let row = sd.oy; row < sd.oy + sd.h; row++) for (let col = sd.ox; col < sd.ox + sd.w; col++)
    put(col, row, side, (u, v) => [X0 + ((u - sd.ox - 0.5) / (sd.w - 1)) * (X1 - X0), ((v - sd.oy - 0.5) / (sd.h - 1)) * (TAU + 2 * M) - Math.PI - M]);
  for (const name of ["front", "tail", "ends"]) {
    const pl = PLACES[name];
    for (let row = pl.cy - pl.half; row < pl.cy + pl.half; row++) for (let col = pl.cx - pl.half; col < pl.cx + pl.half; col++)
      put(col, row, pl.paint, (u, v) => [((u - pl.cx) / (pl.half - 1)) * pl.R, (-(v - pl.cy) / (pl.half - 1)) * pl.R]);
  }
  rgbOf.main = rgb;
}
{
  const sh = SHEETS.glow, rgb = new Uint8Array(sh.size * sh.size * 3);
  for (let y = 0; y < sh.h; y++) for (let x = 0; x < sh.w; x++) {
    const c = bulb(x / sh.D, y / sh.D);
    for (let k = 0; k < 3; k++) rgb[(y * sh.size + x) * 3 + k] = toByte(c[k]);
  }
  rgbOf.glow = rgb;
}
// a face's corners in its paint's place: a face along the torch wrapped round it, a face across it (an end) seen down the axis,
// the bulb laid along its main axis
const uvOf = (paint, t) => {
  if (sheetOf(paint) === "glow") {
    const sh = SHEETS.glow;
    const nrm = S.cross(S.sub(t[1].p, t[0].p), S.sub(t[2].p, t[0].p)), [a, b] = axesOf(nrm);
    const span = [hi[a] - lo[a], hi[b] - lo[b]], fitA = Math.min(sh.D, (sh.w - 1) / span[0]), fitB = Math.min(sh.D, (sh.h - 1) / span[1]);
    return t.map((c) => ({ p: c.p, uv: [(0.5 + (c.p[a] - lo[a]) * fitA) / sh.size, (0.5 + (hi[b] - c.p[b]) * fitB) / sh.size] }));
  }
  const nrm = S.cross(S.sub(t[1].p, t[0].p), S.sub(t[2].p, t[0].p)), len = Math.hypot(...nrm);
  if (Math.abs(nrm[0]) > 0.7 * len) {
    const pl = PLACES[capOf[paint]];
    return t.map((c) => ({ p: c.p, uv: capUV(pl, c.p[1], c.p[2]).map((v) => v / SIZE) }));
  }
  // round the axis: each corner's turn kept within half a turn of the face's middle, so a face over the seam is not torn
  const mid = [0, 1, 2].map((k) => (t[0].p[k] + t[1].p[k] + t[2].p[k]) / 3), tm = Math.atan2(mid[2], mid[1]);
  return t.map((c) => {
    let th = Math.atan2(c.p[2], c.p[1]);
    while (th - tm > Math.PI) th -= TAU;
    while (th - tm < -Math.PI) th += TAU;
    return { p: c.p, uv: sideUV(c.p[0], th).map((v) => v / SIZE) };
  });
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
writeFileSync(join(SRC, "flashlight.png"), K.png(SIZE, SIZE, rgbaOf(rgbOf.main, SIZE)));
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
