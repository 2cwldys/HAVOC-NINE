// The three melee items' pieces: a shock baton, a combat machete and a combat knife, built with SMAK's kits and painted
// with our own paint functions in the manner of TS's weapons (matte black polymer, gunmetal, bare steel showing at the
// edges, olive accents). A piece is { tris, image, haft } in the kit's axes: +x its length from the butt, +y its
// width, +z its thickness. Nothing here is TS's, H9's or Classic's art.
import { kits, smak, workshop, ramp, hex, calm, glyph, fbm, step, mix, times, bell, clamp, fract, scratches, seeded } from "./common.mjs";
const { sword } = kits.sword;
const { blunt } = kits.blunt;

// ---- the palette: TS's guns are near black with light wear, so are these ----
export const POLY = [[0, hex(0x050607)], [0.45, hex(0x121416)], [0.8, hex(0x24272a)], [1, hex(0x3f4448)]];
export const GUNMETAL = [[0, hex(0x070809)], [0.4, hex(0x1b1e21)], [0.75, hex(0x383d42)], [1, hex(0x6a7178)]];
export const BARE = [[0, hex(0x30363a)], [0.5, hex(0x7d868c)], [1, hex(0xc8cfd2)]];
export const OLIVE = [[0, hex(0x0b0f07)], [0.45, hex(0x1d2514)], [0.8, hex(0x363f25)], [1, hex(0x58633d)]];
export const TAN = [[0, hex(0x1a1913)], [0.45, hex(0x38362a)], [0.8, hex(0x5e5c46)], [1, hex(0x8a8767)]];

/** Hand-placed marks on a surface: `list` of [u, v, w, h] rectangles (units), drawn bare steel/pale by `field(u, v)` */
const inRects = (list, u, v) => list.some(([x, y, w, h]) => u >= x && u < x + w && v >= y && v < y + h);

/**
 * A dark painted blade: a matte black coating over steel, bare metal showing where it has been ground and handled:
 * along the edge bevel, in a few worn patches and in thin scratches. `edgeSide`: "hi" (one edge) or "both".
 */
function darkBlade({ seed, len, wide, bevelAt = 0.28, edgeSide = "both", wear = 0.5, stamp = null, serr = null }) {
  const rnd = seeded(seed + 77);
  const scr = scratches(seed + 3, { x0: 0, x1: len, y0: -wide, y1: wide, count: 16, minLen: 0.8, maxLen: 4, slant: 0.25, width: 0.032 });
  const patches = Array.from({ length: 4 }, () => ({ x: rnd() * len, t: (rnd() - 0.5) * wide * 1.4, r: 0.2 + rnd() * 0.5 }));
  return (q) => {
    const x = q.x, t = q.t, span = q.hi - q.lo;
    const dEdge = edgeSide === "both" ? Math.min(q.rel, 1 - q.rel) * span : (1 - q.rel) * span;
    if (dEdge < 1e-6 || (edgeSide === "both" && q.rel < 1e-6)) return ramp(GUNMETAL, 0.12); // beyond the blade's outline: unused texels, left dark
    let tone = clamp(0.22 + 0.38 * (q.light - 0.8) / 0.55 + (calm(x * 0.35, t * 24, q.seed) - 0.5) * 0.07 + 0.08 * q.side * (q.rel - 0.5), 0, 1);
    let c = ramp(GUNMETAL, tone);
    const bevel = dEdge < bevelAt;
    if (bevel) c = ramp(BARE, clamp(0.35 + 0.55 * (1 - dEdge / bevelAt) + (calm(x * 3, t * 3, q.seed + 2) - 0.5) * 0.25, 0, 1)); // ground bevel: bare steel
    if (Math.abs(dEdge - bevelAt) < 0.028) c = times(c, 0.45); // the line where the grinding stops
    for (const p of patches) if (Math.hypot(x - p.x, (t - p.t) * 1.6) < p.r * (0.6 + 0.8 * calm(x * 5, t * 5, 9))) c = ramp(GUNMETAL, 0.7 + 0.2 * calm(x * 11, t * 11, 4));
    const sc = scr(x, t);
    if (sc) c = ramp(GUNMETAL, 0.75 + 0.2 * sc);
    if (stamp && inRects(stamp, x, t) && glyph(Math.floor(x * 9), Math.floor(t * 9), 3) > 0.35) c = ramp(GUNMETAL, 0.95); // stamped marks
    if (serr && dEdge < 0.34 && serr(x) && !bevel) c = times(c, 0.3); // serrations: dark teeth on the edge
    return c;
  };
}
/** A polymer grip: dark, with rows of ribs or a stippled pattern, worn paler on the high points. */
function polyGrip({ seed, ribs = 0.55, colour = POLY, stipple = true }) {
  return ({ x, q, light }) => {
    const rib = fract(x / ribs), ridge = Math.sin(Math.PI * rib);
    let t = clamp(0.2 + 0.5 * light * 0.75 + 0.3 * ridge * (x > 0.3 ? 1 : 0) - 0.2, 0, 1);
    if (stipple && rib > 0.35 && (Math.floor(x * 14) + 2 * Math.floor(q * 40)) % 4 === 0) t -= 0.13; // stipple dots, a regular one-texel pattern
    if (rib < 0.08) t -= 0.2;
    let c = ramp(colour, clamp(t, 0, 1));
    if (calm(x * 3.1, q * 8, seed + 5) > 0.93 && ridge > 0.7) c = ramp(GUNMETAL, 0.8); // worn through on a rib
    return c;
  };
}
/** A metal for a pommel or a guard: (a, b, light, seed). */
const metalOf = (stops) => (a, b, light, seed) => {
  const t = clamp(0.2 + 0.52 * light * 0.9 + (calm(a * 5, b * 5, seed) - 0.5) * 0.12, 0, 1);
  let c = ramp(stops, t);
  if (calm(a * 20, b * 20, seed + 9) > 0.93) c = ramp(BARE, 0.45);
  return c;
};

