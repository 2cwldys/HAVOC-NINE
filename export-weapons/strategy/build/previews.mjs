// Pictures of the built Strategy props, by SMAK's software renderer (after models.mjs). For each model, each skin family and
// three views (front, side, three-quarter): <model>_skin<n>_<view>.png, and a sheet of all of them per model: <model>_sheet.png.
//   node previews.mjs [--models <folder with the built models>] [--out <folder>]
// Default --out is the scratchpad folder the Strategy art goes in (C:\Users\sdpay\AppData\Local\Temp\claude\s\860517712617\scratchpad\strategy_art).
import { readFileSync, writeFileSync, mkdirSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { OUT as MODELS_DEFAULT, K } from "./lib.mjs";

const argv = process.argv.slice(2);
const opt = (k, d) => (argv.includes(k) ? argv[argv.indexOf(k) + 1] : d);
const MODELS = opt("--models", MODELS_DEFAULT);
const OUT = opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_art");
mkdirSync(OUT, { recursive: true });

const VIEWS = [
  ["front", { view: "front" }],
  ["side", { view: "side" }],
  ["threequarter", { view: "orbit", yaw: 35, pitch: 20 }],
];
const BG = [104, 100, 96];
const save = (name, img) => writeFileSync(join(OUT, name), K.png(img.width, img.height, img.rgba));

for (const file of readdirSync(MODELS).filter((f) => f.endsWith(".mdl")).sort()) {
  const mdl = readFileSync(join(MODELS, file));
  const base = file.replace(/\.mdl$/, "");
  const skins = K.skinFamilies(mdl).length || 1;
  const shots = [], labels = [];
  for (let skin = 0; skin < skins; skin++)
    for (const [vname, view] of VIEWS) {
      const img = K.render(mdl, { ...view, skin, width: 480, height: 360, background: BG });
      save(`${base}_skin${skin}_${vname}.png`, img);
      shots.push(img);
      labels.push(`skin ${skin} ${vname}`);
    }
  // one sheet per model: a row per skin, the three views across
  const sheet = K.tile(shots, 3, labels);
  save(`${base}_sheet.png`, sheet);
  console.log(`${base}: ${skins} skins x ${VIEWS.length} views -> ${OUT}`);
}
