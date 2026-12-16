// The Paradise starport: two bays for the largest ships behind the painted blast door upstairs of Uncle Pikky's, in the empty rock inside Paradise City's shell.
// starport() returns { brushes, entities, texlights }: sealed but for the doorway. Coordinates are the merged hive's.
// merge.mjs puts them into the map with starport_fit.mjs. The textures are wads/h9port.wad (starport_tex.py, starport_wad.mjs).
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { M, SMAK } from "../lib.mjs";
const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
const { box, prism, arch, cylinder, cone, light, spotLight, pointEntity, brushEntity, fitted } = S;

// the open inside of the hall, the annex behind the door and the gallery in the east wall
export const HALL = { x0: -3952, x1: -1472, y0: 1408, y1: 3784, floor: -1464, top: -136 };
export const ANNEX = { x1: -2688, y0: 916 };
export const DECK = -803; // the door's floor: terrace, walk and gallery
export const GALLERY = { x0: -1456, x1: -1152, spring: -664 };
export const DOOR = { y0: 1098, y1: 1296, top: -636, x0: -2670, x1: -2632 };
// the great arches across the hall, and the openings of the roof between them
export const SPANS = [{ y0: 1442, y1: 1506 }, { y0: 2608, y1: 2656 }, { y0: 3756, y1: 3784 }];
// the largest ship, 1056 wide, has 23 and 22 units on each side in its opening
export const PADS = [{ bay: 1, y0: 1529, y1: 2585 }, { bay: 2, y0: 2678, y1: 3734 }].map((p) => ({ ...p, x0: -3912, x1: -1512 }));
// a gate is four panels, one under the other, that slide into the west wall, where there is only rock: thick, the step from one to the next, and the seconds it takes
export const GATE = { x0: -3912, x1: -1512, high: -153, thick: 10, step: 11, low: -208, seconds: 7 };
const STAIR = { at: [-3560, 1216], tube: 104, inner: 116, outer: 290, half: 22, step: 7, steps: 40 };
const LIFT2 = { at: [-1352, 2646], r: 100 };

const t = (name, scale = 1) => ({ name, scale });
const WALL = t("cyberwall1", 2), WALL_UP = t("cyberwall2", 2), BAND = t("cyberwall5", 1), FOOT = t("cyberwall6", 1), CROWN = t("cyberwall4", 1);
const RIB = t("mtrim7", 1.5), STEEL = t("e6bmetal2", 1), DARK = t("d_drkmtl_mpanel", 1), GRATE = t("e6basegrate", 1);
const FLOOR = t("cyberfloor", 1), DECKF = t("scifi_floor", 1), PAD = t("h9p_pad", 1), LINE = t("h9p_line", 1), HAZARD = t("h9p_hazard", 1);
const PIPE = t("epi_pipe00", 1), ROOF = t("cyberwall2", 2);
const FLOOD = "~h9p_flood", WARM = "~h9p_warm", STRIP = "~h9p_strip";
// glass shows its broad faces only; its edges lie against frames
const flatGlass = (n) => ({ name: Math.abs(n[2]) > 0.5 ? "NULL" : "h9p_glass", scale: 1 });
const paneX = (n) => ({ name: Math.abs(n[0]) > 0.9 ? "h9p_glass" : "NULL", scale: 1 }), paneY = (n) => ({ name: Math.abs(n[1]) > 0.9 ? "h9p_glass" : "NULL", scale: 1 });
const GLASS = { rendermode: "2", renderamt: "60", rendercolor: "0 0 0" };

