// darkspots.mjs: where a mutant may turn up on a roleplay map, and the ways it walks from there to a player (msscript's
// src/plugin/lurkers.cpp), for any map with a compiled .bsp with light in it.
//
//   node darkspots.mjs <map>            write export-map\<map>\out\<map>_mutants.txt
//   node darkspots.mjs <map> deploy     and copy it into H9XASH\ts\addons\msscript\mutants\<map>.txt, where the plugin reads it
//   node darkspots.mjs <map> --ts=<folder> --out=<file>    read a ts folder that is not installed, write to a file
//
// WHAT IT READS
//   H9XASH\ts\maps\<map>.bsp                  the floors, the light on them, the room round a spot, what is seen from it
//   configs\tsrp_roamspots_<map>.cfg          the roaming citizens' places, counted as places a player walks to (optional)
//   configs\arp\maps\<map>\npcs.ini           the shopkeepers, whom no spot is near (optional)
//   configs\arp\maps\<map>\ports.ini          the spaceport's people, the same (optional)
//   configs\arp\maps\<map>\jailmod.ini        the jail's cells, which no spot is near (optional)
//   configs\arp\maps\<map>\<map>.sql          the properties' doors (optional)
//
// PUBLIC GROUND is the floor reached on foot from the public places (the arrivals of the map's teleports, else its player
// starts) with every property's door shut: no home, room or shop gets a mutant. Left out of it: water, what a trigger_hurt
// covers, and pits (floor with no way back and with nothing on it).
//
// WHICH SPOTS. A spot is public ground with light data under it and room for a standing player, no NPC within NPC_REACH on
// the same storey, no jail cell or player start within ROOM_REACH, and not in a ship's bay (info_h9_dock). First every dark one (the floor within LIGHT_REACH is darker
// than smak's DARK_FLOOR with the map's lights as they start), the most secluded first, each APART from those taken. Then, place by
// place, the darkest floor there is until each place a player walks to has ENOUGH spots that will do for it: NEAR to FAR away,
// on its own storey, joined to it by a walk, and out of its sight. A spot marked "big" has room for the widest mutants.
//
// THE WAYS. A net of points over the public ground, WAY_APART from each other, and the links between them: straight walks with no
// step over 18 units and no door in between. Every spot is a point of it.
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { readBsp, contentsAt, leafAt, visibleFrom, CONTENTS } from "../smak/core/maps/bsp.mjs";
import { DARK_FLOOR, floorSamples, stylesCounted } from "../smak/check/maps/light.mjs";
import { reachOf } from "../smak/check/maps/reach.mjs";
import { traceSolid } from "../smak/check/maps/skygaps.mjs";
import { refuseKeptOutText } from "./keepout.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const NAME = process.argv[2];
if (!NAME || NAME === "deploy") {
  console.error("usage: node darkspots.mjs <map> [deploy]");
  process.exit(2);
}
const option = (name) => process.argv.find((a) => a.startsWith(`--${name}=`))?.slice(name.length + 3);
const TS = option("ts") ?? join(HERE, "..", "H9XASH", "ts");
const CONFIGS = join(TS, "addons", "amxmodx", "configs");

const CELL = 16;
const LIGHT_REACH = 64; // the floor looked at round a spot
const FEET = 36; // a standing player's origin over the floor
const EYES = 64; // and the eyes
const NPC_REACH = 512;
const ROOM_REACH = 448; // from a player start or a jail's cell
const STOREY = 128;
const APART = 320;
const NEAR = 600; // the plugin's LURK_NEAR
const FAR = 2400; // and LURK_FAR
const OWN_FLOOR = 160; // and LURK_FLOOR
const ENOUGH = 4;
const PLACE_APART = 192; // between the places the spots are chosen for
const TRY_APART = 64; // between the floor looked at for a spot
const WAY_APART = 160;
const LEAST_GROUND = 400; // cells: a smaller part of the ground has no places and no spots
const MOST = 1024; // spots; the plugin's LURK_NODES is 4096, spots and ways together (16,384 on a Strategy map: CAP below)
const MOST_LINKS = 8; // the plugin's LURK_LINKS
const BIG_ROOM = 56; // a wide mutant's middle fits this far each way too

