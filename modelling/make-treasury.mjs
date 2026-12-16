// The town treasury console of ARP_H9Treasury, made with SMAK: a standing municipal terminal of brushed steel on a stepped plinth, an angled screen
// at the top showing the town's ledger and its takings as a gold bar graph, a ledge of banker's green before it with a brass coin slot, a keypad and
// a stack of coins, and below them a small vault drawer framed in gold with its dial and handle, a brass nameplate (TREASURY) and a gold medallion.
// A gold coin stands on its cap. About 32 units wide, 25 deep and 58 high at the coin (56 at the cap); its front looks along +x and the origin is
// the middle of the underside, on the floor.
//   models/arp/treasury.mdl
//
//   node modelling/make-treasury.mjs [output folder, default H9XASH/ts/models/arp]     (needs smak beside modelling)
//
// Four skins, put on by the town's holder: 0 neutral (graphite and gold), 1 the Republic's blue, 2 the Insurrection's red, 3 the Proletarians'
// grey. The colour is on the corner pilasters, the side panels, the ledge, the cap and the screen's title bar; the steel and the gold stay. One
// sequence, "idle". The screen and its two lamps are drawn full bright (texture flag 4). It also writes out/treasury-preview/treasury_sheet.png:
// the front, a 3/4 view, the back, the screen close up, and the four skins.
// The solids (block, round, rod) are make-smelter.mjs's and make-craftbench.mjs's.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, textMask, workshop } from "../smak/src/index.mjs";
import { withFamilies } from "./skin-families.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const OUT = process.argv[2] ?? join(HERE, "..", "H9XASH", "ts", "models", "arp");
const SHEETS = join(HERE, "out", "treasury-preview");
mkdirSync(OUT, { recursive: true });
mkdirSync(SHEETS, { recursive: true });
const NAME = "treasury";
const { fbm, bell, step, mix, times, rivet } = workshop;

// ---- the skins: the colour of the holder, on the paint and on the screen's title bar
const SKINS = [
  { key: "neutral", paint: [0.15, 0.155, 0.17], bar: [0.36, 0.25, 0.06], word: [1, 0.86, 0.45] },
  { key: "republic", paint: [0.09, 0.19, 0.46], bar: [0.1, 0.26, 0.62], word: [1, 0.9, 0.55] },
  { key: "insurrection", paint: [0.45, 0.065, 0.05], bar: [0.6, 0.1, 0.07], word: [1, 0.88, 0.5] },
  { key: "proletarian", paint: [0.36, 0.355, 0.33], bar: [0.38, 0.38, 0.36], word: [1, 0.9, 0.6] },
];

// ---- words in the labels' letters, with a dollar sign of our own
function words(text, k) {
  const marks = [...String(text)].map((c) => (c === "$" || c === "," ? null : textMask(c, k)));
  const step = 4 * k;
  const width = Math.max(1, text.length * step - k);
  return {
    width,
    height: 5 * k,
    at(x, y) {
      const n = Math.floor(x / step);
      if (n < 0 || n >= text.length) return false;
      const lx = x - n * step;
      const col = Math.floor(lx / k), row = Math.floor(y / k);
      if (text[n] === ",") return col === 1 && (row === 4 || row === 5); // a comma of one stroke, under the line
      if (text[n] !== "$") return marks[n].at(lx, y);
      // an S with a stroke through it that stands out above and below
      if (col === 1 && row >= -1 && row <= 5) return true;
      return row >= 0 && row < 5 && col >= 0 && col < 3 && !!([7, 4, 7, 1, 7][row] & (4 >> col));
    },
  };
}
/** Whether (u, v) is on a letter of `w` written at (x, y). */
const on = (w, u, v, x, y) => u >= x && v >= y - w.height && u < x + w.width && v < y + w.height * 1.4 && w.at(Math.floor(u - x), Math.floor(v - y));

// ---- the picture
const SIZE = 512;
const STEEL = { x: 0, y: 0, w: 256, h: 224 }; // brushed steel panels
const DARK = { x: 256, y: 0, w: 128, h: 112 }; // gunmetal
const GOLD = { x: 384, y: 0, w: 128, h: 112 }; // polished gold
const BRASS = { x: 256, y: 112, w: 128, h: 112 };
const VAULT = { x: 104, y: 224, w: 164, h: 80 }; // the drawer's face
const PLATE = { x: 104, y: 304, w: 176, h: 40 }; // the nameplate
const KEYS = { x: 416, y: 224, w: 60, h: 48 }; // the keypad from above
const SLOT = { x: 416, y: 272, w: 56, h: 48 }; // the coin slot from above
const GRILLE = { x: 0, y: 376, w: 112, h: 112 };
const BEZEL = { x: 112, y: 376, w: 128, h: 112 }; // round the screen
// the holder's colour is a picture of its own, the one a skin changes with the screen's
const PW = 256;
const PAINT = { x: 0, y: 0, w: 128, h: 112 };
const PANEL = { x: 128, y: 0, w: 104, h: 152 }; // a side panel: the holder's colour in a gold frame
const BAIZE = { x: 0, y: 112, w: 128, h: 112 }; // the ledge's top: banker's green leather in a gold line, the holder's colour at its edge

