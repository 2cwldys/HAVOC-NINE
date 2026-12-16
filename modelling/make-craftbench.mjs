// The benches of ARP_H9Craft, made with SMAK: three of one frame, 60 units wide and 30 deep with the top 36 off the floor, drawers, a shelf, a board
// behind and a lamp over it. Their front looks along +x and the origin is the middle of the underside (the plugin's box is 30 x 60 x 38: what stands
// higher is the board at the back).
//   craft  models/arp/craftbench.mdl   planks, a vice, tools on the board, a crate of junk
//   gun    models/arp/gunbench.mdl     olive paint, a barrel in the vice, a press for cartridges, a shotgun and barrels on the board, boxes of ammunition
//   med    models/arp/medbench.mdl     chipped enamel and a steel top, bottles on shelves, a microscope, instruments on a tray, a bag of blood on its pole
//
//   node modelling/make-craftbench.mjs [output folder, default H9XASH/ts/models/arp] [craft, gun or med: that one alone]     (needs smak beside modelling)
//
// Three skins: 0 whole, 1 damaged (shot at, scorched, its lamp failing), 2 wrecked (burnt, splintered and torn open, its lamp dead). ARP_H9Craft puts
// them on by what is left of the bench (arp_h9_craft_wear). One sequence, "idle". It also writes out/<name>_sheet.png to look at.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { spawnSync } from "node:child_process";
import { buildMdl, indexed, check, render, tile, png, workshop } from "../smak/src/index.mjs";
import { withFamilies } from "./skin-families.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const OUT = process.argv[2] ?? join(HERE, "..", "H9XASH", "ts", "models", "arp");
mkdirSync(OUT, { recursive: true });
mkdirSync(join(HERE, "out"), { recursive: true });
const KIND = process.argv[3];
if (!KIND) {
  for (const k of ["craft", "gun", "med"]) if (spawnSync(process.execPath, [fileURLToPath(import.meta.url), OUT, k], { stdio: "inherit" }).status) process.exit(1);
  process.exit(0);
}
/** What this bench has where the three differ. */
const own = (craft, gun, med) => ({ craft, gun, med })[KIND];
const NAME = own("craftbench", "gunbench", "medbench");
const { fbm, bell, step, mix, times, rivet } = workshop;

// ---- the picture
const SIZE = 512;
const TOP = { x: 0, y: 0, w: 360, h: 176 }; // the planks from above: along the width, the front edge at the bottom
const EDGE = { x: 0, y: 176, w: 360, h: 28 }; // their front and back ends
const BOARD = { x: 0, y: 204, w: 360, h: 132 }; // the board of holes behind
const PAINT = { x: 0, y: 336, w: 180, h: 176 }; // the frame
const DRAWER = { x: 180, y: 336, w: 180, h: 176 }; // three drawers
const STEEL = { x: 360, y: 0, w: 152, h: 100 };
const GRIP = { x: 360, y: 100, w: 152, h: 60 }; // wooden handles
const RED = { x: 360, y: 160, w: 152, h: 60 };
const CRATE = { x: 360, y: 220, w: 152, h: 100 };
const CAN = { x: 360, y: 320, w: 152, h: 72 };
const DARK = { x: 360, y: 392, w: 152, h: 48 };
const CASE = { x: 360, y: 440, w: 152, h: 72 }; // the lamp's housing
const canvas = workshop.sheet(SIZE, SIZE);

// Everything here is old, has been mended with what there was, and stands in the damp: rust under flaking paint, grey split wood, oil and soot.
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
/** Rust that has run down from the places `from` ([u, v, how far]). */
function runs(c, u, v, from, seed) {
  for (const [x, y, long] of from) {
    const down = v - y;
    if (down < 0 || down > long) continue;
    const wide = 1.2 + 2.2 * fbm(u / 3, y, seed);
    c = mix(c, rust(u, v, seed), 0.75 * bell(u - x - 1.5 * (fbm(v / 14, x, seed) - 0.5), wide) * (1 - down / long));
  }
  return c;
}
/** Old wood whose grain runs along u: greyed by the weather, split along the grain. */
function wood(u, v, seed, base) {
  const wave = v + 5 * fbm(u / 70, v / 18, seed);
  const grain = fbm(u / 60, wave / 1.4, seed + 5);
  const ring = 0.5 + 0.5 * Math.sin(wave * 0.9 + 9 * fbm(u / 90, v / 12, seed + 8));
  const grey = base.reduce((a, x) => a + x, 0) / 3;
  let c = mix(base, [grey * 1.06, grey, grey * 0.92], 0.3 + 0.5 * step(0.35, 0.7, fbm(u / 50, v / 12, seed + 50)));
  c = times(c, 0.62 + 0.62 * grain + 0.18 * ring);
  // splits
  c = times(c, 1 - 0.8 * step(0.7, 0.77, fbm(u / 46, wave / 1.1, seed + 70)));
  return mix(c, SOOT, 0.32 * step(0.5, 0.8, fbm(u / 24, v / 15, seed + 80)));
}
/** Black and yellow stripes, mostly worn off: how much of them is left at (u, v), and the colour. */
function hazard(c, u, v, seed) {
  const left = step(0.62, 0.46, fbm(u / 8, v / 8, seed) * 0.65 + fbm(u / 2.5, v / 2.5, seed + 1) * 0.35);
  const stripe = ((u + v) % 22) / 22 < 0.5;
  return mix(c, times(stripe ? [0.5, 0.36, 0.07] : [0.05, 0.048, 0.045], 0.6 + 0.6 * fbm(u / 5, v / 5, seed + 2)), 0.85 * left);
}
// a stencil's letters, 3 by 5
const STENCIL = { H: "101101111101101", 9: "111101111001111", 0: "111101101101111", 7: "111001010010010", "-": "000000111000000" };
/** Faded stencilled letters, `dot` large, from (x, y). */
function stencil(c, u, v, x, y, dot, text, colour, seed) {
  const col = Math.floor((u - x) / dot);
  const row = Math.floor((v - y) / dot);
  if (col < 0 || row < 0 || row > 4) return c;
  const sign = STENCIL[text[Math.floor(col / 4)]];
  if (!sign || col % 4 === 3 || sign[row * 3 + (col % 4)] !== "1") return c;
  return mix(c, colour, 0.7 * step(0.66, 0.46, fbm(u / 6, v / 6, seed) * 0.6 + fbm(u / 2, v / 2, seed + 1) * 0.4));
}
/** A groove round a rectangle: dark in it, light on its lower lip. */
function panel(c, u, v, x0, y0, x1, y1) {
  const dx = Math.max(x0 - u, u - x1);
  const dy = Math.max(y0 - v, v - y1);
  const d = Math.max(dx, dy);
  if (Math.abs(d) >= 5) return c;
  const lip = dy >= dx ? (v > (y0 + y1) / 2 ? 1 : -0.5) : 0.25;
  return times(times(c, 1 - 0.65 * bell(d, 1.2)), 1 + 0.35 * lip * bell(d - 2.4, 1.1));
}
const bolt = (c, u, v, x, y, r = 2.6) => {
  const mark = rivet(u, v, x, y, r);
  if (mark?.light) return times(mix(BARE, rust(u, v, 5), 0.65), 0.95 * mark.light);
  return mark?.shadow ? times(c, 1 - mark.shadow) : c;
};

