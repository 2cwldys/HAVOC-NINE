// h9_st_test4: a plain TEST MAP with four bases for Strategy's four sides: a flat square, walls, a sky, a few boxes. Not in the
// map cycle and not installed anywhere by this script.
//
//     node build.mjs          files/maps/h9_st_test4.bsp, files/rcbot/waypoints/ts/h9_st_test4.rcw, files/ts/... (README.txt)
//
// Compiled with our own sdhlt (../sdhlt-goldsrc-net/tools, BSP30), hidden, under ../heavy.mjs's lock. H9_SMAK: see
// ../h9_st_rustwater/lib.mjs.
import { heavyLock } from "../heavy.mjs";
import { existsSync, mkdirSync, writeFileSync } from "node:fs";
import { constants, setPriority } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url)), REPO = resolve(HERE, "../..");
const SMAK = resolve(process.env.H9_SMAK ?? join(REPO, "SMAK"));
const K = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
const M = K.maps;
const { box, pointEntity, brushEntity, sunLight, playerStart } = S;
const NAME = "h9_st_test4";
const VHLT = resolve(process.env.H9_VHLT ?? join(REPO, "export-map/sdhlt-goldsrc-net/tools"));
const OUT = join(HERE, "out"), FILES = join(HERE, "files");
const MAPS = join(FILES, "maps"), WAYPOINTS = join(FILES, "rcbot/waypoints/ts"), MAPCONFIGS = join(FILES, "ts/mapconfigs"), CONFIGS = join(FILES, "ts/addons/amxmodx/configs");
for (const d of [OUT, MAPS, WAYPOINTS, MAPCONFIGS, CONFIGS]) mkdirSync(d, { recursive: true });

// ---- the textures: three plain ones, drawn here (nothing to license) --------------------------------------------------------------
const picture = (name, base, grid) => {
  const n = 128, rgb = new Uint8Array(n * n * 3);
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    const noise = ((x * 73 + y * 151 + ((x * y) % 97) * 13) % 17) - 8, line = grid && (x < 2 || y < 2) ? -28 : 0;
    for (let k = 0; k < 3; k++) rgb[(y * n + x) * 3 + k] = Math.max(0, Math.min(255, base[k] + noise + line));
  }
  return { name, image: { width: n, height: n, rgb } };
};
const wad = join(OUT, `${NAME}.wad`);
writeFileSync(wad, M.writeWad([picture("t4_ground", [128, 112, 88], true), picture("t4_wall", [110, 110, 112], true), picture("t4_box", [96, 104, 120], true)]));
const t = (name, scale = 2) => ({ name, scale });
const GROUND = t("t4_ground", 4), WALL = t("t4_wall", 2), CRATE = t("t4_box", 1), SKYT = t("sky", 1);

// ---- the plan -----------------------------------------------------------------------------------------------------------------------
const H = 3072, TOP = 768; // half the floor's side; the sky
const AT = 2048;           // a base's distance from each axis
// sides 1 and 2 face each other across the middle, 3 and 4 the other way, so a two-side match has the longest way between its bases
const BASES = [[1, "A", -AT, -AT, 45], [2, "B", AT, AT, 225], [3, "C", -AT, AT, 315], [4, "D", AT, -AT, 135]]
  .map(([team, letter, x, y, yaw]) => ({ team, letter, x, y, yaw, barracks: [x - Math.sign(x) * 0, y - Math.sign(y) * 640] }));
const walls = [
  box([-H - 64, -H - 64, -64], [H + 64, H + 64, 0], GROUND),
  box([-H - 64, -H - 64, TOP], [H + 64, H + 64, TOP + 64], SKYT),
  box([-H - 64, -H, 0], [-H, H, TOP], WALL), box([H, -H, 0], [H + 64, H, TOP], WALL),
  box([-H - 64, -H - 64, 0], [H + 64, -H, TOP], WALL), box([-H - 64, H, 0], [H + 64, H + 64, TOP], WALL),
];
// cover: a block in the middle of each way between two bases, and four boxes round the centre
const cover = [];
const COVER = [[0, -AT, 96, 384], [0, AT, 96, 384], [-AT, 0, 384, 96], [AT, 0, 384, 96], [-512, -512, 96, 96], [512, 512, 96, 96], [-512, 512, 96, 96], [512, -512, 96, 96]];
for (const [x, y, w, d] of COVER)
  cover.push(box([x - w, y - d, 0], [x + w, y + d, 96], CRATE));

// 64 spawns a side on an 8 x 8 grid round its base, 96 apart
const spots = (b) => Array.from({ length: 64 }, (_, i) => [b.x - 336 + (i % 8) * 96, b.y - 336 + Math.floor(i / 8) * 96]);
const ents = [sunLight([0, 0, TOP - 64], { pitch: -55, yaw: 30, color: [255, 240, 220], brightness: 180, _diffuse_light: "160 180 210 80" })];
// the map's own spawns: TS wants some before the mode moves a player; sides 1 and 2 only (ts_matchmode takes no third team yet)
ents.push(playerStart([BASES[0].x + 48, BASES[0].y + 48, 1], BASES[0].yaw));
for (const b of BASES.slice(0, 2)) for (const [x, y] of spots(b).filter((_, i) => i % 4 === 0))
  ents.push(playerStart([x + 48, y + 48, 1], b.yaw, "info_player_deathmatch"), playerStart([x + 48, y + 48, 1], b.yaw, `info_player_team${b.team}`));
