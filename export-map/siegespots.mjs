// siegespots.mjs: where the bots of a siege appear in each town of a roleplay map, for the side that attacks it and the side that holds
// it (tsrp_roambots.sma, arp_h9_siege_places), where in the town they fight, and the waypoints they need to get to its console. For any map
// with towns.
//
//   node siegespots.mjs <map>                write <map>_siege_spots.ini, <map>.rcw and <map>.rcv2 to export-map\<map>\out\siege
//   node siegespots.mjs <map> deploy         and copy them to where the game reads them: configs\arp\maps\<map>\siege_spots.ini,
//                                            rcbot\waypoints\ts, rcbot\visibility\ts. A siege_spots.ini that is there and says something else
//                                            is kept (it may have been edited by hand) unless --force is given
//   node siegespots.mjs <map> --plan=<folder>     draw <map>-siege-<town>.png there: each town from above
//   node siegespots.mjs <map> --ts=<folder> --configs=<folder> --bot=<folder> --out=<folder>    read and write somewhere else
//
// WHAT IT READS
//   H9XASH\ts\maps\<map>.bsp                      the floors, the doors, the teleports, what is seen from where
//   H9XASH\rcbot\waypoints\ts\<map>.rcw           the bots' waypoints, and visibility\ts\<map>.rcv2 beside them
//   configs\arp\maps\<map>\siege.ini, zones.ini   the towns, their command consoles (claim) and their boxes
//   configs\arp\maps\<map>\<map>.sql, configs\arp\arp.cfg     the properties, their doors, and the letters of the police (optional)
//   configs\arp\maps\<map>\ports.ini, jailmod.ini             the spaceport's people and the jail's cells (optional)
//
// GROUND A SIEGE IS FOUGHT ON is what is reached on foot from the arrivals of the map's teleports, its player starts and the consoles with
// the door of every property shut that a siege does not open: homes, shops, rooms for sale, and what siege.ini keeps shut. The state's own
// properties stand open in a siege (ARP_SiegeDoors), so the hall with the console is part of it. Never a place: a ship's bay and the ground
// round the spaceport's people, a jail's cell, a trigger that hurts or carries away, what moves (a door, a lift).
//
// THE WAYPOINTS. The bots' everyday waypoints end at the gate of a console's hall, and leave out a level only a lift goes to. From each
// console outwards, up to LAY of way (LAY_ALONE where no everyday waypoint joins it), ground with no waypoint in a straight walk within
// SPACING gets one, joined to those round it. They are flagged OPENS_LATER: RCBot sends no roamer there but a bot of a siege (rcbot-patch
// CHANGE 22), and takes a path to one only while nothing shut is in between. Those a run laid before are taken out first.
//
// THE RULES, after the respawn places of Assault (tools\assault-spawns):
//   DEFENDERS stand inside, round the console: the waypoints with the shortest way to it, APART from each other, at most HOLD of way.
//   ATTACKERS come in at the town's entrances: the arrivals of teleports from outside the town, and the waypoints a path from outside leads
//   to. A console none of them leads to has the edge of its ground, the waypoints with the longest ways to it. They are shared out between
//   the entrances, the nearest to each first; none has less than CLEAR of way to the console or is in sight of it or of a defender's place.
//   Every place has a way to the console over the bots' paths that stays in the town and goes through no door a siege keeps shut.
//   FRONT is the box the bots of that siege walk in: every waypoint with at most FRONT_WAY of way to the console.
//   GATES are the doors of police properties that stand in the shortest ways from the attackers' places to the console.
//   A room behind a shut door is no place unless the console, an everyday waypoint or ROOM waypoints are in it.
//
// A MAP'S OWN PLACES. An info_target with the targetname siege_attack_<town> or siege_defend_<town> (the key of siege.ini) is a place of
// that side, taken before any the rules find, when a waypoint is near it.
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { readBsp } from "../smak/core/maps/bsp.mjs";
import { reachOf } from "../smak/check/maps/reach.mjs";
import { traceSolid } from "../smak/check/maps/skygaps.mjs";
import { RCW_FLAGS as F, readRcw } from "../smak/make/maps/rcbot.mjs";
import { Canvas } from "../tools/assault-spawns/png.mjs";
import { refuseKeptOut, refuseKeptOutText } from "./keepout.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const NAME = process.argv[2];
if (!NAME || NAME === "deploy" || NAME.startsWith("--")) {
  console.error("usage: node siegespots.mjs <map> [deploy] [--force] [--plan=<folder>]");
  process.exit(2);
}
const option = (name) => process.argv.find((a) => a.startsWith(`--${name}=`))?.slice(name.length + 3);
const TS = option("ts") ?? join(HERE, "..", "H9XASH", "ts");
const ARP = option("configs") ?? join(TS, "addons", "amxmodx", "configs", "arp");
const MAPS = join(ARP, "maps", NAME);
const BOT = option("bot") ?? join(TS, "..", "rcbot");
const RCW = join(BOT, "waypoints", "ts", `${NAME}.rcw`);
const RCV = join(BOT, "visibility", "ts", `${NAME}.rcv2`);
const OUT = option("out") ?? join(HERE, NAME, "out", "siege");

