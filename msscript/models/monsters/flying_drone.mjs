// The flying drone: Classic's bat (models/monsters/bat.mdl) re-skinned as a hovering patrol drone of the Mars outpost:
// a gunmetal pod body, the wings as dark vane panels edged in hazard yellow, a red optic at the front. Bones,
// sequences and events are the bat's (idle, fly, bite, die), so the script plays them as it did.
import { readFileSync } from "node:fs";
import { smak, MSR_MODELS, ramp, GUN, DARK, STEEL, HAZ, DUST, RED, lum, times, hash, stripe, seam, scratch, bake, clamp, mix } from "./lib/base.mjs";
import { girth } from "./lib/shape.mjs";

function paintDrone(q) {
  const { u, v, p, n, bone, edge, blur } = q;
  const L = clamp(lum(blur(3)) * 1.5, 0, 1);
  let c;
  if (/wing/i.test(bone)) {
    // vane panels: dark with a yellow leading edge and panel seams
    c = ramp(GUN, 0.12 + 0.5 * L);
    if (seam(u, v, 48, 40, 10, 8)) c = times(c, 0.45);
    if (edge < 3.2) c = stripe(u, v, 8) ? ramp(HAZ, 0.4 + 0.45 * L) : ramp(DARK, 0.4);
    if (scratch(u, v, 5, 0.1)) c = ramp(STEEL, 0.45);
  } else if (/head/i.test(bone)) {
    c = ramp(GUN, 0.2 + 0.5 * L);
    if (p[2] < -11) c = ramp(RED, 0.6 + 0.4 * (hash(Math.floor(u / 4), 0, 3) > 0.5 ? 1 : 0.7)); // the optic
    if (edge < 2) c = ramp(STEEL, 0.25 + 0.3 * L);
  } else {
    c = ramp(GUN, 0.18 + 0.55 * L);
    if (seam(u, v, 40, 34, 4, 6)) c = times(c, 0.5);
    if (Math.floor(v / 9) % 6 === 1) c = ramp(HAZ, 0.35 + 0.35 * L); // a yellow band round the pod
    if (edge < 2) c = ramp(STEEL, 0.2 + 0.3 * L);
  }
  return c;
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/bat.mdl");
  let mdl = girth(src, { "Bat_body": [1.25, 1.25, 1.25] }); // a fuller pod than the bat's body
  mdl = smak.paint(mdl, [paintDrone, bake(18, 0.5)], { pose: { seq: 1, frame: 0, body: 0 } }).mdl;
  return { mdl, src, blank: [] };
}
