// The medpack (weapon 49, Strategy's Medic tool), our own design, drawn with SMAK's solids and painted textures in the Glock-18's
// first-person space (the donor: its hands, bones and animations stay; ../../smartpistol/build/smartgun.mjs builds the models from
// what this writes).
//   node export-weapons/medpack/build/design.mjs [--sheet <png>]
// writes ../source/v_gun.json and p_gun.json (the parts, each on its donor bone, with its uv), medpack.png (512 x 512) and
// medpack_glow.png (256 x 256, fullbright), and a sheet of four views of the medpack alone (default ../source/design.png).
//
// A compact high-tech field medkit, HAVOC 9's own: a hard case of off-white polymer on a graphite frame, held in one hand by a rubber
// pistol grip under it. On its top, toward the holder's eye, a slim display with a green pulse line and three charge pips; along its
// left side a window on a green nanogel vial; on its left flank, behind the vial, a green plus in a dark hexagon (a plus, not a red
// cross: the red cross is a protected emblem, and green reads as healing in HAVOC 9). At the front a graphite collar with a soft green
// emitter ring and a short chrome injector nozzle, where the heal beam leaves it. A latch and three spare capsules on the right side,
// a small carry loop at the back in third person. Nothing copies a real product or another game. Drawn in the donor's frame (x
// forward, y left, z up), y measured from the Glock-18's bore (its muzzle attachment at y -5.63, z -2.88) and laid in by SHIFT.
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

// ---- into the Glock-18's space: its bore is at y -5.63
const SHIFT = [0, -5.63, 0];
const toV = (p) => [p[0] + SHIFT[0], p[1] + SHIFT[1], p[2] + SHIFT[2]];

let parts = [], FIRST = false;
const put = (paint, bone, ...solids) => { for (const s of solids) parts.push({ paint, bone, tris: S.trisOf(s) }); };
const P = (at, z = [0, 0, 1], x = [1, 0, 0]) => S.place(at, z, x);
const fwd = (x, y, z) => P([x, y, z], [1, 0, 0], [0, 0, 1]);
const side = (x, y, z, s = 1) => P([x, y, z], [0, s, 0], [1, 0, 0]);
const B = (x0, y0, z0, x1, y1, z1, o = {}) => S.box(P([(x0 + x1) / 2, (y0 + y1) / 2, z0]), x1 - x0, y1 - y0, z1 - z0, { foot: true, ...o });
const G = "pistolaz"; // the Glock-18's gun bone: everything rides it
const EZ = -2.75;     // the emitter's height (the case's middle)
const CASE = { x0: 7.4, x1: 16.6, y: 1.3, z0: -4.25, z1: -1.25 };

