// The Strategy buildings (HAVOC 9): what the six models share. Each building is a spec { name, parts, textures } that
// build/lib.mjs's propMdl writes; this file holds the skin scheme, the team panels, the wear and the scene for the previews.
//
// THE SKINS. A building has nine skin families, and the family is  skin = 3 * team + stage:
//   team   0 neutral grey, 1 MSR blue, 2 Insurrection red (the side number st_build uses: 1 MSR, 2 Insurrection; st_beacon
//          uses the same 0, 1, 2)
//   stage  0 intact; 1 damaged (cracks, chipped paint, soot); 2 heavily damaged (heavy scorch, holes, rust)
// st_build (include\st_field.inc, St_StageSkin) shows only the stage: skin 0 at 75% health and up, skin 1 from 75 down to
// 25%, skin 2 under 25% (and the wreck). So skins 0, 1, 2 are the neutral family that st_build uses now; the team families
// (3 to 8) need st_build to add 3 * side to its skin. See README.txt.
import { S, block, bar, trisOf, propMdl, writeProp, W } from "../build/lib.mjs";
import { concrete, canvas, olive, sheetSteel, hazard, scorch, chips, crack, hole, BLACK, YELLOW, SOOT, RUSTBROWN, OLIVE, rustOf } from "../build/paint.mjs";
const { fbm, mix, times, step } = W;
export { S, block, bar, trisOf, propMdl, writeProp, W, YELLOW, chips, crack, hole, concrete, canvas, olive, sheetSteel, hazard, scorch, BLACK, SOOT, RUSTBROWN, OLIVE, rustOf, fbm, mix, times, step };

export const SUFFIX = ["", "_dmg", "_wreck", "_msr", "_msr_dmg", "_msr_wreck", "_ins", "_ins_dmg", "_ins_wreck"];
export const TEAM = [[0.4, 0.4, 0.38], [0.13, 0.3, 0.62], [0.62, 0.13, 0.1]];
export const teamOf = (f) => Math.floor(f / 3);
export const stageOf = (f) => f % 3;

/** A texture of a building in the nine families. paint(axis, a, b, f) gives [r, g, b] 0..1 (f the family, a and b the zone's axes). */
export const tex = (file, paint, flags = 0, suffixes = SUFFIX, o = {}) => ({ file, suffixes, flags, paint, ...o });
/** A lit texture the same in every family (a lamp, lit glass): one picture, `size` square, fullbright. */
export const glow = (file, paint, size = 64) => ({ file, suffixes: [""], flags: 4, paint: (axis, a, b, f, sign) => paint(axis, a, b, sign), size });
export const inRect = (a, b, a0, a1, b0, b1) => a >= a0 && a <= a1 && b >= b0 && b <= b1;

/** Wear by stage (0 intact, 1 damaged, 2 heavily damaged): cracks, chips to the base, soot plumes, and shell and bullet holes. */
export function wear(c, a, b, s, stage, base = [0.6, 0.6, 0.57]) {
  if (stage <= 0) return c;
  let out = times(c, crack(a, b, s, stage));
  const chip = chips(a, b, s + stage, 0.12 * stage);
  out = mix(out, base, chip * 0.7);
  out = mix(out, RUSTBROWN, chip * step(0.55, 0.8, fbm(a * 3, b * 3, s + 5, 2)) * (stage - 0.5) * 0.9);
  // soot from fires: broad plumes, rising (stretched up b), then the small scorch
  const plume = step(0.52, 0.78, fbm(a * 0.035, b * 0.018, s + 61, 4));
  out = mix(out, SOOT, plume * (stage === 1 ? 0.3 : 0.72));
  out = scorch(out, a, b, s + 3, 0.22 * stage);
  // holes: a few in a damaged skin, many in clusters at the worst
  const C = 15, ca = Math.floor(a / C), cb = Math.floor(b / C);
  for (let i = -1; i <= 1; i++)
    for (let j = -1; j <= 1; j++) {
      const r = W.rand(ca + i, cb + j, s + 70);
      const many = stage >= 2 ? 0.16 + 0.22 * step(0.45, 0.7, fbm((ca + i) * 0.3, (cb + j) * 0.3, s + 72, 2)) : 0.035;
      if (r > many) continue;
      const x = (ca + i + W.rand(ca + i, cb + j, s + 73)) * C, y = (cb + j + W.rand(ca + i, cb + j, s + 74)) * C;
      out = hole(out, a, b, x, y, (stage >= 2 ? 1.2 : 0.8) + 2.4 * W.rand(ca + i, cb + j, s + 75));
    }
  return out;
}