const CELL = 16;
const PLACES = 16; // places of a side in a town (the plugin's RB_SIEGE_SPOTS is 32)
const APART = 96;
const HOLD = 1200; // the longest way from a defender's place to the console
const CLEAR = 1200; // the shortest way from an attacker's
const FRONT_WAY = 1600;
const ROOM = 12;
const FRONT_ROOM = 64; // the box goes this far past its outermost waypoint
const FEET = 36; // a standing player's origin over the floor, as a waypoint is
const EYES = 64;
const PORT_REACH = 768; // from the spaceport's people
const CELL_REACH = 128; // from the origin of a jail's cell
const STOREY = 128;
const NEAR_WAYPOINT = 400; // RCBot's own reach for the waypoint nearest a point
const SPACING = 160; // between the waypoints it lays
const LINK = 240; // the longest path from one
const LAY = 1800;
const LAY_ALONE = 4000;
const STEP = 18;
const SEES = 2048; // RCBot's BOT_VIEW_DISTANCE
const MOST = 4096; // RCBot's MAX_WAYPOINTS
const HEADER = 52;
const F_VISIBILITY = 1; // in the .rcw's header: its .rcv2 is out of date

// the waypoints a roamer is never sent to (rcbot-patch, RoamGoalIn): no place; and those no path goes over
const NO_GOAL = F.DELETED | F.UNREACHABLE | F.HUMAN_TOWER | F.FLY | F.TELEPORT | F.JUMP | F.WAIT_FOR_LIFT | F.AIMING | F.LIFT | F.LADDER | F.CROUCH;
const NO_WAY = F.DELETED | F.UNREACHABLE;

// ---------------------------------------------------------------------------------------------- the files
const text = (file) => (existsSync(file) ? readFileSync(file, "latin1") : "");
const own = (file) => (existsSync(join(MAPS, file)) ? join(MAPS, file) : join(ARP, file)); // as ARP_FileOpen looks
const numbers = (s) => s.trim().split(/\s+/).map(Number);
const dist = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
const lines = (s) => s.split(/\r?\n/).map((l) => l.trim()).filter((l) => l && !l.startsWith(";"));

const towns = [];
const heads = new Set();
const kept = new Set(); // properties and doors a siege does not open
{
  let section = "", town = null;
  for (const l of lines(text(own("siege.ini")))) {
    const head = /^\[(\w+)\s*(\S*)\]/.exec(l);
    if (head) {
      section = head[1];
      town = section === "town" ? { key: head[2], zone: "", name: head[2] } : null;
      if (town) towns.push(town);
      continue;
    }
    const [key, ...rest] = [...l.matchAll(/"([^"]*)"|(\S+)/g)].map((m) => m[1] ?? m[2]);
    if (town && key === "name") town.name = rest[0];
    if (town && key === "zone") town.zone = rest[0];
    if (town && key === "claim") town.claim = numbers(rest[0]);
    if (section === "faction" && key === "head") for (const c of rest[0]) heads.add(c);
    if (section === "doors" && (key === "shut" || key === "never")) kept.add(rest[0]);
  }
}
if (!towns.length) {
  console.log(`${NAME}: no towns (no [town] in a siege.ini): there is nothing to place`);
  process.exit(0);
}
for (const m of text(own("zones.ini")).matchAll(/^"([^"]+)"\s*\{\s*"boundaries1"\s+"([^"]+)"\s*"boundaries2"\s+"([^"]+)"/gm)) {
  const [a, b] = [numbers(m[2]), numbers(m[3])];
  for (const t of towns)
    if ((t.zone || t.name).toLowerCase() === m[1].toLowerCase()) t.box = { min: a.map((v, k) => Math.min(v, b[k])), max: a.map((v, k) => Math.max(v, b[k])) };
}
const inBox = (p, box, grow = 0) => p.every((v, k) => v >= box.min[k] - grow && v <= box.max[k] + grow);
const townAt = (p) => towns.find((t) => t.box && inBox(p, t.box));

