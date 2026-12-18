// Rustwater's own textures, drawn here from noise (nothing to license), into out/h9rustwater.wad; and out/textures.png to look at.
//   node textures.mjs
// Every picture tiles: its noise wraps at the picture's edge. 256 x 256 each; the ground wears them at scale 4 (one repeat in 1,024 units).
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { K, M, OUT, OWN_WAD } from "./lib.mjs";
import { hash } from "./kit.mjs";
mkdirSync(OUT, { recursive: true });
const N = 256;

/** Value noise that wraps every `cells` cells across the picture: 0..1 at (u, v) in 0..1. */
function wrapNoise(u, v, cells, seed) {
  const x = u * cells, y = v * cells, i = Math.floor(x), j = Math.floor(y), f = x - i, g = y - j;
  const s = (a, b) => hash(((a % cells) + cells) % cells, ((b % cells) + cells) % cells, seed);
  const p = f * f * (3 - 2 * f), q = g * g * (3 - 2 * g);
  return (s(i, j) * (1 - p) + s(i + 1, j) * p) * (1 - q) + (s(i, j + 1) * (1 - p) + s(i + 1, j + 1) * p) * q;
}
const layers = (u, v, seed, from = 4, octaves = 5) => { let t = 0, k = 1, m = 0; for (let o = 0; o < octaves; o++) { t += k * wrapNoise(u, v, from << o, seed + o * 13); m += k; k *= 0.55; } return t / m; };
/** Cells that wrap: the distances to the nearest and second-nearest of `cells` x `cells` jittered points. */
function cellsAt(u, v, cells, seed) {
  const x = u * cells, y = v * cells, i = Math.floor(x), j = Math.floor(y);
  let d1 = 9, d2 = 9, id = 0;
  for (let a = -1; a <= 1; a++) for (let b = -1; b <= 1; b++) {
    const ci = i + a, cj = j + b, wi = ((ci % cells) + cells) % cells, wj = ((cj % cells) + cells) % cells;
    const px = ci + hash(wi, wj, seed), py = cj + hash(wi, wj, seed + 1), d = Math.hypot(x - px, y - py);
    if (d < d1) { d2 = d1; d1 = d; id = wi * 977 + wj; } else if (d < d2) d2 = d;
  }
  return { d1, d2, id };
}
const mix = (a, b, t) => a.map((v, k) => v + (b[k] - v) * t);
const speck = (u, v, seed, share) => hash(Math.floor(u * N), Math.floor(v * N), seed) < share;