/** A team panel: the side's colour, worn by the family's stage. */
export function panel(a, b, s, f, light = 1) {
  const c = times(TEAM[teamOf(f)], light * (0.9 + 0.2 * (fbm(a * 0.5, b * 0.5, s, 3) - 0.5)));
  return wear(c, a, b, s, stageOf(f), [0.55, 0.55, 0.52]);
}


// ==== the second pass: shapes and paints the refreshed buildings share ====================================================
const { noise } = W;

/** A solid from a 2-D outline (any order round, convex or not) pushed along a world axis from t0 to t1. The outline's (u, v) are
 *  the other two axes in order: along "x" (y, z), along "y" (x, z), along "z" (x, y). */
export function ext(axis, poly, t0, t1) {
  const E = { x: [[0, 1, 0], [0, 0, 1], [1, 0, 0]], y: [[1, 0, 0], [0, 0, 1], [0, 1, 0]], z: [[1, 0, 0], [0, 1, 0], [0, 0, 1]] }[axis];
  return { place: { at: [0, 0, 0], X: E[0], Y: E[1], Z: E[2] }, rings: [{ z: t0, poly }, { z: t1, poly }], mat: "dark" };
}
/** A wedge in plan: a prism along `axis` of a triangle or any outline; alias of ext for readability. */
export const wedge = ext;

/** The triangles of solids turned inside out (a room seen from within), leaving off the faces whose outward normal is `open`
 *  ([axis index, sign], e.g. [0, 1] for the +x face: the doorway the room is seen through). */
export function inside(solids, open = null) {
  const out = [];
  for (const t of trisOf(solids)) {
    const u = [0, 1, 2].map((k) => t[1].p[k] - t[0].p[k]), v = [0, 1, 2].map((k) => t[2].p[k] - t[0].p[k]);
    const n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
    const L = Math.hypot(...n) || 1;
    if (open && n[open[0]] * open[1] / L > 0.9) continue;
    out.push([t[0], t[2], t[1]]);
  }
  return out;
}

/** The side's badge as a mask (0 or 1) at (a, b) about its middle (ca, cb), radius r: MSR a ring with two chevrons, the
 *  Insurrection a ring with three claw slashes (the vehicles' own, vehlib.py emblem()); neutral a plain ring with a bar. */
export function emblem(a, b, team, ca, cb, r, mirror = 1) {
  const x = ((a - ca) / r) * mirror, y = (b - cb) / r, d = Math.hypot(x, y);
  if (d > 1) return 0;
  if (d > 0.82) return 1;
  if (team === 1) {
    for (const off of [0.28, -0.22]) if (Math.abs(y - off + Math.abs(x) * 0.75) < 0.13 && Math.abs(x) < 0.55) return 1;
    return 0;
  }
  if (team === 2) {
    for (const off of [-0.36, 0, 0.36]) { const xx = x - off - y * 0.38; if (Math.abs(xx) < 0.09 + 0.05 * (1 - Math.abs(y)) && Math.abs(y) < 0.62) return 1; } // prettier-ignore
    return 0;
  }
  return Math.abs(y) < 0.14 && Math.abs(x) < 0.6 ? 1 : 0;
}

// a 5 by 7 stencil face (the vehicles' FONT, with the letters the buildings' codes need)
const FONT = {
  0: "01110100011001110101110011000101110", 1: "00100011000010000100001000010001110", 2: "01110100010000100110010001000011111",
  3: "11110000010000101110000010000111110", 4: "00010001100101010010111110001000010", 5: "11111100001111000001000011000101110",
  6: "00110010001000011110100011000101110", 7: "11111000010001000100010000100001000", 8: "01110100011000101110100011000101110",
  9: "01110100011000101111000010001001100", "-": "00000000000000011111000000000000000", " ": "00000000000000000000000000000000000",
  A: "01110100011000111111100011000110001", B: "11110100011000111110100011000111110", C: "01111100001000010000100001000001111",
  D: "11110100011000110001100011000111110", E: "11111100001000011110100001000011111", F: "11111100001000011110100001000010000",
  H: "10001100011000111111100011000110001", I: "01110001000010000100001000010001110", K: "10001100101010011000101001001010001",
  L: "10000100001000010000100001000011111", M: "10001110111010110101100011000110001", N: "10001110011010110011100011000110001",
  O: "01110100011000110001100011000101110", P: "11110100011000111110100001000010000", R: "11110100011000111110101001001010001",
  S: "01111100001000001110000010000111110", T: "11111001000010000100001000010000100", U: "10001100011000110001100011000101110",
  G: "01110100011000010111100011000101111", W: "10001" + "10001" + "10001" + "10101" + "10101" + "11011" + "10001",
  V: "10001100011000110001100010101000100", Y: "10001100010101000100001000010000100", X: "10001100010101000100010101000110001",
};
/** A stencilled text as a mask (0 or 1): `text` centred on (ca, cb), letters `h` tall, with the stencil's bridges. `mirror` -1
 *  reads it right on a face whose a runs the other way (the -y side seen from outside, the -x end). */
