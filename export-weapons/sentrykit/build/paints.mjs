// The sentry's materials (export-map/h9_drainage/turret.mjs, paintMat: the same colours, the scrap turret's hull, dark steel, bare steel, brass,
// hazard stripes, olive and rust) painted by place: worn bare along the outer edges, rust running down from the seams, grime where the light
// does not reach, and few loose specks, so it stays clean when it is held up to the eye.
import { fbm3, noise3, mix, times, ramp } from "./bake.mjs";

export const SIDES = {
  neutral: { hull: [0.29, 0.285, 0.2], glow: [1, 0.66, 0.16] },
  blue: { hull: [0.2, 0.32, 0.48], glow: [0.45, 0.8, 1] },
  red: { hull: [0.5, 0.13, 0.09], glow: [1, 0.32, 0.16] },
};
const BARE = [0.47, 0.455, 0.43], RUST = [0.38, 0.19, 0.08], DUST = [0.36, 0.31, 0.24];
// how far into a line `w` wide (drawn every `every`) a place is: 0 to 1, soft at its edges
const line = (v, every, w, off = 0) => { const m = ((((v - off) % every) + every) % every); return 1 - ramp(w * 0.6, w + 0.14, Math.min(m, every - m)); };

/** The colour of one texel of a piece: `t` as bake.mjs's sample gives it, `side` of SIDES. */
export function colourOf(t, side) {
  const { p, n, piece, edge, ao } = t, mat = piece.mat;
  const blot = fbm3(p, 0.32, 11), fine = fbm3(p, 2.6, 23), grain = noise3(p, 7, 3);
  const run = noise3([p[0] * 2.2, p[1] * 2.2, p[2] * 0.22], 1, 31), wall = 1 - Math.abs(n[2]);
  let c, wear = 0.16, rust = 0.5;
  switch (mat) {
    case "hull": {
      c = times(side.hull, 0.9 + 0.24 * blot);
      // the armour's seams, and rivets beside them
      const other = Math.abs(n[2]) > 0.7 ? p[1] : p[2];
      if (piece.name === "receiver" && Math.abs(n[0]) < 0.7) c = times(c, 1 - 0.55 * line(p[0], 6.2, 0.07, 4.6));
      if (piece.name === "cheek") c = times(c, 1 - 0.55 * line(p[2], 40, 0.08, -7.2));
      if (piece.name === "receiver" && Math.abs(n[0]) < 0.7) c = mix(c, BARE, 0.8 * line(p[0], 6.2, 0.1, 5.35) * line(other, 1.7, 0.1));
      break;
    }
    case "dark": c = times([0.17, 0.165, 0.16], 0.85 + 0.4 * blot); wear = 0.12; break;
    case "steel": c = times([0.43, 0.43, 0.41], 0.8 + 0.3 * blot + 0.1 * grain); wear = 0.08; rust = 0.35; break;
    case "black": c = times([0.075, 0.075, 0.08], 0.85 + 0.5 * blot); wear = 0.06; rust = 0.1; break;
    case "bore": return [0.015, 0.015, 0.015];
    case "rubber": {
      // moulded rings across the bar, a sheen on their crowns
      const s = ((p[2] % 0.62) + 0.62) % 0.62 / 0.62, crown = Math.sin(s * Math.PI);
      c = times([0.1, 0.1, 0.105], 0.55 + 0.75 * crown + 0.15 * grain); wear = 0; rust = 0; break;
    }
    case "brass": c = times([0.66, 0.5, 0.21], 0.8 + 0.3 * blot + 0.1 * grain); wear = 0; rust = 0.12; if (p[0] > 0.7) c = times([0.55, 0.3, 0.16], 0.9 + 0.2 * blot); break;
    case "hazard": {
      const a = Math.abs(n[0]) > 0.7 ? p[1] : p[0];
      c = ((Math.floor((a + p[2]) / 0.9) % 2) + 2) % 2 ? [0.72, 0.55, 0.1] : [0.08, 0.08, 0.07];
      c = times(c, 0.8 + 0.3 * blot); wear = 0.12; break;
    }
    case "olive": c = times([0.27, 0.28, 0.19], 0.85 + 0.35 * blot); if (piece.name === "ammobox") c = times(c, 1 - 0.45 * line(p[2], 30, 0.08, -4.2)); break;
    default: c = mix([0.3, 0.16, 0.08], [0.46, 0.27, 0.12], blot); wear = 0.1; break;
  }
  // rust: in broad stains and in runs down the walls
  c = mix(c, times(RUST, 0.75 + 0.5 * grain), rust * Math.max(ramp(0.66, 0.78, blot), 0.75 * wall * ramp(0.76, 0.9, run) * ramp(0.3, 0.6, fine)));
  // the paint worn off the outer edges in places, ragged and soft, not a line round everything
  const rubbed = ramp(0.46, 0.7, fbm3(p, 0.75, 61)), w = wear * (0.3 + 1.5 * fine);
  if (wear) c = mix(c, times(BARE, 0.8 + 0.3 * grain), (0.18 + 0.72 * rubbed) * (1 - ramp(w * 0.3, w + 0.16, edge)));
  // a few chips, only near the edges
  if (wear > 0.1 && edge < 1.1) c = mix(c, times(BARE, 0.75), 0.6 * rubbed * ramp(0.7, 0.76, fine));
  // grime in the corners, dust on what looks up, a little of the sky's light
  c = mix(c, [0.07, 0.06, 0.05], 0.55 * ramp(0.75, 0.25, ao));
  if (n[2] > 0.6) c = mix(c, DUST, 0.12 * fbm3(p, 0.8, 44));
  return times(c, (0.42 + 0.62 * ao) * (0.9 + 0.16 * n[2]));
}
/** The lamps' picture, full bright: the side's colour, hot in the middle. */
export function glowPicture(side) {
  const rgb = new Uint8Array(16 * 16 * 3);
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
    const d = Math.hypot(x - 7.5, y - 7.5) / 8, c = times(mix(side.glow, [1, 1, 1], 0.55 - d), y % 4 === 0 ? 0.8 : 1);
    rgb.set(c.map((v) => Math.round(255 * Math.min(1, v))), (y * 16 + x) * 3);
  }
  return { width: 16, height: 16, rgb };
}
