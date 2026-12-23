// Pictures of the built set pieces, by SMAK's software renderer (after models.mjs). For each model, each skin family and three views
// (front, side, three-quarter): <model>_skin<n>_<view>.png, and one sheet per model: <model>_sheet.png.
//   node export-weapons/strategy/setpieces/previews.mjs [--models <folder>] [--out <folder>]
// Default --out is the scratchpad folder for the set pieces (C:\Users\sdpay\AppData\Local\Temp\claude\s\860517712617\scratchpad\strategy_setpieces).
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { OUT as MODELS_DEFAULT, K } from "../build/lib.mjs";

const PIECES = ["st_pipe", "st_pipe_broken", "st_girder", "st_girder_twisted", "st_slab_a", "st_slab_b", "st_orecar", "st_towershell", "st_stackcrown"];
const argv = process.argv.slice(2);
const opt = (k, d) => (argv.includes(k) ? argv[argv.indexOf(k) + 1] : d);
const MODELS = opt("--models", MODELS_DEFAULT);
const OUT = opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_setpieces");
mkdirSync(OUT, { recursive: true });

const VIEWS = [
  ["front", { view: "front" }],
  ["side", { view: "side" }],
  ["threequarter", { view: "orbit", yaw: 35, pitch: 20 }],
];
const BG = [104, 100, 96];
const save = (name, img) => writeFileSync(join(OUT, name), K.png(img.width, img.height, img.rgba));

for (const base of PIECES) {
  const mdl = readFileSync(join(MODELS, `${base}.mdl`));
  const skins = K.skinFamilies(mdl).length || 1;
  const shots = [], labels = [];
  for (let skin = 0; skin < skins; skin++)
    for (const [vname, view] of VIEWS) {
      const img = K.render(mdl, { ...view, skin, width: 480, height: 360, background: BG });
      save(`${base}_skin${skin}_${vname}.png`, img);
      shots.push(img);
      labels.push(`skin ${skin} ${vname}`);
    }
  save(`${base}_sheet.png`, K.tile(shots, 3, labels));
  console.log(`${base}: ${skins} skins x ${VIEWS.length} views -> ${OUT}`);
}
