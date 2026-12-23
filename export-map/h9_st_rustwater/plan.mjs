// RUSTWATER (h9_st_rustwater): the first battlefield of the Strategy mode, as data. Every place, size and height lives here, for build.mjs (the
// geometry), the layout picture, and later the mode's own files (configs/strategy/<map>.ini), the spawns, the bots' waypoints and the mutants'
// nets. Nothing here needs SMAK: a plugin's tool or a test can import it as it is.
//
// THE PLACE. The valley the Havoc Nine foundries drained and burned: forty kilometres of ash, slag and dead plant between two walls of rock.
// Across it runs the Rustwater, the river the foundries canalised to cool their furnaces and then filled with their rust-red runoff; it is
// dry now but for a red trickle and stained pools along its concrete channel. The Middle Sea Republic holds Firebase Halcyon on its plateau
// at the south end; the Insurrection holds Camp Rustgate on the plateau at the north end. What the war is for is the black seep under the
// ash: ten wellheads where a refinery can still draw crude, and the ruins round the old foundry, Furnace Nine, astride the channel's middle ford.
// The wreckage is the last battle's, left where it fell: a column caught short of the ford, an assault that died at Cinderford, the hulls
// that held the bridges, the checkpoints and tank traps on the roads, and the fighting positions in every zone (SETPIECES).
//
// x east, y north, z up, in map units. The valley floor lies near z 0. The map is POINT-SYMMETRIC: turned half round about (0, 0) every
// base, zone, node, route, ridge, pool, crater and set piece lands on its partner, and the ground's rolls are the mean of the two, so
// neither side has the better ground. Only the dressing differs (a pair of zones is the same ground in other ruins).
//
// THE SCALE (the owner, 2026-12-17: "too small"). The first plan was 22,528 across; every PLACE in it is now SCALE (1.82) times as far from
// the middle, the square 40,960 across. What has a size of its own keeps it: the ways' widths, the ramps, the plateaus, the channel, the
// nodes' pads, the fords' and gullies' banks. Something placed beside a zone keeps its offset from the zone's middle, so it keeps its room
// from the ways that meet there.
import { adaptive, clamp, dice, fbm, lerp, smooth } from "./kit.mjs";
// landmarks.mjs reads this plan and this plan reads its ruins only inside functions run later (landings), never as it loads: the two
// modules may load in either order
import { design as ruins } from "./landmarks.mjs";

export const NAME = "h9_st_rustwater";
export const TITLE = "Rustwater";
/** Places are this many times as far from the middle as in the first plan (11,264 to 30,720 half across). */
export const SCALE = 30720 / 11264;
const K = (p) => [Math.round(p[0] * SCALE), Math.round(p[1] * SCALE)], kx = (v) => Math.round(v * SCALE);
/** The map's square, +-EDGE (bigworld reaches +-32,768); the valley's floor ends at RIM.from and the rock wall stands from there; nobody
 *  goes past CLIP. The ground is an adaptive grid (GRID): 2,048 cells on open ground, 512 where the ways, zones, ridges, pads and craters
 *  are, 256 where the shape matters (the channel's banks and fords, the ramps and the plateaus' edges, the pools, the mounds). */
export const EDGE = 30720, ZLO = -1024, SKY_TOP = 10240, CLIP = 27904;
export const GRID = { base: 2048, valley: 1024, least: 256 };
/** Draw distance (worldspawn MaxRange: reTS world.cpp sets sv_zmax from it; the engine takes up to 2^24, its 24-bit field; ref_gl's far
 *  clip is zmax x 1.73, its near plane 4). 65,536 puts the far clip (~113,000) past the map's whole diagonal (~87,000): nothing is cut
 *  off, the haze alone hides the far rim. */
export const MAXRANGE = 65536;
/** The rock round the valley: a rounded square (superellipse, `power`) made ragged by noise (`ragged` units in and out), rising from `from`
 *  to `to`, `high` over the floor; behind its crest a level table at `cap` (nobody stands there; level ground costs a brush, slopes two). */
export const RIM = { from: 24576, to: 28416, high: 2800, power: 4, ragged: 2500, cap: 3328 };
/** The air (docs/WEATHER.txt). HAZE: the map's own dust haze, always (a ts_fog: linear from `near` to `far`, colour 0 to 1): 20 in 100 at
 *  17,000, 50 at 27,500, 80 at 38,000, all of it from 45,000 (the far base's yard, 43,300 off, just reads; the rim past it is haze: the
 *  engine stops drawing past the fog's end, the performance pass of 2026-12-19). WEATHER: the worldspawn's h9_weather words: sandstorms come and go by themselves (h9_weather.sma
 *  Wx_Sand), clear or hazy with sand between them; no rain or snow on this map. */
export const HAZE = { near: 10000, far: 45000, color: [0.55, 0.47, 0.39] };
export const WEATHER = "sandstorm";
/** Helicopters later: nothing built may stand above this (the rim's crests reach about 4,100; the sky is at SKY_TOP). */
export const AIR_FLOOR = 4608;

const mirror = ([x, y, ...rest]) => [-x, -y, ...rest];
const plus = (a, b) => [a[0] + b[0], a[1] + b[1]];
const rectFar = (r, x, y) => Math.hypot(Math.max(r[0] - x, 0, x - r[2]), Math.max(r[1] - y, 0, y - r[3]));

// ---- the two sides --------------------------------------------------------------------------------------------------------------------
/** The bases (info_st_base): a plateau each, 3,584 x 3,072 (docs/STRATEGY.txt 20.3: a level build area at least 3,000 across), `z` over
 *  the floor, ringed by a cliff its three ramps cut through. hq: the command truck's start; barracks: the free start barracks [x, y, yaw];
 *  yard: the middle of the first spawns (64 a side, spawnSpots); yaw: the way a side faces (towards the enemy). `at` its middle. */
/** A base's own directions: dx to its right, dy forward (the way it faces, `yaw`), as a place on the map. */
const local = (at, yaw) => (dx, dy) => yaw === 90 ? [at[0] + dx, at[1] + dy] : yaw === 270 ? [at[0] - dx, at[1] - dy] : yaw === 0 ? [at[0] + dy, at[1] - dx] : [at[0] - dy, at[1] + dx];
const MSR_AT = [-4224, -21632]; // the first plan's (-1536, -7936), scaled, on a 64 step
const baseAt = (at, team, side, name, faction, yaw) => {
  const r = local(at, yaw);
  const [x0, y0] = r(-1792, -1536), [x1, y1] = r(1792, 1536);
  return { team, side, name, faction, at, rect: [Math.min(x0, x1), Math.min(y0, y1), Math.max(x0, x1), Math.max(y0, y1)], z: 576, hq: r(0, 384), barracks: [...r(1024, -128), yaw], yard: r(0, -768), helipad: r(1200, -1050), yaw };
};
/** The third and the fourth side's (the owner, 2026-12-22): the same plateau with the same places on it, turned to face the middle, on the open
 *  ground between the haul roads and the rim: west of the West Haul Road, north of Cooling Towers, and its partner. As far from the other
 *  bases as the open ground lets them stand with the truck's build reach (4,000) still short of zone C. While two sides play they are out of
 *  the match (ts_strategy). No faction is named here: who plays them is the server's. */
const WEST_AT = [-22080, 11136];
export const BASES = [baseAt(MSR_AT, 1, "msr", "Firebase Halcyon", "Middle Sea Republic", 90), baseAt(mirror(MSR_AT), 2, "ins", "Camp Rustgate", "Insurrection", 270),
  baseAt(WEST_AT, 3, "west", "Ashgate Post", "third side", 0), baseAt(mirror(WEST_AT), 4, "east", "Emberline Post", "fourth side", 180)];

// ---- the river -------------------------------------------------------------------------------------------------------------------------
/** The dry riverbed: its middle line y(x) (an odd function, so the map stays point-symmetric; nearly west-east where the middle way
 *  crosses it), its bed's half width and floor, and the floor at a ford (shallower, so the banks there are gentle). */
export const RIVER = { half: 320, floor: -352, ford: -192, a: [kx(1150), kx(7600)], b: [kx(-260), kx(2300)] };
export const riverY = (x) => RIVER.a[0] * Math.sin((Math.PI * x) / RIVER.a[1]) + RIVER.b[0] * Math.sin((Math.PI * x) / RIVER.b[1]);
const riverSlope = (x) => RIVER.a[0] * (Math.PI / RIVER.a[1]) * Math.cos((Math.PI * x) / RIVER.a[1]) + RIVER.b[0] * (Math.PI / RIVER.b[1]) * Math.cos((Math.PI * x) / RIVER.b[1]);
/** How far a point is from the river's middle line (near enough: the vertical distance over the line's slope). */
export const riverDist = (x, y) => Math.abs(y - riverY(x)) / Math.hypot(1, riverSlope(x));
/** Where the river is crossed. ford: both banks graded for tanks (the bed stays open to drive along); bridge: steep banks and a deck at
 *  bank level (build.mjs blocks it out); gully: banks a soldier climbs and a tank does not. `wide`: how far along the river it reaches. */
export const CROSSINGS = [
  { id: "ford_mid", kind: "ford", x: 0, wide: 1100, name: "Furnace Ford" },
  { id: "ford_w", kind: "ford", x: kx(-3600), wide: 1000, name: "Cinderford West" },
  { id: "ford_e", kind: "ford", x: kx(3600), wide: 1000, name: "Cinderford East" },
  { id: "bridge_w", kind: "bridge", x: kx(-7200), wide: 0, name: "West Rail Bridge" },
  { id: "bridge_e", kind: "bridge", x: kx(7200), wide: 0, name: "East Rail Bridge" },
  { id: "gully_w1", kind: "gully", x: kx(-5600), wide: 640 }, { id: "gully_e1", kind: "gully", x: kx(5600), wide: 640 },
  { id: "gully_w2", kind: "gully", x: kx(-1850), wide: 560 }, { id: "gully_e2", kind: "gully", x: kx(1850), wide: 560 },
].map((c) => ({ ...c, at: [c.x, Math.round(riverY(c.x))] }));

/** How much a crossing shapes the river's banks here (0..1), by kind. */
const crossing = (x, kind) => Math.max(0, ...CROSSINGS.filter((c) => c.kind === kind).map((c) => smooth(c.wide, c.wide * 0.3, Math.abs(x - c.x))));
/** The river's shape at x: its bed's half width, how wide its banks are (150 steep, 1,000 at a gully, 1,500 at a ford) and how much a ford. */
export function riverBank(x) {
  const ford = crossing(x, "ford");
  return { ford, half: RIVER.half + 60 * riverWobble(x, 0), bank: lerp(lerp(150, 1000, crossing(x, "gully")), 1500, ford) };
}
/** The river's own wobble (its width, its floor), the same either way along it. */
const riverWobble = (x, k) => 0.5 * (fbm(x / (900 + 500 * k), 3 + 2 * k, 51 + 2 * k, 2) + fbm(-x / (900 + 500 * k), 3 + 2 * k, 51 + 2 * k, 2));