/** The shock baton: a polymer grip with a control housing, a telescoped steel shaft and an emitter head. Its own 512x128 picture. */
export function baton() {
  // x, radius: butt cap, grip (0.4..5.6), switch housing (5.75..7.9), shaft in three stages, emitter
  const profile = [[0, 0.6], [0.15, 0.72], [0.5, 0.72], [0.7, 0.6], [3, 0.6], [5.6, 0.62], [5.75, 0.86], [7.8, 0.86], [8.05, 0.66], [8.4, 0.58], [13.2, 0.58], [13.4, 0.52], [17.6, 0.52], [17.8, 0.46], [21.6, 0.46], [21.9, 0.66], [23.6, 0.68], [24.1, 0.5], [24.25, 0]];
  const W = 512, H = 128, zone = { x: 0, y: 0, w: W, h: H };
  const S = workshop.sheet(W, H), M = workshop.shape(W, H);
  M.turn(profile, zone, { name: "baton", sides: 10, caps: [true, true], at: (s, a, b) => [s, a, b] });
  // the picture runs along the skin: from a texel to the position on x
  const arc = [0];
  for (let i = 1; i < profile.length; i++) arc.push(arc[i - 1] + Math.hypot(profile[i][0] - profile[i - 1][0], profile[i][1] - profile[i - 1][1]));
  const xAt = (u) => { const d = (u / W) * arc.at(-1); let i = 1; while (i < arc.length - 1 && arc[i] < d) i++; return profile[i - 1][0] + (profile[i][0] - profile[i - 1][0]) * clamp((d - arc[i - 1]) / (arc[i] - arc[i - 1] || 1), 0, 1); };
  const grip = polyGrip({ seed: 3, ribs: 0.62 });
  S.zone(zone, (u, v) => {
    const x = xAt(u), q = v / H, light = workshop.cylinderLight(q);
    if (x < 5.7) return grip({ x, q, light });
    if (x < 8.1) { // the housing: matte, a safety switch (olive), a charge light, seam lines
      let c = ramp(POLY, clamp(0.25 + 0.5 * light, 0, 1));
      if (Math.abs(x - 6.7) < 0.34 && q > 0.1 && q < 0.22) c = ramp(OLIVE, 0.9);
      if (x > 7.1 && x < 7.7 && q > 0.12 && q < 0.19) c = hex(0x1b9a6a);
      if (Math.abs(x - 5.75) < 0.06 || Math.abs(x - 7.9) < 0.06) c = times(c, 0.45);
      return c;
    }
    if (x < 21.8) { // the shaft: gunmetal tube, joint rings, one bright scuff down the side where it is gripped
      let c = ramp(GUNMETAL, clamp(0.2 + 0.58 * light, 0, 1));
      if (Math.abs(x - 13.3) < 0.14 || Math.abs(x - 17.7) < 0.14) c = ramp(GUNMETAL, 0.08);
      if (q > 0.5 && q < 0.54 && (x < 12.5 || (x > 14 && x < 17) || x > 18.5)) c = ramp(GUNMETAL, 0.92);
      if (x > 9.0 && x < 9.6 && q > 0.1 && q < 0.45) c = ramp(GUNMETAL, 0.12); // a stencilled bar
      return c;
    }
    // the emitter: a steel head with four dark slots round it and glowing contacts at the very end
    let c = ramp(BARE, clamp(0.12 + 0.55 * light * 0.8, 0, 1));
    if (x > 22.1 && x < 23.5 && Math.abs(fract(q * 5) - 0.5) < 0.14) c = hex(0x0a1218);
    if (x > 21.9 && x < 22.0) c = times(c, 0.5);
    if (x > 23.9) c = hex(0x6cc8e8);
    return c;
  }, 0);
  return { tris: M.tris, image: S.image(), haft: true };
}
/** A kit picture of which only the first `rows` rows are used: cut there (the corners' v follows). */
function cropped(piece, rows) {
  const w = piece.image.width, k = piece.image.height / rows;
  return { ...piece, image: { width: w, height: rows, rgb: piece.image.rgb.slice(0, rows * w * 3) }, tris: piece.tris.map((t) => t.map((c) => ({ ...c, uv: [c.uv[0], c.uv[1] * k] }))) };
}