const PLANKS = 5;
// each plank is from somewhere else: its colour, and how far it is charred
const BOARDS = [[0.42, 0.315, 0.215], [0.33, 0.295, 0.25], [0.46, 0.33, 0.205], [0.38, 0.3, 0.215], [0.31, 0.235, 0.165]];
// the medical bench has a top of steel, the gun bench a rubber mat on its planks
const steelTop = (u, v) => {
  const edge = Math.min(u, v, TOP.w - 1 - u, TOP.h - 1 - v);
  let c = metal(u, v, 520, 0.03 + 0.3 * bell(edge, 5), [0.4, 0.41, 0.4]);
  c = times(c, 0.85 + 0.3 * fbm(u / 60, v / 1.8, 521));
  c = times(c, 1 - 0.55 * bell(edge - 6, 1.4) + 0.4 * bell(edge - 8.5, 1));
  // what was spilled and never came off
  for (const [x, y, a, b, k] of [[150, 96, 40, 22, 0.75], [196, 112, 16, 9, 0.8], [98, 70, 11, 8, 0.7], [286, 128, 22, 12, 0.45]])
    c = mix(c, [0.13, 0.028, 0.022], k * step(1.05, 0.55, Math.hypot((u - x) / a, (v - y) / b) + 0.7 * (fbm(u / 7, v / 7, x) - 0.5)));
  c = mix(c, [0.2, 0.15, 0.06], 0.5 * bell(Math.hypot(u - 250, v - 70) - 13, 1.6) * step(0.3, 0.5, fbm(u / 9, v / 9, 4)));
  return mix(c, SOOT, 0.35 * step(0.6, 0.78, fbm(u / 30, v / 20, 531)));
};
const mat = (c, u, v) => {
  const d = Math.min(u - 96, 262 - u, v - 66, 152 - v);
  if (d < -2) return c;
  let m = times([0.075, 0.12, 0.085], 0.65 + 0.7 * fbm(u / 9, v / 9, 540));
  m = times(m, 1 + 0.5 * Math.max(bell(((u - 96) % 16) - 1, 0.7), bell(((v - 66) % 16) - 1, 0.7)) * step(0.6, 0.4, fbm(u / 12, v / 12, 541)));
  m = mix(m, SOOT, 0.8 * step(0.56, 0.7, fbm(u / 22, v / 16, 542)));
  return times(d < 0 ? times(c, 0.45) : m, 1 - 0.4 * bell(d, 1.5));
};
canvas.zone(TOP, KIND === "med" ? steelTop : (u, v) => {
  const wide = TOP.h / PLANKS;
  const k = Math.min(PLANKS - 1, Math.floor(v / wide));
  const in_ = v - k * wide;
  let c = wood(u + 90 * k, v, 30 + k * 7, BOARDS[k]);
  // gaps, ragged, with dirt in them
  c = mix(c, SOOT, bell(Math.min(in_, wide - in_), 1.5 + 2.2 * fbm(u / 11, k, 61)));
  for (const x of [17, 343]) for (const y of [wide * 0.28, wide * 0.72]) {
    c = mix(c, [0.16, 0.085, 0.045], 0.7 * bell(Math.hypot(u - x, in_ - y), 7));
    c = bolt(c, u, in_, x, y, 2.3);
  }
  // one plank is joined on from another
  if (k === 1 && u > 214) {
    c = wood(u, v, 140, [0.47, 0.37, 0.25]);
    c = mix(c, SOOT, Math.max(bell(Math.min(in_, wide - in_), 2.4), bell(u - 214, 1.6)));
    for (const y of [wide * 0.3, wide * 0.7]) c = bolt(c, u, in_, 222, y, 2.2);
  }
  // oil that has soaked in, soot, a burn, a ring
  c = mix(c, [0.045, 0.037, 0.03], 0.7 * step(0.55, 0.72, fbm(u / 38, v / 30, 71)));
  c = mix(c, SOOT, 0.95 * step(1.1, 0.3, Math.hypot((u - 244) / 34, (v - 96) / 25) + 0.6 * (fbm(u / 6, v / 6, 12) - 0.5)));
  c = mix(c, SOOT, 0.6 * bell(Math.hypot(u - 150, v - 112) - 15, 1.8) * step(0.3, 0.5, fbm(u / 9, v / 9, 4)));
  for (const [x, y, a, l] of [[96, 138, 0.35, 34], [112, 146, 0.3, 26], [196, 128, -0.5, 30], [300, 120, 0.8, 22], [206, 40, 0.15, 40], [70, 60, -0.7, 24], [286, 150, 0.1, 44], [140, 84, 1.1, 18]]) {
    const along = (u - x) * Math.cos(a) + (v - y) * Math.sin(a);
    const off = -(u - x) * Math.sin(a) + (v - y) * Math.cos(a);
    if (Math.abs(along) < l) c = times(c, 1 - 0.7 * bell(off, 0.9) + 0.45 * bell(off - 1.8, 0.8));
  }
  // a hole that was covered with a plate of steel, screwed on
  if (u > 54 && u < 112 && v > 8 && v < 56) {
    c = metal(u, v, 333, 0.5, [0.2, 0.19, 0.17]);
    const rim = Math.min(u - 54, 112 - u, v - 8, 56 - v);
    c = times(c, 1 - 0.6 * bell(rim, 1.2) + 0.5 * bell(rim - 2.6, 0.9));
    for (const x of [60, 106]) for (const y of [14, 50]) c = bolt(c, u, v, x, y, 2.3);
  }
  if (KIND === "gun") return mat(times(c, 0.72), u, v);
  // the front is rubbed by the arms leaned on it
  return mix(c, [0.45, 0.37, 0.27], 0.5 * step(152, 176, v) * fbm(u / 20, v / 8, 90));
}, 0);
canvas.zone(EDGE, KIND === "med" ? (u, v) => times(metal(u, v, 525, 0.12, [0.38, 0.39, 0.38]), 1.1 - 0.45 * (v / EDGE.h)) : (u, v) => {
  let c = wood(u, v * 1.2, 77, [0.38, 0.29, 0.2]);
  c = mix(c, SOOT, 0.55 * step(0.55, 0.75, fbm(u / 12, v / 9, 31)));
  // bitten and splintered along its upper edge
  c = mix(c, [0.4, 0.31, 0.21], 0.7 * step(0.56, 0.66, fbm(u / 7, 3, 35)) * step(9, 2, v));
  // a strap of steel nailed over a split
  if (u > 226 && u < 262) {
    c = metal(u, v, 350, 0.55, [0.2, 0.19, 0.17]);
    c = times(c, 1 - 0.6 * bell(Math.min(u - 226, 262 - u), 1.3));
    for (const x of [233, 255]) c = bolt(c, u, v, x, 14, 2.4);
  }
  return times(c, 1.16 - 0.5 * (v / EDGE.h));
}, 0);
const enamelBoard = (u, v) => {
  const edge = Math.min(u, v, BOARD.w - 1 - u, BOARD.h - 1 - v);
  let c = metal(u, v, 551, 0.04 + 0.4 * bell(edge, 6), [0.43, 0.445, 0.4]);
  // tiles of enamelled steel, a red cross on one
  c = times(c, 1 - 0.55 * Math.max(bell((u % 60) - 1, 1), bell((v % 44) - 1, 1)));
  const [x, y] = [Math.abs(u - 300), Math.abs(v - 52)];
  if ((x < 8 && y < 24) || (y < 8 && x < 24)) c = mix(c, [0.36, 0.045, 0.04], 0.9 * step(0.68, 0.5, fbm(u / 6, v / 6, 560) * 0.6 + fbm(u / 2, v / 2, 561) * 0.4));
  return runs(c, u, v, [[40, 0, 80], [118, 10, 60], [179, 0, 110], [241, 0, 70], [330, 8, 100]], 565);
};
canvas.zone(BOARD, KIND === "med" ? enamelBoard : (u, v) => {
  const edge = Math.min(u, v, BOARD.w - 1 - u, BOARD.h - 1 - v);
  let c = metal(u, v, 101, 0.02 + 0.55 * bell(edge, 7), own([0.15, 0.165, 0.155], [0.13, 0.135, 0.1]));
  if (v > 112) c = hazard(c, u, v, 130);
  c = runs(c, u, v, [[34, 0, 90], [92, 20, 70], [131, 0, 118], [204, 8, 64], [262, 0, 100], [322, 26, 90], [350, 0, 60]], 170);
  const hole = Math.hypot(((u + 2) % 12) - 6, ((v + 1) % 12) - 6);
  c = mix(c, rust(u, v, 180), 0.45 * bell(hole - 3, 1));
  c = times(c, 1 - 0.9 * step(2.5, 1.5, hole));
  // the lower part is black with what was wiped on it
  return mix(times(c, 0.82 + 0.36 * bell(v - 30, 60)), SOOT, 0.4 * step(0.5, 0.75, fbm(u / 30, v / 22, 190)));
}, 0);
canvas.zone(PAINT, (u, v) => times(metal(u, v, 11, own(0.17, 0.13, 0.08) + 0.25 * bell(Math.min(v, 175 - v), 3), own([0.165, 0.185, 0.175], [0.17, 0.18, 0.1], [0.4, 0.43, 0.38])), 1.05), 0);
// the three drawers are of three cabinets
const FRONTS = own([[0.17, 0.185, 0.17], [0.31, 0.235, 0.1], [0.15, 0.16, 0.165]], [[0.18, 0.19, 0.1], [0.15, 0.155, 0.09], [0.12, 0.12, 0.115]], [[0.43, 0.44, 0.39], [0.4, 0.42, 0.38], [0.2, 0.33, 0.32]]);
canvas.zone(DRAWER, (u, v) => {
  let c = metal(u, v, 211, 0.22 + 0.4 * bell(Math.min(u, v, 179 - u, 175 - v), 4), own([0.15, 0.165, 0.155], [0.14, 0.145, 0.085], [0.36, 0.385, 0.345]));
  for (const [k, [y0, y1]] of [[8, 52], [60, 104], [112, 168]].entries()) {
    if (u > 8 && u < 172 && v > y0 && v < y1) {
      const edge = Math.min(u - 8, 172 - u, v - y0, y1 - v);
      c = metal(u + 37 * k, v, 220 + k * 9, 0.14 + 0.4 * bell(edge, 5), FRONTS[k]);
      if (KIND !== "med" && k === 2 && v > y1 - 17) c = hazard(c, u, v, 240);
      if (k === 0) c = stencil(c, u, v, 122, y0 + 9, 4, "H-7", [0.42, 0.39, 0.3], 250);
    }
    c = panel(c, u, v, 8, y0, 172, y1);
    // a card in its holder, yellowed, the writing too small to read; one is lost
    if (k !== 1 && u > 70 && u < 110 && v > y0 + 5 && v < y0 + 17) {
      c = times([0.42, 0.36, 0.24], 0.7 + 0.45 * fbm(u / 5, v / 5, y0));
      if (Math.abs(v - y0 - 9) < 1.1 && u > 76 && u < 76 + 26 * fbm(u / 3, y0, 3) + 6) c = times(c, 0.35);
    }
    c = runs(c, u, v, [[72, y0 + 24, 30], [118, y0 + 24, 26], [24, y0 + 4, 34], [156, y0 + 10, 30]], 260 + k);
    if (u > 14 && u < 166) c = times(c, 1 - 0.4 * bell(v - y0 - 36, 2.4));
  }
  return times(c, 1.08 - 0.25 * (v / DRAWER.h));
}, 0);
canvas.zone(STEEL, (u, v) => {
  const fine = fbm(u / 12, v / 1.6, 5);
  let c = times([0.43, 0.425, 0.41], 0.6 + 0.55 * fine + 0.3 * bell(v - 34, 16));
  c = mix(c, [0.17, 0.145, 0.125], 0.5 * step(0.48, 0.74, fbm(u / 18, v / 10, 43)));
  return mix(c, rust(u, v, 44), 0.75 * step(0.6, 0.72, fbm(u / 12, v / 10, 44)));
}, 0);
canvas.zone(GRIP, (u, v) => {
  if (KIND === "med") return times([0.27, 0.03, 0.028], 0.6 + 0.6 * fbm(u / 14, v / 14, 590) + 0.5 * bell(v - 20, 8)); // dark red: the bag and its hose
  const c = times(wood(u, v, 140, own([0.45, 0.31, 0.18], [0.36, 0.19, 0.1])), 0.85 + 0.4 * bell(v - 26, 18));
  return mix(c, SOOT, 0.35 * step(0.5, 0.75, fbm(u / 10, v / 10, 145)));
}, 0);
// what was red once
canvas.zone(RED, (u, v) => times(metal(u, v, 61, own(0.15, 0.1, 0.04), own([0.29, 0.075, 0.055], [0.19, 0.2, 0.095], [0.5, 0.5, 0.45])), 0.85 + 0.35 * bell(v - 22, 14)), 0);
// the medical bench's: a white box with a red cross. The gun bench's: olive boards with yellow letters
const whiteBox = (u, v) => {
  const edge = Math.min(u, v, CRATE.w - 1 - u, CRATE.h - 1 - v);
  let c = metal(u, v, 571, 0.03 + 0.3 * bell(edge, 4), [0.5, 0.5, 0.45]);
  const [x, y] = [Math.abs(u - 76), Math.abs(v - 48)];
  if ((x < 9 && y < 28) || (y < 9 && x < 28)) c = mix(c, [0.42, 0.045, 0.04], 0.93 * step(0.72, 0.54, fbm(u / 6, v / 6, 575) * 0.6 + fbm(u / 2, v / 2, 576) * 0.4));
  return runs(c, u, v, [[20, 0, 70], [132, 0, 50], [104, 60, 36]], 577);
};
canvas.zone(CRATE, KIND === "med" ? whiteBox : (u, v) => {
  const k = Math.floor(v / 25);
  const in_ = v - 25 * k;
  let c = wood(u + 60 * k, v, 190 + k, own([[0.35, 0.29, 0.215], [0.29, 0.25, 0.2], [0.39, 0.295, 0.2], [0.32, 0.26, 0.19]], [[0.21, 0.215, 0.11], [0.18, 0.185, 0.1], [0.22, 0.215, 0.12], [0.17, 0.175, 0.095]])[k & 3]);
  c = stencil(c, u, v, 34, 34, 6, "9-07", own([0.07, 0.05, 0.045], [0.5, 0.42, 0.12]), 195);
  c = mix(c, SOOT, 0.95 * bell(Math.min(in_, 25 - in_), 1.8));
  for (const x of [9, 143]) {
    if (Math.abs(u - x) < 9) c = times(wood(v, u, 222, [0.2, 0.16, 0.12]), 1 - 0.5 * bell(Math.abs(u - x) - 9, 1.6));
    c = mix(c, [0.15, 0.08, 0.045], 0.6 * bell(Math.hypot(u - x, in_ - 12.5), 6));
    c = bolt(c, u, in_, x, 12.5, 2.2);
  }
  return c;
}, 0);
// the gun bench's: brass. The medical bench's: brown glass with a paper label round it
const brass = (u, v) => mix(times([0.5, 0.36, 0.13], 0.6 + 0.6 * fbm(u / 9, v / 3, 581) + 0.35 * bell(v - 24, 10)), [0.16, 0.11, 0.05], 0.6 * step(0.56, 0.74, fbm(u / 8, v / 8, 582)));
const bottle = (u, v) => {
  let c = times([0.25, 0.115, 0.035], 0.7 + 0.5 * fbm(u / 12, v / 12, 585) + 0.8 * bell(u % 38 - 12, 3));
  if (u % 76 > 34 && v > 10 && v < 62) c = times([0.47, 0.43, 0.33], 0.7 + 0.45 * fbm(u / 6, v / 6, 586));
  return c;
};
canvas.zone(CAN, KIND === "gun" ? brass : KIND === "med" ? bottle : (u, v) => {
  // a label round a tin, most of it gone, the tin rusted through it
  const worn = step(0.42, 0.56, fbm(u / 9, v / 9, 300) * 0.7 + fbm(u / 3, v / 3, 301) * 0.3);
  let c = v > 12 && v < 60 ? (v > 30 && v < 42 ? [0.36, 0.31, 0.2] : [0.1, 0.15, 0.14]) : [0.25, 0.245, 0.235];
  c = mix(times(c, 0.7 + 0.5 * fbm(u / 14, v / 14, 310)), rust(u, v, 320), 0.9 * worn);
  return times(c, 1 - 0.5 * bell(v - 12, 1.4) - 0.5 * bell(v - 60, 1.4));
}, 0);
canvas.zone(DARK, (u, v) => mix(times([0.07, 0.068, 0.07], 0.7 + 0.7 * fbm(u / 8, v / 8, 17)), rust(u, v, 18), 0.5 * step(0.58, 0.72, fbm(u / 12, v / 9, 19))), 0);
canvas.zone(CASE, (u, v) => times(metal(u, v, 401, 0.16, own([0.115, 0.115, 0.11], [0.12, 0.125, 0.08], [0.38, 0.4, 0.36])), 1.1 - 0.4 * (v / CASE.h)), 0);