function make(first) {
parts = []; FIRST = first;
const c = CASE;
// the hard case, off-white, its edges rounded; the graphite frame round its foot, and in third person a graphite cap at its back
put("shell", G, B(c.x0, -c.y, c.z0 + 0.45, c.x1, c.y, c.z1, { bevel: 0.4, cut: 0.35 }));
put("frame", G, B(c.x0 - 0.12, -c.y - 0.1, c.z0, c.x1 + 0.08, c.y + 0.1, c.z0 + 0.85, { bevelFoot: 0.25, cut: 0.4 }));
// graphite corner bumpers round both ends (thin at the back in first person, where it is nearest the eye)
// (not at the back in first person: it is nearest the eye there, and the back panel's status screen shows instead)
if (!FIRST) put("frame", G, B(c.x0 - 0.3, -c.y - 0.08, c.z0 + 0.3, c.x0 + 0.5, c.y + 0.08, c.z1 + 0.05, { bevel: 0.15, cut: 0.3 }));
// the back panel: a dark bezel and a status screen facing the holder (three charge bars and a plus)
put("frame", G, B(c.x0 - 0.1, -1.0, -3.75, c.x0 + 0.05, 1.0, -1.55));
// the screen itself: in third person a fixed picture (four bars); in first person it is the bodypart "medpack_status" that
// models.mjs adds, ten pictures of the charges and the cooldown that the client picks from (cl_dll\h9_medpack_fx.cpp)
if (!FIRST) put("rear", G, B(c.x0 - 0.14, -0.82, -3.58, c.x0 - 0.1, 0.82, -1.72));
put("frame", G, B(c.x1 - 0.55, -c.y - 0.08, c.z0 + 0.3, c.x1 + 0.02, c.y + 0.08, c.z1 + 0.05, { bevel: 0.15, cut: 0.3 }));
// a folded carry handle on top, behind the display: two hinge blocks and the grip bar between them
put("frame", G, B(7.85, -0.95, c.z1 - 0.05, 8.5, -0.55, c.z1 + 0.32, { bevel: 0.08 }), B(7.85, 0.55, c.z1 - 0.05, 8.5, 0.95, c.z1 + 0.32, { bevel: 0.08 }));
put("grip", G, B(7.95, -0.6, c.z1 + 0.12, 8.4, 0.6, c.z1 + 0.38, { bevel: 0.06 }));
// the display on top, in a dark bezel, toward the eye
put("frame", G, B(9.2, -0.85, c.z1 - 0.05, 14.4, 0.85, c.z1 + 0.22, { bevel: 0.1 }));
put("screen", G, B(9.45, -0.66, c.z1 + 0.22, 14.15, 0.66, c.z1 + 0.25));
// the left side: a dark window frame and the green vial in it; the green plus in a hexagon behind it
put("frame", G, B(11.2, c.y - 0.05, -3.45, 15.7, c.y + 0.1, -2.0, { bevel: 0.05 }));
put("vial", G, S.cyl(fwd(11.4, c.y + 0.04, -2.72), 0.52, 0, 3.9, { n: 10 }));
put("chrome", G, S.cyl(fwd(11.25, c.y + 0.04, -2.72), 0.58, 0, 0.22, { n: 10 }), S.cyl(fwd(15.2, c.y + 0.04, -2.72), 0.58, 0, 0.22, { n: 10 }));
put("frame", G, S.cyl(side(9.35, c.y - 0.02, -2.72), 1.05, 0, 0.11, { n: 6 }));
put("emblem", G, B(8.6, c.y + 0.09, -3.47, 10.1, c.y + 0.12, -1.97));
// the right side: the plus again (behind the latch), a latch and, in third person, three spare capsules in a clip
put("frame", G, S.cyl(side(9.35, -c.y + 0.02, -2.72, -1), 1.05, 0, 0.11, { n: 6 }));
put("emblem", G, B(8.6, -c.y - 0.12, -3.47, 10.1, -c.y - 0.09, -1.97));
put("frame", G, B(14.3, -c.y - 0.1, -3.4, 15.4, -c.y, -2.1, { bevel: 0.05 }));
if (!FIRST) {
  for (let k = 0; k < 3; k++) put("vial", G, S.cyl(fwd(10.9, -c.y - 0.3, -3.4 + k * 0.55), 0.21, 0, 2.6, { n: 6 }));
  put("frame", G, B(11.25, -c.y - 0.5, -3.7, 11.8, -c.y, -1.95), B(12.75, -c.y - 0.5, -3.7, 13.3, -c.y, -1.95));
  // a status lamp on the back cap
  put("led", G, S.cyl(side(c.x0 - 0.3, 0, c.z1 - 0.5, -1), 0.16, -0.08, 0.08, { n: 6 }));
}
// the pistol grip under the case, rubber, with its green trigger
put("grip", G, S.beam([9.9, 0, c.z0 + 0.1], [8.55, 0, -9.2], 1.3, 2.05, [0, 1, 0], { bevel: 0.12 }));
put("frame", G, S.beam([8.55, 0, -9.2], [8.45, 0, -9.55], 1.45, 2.25, [0, 1, 0]));
put("trigger", G, S.beam([10.85, 0, c.z0 - 0.05], [10.75, 0, c.z0 - 1.2], 0.42, 0.5, [0, 1, 0]));
// the emitter: a graphite collar, the green ring and the chrome injector nozzle
put("frame", G, S.cyl(fwd(c.x1 - 0.1, 0, EZ), 1.4, 0, 0.95, { n: 12, bevel: 0.14, r1: 1.22 }));
put("ring", G, S.cyl(fwd(c.x1 + 0.85, 0, EZ), 1.12, 0, 0.14, { n: 16 }));
// three green vents round the collar, so its glow reads from the side and from behind
for (let k = 0; k < 3; k++) {
  const a = Math.PI / 2 + (k * 2 * Math.PI) / 3;
  put("ring", G, B(c.x1 + 0.05, Math.cos(a) * 1.25 - 0.18, EZ + Math.sin(a) * 1.25 - 0.18, c.x1 + 0.7, Math.cos(a) * 1.25 + 0.18, EZ + Math.sin(a) * 1.25 + 0.18));
}
put("frame", G, S.cyl(fwd(c.x1 + 0.9, 0, EZ), 0.55, 0, 0.28, { n: 10 }));
put("chrome", G, S.cyl(fwd(c.x1 + 1.12, 0, EZ), 0.32, 0, 1.45, { n: 8, r1: 0.2 }));
put("ring", G, S.cyl(fwd(c.x1 + 2.57, 0, EZ), 0.18, 0, 0.1, { n: 8 }));
return parts;
}
const MUZZLE = toV([CASE.x1 + 2.67, 0, EZ]);
const SCREEN = toV([11.8, 0, CASE.z1 + 0.25]);
const madeFirst = make(true), madeThird = make(false);

