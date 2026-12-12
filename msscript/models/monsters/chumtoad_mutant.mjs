// The Chumtoad Mutant: MSR's chumtoad (models/monsters/chumtoad.mdl, MSRevive/assets, GPLv3) as a hive thing of the Mars outpost.
// Same bones, sequences and events; painted again: a shell of rust and red flesh, the hive's growths, and its one eye glowing
// green. Skins 0 to 2 are its eye open, half shut and shut (the script blinks through them); 3 to 5, 6 to 8 and 9 to 11 the
// same for the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

export const SKIN_STEP = 3;
function zone(q, L) {
  const o = q.orig();
  if (/Tounge/i.test(q.tex)) return "gut";
  if (/Eye/i.test(q.tex)) return o[0] > 0.55 && o[2] < 0.3 && o[0] > o[1] * 1.5 ? "eye" : o[0] + o[1] + o[2] < 0.25 ? "dark" : "flesh"; // the iris; the lids are skin
  if (q.n[2] > 0.2) return "chitin"; // its back
  return "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/chumtoad.mdl");
  const poses = [0, 1, 2].map((skin) => ({ seq: 0, frame: 0, body: 0, skin }));
  const mdl = repaint(src, hivePainter(zone, { cell: 3, chance: 0.3, r0: 0.6, r1: 1.2, seed: 41 }), { poses, keep: 3 });
  return { mdl, src, blank: [] };
}