// the tube of the lamp: full bright, white at its middle, and round it the purple of the HAVOC 9 menus, amber, or a cold green
const glow = workshop.sheet(32, 32);
glow.zone({ x: 0, y: 0, w: 32, h: 32 }, (u, v) => mix(own([0.5, 0.24, 0.78], [0.85, 0.42, 0.1], [0.2, 0.68, 0.6]), own([1, 0.95, 1], [1, 0.95, 0.8], [0.94, 1, 1]), bell(v - 15.5, 7) * (1 - 0.6 * bell(Math.min(u, 31 - u), 2))), 0);

// ---- the damage: the same picture shot at and burnt. Every mark is a function of the place, with lower thresholds for the second step, so that the
// damage grows where it was and nothing moves
const HURT = [
  { scorch: 0.62, hole: 0.3, scratch: 0.55, open: 1, dark: 0.93 },
  { scorch: 0.545, hole: 0.42, scratch: 0.48, open: 0.64, dark: 0.74 },
];
const WOODEN = KIND === "med" ? [] : [TOP, EDGE, CRATE, GRIP];
const inZone = (z, u, v) => u >= z.x && u < z.x + z.w && v >= z.y && v < z.y + z.h;
/** The nearest shot hole of a grid of cells: how far, in pixels, and where it lies from (u, v). */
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
  const fresh = wooden ? [0.56, 0.42, 0.26] : [0.52, 0.52, 0.5]; // what shows where it broke just now
  c = times(c, L.dark);
  // scratches and grazes, all along one way in each patch
  const where = fbm(u / 40, v / 34, 701);
  if (where > L.scratch) {
    const a = 6 * fbm(u / 90, v / 80, 702);
    const line = fbm((u * Math.cos(a) + v * Math.sin(a)) / 46, (v * Math.cos(a) - u * Math.sin(a)) / 1.5, 703);
    c = mix(c, fresh, 0.75 * step(0.66, 0.74, line) * step(L.scratch, L.scratch + 0.06, where));
  }
  // broken away: splinters of wood and the dark behind them, or sheet metal torn open
  const gone = wooden ? 0.6 * fbm(u / 34, v / 10, 711) + 0.4 * fbm(u / 12, v / 2.2, 712) : 0.75 * fbm(u / 26, v / 24, 713) + 0.25 * fbm(u / 4, v / 4, 714);
  if (gone > L.open) c = mix(times(SOOT, 0.6 + 0.8 * fbm(u / 5, v / 5, 715)), [0.14, 0.08, 0.05], 0.4 * step(0.5, 0.7, fbm(u / 9, v / 2, 716)));
  else if (gone > L.open - 0.028) c = times(fresh, 0.75 + 0.5 * fbm(u / 6, v / 1.6, 717));
  // burnt: brown at the rim, soot within
  const burn = 0.8 * fbm(u / 44, v / 38, 721) + 0.2 * fbm(u / 8, v / 8, 722);
  c = mix(c, times([0.3, 0.18, 0.1], 0.5 + 0.8 * fbm(u / 7, v / 7, 723)), 0.65 * step(L.scorch - 0.07, L.scorch, burn));
  c = mix(c, times(SOOT, 0.7 + 0.7 * fbm(u / 6, v / 6, 724)), 0.86 * step(L.scorch, L.scorch + 0.06, burn));
  // shot holes: black, with a torn bright rim; in wood with splinters along the grain, in metal in a dent
  const s = shot(u, v, L.hole, 731);
  if (s.d < s.r * 0.95) return times(SOOT, 0.45);
  if (wooden && Math.abs(s.y) < s.r * 1.1 && Math.abs(s.x) < s.r * 5) return mix(c, fresh, 0.85 * step(0.4, 0.6, fbm(u / 9, v / 1.1, 733)) * (1 - Math.abs(s.x) / (s.r * 5)));
  if (s.d < s.r * 1.7) return mix(c, fresh, 0.8 * (1 - (s.d - s.r) / (s.r * 0.8)));
  if (!wooden && s.d < s.r * 3) return times(c, 1 + (0.5 * -s.y / s.d - 0.15) * (1 - (s.d - s.r * 1.7) / (s.r * 1.3)));
  return c;
}
/** A picture ({ width, height, rgb }) with `fn(colour, u, v)` done to every pixel. */
function redo(image, fn) {
  const rgb = Uint8Array.from(image.rgb);
  for (let v = 0; v < image.height; v++)
    for (let u = 0; u < image.width; u++) {
      const at = (v * image.width + u) * 3;
      fn([rgb[at] / 255, rgb[at + 1] / 255, rgb[at + 2] / 255], u, v).forEach((x, i) => (rgb[at + i] = Math.max(0, Math.min(255, Math.round(x * 255)))));
    }
  return { ...image, rgb };
}

