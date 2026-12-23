// The Anti-Tank Gun's paint, texel by texel from where each texel is on the shape; made as the MG Tower's (../mgtower/paints.mjs), whose
// first three sides it shares (../aatower/paints.mjs), so that they stand beside each other as one family. The third and the fourth side's
// colours are the mode's yellow and green. colourOf(t, side, stage): stage 0 intact, 1 damaged, 2 heavily.
import { fbm3, noise3, mix, times, ramp } from "../../../sentrykit/build/bake.mjs";
import { emblem as badge } from "../lib.mjs";
import { SIDES as FIRST } from "../aatower/paints.mjs";
import { P, BORE, MUZZLE } from "./shape.mjs";

export const SIDES = { ...FIRST,
  yellow: { hull: [0.66, 0.5, 0.06], glow: [1, 0.86, 0.3], team: 3 },
  green: { hull: [0.15, 0.34, 0.1], glow: [0.5, 1, 0.4], team: 4 },
};
const mod = (v, m) => ((v % m) + m) % m;
/** The side's badge, as ../lib.mjs's emblem; 3 a wheel of six spokes round a six-sided nut, 4 a leaf (as the team cards show them). */
function emblem(a, b, team, ca, cb, r) {
  if (team < 3) return badge(a, b, team, ca, cb, r);
  const x = (a - ca) / r, y = (b - cb) / r, d = Math.hypot(x, y);
  if (d > 1) return 0;
  if (d > 0.8) return 1;
  if (team === 3) {
    const h = Math.max(Math.abs(x), Math.abs(x) * 0.5 + Math.abs(y) * 0.866), an = Math.atan2(y, x), k = Math.round((an - Math.PI / 6) / (Math.PI / 3)) * (Math.PI / 3) + Math.PI / 6;
    return (h < 0.42 && h > 0.24) || h < 0.1 || (d > 0.52 && d < 0.74 && Math.abs(d * Math.sin(an - k)) < 0.12) ? 1 : 0;
  }
  if (Math.abs(x) < 0.07 && y > -0.68 && y < 0.62) return 1;                                             // the stalk and the leaf's rib
  const half = y > -0.42 && y < 0.7 ? 0.46 * Math.sqrt(Math.max(0, Math.sin((Math.PI * (y + 0.42)) / 1.12))) : 0;
  return Math.abs(x) < half && !(mod(y - Math.abs(x) * 0.9, 0.3) < 0.09) ? 1 : 0;
}

const BARE = [0.46, 0.45, 0.42], RUST = [0.36, 0.18, 0.08], DUST = [0.4, 0.35, 0.26], SOOT = [0.045, 0.04, 0.038], PALE = [0.82, 0.8, 0.74], YEL = [0.72, 0.55, 0.1], BLACK = [0.08, 0.08, 0.07];
const line = (v, every, w, off = 0) => { const m = mod(v - off, every); return 1 - ramp(w * 0.5, w + 0.25, Math.min(m, every - m)); };
const HITS = [[18, 16, 30, 4.4], [16, -24, 40, 4.2], [44, 8, 12, 5], [13, 27, 24, 3.8], [18, -8, 62, 4], [20, 4, 16, 3.6], [18, -14, 24, 4.6], [15, 22, 44, 4.4], [16, 14, 62, 4.2], [30, -33, 14, 5], [-20, 30, 7, 4.6], [14, -28, 20, 4], [17, -20, 34, 4], [50, 0, 46, 4], [10, 0, 24, 4]];

