// The Ravenous Mutants: Classic's ravenous skeletons (models/monsters/skeleton_ravenous.mdl, skeleton_ravenous_ele.mdl and
// skeleton_ravenous_eth.mdl, MSRevive/assets, GPLv3) as the hive's bone-thin things. Same bones, sequences and events; painted
// again in the body its script shows: bone stained by the red dust with raw sinew in its hollows (the Ravenous Mutant), charred bone with
// glowing cracks (the Ember one) or bleached bone with green light in it (the Pale one). Skins 1 to 3: the toxic, acid and
// alpha kinds. This file builds the Ravenous Mutant; ember_ and pale_ravenous_mutant.mjs the others with buildRavenous.
import { readFileSync } from "node:fs";
import { MSR_MODELS, hex, smak, lum } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";

export const CHARRED = [[0, hex(0x050303)], [0.45, hex(0x1e1210)], [0.8, hex(0x4a2a1c)], [1, hex(0xff6a1a)]];
export const EMBER = [[0, hex(0x3a0802)], [0.5, hex(0xc83a08)], [1, hex(0xffc040)]];
export const PALE = [[0, hex(0x2a2a24)], [0.4, hex(0x7a786a)], [0.75, hex(0xc4c2b0)], [1, hex(0xf0eee0)]];

function zone(q, L) {
  const t = q.tex;
  if (/zombie_soldier/i.test(t)) return "flesh"; // the sinew left on it
  if (/Face/i.test(t) && lum(q.orig()) < 0.05) return "eye"; // the sockets
  if (/Mouth/i.test(t)) return "gut";
  if (L < 0.15) return "gut"; // the hollows
  return "bone";
}

// `body`: the one body the scripts show; the pictures only the others wear are cleared
export function buildRavenous(file, seed, ramps, body = 0) {
  const src = readFileSync(MSR_MODELS + "/monsters/" + file);
  const info = smak.readMdl(src);
  const mine = new Set(info.bodyparts[0].models[body].meshes.map((m) => m.texture.name));
  const drop = info.textures.map((t) => t.name).filter((n) => !mine.has(n));
  const mdl = repaint(src, hivePainter(zone, { cell: 10, chance: 0.12, r0: 1.0, r1: 2.0, seed, ramps }), { poses: [{ seq: 0, frame: 0, body }], seed, drop });
  return { mdl, src, blank: [] };
}

export const build = () => buildRavenous("skeleton_ravenous.mdl", 81, {});
