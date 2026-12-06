// The spider mech: Classic's spider (models/monsters/spider.mdl) re-skinned as an armoured mining spider of the
// Mars outpost: a hazard-yellow shell over the abdomen, a gunmetal head with a cluster of red optics, steel piston
// legs with yellow upper joints. Bones, sequences and events are the spider's; the script scales it up.
import { readFileSync } from "node:fs";
import { smak, MSR_MODELS, ramp, GUN, DARK, STEEL, HAZ, DUST, RED, lum, times, hash, stripe, seam, scratch, bake, clamp, mix } from "./lib/base.mjs";
import { girth } from "./lib/shape.mjs";

function paintSpider(q) {
  const { tex, u, v, p, n, bone, edge, blur } = q;
  const L = clamp(lum(blur(2)) * 1.5, 0, 1);
  const low = clamp(1 - p[2] / 8, 0, 1);
  let c;
  if (tex === "eyes.bmp") return ramp(RED, 0.55 + 0.45 * (hash(Math.floor(u / 10), Math.floor(v / 10), 4) > 0.4 ? 1 : 0.5));
  if (tex === "jaws.bmp") return ramp(STEEL, 0.15 + 0.5 * L);
  if (bone === "abdomen") {
    c = ramp(HAZ, 0.2 + 0.65 * L); // the shell: yellow plates, black chevrons along the back, dark seams
    if (seam(u, v, 50, 32, 8, 6)) c = times(c, 0.4);
    if (n[2] > 0.5 && stripe(u, v, 9)) c = ramp(DARK, 0.4);
    if (hash(Math.floor(u / 5), Math.floor(v / 5), 31) > 0.95) c = ramp(DUST, 0.5);
    if (scratch(u, v, 9, 0.14)) c = ramp(STEEL, 0.5);
    if (edge < 1.4) c = ramp(STEEL, 0.25 + 0.3 * L);
  } else if (/pincer/.test(bone)) c = ramp(STEEL, 0.1 + 0.5 * L);
  else if (bone === "cephalothorax") {
    c = ramp(GUN, 0.2 + 0.55 * L);
    if (seam(u, v, 44, 36, 5, 5)) c = times(c, 0.5);
    if (edge < 1.4) c = ramp(STEEL, 0.25 + 0.3 * L);
  } else {
    // legs: the first segment hazard-banded, the rest steel pistons, dust on the feet
    c = ramp(GUN, 0.2 + 0.55 * L);
    if (/_1$/.test(bone) && Math.floor(v / 4) % 2 === 0) c = ramp(HAZ, 0.4 + 0.4 * L);
    if (/_[34]$/.test(bone)) c = mix(c, ramp(DUST, 0.3 + 0.5 * L), clamp(low, 0, 0.75));
    if (/_[34]$/.test(bone) && Math.floor(v / 6) % 3 === 0) c = ramp(STEEL, 0.3 + 0.3 * L);
  }
  return c;
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/spider.mdl");
  let mdl = girth(src, { "leg": [1, 1.5, 1.5], "^cephalothorax$": [1, 1.15, 1.15] }); // heavier legs and head
  mdl = smak.paint(mdl, [paintSpider, bake(18, 0.5)], { pose: { seq: 0, frame: 0, body: 0 } }).mdl;
  return { mdl, src, blank: [] };
}
