// The Huge Mutant: Classic's huge zombie (models/monsters/zombie_huge.mdl, MSRevive/assets, GPLv3), the medium zombie's skeleton
// and animations at about one and a half times its size, painted as the Mutant is (mutant.mjs): the same heavier body and the
// same Mars miner's paint, placed by the Mutant's measures scaled down to this body. Same bones, sequences and events.
// Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { smak, MSR_MODELS, bake, fillUnworn } from "./lib/base.mjs";
import { girth } from "./lib/shape.mjs";
import { paintMutant } from "./mutant.mjs";
import { withVariantSkins } from "./lib/skins.mjs";

// the medium zombie stands 85 units tall, the huge one 133: the Mutant's paint reads the point as it would be on the medium one
const SCALE = 85 / 133;
function paintHuge(q) {
  const small = Object.create(q);
  Object.defineProperty(small, "p", { value: q.p.map((c) => c * SCALE) });
  return paintMutant(small);
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/zombie_huge.mdl");
  let mdl = girth(src, { "Spine|Pelvis": [1, 1.55, 1.7], "R Arm$|R Arm1|R Arm2": [1, 2.1, 2.1], "R Hand": [1.15, 1.8, 1.8], "Arm|Hand": [1, 1.3, 1.3], "Leg|Foot": [1, 1.45, 1.45], "Head|Neck": [1.1, 1.25, 1.25] });
  const pose = { seq: 0, frame: 0, body: 0 };
  mdl = smak.paint(mdl, [paintHuge, bake(20, 0.5)], { pose }).mdl;
  mdl = fillUnworn(mdl, { pose }).mdl;
  return { mdl: withVariantSkins(mdl), src, blank: [] };
}
