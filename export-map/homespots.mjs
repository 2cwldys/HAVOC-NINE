// homespots.mjs -- where the storage container of each property stands (ARP_H9Homes; docs\COMMANDS.txt, arp_h9_homes).
//
//   node homespots.mjs <map> [deploy]
//
// Reads the compiled map and the property doors of configs\arp\maps\<map>\<map>.sql, for any map that has them, and
// writes configs\arp\maps\<map>\storage.ini: one line for each property. A container is made while somebody owns it. Nothing is set by hand.
//
//   1. The map is walked on foot with every property door shut (smak check/maps/reach.mjs; with jumps the walk drops into
//      rooms from over their ceilings). What is not walked is in rooms
//      behind those doors. A property's inside is the rooms on the far side of its doors; of several, the one the
//      fewest other properties open into (a flat, and not the landing before it).
//   2. A property whose door leads to ground everyone walks (a shop open to the street on another side) has the
//      rooms of a property with the same name, if there is one; else the room its door opens into.
//   3. In there the container goes flat on the floor with its back to a wall: clear of doors, of what a player
//      uses, of NPCs and of props, and where the room can still be walked everywhere round it. A corner far from the door is best.
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { readBsp } from "../smak/core/maps/bsp.mjs";
import { reachOf } from "../smak/check/maps/reach.mjs";
import { refuseKeptOutText } from "./keepout.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const NAME = process.argv[2];
if (!NAME || NAME === "deploy") {
  console.error("usage: node homespots.mjs <map> [deploy]");
  process.exit(2);
}
const TS = join(HERE, "..", "H9XASH", "ts");
const MAPS = join(TS, "addons", "amxmodx", "configs", "arp", "maps", NAME);

// the container (models/h9/homebox.mdl): its width along the wall, its depth and its height
const WIDE = 52;
const DEEP = 28;
const HIGH = 32;
const CELL = 16;
const GAP = 1; // between its back and the wall
const DOOR_CLEAR = 72; // from a door's box to the container's
const USE_CLEAR = 40; // the same for a button, a charger, an NPC
const PROP_CLEAR = 4;
const NEAR_DOOR = 40; // a body this far from a door's box stands before it
const STEP = 18;

