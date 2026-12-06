// adv_signal_test: msscript's test map for the encounter entities of src/plugin/strike.cpp (design/coop-maps-study.md) and
// the bridge from the game's entities to them (reTS's CMSSignal). Three rooms in a row under the sky:
//   - room A (the start): a supply cache by the starts; a trigger_once across the room that fires a hidden spawn of rats
//     in a closet on the north side (total 6, at most 2 alive), whose last kill fires a second cache; two switches, one on
//     each long wall, that feed a two-switch objective; when both are thrown it fires "gate": the gate door into room B
//     opens, and the checkpoint just past it (when fired) starts to count;
//   - room B: a placed skeleton that wakes by sight (it comes when a player is within 1500 units), whose death fires a
//     placed rat that waits for a fire; a switch that fires a multi_manager, which starts a 20 second hold in the room's
//     middle and a spawn of rats that runs until the hold is over; the door to room C closes while the hold runs;
//   - room C: an empty end room behind that door.
//
//   node maps/adv_signal_test.mjs [--fast] [--no-compile]
//
// writes build/maps/adv_signal_test.map and .bsp, through SMAK's maps module as adv_test.mjs does.
import { join, dirname, resolve } from "node:path";
import { writeFileSync, readFileSync, mkdirSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
import { paths } from "../paths.mjs"; // SMAK_DIR, H9_GAME (the WADs), VHLT_DIR, as adv_test.mjs
const SMAK = paths.SMAK_DIR;
const { maps } = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
const OUT = join(ROOT, "build/maps");
const NAME = "adv_signal_test";
const HL = paths.H9_GAME;
const WADS = [join(HL, "ts/specialists.wad"), join(HL, "valve/halflife.wad")];
const args = process.argv.slice(2);
const { box, pointEntity, brushEntity, light, playerStart } = maps;
mkdirSync(OUT, { recursive: true });

// The rooms: A x -768..0, B x 16..1024, C x 1040..1296; y -384..384 (a closet north of A to y 512); walls to 256
const X0 = -768, XB = 16, XC = 1040, X1 = 1296, Y = 384, YN = 512, H = 256, T = 16;
const WALL = "stonewall1";
const world = [
  box([X0 - T, -Y - T, -T], [X1 + T, YN + T, 0], { top: "cs_grass", sides: "rocks" }), // the ground
  box([X0 - T, -Y - T, H], [X1 + T, YN + T, H + T], "sky"), // the sky
  box([X0 - T, -Y - T, 0], [X0, YN + T, H], WALL), // west
  box([X1, -Y - T, 0], [X1 + T, YN + T, H], WALL), // east
  box([X0, -Y - T, 0], [X1, -Y, H], WALL), // south
  box([X0, YN, 0], [X1, YN + T, H], WALL), // north, behind the closet
  // the north strip is solid but for the closet (x -256..-128), whose opening faces room A
  box([X0, Y, 0], [-256, YN, H], WALL),
  box([-128, Y, 0], [X1, YN, H], WALL),
];
// The walls between the rooms, each with a doorway 128 wide and 128 high in its middle
for (const x of [0, XC - T])
  world.push(box([x, -Y, 0], [x + T, -64, H], WALL), box([x, 64, 0], [x + T, Y, H], WALL), box([x, -64, 128], [x + T, 64, H], WALL));

const entities = [];
const E = (e) => entities.push(e);

// The starts, facing east
for (const y of [-144, -48, 48, 144]) E(playerStart([-700, y, 0], 0, "info_player_deathmatch"));
E(playerStart([-700, 0, 0], 0));
E(pointEntity("info_ms_charselect", [-740, 0, 64], { angles: [0, 0, 0] }));
E(pointEntity("info_ms_checkpoint", [-620, 0, 36], { angles: [0, 0, 0], radius: 96, targetname: "cp_start" }));

// Room A. The supply cache by the starts: there from the map's start, once for each character
E(pointEntity("info_ms_cache", [-640, -300, 0], { targetname: "cache_start", angles: [0, 90, 0], health: 1, ammo: 1 }));
// The trigger across the room: the rats in the closet come
E(brushEntity("trigger_once", [box([-360, -Y, 0], [-328, Y, 128], "aaatrigger")], { target: "sp_closet" }));
// The hidden spawn: 6 rats in all, at most 2 alive, 2 at first, each where nobody in the room can see it come; the
// last one's death opens the second cache
E(pointEntity("info_ms_spawn", [-192, 448, 8], {
  targetname: "sp_closet", monster: "monsters/giantrat", count: 2, maxlive: 2, total: 6, interval: 2, spread: 40, hidden: 1,
  target: "cache_reward", angles: [0, 270, 0],
}));
E(pointEntity("info_ms_cache", [-640, 300, 0], { targetname: "cache_reward", when: "fired", angles: [0, 270, 0], health: "health_mpotion", uses: 2 }));
// The two switches, one on each long wall, and the objective they feed: both thrown, it fires "gate"
const button = (y0, y1) => E(brushEntity("func_button", [box([-560, y0, 48], [-528, y1, 80], "+0button1")], { target: "obj_gate", wait: -1, spawnflags: 1, sounds: 1 }));
button(-Y, -Y + 8);
button(Y - 8, Y);
E(pointEntity("info_ms_objective", [-544, 0, 96], {
  targetname: "obj_gate", when: "start", need: 2, step: 1, message: "Throw both switches to open the gate", done: "The gate is open", target: "gate",
}));
// The gate: a door that rises when fired, and stays up
E(brushEntity("func_door", [box([0, -64, 0], [T, 64, 128], "door002")], { targetname: "gate", angle: -1, speed: 160, lip: 8, wait: -1 }));

// Room B. The checkpoint past the gate counts only once "gate" is fired
E(pointEntity("info_ms_checkpoint", [96, 0, 36], { angles: [0, 0, 0], radius: 72, targetname: "gate", when: "fired" }));
// A skeleton on guard that wakes by sight (more than 1500 units from the starts), and a rat that comes when it dies
E(pointEntity("info_ms_monster", [900, -250, 8], { targetname: "mon_guard", monster: "monsters/skeleton", wake: "sight", target: "guard_dead", angles: [0, 180, 0] }));
E(pointEntity("info_ms_monster", [900, 250, 8], { targetname: "guard_dead", monster: "monsters/giantrat", wake: "fired", angles: [0, 180, 0] }));
// The hold: a switch on the south wall fires a multi_manager, which starts the hold and its rats
E(brushEntity("func_button", [box([584, -Y, 48], [616, -Y + 8, 80], "+0button1")], { target: "mm_hold", wait: -1, spawnflags: 1, sounds: 1 }));
E(pointEntity("multi_manager", [600, -300, 64], { targetname: "mm_hold", hold_b: 0, sp_hold: 0.5 }));
E(pointEntity("info_ms_hold", [520, 0, 0], {
  targetname: "hold_b", radius: 320, height: 192, seconds: 20, doors: "door_c", message: "Hold the room for 20 seconds", target: "cache_end",
}));
E(pointEntity("info_ms_spawn", [940, 300, 8], {
  targetname: "sp_hold", monster: "monsters/giantrat", count: 1, maxlive: 2, total: 8, interval: 3, until: "hold_b", angles: [0, 180, 0],
}));
// The door to room C: open, closed while the hold runs (Starts Open 1, Toggle 32)
E(brushEntity("func_door", [box([XC - T, -64, 0], [XC, 64, 128], "door002")], { targetname: "door_c", angle: -1, spawnflags: 1 + 32, speed: 160, lip: 8, wait: -1 }));
// Room C: a cache that the hold's end opens
E(pointEntity("info_ms_cache", [1180, 0, 0], { targetname: "cache_end", when: "fired", angles: [0, 180, 0], health: 2, uses: "player" }));

// Light
E(pointEntity("light_environment", [0, 0, 200], { _light: [255, 240, 215, 220], angles: [-55, 30, 0], pitch: -55 }));
for (const [x, y] of [[-600, 0], [-250, 0], [-192, 448], [300, 0], [800, 0], [1160, 0]]) E(light([x, y, 200], { color: [255, 225, 180], brightness: 160 }));

const map = {
  worldspawn: { message: "msscript encounter test", wad: WADS, skyname: "grnplsnt", MaxRange: 4096 },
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
