// The mech's hard shells: flat-faced armour of our own over the guardian's sculpted body, so that it reads as a work
// machine. Built with EN's pieces (../lib/pieces.mjs: ring, a chamfered rectangle; prism, rings joined along an axis),
// each piece sized to the points of the bones it covers as the model stands in POSE (the body is shrunk first, in
// build.mjs, so nothing of it pokes through), and each corner hung on that bone, so every animation carries it.
//   chest   one box over the torso and sternum: the flat chest plate and back plate
//   hips    a grey block over the pelvis; foreR/L grey housings on the forearms (the same grey band)
//   paulR/L a flat slab over each pauldron (the shoulder cover's two ends)
//   head    the cab: a sensor block with a dark visor and two red lamps
//   thighR/L, shinR/L   boxy housings along the legs, hip to knee and knee to ankle
// One picture (mech_shell.bmp, 512x512), painted by hand, band by band: flat yellow panels, clear panel lines, wear on
// the edges and corners only, hazard stripes, red dust low down; baked to few levels with an ordered dither.
// makeShell(smak, mdl, pose) -> { tris, texture, tops: { paulR, paulL } }
import { pathToFileURL } from "node:url";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const { ring, prism } = await import(pathToFileURL(join(HERE, "../lib/pieces.mjs")).href);

const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => mul(a, 1 / Math.hypot(...a));
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const hex = (h) => [(h >> 16) & 255, (h >> 8) & 255, h & 255];

// a frame: o the origin, X the axis the rings follow, Z the side a ring's rz faces (the hint, made square to X), Y = Z x X
const frame = (o, X, zHint) => {
  X = norm(X);
  const Z = norm(sub(zHint, mul(X, dot(zHint, X))));
  return { o, X, Y: cross(Z, X), Z };
};

// The picture's bands (rows of the 512x512 sheet, as v from 0 to 1); across, the ring's eight faces take 64 pixels each:
// 0 chamfer, 1 the Z face (front, or top), 2 chamfer, 3 the -Y face, 4 chamfer, 5 the -Z face (back), 6 chamfer, 7 the Y face
const SIZE = 512;
const BANDS = { chest: [0, 0.3], hips: [0.3, 0.38], paul: [0.38, 0.52], head: [0.52, 0.62], thigh: [0.62, 0.8], shin: [0.8, 1] };

