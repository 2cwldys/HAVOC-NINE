// The Beak Mutant: Classic's trencherbeak (models/monsters/Beak.mdl, MSRevive/assets, GPLv3) as a hive thing of the Mars outpost.
// Same bones, sequences and events; painted again: red flesh with green growths, a beak of dust-stained bone, a raw mouth and
// shell on the legs. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const o = q.orig();
  if (o[0] > 0.45 && o[0] > o[1] * 1.8) return "gut"; // the red lips and mouth
  if (/^Bone0/.test(q.bone)) return "bone"; // the beak
  if (/Calf|HorseLink|Foot/.test(q.bone)) return "chitin";
  return "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/Beak.mdl");
  const mdl = repaint(src, hivePainter(zone, { cell: 7, chance: 0.3, r0: 1.5, r1: 3.0, seed: 31 }));
  return { mdl, src, blank: [] };
}