// ---- the paints, each in its own place of the picture; a face is laid on it along its main axis
const { fbm, noise, mix, times, step } = W;
const grime = (a, b, s) => 1 - 0.22 * step(0.5, 0.8, fbm(a * 0.4, b * 0.9, s + 70, 3)) - 0.06 * (fbm(a * 3, b * 3, s + 72, 2) - 0.5);
const fract = (x) => x - Math.floor(x);
const GREEN = [0.25, 1, 0.55];
const PAINTS = {
  // off-white polymer with a faint fleck, scuffs a touch darker, and a thin green pin line along its length
  shell: (a, b) => {
    let col = times([0.86, 0.88, 0.85], grime(a, b, 11) * (0.95 + 0.08 * fbm(a * 9, b * 9, 12, 2)));
    // panel seams across the case and two screws by each, a green accent band along it with a darker edge
    for (const x of [2.4, 6.9]) {
      if (Math.abs(a - x) < 0.04) col = times(col, 0.55);
      for (const y of [0.45, 2.1]) if (Math.hypot(a - x - 0.3, b - y) < 0.09) col = [0.4, 0.42, 0.42];
    }
    if (Math.abs(b - 1.05) < 0.11) col = [0.16, 0.6, 0.34];
    if (Math.abs(Math.abs(b - 1.05) - 0.13) < 0.025) col = [0.08, 0.3, 0.17];
    // a stencilled row of small ticks (a scale) near the back on the band's line
    if (a > 0.6 && a < 1.9 && Math.abs(b - 1.55) < 0.1 && (a * 6) % 1 < 0.35) col = [0.25, 0.27, 0.27];
    return col;
  },
  frame: (a, b) => times([0.15, 0.16, 0.17], grime(a, b, 5) * (0.85 + 0.3 * fbm(a * 7, b * 7, 6, 2))),
  grip: (a, b) => times([0.12, 0.13, 0.12], (Math.sin(b * 16) > 0.5 ? 0.62 : 1) * (0.82 + 0.36 * fbm(a * 9, b * 9, 21, 2))),
  chrome: (a, b) => times([0.72, 0.76, 0.8], 0.82 + 0.3 * fbm(a * 4, b * 14, 9, 2)),
  trigger: (a, b) => times([0.2, 0.62, 0.38], 0.85 + 0.2 * fbm(a * 9, b * 9, 23, 2)),
  // the display: a dark green glass, a pulse line, and three charge pips at its right
  screen: (a, b) => {
    let col = [0.01, 0.06, 0.04];
    if (Math.min(fract(a / 0.5), 1 - fract(a / 0.5)) < 0.04 || Math.min(fract(b / 0.5), 1 - fract(b / 0.5)) < 0.04) col = [0.03, 0.14, 0.08];
    const t = a / 3.2;
    let y = 0.66;
    if (t > 0.3 && t < 0.36) y = 0.66 - (t - 0.3) * 7;
    else if (t >= 0.36 && t < 0.44) y = 0.24 + (t - 0.36) * 10;
    else if (t >= 0.44 && t < 0.5) y = 1.04 - (t - 0.44) * 6.3;
    if (a < 3.2 && Math.abs(b - y) < 0.08) col = GREEN;
    for (let k = 0; k < 3; k++) if (Math.abs(a - (3.55 + k * 0.4)) < 0.13 && Math.abs(b - 0.66) < 0.26) col = [0.4, 1, 0.6];
    return col;
  },
  // the nanogel: a bright core, darker toward the glass's edge, a few bubbles rising
  vial: (a, b) => {
    let col = mix([0.1, 0.7, 0.35], [0.5, 1, 0.72], 0.55 + 0.45 * Math.sin(a * 4 + noise(a * 3, b * 3, 41) * 2.5));
    for (const [x, y, r] of [[0.5, 0.4, 0.09], [1.3, 0.75, 0.06], [2.2, 0.35, 0.08], [3.1, 0.6, 0.05], [3.6, 0.3, 0.07]])
      if (Math.abs(Math.hypot(a - x, b - y) - r) < 0.025) col = [0.85, 1, 0.9];
    return col;
  },
  ring: (a, b) => mix([0.35, 1, 0.6], [0.8, 1, 0.9], noise(a * 6, b * 6, 43)),
  // the green plus on a dark ground (the flank's plate is 1.5 x 1.5)
  emblem: (a, b) => {
    const u = a - 0.75, v = b - 0.75;
    const plus = (Math.abs(u) < 0.18 && Math.abs(v) < 0.54) || (Math.abs(v) < 0.18 && Math.abs(u) < 0.54);
    return plus ? [0.3, 1, 0.55] : [0.04, 0.12, 0.08];
  },
  led: (a, b) => mix([0.3, 1, 0.5], [0.7, 1, 0.8], noise(a * 5, b * 5, 51)),
  // the back panel's screen in third person: full, ready
  rear: (a, b) => statusPaint(a, b, 4, false),
};
const GLOWS = ["screen", "vial", "ring", "emblem", "led", "rear"];

