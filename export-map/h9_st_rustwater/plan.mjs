// RUSTWATER (h9_st_rustwater): the first battlefield of the Strategy mode, as data. Every place, size and height lives here, for build.mjs (the
// geometry), the layout picture, and later the mode's own files (configs/strategy/<map>.ini), the spawns, the bots' waypoints and the mutants'
// nets. Nothing here needs SMAK: a plugin's tool or a test can import it as it is.
//
// THE PLACE. The valley the Havoc Nine foundries drained and burned: twenty kilometres of ash, slag and dead plant between two walls of rock.
// Across it runs the Rustwater, the river the foundries canalised to cool their furnaces and then filled with their rust-red runoff; it is
// dry now but for a red trickle and stained pools along its concrete channel. The Middle Sea Republic holds Firebase Halcyon on its plateau
// at the south end; the Insurrection holds Camp Rustgate on the plateau at the north end. What the war is for is the black seep under the
// ash: ten wellheads where a refinery can still draw crude, and the ruins round the old foundry, Furnace Nine, astride the channel's middle ford.
//
// x east, y north, z up, in map units. The valley floor lies near z 0. The map is POINT-SYMMETRIC: turned half round about (0, 0) every
// base, zone, node, route, ridge, pool and crater lands on its partner, and the ground's rolls are the mean of the two, so neither side
// has the better ground. Only the dressing differs (a pair of zones is the same ground in other ruins).
import { clamp, dice, fbm, lerp, meshed, smooth } from "./kit.mjs";

export const NAME = "h9_st_rustwater";
export const TITLE = "Rustwater";
/** The map's square, +-EDGE; the valley's floor ends at RIM.from and the rock wall stands from there; nobody goes past CLIP. */
export const EDGE = 11264, CELL = 256, ZLO = -1024, SKY_TOP = 6144, CLIP = 10240;
/** Draw distance (worldspawn MaxRange). The valley's diagonal is ~25,700; the far rim fades into the dust haze before that. */
export const MAXRANGE = 24576;
/** The rock round the valley: a rounded square (superellipse, `power`) made ragged by noise (`ragged` units in and out), rising from `from` to `to`, `high` over the floor. */
export const RIM = { from: 9000, to: 10500, high: 1700, power: 4, ragged: 950, cap: 2304 };
/** The air (docs/WEATHER.txt). HAZE: the map's own dust haze, always (a ts_fog: linear from `near` to `far`, colour 0 to 1), so the far rim
 *  fades before MaxRange: 27 in 100 at 10,000, 55 at 16,000, all of it by 26,000. WEATHER: the worldspawn's h9_weather words: sandstorms
 *  come and go by themselves (h9_weather.sma Wx_Sand), clear or hazy with sand between them; no rain or snow on this map. */
export const HAZE = { near: 4000, far: 26000, color: [0.55, 0.47, 0.39] };
export const WEATHER = "sandstorm";
/** Behind its crest the rim is a level table at `cap` (nobody stands there; level ground costs a brush where slopes cost hundreds). */
/** Helicopters later: nothing built may stand above this (the rim's crests reach about 2,600; the sky is at SKY_TOP). */
export const AIR_FLOOR = 3200;

const mirror = ([x, y, ...rest]) => [-x, -y, ...rest];
const rectFar = (r, x, y) => Math.hypot(Math.max(r[0] - x, 0, x - r[2]), Math.max(r[1] - y, 0, y - r[3]));

// ---- the two sides --------------------------------------------------------------------------------------------------------------------
/** The bases (info_st_base): a plateau each, 3,584 x 3,072 (docs/STRATEGY.txt 20.3: a level build area at least 3,000 across), `z` over
 *  the floor, ringed by a cliff its three ramps cut through. hq: the command truck's start (the base's middle); barracks: the free start
 *  barracks [x, y, yaw]; yard: the middle of the first spawns (64 a side, spawnSpots); yaw: the way a side faces (towards the enemy). */
const msrBase = { team: 1, side: "msr", name: "Firebase Halcyon", faction: "Middle Sea Republic", rect: [-3328, -9472, 256, -6400], z: 576, hq: [-1536, -7552], barracks: [-512, -8064, 90], yard: [-1536, -8704], yaw: 90 };
export const BASES = [msrBase, { ...msrBase, team: 2, side: "ins", name: "Camp Rustgate", faction: "Insurrection", rect: [-256, 6400, 3328, 9472], hq: mirror(msrBase.hq), barracks: [512, 8064, 270], yard: mirror(msrBase.yard), yaw: 270 }];