export function stencil(a, b, text, ca, cb, h, mirror = 1) {
  const cell = h / 7, w = text.length * 6 - 1;
  const col = Math.floor(((a - ca) * mirror) / cell + w / 2), row = Math.floor((cb + h / 2 - b) / cell);
  if (col < 0 || row < 0 || row >= 7 || col >= w || col % 6 === 5) return 0;
  const g = FONT[text[Math.floor(col / 6)]];
  if (!g || g[row * 5 + (col % 6)] !== "1") return 0;
  const fb = (cb + h / 2 - b) / cell - row;
  return (row === 2 || row === 4) && fb > 0.85 ? 0 : 1; // the bridges
}

/** Rust runs: streaks hanging under the lines at heights `lines` (b), `len` long, in columns of noise along a. 0..1 */
export function runs(a, b, s, lines, len = 40, much = 1) {
  let r = 0;
  for (const z of lines) {
    const d = z - b;
    if (d < 0 || d > len * 1.6) continue;
    const col = step(0.55, 0.85, noise(a * 0.45, z * 0.1, s + 7)) * (0.6 + 0.4 * noise(a * 2.3, 1.7, s + 9));
    r = Math.max(r, col * Math.exp(-d / len) * (0.75 + 0.25 * noise(a * 0.5, b * 0.2, s + 11)));
  }
  return Math.min(1, r * much);
}
/** Dirt splashed up a wall from the ground (b the height): 0..1, most at the foot. */
export const grime = (a, b, s, h = 24) => Math.max(0, 1 - b / h) * (0.55 + 0.45 * fbm(a * 0.15, b * 0.3, s + 21, 3));

/**
 * Cladding: profiled steel sheets, `base` their paint. Ribs every `rib` along a (light and shade), sheet joints every `sheet` (a
 * dark seam and a line of fixings), girts at the heights `girts` (a lapped seam), rust runs from each seam and girt, dirt at the
 * foot (above `foot`, the wall's own ground). a is along the wall, b up it.
 */
export function cladding(a, b, s, base, { rib = 8, sheet = 48, girts = [], foot = 0, rust = 0.5, shade = 0.12 } = {}) {
  const t = ((a / rib) % 1 + 1) % 1;
  let c = times(base, 1 + shade * (t < 0.18 ? 0.9 : t < 0.5 ? 0.15 : t < 0.68 ? -0.9 : -0.1));
  c = times(c, 0.92 + 0.16 * (fbm(a * 0.05, b * 0.05, s, 3) - 0.5) + 0.05 * (noise(a * 0.6, b * 0.08, s + 3) - 0.5));
  const js = ((a / sheet) % 1 + 1) % 1 * sheet;
  if (js < 0.9) c = times(c, 0.45);
  else if (js < 1.6 && Math.abs(((b / 6) % 1 + 1) % 1 - 0.5) < 0.2) c = times(c, 0.7);
  for (const g of girts) if (Math.abs(b - g) < 0.8) c = times(c, 0.5); else if (b < g && b > g - 1.6) c = times(c, 1.12);
  c = mix(c, RUSTBROWN, runs(a, b, s, girts, 34, rust));
  c = mix(c, [0.22, 0.17, 0.12], 0.6 * grime(a, b - foot, s));
  return c;
}