// ---- the shape
const mesh = workshop.shape(SIZE, SIZE);
const lamp = workshop.shape(32, 32);
const PPU = 6; // the picture's dots to a unit, as the top has

/** A place in a zone for a face `a` by `b` units, at 6 dots to the unit where the zone is large enough; `n` moves it about so that no two parts look alike. */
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
 * `lean` moves its points afterwards.
 */
function block([x0, x1], [y0, y1], [z0, z1], bevel, zones, lean = (p) => p) {
  const pick = (face) => {
    if (zones.w) return zones;
    return face in zones ? zones[face] : zones.else;
  };
  const b = Math.min(bevel, (x1 - x0) / 2.2, (y1 - y0) / 2.2, (z1 - z0) / 2.2);
  const size = [x1 - x0, y1 - y0, z1 - z0];
  const low = [x0, y0, z0];
  const mid = [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2];
  const at = (s, axis) => low[axis] + size[axis] * s;
  // a corner of the face of `axis`, cut back by the bevel along the two others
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
    // across the picture goes the width (y), or the depth on the two ends; down it the height, or the depth on the top
    const h = axis === 1 ? 0 : 1;
    const v = axis === 2 ? 0 : 2;
    const s = (p[h] - low[h]) / size[h];
    let t = (p[v] - low[v]) / size[v];
    if (v === 2) t = 1 - t;
    const long = !exact && size[v] > size[h] * 1.5 && size[v] > 8; // tall narrow things lie along the picture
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
  const V = (p, face, axis) => mesh.V(lean(p), uv(face.zone, face.exact, p, axis));
  const inside = lean(mid);
  for (let axis = 0; axis < 3; axis++)
    for (const side of [0, 1]) {
      const face = faceOf(axis, side);
      if (!face) continue;
      const c = [[0, 0], [1, 0], [1, 1], [0, 1]].map(([i, j]) => V(corner(axis, side, i, j), face, axis));
      mesh.quad(...c, inside);
    }
  if (b < 0.05) return;
  // the cut edges: between the face of `axis` and the face of the next one
  for (let axis = 0; axis < 3; axis++) {
    const next = (axis + 1) % 3;
    for (const s of [0, 1])
      for (const t of [0, 1]) {
        const face = faceOf(axis, s) ?? faceOf(next, t);
        if (!face || !faceOf(axis, s) || !faceOf(next, t)) continue;
        // corner(axis, side, i along next, j along the third); corner(next, side, i along the third, j along axis)
        const q = [corner(axis, s, t, 0), corner(axis, s, t, 1), corner(next, t, 1, s), corner(next, t, 0, s)];
        mesh.quad(...q.map((p) => V(p, face, axis)), inside);
      }
  }
  for (const i of [0, 1])
    for (const j of [0, 1])
      for (const k of [0, 1]) {
        const face = faceOf(0, i);
        if (!face || !faceOf(1, j) || !faceOf(2, k)) continue;
        mesh.tri(V(corner(0, i, j, k), face, 0), V(corner(1, j, k, i), face, 0), V(corner(2, k, i, j), face, 0), inside);
      }
}
/** A round thing along an axis: rings of [along, radius]. `at(s, a, b)` places a point of it. */
function round(rings, zone, at, sides = 10, caps = [true, true], name = "round") {
  const girth = Math.max(...rings.map((r) => r[1])) * 2 * Math.PI;
  const long = Math.abs(rings.at(-1)[0] - rings[0][0]);
  mesh.turn(rings, patch(zone, Math.max(1, long), Math.max(1, girth)), { name, sides, caps, at });
}
const upright = (x, y) => (s, a, b) => [x + a, y + b, s];