export function makeShell(smak, mdl, pose) {
  const P = smak.posed(mdl, pose);
  const bones = smak.readMdl(mdl).bones;
  const id = (n) => bones.indexOf(n);
  const bonePos = (n) => { const m = P.pose[id(n)]; return [m[0][3], m[1][3], m[2][3]]; };
  const pointsOf = (names, keep = () => true) => {
    const ids = names.map(id), out = [];
    for (const t of P.tris) for (const c of t.c) if (ids.includes(c.bone) && keep(c.p)) out.push(c.p);
    return out;
  };

  const tris = [];
  const tops = {};
  // A piece: the points in the frame, cut into `cuts` slices along X; each ring as wide as the slices beside it reach,
  // plus `margin`; the ends `margin` past the last points. `square`: one size for every ring (a plain box)
  function piece(key, bone, F, pts, { band, cuts = 2, margin = 1.5, chamfer = 3, square = false, grow = [0, 0], cap = 0.22 }) {
    const L = pts.map((p) => { const d = sub(p, F.o); return [dot(d, F.X), dot(d, F.Y), dot(d, F.Z)]; });
    const s0 = Math.min(...L.map((q) => q[0])) - margin, s1 = Math.max(...L.map((q) => q[0])) + margin;
    const levels = Array.from({ length: cuts + 1 }, (_, i) => s0 + ((s1 - s0) * i) / cuts);
    const extent = (lo, hi) => {
      const sel = L.filter((q) => q[0] >= lo && q[0] <= hi);
      const use = sel.length ? sel : L;
      const ext = (k) => [Math.min(...use.map((q) => q[k])), Math.max(...use.map((q) => q[k]))];
      return [ext(1), ext(2)];
    };
    const all = extent(-1e9, 1e9);
    const rings = levels.map((x, i) => {
      const lo = levels[Math.max(0, i - 1)], hi = levels[Math.min(cuts, i + 1)];
      const [[a0, a1], [b0, b1]] = square ? all : extent(lo, hi);
      const g = grow[0] + (grow[1] - grow[0]) * (i / cuts); // a taper of its own, in units
      const ry = (a1 - a0) / 2 + margin + g, rz = (b1 - b0) / 2 + margin + g;
      return { x, pts: ring(ry, rz, { cy: (a0 + a1) / 2, cz: (b0 + b1) / 2, box: Math.min(chamfer, ry * 0.4, rz * 0.4) }) };
    });
    const [v0, v1] = BANDS[band], pad = 3 / SIZE;
    const local = prism(bone, rings, { v0: v0 + pad, v1: v1 - pad, cap: [(64 * 7 + 32) / SIZE, v0 + (v1 - v0) * cap] });
    // into model space, as the model stands in the pose; the bone by name
    for (const t of local) tris.push(t.map((c) => {
      const [s, a, b] = c.p;
      return { p: add(F.o, add(mul(F.X, s), add(mul(F.Y, a), mul(F.Z, b)))), uv: c.uv, bone };
    }));
    const last = rings.at(-1);
    return { s0, s1, rings, F, top: last };
  }

  const FWD = [1, 0, 0], UP = [0, 0, 1];
  // the chest and back: one box, a little wider at the shoulders than at the waist
  piece("chest", "IroGolem_torso", frame(bonePos("IroGolem_torso"), UP, FWD), pointsOf(["IroGolem_torso", "IroGolem_sternum"]),
    { band: "chest", cuts: 2, margin: 1.5, chamfer: 5 });
  piece("hips", "IroGolem_Hips", frame(bonePos("IroGolem_Hips"), UP, FWD), pointsOf(["IroGolem_Hips"]),
    { band: "hips", cuts: 1, margin: 1.2, chamfer: 4, square: true });
  piece("head", "IroGolem_head", frame(bonePos("IroGolem_head"), UP, FWD), pointsOf(["IroGolem_head"]),
    { band: "head", cuts: 1, margin: 1.2, chamfer: 2.5, square: true, grow: [3, 3] });
  // the pauldrons: the shoulder cover's ends, out from the neck; the slab's axis runs outwards
  for (const [side, sgn] of [["R", -1], ["L", 1]]) {
    const pts = pointsOf(["IroGolem_shouldercover"], (p) => p[1] * sgn > 15);
    const F = frame(add(bonePos("IroGolem_shouldercover"), [0, 15 * sgn, 0]), [0, sgn, 0], UP);
    const r = piece("paul" + side, "IroGolem_shouldercover", F, pts, { band: "paul", cuts: 1, margin: 1.5, chamfer: 4, square: true });
    // the slab's top, half way out: where the rocket pod sits (gear.mjs)
    const mid = (r.s0 + r.s1) / 2, ry = r.rings[0].pts, top = Math.max(...ry.map((q) => q[1]));
    const cz = (Math.max(...ry.map((q) => q[1])) + Math.min(...ry.map((q) => q[1]))) / 2;
    const cy = (Math.max(...ry.map((q) => q[0])) + Math.min(...ry.map((q) => q[0]))) / 2;
    tops["paul" + side] = add(F.o, add(mul(F.X, mid), add(mul(F.Y, cy), mul(F.Z, top))));
    void cz;
  }
  // the forearms: grey housings from the elbow to the wrist, the guns ride on their outer side (gear.mjs)
  for (const [side, hand] of [["R", "rhand_g"], ["L", "IroGolem_Lhand"]]) {
    const fore = `IroGolem_${side}forearm`;
    const F = frame(bonePos(fore), sub(bonePos(hand), bonePos(fore)), FWD), len = Math.hypot(...sub(bonePos(hand), bonePos(fore)));
    // the forearm's own length only (its points round the elbow and over the hand stay as the frame's joints)
    const along = (p) => dot(sub(p, F.o), F.X);
    piece("fore" + side, fore, F, pointsOf([fore], (p) => along(p) > len * 0.2 && along(p) < len * 0.9),
      { band: "hips", cuts: 1, margin: 1.0, chamfer: 3, square: true });
  }
  // the legs: housings along the thigh (hip to knee) and the shin (knee to ankle)
  for (const side of ["R", "L"]) {
    const thigh = `IroGolem_${side}thigh`, calf = `IroGolem_${side}calf`, foot = `IroGolem_${side}foot`;
    piece("thigh" + side, thigh, frame(bonePos(thigh), sub(bonePos(calf), bonePos(thigh)), FWD), pointsOf([thigh]),
      { band: "thigh", cuts: 2, margin: 1.5, chamfer: 4 });
    piece("shin" + side, calf, frame(bonePos(calf), sub(bonePos(foot), bonePos(calf)), FWD), pointsOf([calf]),
      { band: "shin", cuts: 3, margin: 1.5, chamfer: 4 });
  }

  return { tris, texture: smak.indexed(paintShell(), "mech_shell.bmp"), tops };
}