const DRAW = {
  // the valley's dust: ochre-grey, pebbles, a few dark stains
  st_dust: (u, v) => { let c = mix([92, 84, 72], [134, 122, 104], layers(u, v, 1)); c = mix(c, [92, 82, 70], Math.max(0, layers(u, v, 9, 2, 3) - 0.62) * 2.2); if (speck(u, v, 3, 0.03)) c = mix(c, [70, 60, 50], 0.6); if (speck(u, v, 4, 0.02)) c = mix(c, [200, 186, 160], 0.5); return c; },
  // burned ground: soot, grey ash in drifts, a rare ember of rust
  st_ash: (u, v) => { let c = mix([56, 53, 50], [100, 95, 88], layers(u, v, 21) ** 1.3); c = mix(c, [124, 118, 108], Math.max(0, layers(u, v, 22, 3, 3) - 0.6) * 2); if (speck(u, v, 23, 0.008)) c = [150, 70, 34]; return c; },
  // the river's bed: pale mud dried into plates, the cracks dark
  st_bed: (u, v) => { const k = cellsAt(u, v, 9, 31), edge = Math.min(1, (k.d2 - k.d1) / 0.09); let c = mix([128, 118, 98], [160, 148, 124], hash(k.id, 7, 33) * 0.5 + layers(u, v, 32) * 0.5); c = mix([58, 52, 44], c, edge ** 0.7); return c; },
  // the rock of the walls and cliffs: strata, bent by noise
  st_rock: (u, v) => { const band = Math.sin((v + 0.1 * layers(u, v, 41, 2, 3)) * 2 * Math.PI * 5) * 0.5 + 0.5, k = cellsAt(u, v, 6, 44); let c = mix([74, 64, 56], [118, 104, 90], band * 0.2 + layers(u, v, 42, 6, 5) * 0.55 + hash(k.id, 5, 45) * 0.25); c = mix([48, 42, 38], c, Math.min(1, (k.d2 - k.d1) / 0.05) ** 0.4); if (speck(u, v, 43, 0.02)) c = mix(c, [60, 50, 44], 0.5); return c; },
  // slag: black glassy rock, rust in its pores, a blue sheen in places
  st_slag: (u, v) => { const k = cellsAt(u, v, 14, 51); let c = mix([34, 30, 30], [78, 64, 56], layers(u, v, 52) * 0.7 + hash(k.id, 3, 53) * 0.3); c = mix(c, [120, 62, 30], Math.max(0, 0.18 - (k.d2 - k.d1)) * 3); if (speck(u, v, 54, 0.01)) c = [70, 84, 104]; return c; },
  // the crust round a toxic pool: sickly green and yellow over black
  st_sludge: (u, v) => { const k = cellsAt(u, v, 7, 61), edge = Math.min(1, (k.d2 - k.d1) / 0.12); let c = mix([70, 92, 30], [118, 138, 46], layers(u, v, 62)); c = mix([30, 34, 22], c, edge ** 0.5); return c; },
  // the haul roads: packed grit, faint ruts both ways
  st_track: (u, v) => { let c = mix([86, 80, 70], [122, 114, 100], layers(u, v, 71, 8, 4)); c = mix(c, [70, 64, 56], Math.max(0, layers(u, v, 72, 2, 3) - 0.6) * 1.6); if (speck(u, v, 73, 0.05)) c = mix(c, [166, 152, 130], 0.5); return c; },
  // the bases' and the wellheads' concrete: slabs of 64, cracked and stained
  st_pad: (u, v) => { const x = (u * 4) % 1, y = (v * 4) % 1, joint = Math.min(x, y, 1 - x, 1 - y) < 0.02; let c = mix([92, 90, 86], [124, 122, 116], layers(u, v, 81)); c = mix(c, [86, 70, 56], Math.max(0, layers(u, v, 82, 2, 3) - 0.64) * 2.4); if (joint) c = mix(c, [60, 58, 54], 0.7); return c; },
  // the tailings: pale grey-cream silt in ripples
  st_tailings: (u, v) => { const r = Math.sin((u + v * 0.3 + 0.04 * layers(u, v, 91, 3, 2)) * 2 * Math.PI * 12) * 0.5 + 0.5; return mix([132, 128, 114], [176, 170, 150], r * 0.35 + layers(u, v, 92) * 0.65); },
  // the runoff's red puddles in the bed: rust-stained mud, wet and dark at the middle of each stain
  st_rust: (u, v) => { const k = cellsAt(u, v, 9, 31), edge = Math.min(1, (k.d2 - k.d1) / 0.09), wet = layers(u, v, 111, 3, 4); let c = mix([96, 62, 46], [124, 84, 62], layers(u, v, 112)); c = mix(c, [72, 38, 26], Math.max(0, wet - 0.55) * 2.2); c = mix([50, 36, 30], c, edge ** 0.6); return c; },
  // the channel's concrete: board-marked panels 128 wide, rust run down from the top, stains low
  st_channel: (u, v) => { const x = (u * 2) % 1, joint = Math.min(x, 1 - x) < 0.012, board = Math.sin(v * 2 * Math.PI * 16) * 0.5 + 0.5; let c = mix([104, 100, 94], [140, 136, 128], layers(u, v, 121) * 0.8 + board * 0.2); const run = Math.max(0, wrapNoise(u, 0, 24, 122) - 0.55) * 2.2 * (1 - v) ** 1.5; c = mix(c, [118, 58, 32], Math.min(0.75, run)); c = mix(c, [64, 58, 50], Math.max(0, v - 0.8) * 2.5 * layers(u, v, 123, 4, 3)); if (joint) c = mix(c, [52, 50, 46], 0.7); return c; },
  // the pools' liquid (production: a func_water wears it): green murk and a scum of foam
  "!st_toxic": (u, v) => { const s = layers(u, v, 101, 2, 4); let c = mix([40, 74, 18], [108, 156, 34], s); c = mix(c, [190, 210, 120], Math.max(0, layers(u, v, 102, 4, 3) - 0.68) * 2.5); return c; },
};

const list = Object.entries(DRAW).map(([name, draw]) => {
  const rgb = new Uint8Array(N * N * 3);
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) { const c = draw(x / N, y / N); for (let k = 0; k < 3; k++) rgb[(y * N + x) * 3 + k] = Math.max(0, Math.min(255, Math.round(c[k]))); }
  return { name, image: { width: N, height: N, rgb } };
});
writeFileSync(OWN_WAD, M.writeWad(list));
// a sheet to look at: five to a row
const per = 5, rows = Math.ceil(list.length / per), sheet = new Uint8Array(per * N * rows * N * 4);
list.forEach((t, k) => { const ox = (k % per) * N, oy = Math.floor(k / per) * N; for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) { const i = ((oy + y) * per * N + ox + x) * 4, j = (y * N + x) * 3; sheet.set([t.image.rgb[j], t.image.rgb[j + 1], t.image.rgb[j + 2], 255], i); } });
writeFileSync(join(OUT, "textures.png"), K.png(per * N, rows * N, sheet));
console.log(`${OWN_WAD}: ${list.length} textures (${list.map((t) => t.name).join(", ")}); out/textures.png`);
