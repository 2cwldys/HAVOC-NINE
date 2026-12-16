// roamspots.mjs: the places a map's roaming citizens appear (tsrp_roambots.sma), for any map built with a waypoints file.
//
//   node roamspots.mjs <map>            write export-map\<map>\out\tsrp_roamspots_<map>.cfg
//   node roamspots.mjs <map> deploy     and copy it into the game's configs folders, where the plugin reads it
//
// Without that file a citizen appears at one of the map's own player spawn points, so a map with a small player
// spawn room (h9_tsrp_hive's Xenon City) fills it with citizens. With it a citizen who has just spawned is moved to
// one of these spots, in a district other than the one it stands in, the one with the fewest citizens.
//
// WHAT IT READS, all of which a map already has:
//   export-map\<map>\out\<map>_waypoints.json   the waypoints the map's own generator laid (waypoints.mjs): origin,
//                                               kind, and the teams that reach it (a waypoint no team reaches is left out)
//   export-map\<map>\out\<map>.map               the player spawn entities (info_player_deathmatch and the others)
//   configs\arp\maps\<map>\siege.ini and zones.ini   the towns and their boxes, to name districts (optional)
//
// WHICH SPOTS. Waypoints on the open floor of a street or hall ("floor" and "corner"), reached by a team, and
// further than ROOM_RADIUS (sideways, and ROOM_HEIGHT up or down) from every player spawn entity.
// WHICH DISTRICTS. A town's key (siege.ini's [town <key>] whose zone's box holds the spot) and a number; a town is cut
// into square sectors of SECTOR units, a sector with fewer than MIN_SPOTS spots joining the nearest bigger one. A map
// with no towns has the areas "area_<n>", cut the same way and by floor (FLOOR_BAND units). At most MAX_DISTRICTS (the
// plugin's table holds 32): the sectors grow until they fit.
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { GAME_DIR } from "./lib.mjs";
import { refuseKeptOutText } from "./keepout.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const TSM = join(HERE, "..");
const NAME = process.argv[2];
if (!NAME || NAME === "deploy") {
  console.error("usage: node roamspots.mjs <map> [deploy]");
  process.exit(2);
}
const OUT = join(HERE, NAME, "out");
const FILE = `tsrp_roamspots_${NAME}.cfg`;

const KINDS = new Set(["floor", "corner"]);
const ROOM_RADIUS = 448; // from a player spawn entity, sideways
const ROOM_HEIGHT = 128; // and up or down
const START_SECTOR = 1024;
const MIN_SPOTS = 6;
const MAX_DISTRICTS = 32;
const MOST = 4096; // the plugin's RB_SPOTS_MAX
const FLOOR_BAND = 512;
const SPAWN_CLASSES = new Set(["info_player_deathmatch", "info_player_start", "info_player_terrorist", "info_player_counterterrorist"]);

const configDirs = [join(GAME_DIR, "ts", "addons", "amxmodx", "configs"), join(TSM, "H9XASH", "ts", "addons", "amxmodx", "configs")];
const mapConfigs = join(TSM, "H9XASH", "ts", "addons", "amxmodx", "configs", "arp", "maps", NAME);

const waypoints = JSON.parse(readFileSync(join(OUT, `${NAME}_waypoints.json`), "utf8")).waypoints;

// the player spawn entities of the map
const mapText = readFileSync(join(OUT, `${NAME}.map`), "latin1");
const spawnOrigins = [];
for (const block of mapText.matchAll(/\{\s*((?:"[^"]*"\s+"[^"]*"\s*)+)\}/g)) {
  const kv = Object.fromEntries([...block[1].matchAll(/"([^"]*)"\s+"([^"]*)"/g)].map((m) => [m[1], m[2]]));
  if (SPAWN_CLASSES.has(kv.classname) && kv.origin) spawnOrigins.push(kv.origin.trim().split(/\s+/).map(Number));
}
const inSpawnRoom = ([x, y, z]) => spawnOrigins.some((o) => Math.hypot(o[0] - x, o[1] - y) <= ROOM_RADIUS && Math.abs(o[2] - z) <= ROOM_HEIGHT);

// the towns: [town <key>] zone "<name>" (siege.ini) and each zone's box (zones.ini)
const towns = [];
if (existsSync(join(mapConfigs, "siege.ini")) && existsSync(join(mapConfigs, "zones.ini"))) {
  const boxes = new Map();
  const zonesText = readFileSync(join(mapConfigs, "zones.ini"), "utf8").split(/\r?\n/);
  for (let i = 0; i < zonesText.length; i++) {
    const nameLine = /^"([^"]+)"\s*$/.exec(zonesText[i]);
    if (!nameLine) continue;
    const box = {};
    for (let j = i + 1; j < zonesText.length && !zonesText[j].startsWith("}"); j++) {
      const m = /^"(boundaries[12])"\s+"([^"]+)"/.exec(zonesText[j]);
      if (m) box[m[1]] = m[2].trim().split(/\s+/).map(Number);
    }
    if (box.boundaries1 && box.boundaries2) {
      boxes.set(nameLine[1], {
        min: box.boundaries1.map((v, a) => Math.min(v, box.boundaries2[a])),
        max: box.boundaries1.map((v, a) => Math.max(v, box.boundaries2[a])),
      });
    }
  }
  let key = null;
  for (const line of readFileSync(join(mapConfigs, "siege.ini"), "utf8").split(/\r?\n/)) {
    const section = /^\[town\s+(\S+)\]/.exec(line);
    if (section) { key = section[1]; continue; }
    if (/^\[/.test(line)) { key = null; continue; }
    const zone = key && /^zone\s+"([^"]+)"/.exec(line);
    if (zone && boxes.has(zone[1])) towns.push({ key, box: boxes.get(zone[1]) });
  }
}
const townOf = ([x, y, z]) => towns.find((t) => [x, y, z].every((v, a) => v >= t.box.min[a] && v < t.box.max[a]))?.key ?? null;