const GOLDEN = [0.86, 0.64, 0.22];
const BRASSY = [0.62, 0.46, 0.22];
const GRIME = [0.07, 0.065, 0.06];
/** Polished gold: bright bands where the light runs along it, a warm shadow, a few rubbed dark spots. */
function gold(u, v, seed, base = GOLDEN) {
  const sheen = 0.72 + 0.5 * bell(((u * 0.35 + v) % 40) - 20, 7) + 0.2 * fbm(u / 6, v / 2, seed);
  const c = times(base, sheen);
  return mix(c, times(base, 0.45), 0.4 * step(0.66, 0.8, fbm(u / 9, v / 9, seed + 1)));
}
/** Brushed steel: fine streaks along u, large soft clouds, a little grime in places. */
function steel(u, v, seed, base = [0.47, 0.49, 0.53]) {
  const streak = fbm(u / 30, v / 0.9, seed);
  let c = times(base, 0.8 + 0.3 * streak + 0.1 * fbm(u / 40, v / 40, seed + 1));
  return mix(c, GRIME, 0.12 * step(0.62, 0.82, fbm(u / 30, v / 24, seed + 2)));
}
/** Paint of a colour, semi-gloss, with a few chips to the steel under it. */
function paint(u, v, seed, base) {
  let c = times(base, 0.82 + 0.3 * fbm(u / 24, v / 24, seed) + 0.08 * fbm(u / 2, v / 2, seed + 1));
  const chip = fbm(u / 5, v / 5, seed + 2) * 0.6 + fbm(u / 1.6, v / 1.6, seed + 3) * 0.4;
  return mix(c, [0.42, 0.42, 0.43], 0.85 * step(0.74, 0.78, chip));
}
const bolt = (c, u, v, x, y, r, metal = GOLDEN) => {
  const mark = rivet(u, v, x, y, r);
  if (mark?.light) return times(metal, 0.7 * mark.light + 0.25);
  return mark?.shadow ? times(c, 1 - mark.shadow) : c;
};
const NAMEPLATE = words("TREASURY", 4);

