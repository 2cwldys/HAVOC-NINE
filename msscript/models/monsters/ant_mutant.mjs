// The Ant Mutant: Classic's giant ant (models/monsters/ant_size1.mdl, MSRevive/assets, GPLv3) as a hive thing of the Mars
// outpost. Same bones, sequences and events; painted again: a rust-black shell with dark seams, raw flesh at the joints and
// the belly, green growths, and red wings for the body that has them. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

// the ant stands along x, its head forward (x over 14), the belly behind (x under -10)
export function antZone(q, L) {
  const { p, n, tex } = q;
  if (/dragonfly/i.test(tex)) return "membrane";
  if (p[0] < -12 && n[2] < -0.3) return "flesh"; // the soft underside of the belly
  if (L < 0.12) return "flesh"; // the joints
  return "chitin";
}

export function buildAnt(file, seed) {
  const src = readFileSync(MSR_MODELS + "/monsters/" + file);
  const mdl = repaint(src, hivePainter(antZone, { cell: 8, chance: 0.4, r0: 1.8, r1: 3.4, seed }), { poses: [{ seq: 0, frame: 0, body: 0 }, { seq: 0, frame: 0, body: 1 }] });
  return { mdl, src, blank: [] };
}

export const build = () => buildAnt("ant_size1.mdl", 21);