const dropped = { kind: 0, unreached: 0, room: 0 };
const spots = [];
for (const w of waypoints) {
  if (!KINDS.has(w.kind)) { dropped.kind++; continue; }
  if (Array.isArray(w.teams) && !w.teams.length) { dropped.unreached++; continue; }
  if (inSpawnRoom(w.origin)) { dropped.room++; continue; }
  spots.push({ x: Math.round(w.origin[0]), y: Math.round(w.origin[1]), z: Math.round(w.origin[2]), town: townOf(w.origin) });
}
if (spots.length > MOST) spots.length = MOST;
if (!spots.length) throw new Error(`no waypoint of ${NAME} is a usable spot`);

/** The districts for a sector side: each group (a town, or the map's floors) cut into square sectors, the thin ones folded into the nearest. */
function districtsFor(side) {
  const groups = new Map();
  for (const s of spots) {
    const group = s.town ?? `area${Math.floor(s.z / FLOOR_BAND)}`;
    if (!groups.has(group)) groups.set(group, []);
    groups.get(group).push(s);
  }
  const result = [];
  const areas = [];
  for (const [group, list] of groups) {
    const cells = new Map();
    for (const s of list) {
      const key = `${Math.floor(s.x / side)},${Math.floor(s.y / side)}`;
      if (!cells.has(key)) cells.set(key, []);
      cells.get(key).push(s);
    }
    const centre = (g) => [g.reduce((a, s) => a + s.x, 0) / g.length, g.reduce((a, s) => a + s.y, 0) / g.length];
    const all = [...cells.values()].sort((a, b) => b.length - a.length);
    const keep = all.filter((g) => g.length >= MIN_SPOTS);
    if (!keep.length) keep.push(all[0]);
    for (const g of all) {
      if (keep.includes(g)) continue;
      const [gx, gy] = centre(g);
      let best = keep[0];
      let bestD = Infinity;
      for (const k of keep) {
        const [kx, ky] = centre(k);
        const d = Math.hypot(kx - gx, ky - gy);
        if (d < bestD) { bestD = d; best = k; }
      }
      best.push(...g);
    }
    keep.sort((a, b) => centre(a)[0] - centre(b)[0] || centre(a)[1] - centre(b)[1]);
    for (const g of keep) {
      if (group.startsWith("area")) areas.push(g);
      else result.push({ town: group, spots: g });
    }
  }
  // the areas of a map with no towns, named in turn
  areas.forEach((g) => result.push({ town: "area", spots: g }));
  const counts = new Map();
  return result.map((d) => {
    const n = (counts.get(d.town) ?? 0) + 1;
    counts.set(d.town, n);
    return { name: `${d.town}_${n}`, spots: d.spots };
  });
}

let side = START_SECTOR;
let districts = districtsFor(side);
while (districts.length > MAX_DISTRICTS && side < 65536) {
  side *= 2;
  districts = districtsFor(side);
}
if (districts.length > MAX_DISTRICTS) throw new Error(`${districts.length} districts: the plugin holds ${MAX_DISTRICTS}`);

const lines = [
  `// ${FILE} -- where tsrp_roambots.sma puts a citizen who has just spawned.`,
  `// Written by export-map\\roamspots.mjs ${NAME} from the map's waypoints (open floor, out of the player spawn rooms): do not edit.`,
  `// roamspot <district> <x> <y> <z>   (a standing player's origin)`,
];
for (const d of districts) for (const s of d.spots) lines.push(`roamspot ${d.name} ${s.x} ${s.y} ${s.z}`);
// nothing in a place that must stay empty (the hive's AFK room): keepout.mjs
refuseKeptOutText(NAME, lines, "roamspots");
mkdirSync(OUT, { recursive: true });
const file = join(OUT, FILE);
writeFileSync(file, lines.join("\r\n") + "\r\n");

console.log(`${NAME}: ${districts.reduce((a, d) => a + d.spots.length, 0)} spots in ${districts.length} districts (sector ${side}): ${districts.map((d) => `${d.name} ${d.spots.length}`).join(", ")}`);
console.log(`left out: ${dropped.kind} not open floor, ${dropped.unreached} not reached, ${dropped.room} within ${ROOM_RADIUS} of one of ${spawnOrigins.length} player spawn entities`);

if (process.argv.includes("deploy")) {
  for (const dir of configDirs) {
    if (!existsSync(dir)) continue;
    copyFileSync(file, join(dir, FILE));
    console.log(`copied to ${dir}`);
  }
}
