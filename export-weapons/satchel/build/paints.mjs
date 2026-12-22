// The satchel charge's materials, painted by place on the shape: woven canvas and webbing, printed wrapping paper, worn steel, the side's plate.
import { fbm3, noise3, mix, times, ramp } from "../../sentrykit/build/bake.mjs";
import { labels } from "./lib.mjs";
import { BRICK } from "./shape.mjs";
const label = labels(new URL("../source/", import.meta.url));
export const SIDES = {
  neutral: { side: [0.62, 0.46, 0.13], glow: [1, 0.62, 0.12], cloth: [0.30, 0.285, 0.185] },
  blue: { side: [0.13, 0.32, 0.6], glow: [0.4, 0.78, 1], cloth: [0.25, 0.275, 0.25] },
  red: { side: [0.58, 0.1, 0.07], glow: [1, 0.26, 0.12], cloth: [0.315, 0.265, 0.18] },
};
const BARE = [0.5, 0.49, 0.47], RUST = [0.36, 0.19, 0.09], frac = (v) => v - Math.floor(v);
export function colourOf(t, sideName, px = 0.1) { // px: how big a texel is, in units
  const { p, n, piece, edge, ao } = t, S = SIDES[sideName], [x, y, z] = p;
  const blot = fbm3(p, 0.4, 11), fine = fbm3(p, 2.8, 23), grain = noise3(p, 8, 3);
  // two places on whatever face this is: a (across), b (up or ahead)
  const a = Math.abs(n[1]) > 0.7 ? x : y, b = Math.abs(n[2]) > 0.7 ? x : z;
  let c, wear = 0, rust = 0;
  switch (piece.mat) {
    case "canvas": {
      const weave = 0.5 + 0.25 * Math.sin(a * 21) + 0.25 * Math.sin(b * 21);
      c = times(S.cloth, 0.78 + 0.34 * blot + 0.12 * weave);
      const fold = noise3([x * 0.5, y * 0.35, z * 1.4], 1, 9); c = times(c, 0.86 + 0.28 * fold); // creases
      if (edge < 0.62) { // a hem, and the thread along it
        c = times(c, 1.1); if (edge > 0.36 && edge < 0.5) c = mix(c, times(S.cloth, frac((a + b) * 2.2) > 0.4 ? 1.65 : 0.5), 0.75);
        if (edge > 0.55) c = times(c, 0.78);
      }
      if (piece.name === "lip" && n[0] < -0.7) { const g = label("danger", (3.6 - y) / 7.2, (4.62 - z) / 1.45, px / 7.2, px / 1.45); c = mix(c, [0.8, 0.77, 0.66], g * (0.62 + 0.3 * fine)); }
      break;
    }
    case "web": {
      const across = piece.loop ? x + 2.9 : z - (piece.z ?? 0), run = piece.loop ? y + z : a;
      c = times(sideName === "neutral" ? [0.2, 0.19, 0.14] : [0.17, 0.17, 0.15], 0.85 + 0.25 * blot + 0.16 * Math.sin(run * 17) * Math.sin(across * 30));
      if (Math.abs(Math.abs(across) - 0.36) < 0.06) c = times(c, 1.45); // the two woven lines
      break;
    }
    case "paper": {
      c = times([0.56, 0.47, 0.31], 0.88 + 0.22 * blot); // a waxed wrapper, folded over at both ends
      const u = (y - piece.y), v = z - BRICK.z;
      if (Math.abs(v) > 3.35) c = times(c, 0.86 - 0.1 * Math.sin(u * 7));
      if (n[0] < -0.7) {
        const g = label("brick", 0.5 - v / 7.6, 0.5 + u / 1.9, px / 7.6, px / 1.9); c = mix(c, [0.13, 0.1, 0.07], 0.85 * g * (0.75 + 0.4 * fine));
        const band = 1 - ramp(0.26, 0.34, Math.abs(Math.abs(u) - 1.0)); c = mix(c, [0.6, 0.13, 0.07], 0.8 * band * (1 - ramp(3.0, 3.1, Math.abs(v))));
      }
      c = times(c, 1 - 0.18 * ramp(0.62, 0.7, fbm3(p, 1.5, 77))); // creased, a little greasy
      break;
    }
    case "steel": c = times([0.44, 0.44, 0.43], 0.8 + 0.28 * blot + 0.12 * grain); wear = 0.08; rust = 0.35;
      if (piece.name === "buckle") { const d = Math.max(Math.abs(y - piece.at[0]) / 0.85, Math.abs(z - piece.at[1]) / 0.75); c = times(c, 1.25); if (d < 0.62) c = [0.09, 0.09, 0.08]; if (Math.abs(y - piece.at[0]) < 0.12) c = times([0.5, 0.5, 0.48], 0.9 + 0.2 * grain); }
      if (piece.name === "backplate" && n[0] > 0.7) { c = times([0.24, 0.25, 0.24], 0.85 + 0.35 * blot); wear = 0.16; { const g = label("pull", 0.5 + y / 3.4, (4.32 - z) / 0.95, px / 3.4, px / 0.95); c = mix(c, [0.75, 0.73, 0.64], 0.8 * g); } }
      break;
    case "dark": c = times([0.135, 0.14, 0.14], 0.85 + 0.35 * blot + 0.1 * grain); wear = 0.1; if (piece.name === "magnet" && n[0] > 0.7) c = times([0.36, 0.36, 0.37], 0.8 + 0.3 * fine); break;
    case "black": c = [0.05, 0.05, 0.055]; break;
    case "rubber": { const s = frac(z / 0.55); c = times([0.095, 0.095, 0.1], 0.6 + 0.7 * Math.sin(s * Math.PI) + 0.15 * grain); break; }
    case "side": c = times(S.side, 0.86 + 0.22 * blot); wear = 0.1; break;
    case "red": c = times([0.62, 0.07, 0.05], 0.85 + 0.25 * blot); break;
    case "yellow": c = times([0.78, 0.6, 0.1], 0.85 + 0.25 * blot); break;
    case "hazard": c = frac((y + z) / 1.7) < 0.5 ? [0.76, 0.57, 0.1] : [0.07, 0.07, 0.065]; c = times(c, 0.8 + 0.3 * blot); break;
    default: throw new Error(piece.mat);
  }
  if (rust) c = mix(c, times(RUST, 0.8 + 0.4 * grain), rust * ramp(0.62, 0.78, blot));
  if (wear) { const r = ramp(0.42, 0.68, fbm3(p, 0.9, 61)); c = mix(c, times(BARE, 0.8 + 0.3 * grain), (0.25 + 0.65 * r) * (1 - ramp(wear * 0.3, wear + 0.1, edge))); }
  c = mix(c, [0.07, 0.06, 0.05], 0.5 * ramp(0.75, 0.25, ao)); // dirt where nothing rubs
  return times(c, (0.42 + 0.64 * ao) * (0.94 + 0.14 * n[2]));
}
const picture = (w, h, fn) => { const rgb = new Uint8Array(w * h * 3); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) rgb.set(fn(x, y).map((v) => Math.round(255 * Math.min(1, Math.max(0, v)))), (y * w + x) * 3); return { width: w, height: h, rgb }; };
/** The lamp: the side's colour, hot in the middle. */
export const lamp = (s) => picture(16, 16, (x, y) => times(mix(SIDES[s].glow, [1, 1, 1], 0.6 - Math.hypot(x - 7.5, y - 7.5) / 8), 1));
/** The counter: 00:12 in seven lit bars a digit, the unlit ones faint. */
const LIT = { 0: "abcdef", 1: "bc", 2: "abged" };
export const counter = (s) => picture(64, 32, (x, y) => {
  const g = SIDES[s].glow, dim = times(g, 0.07 + (y % 2) * 0.02); let v = 0;
  [[5, 0], [18, 0], [36, 1], [49, 2]].forEach(([ox, d]) => {
    const X = x - ox, Y = y - 5; if (X < 0 || X > 9 || Y < 0 || Y > 21) return;
    const seg = Y <= 2 && X > 0 && X < 9 ? "a" : Y >= 19 && X > 0 && X < 9 ? "d" : Math.abs(Y - 10.5) < 1.6 && X > 0 && X < 9 ? "g" : X >= 7 ? (Y < 10 ? "b" : "c") : X <= 2 ? (Y < 10 ? "f" : "e") : "";
    if (seg) v = Math.max(v, LIT[d].includes(seg) ? 1 : 0.14);
  });
  if ((x === 31 || x === 32) && (Math.abs(y - 11) < 1.5 || Math.abs(y - 20) < 1.5)) v = 1;
  return mix(dim, mix(g, [1, 1, 1], 0.25), v);
});
/** The detonator's little screen: how well it hears the charge, five bars. */
export const bars = (s) => picture(16, 16, (x, y) => { const g = SIDES[s].glow, k = Math.floor((x - 0.5) / 3), on = x % 3 !== 0 && k >= 0 && k < 5 && y > 12 - k * 2.4 && y < 15; return on ? mix(g, [1, 1, 1], 0.2) : times(g, 0.1); });
