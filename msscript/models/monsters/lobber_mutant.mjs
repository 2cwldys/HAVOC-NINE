// The Lobber Mutant: Classic's troll (models/monsters/troll.mdl, MSRevive/assets, GPLv3; the Troll Lobber's body) as a hive thing of
// the Mars outpost that throws rock. Same bones, sequences and events (rock_pickup, rock_throw, attack_1, attack_2); painted again: red
// flesh, a rust shell over its back, head and shoulders, dark claws and a raw mouth, the hive's growths; the rock in its hand
// (body 1) dark stone. The troll's second skin (its stone look) is cleared. Skins 1 to 3: the toxic, acid and alpha kinds.
// The Crystal Lobber's model (lobber_mutant_crystal.mjs) is this paint, in the alpha's tint, with a crystal in its hand.
import { readFileSync } from "node:fs";
import { MSR_MODELS } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

export function zone(q) {
  const { bone, n } = q;
  if (/rock/i.test(q.tex)) return "dark";
  if (/Fing|Thum|Toes/.test(bone)) return "dark";
  if (/Jaw/.test(bone)) return "gut";
  if (/Brow/.test(bone)) return "chitin";
  if (/Head|BodyUpper|BodyLower/.test(bone) && n[1] > 0.3) return "chitin"; // its back: the troll faces -y
  if (/^[LR]Arm$/.test(bone) && n[2] > 0.45) return "chitin"; // the tops of its shoulders
  return "flesh";
}

export const SOURCE = MSR_MODELS + "/monsters/troll.mdl";
export const PAINT = { cell: 12, chance: 0.25, r0: 1.8, r1: 3.6, seed: 71 };
export const REPAINT = {
  poses: [{ seq: 0, frame: 0, body: 0 }, { seq: 8, frame: 20, body: 1 }], // the rock shows only in its hand (body 1)
  seed: 71,
  drop: ["trollskin_stone.bmp"],
};

export function build() {
  const src = readFileSync(SOURCE);
  const mdl = repaint(src, hivePainter(zone, PAINT), REPAINT);
  return { mdl, src, blank: [] };
}
