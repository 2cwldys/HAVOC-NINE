// THE SAFE ASTEROID'S PLAN: every place, size and height, for build.mjs (the geometry) and whatever else wants to know where things are.
// x east, y north, z up, in map units. Every floor a player walks is at z 0, give or take the galleries' rock.
//
//   the hangar (south)      a cavern cut square, 5,888 x 2,592, 1,216 high: four bays for the largest ship (2 x 2), a gate of four
//                           panels in the roof over each (the dock's key gate, as the hive's) and over the gate a forcefield, then the sky
//   Stonehaven Station        north of it: the link from the hangar to the concourse, and round the concourse the gate room, the med bay,
//                           the Dock Master's office, the MSR security office, the canteen with its window on space; off the hangar the
//                           storage and loading room and the MSR barracks
//   the galleries           three mines in the rock round the station, each off it by a passage: 1 west (the Quartz Caves), 2 east (the
//                           Azurite Seam, round to the north-east), 3 north-west (the Deep Seam), with work lamps and catwalks over pits
//   the view                a cleft north of the canteen open to space: the rock falls away, a tower and a gun deck stand on it, and the
//                           planet is below in the sky (sky.mjs)
import { cave, clamp, fbm, meshed, smooth } from "../adv_space_asteroid/kit.mjs";

// ---- the hangar -------------------------------------------------------------------------------------------------------------------------
export const HANGAR = { inner: [-2944, -4544, 0, 2944, -1952, 1216], slab: 32, sky: 1664, field: 1488 };
const PX = [[-2752, -352], [352, 2752]], PY = [[-3168, -2112], [-4352, -3296]];
/** The bays: 1 and 2 nearest the station (north), 1 and 3 west. at: the middle of the pad, on its floor. out: the way its gate slides (to the side wall). */
export const BAYS = [[0, 0], [1, 0], [0, 1], [1, 1]].map(([i, j], n) => ({
  bay: n + 1, x0: PX[i][0], x1: PX[i][1], y0: PY[j][0], y1: PY[j][1], at: [(PX[i][0] + PX[i][1]) / 2, (PY[j][0] + PY[j][1]) / 2, 0], out: i ? "e" : "w", gate: `bay_gate_${n + 1}`,
}));
/** The gate's panels: four over a pad, the first the outermost and highest, each `step` under the one before; `seconds` to open. */
export const GATE = { high: 1244, thick: 10, step: 11, seconds: 7 };

// ---- the station ------------------------------------------------------------------------------------------------------------------------
// [x0, y0, z0, x1, y1, z1]: the open inside of each room; its walls are 16 thick round it
export const ROOMS = {
  link: [-160, -1936, 0, 160, -1616, 176],          // from the hangar to the concourse
  concourse: [-576, -1600, 0, 576, -128, 288],
  gate: [-1216, -1600, 0, -608, -1120, 224],        // the adventure gate
  med: [-1216, -832, 0, -608, -352, 192],           // the med bay: the doctor
  dock: [608, -1600, 0, 1216, -1120, 224],          // the Dock Master's office
  security: [608, -832, 0, 1216, -352, 192],        // the MSR security office
  canteen: [-576, -96, 0, 576, 496, 256],           // and its window on space (north)
  storage: [256, -1936, 0, 1216, -1648, 192],       // storage and loading, off the hangar
  barracks: [-1216, -1936, 0, -256, -1648, 192],    // the MSR's bunks, off the hangar
  pass1: [-1520, -1088, 0, -592, -864, 176],        // to gallery 1 (west)
  pass2: [592, -1088, 0, 1520, -864, 176],          // to gallery 2 (east)
  pass3: [-1520, 176, 0, -592, 400, 176],           // from the canteen to gallery 3 (north-west)
};
/** The doorways: [box, the rooms it joins]. A box goes through both walls. */
export const DOORS = [
  [[-160, -1960, 0, 160, -1912, 176], ["hangar", "link"]], [[-160, -1632, 0, 160, -1584, 176], ["link", "concourse"]],
  [[416, -1960, 0, 800, -1912, 176], ["hangar", "storage"]], [[-736, -1960, 0, -544, -1912, 144], ["hangar", "barracks"]],
  [[-624, -1440, 0, -560, -1248, 176], ["concourse", "gate"]], [[560, -1440, 0, 624, -1248, 176], ["concourse", "dock"]],
  [[-624, -688, 0, -560, -496, 144], ["concourse", "med"]], [[560, -688, 0, 624, -496, 144], ["concourse", "security"]],
  [[-608, -1088, 0, -560, -864, 176], ["concourse", "pass1"]], [[560, -1088, 0, 608, -864, 176], ["concourse", "pass2"]],
  [[-320, -144, 0, 320, -80, 192], ["concourse", "canteen"]], [[-608, 176, 0, -560, 400, 176], ["canteen", "pass3"]],
  [[-1552, -1088, 0, -1504, -864, 176], ["pass1"]], [[1504, -1088, 0, 1552, -864, 176], ["pass2"]], [[-1552, 176, 0, -1504, 400, 176], ["pass3"]],
];
/** The canteen's window: the hole through its north wall and the cleft's, and the glass in it. */
export const WINDOW = { hole: [-448, 488, 40, 448, 536, 224], glass: [-448, 508, 40, 448, 516, 224] };