const cfg = text(join(ARP, "arp.cfg"));
const letters = (name, stock) => new RegExp(`^\\s*${name}\\s+"?([^"\\s]*)`, "m").exec(cfg)?.[1] ?? stock;
const police = new Set([...letters("arp_police_access", "a"), ...letters("arp_h9_insurgent_access", "i"), ...letters("arp_h9_cops_pro", "o")]);
const sql = text(join(MAPS, `${NAME}.sql`));
const open = new Set(); // properties whose doors anybody passes in a siege
const posts = new Set(); // those of them that are locked: the police's
for (const m of sql.matchAll(/INTO arp_property VALUES \('([^']*)','(?:[^']|'')*','[^']*','([^']*)',(\d+),(\d+),'([^']*)'/g)) {
  const [, name, owner, price, locked, access] = m;
  const cops = [...access].some((c) => police.has(c) && !heads.has(c));
  if (Number(price) !== 0 || owner || kept.has(name) || (locked !== "0" && !cops)) continue;
  open.add(name);
  if (locked !== "0") posts.add(name);
}
const doors = [...sql.matchAll(/INTO arp_doors VALUES \('t\|([^']+)','([^']*)'/g)].map((m) => ({ door: m[1], property: m[2] }));

// ---------------------------------------------------------------------------------------------- the map
const bsp = readBsp(readFileSync(join(TS, "maps", `${NAME}.bsp`)));
const ents = bsp.entities.map((e) => Object.fromEntries(e));
const named = new Set(ents.map((e) => e.targetname));
const shut = [...new Set([...doors.filter((d) => !open.has(d.property)).map((d) => d.door), ...[...kept]])].filter((d) => named.has(d));
const modelBox = (e, grow = 0) => {
  const m = bsp.models[Number(e.model.slice(1))];
  const o = e.origin ? numbers(e.origin) : [0, 0, 0];
  return { min: [0, 1, 2].map((k) => m.mins[k] + o[k] - grow), max: [0, 1, 2].map((k) => m.maxs[k] + o[k] + grow) };
};
const brushes = (test) => ents.filter((e) => /^\*\d+$/.test(e.model ?? "") && test(e));
const shutBoxes = brushes((e) => shut.includes(e.targetname)).map((e) => modelBox(e));
const harm = brushes((e) => /^trigger_(hurt|teleport|push)$/.test(e.classname)).map((e) => modelBox(e, 24));
const DOOR = /^(func_door|func_door_rotating|momentary_door)$/;
const moves = brushes((e) => DOOR.test(e.classname) || /^func_(train|plat|platrot|tracktrain|rotating|conveyor)$/.test(e.classname)).map((e) => {
  const b = modelBox(e, 24);
  return { min: b.min, max: [b.max[0], b.max[1], b.max[2] + FEET] };
});
const bays = ents.filter((e) => e.classname === "info_h9_dock").map((e) => {
  const at = numbers(e.origin);
  const size = numbers(e.size ?? "1024 1024 1024");
  const half = Math.max(size[0], size[1]) / 2 + 64; // a ship may stand either way round
  return { min: [at[0] - half, at[1] - half, at[2] - size[2]], max: [at[0] + half, at[1] + half, at[2] + size[2] * 2] };
});
const originsIn = (file) => [...text(own(file)).matchAll(/^\s*"?origin"?\s*=?\s*"?([-\d. ]+)"?/gm)].map((m) => numbers(m[1]));
const port = originsIn("ports.ini");
const cells = originsIn("jailmod.ini");

const ends = new Map(ents.filter((e) => e.classname === "info_teleport_destination" && e.origin).map((e) => [e.targetname, numbers(e.origin)]));
const teleports = brushes((e) => e.classname === "trigger_teleport" && ends.has(e.target)).map((e) => {
  const b = modelBox(e);
  return { from: b.min.map((v, k) => (v + b.max[k]) / 2), to: ends.get(e.target), name: e.target };
});
const feet = (p) => [p[0], p[1], p[2] - FEET];
const starts = teleports.length ? [] : ents.filter((e) => /^info_player_(deathmatch|start)$/.test(e.classname) && e.origin).map((e) => numbers(e.origin));
const from = [...teleports.map((t) => t.to), ...starts, ...towns.filter((t) => t.claim).map((t) => t.claim)].map(feet);
const walk = reachOf(bsp, { from, ...(shut.length ? { shut } : {}), parts: false, cell: CELL, graph: true });
const { grid, layer, flood, space } = walk.graph;
/** The spot of the ground at a point whose floor is nearest `floor`, within `most` of it; -1 for none. */
function groundAt(x, y, floor, most = STEP) {
  const place = grid.at(x, y);
  const first = layer.spots(place);
  let best = -1;
  for (let s = first; first >= 0 && s < first + layer.count[place]; s++)
    if (flood.far[s] !== undefined && layer.slant[s] >= 0.7 && Math.abs(layer.floor[s] - floor) <= most && (best < 0 || Math.abs(layer.floor[s] - floor) < Math.abs(layer.floor[best] - floor))) best = s;
  return best;
}
/** Whether a body walks the straight line between two standing origins, both ways: no step over STEP. */
function straight(a, b) {
  const n = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / 8));
  let floor = a[2] - FEET;
  for (let k = 0; k <= n; k++) {
    const s = groundAt(a[0] + ((b[0] - a[0]) * k) / n, a[1] + ((b[1] - a[1]) * k) / n, floor, k ? STEP : 40);
    if (s < 0) return false;
    floor = layer.floor[s];
  }
  return Math.abs(floor - (b[2] - FEET)) <= 40;
}
/** Whether the walk got to the floor under a point. */
function walked([x, y, z]) {
  for (const dx of [0, -CELL, CELL])
    for (const dy of [0, -CELL, CELL]) {
      const place = grid.at(x + dx, y + dy);
      const first = layer.spots(place);
      for (let s = first; first >= 0 && s < first + layer.count[place]; s++) if (flood.far[s] !== undefined && Math.abs(layer.floor[s] - (z - FEET)) < 28) return true;
    }
  return false;
}
const eyes = (p) => [p[0], p[1], p[2] - FEET + EYES];
const sees = (a, b) => !traceSolid(bsp, bsp.models[0].headNodes[0], eyes(a), eyes(b));