// ---- the river -------------------------------------------------------------------------------------------------------------------------
/** The dry riverbed: its middle line y(x) (an odd function, so the map stays point-symmetric; nearly west-east where the middle way
 *  crosses it), its bed's half width and floor, and the floor at a ford (shallower, so the banks there are gentle). */
export const RIVER = { half: 320, floor: -352, ford: -192, a: [1150, 7600], b: [-260, 2300] };
export const riverY = (x) => RIVER.a[0] * Math.sin((Math.PI * x) / RIVER.a[1]) + RIVER.b[0] * Math.sin((Math.PI * x) / RIVER.b[1]);
const riverSlope = (x) => RIVER.a[0] * (Math.PI / RIVER.a[1]) * Math.cos((Math.PI * x) / RIVER.a[1]) + RIVER.b[0] * (Math.PI / RIVER.b[1]) * Math.cos((Math.PI * x) / RIVER.b[1]);
/** How far a point is from the river's middle line (near enough: the vertical distance over the line's slope). */
export const riverDist = (x, y) => Math.abs(y - riverY(x)) / Math.hypot(1, riverSlope(x));
/** Where the river is crossed. ford: both banks graded for tanks (the bed stays open to drive along); bridge: steep banks and a deck at
 *  bank level (build.mjs blocks it out); gully: banks a soldier climbs and a tank does not. `wide`: how far along the river it reaches. */
