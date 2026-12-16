// The sky over the asteroid: open space. A thick band of stars and dust, a far nebula, a small white sun low in the south-west, and the ringed
// gas giant the asteroid belongs to, half in shadow over the northern rim. Below the horizon there is only more space.
//   node sky.mjs            the six sides into out/gfx/env, and out/sky.png to look at
// Every pixel is a function of its direction alone, so the sides meet with no seam (wayOfSide is SMAK's table).
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { K, OUT, REPO, SKY } from "./lib.mjs";
const { SKY_SIDES, wayOfSide, writeTga } = await import(pathToFileURL(join(REPO, "SMAK/make/maps/sky.mjs")).href);

const SIZE = 1024, DEG = Math.PI / 180;
const unit = (v) => { const l = Math.hypot(...v); return v.map((x) => x / l); };
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const way = (yaw, pitch) => [Math.cos(pitch * DEG) * Math.cos(yaw * DEG), Math.cos(pitch * DEG) * Math.sin(yaw * DEG), Math.sin(pitch * DEG)];
const clamp = (v) => Math.min(1, Math.max(0, v));
const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const mix = (a, b, t) => a.map((v, k) => v + (b[k] - v) * t);

/** Where the sun stands (yaw, pitch up): build.mjs lights the surface from here. */
export const SUN = { yaw: 215, pitch: 24 };
const sun = way(SUN.yaw, SUN.pitch);
const GIANT = { at: way(62, 27), radius: 15.5 * DEG, ring: unit([0.35, -0.3, 0.9]) };
const BAND = unit([0.55, 0.35, 0.76]); // the pole of the band of stars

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

function giantAt(w) {
  const c = dot(w, GIANT.at), ang = Math.acos(Math.min(1, Math.max(-1, c)));
  if (ang > GIANT.radius * 2.6) return null;
  // the giant as a sphere at distance 1: hit the ray with it, and with the ring's plane
  const R = Math.sin(GIANT.radius), disc = c * c - 1 + R * R, n = GIANT.ring;
  let ball = null, tBall = Infinity;
  if (disc > 0) {
    tBall = c - Math.sqrt(disc);
    const p = [0, 1, 2].map((i) => (w[i] * tBall - GIANT.at[i]) / R), lit = clamp(dot(p, sun) * 1.15 + 0.04);
    const lat = dot(p, n), swirl = fbm([p[0] * 1.2, p[1] * 1.2, lat * 5], 2.2) - 0.5, b = Math.sin((lat + swirl * 0.16) * 21) * 0.5 + 0.5, b2 = Math.sin((lat + swirl * 0.1) * 47 + 1.3) * 0.5 + 0.5;
    const tone = mix(mix([0.26, 0.15, 0.11], [0.72, 0.5, 0.34], b), [0.86, 0.72, 0.56], b2 * 0.35);
    const across = dot(p.map((v) => v), unit([0, 1, 2].map((i) => -w[i])));
    const rim = Math.pow(1 - clamp(across), 3);
    // the ring's shadow on the ball
    const down = dot(p, n), toSun = dot(sun, n), t = -down / toSun, q = [0, 1, 2].map((i) => p[i] + sun[i] * t), far = Math.hypot(...q);
    const shade = t > 0 && far > 1.3 && far < 2.25 ? 0.45 : 1;
    ball = { colour: tone.map((v, k) => v * (0.012 + lit * shade) + [0.5, 0.34, 0.22][k] * rim * lit * 0.5), a: smooth(0, 0.004, disc) };
  }
  let ring = null;
  const dn = dot(w, n);
  if (Math.abs(dn) > 1e-5) {
    const t = dot(GIANT.at, n) / dn;
    if (t > 0) {
      const q = [0, 1, 2].map((i) => (w[i] * t - GIANT.at[i]) / R), far = Math.hypot(...q);
      if (far > 1.28 && far < 2.3) {
        const grain = 0.55 + 0.45 * Math.sin(far * 61 + 4 * noise(far * 18, 1, 2)), gap = far > 1.84 && far < 1.92 ? 0.08 : 1, ends = smooth(1.28, 1.36, far) * (1 - smooth(2.2, 2.3, far));
        // in the ball's shadow?
        const along = dot(q, sun), off = Math.hypot(...q.map((v, i) => v - sun[i] * along)), dark = along < 0 && off < 1 ? 0.04 : 1;
        ring = { colour: [0.6, 0.52, 0.44].map((v) => v * grain * dark), a: 0.78 * grain * gap * ends, front: t < tBall };
      }
    }
  }
  return { ball, ring };
}

export function space(w) {
  const lat = dot(w, BAND), near = Math.exp(-lat * lat * 11), cloud = fbm(w, 2.6), fine = fbm([w[1], w[2], w[0]], 7.5);
  const dust = smooth(0.46, 0.66, fbm([w[2] + 4, w[0], w[1]], 4.2)) * near;
  let c = [0.006, 0.007, 0.013];
  const milk = near * (0.35 + 1.2 * Math.pow(fine, 2)) * (1 - 0.82 * dust);
  c = c.map((v, k) => v + [0.075, 0.07, 0.095][k] * milk);
  // a nebula: violet and teal, in one quarter of the sky
  const neb = Math.exp(-Math.pow(Math.acos(Math.min(1, dot(w, way(318, 33)))) / 0.62, 2)), wisp = Math.pow(smooth(0.42, 0.78, cloud), 1.4) * neb;
  c = c.map((v, k) => v + mix([0.24, 0.05, 0.3], [0.03, 0.24, 0.3], smooth(0.35, 0.65, fine))[k] * wisp * 1.2);
  // stars: many faint ones, more in the band, a few bright
  const s1 = stars(w, 260, 0.06 + 0.16 * near * (1 - dust), 0.20, 1), s2 = stars(w, 90, 0.05, 0.10, 9), s3 = stars(w, 22, 0.05, 0.05, 23);
  c = c.map((v, k) => v + s1[k] * 0.42 + s2[k] * 0.95 + s3[k] * 1.5);
  const g = giantAt(w);
  if (g) {
    if (g.ring && !g.ring.front) c = mix(c, g.ring.colour, g.ring.a);
    if (g.ball) c = mix(c, g.ball.colour, g.ball.a);
    if (g.ring?.front) c = mix(c, g.ring.colour, g.ring.a);
  }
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
      // a hair of noise against bands
      const n = (hash(x, y, side, 99) - 0.5) * 0.9;
      for (let k = 0; k < 3; k++) rgb[(y * SIZE + x) * 3 + k] = Math.max(0, Math.min(255, Math.round(Math.pow(clamp(c[k]), 1 / 1.35) * 255 + n)));
    }
    writeFileSync(join(dir, `${SKY}${name}.tga`), writeTga({ width: SIZE, height: SIZE, rgb }));
    const f = SIZE / small;
    for (let y = 0; y < small; y++) for (let x = 0; x < small; x++) for (let k = 0; k < 3; k++) { let m = 0; for (let j = 0; j < f; j++) for (let i = 0; i < f; i++) m += rgb[((y * f + j) * SIZE + x * f + i) * 3 + k]; sheet[(y * small * 6 + side * small + x) * 4 + k] = m / (f * f); }
  });
  writeFileSync(join(OUT, "sky.png"), K.png(small * 6, small, sheet));
  console.log(`${SKY}: six sides of ${SIZE} (${SKY_SIDES.join(" ")})`);
}
