// The sky over the safe asteroid: open space as on the dangerous asteroid (../adv_space_asteroid/sky.mjs: a band of stars and dust, a far
// nebula, a small white sun), and below the station, to the north, the planet the belt goes round: a blue and ochre world with white
// cloud, lit by the sun from behind the station, its thin air a blue rim. The window of the canteen looks at it; the hangar's roof
// looks up at the stars.
//   node sky.mjs            the six sides into out/gfx/env (h9safe*.tga), and out/sky.png to look at
// Every pixel is a function of its direction alone, so the sides meet with no seam (wayOfSide is SMAK's table).
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { K, OUT, REPO, SKY } from "./lib.mjs";
const { SKY_SIDES, wayOfSide, writeTga } = await import(pathToFileURL(join(REPO, "SMAK/make/maps/sky.mjs")).href);

const SIZE = 1024, DEG = Math.PI / 180;
const unit = (v) => { const l = Math.hypot(...v); return v.map((x) => x / l); };
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const way = (yaw, pitch) => [Math.cos(pitch * DEG) * Math.cos(yaw * DEG), Math.cos(pitch * DEG) * Math.sin(yaw * DEG), Math.sin(pitch * DEG)];
const clamp = (v) => Math.min(1, Math.max(0, v));
const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const mix = (a, b, t) => a.map((v, k) => v + (b[k] - v) * t);

/** Where the sun stands (yaw, pitch up): build.mjs lights the hangar's shafts and the view from here. */
export const SUN = { yaw: 228, pitch: 34 };
const sun = way(SUN.yaw, SUN.pitch);
/** The planet: north of the station and below it, large. */
const WORLD = { at: way(90, -24), radius: 27 * DEG, pole: unit([0.25, 0.2, 1]) };
const BAND = unit([0.5, -0.45, 0.74]); // the pole of the band of stars

function hash(a, b, c, s = 0) {
  let h = Math.imul(a | 0, 374761393) ^ Math.imul(b | 0, 668265263) ^ Math.imul(c | 0, 1274126177) ^ Math.imul(s + 1, 2246822519);
  h = Math.imul(h ^ (h >>> 13), 1274126177); h = Math.imul(h ^ (h >>> 15), 2654435761);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967296;
}
function noise(x, y, z) {
  const i = Math.floor(x), j = Math.floor(y), k = Math.floor(z), f = [x - i, y - j, z - k].map((t) => t * t * (3 - 2 * t));
  let n = 0;
  for (let a = 0; a < 2; a++) for (let b = 0; b < 2; b++) for (let c = 0; c < 2; c++) n += (a ? f[0] : 1 - f[0]) * (b ? f[1] : 1 - f[1]) * (c ? f[2] : 1 - f[2]) * hash(i + a, j + b, k + c);
  return n;
}
const fbm = (p, s, o = 5) => { let v = 0, k = 0.5, m = 0; for (let i = 0; i < o; i++) { v += k * noise(p[0] * s + 7 * i, p[1] * s, p[2] * s - 3 * i); m += k; k *= 0.5; s *= 2.07; } return v / m; };

/** The stars near a direction: one at most in each cell of a fine lattice on the cube of directions, drawn round, some coloured. */
function stars(w, cells, share, size, seed) {
  const a = [Math.abs(w[0]), Math.abs(w[1]), Math.abs(w[2])], m = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2;
  const s = w[m] < 0 ? 1 : 0, u = w[(m + 1) % 3] / a[m], v = w[(m + 2) % 3] / a[m];
  const x = (u + 1) * 0.5 * cells, y = (v + 1) * 0.5 * cells, out = [0, 0, 0];
  for (let i = Math.floor(x) - 1; i <= Math.floor(x) + 1; i++) for (let j = Math.floor(y) - 1; j <= Math.floor(y) + 1; j++) {
    const face = m * 2 + s, r = hash(i, j, face, seed);
    if (r > share) continue;
    const cx = i + hash(i, j, face, seed + 1), cy = j + hash(i, j, face, seed + 2), d = Math.hypot(x - cx, y - cy) / size;
    if (d > 3) continue;
    const bright = 0.25 + 0.95 * Math.pow(hash(i, j, face, seed + 3), 3), hue = hash(i, j, face, seed + 4);
    const c = hue < 0.2 ? [1, 0.78, 0.58] : hue > 0.72 ? [0.66, 0.8, 1] : [1, 0.98, 0.95];
    const k = bright * Math.exp(-d * d);
    for (let q = 0; q < 3; q++) out[q] += c[q] * k;
  }
  return out;
}

