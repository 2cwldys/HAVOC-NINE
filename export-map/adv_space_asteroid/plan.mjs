// THE ASTEROID'S PLAN: every place, size and height, for build.mjs (the geometry) and whatever else wants to know where things are.
// x east, y north, z up, in map units. docs/SPACEDOCK_MEASUREMENTS.txt for the bays.
//
//   z 0      the landing deck: four bays for the largest ship; Cinder Station (air): the gate, the Dock Master
//   z -500   the crater, 6,600 across: open ground, the weakest mutants, white and blue crystals
//   z -256   the mine head on its north rim, the shaft down
//   z -1456  LEVEL 1, the galleries         boss Cyclopus       blue, green
//   z -2560  LEVEL 2, the rift              boss Insane Cancer  green, gold
//   z -4064  LEVEL 3, the heart             boss Tube Queen     gold, red, violet
// From each boss a lift goes up to the surface, and the way down goes on.
import { cave, clamp, fbm, lerp, meshed, smooth } from "./kit.mjs";

export const EDGE = 8192, SKY_TOP = 2816, SURFACE = { zlo: -768, cell: 256 };
export const DECK = [-2880, -6144, 2880, -3264];
const PX = [[-2752, -352], [352, 2752]], PY = [[-4544, -3488], [-5920, -4864]];
/** The bays: 1 and 2 nearest the station. at: the middle of the pad, on its floor. */
export const BAYS = [[0, 0], [1, 0], [0, 1], [1, 1]].map(([i, j], n) => ({ bay: n + 1, x0: PX[i][0], x1: PX[i][1], y0: PY[j][0], y1: PY[j][1], at: [(PX[i][0] + PX[i][1]) / 2, (PY[j][0] + PY[j][1]) / 2, 0] }));
export const STATION = { hall: [-480, -3056, 0, 480, -2192, 288], west: [-976, -2864, 0, -496, -2384, 192], east: [496, -2864, 0, 976, -2384, 192], south: [-128, -3248, 0, 128, -3072, 144], north: [-128, -2176, 0, 128, -2000, 144], middle: [0, -2624], eye: 400 };

