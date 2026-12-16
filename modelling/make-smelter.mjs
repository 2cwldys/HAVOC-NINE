// The Smelter of ARP_H9Craft, made with SMAK: a small furnace of firebrick in a frame of steel angle, its mouth glowing orange at the front with a
// guillotine door of cast iron raised over it, a flue and its chimney at the back, and beside it a stand with a crucible of molten metal, a ladle,
// an ingot mould with ingots, and a bucket of coal on its shelf. As the three benches of make-craftbench.mjs: 60 units wide and 30 deep, 40 high
// at the chimney's cap, its front looks along +x and the origin is the middle of the underside (the plugin's box is 30 x 60 x 38).
//   models/arp/smelter.mdl
//
//   node modelling/make-smelter.mjs [output folder, default H9XASH/ts/models/arp]     (needs smak beside modelling)
//
// Three skins as the benches have: 0 whole, 1 damaged (shot at, scorched, its fire low), 2 wrecked (burnt, torn open, its fire out and the metal
// gone cold). ARP_H9Craft puts them on by what is left of the bench (arp_h9_craft_wear). One sequence, "idle". The fire, the coals and the molten
// metal are drawn full bright (texture flag 4). It also writes out/smelter_sheet.png to look at.
// The painting helpers (rust, metal, wood, the damage) and the solids (block, round, rod) are make-craftbench.mjs's, so that it wears as they do.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, workshop } from "../smak/src/index.mjs";
import { withFamilies } from "./skin-families.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const OUT = process.argv[2] ?? join(HERE, "..", "H9XASH", "ts", "models", "arp");
mkdirSync(OUT, { recursive: true });
mkdirSync(join(HERE, "out"), { recursive: true });
const NAME = "smelter";
const { fbm, bell, step, mix, times, rivet } = workshop;

// ---- the picture
const SIZE = 512;
const BRICK = { x: 0, y: 0, w: 360, h: 176 }; // firebrick in rows
const IRON = { x: 0, y: 176, w: 360, h: 80 }; // cast iron, tinted by the heat
const COAL = { x: 0, y: 256, w: 360, h: 80 }; // coal in the bucket
const PAINT = { x: 0, y: 336, w: 180, h: 176 }; // the frame
const PLATE = { x: 180, y: 336, w: 180, h: 176 }; // the tread plate it stands on
const STEEL = { x: 360, y: 0, w: 152, h: 100 };
const GRIP = { x: 360, y: 100, w: 152, h: 60 }; // wooden handles
const RED = { x: 360, y: 160, w: 152, h: 60 };
const CRUCIBLE = { x: 360, y: 220, w: 152, h: 100 }; // clay and graphite
const COPPER = { x: 360, y: 320, w: 152, h: 72 }; // the ingots
const DARK = { x: 360, y: 392, w: 152, h: 48 };
const CASE = { x: 360, y: 440, w: 152, h: 72 }; // the flue's sheet steel
const canvas = workshop.sheet(SIZE, SIZE);

const BARE = [0.34, 0.335, 0.33];
const SOOT = [0.035, 0.031, 0.028];
/** Rust: dark and crusted in some places, orange and fresh in others. */
function rust(u, v, seed) {
  const crust = fbm(u / 3.2, v / 3.2, seed + 40);
  const c = mix([0.15, 0.095, 0.065], [0.27, 0.15, 0.085], step(0.4, 0.75, fbm(u / 9, v / 9, seed + 41)));
  return times(mix(c, [0.4, 0.22, 0.1], 0.5 * step(0.64, 0.8, crust)), 0.68 + 0.64 * crust);
}
/** Painted metal of which `wear` (0 to 1) has come off: the paint ends in a pale chipped edge, then rust, with bare metal where it is rubbed. */
function metal(u, v, seed, wear, base) {
  const large = fbm(u / 26, v / 26, seed);
  const fine = fbm(u / 2.2, v / 5, seed + 3);
  let c = times(mix(base, [0.16, 0.13, 0.1], 0.35 * step(0.35, 0.75, fbm(u / 40, v / 30, seed + 60))), 0.7 + 0.42 * large + 0.16 * (fine - 0.5));
  const gone = 0.5 * fbm(u / 13, v / 13, seed + 21) + 0.5 * fbm(u / 4.5, v / 4.5, seed + 22) + wear * 0.36;
  c = times(c, 1 + 0.5 * bell(gone - 0.6, 0.016));
  c = mix(c, rust(u, v, seed), 0.94 * step(0.6, 0.66, gone));
  return mix(c, times(BARE, 0.65 + 0.6 * fine), 0.8 * step(0.8, 0.9, gone));
}
/** Old wood whose grain runs along u. */
function wood(u, v, seed, base) {
  const wave = v + 5 * fbm(u / 70, v / 18, seed);
  const grain = fbm(u / 60, wave / 1.4, seed + 5);
  const ring = 0.5 + 0.5 * Math.sin(wave * 0.9 + 9 * fbm(u / 90, v / 12, seed + 8));
  const grey = base.reduce((a, x) => a + x, 0) / 3;
  let c = mix(base, [grey * 1.06, grey, grey * 0.92], 0.3 + 0.5 * step(0.35, 0.7, fbm(u / 50, v / 12, seed + 50)));
  c = times(c, 0.62 + 0.62 * grain + 0.18 * ring);
  c = times(c, 1 - 0.8 * step(0.7, 0.77, fbm(u / 46, wave / 1.1, seed + 70)));
  return mix(c, SOOT, 0.32 * step(0.5, 0.8, fbm(u / 24, v / 15, seed + 80)));
}
/** Black and yellow stripes, mostly worn off. */
function hazard(c, u, v, seed) {
  const left = step(0.62, 0.46, fbm(u / 8, v / 8, seed) * 0.65 + fbm(u / 2.5, v / 2.5, seed + 1) * 0.35);
  const stripe = ((u + v) % 22) / 22 < 0.5;
  return mix(c, times(stripe ? [0.5, 0.36, 0.07] : [0.05, 0.048, 0.045], 0.6 + 0.6 * fbm(u / 5, v / 5, seed + 2)), 0.85 * left);
}
const bolt = (c, u, v, x, y, r = 2.6) => {
  const mark = rivet(u, v, x, y, r);
  if (mark?.light) return times(mix(BARE, rust(u, v, 5), 0.65), 0.95 * mark.light);
  return mark?.shadow ? times(c, 1 - mark.shadow) : c;
};