const sql = readFileSync(join(MAPS, `${NAME}.sql`), "latin1");
const properties = new Map(
  [...sql.matchAll(/INTO arp_property VALUES \('([^']+)','((?:[^']|'')*)','[^']*','[^']*',(\d+)/g)].map((m) => [m[1], { id: m[1], name: m[2].replaceAll("''", "'"), price: Number(m[3]), doors: [] }]),
);
for (const [, door, id] of sql.matchAll(/INTO arp_doors VALUES \('t\|([^']+)','([^']+)'/g)) properties.get(id)?.doors.push(door);

const bsp = readBsp(readFileSync(join(TS, "maps", `${NAME}.bsp`)));
const ents = bsp.entities.map((e) => Object.fromEntries(e));
const shut = [...new Set([...properties.values()].flatMap((p) => p.doors))];
const ends = new Set(ents.filter((e) => e.classname === "trigger_teleport").map((e) => e.target));
const from = ents.filter((e) => e.classname === "info_teleport_destination" && ends.has(e.targetname)).map((e) => e.targetname);
const walk = reachOf(bsp, { ...(from.length ? { from } : {}), shut, parts: false, cell: CELL, graph: true });
const { space, grid, layer, onFoot: flood } = walk.graph;
const isPublic = (spot) => flood.far[spot] !== undefined;
const xOf = (spot) => grid.x(layer.place[spot]);
const yOf = (spot) => grid.y(layer.place[spot]);

/** The spots a step beside one: up or down a stair, not over a ledge. */
function* beside(spot) {
  const x = xOf(spot);
  const y = yOf(spot);
  for (const [i, j] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
    const place = grid.at(x + i * CELL, y + j * CELL);
    const first = layer.spots(place);
    if (first < 0) continue;
    for (let s = first; s < first + layer.count[place]; s++)
      if (Math.abs(layer.floor[s] - layer.floor[spot]) <= STEP && layer.slant[s] >= 0.7) yield s;
  }
}

const away = (a, b) => Math.hypot(...[0, 1].map((k) => Math.max(0, a.min[k] - b.max[k], b.min[k] - a.max[k])));
const level = (a, b, by = 0) => a.min[2] < b.max[2] + by && b.min[2] < a.max[2] + by;

/** The spots a body stands on right before a door. */
function before(door) {
  const found = [];
  const r = NEAR_DOOR;
  for (let x = door.min[0] - r; x <= door.max[0] + r; x += CELL)
    for (let y = door.min[1] - r; y <= door.max[1] + r; y += CELL) {
      const place = grid.at(x, y);
      const first = layer.spots(place);
      if (first < 0) continue;
      for (let s = first; s < first + layer.count[place]; s++)
        if (layer.slant[s] >= 0.7 && layer.floor[s] > door.min[2] - 40 && layer.floor[s] < door.max[2] - 16 && layer.ceil[s] >= layer.floor[s]) found.push(s);
    }
  return found;
}

// the rooms: what is walked from before a door without opening one
const roomOf = new Map();
const rooms = [{ public: true, spots: [], by: new Set() }];
function roomFrom(spot) {
  if (isPublic(spot)) return 0;
  if (roomOf.has(spot)) return roomOf.get(spot);
  const number = rooms.length;
  const spots = [spot];
  roomOf.set(spot, number);
  let open = false;
  for (let i = 0; i < spots.length; i++)
    for (const s of beside(spots[i])) {
      if (isPublic(s)) open = true;
      else if (!roomOf.has(s)) {
        roomOf.set(s, number);
        spots.push(s);
      }
    }
  rooms.push({ public: false, open, spots, by: new Set() });
  return number;
}
const doorsOf = (p) => space.doors.filter((d) => p.doors.includes(d.targetname));
for (const p of properties.values()) {
  p.rooms = new Set();
  for (const d of doorsOf(p))
    for (const s of before(d)) {
      const r = roomFrom(s);
      p.rooms.add(r);
      rooms[r].by.add(p.id);
    }
}
// how many property doors lie between a room and public ground
const depth = new Map([[0, 0]]);
for (let d = 0, next = [0]; next.length; d++) {
  const on = [];
  for (const r of next)
    for (const id of rooms[r].by)
      for (const o of properties.get(id).rooms)
        if (!depth.has(o)) {
          depth.set(o, d + 1);
          on.push(o);
        }
  next = on;
}

// what the container keeps clear of
const boxOf = (e) => {
  const at = (e.origin ?? "0 0 0").split(/\s+/).map(Number);
  return { min: at.map((v) => v - 8), max: at.map((v) => v + 8) };
};
const doors = space.areas.filter((a) => a.door || /^func_(door|rot_button$)/.test(a.classname));
const used = [
  ...space.areas.filter((a) => /^(func_button|func_healthcharger|func_recharge|func_tank|momentary_|func_plat|func_train|func_tracktrain|trigger_teleport|trigger_hurt|trigger_push)/.test(a.classname)),
  ...ents.filter((e) => e.origin && /^(info_player|info_teleport_destination|monster_|ts_bomb|ts_powerup|item_|weapon_|armoury)/.test(e.classname)).map(boxOf),
];
const npcFile = join(MAPS, "npcs.ini");
if (existsSync(npcFile)) for (const m of readFileSync(npcFile, "latin1").matchAll(/^origin\s+"([^"]+)"/gm)) used.push(boxOf({ origin: m[1].trim() }));
/** A model's box, from its sequences and its own header, turned with it. */
const models = new Map();
function modelBox(e) {
  const file = join(TS, e.model);
  if (!models.has(e.model)) {
    let box = null;
    if (existsSync(file)) {
      const b = readFileSync(file);
      const count = b.readInt32LE(164);
      const at = b.readInt32LE(168);
      if (count > 0) box = [0, 1, 2].map((k) => [b.readFloatLE(at + 92 + k * 4), b.readFloatLE(at + 104 + k * 4)]);
    }
    models.set(e.model, box);
  }
  const box = models.get(e.model) ?? [[-16, 16], [-16, 16], [0, 32]];
  const at = e.origin.split(/\s+/).map(Number);
  const yaw = ((Number((e.angles ?? "0 0 0").split(/\s+/)[1]) || Number(e.angle) || 0) * Math.PI) / 180;
  const scale = Number(e.scale) || 1;
  const corners = box[0].flatMap((x) => box[1].map((y) => [(x * Math.cos(yaw) - y * Math.sin(yaw)) * scale, (x * Math.sin(yaw) + y * Math.cos(yaw)) * scale]));
  return {
    min: [at[0] + Math.min(...corners.map((c) => c[0])), at[1] + Math.min(...corners.map((c) => c[1])), at[2] + box[2][0] * scale],
    max: [at[0] + Math.max(...corners.map((c) => c[0])), at[1] + Math.max(...corners.map((c) => c[1])), at[2] + box[2][1] * scale],
  };
}
const props = ents.filter((e) => e.origin && /\.mdl$/i.test(e.model ?? "")).map(modelBox);

/** What is free over a floor at a point: solid there from `from` to `to`, or null. */
const columns = new Map();
function solidAt(x, y, from, to) {
  const key = `${x},${y}`;
  if (!columns.has(key)) columns.set(key, space.blocked(x, y, "point"));
  return columns.get(key).some(([a, b]) => a < to && b > from);
}
const floorUnder = (x, y, z) => {
  solidAt(x, y, z, z);
  return Math.max(-Infinity, ...columns.get(`${x},${y}`).filter(([, b]) => b <= z + 2).map(([, b]) => b));
};

const taken = [];
/**
 * The best place for a container in a room, or null. `clear` scales what it keeps from doors and the like. `loose`: the wall behind it need not be flat (a
 * slanting wall, a counter).
 */
function placeIn(room, mine, clear, loose) {
  const spots = new Set(room.spots);
  const found = [];
  for (const s of room.spots) {
    if (layer.slant[s] < 0.99) continue;
    const z = Math.round(layer.floor[s] * 8) / 8;
    for (const [dx, dy, yaw] of [[1, 0, 180], [-1, 0, 0], [0, 1, 270], [0, -1, 90]]) {
      // the wall behind: from the spot's middle outwards, a unit at a time
      const at = (out, side) => [xOf(s) + dx * out - dy * side, yOf(s) + dy * out + dx * side];
      let wall = 0;
      const across = loose ? [-24, -16, -8, 0, 8, 16, 24] : [0];
      while (wall <= 34 && !across.some((side) => solidAt(...at(wall, side), z + 4, z + HIGH))) wall++;
      if (wall > 34 || wall < 8) continue;
      const back = wall - 1 - GAP;
      let ok = true;
      // flat wall behind it, at its whole width and at two heights
      for (let side = -WIDE / 2; ok && !loose && side <= WIDE / 2; side += 4)
        ok = solidAt(...at(wall + 1, side), z + 4, z + 8) && solidAt(...at(wall + 1, side), z + HIGH - 6, z + HIGH - 2);
      // nothing in its box or before its lid, and one level floor under it
      for (let side = -WIDE / 2; ok && side <= WIDE / 2; side += 4)
        for (let in_ = 0; ok && in_ <= DEEP; in_ += 4) {
          const p = at(back - in_, side);
          ok = !solidAt(...p, z + 1, z + HIGH + 24) && Math.abs(floorUnder(...p, z) - z) < 1;
        }
      if (!ok) continue;
      const a = at(back, -WIDE / 2);
      const b = at(back - DEEP, WIDE / 2);
      const box = { min: [Math.min(a[0], b[0]), Math.min(a[1], b[1]), z], max: [Math.max(a[0], b[0]), Math.max(a[1], b[1]), z + HIGH] };
      const toDoor = Math.min(400, ...doors.filter((d) => level(d, box, 40)).map((d) => away(d, box)));
      if (toDoor < DOOR_CLEAR * clear) continue;
      if (used.some((u) => level(u, box, 40) && away(u, box) < USE_CLEAR * clear)) continue;
      if (props.some((u) => level(u, box) && away(u, box) < PROP_CLEAR)) continue;
      if (taken.some((u) => level(u, box) && away(u, box) < USE_CLEAR)) continue;
      // somebody stands before it
      const front = at(back - DEEP - 20, 0);
      const stand = walkSpot(front, z, spots);
      if (stand < 0) continue;
      const corner = [-1, 1].some((k) => solidAt(...at(back - DEEP / 2, k * (WIDE / 2 + 6)), z + 4, z + HIGH));
      found.push({ box, yaw, stand, score: Math.min(toDoor, 256) + (corner ? 96 : 0), at: [(box.min[0] + box.max[0]) / 2, (box.min[1] + box.max[1]) / 2, z] });
    }
  }
  found.sort((p, q) => q.score - p.score);
  return found.find((p) => stillWalked(room, mine, p)) ?? null;
}

function walkSpot([x, y], z, among) {
  for (const [i, j] of [[0, 0], [8, 0], [-8, 0], [0, 8], [0, -8]]) {
    const place = grid.at(x + i, y + j);
    const first = layer.spots(place);
    if (first < 0) continue;
    for (let s = first; s < first + layer.count[place]; s++) if (among.has(s) && Math.abs(layer.floor[s] - z) <= STEP) return s;
  }
  return -1;
}

/** Whether the room is still one, from its doors to the container's front and to all but its last corner, with the container in it. */
function stillWalked(room, mine, put) {
  const gone = (s) => xOf(s) > put.box.min[0] - 16 && xOf(s) < put.box.max[0] + 16 && yOf(s) > put.box.min[1] - 16 && yOf(s) < put.box.max[1] + 16 && layer.floor[s] < put.box.max[2] && layer.floor[s] > put.box.min[2] - 72;
  const left = new Set(room.spots.filter((s) => !gone(s)));
  if (!left.has(put.stand)) return false;
  const seen = new Set([put.stand]);
  for (const s of seen) for (const o of beside(s)) if (left.has(o)) seen.add(o);
  if (seen.size < left.size * 0.97 - 2) return false;
  const doorSpots = mine.flatMap((d) => before(d)).filter((s) => left.has(s));
  return !doorSpots.length || doorSpots.some((s) => seen.has(s));
}

/** The room a property's door opens into when everyone can walk there: what is near its doors. */
function openRoom(p) {
  const spots = [];
  for (const d of doorsOf(p)) {
    const seen = new Set(before(d));
    const mid = [0, 1].map((k) => (d.min[k] + d.max[k]) / 2);
    for (const s of seen) for (const o of beside(s)) if (Math.hypot(xOf(o) - mid[0], yOf(o) - mid[1]) < 320) seen.add(o);
    spots.push(...seen);
  }
  return { public: true, spots: [...new Set(spots)] };
}

const lines = [];
const none = [];
const how = { inside: 0, shared: 0, sameName: 0, open: 0, tight: 0, loose: 0 };
for (const p of [...properties.values()].sort((a, b) => (b.price > 0) - (a.price > 0))) {
  const mine = doorsOf(p);
  if (!mine.length) {
    none.push(`${p.id}: its doors are not in the map`);
    continue;
  }
  const behind = (q) => [...q.rooms].filter((r) => r && (depth.get(r) ?? 99) > Math.min(...[...q.rooms].map((o) => depth.get(o) ?? 99)));
  const rank = (list) => [...list].sort((a, b) => rooms[a].by.size - rooms[b].by.size || rooms[b].spots.length - rooms[a].spots.length);
  const own = rank(new Set([...behind(p), ...[...p.rooms].filter((r) => r && rooms[r].by.size === 1)]));
  const named = rank(new Set([...properties.values()].filter((q) => q !== p && q.name === p.name).flatMap(behind)));
  if (!own.length) own.push(...rank([...p.rooms].filter((r) => r)));
  const tries = [...own.map((r) => [rooms[r], rooms[r].by.size === 1 ? "inside" : "shared"]), ...named.map((r) => [rooms[r], "sameName"]), [openRoom(p), "open"]];
  let put = null;
  for (const [clear, loose] of [[1], [0.5], [0.25], [0.5, true], [0.25, true]]) {
    for (const [room, kind] of tries) {
      if (kind === "open" && clear > 0.5) continue;
      put = placeIn(room, mine, clear, loose);
      if (!put) continue;
      put.kind = kind;
      how[kind]++;
      if (clear < 1) how.tight++;
      if (loose) how.loose++;
      break;
    }
    if (put) break;
  }
  if (!put) {
    none.push(`${p.id} (${p.name}): rooms ${[...p.rooms].map((r) => `${r}:${rooms[r].spots.length}/${rooms[r].by.size}`).join(" ")}`);
    continue;
  }
  taken.push(put.box);
  lines.push({ p, put });
}

const text = [
  `; storage.ini -- ${NAME}: where the storage container of each property stands (ARP_H9Homes, arp_h9_homes).`,
  `; Written by export-map\\homespots.mjs ${NAME}: do not edit. The place is the middle of its underside, the angle where its front looks.`,
  '; "<property>" <x> <y> <z> <yaw>',
  ...lines.map(({ p, put }) => `"${p.id}" ${put.at.map((v) => Number(v.toFixed(2))).join(" ")} ${put.yaw}`),
];
// nothing in a place that must stay empty (the hive's AFK room): keepout.mjs
refuseKeptOutText(NAME, text, "homespots");
const out = join(HERE, NAME, "out", `${NAME}_storage.ini`);
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, text.join("\r\n") + "\r\n");
for (const { p, put } of lines) if (put.kind !== "inside") console.log(`  ${p.id} (${p.name}): ${put.kind} at ${put.at.join(" ")}`);
console.log(`${NAME}: ${lines.length} containers for ${lines.length + none.length} properties: ${how.inside} in a room of its own, ${how.shared} in one that other properties open into too, ${how.sameName} in a room of the same name, ${how.open} on open ground by its door; ${how.tight} nearer to a door than ${DOOR_CLEAR}, ${how.loose} without a flat wall behind it`);
for (const n of none) console.log(`  NO PLACE ${n}`);

if (process.argv.includes("deploy")) {
  for (const to of [MAPS, join(HERE, "..", "H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp", "maps", NAME)]) {
    if (!existsSync(to)) continue;
    copyFileSync(out, join(to, "storage.ini"));
    console.log(`copied to ${join(to, "storage.ini")}`);
  }
}
