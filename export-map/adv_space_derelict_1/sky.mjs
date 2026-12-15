// The sky round the derelict (the owner, 2026-12-15: a sky of its own). Deep space far from anywhere: a dim red sun, small and old, high
// over the ship; a pale planet far below, lit at its edge by that sun; and the wreck's own debris drifting round it, dark pieces of hull in
// a trail across the sky, their edges red where the sun catches them. Seen through the hangar's gates, its torn roof and the bridge's windows.
//   node sky.mjs            the six sides into out/gfx/env, and out/sky.png to look at; build.mjs --install copies them to H9XASH/ts/gfx/env
// Every pixel is a function of its direction alone, so the sides meet with no seam (wayOfSide is SMAK's table). The helpers are the
// asteroid's (../adv_space_asteroid/sky.mjs), copied so that a change to that sky does not change this one.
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

/** Where the sun stands (yaw, pitch up): build.mjs lights the hangar's pads and the bridge from here. */
export const SUN = { yaw: 58, pitch: 34 };
const sun = way(SUN.yaw, SUN.pitch);
/** The planet: below the ship, off its starboard side (east), where the bridge's east window looks; the sun stands beyond it, so it is a crescent. */
const PLANET = { at: way(20, -24), radius: 21 * DEG };
const BAND = unit([0.2, -0.6, 0.77]); // the pole of the band of stars
const TRAIL = unit([0.85, 0.1, 0.5]); // the pole of the great circle the debris drifts along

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
    const c = hue < 0.3 ? [1, 0.72, 0.55] : hue > 0.8 ? [0.7, 0.8, 1] : [1, 0.96, 0.92];
    const k = bright * Math.exp(-d * d);
    for (let q = 0; q < 3; q++) out[q] += c[q] * k;
  }
  return out;
}

// ---- the debris: pieces of hull, each a jagged flat shape facing us, most along the trail and a few anywhere
const DEBRIS = [];
for (let i = 0; i < 130; i++) {
  const r = (k) => hash(i, k, 7, 31);
  let c;
  if (i < 105) {
    // along the trail: a point on its great circle, a little off it
    const a = r(1) * Math.PI * 2, e1 = unit(cross(TRAIL, [0, 0, 1])), e2 = cross(TRAIL, e1), off = (r(2) - 0.5) * 0.22;
    c = unit([0, 1, 2].map((k) => Math.cos(a) * e1[k] + Math.sin(a) * e2[k] + off * TRAIL[k]));
  } else c = unit([r(1) - 0.5, r(2) - 0.5, r(3) - 0.5]);
  const size = (0.5 + 4.2 * Math.pow(r(4), 2.2)) * DEG, e1 = unit(cross(c, Math.abs(c[2]) < 0.9 ? [0, 0, 1] : [1, 0, 0])), e2 = cross(c, e1);
  const n = 5 + Math.floor(r(5) * 4), turn = r(6) * Math.PI * 2, poly = [];
  for (let k = 0; k < n; k++) {
    const a = turn + (k / n) * Math.PI * 2 + (hash(i, k, 8, 32) - 0.5) * 0.7, rad = size * (0.45 + 0.55 * hash(i, k, 9, 33)) * (k % 2 ? 1 : 0.6 + 0.8 * r(7));
    poly.push([Math.cos(a) * rad, Math.sin(a) * rad]);
  }
  // the side the sun lights, in the piece's own plane, and how much it catches
  const lit = [dot(sun, e1), dot(sun, e2)], ll = Math.hypot(...lit) || 1;
  DEBRIS.push({ c, e1, e2, poly, reach: Math.cos(size * 1.3), lit: [lit[0] / ll, lit[1] / ll], catch: 0.25 + 0.75 * r(8), size });
}
function inside(poly, x, y) {
  let into = false, far = Infinity;
  for (let i = 0, j = poly.length - 1; i < poly.length; j = i++) {
    const [ax, ay] = poly[i], [bx, by] = poly[j];
    if ((ay > y) !== (by > y) && x < ((bx - ax) * (y - ay)) / (by - ay) + ax) into = !into;
    const dx = bx - ax, dy = by - ay, t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)), d = Math.hypot(x - ax - t * dx, y - ay - t * dy);
    far = Math.min(far, d);
  }
  return { into, edge: far };
}
function debrisAt(w, pixel) {
  for (const p of DEBRIS) {
    const c = dot(w, p.c);
    if (c < p.reach) continue;
    const x = dot(w, p.e1) / c, y = dot(w, p.e2) / c, { into, edge } = inside(p.poly, x, y);
    const a = into ? smooth(0, pixel, edge) : 0;
    if (a <= 0) continue;
    // dark plate, its sunward edge red; a few scorched streaks across it
    const toward = (x * p.lit[0] + y * p.lit[1]) / p.size, rim = smooth(0.1, 0.9, toward) * (1 - smooth(pixel * 0.5, pixel * 4, edge) * 0.55), streak = noise(x / p.size * 6, y / p.size * 6, 3);
    const base = [0.05, 0.046, 0.048].map((v) => v * (0.6 + 0.8 * streak));
    return { colour: base.map((v, k) => v + [0.85, 0.24, 0.12][k] * rim * p.catch * 0.75), a };
  }
  return null;
}