// ---- the rock: one field of heights round the station (kit.mjs field), the galleries in it ---------------------------------------------
export const ROCK = { x0: -4096, y0: -1920, x1: 4096, y1: 2304, cell: 128, zlo: -320, zhi: 640 };
/** The cleft north of the canteen, open to space: what the window looks out at. Its own floor falls from the station to the edge. */
export const CLEFT = { rect: [-1024, 512, 1024, 2304], zlo: -960, top: 1088, cell: 128 };
export const STATION = [-1536, -1920, 1536, 512]; // the rock the station is cut into: left to build.mjs, the field leaves it
const G1 = [
  { from: [-1480, -976], to: [-2150, -1000], r: 260, h: 240 }, { at: [-2600, -1120], r: 500, h: 420 },
  { from: [-2600, -1120], to: [-3250, -1380], r: 185, h: 250 }, { at: [-3420, -1360], r: 360, h: 340 },
  { from: [-2600, -1120], to: [-3150, -480], r: 180, h: 250 }, { at: [-3380, -330], r: 360, h: 330 },
];
const G2 = [
  { from: [1480, -976], to: [2150, -960], r: 260, h: 240 }, { at: [2650, -1080], r: 500, h: 440 },
  { from: [2650, -1080], to: [3250, -1380], r: 185, h: 250 }, { at: [3420, -1340], r: 360, h: 330 },
  { from: [2650, -1080], to: [3050, -260], r: 185, h: 250 }, { at: [3250, 20], r: 400, h: 360 },
  { from: [3250, 20], to: [2700, 1050], r: 185, h: 250 }, { at: [2550, 1350], r: 460, h: 400 },
  { from: [2550, 1350], to: [1900, 1700], r: 180, h: 240 }, { at: [1780, 1760], r: 300, h: 300 },
];
const G3 = [
  { from: [-1480, 288], to: [-2200, 380], r: 260, h: 240 }, { at: [-2650, 620], r: 470, h: 400 },
  { from: [-2650, 620], to: [-3250, 1350], r: 185, h: 250 }, { at: [-3380, 1560], r: 400, h: 360 },
  { from: [-2650, 620], to: [-1900, 1450], r: 180, h: 250 }, { at: [-1700, 1760], r: 360, h: 330 },
];
export const GALLERIES = [
  { id: "g1", name: "Gallery 1, the Quartz Caves", parts: G1, sign: "~sa_gallery1", door: ROOMS.pass1, lamp: [255, 214, 160] },
  { id: "g2", name: "Gallery 2, the Azurite Seam", parts: G2, sign: "~sa_gallery2", door: ROOMS.pass2, lamp: [200, 222, 255] },
  { id: "g3", name: "Gallery 3, the Deep Seam", parts: G3, sign: "~sa_gallery3", door: ROOMS.pass3, lamp: [255, 190, 120] },
];
/** The pits a catwalk crosses: in the first chamber of galleries 1 and 2, along x through the middle. Shallow: nobody is hurt in one, and
 *  its sides are a walk out. */