// ---------------------------------------------------------------------------------------------- the waypoints
if (!existsSync(RCW)) {
  console.error(`${NAME}: no waypoints (${RCW}): the bots need them first`);
  process.exit(1);
}
/** Whether the line from a to b goes through a box. */
function through(a, b, box) {
  let t0 = 0, t1 = 1;
  for (let k = 0; k < 3; k++) {
    const d = b[k] - a[k];
    if (Math.abs(d) < 1e-6) {
      if (a[k] < box.min[k] || a[k] > box.max[k]) return false;
      continue;
    }
    const [u, v] = [(box.min[k] - a[k]) / d, (box.max[k] - a[k]) / d];
    t0 = Math.max(t0, Math.min(u, v));
    t1 = Math.min(t1, Math.max(u, v));
  }
  return t0 <= t1;
}
const rcw = readFileSync(RCW);
const file = readRcw(rcw).waypoints;
let everyday = file.length; // those a run of this tool laid stand at the end
while (everyday && file[everyday - 1].flags & F.OPENS_LATER) everyday--;
const points = file.slice(0, everyday).map((w, i) => ({ i, flags: w.flags, at: [...w.origin], paths: w.paths.filter((n) => n < everyday), to: [], from: [] }));
const buckets = new Map();
const bucket = (x, y) => `${Math.floor(x / 256)},${Math.floor(y / 256)}`;
function* round(p, r) {
  for (let x = Math.floor((p[0] - r) / 256); x <= Math.floor((p[0] + r) / 256); x++)
    for (let y = Math.floor((p[1] - r) / 256); y <= Math.floor((p[1] + r) / 256); y++) for (const q of buckets.get(`${x},${y}`) ?? []) if (dist(p, q.at) <= r) yield q;
}
const enter = (p) => void (buckets.get(bucket(...p.at)) ?? buckets.set(bucket(...p.at), []).get(bucket(...p.at))).push(p);
for (const p of points) if (!(p.flags & (NO_WAY | NO_GOAL))) enter(p);