function picture() {
  const canvas = workshop.sheet(SIZE, SIZE);
  // steel: panels of brushed steel with a seam and a row of screws now and then
  canvas.zone(STEEL, (u, v) => {
    let c = steel(u, v, 11);
    const seam = Math.min(u % 74, 74 - (u % 74));
    c = times(c, 1 - 0.55 * bell(seam, 0.9) + 0.18 * bell(seam - 2, 1));
    if (seam < 9) for (let y = 10; y < 224; y += 36) c = bolt(c, u, v, Math.round(u / 74) * 74 + (u % 74 < 37 ? 5 : -5), y, 1.8, [0.6, 0.6, 0.62]);
    return c;
  }, 2);
  canvas.zone(DARK, (u, v) => times(steel(u, v, 21, [0.13, 0.135, 0.145]), 1 + 0.15 * fbm(u / 3, v / 3, 22)), 2);
  canvas.zone(GOLD, (u, v) => gold(u, v, 31), 2);
  canvas.zone(BRASS, (u, v) => {
    const c = gold(u, v, 41, BRASSY);
    return mix(c, [0.25, 0.3, 0.2], 0.3 * step(0.62, 0.8, fbm(u / 12, v / 12, 42))); // a little patina
  }, 2);
  // the drawer: dark steel turned in rings about the dial, an engraved gold line inset from its edge, VAULT under the handle
  canvas.zone(VAULT, (u, v) => {
    const W = VAULT.w, H = VAULT.h;
    const r = Math.hypot(u - W / 2, (v - H * 0.64) * 1.0);
    let c = times([0.16, 0.165, 0.18], 0.75 + 0.3 * (0.5 + 0.5 * Math.sin(r * 1.7)) * fbm(u / 50, v / 50, 71) + 0.15 * fbm(u / 4, v / 4, 72));
    const edge = Math.min(u, v, W - 1 - u, H - 1 - v);
    c = times(c, 0.75 + 0.25 * step(0, 3, edge));
    if (Math.abs(edge - 6) < 1) c = gold(u, v, 73);
    return c;
  }, 1);
  // the nameplate: brass with a gold border, TREASURY cut into it and filled black
  canvas.zone(PLATE, (u, v) => {
    const W = PLATE.w, H = PLATE.h;
    const edge = Math.min(u, v, W - 1 - u, H - 1 - v);
    let c = gold(u, v, 81, BRASSY);
    if (edge < 3) c = gold(u, v, 82);
    else c = times(c, 1 - 0.25 * bell(edge - 3, 1));
    const x = Math.round(W / 2 - NAMEPLATE.width / 2), y = Math.round(H / 2 - NAMEPLATE.height / 2);
    if (on(NAMEPLATE, u, v, x, y)) return [0.06, 0.045, 0.03];
    if (on(NAMEPLATE, u - 1, v - 1, x, y)) return times(c, 1.25); // the light catching the cut's far edge
    for (const bx of [8, W - 9]) c = bolt(c, u, v, bx, H / 2, 2.2, [0.85, 0.65, 0.3]);
    return c;
  }, 1);
  // the keypad: twelve brass keys on black, from above (u along the width, v towards the front)
  canvas.zone(KEYS, (u, v) => {
    const W = KEYS.w, H = KEYS.h;
    let c = [0.04, 0.04, 0.045];
    const kx = (u - 6) / ((W - 12) / 4), ky = (v - 5) / ((H - 10) / 3);
    if (kx >= 0 && kx < 4 && ky >= 0 && ky < 3) {
      const fx = kx % 1, fy = ky % 1;
      if (fx > 0.14 && fx < 0.86 && fy > 0.16 && fy < 0.84) {
        c = gold(u, v, 101, Math.floor(kx) === 3 ? (Math.floor(ky) === 2 ? [0.25, 0.55, 0.25] : [0.6, 0.18, 0.12]) : BRASSY);
        c = times(c, 1 + 0.35 * bell(fy - 0.25, 0.08) - 0.3 * bell(fy - 0.8, 0.06));
      }
    }
    return c;
  }, 1);
  // the coin slot from above: a slit with a bevel, an arrow pointing in, a gold rim
  canvas.zone(SLOT, (u, v) => {
    const W = SLOT.w, H = SLOT.h;
    const edge = Math.min(u, v, W - 1 - u, H - 1 - v);
    let c = gold(u, v, 111, BRASSY);
    if (edge < 3) return gold(u, v, 112);
    const dx = Math.abs(u - W / 2), dy = Math.abs(v - H * 0.45);
    if (dx < 16 && dy < 2.2) return [0.02, 0.018, 0.015];
    if (dx < 19 && dy < 5) return times(c, v < H * 0.45 ? 0.6 : 1.3); // the bevel: dark on the far side, bright on the near
    // an arrow towards the slot, from the front
    const ay = v - H * 0.72;
    if (ay > -4 && ay < 8 && Math.abs(u - W / 2) < Math.max(1.3, 6 - ay * 1.4) && (ay < 2 || Math.abs(u - W / 2) < 1.6)) return [0.08, 0.06, 0.04];
    return c;
  }, 1);
  canvas.zone(GRILLE, (u, v) => {
    let c = times([0.1, 0.105, 0.11], 0.8 + 0.3 * fbm(u / 6, v / 6, 121));
    const row = v % 9;
    if (u > 6 && u < GRILLE.w - 7 && v > 6 && v < GRILLE.h - 7 && row > 2 && row < 7) c = [0.01, 0.01, 0.012];
    else if (row === 7) c = times(c, 1.6);
    for (const [x, y] of [[3, 3], [GRILLE.w - 4, 3], [3, GRILLE.h - 4], [GRILLE.w - 4, GRILLE.h - 4]]) c = bolt(c, u, v, x, y, 1.8, [0.5, 0.5, 0.52]);
    return c;
  }, 1);
  canvas.zone(BEZEL, (u, v) => times([0.05, 0.052, 0.06], 0.8 + 0.4 * (v / BEZEL.h) + 0.2 * fbm(u / 8, v / 8, 131)), 2);
  return canvas.image();
}

