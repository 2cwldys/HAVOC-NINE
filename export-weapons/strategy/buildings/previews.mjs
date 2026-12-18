// Pictures of the Strategy buildings (HAVOC 9), by SMAK's software renderer. For each building: a sheet of every skin family
// (rows: skin 0 to 8, i.e. neutral, MSR, Insurrection, each intact, damaged, heavily damaged) in front, side and three-quarter
// views; and a scene sheet with a 72-unit player beside it (orbit view and front, per skin). Also a single front picture of skin 0.
//   node buildings/previews.mjs [--out <folder>]
// Default --out is the scratchpad folder strategy_buildings. The scenes are previews only (not written to the game).
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { propMdl, K } from "../build/lib.mjs";
import { sceneOf } from "./lib.mjs";
import { BUILDINGS } from "./models.mjs";

const argv = process.argv.slice(2);
const OUT = argv.includes("--out") ? argv[argv.indexOf("--out") + 1] : "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_buildings";
mkdirSync(OUT, { recursive: true });
const BG = [104, 100, 96];
const save = (name, img) => writeFileSync(join(OUT, name), K.png(img.width, img.height, img.rgba));
const VIEWS = [
  ["front", { view: "front" }],
  ["side", { view: "side" }],
  ["threequarter", { view: "orbit", yaw: 35, pitch: 20 }],
];
const SCENE = [
  ["orbit", { view: "orbit", yaw: 35, pitch: 15 }],
  ["front", { view: "front" }],
];

for (const make of BUILDINGS) {
  const spec = make();
  const prop = propMdl(spec);
  const shots = [], labels = [];
  for (let skin = 0; skin < prop.families; skin++)
    for (const [vname, view] of VIEWS) {
      const img = K.render(prop.mdl, { ...view, skin, width: 480, height: 360, background: BG });
      save(`${spec.name}_skin${skin}_${vname}.png`, img);
      shots.push(img);
      labels.push(`skin ${skin} ${vname}`);
    }
  save(`${spec.name}_sheet.png`, K.tile(shots, 3, labels));

  const scene = propMdl(sceneOf(spec));
  const sshots = [], slabels = [];
  for (let skin = 0; skin < scene.families; skin++)
    for (const [vname, view] of SCENE) {
      sshots.push(K.render(scene.mdl, { ...view, skin, width: 480, height: 360, background: BG }));
      slabels.push(`skin ${skin} ${vname} (player 72)`);
    }
  save(`${spec.name}_scene_sheet.png`, K.tile(sshots, 2, slabels));
  console.log(`${spec.name}: ${prop.families} skins, sheets in ${OUT}`);
}