// the top: planks, with a lip at each end
block([-15, 15], [-30, 30], [33, 36], 0.45, { top: [TOP], front: [EDGE], back: [EDGE], else: KIND === "med" ? STEEL : GRIP });
// the frame
const FOOT = 12.6;
const SIDEWAYS = 27;
for (const x of [-FOOT, FOOT])
  for (const y of [-SIDEWAYS, SIDEWAYS]) {
    block([x - 1.3, x + 1.3], [y - 1.3, y + 1.3], [0.8, 33], 0.35, { top: null, else: PAINT });
    block([x - 2.1, x + 2.1], [y - 2.1, y + 2.1], [0, 0.9], 0.25, { under: null, else: DARK });
  }
for (const x of [-FOOT, FOOT]) block([x - 0.8, x + 0.8], [-25.7, 25.7], [29.6, 33], 0.25, { top: null, left: null, right: null, else: PAINT });
for (const y of [-SIDEWAYS, SIDEWAYS]) {
  block([-11.3, 11.3], [y - 0.8, y + 0.8], [29.6, 33], 0.25, { top: null, front: null, back: null, else: PAINT });
  block([-11.3, 11.3], [y - 0.8, y + 0.8], [5.2, 7.2], 0.25, { front: null, back: null, else: PAINT });
}
// braces at the back, crossed
for (const s of [-1, 1]) {
  const a = [s * -25.6, 9];
  const b = [s * 25.6, 28];
  const lean = ([x, y, z]) => [x, a[0] + ((b[0] - a[0]) * (y + 10)) / 20, z + a[1] + ((b[1] - a[1]) * (y + 10)) / 20];
  block([-12.9 + s * 0.35, -12.3 + s * 0.35], [-10, 10], [-0.9, 0.9], 0, { left: null, right: null, else: PAINT }, lean);
}
// the shelf below: three boards
for (const k of [0, 1, 2]) block([-12.4 + k * 8.4, -4.4 + k * 8.4], [-28.4, 28.4], [7.2, 8.3], 0.2, KIND === "med" ? STEEL : { under: GRIP, else: CRATE });
// the drawers
block([-11, 12.6], [6.5, 25.4], [12.5, 33], 0.3, { front: [DRAWER], top: null, else: PAINT });
const DRAWN = (v) => 33 - (v / DRAWER.h) * 20.5;
for (const v of [37, 89, 146]) {
  const z = DRAWN(v);
  block([13.4, 14.1], [12.4, 19.5], [z - 0.45, z + 0.45], 0.18, STEEL);
  for (const y of [12.4, 18.8]) block([12.5, 13.6], [y, y + 0.7], [z - 0.35, z + 0.35], 0, { front: null, back: null, else: STEEL });
}