// ---- the ways ---------------------------------------------------------------------------------------------------------------------------
// A way is graded: across its width it is level, along it the height runs straight between its points (a point's height is the ground's
// there before the ways, unless given), so it cuts through a ridge and fills a hollow. half: half its width (a tank is ~160 across; 352
// is two tanks side by side and room to pass a wreck). kind: ramp (up a base's cliff), main (base to base), link (across).
const B1 = BASES[0];
/** The foot of each of the south base's ramps (the north base's are these turned half round): ~1,800-1,900 long, so ~17 degrees. */
const FOOT = { n: plus(B1.at, [0, 3328]), w: plus(B1.at, [-3712, 256]), e: plus(B1.at, [3712, 256]) };
const msrRamps = [
  { id: "msr_ramp_n", kind: "ramp", half: 384, at: [[B1.at[0], B1.rect[3], B1.z], FOOT.n] },
  { id: "msr_ramp_w", kind: "ramp", half: 352, at: [[B1.rect[0], B1.at[1] + 256, B1.z], FOOT.w] },
  { id: "msr_ramp_e", kind: "ramp", half: 352, at: [[B1.rect[2], B1.at[1] + 256, B1.z], FOOT.e] },
];
const westLane = [FOOT.w, K([-6300, -6000]), K([-7400, -3400]), CROSSINGS[3].at, K([-6900, 2100]), K([-5600, 5000]), K([-3800, 7000]), mirror(FOOT.e)];
const linkSW = [K([-2700, -4000]), K([-3500, -2400]), CROSSINGS[1].at, K([-4300, 200]), K([-5400, 1400]), K([-6900, 2100])];
const linkS = [K([-7400, -3400]), K([-5200, -2900]), K([-3500, -2400])];
const linkCS = [K([-1300, -2000]), K([800, -2150]), K([2300, -1900]), K([4300, -200])];
const flip = (pts) => pts.map(mirror).reverse();
/** The west base's ramps (front, and one to either side) and the ways from their feet to the West Haul Road; `join`: the haul road's segment
 *  and how far along it the way ends (`fine`: how far past a ramp's side the ground's grid is at its finest; short of Cooling Towers' own ground), at the haul road's own height there (its points and its grade stay as they are). */
const W3 = BASES[2], w3 = local(W3.at, W3.yaw), onLane = (i, t) => [0, 1].map((k) => Math.round(lerp(westLane[i][k], westLane[i + 1][k], t)));
const westRamps = [
  { id: "west_ramp_front", kind: "ramp", half: 384, fine: 592, at: [[...w3(0, 1536), W3.z], w3(0, 3328)] },
  { id: "west_ramp_left", kind: "ramp", half: 352, fine: 592, at: [[...w3(-1792, 256), W3.z], w3(-3712, 256)] },
  { id: "west_ramp_right", kind: "ramp", half: 352, fine: 400, at: [[...w3(1792, -256), W3.z], w3(3712, -256)] },
];
const westGates = [
  { id: "west_gate_front", kind: "link", half: 352, at: [w3(0, 3328), onLane(4, 0.62)], join: ["lane_w", 4, 0.62] },
  { id: "west_gate_left", kind: "link", half: 352, at: [w3(-3712, 256), [-19600, 16700], onLane(5, 0.4)], join: ["lane_w", 5, 0.4] },
  { id: "west_gate_right", kind: "link", half: 352, at: [w3(3712, -256), [-22336, 4800], onLane(3, 0.42)], join: ["lane_w", 3, 0.42] },
];
const eastOf = (q) => ({ ...q, id: q.id.replace("west", "east"), at: q.at.map(mirror) });
export const ROADS = [
  ...msrRamps,
  ...msrRamps.map((r) => ({ ...r, id: r.id.replace("msr", "ins"), at: r.at.map(mirror) })),
  { id: "spine", kind: "main", half: 352, name: "Foundry Road", at: [FOOT.n, K([-2700, -4000]), K([-1300, -2200]), K([0, -1200]), [0, 0], K([0, 1200]), K([1300, 2200]), K([2700, 4000]), mirror(FOOT.n)] },
  { id: "lane_w", kind: "main", half: 352, name: "West Haul Road", at: westLane },
  { id: "lane_e", kind: "main", half: 352, name: "East Haul Road", at: flip(westLane) },
  { id: "link_sw", kind: "link", half: 288, at: linkSW }, { id: "link_ne", kind: "link", half: 288, at: flip(linkSW) },
  { id: "link_s", kind: "link", half: 256, at: linkS }, { id: "link_n", kind: "link", half: 256, at: flip(linkS) },
  { id: "link_cs", kind: "link", half: 256, at: linkCS }, { id: "link_cn", kind: "link", half: 256, at: flip(linkCS) },
  ...westRamps, ...westRamps.map(eastOf), ...westGates, ...westGates.map((q) => ({ ...eastOf(q), join: ["lane_e", westLane.length - 2 - q.join[1], 1 - q.join[2]] })),
];
const road = (id) => ROADS.find((q) => q.id === id);
/** A place on a way: segment i, t along it (0..1), `side` units to its left (negative: right). Gives the point, the way's heading and its normal. */
export function onRoad(id, i, t, side = 0) {
  const q = road(id), [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], l = Math.hypot(bx - ax, by - ay), ux = (bx - ax) / l, uy = (by - ay) / l;
  return { at: [Math.round(ax + (bx - ax) * t - uy * side), Math.round(ay + (by - ay) * t + ux * side)], yaw: (Math.atan2(uy, ux) * 180) / Math.PI, dir: [ux, uy], half: q.half };
}

// ---- what is fought over ------------------------------------------------------------------------------------------------------------
/** The control zones (info_st_zone): a circle each, `r` its reach and `height` its window up and down (docs/STRATEGY.txt 12, 20.2).
 *  A and I are the bases' zones (base: the side; start: held by it); B to H the field's, numbered west to east as a player reads the map
 *  (n 1 to 7; partners 1-7, 2-6, 3-5; E, Furnace Nine, is the middle). `links`: the zones it may be taken from (both ways), along the
 *  ways: every zone has two or more. Each base links to its middle zone and its own flank; each flank links to the middle field as well
 *  (C to B and D, G to H and F, along the link roads and the haul roads over the bridges), so both sides contest it from the start. Three
 *  clear routes from base to base (west: A D C I, middle: A D E F I, east: A G F I) and more across. `height` is filled in from the ground (zoneHeight). */
const zone = (letter, n, id, name, at, r, look, more = {}) => ({ letter, n, id, name, at, r, look, base: 0, start: 0, ...more });
const ZA = { B: K([-4300, 200]), C: K([-6900, 2300]), D: K([-2700, -4000]), E: [0, 0] }; // the field zones' middles of the south-west half
export const ZONES = [
  zone("A", 0, "halcyon", "Firebase Halcyon", B1.at, 2304, "the MSR's plateau", { base: 1, start: 1 }),
  zone("B", 1, "slagheaps", "The Slag Heaps", ZA.B, 1408, "black slag mounds and a toppled ore conveyor"),
  zone("C", 2, "coolers", "Cooling Towers", ZA.C, 1408, "two burst cooling towers"),
  zone("D", 3, "pumpworks", "Pumpworks", ZA.D, 1408, "the river's old pump house, tanks and pipe racks"),
  zone("E", 4, "furnace9", "Furnace Nine", ZA.E, 1920, "the great foundry astride the middle ford: two stacks, the blast halls, a gantry over the bed"),
  zone("F", 5, "railhead", "Railhead", mirror(ZA.D), 1408, "the ore railway's yard: a dead locomotive, ore cars, a signal tower"),
  zone("G", 6, "relaymast", "Relay Mast", mirror(ZA.C), 1408, "a toppled H9 relay mast and its blockhouse"),
  zone("H", 7, "tailings", "The Tailings", mirror(ZA.B), 1408, "pale tailings mounds round a settling tank"),
  zone("I", 0, "rustgate", "Camp Rustgate", BASES[1].at, 2304, "the Insurrection's plateau", { base: 2, start: 2 }),
  zone("J", 0, "ashgate", "Ashgate Post", W3.at, 2304, "the third side's plateau", { base: 3, start: 3 }),
  zone("K", 0, "emberline", "Emberline Post", BASES[3].at, 2304, "the fourth side's plateau", { base: 4, start: 4 }),
];
/** The links, by letter (point-symmetric: A-I, B-H, C-G, D-F, E-E). */
export const LINKS = [["A", "D"], ["A", "G"], ["I", "F"], ["I", "C"], ["D", "B"], ["D", "E"], ["D", "H"], ["F", "H"], ["F", "E"], ["F", "B"], ["B", "C"], ["H", "G"], ["C", "D"], ["G", "F"], ["B", "E"], ["H", "E"],
  ["J", "C"], ["J", "B"], ["K", "G"], ["K", "H"]]; // the third and the fourth base's: their own flank and the middle road, as A's and I's
for (const z of ZONES) z.links = LINKS.filter((l) => l.includes(z.letter)).map((l) => (l[0] === z.letter ? l[1] : l[0])).sort();
/** The refinery nodes (info_st_node): a refinery is built only on one, and each lies inside a zone (docs/STRATEGY.txt 4.1, 12.3, 20.2).
 *  Partners n and 11-n. home: 0 a field node, or the side whose home node it is (on its plateau, in its base zone). richness: what a
 *  refinery on it pays, 1 a plain node; the middle's are the richest. Each stands on a level pad, r across; a field node keeps the offset
 *  from its zone's middle that a search found for it (the most room clear of the ways, the river's banks, the pools and the ridges). */
