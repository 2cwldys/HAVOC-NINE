// The mutant: Classic's medium zombie (models/monsters/zombie_medium.mdl, MSRevive/assets, GPLv3) as a miner of the
// Mars outpost that the deep shafts changed. Same bones, sequences and events (the script plays them as it did);
// the body is made heavier in place (chest, pelvis and legs thick, the right arm swollen to twice the left's
// girth) and the picture painted again: red dust flesh, the scraps of a hazard-yellow work suit, green growths.
import { readFileSync } from "node:fs";
import { smak, MSR_MODELS, ramp, GUN, DARK, STEEL, HAZ, DUST, RED, GLOW, lum, times, hash, stripe, scratch, bake, clamp, mix } from "./lib/base.mjs";
import { girth } from "./lib/shape.mjs";

export const FLESH = [[0, [0.12, 0.04, 0.03]], [0.45, [0.46, 0.17, 0.11]], [0.8, [0.72, 0.34, 0.22]], [1, [0.86, 0.5, 0.36]]];
// growths: [x, y, z, radius] on the body as it stands (model units), hand-placed on the back, shoulders and the swollen arm
const GROWTHS = [[-3, 6, 62, 2.4], [-4, -5, 58, 2.0], [-3, 1, 55, 2.6], [-2, 7, 50, 1.8], [2, 13, 55, 2.2], [3, 20, 50, 1.8], [0, -10, 62, 1.6], [4, -2, 70, 1.5], [2, 16, 41, 1.6]];


// The torn work suit, as a few large panels placed by hand on the body (x forward, y across, z up): a vest, a dark collar,
// a strap with a buckle, a ragged hem with flesh below it, three tears, folds that run across it and dust where it lies.
const tri = (t) => Math.abs(((t % 2) + 2) % 2 - 1);
const TEARS = [[3.2, 6.0, 2.2, 3.0, 1], [-4.5, 5.0, 2.0, 2.4, 1], [2.0, 0.5, 2.6, 2.6, -1]]; // [y, z above 50, ry, rz, side (1 front, -1 back)]
function paintSuit(q, L) {
  const { p, n, u, v } = q;
  const y = p[1], z = p[2], front = n[0] > 0 ? 1 : -1;
  const hem = 52 + 2.4 * tri(y / 2.1 + 0.3) + (front > 0 ? 0 : 1.2);
  const vest = ramp(HAZ, 0.28 + 0.6 * L);
  let c = vest;
  // folds: soft dark and light lines across the cloth
  for (const k of [0, 2, 4]) { const d = z - (58 + 3.2 * Math.sin(y * 0.55 + k)); if (Math.abs(d) < 0.35) c = ramp(HAZ, 0.12 + 0.35 * L); else if (d > 0.35 && d < 0.8) c = ramp(HAZ, 0.45 + 0.5 * L); }
  if (Math.abs(y) < 0.3 && front > 0) c = ramp(DARK, 0.4); // the zip
  // the strap across the chest, a steel buckle on it
  const sd = (z - 60) - 0.85 * y;
  if (front > 0 && Math.abs(sd) < 1.5) { c = ramp(DARK, 0.25 + 0.35 * L); if (Math.abs(sd) < 0.35) c = ramp(DARK, 0.6); if (Math.hypot(y + 2, z - 61.7) < 1.1) c = ramp(STEEL, 0.5 + 0.3 * L); }
  // the collar
  if (z > 66) c = Math.abs(z - 66) < 0.5 ? ramp(HAZ, 0.5) : ramp(DARK, 0.18 + 0.4 * L);
  // dust on the shoulders and low down
  if (n[2] > 0.5 || z < 56) c = mix(c, ramp(DUST, 0.3 + 0.5 * L), n[2] > 0.5 ? 0.5 : clamp((56 - z) / 8, 0, 0.45));
  // tears: flesh shows, dark red at the rim
  for (const [ty, tz, ry, rz, side] of TEARS) if (side === front) {
    const d = Math.hypot((y - ty) / ry, (z - (50 + tz)) / rz);
    if (d < 0.8) c = ramp(FLESH, 0.12 + 0.5 * L); else if (d < 1.0) c = ramp(RED, 0.2 + 0.25 * L);
  }
  // the ragged hem: flesh below, a dark thread line along the cut
  if (z < hem) c = ramp(FLESH, 0.1 + 0.5 * L); else if (z < hem + 0.5) c = ramp(DARK, 0.3);
  return c;
}

export function paintMutant(q) {
  const { u, v, p, n, bone, edge, blur } = q;
  const L = clamp(lum(blur(2)) * 1.5, 0, 1);
  const torso = /Spine|Pelvis/.test(bone) || (/Neck/.test(bone) && p[2] < 72), head = /Head|Neck/.test(bone), arm = /Arm|Hand/.test(bone), leg = /Leg|Foot/.test(bone);
  let c;
  if (head) {
    c = ramp(FLESH, 0.1 + 0.55 * L); // swollen red-grey skin, eyes picked out green
    if (q.orig()[0] > 0.45 && lum(q.orig()) < 0.5 && q.orig()[1] < 0.3) c = ramp(RED, 0.5 + 0.3 * L); // the mouth
  } else if (torso) {
    c = paintSuit(q, L);
  } else if (arm) {
    c = ramp(FLESH, 0.12 + 0.6 * L);
    if (/Hand/.test(bone)) c = ramp(DARK, 0.2 + 0.5 * L);
    if (/R /.test(bone) && !/Hand/.test(bone)) { // the swollen arm: darker, with dark veins running down it
      c = ramp(FLESH, 0.05 + 0.5 * L);
      if ((u + Math.floor(hash(Math.floor(v / 8), 0, 1) * 6)) % 11 < 1) c = ramp(DARK, 0.5);
    }
  } else if (leg) {
    c = /Foot/.test(bone) ? ramp(DARK, 0.2 + 0.6 * L) : mix(ramp(HAZ, 0.02 + 0.32 * L), ramp(DUST, 0.2 + 0.5 * L), 0.45);
    if (/Leg1|Foot/.test(bone)) c = mix(c, ramp(DUST, 0.3 + 0.5 * L), clamp(1 - p[2] / 22, 0.2, 0.8));
    if (/Leg$/.test(bone) && hash(Math.floor(u / 7), Math.floor(v / 7), 4) > 0.55) c = ramp(FLESH, 0.15 + 0.55 * L); // torn thigh
  } else c = ramp(FLESH, 0.2 + 0.5 * L);
  for (const [gx, gy, gz, r] of GROWTHS) {
    const d = Math.hypot(p[0] - gx, p[1] - gy, p[2] - gz);
    if (d < r) c = ramp(GLOW, 0.55 + 0.45 * (1 - d / r));
    else if (d < r * 1.5) c = mix(c, ramp(GLOW, 0.2), 0.5);
  }
  return c;
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/zombie_medium.mdl");
  let mdl = girth(src, { "Spine|Pelvis": [1, 1.55, 1.7], "R Arm$|R Arm1|R Arm2": [1, 2.1, 2.1], "R Hand": [1.15, 1.8, 1.8], "Arm|Hand": [1, 1.3, 1.3], "Leg|Foot": [1, 1.45, 1.45], "Head|Neck": [1.1, 1.25, 1.25] });
  mdl = smak.paint(mdl, [paintMutant, bake(20, 0.5)], { pose: { seq: 0, frame: 0, body: 0 } }).mdl;
  return { mdl, src, blank: [] };
}
