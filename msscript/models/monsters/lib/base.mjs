// Shared by the monsters' build scripts (msscript/models/monsters): SMAK, the colour ramps of the Mars outpost's
// look (gunmetal, hazard yellow, red Martian dust), and the paint helpers. The paint is hand-placed marks and edges
// over the old model's broad shading (blurred, so none of the old art's detail is kept), baked to few levels with
// an ordered dither, as the owner's standard asks for GoldSrc-like textures. Nothing here is Valve's, TS's or Classic's art.
import { mkdirSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
import { dirname } from "node:path";

// SMAK (SMAK_DIR) and Classic's models (MSC_MODELS, MSRevive/assets, GPLv3: Half-Life's msc/models), from msscript/paths.mjs
import { paths } from "../../../paths.mjs";
export const SMAK_DIR = paths.SMAK_DIR;
export const MSR_MODELS = paths.MSC_MODELS;
export const smak = await import(pathToFileURL(SMAK_DIR + "/src/index.mjs").href);
export const { workshop } = smak;
const { mix, seeded } = workshop;
export { mix };

export const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
export const fract = (v) => v - Math.floor(v);
export const hex = (h) => [(h >> 16 & 255) / 255, (h >> 8 & 255) / 255, (h & 255) / 255];
export const lum = (c) => 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
export const times = (c, k) => [clamp(c[0] * k, 0, 1), clamp(c[1] * k, 0, 1), clamp(c[2] * k, 0, 1)];

/** A colour along stops [[t, [r,g,b]], ...] (t rising), t clamped. */
export function ramp(stops, t) {
  if (t <= stops[0][0]) return stops[0][1];
  for (let i = 1; i < stops.length; i++)
    if (t <= stops[i][0]) return mix(stops[i - 1][1], stops[i][1], (t - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]));
  return stops.at(-1)[1];
}
// The palette: H9/TS's cold gunmetal and black, the outpost's hazard yellow, red Martian dust, a red optic
export const GUN = [[0, hex(0x07090b)], [0.3, hex(0x1a1f24)], [0.65, hex(0x3a424a)], [1, hex(0x7b8790)]];
export const DARK = [[0, hex(0x040506)], [0.5, hex(0x101316)], [1, hex(0x2a3036)]];
export const STEEL = [[0, hex(0x2b3238)], [0.5, hex(0x77828a)], [1, hex(0xc3ccd1)]];
export const HAZ = [[0, hex(0x2a1f03)], [0.5, hex(0x9c7406)], [1, hex(0xe6b412)]];
export const DUST = [[0, hex(0x24100a)], [0.5, hex(0x6b2e1a)], [1, hex(0xa5522d)]];
export const RED = [[0, hex(0x3a0404)], [0.5, hex(0xb01010)], [1, hex(0xff4a2a)]];
export const GLOW = [[0, hex(0x1a2a05)], [0.5, hex(0x6fb515)], [1, hex(0xc8ff4a)]];

/** A repeatable hash in 0..1 of two whole numbers (hand-placed marks pick their cells by it; it is not noise to look at). */
export function hash(x, y, seed = 0) {
  let h = (Math.imul(x | 0, 374761393) + Math.imul(y | 0, 668265263) + Math.imul(seed | 0, 2246822519)) | 0;
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967295;
}
/** 1 on a hazard stripe: diagonal bands `w` pixels wide along (u + v). */
export const stripe = (u, v, w = 6) => (Math.floor((u + v) / w) & 1);
/** Panel seams: 1 on a seam line of a grid with cells `cu` by `cv` pixels, offset by (ou, ov). */
export const seam = (u, v, cu, cv, ou = 0, ov = 0) => (Math.floor(u - ou) % cu === 0 || Math.floor(v - ov) % cv === 0) ? 1 : 0;
/** A scratch: a short slanted line of 1-pixel width placed by cell: 1 where one of the cell's scratches passes. */
export function scratch(u, v, seed, density = 0.12) {
  const cx = Math.floor(u / 12), cy = Math.floor(v / 12);
  if (hash(cx, cy, seed) > density) return 0;
  const ang = hash(cx, cy, seed + 1) * 1.2 - 0.6 + (hash(cx, cy, seed + 2) > 0.5 ? 0 : Math.PI / 2);
  const ox = cx * 12 + 3 + hash(cx, cy, seed + 3) * 6, oy = cy * 12 + 3 + hash(cx, cy, seed + 4) * 6;
  const dx = u - ox, dy = v - oy, c = Math.cos(ang), s = Math.sin(ang);
  const along = dx * c + dy * s, across = -dx * s + dy * c;
  return Math.abs(along) < 4.5 && Math.abs(across) < 0.6 ? 1 : 0;
}
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
/** The last pass: each channel cut to few levels with an ordered dither, so the paint holds flat clusters and hard steps. */
export const bake = (levels = 20, dither = 0.55) => ({ rgb, u, v }) => {
  const b = (BAYER[(Math.floor(v) & 3) * 4 + (Math.floor(u) & 3)] + 0.5) / 16 - 0.5;
  return rgb.map((c) => clamp(Math.round(clamp(c, 0, 1) * (levels - 1) + b * dither) / (levels - 1), 0, 1));
};

export function writePng(path, img) {
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, smak.png(img.width, img.height, img.rgba));
}
export const flatTexture = (name, grey = 0x333333) => {
  const palette = new Uint8Array(768); palette.set([grey >> 16, (grey >> 8) & 255, grey & 255], 0);
  return { name, width: 8, height: 8, pixels: new Uint8Array(64), palette, flags: 0 };
};
export { seeded };

/**
 * MN: every pixel of a painted texture that no triangle wears takes the colour of the nearest one that does. `paint`
 * repaints only the worn pixels, so the old picture stayed around the islands (Classic's bones and chain mail, the
 * spider's photograph); the game resamples a texture whose sides are not powers of two and draws far models from
 * smaller mip levels, which mix those pixels into the islands' edges. Textures of `skip` (blanked ones) are left.
 * Worn pixels are found by painting a copy magenta through the same pose. Returns { mdl, filled: { name: pixels } }.
 */
export function fillUnworn(mdl, { pose, skip = [] } = {}) {
  const names = smak.readMdl(mdl).textures.map((t) => t.name).filter((n) => !skip.includes(n));
  const marked = smak.paint(mdl, () => [1, 0, 1], { pose, only: names }).mdl;
  const filled = {};
  for (const name of names) {
    const was = smak.textureOf(mdl, name), mark = smak.textureOf(marked, name);
    const { width: w, height: h } = was;
    const worn = new Uint8Array(w * h);
    for (let i = 0; i < w * h; i++) {
      const p = mark.pixels[i] * 3, pal = mark.palette;
      worn[i] = pal[p] > 240 && pal[p + 1] < 16 && pal[p + 2] > 240 ? 1 : 0;
    }
    const pixels = Uint8Array.from(was.pixels);
    const queue = [];
    for (let i = 0; i < w * h; i++) if (worn[i]) queue.push(i);
    if (!queue.length || queue.length === w * h) continue;
    const done = Uint8Array.from(worn);
    for (let q = 0; q < queue.length; q++) {
      const i = queue[q], x = i % w, y = (i / w) | 0;
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
        const j = ny * w + nx;
        if (done[j]) continue;
        done[j] = 1;
        pixels[j] = pixels[i];
        queue.push(j);
      }
    }
    filled[name] = w * h - worn.reduce((a, b) => a + b, 0);
    mdl = smak.replaceTexture(mdl, name, { ...was, pixels }, { quiet: true });
  }
  return { mdl, filled };
}