const node = (n, name, zoneLetter, at, richness = 1, home = 0) => ({ n, id: `st_node_${n}`, name, zone: zoneLetter, at, r: 352, richness, home });
const half5 = [
  node(1, "Halcyon Wellhead", "A", plus(B1.at, [-1164, 1056]), 1, 1),
  node(2, "Slag Seep", "B", plus(ZA.B, [772, -109]), 1.25),
  node(3, "Cooling Pond Well", "C", plus(ZA.C, [-625, 278])),
  node(4, "Pumphouse Well", "D", plus(ZA.D, [-527, -508])),
  node(5, "Furnace Vent South", "E", [637, -945], 1.5),
];
const partner = { A: "I", B: "H", C: "G", D: "F", E: "E" }, names = ["Rustgate Wellhead", "Tailings Seep", "Relay Tarpit", "Railyard Well", "Furnace Vent North"];
export const NODES = [...half5, ...half5.map((q, k) => ({ ...q, n: 10 - k, id: `st_node_${10 - k}`, name: names[k], zone: partner[q.zone], at: mirror(q.at), home: q.home ? 2 : 0 })).reverse(),
  node(11, "Ashgate Wellhead", "J", w3(-1164, 1056), 1, 3), node(12, "Emberline Wellhead", "K", mirror(w3(-1164, 1056)), 1, 4)];

// ---- the ground's shapes ----------------------------------------------------------------------------------------------------------------
/** Ridges (a line of points, `high` over the ground, `half` across at the foot). The ways cut passes through them. */
const westSpine = { id: "spine_sw", name: "Halcyon Spine", high: 900, half: 1400, at: [[-5900, -5700], [-5100, -3900], [-4700, -2700]].map(K) };
const northSpine = { id: "spine_nw", name: "Rustgate Spine", high: 780, half: 1200, at: [[-3900, 3300], [-2300, 4800], [-700, 5400]].map(K) };
/** The two hills the third and the fourth base brought (the owner, 2026-12-22): a spur north of the Rustgate Spine and its partner, high enough
 *  that a base does not see its nearest neighbour over the open floor (Ashgate Post and Camp Rustgate, Emberline Post and Firebase Halcyon). */
const spur = { id: "spur_n", name: "Rustgate Spur", high: 950, half: 1300, at: [[-6100, 14200], [-7000, 18300]] };
export const RIDGES = [westSpine, { ...westSpine, id: "spine_ne", name: "Rustgate Spine East", at: westSpine.at.map(mirror) }, northSpine, { ...northSpine, id: "spine_se", name: "Halcyon Spine East", at: northSpine.at.map(mirror) },
  spur, { ...spur, id: "spur_s", name: "Halcyon Spur", at: spur.at.map(mirror) }];
/** Toxic pools: a basin `deep` under the ground round it; the liquid (production: func_water, !st_toxic) stands `fill` over its floor. */
const pool = (id, partner, at, r) => ({ id, partner, at, r, deep: 128, fill: 64 });
const pools = [pool("pool_sw", "pool_ne", K([-5600, -2000]), 700), pool("pool_nw", "pool_se", K([-3600, 5400]), 620), { ...pool("pool_s", "pool_n", K([600, -5600]), 760), bank: 28 }];
export const POOLS = [...pools, ...pools.map((p) => ({ ...p, id: p.partner, partner: p.id, at: mirror(p.at) }))];
/** Mounds at the Slag Heaps and the Tailings (the same ground, other colours): [x, y, r, high], placed round the zone's middle. */
const heaps = [[-400, 300, 340, 240], [300, 400, 290, 190], [-200, -450, 260, 150], [450, -150, 220, 140]].map(([dx, dy, r, h]) => [...plus(ZA.B, [dx * 1.3, dy * 1.3]), r, h]);
export const MOUNDS = [...heaps, ...heaps.map(([x, y, r, h]) => [-x, -y, r, h])];

// ---- the last battle: craters and set pieces, each placed with a purpose -------------------------------------------------------------
/** Whether a disc is clear of every way, node pad, pool, base and the river's banks: what a crater or a wreck off the road needs. */
function clearOf(x, y, rad) {
  if (ROADS.some((q) => toLine(q.at, x, y).d < q.half + rad + 80)) return false;
  if (NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r + rad + 300)) return false;
  if (POOLS.some((p) => Math.hypot(x - p.at[0], y - p.at[1]) < p.r * 1.5 + rad)) return false;
  if (BASES.some((b) => rectFar(b.rect, x, y) < rad + 600)) return false;
  const rb = riverBank(x);
  return riverDist(x, y) > rb.half + rb.bank + 200 + rad;
}
/** Crater fields: where the guns fell, not a sprinkle over the valley. A field is a disc (`spread`) or a line (`to`) with `count` craters of
 *  `size` [least, most] radius, placed by dice inside it and clear of the ways; each half's fields, then turned half round. */
const fieldsHalf = [
  { id: "furnace_barrage", why: "the barrage that stopped the column short of Furnace Ford: shell holes on both shoulders of the Foundry Road", at: K([-700, -1700]), spread: 2200, count: 7, size: [180, 420] },
  { id: "pumpworks_shelling", why: "counter-battery fire on the Pumpworks guns: three heavy holes west of the pump house", at: plus(ZA.D, [-2000, 500]), spread: 1300, count: 4, size: [380, 640] },
  { id: "bridge_strikes", why: "air strikes that missed the West Rail Bridge: big holes either side of its south approach", at: K([-7300, -1900]), spread: 1500, count: 3, size: [520, 820] },
  { id: "south_bank_line", why: "the old front along the south bank: a row of shell holes between Cinderford West and the Halcyon Spine", at: K([-6100, -2600]), to: K([-4300, -2200]), count: 5, size: [200, 380] },
];
export const CRATER_FIELDS = [...fieldsHalf, ...fieldsHalf.map((f) => ({ ...f, id: `${f.id}_n`, at: mirror(f.at), to: f.to && mirror(f.to) }))];
/** Craters, [x, y, r, deep, field]. */
export const CRATERS = (() => {
  const out = [];
  fieldsHalf.forEach((f, fi) => {
    const r = dice(97 + fi);
    let made = 0;
    for (let k = 0; k < 600 && made < f.count; k++) {
      const rad = r(f.size[0], f.size[1]);
      let x, y;
      if (f.to) { const t = (made + r(0.2, 0.8)) / f.count; x = lerp(f.at[0], f.to[0], t) + r(-300, 300); y = lerp(f.at[1], f.to[1], t) + r(-300, 300); }
      else { const a = r(0, 2 * Math.PI), d = f.spread * Math.sqrt(r(0, 1)); x = f.at[0] + d * Math.cos(a); y = f.at[1] + d * Math.sin(a); }
      const c = [Math.round(x), Math.round(y), Math.round(rad), Math.round(rad * r(0.32, 0.45)), f.id];
      if (!clearOf(c[0], c[1], rad + 60) || !clearOf(-c[0], -c[1], rad + 60)) continue;
      if (out.some((o) => Math.hypot(o[0] - c[0], o[1] - c[1]) < o[2] + rad + 120 || Math.hypot(o[0] + c[0], o[1] + c[1]) < o[2] + rad + 120)) continue;
      out.push(c, [-c[0], -c[1], c[2], c[3], `${f.id}_n`]);
      made++;
    }
  });
  return out;
})();

/** A place for something `r` across near (x, y): the nearest, spiralling out, clear of the ways, the nodes' pads, the river and the pools. */
export function freeSpot([x, y], r) {
  for (let d = 0; d <= 2400; d += 48) for (let k = 0; k < (d ? 24 : 1); k++) {
    const px = Math.round(x + d * Math.cos((k * Math.PI) / 12)), py = Math.round(y + d * Math.sin((k * Math.PI) / 12));
    if (ROADS.some((q) => toLine(q.at, px, py).d < q.half + r + 48)) continue;
    if (NODES.some((n) => Math.hypot(px - n.at[0], py - n.at[1]) < n.r + r + 64)) continue;
    if (POOLS.some((p) => Math.hypot(px - p.at[0], py - p.at[1]) < p.r * 1.3 + r)) continue;
    if (riverDist(px, py) < riverBank(px).half + r + 96) continue;
    return [px, py];
  }
  return [x, y];
}
/** Landmarks: what the ruins are (production props and brushwork) and where; build.mjs blocks out the tall ones to show their scale.
 *  A part asked for at a place (as an offset from its zone's middle) stands at the nearest free one (freeSpot); [x, y, r] parts keep r. */
const spot = (z, dx, dy, r) => [...freeSpot(plus(z, [dx, dy]), r), r], pair = (z, dx, dy, r) => { const p = spot(z, dx, dy, r); return [p, [-p[0], -p[1], r]]; };
const wayYaw = (x, y) => { const q = ROADS.map((r) => ({ r, n: toLine(r.at, x, y) })).sort((a, b) => a.n.d - b.n.d)[0], [ax, ay] = q.r.at[q.n.i], [bx, by] = q.r.at[q.n.i + 1]; return (Math.atan2(by - ay, bx - ax) * 180) / Math.PI; };
/** Whether a disc is clear of the ways (by `r` and a little), the nodes' pads, the pools and the river's banks. */
const clearDisc = (x, y, r) => !ROADS.some((q) => toLine(q.at, x, y).d < q.half + r + 48) && !NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r + r + 64) && !POOLS.some((p) => Math.hypot(x - p.at[0], y - p.at[1]) < p.r * 1.3 + r) && riverDist(x, y) > riverBank(x).half + riverBank(x).bank + r;
/** The rail yard at Railhead: two tracks along the ore railway's line through the zone (pieces of 256, none on a way, a pad or a bank),
 *  the tipple over both, the signal tower, a locomotive off its bogies on the far track. */