export function colourOf(t, side, stage) {
  const { p, n, piece, edge, ao } = t, mat = piece.mat, [x, y, z] = p;
  const blot = fbm3(p, 0.09, 11), mid = fbm3(p, 0.35, 23), grain = noise3(p, 1.7, 3), wall = 1 - Math.abs(n[2]), run = noise3([x * 0.9, y * 0.9, z * 0.09], 1, 31);
  let c, wear = 0.5, rust = 0.5;
  switch (mat) {
    case "hull": {
      c = times(side.hull, 0.88 + 0.26 * blot);
      const a = Math.abs(y), s = Math.sign(y);
      if (n[0] < -0.6) c = times([0.2, 0.2, 0.185], 0.85 + 0.3 * blot);                                  // the shield's inside, toward the man: grey
      else if (n[0] > 0.6) {
        if (piece.name === "wing") {
          if (emblem(-y, z, side.team, s * -20.6, 33, 8.2)) c = times(PALE, 0.92);
          c = times(c, 1 - 0.5 * Math.max(line(z, 200, 0.18, 21), a > 11.4 && a < 11.9 ? 0.8 : 0));
          if (Math.abs(a - 10.4) < 0.5 && mod(z, 4.6) < 1.0) c = times(c, 0.6);                             // rivets
          if (z > 48.2) c = times(PALE, 0.8);
        }
        if (piece.name === "visor") { if (z < 58.4) c = times(PALE, 0.8); if (a < 0.3) c = times(c, 0.5); if (mod(a, 9) < 0.9 && z > 63.2 && z < 64.2) c = times(c, 0.6); }
        if (piece.name === "lowplate" && z < P + 8) c = mod(y + z, 5) < 2.5 ? YEL : BLACK;
      }
      break;
    }
    case "steelpaint": c = times([0.265, 0.28, 0.215], 0.82 + 0.36 * blot); break;                       // the pedestal and the cradle: field green
    case "dark": c = times([0.17, 0.168, 0.16], 0.82 + 0.42 * blot); break;
    case "steel": c = times([0.36, 0.36, 0.34], 0.78 + 0.3 * blot + 0.12 * grain); wear = 0.25; rust = 0.6; break;
    case "black": c = times([0.075, 0.075, 0.08], 0.85 + 0.4 * blot); wear = 0; rust = 0; break;
    case "rubber": c = times([0.06, 0.06, 0.062], 0.9 + 0.4 * grain); if (mod(z, 1.1) < 0.4) c = times(c, 0.6); wear = 0; rust = 0; break;
    case "gun": c = times([0.125, 0.127, 0.13], 0.85 + 0.35 * blot); wear = 0.35; rust = 0.12; if (piece.name === "brake" && Math.abs(n[1]) > 0.5) c = [0.02, 0.02, 0.02]; if (piece.name === "breech" && Math.abs(n[1]) > 0.7 && x > -9.4 && x < -8.4) c = times(PALE, 0.7); break;
    case "gunsteel": c = times([0.23, 0.235, 0.24], 0.85 + 0.3 * blot); if (piece.name === "tube" && x > MUZZLE - 28 && x < MUZZLE - 18.6 && mod(x - MUZZLE, 3.2) < 1.5) c = times(PALE, 0.85); wear = 0.4; rust = 0.1; break;
    case "bore": c = [0.01, 0.01, 0.01]; wear = 0; rust = 0; break;
    case "brass": c = times([0.62, 0.45, 0.16], 0.85 + 0.3 * grain); if (z < P + 6) c = times(c, 0.6); wear = 0; rust = 0; break;
    case "shell": c = times([0.17, 0.18, 0.17], 0.9 + 0.2 * grain); if (z > P + 20.4 && z < P + 22) c = [0.7, 0.13, 0.08]; if (z > P + 26.8) c = [0.55, 0.55, 0.52]; wear = 0; rust = 0; break;   // a red band, a bright hard tip: against armour
    case "lens": c = n[0] > 0.7 ? [0.2, 0.42, 0.5] : [0.1, 0.1, 0.1]; wear = 0; rust = 0; break;
    case "olive": c = times([0.27, 0.285, 0.185], 0.85 + 0.34 * blot); if (piece.name === "rack" && Math.abs(n[1]) > 0.7 && Math.abs(z - P - 2.8) < 0.7 && Math.abs(x + 15.5) < 6) c = YEL; break;
    case "hazard": c = mod(Math.atan2(y, x) * 36.6 + z, 5.2) < 2.6 ? YEL : BLACK; break;
    case "floor": {
      c = times([0.215, 0.215, 0.2], 0.82 + 0.36 * blot);
      if (n[2] > 0.7) {                                                                                 // tread plate; trodden bright where he goes round
        const a = mod(x + y, 3), b = mod(x - y, 3), odd = (Math.floor((x + y) / 3) + Math.floor((x - y) / 3)) & 1;
        if (odd ? Math.abs(a - 1.5) < 0.42 && Math.abs(b - 1.5) < 1.1 : Math.abs(b - 1.5) < 0.42 && Math.abs(a - 1.5) < 1.1) c = times(c, 1.5);
        const r = Math.hypot(x, y); c = mix(c, [0.37, 0.36, 0.33], 0.4 * ramp(16, 20, r) * ramp(35, 28, r) * (0.5 + 0.8 * mid));
      }
      wear = 0.4; break;
    }
    case "sand": c = times(mix([0.5, 0.44, 0.31], [0.4, 0.38, 0.25], ramp(0.42, 0.6, noise3([x, y, z], 0.09, 7))), 0.82 + 0.22 * mid + 0.14 * grain); c = times(c, 1 - 0.32 * line(z - t.box.mn[2], 200, 0.16, 4.4) * wall); wear = 0; rust = 0; break;
    default: c = [0.4, 0.4, 0.4];
  }
  const more = stage * 0.12;
  if (rust) c = mix(c, times(RUST, 0.8 + 0.4 * grain), Math.min(0.9, rust * (1 + 0.5 * stage)) * Math.max(0.8 * ramp(0.68 - more, 0.82 - more, blot * 0.6 + mid * 0.4), 0.7 * wall * ramp(0.78 - more, 0.94 - more, run) * ramp(0.35, 0.6, mid)));
  const rub = ramp(0.46 - more, 0.66 - more, fbm3(p, 0.28, 61));
  if (wear) c = mix(c, times(BARE, 0.8 + 0.3 * grain), (0.12 + 0.75 * rub) * Math.min(1, wear * 1.6) * (1 - ramp(0.12, 0.62 + 0.3 * stage, edge)));
  if (stage && !["black", "rubber", "brass", "shell", "lens", "bore"].includes(mat)) {
    c = mix(c, SOOT, (stage === 1 ? 0.45 : 0.72) * ramp(stage === 1 ? 0.55 : 0.47, 0.68, fbm3(p, 0.055, 141)));
    if (stage === 2 && wear) c = mix(c, mix(SOOT, RUST, mid), 0.7 * ramp(0.52, 0.62, fbm3(p, 0.12, 145)));
    for (const [hx, hy, hz, r] of HITS.slice(0, stage === 1 ? 6 : HITS.length)) {
      const d = Math.hypot(x - hx, y - hy, z - hz) * (0.85 + 0.35 * noise3(p, 0.9, 77));
      if (d < r * 2.4) c = mix(c, SOOT, 0.7 * (1 - ramp(r * 0.7, r * 2.4, d)));
      if (z > hz && z < hz + 14 && Math.hypot(x - hx, y - hy) < r * (0.7 + (z - hz) / 20) && wall > 0.5) c = mix(c, SOOT, 0.5 * (1 - (z - hz) / 14));
      if (d < r * 0.72) c = times(BARE, 1.15); if (d < r * 0.52) c = [0.02, 0.018, 0.016];
    }
  }
  c = mix(c, [0.07, 0.06, 0.05], 0.5 * ramp(0.7, 0.2, ao));
  c = mix(c, DUST, 0.16 * ramp(0.5, 0.9, n[2]) * ramp(0.4, 0.6, mid) + 0.3 * ramp(13, 1, z) * (mat === "sand" ? 0.4 : 1));
  return times(c, (0.4 + 0.66 * ao) * (0.9 + 0.13 * n[2]) * 1.06);
}