/** The planet where the direction meets it: its colour and how much of it covers the stars (0 to 1), or null. */
function worldAt(w) {
  const c = dot(w, WORLD.at), R = Math.sin(WORLD.radius), disc = c * c - 1 + R * R;
  const glowFar = Math.acos(Math.min(1, Math.max(-1, c))) - WORLD.radius;
  if (c <= 0) return null; // behind the eye: the ray meets the ball on its far side only
  if (disc <= 0) {
    // its air: a thin blue rim outside the ball, on the lit side
    if (glowFar > 1.6 * DEG) return null;
    const p = unit([0, 1, 2].map((i) => w[i] - WORLD.at[i] * c)), lit = clamp(dot(p, sun) * 1.4 + 0.25);
    return { colour: [0.25, 0.5, 1].map((v) => v * lit * 0.9), a: Math.exp(-Math.max(0, glowFar) / (0.45 * DEG)) * 0.55 };
  }
  const t = c - Math.sqrt(disc), p = [0, 1, 2].map((i) => (w[i] * t - WORLD.at[i]) / R), lit = clamp(dot(p, sun) * 1.1 + 0.06);
  const lat = dot(p, WORLD.pole), land = smooth(0.52, 0.6, fbm([p[0] * 1.6 + 3, p[1] * 1.6, p[2] * 1.6], 1.9, 6));
  const ice = smooth(0.78, 0.86, Math.abs(lat) + 0.08 * fbm(p, 4));
  let tone = mix([0.03, 0.12, 0.34], [0.05, 0.2, 0.42], fbm(p, 5, 3));          // the sea
  tone = mix(tone, mix([0.42, 0.31, 0.16], [0.26, 0.3, 0.13], fbm([p[2], p[0], p[1]], 6, 3)), land); // ochre and green land
  tone = mix(tone, [0.85, 0.88, 0.92], ice);
  const swirl = fbm([p[0] * 2 + lat * 3, p[1] * 2, p[2] * 2], 2.4, 6), cloud = smooth(0.5, 0.68, swirl + 0.12 * Math.sin(lat * 14));
  tone = mix(tone, [0.94, 0.95, 0.97], cloud * 0.85);
  const toEye = unit(w.map((v) => -v)), across = clamp(dot(p, toEye)), rim = Math.pow(1 - across, 2.4);
  const colour = tone.map((v, k) => v * (0.008 + lit) + [0.18, 0.36, 0.8][k] * rim * (lit * 0.9 + 0.05));
  return { colour, a: smooth(0, 0.003, disc) };
}

export function space(w) {
  const lat = dot(w, BAND), near = Math.exp(-lat * lat * 11), cloud = fbm(w, 2.6), fine = fbm([w[1], w[2], w[0]], 7.5);
  const dust = smooth(0.46, 0.66, fbm([w[2] + 4, w[0], w[1]], 4.2)) * near;
  let c = [0.006, 0.007, 0.013];
  const milk = near * (0.35 + 1.2 * Math.pow(fine, 2)) * (1 - 0.82 * dust);
  c = c.map((v, k) => v + [0.075, 0.07, 0.095][k] * milk);
  // a nebula, rose and teal, high in the south-east: over the hangar's roof
  const neb = Math.exp(-Math.pow(Math.acos(Math.min(1, dot(w, way(300, 58)))) / 0.7, 2)), wisp = Math.pow(smooth(0.42, 0.78, cloud), 1.4) * neb;
  c = c.map((v, k) => v + mix([0.3, 0.06, 0.18], [0.04, 0.22, 0.3], smooth(0.35, 0.65, fine))[k] * wisp * 1.2);
  const s1 = stars(w, 260, 0.06 + 0.16 * near * (1 - dust), 0.20, 1), s2 = stars(w, 90, 0.05, 0.10, 9), s3 = stars(w, 22, 0.05, 0.05, 23);
  c = c.map((v, k) => v + s1[k] * 0.42 + s2[k] * 0.95 + s3[k] * 1.5);
  const g = worldAt(w);
  if (g) c = mix(c, g.colour, g.a);
  const a = Math.acos(Math.min(1, dot(w, sun))) / DEG;
  const glare = 0.5 * Math.exp(-a / 1.6) + 0.10 * Math.exp(-a / 7);
  c = c.map((v, k) => v + [1, 0.95, 0.86][k] * glare + (a < 0.9 ? 1 : a < 1.1 ? (1.1 - a) * 5 : 0));
  return c;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const dir = join(OUT, "gfx/env"); mkdirSync(dir, { recursive: true });
  const small = 256, sheet = new Uint8Array(small * 6 * small * 4).fill(255);
  SKY_SIDES.forEach((name, side) => {
    const rgb = Buffer.alloc(SIZE * SIZE * 3);
    for (let y = 0; y < SIZE; y++) for (let x = 0; x < SIZE; x++) {
      const c = space(unit(wayOfSide(side, ((x + 0.5) / SIZE) * 2 - 1, 1 - ((y + 0.5) / SIZE) * 2)));
      const n = (hash(x, y, side, 99) - 0.5) * 0.9; // a hair of noise against bands
      for (let k = 0; k < 3; k++) rgb[(y * SIZE + x) * 3 + k] = Math.max(0, Math.min(255, Math.round(Math.pow(clamp(c[k]), 1 / 1.35) * 255 + n)));
    }
    writeFileSync(join(dir, `${SKY}${name}.tga`), writeTga({ width: SIZE, height: SIZE, rgb }));
    const f = SIZE / small;
    for (let y = 0; y < small; y++) for (let x = 0; x < small; x++) for (let k = 0; k < 3; k++) { let m = 0; for (let j = 0; j < f; j++) for (let i = 0; i < f; i++) m += rgb[((y * f + j) * SIZE + x * f + i) * 3 + k]; sheet[(y * small * 6 + side * small + x) * 4 + k] = m / (f * f); }
  });
  writeFileSync(join(OUT, "sky.png"), K.png(small * 6, small, sheet));
  console.log(`${SKY}: six sides of ${SIZE} (${SKY_SIDES.join(" ")})`);
}