function railYard(z, from, to, tower) {
  const l = Math.hypot(to[0] - from[0], to[1] - from[1]), u = [(to[0] - from[0]) / l, (to[1] - from[1]) / l], n = [-u[1], u[0]], yaw = (Math.atan2(u[1], u[0]) * 180) / Math.PI;
  const s0 = (z.at[0] - from[0]) * u[0] + (z.at[1] - from[1]) * u[1], at = (s, off) => [Math.round(from[0] + u[0] * s + n[0] * off), Math.round(from[1] + u[1] * s + n[1] * off)];
  const tracks = [-100, 100].map((off) => {
    const pieces = [];
    for (let s = s0 - 3072; s < s0 + 3072; s += 256) {
      const a = at(s, off), b = at(s + 256, off), m = at(s + 128, off);
      if ([a, m, b].every((p) => clearDisc(p[0], p[1], 40))) pieces.push([a, b]);
    }
    return { off, pieces };
  });
  const along = (want, r, off = 0) => { for (let d = 0; d < 2400; d += 64) for (const s of [want + d, want - d]) { const p = at(s, off); if (clearDisc(p[0], p[1], r)) return { s, p }; } return { s: want, p: at(want, off) }; };
  const tip = along(s0 - 900, 300), side = Math.sign(((z.at[0] - tip.p[0]) * n[0] + (z.at[1] - tip.p[1]) * n[1]) || 1);
  // the belt to the tipple comes from the side away from the zone's middle (the landing place keeps clear of its foot)
  const chuteTo = [...freeSpot(at(tip.s - 400, -side * 1000), 160), 200];
  return { yaw, tracks, tipple: [...tip.p, 280], chuteTo, tower, loco: [...along(s0 - 2000, 280, 100).p, 300], rail: [from, to] };
}
const relayAt = spot(mirror(ZA.C), 700, -800, 200), blockAt = spot(relayAt, 440, -280, 230);
const houseAt = spot(ZA.D, -700, 500, 260), tankAt = [spot(ZA.D, 250, -800, 200), spot(ZA.D, 650, 300, 180)];
/** The pipe bridges from the pump house to the tanks: their lines, and a T-frame wherever the ways leave room under them. */
const pipeRuns = [[plus(houseAt, [180, -60]), plus(tankAt[1], [-200, 0])], [plus(tankAt[0], [120, 180]), plus(tankAt[1], [-60, -200])]].map((run) => run.map((p) => p.map(Math.round))); // from the house over the Foundry Road to the east tank, and between the tanks
const pipeFrames = pipeRuns.flatMap((run) => run.slice(0, -1).flatMap((a, k) => { const b = run[k + 1], n = Math.round(Math.hypot(b[0] - a[0], b[1] - a[1]) / 300); return Array.from({ length: n + 1 }, (_, i) => [Math.round(lerp(a[0], b[0], i / n)), Math.round(lerp(a[1], b[1], i / n))]); })).filter((p) => clearDisc(p[0], p[1], 40));
/** The Slag Heaps' crusher house, west of the junction, and its conveyor up over the south heap; trestles where the ways leave room. */
const slagHouse = spot(ZA.B, -1350, 350, 220), slagEnd = plus(MOUNDS[2], [0, 0]).slice(0, 2);
const slagTrestles = [0.18, 0.36, 0.54, 0.72, 0.9].filter((f) => clearDisc(lerp(slagHouse[0], slagEnd[0], f), lerp(slagHouse[1], slagEnd[1], f), 120));
export const LANDMARKS = [
  { id: "furnace9", zone: "E", kind: "foundry", at: [0, 0], parts: { stacks: pair(ZA.E, -1050, 350, 200), halls: pair(ZA.E, -950, -950, 300), gantry: [[470, -470], [470, 650]] } }, // the ladle gantry's two towers (the other half's turned half round), clear of the road and the Vent's pad
  { id: "coolers", zone: "C", kind: "cooling towers", at: ZA.C, parts: { towers: [spot(ZA.C, -500, 1000, 380), spot(ZA.C, -1200, -800, 320)] } },
  { id: "relaymast", zone: "G", kind: "relay mast", at: mirror(ZA.C), parts: { mast: relayAt, blockhouse: blockAt, blockhouseYaw: (Math.atan2(blockAt[1] - relayAt[1], blockAt[0] - relayAt[0]) * 180) / Math.PI } },
  { id: "pumpworks", zone: "D", kind: "pump house", at: ZA.D, parts: { house: houseAt, houseYaw: wayYaw(houseAt[0], houseAt[1]), tanks: tankAt, pipeRuns, pipeFrames } },
  { id: "railhead", zone: "F", kind: "rail yard", at: mirror(ZA.D), parts: railYard({ at: mirror(ZA.D) }, K([600, 4700]), K([5400, 2900]), spot(mirror(ZA.D), 600, -600, 80)) },
  { id: "slagheaps", zone: "B", kind: "slag heaps", at: ZA.B, parts: { house: slagHouse, yaw: (Math.atan2(slagEnd[1] - slagHouse[1], slagEnd[0] - slagHouse[0]) * 180) / Math.PI, conveyor: [slagHouse.slice(0, 2), slagEnd], trestles: slagTrestles, ladle: [...freeSpot(plus(ZA.B, [-1300, -600]), 220), 220], ladleYaw: 25 } },
  { id: "tailings", zone: "H", kind: "tailings", at: mirror(ZA.B), parts: { tank: spot(mirror(ZA.B), 600, 500, 260), bridgeYaw: 35, pipeline: (() => { const t = spot(mirror(ZA.B), 600, 500, 260); return [[t[0] + 280, t[1] + 20], [t[0] + 560, t[1] + 80], [t[0] + 840, t[1] + 150], [t[0] + 1120, t[1] + 190]]; })() } },
];
/** The props a set piece is made of (export-weapons/strategy/ts/models/h9/strategy; README there): the model, and its size along its own x
 *  (len), across (wid) and up (h), for its clip box. The barricades go as the mode's st_barricade (st_build.sma: kind, team), the rest as
 *  static models. The APC and the truck have no model yet: build.mjs blocks them out in brushes. */
export const PROPS = {
  tank_wreck: { model: "st_tank_wreck", len: 392, wid: 184, h: 112 }, orecar: { model: "st_orecar", len: 96, wid: 104, h: 60 },
  pipe: { model: "st_pipe", len: 256, wid: 77, h: 77 }, pipe_broken: { model: "st_pipe_broken", len: 211, wid: 122, h: 77 },
  girder: { model: "st_girder", len: 388, wid: 28, h: 46 }, girder_twisted: { model: "st_girder_twisted", len: 388, wid: 51, h: 51 },
  slab_a: { model: "st_slab_a", len: 256, wid: 128, h: 24 }, slab_b: { model: "st_slab_b", len: 256, wid: 128, h: 24 },
  towershell: { model: "st_towershell", len: 46, wid: 165, h: 256 }, stackcrown: { model: "st_stackcrown", len: 196, wid: 73, h: 194 },
  // the vehicles' burnt wrecks (export-weapons/strategy/vehicles): skin 0 burnt, 1 aged, 2 aged with the MSR's faded blue, 3 the Insurrection's red
  apc_wreck: { model: "st_apc_wreck", len: 297, wid: 152, h: 108 }, truck_wreck: { model: "st_truck_wreck", len: 352, wid: 126, h: 137 },
  arty_wreck: { model: "st_arty_wreck", len: 387, wid: 134, h: 130 }, buggy_wreck: { model: "st_buggy_wreck", len: 213, wid: 108, h: 95 },
};
export const BARRICADES = { barrier: { kind: "barrier", model: "st_barrier", len: 96, wid: 24, h: 40 }, sandbags: { kind: "sandbags", model: "st_sandbags", len: 64, wid: 18, h: 40 },
  hedgehog: { kind: "hedgehog", model: "st_hedgehog", len: 48, wid: 43, h: 39 }, scrapwall: { kind: "wall", model: "st_scrapwall", len: 96, wid: 9, h: 72 } };
/** st_build.sma stands at most this many of a map's own barricades (SB_MAPBAR). */
export const MAP_BARRICADES_MOST = 128;
/**
 * SET PIECES: the debris, every piece of it designed. kind and what it is made of:
 *   wreck_column   burnt vehicles along a way's shoulders, staggered so a lane stays open; ash round them      (st_tank_wreck; APC, truck in brushes)
 *   wreck_cluster  hulks where an attack died, off the way or half on it; ash round them                    (the same)
 *   barrier_chicane rows of jersey barriers from alternate shoulders: vehicles weave through                (st_barrier)
 *   barrier_line   tank traps along a shoulder: vehicles kept on the way                                    (st_hedgehog)
 *   collapsed      a structure's fallen part, placed against its landmark      (st_stackcrown, st_slab_a/b, st_towershell, st_girder, st_pipe, st_orecar)
 *   cover          fighting positions: sandbag lines with a scrap-wall end, facing a zone's approaches     (st_sandbags, st_scrapwall)
 * Each item: { kind (a PROPS or BARRICADES key, or beam), at, yaw, pitch, roll, skin, bed (true: it lies in the channel's bed, on purpose) }. The south-west half's are written here; the
 * others are the same turned half round (id _n), so the cover is fair; a zone's own wreckage is dressed for it (DRESS: the tower shell's
 * partner is the fallen relay mast, the pipe rack's the derailed ore cars).
 */
const hull = (kind, p, skew = 0, more = {}) => ({ kind, at: p.at, yaw: p.yaw + skew, ...more });
function column(id, why, roadId, seg, picks) {
  return { id, kind: "wreck_column", why, scorch: 800, items: picks.map(([kind, t, side, skew, skin = 0]) => hull(kind, onRoad(roadId, seg, t, side * (road(roadId).half - 110)), skew, { skin })) };
}
function cluster(id, why, centre, picks) {
  return { id, kind: "wreck_cluster", why, scorch: 700, items: picks.map(([kind, dx, dy, yaw, roll, skin = 0]) => ({ kind, at: plus(centre, [dx, dy]), yaw, roll: roll ?? 0, skin })) };
}
function rowAcross(roadId, seg, t, fromSide, count, model, spacing) {
  const p = onRoad(roadId, seg, t), q = road(roadId), out = [];
  for (let k = 0; k < count; k++) { const off = fromSide * (q.half - 48 - k * spacing); out.push({ kind: model, at: onRoad(roadId, seg, t, off).at, yaw: p.yaw + 90 }); }
  return out;
}
function shoulder(roadId, seg, t0, t1, side, count, model) {
  const out = [], q = road(roadId);
  for (let k = 0; k < count; k++) { const p = onRoad(roadId, seg, lerp(t0, t1, k / Math.max(1, count - 1)), side * (q.half + 96)); out.push({ kind: model, at: p.at, yaw: p.yaw + (k % 2 ? 30 : -15) }); }
  return out;
}
/** A run of one prop laid end to end from `from` towards `to` (as many as fit), the last one `last` if given, each a little turned. */
function run(kind, from, to, last, turnBy = 0) {
  const len = PROPS[kind].len, d = Math.hypot(to[0] - from[0], to[1] - from[1]), n = Math.max(1, Math.floor(d / (len + 24))), yaw = (Math.atan2(to[1] - from[1], to[0] - from[0]) * 180) / Math.PI, out = [];
  for (let k = 0; k < n; k++) { const f = (k + 0.5) * (len + 24) / d; out.push({ kind: k === n - 1 && last ? last : kind, at: [Math.round(lerp(from[0], to[0], f)), Math.round(lerp(from[1], to[1], f))], yaw: yaw + (k % 2 ? turnBy : -turnBy) }); }
  return out;
}
/** Fighting positions in a zone: sandbag lines (3 bags, a scrap wall at one end) on a ring at `reach` of its middle, each facing out along
 *  the angle it stands at; angles chosen between the ways that meet there. */