// the ground from each console outwards, nearest first: each cell is one step from the one it was come to from, which a waypoint covers
const spotAt = (s) => [grid.x(layer.place[s]), grid.y(layer.place[s]), layer.floor[s] + FEET];
for (const town of towns) {
  if (!town.claim || !town.box) continue;
  const start = groundAt(town.claim[0], town.claim[1], town.claim[2] - FEET, 48) >= 0 ? groundAt(town.claim[0], town.claim[1], town.claim[2] - FEET, 48) : [...Array(81).keys()].map((k) => groundAt(town.claim[0] + ((k % 9) - 4) * CELL, town.claim[1] + (Math.floor(k / 9) - 4) * CELL, town.claim[2] - FEET, 48)).find((s) => s >= 0);
  town.laid = [];
  if (start === undefined) continue;
  const lay = (s) => {
    const p = { i: points.length, flags: F.OPENS_LATER, at: spotAt(s), paths: [], to: [], from: [], laid: true };
    points.push(p);
    town.laid.push(p);
    enter(p);
    return p;
  };
  const joined = new Set(); // the everyday waypoints the new ones lead to
  const covers = (at) => {
    let old = null;
    for (const q of round(at, SPACING)) {
      if (!q.laid && old) continue;
      if (!straight(q.at, at)) continue;
      if (q.laid || joined.has(q)) return q;
      old = q;
    }
    return old;
  };
  const way = new Map([[start, 0]]);
  const before = new Map();
  const line = [start];
  let met = false;
  for (let k = 0; k < line.length; k++) {
    const s = line[k];
    const at = spotAt(s);
    if (way.get(s) > (met ? LAY : LAY_ALONE) || !inBox(at, town.box)) continue;
    const q = covers(at);
    if (!q) lay(before.has(s) ? before.get(s) : s);
    else if (!q.laid && !joined.has(q)) {
      // the first everyday waypoint on this way: one of ours beside it, and it is joined
      if (town.laid.length) lay(s);
      joined.add(q);
      met = true;
    }
    if (q && !q.laid && way.get(s) > LAY / 2) continue; // the everyday waypoints go on from here
    for (const [dx, dy] of [[CELL, 0], [-CELL, 0], [0, CELL], [0, -CELL]]) {
      const n = groundAt(at[0] + dx, at[1] + dy, layer.floor[s]);
      if (n < 0 || way.has(n)) continue;
      way.set(n, way.get(s) + CELL);
      before.set(n, s);
      line.push(n);
    }
  }
  if (met) {
    // what lies beyond LAY was laid before the everyday waypoints were met
    for (const p of town.laid) if ((way.get(groundAt(p.at[0], p.at[1], p.at[2] - FEET)) ?? 0) > LAY) p.flags |= F.DELETED;
  }
}
// their paths, both ways, the nearest first
for (const p of points) {
  if (!p.laid || p.flags & NO_WAY) continue;
  const near = [...round(p.at, LINK)].filter((q) => q !== p && !(q.flags & NO_WAY)).sort((a, b) => dist(p.at, a.at) - dist(p.at, b.at));
  let n = 0;
  for (const q of near) {
    if (n >= 8) break;
    if (!space.sees(p.at, q.at) || !straight(p.at, q.at) || !straight(q.at, p.at)) continue;
    n++;
    if (!p.paths.includes(q.i)) p.paths.push(q.i);
    if (!q.paths.includes(p.i)) q.paths.push(p.i);
  }
}
let barred = 0;
for (const p of points) {
  if (p.flags & NO_WAY) continue;
  p.town = townAt(p.at);
  for (const n of p.paths) {
    const q = points[n];
    if (!q || q.flags & NO_WAY) continue;
    if (!(p.flags & F.TELEPORT) && shutBoxes.some((box) => through(p.at, q.at, box))) {
      barred++;
      continue;
    }
    const len = p.flags & F.TELEPORT ? 1 : dist(p.at, q.at);
    p.to.push([q, len]);
    q.from.push([p, len]);
  }
}
// the rooms of a siege: the waypoints joined with every door as it starts, shut
const startsShut = brushes((e) => DOOR.test(e.classname) && !(Number(e.spawnflags ?? 0) & 1)).map((e) => modelBox(e, 1));
const doorIn = (a, b) => startsShut.some((box) => through(a.at, b.at, box));
const rooms = new Map();
for (const p of points) {
  if (p.flags & NO_WAY || rooms.has(p)) continue;
  const room = { count: 0, everyday: false };
  const line = [p];
  rooms.set(p, room);
  for (const q of line) {
    room.count++;
    room.everyday ||= !q.laid;
    if (q.flags & F.TELEPORT) continue;
    for (const [n] of [...q.to, ...q.from]) if (!rooms.has(n) && !(n.flags & F.TELEPORT) && (!(n.laid || q.laid) || !doorIn(q, n))) rooms.set(n, room) && line.push(n);
  }
}
const why = {};
const no = (reason) => void (why[reason] = (why[reason] ?? 0) + 1);
/** Whether somebody may be put at a waypoint. */
function good(p) {
  if (p.flags & NO_GOAL || !p.town) return no("no goal of a roamer");
  if (bays.some((b) => inBox(p.at, b))) return no("in a ship's bay");
  if (port.some((o) => dist(o, p.at) < PORT_REACH && Math.abs(o[2] - p.at[2]) < STOREY)) return no("at the spaceport's people");
  if (cells.some((o) => Math.hypot(o[0] - p.at[0], o[1] - p.at[1]) < CELL_REACH && Math.abs(o[2] - p.at[2]) < STOREY)) return no("in a cell");
  if (harm.some((b) => inBox(p.at, b))) return no("in a trigger");
  if (moves.some((b) => inBox(p.at, b))) return no("at a door or on a lift");
  if (!walked(p.at)) return no("behind a door a siege does not open");
  return true;
}
for (const p of points) p.good = good(p) === true;

/** The length of the way from each waypoint of a town to the nearest of `starts` (links "to": from them to it) without leaving the town. */
function ways(town, starts, links) {
  const far = new Map();
  const heap = starts.map(([p, d]) => [d, p]);
  while (heap.length) {
    let m = 0;
    for (let k = 1; k < heap.length; k++) if (heap[k][0] < heap[m][0]) m = k;
    const [d, p] = heap[m];
    heap[m] = heap[heap.length - 1];
    heap.pop();
    if (far.has(p)) continue;
    far.set(p, d);
    for (const [q, len] of p[links]) if (q.town === town && !far.has(q)) heap.push([d + len, q]);
  }
  return far;
}
/** The waypoint of a town nearest a point, one with nothing between them first. */
function nearest(town, at, ok = () => true) {
  let best = null;
  for (const p of points) {
    if (p.town !== town || p.flags & NO_WAY || !ok(p)) continue;
    const d = dist(p.at, at);
    if (d > NEAR_WAYPOINT) continue;
    const score = d + (traceSolid(bsp, bsp.models[0].headNodes[0], at, p.at) ? 1000 : 0);
    if (!best || score < best.score) best = { p, score, d };
  }
  return best;
}
/** `most` of a list in its order, none nearer than APART to another of `taken`. */
function pick(list, most, taken) {
  for (const p of list) {
    if (taken.length >= most) break;
    if (taken.every((q) => dist(p.at, q.at) >= APART)) taken.push(p);
  }
  return taken;
}
const faces = (p, at) => Math.round((Math.atan2(at[1] - p.at[1], at[0] - p.at[0]) * 180) / Math.PI);