// firebrick: rows of bricks, each its own buff to rust, the mortar between them, soot rising from the mouth and the flue
canvas.zone(BRICK, (u, v) => {
  const ROW = 18, LONG = 48;
  const row = Math.floor(v / ROW), shift = row % 2 ? LONG / 2 : 0;
  const col = Math.floor((u + shift) / LONG);
  const [iu, iv] = [(u + shift) % LONG, v % ROW];
  const tone = workshop.rand(col, row, 9);
  let c = mix([0.5, 0.36, 0.24], [0.4, 0.2, 0.12], tone);
  c = mix(c, [0.56, 0.47, 0.34], 0.5 * step(0.7, 0.95, workshop.rand(col, row, 10)));
  c = times(c, 0.72 + 0.4 * fbm(u / 6, v / 6, 11) + 0.15 * fbm(u / 1.5, v / 1.5, 12));
  // chipped corners and pits
  c = times(c, 1 - 0.45 * step(0.7, 0.8, fbm(u / 3, v / 3, 13)));
  const mortar = Math.min(iu, LONG - iu, iv * 1.6, (ROW - iv) * 1.6);
  c = mix(c, times([0.33, 0.31, 0.28], 0.7 + 0.5 * fbm(u / 4, v / 4, 14)), step(2.6, 1.2, mortar));
  c = times(c, 1 - 0.35 * bell(mortar - 2.4, 0.8));
  // soot: thick at the top, in streaks
  const soot = step(0.42, 0.75, fbm(u / 30, v / 10, 15)) * (0.35 + 0.65 * step(110, 0, v));
  return mix(c, SOOT, 0.75 * soot);
}, 0);
// cast iron: near black, a scale of rust, and the blue and straw of metal that has been hot
canvas.zone(IRON, (u, v) => {
  let c = times([0.11, 0.105, 0.1], 0.7 + 0.6 * fbm(u / 7, v / 7, 21));
  c = mix(c, [0.12, 0.14, 0.22], 0.6 * step(0.5, 0.7, fbm(u / 40, v / 18, 22)));
  c = mix(c, [0.3, 0.24, 0.12], 0.45 * step(0.62, 0.78, fbm(u / 40, v / 18, 23)));
  c = mix(c, rust(u, v, 24), 0.6 * step(0.6, 0.74, fbm(u / 11, v / 11, 25)));
  return times(c, 1 - 0.5 * step(0.7, 0.8, fbm(u / 2.5, v / 2.5, 26)));
}, 0);
// coal: lumps, black with a glassy light on their facets
canvas.zone(COAL, (u, v) => {
  const cell = fbm(u / 6, v / 6, 31);
  let c = times([0.05, 0.05, 0.055], 0.6 + 1.2 * cell);
  c = mix(c, [0.24, 0.24, 0.27], 0.7 * step(0.7, 0.78, fbm(u / 2.4, v / 2.4, 32)));
  return times(c, 1 - 0.7 * step(0.04, 0, Math.abs(fbm(u / 7, v / 7, 33) - 0.5)));
}, 0);
canvas.zone(PAINT, (u, v) => {
  let c = times(metal(u, v, 41, 0.2 + 0.25 * bell(Math.min(v, 175 - v), 3), [0.17, 0.16, 0.15]), 1.05);
  if (v > 150) c = hazard(c, u, v, 42);
  return c;
}, 0);
canvas.zone(PLATE, (u, v) => {
  let c = metal(u, v, 51, 0.45, [0.2, 0.2, 0.19]);
  // the raised diamonds of tread plate, two ways
  const a = ((u + v) % 16) - 8, b = ((u - v + 512) % 16) - 8;
  const up = ((Math.floor((u + v) / 16) + Math.floor((u - v + 512) / 16)) & 1) ? Math.abs(a) : Math.abs(b);
  c = times(c, 1 + 0.45 * bell(up, 1.2) - 0.25 * bell(up - 2, 0.8));
  return mix(c, SOOT, 0.55 * step(0.5, 0.75, fbm(u / 26, v / 20, 52)));
}, 0);
canvas.zone(STEEL, (u, v) => {
  const fine = fbm(u / 12, v / 1.6, 5);
  let c = times([0.43, 0.425, 0.41], 0.6 + 0.55 * fine + 0.3 * bell(v - 34, 16));
  c = mix(c, [0.17, 0.145, 0.125], 0.5 * step(0.48, 0.74, fbm(u / 18, v / 10, 43)));
  return mix(c, rust(u, v, 44), 0.75 * step(0.6, 0.72, fbm(u / 12, v / 10, 44)));
}, 0);
canvas.zone(GRIP, (u, v) => mix(times(wood(u, v, 140, [0.36, 0.22, 0.12]), 0.85 + 0.4 * bell(v - 26, 18)), SOOT, 0.45 * step(0.45, 0.75, fbm(u / 10, v / 10, 145))), 0);
canvas.zone(RED, (u, v) => times(metal(u, v, 61, 0.15, [0.29, 0.075, 0.055]), 0.85 + 0.35 * bell(v - 22, 14)), 0);
// the crucible: grey graphite and clay, glazed and cracked by the heat, browner towards its rim
canvas.zone(CRUCIBLE, (u, v) => {
  let c = mix([0.2, 0.19, 0.19], [0.32, 0.24, 0.17], step(30, 90, u));
  c = times(c, 0.7 + 0.55 * fbm(u / 9, v / 9, 71));
  c = times(c, 1 - 0.6 * step(0.03, 0, Math.abs(fbm(u / 14, v / 20, 72) - 0.5)));
  return mix(c, [0.45, 0.42, 0.38], 0.35 * step(0.7, 0.85, fbm(u / 3, v / 3, 73)));
}, 0);
canvas.zone(COPPER, (u, v) => {
  const bar = Math.floor(u / 50);
  const base = [[0.62, 0.32, 0.15], [0.58, 0.58, 0.56], [0.5, 0.36, 0.12]][bar % 3];
  let c = times(base, 0.62 + 0.45 * fbm(u / 12, v / 3, 81) + 0.35 * bell(v - 26, 9));
  return mix(c, times(base, 0.35), 0.5 * step(0.62, 0.78, fbm(u / 6, v / 6, 82)));
}, 0);
canvas.zone(DARK, (u, v) => mix(times([0.07, 0.068, 0.07], 0.7 + 0.7 * fbm(u / 8, v / 8, 17)), rust(u, v, 18), 0.5 * step(0.58, 0.72, fbm(u / 12, v / 9, 19))), 0);
canvas.zone(CASE, (u, v) => {
  let c = metal(u, v, 91, 0.35, [0.2, 0.2, 0.19]);
  c = mix(c, [0.28, 0.2, 0.13], 0.4 * step(0.5, 0.75, fbm(u / 30, v / 12, 92))); // heat
  return mix(c, SOOT, 0.6 * step(0.45, 0.7, fbm(u / 18, v / 30, 93)));
}, 0);