function positions(z, reach, angles) {
  const items = [];
  for (const a of angles) {
    const rad = (a * Math.PI) / 180, [cx, cy] = freeSpot([z.at[0] + reach * Math.cos(rad), z.at[1] + reach * Math.sin(rad)], 260), across = rad + Math.PI / 2;
    for (let k = -1; k <= 1; k++) items.push({ kind: "sandbags", at: [Math.round(cx + k * 66 * Math.cos(across)), Math.round(cy + k * 66 * Math.sin(across))], yaw: (across * 180) / Math.PI });
    items.push({ kind: "scrapwall", at: [Math.round(cx + 2.3 * 66 * Math.cos(across) - 40 * Math.cos(rad)), Math.round(cy + 2.3 * 66 * Math.sin(across) - 40 * Math.sin(rad))], yaw: (across * 180) / Math.PI + 60 });
  }
  return items;
}
const zoneOf = (l) => ZONES.find((z) => z.letter === l);
const fordW = CROSSINGS[1].at, bridgeW = CROSSINGS[3].at;
const stack0 = LANDMARKS[0].parts.stacks[0], hall0 = LANDMARKS[0].parts.halls[0], tower0 = LANDMARKS[1].parts.towers[0], house = LANDMARKS[3].parts.house;
const piecesHalf = [
  column("convoy_ford", "a supply column caught on the Foundry Road short of Furnace Ford: hulls on both shoulders give the middle road cover without closing it", "spine", 2,
    [["truck_wreck", 0.18, 1, 8, 2], ["tank_wreck", 0.36, -1, -12, 2], ["apc_wreck", 0.55, 1, 20, 0], ["truck_wreck", 0.72, -1, -30, 0], ["tank_wreck", 0.88, 1, 4, 1]]),
  cluster("cinderford_assault", "an assault that died at Cinderford West: a tank nosed down the south bank, an APC on its side, a burnt truck; cover facing the crossing",
    plus(fordW, [-900, -1250]), [["tank_wreck", 0, 0, 80, 0, 2], ["apc_wreck", 420, -260, 120, 90, 0], ["truck_wreck", -460, -340, 40, 0, 1]]),
  cluster("bridge_guard", "the West Rail Bridge's last defence: two tanks dug in by its south end, the road between them still open",
    plus(bridgeW, [0, -1150]), [["tank_wreck", -620, -120, 95, 0], ["tank_wreck", 600, 160, 70, 0]]),
  { id: "checkpoint_pumpworks", kind: "barrier_chicane", why: "the MSR's checkpoint on the Foundry Road into Pumpworks: two barrier rows from alternate shoulders, vehicles weave through",
    items: [...rowAcross("spine", 0, 0.78, 1, 4, "barrier", 100), ...rowAcross("spine", 0, 0.88, -1, 4, "barrier", 100)] },
  { id: "traps_coolers", kind: "barrier_line", why: "tank traps along the West Haul Road's outer shoulder past Cooling Towers: vehicles kept on the road, infantry slip between them",
    items: shoulder("lane_w", 3, 0.62, 0.95, -1, 10, "hedgehog") },
  { id: "fallen_stack", kind: "collapsed", why: "the west stack's crown fell north-west: the shaft lies 1,000 long across Furnace Nine's north-west quarter, its broken crown at the end, slabs at its foot",
    items: [{ kind: "beam", from: plus(stack0, [-180, 120]), to: plus(stack0, [-1050, 540]), w: 240, h: 240 }, { kind: "stackcrown", at: plus(stack0, [-1200, 620]), yaw: 26, roll: 0 },
      { kind: "slab_b", at: plus(stack0, [-300, -180]), yaw: 70, roll: 18 }, { kind: "slab_a", at: plus(stack0, [-120, 300]), yaw: 140, roll: 12 }] },
  { id: "hall_slabs", kind: "collapsed", why: "the south-west blast hall's wall leaning out in slabs: low cover between the hall and the Furnace Vent South pad",
    items: [0, 1, 2].map((k) => ({ kind: k % 2 ? "slab_b" : "slab_a", at: plus(hall0, [260 + k * 170, 330 - k * 40]), yaw: 20 + k * 12, roll: 55 + k * 5 })) },
  { id: "tower_shell", kind: "collapsed", why: "the burst cooling tower's shell: four curved pieces round its foot, one fallen, cover between the tower and Cooling Pond Well",
    items: [0, 1, 2, 3].map((k) => { const [tx, ty, tr] = tower0, a = -2.4 + k * 0.5; return { kind: "towershell", at: freeSpot([Math.round(tx + (tr + 160 + 60 * k) * Math.cos(a)), Math.round(ty + (tr + 160 + 60 * k) * Math.sin(a))], 180), yaw: (a * 180) / Math.PI, roll: k === 3 ? 80 : 0 }; }) },
  { id: "pipe_rack", kind: "collapsed", why: "the Pumpworks pipe rack down: three pipe runs lying in a fan west of the pump house, cover on the zone's west side",
    items: [0, 1, 2].flatMap((k) => run("pipe", [house[0] - 240, house[1] + 120 - k * 150], [house[0] - 1100, house[1] + 380 - k * 330], "pipe_broken", 4)) },
  { id: "cover_B", kind: "cover", why: "fighting positions at the Slag Heaps, facing the ford road, the link to Furnace Nine and the Cooling Towers road", items: positions(zoneOf("B"), 760, [20, 150, 250]) },
  { id: "cover_C", kind: "cover", why: "fighting positions at Cooling Towers, facing the haul road both ways and the Slag Heaps link", items: positions(zoneOf("C"), 720, [0, 120, 230]) },
  { id: "cover_D", kind: "cover", why: "fighting positions at Pumpworks, facing the Foundry Road, the ford link and the haul-road link", items: positions(zoneOf("D"), 760, [190, 300, 60]) },
  { id: "cover_E", kind: "cover", why: "fighting positions on Furnace Nine's south bank, facing the ford and the Foundry Road's approach", items: positions(zoneOf("E"), 1000, [200, 330]) },
  column("haul_ambush", "a supply run ambushed where the West Haul Road climbs out of the south-west: the lead truck stopped on the shoulder, its escort buggy flung off the road, the last truck slewed across the other shoulder (the lane between them open)", "lane_w", 1,
    [["truck_wreck", 0.34, 1, 12, 2], ["buggy_wreck", 0.45, -1.9, -64, 0], ["truck_wreck", 0.57, -1, -24, 0]]),
  { id: "channel_wreck", kind: "wreck_cluster", why: "a truck blown off the West Rail Bridge in the air strikes (bridge_strikes): it lies nose down in the channel's bed under the bridge's east side, the bed's way past it open along the north wall", scorch: 0,
    items: [{ kind: "truck_wreck", at: [CROSSINGS[3].x + 620, Math.round(riverY(CROSSINGS[3].x + 620) - 150)], yaw: (Math.atan2(riverY(CROSSINGS[3].x + 700) - riverY(CROSSINGS[3].x + 540), 160) * 180) / Math.PI + 168, pitch: 0, roll: 8, skin: 2, bed: true }] },
  cluster("battery_pumpworks", "the MSR's guns behind Pumpworks, caught by the counter-battery fire (pumpworks_shelling): two self-propelled guns burnt out at the craters' rims, still laid on the north",
    plus(ZA.D, [-2000, 500]), [["arty_wreck", -900, 300, 78, 0, 2], ["arty_wreck", -1300, -300, 96, 0, 0]]),
];
/** The relay blockhouse's west wall (the side towards the mast) blown out in slabs. */
function blockSlabs(n) {
  const { blockhouse: [bx, by], blockhouseYaw: y } = LANDMARKS[2].parts, a = (y * Math.PI) / 180;
  return [[-330, -120, 10], [-360, 80, 70], [-560, -40, 140], [-520, 170, 40]].slice(0, n).map(([p, q, turn], k) => ({ kind: k % 2 ? "slab_b" : "slab_a", at: [Math.round(bx + p * Math.cos(a) - q * Math.sin(a)), Math.round(by + p * Math.sin(a) + q * Math.cos(a))], yaw: y + turn, roll: 20 + 15 * k }));
}
const turn = (it) => ({ ...it, at: it.at && mirror(it.at), from: it.from && mirror(it.from), to: it.to && mirror(it.to), yaw: it.yaw === undefined ? undefined : it.yaw + 180, skin: it.skin === 2 ? 3 : it.skin });
/** A partner dressed for its own zone: the same footprint of cover, other wreckage. */
const DRESS = {
  tower_shell: (p) => {
    const [mx, my] = LANDMARKS[2].parts.mast, items = p.items.map(turn);
    return { id: "fallen_mast", why: "the relay mast's top section fell across the zone's foot: three lattice girders end to end, and the blockhouse's wall in slabs where the tower shell lies opposite",
      items: [...run("girder", [mx - 150, my + 150], [mx - 1050, my + 950]).map((it, k) => (k === 1 ? { ...it, kind: "girder_twisted" } : it)), ...blockSlabs(items.length)] };
  },
  pipe_rack: (p) => {
    const lines = [0, 1, 2].map((k) => [[house[0] - 240, house[1] + 120 - k * 150], [house[0] - 1100, house[1] + 380 - k * 330]].map(mirror));
    return { id: "derailed_cars", why: "an ore train derailed in the yard: three strings of tipped ore cars where the pipes lie opposite, cover on the zone's east side",
      items: lines.flatMap(([a, b]) => run("orecar", a, b).filter((_, k) => k % 2 === 0).map((it, k) => ({ ...it, yaw: it.yaw + (k % 2 ? 12 : -8) }))) };
  },
};
export const SETPIECES = [...piecesHalf, ...piecesHalf.map((p) => (DRESS[p.id] ? { ...p, ...DRESS[p.id](p) } : { ...p, id: `${p.id}_n`, items: p.items.map(turn) }))].map((p) => ({ ...p, at: p.items[0].at ?? p.items[0].from }));

// ---- getting there: forward spawns, transport and landing ------------------------------------------------------------------------------
/** Where a side's forward spawns make sense (the mode's respawn radios and APCs, docs/STRATEGY.txt 11): off the way at a junction where its
 *  lane meets another, a vehicle drives up, and the next zones are a short run; each half's, then the other side's turned half round. */
