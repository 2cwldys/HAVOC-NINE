// The Strategy props' paints: concrete, sandbag canvas, olive drab, galvanised and sheet steel, hazard stripes, scorch and the
// dents and chips that wear them. Each returns an rgb colour (0 to 1) for a point of a surface: a = along, b = across, in
// units (the layout's own axes). `s` is a seed, and `level` is the skin family's wear (0 intact, 1 damaged, 2 wrecked).
import { W } from "./lib.mjs";

const { fbm, noise, mix, times, step, steel, rust, iron } = W;

export const OLIVE = [0.27, 0.3, 0.19];
export const YELLOW = [0.74, 0.58, 0.12];
export const BLACK = [0.035, 0.034, 0.032];
export const SOOT = [0.05, 0.045, 0.04];
export const BARE = [0.46, 0.45, 0.42];
export const RUSTBROWN = [0.34, 0.18, 0.09];

/** A soft blotch 0..1 at scale `k` (units a lump). */
export const blotch = (a, b, s, k = 0.3, n = 3) => fbm(a * k, b * k, s, n);

/** Concrete: a mottled grey, pitted with aggregate, a few hairline cracks. */
export function concrete(a, b, s, light = 1) {
  const v = (0.5 + 0.12 * (blotch(a, b, s, 0.35) - 0.5) + 0.04 * (fbm(a * 3, b * 3, s + 4, 2) - 0.5)) * light;
  let c = [v, v * 0.985, v * 0.955];
  const pit = noise(a * 2.7, b * 2.7, s + 9);
  if (pit > 0.8) c = times(c, 0.8);
  else if (pit < 0.1) c = times(c, 1.1);
  const hair = Math.abs(fbm(a * 0.6, b * 0.6, s + 13, 2) - 0.5);
  if (hair < 0.006) c = times(c, 0.6);
  return c;
}

/** Sandbag canvas: a khaki weave, its stitched seams, sand dirt in the creases. `tint` is the sack's own colour. */
export function canvas(a, b, s, tint = [0.6, 0.55, 0.39]) {
  const weave = 0.92 + 0.12 * (noise(a * 9, b * 9, s + 2) - 0.5) + 0.06 * (fbm(a * 0.8, b * 0.8, s, 2) - 0.5);
  let c = times(tint, weave);
  const seam = noise(a * 0.9, b * 40, s + 5) > 0.92;
  if (seam) c = times(c, 0.7);
  return mix(c, [0.45, 0.4, 0.28], 0.5 * step(0.62, 0.8, fbm(a * 0.4, b * 0.4, s + 21, 3)));
}

/** Olive drab paint, worn through at the edges and in the rubs to the bare grey metal beneath. */
export function olive(a, b, s, light = 1, wear = 0.5) {
  let c = times(OLIVE, (0.9 + 0.2 * (fbm(a * 0.9, b * 0.9, s, 3) - 0.5)) * light);
  const rub = step(1 - wear * 0.6, 1 - wear * 0.6 + 0.12, fbm(a * 2.4, b * 2.4, s + 7, 3));
  c = mix(c, times(BARE, light), rub * 0.85);
  return mix(c, RUSTBROWN, step(0.7, 0.85, fbm(a * 6, b * 6, s + 11, 2)) * 0.5 * rub);
}

/** Sheet steel: grey, scratched, with rust blooms. `much` raises the rust (-1 to 1). */
export const sheetSteel = (a, b, s, light = 1, much = 0) => steel(a, b, light, s, much);

/** Hazard stripes running across `a` at 45 degrees: black and yellow, the yellow faded. */
export function hazard(a, b, s, period = 8, faded = 0.25) {
  const t = (((a + b) / period) % 1 + 1) % 1;
  const yellow = t < 0.5;
  const fade = fbm(a * 1.3, b * 1.3, s + 40, 3);
  if (!yellow) return mix(BLACK, [0.1, 0.09, 0.08], fade * 0.5);
  return mix(YELLOW, [0.45, 0.4, 0.3], faded * step(0.45, 0.65, fade));
}

/** Soot and scorch: darkens a colour in blotches, by `amount` (0 to 1). */
export function scorch(c, a, b, s, amount) {
  const soot = step(0.42, 0.7, fbm(a * 0.5, b * 0.5, s + 60, 4));
  return mix(c, SOOT, soot * amount * 0.85);
}

/** Chips to the aggregate or the metal under the paint: a share `amount` of the surface (0 to 1). */
export const chips = (a, b, s, amount) => step(1 - amount * 0.5, 1 - amount * 0.5 + 0.06, fbm(a * 1.6, b * 1.6, s + 80, 3));

/** Cracks: thin dark lines where two noises meet. */
export const crack = (a, b, s, amount) => (Math.abs(fbm(a * 0.8, b * 0.8, s + 90, 2) - 0.5) < 0.012 * amount ? 0.55 : 1);

/** A bullet's or a shell's hole: dark, rimmed; `cx`, `cy` its middle, `r` its size. */
export function hole(c, a, b, cx, cy, r) {
  const d = Math.hypot(a - cx, b - cy);
  if (d < r) return mix(BLACK, c, d / r * 0.4);
  if (d < r * 1.5) return times(c, 0.6);
  return c;
}

/** Rust, from the workshop's own. */
export const rustOf = (a, b, s) => rust(a, b, s);
/** Iron, for a bolt or a frame. */
export const ironOf = (a, b, s, light = 1) => iron(a, b, light, s);
