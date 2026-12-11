// Renders the mechs of Apollo RP's inventory (ARP_H9Mech) to the pictures of its icon sheet: SMAK's software renderer (smak/make/icon.mjs), the
// Mech player model standing in its idle pose, the whole body, seen a little from its right and from above, 8 times the picture's size and reduced,
// the ground transparent. make_arpicons.py tints them by side (mech_frames).
//   node modelling\arpicons\bake_mech.mjs [picture size = 32]
// Writes modelling\arpicons\baked_mech\<model>.png, RGBA, for mech_msr_bot, mech_ins_bot and mech_bm_bot (H9XASH\ts\models\player). SMAK is the repository's own (smak/).
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..", "..");
const { iconPicture, reducedPicture } = await import(pathToFileURL(resolve(ROOT, "smak/make/icon.mjs")).href);
const { png } = await import(pathToFileURL(resolve(ROOT, "smak/core/image.mjs")).href);

const to = Number(process.argv[2] || 32);
const k = 8;
const side = to * k;
const outDir = resolve(HERE, "baked_mech");
mkdirSync(outDir, { recursive: true });

for (const name of ["mech_msr_bot", "mech_ins_bot", "mech_bm_bot"]) {
  const buf = readFileSync(resolve(ROOT, "H9XASH", "ts", "models", "player", name, name + ".mdl"));
  // sequence 1 is standard_idle; yaw 0 is the model's front
  const r = iconPicture(buf, { side, seq: 1, view: { yaw: 25, pitch: 8 }, levels: { gamma: 0.7, gain: 1.3 } });
  const rgb = reducedPicture(r.rgb, side, k);
  const rgba = new Uint8Array(to * to * 4);
  for (let p = 0; p < to * to; p++) {
    const R = rgb[p * 3], G = rgb[p * 3 + 1], B = rgb[p * 3 + 2];
    rgba[p * 4] = R; rgba[p * 4 + 1] = G; rgba[p * 4 + 2] = B;
    rgba[p * 4 + 3] = R + G + B > 6 ? 255 : 0;
  }
  writeFileSync(`${outDir}/${name}.png`, png(to, to, rgba));
}
console.log(`3 pictures of ${to} x ${to} in ${outDir}`);