const forwardHalf = [
  { id: "fwd_west", where: K([-7400, -3400]), why: "where the West Haul Road meets the south link: Cooling Towers and Cinderford West both within 9,000" },
  { id: "fwd_rear_pumpworks", where: plus(onRoad("spine", 0, 0.45).at, [900, -300]), why: "behind Pumpworks on the Foundry Road: the first stop out of the base, out of sight of the middle" },
  { id: "fwd_middle", where: K([-1300, -2200]), why: "where the Foundry Road meets the middle link: Furnace Nine 6,800 away, Slick Vent's ground beside" },
  { id: "fwd_east", where: K([5600, -5000]), why: "the East Haul Road's bend: Relay Mast and The Tailings both within 9,000" },
];
const forwardFound = forwardHalf.map((f) => ({ ...f, team: 1, at: freeSpot(f.where, 420), uses: ["apc", "radio"] }));
/** The third side's (Ashgate Post), then the fourth's turned half round: by its own gates and where its lanes meet the next. */
const westHalf = [
  { id: "fwd3_gate", where: [-17500, 9900], why: "where its front way meets the West Haul Road: the first stop out of the base, Cooling Towers 4,000 away" },
  { id: "fwd3_south", where: [-20400, 700], why: "where its south way meets the West Haul Road: Cooling Towers and The Slag Heaps both within 9,000" },
  { id: "fwd3_middle", where: [-7000, 5900], why: "on the middle link: The Slag Heaps 7,100 and Furnace Nine 9,000 away" },
  { id: "fwd3_north", where: [-12300, 17600], why: "where its north way meets the West Haul Road on the way to Camp Rustgate, before the Rustgate Spur" },
];
const westFound = westHalf.map((f) => ({ ...f, team: 3, at: freeSpot(f.where, 420), uses: ["apc", "radio"] }));
export const FORWARD = [...forwardFound, ...forwardFound.map((f) => ({ ...f, id: `${f.id}_n`, team: 2, where: mirror(f.where), at: mirror(f.at) })),
  ...westFound, ...westFound.map((f) => ({ ...f, id: f.id.replace("fwd3", "fwd4"), team: 4, where: mirror(f.where), at: mirror(f.at) }))];
/** A helicopter's place to set down: in each field zone, the flattest open 512 square clear of the set pieces and the pads; the halves turned
 *  half round. And a helipad on each base's plateau (BASES helipad). */
function landingIn(z) {
  let best = null;
  for (let d = 300; d <= z.r * 0.95; d += 64) for (let k = 0; k < 32; k++) {
    const a = (k * Math.PI) / 16, x = Math.round(z.at[0] + d * Math.cos(a)), y = Math.round(z.at[1] + d * Math.sin(a));
    if (ROADS.some((q) => toLine(q.at, x, y).d < q.half + 200) || NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r + 380)) continue;
    if (riverDist(x, y) < riverBank(x).half + riverBank(x).bank + 160) continue;
    if (SETPIECES.some((p) => p.items.some((it) => { const q = it.at ?? it.from; return Math.hypot(x - q[0], y - q[1]) < 380; }))) continue;
    if (LANDMARKS.some((l) => Object.values(l.parts).flat().some((q) => Array.isArray(q) && typeof q[0] === "number" && Math.hypot(x - q[0], y - q[1]) < (q[2] ?? 150) + 320))) continue;
    if (ruinNear(x, y, 352) || ruinNear(-x, -y, 352)) continue; // no part of a ruin over the square or its partner, on the ground or over it
    let lo = 1e9, hi = -1e9;
    for (const [dx, dy] of [[-256, -256], [256, -256], [256, 256], [-256, 256], [0, 0]]) { const h = land(x + dx, y + dy); lo = Math.min(lo, h); hi = Math.max(hi, h); }
    const score = hi - lo + d * 0.02;
    if (!best || score < best.score) best = { at: [x, y], score, rise: Math.round(hi - lo) };
  }
  return best;
}
let ruinPoints = null;
/** Whether any corner of a ruin's part stands within `r` of (x, y) (a square, seen from above). */
function ruinNear(x, y, r) {
  if (!ruinPoints) { ruinPoints = new Map(); for (const p of ruins().parts) if (!p.walk) for (const [px, py] of p.pts) { const k = `${Math.floor(px / 1024)},${Math.floor(py / 1024)}`; if (!ruinPoints.has(k)) ruinPoints.set(k, []); ruinPoints.get(k).push([px, py]); } }
  for (let i = Math.floor((x - r) / 1024); i <= Math.floor((x + r) / 1024); i++) for (let j = Math.floor((y - r) / 1024); j <= Math.floor((y + r) / 1024); j++) for (const [px, py] of ruinPoints.get(`${i},${j}`) ?? []) if (Math.abs(px - x) < r && Math.abs(py - y) < r) return true;
  return false;
}
const partnerZ = { B: "H", C: "G", D: "F", E: "E" };
let landed = null;
/** The landing places, worked out once (they read the ground, which is made further down). */
export function landings() {
  if (landed) return landed;
  const lzHalf = ["B", "C", "D", "E"].map((l) => { const q = landingIn(zoneOf(l)); if (!q) throw new Error(`no landing place in zone ${l}: the ways, pads, ruins and set pieces leave no level 512 square`); return { zone: l, ...q }; });
  return (landed = [...lzHalf.map((q) => ({ id: `lz_${q.zone.toLowerCase()}`, zone: q.zone, at: q.at, rise: q.rise })), ...lzHalf.map((q) => ({ id: `lz_${partnerZ[q.zone].toLowerCase()}${q.zone === "E" ? "_n" : ""}`, zone: partnerZ[q.zone], at: mirror(q.at), rise: q.rise }))]);
}

/** Mutant nests (info_ms_hold, docs/STRATEGY.txt 20.2: 3 to 6, in the field, never in a base zone): between two linked field zones, as far
 *  from the ways as the ground between them allows (searched within 3,000 of the middle of the two), out of every zone and its margin. The
 *  half's three (B-C, C-D, D-H), then the other side's turned half round (H-G, G-F, F-B). */
export const ZONE_MARGIN = { field: 1500, base: 3000 };
const outOfZones = (x, y, extra = 0) => ZONES.every((z) => Math.hypot(x - z.at[0], y - z.at[1]) > z.r + (z.base ? ZONE_MARGIN.base : ZONE_MARGIN.field) + extra);
function nestBetween(a, b) {
  const m = [(zoneOf(a).at[0] + zoneOf(b).at[0]) / 2, (zoneOf(a).at[1] + zoneOf(b).at[1]) / 2];
  let best = null;
  for (let d = 0; d <= 3000; d += 128) for (let k = 0; k < (d ? 24 : 1); k++) {
    const x = Math.round(m[0] + d * Math.cos((k * Math.PI) / 12)), y = Math.round(m[1] + d * Math.sin((k * Math.PI) / 12));
    if (!outOfZones(x, y) || !clearOf(x, y, 200)) continue;
    const road = Math.min(...ROADS.map((q) => toLine(q.at, x, y).d - q.half)), score = Math.min(road, 2500) - d * 0.2;
    if (!best || score > best.score) best = { at: [x, y], road: Math.round(road), score };
  }
  return { between: `${a}-${b}`, ...best };
}
const nests = [nestBetween("B", "C"), nestBetween("C", "D"), nestBetween("D", "H")], partnerOf = { B: "H", C: "G", D: "F", H: "B", G: "C", F: "D" };
export const NESTS = [...nests, ...nests.map((q) => ({ ...q, between: q.between.split("-").map((l) => partnerOf[l]).join("-"), at: mirror(q.at) }))].map((q, k) => ({ id: `st_nest_${k + 1}`, ...q, r: 640 }));

// ---- the ground --------------------------------------------------------------------------------------------------------------------------
/** The nearest point of a line of points: its distance, which segment, and how far along it (0..1). */
function toLine(pts, x, y) {
  let best = { d: 1e9, i: 0, t: 0 };
  for (let i = 0; i + 1 < pts.length; i++) {
    const [ax, ay] = pts[i], [bx, by] = pts[i + 1], dx = bx - ax, dy = by - ay, t = clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy || 1)), d = Math.hypot(x - ax - t * dx, y - ay - t * dy);
    if (d < best.d) best = { d, i, t };
  }
  return best;
}
/** Point-symmetric: the mean of a field and the same field turned half round. */
const sym = (f) => (x, y) => 0.5 * (f(x, y) + f(-x, -y));
const roll = sym((x, y) => fbm(x / 12600, y / 12600, 3, 4) * 460 + fbm(x / 3600, y / 3600, 7, 3) * 140);
const rimNoise = sym((x, y) => fbm(x / 4000, y / 4000, 21, 4));
const rimEdge = sym((x, y) => fbm(x / 6000, y / 6000, 31, 3));
const crestNoise = sym((x, y) => fbm(x / 900, y / 900, 41, 3));
const rimAt = (x, y) => Math.pow(Math.abs(x) ** RIM.power + Math.abs(y) ** RIM.power, 1 / RIM.power);
const rimE = (x, y) => rimAt(x, y) + RIM.ragged * rimEdge(x, y);
const pit = (d, r, deep, lip) => { const t = d / r; return t < 1 ? -deep * (1 - smooth(0.4, 1, t)) + lip * smooth(0.7, 1, t) : lip * Math.exp(-(t - 1) * 4); };

/** The ground before the ways and the river: the valley's rolls, the rim, the ridges, the mounds, the bases' plateaus, craters and pools. */
function natural(x, y) {
  let z = roll(x, y);
  const e = rimE(x, y);
  z += 380 * smooth(6800, RIM.from, e) ** 1.5; // the valley's floor rises gently to the foot of its walls
  z += smooth(RIM.from, RIM.to, e) * (RIM.high + 1000 * rimNoise(x, y));
  z = lerp(z, RIM.cap, smooth(RIM.to, RIM.to + 1500, e));
  for (const g of RIDGES) {
    const { d } = toLine(g.at, x, y), t = d / g.half;
    if (t < 1) z += g.high * (0.82 + 0.3 * crestNoise(x, y)) * (1 - smooth(0, 1, t));
  }
  for (const [mx, my, r, h] of MOUNDS) { const t = Math.hypot(x - mx, y - my) / r; if (t < 1) z += h * (1 - smooth(0, 1, t)); }
  for (const [cx, cy, r, deep] of CRATERS) { const d = Math.hypot(x - cx, y - cy); if (d < r * 2.4) z += pit(d, r, deep, deep * 0.3); }
  for (const b of BASES) { const d = rectFar(b.rect, x, y); if (d < 260) z = Math.max(z, lerp(b.z, z, smooth(0, 224, d))); }
  return z;
}
const poolFloor = new Map();
/** A pool's floor: `deep` under the ground at its middle, on a whole step. The liquid's top is `fill` over it. */
export function poolLevel(p) {
  if (!poolFloor.has(p.id)) poolFloor.set(p.id, Math.round((natural(p.at[0], p.at[1]) - p.deep) / 32) * 32);
  return poolFloor.get(p.id);
}
function pooled(x, y, z) {
  for (const p of POOLS) {
    const d = Math.hypot(x - p.at[0], y - p.at[1]);
    if (d < p.r * 1.6) z = Math.min(z, lerp(poolLevel(p), z, smooth(p.r * 0.75, p.r * 1.55, d)));
    if (p.bank && d < p.r * 1.4 + 1200) { // on a slope: where the ground falls away a bank holds the liquid, its crest `bank` over it, and runs out at 18 degrees
      const floor = poolLevel(p), crest = floor + p.fill + p.bank, out = d - p.r * 1.4;
      z = Math.max(z, out <= 0 ? lerp(floor, crest, smooth(p.r * 0.75, p.r * 1.2, d)) : crest - 0.32 * (out < 200 ? (out * out) / 400 : out - 100));
    }
  }
  return z;
}
/** A way's height at its points: given, or the ground's there before the ways. */
const roadZ = new Map();
function roadPoint(q, i) {
  const k = `${q.id}:${i}`;
  if (!roadZ.has(k) && q.join && i === q.at.length - 1) { const [id, s, t] = q.join, on = road(id); roadZ.set(k, lerp(roadPoint(on, s), roadPoint(on, s + 1), t)); }
  if (!roadZ.has(k)) { const [x, y, z] = q.at[i]; roadZ.set(k, z ?? Math.round(pooled(x, y, natural(x, y)) / 32) * 32); }
  return roadZ.get(k);
}
const ROAD_BLEND = 640;
const nodePad = new Map();

