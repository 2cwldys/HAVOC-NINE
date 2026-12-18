// The Sapper's Torch's pictures (toolpreview.mjs says which): node export-weapons/sapperstorch/build/previews.mjs [--out <folder>]
import { fileURLToPath } from "node:url";
import { previews } from "./toolpreview.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const a = process.argv.slice(2);
const out = a.includes("--out") ? a[a.indexOf("--out") + 1] : here("../previews");
const players = here("../../../H9XASH/ts/models/player");
for (const f of previews({
  name: "sapperstorch",
  kind: "torch",
  dir: here("../ts/models/h9"),
  out,
  drawSeq: 1,
  players: [["merc", `${players}/merc/merc.mdl`], ["MSR_Recon", `${players}/MSR_Recon/MSR_Recon.mdl`], ["RHEngineer", `${players}/RHEngineer/RHEngineer.mdl`]],
}))
  console.log(f);
