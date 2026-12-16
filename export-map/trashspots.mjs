// trashspots.mjs -- the dumpsters that are part of a map, and where its scrap dealer stands (ARP_H9Trash; docs\COMMANDS.txt, arp_h9_trash).
//
//   node trashspots.mjs <map> [deploy]
//
// Writes configs\arp\maps\<map>\trash.ini. Trash cans that are models need no line: the plugin finds them on every map by their model's name. Nothing is set by hand.
//
//   1. Faces that show trash (their texture's name says so) and stand together are one place. It is a dumpster when the trash lies higher than a step over the
//      ground round it; trash painted on the ground is not searched. One that nobody can walk up to is left out.
//   2. The dealer stands on ground everyone walks, with his back to a wall, near the most places to search, clear of doors, of what a player uses, of other NPCs
//      and of props.
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { facePolygon, readBsp } from "../smak/core/maps/bsp.mjs";
import { reachOf } from "../smak/check/maps/reach.mjs";
import { refuseKeptOutText } from "./keepout.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const NAME = process.argv[2];
if (!NAME || NAME === "deploy") {
  console.error("usage: node trashspots.mjs <map> [deploy]");
  process.exit(2);
}
const TS = join(HERE, "..", "H9XASH", "ts");
const MAPS = join(TS, "addons", "amxmodx", "configs", "arp", "maps", NAME);

const TRASH = /trash|garbage|rubbish|dumpst|litter/i; // ARP_H9Trash.sma has the same words for models
const CELL = 16;
const TOGETHER = 40; // faces this near each other are one place
const WALK_UP = 72; // somebody stands this near to it
const DUMPSTER = 24; // trash this high over the ground is in something