/** The ground's height at (x, y), as smooth as the maths make it; `ground` is what the map is built from. */
export function land(x, y) {
  let z = pooled(x, y, natural(x, y));
  // the ways, graded
  for (const q of ROADS) {
    const n = toLine(q.at, x, y), end = (n.i === 0 && n.t === 0) || (n.i === q.at.length - 2 && n.t === 1);
    if (n.d > q.half + ROAD_BLEND || end) continue; // past its ends a way stops: the way it joins takes over
    const rz = lerp(roadPoint(q, n.i), roadPoint(q, n.i + 1), n.t);
    z = lerp(rz, z, smooth(q.half, q.half + ROAD_BLEND, n.d));
  }
  // the river, cut into all of it: steep banks but at the crossings, and its gorge closing up into the rim at either end
  const { ford, half, bank } = riverBank(x);
  const cut = Math.min(z, lerp(lerp(RIVER.floor + 24 * riverWobble(x, 1), RIVER.ford, ford), z, smooth(half, half + bank, riverDist(x, y))));
  z = lerp(cut, z, smooth(RIM.from - 200, RIM.to + 300, Math.abs(x)));
  // the level ground: the plateaus' tops, and a pad round every node
  for (const b of BASES) if (rectFar(b.rect, x, y) <= 0) z = b.z;
  for (const n of NODES) {
    const d = Math.hypot(x - n.at[0], y - n.at[1]);
    if (d > n.r + 360) continue;
    if (!nodePad.has(n.id)) nodePad.set(n.id, Math.round(pooled(n.at[0], n.at[1], natural(n.at[0], n.at[1])) / 32) * 32);
    z = lerp(nodePad.get(n.id), z, smooth(n.r, n.r + 360, d));
  }
  return clamp(z, ZLO + 96, 4000);
}
/** How fine the ground must be at (x, y): 256 where the shape matters, 512 where it is shaped, 2,048 on open ground. */
export function detailAt(x, y) {
  const rb = riverBank(x);
  if (Math.abs(x) < RIM.to + 800 && riverDist(x, y) < rb.half + rb.bank + 200) return 256;
  for (const b of BASES) {
    const d = rectFar(b.rect, x, y), inside = d > 0 ? 1e9 : Math.min(x - b.rect[0], b.rect[2] - x, y - b.rect[1], b.rect[3] - y);
    if (d > 0 ? d < 520 : inside < 320) return 256;
  }
  for (const q of ROADS) if (q.kind === "ramp" && toLine(q.at, x, y).d < q.half + (q.fine ?? 760)) return 256;
  for (const p of POOLS) if (Math.hypot(x - p.at[0], y - p.at[1]) < p.r * 1.8) return 256;
  for (const [cx, cy, r] of CRATERS) if (Math.hypot(x - cx, y - cy) < r * 1.7) return 512;
  for (const [mx, my, r] of MOUNDS) if (Math.hypot(x - mx, y - my) < r * 1.3) return 256;
  for (const q of ROADS) if (toLine(q.at, x, y).d < q.half + 320) return 512; // the way and its shoulders; the blend beyond is gentle
  for (const g of RIDGES) if (toLine(g.at, x, y).d < g.half * 1.1) return 512;
  for (const n of NODES) if (Math.hypot(x - n.at[0], y - n.at[1]) < n.r + 480) return 512;
  for (const z of ZONES) if (!z.base && Math.hypot(x - z.at[0], y - z.at[1]) < z.r) return 512;
  return rimE(x, y) < RIM.from - 600 ? GRID.valley : GRID.base; // the valley's open ground at 1,024 (its regions' edges and its rolls finer), the rim at 2,048
}
/** Whether a cell (x0, y0, size) is split: sampled on a 5 x 5 net reaching 64 past its sides. */
function wantSplit(x0, y0, s) {
  for (let i = 0; i <= 4; i++) for (let j = 0; j <= 4; j++) if (detailAt(x0 - 64 + ((s + 128) * i) / 4, y0 - 64 + ((s + 128) * j) / 4) < s) return true;
  return false;
}
/** The ground as the map has it: `land` on the adaptive grid, to whole steps of 32 (kit.mjs adaptive: no cracks where sizes meet). */
export const ground = adaptive(land, { edge: EDGE, base: GRID.base, least: GRID.least, step: 32, want: wantSplit });

// ---- what the ground wears ---------------------------------------------------------------------------------------------------------------
/** The textures (textures.mjs draws them into h9rustwater.wad). The ground's: dust, rust sand, gravel, cracked mud, wet silt, ash,
 *  scorch, oil, cinders, ballast, and half-and-half pictures where two meet (dustsand, dustgrav, dustmud, mudsilt, scorchdust, oildust,
 *  cinderdust, sandgrav). */
export const TEX = { dust: "st_dust", ash: "st_ash", bed: "st_bed", rock: "st_rock", slag: "st_slag", sludge: "st_sludge", track: "st_track", pad: "st_pad", tailings: "st_tailings", rust: "st_rust", channel: "st_channel", toxic: "!st_toxic",
  mud: "st_mud", sand: "st_sand", gravel: "st_gravel", scorch: "st_scorch", oil: "st_oil", silt: "st_silt", cinder: "st_cinder", ballast: "st_ballast",
  dustsand: "st_dustsand", dustgrav: "st_dustgrav", dustmud: "st_dustmud", mudsilt: "st_mudsilt", scorchdust: "st_scorchdust", oildust: "st_oildust", cinderdust: "st_cinderdust", sandgrav: "st_sandgrav" };
/** Each texture's colour on the overview (export-map/st_overview.mjs) and the plan pictures: its mean, brightened. */
const MEAN = { st_dust: [112, 102, 87], st_ash: [74, 70, 65], st_bed: [135, 125, 104], st_rock: [94, 82, 72], st_slag: [64, 50, 42], st_sludge: [87, 106, 36], st_track: [106, 99, 86], st_pad: [104, 102, 97], st_tailings: [153, 148, 131], st_rust: [103, 69, 51], st_channel: [121, 114, 106],
  st_mud: [101, 82, 64], st_sand: [139, 97, 70], st_gravel: [102, 89, 78], st_scorch: [47, 42, 39], st_oil: [77, 70, 61], st_silt: [85, 76, 66], st_cinder: [50, 43, 40], st_ballast: [110, 104, 96],
  st_dustsand: [125, 100, 80], st_dustgrav: [108, 96, 83], st_dustmud: [108, 93, 77], st_mudsilt: [94, 79, 65], st_scorchdust: [83, 75, 66], st_oildust: [98, 89, 76], st_cinderdust: [84, 76, 66], st_sandgrav: [122, 93, 74] };
export const OVERVIEW = {
  colors: Object.fromEntries(Object.entries(MEAN).map(([k, c]) => [k, c.map((v) => Math.min(255, Math.round(v * 1.65)))])), water: [160, 44, 28],
  /** The ruins from above (landmarks.mjs), for the overview: concrete pale, iron and brick dark, the rail beds as ballast. */
  marks: () => ruins().parts.map((p) => ({ pts: p.pts.map(([x, y]) => [x, y]), color: p.walk ? [150, 142, 130] : /st_conc|st_pad/.test(p.tex?.name ?? p.tex?.sides?.name ?? "") ? [196, 188, 174] : /st_brick/.test(p.tex?.name ?? "") ? [128, 74, 56] : [74, 64, 58], alpha: p.walk ? 0.7 : 0.9 })),
};
/** The ground's regions, as fields over the valley (point-symmetric, as the ground is): the plains of rust sand and of gravel, the
 *  hollows of cracked mud, and a fine wobble for the edges between. */
const plains = sym((x, y) => fbm(x / 7400, y / 7400, 81, 3)), hollows = sym((x, y) => fbm(x / 4300, y / 4300, 91, 3)), wobble = sym((x, y) => fbm(x / 900, y / 900, 101, 2));
/** What each field zone's yard is: its own ground inside 0.75 of its reach, half and half out to 1.1. */
const ZONE_WEAR = { B: [TEX.cinder, TEX.cinderdust], C: [TEX.mudsilt, TEX.dustmud], D: [TEX.oildust, TEX.dustmud], E: [TEX.cinderdust, TEX.scorchdust], F: [TEX.dustgrav, TEX.dustgrav], G: [TEX.gravel, TEX.dustgrav], H: [TEX.silt, TEX.mudsilt] };
const railLine = () => LANDMARKS.find((l) => l.id === "railhead").parts.rail;
/** Which texture the ground wears at (x, y), the slope given by the face's normal's z (1 level, 0 a wall). Ash and scorch only where
 *  something burned (in and round the craters, round the burnt wrecks); oil round the wellheads; silt and mud along the river; each
 *  zone's yard its own; the open valley in plains of dust, rust sand and gravel with mud in its hollows, scree at the rim's foot. */