function paintPicture(skin) {
  const canvas = workshop.sheet(PW, PW);
  canvas.zone(PAINT, (u, v) => paint(u, v, 51, skin.paint), 2);
  // a side panel: the holder's colour, a gold frame and an inner gold line, gold screws at its corners, a diamond in the middle
  canvas.zone(PANEL, (u, v) => {
    const W = PANEL.w, H = PANEL.h;
    const edge = Math.min(u, v, W - 1 - u, H - 1 - v);
    let c = paint(u, v, 61, skin.paint);
    if (edge < 7) return times(gold(u, v, 62), 0.75 + 0.35 * step(0, 6, edge) - 0.25 * bell(edge - 6.5, 0.8));
    c = times(c, 1 - 0.4 * bell(edge - 7.5, 1.2)); // the frame's shadow
    if (Math.abs(edge - 15) < 1.1) c = gold(u, v, 63);
    const d = Math.abs(u - W / 2) + Math.abs(v - H / 2) * 0.62;
    if (d < 18) c = d > 15 ? gold(u, v, 64) : d < 9 ? gold(u, v, 65, [0.7, 0.5, 0.15]) : c;
    for (const [x, y] of [[13, 13], [W - 14, 13], [13, H - 14], [W - 14, H - 14]]) c = bolt(c, u, v, x, y, 2.6);
    return c;
  }, 1);
  // banker's green leather with a gold tooled line and a darker blotter in the middle
  canvas.zone(BAIZE, (u, v) => {
    const W = BAIZE.w, H = BAIZE.h;
    const edge = Math.min(u, v, W - 1 - u, H - 1 - v);
    let c = times([0.07, 0.2, 0.12], 0.75 + 0.3 * fbm(u / 3, v / 3, 91) + 0.25 * fbm(u / 30, v / 30, 92));
    if (edge < 4) c = times(skin.paint, 0.9 + 0.2 * fbm(u / 4, v / 4, 93));
    else if (Math.abs(edge - 8) < 1) c = gold(u, v, 94);
    return mix(c, GRIME, 0.25 * step(0.6, 0.8, fbm(u / 14, v / 14, 95)));
  }, 1);
  return canvas.image();
}

// ---- the screen (full bright): the ledger of the town in gold on deep blue-black
const SW = 256, SH = 256;
const SCREEN = { x: 0, y: 0, w: 256, h: 192 };
const LAMP_GREEN = { x: 0, y: 200, w: 24, h: 24 };
const LAMP_AMBER = { x: 32, y: 200, w: 24, h: 24 };
const BARS = [0.34, 0.42, 0.38, 0.55, 0.5, 0.63, 0.74, 0.88];
const TREND = (t) => 0.3 + 0.5 * t + 0.07 * Math.sin(t * 11) + 0.04 * Math.sin(t * 23 + 1);
// the ledger's rows: what came in (gold) or went out (red), each a bar and no figure: a model's picture cannot show the real balance,
// so nothing on the model is a number
const ROWS = [
  ["SALES", 0.62, 1],
  ["STALLS", 0.35, 1],
  ["PAYDAY", 0.48, 1],
  ["BONUS", 0.7, 0],
  ["FACTION", 0.9, 1],
  ["PROPERTY", 0.25, 1],
];
const TITLE = words("TOWN TREASURY", 3);
const HEADING = words("TAX LEDGER", 4);
const COIN = { x: 30, y: 47, r: 17 };
const COIN_SIGN = words("$", 4);
const GOLDLIGHT = [1, 0.8, 0.3];
function glowPicture(skin) {
  const glow = workshop.sheet(SW, SH, [0, 0, 0]);
  glow.zone(SCREEN, (u, v) => {
    const W = SCREEN.w, H = SCREEN.h;
    // the glass: deep blue-black, scan lines, brighter in the middle
    const vignette = 1 - 0.45 * (((u - W / 2) / (W / 2)) ** 2 + ((v - H / 2) / (H / 2)) ** 2);
    let c = times([0.03, 0.045, 0.08], (0.8 + 0.25 * vignette) * (v % 3 === 0 ? 0.82 : 1));
    // the title bar in the holder's colour
    if (v < 26) {
      c = times(skin.bar, 0.85 + 0.3 * (1 - v / 26));
      if (v > 23) c = times(GOLDLIGHT, 0.85);
      if (on(TITLE, u, v, Math.round(W / 2 - TITLE.width / 2), 6)) c = skin.word;
      return c;
    }
    // a gold coin with the dollar sign struck on it, and the heading beside it
    const r = Math.hypot(u - COIN.x, v - COIN.y);
    if (r < COIN.r + 1.5) {
      if (on(COIN_SIGN, u, v, COIN.x - 6, COIN.y - 10)) return [0.45, 0.27, 0.04];
      if (r > COIN.r - 0.5) return times(GOLDLIGHT, 0.55 + 0.45 * step(COIN.r + 1.5, COIN.r, r)); // its rim
      if (Math.abs(r - (COIN.r - 3.5)) < 0.8) return [0.7, 0.48, 0.1]; // the ring inside the rim
      return times(mix([1, 0.92, 0.55], [0.85, 0.58, 0.14], step(-COIN.r, COIN.r, u - COIN.x + v - COIN.y)), 1);
    }
    if (on(HEADING, u, v, 58, 37)) return GOLDLIGHT;
    if (v > 37 && v < 60 && on(HEADING, u - 1, v - 1, 58, 37)) return times(GOLDLIGHT, 0.3);
    if (v === 68 && u > 8 && u < W - 8) return times(GOLDLIGHT, 0.45);
    // the bar graph at the lower left: a grid, eight gold bars and the trend over them
    const G = { x0: 10, x1: 128, y0: 80, y1: 182 };
    if (u >= G.x0 && u <= G.x1 && v >= G.y0 && v <= G.y1) {
      if ((v - G.y0) % 17 === 0 || u === G.x0) c = mix(c, [0.25, 0.22, 0.12], 0.6);
      const k = Math.floor((u - G.x0 - 3) / 14.5), inBar = (u - G.x0 - 3) % 14.5;
      if (k >= 0 && k < 8 && inBar > 2 && inBar < 12) {
        const top = G.y1 - BARS[k] * (G.y1 - G.y0);
        if (v >= top) c = times(mix([1, 0.78, 0.3], [0.62, 0.38, 0.08], (v - top) / (G.y1 - top + 1)), inBar < 4 ? 1.15 : 1);
        if (Math.abs(v - top) < 1) c = [1, 0.95, 0.7];
      }
      const t = (u - G.x0) / (G.x1 - G.x0);
      const ty = G.y1 - TREND(t) * (G.y1 - G.y0) - 10;
      if (Math.abs(v - ty) < 1.3) c = [1, 0.97, 0.78];
      else if (Math.abs(v - ty) < 3) c = mix(c, GOLDLIGHT, 0.35);
      return c;
    }
    // the ledger at the right: its rows, each a name and a bar, what came in in gold, what went out in red
    const L = { x: 134, y: 84, bar: 202 };
    for (const [n, [what, much, plus]] of ROWS.entries()) {
      const y = L.y + n * 16;
      const name = words(what, 2);
      if (on(name, u, v, L.x, y)) return [0.75, 0.72, 0.6];
      if (v >= y && v < y + 9 && u >= L.bar && u < L.bar + much * (W - 12 - L.bar)) {
        const base = plus ? [1, 0.78, 0.28] : [1, 0.32, 0.22];
        return times(base, v === y ? 1.15 : 0.75 + 0.25 * (1 - (v - y) / 9));
      }
      if (v === y + 13 && u >= L.x && u < W - 10 && u % 3 === 0) return [0.12, 0.13, 0.18];
    }
    return c;
  }, 0);
  const lamp = (base) => (u, v) => {
    const r = Math.hypot(u - 12, v - 12) / 12;
    return times(mix([1, 1, 0.9], base, step(0.1, 0.6, r)), 1 - 0.4 * step(0.6, 1, r));
  };
  glow.zone(LAMP_GREEN, lamp([0.2, 0.95, 0.35]), 0);
  glow.zone(LAMP_AMBER, lamp([1, 0.6, 0.1]), 0);
  return glow.image();
}

