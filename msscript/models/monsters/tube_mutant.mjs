// The Tube Mutant: Classic's oodle-beak (models/monsters/tube.mdl, MSRevive/assets, GPLv3) as a hive thing of the Mars outpost.
// Same bones, sequences and events; painted again: the tubes on its back as bone stained by the red dust, raw and glowing
// inside their mouths, the body red flesh, the hive's growths. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const o = q.orig();
  if (o[0] > 0.4 && o[0] > o[1] * 1.6) return L > 0.35 ? "eye" : "gut"; // the red inside of the tubes
  if (q.p[2] > 34) return L < 0.2 ? "gut" : "bone"; // the tubes
  return "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/tube.mdl");
  const mdl = repaint(src, hivePainter(zone, { cell: 8, chance: 0.25, r0: 1.4, r1: 2.8, seed: 111 }), { seed: 111 });
  return { mdl, src, blank: [] };
}
