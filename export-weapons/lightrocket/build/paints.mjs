// The launcher's materials, painted by place on the shape: chipped olive paint, brushed metal, printed bands and orders on the tube.
import { fbm3, noise3, mix, times, ramp } from "../../sentrykit/build/bake.mjs";
import { labels } from "../../satchel/build/lib.mjs"; import { SIDES, lamp } from "../../satchel/build/paints.mjs";
const label = labels(new URL("../../satchel/source/", import.meta.url));
export { lamp };
export const TUBE = { neutral: [0.285, 0.3, 0.18], blue: [0.24, 0.285, 0.27], red: [0.33, 0.27, 0.165] };
const BARE = [0.5, 0.49, 0.47], RUST = [0.36, 0.19, 0.09], INK = [0.82, 0.79, 0.64], frac = (v) => v - Math.floor(v);
export function colourOf(t, sideName, px = 0.1) {
  const { p, n, piece, edge, ao } = t, [x, y, z] = p, S = SIDES[sideName];
  const blot = fbm3(p, 0.4, 11), fine = fbm3(p, 2.8, 23), grain = noise3(p, 8, 3), r = Math.hypot(y, z), ang = Math.atan2(z, y); // ang: 0 the left side, up on top
  let c, wear = 0, rust = 0;
  switch (piece.mat) {
    case "olive": {
      c = times(TUBE[sideName], 0.84 + 0.32 * blot + 0.06 * grain); wear = 0.1; rust = 0.45;
      if (piece.name === "tube") {
        // printed on the left, reading from behind to ahead, and once more on the right
        for (const s of [1, -1]) {
          const a = s > 0 ? ang : (ang > 0 ? Math.PI - ang : -Math.PI - ang), h = a * r; if (Math.abs(a) > 1.5) continue;
          const put = (name, x0, w, h0, tall, k = 1, col = INK) => { const u = s > 0 ? (x0 + w / 2 - x) / w : (x - x0 + w / 2) / w, v = (h0 + tall / 2 - h) / tall; const g = label(name, u, v, px / w, px / tall); c = mix(c, col, k * g * (0.66 + 0.3 * fine)); };
          put("lr", -5.7, 7.9, 0.45, 1.75); put("steps", 0.15, 2.5, 0.3, 2.9, 0.95); put("blast", -10.95, 2.4, 0.6, 0.8);
        }
        // a hazard band before the bumper
        if (x < -14.9) c = frac((x + ang * r) / 1.5) < 0.5 ? [0.74, 0.55, 0.1] : [0.08, 0.08, 0.07];
      }
      if (piece.name === "collar") { const g = label("front", 0.5 + (11.2 - x) / 3.2, 0.5 - ang * r / 0.8, px / 3.2, px / 0.8); if (y > 0) c = mix(c, INK, 0.9 * g); }
      break;
    }
    case "metal": { // the front tube: phosphated, with long scratches from being slid
      c = times([0.2, 0.205, 0.2], 0.85 + 0.3 * blot); const s = noise3([x * 0.12, ang * 9, 1], 1, 5); c = mix(c, [0.4, 0.4, 0.39], 0.65 * ramp(0.72, 0.9, s) * (0.4 + fine)); wear = 0.08;
      if (x > 6 && x < 8.6) { const u = Math.abs(ang) < 0.35 ? 1 : 0, d = Math.abs(ang * r) - (x - 6.3) * -0.35 - 0.7; if (u && d < 0 && x > 6.4 && x < 8.2) c = mix(c, [0.78, 0.6, 0.12], 0.9); } // an arrow to the muzzle
      break;
    }
    case "steel": c = times([0.42, 0.42, 0.41], 0.8 + 0.28 * blot + 0.12 * grain); wear = 0.08; rust = 0.35; break;
    case "dark": c = times([0.13, 0.135, 0.135], 0.85 + 0.35 * blot + 0.1 * grain); wear = 0.1; if (piece.name === "nozzle") c = mix(c, [0.05, 0.045, 0.04], 0.7 * ramp(-19.4, -20.4, x)); break;
    case "black": c = [0.035, 0.035, 0.04]; break;
    case "rubber": { const q = piece.name.includes("grip") ? z / 0.5 : piece.name === "rest" ? x / 0.7 : x / 0.6; c = times([0.085, 0.085, 0.09], 0.62 + 0.65 * Math.sin(frac(q) * Math.PI) + 0.15 * grain); break; }
    case "side": c = times(S.side, 0.86 + 0.24 * blot); wear = 0.09; break;
    case "red": c = times([0.64, 0.07, 0.05], 0.85 + 0.25 * blot); wear = 0.05; break;
    case "yellow": c = times([0.8, 0.62, 0.1], 0.85 + 0.25 * blot); break;
    case "warhead": c = times(x > 18.0 ? [0.62, 0.42, 0.12] : [0.2, 0.22, 0.13], 0.9 + 0.2 * blot); break;
    case "web": { c = times([0.19, 0.18, 0.13], 0.85 + 0.25 * blot + 0.16 * Math.sin(x * 17) * Math.sin(y * 26)); break; }
    default: throw new Error(piece.mat);
  }
  if (rust) c = mix(c, times(RUST, 0.8 + 0.4 * grain), rust * ramp(0.66, 0.8, blot) * (0.5 + fine));
  // paint chipped off along the edges and in a few places of the tube
  if (piece.name === "tube") c = mix(c, times(BARE, 0.8), 0.75 * ramp(0.71, 0.75, fbm3(p, 1.3, 91)));
  if (wear) { const k = ramp(0.42, 0.68, fbm3(p, 0.9, 61)); c = mix(c, times(BARE, 0.8 + 0.3 * grain), (0.25 + 0.65 * k) * (1 - ramp(wear * 0.3, wear + 0.1, edge))); }
  c = mix(c, [0.07, 0.06, 0.05], 0.5 * ramp(0.75, 0.25, ao));
  return times(c, (0.42 + 0.64 * ao) * (0.95 + 0.13 * n[2]));
}