// ---- the fire (full bright): the back of the mouth, the walls of its throat, the coals, the molten metal
const FW = 64;
const HOT = { x: 0, y: 0, w: 32, h: 32 };
const THROAT = { x: 32, y: 0, w: 32, h: 32 };
const EMBER = { x: 0, y: 32, w: 32, h: 32 };
const MOLTEN = { x: 32, y: 32, w: 32, h: 32 };
const fire = workshop.sheet(FW, FW);
const ORANGE = [1, 0.48, 0.1], YELLOW = [1, 0.86, 0.45], DEEP = [0.55, 0.12, 0.03];
fire.zone(HOT, (u, v) => {
  // the fire seen through the mouth: white-yellow low in the middle, orange, deep red at the sides; tongues of flame rising
  const r = Math.hypot((u - 16) / 15, (v - 22) / 13);
  const tongue = fbm(u / 4, v / 9, 101);
  let c = mix(YELLOW, ORANGE, step(0.15, 0.6, r - 0.25 * tongue));
  c = mix(c, DEEP, step(0.6, 1.1, r - 0.2 * tongue));
  return times(c, 0.85 + 0.25 * fbm(u / 2, v / 2, 102));
}, 2);
fire.zone(THROAT, (u, v) => times(mix(ORANGE, DEEP, step(4, 30, v)), 0.7 + 0.35 * fbm(u / 3, v / 3, 111)), 2); // bright at its top (the inside), dim outwards
fire.zone(EMBER, (u, v) => {
  const crack = Math.abs(fbm(u / 5, v / 5, 121) - 0.5);
  return mix(times([0.16, 0.05, 0.03], 0.7 + 0.6 * fbm(u / 3, v / 3, 122)), mix(ORANGE, YELLOW, 0.4), step(0.09, 0.02, crack));
}, 2);
fire.zone(MOLTEN, (u, v) => {
  const skin = fbm(u / 6, v / 6, 131);
  let c = mix(YELLOW, ORANGE, step(0.4, 0.7, skin));
  c = mix(c, [0.62, 0.2, 0.05], 0.6 * step(0.66, 0.8, skin)); // a darker skin floating on it
  return times(c, 0.9 + 0.15 * fbm(u / 2, v / 2, 132));
}, 2);