// ---- the shape (make-smelter.mjs's solids; `on` is the shape they go on: the lit one or the screen's)
const mesh = workshop.shape(SIZE, SIZE);
const painted = workshop.shape(PW, PW);
const screen = workshop.shape(SW, SH);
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
const along = (y, z) => (s, a, b) => [s, y + a, z + b]; // round along x, its face to the front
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
/** A flat quad of the screen's picture, the zone stretched over it: corners from top left, clockwise as seen from the front. */
function glass(corners, zone, inside) {
  const uv = [[0, 0], [1, 0], [1, 1], [0, 1]].map(([s, t]) => [zone.x + 0.5 + s * (zone.w - 1), zone.y + 0.5 + t * (zone.h - 1)]);
  screen.quad(...corners.map((p, i) => screen.V(p, uv[i])), inside);
}

// ---- the stepped plinth: black steel, a gold band, a second step, a gold band
block([-12, 12], [-16, 16], [0, 1.8], 0.35, DARK);
block([-11.5, 11.5], [-15.5, 15.5], [1.8, 2.3], 0.15, { under: null, else: GOLD });
block([-10.8, 10.8], [-14.5, 14.5], [2.3, 4.4], 0.4, { under: null, else: DARK });
block([-10.3, 10.3], [-14, 14], [4.4, 4.8], 0.12, { under: null, else: GOLD });

