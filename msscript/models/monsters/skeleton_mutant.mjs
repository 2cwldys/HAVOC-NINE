// The Skeleton Mutant: Classic's tall skeleton (models/monsters/skeleton3.mdl, MSRevive/assets, GPLv3) as what the hive left of a
// miner of the Mars outpost. Same bones, sequences and events; painted again: bone stained by the red dust, and on what flesh
// is left the scraps of a hazard-yellow work suit, raw flesh and the hive's growths. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS, hash } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const t = q.tex;
  if (/zombie_soldier/i.test(t)) {
    if (L < 0.12) return "gut";
    // patches of the suit over the flesh, placed by cells of the body
    return hash(Math.floor(q.p[1] / 9), Math.floor(q.p[2] / 9), 93) > 0.45 ? "suit" : "flesh";
  }
  if (/Mouth/i.test(t)) return "gut";
  return "bone";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/skeleton3.mdl");
  const mdl = repaint(src, hivePainter(zone, { cell: 11, chance: 0.2, r0: 1.4, r1: 2.8, seed: 91, gain: 3.2 }), { seed: 91 });
  return { mdl, src, blank: [] };
}