export const CROSSINGS = [
  { id: "ford_mid", kind: "ford", x: 0, wide: 1100, name: "Furnace Ford" },
  { id: "ford_w", kind: "ford", x: -3600, wide: 1000, name: "Cinderford West" },
  { id: "ford_e", kind: "ford", x: 3600, wide: 1000, name: "Cinderford East" },
  { id: "bridge_w", kind: "bridge", x: -7200, wide: 0, name: "West Rail Bridge" },
  { id: "bridge_e", kind: "bridge", x: 7200, wide: 0, name: "East Rail Bridge" },
  { id: "gully_w1", kind: "gully", x: -5600, wide: 640 }, { id: "gully_e1", kind: "gully", x: 5600, wide: 640 },
  { id: "gully_w2", kind: "gully", x: -1850, wide: 560 }, { id: "gully_e2", kind: "gully", x: 1850, wide: 560 },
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
const FOOT = { n: [-1536, -4608], w: [-5248, -7680], e: [2176, -7680] };
const msrRamps = [
  { id: "msr_ramp_n", kind: "ramp", half: 384, at: [[-1536, B1.rect[3], B1.z], FOOT.n] },
  { id: "msr_ramp_w", kind: "ramp", half: 352, at: [[B1.rect[0], -7680, B1.z], FOOT.w] },
  { id: "msr_ramp_e", kind: "ramp", half: 352, at: [[B1.rect[2], -7680, B1.z], FOOT.e] },
];
const westLane = [FOOT.w, [-6300, -6000], [-7400, -3400], [CROSSINGS[3].at[0], CROSSINGS[3].at[1]], [-6900, 2100], [-5600, 5000], [-3800, 7000], mirror(FOOT.e)];
const linkSW = [[-2700, -4000], [-3500, -2400], [CROSSINGS[1].at[0], CROSSINGS[1].at[1]], [-4300, 200], [-5400, 1400], [-6900, 2100]];
const linkS = [[-7400, -3400], [-5200, -2900], [-3500, -2400]];
const linkCS = [[-1300, -2000], [800, -2150], [2300, -1900], [4300, -200]];
const flip = (pts) => pts.map(mirror).reverse();
export const ROADS = [
  ...msrRamps,
  ...msrRamps.map((r) => ({ ...r, id: r.id.replace("msr", "ins"), at: r.at.map(mirror) })),
  { id: "spine", kind: "main", half: 352, name: "Foundry Road", at: [FOOT.n, [-2700, -4000], [-1300, -2200], [0, -1200], [0, 0], [0, 1200], [1300, 2200], [2700, 4000], mirror(FOOT.n)] },
  { id: "lane_w", kind: "main", half: 352, name: "West Haul Road", at: westLane },
  { id: "lane_e", kind: "main", half: 352, name: "East Haul Road", at: flip(westLane) },
  { id: "link_sw", kind: "link", half: 288, at: linkSW }, { id: "link_ne", kind: "link", half: 288, at: flip(linkSW) },
  { id: "link_s", kind: "link", half: 256, at: linkS }, { id: "link_n", kind: "link", half: 256, at: flip(linkS) },
  { id: "link_cs", kind: "link", half: 256, at: linkCS }, { id: "link_cn", kind: "link", half: 256, at: flip(linkCS) },
];

// ---- what is fought over ------------------------------------------------------------------------------------------------------------
/** The control zones (info_st_zone): a circle each, `r` its reach and `height` its window up and down (docs/STRATEGY.txt 12, 20.2).
 *  A and I are the bases' zones (base: the side; start: held by it); B to H the field's, numbered west to east as a player reads the map
 *  (n 1 to 7; partners 1-7, 2-6, 3-5; E, Furnace Nine, is the middle). `links`: the zones it may be taken from (both ways), along the
 *  ways: every zone has two or more. Each base links to its middle zone and its own flank; each flank links to the middle field as well
 *  (C to B and D, G to H and F, along the link roads and the haul roads over the bridges), so both sides contest it from the start. Three
 *  clear routes from base to base (west: A D C I, middle: A D E F I, east: A G F I) and more across. `height` is filled in from the ground (zoneHeight). */
const zone = (letter, n, id, name, at, r, look, more = {}) => ({ letter, n, id, name, at, r, look, base: 0, start: 0, ...more });
export const ZONES = [
  zone("A", 0, "halcyon", "Firebase Halcyon", [-1536, -7936], 2048, "the MSR's plateau", { base: 1, start: 1 }),
  zone("B", 1, "slagheaps", "The Slag Heaps", [-4300, 200], 896, "black slag mounds and a toppled ore conveyor"),
  zone("C", 2, "coolers", "Cooling Towers", [-6900, 2300], 896, "two burst cooling towers"),
  zone("D", 3, "pumpworks", "Pumpworks", [-2700, -4000], 896, "the river's old pump house, tanks and pipe racks"),
  zone("E", 4, "furnace9", "Furnace Nine", [0, 0], 1216, "the great foundry astride the middle ford: two stacks, the blast halls, a gantry over the bed"),
  zone("F", 5, "railhead", "Railhead", [2700, 4000], 896, "the ore railway's yard: a dead locomotive, ore cars, a signal tower"),
  zone("G", 6, "relaymast", "Relay Mast", [6900, -2300], 896, "a toppled H9 relay mast and its blockhouse"),
  zone("H", 7, "tailings", "The Tailings", [4300, -200], 896, "pale tailings mounds round a settling tank"),
  zone("I", 0, "rustgate", "Camp Rustgate", [1536, 7936], 2048, "the Insurrection's plateau", { base: 2, start: 2 }),
];
/** The links, by letter (point-symmetric: A-I, B-H, C-G, D-F, E-E). */
export const LINKS = [["A", "D"], ["A", "G"], ["I", "F"], ["I", "C"], ["D", "B"], ["D", "E"], ["D", "H"], ["F", "H"], ["F", "E"], ["F", "B"], ["B", "C"], ["H", "G"], ["C", "D"], ["G", "F"], ["B", "E"], ["H", "E"]];
for (const z of ZONES) z.links = LINKS.filter((l) => l.includes(z.letter)).map((l) => (l[0] === z.letter ? l[1] : l[0])).sort();
/** The refinery nodes (info_st_node): a refinery is built only on one, and each lies inside a zone (docs/STRATEGY.txt 4.1, 12.3, 20.2).
 *  Partners n and 11-n. home: 0 a field node, or the side whose home node it is (on its plateau, in its base zone). richness: what a
 *  refinery on it pays, 1 a plain node; the middle's are the richest. Each stands on a level pad, r across; the field nodes' places were
 *  found by a search for the most room inside their zone, clear of the ways, the river's banks, the pools and the ridges. */
const node = (n, name, zoneLetter, at, richness = 1, home = 0) => ({ n, id: `st_node_${n}`, name, zone: zoneLetter, at, r: 352, richness, home });
const half5 = [
  node(1, "Halcyon Wellhead", "A", [-2700, -6880], 1, 1),
  node(2, "Slag Seep", "B", [-3528, 91], 1.25),
  node(3, "Cooling Pond Well", "C", [-7525, 2578]),
  node(4, "Pumphouse Well", "D", [-3227, -4508]),
  node(5, "Furnace Vent South", "E", [637, -945], 1.5),
];
const partner = { A: "I", B: "H", C: "G", D: "F", E: "E" }, names = ["Rustgate Wellhead", "Tailings Seep", "Relay Tarpit", "Railyard Well", "Furnace Vent North"];
export const NODES = [...half5, ...half5.map((q, k) => ({ ...q, n: 10 - k, id: `st_node_${10 - k}`, name: names[k], zone: partner[q.zone], at: mirror(q.at), home: q.home ? 2 : 0 })).reverse()];

// ---- the ground's shapes ----------------------------------------------------------------------------------------------------------------
/** Ridges (a line of points, `high` over the ground, `half` across at the foot). The ways cut passes through them. */
const westSpine = { id: "spine_sw", name: "Halcyon Spine", high: 520, half: 620, at: [[-5900, -5700], [-5100, -3900], [-4700, -2700]] };
const northSpine = { id: "spine_nw", name: "Rustgate Spine", high: 440, half: 540, at: [[-3900, 3300], [-2300, 4800], [-700, 5400]] };
export const RIDGES = [westSpine, { ...westSpine, id: "spine_ne", name: "Rustgate Spine East", at: westSpine.at.map(mirror) }, northSpine, { ...northSpine, id: "spine_se", name: "Halcyon Spine East", at: northSpine.at.map(mirror) }];
/** Toxic pools: a basin `deep` under the ground round it; the liquid (production: func_water, !st_toxic) stands `fill` over its floor. */
const pool = (id, partner, at, r) => ({ id, partner, at, r, deep: 128, fill: 64 });
const pools = [pool("pool_sw", "pool_ne", [-5600, -2000], 420), pool("pool_nw", "pool_se", [-3600, 5400], 380), pool("pool_s", "pool_n", [600, -5600], 460)];
export const POOLS = [...pools, ...pools.map((p) => ({ ...p, id: p.partner, partner: p.id, at: mirror(p.at) }))];
/** Mounds at the Slag Heaps and the Tailings (the same ground, other colours). */
const heaps = [[-4700, 500, 260, 190], [-4000, 600, 220, 150], [-4500, -250, 200, 120], [-3850, 50, 170, 110]];
export const MOUNDS = [...heaps, ...heaps.map(([x, y, r, h]) => [-x, -y, r, h])];
/** Craters, [x, y, r, deep]: the shelling's, placed by dice clear of the ways, zones, nodes, pools and bases, then mirrored. */
export const CRATERS = (() => {
  const r = dice(97), out = [];
  for (let k = 0; k < 4000 && out.length < 26; k++) {
    const big = out.length < 6, x = r(-8600, 8600), y = r(-6200, 6200), rad = big ? r(520, 820) : r(150, 380), deep = big ? r(170, 240) : r(64, 140);
    const c = [Math.round(x), Math.round(y), Math.round(rad), Math.round(deep)];
    if (!clearOf(c[0], c[1], rad + 120) || !clearOf(-c[0], -c[1], rad + 120)) continue;
    if (out.some((o) => Math.hypot(o[0] - c[0], o[1] - c[1]) < o[2] + rad + 200 || Math.hypot(o[0] + c[0], o[1] + c[1]) < o[2] + rad + 200)) continue;
    out.push(c, [-c[0], -c[1], c[2], c[3]]);
  }
  return out;
})();
/** Whether a disc is clear of every way, zone, node, pool, ridge's crest, base and the river. */
function clearOf(x, y, rad) {
  if (ROADS.some((q) => toLine(q.at, x, y).d < q.half + rad + 80)) return false;
  if (ZONES.some((z) => Math.hypot(x - z.at[0], y - z.at[1]) < z.r + rad)) return false;
  if (NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r + rad + 300)) return false;
  if (POOLS.some((p) => Math.hypot(x - p.at[0], y - p.at[1]) < p.r + rad + 200)) return false;
  if (RIDGES.some((g) => toLine(g.at, x, y).d < g.half * 0.5 + rad)) return false;
  if (BASES.some((b) => rectFar(b.rect, x, y) < rad + 600)) return false;
  return riverDist(x, y) > RIVER.half + 300 + rad;
}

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
 *  A part asked for at a place stands at the nearest free one (freeSpot); [x, y, r] parts keep their r. */
