// The Great Shambler Mutant: Classic's bog creature (models/monsters/shambler.mdl, MSRevive/assets, GPLv3; Classic's Greater
// Shambler) as a heavy thing of the Mars hive. Same bones, sequences and events; painted again: swollen red flesh thick with
// the hive's growths, a rust shell over its back and shoulders, dark claws, a raw mouth. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const { bone, n } = q;
  if (/Finger/.test(bone)) return "dark";
  if (/Head/.test(bone)) return L < 0.15 ? "gut" : "flesh";
  if ((/Spine|Neck|Clavicle/.test(bone) || /Arm$/.test(bone)) && n[0] < -0.25) return "chitin"; // its back
  if (n[2] > 0.6) return "chitin"; // the shoulders
  return "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/shambler.mdl");
  const mdl = repaint(src, hivePainter(zone, { cell: 10, chance: 0.45, r0: 2.0, r1: 4.2, seed: 101 }), { seed: 101 });
  return { mdl, src, blank: [] };
}