// ---- the surface -------------------------------------------------------------------------------------------------------------------
export const Z0 = -256, Z1 = -1456, Z2 = -2560, Z3 = -4064;
export const CRATER = { at: [0, 1500], r: 3300, deep: 520 };
export const HEAD = { rect: [-512, 4608, 512, 5632], z: Z0 };
export const LIFTS = [
  { n: 1, cell: [-512, 768, -256, 1024], top: -480, low: Z1, bottomSide: "e", topSide: "s" },
  { n: 2, cell: [-3328, 768, -3072, 1024], top: 96, low: Z2, bottomSide: "e", topSide: "e" },
  { n: 3, cell: [1792, 6656, 2048, 6912], top: 64, low: Z3, bottomSide: "s", topSide: "s" },
];
// flat ground: a rectangle or a disc at a height, and how far round it the land takes to come to it
const FLATS = [
  { rect: [-3000, -6260, 3000, -3150], z: -8, blend: 520 }, { rect: [-1120, -3300, 1120, -1880], z: -8, blend: 420 },
  { rect: [-560, 4000, 560, 5700], z: Z0 - 8, blend: 420 },
  { rect: [-640, 512, -128, 1152], z: -488, blend: 420 }, { rect: [-3456, 640, -2944, 1152], z: 88, blend: 380 }, { rect: [1664, 6400, 2176, 7040], z: 56, blend: 420 },
];
// ways a player can walk: [x, y, z] points, half the width
export const ROADS = [
  { half: 190, at: [[0, -1950, -8], [0, -1500, -60], [160, -700, -420], [0, 0, -500], [-300, 500, -480]] },
  { half: 190, at: [[0, 0, -500], [500, 1500, -520], [260, 2900, -480], [0, 3600, -300], [0, 4100, Z0]] },
  { half: 170, at: [[-3200, 900, 96], [-2700, 1000, -60], [-1900, 1300, -440], [-900, 1500, -520], [-384, 1000, -480]] },
  { half: 170, at: [[1920, 6720, 64], [1500, 6200, 20], [1250, 5300, -120], [900, 4500, -240], [300, 4200, Z0]] },
];
const POCKS = [[2400, -900, 620, 190], [-2500, -1100, 760, 220], [4900, 800, 900, 260], [-5200, 2600, 1050, 300], [4600, 4600, 820, 240], [-4300, 5600, 900, 250], [-5600, -2600, 1100, 300], [5400, -3000, 950, 280], [1500, 900, 460, 120], [-1700, 2900, 520, 150], [-4700, -5200, 700, 200], [5000, -5800, 640, 180], [2300, 3300, 420, 110], [3300, 6300, 560, 160], [-2000, 6400, 620, 170]];
const pit = (d, r, deep, rim) => { const t = d / r; return t < 1 ? -deep * (1 - smooth(0.45, 1, t)) + rim * smooth(0.72, 1, t) : rim * Math.exp(-(t - 1) * 4.2); };
const rectFar = (r, x, y) => Math.hypot(Math.max(r[0] - x, 0, x - r[2]), Math.max(r[1] - y, 0, y - r[3]));
function roadNear(road, x, y) {
  let best = { d: 1e9, z: 0 };
  for (let i = 0; i + 1 < road.at.length; i++) {
    const [ax, ay, az] = road.at[i], [bx, by, bz] = road.at[i + 1], dx = bx - ax, dy = by - ay, t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)), d = Math.hypot(x - ax - t * dx, y - ay - t * dy);
    if (d < best.d) best = { d, z: lerp(az, bz, t) };
  }
  return best;
}
function land(x, y) {
  let z = fbm(x / 2700, y / 2700, 3) * 190 + fbm(x / 760, y / 760, 5, 3) * 85;
  const d = Math.hypot(x - CRATER.at[0], y - CRATER.at[1]), in0 = smooth(1.05, 0.7, d / CRATER.r);
  z = lerp(z, z * 0.45, in0) + pit(d, CRATER.r * (1 + 0.06 * fbm(x / 900, y / 900, 8, 2)), CRATER.deep, 250);
  for (const [px, py, r, deep] of POCKS) { const q = Math.hypot(x - px, y - py); if (q < r * 2.4) z += pit(q, r, deep, deep * 0.35); }
  // the rim of the world: crags, and behind them the asteroid falls away
  const e = Math.max(Math.abs(x), Math.abs(y), (Math.abs(x) + Math.abs(y)) * 0.735), crag = 720 + 420 * fbm(x / 620, y / 620, 21, 3);
  z += smooth(6950, 7520, e) * crag - smooth(7560, 8192, e) * (crag + 520);
  for (const r of ROADS) { const n = roadNear(r, x, y); z = lerp(n.z, z, smooth(r.half, r.half + 420, n.d)); }
  for (const f of FLATS) z = lerp(f.z, z, smooth(0, f.blend, rectFar(f.rect, x, y)));
  return clamp(z, SURFACE.zlo + 60, 1500);
}
/** The ground's height: the land on its grid, 8 under the floors that stand on it. */
export const ground = meshed(land, { x0: -EDGE, y0: -EDGE, cell: SURFACE.cell, base: -8 });

// ---- the mine ----------------------------------------------------------------------------------------------------------------------
export const SHAFT = { inside: [-384, 4720, 384, 5488], step: 128 };
/** The rooms with air before each level (checkpoints), and behind the last boss. door: to the level. */
export const LOCKS = [
  { id: "p1", inside: [-240, 4240, Z1, 400, 4688, Z1 + 176] }, { id: "p2", inside: [-240, 400, Z1, 752, 1136, Z1 + 192] }, { id: "p3", inside: [2992, 272, Z2, 3472, 880, Z2 + 192] },
  { id: "p4", inside: [-3056, 272, Z2, -2576, 1008, Z2 + 192] }, { id: "p5", inside: [464, 272, Z3, 1072, 1008, Z3 + 192] }, { id: "p6", inside: [1664, 6288, Z3, 2176, 6640, Z3 + 192] },
];
export const DECLINES = [{ x0: 768, z0: Z1, x1: 2976, z1: Z2, y: [480, 800], h: 208 }, { x0: -2560, z0: Z2, x1: 448, z1: Z3, y: [480, 800], h: 208 }];

