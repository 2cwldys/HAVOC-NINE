// The Hunter Mutant: Classic's hunter (models/monsters/hunter1.mdl, MSRevive/assets, GPLv3; Classic's Gloam) as a hive thing of
// the Mars outpost. Same bones, sequences and events; painted again: red flesh, a rust shell down its back and tail, dark
// claws and a raw mouth, the hive's growths. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const { bone, n } = q;
  if (/Finger|Toe/.test(bone)) return "dark";
  if (/Head/.test(bone)) {
    const o = q.orig();
    if (o[0] > 0.45 && o[0] > o[1] * 1.6) return "gut";
    return n[2] > 0.3 ? "chitin" : "flesh";
  }
  if (/Tail/.test(bone)) return "chitin";
  if (/Spine|Neck|Pelvis/.test(bone) && n[0] < -0.2) return "chitin"; // its back
  return "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/hunter1.mdl");
  const mdl = repaint(src, hivePainter(zone, { cell: 9, chance: 0.3, r0: 1.6, r1: 3.2, seed: 61 }));
  return { mdl, src, blank: [] };
}
