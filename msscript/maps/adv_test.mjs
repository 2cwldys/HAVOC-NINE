// adv_test: msscript's test map for an adventure on HAVOC 9. A walled yard under the sky: the starts at its west
// end, a table of test items in the middle (a weapon of each kind TS stands in for, armour, health), and a pen of
// monsters at its east end with a gap they come out of. What lies and stands here is placed with msscript's keys
// (src/plugin/pickups.cpp) on info_targets, and comes back a while after it is taken or killed. Two supply chests by
// the walls give each player their own loot. East of the pen, through a door, a small strike (src/plugin/strike.cpp): an arena
// room of two waves, a pit with a boss, and the end chest that appears when it dies.
//
//   node maps/adv_test.mjs [--fast] [--no-compile]
//
// writes build/maps/adv_test.map and .bsp. The map asks the game for specialists.wad and halflife.wad alone. The
// adv_ prefix is what makes it an adventure (msscript_mode auto).
import { join, dirname, resolve } from "node:path";
import { writeFileSync, readFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
// SMAK and the game's WADs (TS's specialists.wad, Half-Life's halflife.wad) from ../paths.mjs: SMAK_DIR (the repository's
// SMAK submodule), H9_GAME (a game folder with ts and valve; default the repository's H9XASH); VHLT_DIR for the compile
import { paths } from "../paths.mjs";
const SMAK = paths.SMAK_DIR;
const { maps } = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
const OUT = join(ROOT, "build/maps");
const NAME = "adv_test";
const HL = paths.H9_GAME;
const WADS = [join(HL, "ts/specialists.wad"), join(HL, "valve/halflife.wad")];
const args = process.argv.slice(2);
const { box, pointEntity, brushEntity, light, playerStart } = maps;
mkdirSync(OUT, { recursive: true });

// The yard: x -512..512, y -384..384, the grass at 0, the walls to 256, the sky over them
const X = 512, Y = 384, H = 256, T = 16;
const SKY = "sky";
const WALL = "stonewall1";
const world = [
  box([-X - T, -Y - T, -T], [X + T, Y + T, 0], { top: "cs_grass", sides: "rocks" }), // the ground
  box([-X - T, -Y - T, H], [X + T, Y + T, H + T], SKY), // the sky
  box([-X - T, -Y - T, 0], [-X, Y + T, H], WALL), // west
  // east: a doorway in its middle (DOOR.half each side of y 0, DOOR.height high) into the strike's arena (below)
  box([X, -Y - T, 0], [X + T, -64, H], WALL),
  box([X, 64, 0], [X + T, Y + T, H], WALL),
  box([X, -64, 128], [X + T, 64, H], WALL),
  box([-X, -Y - T, 0], [X, -Y, H], WALL), // south
  box([-X, Y, 0], [X, Y + T, H], WALL), // north
];

// The table, wood on a stone foot: the items lie on its top (z 36)
const TABLE = { x: [-200, -120], y: [-176, 176], top: 36 };
world.push(box([TABLE.x[0], TABLE.y[0], 0], [TABLE.x[1], TABLE.y[1], TABLE.top], { top: "wood2", sides: "wooddark" }));

// The pen: a low wooden fence across the yard at x 224, its gap (128 wide) in the middle
const FENCE = { x: [224, 240], gap: 64, height: 48 };
world.push(box([FENCE.x[0], -Y, 0], [FENCE.x[1], -FENCE.gap, FENCE.height], "crapwood1c"));
world.push(box([FENCE.x[0], FENCE.gap, 0], [FENCE.x[1], Y, FENCE.height], "crapwood1c"));

const entities = [];
const E = (e) => entities.push(e);

// The starts, facing east
for (const y of [-144, -48, 48, 144]) E(playerStart([-440, y, 0], 0, "info_player_deathmatch"));
E(playerStart([-440, 0, 0], 0));
// Where a player who has not chosen a character is held, looking down the yard at the tables (msscript spawn gate)
E(pointEntity("info_ms_charselect", [-480, 0, 64], { angles: [0, 0, 0] }));
// Checkpoints (msscript death rules): a player who dies comes back at the last one reached. The first by the tables, the
// second inside the pen's fence; the middle of the player's hull is 36 above the grass
E(pointEntity("info_ms_checkpoint", [120, 0, 36], { angles: [0, 0, 0], radius: 96, targetname: "cp_tables" }));
E(pointEntity("info_ms_checkpoint", [300, 0, 36], { angles: [0, 0, 0], radius: 96, targetname: "cp_pen" }));

// The table's items, each back 15 s after it is taken
const ON_TABLE = [
  ["swords_shortsword", 1],
  ["smallarms_knife", 1],
  ["blunt_club", 1],
  ["armor_leather", 1],
  ["health_mpotion", 1],
  ["health_lpotion", 1],
];
ON_TABLE.forEach(([item, count], i) => {
  const y = TABLE.y[0] + 32 + (i * (TABLE.y[1] - TABLE.y[0] - 64)) / (ON_TABLE.length - 1);
  E(pointEntity("info_target", [(TABLE.x[0] + TABLE.x[1]) / 2, Math.round(y), TABLE.top + 4], { msscript_item: item, msscript_count: count, msscript_respawn: 15 }));
});
// The gun table, east of the first: TS's guns as loot (the gun_ items) and the ammo they are fed from, back 15 s after
// they are taken
const GUNS = { x: [-40, 40], y: [-176, 176], top: 36 };
world.push(box([GUNS.x[0], GUNS.y[0], 0], [GUNS.x[1], GUNS.y[1], GUNS.top], { top: "wood2", sides: "wooddark" }));
const ON_GUNS = [
  ["gun_beretta", 1],
  ["gun_ak47", 1],
  ["gun_m3", 1],
  ["gun_laserrifle", 1],
  ["gun_m60", 1],
  ["ammo_special", 30],
  ["ammo_special", 30],
  ["ammo_heavy", 200],
];
ON_GUNS.forEach(([item, count], i) => {
  const y = GUNS.y[0] + 24 + (i * (GUNS.y[1] - GUNS.y[0] - 48)) / (ON_GUNS.length - 1);
  E(pointEntity("info_target", [(GUNS.x[0] + GUNS.x[1]) / 2, Math.round(y), GUNS.top + 4], { msscript_item: item, msscript_count: count, msscript_respawn: 15 }));
});
// Apples on the grass by the starts
for (const y of [-200, 200]) E(pointEntity("info_target", [-360, y, 4], { msscript_item: "health_apple", msscript_count: 3, msscript_respawn: 30 }));

// Supply chests (scripts/chests/h9_testchest): each player who opens one gets their own roll of loot in H9's search
// window (src/plugin/chests.cpp). By the south and north walls between the starts and the tables, facing the yard
for (const [y, yaw] of [[-320, 90], [320, 270]])
  E(pointEntity("info_target", [-300, y, 8], { msscript_monster: "chests/h9_testchest", angles: [0, yaw, 0] }));

// The pen's monsters, for a new character's blows (Classic's damage: a Short Sword does 5 to 8 at Power 5), facing the yard, each back 20 s after it dies
for (const [script, x, y] of [
  ["monsters/zombie", 440, 0], // the hard one: 100 to 400 hp
  ["monsters/spider", 400, -240],
  ["monsters/spider", 400, 240],
  ["monsters/giantrat", 320, -120],
  ["monsters/giantrat", 320, 120],
])
  E(pointEntity("info_target", [x, y, 8], { msscript_monster: script, msscript_respawn: 20, angles: [0, 180, 0] }));

// The strike (msscript's src/plugin/strike.cpp), east of the yard through the pen: an arena room whose door closes behind the
// players for two waves and whose far door opens when they are cleared, then a pit where the boss comes (BO's
// boss mech, monsters/boss_mech), and the end chest that appears when it dies. Both rooms are under the same sky, x 528..1696
const ARENA = { x: [X + T, 1040] }; // the arena room
const PIT = { x: [1056, 1696] }; // the boss's pit
world.push(
  box([X + T, -Y - T, -T], [PIT.x[1] + T, Y + T, 0], { top: "cs_grass", sides: "rocks" }), // their ground
  box([X + T, -Y - T, H], [PIT.x[1] + T, Y + T, H + T], SKY), // their sky
  box([X + T, -Y - T, 0], [PIT.x[1], -Y, H], WALL), // south
  box([X + T, Y, 0], [PIT.x[1], Y + T, H], WALL), // north
  box([PIT.x[1], -Y - T, 0], [PIT.x[1] + T, Y + T, H], WALL), // east
  // between the arena and the pit: a doorway as the yard's
  box([ARENA.x[1], -Y, 0], [PIT.x[0], -64, H], WALL),
  box([ARENA.x[1], 64, 0], [PIT.x[0], Y, H], WALL),
  box([ARENA.x[1], -64, 128], [PIT.x[0], 64, H], WALL),
);
// The doors: each drawn where it stands closed, moving up (angle -1) and toggled by the plugin (Toggle, 32). The way in starts
// open (Starts Open, 1) and closes when the fight starts; the way out starts closed and opens when the arena is cleared
const door = (x, name, flags) =>
  E(brushEntity("func_door", [box([x, -64, 0], [x + T, 64, 128], "door002")], { targetname: name, angle: -1, spawnflags: flags, speed: 160, lip: 8, wait: -1 }));
door(X, "arena_in", 1 + 32);
door(ARENA.x[1], "arena_out", 32);
// The arena: a volume over the room's floor, a step past the door so the door closes behind the players
E(brushEntity("func_ms_arena", [box([ARENA.x[0] + 48, -Y + 32, 0], [ARENA.x[1] - 32, Y - 32, 128], "metal2")], {
  targetname: "arena1", doors: "arena_in", exits: "arena_out", wavegap: 4,
}));
// Its waves: rats from both corners of the far side, then skeletons from the far door and more rats from the north
for (const [wave, monster, count, x, y, delay] of [
  [1, "monsters/giantrat", 2, 960, -300, 0],
  [1, "monsters/giantrat", 2, 960, 300, 0],
  [2, "monsters/skeleton", 2, 960, 0, 0],
  [2, "monsters/giantrat", 2, 700, 300, 2],
])
  E(pointEntity("info_ms_wave", [x, y, 8], { arena: "arena1", wave, monster, count, delay, spread: 40, angles: [0, 180, 0] }));
// A checkpoint inside the arena's door, so a player who falls in the fight comes back in it, and one at the pit's door
E(pointEntity("info_ms_checkpoint", [600, 0, 36], { angles: [0, 0, 0], radius: 72, targetname: "cp_arena" }));
E(pointEntity("info_ms_checkpoint", [1100, 0, 36], { angles: [0, 0, 0], radius: 72, targetname: "cp_pit" }));
// The boss: its arena is the pit (a point and a radius), the way in closes behind the players while it lives
E(pointEntity("info_ms_boss", [1500, 0, 8], {
  targetname: "boss_pit", monster: "monsters/boss_mech", name: "Excavator", radius: 300, height: 192, doors: "arena_out", angles: [0, 180, 0],
}));
// The end chest, in the pit's middle
E(pointEntity("info_ms_strike_chest", [1320, 0, 0], { boss: "boss_pit", angles: [0, 180, 0] }));
for (const x of [784, 1376]) E(light([x, 0, 200], { color: [255, 225, 180], brightness: 170 }));

// Light: the sky's, warm and high, and a few lamps so the pen is not dark
E(pointEntity("light_environment", [0, 0, 200], { _light: [255, 240, 215, 220], angles: [-55, 30, 0], pitch: -55 }));
for (const [x, y] of [[-320, 0], [0, -200], [0, 200], [360, 0]]) E(light([x, y, 200], { color: [255, 225, 180], brightness: 160 }));

const map = {
  worldspawn: { message: "msscript test yard", wad: WADS, skyname: "grnplsnt", MaxRange: 4096 },
  brushes: world,
  entities,
};
const mapFile = join(OUT, `${NAME}.map`);
writeFileSync(mapFile, maps.writeMap(map));
console.log(`wrote ${mapFile}: ${world.length} brushes, ${entities.length} entities`);
const textures = new Set(WADS.flatMap((w) => maps.wadTextureNames(readFileSync(w))).map((n) => n.toUpperCase()));
const plan = maps.checkPlan(map, { textures: [...textures] });
for (const line of [...plan.errors.map((e) => `ERROR ${e}`), ...plan.warnings.map((w) => `warn ${w}`)]) console.log(" ", line.slice(0, 400));
if (args.includes("--no-compile") || plan.errors.length) process.exit(plan.errors.length ? 1 : 0);
const result = maps.compileMap(mapFile, { wads: WADS, fast: args.includes("--fast") });
console.log(maps.compileSummary(result));
if (!result.bsp) process.exit(1);