const spot = (x, y, r) => [...freeSpot([x, y], r), r], pair = (x, y, r) => { const p = spot(x, y, r); return [p, [-p[0], -p[1], r]]; };
export const LANDMARKS = [
  { id: "furnace9", zone: "E", kind: "foundry", at: [0, 0], parts: { stacks: pair(-1050, 350, 200), halls: pair(-950, -950, 300), gantry: [[0, -560], [0, 560]] } },
  { id: "coolers", zone: "C", kind: "cooling towers", at: [-6900, 2300], parts: { towers: [spot(-7400, 3300, 380), spot(-8100, 1500, 320)] } },
  { id: "relaymast", zone: "G", kind: "relay mast", at: [6900, -2300], parts: { mast: spot(7600, -3100, 200) } },
  { id: "pumpworks", zone: "D", kind: "pump house", at: [-2700, -4000], parts: { house: spot(-3400, -3500, 260), tanks: [spot(-2450, -4800, 200), spot(-2050, -3700, 180)] } },
  { id: "railhead", zone: "F", kind: "rail yard", at: [2700, 4000], parts: { tower: spot(3300, 3400, 80), rail: [[600, 4700], [5400, 2900]] } },
  { id: "slagheaps", zone: "B", kind: "slag heaps", at: [-4300, 200], parts: { conveyor: [[-4900, 900], [-3900, -500]] } },
  { id: "tailings", zone: "H", kind: "tailings", at: [4300, -200], parts: { tank: spot(4900, 300, 260) } },
];
/** Mutant nests (info_ms_hold, docs/STRATEGY.txt 20.2: 3 to 6, in the field and near outlying nodes, never in a base zone): by the pools. */
const nests = [freeSpot([-5300, -2600], 160), freeSpot([-4100, 5900], 160), freeSpot([-8200, -5200], 160)];
export const NESTS = [...nests, ...nests.map(mirror)].map((at, k) => ({ id: `st_nest_${k + 1}`, at }));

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
const roll = sym((x, y) => fbm(x / 4600, y / 4600, 3, 4) * 300 + fbm(x / 1300, y / 1300, 7, 3) * 95 + fbm(x / 430, y / 430, 11, 2) * 26);
const rimNoise = sym((x, y) => fbm(x / 1500, y / 1500, 21, 4));
const rimEdge = sym((x, y) => fbm(x / 2200, y / 2200, 31, 3));
const crestNoise = sym((x, y) => fbm(x / 520, y / 520, 41, 3));
const rimAt = (x, y) => Math.pow(Math.abs(x) ** RIM.power + Math.abs(y) ** RIM.power, 1 / RIM.power);
const pit = (d, r, deep, lip) => { const t = d / r; return t < 1 ? -deep * (1 - smooth(0.4, 1, t)) + lip * smooth(0.7, 1, t) : lip * Math.exp(-(t - 1) * 4); };

