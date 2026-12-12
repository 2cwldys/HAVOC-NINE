// The Tube Queen Mutant, a boss of the adventure maps: Classic's oodle-beak hivemother (models/monsters/tubequeen.mdl,
// MSRevive/assets, GPLv3) as the mother of the Mars hive's tubes. Same bones, sequences and events; painted again: red flesh,
// tubes of dust-stained bone raw inside, a rust shell on her legs and arms, and the egg sack glowing green, more at each of
// her three skins (her script shows skin 1 and 2 as she is hurt). Body 1 shows the tube she holds. No variants. Her neck
// stands higher and her head is bigger (raiseNeck); her bones' names, her sequences and events are kept.
import { readFileSync } from "node:fs";
import { smak, MSR_MODELS, hash } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";
import { girth } from "./lib/shape.mjs";

// Her neck raised and lengthened and her head made bigger, so the head stands clear, up and forward of the sac, where
// Classic's hung at the sac's level in front of it. Done in the bones' rest values, which every frame of every sequence is
// added to (so each sequence moves the neck as before, from the new rest), and the head's points scaled in its own space:
// the neck's first two bones bend up (their turn about z less by NECK_UP radians), the bones from Neck1 to the head are
// NECK_LONG times as long, and the head and its two small bones (Bone38, Bone36) HEAD_BIG times as big.
const NECK_UP = [0.5, 0.35];
const NECK_LONG = 1.3;
const HEAD_BIG = 1.4;
function raiseNeck(src) {
  const bones = smak.bones(src);
  const at = (name) => bones.findIndex((b) => b.name === name);
  const list = bones.map(() => null);
  ["Bip01 Neck", "Bip01 Neck1"].forEach((name, k) => {
    const b = bones[at(name)];
    list[at(name)] = { rot: [b.rot[0], b.rot[1], b.rot[2] - NECK_UP[k]] };
  });
  for (const name of ["Bip01 Neck1", "Bip01 Neck2", "Bip01 Neck3", "Bip01 Neck4", "Bip01 Head"]) {
    const b = bones[at(name)];
    list[at(name)] = { ...list[at(name)], pos: [b.pos[0] * NECK_LONG, b.pos[1], b.pos[2]] };
  }
  for (const name of ["Bone38", "Bone36"]) list[at(name)] = { pos: bones[at(name)].pos.map((v) => v * HEAD_BIG) };
  return girth(smak.setBoneValues(src, list), { "^Bip01 Head$|^Bone38$|^Bone36$": HEAD_BIG });
}

// the eggs in the sack: round spots, placed by cells of 16 units, more of them lit at each skin
const SACK_GLOW = { "sack.bmp": 0.15, "sack1.bmp": 0.35, "sack2.bmp": 0.6 };
function egg(p, share) {
  const c = p.map((x) => Math.floor(x / 16));
  for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) for (let dz = -1; dz <= 1; dz++) {
    const x = c[0] + dx, y = c[1] + dy, s = 121 + (c[2] + dz) * 31;
    if (hash(x, y, s) > share) continue;
    const m = [(x + 0.2 + 0.6 * hash(x, y, s + 1)) * 16, (y + 0.2 + 0.6 * hash(x, y, s + 2)) * 16, (c[2] + dz + 0.2 + 0.6 * hash(x, y, s + 3)) * 16];
    if (Math.hypot(p[0] - m[0], p[1] - m[1], p[2] - m[2]) < 5.5) return true;
  }
  return false;
}
function zone(q, L) {
  const t = q.tex, o = q.orig();
  if (t in SACK_GLOW) return egg(q.p, SACK_GLOW[t]) ? "eye" : "flesh";
  if (/necktubes|Tube/i.test(t)) return o[0] > 0.4 && o[0] > o[1] * 1.6 ? "gut" : L < 0.2 ? "gut" : "bone";
  if (/legs|arm/i.test(t)) return "chitin";
  return "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/tubequeen.mdl");
  const poses = [{ seq: 0, frame: 0, body: 0, skin: 0 }, { seq: 0, frame: 0, body: 0, skin: 1 }, { seq: 0, frame: 0, body: 0, skin: 2 }, { seq: 0, frame: 0, body: 1, skin: 0 }];
  const mdl = repaint(raiseNeck(src), hivePainter(zone, { cell: 40, chance: 0.3, r0: 6, r1: 12, seed: 131 }), { poses, keep: 3, tints: false, seed: 131 });
  return { mdl, src, blank: [] };
}