// ---------------------------------------------------------------------------------------------- the towns
const out = [
  `; siege_spots.ini -- ${NAME}: where the bots of a siege appear in each town (tsrp_roambots, arp_h9_siege_places; docs\\ARP_SIEGE.txt, 16).`,
  `; Written by export-map\\siegespots.mjs ${NAME}. It may be edited by hand: "deploy" does not write over another file without --force.`,
  "; [<town>]                        the town's key in siege.ini",
  '; front "<x y z>" "<x y z>"       two corners of the box the bots of its siege walk in; without it the town\'s zone',
  "; gate <targetname>               a door a siege opens to everybody: a bot that attacks and stands at it opens it, at most 8",
  "; attack <x> <y> <z> <yaw>        a place of the side that attacks (a standing player's origin), at most 32",
  "; defend <x> <y> <z> <yaw>        a place of the side that holds the town, at most 32",
];
let failed = false;
console.log(`${NAME}: ${points.length} waypoints, ${points.filter((p) => p.good).length} of them may be places; ${shut.length} doors stay shut in a siege, ${barred} paths go through them`);
console.log(`  not: ${Object.entries(why).map(([k, n]) => `${n} ${k}`).join(", ")}`);
for (const town of towns) {
  if (!town.claim || !town.box) {
    console.log(`  ${town.key}: no ${town.claim ? "box in zones.ini" : "claim in siege.ini"}: left out`);
    failed = true;
    continue;
  }
  const hub = nearest(town, town.claim);
  if (!hub) {
    console.log(`  ${town.key}: no waypoint within ${NEAR_WAYPOINT} units of its console: the bots cannot get to it, no places`);
    failed = true;
    continue;
  }
  const toClaim = ways(town, [[hub.p, hub.d]], "from");
  const hall = rooms.get(hub.p);
  const here = points.filter((p) => p.good && p.town === town && toClaim.has(p) && (rooms.get(p) === hall || rooms.get(p).everyday || rooms.get(p).count >= ROOM));
  const way = (p) => toClaim.get(p);
  const next = (p) => p.to.filter(([q]) => toClaim.has(q)).sort((a, b) => way(a[0]) + a[1] - way(b[0]) - b[1])[0]?.[0];

  // the places the map itself names, each at the waypoint nearest to it
  const byMap = (side) => ents.filter((e) => e.classname === "info_target" && e.targetname === `siege_${side}_${town.key}` && e.origin).flatMap((e) => {
    const n = nearest(town, numbers(e.origin), (p) => here.includes(p));
    if (!n) console.log(`  ${town.key}: siege_${side}_${town.key} at ${e.origin}: no waypoint that may be a place near it`);
    return n ? [n.p] : [];
  });

  const given = byMap("attack");
  const defend = pick(here.filter((p) => way(p) <= HOLD && !given.includes(p)).sort((a, b) => (rooms.get(b) === hall) - (rooms.get(a) === hall) || way(a) - way(b)), PLACES, pick(byMap("defend"), PLACES, []));

  // the ways into the town
  const doorsIn = [];
  for (const t of teleports)
    if (townAt(t.to) === town && townAt(t.from) !== town) {
      const n = nearest(town, t.to, (p) => toClaim.has(p));
      if (n) doorsIn.push({ p: n.p, at: t.to, what: t.name });
    }
  for (const p of points)
    if (p.town === town && toClaim.has(p) && p.from.some(([q]) => q.town !== town && !(q.flags & F.TELEPORT)) && doorsIn.every((d) => dist(d.p.at, p.at) > 512)) doorsIn.push({ p, at: p.at, what: "a path from outside" });

  const hidden = here.filter((p) => way(p) >= CLEAR && !defend.includes(p) && !sees(p.at, town.claim) && defend.every((d) => !sees(p.at, d.at)));
  const attack = pick(given, PLACES, []);
  const edge = doorsIn.length === 0;
  if (edge) {
    pick(hidden.sort((a, b) => way(b) - way(a)), PLACES, attack);
  } else {
    const lists = doorsIn.map((d) => {
      const len = ways(town, [[d.p, 0]], "to");
      return hidden.filter((p) => len.has(p)).sort((a, b) => len.get(a) - len.get(b));
    });
    // a place in turn from each way in
    for (let more = true; more && attack.length < PLACES; ) {
      more = false;
      for (const list of lists) {
        while (list.length && attack.some((q) => dist(q.at, list[0].at) < APART)) list.shift();
        if (!list.length || attack.length >= PLACES) continue;
        attack.push(list.shift());
        more = true;
      }
    }
  }

  // what nobody walks from or to is no waypoint
  for (const p of town.laid) if (!toClaim.has(p)) p.flags |= F.DELETED;
  const route = [];
  for (const p of attack) for (let q = p, k = 0; q !== hub.p && k < points.length && next(q); q = next(q), k++) route.push([q, next(q)]);
  const gates = brushes((e) => DOOR.test(e.classname) && doors.some((d) => d.door === e.targetname && posts.has(d.property))).filter((e) => route.some(([a, b]) => through(a.at, b.at, modelBox(e, 1)))).map((e) => e.targetname);

  const front = points.filter((p) => p.town === town && !(p.flags & NO_GOAL) && toClaim.has(p) && way(p) <= FRONT_WAY);
  const box = { min: [0, 1, 2].map((k) => Math.min(town.claim[k], ...front.map((p) => p.at[k])) - FRONT_ROOM), max: [0, 1, 2].map((k) => Math.max(town.claim[k], ...front.map((p) => p.at[k])) + FRONT_ROOM) };
  const inFront = points.filter((p) => !(p.flags & (NO_GOAL | NO_WAY)) && inBox(p.at, box));
  const lost = inFront.filter((p) => !toClaim.has(p)).length;
  const range = (list) => (list.length ? `${Math.round(Math.min(...list.map(way)))} to ${Math.round(Math.max(...list.map(way)))}` : "-");
  console.log(`  ${town.key} (${town.name}): ${here.length} waypoints to choose from, the console is ${Math.round(hub.d)} from its waypoint`);
  console.log(`     defend ${defend.length} (${defend.filter((p) => rooms.get(p) === hall).length} in the console's room of ${hall.count}), way to the console ${range(defend)}; attack ${attack.length}, way ${range(attack)}, ${edge ? "at the edge (no way in from outside)" : `from ${doorsIn.map((d) => `${d.what} (way ${Math.round(toClaim.get(d.p))})`).join(", ")}`}`);
  console.log(`     front ${box.min.map(Math.round).join(" ")} .. ${box.max.map(Math.round).join(" ")}: ${inFront.length} waypoints, ${lost} of them with no way to the console`);
  console.log(`     waypoints laid ${town.laid.filter((p) => !(p.flags & F.DELETED)).length}; gates ${[...new Set(gates)].join(" ") || "none"}`);
  if (defend.length < 6 || attack.length < 6) {
    console.log(`     TOO FEW: a side wants 6 places at least`);
    failed = true;
  }
  const line = (word, p, at) => `${word} ${p.at.map(Math.round).join(" ")} ${at}`;
  out.push("", `[${town.key}]`, `front "${box.min.map(Math.round).join(" ")}" "${box.max.map(Math.round).join(" ")}"`);
  for (const g of new Set(gates)) out.push(`gate ${g}`);
  const ahead = (p) => next(p)?.at ?? town.claim;
  for (const p of attack) out.push(line("attack", p, faces(p, ahead(p)))); // along the way to the console
  for (const p of defend) out.push(line("defend", p, p === hub.p ? faces(p, ahead(attack[0] ?? p)) : (faces(p, ahead(p)) + 180) % 360)); // towards who comes
  Object.assign(town, { attack, defend, doorsIn, front: box, toClaim });
}

