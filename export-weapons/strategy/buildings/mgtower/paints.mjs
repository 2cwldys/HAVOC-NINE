// The MG Tower's paint, texel by texel from where each texel is on the shape; made as the Anti-Air Tower's (../aatower/paints.mjs), whose
// sides it shares, so that the two stand beside each other as one family. colourOf(t, side, stage): stage 0 intact, 1 damaged, 2 heavily.
import { fbm3, noise3, mix, times, ramp } from "../../../sentrykit/build/bake.mjs";
import { emblem } from "../lib.mjs";
import { SIDES } from "../aatower/paints.mjs";
import { P, BORE } from "./shape.mjs";
export { SIDES };

const BARE = [0.46, 0.45, 0.42], RUST = [0.36, 0.18, 0.08], DUST = [0.4, 0.35, 0.26], SOOT = [0.045, 0.04, 0.038], PALE = [0.82, 0.8, 0.74], YEL = [0.72, 0.55, 0.1], BLACK = [0.08, 0.08, 0.07];
const mod = (v, m) => ((v % m) + m) % m;
const line = (v, every, w, off = 0) => { const m = mod(v - off, every); return 1 - ramp(w * 0.5, w + 0.25, Math.min(m, every - m)); };
const HITS = [[20, 13, P + 52, 4], [28, 6, P - 2, 4.2], [20, -11, P + 40, 3.8], [-8, 28, P - 1, 4.2], [18, 18, 20, 4], [20, -4, P + 26, 3.6], [19, 8, P + 34, 4.4], [18, -16, P + 57, 4.4], [6, -28, P - 3, 4.6], [21, -20, P - 4, 4.4], [-22, 18, P - 3, 4.6], [4, 0, P + 15, 4], [27, -9, P + 1, 4], [19, 6, P + 63, 4], [-20, -20, 24, 4.4]];

export function colourOf(t, side, stage) {
  const { p, n, piece, edge, ao } = t, mat = piece.mat, [x, y, z] = p;
  const blot = fbm3(p, 0.09, 11), mid = fbm3(p, 0.35, 23), grain = noise3(p, 1.7, 3), wall = 1 - Math.abs(n[2]), run = noise3([x * 0.9, y * 0.9, z * 0.09], 1, 31);
  let c, wear = 0.5, rust = 0.5;
  switch (mat) {
    case "hull": {
      c = times(side.hull, 0.88 + 0.26 * blot);
      const out = n[0] * x + n[1] * y > 0;
      if (piece.name === "wing") {
        const s = Math.sign(y), a = Math.abs(y);
        if (n[0] > 0.6) {
          if (emblem(y * -1, z, side.team, s * -11.2, P + 48, 5.4)) c = times(PALE, 0.92);
          if (z > P + 63.2) c = times(PALE, 0.8);
          c = times(c, 1 - 0.5 * line(z, 200, 0.18, P + 38.6));
          if (Math.abs(a - 6.4) < 0.45 && mod(z, 4) < 0.9) c = times(c, 0.6);
        } else if (n[0] < -0.6) c = times([0.2, 0.2, 0.185], 0.85 + 0.3 * blot);                       // its inside, toward the man: grey
      } else if (piece.name === "lowplate") {
        if (n[0] > 0.6 && z < P + 21) c = mod(y + z, 4.2) < 2.1 ? YEL : BLACK;
        if (n[0] < -0.6) c = times([0.2, 0.2, 0.185], 0.85 + 0.3 * blot);
      } else {                                                                                       // the platform's skirt
        if (out && z > P + 0.9 && z < P + 2.7) c = times(PALE, 0.82);
        if (!out) c = times([0.2, 0.2, 0.185], 0.85 + 0.3 * blot);
      }
      break;
    }
    case "steelpaint": c = times([0.265, 0.28, 0.215], 0.82 + 0.36 * blot); break;                       // the legs and the pillar: field green
    case "dark": c = times([0.17, 0.168, 0.16], 0.82 + 0.42 * blot); break;
    case "steel": c = times([0.36, 0.36, 0.34], 0.78 + 0.3 * blot + 0.12 * grain); wear = 0.25; rust = 0.6; break;
    case "black": c = times([0.075, 0.075, 0.08], 0.85 + 0.4 * blot); wear = 0; rust = 0; break;
    case "rubber": c = times([0.06, 0.06, 0.062], 0.9 + 0.4 * grain); if (mod(z, 1.1) < 0.4) c = times(c, 0.6); wear = 0; rust = 0; break;
    case "gun": c = times([0.125, 0.127, 0.13], 0.85 + 0.35 * blot); wear = 0.35; rust = 0.12; if (piece.name === "receiver" && Math.abs(n[1]) > 0.7 && Math.abs(z - BORE - 0.4) < 0.9 && x > 9 && x < 14) c = [0.03, 0.03, 0.03]; break;
    case "gunsteel": c = times([0.23, 0.235, 0.24], 0.85 + 0.3 * blot); wear = 0.4; rust = 0.1; break;
    case "bore": c = [0.01, 0.01, 0.01]; wear = 0; rust = 0; break;
    case "brass": c = times([0.62, 0.45, 0.16], 0.85 + 0.3 * grain); wear = 0; rust = 0; if (x > 11.4) c = [0.42, 0.22, 0.1]; break;
    case "olive": c = times([0.27, 0.285, 0.185], 0.85 + 0.34 * blot);
      if (piece.name === "beltbox" && n[1] > 0.7 && Math.abs(z - BORE + 2.2) < 0.7) c = YEL;
      if (piece.name === "chest" && Math.abs(n[1]) > 0.7 && Math.abs(z - 7.4) < 0.8 && Math.abs(x - 4) < 5) c = YEL;
      break;
    case "hazard": c = mod(Math.atan2(y, x) * 28 + z, 4.6) < 2.3 ? YEL : BLACK; break;
    case "floor": {
      c = times([0.215, 0.215, 0.2], 0.82 + 0.36 * blot);
      if (n[2] > 0.7) {                                                                                 // tread plate; trodden bright where he goes round
        const a = mod(x + y, 3), b = mod(x - y, 3), odd = (Math.floor((x + y) / 3) + Math.floor((x - y) / 3)) & 1;
        if (odd ? Math.abs(a - 1.5) < 0.42 && Math.abs(b - 1.5) < 1.1 : Math.abs(b - 1.5) < 0.42 && Math.abs(a - 1.5) < 1.1) c = times(c, 1.5);
        const r = Math.hypot(x, y); c = mix(c, [0.37, 0.36, 0.33], 0.4 * ramp(9.5, 13, r) * ramp(24, 18, r) * (0.5 + 0.8 * mid));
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
  if (stage && !["black", "rubber", "brass", "bore"].includes(mat)) {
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