// ---- the damage: the same picture shot at and burnt (make-craftbench.mjs's)
const HURT = [
  { scorch: 0.62, hole: 0.3, scratch: 0.55, open: 1, dark: 0.93 },
  { scorch: 0.545, hole: 0.42, scratch: 0.48, open: 0.64, dark: 0.74 },
];
const WOODEN = [GRIP];
const inZone = (z, u, v) => u >= z.x && u < z.x + z.w && v >= z.y && v < z.y + z.h;
function shot(u, v, chance, seed) {
  const CELL = 34;
  let best = { d: 99, x: 0, y: 0, r: 1 };
  for (let i = -1; i <= 1; i++)
    for (let j = -1; j <= 1; j++) {
      const [a, b] = [Math.floor(u / CELL) + i, Math.floor(v / CELL) + j];
      if (workshop.rand(a, b, seed) > chance) continue;
      const [x, y] = [u - (a + workshop.rand(a, b, seed + 1)) * CELL, v - (b + workshop.rand(a, b, seed + 2)) * CELL];
      const d = Math.hypot(x, y);
      if (d < best.d) best = { d, x, y, r: 2 + 1.6 * workshop.rand(a, b, seed + 3) };
    }
  return best;
}
function hurt(c, u, v, L) {
  const wooden = WOODEN.some((z) => inZone(z, u, v));
  const fresh = wooden ? [0.56, 0.42, 0.26] : [0.52, 0.52, 0.5];
  c = times(c, L.dark);
  const where = fbm(u / 40, v / 34, 701);
  if (where > L.scratch) {
    const a = 6 * fbm(u / 90, v / 80, 702);
    const line = fbm((u * Math.cos(a) + v * Math.sin(a)) / 46, (v * Math.cos(a) - u * Math.sin(a)) / 1.5, 703);
    c = mix(c, fresh, 0.75 * step(0.66, 0.74, line) * step(L.scratch, L.scratch + 0.06, where));
  }
  const gone = wooden ? 0.6 * fbm(u / 34, v / 10, 711) + 0.4 * fbm(u / 12, v / 2.2, 712) : 0.75 * fbm(u / 26, v / 24, 713) + 0.25 * fbm(u / 4, v / 4, 714);
  if (gone > L.open) c = mix(times(SOOT, 0.6 + 0.8 * fbm(u / 5, v / 5, 715)), [0.14, 0.08, 0.05], 0.4 * step(0.5, 0.7, fbm(u / 9, v / 2, 716)));
  else if (gone > L.open - 0.028) c = times(fresh, 0.75 + 0.5 * fbm(u / 6, v / 1.6, 717));
  const burn = 0.8 * fbm(u / 44, v / 38, 721) + 0.2 * fbm(u / 8, v / 8, 722);
  c = mix(c, times([0.3, 0.18, 0.1], 0.5 + 0.8 * fbm(u / 7, v / 7, 723)), 0.65 * step(L.scorch - 0.07, L.scorch, burn));
  c = mix(c, times(SOOT, 0.7 + 0.7 * fbm(u / 6, v / 6, 724)), 0.86 * step(L.scorch, L.scorch + 0.06, burn));
  const s = shot(u, v, L.hole, 731);
  if (s.d < s.r * 0.95) return times(SOOT, 0.45);
  if (wooden && Math.abs(s.y) < s.r * 1.1 && Math.abs(s.x) < s.r * 5) return mix(c, fresh, 0.85 * step(0.4, 0.6, fbm(u / 9, v / 1.1, 733)) * (1 - Math.abs(s.x) / (s.r * 5)));
  if (s.d < s.r * 1.7) return mix(c, fresh, 0.8 * (1 - (s.d - s.r) / (s.r * 0.8)));
  if (!wooden && s.d < s.r * 3) return times(c, 1 + (0.5 * -s.y / s.d - 0.15) * (1 - (s.d - s.r * 1.7) / (s.r * 1.3)));
  return c;
}
function redo(image, fn) {
  const rgb = Uint8Array.from(image.rgb);
  for (let v = 0; v < image.height; v++)
    for (let u = 0; u < image.width; u++) {
      const at = (v * image.width + u) * 3;
      fn([rgb[at] / 255, rgb[at + 1] / 255, rgb[at + 2] / 255], u, v).forEach((x, i) => (rgb[at + i] = Math.max(0, Math.min(255, Math.round(x * 255)))));
    }
  return { ...image, rgb };
}

// ---- the shape (make-craftbench.mjs's solids; `on` is the shape they go on: the lit one or the fire's)
const mesh = workshop.shape(SIZE, SIZE);
const flame = workshop.shape(FW, FW);
const PPU = 6;
let turn = 0;
function patch(zone, a, b) {
  const w = Math.min(zone.w - 2, a * PPU);
  const h = Math.min(zone.h - 2, b * PPU);
  turn = (turn * 1.618 + 0.37) % 1;
  return { x: zone.x + 1 + turn * (zone.w - 2 - w), y: zone.y + 1 + ((turn * 7.3) % 1) * (zone.h - 2 - h), w, h };
}
/**
 * A solid with its edges cut off: the box [x0, x1] x [y0, y1] x [z0, z1]. `zones` is one zone for every face, or zones by face
 * (front +x, back -x, left -y, right +y, top +z, under -z, else the rest); a face given as null is not drawn, one given as [zone] is stretched over all of it.
 */