// ---- the picture ----------------------------------------------------------------------------------------------------
const YEL = [hex(0x3a2e0a), hex(0x7a6014), hex(0xb48c18), hex(0xd8aa24), hex(0xecc650), hex(0xf6e29a)];
const GRY = [hex(0x141516), hex(0x2a2c2e), hex(0x45484a), hex(0x66696a), hex(0x8e908e), hex(0xb8b8b2)];
const LINE = hex(0x221a08), BLK = hex(0x16130f), STEEL = hex(0x9a9a94), STEEL_D = hex(0x5a5c5c);
const DUST = hex(0x8a3f22), DUST_L = hex(0xb4623a), RED = hex(0xd02a18), RED_D = hex(0x601008), GLASS = hex(0x1a1e22);
const pick = (r, t) => r[clamp(Math.round(t * (r.length - 1)), 0, r.length - 1)];
const mixc = (a, b, k) => [0, 1, 2].map((i) => a[i] + (b[i] - a[i]) * k);
// a mark placed by its cell (not a noise to look at): 0..1 from two whole numbers
function cell(x, y, seed) {
  let h = (Math.imul(x | 0, 374761393) + Math.imul(y | 0, 668265263) + Math.imul(seed | 0, 2246822519)) | 0;
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967295;
}
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

function paintShell() {
  const rgb = new Uint8Array(SIZE * SIZE * 3);
  for (let row = 0; row < SIZE; row++) for (let x = 0; x < SIZE; x++) {
    const v = (row + 0.5) / SIZE;
    const band = Object.keys(BANDS).find((k) => v >= BANDS[k][0] && v < BANDS[k][1]) ?? "shin";
    const [b0, b1] = BANDS[band], H = (b1 - b0) * SIZE;
    const t = (v - b0) / (b1 - b0), ty = t * H;                 // along the piece (0 at its first ring), and in pixels
    const f = Math.floor(x / 64), fx = x % 64, big = f % 2 === 1;
    const grey = band === "hips";
    const R = grey ? GRY : YEL;
    // the ground: flat, the big faces one tone, the chamfers lighter (they catch the light), the back face a step darker
    let c = big ? pick(R, f === 5 ? 0.5 : 0.62) : pick(R, 0.78);
    if (band === "head" && big) c = pick(YEL, 0.6);
    // panel lines, by hand, band by band
    const hline = (at) => Math.abs(ty - at * H) < 1;
    const vline = (at) => Math.abs(fx - at) < 1;
    if (big) {
      if (band === "chest") {
        if (f === 1 && t > 0.3 && (vline(18) || vline(45))) c = LINE;              // the chest's middle plate
        if (hline(0.3) || (f !== 1 && hline(0.62))) c = LINE;
        if (f === 1 && hline(0.82) && fx > 18 && fx < 45) c = LINE;
        // a vent on the back: louvres, dark slots with a lit lip
        if (f === 5 && t > 0.4 && t < 0.8 && fx > 12 && fx < 52) { const k = Math.floor(ty) % 5; c = k < 2 ? BLK : k === 2 ? pick(YEL, 0.85) : c; }
        // rivets at the plate corners
        if ([[22, 0.36], [41, 0.36], [22, 0.94], [41, 0.94]].some(([px, pt]) => f === 1 && Math.hypot(fx - px, ty - pt * H) < 1.3)) c = STEEL;
      }
      if (band === "thigh" || band === "shin") { if (hline(band === "thigh" ? 0.5 : 0.55)) c = LINE; if (vline(32) && t > 0.55) c = LINE; }
      if (band === "paul" && hline(0.35)) c = LINE;
      if (band === "hips" && (hline(0.5) || vline(32))) c = BLK;
      // rivets along a seam
      if ((band === "thigh" || band === "shin" || band === "paul") && Math.abs(fx - 32) > 6 && fx % 12 === 6 && Math.abs(ty - (band === "paul" ? 0.35 : 0.5) * H - 3) < 0.8) c = STEEL;
    }
    // hazard stripes: under the knee on the shin's front, on the pauldrons' tops towards the end, at the chest's foot
    const stripe = (Math.floor((x + row) / 6) & 1) === 1;
    if (band === "shin" && f === 1 && t > 0.06 && t < 0.24) c = stripe ? BLK : pick(YEL, 0.66);
    if (band === "paul" && f === 1 && t > 0.62 && t < 0.92) c = stripe ? BLK : pick(YEL, 0.66);
    if (band === "chest" && f === 1 && t > 0.04 && t < 0.16) c = stripe ? BLK : pick(YEL, 0.66);
    // the cab's face: a dark visor band, two red lamps, a lit edge under it
    if (band === "head" && f === 1) {
      if (t > 0.42 && t < 0.72 && fx > 5 && fx < 59) c = GLASS;
      if (t > 0.5 && t < 0.64 && (Math.abs(fx - 21) < 4 || Math.abs(fx - 43) < 4)) c = t > 0.54 && t < 0.6 ? RED : RED_D;
      if (Math.abs(t - 0.4) < 0.025 && fx > 5 && fx < 59) c = pick(YEL, 0.9);
    }
    // wear: chips of bare steel on the chamfers and along a face's two edges, a dark rim at the ends of each piece
    const edgeBand = !big || fx < 3 || fx > 60;
    if (edgeBand && cell(Math.floor(fx / 4) + f * 40, Math.floor(row / 4), 7) > (big ? 0.9 : 0.82)) c = cell(fx >> 2, row >> 2, 3) > 0.5 ? STEEL : STEEL_D;
    if (ty < 2 || ty > H - 2) c = cell(x >> 3, row >> 2, 11) > 0.7 ? STEEL : pick(R, 0.25);
    // red dust: on the shins from the middle down, a little on the knees; on everything's lower rim
    let dust = 0;
    if (band === "shin") dust = clamp((t - 0.35) / 0.65, 0, 1) * 0.65;
    if (band === "thigh") dust = clamp((t - 0.75) / 0.25, 0, 1) * 0.25;
    if (band === "hips") dust = 0.12;
    if (dust > 0) c = mixc(c, mixc(DUST, DUST_L, clamp(1 - t, 0, 1) * 0.6), dust);
    // baked: each channel cut to 20 levels through a 4x4 ordered dither
    const d = (BAYER[(row & 3) * 4 + (x & 3)] + 0.5) / 16 - 0.5;
    for (let k = 0; k < 3; k++) rgb[(row * SIZE + x) * 3 + k] = clamp(Math.round((Math.round((c[k] / 255) * 19 + d * 0.5) / 19) * 255), 0, 255);
  }
  return { width: SIZE, height: SIZE, rgb };
}