export function starport() {
  const brushes = [], entities = [], glass = [], details = [];
  const add = (...list) => brushes.push(...list.flat());
  // what stands free in the room: func_detail-like, it never splits what the room sees
  const prop = (...list) => details.push(...list.flat());
  const H = HALL, A = ANNEX, G = GALLERY;

  // ---- walls in bands, from the floor up ----------------------------------------------------------------------------------
  const bands = [[H.floor, -1400, FOOT], [-1400, -888, WALL], [-888, -824, BAND], [-824, -376, WALL_UP], [-376, -312, BAND], [-312, H.top, CROWN]];
  const banded = (x0, y0, x1, y1, from = H.floor, to = H.top) => {
    for (const [a, b, wears] of bands) if (Math.min(b, to) > Math.max(a, from)) add(box([x0, y0, Math.max(a, from)], [x1, y1, Math.min(b, to)], wears));
  };
  const cornered = (centre, radius, outer, angles) => {
    for (const [a, b, wears] of bands) add(arch("z", { centre, radius, outer, angles, pieces: 8, snap: 1 }, a, b, wears));
  };
  banded(H.x0 - 12, A.y0 - 12, H.x0, H.y1 + 12); // west
  banded(H.x0, H.y1, H.x1, H.y1 + 12); // north
  banded(H.x0, A.y0 - 12, A.x1, A.y0); // the annex's south wall
  // the annex's east wall, the doorway left open
  banded(A.x1, A.y0 - 12, A.x1 + 16, DOOR.y0);
  banded(A.x1, DOOR.y1, A.x1 + 16, H.y0);
  banded(A.x1, DOOR.y0, A.x1 + 16, DOOR.y1, H.floor, DECK);
  banded(A.x1, DOOR.y0, A.x1 + 16, DOOR.y1, DOOR.top);
  // the sleeve from that wall to the city's own door frame, 2 units
  const sx0 = A.x1 + 16, sx1 = DOOR.x0;
  add(box([sx0, DOOR.y0 - 16, DECK - 16], [sx1, DOOR.y1 + 16, DECK], DARK), box([sx0, DOOR.y0 - 16, DOOR.top], [sx1, DOOR.y1 + 16, DOOR.top + 13], DARK));
  add(box([sx0, DOOR.y0 - 16, DECK], [sx1, DOOR.y0, DOOR.top], DARK), box([sx0, DOOR.y1, DECK], [sx1, DOOR.y1 + 16, DOOR.top], DARK));
  banded(A.x1 + 16, H.y0 - 16, H.x1 + 16, H.y0); // the hall's south wall
  // the hall's round corners (the largest ship's corner clears them by 4 units), and the annex's larger one
  cornered([H.x0 + 112, H.y1 - 112], 112, { min: [H.x0, H.y1 - 112], max: [H.x0 + 112, H.y1] }, [90, 180]);
  cornered([H.x1 - 112, H.y1 - 112], 112, { min: [H.x1 - 112, H.y1 - 112], max: [H.x1, H.y1] }, [0, 90]);
  cornered([H.x0 + 240, A.y0 + 240], 240, { min: [H.x0, A.y0], max: [H.x0 + 240, A.y0 + 240] }, [180, 270]);
  add(bands.map(([a, b]) => cylinder("z", [A.x1 + 8, H.y0 - 8], 44, a, b, b === -824 || b === -312 ? BAND : RIB, { sides: 16, snap: 1 }))); // the corner the walk turns round

  // ---- the east wall: windows of the gallery, the doorway of the walk, the way out of the lift ---------------------------------
  const ribsY = [1556, 1820, 2108, 2396, 2684, 2972, 3260, 3548];
  const windows = ribsY.slice(0, 7).map((y, i) => [y + 44, ribsY[i + 1] - 44]);
  const WZ = [-775, -668];
  {
    const E0 = H.x1, E1 = G.x0;
    const out = [LIFT2.at[1] - 50, LIFT2.at[1] + 50]; // the lift's way out to the pads
    banded(E0, H.y0, E1, out[0], H.floor, DECK - 16);
    banded(E0, out[1], E1, H.y1 + 12, H.floor, DECK - 16);
    banded(E0, out[0], E1, out[1], -1344, DECK - 16);
    const walk = 1528;
    banded(E0, walk, E1, H.y1 + 12, DECK - 16, WZ[0]);
    banded(E0, H.y0, E1, H.y1 + 12, G.spring, H.top);
    add(box([E0, H.y0, DECK - 16], [E1, walk, DECK], DARK));
    let y = walk;
    for (const [a, b] of windows) {
      add(box([E0, y, WZ[0]], [E1, a, G.spring], STEEL));
      add(box([E0, a, WZ[1]], [E1, b, G.spring], STEEL));
      // round corners of the window
      for (const [cy, cz, oy, oz, from] of [[a + 28, WZ[0] + 28, a, WZ[0], 180], [b - 28, WZ[0] + 28, b - 28, WZ[0], 270], [b - 28, WZ[1] - 28, b - 28, WZ[1] - 28, 0], [a + 28, WZ[1] - 28, a, WZ[1] - 28, 90]])
        prop(arch("x", { centre: [cy, cz], radius: 28, outer: { min: [oy, oz], max: [oy + 28, oz + 28] }, angles: [from, from + 90], pieces: 4, snap: 1 }, E0, E1, STEEL));
      glass.push(box([E0 + 6, a, WZ[0]], [E0 + 10, b, WZ[1]], paneX));
      y = b;
    }
    add(box([E0, y, WZ[0]], [E1, H.y1 + 12, G.spring], STEEL));
  }

  // ---- the roof: open sky over the bays, a quarter vault over the terrace --------------------------------------------------------
  add(box([H.x0 - 12, H.y0, H.top], [H.x1 + 16, H.y1 + 12, H.top + 16], "sky"));
  const rise = H.y0 - A.y0; // 492
  const vault = { centre: [H.y0, H.top - rise], radius: rise, outer: { min: [A.y0 - 12, H.top - rise], max: [H.y0, H.top + 16] }, angles: [90, 180], pieces: 12, snap: 1 };
  add(arch("x", vault, H.x0 - 12, A.x1 + 16, ROOF));
  for (let x = -3704; x < -2700; x += 196) prop(arch("x", { ...vault, radius: rise - 22, outer: rise }, x, x + 28, RIB));
  // the cornice on which the vault and its ribs stand: a ledge with a lit line under it, along the wall, round the corner and on to the first great arch
  {
    const top = H.top - rise, ledge = [top - 13, top, 26], lit = [top - 20, top - 13, 18], c = [H.x0 + 240, A.y0 + 240];
    for (const [z0, z1, deep] of [ledge, lit]) {
      const glow = z1 < top, face = glow ? STRIP : RIB, all = { top: DARK, bottom: glow ? DARK : RIB, north: face, east: face, south: DARK, west: DARK };
      prop(box([c[0], A.y0, z0], [A.x1, A.y0 + deep, z1], all), box([H.x0, c[1], z0], [H.x0 + deep, SPANS[0].y1, z1], { ...all, north: DARK }));
      prop(arch("z", { centre: c, radius: 240 - deep, outer: 240, angles: [180, 270], pieces: 8, snap: 1 }, z0, z1, { top: DARK, bottom: glow ? DARK : RIB, sides: face }));
    }
  }
  // the frame of the roof's openings, its underside lit: along the side walls between the great arches' beams, and along the walk's wall
  const rim = (a, b) => prop(box(a, b, { top: DARK, bottom: STRIP, sides: HAZARD }));
  const bays = [[SPANS[0].y1, SPANS[1].y0], [SPANS[1].y1, SPANS[2].y0]], sill = GATE.low + 11;
  for (const [a, b] of bays) {
    // the rails the gate runs on, all round the opening; the west side has the slot it slides into
    rim([H.x0, a, GATE.low], [GATE.x0, b, sill]);
    rim([GATE.x1, a, GATE.low], [H.x1, b, -152]);
    rim([GATE.x0, a, GATE.low], [GATE.x1, a + 14, sill]);
    rim([GATE.x0, b - 14, GATE.low], [GATE.x1, b, sill]);
    prop(box([H.x0, a, sill], [H.x0 + 1, b, -152], DARK), box([H.x0, a, -152], [H.x0 + 40, b, H.top], { top: DARK, bottom: DARK, sides: HAZARD }));
  }
  rim([A.x1 + 52, H.y0, -184], [H.x1, H.y0 + 26, -152]);

  // ---- the great arches across the hall: before, between and behind the pads, where no ship rises -----------------------------------
  {
    const cx = (H.x0 + H.x1) / 2, half = (H.x1 - H.x0) / 2, high = 392, T = 44, crown = -236; // its inside: 392 high over the whole width
    const R = (half * half + high * high) / (2 * high), zc = crown - R, reach = (Math.asin(half / R) * 180) / Math.PI;
    for (const [k, { y0, y1 }] of SPANS.entries()) {
      // a corbel under each foot
      for (const [w, d] of [[H.x0, 1], [H.x1, -1]]) if (!(k === 0 && d > 0) && k < 2) {
        const side = (line) => line.map(([a, z]) => [w + d * a, crown - high + z]), n = (y1 - y0) / 2 - 16;
        prop(prism("y", side([[0, -84], [10, -82], [26, -62], [40, -30], [44, -20], [44, 4], [0, 4]]), y0 + n, y1 - n, RIB));
        for (const [a, b, line] of [[y0 + n / 2, y0 + n, [[0, -66], [10, -63], [28, -46], [42, -20], [42, 4], [0, 4]]], [y0, y0 + n / 2, [[0, -42], [12, -39], [30, -26], [40, -10], [40, 4], [0, 4]]]].flatMap(([p, q, l]) => [[p, q, l], [y0 + y1 - q, y0 + y1 - p, l]]))
          prop(prism("y", side(line), a, b, DARK));
      }
      const at = { centre: [cx, zc], angles: [90 - reach, 90 + reach], pieces: 22, snap: 1 };
      prop(arch("y", { ...at, radius: R, outer: R + T }, y0, y1, RIB));
      if (k === 2) continue;
      prop(arch("y", { ...at, radius: R - 10, outer: R }, y0 + 18, y1 - 18, DARK)); // a keel under it
      prop(box([H.x0, y0, GATE.low], [H.x1, y1, -152], { top: DARK, bottom: DARK, sides: HAZARD })); // the beam it carries
      for (let x = H.x0 + 110; x < H.x1 - 40; x += 206) {
        const z = zc + Math.sqrt((R + T) * (R + T) - (x - cx) * (x - cx)) - 6;
        if (GATE.low - z > 14) prop(cylinder("z", [x, (y0 + y1) / 2], 9, z, GATE.low, STEEL, { sides: 8, snap: 1 }));
      }
      // hanging lamps along it, each with its own pool of light
      for (let i = -3; i <= 3; i++) {
        const x = cx + i * 330, z = zc + Math.sqrt(R * R - (x - cx) * (x - cx)) - 10, y = (y0 + y1) / 2;
        prop(cylinder("z", [x, y], 3, z - 60, z + 6, DARK, { sides: 6 }), cone("z", [x, y], 26, z - 84, z - 60, { top: DARK, bottom: FLOOD, sides: STEEL }, { sides: 12, snap: 1, top: 9 }));
        entities.push(spotLight([x, y, z - 92], { color: i % 2 ? [255, 222, 176] : [226, 236, 255], brightness: 520, at: [x, y, H.floor], cone: 42, inner: 20, _falloff: 1, _fade: 1 }));
      }
    }
  }

  // ---- the ribs, with the flood lamps ----------------------------------------------------------------------------------------------
  // a rib is half round: 48 wide at the wall, 26 deep (a ship's hull passes 14 units off)
  const D = 26;
  const ribAt = (side, at, from, to) => {
    const line = { west: (d, w) => [H.x0 + d, at + w], east: (d, w) => [H.x1 - d, at + w], north: (d, w) => [at + w, H.y1 - d], south: (d, w) => [at + w, H.y0 + d] }[side];
    prop(prism("z", [line(0, -24), line(14, -22), line(23, -13), line(D, 0), line(23, 13), line(14, 22), line(0, 24)], from + 20, to, RIB));
    prop(prism("z", [line(0, -30), line(D + 2, -18), line(D + 2, 18), line(0, 30)], from, from + 20, DARK)); // its shoe
  };
  const lampAt = (side, at, z, aim) => {
    const d0 = D - 2, d1 = D + 6;
    const span = { west: [[H.x0 + d0, at - 22], [H.x0 + d1, at + 22]], east: [[H.x1 - d1, at - 22], [H.x1 - d0, at + 22]], north: [[at - 22, H.y1 - d1], [at + 22, H.y1 - d0]], south: [[at - 22, H.y0 + d0], [at + 22, H.y0 + d1]] }[side];
    const face = { west: "east", east: "west", north: "south", south: "north" }[side];
    const min = [...span[0], z - 32], max = [...span[1], z + 32];
    prop(box(min, max, { ...Object.fromEntries(["top", "bottom", "north", "south", "east", "west"].map((f) => [f, DARK])), [face]: fitted(FLOOD, [64, 64], min, max, { whole: true })[face] }));
    const o = { west: [H.x0 + 44, at], east: [H.x1 - 44, at], north: [at, H.y1 - 40], south: [at, H.y0 + 44] }[side];
    entities.push(spotLight([...o, z], { color: [232, 240, 255], brightness: 420, at: aim, cone: 50, inner: 22, _falloff: 1, _fade: 1 }));
  };
  for (const y of ribsY) {
    ribAt("west", y, H.floor, GATE.low);
    ribAt("east", y, Math.abs(y - LIFT2.at[1]) < 70 ? -1300 : H.floor, GATE.low);
  }
  const ribsX = [-3748, -3452, -3156, -2860, -2564, -2268, -1972, -1676];
  // those of the north wall carry the blind arch there
  const underArch = (x) => { const half = (H.x1 - H.x0) / 2, high = 392, R = (half * half + high * high) / (2 * high); return -236 - R + Math.sqrt(R * R - (Math.abs(x - (H.x0 + H.x1) / 2) + 24) ** 2); };
  for (const x of ribsX) ribAt("north", x, H.floor, Math.ceil(underArch(x)) + 16);
  for (const x of ribsX.filter((v) => v > A.x1 + 80)) ribAt("south", x, DECK + 150, -184), ribAt("south", x, H.floor, DECK - 16);
  const mid = PADS.map((p) => (p.y0 + p.y1) / 2);
  for (const y of [1820, 2396, 2972, 3548]) {
    const to = y < 2650 ? mid[0] : mid[1];
    lampAt("west", y, -420, [-3000, to, H.floor]);
    lampAt("east", y, -420, [-2424, to, H.floor]);
  }
  for (const x of [-3452, -2860, -2268, -1676]) lampAt("north", x, -566, [x, mid[1], H.floor]);
  for (const x of [-2268, -1676]) lampAt("south", x, -420, [x, mid[0], H.floor]);
  // light thrown up from the side walls' lamps onto the shut gates
  for (const y of [1820, 2396, 2972, 3548]) for (const [x, to] of [[H.x0 + 70, -3200], [H.x1 - 70, -2224]]) entities.push(spotLight([x, y, -470], { color: [214, 226, 255], brightness: 260, at: [to, y, GATE.high], cone: 70, inner: 30, _falloff: 1, _fade: 1 }));

  // ---- the ground floor --------------------------------------------------------------------------------------------------------------
  const F0 = H.floor - 20, F1 = H.floor;
  const floor = (x0, y0, x1, y1, wears) => add(box([x0, y0, F0], [x1, y1, F1], { top: wears, bottom: "NULL", sides: "NULL" }));
  floor(H.x0 - 12, A.y0 - 12, A.x1 + 16, H.y0, FLOOR);
  floor(H.x0 - 12, H.y0, H.x1 + 16, PADS[0].y0, FLOOR);
  floor(H.x0 - 12, PADS[0].y1, H.x1 + 16, PADS[1].y0, FLOOR);
  floor(H.x0 - 12, PADS[1].y1, H.x1 + 16, H.y1 + 12, FLOOR);
  for (const p of PADS) {
    const flat = { top: PAD, bottom: "NULL", sides: "NULL" };
    floor(H.x0 - 12, p.y0, p.x0, p.y1, FLOOR);
    floor(p.x1, p.y0, H.x1 + 16, p.y1, FLOOR);
    floor(p.x0, p.y0, p.x1, p.y0 + 24, HAZARD);
    floor(p.x0, p.y1 - 24, p.x1, p.y1, HAZARD);
    floor(p.x0, p.y0 + 24, p.x0 + 24, p.y1 - 24, HAZARD);
    floor(p.x1 - 24, p.y0 + 24, p.x1, p.y1 - 24, HAZARD);
    const cx = (p.x0 + p.x1) / 2, cy = (p.y0 + p.y1) / 2, R = 360, W = 32, half = (p.y1 - p.y0) / 2 - 24;
    const at = { centre: [cx, cy], angles: [0, 360], pieces: 24, snap: 1 };
    add(arch("z", { ...at, radius: R + W, outer: { min: [cx - half, cy - half], max: [cx + half, cy + half] } }, F0, F1, flat));
    add(arch("z", { ...at, radius: R, outer: R + W }, F0, F1, { top: LINE, bottom: "NULL", sides: "NULL" }));
    // the number in the middle, the disc round it
    const n = 128;
    add(box([cx - n, cy - n, F0], [cx + n, cy + n, F1], fitted("h9p_num" + p.bay, [256, 256], [cx - n, cy - n, F0], [cx + n, cy + n, F1], { whole: true, faces: ["top"], rest: "NULL" })));
    for (let k = 0; k < 24; k++) {
      const ray = (i, r) => [Math.round(cx + r * Math.cos((i * Math.PI) / 12)), Math.round(cy + r * Math.sin((i * Math.PI) / 12))];
      const edge = (i) => { const c = Math.cos((i * Math.PI) / 12), s = Math.sin((i * Math.PI) / 12), m = n / Math.max(Math.abs(c), Math.abs(s)); return [Math.round(cx + c * m), Math.round(cy + s * m)]; };
      add(prism("z", [edge(k), ray(k, R), ray(k + 1, R), edge(k + 1)], F0, F1, flat));
    }
    // the long sides of the pad, with the line a pilot steers along
    for (const [a, b] of [[p.x0 + 24, cx - half], [cx + half, p.x1 - 24]]) {
      floor(a, p.y0 + 24, b, cy - 12, PAD);
      floor(a, cy - 12, b, cy + 12, LINE);
      floor(a, cy + 12, b, p.y1 - 24, PAD);
    }
    entities.push(pointEntity("info_h9_dock", [cx, cy, H.floor], { targetname: "bay_" + p.bay, bay: p.bay, maxclass: "L", size: `${p.x1 - p.x0} ${p.y1 - p.y0} 706`, gate: "bay_gate_" + p.bay }));
  }
  // the small lamps along the pads' edges, in the ways between them
  const padLamp = (x, y, colour) => {
    if (y > 3700 && ribsX.some((v) => Math.abs(v - x) < 40)) return;
    prop(cylinder("z", [x, y], 9, H.floor, H.floor + 3, { top: STRIP, bottom: "NULL", sides: DARK }, { sides: 8, snap: 1 }));
    entities.push(light([x, y, H.floor + 14], { color: colour, brightness: 34 }));
  };
  for (let x = -3880; x <= -1540; x += 260) for (const y of [2600, 2663]) padLamp(x, y, y < 2630 ? [255, 170, 70] : [90, 190, 255]);
  for (let x = -2600; x <= -1540; x += 260) padLamp(x, 1516, [255, 170, 70]);
  for (let x = -3740; x <= -1600; x += 260) padLamp(x, 3768, [90, 190, 255]);

  // ---- the terrace at the door, round the stair ----------------------------------------------------------------------------------------
  const [sx, sy] = STAIR.at, deck = { top: DECKF, bottom: GRATE, sides: HAZARD }, T0 = DECK - 16, front = 1528;
  add(arch("z", { centre: STAIR.at, radius: STAIR.outer, outer: { min: [sx, A.y0], max: [A.x1, front] }, angles: [-62, 62], pieces: 14, snap: 1 }, T0, DECK, deck));
  // the walk along the south wall to the gallery, on curved brackets
  add(box([A.x1, H.y0, T0], [H.x1, front, DECK], deck));
  for (const x of ribsX.filter((v) => v > A.x1 + 80)) prop(arch("x", { centre: [front - 8, T0 - 112], radius: 112, outer: { min: [H.y0, T0 - 112], max: [front - 8, T0] }, angles: [90, 180], pieces: 6, snap: 1 }, x - 12, x + 12, RIB));
  // columns under the terrace, with spreading heads
  for (const [x, y] of [[-2800, 1010], [-2800, 1440], [-3080, 1010], [-3080, 1440]]) {
    prop(cylinder("z", [x, y], 26, H.floor + 24, T0 - 60, RIB, { sides: 12, snap: 1 }));
    prop(cylinder("z", [x, y], 38, H.floor, H.floor + 24, DARK, { sides: 12, snap: 1 }));
    prop(cone("z", [x, y], 70, T0, T0 - 60, STEEL, { sides: 12, snap: 1, top: 26 }));
  }

  // ---- the round stair with the lift in its middle -----------------------------------------------------------------------------------------
  const polar = (c, r, deg) => [Math.round(c[0] + r * Math.cos((deg * Math.PI) / 180)), Math.round(c[1] + r * Math.sin((deg * Math.PI) / 180))];
  const sector = (c, r0, r1, a, b) => [polar(c, r0, a), polar(c, r1, a), polar(c, r1, b), polar(c, r0, b)];
  // the landing before the lift
  for (const [a, b] of [[-22, -11], [-11, 0], [0, 11], [11, 22]]) add(prism("z", sector(STAIR.at, STAIR.inner, STAIR.outer, a, b), T0, DECK, deck));
  const drop = DECK - H.floor;
  const stepTop = (i) => Math.round(DECK - (i * drop) / (STAIR.steps + 1));
  // a piece of the hand rail, 6 by 6, that falls with the stair from one angle to the next
  const slope = (r, a, b, za, zb) => {
    const rad = Math.PI / 180, m = ((a + b) / 2) * rad, out = [Math.cos(m) * 3, Math.sin(m) * 3], end = (g, z) => [-1, 1].flatMap((w) => [0, 6].map((h) => [sx + r * Math.cos(g * rad) + w * out[0], sy + r * Math.sin(g * rad) + w * out[1], z + h]));
    return S.solid([...end(a, za), ...end(b, zb)], STEEL);
  };
  const bars = []; // the sloped bars are for the eye, level CLIP pieces hold the player: slopes in the player's hulls leave cracks
  for (let i = 1; i <= STAIR.steps; i++) {
    const a = STAIR.half + STAIR.step * (i - 1), z = stepTop(i);
    prop(prism("z", sector(STAIR.at, STAIR.inner, STAIR.outer, a, a + STAIR.step), Math.max(H.floor, z - 22), z, { top: t("flr_diamond", 0.5), bottom: DARK, sides: STEEL }));
    // the hand rail, outside and inside, and its posts
    for (const r of [STAIR.outer - 3, STAIR.inner + 3]) {
      prop(prism("z", sector(STAIR.at, r - 3, r + 3, a, a + STAIR.step), z + 36, z + 42, "CLIP"));
      // neighbours share their ends: never two of them in one entity
      (bars[Math.floor((i - 1) / 12) * 2 + (i % 2)] ??= []).push(slope(r, a, a + STAIR.step, z + drop / (STAIR.steps + 1) / 2 + 36, z - drop / (STAIR.steps + 1) / 2 + 36));
      if (i % 4 === 1) prop(cylinder("z", polar(STAIR.at, r, a + 3), 3, z, z + 37, STEEL, { sides: 6 }));
    }
    if (i % 8 === 4) entities.push(light([...polar(STAIR.at, 200, a), z + 90], { color: [255, 214, 160], brightness: 60 }));
  }
  for (const g of bars) entities.push(brushEntity("func_illusionary", g, { zhlt_noclip: "1" }));
  // rail(from, to): a straight railing, glass under its bar
  const rail = (from, to) => {
    const along = from[0] === to[0] ? 1 : 0, len = to[along] - from[along], n = Math.max(1, Math.round(len / 148));
    const side = (p, w) => (along ? [p[0] - w, p[1]] : [p[0], p[1] - w]);
    const b0 = side(from, 3), b1 = side(to, -3);
    prop(box([...b0, DECK + 38], [...b1, DECK + 44], STEEL));
    glass.push(box([...side(from, 1), DECK + 4], [...side(to, -1), DECK + 38], along ? paneX : paneY));
    for (let i = 0; i <= n; i++) {
      const q = [...from]; q[along] = Math.round(from[along] + (len * i) / n);
      prop(cylinder("z", q, 4, DECK, DECK + 38, STEEL, { sides: 6, snap: 1 }));
    }
  };
  rail([-3400, front - 6], [A.x1 - 4, front - 6]);
  rail([A.x1 + 4, front - 6], [H.x1 - 4, front - 6]);
  prop(box([A.x1 - 4, front - 9, DECK + 38], [A.x1 + 4, front - 3, DECK + 44], STEEL));
  for (const [a, b] of [[-62, -24], [24, 62]]) {
    prop(arch("z", { centre: STAIR.at, radius: STAIR.outer + 2, outer: STAIR.outer + 8, angles: [a, b], pieces: 6, snap: 0 }, DECK + 38, DECK + 44, STEEL));
    for (const g of arch("z", { centre: STAIR.at, radius: STAIR.outer + 4, outer: STAIR.outer + 6, angles: [a, b], pieces: 6, snap: 0 }, DECK + 4, DECK + 38, flatGlass)) glass.push(g);
    for (let k = 0; k <= 3; k++) prop(cylinder("z", polar(STAIR.at, STAIR.outer + 5, a + ((b - a) * k) / 3), 4, DECK, DECK + 38, STEEL, { sides: 6 }));
  }

  // ---- a lift: a round car in a glass tube (or a shaft); a button at each end; the upper way in is shut while the car is away ---------------------
  const liftOf = (name, c, r, { up, down, tubeFrom, tubeTo, upAngle, downAngle, walled }) => {
    const car = cylinder("z", c, r - 4, down + 1, down + 8, { top: t("flr_diamond", 0.5), bottom: DARK, sides: HAZARD }, { sides: 16, snap: 1 });
    entities.push(brushEntity("func_door", [car], { targetname: name, target: name + "_gate_off", netname: name + "_gate_on", angles: "-90 0 0", speed: "140", wait: "-1", lip: String(7 - (up - down - 8)), spawnflags: "32", movesnd: "7", stopsnd: "3", rendercolor: "0 0 0" }));
    const gate = arch("z", { centre: c, radius: r - 2, outer: r + 2, angles: [upAngle - 28, upAngle + 28], pieces: 4, snap: 0 }, up + 2, up + 74, flatGlass);
    entities.push(brushEntity("func_wall_toggle", gate, { targetname: name + "_gate", ...GLASS, renderamt: "110" }));
    const relay = [c[0], c[1], up + 60];
    entities.push(pointEntity("trigger_relay", relay, { targetname: name + "_gate_on", target: name + "_gate", triggerstate: "1" }));
    entities.push(pointEntity("trigger_relay", relay, { targetname: name + "_gate_off", target: name + "_gate", triggerstate: "0" }));
    entities.push(pointEntity("multi_manager", relay, { targetname: name + "_mm", [name + "_gate_on"]: "0", [name]: "0.4" }));
    const button = (min, max) => entities.push(brushEntity("func_button", [box(min, max, STRIP)], { target: name + "_mm", spawnflags: "1", sounds: "3", wait: "1", speed: "5", rendercolor: "0 0 0" }));
    if (walled) {
      const x = HALL.x1, y = c[1] - 72;
      button([c[0] - 10, c[1] - r - 2, down + 40], [c[0] + 10, c[1] - r + 4, down + 54]);
      prop(box([x - 18, y - 9, down], [x, y + 9, down + 34], DARK));
      button([x - 16, y - 7, down + 34], [x - 2, y + 7, down + 44]);
    }
    for (const [z, a] of [[up, upAngle + 38], ...(walled ? [] : [[down, downAngle + 38]])]) {
      // a post in the tube's wall that carries the button, reached from inside and outside
      const p = polar(c, r + 7, a);
      prop(box([p[0] - 7, p[1] - 7, z], [p[0] + 7, p[1] + 7, z + 34], DARK));
      entities.push(brushEntity("func_button", [box([p[0] - 6, p[1] - 6, z + 34], [p[0] + 6, p[1] + 6, z + 44], { top: STRIP, bottom: DARK, sides: STRIP })], { target: name + "_mm", spawnflags: "1", sounds: "3", wait: "1", speed: "5", rendercolor: "0 0 0" }));
    }
    for (let a = 0; a < 360 && tubeTo > tubeFrom; a += 30) {
      if (walled && Math.abs(a + 15 - 180) < 40) continue; // that side is the wall
      const off = (x) => Math.abs(((a + 15 - x + 540) % 360) - 180);
      const cut = [[off(upAngle) < 29, up, up + 112], [off(downAngle) < 29, down, down + 112]].filter(([q]) => q).map(([, lo, hi]) => [lo, hi]).sort((p, q) => p[0] - q[0]);
      let z = tubeFrom;
      for (const [lo, hi] of [...cut, [tubeTo, tubeTo]]) {
        if (lo > z) glass.push(prism("z", [[r + 2, a], [r + 6, a], [r + 6, a + 30], [r + 2, a + 30]].map(([q, g]) => { const w = (g * Math.PI) / 180; return [c[0] + q * Math.cos(w), c[1] + q * Math.sin(w)]; }), z, lo, flatGlass));
        z = hi;
      }
      if (a % 60 === 30 || a === 0 || a === 180) prop(cylinder("z", polar(c, r + 4, a), 5, tubeFrom, tubeTo, STEEL, { sides: 6 }));
    }
  };
  liftOf("port_lift1", STAIR.at, STAIR.tube, { up: DECK, down: H.floor, tubeFrom: H.floor, tubeTo: DECK + 128, upAngle: 0, downAngle: 90 });
  prop(cylinder("z", STAIR.at, STAIR.tube + 14, DECK + 128, DECK + 134, { top: DARK, bottom: FLOOD, sides: STRIP }, { sides: 24, snap: 1 }), cylinder("z", STAIR.at, STAIR.tube + 18, DECK + 134, DECK + 150, { top: DARK, bottom: DARK, sides: STEEL }, { sides: 24, snap: 1 }));
  prop(cone("z", STAIR.at, STAIR.tube + 8, DECK + 150, DECK + 200, STEEL, { sides: 24, snap: 1, top: 30 }));
  entities.push(light([sx, sy, DECK + 90], { color: [220, 240, 255], brightness: 120 }));

  // ---- the gallery: a vaulted passage level with the door, windows to the ships -----------------------------------------------------------------
  const gy0 = H.y0, gy1 = H.y1, gcx = (G.x0 + G.x1) / 2, gr = (G.x1 - G.x0) / 2, lift = LIFT2.at;
  {
    const hole = { min: [G.x0, lift[1] - 108], max: [G.x0 + 216, lift[1] + 108] };
    const gfloor = (x0, y0, x1, y1) => add(box([x0, y0, T0], [x1, y1, DECK], { top: DECKF, bottom: DARK, sides: DARK }));
    gfloor(G.x0, gy0 - 16, G.x1 + 16, hole.min[1]);
    gfloor(G.x0, hole.max[1], G.x1 + 16, gy1 + 12);
    gfloor(hole.max[0], hole.min[1], G.x1 + 16, hole.max[1]);
    const round = { centre: lift, radius: LIFT2.r, outer: { min: hole.min, max: hole.max }, pieces: 12, snap: 1 };
    add(arch("z", { ...round, angles: [0, 360], pieces: 16 }, T0, DECK, { top: DECKF, bottom: DARK, sides: DARK }));
    // the shaft under it, open to the west at the pads
    add(arch("z", { ...round, angles: [-150, 150], pieces: 14 }, H.floor, T0, WALL));
    add(arch("z", { ...round, angles: [150, 210], pieces: 2 }, -1344, T0, WALL));
    add(box([G.x0, hole.min[1], H.floor - 20], [hole.max[0], hole.max[1], H.floor], { top: FLOOR, bottom: "NULL", sides: "NULL" }));
    add(box([G.x1, gy0 - 16, DECK], [G.x1 + 16, gy1 + 12, DECK + 40], FOOT));
    add(box([G.x1, gy0 - 16, DECK + 40], [G.x1 + 16, gy1 + 12, G.spring], BAND));
    add(arch("y", { centre: [gcx, G.spring], radius: gr, outer: { min: [G.x0, G.spring], max: [G.x1, G.spring + gr + 12] }, angles: [0, 180], pieces: 12, snap: 1 }, gy0 - 16, gy1 + 12, t("cyberwall2", 1)));
    const end = (y0, y1) => add(box([G.x0, y0, DECK], [G.x1, y1, G.spring + gr], WALL_UP));
    end(gy0 - 16, gy0);
    end(gy1, gy1 + 12);
    // round ends in plan
    for (const [cx, a, ox] of [[G.x1 - 120, 0, G.x1 - 120], [G.x0 + 120, 90, G.x0]]) add(arch("z", { centre: [cx, gy1 - 120], radius: 120, outer: { min: [ox, gy1 - 120], max: [ox + 120, gy1] }, angles: [a, a + 90], pieces: 6, snap: 1 }, DECK, G.spring + gr, WALL_UP));
    add(arch("z", { centre: [G.x1 - 120, gy0 + 120], radius: 120, outer: { min: [G.x1 - 120, gy0], max: [G.x1, gy0 + 120] }, angles: [270, 360], pieces: 6, snap: 1 }, DECK, G.spring + gr, WALL_UP));
    // hoops between the windows, a warm lamp in the crown of every bay, seats along the wall
    for (const y of ribsY) prop(arch("y", { centre: [gcx, G.spring], radius: gr - 12, outer: gr, angles: [0, 180], pieces: 12, snap: 1 }, y - 12, y + 12, RIB), box([G.x1 - 12, y - 12, DECK], [G.x1, y + 12, G.spring], RIB));
    for (const [a, b] of windows) {
      const y = (a + b) / 2, z = G.spring + gr - 20;
      prop(box([gcx - 40, y - 20, z], [gcx + 40, y + 20, z + 12], { top: DARK, bottom: WARM, sides: DARK }));
      entities.push(light([gcx, y, z - 34], { color: [255, 214, 160], brightness: 150 }));
      if (Math.abs(y - lift[1]) > 150) {
        prop(box([G.x1 - 46, y - 64, DECK + 14], [G.x1 - 4, y + 64, DECK + 20], { top: t("hocouch3"), sides: STEEL, bottom: DARK }));
        for (const e of [-52, 52]) prop(box([G.x1 - 40, y + e - 5, DECK], [G.x1 - 8, y + e + 5, DECK + 14], STEEL));
        const m = [G.x1 - 3, y - 56, DECK + 58], q = [G.x1, y + 56, DECK + 114];
        prop(box(m, q, fitted(y % 576 < 288 ? "cybermon" : "screens", [256, 128], m, q, { whole: true, faces: ["west"], rest: DARK })));
      }
    }
  }
  liftOf("port_lift2", lift, LIFT2.r, { up: DECK, down: H.floor, tubeFrom: DECK, tubeTo: DECK + 128, upAngle: 0, downAngle: 180, walled: true });
  prop(cylinder("z", lift, LIFT2.r + 4, DECK + 128, DECK + 139, { top: DARK, bottom: FLOOD, sides: STRIP }, { sides: 20, snap: 1 }));
  entities.push(light([lift[0], lift[1], DECK + 80], { color: [220, 240, 255], brightness: 100 }), light([lift[0], lift[1], H.floor + 110], { color: [220, 240, 255], brightness: 90 }));

  // ---- signs -----------------------------------------------------------------------------------------------------------------------------------
  const plate = (min, max, face, name, size) => prop(box(min, max, fitted(name, size, min, max, { whole: true, faces: [face], rest: DARK })));
  for (const [p, n] of [[PADS[0], 1], [PADS[1], 2]]) {
    const y = n === 1 ? 1964 : 3116, zy = -560;
    plate([H.x0, y - 112, zy], [H.x0 + 10, y + 112, zy + 112], "east", "~h9p_bay" + n, [256, 128]);
    plate([H.x1 - 10, y - 112, zy], [H.x1, y + 112, zy + 112], "west", "~h9p_bay" + n, [256, 128]);
  }
  plate([A.x1 - 8, DOOR.y0 - 1, DOOR.top + 18], [A.x1, DOOR.y1 + 1, DOOR.top + 68], "west", "~h9p_city", [256, 64]);
  plate([-2608, H.y0 + D, -600], [-2224, H.y0 + D + 8, -504], "north", "~h9p_port", [256, 64]); // on the front of two ribs

  // ---- the door's frame and the spacedock's desk ------------------------------------------------------------------------------------------------------
  for (const y of [DOOR.y0 - 20, DOOR.y1]) prop(box([A.x1 - 12, y, DECK], [A.x1, y + 20, DOOR.top + 14], HAZARD));
  prop(box([A.x1 - 12, DOOR.y0, DOOR.top], [A.x1, DOOR.y1, DOOR.top + 14], HAZARD));
  const desk = [-2970, 984];
  prop(arch("z", { centre: desk, radius: 64, outer: 92, angles: [20, 160], pieces: 8, snap: 1 }, DECK, DECK + 38, t("cyberwall5", 0.5)));
  prop(arch("z", { centre: desk, radius: 58, outer: 98, angles: [16, 164], pieces: 8, snap: 1 }, DECK + 38, DECK + 42, STEEL));
  {
    for (const [x, name] of [[desk[0] - 80, "cybermon"], [desk[0] + 80, "screens"]]) plate([x - 56, A.y0, DECK + 54], [x + 56, A.y0 + 5, DECK + 110], "north", name, [256, 128]);
    plate([desk[0] - 64, A.y0, DECK + 115], [desk[0] + 64, A.y0 + 7, DECK + 147], "north", "~h9p_desk", [128, 32]);
  }
  entities.push(light([desk[0], desk[1] + 30, DECK + 110], { color: [255, 206, 140], brightness: 120 }), light([desk[0] - 50, desk[1] + 170, DECK + 130], { color: [255, 226, 190], brightness: 110 }));
  // standing lamps on the terrace and along the walk
  const post = (x, y) => {
    prop(cylinder("z", [x, y], 5, DECK, DECK + 116, STEEL, { sides: 8 }), cylinder("z", [x, y], 12, DECK, DECK + 6, DARK, { sides: 10 }), cylinder("z", [x, y], 10, DECK + 116, DECK + 136, { top: DARK, bottom: DARK, sides: WARM }, { sides: 8, snap: 1 }));
    entities.push(light([x, y, DECK + 150], { color: [255, 206, 146], brightness: 110 }));
  };
  for (const [x, y] of [[-2740, 1060], [-2740, 1344], [-3200, 940], [-3180, 1500], [-2900, 1500]]) post(x, y);
  for (const x of ribsX.filter((v) => v > A.x1 + 80)) {
    const z = DECK + 112;
    prop(box([x - 20, H.y0, z], [x + 20, H.y0 + 12, z + 18], { top: DARK, bottom: WARM, north: WARM, south: DARK, east: DARK, west: DARK }));
    entities.push(light([x, H.y0 + 40, z - 6], { color: [255, 206, 146], brightness: 90 }));
  }

  // ---- what a port has lying about, clear of the pads --------------------------------------------------------------------------------------------------------
  // fuel tanks under the terrace, between the columns: two lie in cradles, with round ends; two stand, with their pipes up to the deck
  const TANK = t("hokitchenmetal");
  for (const y of [1110, 1218]) {
    const z = H.floor + 62, c = [y, z];
    prop(cylinder("x", c, 46, -2838, -2716, TANK, { sides: 16, snap: 1 }), cone("x", c, 46, -2838, -2850, STEEL, { sides: 16, snap: 1, top: 30 }), cone("x", c, 46, -2716, -2704, STEEL, { sides: 16, snap: 1, top: 30 }));
    for (const x of [-2818, -2748]) prop(arch("x", { centre: c, radius: 46, outer: { min: [y - 50, H.floor], max: [y + 50, z] }, angles: [180, 360], pieces: 8, snap: 1 }, x, x + 14, DARK));
    prop(cylinder("z", [-2777, y], 11, z + 44, z + 54, STEEL, { sides: 10, snap: 1 }));
  }
  for (const [x, k] of [[-2995, 0], [-2888, 1]]) {
    prop(cylinder("z", [x, 976], 46, H.floor + 10, H.floor + 190, k ? TANK : t("metal4"), { sides: 16, snap: 1 }), cylinder("z", [x, 976], 50, H.floor, H.floor + 10, DARK, { sides: 16, snap: 1 }));
    prop(cone("z", [x, 976], 46, H.floor + 190, H.floor + 214, STEEL, { sides: 16, snap: 1, top: 18 }), cylinder("z", [x, 976], 8, H.floor + 214, T0, PIPE, { sides: 8, snap: 1 }));
  }
  const crate = (x, y, z, s) => prop(box([x, y, z], [x + s, y + s, z + s], fitted("xcrate10a", [48, 48], [x, y, z], [x + s, y + s, z + s], { whole: true })));
  crate(-2804, 1296, H.floor, 56); crate(-2740, 1276, H.floor, 48); crate(-2796, 1302, H.floor + 56, 40); crate(-3300, 956, H.floor, 56);
  // the Mineral Trader's stall on the terrace (npcs.ini: -2830 980, his guard at -2780 984 in guards.ini): ore crates stacked in the corner of the
  // annex's south and east walls, east of him and clear of him, his guard, the lamp at -2740 1060 and the doorway (y 1098 on)
  crate(A.x1 - 56, A.y0, DECK, 56); crate(A.x1 - 48, A.y0 + 58, DECK, 48); crate(A.x1 - 52, A.y0 + 6, DECK + 56, 40); crate(A.x1 - 44, A.y0 + 64, DECK + 48, 32);
  // pipes: along the walk's wall in clamps on its ribs, and along the annex's wall between two boxes
  for (const x of ribsX.filter((v) => v > A.x1 + 80)) prop(box([x - 9, H.y0 + D - 3, -1198], [x + 9, H.y0 + D + 4, -1106], DARK));
  for (const [z, r] of [[-1180, 12], [-1144, 9], [-1120, 6]]) prop(cylinder("x", [H.y0 + D + 4 + r, z], r, A.x1 + 80, H.x1, PIPE, { sides: 8, snap: 1 }));
  prop(box([A.x1 + 54, H.y0, -1202], [A.x1 + 80, H.y0 + D + 34, -1102], DARK));
  for (const [z, r] of [[-1190, 14], [-1150, 9]]) prop(cylinder("x", [A.y0 + 18, z], r, H.x0 + 264, A.x1, PIPE, { sides: 8, snap: 1 }));
  prop(box([H.x0 + 228, A.y0, -1214], [H.x0 + 264, A.y0 + 40, -1132], DARK));
  for (const x of [-3560, -3250, -2950]) entities.push(light([x, A.y0 + 120, H.floor + 180], { color: [255, 190, 120], brightness: 120 }));
  // lamps that hang from the terrace over the tanks and crates, and others on the wall under the walk
  for (const [x, y] of [[-2940, 1130], [-2940, 1350], [-3190, 1230], [-2764, 1330]]) {
    const z = H.floor + 250;
    prop(cylinder("z", [x, y], 3, z + 24, T0, DARK, { sides: 6 }), cone("z", [x, y], 26, z, z + 24, { top: DARK, bottom: WARM, sides: STEEL }, { sides: 12, snap: 1, top: 9 }));
    entities.push(light([x, y, z - 20], { color: [255, 214, 160], brightness: 170 }));
  }
  for (const x of ribsX.filter((v) => v > A.x1 + 80).map((v) => v + 148).filter((v) => v < H.x1 - 60)) {
    const z = H.floor + 150;
    prop(box([x - 24, H.y0, z], [x + 24, H.y0 + 12, z + 20], { top: DARK, bottom: WARM, north: WARM, south: DARK, east: DARK, west: DARK }));
    entities.push(light([x, H.y0 + 60, z - 4], { color: [255, 214, 160], brightness: 130 }));
  }

  // ---- the sky gates: over each bay a roof of four panels that slide under one another into the west wall for a ship (the dock's key `gate`) ---------------------------------
  for (const [k, [a, b]] of bays.entries()) {
    const y0 = a + 1, y1 = b - 1, cy = (a + b) / 2, cx = (GATE.x0 + GATE.x1) / 2, from = H.x0 - 2, to = GATE.x1 + 1, long = (to - from) / 4, lap = 14;
    for (let i = 0; i < 4; i++) {
      // the first is the westernmost and the highest; each reaches `lap` under the one before it
      const x0 = Math.round(from + long * i) - (i ? lap : 0), x1 = Math.round(from + long * (i + 1)), high = GATE.high - GATE.step * i, low = high - GATE.thick, plate = high - 4;
      const parts = [box([x0, y0, plate], [x1, y1, high], { top: DARK, bottom: t("cyberwall2", 2), sides: HAZARD })], F = 26, bar = (p, q, wears, z = low) => parts.push(box([...p, z], [...q, plate], wears));
      const L = x0 + (i ? lap : 0); // what is seen of it from below begins here
      bar([x1 - F, y0], [x1, y1], HAZARD);
      bar([L, y0], [x1 - F, y0 + F], RIB);
      bar([L, y1 - F], [x1 - F, y1], RIB);
      bar([L, y0 + F], [L + F, y1 - F], RIB);
      if (i === 1 || i === 2) {
        // the two in the middle carry a great ring, half each, with a lit line in it, spokes and a hub
        const right = i === 2, edge = right ? L + F : x1 - F, R = 400, turn = (r) => (Math.asin(Math.min(1, Math.abs(edge - cx) / r)) * 180) / Math.PI;
        const half = (r, o, z0, wears, pieces) => { const e = turn(r); parts.push(...arch("z", { centre: [cx, cy], radius: r, outer: o, angles: right ? [-90 + e, 90 - e] : [90 + e, 270 - e], pieces, snap: 1 }, z0, plate, wears)); };
        half(R, R + 36, low, RIB, 18);
        half(R - 15, R - 3, plate - 3, { top: DARK, bottom: STRIP, sides: DARK }, 18);
        half(130, 170, low, HAZARD, 12);
        for (let g = 18; g < 180; g += 36) {
          const w = ((right ? g - 90 : g + 90) * Math.PI) / 180, u = [Math.cos(w), Math.sin(w)], at = (r, q) => [cx + u[0] * r - u[1] * q, cy + u[1] * r + u[0] * q];
          parts.push(prism("z", [at(178, -8), at(R - 18, -8), at(R - 18, 8), at(178, 8)], low + 2, plate, STEEL));
        }
      } else {
        // the outer two: three round-ended fields between ribs
        for (let q = 1; q < 3; q++) bar([L + F, Math.round(y0 + ((y1 - y0) * q) / 3) - 10], [x1 - F, Math.round(y0 + ((y1 - y0) * q) / 3) + 10], STEEL, low + 2);
        for (let q = 0; q < 3; q++) {
          const lo = q ? Math.round(y0 + ((y1 - y0) * q) / 3) + 10 : y0 + F, hi = q < 2 ? Math.round(y0 + ((y1 - y0) * (q + 1)) / 3) - 10 : y1 - F, r = 90;
          for (const [ox, oy, g] of [[L + F, lo, 180], [x1 - F - r, lo, 270], [x1 - F - r, hi - r, 0], [L + F, hi - r, 90]]) parts.push(...arch("z", { centre: [g === 180 || g === 90 ? ox + r : ox, g >= 180 ? oy + r : oy], radius: r, outer: { min: [ox, oy], max: [ox + r, oy + r] }, angles: [g, g + 90], pieces: 5, snap: 1 }, low + 3, plate, STEEL));
        }
      }
      const way = x1 - (H.x0 - 1); // until its east edge is in the wall
      entities.push(brushEntity("func_door", parts, { targetname: "bay_gate_" + (k + 1), angles: "0 180 0", spawnflags: "32", speed: (way / GATE.seconds).toFixed(2), lip: String(x1 - x0 - way), wait: "-1", dmg: "0", movesnd: "0", stopsnd: "0", rendercolor: "0 0 0", _minlight: "0.1" }));
    }
  }

  // ---- daylight: the hive's own sun is faint, so the bays have a cool wash of their own ----------------------------------------------------------------------
  for (const x of [-3500, -2712, -1924]) for (const y of [1900, 2560, 3400]) entities.push(spotLight([x, y, GATE.low - 12], { color: [120, 152, 226], brightness: 190, cone: 85, inner: 60, _falloff: 1 }));

  const panes = new Map(); // in groups of 512 units, so that the engine can leave out those out of sight
  for (const b of glass) {
    const q = M.shapeOf(b).faces.flatMap((f) => f.polygon ?? []), mid = [0, 1].map((k) => Math.floor(q.reduce((n, v) => n + v[k], 0) / q.length / 512)).join(" ");
    panes.set(mid, [...(panes.get(mid) ?? []), b]);
  }
  for (const g of panes.values()) entities.push(brushEntity("func_wall", g, { ...GLASS }));
  for (let i = 0; i < details.length; i++) brushes.push(details[i]);
  // the blast door: two heavy halves that slide into the wall
  const m = (DOOR.y0 + DOOR.y1) / 2, dx = [DOOR.x0 + 10, DOOR.x1 - 10];
  const whole = { min: [dx[0], DOOR.y0, DECK], max: [dx[1], DOOR.y1, DOOR.top] };
  const pic = fitted("CYBERDOOR", [128, 128], whole.min, whole.max, { whole: true });
  for (const [a, b, yaw, n] of [[DOOR.y0, m, 270, 1], [m, DOOR.y1, 90, 2]])
    entities.push(brushEntity("func_door", [box([dx[0], a, DECK], [dx[1], b, DOOR.top], { ...pic, top: DARK, bottom: DARK, north: HAZARD, south: HAZARD })], { targetname: "port_door", angles: `0 ${yaw} 0`, speed: "110", wait: "4", lip: "8", movesnd: "7", stopsnd: "3", dmg: "0", rendercolor: "0 0 0", _n: n }));
  entities.push(brushEntity("trigger_multiple", [box([A.x1 - 90, DOOR.y0 + 10, DECK + 1], [DOOR.x1 + 90, DOOR.y1 - 10, DECK + 100], "AAATRIGGER")], { target: "port_door", wait: "1" }));
  const texlights = { [FLOOD]: "226 238 255 2200", [WARM]: "255 206 140 2600", [STRIP]: "90 190 255 700", "~h9p_bay1": "255 150 50 260", "~h9p_bay2": "70 180 255 260", "~h9p_port": "90 210 255 260", "~h9p_city": "190 120 255 260", "~h9p_desk": "255 190 100 260" };
  return { brushes, entities, texlights };
}