function block([x0, x1], [y0, y1], [z0, z1], bevel, zones, lean = (p) => p, on = mesh) {
  const pick = (face) => (zones.w ? zones : face in zones ? zones[face] : zones.else);
  const b = Math.min(bevel, (x1 - x0) / 2.2, (y1 - y0) / 2.2, (z1 - z0) / 2.2);
  const size = [x1 - x0, y1 - y0, z1 - z0];
  const low = [x0, y0, z0];
  const mid = [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2];
  const at = (s, axis) => low[axis] + size[axis] * s;
  const corner = (axis, side, i, j) => {
    const p = [0, 0, 0];
    p[axis] = at(side, axis);
    const [m, n] = [(axis + 1) % 3, (axis + 2) % 3];
    p[m] = at(i, m) + (i ? -b : b);
    p[n] = at(j, n) + (j ? -b : b);
    return p;
  };
  const names = [["back", "front"], ["left", "right"], ["under", "top"]];
  const uv = (zone, exact, p, axis) => {
    const h = axis === 1 ? 0 : 1;
    const v = axis === 2 ? 0 : 2;
    const s = (p[h] - low[h]) / size[h];
    let t = (p[v] - low[v]) / size[v];
    if (v === 2) t = 1 - t;
    const long = !exact && size[v] > size[h] * 1.5 && size[v] > 8;
    const [q, r] = long ? [t, s] : [s, t];
    return [zone.x + q * zone.w, zone.y + r * zone.h];
  };
  const made = {};
  const faceOf = (axis, side) => {
    const key = names[axis][side];
    if (key in made) return made[key];
    const z = pick(key);
    if (!z) return (made[key] = null);
    if (Array.isArray(z)) return (made[key] = { zone: { x: z[0].x + 1, y: z[0].y + 1, w: z[0].w - 2, h: z[0].h - 2 }, exact: true });
    const h = axis === 1 ? 0 : 1;
    const v = axis === 2 ? 0 : 2;
    const long = size[v] > size[h] * 1.5 && size[v] > 8;
    return (made[key] = { zone: long ? patch(z, size[v], size[h]) : patch(z, size[h], size[v]), exact: false });
  };
  const V = (p, face, axis) => on.V(lean(p), uv(face.zone, face.exact, p, axis));
  const inside = lean(mid);
  for (let axis = 0; axis < 3; axis++)
    for (const side of [0, 1]) {
      const face = faceOf(axis, side);
      if (!face) continue;
      const c = [[0, 0], [1, 0], [1, 1], [0, 1]].map(([i, j]) => V(corner(axis, side, i, j), face, axis));
      on.quad(...c, inside);
    }
  if (b < 0.05) return;
  for (let axis = 0; axis < 3; axis++) {
    const next = (axis + 1) % 3;
    for (const s of [0, 1])
      for (const t of [0, 1]) {
        const face = faceOf(axis, s) ?? faceOf(next, t);
        if (!face || !faceOf(axis, s) || !faceOf(next, t)) continue;
        const q = [corner(axis, s, t, 0), corner(axis, s, t, 1), corner(next, t, 1, s), corner(next, t, 0, s)];
        on.quad(...q.map((p) => V(p, face, axis)), inside);
      }
  }
  for (const i of [0, 1])
    for (const j of [0, 1])
      for (const k of [0, 1]) {
        const face = faceOf(0, i);
        if (!face || !faceOf(1, j) || !faceOf(2, k)) continue;
        on.tri(V(corner(0, i, j, k), face, 0), V(corner(1, j, k, i), face, 0), V(corner(2, k, i, j), face, 0), inside);
      }
}
/** A round thing along an axis: rings of [along, radius]. `at(s, a, b)` places a point of it. */
function round(rings, zone, at, sides = 10, caps = [true, true], name = "round", on = mesh) {
  const girth = Math.max(...rings.map((r) => r[1])) * 2 * Math.PI;
  const long = Math.abs(rings.at(-1)[0] - rings[0][0]);
  on.turn(rings, patch(zone, Math.max(1, long), Math.max(1, girth)), { name, sides, caps, at });
}
const upright = (x, y) => (s, a, b) => [x + a, y + b, s];
const tilt = (mx, my, deg) => ([x, y, z]) => {
  const a = (deg * Math.PI) / 180;
  return [mx + (x - mx) * Math.cos(a) - (y - my) * Math.sin(a), my + (x - mx) * Math.sin(a) + (y - my) * Math.cos(a), z];
};
/** A thin round rod from a to c. */
const rod = (a, c, r0, zone, sides = 6, r1 = r0) => {
  const d = [0, 1, 2].map((i) => c[i] - a[i]);
  const long = Math.hypot(...d);
  const n = d.map((x) => x / long);
  const side = Math.abs(n[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1];
  const cross = (p, q) => [p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0]];
  const e0 = cross(n, side);
  const e = e0.map((x) => x / Math.hypot(...e0));
  const f = cross(n, e);
  round([[0, r0], [long, r1]], zone, (s, p, q) => [0, 1, 2].map((i) => a[i] + n[i] * s + e[i] * p + f[i] * q), sides);
};
/** A flat quad of the fire facing `out` (a point it faces away from is `inside`), the zone stretched over it. */
function sheetOfFire(corners, zone, inside) {
  const uv = [[0, 0], [1, 0], [1, 1], [0, 1]].map(([s, t]) => [zone.x + 1 + s * (zone.w - 2), zone.y + 1 + t * (zone.h - 2)]);
  flame.quad(...corners.map((p, i) => flame.V(p, uv[i])), inside);
}

// ---- the base: tread plate on a frame of channel, four feet
block([-14.6, 14.6], [-29.6, 29.6], [1.4, 2.4], 0.3, { top: [PLATE], under: null, else: PAINT });
for (const x of [-13.4, 13.4]) block([x - 1.2, x + 1.2], [-29.4, 29.4], [0.4, 1.5], 0.2, { under: null, else: PAINT });
for (const x of [-13, 13]) for (const y of [-28.6, 28.6]) block([x - 1.6, x + 1.6], [y - 1.6, y + 1.6], [0, 0.5], 0.15, { under: null, else: DARK });