export function surface(x, y, up) {
  if (up < 0.74) return rimE(x, y) > RIM.from + 300 ? TEX.slag : TEX.rock;
  if (BASES.some((b) => rectFar(b.rect, x, y) <= 0) || NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r)) return TEX.pad;
  const w = wobble(x, y);
  for (const p of POOLS) { const d = Math.hypot(x - p.at[0], y - p.at[1]) / p.r; if (d < 0.95) return TEX.sludge; if (d < 1.3 + 0.2 * w) return TEX.mud; }
  const rd = riverDist(x, y), inside = Math.abs(x) < RIM.to;
  if (rd < RIVER.half + 40 && inside) return sym((px, py) => fbm(px / 650, py / 650, 71, 3))(x, y) > 0.3 ? TEX.rust : TEX.bed; // the runoff's red puddles
  for (const [cx, cy, r] of CRATERS) { const d = Math.hypot(x - cx, y - cy) / r; if (d < 1.05) return TEX.ash; if (d < 1.5 + 0.3 * w) return TEX.scorch; if (d < 2.1 + 0.3 * w) return TEX.scorchdust; }
  let way = 1e9;
  for (const q of ROADS) { const d = toLine(q.at, x, y).d - q.half; if (d < -24) return TEX.track; way = Math.min(way, d); }
  if (inside) { const rb = riverBank(x), d = rd - rb.half; if (d < 260 + rb.bank * 0.5 + 160 * w) return TEX.silt; if (d < 700 + rb.bank * 0.7 + 260 * w) return TEX.mudsilt; }
  for (const [mx, my, r] of MOUNDS) { const d = Math.hypot(x - mx, y - my) / r; if (d < 1.05) return x < 0 ? TEX.slag : TEX.tailings; if (d < 1.45 + 0.3 * w) return x < 0 ? TEX.cinder : TEX.silt; }
  for (const p of SETPIECES) if (p.scorch) for (const it of p.items) { const d = Math.hypot(x - it.at[0], y - it.at[1]); if (d < p.scorch * (0.36 + 0.08 * w)) return TEX.scorch; if (d < p.scorch * (0.62 + 0.1 * w)) return TEX.scorchdust; }
  for (const n of NODES) { const d = Math.hypot(x - n.at[0], y - n.at[1]) - n.r; if (d < 240 + 120 * w) return TEX.oil; if (d < 720 + 260 * w) return TEX.oildust; }
  if (way < 140 + 80 * w) return TEX.dustgrav; // the ways' shoulders, gravel thrown off them
  for (const z of ZONES) {
    if (z.base || !ZONE_WEAR[z.letter]) continue;
    const d = Math.hypot(x - z.at[0], y - z.at[1]) / z.r;
    if (z.letter === "F") { const [a, b] = railLine(); if (toLine([a, b], x, y).d < 300 + 60 * w && d < 1.9) return TEX.ballast; }
    if (d < 0.75 + 0.12 * w) return ZONE_WEAR[z.letter][0];
    if (d < 1.1 + 0.12 * w) return ZONE_WEAR[z.letter][1];
  }
  const e = rimE(x, y);
  if (e > RIM.from + 350) return TEX.rock;
  if (e > RIM.from - 900 + 300 * w) return TEX.gravel;
  if (e > RIM.from - 1800 + 300 * w) return TEX.dustgrav;
  const m = plains(x, y) + 0.12 * w, h = hollows(x, y) + 0.1 * w;
  if (h > 0.3) return h > 0.4 ? TEX.mud : TEX.dustmud;
  if (m > 0.22) return m > 0.32 ? TEX.sand : TEX.dustsand;
  if (m < -0.22) return m < -0.32 ? TEX.gravel : TEX.dustgrav;
  return TEX.dust;
}

// ---- the channel ------------------------------------------------------------------------------------------------------------------------
/** The river's concrete channel: a wall along each edge of the bed, `thick` (set `inset` into the bed, so that it hides where the ground's
 *  grid smears the bank's foot), standing `parapet` over the highest ground of the bank behind it, so that nobody climbs out of the bed, or
 *  drops into it, but at a ford, a gully or under a bridge's deck. The walls run along the river in pieces `step` long (in x) as far as `end`
 *  either way, where the river once came out of the rim through a culvert: a headwall closes the channel there (beyond it the bed climbs
 *  into the rock). `gap`: how much of a gully's reach is left open (walkable banks). */
export const CHANNEL = { thick: 160, inset: 48, parapet: 96, step: 384, gap: 0.55, foot: RIVER.floor - 64, end: 23808 };
/** Whether the channel is walled at x (both sides alike). */
export function walledAt(x) {
  if (Math.abs(x) > CHANNEL.end) return false;
  if (crossing(x, "ford") > 0.01) return false;
  return !CROSSINGS.some((c) => c.kind === "gully" && Math.abs(x - c.x) < c.wide * CHANNEL.gap);
}
/** The bridges' decks over the channel, by x: a wall under one stops at its underside (the deck and its rails close the gap). */
export const DECKS = CROSSINGS.filter((c) => c.kind === "bridge").map((c) => ({ x0: c.x - 352, x1: c.x + 352, at: c.at, reach: RIVER.half + 360 }));
/** The walls as pieces: { side (-1 south, 1 north), corners [[x, y] x 4] (the bed's edge, then the bank's), z0, z1 }. */
export function channelWalls() {
  const out = [], { thick, parapet, step } = CHANNEL;
  const edge = (x, side, d) => { const k = riverSlope(x), l = Math.hypot(1, k); return [Math.round(x - (side * d * k) / l), Math.round(riverY(x) + (side * d) / l)]; };
  // the pieces' ends: every `step`, and the edges of the bridges' decks, so that a piece is all under a deck or all out of it
  const cuts = new Set(); for (let x = -CHANNEL.end; x <= CHANNEL.end; x += step) cuts.add(x);
  for (const q of DECKS) { cuts.add(q.x0); cuts.add(q.x1); }
  const xs = [...cuts].sort((p, q) => p - q);
  for (let k = 0; k + 1 < xs.length; k++) {
    const x = xs[k], x1 = xs[k + 1];
    if (!walledAt(x) || !walledAt(x1) || !walledAt((x + x1) / 2)) continue;
    for (const side of [-1, 1]) {
      const h0 = riverBank(x).half, h1 = riverBank(x1).half;
      const i = CHANNEL.inset, corners = [edge(x, side, h0 - i), edge(x1, side, h1 - i), edge(x1, side, h1 - i + thick), edge(x, side, h0 - i + thick)];
      let top = -1e9;
      for (let f = 0; f <= 1; f += 0.25) for (let d = 0; d <= 384; d += 32) { const px = x + (x1 - x) * f, [qx, qy] = edge(px, side, riverBank(px).half + d); top = Math.max(top, ground(qx, qy)); }
      for (const [qx, qy] of corners) top = Math.max(top, ground(qx, qy));
      let z1 = Math.ceil((top + parapet) / 8) * 8;
      const deck = DECKS.find((q) => x >= q.x0 && x1 <= q.x1);
      if (deck) z1 = Math.min(z1, Math.round(Math.min(ground(deck.at[0], deck.at[1] - deck.reach), ground(deck.at[0], deck.at[1] + deck.reach))) - 40);
      out.push({ side, corners: side < 0 ? corners : corners.reverse(), z0: CHANNEL.foot, z1, deck: !!deck });
    }
  }
  // the headwalls: across the channel at either end, 128 thick, from wall to wall
  for (const x of [-CHANNEL.end, CHANNEL.end - 128]) {
    const h = riverBank(x).half - CHANNEL.inset + thick, corners = [edge(x, -1, h), edge(x + 128, -1, h), edge(x + 128, 1, h), edge(x, 1, h)];
    let top = -1e9;
    for (const side of [-1, 1]) for (let d = 0; d <= 256; d += 32) { const [qx, qy] = edge(x, side, h + d); top = Math.max(top, ground(qx, qy)); }
    out.push({ side: 0, corners, z0: CHANNEL.foot, z1: Math.ceil((top + parapet) / 8) * 8 });
  }
  return out;
}

// ---- spawns ------------------------------------------------------------------------------------------------------------------------------
/** The first spawns of a side: 64 on its yard, 8 by 8, 128 apart (a player is 32 across), facing the enemy. Points on the ground. */
export function spawnSpots(team) {
  const b = BASES.find((q) => q.team === team), out = [];
  for (let i = 0; i < 8; i++) for (let j = 0; j < 8; j++) {
    const x = b.yard[0] + (i - 3.5) * 128, y = b.yard[1] + (j - 3.5) * 128;
    out.push({ team, at: [x, y, b.z], yaw: b.yaw });
  }
  return out;
}

/** A zone's height window (info_st_zone "height"): how far up or down from its middle's ground its ground reaches, rounded up to 64,
 *  192 at least (the mode's default). A base zone keeps 192: only its plateau counts. */
export function zoneHeight(q) {
  if (q.base) return 192;
  const z0 = ground(q.at[0], q.at[1]);
  let most = 0;
  for (let d = 64; d <= q.r; d += 64) for (let k = 0; k < 24; k++) most = Math.max(most, Math.abs(ground(q.at[0] + d * Math.cos((k * Math.PI) / 12), q.at[1] + d * Math.sin((k * Math.PI) / 12)) - z0));
  return Math.max(192, Math.ceil((most + 72) / 64) * 64);
}
/** Everything a picture or a config wants, with the heights filled in. */
export function layout() {
  const z = (p) => Math.round(ground(p[0], p[1]));
  return {
    name: NAME, title: TITLE, scale: SCALE, haze: HAZE, weather: WEATHER, edge: EDGE, clip: CLIP, rim: RIM, skyTop: SKY_TOP, maxRange: MAXRANGE, airFloor: AIR_FLOOR,
    bases: BASES.map((b) => ({ ...b, hqZ: b.z, spawns: spawnSpots(b.team).length })),
    zones: ZONES.map((q) => ({ ...q, z: z(q.at), height: zoneHeight(q) })), nodes: NODES.map((n) => ({ ...n, z: z(n.at) })),
    roads: ROADS.map((q) => ({ ...q, at: q.at.map((p, i) => [p[0], p[1], roadPoint(q, i)]) })), crossings: CROSSINGS.map((c) => ({ ...c, z: z(c.at) })),
    ridges: RIDGES, pools: POOLS.map((p) => ({ ...p, z: poolLevel(p) })), craters: CRATERS, craterFields: CRATER_FIELDS, mounds: MOUNDS, landmarks: LANDMARKS,
    setpieces: SETPIECES, forward: FORWARD, landings: landings(), nests: NESTS, links: LINKS, channel: channelWalls(),
    river: { ...RIVER, line: Array.from({ length: 161 }, (_, k) => { const x = -EDGE + (k * 2 * EDGE) / 160; return [Math.round(x), Math.round(riverY(x))]; }) },
  };
}