function planetAt(w) {
  const c = dot(w, PLANET.at), ang = Math.acos(Math.min(1, Math.max(-1, c)));
  if (ang > PLANET.radius * 1.25) return null;
  const R = Math.sin(PLANET.radius), disc = c * c - 1 + R * R;
  // a thin haze of air round it, lit only on the sun's side
  const out = ang / PLANET.radius, side = dot(unit([0, 1, 2].map((i) => w[i] - PLANET.at[i] * c)), sun);
  const haze = disc > 0 ? 0 : Math.exp(-Math.pow((out - 1) / 0.05, 2)) * smooth(-0.2, 0.6, side);
  if (disc <= 0) return { colour: [0.5, 0.22, 0.2], a: haze * 0.55 };
  const t = c - Math.sqrt(disc), p = [0, 1, 2].map((i) => (w[i] * t - PLANET.at[i]) / R), lit = clamp(dot(p, sun) * 1.4 + 0.02);
  const cloud = fbm([p[0] * 1.1, p[1] * 1.1, p[2] * 7], 2.0), band = smooth(0.42, 0.72, cloud);
  const tone = mix([0.42, 0.5, 0.56], [0.82, 0.84, 0.86], band), across = clamp(-dot(p, w)), rim = Math.pow(1 - across, 4);
  const colour = tone.map((v, k) => v * (0.006 + lit * [1, 0.78, 0.7][k]) + [0.7, 0.35, 0.3][k] * rim * lit * 0.5);
  return { colour, a: smooth(0, 0.003, disc) };
}

export function space(w, pixel = 2 / SIZE) {
  const lat = dot(w, BAND), near = Math.exp(-lat * lat * 9), fine = fbm([w[1], w[2], w[0]], 7.5), dust = smooth(0.5, 0.7, fbm([w[2] + 4, w[0], w[1]], 4.2)) * near;
  let c = [0.006, 0.005, 0.007];
  const milk = near * (0.3 + 1.1 * Math.pow(fine, 2)) * (1 - 0.85 * dust);
  c = c.map((v, k) => v + [0.06, 0.05, 0.06][k] * milk);
  // a faint dust cloud, rust and grey, far off
  const cloud = Math.pow(smooth(0.48, 0.8, fbm(w, 2.2)), 1.6) * Math.exp(-Math.pow(Math.acos(Math.min(1, dot(w, way(250, 10)))) / 0.7, 2));
  c = c.map((v, k) => v + [0.11, 0.05, 0.04][k] * cloud);
  const s1 = stars(w, 260, 0.05 + 0.14 * near * (1 - dust), 0.2, 3), s2 = stars(w, 90, 0.045, 0.1, 11), s3 = stars(w, 22, 0.04, 0.05, 27);
  c = c.map((v, k) => v + s1[k] * 0.4 + s2[k] * 0.9 + s3[k] * 1.4);
  const pl = planetAt(w);
  if (pl) c = mix(c, pl.colour, pl.a);
  // the sun: a small red disc with a wide dull glow
  const a = Math.acos(Math.min(1, dot(w, sun))) / DEG, glare = 0.35 * Math.exp(-a / 2.2) + 0.08 * Math.exp(-a / 11);
  c = c.map((v, k) => v + [1, 0.32, 0.18][k] * glare + [1, 0.55, 0.38][k] * (a < 1.1 ? 1 : a < 1.35 ? (1.35 - a) * 4 : 0));
  const d = debrisAt(w, pixel);
  if (d) c = mix(c, d.colour, d.a);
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