/** The ground before the ways and the river: the valley's rolls, the rim, the ridges, the mounds, the bases' plateaus, craters and pools. */
function natural(x, y) {
  let z = roll(x, y);
  const e = rimAt(x, y) + RIM.ragged * rimEdge(x, y);
  z += 220 * smooth(2500, RIM.from, e) ** 1.5; // the valley's floor rises gently to the foot of its walls
  z += smooth(RIM.from, RIM.to, e) * (RIM.high + 900 * rimNoise(x, y));
  z = lerp(z, RIM.cap, smooth(RIM.to, RIM.to + 650, e));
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
  }
  return z;
}
/** A way's height at its points: given, or the ground's there before the ways. */
const roadZ = new Map();
function roadPoint(q, i) {
  const k = `${q.id}:${i}`;
  if (!roadZ.has(k)) { const [x, y, z] = q.at[i]; roadZ.set(k, z ?? Math.round(pooled(x, y, natural(x, y)) / 32) * 32); }
  return roadZ.get(k);
}
const ROAD_BLEND = 520;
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
  return clamp(z, ZLO + 96, 3400);
}
/** The ground as the map has it: `land` on the grid, to whole steps of 32 (kit.mjs meshed: facets share their planes). */
export const ground = meshed(land, { x0: -EDGE, y0: -EDGE, cell: CELL, step: 32, base: 0 });