// ---- the cabinet: brushed steel, pilasters of the holder's colour at its front corners with gold caps and feet, a panel on each side
const BODY = { x0: -9, x1: 8, y: 12.5, z0: 4.8, z1: 30.5 };
block([BODY.x0, BODY.x1], [-BODY.y, BODY.y], [BODY.z0, BODY.z1], 0.5, { under: null, top: null, else: STEEL });
for (const s of [-1, 1]) {
  const ys = (a, b) => (s > 0 ? [a, b] : [-b, -a]);
  block([6.8, 9], ys(10.4, 12.9), [BODY.z0 + 1, BODY.z1 - 1.2], 0.3, { under: null, top: null, else: PAINT }, undefined, painted);
  block([6.5, 9.3], ys(10.1, 13.2), [BODY.z0, BODY.z0 + 1], 0.2, { under: null, else: GOLD });
  block([6.5, 9.3], ys(10.1, 13.2), [BODY.z1 - 1.2, BODY.z1], 0.2, { else: GOLD });
  const outside = s > 0 ? "right" : "left";
  block([-7.2, 5.6], ys(12.5, 12.85), [8, 27.5], 0, { [outside]: [PANEL], else: null }, undefined, painted);
  block([-7.2, 5.6], ys(12.5, 12.85), [8, 27.5], 0, { right: null, left: null, else: GOLD });
  block([-8.4, -7.4], ys(12.5, 12.95), [BODY.z0, BODY.z1], 0.2, { under: null, top: null, else: PAINT }, undefined, painted); // a back pilaster, flat
}

// ---- the vault drawer at the front: a dark recess, a gold frame, its face, a handle and a dial
block([7.9, 8.3], [-9.2, 9.2], [7.6, 17.6], 0, { back: null, else: DARK });
for (const [y, z] of [[[-9.2, 9.2], [16.8, 17.6]], [[-9.2, 9.2], [7.6, 8.4]], [[-9.2, -8.4], [8.4, 16.8]], [[8.4, 9.2], [8.4, 16.8]]])
  block([8.3, 9.7], y, z, 0.2, { back: null, else: GOLD });
block([8.3, 9.3], [-8.2, 8.2], [8.6, 16.6], 0.15, { back: null, front: [VAULT], else: DARK });
for (const y of [-3.4, 3.4]) rod([9.3, y, 15.2], [10.5, y, 15.2], 0.26, BRASS, 6);
rod([10.5, -4, 15.2], [10.5, 4, 15.2], 0.4, GOLD, 8);
for (const y of [-4, 4]) round([[-0.45, 0.4], [0, 0.48], [0.45, 0.4]], GOLD, (s, a, b) => [10.5 + a, y + s * Math.sign(y), 15.2 + b], 8, [true, true], "knob");
round([[9.3, 2], [9.75, 2], [9.95, 1.7], [9.95, 1.15], [10.45, 0.95], [10.6, 0.6]], BRASS, along(0, 11.4), 18, [false, true], "dial");
block([10.1, 10.75], [-0.18, 0.18], [12.1, 13.1], 0.05, { back: null, else: DARK }); // the dial's mark
for (let k = 0; k < 12; k++) {
  const a = (k / 12) * Math.PI * 2;
  block([9.3, 9.5], [2.3 * Math.cos(a) - 0.12, 2.3 * Math.cos(a) + 0.12], [11.4 + 2.3 * Math.sin(a) - 0.12, 11.4 + 2.3 * Math.sin(a) + 0.12], 0, { back: null, else: GOLD });
}

// ---- above the drawer: a gold medallion between two gold rails, and the brass nameplate
round([[8, 2.5], [8.45, 2.5], [8.6, 2.2]], GOLD, along(0, 21), 18, [false, true], "medallion");
round([[8.6, 1.5], [8.8, 1.4]], BRASS, along(0, 21), 16, [false, true], "coin");
for (const s of [-1, 1]) {
  rod([8.35, s * 3.1, 21], [8.35, s * 8.4, 21], 0.32, GOLD, 8);
  round([[-0.5, 0.5], [0, 0.6], [0.5, 0.5]], GOLD, (q, a, b) => [8.35 + a, s * (8.4 + q), 21 + b], 8, [true, true], "rail end");
}
block([8, 8.45], [-8.4, 8.4], [24, 27.7], 0.1, { back: null, front: [PLATE], else: BRASS });

// ---- the back: grilles of louvres, a conduit down to the plinth in brass clamps
block([-9.4, -9], [-7.5, 7.5], [9, 26], 0.1, { front: null, back: [GRILLE], else: DARK });
rod([-9.9, 9.6, 33], [-9.9, 9.6, 4.8], 0.9, DARK, 10);
for (const z of [8, 18, 28]) rod([-9.9, 9.6, z - 0.5], [-9.9, 9.6, z + 0.5], 1.1, BRASS, 10);