// nothing in a place that must stay empty (the hive's AFK room): keepout.mjs (the front boxes are left out: they are corners, not spots)
refuseKeptOutText(NAME, out.filter((l) => /^(attack|defend) /.test(l)), "siegespots");
mkdirSync(OUT, { recursive: true });
const spots = join(OUT, `${NAME}_siege_spots.ini`);
writeFileSync(spots, out.join("\r\n") + "\r\n", "latin1");

// ---------------------------------------------------------------------------------------------- the bots' files
const keep = points.filter((p) => !(p.laid && p.flags & F.DELETED));
keep.forEach((p, i) => (p.n = i)); // the everyday ones keep their numbers
if (keep.length > MOST) throw new Error(`${keep.length} waypoints, over the ${MOST} RCBot holds`);
for (const p of keep) p.paths = p.paths.filter((n) => points[n].n !== undefined).map((n) => points[n].n);
const bytes = Buffer.alloc(HEADER + keep.reduce((n, p) => n + 18 + p.paths.length * 2, 0));
rcw.copy(bytes, 0, 0, HEADER);
bytes.writeInt32LE(keep.length, 16);
let o = HEADER;
for (const p of keep) {
  bytes.writeInt32LE(p.flags | 0, o);
  p.at.forEach((v, k) => bytes.writeFloatLE(v, o + 4 + k * 4));
  o += 16;
}
for (const p of keep) {
  o = bytes.writeInt16LE(p.paths.length, o);
  for (const n of p.paths) o = bytes.writeInt16LE(n, o);
}
// the table of who sees whom: the old one's rows, and a line for each pair with a new one in it
const size = (n) => Math.ceil((n * n) / 8);
const old = existsSync(RCV) ? readFileSync(RCV) : null;
const table = old && old.length === size(file.length) ? Buffer.alloc(size(keep.length)) : null;
if (table) {
  const N = keep.length;
  for (let i = 0; i < N; i++)
    for (let j = 0; j < N; j++) {
      let seen;
      if (i < everyday && j < everyday) {
        const at = i * file.length + j;
        seen = (old[at >> 3] >> (at & 7)) & 1;
      } else seen = i === j || (dist(keep[i].at, keep[j].at) <= SEES && space.sees(keep[i].at, [keep[j].at[0], keep[j].at[1], keep[j].at[2] + 16]));
      if (seen) table[(i * N + j) >> 3] |= 1 << ((i * N + j) & 7);
    }
  bytes.writeInt32LE(bytes.readInt32LE(12) & ~F_VISIBILITY, 12);
} else bytes.writeInt32LE(bytes.readInt32LE(12) | F_VISIBILITY, 12);
const back = readRcw(bytes).waypoints;
if (back.length !== keep.length || back.some((w, i) => w.paths.join() !== keep[i].paths.join() || w.flags !== (keep[i].flags | 0))) throw new Error("the .rcw does not read back as written");
refuseKeptOut(NAME, keep.map((p) => p.at), "siegespots' waypoints");
writeFileSync(join(OUT, `${NAME}.rcw`), bytes);
if (table) writeFileSync(join(OUT, `${NAME}.rcv2`), table);
console.log(`wrote ${OUT}: ${keep.length} waypoints, ${keep.length - everyday} of them for sieges${table ? "" : "; no .rcv2 that fits the old .rcw: RCBot works it out when the map is first loaded"}`);

