// The Anti-Air Tower's paint, texel by texel from where each texel is on the shape (sentrykit/build/bake.mjs gives place, normal, shade
// and the distance to an outer edge). colourOf(t, side, stage): side of SIDES, stage 0 intact, 1 damaged, 2 heavily damaged.
import { fbm3, noise3, mix, times, ramp } from "../../../sentrykit/build/bake.mjs";
import { emblem } from "../lib.mjs";
import { BOX, PIVOT } from "./shape.mjs";

// one line a side (another side is another line): the armour's colour, the lamps', which badge (lib.mjs emblem: 1 chevrons, 2 claws)
export const SIDES = {
  neutral: { hull: [0.36, 0.355, 0.3], glow: [1, 0.66, 0.16], team: 0 },
  blue: { hull: [0.17, 0.3, 0.5], glow: [0.45, 0.8, 1], team: 1 },
  red: { hull: [0.5, 0.13, 0.09], glow: [1, 0.32, 0.16], team: 2 },
};
const BARE = [0.46, 0.45, 0.42], RUST = [0.36, 0.18, 0.08], DUST = [0.4, 0.35, 0.26], SOOT = [0.045, 0.04, 0.038], PALE = [0.82, 0.8, 0.74], YEL = [0.72, 0.55, 0.1];
const line = (v, every, w, off = 0) => { const m = ((((v - off) % every) + every) % every); return 1 - ramp(w * 0.5, w + 0.25, Math.min(m, every - m)); };
const mod = (v, m) => ((v % m) + m) % m;

// where shells struck: fixed places on the shape, the first six at stage 1, all at stage 2
const HITS = [[14, 2, 30, 4], [3, 31, 70, 4.4], [12, -7, 62, 3.6], [-4, -31, 64, 4], [-14, 8, 60, 4], [9, 9, 20, 3.6], [20, 24, 75, 4.4], [-10, -30, 72, 4.6], [6, -10, 24, 4.4], [10, 9, 68, 4], [16, 31, 62, 4.6], [-22, -8, 12, 5], [-15, -8, 66, 4], [2, -9, 50, 4], [-18, 22, 75, 4], [12, -22, 75, 5]];