const bsp = readBsp(readFileSync(join(TS, "maps", `${NAME}.bsp`)));
const ents = bsp.entities.map((e) => Object.fromEntries(e));
const dist = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
const readText = (file) => (existsSync(file) ? readFileSync(file, "latin1") : "");
const point = (text) => text.trim().split(/\s+/).map(Number);
const originsIn = (file) => [...readText(file).matchAll(/^origin\s*=?\s*"?([^"\r\n]+)"?/gm)].map((m) => point(m[1]));
const boxOf = (e) => bsp.models[Number(e.model.slice(1))];
const brushes = (test) => ents.filter((e) => test(e) && /^\*\d+$/.test(e.model ?? ""));

// ── the public ground ──
const mapDir = join(CONFIGS, "arp", "maps", NAME);
const shut = [...new Set([...readText(join(mapDir, `${NAME}.sql`)).matchAll(/INTO arp_doors VALUES \('t\|([^']+)'/g)].map((m) => m[1]))];
{
  const names = new Set(ents.map((e) => e.targetname));
  const missing = shut.filter((d) => !names.has(d));
  if (missing.length) throw new Error(`${NAME}.sql names property doors the map does not have: ${missing.join(" ")}`);
}
const ends = new Set(ents.filter((e) => e.classname === "trigger_teleport").map((e) => e.target));
const from = ents.filter((e) => e.classname === "info_teleport_destination" && ends.has(e.targetname)).map((e) => e.targetname);
const walk = reachOf(bsp, { ...(from.length ? { from } : {}), ...(shut.length ? { shut } : {}), parts: false, cell: CELL, graph: true });
const { flood, layer, grid } = walk.graph;
console.log(`walked with the ${shut.length} property doors shut, from ${from.length ? from.join(" ") : "the player starts"}`);

const inBox = ([x, y, z], box, grow = 0) =>
  x >= box.mins[0] - grow && x <= box.maxs[0] + grow && y >= box.mins[1] - grow && y <= box.maxs[1] + grow && z >= box.mins[2] - grow && z <= box.maxs[2] + grow;
const hurts = brushes((e) => e.classname === "trigger_hurt").map(boxOf);
const property = new Set(shut);
const shutDoors = brushes((e) => /^(func_door|func_door_rotating|momentary_door)$/.test(e.classname) && !property.has(e.targetname)).map((e) => ({ box: boxOf(e), model: Number(e.model.slice(1)) }));

/** The cells of the ground: where, and the four beside them that are walked to and from with no jump. */
const cells = [];
const numberOf = new Map();
const dropped = { water: 0, hurt: 0, door: 0, pit: 0 };
flood.far.forEach((far, spot) => {
  if (far === undefined) return;
  const at = [grid.x(layer.place[spot]), grid.y(layer.place[spot]), layer.floor[spot]];
  const feet = [at[0], at[1], at[2] + 4];
  const middle = [at[0], at[1], at[2] + FEET];
  if (contentsAt(bsp, feet) !== CONTENTS.EMPTY) return void dropped.water++;
  if (hurts.some((box) => inBox(feet, box, 16) || inBox(middle, box, 16))) return void dropped.hurt++;
  if (shutDoors.some((d) => inBox(middle, d.box, 40) && contentsAt(bsp, middle, { hull: 1, model: d.model }) === CONTENTS.SOLID)) return void dropped.door++;
  numberOf.set(spot, cells.length);
  cells.push({ spot, at, beside: [-1, -1, -1, -1], part: -1, owner: -1, walk: 0 });
});
for (const c of cells) for (let way = 0; way < 4; way++) c.beside[way] = numberOf.get(flood.links[c.spot * 4 + way]) ?? -1;

// ── its parts: floor joined by walks (a lift, a ladder or a teleport joins two parts for a player, not for a mutant) ──
const parts = [];
cells.forEach((first, number) => {
  if (first.part >= 0) return;
  const part = { number: parts.length, cells: [], mins: [...first.at], maxs: [...first.at] };
  parts.push(part);
  first.part = part.number;
  const stack = [number];
  while (stack.length) {
    const c = cells[stack.pop()];
    part.cells.push(c);
    for (let i = 0; i < 3; i++) {
      part.mins[i] = Math.min(part.mins[i], c.at[i]);
      part.maxs[i] = Math.max(part.maxs[i], c.at[i]);
    }
    for (const o of c.beside)
      if (o >= 0 && cells[o].part < 0) {
        cells[o].part = part.number;
        stack.push(o);
      }
  }
});
const middles = ents
  .filter((e) => e.classname !== "worldspawn" && !/^(light|ambient|info_texlights|trigger_hurt|multi_)/.test(e.classname ?? ""))
  .map((e) => (e.origin ? point(e.origin) : /^\*\d+$/.test(e.model ?? "") ? boxOf(e).mins.map((v, i) => (v + boxOf(e).maxs[i]) / 2) : null))
  .filter(Boolean);
for (const part of parts) {
  const trapped = part.cells.filter((c) => walk.trapped(c.at[0], c.at[1], c.at[2] + 1)).length > part.cells.length / 2;
  const empty = !middles.some((m) => inBox(m, { mins: part.mins, maxs: [part.maxs[0], part.maxs[1], part.maxs[2] + 192] }, 32));
  part.pit = trapped && empty;
  if (part.pit) dropped.pit += part.cells.length;
  part.used = !part.pit && part.cells.length >= LEAST_GROUND;
}

// ── the light ──
const lit = new Map();
const litCell = (v) => Math.floor(v / LIGHT_REACH);
floorSamples(bsp, (p, light, area) => {
  const key = `${litCell(p[0])},${litCell(p[1])}`;
  if (!lit.has(key)) lit.set(key, []);
  lit.get(key).push([...p, light, area]);
}, stylesCounted(bsp, "start"));
if (!lit.size) throw new Error(`${NAME}.bsp has no light on its floors: compile it with hlrad`);
/** The mean light of the floor round a spot, 0 to 255, or null where none is lit. */
function lightAt([x, y, z]) {
  let sum = 0;
  let floor = 0;
  for (let i = -1; i <= 1; i++)
    for (let j = -1; j <= 1; j++)
      for (const [px, py, pz, light, area] of lit.get(`${litCell(x) + i},${litCell(y) + j}`) ?? []) {
        if (Math.hypot(px - x, py - y) > LIGHT_REACH || pz > z || pz < z - FEET * 2) continue;
        sum += light * area;
        floor += area;
      }
  return floor ? sum / floor : null;
}

/** Points picked from a list, each `apart` from the others. */
function spread(list, apart, atOf) {
  const taken = new Map();
  const key = (v) => Math.floor(v / apart);
  return list.filter((one) => {
    const at = atOf(one);
    const [i, j, k] = at.map(key);
    for (let a = -1; a <= 1; a++)
      for (let b = -1; b <= 1; b++)
        for (let c = -1; c <= 1; c++) if (taken.get(`${i + a},${j + b},${k + c}`)?.some((o) => dist(o, at) < apart)) return false;
    const here = `${i},${j},${k}`;
    if (!taken.has(here)) taken.set(here, []);
    taken.get(here).push(at);
    return true;
  });
}
// how far each cell is from the edge of the ground, in cells, 8 at the most: a point in the middle of a street comes before one at its wall
for (const c of cells) c.clear = c.beside.some((o) => o < 0) ? 1 : 0;
for (let ring = cells.filter((c) => c.clear), n = 2; n <= 8; n++) {
  const next = [];
  for (const c of ring) for (const o of c.beside) if (o >= 0 && !cells[o].clear) (cells[o].clear = n), next.push(cells[o]);
  ring = next;
}
for (const c of cells) c.clear ||= 8;

// ── the places a player walks to ──
const ground = parts.filter((p) => p.used).flatMap((p) => p.cells);
if (!ground.length) throw new Error(`${NAME} has no public ground`);
const groundAt = new Map();
for (const c of ground) {
  const key = `${c.at[0]},${c.at[1]}`;
  if (!groundAt.has(key)) groundAt.set(key, []);
  groundAt.get(key).push(c);
}
/** The cell of the ground under a standing player's origin, or null. */
function under([x, y, z]) {
  let best = null;
  for (let i = -1; i <= 1; i++)
    for (let j = -1; j <= 1; j++)
      for (const c of groundAt.get(`${(Math.round(x / CELL) + i) * CELL},${(Math.round(y / CELL) + j) * CELL}`) ?? [])
        if (z - c.at[2] > -20 && z - c.at[2] < 72 && (!best || dist(c.at, [x, y, z]) < dist(best.at, [x, y, z]))) best = c;
  return best;
}
const wide = [...ground].sort((a, b) => b.clear - a.clear);
const origin = (c) => [c.at[0], c.at[1], c.at[2] + FEET];
const places = spread(wide, PLACE_APART, (c) => c.at).map((c) => ({ at: origin(c), part: c.part }));
const roam = [...readText(join(CONFIGS, `tsrp_roamspots_${NAME}.cfg`)).matchAll(/^roamspot\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)/gm)].map((m) => [Number(m[2]), Number(m[3]), Number(m[4])]);
let roamOff = 0;
const roamPlaces = [];
for (const at of roam) {
  const c = under(at);
  if (c) roamPlaces.push({ at, part: c.part });
  else roamOff++;
}

// ── the spots ──
const npcs = [...originsIn(join(mapDir, "npcs.ini")), ...originsIn(join(mapDir, "ports.ini"))];
const rooms = [...originsIn(join(mapDir, "jailmod.ini")), ...ents.filter((e) => /^info_player_(start|deathmatch|terrorist|counterterrorist)$/.test(e.classname) && e.origin).map((e) => point(e.origin))];
const beside = (list, reach) => ([x, y, z]) => list.some((n) => Math.hypot(n[0] - x, n[1] - y) < reach && Math.abs(n[2] - z) < STOREY);
const nearNpc = beside(npcs, NPC_REACH);
const inRoom = beside(rooms, ROOM_REACH);
const bays = ents.filter((e) => e.classname === "info_h9_dock" && e.origin && e.size).map((e) => {
  const at = point(e.origin);
  const half = point(e.size).map((v) => v / 2);
  return { mins: at.map((v, i) => v - half[i]), maxs: at.map((v, i) => v + half[i]) };
});
const inBay = (at) => bays.some((box) => inBox(at, box, 64));
const free = (at, hull) => contentsAt(bsp, at, { hull }) === CONTENTS.EMPTY;
const big = ([x, y, z]) => [[0, 0], [1, 0], [-1, 0], [0, 1], [0, -1]].every(([i, j]) => free([x + i * BIG_ROOM, y + j * BIG_ROOM, z], 2));
const walls = brushes((e) => /^(func_wall|func_door|func_door_rotating|func_breakable)$/.test(e.classname) && !(Number(e.rendermode ?? 0) && Number(e.renderamt ?? 255) < 255)).map((e) => bsp.models[Number(e.model.slice(1))]);
const clearLine = (a, b) => {
  if (traceSolid(bsp, bsp.models[0].headNodes[0], a, b)) return false;
  return !walls.some((m) => {
    for (let i = 0; i < 3; i++) if (Math.max(a[i], b[i]) < m.mins[i] || Math.min(a[i], b[i]) > m.maxs[i]) return false;
    return traceSolid(bsp, m.headNodes[0], a, b);
  });
};
/** Whether a player standing at one place sees the body at the other (the plugin's own three lines). */
const seen = (place, spot) => {
  const eyes = [place[0], place[1], place[2] - FEET + EYES];
  return [8, 40, 72].some((h) => clearLine(eyes, [spot[0], spot[1], spot[2] - FEET + h]));
};

const left = { unlit: 0, npc: 0, room: 0, bay: 0 };
const tried = [];
for (const c of spread([...ground].sort((a, b) => a.clear - b.clear), TRY_APART, (one) => one.at)) {
  const at = origin(c);
  const light = lightAt(at);
  if (light === null) left.unlit++;
  else if (nearNpc(at)) left.npc++;
  else if (inRoom(at)) left.room++;
  else if (inBay(at)) left.bay++;
  else if (free([at[0], at[1], at[2] + 1], 1)) tried.push({ at, light, part: c.part, cell: c });
}
const placeLeaves = places.map((p) => leafAt(bsp, p.at));
for (const s of tried) {
  if (s.light >= DARK_FLOOR) continue;
  const leaves = visibleFrom(bsp, leafAt(bsp, s.at));
  const set = leaves && new Set(leaves);
  s.exposed = placeLeaves.filter((l) => !set || set.has(l)).length;
}
const dark = tried.filter((s) => s.light < DARK_FLOOR).sort((a, b) => a.exposed - b.exposed || a.light - b.light);
const taken = [];
const apartFrom = (s, apart) => taken.every((t) => dist(t.at, s.at) >= apart);
for (const s of dark) if (taken.length < MOST / 2 && apartFrom(s, APART)) taken.push(s);
const darkTaken = taken.length;

const rightFor = (p, s) => {
  if (s.part !== p.part || Math.abs(s.at[2] - p.at[2]) >= OWN_FLOOR) return false;
  const far = dist(s.at, p.at);
  return far >= NEAR + 32 && far <= FAR - 32 && !seen(p.at, s.at);
};
const byLight = [...tried].sort((a, b) => a.light - b.light);
for (const p of places) {
  let has = 0;
  for (const s of taken) if (rightFor(p, s) && ++has >= ENOUGH) break;
  if (has >= ENOUGH || taken.length >= MOST) continue;
  for (const s of byLight) {
    if (s.part !== p.part || !apartFrom(s, APART / 2) || !rightFor(p, s)) continue;
    taken.push(s);
    if (++has >= ENOUGH || taken.length >= MOST) break;
  }
}
if (!taken.length) throw new Error(`${NAME} has no spot`);
for (const s of taken) s.big = big(s.at);

// ── the ways ──
const numberAt = new Map(cells.map((c, i) => [c, i]));
/** Whether a body walks straight from one cell to another, over the cells the line crosses. */
function straight(a, b) {
  const steps = Math.max(1, Math.ceil(Math.hypot(b.at[0] - a.at[0], b.at[1] - a.at[1]) / (CELL / 2)));
  let here = a;
  for (let n = 1; n <= steps; n++) {
    const x = Math.round((a.at[0] + ((b.at[0] - a.at[0]) * n) / steps) / CELL) * CELL;
    const y = Math.round((a.at[1] + ((b.at[1] - a.at[1]) * n) / steps) / CELL) * CELL;
    const dx = Math.sign(x - here.at[0]);
    const dy = Math.sign(y - here.at[1]);
    if (!dx && !dy) continue;
    const step = (c, i, j) => (c.beside.map((o) => cells[o]).find((o) => o && o.at[0] === c.at[0] + i * CELL && o.at[1] === c.at[1] + j * CELL) ?? null);
    if (dx && dy) {
      const one = step(here, dx, 0);
      const other = step(here, 0, dy);
      here = one && other ? step(one, 0, dy) : null;
    } else here = step(here, dx, dy);
    if (!here || here.at[0] !== x || here.at[1] !== y) return false;
  }
  return Math.abs(here.at[2] - b.at[2]) < 18;
}
const nodes = taken.map((s) => s.cell);
{
  const held = new Map();
  const key = (c) => c.at.map((v) => Math.floor(v / WAY_APART));
  const put = (c) => {
    const k = key(c).join();
    if (!held.has(k)) held.set(k, []);
    held.get(k).push(c);
  };
  nodes.forEach(put);
  for (const c of wide) {
    const [i, j, k] = key(c);
    let close = false;
    for (let a = -1; a <= 1 && !close; a++)
      for (let b = -1; b <= 1 && !close; b++)
        for (let d = -1; d <= 1 && !close; d++) close = held.get([i + a, j + b, k + d].join())?.some((o) => dist(o.at, c.at) < WAY_APART) ?? false;
    if (!close) nodes.push(c), put(c);
  }
}
/** Each cell's nearest node on foot; then the pairs of nodes whose ground meets, with the cell between them. */
function meetings() {
  for (const c of ground) (c.owner = -1), (c.walk = 0);
  let ring = [];
  nodes.forEach((c, n) => ((c.owner = n), ring.push(c)));
  for (let far = 1; ring.length; far++) {
    const next = [];
    for (const c of ring)
      for (const o of c.beside)
        if (o >= 0 && cells[o].owner < 0) {
          cells[o].owner = c.owner;
          cells[o].walk = far;
          next.push(cells[o]);
        }
    ring = next;
  }
  const pairs = new Map();
  for (const c of ground)
    for (const o of c.beside) {
      if (o < 0 || cells[o].owner <= c.owner || c.owner < 0) continue;
      const k = c.owner * 65536 + cells[o].owner;
      const walked = c.walk + cells[o].walk + 1;
      if (!pairs.has(k) || walked < pairs.get(k).walked) pairs.set(k, { a: c.owner, b: cells[o].owner, walked, at: c });
    }
  return [...pairs.values()];
}
let pairs = meetings();
for (let round = 0; round < 4; round++) {
  const had = new Set(nodes);
  for (const p of pairs) if (!straight(nodes[p.a], nodes[p.b]) && !had.has(p.at) && p.at.walk > 2) had.add(p.at), nodes.push(p.at);
  pairs = meetings();
}
const links = nodes.map(() => []);
let bent = 0;
const root = nodes.map((_, i) => i);
const find = (i) => {
  while (root[i] !== i) i = root[i] = root[root[i]];
  return i;
};
pairs.sort((a, b) => a.walked - b.walked);
const join2 = (p) => {
  links[p.a].push(p.b);
  links[p.b].push(p.a);
  root[find(p.a)] = find(p.b);
};
for (const p of pairs) if (links[p.a].length < MOST_LINKS && links[p.b].length < MOST_LINKS && straight(nodes[p.a], nodes[p.b])) join2(p);
for (const p of pairs) if (find(p.a) !== find(p.b) && links[p.a].length < MOST_LINKS && links[p.b].length < MOST_LINKS) join2(p), bent++;
// the plugin holds 4,096 points on a map, 16,384 on a Strategy map (h9_st_: lurkers.cpp, A STRATEGY MAP'S NET; LURK_NODES_ST)
const CAP = /^h9_st_/i.test(NAME) ? 16384 : 4096;
if (nodes.length > CAP) throw new Error(`${nodes.length} points: the plugin holds ${CAP} on this map`);

const lines = [
  `// ${NAME}: the places where a mutant may turn up (msscript_mutants; docs\\COMMANDS.txt), and the ways from them.`,
  `// Written by export-map\\darkspots.mjs ${NAME}: do not edit.`,
  "// spot <x> <y> <z> [big]   (a standing player's origin; big: room for the widest mutants)",
  "// way <x> <y> <z>          a point on the way; the points, spots too, are numbered from 1 in the order they stand here",
  "// link <a> <b>             a straight walk between two points, both ways",
  ...taken.map((s) => `spot ${s.at.map(Math.round).join(" ")}${s.big ? " big" : ""}`),
  ...nodes.slice(taken.length).map((c) => `way ${origin(c).map(Math.round).join(" ")}`),
  ...links.flatMap((to, a) => to.filter((b) => b > a).map((b) => `link ${a + 1} ${b + 1}`)),
];
// no spot or way in a place that must stay empty (the hive's AFK room): keepout.mjs
refuseKeptOutText(NAME, lines, "darkspots");
const out = option("out") ?? join(HERE, NAME, "out", `${NAME}_mutants.txt`);
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, lines.join("\r\n") + "\r\n");

// ── what it is worth ──
const count = (list) => {
  const n = list.map((p) => taken.filter((s) => rightFor(p, s)).length);
  const none = n.filter((v) => !v).length;
  const few = n.filter((v) => v && v < ENOUGH).length;
  return `${list.length - none} of ${list.length} have a spot (${few} of them fewer than ${ENOUGH}), ${n.sort((a, b) => a - b)[n.length >> 1]} in the middle`;
};
console.log(`${NAME}: ${taken.length} spots, ${darkTaken} of them dark (${taken.filter((s) => s.big).length} big), ${nodes.length} points, ${links.reduce((a, l) => a + l.length, 0) / 2} links (${bent} not straight)`);
console.log(`places a player walks to, ${NEAR} to ${FAR} from a spot on the same storey, joined to it and out of its sight: ${count(places)}`);
if (roam.length) console.log(`the citizens' places (${roamOff} more are not on public ground): ${count(roamPlaces)}`);
console.log(`left out of the ground: ${dropped.water} cells of water, ${dropped.hurt} that hurt, ${dropped.door} in a door, ${dropped.pit} in pits, ${parts.filter((p) => !p.pit && !p.used).length} parts under ${LEAST_GROUND} cells`);
console.log(`no spot: ${left.unlit} with no light data under them, ${left.npc} within ${NPC_REACH} of one of ${npcs.length} NPCs, ${left.room} within ${ROOM_REACH} of a player start or a cell, ${left.bay} in one of ${bays.length} ship's bays`);
for (const p of parts.filter((one) => one.used || one.pit).sort((a, b) => b.cells.length - a.cells.length))
  console.log(`  ${p.pit ? "pit " : ""}${p.cells.length} cells, ${p.mins.map(Math.round).join(" ")} to ${p.maxs.map(Math.round).join(" ")}: ${taken.filter((s) => s.part === p.number).length} spots, places ${count(places.filter((one) => one.part === p.number))}`);

if (process.argv.includes("deploy")) {
  const to = join(TS, "addons", "msscript", "mutants", `${NAME}.txt`);
  mkdirSync(dirname(to), { recursive: true });
  copyFileSync(out, to);
  console.log(`copied to ${to}`);
}
