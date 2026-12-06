// Shared by the item models' build scripts: SMAK, the colour ramps, and the pixel pass that makes SMAK's kit
// pictures read as paint baked into a small texture (the owner's standard for GoldSrc-like textures), not clean noise.
import { mkdirSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
import { dirname } from "node:path";

// SMAK is the owner's model tool, its own repository (the repository's SMAK submodule; SMAK_DIR overrides it, see
// msscript/paths.mjs); TS's own models are read from TS_MODELS (default the repository's H9XASH/ts/models)
import { paths } from "../../paths.mjs";
export const SMAK_DIR = paths.SMAK_DIR;
export const TS_MODELS = paths.TS_MODELS;
export const smak = await import(pathToFileURL(SMAK_DIR + "/src/index.mjs").href);
export const kits = {
  sword: await import(pathToFileURL(SMAK_DIR + "/kits/swordkit.mjs").href),
  blunt: await import(pathToFileURL(SMAK_DIR + "/kits/bluntkit.mjs").href),
};
export const { workshop } = smak;
export const { noise, fbm, step, mix, times, bell, seeded } = workshop;
/** The paint is not noisy: where a pattern asked for noise it gets a flat middle value (hand-placed marks use `glyph`, a hash, for stencil print) */
export const calm = () => 0.5;
export const glyph = noise;
export const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
export const fract = (v) => v - Math.floor(v);

/** A colour along stops [[t, [r,g,b]], ...] (t rising), t clamped. */
export function ramp(stops, t) {
  if (t <= stops[0][0]) return stops[0][1];
  for (let i = 1; i < stops.length; i++)
    if (t <= stops[i][0]) return mix(stops[i - 1][1], stops[i][1], (t - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]));
  return stops.at(-1)[1];
}
export const hex = (h) => [(h >> 16 & 255) / 255, (h >> 8 & 255) / 255, (h & 255) / 255];

/** Short scratches as segments [x0, y0, x1, y1] over a field, from a seed: `field(x, y)` is 1 on one, 0 off. */
export function scratches(seed, { x0, x1, y0, y1, count, minLen = 1.2, maxLen = 5, slant = 0.35, width = 0.035 }) {
  const rnd = seeded(seed);
  const segs = [];
  for (let i = 0; i < count; i++) {
    const cx = x0 + rnd() * (x1 - x0), cy = y0 + rnd() * (y1 - y0);
    const len = minLen + rnd() * (maxLen - minLen), a = (rnd() - 0.5) * 2 * slant;
    segs.push([cx - Math.cos(a) * len / 2, cy - Math.sin(a) * len / 2, cx + Math.cos(a) * len / 2, cy + Math.sin(a) * len / 2, 0.5 + rnd() * 0.5]);
  }
  return (x, y) => {
    let best = 0;
    for (const [ax, ay, bx, by, k] of segs) {
      const dx = bx - ax, dy = by - ay, t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0, 1);
      const d = Math.hypot(x - (ax + t * dx), y - (ay + t * dy));
      if (d < width) best = Math.max(best, k);
    }
    return best;
  };
}

const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
/**
 * The pixel pass: the picture, brought down by `k` and cut to few levels a channel with an ordered dither, so
 * that it holds flat clusters of colour and hard texel steps as hand-baked paint does. `speck` adds one-texel
 * grime. Pictures are { width, height, rgb }.
 */
export function pixelPass(image, { k = 2, levels = 22, speck = 0, seed = 1, dither = 0 } = {}) {
  const small = k > 1 ? smak.shrink(image, k) : image;
  const { width, height, rgb } = small;
  const out = new Uint8Array(rgb.length);
  const rnd = seeded(seed);
  for (let y = 0; y < height; y++)
    for (let x = 0; x < width; x++) {
      const i = (y * width + x) * 3, b = (BAYER[(y & 3) * 4 + (x & 3)] + 0.5) / 16 - 0.5;
      const dark = rnd() < speck ? 0.78 : rnd() < speck * 0.6 ? 1.18 : 1;
      for (let c = 0; c < 3; c++) {
        const v = clamp(rgb[i + c] / 255 * dark, 0, 1) * (levels - 1) + b * dither;
        out[i + c] = Math.round(clamp(Math.round(v) / (levels - 1), 0, 1) * 255);
      }
    }
  return { width, height, rgb: out };
}

export function writePng(path, img) {
  mkdirSync(dirname(path), { recursive: true });
  let rgba = img.rgba;
  if (!rgba) { // a picture of three bytes a pixel
    rgba = new Uint8Array(img.width * img.height * 4);
    for (let i = 0, j = 0; i < img.rgb.length; i += 3, j += 4) rgba.set([img.rgb[i], img.rgb[i + 1], img.rgb[i + 2], 255], j);
  }
  writeFileSync(path, smak.png(img.width, img.height, rgba));
}
/** Moves a piece's triangles. */
export const shiftPiece = (piece, d) => ({ ...piece, tris: piece.tris.map((t) => t.map((c) => ({ ...c, p: [c.p[0] + d[0], c.p[1] + d[1], c.p[2] + d[2]] }))) });