// ---- the furnace: firebrick, its mouth at the front (+x) between y -18 and -6, z 8 and 18
const F = { x0: -13, x1: 12, y0: -28, y1: 4, z0: 2.4, z1: 30 };
const MOUTH = { y0: -18, y1: -6, z0: 8, z1: 18, back: 8.6 };
block([F.x0, MOUTH.back], [F.y0, F.y1], [F.z0, F.z1], 0.5, { front: null, under: null, else: BRICK });
// the front wall about the mouth
block([MOUTH.back, F.x1], [F.y0, MOUTH.y0], [F.z0, F.z1], 0.5, { back: null, under: null, else: BRICK });
block([MOUTH.back, F.x1], [MOUTH.y1, F.y1], [F.z0, F.z1], 0.5, { back: null, under: null, else: BRICK });
block([MOUTH.back, F.x1], [MOUTH.y0, MOUTH.y1], [F.z0, MOUTH.z0], 0, { back: null, under: null, left: null, right: null, else: BRICK });
block([MOUTH.back, F.x1], [MOUTH.y0, MOUTH.y1], [MOUTH.z1, F.z1], 0, { back: null, left: null, right: null, under: null, else: BRICK });
// the fire within: the back of the mouth and its throat's four walls, full bright; coals on its floor
sheetOfFire([[MOUTH.back + 0.05, MOUTH.y0, MOUTH.z1], [MOUTH.back + 0.05, MOUTH.y1, MOUTH.z1], [MOUTH.back + 0.05, MOUTH.y1, MOUTH.z0], [MOUTH.back + 0.05, MOUTH.y0, MOUTH.z0]], HOT, [0, -12, 13]);
const T = [MOUTH.back + 0.05, F.x1 + 0.02]; // the throat runs from the back of the mouth to the face
sheetOfFire([[T[0], MOUTH.y0 + 0.05, MOUTH.z1], [T[0], MOUTH.y0 + 0.05, MOUTH.z0], [T[1], MOUTH.y0 + 0.05, MOUTH.z0], [T[1], MOUTH.y0 + 0.05, MOUTH.z1]], THROAT, [T[0], MOUTH.y0 - 2, 13]);
sheetOfFire([[T[0], MOUTH.y1 - 0.05, MOUTH.z1], [T[0], MOUTH.y1 - 0.05, MOUTH.z0], [T[1], MOUTH.y1 - 0.05, MOUTH.z0], [T[1], MOUTH.y1 - 0.05, MOUTH.z1]], THROAT, [T[0], MOUTH.y1 + 2, 13]);
sheetOfFire([[T[0], MOUTH.y0, MOUTH.z1 - 0.05], [T[0], MOUTH.y1, MOUTH.z1 - 0.05], [T[1], MOUTH.y1, MOUTH.z1 - 0.05], [T[1], MOUTH.y0, MOUTH.z1 - 0.05]], THROAT, [10, -12, MOUTH.z1 + 2]);
sheetOfFire([[T[0], MOUTH.y0, MOUTH.z0 + 0.05], [T[0], MOUTH.y1, MOUTH.z0 + 0.05], [T[1], MOUTH.y1, MOUTH.z0 + 0.05], [T[1], MOUTH.y0, MOUTH.z0 + 0.05]], THROAT, [10, -12, MOUTH.z0 - 2]);
for (const [x, y, w, h, a] of [[9.6, -15.6, 1.6, 1.1, 20], [10.2, -12.4, 1.9, 1.3, -15], [9.4, -9.4, 1.5, 1, 40], [11, -14, 1.2, 0.8, 70], [11.1, -8.6, 1.1, 0.9, 10]])
  block([x - w / 2, x + w / 2], [y - w / 2, y + w / 2], [MOUTH.z0, MOUTH.z0 + h], 0.3, { under: null, else: EMBER }, tilt(x, y, a), flame);
// the mouth's frame of cast iron, standing out of the brick
block([F.x1, F.x1 + 0.9], [MOUTH.y0 - 1.5, MOUTH.y0], [MOUTH.z0 - 1.5, MOUTH.z1 + 1.5], 0.25, { back: null, else: IRON });
block([F.x1, F.x1 + 0.9], [MOUTH.y1, MOUTH.y1 + 1.5], [MOUTH.z0 - 1.5, MOUTH.z1 + 1.5], 0.25, { back: null, else: IRON });
block([F.x1, F.x1 + 0.9], [MOUTH.y0, MOUTH.y1], [MOUTH.z0 - 1.5, MOUTH.z0], 0.2, { back: null, left: null, right: null, else: IRON });
block([F.x1, F.x1 + 0.9], [MOUTH.y0, MOUTH.y1], [MOUTH.z1, MOUTH.z1 + 1.5], 0.2, { back: null, left: null, right: null, else: IRON });
// the guillotine door raised over the mouth in its two guides, its handle, the chain to a counterweight at the side
block([F.x1 + 0.9, F.x1 + 1.7], [MOUTH.y0 - 0.6, MOUTH.y1 + 0.6], [MOUTH.z1 + 1.8, 28.4], 0.25, IRON);
for (const y of [MOUTH.y0 - 1.6, MOUTH.y1 + 0.6]) block([F.x1 + 0.9, F.x1 + 2.1], [y, y + 1], [MOUTH.z0 - 1.5, 29.4], 0.2, { back: null, else: PAINT });
rod([F.x1 + 2.6, MOUTH.y0 + 3, 21.4], [F.x1 + 2.6, MOUTH.y1 - 3, 21.4], 0.42, STEEL, 8);
for (const y of [MOUTH.y0 + 3, MOUTH.y1 - 3]) rod([F.x1 + 1.6, y, 21.4], [F.x1 + 2.7, y, 21.4], 0.3, STEEL, 6);
block([F.x1 + 0.2, F.x1 + 2.4], [MOUTH.y0 - 1.8, MOUTH.y1 + 0.8], [29.4, 30.4], 0.2, PAINT);
for (let k = 0; k < 7; k++) round([[-0.45, 0.22], [0.45, 0.22]], DARK, (s, a, b) => [F.x1 + 1.5 + a, F.y1 + 1.2 + b * 0.5, 27.6 - k * 1.05 + s], 5); // the chain
block([F.x1 - 0.6, F.x1 + 2.2], [F.y1 + 0.2, F.y1 + 2.4], [17, 20.6], 0.4, RED); // the counterweight
// the frame of steel angle that holds the brick: the four corners and two bands round it
for (const x of [F.x0 - 0.4, F.x1 - 0.8]) for (const y of [F.y0 - 0.4, F.y1 - 0.8]) block([x, x + 1.2], [y, y + 1.2], [F.z0, F.z1 + 0.4], 0.15, PAINT);
for (const [z0, z1] of [[2.4, 4.2], [26.6, 28.2]]) {
  block([F.x0 - 0.3, F.x1 + 0.3], [F.y0 - 0.3, F.y0 + 0.5], [z0, z1], 0.15, { right: null, else: PAINT });
  block([F.x0 - 0.3, F.x0 + 0.5], [F.y0 - 0.3, F.y1 + 0.3], [z0, z1], 0.15, { front: null, else: PAINT });
  block([F.x0 - 0.3, F.x1 + 0.3], [F.y1 - 0.5, F.y1 + 0.3], [z0, z1], 0.15, { left: null, else: PAINT });
  for (const [y0, y1] of [[F.y0 - 0.3, MOUTH.y0 - 1.5], [MOUTH.y1 + 1.5, F.y1 + 0.3]]) block([F.x1 - 0.5, F.x1 + 0.3], [y0, y1], [z0, z1], 0.15, { back: null, else: PAINT });
}
// a plate of cast iron on its top, and a temperature gauge on its face
block([F.x0 + 1.5, F.x1 - 1.5], [-15, 2.5], [F.z1, F.z1 + 0.8], 0.3, { under: null, else: IRON });
round([[F.x1, 1.9], [F.x1 + 0.7, 1.9], [F.x1 + 0.8, 1.7]], STEEL, (s, a, b) => [s, -1.2 + a, 23.6 + b], 14, [false, true], "gauge");
block([F.x1 + 0.78, F.x1 + 0.84], [-2.4, -1.1], [23.5, 23.7], 0, { else: RED }, ([x, y, z]) => [x, y, z + (y + 1.2) * 0.6]);