const tilt = (mx, my, deg) => ([x, y, z]) => {
  const a = (deg * Math.PI) / 180;
  return [mx + (x - mx) * Math.cos(a) - (y - my) * Math.sin(a), my + (x - mx) * Math.sin(a) + (y - my) * Math.cos(a), z];
};
/** A thin round rod from a to b. */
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
const VY = -19;
function vice() {
  round([[36, 3], [36.7, 3], [37.1, 2.3]], STEEL, upright(8.5, VY), 12, [false, true], "foot");
  block([3.4, 11.6], [VY - 1.5, VY + 1.5], [36.8, 39], 0.4, RED);
  block([2.8, 5.6], [VY - 3.2, VY + 3.2], [38.4, 42.2], 0.5, RED);
  block([5.6, 6.1], [VY - 3.1, VY + 3.1], [40.3, 42], 0.1, STEEL);
  block([9.4, 12.2], [VY - 3.2, VY + 3.2], [38.4, 42.2], 0.5, RED);
  block([8.9, 9.4], [VY - 3.1, VY + 3.1], [40.3, 42], 0.1, STEEL);
  round([[5, 0.7], [15.2, 0.7]], STEEL, (s, a, b) => [s, VY + a, 39.4 + b], 8);
  round([[15, 1], [16.4, 1]], STEEL, (s, a, b) => [s, VY + a, 39.4 + b], 8);
  round([[-3.4, 0.3], [3.4, 0.3]], STEEL, (s, a, b) => [15.7 + a, VY + s * 0.8, 39.4 + b - s * 0.55], 6);
  for (const s of [-3.4, 3.4]) round([[-0.5, 0.2], [-0.3, 0.5], [0.3, 0.5], [0.5, 0.2]], STEEL, (t, a, b) => [15.7 + a, VY + s * 0.8 + t * 0.8, 39.4 + b - s * 0.55 - t * 0.55], 6);
}
// ---- what lies on the crafting bench and under it
function craftThings() {
// the shelf's load: a crate with junk in it, tins, a can of oil
const crateLean = tilt(0, -16, 6);
const C = { x0: -7, x1: 8.5, y0: -24, y1: -8, z0: 8.3, z1: 17 };
for (const [x, t] of [[C.x1 - 1, "front"], [C.x0, "back"]]) block([x, x + 1], [C.y0, C.y1], [C.z0, C.z1], 0.15, { [t]: [CRATE], under: null, else: CRATE }, crateLean);
for (const [y, t] of [[C.y0, "left"], [C.y1 - 1, "right"]]) block([C.x0 + 1, C.x1 - 1], [y, y + 1], [C.z0, C.z1], 0, { [t]: [CRATE], under: null, front: null, back: null, else: CRATE }, crateLean);
block([C.x0 + 1, C.x1 - 1], [C.y0 + 1, C.y1 - 1], [12, 14.4], 0, { top: DARK, else: null }, crateLean);
round([[-6.5, 1], [6.5, 1]], STEEL, (s, a, b) => crateLean([1 + s * 0.8, -18.5 + a + s * 0.28, 15.2 + b + s * 0.12]), 8);
round([[-5, 0.7], [7.5, 0.7]], PAINT, (s, a, b) => crateLean([2 + a - s * 0.2, -15 + s, 15.6 + b - s * 0.05].map((x, i) => (i === 1 ? Math.max(-22.6, Math.min(-9.4, x)) : x))), 8);
block([2.5, 6.5], [-21.5, -17], [13.5, 17.6], 0.3, RED, (p) => crateLean(tilt(4, -19, 24)(p)));
round([[8.3, 2.5], [8.7, 2.7], [13.6, 2.7], [14, 2.5]], CAN, upright(5.5, 0.6), 12, [false, true], "tin");
round([[8.3, 2.2], [12.6, 2.2], [13, 2]], CAN, upright(-2, 1), 12, [false, true], "tin");

// on the top, left at the front: the vice
vice();
// a plate held in it
block([6.1, 8.9], [VY - 2.2, VY + 1.8], [40.6, 43.8], 0.15, STEEL);

// at the right, at the back: a red toolbox, its lid with a handle
const boxLean = tilt(-6, 19, -5);
block([-10.4, -2.4], [12, 26], [36, 41.5], 0.5, { under: null, else: RED }, boxLean);
block([-10.6, -2.2], [11.8, 26.2], [41.5, 43], 0.6, { under: null, else: RED }, boxLean);
for (const y of [15.6, 21.8]) {
  block([-6.8, -6], [y, y + 0.7], [42.9, 44.8], 0.1, STEEL, boxLean);
  block([-2.2, -1.7], [y, y + 0.9], [40.4, 42.2], 0.1, STEEL, boxLean);
}
round([[15.2, 0.5], [22.9, 0.5]], DARK, (s, a, b) => boxLean([-6.4 + a, s, 45 + b]), 8);
// loose on the planks: a hammer, a tin with brushes, a nut
const lie = tilt(6, 2, -32);
round([[-5, 0.45], [2, 0.5], [5, 0.36]], GRIP, (s, a, b) => lie([6 + a, 2 + s, 36.55 + b]), 8);
block([4.6, 7.4], [6.2, 7.6], [36, 37.4], 0.25, STEEL, lie);
block([7.3, 9.2], [6.4, 7.4], [36.2, 37.2], 0.4, STEEL, lie);
round([[36, 1.9], [36.3, 2], [40.4, 2], [40.6, 1.8]], CAN, upright(-9, -4), 12, [false, false], "tin");
block([-10.3, -7.7], [-5.3, -2.7], [39, 39.4], 0, { top: DARK, else: null });
for (const [dx, dy, h, z] of [[-0.6, 0.5, 44.5, RED], [0.5, -0.7, 45.6, GRIP], [0.7, 0.7, 43.8, DARK]])
  round([[37, 0.28], [h, 0.36]], z, (s, a, b) => [-9 + dx * (1 + (s - 37) / 9) + a, -4 + dy * (1 + (s - 37) / 9) + b, s], 6);
}
// ---- what lies on the gun bench, under it and on its board
function gunThings() {
  // under it: two crates of ammunition, one on the other, and cans of powder
  const low = tilt(0, -15, 4);
  const high = tilt(0, -15, -7);
  block([-8, 9], [-25, -5], [8.3, 16.3], 0.4, { front: [CRATE], under: null, else: CRATE }, low);
  block([-7, 7.5], [-23, -8], [16.4, 23], 0.4, { front: [CRATE], under: null, else: CRATE }, high);
  for (const y of [-25.3, -5.6]) block([-2, 3], [y, y + 0.9], [12.6, 13.6], 0.2, GRIP, low);
  round([[8.3, 2.4], [14, 2.4], [14.6, 1.6], [15.4, 1.6]], RED, upright(5, 0.8), 12, [false, true], "can");
  round([[8.3, 2.4], [13, 2.4], [13.6, 1.6], [14.4, 1.6]], DARK, upright(-2.5, 1.4), 12, [false, true], "can");

  // a barrel in the vice
  vice();
  round([[-29, 0.95], [-28.4, 1.05], [-13, 1.2], [-12.6, 1.5], [-9.4, 1.5]], DARK, (s, a, b) => [7.5 + a, s, 41.3 + b], 10);
  round([[-29.1, 0.55], [-29.05, 0.5]], STEEL, (s, a, b) => [7.5 + a, s, 41.3 + b], 8, [true, false]);

  // the press for cartridges: a cast column, its head, the ram, the long lever with a ball, a hopper of powder
  const P = { x: -2, y: 8 };
  block([P.x - 3, P.x + 4.6], [P.y - 2.6, P.y + 2.6], [36, 37.2], 0.4, RED);
  block([P.x - 2.4, P.x + 0.2], [P.y - 1.3, P.y + 1.3], [37, 47.6], 0.5, RED);
  block([P.x - 2.4, P.x + 4.6], [P.y - 1.9, P.y + 1.9], [47, 49.4], 0.5, RED);
  round([[37, 0.9], [42, 0.9], [42.3, 1.5], [43, 1.5]], STEEL, upright(P.x + 2.6, P.y), 10);
  round([[43, 0.5], [44.6, 0.5], [45.3, 0.2]], CAN, upright(P.x + 2.6, P.y), 8);
  round([[45.6, 0.8], [47.2, 0.9]], STEEL, upright(P.x + 2.6, P.y), 10);
  round([[49.4, 0.7], [50.2, 1.7], [54, 1.7], [54.3, 1.3]], CAN, upright(P.x + 2.6, P.y), 12);
  rod([P.x + 1.6, P.y + 2.2, 38.6], [P.x + 4.6, P.y + 4.6, 49.6], 0.36, STEEL);
  round([[-0.9, 0.3], [-0.5, 0.85], [0.5, 0.85], [0.9, 0.3]], DARK, (s, a, b) => [P.x + 4.7 + a, P.y + 4.7 + b, 50.2 + s], 8);

  // boxes of ammunition: a closed one at the back, an open one at the front with the cartridges standing in it
  const back = tilt(-7, 21, -6);
  block([-11, -3], [14.6, 27.6], [36, 42.4], 0.4, { under: null, else: RED }, back);
  block([-11.2, -2.8], [14.4, 27.8], [42.4, 43.6], 0.4, { under: null, else: RED }, back);
  rod(back([-7, 18, 45]), back([-7, 24, 45]), 0.4, DARK);
  for (const y of [18, 24]) rod(back([-7, y, 43.4]), back([-7, y, 45.2]), 0.28, STEEL);
  const open = tilt(7.5, 21.5, 9);
  block([3.6, 11.4], [16, 27], [36, 38.8], 0.2, { under: null, top: DARK, else: CRATE }, open);
  for (let i = 0; i < 3; i++)
    for (let j = 0; j < 5; j++) {
      if ((i * 5 + j * 3) % 11 === 7) continue; // some are gone
      const [x, y] = open([5.2 + i * 2.3, 17.6 + j * 1.95, 0]);
      round([[38.6, 0.62], [40.6, 0.62], [41, 0.45], [42, 0.12]], CAN, upright(x, y), 7, [false, true]);
    }

  // on the mat: a pistol taken apart, and a few cartridges that rolled away
  const lie = tilt(6, -2, 14);
  block([7.2, 9], [-9, 0], [36.1, 37.3], 0.25, DARK, lie); // the slide
  rod(lie([5.6, -8, 36.6]), lie([5.6, -1.6, 36.6]), 0.42, STEEL, 8); // its barrel
  mesh.tube(Array.from({ length: 33 }, (_, i) => [...lie([3.9 + 0.42 * Math.cos(i * 1.2), -7.6 + i * 0.16, 36.5 + 0.42 * Math.sin(i * 1.2)]), 0.12]), patch(STEEL, 10, 1), { name: "spring", sides: 3 });
  block([9.8, 11.6], [-6, 0.4], [36.1, 37.2], 0.3, DARK, lie); // the frame ...
  block([11.2, 14.3], [-1.9, 0.5], [36.1, 37.2], 0.3, GRIP, lie); // ... and its grip
  block([1, 2.4], [-5.5, -1.2], [36.05, 36.9], 0.15, STEEL, lie); // the magazine
  for (const [x, y, a] of [[11.5, 6, 0.4], [9.4, 8.6, 1.9], [12.4, 10.2, 2.6]])
    round([[0, 0.45], [1.6, 0.45], [2, 0.3], [2.6, 0.1]], CAN, (s, p, q) => [x + s * Math.cos(a) - p * Math.sin(a), y + s * Math.sin(a) + p * Math.cos(a), 36.5 + q], 7);

  // on the board: a shotgun on two pegs, barrels, a pistol, files
  const H = -12.4;
  round([[-24, 0.62], [-4, 0.7]], DARK, (s, a, b) => [H + a, s, 54.4 + b], 8);
  round([[-21.5, 0.55], [-4, 0.55]], STEEL, (s, a, b) => [H + a, s, 52.9 + b], 8);
  block([H - 0.9, H + 0.9], [-16.6, -10], [51.9, 54], 0.4, GRIP);
  block([H - 0.75, H + 0.75], [-4.6, 2.6], [51.7, 55.2], 0.4, STEEL);
  block([H - 0.7, H + 0.7], [2.2, 13], [50.6, 54.6], 0.6, GRIP, ([x, y, z]) => [x, y, z - Math.max(0, y - 3) * 0.28 + Math.max(0, y - 5) * (z < 52 ? -0.12 : 0.06)]);
  for (const [a, c] of [[[-2.8, 51.8], [-2.6, 50.3]], [[-2.6, 50.3], [0.4, 50.3]], [[0.4, 50.3], [1, 51.8]]]) rod([H, a[0], a[1]], [H, c[0], c[1]], 0.16, DARK, 5);
  for (const y of [-19, 0]) rod([-13.4, y, 51.2], [H + 1.4, y, 51.6], 0.3, STEEL);
  for (const [k, zone] of [STEEL, DARK, STEEL].entries()) {
    const y = 17 + k * 2.7;
    round([[42.6 + k * 1.2, 0.8], [45 + k, 0.85], [45.2 + k, 0.6], [57, 0.52]], zone, (s, a, b) => [-12.5 + a, y + b, s], 8);
  }
  block([-13.3, -12.2], [-21, -12.6], [46.6, 48.4], 0.25, DARK);
  block([-13.3, -12.3], [-14.6, -12.4], [42.6, 47], 0.3, GRIP, ([x, y, z]) => [x, y + (46.6 - z) * 0.22, z]);
  rod([-12.8, -16.8, 46.6], [-12.8, -14.6, 45.4], 0.15, DARK, 5);
  for (const k of [0, 1, 2]) {
    const y = -6 + k * 2.4;
    rod([-12.8, y, 41 + k * 0.6], [-12.8, y, 46.2], 0.3, STEEL, 5);
    round([[46.1, 0.5], [49, 0.62], [49.3, 0.4]], GRIP, (s, a, b) => [-12.8 + a, y + b, s], 8);
  }
}
// ---- what stands on the medical bench, under it and on its board
function medThings() {
  /** A bottle: its shoulders, neck and stopper. */
  const bottleAt = (x, y, z, r, h, zone = CAN, cap = RED) => {
    round([[z, r * 0.94], [z + 0.2, r], [z + h * 0.66, r], [z + h * 0.8, r * 0.42], [z + h * 0.9, r * 0.42]], zone, upright(x, y), 9, [false, true], "bottle");
    round([[z + h * 0.88, r * 0.56], [z + h, r * 0.52]], cap, upright(x, y), 8, [true, true], "cap");
  };
  // under it: a cold box with a cross, and two jars
  const box = tilt(0, -15, 5);
  block([-7.5, 8.5], [-25, -5], [8.3, 18], 0.6, { front: [CRATE], under: null, else: RED }, box);
  block([-7.9, 8.9], [-25.4, -4.6], [18.1, 20.6], 0.7, { under: null, else: RED }, box);
  rod(box([0.5, -21, 22]), box([0.5, -9, 22]), 0.45, DARK);
  for (const y of [-21, -9]) rod(box([0.5, y, 20.4]), box([0.5, y, 22.2]), 0.35, DARK);
  bottleAt(5.4, 0.4, 8.3, 2.5, 8.6, CAN, DARK);
  bottleAt(-2.4, 1.4, 8.3, 2.2, 7, STEEL, DARK);

  // a microscope
  const eye = tilt(3, -17, -14);
  block([-1, 7], [-19.6, -14.4], [36, 37.2], 0.5, DARK, eye);
  block([-1, 1.4], [-18, -16], [37, 45], 0.4, RED, (p) => eye([p[0] + Math.max(0, p[2] - 41) * 0.35, p[1], p[2]]));
  block([1.6, 6.4], [-19.2, -14.8], [40, 40.7], 0.15, DARK, eye);
  block([3.2, 4.6], [-18.6, -15.4], [40.7, 40.9], 0, STEEL, eye);
  rod(eye([4, -17, 41.6]), eye([1.8, -17, 50]), 0.95, RED, 10);
  rod(eye([4.1, -17, 41.2]), eye([3.8, -17, 42.4]), 0.45, STEEL, 8, 0.7);
  rod(eye([1.9, -17, 49.6]), eye([1.3, -17, 52]), 0.65, DARK, 8);
  rod(eye([0.2, -19.2, 42]), eye([0.2, -14.8, 42]), 0.7, DARK, 8);

  // instruments on a tray
  const tray = tilt(8, -1, -5);
  block([3.6, 12.6], [-9, 6.6], [36.05, 36.5], 0.1, { under: null, else: STEEL }, tray);
  for (const [x, y] of [[[3.6, 4.1], [-9, 6.6]], [[12.1, 12.6], [-9, 6.6]], [[4.1, 12.1], [-9, -8.5]], [[4.1, 12.1], [6.1, 6.6]]]) block(x, y, [36.4, 37.2], 0, { under: null, else: STEEL }, tray);
  for (const [k, y] of [-7.2, -5.8].entries()) { // scalpels
    block([5 + k, 9 + k], [y - 0.2, y + 0.2], [36.5, 36.8], 0, DARK, tray);
    block([9 + k, 11 + k], [y - 0.3, y + 0.22], [36.55, 36.7], 0, RED, tray);
  }
  for (const s of [-1, 1]) { // a clamp
    rod(tray([5, -3.4 + s * 0.9, 36.8]), tray([11.4, -3.4 - s * 0.15, 36.8]), 0.17, DARK, 5);
    mesh.tube(Array.from({ length: 9 }, (_, i) => [...tray([4.6 + 0.6 * Math.cos(i * 0.785), -3.4 + s * 1.2 + 0.6 * Math.sin(i * 0.785), 36.8]), 0.13]), patch(DARK, 4, 1), { name: "ring", sides: 4 });
  }
  { // a syringe
    const y = 0;
    rod(tray([5.6, y, 37]), tray([9, y, 37]), 0.5, GRIP, 8);
    rod(tray([4, y, 37]), tray([5.7, y, 37]), 0.16, STEEL, 5);
    rod(tray([3.95, y, 37]), tray([4.15, y, 37]), 0.48, STEEL, 8);
    rod(tray([9, y, 37]), tray([11.8, y, 37]), 0.1, STEEL, 4, 0.03);
  }
  for (const [x, y] of [[6, 3.4], [8.2, 4.4], [10.2, 3]]) round([[36.5, 0.7], [37.8, 0.7], [38, 0.45], [38.5, 0.45]], CAN, upright(...tray([x, y, 0]).slice(0, 2)), 8, [false, true], "vial");

  // a flask over a burner
  const F = [-3.5, 8.6];
  round([[36, 2.1], [36.4, 2.1], [37, 0.7], [39.4, 0.6]], STEEL, upright(...F), 10, [false, true], "burner");
  for (const a of [0.5, 2.6, 4.7]) rod([F[0] + 2.4 * Math.cos(a), F[1] + 2.4 * Math.sin(a), 36], [F[0] + 1.5 * Math.cos(a), F[1] + 1.5 * Math.sin(a), 41.4], 0.18, DARK, 5);
  round([[41.2, 1.7], [41.5, 1.7]], DARK, upright(...F), 10);
  round([[41.4, 0.9], [42, 2], [43.4, 2.5], [44.8, 1.9], [45.8, 0.75], [48.4, 0.7], [48.7, 0.95]], CAN, upright(...F), 12, [false, true], "flask");

  // a white cabinet with a cross, its door, and rolls of bandage before it
  block([-12.4, -3.4], [13.4, 27.4], [36, 48.4], 0.5, { front: [CRATE], under: null, back: null, else: RED });
  block([-3.4, -2.7], [14.2, 15], [40.6, 43.6], 0.15, STEEL);
  for (const [x, y, z, r] of [[4.2, 17, 0, 1.7], [4.4, 21.4, 0, 1.7], [4.3, 19.2, 2.9, 1.6]]) {
    round([[y - 1.8, r], [y + 1.8, r]], RED, (s, a, b) => [x + a, s, 36 + r + z + b], 12);
    for (const s of [-1.81, 1.81]) round(s < 0 ? [[y + s - 0.02, 0.55], [y + s, 0.55]] : [[y + s, 0.55], [y + s + 0.02, 0.55]], DARK, (t, a, b) => [x + a, t, 36 + r + z + b], 8);
  }

  // shelves on the board with bottles on them
  for (const z of [43.4, 51.4]) {
    block([-13.4, -9.4], [-25, 10], [z, z + 0.6], 0.12, { back: null, else: STEEL });
    block([-9.6, -9.3], [-25, 10], [z + 1.5, z + 1.9], 0, { left: null, right: null, else: STEEL });
    let y = -23.4;
    for (let k = 0; y < 8.6; k++) {
      const n = (k * 7 + Math.round(z)) % 5;
      const r = [1.25, 0.95, 1.5, 1.1, 0.8][n];
      if ((k + Math.round(z)) % 6 !== 4) bottleAt(-11.5 + (n % 2) * 0.4, y + r - 0.9, z + 0.6, r, [5.4, 4.4, 5, 6.2, 3.8][n], [CAN, STEEL, CAN, CAN, GRIP][n], [DARK, RED, RED, DARK, RED][n]);
      y += 2 * r + 0.7;
    }
  }

  // blood on its pole, the hose hanging down to the top
  rod([-8, -28.2, 36], [-8, -28.2, 66], 0.36, STEEL, 8);
  rod([-8, -28.2, 65.6], [-5, -28.2, 66.6], 0.25, STEEL, 6);
  rod([-5, -28.2, 66.6], [-5, -28.2, 64.4], 0.16, STEEL, 5);
  block([-6, -4], [-30.4, -26], [57, 64.6], 0.8, GRIP);
  block([-6.05, -3.95], [-29.6, -26.8], [59.6, 62.4], 0.1, { left: null, right: null, under: null, top: null, else: RED });
  mesh.tube([[57, -5, -28.2], [54, -5, -28.2], [50, -4.4, -28], [46, -3, -27.4], [42, -1.2, -26.2], [38.4, 0.6, -25], [36.3, 2.2, -24.2], [36.25, 4, -24.6]].map(([z, x, y]) => [x, y, z, 0.2]), patch(GRIP, 20, 1), { name: "hose", sides: 5 });
}