export function colourOf(t, side, stage) {
  const { p, n, piece, edge, ao } = t, mat = piece.mat, [x, y, z] = p;
  const blot = fbm3(p, 0.09, 11), mid = fbm3(p, 0.35, 23), grain = noise3(p, 1.7, 3);
  const wall = 1 - Math.abs(n[2]), run = noise3([x * 0.9, y * 0.9, z * 0.09], 1, 31);
  let c, wear = 0.5, rust = 0.5;
  switch (mat) {
    case "hull": {
      c = times(side.hull, 0.88 + 0.26 * blot);
      if (piece.name === "armour") {
        const u = Math.sign(n[1]) * -(x - 1.5), v = z - PIVOT[2];
        if (Math.abs(n[1]) > 0.7) {
          if (emblem(u, v, side.team, 0, 0, 5.6)) c = times(PALE, 0.92);
          c = times(c, 1 - 0.5 * Math.max(line(x, 200, 0.18, -8.5), line(x, 200, 0.18, 11.5)));
          if (Math.abs(Math.abs(x - 1.5) - 15.6) < 0.5 && mod(z - 60, 3) < 0.9) c = times(c, 0.62);
          if (x > 14.6 && x < 16.6) c = times(PALE, 0.8);
        }
      }
      if (piece.name === "cabin") {
        c = times(c, 1 - 0.5 * Math.max(line(x, 200, 0.18, -4.6), Math.abs(n[1]) > 0.7 ? line(z, 200, 0.18, 52.2) : 0));
        if (Math.abs(n[1]) > 0.7 && x > -13.4 && x < -6 && z > 55 && z < 66 && mod(z, 1.8) < 0.8) c = times(c, 0.35);          // cooling slots
        if (z < 50 && Math.abs(n[1]) > 0.7) c = mod(x + z, 6) < 3 ? YEL : [0.08, 0.08, 0.07];
      }
      break;
    }
    case "pale": c = times(PALE, 0.78 + 0.16 * blot); break;
    case "dark": c = times([0.17, 0.168, 0.16], 0.82 + 0.42 * blot); if (piece.name === "outrigger" && Math.hypot(x, y) > 27) c = mod(Math.hypot(x, y), 4) < 2 ? YEL : [0.08, 0.08, 0.07]; break;
    case "steel": c = times([0.42, 0.42, 0.4], 0.78 + 0.3 * blot + 0.12 * grain); wear = 0.25; rust = 0.6; break;
    case "black": c = times([0.075, 0.075, 0.08], 0.85 + 0.4 * blot); wear = 0; rust = 0; break;
    case "olive": {
      c = times([0.27, 0.285, 0.185], 0.85 + 0.34 * blot);
      if (piece.name === "box") { c = times(c, 1 - 0.4 * line(x, 9.4, 0.2, 1.5)); }
      if (piece.name === "generator") c = times(c, 1 - 0.5 * line(z, 200, 0.2, 12.6));
      break;
    }
    case "hazard": c = mod(y + z, 4.4) < 2.2 ? YEL : [0.08, 0.08, 0.07]; break;
    case "grille": c = times([0.15, 0.15, 0.145], 0.9 + 0.2 * blot); if (Math.abs(n[0]) > 0.7 && mod(z, 1.7) < 0.8) c = [0.03, 0.03, 0.03]; wear = 0.2; break;
    case "rust": c = mix([0.26, 0.15, 0.09], [0.4, 0.24, 0.12], blot); wear = 0; if (z > 25.6) c = times(c, 0.5); break;
    case "sand": {
      // canvas: a weave, a seam along the bag, each bag a little different (its share's place in the picture), dirt from below
      c = times(mix([0.5, 0.44, 0.31], [0.4, 0.38, 0.25], ramp(0.42, 0.6, noise3([x, y, z], 0.09, 7))), 0.82 + 0.22 * mid + 0.14 * grain);
      c = times(c, 1 - 0.32 * line(z - t.box.mn[2], 200, 0.16, 3.4) * wall);
      wear = 0; rust = 0; break;
    }
    case "tubes": c = [0.13, 0.13, 0.125]; {
      const c0 = Math.sign(y) * BOX.y;
      for (const dy of [-4.1, 4.1]) for (const dz of [-4.1, 4.1]) { const d = Math.hypot(y - c0 - dy, z - PIVOT[2] - dz); if (d < 3.6) c = [0.015, 0.015, 0.015]; }
      wear = 0.2; break;
    }
    case "backdoors": c = times([0.23, 0.24, 0.165], 0.85 + 0.3 * blot); {
      const c0 = Math.sign(y) * BOX.y, u = Math.abs(y - c0), v = Math.abs(z - PIVOT[2]);
      if (u < 0.35 || v < 0.35) c = [0.05, 0.05, 0.045];
      if (Math.abs(u - 4.1) < 2.6 && Math.abs(v - 4.1) < 2.6 && (Math.abs(u - 4.1) > 2.1 || Math.abs(v - 4.1) > 2.1)) c = YEL;
      wear = 0.3; break;
    }
    case "missile": c = times([0.62, 0.61, 0.56], 0.9 + 0.15 * blot); wear = 0; rust = 0; if (x > PIVOT[0] + 31.2) c = [0.55, 0.12, 0.08]; break;
    case "nose": c = times([0.24, 0.25, 0.26], 0.9 + 0.2 * blot); if (n[0] > 0.95) c = [0.5, 0.62, 0.68]; wear = 0; rust = 0; break;
    case "dish": {
      const r = Math.hypot(y, z - 58.5);
      c = times([0.5, 0.5, 0.46], 0.86 + 0.2 * blot);
      if (r > 6.7) c = [0.14, 0.14, 0.135]; else if (Math.abs(n[0]) > 0.7) c = times(c, 1 - 0.3 * Math.max(line(r, 2.1, 0.14, 0), 1 - ramp(0.1, 0.45, Math.abs(Math.sin(Math.atan2(z - 58.5, y) * 4)) * r)));
      wear = 0.2; break;
    }
    case "mesh": {
      c = [0.36, 0.36, 0.33]; if (mod(z, 1.3) < 0.62 || mod(y + 40, 1.7) < 0.55) c = [0.13, 0.13, 0.125];
      if (z > 107.4 || z < 101.7) c = [0.3, 0.3, 0.28]; wear = 0; rust = 0.2; break;
    }
    default: c = [0.4, 0.4, 0.4];
  }
  // rust: out of the edges and in runs down the walls; the stages add to it
  const more = stage * 0.12;
  c = mix(c, times(RUST, 0.8 + 0.4 * grain), Math.min(0.9, rust * (1 + 0.5 * stage)) * Math.max(0.8 * ramp(0.66 - more, 0.8 - more, blot * 0.6 + mid * 0.4), 0.7 * wall * ramp(0.76 - more, 0.92 - more, run) * ramp(0.35, 0.6, mid)));
  // the paint rubbed off the outer edges, in places
  const rub = ramp(0.46 - more, 0.66 - more, fbm3(p, 0.28, 61));
  if (wear) c = mix(c, times(BARE, 0.8 + 0.3 * grain), (0.12 + 0.75 * rub) * Math.min(1, wear * 1.6) * (1 - ramp(0.12, 0.62 + 0.3 * stage, edge)));
  // damage: scorched bays, paint burnt away, the strikes: a dark crater, a bright torn rim, soot rising from it
  if (stage && mat !== "black") {
    c = mix(c, SOOT, (stage === 1 ? 0.45 : 0.72) * ramp(stage === 1 ? 0.55 : 0.47, 0.68, fbm3(p, 0.055, 141)));
    if (stage === 2 && wear) c = mix(c, mix(SOOT, RUST, mid), 0.7 * ramp(0.52, 0.62, fbm3(p, 0.12, 145)));
    for (const [hx, hy, hz, r] of HITS.slice(0, stage === 1 ? 6 : HITS.length)) {
      const d = Math.hypot(x - hx, y - hy, z - hz) * (0.85 + 0.35 * noise3(p, 0.9, 77));
      if (d < r * 2.4) c = mix(c, SOOT, 0.7 * (1 - ramp(r * 0.7, r * 2.4, d)));
      if (z > hz && z < hz + 18 && Math.hypot(x - hx, y - hy) < r * (0.7 + (z - hz) / 20) && wall > 0.5) c = mix(c, SOOT, 0.5 * (1 - (z - hz) / 18));
      if (d < r * 0.72) c = times(BARE, 1.15); if (d < r * 0.52) c = [0.02, 0.018, 0.016];
    }
  }
  // grime where the light does not reach, dust on what looks up and near the ground
  c = mix(c, [0.07, 0.06, 0.05], 0.5 * ramp(0.7, 0.2, ao));
  c = mix(c, DUST, 0.16 * ramp(0.5, 0.9, n[2]) * ramp(0.4, 0.6, mid) + 0.3 * ramp(13, 1, z) * (mat === "sand" ? 0.4 : 1));
  return times(c, (0.4 + 0.66 * ao) * (0.9 + 0.13 * n[2]) * 1.06);
}