/** Plain painted steel (beams, frames, columns): `base` paint, rubbed to bare at a few edges, a rust bloom or two. */
export function painted(a, b, s, base, rub = 0.3) {
  let c = times(base, 0.9 + 0.2 * (fbm(a * 0.4, b * 0.4, s, 3) - 0.5));
  const r = step(1 - rub * 0.5, 1 - rub * 0.5 + 0.1, fbm(a * 1.8, b * 1.8, s + 7, 3));
  c = mix(c, [0.4, 0.39, 0.36], r * 0.7);
  return mix(c, RUSTBROWN, step(0.72, 0.86, fbm(a * 0.7, b * 0.7, s + 13, 3)) * 0.6);
}

/** A face of glass: dark, a sky sheen up it, mullions every `pane` along a and at the heights `transoms`; `lit` warms it. */
export function glass(a, b, s, { pane = 16, transoms = [], lit = 0, b0 = 0, b1 = 1 } = {}) {
  const v = Math.min(1, Math.max(0, (b - b0) / ((b1 - b0) || 1)));
  // the sky in it: pale blue-grey at the top, darker below, a diagonal sheen across the panes
  let c = mix([0.16, 0.2, 0.24], [0.5, 0.58, 0.64], 0.25 + 0.55 * v + 0.15 * (noise(a * 0.04, b * 0.04, s) - 0.5));
  if (((((a + b * 0.8) / 40) % 1) + 1) % 1 < 0.18) c = times(c, 1.18);
  c = mix(c, [1.0, 0.8, 0.45], lit * (0.6 + 0.3 * noise(a * 0.08, 0.3, s + 2)));
  c = mix(c, [0.3, 0.28, 0.24], 0.35 * step(0.6, 0.8, fbm(a * 0.2, b * 0.2, s + 5, 2))); // grime
  const m = ((a / pane) % 1 + 1) % 1 * pane;
  if (m < 1.4) c = [0.12, 0.12, 0.11];
  for (const t of transoms) if (Math.abs(b - t) < 0.8) c = [0.12, 0.12, 0.11];
  return c;
}

/** The team's colour as paint, strong: worn little, for bands and badges that must read across the map. */
export const teamPaint = (a, b, s, f, light = 1) => times(TEAM[teamOf(f)], light * (0.92 + 0.16 * (fbm(a * 0.3, b * 0.3, s, 3) - 0.5)));
export const PALE = [0.82, 0.8, 0.72];
export const STEEL = [0.3, 0.31, 0.3];
export const DARKSTEEL = [0.17, 0.18, 0.18];
export const GREYGREEN = [0.42, 0.45, 0.38];
/** Whether a face's painted a runs to the viewer's right (1) or left (-1): text and badges are mirrored by it. */
export const mir = (axis, sign) => (axis === "y" ? -sign : axis === "x" ? sign : 1);

/** A sandbag wall along x (`along` "x") or y from t0 to t1, its middle line at c, `deep` thick, `courses` high (each `h`), bags `len`
 *  long, every other course offset half a bag; the bags bevelled so they read soft. Its foot at z0. */
export function sandbagWall(along, t0, t1, c, { deep = 12, courses = 3, h = 10, len = 22, z0 = 0, taper = 1.5 } = {}) {
  const out = [];
  for (let k = 0; k < courses; k++) {
    const off = k % 2 ? len / 2 : 0, d = deep / 2 - k * taper * 0.5, z = z0 + k * h;
    for (let t = t0 - off; t < t1; t += len) {
      const a = Math.max(t0, t), b = Math.min(t1, t + len);
      if (b - a < 4) continue;
      out.push(along === "x" ? block(a + 0.4, b - 0.4, c - d, c + d, z, z + h + 0.6, { bevel: 2.6 }) : block(c - d, c + d, a + 0.4, b - 0.4, z, z + h + 0.6, { bevel: 2.6 }));
    }
  }
  return out;
}
/** Sandbag canvas for the bags: khaki or olive by the bag, the seam, the dirt; worn by stage. */
export function bagPaint(a, b, s, stage, h = 10) {
  const which = W.rand(Math.floor(a / 22), Math.floor(b / h), s);
  let c = canvas(a, b, s, which < 0.5 ? [0.58, 0.53, 0.38] : which < 0.8 ? [0.47, 0.46, 0.32] : [0.38, 0.4, 0.27]);
  c = times(c, 0.85 + 0.25 * (((b / h) % 1 + 1) % 1)); // each bag lit on top, dark at its foot
  return wear(c, a, b, s, stage, [0.5, 0.45, 0.33]);
}