// ---- the flue and its chimney, at the back on the left
const C = { x: -7, y: -20 };
block([C.x - 5, C.x + 5], [C.y - 5, C.y + 5], [F.z1, 33], 0.4, { under: null, else: BRICK });
block([C.x - 5.4, C.x + 5.4], [C.y - 5.4, C.y + 5.4], [32.6, 33.6], 0.3, { else: PAINT });
round([[33.5, 2.8], [38.2, 2.7], [38.4, 3.3], [39.2, 3.3]], CASE, upright(C.x, C.y), 12, [false, false], "chimney");
round([[39.1, 3.3], [39.4, 2.6]], DARK, upright(C.x, C.y), 12, [false, true], "rim"); // its mouth, black
for (const a of [0.6, 2.7, 4.8]) rod([C.x + 2.8 * Math.cos(a), C.y + 2.8 * Math.sin(a), 39.3], [C.x + 1.4 * Math.cos(a), C.y + 1.4 * Math.sin(a), 40], 0.15, STEEL, 4);
block([C.x - 3.2, C.x + 3.2], [C.y - 3.2, C.y + 3.2], [39.9, 40], 0, { top: CASE, under: DARK, else: null }); // a rain cap
// a damper's handle through the flue
rod([C.x + 2.6, C.y, 35.4], [C.x + 6.2, C.y, 35.4], 0.24, STEEL, 6);
round([[C.x + 6, 0.5], [C.x + 7.6, 0.5]], GRIP, (s, a, b) => [s, C.y + a, 35.4 + b], 8);

// ---- the stand at the right: a table of steel with a shelf, the crucible on it
const S = { x0: -12, x1: 12, y0: 6.5, y1: 28.6, top: 16.4 };
block([S.x0, S.x1], [S.y0, S.y1], [S.top, S.top + 1.2], 0.3, { top: [PLATE], else: PAINT });
for (const x of [S.x0 + 1, S.x1 - 1]) for (const y of [S.y0 + 1, S.y1 - 1]) block([x - 0.8, x + 0.8], [y - 0.8, y + 0.8], [2.4, S.top], 0.2, { top: null, under: null, else: PAINT });
block([S.x0 + 0.4, S.x1 - 0.4], [S.y0 + 0.4, S.y1 - 0.4], [6.2, 7], 0.2, { else: PAINT });
for (const x of [S.x0 + 1, S.x1 - 1]) block([x - 0.5, x + 0.5], [S.y0 + 1.8, S.y1 - 1.8], [11.6, 12.4], 0.15, { else: PAINT });
// the crucible in a ring of steel on three legs, brim full of molten metal
const K = { x: 2.6, y: 18.4, z: S.top + 1.2 };
round([[K.z + 1, 3], [K.z + 1.6, 3.6], [K.z + 7, 4.3], [K.z + 7.5, 4.6], [K.z + 7.9, 4.5]], CRUCIBLE, upright(K.x, K.y), 14, [true, false], "crucible");
round([[K.z + 7.7, 4.3], [K.z + 7.71, 4.3]], MOLTEN, upright(K.x, K.y), 14, [false, true], "metal", flame);
round([[K.z + 3.4, 4.25], [K.z + 4.4, 4.35]], STEEL, upright(K.x, K.y), 14, [false, false], "ring");
for (const a of [0.4, 2.5, 4.6]) rod([K.x + 4.2 * Math.cos(a), K.y + 4.2 * Math.sin(a), K.z + 3.9], [K.x + 5 * Math.cos(a), K.y + 5 * Math.sin(a), K.z], 0.3, STEEL, 5);
// the ladle laid across the table's front, its bowl at the left and its handle wrapped in wood
round([[-0.9, 0.4], [-0.7, 1.4], [0, 1.7], [0.3, 1.7]], DARK, (s, a, b) => [8.4 + a, 9.4 + b, K.z + 1.8 + s], 10, [true, false], "bowl");
round([[K.z + 2.05, 1.5], [K.z + 2.06, 1.5]], MOLTEN, upright(8.4, 9.4), 10, [false, true], "ladled", flame);
rod([8.4, 11.1, K.z + 2.1], [8.9, 22, K.z + 2.6], 0.32, STEEL, 6);
rod([8.9, 22, K.z + 2.6], [9.1, 27.6, K.z + 2.8], 0.55, GRIP, 8);
// the ingot mould at the back of the table, three ingots cooling in it and two stacked beside it
block([-10.6, -4.4], [7.6, 20.4], [K.z, K.z + 1.6], 0.3, { else: IRON });
for (const [k, y] of [8.6, 12.6, 16.6].entries()) {
  block([-9.8, -5.2], [y + 0.2, y + 2.8], [K.z + 1.6, K.z + 1.62], 0, { top: DARK, else: null });
  if (k !== 1) block([-9.6, -5.4], [y + 0.4, y + 2.6], [K.z + 1.2, K.z + 1.75], 0.2, { under: null, else: COPPER });
}
for (const [x, z, a] of [[-7.6, 0, 8], [-7.4, 1.25, -6]]) block([x - 2.6, x + 2.6], [22.6, 25.4], [K.z + z, K.z + z + 1.25], 0.3, { under: null, else: COPPER }, tilt(x, 24, a));
// on the shelf: a bucket of coal and a shovel leaning on it, tongs
round([[7, 3.4], [7.3, 3.5], [12, 4.1], [12.4, 4.2]], CASE, upright(-4.6, 18), 12, [true, false], "bucket");
round([[11.6, 4], [11.62, 4]], COAL, upright(-4.6, 18), 12, [false, true], "coal");
for (const [dx, dy, r] of [[1.2, 0.6, 1], [-1.4, -0.8, 0.9], [0.2, -1.8, 0.8], [-0.9, 1.6, 0.7]])
  block([-4.6 + dx - r, -4.6 + dx + r], [18 + dy - r, 18 + dy + r], [11.4, 11.6 + r * 1.2], 0.3, { under: null, else: COAL }, tilt(-4.6 + dx, 18 + dy, dx * 40));