// The back panel's status screen (1.64 wide, 1.86 high, a and b in units from its top left as the holder sees it): a plus at its
// top, four charge bars under it filling from the bottom, a thin frame. Ready: green. Cooling down: the plus and the bars a dim
// amber. Empty (no charge, not cooling): a grey plus over four empty bars outlined red, a red frame.
function statusPaint(a, b, bars, cooling) {
  const empty = bars === 0 && !cooling;
  const on = cooling ? [0.75, 0.42, 0.06] : [0.3, 1, 0.5];
  const off = cooling ? [0.1, 0.06, 0.02] : [0.03, 0.14, 0.08];
  let col = cooling ? [0.04, 0.025, 0.01] : [0.01, 0.07, 0.04];
  if (a < 0.06 || a > 1.58 || b < 0.06 || b > 1.8) col = empty ? [0.45, 0.06, 0.04] : cooling ? [0.35, 0.2, 0.04] : [0.08, 0.35, 0.18];
  const u = a - 0.82, v = b - 0.46;
  if ((Math.abs(u) < 0.08 && Math.abs(v) < 0.24) || (Math.abs(v) < 0.08 && Math.abs(u) < 0.24))
    col = empty ? [0.22, 0.22, 0.22] : cooling ? [0.8, 0.45, 0.08] : [0.4, 1, 0.6];
  for (let k = 0; k < 4; k++) {
    const y = 1.6 - k * 0.24; // k 0 the bottom bar
    if (Math.abs(b - y) < 0.08 && a > 0.3 && a < 1.34) {
      col = k < bars ? on : off;
      // empty: the bars' slots outlined red (no red plus: the plus goes grey)
      if (empty && (Math.abs(b - y) > 0.055 || a < 0.33 || a > 1.31)) col = [0.6, 0.07, 0.05];
    }
  }
  return col;
}
// the status texture: ten cells, column the bars (0 to 4), row 0 ready and row 1 cooling, each 51 x 64 pixels of 256 x 128
const STATUS = { width: 256, height: 128, cw: 51, ch: 64, w: 1.64, h: 1.86 };
const statusRgb = new Uint8Array(STATUS.width * STATUS.height * 3);
for (let row = 0; row < 2; row++)
  for (let bars = 0; bars <= 4; bars++)
    for (let y = 0; y < STATUS.ch; y++)
      for (let x = 0; x < STATUS.cw; x++) {
        const c = statusPaint(((x + 0.5) / STATUS.cw) * STATUS.w, ((y + 0.5) / STATUS.ch) * STATUS.h, bars, row === 1);
        const at = ((row * STATUS.ch + y) * STATUS.width + bars * STATUS.cw + x) * 3;
        for (let k = 0; k < 3; k++) statusRgb[at + k] = Math.max(0, Math.min(255, Math.round(c[k] * 255)));
      }
