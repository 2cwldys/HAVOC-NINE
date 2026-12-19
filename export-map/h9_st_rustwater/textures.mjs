// Rustwater's own textures, drawn here from noise (nothing to license), into out/h9rustwater.wad; and out/textures.png to look at.
//   node textures.mjs
// Every picture tiles: its noise wraps at the picture's edge. 256 x 256 most (SIZE: the others); the ground wears them at scale 4 (one
// repeat in 1,024 units), the ruins at 1 or 2. Nothing on the map wears a texture from another game's wad: these and the compiler's tools.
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
  st_dust: (u, v) => { let c = mix([92, 84, 72], [134, 122, 104], layers(u, v, 1)); c = mix(c, [92, 82, 70], Math.max(0, layers(u, v, 9, 2, 3) - 0.62) * 2.2); if (speck(u, v, 3, 0.03)) c = mix(c, [70, 60, 50], 0.6); if (speck(u, v, 4, 0.008)) c = mix(c, [176, 164, 142], 0.3); return c; },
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
  // ---- the valley's ground, by region (plan.mjs surface: what lies where, and the half-and-half pictures between two regions) ----------
  // cracked mud in the hollows and behind the banks: dark umber plates curling up at their edges, deep cracks between
  st_mud: (u, v) => { const k = cellsAt(u, v, 12, 201), e = k.d2 - k.d1, k2 = cellsAt(u, v, 34, 204); let c = mix([88, 70, 54], [120, 98, 76], hash(k.id, 3, 202) * 0.4 + layers(u, v, 203) * 0.6); c = mix(c, [146, 124, 98], Math.max(0, 1 - e / 0.2) * 0.35); c = mix(mix([62, 50, 40], c, 0.55 + 0.45 * Math.min(1, (k2.d2 - k2.d1) / 0.05)), c, 0.35); return mix([34, 27, 22], c, Math.min(1, e / 0.07) ** 0.6); },
  // rust sand: the foundries' red dust blown into ripples, dark grains and pale quartz in it
  st_sand: (u, v) => { const w = layers(u, v, 212, 2, 3), r = Math.sin(2 * Math.PI * (14 * v + 1.6 * w)), crest = Math.max(0, r) ** 3; let c = mix([118, 88, 68], [146, 110, 84], layers(u, v, 211) * 0.75 + 0.25 * (r * 0.5 + 0.5)); c = mix(c, [160, 126, 98], crest * 0.25); c = mix(c, [92, 66, 50], Math.max(0, -r) ** 4 * 0.3); if (speck(u, v, 213, 0.03)) c = mix(c, [82, 60, 46], 0.4); return c; },
  // gravel: a plain of pebbles, grey, brown and rust, dust in the gaps
  st_gravel: (u, v) => { const k = cellsAt(u, v, 64, 221), h = hash(k.id, 9, 222); let c = h < 0.45 ? [108, 102, 94] : h < 0.75 ? [114, 98, 82] : h < 0.9 ? [92, 86, 82] : [118, 82, 60]; c = mix(c, [136, 128, 118], Math.max(0, 0.55 - k.d1) * 0.4 * hash(k.id, 4, 223)); c = mix(c, [74, 66, 58], Math.min(0.7, k.d1 * 0.9)); return mix([92, 82, 70], c, Math.min(1, (k.d2 - k.d1) / 0.1) ** 0.5); },
  // scorched ground round the craters and the burnt wrecks: soot, ash blown in streaks, an ember of rust, fused glassy crust
  st_scorch: (u, v) => { const k = cellsAt(u, v, 10, 231), streak = layers(u, v * 0.25, 232, 4, 4); let c = mix([30, 27, 25], [62, 55, 50], layers(u, v, 233) ** 1.2); c = mix(c, [112, 106, 98], Math.max(0, streak - 0.58) * 2.2); c = mix(c, [18, 17, 17], Math.max(0, 0.06 - (k.d2 - k.d1)) * 6); if (hash(k.id, 2, 234) < 0.2) c = mix(c, [48, 46, 52], 0.5 * Math.max(0, 1 - k.d1 * 2.5)); if (speck(u, v, 235, 0.01)) c = [150, 64, 28]; return c; },
  // oil: the black seep soaking through the dust round a wellhead, a rainbow sheen at the edge of each stain
  st_oil: (u, v) => { const s = layers(u, v, 241, 3, 4), dust = mix([104, 92, 76], [132, 118, 98], layers(u, v, 242)); const inside = smooth01((s - 0.5) / 0.03), rim = Math.max(0, 1 - Math.abs(s - 0.5) / 0.025); let c = mix(dust, mix([16, 15, 15], [34, 30, 28], layers(u, v, 243, 6, 3)), inside); const hue = wrapNoise(u, v, 8, 244); c = mix(c, hue < 0.5 ? [86, 58, 106] : [46, 98, 96], rim * 0.5); if (inside > 0.5 && speck(u, v, 245, 0.02)) c = mix(c, [120, 116, 112], 0.6); return c; },
  // wet silt along the river: smooth, dark, laid in thin lines by the last flood, damp patches darker still
  st_silt: (u, v) => { const flow = Math.sin(2 * Math.PI * (6 * u + 1.2 * layers(u, v, 251, 2, 3))) * 0.5 + 0.5, wet = layers(u, v, 252, 3, 4); let c = mix([72, 64, 56], [104, 94, 80], layers(u, v, 253) * 0.7 + flow * 0.3); c = mix(c, [50, 45, 40], Math.max(0, wet - 0.55) * 2.4); if (wet > 0.62 && speck(u, v, 254, 0.03)) c = mix(c, [150, 146, 140], 0.5); if (speck(u, v, 255, 0.02)) c = mix(c, [44, 38, 34], 0.5); return c; },
  // cinders: black slag broken small, the Slag Heaps' and Furnace Nine's yards
  st_cinder: (u, v) => { const k = cellsAt(u, v, 28, 261), h = hash(k.id, 7, 262); let c = mix([30, 28, 28], [70, 62, 58], h * 0.6 + layers(u, v, 263) * 0.4); c = mix(c, [108, 60, 34], Math.max(0, h - 0.85) * 4); c = mix(c, [86, 96, 110], Math.max(0, 0.1 - k.d1) * 4 * (hash(k.id, 8, 264) < 0.2)); return mix([22, 20, 20], c, Math.min(1, (k.d2 - k.d1) / 0.08) ** 0.5); },
  // the railway's ballast: angular grey stone, rust where the rails shed it
  st_ballast: (u, v) => { const k = cellsAt(u, v, 44, 271), h = hash(k.id, 5, 272); let c = mix([86, 84, 80], [146, 142, 134], h); c = mix(c, [118, 72, 46], Math.max(0, layers(u, v, 273, 3, 3) - 0.58) * 2); c = mix(c, c.map((q) => q * 1.15), Math.max(0, 0.4 - k.d1)); return mix([46, 44, 42], c, Math.min(1, (k.d2 - k.d1) / 0.12) ** 0.6); },
  // the rail bed: timber sleepers across it (the picture's v runs along the track), ballast between
  st_sleeper: (u, v) => { const p = (v * 8) % 1, on = p > 0.12 && p < 0.52 && u > 0.08 && u < 0.92; if (!on) return DRAW.st_ballast(u, v); const grain = Math.sin(2 * Math.PI * (u * 3 + 6 * layers(u, v, 281, 2, 2))) * 0.5 + 0.5; let c = mix([58, 44, 34], [88, 68, 50], grain * 0.5 + layers(u, v, 282) * 0.5); if (Math.abs(u - 0.3) < 0.012 || Math.abs(u - 0.7) < 0.012) c = [40, 36, 34]; return c; },

  // ---- the ruins' own: concrete, firebrick, plate, sheet, iron, hazard paint, the furnace's glow and the lamps ------------------------------
  // weathered concrete: pour lines, tie holes, soot run down from the top, rust bled from the rebar
  st_conc: (u, v) => { const tie = Math.hypot(((u * 4) % 1) - 0.5, ((v * 4) % 1) - 0.5) < 0.035, pour = Math.abs(((v * 4) % 1) - 0.98) < 0.012; let c = mix([112, 106, 98], [148, 142, 132], layers(u, v, 301) * 0.8 + wrapNoise(u, v, 32, 302) * 0.2); const soot = wrapNoise(u, 0, 40, 303) * layers(u, v, 304, 2, 3); c = mix(c, [58, 54, 50], Math.max(0, soot - 0.3) * 1.2); const run = Math.max(0, wrapNoise(u, 0, 16, 305) - 0.7) * 3 * (((v * 4) % 1)); c = mix(c, [120, 62, 34], Math.min(0.5, run)); if (pour) c = mix(c, [84, 80, 74], 0.6); if (tie) c = [52, 46, 42]; return c; },
  // firebrick, soot-black where the heat came through
  st_brick: (u, v) => { const row = Math.floor(v * 16), bx = (u * 8 + (row % 2) * 0.5) % 1, by = (v * 16) % 1, id = Math.floor(u * 8 + (row % 2) * 0.5); const mortar = bx < 0.05 || by < 0.09; let c = mix([90, 52, 40], [124, 72, 54], hash(id, row, 311) * 0.6 + layers(u, v, 312) * 0.4); if (mortar) c = [70, 64, 58]; return mix(c, [34, 30, 28], Math.min(0.85, Math.max(0, layers(u, v, 313, 2, 4) - 0.4) * 2)); },
  // steel plate: panels, a seam with rivets, olive paint worn through to rust
  st_steel: (u, v) => { const x = (u * 2) % 1, y = (v * 2) % 1, seam = Math.min(x, y, 1 - x, 1 - y) < 0.012, rivet = (Math.min(x, 1 - x) < 0.04 || Math.min(y, 1 - y) < 0.04) && Math.hypot(((u * 32) % 1) - 0.5, ((v * 32) % 1) - 0.5) < 0.22; const paint = layers(u, v, 321, 3, 4); let c = mix([96, 54, 30], [132, 76, 42], layers(u, v, 322)); c = mix(c, mix([76, 80, 66], [98, 102, 86], wrapNoise(u, v, 24, 323)), smooth01((paint - 0.52) / 0.05)); c = mix(c, [44, 34, 28], Math.max(0, layers(u, v, 324, 2, 3) - 0.6) * 1.8); if (seam) c = mix(c, [40, 32, 28], 0.7); if (rivet) c = mix(c, [150, 120, 96], 0.5); return c; },
  // corrugated sheet: ribs up it, galvanised grey gone to rust in blooms, a lap seam
  st_corr: (u, v) => { const rib = Math.sin(2 * Math.PI * u * 16), shade = 0.78 + 0.22 * rib; const rust = smooth01((layers(u, v, 331, 3, 4) - 0.46) / 0.08); let c = mix([126, 128, 124], [128, 70, 38], rust); c = c.map((q) => q * shade); if (Math.abs(v - 0.5) < 0.01) c = mix(c, [40, 36, 32], 0.6); return mix(c, [52, 40, 32], Math.max(0, (v - 0.75) * 2.5) * layers(u, v, 332, 4, 3)); },
  // dark iron: the lattice, the gantry, the rails
  st_iron: (u, v) => mix(mix([52, 44, 40], [92, 66, 50], layers(u, v, 341)), [120, 64, 34], Math.max(0, layers(u, v, 342, 6, 3) - 0.6) * 1.8),
  // hazard paint: yellow and black bands, chipped to rust
  st_hazard: (u, v) => { const band = (u * 8 + v * 2) % 1 < 0.5, worn = layers(u, v, 351, 4, 4) > 0.62; const c = band ? [196, 156, 34] : [34, 32, 30]; return worn ? mix([110, 62, 34], c, 0.25) : mix(c, [70, 60, 50], layers(u, v, 352) * 0.3); },
  // the furnace's last heat: molten slag glowing through a black crust (it gives light: build.mjs's texture lights)
  st_glow: (u, v) => { const k = cellsAt(u, v, 6, 361), e = k.d2 - k.d1, hot = Math.max(0, 1 - e / 0.12); return mix(mix([60, 24, 12], [110, 40, 16], layers(u, v, 362)), mix([255, 150, 40], [255, 230, 150], hot ** 2), hot ** 0.7); },
  // a lamp's lens, warm white, and an aviation lamp's, red (both give light)
  st_lamp: (u, v) => { const r = Math.hypot(u - 0.5, v - 0.5); return mix([255, 244, 214], [220, 180, 120], Math.min(1, r * 1.6)); },
  st_lampred: (u, v) => { const r = Math.hypot(u - 0.5, v - 0.5); return mix([255, 90, 60], [170, 20, 14], Math.min(1, r * 1.6)); },
};
/** 0..1 eased from t 0 to 1 (clamped). */
function smooth01(t) { const q = Math.min(1, Math.max(0, t)); return q * q * (3 - 2 * q); }
/** A picture half one ground and half another, in blotches (where two regions meet: plan.mjs surface puts it between them). */
const blend = (a, b, seed) => {
  const f = (u, v) => layers(u, v, seed, 4, 4), all = []; // the blotches' edge at the field's median: half one, half the other
  for (let i = 0; i < 64; i++) for (let j = 0; j < 64; j++) all.push(f(i / 64, j / 64));
  const mid = all.sort((p, q) => p - q)[all.length >> 1];
  return (u, v) => mix(DRAW[a](u, v), DRAW[b](u, v), smooth01((f(u, v) - mid) / 0.04));
};
Object.assign(DRAW, {
  st_dustsand: blend("st_dust", "st_sand", 401), st_dustgrav: blend("st_dust", "st_gravel", 402), st_dustmud: blend("st_dust", "st_mud", 403),
  st_mudsilt: blend("st_mud", "st_silt", 404), st_scorchdust: blend("st_dust", "st_scorch", 405), st_oildust: blend("st_dust", "st_oil", 406),
  st_cinderdust: blend("st_dust", "st_cinder", 407), st_sandgrav: blend("st_sand", "st_gravel", 408),
});
/** Sizes other than 256 square. */
const SIZE = { st_glow: [128, 128], st_lamp: [64, 64], st_lampred: [64, 64], st_hazard: [256, 64], st_iron: [128, 128] };

const list = Object.entries(DRAW).map(([name, draw]) => {
  const [w, h] = SIZE[name] ?? [N, N], rgb = new Uint8Array(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const c = draw(x / w, y / h); for (let k = 0; k < 3; k++) rgb[(y * w + x) * 3 + k] = Math.max(0, Math.min(255, Math.round(c[k]))); }
  return { name, image: { width: w, height: h, rgb } };
});
writeFileSync(OWN_WAD, M.writeWad(list));
// a sheet to look at: six to a row (a smaller picture tiled to fill its square)
const per = 6, rows = Math.ceil(list.length / per), sheet = new Uint8Array(per * N * rows * N * 4);
list.forEach((t, k) => { const ox = (k % per) * N, oy = Math.floor(k / per) * N, { width: w, height: h } = t.image; for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) { const i = ((oy + y) * per * N + ox + x) * 4, j = (((y % h) * w) + (x % w)) * 3; sheet.set([t.image.rgb[j], t.image.rgb[j + 1], t.image.rgb[j + 2], 255], i); } });
writeFileSync(join(OUT, "textures.png"), K.png(per * N, rows * N, sheet));
console.log(`${OWN_WAD}: ${list.length} textures (${list.map((t) => t.name).join(", ")}); out/textures.png`);
