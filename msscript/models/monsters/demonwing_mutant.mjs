// The Demonwing Mutants: Classic's demonwings (models/monsters/demonwing.mdl, demonwing_med.mdl, demonwing_large.mdl and
// demonwing_large_fancy.mdl, MSRevive/assets, GPLv3) as fliers of the Mars hive. Same bones, sequences and events; painted
// again: wings of dark red skin with veins, a rust shell on the body and head, a bone jaw, a raw tongue, the hive's growths.
// Only the first skin family is kept (Classic's venom and ice ones are gone); skins 1 to 3: the toxic, acid and alpha kinds.
// This file builds the small one; big_, huge_ and fire_demonwing_mutant.mjs build the others with buildDemonwing.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const t = q.tex;
  if (/Wing/i.test(t)) return "membrane";
  if (/Tounge/i.test(t)) return "gut";
  if (/Jaw/i.test(t)) return "bone";
  if (/Delt|chrome/i.test(t)) return "chitin";
  if (/Intake/i.test(t)) return L < 0.3 ? "gut" : "flesh";
  if (/Head/i.test(t)) return L < 0.1 ? "eye" : "chitin";
  return q.n[2] > 0 ? "chitin" : "flesh"; // the sides: shell above, flesh below
}

export function buildDemonwing(file, seed, cell) {
  const src = readFileSync(MSR_MODELS + "/monsters/" + file);
  const mdl = repaint(src, hivePainter(zone, { cell, chance: 0.3, r0: cell * 0.18, r1: cell * 0.35, seed }));
  return { mdl, src, blank: [] };
}

export const build = () => buildDemonwing("demonwing.mdl", 51, 10);
