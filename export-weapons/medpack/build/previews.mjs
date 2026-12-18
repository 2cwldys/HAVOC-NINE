// The medpack's pictures (../../sapperstorch/build/toolpreview.mjs says which; "medpack" adds the heal beam the client draws):
//   node export-weapons/medpack/build/previews.mjs [--out <folder>]
// Takes the heavy-job lock (export-map/heavy.mjs).
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { heavyLock } from "../../../export-map/heavy.mjs";
import { previews } from "../../sapperstorch/build/toolpreview.mjs";

heavyLock("medpack previews (export-weapons/medpack/build/previews.mjs)");
const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const a = process.argv.slice(2);
const out = a.includes("--out") ? a[a.indexOf("--out") + 1] : here("../previews");
const players = here("../../../H9XASH/ts/models/player");
const { screen } = JSON.parse(readFileSync(here("../source/v_gun.json"), "utf8"));
for (const f of previews({
  name: "medpack",
  kind: "medpack",
  hold: "idle_onehanded",
  dir: here("../ts/models/h9"),
  out,
  drawSeq: 2,
  screen,
  players: [["merc", `${players}/merc/merc.mdl`], ["MSR_Recon", `${players}/MSR_Recon/MSR_Recon.mdl`], ["RHEngineer", `${players}/RHEngineer/RHEngineer.mdl`]],
}))
  console.log(f);

// the back panel's live status screen in first person: the bodypart medpack_status's submodel (bars + 5 when cooling down) as the
// client sets it from st_medic's H9StMed (cl_dll/h9_medpack_fx.cpp): 4, 2 and 0 charges ready, and 2 while cooling down
{
  const K = await import(new URL("../../../SMAK/src/index.mjs", import.meta.url).href);
  const v = readFileSync(here("../ts/models/h9/v_medpack.mdl"));
  const info = K.readMdl(v);
  const part = info.bodyparts.findIndex((b) => b.name === "medpack_status");
  const base = info.bodyparts[part].base;
  for (const [label, sub] of [["4", 4], ["2", 2], ["0", 0], ["2_cooldown", 7]]) {
    const img = K.render(v, { view: "first", screen: "16:9", fov: 90, width: 1280, seq: 0, frame: 0, body: sub * base });
    const file = join(out, `v_medpack_charges_${label}.png`);
    writeFileSync(file, K.png(img.width, img.height, img.rgba));
    console.log(file);
  }
}