rod([-3.4, 17.4, 12.2], [3.8, 11.6, 15.8], 0.28, STEEL, 5); // the shovel, its blade in the coal
block([-5, -2.2], [16.2, 18.8], [11.9, 12.2], 0.1, STEEL, tilt(-3.6, 17.5, 40));
rod([4.2, 25.4, 7], [6.6, 20.6, 7.05], 0.2, DARK, 5);
rod([4.2, 25.8, 7], [6.4, 21, 7.05], 0.2, DARK, 5);

// ---- the file
const texture = indexed(canvas.image(), `${NAME}.bmp`);
const glow = { ...indexed(fire.image(), `${NAME}_fire.bmp`), flags: 4 };
const on = (tris) => tris.map((t) => t.map((p) => ({ ...p, bone: 0 })));
const whole = buildMdl({
  name: `${NAME}.mdl`,
  bones: [{ name: "bench", parent: -1 }],
  bodyparts: [{ name: "body", models: [{ name: NAME, meshes: [{ tris: on(mesh.tris), texture }, { tris: on(flame.tris), texture: glow }] }] }],
  sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }],
  smooth: 34,
});
// the fire of a damaged smelter is low, that of a wrecked one is out: grey ash and cold metal
const LOW = [(c, u, v) => times(mix(c, [0.55, 0.12, 0.03], 0.35), 0.5 + 0.12 * fbm(u / 3, v / 3, 741)), (c, u, v) => times([0.1, 0.095, 0.09], 0.55 + 0.9 * fbm(u / 3, v / 3, 742))];
const mdl = withFamilies(whole, HURT.map((L, i) => ({
  [`${NAME}.bmp`]: indexed(redo(canvas.image(), (c, u, v) => hurt(c, u, v, L)), `${NAME}_d${i + 1}.bmp`),
  [`${NAME}_fire.bmp`]: indexed(redo(fire.image(), LOW[i]), `${NAME}_fire_d${i + 1}.bmp`),
})));
const report = check(mdl, "goldsrc");
for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(line);
if (report.errors.length) process.exit(1);
writeFileSync(join(OUT, `${NAME}.mdl`), mdl);
const shots = [];
for (const [yaw, pitch] of [[30, 18], [0, 6], [-40, 30], [0, 50], [180, 12], [75, 10]]) shots.push(render(mdl, { seq: 0, frame: 0, yaw, pitch, width: 640, height: 480 }));
for (const skin of [1, 2]) for (const [yaw, pitch] of [[30, 18], [-40, 30]]) shots.push(render(mdl, { seq: 0, frame: 0, yaw, pitch, skin, width: 640, height: 480 }));
const views = tile(shots, 2, []);
writeFileSync(join(HERE, "out", `${NAME}_sheet.png`), png(views.width, views.height, views.rgba));
const all = [...mesh.tris, ...flame.tris].flat().map((c) => c.p);
const lo = [0, 1, 2].map((i) => Math.min(...all.map((p) => p[i]))), hi = [0, 1, 2].map((i) => Math.max(...all.map((p) => p[i])));
console.log(`bounds ${JSON.stringify(lo.map((x) => +x.toFixed(2)))} to ${JSON.stringify(hi.map((x) => +x.toFixed(2)))}`);
console.log(`${join(OUT, `${NAME}.mdl`)} (${mdl.length} bytes, ${mesh.tris.length + flame.tris.length} triangles)`);