const L1 = [
  { at: [0, 3800], r: 400, h: 350 }, { from: [0, 4330], to: [0, 3900], r: 190, h: 230 },
  { from: [0, 3800], to: [-1450, 3880], r: 190, h: 240 }, { from: [-1450, 3880], to: [-2500, 4250], r: 190, h: 240 }, { at: [-2750, 4350], r: 520, h: 400 },
  { from: [-2750, 4350], to: [-3080, 3300], r: 185, h: 240 }, { from: [-3080, 3300], to: [-2650, 2350], r: 185, h: 240 }, { at: [-2600, 2250], r: 560, h: 440 }, { from: [-2600, 2250], to: [-1600, 1990], r: 195, h: 250 }, { from: [-1600, 1990], to: [-500, 1990], r: 200, h: 260 },
  { from: [0, 3800], to: [1400, 4060], r: 190, h: 240 }, { from: [1400, 4060], to: [2500, 4500], r: 190, h: 240 }, { at: [2650, 4500], r: 580, h: 430 },
  { from: [2650, 4500], to: [3120, 3400], r: 185, h: 240 }, { from: [3120, 3400], to: [2600, 2350], r: 185, h: 240 }, { at: [2550, 2300], r: 520, h: 420 }, { from: [2550, 2300], to: [1600, 1990], r: 195, h: 250 }, { from: [1600, 1990], to: [500, 1990], r: 200, h: 260 },
  { from: [-2750, 4350], to: [-1650, 5150], r: 175, h: 230 }, { at: [-1350, 5180], r: 330, h: 290 }, { from: [2650, 4500], to: [1650, 5250], r: 175, h: 230 }, { at: [1400, 5270], r: 330, h: 290 },
  { from: [-3080, 3300], to: [-1500, 3050], r: 175, h: 230 }, { at: [-1250, 3030], r: 300, h: 280 },
  { at: [0, 1990], r: 780, h: 560, arena: "a1" }, { from: [0, 1400], to: [0, 1020], r: 200, h: 240 },
];
const L2 = [
  { from: [3232, 120], to: [3232, -700], r: 260, h: 300 }, { at: [3000, -1100], r: 560, h: 520 }, { from: [3000, -1100], to: [-900, -1100], r: 860, h: 690 },
  { from: [1300, -400], to: [1350, 0], r: 180, h: 230 }, { at: [1250, 10], r: 250, h: 250 }, { from: [-300, -400], to: [-420, -50], r: 180, h: 230 }, { at: [-450, 0], r: 260, h: 260 },
  { from: [500, -1800], to: [520, -2150], r: 180, h: 230 }, { at: [560, -2230], r: 260, h: 260 },
  { from: [-1500, -1100], to: [-2300, -1100], r: 230, h: 280 }, { at: [-2816, -1100], r: 880, h: 640, arena: "a2" }, { from: [-2816, -500], to: [-2816, 380], r: 230, h: 260 },
];
const L3 = [
  { from: [768, 900], to: [768, 1500], r: 240, h: 280 }, { at: [768, 1650], r: 460, h: 420 },
  { from: [768, 1650], to: [-900, 2000], r: 230, h: 300 }, { at: [-1800, 2250], r: 640, h: 560 }, { from: [-1800, 2250], to: [-2800, 3300], r: 230, h: 300 }, { at: [-2900, 3450], r: 560, h: 500 }, { from: [-2900, 3450], to: [-2750, 4600], r: 230, h: 300 }, { from: [-2750, 4600], to: [-1200, 4600], r: 240, h: 300 },
  { from: [768, 1650], to: [1500, 2000], r: 230, h: 300 }, { at: [2350, 2250], r: 640, h: 560 }, { from: [2350, 2250], to: [2950, 3400], r: 230, h: 300 }, { at: [2950, 3500], r: 540, h: 480 }, { from: [2950, 3500], to: [2800, 4600], r: 230, h: 300 }, { from: [2800, 4600], to: [1200, 4600], r: 240, h: 300 },
  { from: [300, 1800], to: [100, 2350], r: 200, h: 260 }, { at: [60, 2450], r: 330, h: 380 },
  { at: [0, 4650], r: 1620, h: 1150, arena: "a3" }, { from: [900, 5500], to: [1920, 5900], r: 260, h: 320 }, { from: [1920, 5900], to: [1920, 6400], r: 240, h: 280 },
];
/** A level as build.mjs wants it: its box, its grid, and floor(x, y), ceiling(x, y). */
function level(parts, o) {
  const at = cave(parts, o.cave), wall = o.wall ?? 150;
  const raw = (x, y) => {
    const c = at(x, y), u = clamp(c.inside / wall), bend = 1 - Math.sqrt(1 - (1 - u) * (1 - u)), flat = o.calm ? smooth(0, 260, Math.min(...o.calm.map((p) => Math.hypot(x - p[0], y - p[1]) - p[2]))) : 1;
    let f = o.z + flat * 22 * fbm(x / 330, y / 330, o.seed, 3) + c.h * 0.34 * bend, g = o.z + c.h * (1 - 0.64 * bend) + flat * 46 * fbm(x / 260, y / 260, o.seed + 40, 3) * u;
    if (c.inside < 0) { f -= c.inside * 0.6; g += c.inside * 0.6; }
    if (o.dig) f += o.dig(x, y, c);
    return { f, g };
  };
  const grid = { x0: o.x0, y0: o.y0, cell: o.cell, base: o.z }, floor = meshed((x, y) => raw(x, y).f, grid), ceiling = meshed((x, y) => raw(x, y).g, grid);
  return { ...o, parts, floor, ceiling, look: (x, y) => ({ f: floor(x, y), g: ceiling(x, y), inside: at(x, y).inside }) };
}
/** The chasm of level 2: how far down the rift's middle goes, with a slope at each end to walk out of it. */
export const CHASM = { y: -1100, half: 330, x0: -1000, x1: 2500, deep: 620, slope: 1250 };
const chasm = (x, y) => {
  const way = smooth(CHASM.half + 90, CHASM.half - 120, Math.abs(y - CHASM.y - 70 * fbm(x / 700, 3, 4, 2))), along = Math.min((x - CHASM.x0) / 260, (CHASM.x1 - x) / CHASM.slope);
  return -CHASM.deep * way * clamp(along);
};
export const LEVELS = [
  level(L1, { id: "l1", z: Z1, x0: -3840, y0: 1152, x1: 3840, y1: 5760, cell: 96, zlo: -1712, zhi: -800, seed: 101, cave: { rough: 48, size: 380, seed: 61 }, calm: [[0, 4240, 180], [0, 1152, 180]], skip: [[-480, 4224, 480, 5760]], tex: { ground: "as_floor1", rock: "as_rock1", scale: 1 } }),
  level(L2, { id: "l2", z: Z2, x0: -3840, y0: -2560, x1: 3840, y1: 256, cell: 128, zlo: -3408, zhi: -1792, seed: 202, wall: 190, dig: chasm, cave: { rough: 70, size: 520, seed: 62 }, calm: [[3232, 256, 200], [-2816, 256, 200]], skip: [], tex: { ground: "as_floor2", rock: "as_rock2", scale: 1.5 } }),
  level(L3, { id: "l3", z: Z3, x0: -3840, y0: 1024, x1: 3840, y1: 6912, cell: 128, zlo: -4416, zhi: -2816, seed: 303, wall: 190, cave: { rough: 70, size: 520, seed: 63 }, calm: [[768, 1024, 200], [1920, 6272, 200]], skip: [[1536, 6272, 2816, 6912]], tex: { ground: "as_floor3", rock: "as_rock3", scale: 1.5 } }),
];
/** Where the fights are: the arena's middle and reach, its gates (a wall across a tunnel that runs along x: x, y, floor). */
export const ARENAS = [
  { id: "a1", at: [0, 1990, Z1], r: 780, gates: [[-960, 1990, Z1], [960, 1990, Z1]], boss: "boss_cyclopus" }, { id: "a2", at: [-2816, -1100, Z2], r: 880, gates: [[-1856, -1100, Z2]], boss: "boss_insanecancer" },
  { id: "a3", at: [0, 4650, Z3], r: 1620, gates: [[-1856, 4600, Z3], [1856, 4600, Z3]], boss: "boss_tubequeen" },
];
/** The bridges over the chasm: the middle, half its length (along y), width. */
export const BRIDGES = [[1250, 520, 144], [150, 520, 144], [-750, 520, 144]];
export const CRYSTALS = {
  surface: [["quartz", 34], ["azurite", 12]], l1: [["azurite", 22], ["verdite", 16]], l2: [["verdite", 18], ["aurite", 12]], l3: [["aurite", 18], ["pyrope", 14], ["voidstone", 5]],
};
/** The ore to mine (ARP_H9Mining's "ore" lines), the common metals near the top and the rare ones deep: 116 nodes, placed after the crystals and clear of them;
 *  then Coal, the Smelter's fuel, commonest near the top: 40 more, placed after all the others with dice of its own (build.mjs), so that no other node moves. */
export const ORES = {
  surface: [["iron", 22], ["copper", 14], ["tin", 12], ["coal", 20]], l1: [["copper", 10], ["tin", 8], ["silver", 10], ["coal", 10]],
  l2: [["silver", 10], ["titanium", 12], ["coal", 6]], l3: [["titanium", 10], ["iridium", 8], ["coal", 4]],
};
