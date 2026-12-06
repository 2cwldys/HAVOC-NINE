// The crawler drone: Classic's giant rat (models/monsters/giant_rat.mdl, body 0, the plain rat) re-skinned as a small
// scuttling maintenance drone of the Mars outpost: a flattened armoured shell in hazard yellow over a gunmetal chassis,
// a red optic across the head, thin steel legs, the tail an antenna. Bones, sequences and events are the rat's, so
// the script plays them as it did. The other bodies (wolves, bear, snake) are not used: their pictures are blanked.
import { readFileSync } from "node:fs";
import { smak, MSR_MODELS, ramp, GUN, DARK, STEEL, HAZ, DUST, RED, lum, times, hash, stripe, seam, scratch, bake, flatTexture, clamp, mix } from "./lib/base.mjs";
import { girth } from "./lib/shape.mjs";

export const BODY = 0;
const USED = ["ratnew.bmp"];

function paintCrawler(q) {
  const { u, v, p, n, bone, edge, blur } = q;
  const L = clamp(lum(blur(2)) * 1.6, 0, 1);
  const low = clamp(1 - p[2] / 8, 0, 1);
  let c;
  if (/Leg|Calf/.test(bone)) {
    c = ramp(GUN, 0.25 + 0.55 * L); // steel legs, dusted at the feet
    if (/Calf/.test(bone)) c = mix(c, ramp(DUST, 0.3 + 0.5 * L), clamp(low, 0, 0.8));
    if (/Leg$/.test(bone) && Math.floor(v / 9) % 5 === 0) c = ramp(HAZ, 0.45 + 0.3 * L);
  } else if (/Tail/.test(bone)) {
    c = ramp(GUN, 0.2 + 0.5 * L);
    if (/Tail4/.test(bone)) c = ramp(RED, 0.8); // the antenna's lit tip
    else if (/Tail[23]/.test(bone) && stripe(u, v, 5)) c = ramp(HAZ, 0.4 + 0.3 * L);
  } else if (/Head/.test(bone)) {
    c = ramp(GUN, 0.2 + 0.5 * L);
    if (p[0] > 28 && p[2] > 11 && p[2] < 14.5) c = ramp(RED, Math.abs(p[1]) < 4 ? 0.95 : 0.5); // the optic: a slit across the face
    if (edge < 1.3) c = ramp(STEEL, 0.25 + 0.3 * L);
  } else {
    // the shell: yellow on top with dark panel seams and a black chevron band, gunmetal underneath, dust low down
    const top = n[2] > 0.25;
    c = top ? ramp(HAZ, 0.25 + 0.6 * L) : ramp(GUN, 0.18 + 0.5 * L);
    if (seam(u, v, 38, 30, 6, 4)) c = times(c, 0.45);
    if (top && p[0] > -8 && p[0] < 0 && stripe(u, v, 7)) c = ramp(DARK, 0.4); // the black band
    if (hash(Math.floor(u / 5), Math.floor(v / 5), 21) > 0.96) c = ramp(STEEL, 0.4 + 0.2 * L); // chipped paint
    if (scratch(u, v, 17, 0.12)) c = ramp(STEEL, 0.5);
    c = mix(c, ramp(DUST, 0.3 + 0.5 * L), clamp(low * 0.7, 0, 0.6));
    if (edge < 1.3) c = ramp(STEEL, 0.2 + 0.3 * L);
  }
  return c;
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/giant_rat.mdl");
  // flatter and wider than the rat: the shell lower, the legs a little longer
  let mdl = girth(src, { "^(CenterSpine|Hip|Shoulder|Head)$": [1, 1.1, 0.8] });
  mdl = smak.paint(mdl, [paintCrawler, bake(18, 0.5)], { pose: { seq: 0, frame: 0, body: BODY }, only: USED }).mdl;
  const blank = [];
  for (const t of smak.readMdl(mdl).textures) {
    if (USED.includes(t.name)) continue;
    mdl = smak.replaceTexture(mdl, t.name, flatTexture(t.name), { quiet: true });
    blank.push(t.name);
  }
  return { mdl, src, blank };
}
