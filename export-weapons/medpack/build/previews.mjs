// The medpack's pictures (../../sapperstorch/build/toolpreview.mjs says which; "medpack" adds the heal beam the client draws):
//   node export-weapons/medpack/build/previews.mjs [--out <folder>]
// Takes the heavy-job lock (export-map/heavy.mjs).
import { readFileSync } from "node:fs";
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