// ---- the ledge: the holder's colour, a top of banker's green, a gold strip at its front
const LEDGE = { x0: -9.6, x1: 12.6, y: 13.6, z0: BODY.z1, z1: 33 };
block([LEDGE.x0, LEDGE.x1], [-LEDGE.y, LEDGE.y], [LEDGE.z0, LEDGE.z1], 0.5, { top: [BAIZE], else: PAINT }, undefined, painted);
block([LEDGE.x1, LEDGE.x1 + 0.35], [-LEDGE.y + 0.5, LEDGE.y - 0.5], [31.1, 32.4], 0.1, { back: null, else: GOLD });
// tilted towards whoever stands before it: what sits on the ledge leans down to the front
const tiltDown = (x0, z0) => ([x, y, z]) => [x, y, z > z0 ? z - (x - x0) * 0.12 : z];
// the coin slot at the right, in a brass housing, a cup for coins under its front
block([5.2, 10.8], [4.4, 10.8], [LEDGE.z1, 35.6], 0.4, { under: null, top: [SLOT], else: BRASS }, tiltDown(5.2, LEDGE.z1 + 0.5));
block([10.8, 11.6], [6.3, 8.9], [LEDGE.z1 + 0.15, LEDGE.z1 + 1.1], 0.15, { back: null, under: null, else: DARK });
// the keypad at the left
block([5.6, 10.8], [-10.8, -4.6], [LEDGE.z1, 34], 0.3, { under: null, top: [KEYS], else: DARK }, tiltDown(5.6, LEDGE.z1 + 0.3));
// a stack of gold coins in the middle, one lying beside it
for (let k = 0; k < 5; k++) {
  const z = LEDGE.z1 + k * 0.34;
  round([[z, 1.05], [z + 0.3, 1.05]], GOLD, upright(9.6 + 0.12 * Math.sin(k * 2.1), 0.3 + 0.12 * Math.cos(k * 1.7)), 12, [false, true], "coins");
}
round([[LEDGE.z1, 1.05], [LEDGE.z1 + 0.3, 1.05]], GOLD, upright(11.4, 2.6), 12, [false, true], "coin");

// ---- the head: steel, its front laid back as a lectern's, the screen in a gold frame on it
const HEAD = { x0: -9.5, x1: 6.5, y: 13, z0: LEDGE.z1, z1: 52.5, lay: 0.4 };
const deep = HEAD.x1 - HEAD.x0;
const laid = ([x, y, z]) => [HEAD.x0 + ((x - HEAD.x0) * (deep - HEAD.lay * (z - HEAD.z0))) / deep, y, z];
block([HEAD.x0, HEAD.x1], [-HEAD.y, HEAD.y], [HEAD.z0, HEAD.z1], 0.6, { under: null, front: [BEZEL], else: STEEL }, laid);
const SCR = { y: 10.8, z0: 35.4, z1: 50.4 };
for (const [y, z] of [[[-SCR.y - 0.7, SCR.y + 0.7], [SCR.z1, SCR.z1 + 0.7]], [[-SCR.y - 0.7, SCR.y + 0.7], [SCR.z0 - 0.7, SCR.z0]], [[-SCR.y - 0.7, -SCR.y], [SCR.z0, SCR.z1]], [[SCR.y, SCR.y + 0.7], [SCR.z0, SCR.z1]]])
  block([HEAD.x1 - 0.2, HEAD.x1 + 0.45], y, z, 0.15, { back: null, else: GOLD }, laid);
glass(
  [[HEAD.x1 + 0.06, -SCR.y, SCR.z1], [HEAD.x1 + 0.06, SCR.y, SCR.z1], [HEAD.x1 + 0.06, SCR.y, SCR.z0], [HEAD.x1 + 0.06, -SCR.y, SCR.z0]].map(laid),
  SCREEN,
  laid([0, 0, 43]),
);
// a band of the holder's colour round the head's sides and back
for (const s of [-1, 1]) {
  const y = s > 0 ? [HEAD.y, HEAD.y + 0.3] : [-HEAD.y - 0.3, -HEAD.y], outside = s > 0 ? "right" : "left";
  block([-8.6, -0.6], y, [44, 46.4], 0, { [outside]: PAINT, else: null }, undefined, painted);
  block([-8.6, -0.6], y, [44, 46.4], 0, { left: null, right: null, else: GOLD });
}
block([HEAD.x0 - 0.3, HEAD.x0], [-HEAD.y + 0.6, HEAD.y - 0.6], [44, 46.4], 0, { back: PAINT, else: null }, undefined, painted);
block([HEAD.x0 - 0.3, HEAD.x0], [-HEAD.y + 0.6, HEAD.y - 0.6], [44, 46.4], 0, { front: null, back: null, else: GOLD });
block([HEAD.x0 - 0.4, HEAD.x0], [-8, 8], [36, 42.5], 0.1, { front: null, back: [GRILLE], else: DARK });