/** The combat machete: a broad single-edged blade, widest towards a clipped point, black coating, polymer handle. */
export function machete() {
  const len = 17.4;
  const edges = (k) => {
    const width = 1.65 + 0.7 * Math.min(k, 0.7); // the belly widens towards the point
    const tip = k > 0.7 ? Math.sin((Math.PI / 2) * clamp((1 - k) / 0.3, 0, 1)) ** 0.9 : 1; // then comes round to a point near the middle
    const lo = -0.82 + (1 - tip) * 0.7;
    return [lo, Math.max(lo + 0.03, -0.82 + width * tip + (1 - tip) * 0.7)];
  };
  const stations = [0, 0.05, 0.12, 0.25, 0.4, 0.55, 0.7, 0.76, 0.82, 0.87, 0.91, 0.945, 0.97, 0.99, 1];
  return sword({
    seed: 17,
    pommel: { profile: [[0, 0.48], [0.25, 0.62], [0.7, 0.58], [1.1, 0.5]], flatten: 0.62, sides: 8, metal: metalOf(GUNMETAL) },
    grip: { profile: [[1.1, 0.5], [2.4, 0.56], [4.2, 0.56], [5.4, 0.5], [5.7, 0.6]], flatten: 0.66, sides: 8, paint: polyGrip({ seed: 4, ribs: 0.5 }) },
    guard: { x: 5.9, sections: [[-0.95, 0.12, 0.17], [0, 0.2, 0.22], [0.95, 0.12, 0.17]], metal: metalOf(GUNMETAL) },
    blade: { x0: 6.2, x1: 6.2 + len, edges, stations, section: "single", thick: 0.18, bevel: 0.6, paint: darkBlade({ seed: 23, len: len + 6.2, wide: 1.6, edgeSide: "hi", stamp: [[7.0, -0.55, 2.2, 0.35]] }), px: 38 },
  });
}

/** The combat knife: a tanto blade with serrations on its spine, an olive handle, steel guard and pommel. Not the seal knife's shape. */
export function combatKnife() {
  const len = 7.6;
  const edges = (k) => {
    const lo = -0.6;
    const hi = k < 0.7 ? 0.62 : 0.62 - (0.62 + 0.57) * ((k - 0.7) / 0.3) ** 1.2; // the straight edge, then the angled tanto point
    return [lo, Math.max(hi, lo + 0.03)];
  };
  return sword({
    seed: 31,
    pommel: { profile: [[0, 0.32], [0.2, 0.52], [0.7, 0.55], [0.95, 0.44]], flatten: 0.7, sides: 8, metal: metalOf(GUNMETAL) },
    grip: { profile: [[1.0, 0.46], [2.2, 0.54], [3.5, 0.54], [4.6, 0.52], [5.3, 0.46]], flatten: 0.74, sides: 8, paint: polyGrip({ seed: 8, ribs: 0.42, colour: OLIVE }) },
    guard: { x: 5.6, sections: [[-1.15, 0.14, 0.15], [-0.6, 0.18, 0.22], [0, 0.22, 0.26], [0.6, 0.18, 0.22], [1.15, 0.14, 0.15]], metal: metalOf(GUNMETAL) },
    blade: { x0: 5.95, x1: 5.95 + len, edges, section: "single", thick: 0.17, bevel: 0.5, paint: darkBlade({ seed: 41, len: len + 5.95, wide: 0.8, bevelAt: 0.22, edgeSide: "hi", serr: (x) => x > 7.2 && x < 10.4 && fract(x * 2.4) < 0.5 }), px: 44 },
  });
}
