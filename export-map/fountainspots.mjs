// fountainspots.mjs -- where the drinking fountains of a map hang (ARP_H9Fountains; docs\COMMANDS.txt, arp_h9_fountains).
//
//   node fountainspots.mjs <map> [deploy] [each=5] [bsp=<file>] [out=<folder>] [look=<folder>] [models=<folder>]
//
// Reads the compiled map and the files of configs\arp\maps\<map>, for any map, and writes configs\arp\maps\<map>\fountains.ini: `each` fountains for every
// zone of zones.ini (a map without zones is one). Nothing is set by hand.
//
//   1. The map is walked on foot with every property door shut: what is walked is ground everyone walks. Of that a place counts only when it lies on open
//      ground with every other door shut too, so a shop, a bar or a back room with a door of its own is out.
//   2. There a fountain goes flat on a wall: one face of one texture behind its whole plate, that is no window, door, sign or lamp, level floor below and
//      open ground before it as wide as three people, lit and paved, with no step or corner beside it. It keeps clear of doors, ladders, lifts, buttons, triggers, spawns, props, bays of ships and every place
//      that the files of the map name (NPCs, consoles, jails, dumpsters), and out of the sight of every salesman near it: a shop without a door is a shop.
//   3. The first of a zone is where the most ground is near and the light is good; each of the next is far from the ones there are.
//
// look=<folder> writes a picture of each place with the fountain in it; models=<folder> is where models\h9\fountain.mdl is when the game has none yet.
import { copyFileSync, existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { facePolygon, readBsp } from "../smak/core/maps/bsp.mjs";
import { reachOf } from "../smak/check/maps/reach.mjs";
import { floorSamples, stylesCounted } from "../smak/check/maps/light.mjs";
import { refuseKeptOutText } from "./keepout.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const NAME = process.argv[2];
if (!NAME || NAME === "deploy") {
  console.error("usage: node fountainspots.mjs <map> [deploy] [each=5] [bsp=<file>] [out=<folder>] [look=<folder>] [models=<folder>]");
  process.exit(2);
}
const option = (name, otherwise) => process.argv.find((a) => a.startsWith(`${name}=`))?.slice(name.length + 1) ?? otherwise;
const TS = join(HERE, "..", "H9XASH", "ts");
const MASTER = join(HERE, "..", "H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp", "maps", NAME);
const MAPS = existsSync(MASTER) ? MASTER : join(TS, "addons", "amxmodx", "configs", "arp", "maps", NAME);
const EACH = Number(option("each", 5));

// the fountain (models/h9/fountain.mdl): half its plate's width, its depth, its plate's foot and top
const HALF = 14;
const DEEP = 18;
const FOOT = 13;
const TOP = 61;
const CELL = 16;
const STEP = 18;
const BEFORE = 112; // open ground from the wall on
const OPEN = 600; // spots of 16 x 16 units that hang together with every door shut: less is a room
const APART = 600; // two fountains are no nearer to each other
const LIGHT = 24; // the least light of the floor before it, of 255
const SHOP = 800; // a salesman who is nearer than this and sees it: it would hang in his shop
const ORIGIN = 24; // the model's origin is this far before the wall
const SOFT = /grass|dirt|sand|mud|gravel|snow|soil|earth|garden|^!|water/i;
const NOT_A_WALL = /^[~+]|sky|glass|window|door|gate|sign|screen|poster|advert|light|lamp|neon|vent|grate|fence|monitor|panel|button|elev|lift|^\{|^!|logo|crate|glow|black|null|aaatrigger/i;

const text = (file) => (existsSync(join(MAPS, file)) ? readFileSync(join(MAPS, file), "latin1") : "");
const bsp = readBsp(readFileSync(option("bsp", join(TS, "maps", `${NAME}.bsp`))));
const ents = bsp.entities.map((e) => Object.fromEntries(e));
const shut = [...new Set([...text(`${NAME}.sql`).matchAll(/INTO arp_doors VALUES \('t\|([^']+)'/g)].map((m) => m[1]))];
const ends = new Set(ents.filter((e) => e.classname === "trigger_teleport").map((e) => e.target));
const from = ents.filter((e) => e.classname === "info_teleport_destination" && ends.has(e.targetname)).map((e) => e.targetname);
const start = from.length ? { from } : {};
const walk = reachOf(bsp, { ...start, shut, parts: false, cell: CELL, graph: true });
const { space, grid, layer, onFoot: flood } = walk.graph;
const closed = reachOf(bsp, { ...start, doors: "closed", parts: false, cell: CELL, graph: true }).graph;

/** The spots of a place (a layer's and its grid's) near a height, or -1. */
function spotAt(of, x, y, z, by = STEP) {
  const place = of.grid.at(x, y);
  const first = of.layer.spots(place);
  if (first < 0) return -1;
  for (let s = first; s < first + of.layer.count[place]; s++) if (Math.abs(of.layer.floor[s] - z) <= by && of.layer.slant[s] >= 0.7) return s;
  return -1;
}
// how much ground hangs together with every door shut
const room = new Map();
const sizes = [];
function roomOf(x, y, z) {
  const first = spotAt(closed, x, y, z);
  if (first < 0) return 0;
  if (!room.has(first)) {
    const number = sizes.length;
    const list = [first];
    room.set(first, number);
    for (let i = 0; i < list.length; i++) {
      const place = closed.layer.place[list[i]];
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const s = spotAt(closed, closed.grid.x(place) + dx * CELL, closed.grid.y(place) + dy * CELL, closed.layer.floor[list[i]]);
        if (s >= 0 && !room.has(s)) {
          room.set(s, number);
          list.push(s);
        }
      }
    }
    sizes.push(list.length);
  }
  return sizes[room.get(first)];
}

// ------------------------------------------------------------------------------------------ what it keeps clear of
const numbers = (s) => s.trim().split(/\s+/).map(Number);
const keep = []; // { min, max, r: from its box to the fountain's, tall: how far up and down it counts }
const add = (min, max, r, tall = 40) => keep.push({ min, max, r, tall });
for (const e of ents) {
  const at = e.origin ? numbers(e.origin) : [0, 0, 0];
  const c = e.classname;
  if (/^\*\d+$/.test(e.model ?? "")) {
    const m = bsp.models[Number(e.model.slice(1))];
    const min = m.mins.map((v, k) => v + at[k]);
    const max = m.maxs.map((v, k) => v + at[k]);
    if (/^func_(door|rot_button)|^momentary_/.test(c)) add(min, max, 96);
    else if (/^func_(train|tracktrain|plat|platrot)/.test(c)) add(min, max, 80, 900);
    else if (/^func_(ladder|button|healthcharger|recharge|conveyor|rotating|pushable|tank)/.test(c)) add(min, max, 96);
    else if (/^trigger_(hurt|push|teleport|multiple)/.test(c)) add(min, max, 112);
    else if (/^func_/.test(c) && c !== "func_illusionary") add(min, max, 12);
    else if (c === "func_illusionary") add(min, max, 6, 0);
  } else if (c === "info_h9_dock" && e.size) {
    const half = numbers(e.size).map((v) => v / 2);
    add([at[0] - half[0], at[1] - half[1], at[2] - 64], [at[0] + half[0], at[1] + half[1], at[2] + half[2] * 2], 160);
  } else if (e.origin && /^(info_player|info_teleport_destination|monster_|item_|weapon_)/.test(c)) add(at, at, 112);
  else if (e.origin && /\.mdl$/i.test(e.model ?? "")) add(at, at, 56, 64);
  else if (c === "path_corner") add(at, at, 80, 200);
}
// every place the map's files name: "origin", "spot", "claim", "terminal", a dumpster's
if (existsSync(MAPS))
  for (const file of readdirSync(MAPS).filter((f) => /\.ini$/i.test(f) && !/^(fountains|zones|propclip|storage)/i.test(f)))
    for (const line of text(file).split(/\r?\n/)) {
      if (/^\s*;/.test(line)) continue;
      const m = line.match(/(-?\d+(?:\.\d+)?)\s+(-?\d+(?:\.\d+)?)\s+(-?\d+(?:\.\d+)?)/);
      if (m) add(m.slice(1, 4).map(Number), m.slice(1, 4).map(Number), /^(npcs|ports|siege)/i.test(file) ? 224 : 128, 64);
    }
const away = (a, b) => Math.hypot(...[0, 1].map((k) => Math.max(0, a.min[k] - b.max[k], b.min[k] - a.max[k])));
const isClear = (box) => !keep.some((k) => k.min[2] - k.tall < box.max[2] && k.max[2] + k.tall > box.min[2] && away(k, box) < k.r);

const columns = new Map();
function solidAt(x, y, a, b) {
  const key = `${x},${y}`;
  if (!columns.has(key)) columns.set(key, space.blocked(x, y, "point"));
  return columns.get(key).some(([lo, hi]) => lo < b && hi > a);
}
// the light of the floors, by squares of 32 units
const lit = new Map();
floorSamples(bsp, (p, b) => {
  const key = `${Math.floor(p[0] / 32)},${Math.floor(p[1] / 32)}`;
  if (!lit.has(key)) lit.set(key, []);
  lit.get(key).push([p[2], b]);
}, stylesCounted(bsp));
/** The mean light of the floor about a place, 0 when none is known. */
function lightAt(x, y, z) {
  let [sum, n] = [0, 0];
  for (const i of [-32, 0, 32])
    for (const j of [-32, 0, 32])
      for (const [h, b] of lit.get(`${Math.floor((x + i) / 32)},${Math.floor((y + j) / 32)}`) ?? []) if (Math.abs(h - z) < 4) [sum, n] = [sum + b, n + 1];
  return n ? sum / n : 0;
}
// the world's upright faces that look along x or y, by that way and their plane, and its soft ground
const walls = new Map();
const soft = [];
const world = bsp.models[0];
for (let f = world.firstFace; f < world.firstFace + world.faceCount; f++) {
  const p = facePolygon(bsp, bsp.faces[f]);
  const min = [0, 1, 2].map((k) => Math.min(...p.map((v) => v[k])));
  const max = [0, 1, 2].map((k) => Math.max(...p.map((v) => v[k])));
  const name = bsp.textures[bsp.texinfo[bsp.faces[f].texinfo].texture]?.name ?? "";
  if (max[2] - min[2] < 1 && SOFT.test(name)) soft.push({ min, max });
  for (const k of [0, 1])
    if (max[k] - min[k] < 0.01) {
      const key = `${k},${Math.round(min[k])}`;
      if (!walls.has(key)) walls.set(key, []);
      walls.get(key).push({ at: min[k], min, max, texture: name });
    }
}
/** The wall behind a plate whose foot's middle is (x, y, z), or null: one texture behind all of it. */
function wallAt(axis, x, y, z) {
  const here = [x, y];
  const near = [-1, 0, 1].flatMap((d) => walls.get(`${axis},${Math.round(here[axis]) + d}`) ?? []);
  let texture = null;
  let at = 0;
  for (const side of [-HALF - 2, 0, HALF + 2])
    for (const up of [FOOT, 36, TOP + 2]) {
      const [a, h] = [here[1 - axis] + side, z + up];
      const w = near.find((n) => Math.abs(n.at - here[axis]) < 1.5 && n.min[1 - axis] <= a && n.max[1 - axis] >= a && n.min[2] <= h && n.max[2] >= h);
      if (!w || NOT_A_WALL.test(w.texture) || (texture !== null && (w.texture !== texture || Math.abs(w.at - at) > 0.05))) return null;
      texture = w.texture;
      at = w.at;
    }
  return { texture, at };
}

// ------------------------------------------------------------------------------------------ every place one can hang
const zones = [...text("zones.ini").matchAll(/^"([^"]+)"\s*\{\s*"boundaries1"\s+"([^"]+)"\s*"boundaries2"\s+"([^"]+)"/gm)].map(([, name, a, b]) => {
  const [p, q] = [numbers(a), numbers(b)];
  return { name, min: p.map((v, k) => Math.min(v, q[k])), max: p.map((v, k) => Math.max(v, q[k])), found: [] };
});
if (!zones.length) zones.push({ name: NAME, min: [-1e5, -1e5, -1e5], max: [1e5, 1e5, 1e5], found: [] });
const isPublic = (s) => s >= 0 && flood.far[s] !== undefined;
// the salesmen: every block of npcs.ini is an NPC
const sellers = text("npcs.ini")
  .split("[END]")
  .filter((b) => /^type "(shop|gunshop)/m.test(b))
  .map((b) => numbers(b.match(/^origin "([^"]+)"/m)?.[1] ?? ""))
  .filter((p) => p.length === 3);
const tell = { walked: 0, wall: 0, room: 0, near: 0, good: 0 };
for (let s = 0; s < layer.place.length; s++) {
  if (!isPublic(s) || layer.slant[s] < 0.99) continue;
  tell.walked++;
  const x = grid.x(layer.place[s]);
  const y = grid.y(layer.place[s]);
  const z = Math.round(layer.floor[s] * 8) / 8;
  for (const [dx, dy, yaw] of [[1, 0, 180], [-1, 0, 0], [0, 1, 270], [0, -1, 90]]) {
    let out = 8;
    while (out <= 34 && !solidAt(x + dx * out, y + dy * out, z + 20, z + TOP)) out++;
    if (out > 34) continue;
    const wall = wallAt(dx ? 0 : 1, x + dx * out, y + dy * out, z);
    if (!wall) continue;
    const foot = dx ? [wall.at, y] : [x, wall.at];
    const at = (off, side) => [foot[0] - dx * off - dy * side, foot[1] - dy * off + dx * side];
    // the wall goes on past the plate on both sides; before it are level floor and room for people to pass behind the one who drinks
    let ok = [-30, 30].every((side) => solidAt(...at(-1.5, side), z + 20, z + 60));
    for (let off = 2; ok && off <= BEFORE; off += 10) for (const side of [-24, 0, 24]) ok &&= !solidAt(...at(off, side), z + STEP + 1, z + 74);
    for (let off = 20; ok && off <= BEFORE - 16; off += 16) ok = isPublic(spotAt({ grid, layer }, ...at(off, 0), z, 4));
    // and beside it: no step, corner, beam or fence
    for (const side of [-64, -48, 48, 64]) {
      ok &&= isPublic(spotAt({ grid, layer }, ...at(24, side), z, 2));
      for (const off of [4, 20, 40]) ok &&= !solidAt(...at(off, side), z + STEP + 1, z + 74);
    }
    if (!ok) continue;
    tell.wall++;
    if (roomOf(...at(32, 0), z) < OPEN) continue;
    tell.room++;
    const a = at(0, -HALF);
    const b = at(DEEP, HALF);
    const box = { min: [Math.min(a[0], b[0]), Math.min(a[1], b[1]), z], max: [Math.max(a[0], b[0]), Math.max(a[1], b[1]), z + TOP] };
    if (!isClear(box)) continue;
    tell.near++;
    const stand = [...at(ORIGIN, 0), z + 50];
    const light = lightAt(stand[0], stand[1], z);
    if (light < LIGHT || soft.some((s) => Math.abs(s.max[2] - z) < 2 && [0, 1].every((k) => s.min[k] <= stand[k] + 16 && s.max[k] >= stand[k] - 16))) continue;
    if (sellers.some((p) => Math.hypot(...p.map((v, k) => v - stand[k])) < SHOP && space.sees([p[0], p[1], p[2] + 24], stand))) continue;
    tell.good++;
    const zone = zones.find((q) => [...foot, z + 36].every((v, k) => v >= q.min[k] && v <= q.max[k]));
    if (!zone) continue;
    let ground = 0;
    for (let i = -384; i <= 384; i += 48) for (let j = -384; j <= 384; j += 48) if (isPublic(spotAt({ grid, layer }, foot[0] + i, foot[1] + j, z, 40))) ground++;
    zone.found.push({ at: [...foot, z], yaw, ground, light, texture: wall.texture });
  }
}

// ------------------------------------------------------------------------------------------ the ones that are taken
const between = (p, q) => Math.hypot(p.at[0] - q.at[0], p.at[1] - q.at[1], 3 * (p.at[2] - q.at[2]));
for (const zone of zones) {
  zone.put = [];
  while (zone.put.length < EACH) {
    let best = null;
    for (const p of zone.found) {
      const far = Math.min(3000, ...zone.put.map((q) => between(p, q)));
      if (far < APART) continue;
      const score = far * (0.4 + p.ground / 289) * Math.min(1, 0.4 + p.light / 150);
      if (!best || score > best.score) best = { ...p, score };
    }
    if (!best) break;
    zone.put.push(best);
  }
  console.log(`${zone.name}: ${zone.found.length} places, ${zone.put.length} taken`);
  for (const p of zone.put) console.log(`  ${p.at.join(" ")} looks ${p.yaw}, ground ${p.ground}, light ${Math.round(p.light)}, on ${p.texture}`);
}
console.log(`${NAME}: ${tell.walked} spots walked, ${tell.wall} with a wall and room, ${tell.room} of them on open ground, ${tell.near} clear of everything, ${tell.good} lit, paved and outside shops`);

const lines = [
  `; fountains.ini -- ${NAME}: where the drinking fountains hang (ARP_H9Fountains, arp_h9_fountains).`,
  `; Written by export-map\\fountainspots.mjs ${NAME}: do not edit. The place is on the floor at the wall, the angle where the front looks.`,
  "; <x> <y> <z> <yaw>",
  ...zones.flatMap((zone) => [`; ${zone.name}`, ...zone.put.map((p) => [...p.at.map((v) => Number(v.toFixed(2))), p.yaw].join(" "))]),
];
// nothing in a place that must stay empty (the hive's AFK room): keepout.mjs
refuseKeptOutText(NAME, lines, "fountainspots");
const out = join(option("out", join(HERE, NAME, "out")), `${NAME}_fountains.ini`);
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, lines.join("\r\n") + "\r\n");
console.log(out);

const look = option("look");
if (look) {
  const { K, M } = await import("./lib.mjs");
  mkdirSync(look, { recursive: true });
  const all = zones.flatMap((zone) => zone.put.map((p, i) => ({ ...p, name: `${zone.name} ${i + 1}` })));
  const step = (p, way) => ORIGIN * Math.round(way((p.yaw * Math.PI) / 180));
  for (const p of all) bsp.entities.push([["classname", "ts_model"], ["model", "models/h9/fountain.mdl"], ["origin", `${p.at[0] + step(p, Math.cos)} ${p.at[1] + step(p, Math.sin)} ${p.at[2]}`], ["angles", `0 ${p.yaw} 0`]]);
  const folders = [option("models"), TS, join(TS, "..", "valve")].filter(Boolean);
  for (const p of all) {
    const turn = (p.yaw * Math.PI) / 180;
    const to = [p.at[0], p.at[1], p.at[2] + 40];
    const eye = (far, side) => [p.at[0] + Math.cos(turn) * far - Math.sin(turn) * side, p.at[1] + Math.sin(turn) * far + Math.cos(turn) * side, p.at[2] + 64];
    const shots = [eye(104, 40), eye(106, -150)].map((e) => M.drawMap(bsp, { from: e, to, width: 640, height: 480, brightness: 2.2, models: true, entities: "game", labels: false, folders }));
    const both = K.tile(shots, 2, [p.name]);
    writeFileSync(join(look, `${p.name.toLowerCase().replaceAll(" ", "_")}.png`), K.png(both.width, both.height, both.rgba));
  }
  console.log(`${all.length} pictures in ${look}`);
}

if (process.argv.includes("deploy"))
  for (const to of [join(TS, "addons", "amxmodx", "configs", "arp", "maps", NAME), MASTER])
    if (existsSync(to)) {
      copyFileSync(out, join(to, "fountains.ini"));
      console.log(`copied to ${join(to, "fountains.ini")}`);
    }