export const PITS = [{ at: [-2600, -1120], r: 330, deep: 128, half: 56 }, { at: [2650, -1080], r: 340, deep: 128, half: 56 }];
const pit = (x, y) => {
  let d = 0;
  for (const p of PITS) {
    const q = Math.hypot(x - p.at[0], y - p.at[1]);
    d -= p.deep * smooth(p.r, p.r - 300, q);
  }
  return d;
};
// flat where the passages come in, and under the catwalks' ends
const CALM = [[-1536, -976, 220], [1536, -976, 220], [-1536, 288, 220], ...PITS.flatMap((p) => [[p.at[0] - p.r - 60, p.at[1], 90], [p.at[0] + p.r + 60, p.at[1], 90]])];
const all = GALLERIES.flatMap((g) => g.parts.map((p) => ({ ...p, gallery: g.id })));
const shape = cave(all, { rough: 48, size: 380, seed: 71 }), WALL = 150;
function raw(x, y) {
  const c = shape(x, y), u = clamp(c.inside / WALL), bend = 1 - Math.sqrt(1 - (1 - u) * (1 - u));
  const flat = smooth(0, 260, Math.min(...CALM.map((p) => Math.hypot(x - p[0], y - p[1]) - p[2])));
  let f = flat * 22 * fbm(x / 330, y / 330, 505, 3) + c.h * 0.34 * bend + pit(x, y), g = c.h * (1 - 0.64 * bend) + flat * 46 * fbm(x / 260, y / 260, 545, 3) * u;
  if (c.inside < 0) { f -= c.inside * 0.6; g += c.inside * 0.6; }
  return { f, g };
}
const grid = { x0: ROCK.x0, y0: ROCK.y0, cell: ROCK.cell, base: 0 };
export const floor = meshed((x, y) => raw(x, y).f, grid), ceiling = meshed((x, y) => raw(x, y).g, grid);
/** What the rock is at a point: its floor, its ceiling, how far inside the galleries, and which gallery (the part it is deepest in). */
export function look(x, y) {
  let best = -1e9, id = null;
  for (const p of all) {
    let d;
    if (p.at) d = p.r - Math.hypot(x - p.at[0], y - p.at[1]);
    else { const [ax, ay] = p.from, [bx, by] = p.to, dx = bx - ax, dy = by - ay, t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)); d = p.r - Math.hypot(x - ax - t * dx, y - ay - t * dy); }
    if (d > best) { best = d; id = p.gallery; }
  }
  return { f: floor(x, y), g: ceiling(x, y), inside: shape(x, y).inside, gallery: id };
}
/** The cleft's floor: a shelf under the window, then the rock falls away north to the edge of the world. */
export const cleftFloor = meshed((x, y) => {
  const t = clamp((y - 700) / 1500), side = Math.abs(x) / 1024;
  return -64 - 720 * t * t + 220 * smooth(0.5, 1, side) + 50 * fbm(x / 300, y / 300, 909, 3);
}, { x0: CLEFT.rect[0], y0: CLEFT.rect[1], cell: CLEFT.cell, base: -64 });

// ---- what is mined --------------------------------------------------------------------------------------------------------------------
/** The simple crystals alone (the rare ones and Spice stay on adv_space_asteroid), and all seven ores: Quartz 30, Azurite 20; ore 90. */
export const CRYSTALS = { g1: [["quartz", 14], ["azurite", 3]], g2: [["quartz", 8], ["azurite", 11]], g3: [["quartz", 8], ["azurite", 6]] };
export const ORES = {
  g1: [["coal", 8], ["iron", 7], ["copper", 2], ["tin", 2]],
  g2: [["coal", 12], ["iron", 8], ["copper", 8], ["tin", 6], ["silver", 3], ["titanium", 2], ["iridium", 1]],
  g3: [["coal", 5], ["iron", 5], ["copper", 5], ["tin", 4], ["silver", 5], ["titanium", 4], ["iridium", 3]],
};

// ---- who stands where (configs/arp/maps/adv_space_safeasteroid) ------------------------------------------------------------------------
// a standing player's origin: 36 over the floor
export const GATE_SPOT = { ring: -1146, origin: [-1112, -1360, 42], angle: 0 };
export const DOCK_MASTER = { origin: [1155, -1360, 36], angle: 180 };
/** The towns the MSR holds here (siege.ini): what the patrols walk, each its own (arp_h9_patrols_towns). */
export const TOWNS = [
  { key: "hangar", name: "Stonehaven Hangar", has: (x, y) => y < -1952 },
  { key: "core", name: "Stonehaven Station", has: (x, y) => y >= -1952 && x >= STATION[0] && x <= STATION[2] && y <= STATION[3] },
  { key: "mines", name: "Stonehaven Galleries", has: () => true },
];