// the mode's places: four bases, a node at each and one in the middle, five zones
for (const b of BASES) {
  ents.push(pointEntity("info_st_base", [b.x, b.y, 16], { team: b.team, angles: [0, b.yaw, 0], barracks: `${b.barracks[0]} ${b.barracks[1]} 16 ${b.yaw}`, targetname: `st_base_${b.team}` }));
  ents.push(pointEntity("info_st_node", [b.x - Math.sign(b.x) * 640, b.y, 8], { targetname: `node_${b.letter.toLowerCase()}`, netname: `Base ${b.letter} well`, richness: "1.0", zone: b.letter, home: b.team }));
  ents.push(pointEntity("info_st_zone", [b.x, b.y, 8], { targetname: `st_zone_${b.letter.toLowerCase()}`, letter: b.letter, name: `Base ${b.letter}`, radius: 768, height: 256, links: "E", base: b.team, start: b.team }));
}
ents.push(pointEntity("info_st_node", [0, 256, 8], { targetname: "node_mid", netname: "Middle well", richness: "2.0", zone: "E", home: 0 }));
ents.push(pointEntity("info_st_zone", [0, 0, 8], { targetname: "st_zone_e", letter: "E", name: "Middle", radius: 640, height: 256, links: "A,B,C,D", base: 0, start: 0 }));
ents.push(brushEntity("func_detail", cover, {}));

const map = { worldspawn: { wad: [wad, join(VHLT, "sdhlt.wad")].join(";"), skyname: "desert", MaxRange: 16384, message: "Four bases, a test map -- Strategy" }, brushes: walls, entities: ents };
const source = join(OUT, `${NAME}.map`);
writeFileSync(source, S.writeMap(map));

// ---- the compile (node build.mjs --keep-bsp: the .bsp there is stays, only the other files are written) ----------------------------
const bsp = join(MAPS, `${NAME}.bsp`);
if (!process.argv.includes("--keep-bsp") || !existsSync(bsp)) {
  heavyLock(`${NAME} compile`);
  try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* the compilers then run at the default */ }
  const res = M.compileMap(source, { wads: [wad, join(VHLT, "sdhlt.wad")], wadinclude: [NAME], out: bsp, compilers: { folder: VHLT }, threads: 6, log: join(OUT, "compile.log") });
  for (const l of res.logs) console.log(`  ${l.tool}: ${l.code} in ${l.seconds.toFixed(0)} s`);
  for (const e of res.errors) console.log(`  ERROR ${e}`);
  for (const w of res.warnings.slice(0, 8)) console.log(`  warn  ${w.slice(0, 200)}`);
  if (res.leak) console.log(`  LEAK near ${JSON.stringify(res.leak.nearest)}`);
  if (!res.bsp) { console.log("  NO .bsp"); process.exit(1); }
}

// ---- the waypoints: the floor is flat, so a grid over it, round the cover, joined to its eight neighbours where nothing stands between.
// They cover all four bases, so a later four-side match needs no new file --------------------------------------------------------------
const STEP = 384, blocks = cover.map((_, i) => COVER[i]);
const clear = (x, y) => !blocks.some(([cx, cy, w, d]) => Math.abs(x - cx) < w + 32 && Math.abs(y - cy) < d + 32);
const walks = (a, c) => { for (let k = 1; k < 24; k++) if (!clear(a[0] + (c[0] - a[0]) * k / 24, a[1] + (c[1] - a[1]) * k / 24)) return false; return true; };
const points = [];
for (let y = -H + STEP / 2; y < H; y += STEP) for (let x = -H + STEP / 2; x < H; x += STEP) if (clear(x, y)) points.push([x, y, 37]);
const waypoints = points.map((a) => ({ flags: 0, origin: a, paths: points.flatMap((c, j) => c !== a && Math.abs(c[0] - a[0]) <= STEP && Math.abs(c[1] - a[1]) <= STEP && walks(a, c) ? [j] : []) }));
writeFileSync(join(WAYPOINTS, `${NAME}.rcw`), M.writeRcw(waypoints, { mapName: NAME }));
console.log(`  ${waypoints.length} waypoints, ${waypoints.filter((w) => !w.paths.length).length} with no path`);

// ---- the spawns ts_matchmode reads, and the mapconfig -------------------------------------------------------------------------------
const spawnLine = (b) => ([x, y]) => `tsm_spawn ${b.team} ${x.toFixed(2)} ${y.toFixed(2)} 37.00 0.00 ${b.yaw.toFixed(2)} 0`;
writeFileSync(join(CONFIGS, `tsm_spawns_${NAME}.cfg`), [
  `// ts_matchmode spawn points for ${NAME} -- written by export-map/${NAME}/build.mjs. 64 a side.`,
  "// tsm_spawn <team> <x> <y> <z> <pitch> <yaw> <tier>",
  ...BASES.slice(0, 2).flatMap((b) => spots(b).map(spawnLine(b))),
  "// sides 3 and 4: ts_matchmode takes no third team yet, so their lines wait as comments",
  ...BASES.slice(2).flatMap((b) => spots(b).map((s) => `// ${spawnLine(b)(s)}`)), ""].join("\r\n"));
writeFileSync(join(MAPCONFIGS, `${NAME}.cfg`), [
  `// ${NAME}: a plain test map with FOUR bases (info_st_base team 1 to 4 in the map). While the game plays two sides, bases 3`,
  "// and 4 are left out (one line each in the AMX log) and their zones are nobody's at the start. Not in the map cycle.",
  `echo "[h9_autoconfig] ${NAME}.cfg applied"`, "", "tsm_roundtime 0", "st_timelimit 0", "", "tsm_respawns 1", 'st_respawn_mode "credits"', "", "st_start_credits 2500", ""].join("\r\n"));
console.log(`  ${bsp}`);
process.exit(0);