// ---- the cap: the holder's colour on a gold band, two lamps at its front, and a gold coin standing on it
const CAP = { x0: -10, x1: -0.7, y: 13.6, z0: HEAD.z1, z1: 54 };
block([CAP.x0 - 0.2, CAP.x1 + 0.2], [-CAP.y - 0.2, CAP.y + 0.2], [CAP.z0 - 0.35, CAP.z0 + 0.15], 0.1, GOLD);
block([CAP.x0, CAP.x1], [-CAP.y, CAP.y], [CAP.z0 + 0.15, CAP.z1], 0.35, { under: null, else: PAINT }, undefined, painted);
for (const [y, lamp] of [[9, LAMP_GREEN], [11.2, LAMP_AMBER]]) block([CAP.x1, CAP.x1 + 0.25], [y - 0.6, y + 0.6], [CAP.z0 + 0.5, CAP.z1 - 0.4], 0, { back: null, front: [lamp], else: null }, undefined, screen);
block([-6.2, -3.8], [-1.2, 1.2], [CAP.z1, CAP.z1 + 0.6], 0.15, DARK);
round([[-5.6, 2.4], [-4.75, 2.4], [-4.6, 2.2]], GOLD, along(0, CAP.z1 + 2.95), 20, [true, true], "crest");
round([[-4.6, 1.5], [-4.45, 1.4]], BRASS, along(0, CAP.z1 + 2.95), 16, [false, true], "crest face");

// ---- the file
const texture = indexed(picture(), `${NAME}.bmp`);
const paints = SKINS.map((skin) => indexed(paintPicture(skin), skin === SKINS[0] ? `${NAME}_paint.bmp` : `${NAME}_paint_${skin.key}.bmp`));
const screens = SKINS.map((skin) => ({ ...indexed(glowPicture(skin), skin === SKINS[0] ? `${NAME}_screen.bmp` : `${NAME}_screen_${skin.key}.bmp`), flags: 4 }));
const bone = (tris) => tris.map((t) => t.map((p) => ({ ...p, bone: 0 })));
const whole = buildMdl({
  name: `${NAME}.mdl`,
  bones: [{ name: "console", parent: -1 }],
  bodyparts: [{ name: "body", models: [{ name: NAME, meshes: [{ tris: bone(mesh.tris), texture }, { tris: bone(painted.tris), texture: paints[0] }, { tris: bone(screen.tris), texture: screens[0] }] }] }],
  sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }],
  smooth: 34,
});
const mdl = withFamilies(whole, SKINS.slice(1).map((_, i) => ({ [`${NAME}_paint.bmp`]: paints[i + 1], [`${NAME}_screen.bmp`]: screens[i + 1] })));
const report = check(mdl, "goldsrc");
for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(line);
if (report.errors.length) process.exit(1);
writeFileSync(join(OUT, `${NAME}.mdl`), mdl);

// ---- the sheet: front, 3/4, back 3/4, the screen close up; then the four skins at 3/4
const shot = (o) => render(mdl, { seq: 0, frame: 0, width: 640, height: 560, zoom: 1.25, ...o });
const shots = [shot({ yaw: 0, pitch: 4 }), shot({ yaw: 35, pitch: 16 }), shot({ yaw: 215, pitch: 14 }), shot({ yaw: 18, pitch: 22, zoom: 2.6, target: [0, 0, 43] })];
const names = ["FRONT", "3/4", "BACK", "SCREEN"];
SKINS.forEach((skin, i) => {
  shots.push(shot({ yaw: 35, pitch: 16, skin: i }));
  names.push(`SKIN ${i} ${skin.key}`);
});
const views = tile(shots, 2, names);
writeFileSync(join(SHEETS, `${NAME}_sheet.png`), png(views.width, views.height, views.rgba));
const all = [...mesh.tris, ...painted.tris, ...screen.tris].flat().map((c) => c.p);
const lo = [0, 1, 2].map((i) => Math.min(...all.map((p) => p[i]))), hi = [0, 1, 2].map((i) => Math.max(...all.map((p) => p[i])));
console.log(`bounds ${JSON.stringify(lo.map((x) => +x.toFixed(2)))} to ${JSON.stringify(hi.map((x) => +x.toFixed(2)))}`);
console.log(`${join(OUT, `${NAME}.mdl`)} (${mdl.length} bytes, ${mesh.tris.length + painted.tris.length + screen.tris.length} triangles)`);
console.log(join(SHEETS, `${NAME}_sheet.png`));