const bsp = readBsp(readFileSync(process.argv.find((a) => a.endsWith(".bsp")) ?? join(TS, "maps", `${NAME}.bsp`)));
const ents = bsp.entities.map((e) => Object.fromEntries(e));
const sqlFile = join(MAPS, `${NAME}.sql`);
const shut = existsSync(sqlFile) ? [...new Set([...readFileSync(sqlFile, "latin1").matchAll(/INTO arp_doors VALUES \('t\|([^']+)'/g)].map((m) => m[1]))] : [];
const ends = new Set(ents.filter((e) => e.classname === "trigger_teleport").map((e) => e.target));
const from = ents.filter((e) => e.classname === "info_teleport_destination" && ends.has(e.targetname)).map((e) => e.targetname);
const walk = reachOf(bsp, { ...(from.length ? { from } : {}), shut, parts: false, cell: CELL, graph: true });
const { space, grid, layer, onFoot: flood } = walk.graph;

/** The floors everyone walks within `r` of a point, [x, y, floor, spot]. */
function* publicNear(x, y, r) {
  for (let i = x - r; i <= x + r; i += CELL)
    for (let j = y - r; j <= y + r; j += CELL) {
      const place = grid.at(i, j);
      const first = layer.spots(place);
      if (first < 0) continue;
      for (let s = first; s < first + layer.count[place]; s++) if (flood.far[s] !== undefined && layer.slant[s] >= 0.7) yield [grid.x(place), grid.y(place), layer.floor[s], s];
    }
}

// ------------------------------------------------------------------------------------------ trash that is part of the map
const boxes = [];
const shows = bsp.textures.map((t) => TRASH.test(t?.name ?? ""));
const world = bsp.models[0];
for (let f = world.firstFace; f < world.firstFace + world.faceCount; f++) {
  if (!shows[bsp.texinfo[bsp.faces[f].texinfo].texture]) continue;
  const p = facePolygon(bsp, bsp.faces[f]);
  boxes.push({ min: [0, 1, 2].map((k) => Math.min(...p.map((v) => v[k]))), max: [0, 1, 2].map((k) => Math.max(...p.map((v) => v[k]))) });
}
for (let again = true; again; ) {
  again = false;
  for (let a = 0; a < boxes.length; a++)
    for (let b = boxes.length - 1; b > a; b--)
      if ([0, 1, 2].every((k) => boxes[a].min[k] - TOGETHER < boxes[b].max[k] && boxes[b].min[k] - TOGETHER < boxes[a].max[k])) {
        for (let k = 0; k < 3; k++) {
          boxes[a].min[k] = Math.min(boxes[a].min[k], boxes[b].min[k]);
          boxes[a].max[k] = Math.max(boxes[a].max[k], boxes[b].max[k]);
        }
        boxes.splice(b, 1);
        again = true;
      }
}
const places = [];
let shutOff = 0;
for (const b of boxes) {
  const mid = [0, 1].map((k) => (b.min[k] + b.max[k]) / 2);
  const half = [0, 1].map((k) => (b.max[k] - b.min[k]) / 2);
  const round = [...publicNear(...mid, Math.max(...half) + WALK_UP)].filter(
    ([x, y, z]) => Math.hypot(Math.max(0, Math.abs(x - mid[0]) - half[0]), Math.max(0, Math.abs(y - mid[1]) - half[1])) < WALK_UP && z < b.max[2] + 40 && z > b.max[2] - 80,
  );
  if (!round.length) {
    shutOff++;
    continue;
  }
  const ground = Math.min(...round.map((r) => r[2]));
  if (b.max[2] - ground > DUMPSTER) places.push({ at: [...mid, b.max[2] + 4], name: "Dumpster" });
}

// ------------------------------------------------------------------------------------------ the dealer
const at = (e) => e.origin.split(/\s+/).map(Number);
const cans = ents.filter((e) => e.origin && TRASH.test(e.model ?? "") && /\.mdl$/i.test(e.model)).map(at);
const all = [...cans, ...places.map((p) => p.at)];
const used = [
  ...space.areas.filter((a) => a.door || /^(func_door|func_rot_button|func_button|func_healthcharger|func_recharge|func_tank|momentary_|func_plat|func_train|func_tracktrain|trigger_)/.test(a.classname)).map((a) => ({ ...a, r: 80 })),
  ...ents.filter((e) => e.origin && /^(info_player|info_teleport_destination|monster_|item_|weapon_)/.test(e.classname)).map((e) => ({ min: at(e), max: at(e), r: 96 })),
  ...ents.filter((e) => e.origin && /\.mdl$/i.test(e.model ?? "")).map((e) => ({ min: at(e), max: at(e), r: 48 })),
  ...places.map((p) => ({ min: p.at, max: p.at, r: 72 })),
];
const npcFile = join(MAPS, "npcs.ini");
const npcs = existsSync(npcFile) ? [...readFileSync(npcFile, "latin1").replace(/; scrap dealer[\s\S]*?\[END\]\r?\n/, "").matchAll(/^origin\s+"([^"]+)"/gm)].map((m) => m[1].trim().split(/\s+/).map(Number)) : [];
used.push(...npcs.map((o) => ({ min: o, max: o, r: 160 })));
const columns = new Map();
function solidAt(x, y, a, b) {
  const key = `${x},${y}`;
  if (!columns.has(key)) columns.set(key, space.blocked(x, y, "point"));
  return columns.get(key).some(([lo, hi]) => lo < b && hi > a);
}
const worth = (x, y, z) => all.reduce((sum, [a, b, c]) => sum + (Math.abs(c - z) < 160 ? Math.max(0, 1 - Math.hypot(a - x, b - y) / 1200) : 0), 0);
const tried = new Set();
let dealer = null;
for (const [x0, y0, z0] of all)
  for (const [x, y, z, s] of publicNear(x0, y0, 320)) {
    if (tried.has(s) || Math.abs(z - z0) > 80 || layer.slant[s] < 0.99) continue;
    tried.add(s);
    if (used.some((u) => u.min[2] < z + 110 && u.max[2] > z - 40 && Math.hypot(Math.max(0, u.min[0] - x, x - u.max[0]), Math.max(0, u.min[1] - y, y - u.max[1])) < u.r)) continue;
    for (const [dx, dy, yaw] of [[1, 0, 180], [-1, 0, 0], [0, 1, 270], [0, -1, 90]]) {
      // a wall as high and as wide as he is behind him, and open ground before him
      if (![-16, 0, 16].every((side) => [8, 40, 68].every((h) => solidAt(x + dx * 26 - dy * side, y + dy * 26 + dx * side, z + h, z + h + 2)))) continue;
      if (![32, 64, 96, 128].every((out) => [-24, 0, 24].every((side) => !solidAt(x - dx * out - dy * side, y - dy * out + dx * side, z + 20, z + 72)))) continue;
      const score = worth(x, y, z);
      if (!dealer || score > dealer.score) dealer = { score, at: [x, y, z + 36], yaw };
    }
  }

const text = [
  `; trash.ini -- ${NAME}: the dumpsters that are part of the map (ARP_H9Trash, arp_h9_trash).`,
  `; Written by export-map\\trashspots.mjs ${NAME}: do not edit. Trash cans that are models are found by the plugin itself.`,
  '; "<name>" <x> <y> <z>',
  ...places.map((p) => `"${p.name}" ${p.at.map(Math.round).join(" ")}`),
];
// nothing in a place that must stay empty (the hive's AFK room): keepout.mjs
refuseKeptOutText(NAME, text, "trashspots");
const out = join(HERE, NAME, "out", `${NAME}_trash.ini`);
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, text.join("\r\n") + "\r\n");
console.log(`${NAME}: ${cans.length} trash cans, ${places.length} dumpsters; ${shutOff} places out of reach`);
if (dealer) console.log(`dealer ${dealer.at.join(" ")} looks ${dealer.yaw}, worth ${dealer.score.toFixed(1)}`);
else console.log("NO PLACE for the dealer");

if (process.argv.includes("deploy"))
  for (const to of [MAPS, join(HERE, "..", "H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp", "maps", NAME)])
    if (existsSync(to)) {
      copyFileSync(out, join(to, "trash.ini"));
      console.log(`copied to ${join(to, "trash.ini")}`);
    }