// ---- what the ground wears ---------------------------------------------------------------------------------------------------------------
/** The textures (textures.mjs draws them into h9rustwater.wad). */
export const TEX = { dust: "st_dust", ash: "st_ash", bed: "st_bed", rock: "st_rock", slag: "st_slag", sludge: "st_sludge", track: "st_track", pad: "st_pad", tailings: "st_tailings", rust: "st_rust", channel: "st_channel", toxic: "!st_toxic" };
/** Which texture the ground wears at (x, y), the slope given by the face's normal's z (1 level, 0 a wall). */
export function surface(x, y, up) {
  if (up < 0.74) return rimAt(x, y) + RIM.ragged * rimEdge(x, y) > RIM.from + 300 ? TEX.slag : TEX.rock;
  if (BASES.some((b) => rectFar(b.rect, x, y) <= 0) || NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r)) return TEX.pad;
  if (POOLS.some((p) => Math.hypot(x - p.at[0], y - p.at[1]) < p.r * 0.95)) return TEX.sludge;
  if (riverDist(x, y) < RIVER.half + 40 && Math.abs(x) < RIM.to) return sym((px, py) => fbm(px / 650, py / 650, 71, 3))(x, y) > 0.3 ? TEX.rust : TEX.bed; // the runoff's red puddles
  if (ROADS.some((q) => toLine(q.at, x, y).d < q.half - 24)) return TEX.track;
  if (MOUNDS.some(([mx, my, r]) => Math.hypot(x - mx, y - my) < r * 1.05)) return x < 0 ? TEX.slag : TEX.tailings;
  if (CRATERS.some(([cx, cy, r]) => Math.hypot(x - cx, y - cy) < r * 1.1)) return TEX.ash;
  if (rimAt(x, y) + RIM.ragged * rimEdge(x, y) > RIM.from + 350) return TEX.rock;
  return fbm(x / 2300, y / 2300, 61, 3) > 0.3 ? TEX.ash : TEX.dust;
}

// ---- the channel ------------------------------------------------------------------------------------------------------------------------
/** The river's concrete channel: a wall along each edge of the bed, `thick` (set `inset` into the bed, so that it hides where the ground's
 *  256 grid smears the bank's foot), standing `parapet` over the highest ground of the bank behind
 *  it, so that nobody climbs out of the bed, or drops into it, but at a ford, a gully or under a bridge's deck. The walls run along the
 *  river in pieces `step` long (in x) as far as `end` either way, where the river once came out of the rim through a culvert: a headwall
 *  closes the channel there (beyond it the bed climbs into the rock). `gap`: how much of a gully's reach is left open (walkable banks). */
export const CHANNEL = { thick: 160, inset: 48, parapet: 96, step: 256, gap: 0.55, foot: RIVER.floor - 64, end: 8704 };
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
      for (let f = 0; f <= 1; f += 0.25) for (let d = 0; d <= 256; d += 32) { const px = x + (x1 - x) * f, [qx, qy] = edge(px, side, riverBank(px).half + d); top = Math.max(top, ground(qx, qy)); }
      let z1 = Math.ceil((top + parapet) / 8) * 8;
      const deck = DECKS.find((q) => x >= q.x0 && x1 <= q.x1);
      if (deck) z1 = Math.min(z1, Math.round(Math.min(ground(deck.at[0], deck.at[1] - deck.reach), ground(deck.at[0], deck.at[1] + deck.reach))) - 40);
      out.push({ side, corners: side < 0 ? corners : corners.reverse(), z0: CHANNEL.foot, z1 });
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
    name: NAME, title: TITLE, haze: HAZE, weather: WEATHER, edge: EDGE, clip: CLIP, rim: RIM, skyTop: SKY_TOP, maxRange: MAXRANGE, airFloor: AIR_FLOOR,
    bases: BASES.map((b) => ({ ...b, hqZ: b.z, spawns: spawnSpots(b.team).length })),
    zones: ZONES.map((q) => ({ ...q, z: z(q.at), height: zoneHeight(q) })), nodes: NODES.map((n) => ({ ...n, z: z(n.at) })),
    roads: ROADS.map((q) => ({ ...q, at: q.at.map((p, i) => [p[0], p[1], roadPoint(q, i)]) })), crossings: CROSSINGS.map((c) => ({ ...c, z: z(c.at) })),
    ridges: RIDGES, pools: POOLS.map((p) => ({ ...p, z: poolLevel(p) })), craters: CRATERS, mounds: MOUNDS, landmarks: LANDMARKS, nests: NESTS, links: LINKS, channel: channelWalls(),
    river: { ...RIVER, line: Array.from({ length: 97 }, (_, k) => { const x = -EDGE + (k * 2 * EDGE) / 96; return [Math.round(x), Math.round(riverY(x))]; }) },
  };
}
