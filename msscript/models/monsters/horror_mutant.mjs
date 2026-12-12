// The Horror Mutant: Classic's horror of the caves (models/monsters/horror1_ecave.mdl, MSRevive/assets, GPLv3) as a flier of the
// Mars hive. Same bones, sequences and events; its first body painted again (the other two are cleared): red flesh, wings of dark red skin,
// a raw mouth, bone teeth and a green eye, the hive's growths. Skins 1 to 3: the toxic, acid and alpha kinds.
import { readFileSync } from "node:fs";
import { MSR_MODELS, smak } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

function zone(q, L) {
  const t = q.tex;
  if (/teeth/i.test(t)) return "bone";
  if (/eye/i.test(t)) return L > 0.3 ? "eye" : "dark";
  if (/mouth/i.test(t)) return "gut";
  if (/wing/.test(q.bone)) return "membrane";
  return q.n[2] > 0.3 ? "chitin" : "flesh";
}

export function build() {
  const src = readFileSync(MSR_MODELS + "/monsters/horror1_ecave.mdl");
  // its script shows the first body: the pictures only the other two wear are cleared
  const info = smak.readMdl(src);
  const mine = new Set(info.bodyparts[0].models[0].meshes.map((m) => m.texture.name));
  const drop = info.textures.map((t) => t.name).filter((n) => !mine.has(n));
  const mdl = repaint(src, hivePainter(zone, { cell: 8, chance: 0.3, r0: 1.4, r1: 2.8, seed: 71 }), { seed: 71, drop });
  return { mdl, src, blank: [] };
}