({ craft: craftThings, gun: gunThings, med: medThings })[KIND]();

// the board behind, on two posts, and the lamp over it
for (const y of [-26.5, 26.5]) block([-14.6, -12.8], [y - 0.9, y + 0.9], [36, 61], 0.25, { under: null, else: PAINT });
block([-14.4, -13.4], [-25.6, 25.6], [38.2, 58.4], 0.12, { front: [BOARD], else: PAINT });
for (const y of [-21, 21]) block([-14.2, -7.4], [y - 0.5, y + 0.5], [60, 61], 0.15, { back: null, else: PAINT });
block([-14, -12.9], [-25.6, 25.6], [60, 61], 0.15, { left: null, right: null, else: PAINT });
const HOOD = [[-11.6, 59.2], [-10.8, 61.2], [-7.4, 61.6], [-4.6, 59.4]];
for (let i = 0; i < 3; i++) {
  // the hood is a bent sheet: seen from above and from below
  const [[ax, az], [bx, bz]] = [HOOD[i], HOOD[i + 1]];
  for (const [side, zone] of [[-1, CASE], [1, STEEL]]) {
    const z = patch(zone, 20, 3);
    mesh.quad(...[[ax, -22, az, 0, 0], [ax, 22, az, 1, 0], [bx, 22, bz, 1, 1], [bx, -22, bz, 0, 1]].map(([x, y, h, s, t]) => mesh.V([x, y, h - (side > 0 ? 0.12 : 0)], [z.x + s * z.w, z.y + t * z.h])), [(ax + bx) / 2, 0, side < 0 ? 40 : 80]);
  }
}
for (const y of [-22, 22]) {
  for (const away of [-1, 1]) {
    const z = patch(CASE, 7, 3);
    const V = ([x, h]) => mesh.V([x, y, h], [z.x + ((x + 11.6) / 7) * z.w, z.y + ((61.6 - h) / 2.4) * z.h]);
    mesh.quad(V(HOOD[0]), V(HOOD[1]), V(HOOD[2]), V(HOOD[3]), [-8, y + away, 60]);
  }
}
lamp.turn([[-19.5, 0.75], [19.5, 0.75]], { x: 0, y: 0, w: 32, h: 32 }, { name: "tube", sides: 8, caps: [true, true], at: (s, a, b) => [-8 + a, s, 59.9 + b] });

