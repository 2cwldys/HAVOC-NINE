// The Soldier Ant Mutant: Classic's fire ant warrior (models/monsters/ant_size2.mdl, MSRevive/assets, GPLv3), the larger ant,
// painted as the Ant Mutant is (ant_mutant.mjs) with more growths on it. Same bones, sequences and events.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";
import { antZone } from "./ant_mutant.mjs";

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/ant_size2.mdl");
  const mdl = repaint(src, hivePainter(antZone, { cell: 8, chance: 0.6, r0: 2.0, r1: 4.0, seed: 22 }), { poses: [{ seq: 0, frame: 0, body: 0 }, { seq: 0, frame: 0, body: 1 }] });
  return { mdl, src, blank: [] };
}