// ---------------------------------------------------------------------------------------------- the pictures
if (option("plan")) {
  mkdirSync(option("plan"), { recursive: true });
  for (const town of towns.filter((t) => t.attack)) {
    const seen = points.filter((p) => p.town === town && town.toClaim.has(p));
    const min = [0, 1].map((k) => Math.min(...seen.map((p) => p.at[k])) - 160);
    const max = [0, 1].map((k) => Math.max(...seen.map((p) => p.at[k])) + 160);
    const S = Math.max(0.1, Math.min(0.5, 1500 / Math.max(max[0] - min[0], max[1] - min[1])));
    const cv = new Canvas(Math.ceil((max[0] - min[0]) * S), Math.ceil((max[1] - min[1]) * S), [16, 17, 22]);
    const X = (x) => (x - min[0]) * S;
    const Y = (y) => (max[1] - y) * S;
    const low = Math.min(...seen.map((p) => p.at[2]));
    const high = Math.max(...seen.map((p) => p.at[2])) - low || 1;
    // the ground a siege is fought on, the higher the lighter
    for (let y = 0; y < cv.h; y++)
      for (let x = 0; x < cv.w; x++) {
        const place = grid.at(min[0] + (x + 0.5) / S, max[1] - (y + 0.5) / S);
        const first = layer.spots(place);
        let top = null;
        for (let s = first; first >= 0 && s < first + layer.count[place]; s++)
          if (flood.far[s] !== undefined && inBox([grid.x(place), grid.y(place), layer.floor[s] + FEET], town.box) && layer.floor[s] < low + high + 100 && (top === null || layer.floor[s] > top)) top = layer.floor[s];
        if (top !== null) {
          const v = 60 + 110 * Math.max(0, Math.min(1, (top + FEET - low) / high));
          cv.set(x, y, [v, v, v + 8]);
        }
      }
    for (const p of seen) for (const [q] of p.to) if (q.town === town && dist(p.at, q.at) < 1000) cv.line(X(p.at[0]), Y(p.at[1]), X(q.at[0]), Y(q.at[1]), [96, 110, 96]);
    const f = town.front;
    for (const [a, b, c, d] of [[f.min[0], f.min[1], f.max[0], f.min[1]], [f.max[0], f.min[1], f.max[0], f.max[1]], [f.max[0], f.max[1], f.min[0], f.max[1]], [f.min[0], f.max[1], f.min[0], f.min[1]]]) cv.line(X(a), Y(b), X(c), Y(d), [255, 220, 0]);
    for (const d of town.doorsIn) for (const r of [13, 14, 15]) cv.circle(X(d.at[0]), Y(d.at[1]), r, [70, 230, 110]);
    for (const [list, colour] of [[town.attack, [255, 70, 60]], [town.defend, [0, 170, 255]]])
      for (const p of list) cv.rect(Math.round(X(p.at[0])) - 4, Math.round(Y(p.at[1])) - 4, 9, 9, colour);
    for (const r of [8, 9, 10, 11]) cv.circle(X(town.claim[0]), Y(town.claim[1]), r, [255, 220, 0]);
    const to = join(option("plan"), `${NAME}-siege-${town.key}.png`);
    writeFileSync(to, cv.png());
    console.log(`drew ${to}`);
  }
}

if (process.argv.includes("deploy")) {
  for (const to of new Set([MAPS, join(HERE, "..", "H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp", "maps", NAME)])) {
    if (!existsSync(to)) continue;
    const there = join(to, "siege_spots.ini");
    if (existsSync(there) && text(there) !== text(spots) && !process.argv.includes("--force")) {
      console.log(`${there} says something else: kept (--force writes over it)`);
      failed = true;
      continue;
    }
    copyFileSync(spots, there);
    console.log(`copied to ${there}`);
  }
  copyFileSync(join(OUT, `${NAME}.rcw`), RCW);
  if (table) copyFileSync(join(OUT, `${NAME}.rcv2`), RCV);
  console.log(`copied to ${RCW}${table ? " and its .rcv2" : ""}`);
}
process.exit(failed ? 1 : 0);