// what hangs on the crafting bench's board (its face is x = -13.4)
if (KIND === "craft") {
const HANG = -13.3;
// a saw
{
  const z = patch(STEEL, 14, 5);
  const blade = [[-22, 53.6], [-9, 54.4], [-9, 49.6], [-22, 51.8]];
  for (const [x, away] of [[HANG + 0.6, -20], [HANG + 0.4, 0]]) mesh.quad(...blade.map(([y, h]) => mesh.V([x, y, h], [z.x + ((y + 22) / 13) * z.w, z.y + ((54.4 - h) / 4.8) * z.h])), [away, -15, 52]);
  block([HANG, HANG + 1.1], [-9.2, -8], [49.2, 55], 0.3, GRIP);
  block([HANG, HANG + 1.1], [-5.6, -4.5], [49.8, 54.6], 0.3, GRIP);
  for (const h of [49.2, 53.8]) block([HANG, HANG + 1.1], [-8.4, -5], [h, h + 1.2], 0.3, GRIP);
}
// a hammer, head up
round([[42.5, 0.5], [47, 0.52], [52.6, 0.36]], GRIP, (s, a, b) => [HANG + 0.6 + a, 0 + b, s], 8);
block([HANG + 0.1, HANG + 1.3], [-2.4, 1.2], [52.3, 53.9], 0.3, STEEL);
block([HANG + 0.2, HANG + 1.2], [1, 2.7], [52.2, 53.3], 0.4, STEEL);
// wrenches, from large to small
for (const [k, long] of [10, 8.6, 7.2, 6].entries()) {
  const y = 6.4 + k * 2.6;
  const w = 0.62 - k * 0.07;
  const z1 = 55.6;
  block([HANG + 0.1, HANG + 0.6], [y - w, y + w], [z1 - long, z1 - 1], 0.1, STEEL);
  for (const [h, r] of [[z1 - 0.6, w * 1.9], [z1 - long, w * 1.7]]) {
    round([[0, r], [0.75, r]], STEEL, (s, a, b) => [HANG + 0.05 + s, y + a, h + b], 6, [false, true]);
    round([[0.76, r * 0.5], [0.79, r * 0.5]], DARK, (s, a, b) => [HANG + 0.05 + s, y + a, h + b], 6, [false, true]);
  }
}
// screwdrivers
for (const [k, zone] of [RED, DARK, RED].entries()) {
  const y = 17.6 + k * 2.2;
  round([[51.4, 0.6], [52, 0.72], [55, 0.62], [55.4, 0.4]], zone, (s, a, b) => [HANG + 0.8 + a, y + b, s], 8);
  round([[47 + k * 0.8, 0.2], [51.6, 0.2]], STEEL, (s, a, b) => [HANG + 0.8 + a, y + b, s], 6);
}
// a coil of wire
for (const r of [2.9, 2.2]) {
  const n = 14;
  const path = Array.from({ length: n + 1 }, (_, i) => [HANG + 0.5 + (r < 2.5 ? 0.5 : 0), -18 + r * Math.sin((i / n) * 2 * Math.PI), 44 + r * Math.cos((i / n) * 2 * Math.PI), 0.36]);
  mesh.tube(path, patch(DARK, 18, 2), { name: "wire", sides: 5 });
}
}

// ---- the file
const texture = indexed(canvas.image(), `${NAME}.bmp`);
const light = { ...indexed(glow.image(), `${NAME}_lamp.bmp`), flags: 4 };
const on = (tris) => tris.map((t) => t.map((p) => ({ ...p, bone: 0 })));
const whole = buildMdl({
  name: `${NAME}.mdl`,
  bones: [{ name: "bench", parent: -1 }],
  bodyparts: [{ name: "body", models: [{ name: NAME, meshes: [{ tris: on(mesh.tris), texture }, { tris: on(lamp.tris), texture: light }] }] }],
  sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }],
  smooth: 34,
});
// the lamp of a damaged bench is dim and dark at one end, that of a wrecked one is dead
const DIM = [(c, u) => times(c, 0.2 + 0.42 * step(6, 22, u)), (c, u, v) => times([0.1, 0.1, 0.105], 0.5 + 0.8 * fbm(u / 4, v / 4, 741))];
const mdl = withFamilies(whole, HURT.map((L, i) => ({
  [`${NAME}.bmp`]: indexed(redo(canvas.image(), (c, u, v) => hurt(c, u, v, L)), `${NAME}_d${i + 1}.bmp`),
  [`${NAME}_lamp.bmp`]: indexed(redo(glow.image(), DIM[i]), `${NAME}_lamp_d${i + 1}.bmp`),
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
console.log(`${join(OUT, `${NAME}.mdl`)} (${mdl.length} bytes, ${mesh.tris.length + lamp.tris.length} triangles)`);
