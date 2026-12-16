// h9_tsrp_space: the map every ship session loads. Open space under the h9space sky; one slot with the cargo
// hauler placed as a sub-BSP (rendermode 4: its {h9_window faces are see-through); round the slot, four far planes of
// star streaks (func_conveyor, additive) that scroll aft: the moving starfield.
// The start is in the cockpit.   node space.mjs
import { heavyLock } from "../heavy.mjs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { writeFileSync, readFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
const SMAK = process.env.SMAK ? pathToFileURL(resolve(process.env.SMAK) + "/").href : new URL("../../SMAK/", import.meta.url).href;
const HERE = fileURLToPath(new URL("./", import.meta.url));
const { box, hollow, light, playerStart, writeMap, pointEntity, brushEntity } = await import(SMAK + "make/maps/source.mjs");
const { checkPlan, wadTextureNames } = await import(SMAK + "check/maps/plan.mjs");
const { findCompilers, compileMap, compileSummary } = await import(SMAK + "make/maps/compile.mjs");

const OUT = HERE + "out";
mkdirSync(OUT, { recursive: true });
const WAD = HERE + "out/hive.wad";
const SHIPWAD = HERE + "h9ship.wad";
const textures = [...wadTextureNames(readFileSync(WAD)), ...wadTextureNames(readFileSync(SHIPWAD))];

const R = 4000;
const SLOT = [-1000, 0, -200]; // the ship's origin: it spans x 60..1908, y -264..264, z 0..400 of its own
const streak = (min, max) => brushEntity("func_conveyor", [box(min, max, { name: "h9_starstreak", scale: 2 })],
  { targetname: "stars_slot1", speed: 600, angles: [0, 180, 0], rendermode: 5, renderamt: 220, spawnflags: 3 });
const map = {
  worldspawn: { message: "HAVOC 9 ships", skyname: "h9space", wad: [WAD, SHIPWAD] },
  brushes: hollow([-R, -R, -R], [R, R, R], 16, "sky"),
  entities: [
    pointEntity("info_h9_subbsp", SLOT, { bsp: "maps/ships/cargoship.bsp", instance: "ship_1", rendermode: 4, renderamt: 255 }),
    // a travelling ship takes the place of the one above (h9_subbsp.cpp, "space"): the same place for the cargo ship, whose bounds are -60 -528 -60 .. 1908 528 646
    pointEntity("info_h9_dock", [SLOT[0] + 924, SLOT[1], SLOT[2] - 60], { targetname: "bay_1", bay: 1, space: 1, size: "2800 1400 1000" }),
    streak([-2600, 1100, -900], [2600, 1116, 900]),
    streak([-2600, -1116, -900], [2600, -1100, 900]),
    streak([-2600, -1100, 900], [2600, 1100, 916]),
    streak([-2600, -1100, -916], [2600, 1100, -900]),
    pointEntity("light_environment", [0, 0, 3000], { _light: [200, 210, 255, 60], angles: [-60, 30, 0] }),
    playerStart([SLOT[0] + 1650, SLOT[1], SLOT[2] + 128], 0),
  ],
};
const file = join(OUT, "h9_tsrp_space.map");
writeFileSync(file, writeMap(map));
const plan = checkPlan(map, { textures });
for (const e of plan.errors) console.log("ERROR: " + e);
for (const w of plan.warnings) console.log("warning: " + w);
if (plan.errors.length) process.exit(1);
const compilers = findCompilers({ folder: HERE + "../sdhlt-goldsrc-net/tools" });
heavyLock("cargo ship space compile");                  // one heavy job at a time (../heavy.mjs)
const result = compileMap(file, { wads: [WAD, SHIPWAD], wadinclude: true, compilers, engine: "xash", format: "bsp2", threads: 4 });
console.log(compileSummary(result));