const MAIN = Object.keys(PAINTS).filter((n) => !GLOWS.includes(n));
// places: the main picture 512 x 512 in eight of 256 x 128; the glow picture 256 x 256 in four of 256 x 64... five: 128 x 64 places
const SHEETS = { main: { size: 512, w: 256, h: 128, cols: 2, D: 16, names: MAIN }, glow: { size: 256, w: 128, h: 64, cols: 2, D: 24, names: GLOWS } };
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
    if (!merged.has(key)) merged.set(key, { name: `MP_${p.bone}_${p.paint}`, bone: p.bone, texture: sheetOf(p.paint), tris: [] });
    merged.get(key).tris.push(...p.tris.map((t) => uvOf(p.paint, t)));
  }
  return [...merged.values()];
};
// where the first person's status screen lies (in the Glock-18's view space), for models.mjs: a plate facing the eye (-x)
const STATUS_QUAD = { x0: toV([CASE.x0 - 0.15, 0, 0])[0], x1: toV([CASE.x0 - 0.11, 0, 0])[0], yLeft: toV([0, 0.82, 0])[1], yRight: toV([0, -0.82, 0])[1], zTop: -1.72, zBottom: -3.58,
  texture: STATUS };
const vJson = { parts: partsOf(vParts), muzzle: MUZZLE, screen: SCREEN, status: STATUS_QUAD }, json = { parts: partsOf(pParts), muzzle: MUZZLE, screen: SCREEN };
mkdirSync(SRC, { recursive: true });
writeFileSync(join(SRC, "v_gun.json"), JSON.stringify(vJson));
writeFileSync(join(SRC, "p_gun.json"), JSON.stringify(json));
writeFileSync(join(SRC, "medpack.png"), K.png(SHEETS.main.size, SHEETS.main.size, rgbaOf(rgbOf.main, SHEETS.main.size)));
writeFileSync(join(SRC, "medpack_status.png"), K.png(STATUS.width, STATUS.height, rgbaOf(statusRgb, STATUS.width, STATUS.height)));
writeFileSync(join(SRC, "medpack_glow.png"), K.png(SHEETS.glow.size, SHEETS.glow.size, rgbaOf(rgbOf.glow, SHEETS.glow.size)));
function rgbaOf(rgb, side, tall = side) { const out = new Uint8Array(side * tall * 4); for (let i = 0; i < side * tall; i++) { out.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); out[i * 4 + 3] = 255; } return out; }

// ---- the medpack alone, four views (one model, its two pictures)
const tex = (key, flags) => ({ ...K.indexed({ width: SHEETS[key].size, height: SHEETS[key].size, rgb: rgbOf[key] }, `mp_${key}.bmp`), flags });
const textures = { main: tex("main", 0), glow: tex("glow", 4) };
const meshes = ["main", "glow"].map((key) => ({ texture: textures[key], tris: json.parts.filter((p) => p.texture === key).flatMap((p) => p.tris) }));
const mdl = K.buildMdl({ name: "medpack_design.mdl", bodyparts: [{ name: "gun", models: [{ name: "gun", meshes }] }], smooth: 50, quiet: true });
const views = [["left side", { view: "side", yaw: 0 }], ["three quarters, front", { view: "orbit", yaw: 32, pitch: 14 }], ["right side", { view: "side", yaw: 180 }], ["from behind, above", { view: "orbit", yaw: 212, pitch: 34 }]];
const shots = views.map(([, o]) => K.render(mdl, { ...o, width: 800, height: 420, background: [104, 100, 96] }));
const sheet = K.tile(shots, 2, views.map(([n]) => n));
writeFileSync(SHEET, K.png(sheet.width, sheet.height, sheet.rgba));
console.log(`${madeThird.length} solids (${madeFirst.length} first person), ${json.parts.length} parts, ${meshes.reduce((s, m) => s + m.tris.length, 0)} triangles, ${(hi[0] - lo[0]).toFixed(1)} long, ${(hi[1] - lo[1]).toFixed(1)} wide, ${(hi[2] - lo[2]).toFixed(1)} high in the Glock-18's space; ${SHEET}`);
