// The heavy mutants (2026-12-31): our own models from nothing but our own code. Sculpted and painted in Blender by
// export-weapons/strategy/mutants/blender (gunner.py the shapes, gunbake.py the low pieces and their pictures, gunmoves.py the
// movements), brought here by gunmdl.py as <name>.json and <picture>.rgb, and written as the game's files by this one.
//   heavy_mutant          the armoured ones: head, arms, trunk, shoulder plates and weapon (minigun, launcher) as body groups
//   heavy_mutant_warlord  the tallest, launcher first
//   heavy_mutant_crusher  the sledgehammer
//   heavy_mutant_ripper   two machetes, or fists
//   heavy_mutant_hive     the common one of Hive City, as tall as a player
// Skins 0 to 3: plain, toxic, acid, alpha; a strain colours the veins, the wounds and the implants' lamps only.
// The jaw is mouth controller 4: the engine opens it as loud as the voice channel is.
//   node heavy_mutant.mjs <folder of gunmdl.py> [out folder]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { smak } from "./lib/base.mjs";

export const NAMES = ["heavy_mutant", "heavy_mutant_warlord", "heavy_mutant_crusher", "heavy_mutant_ripper", "heavy_mutant_hive"];
const GROUP = { pelvis: 3, spine1: 3, spine2: 2, spine3: 2, neck: 1, head: 1, jaw: 1, clavL: 4, uarmL: 4, foreL: 4, handL: 4, clavR: 5, uarmR: 5, foreR: 5, handR: 5, thighL: 6, shinL: 6, footL: 6, thighR: 7, shinR: 7, footR: 7 };
const ACT = { idle: 1, h_idle: 1, m_idle: 1, walk: 3, h_walk: 3, wander: 0, h_run: 4, m_run: 4 };
const STRAINS = ["toxic", "acid", "alpha"];
const FLAT = 1; // STUDIO_NF_FLATSHADE: the light is painted in, so the engine lights a piece evenly

/** The engine draws a triangle in runs of points that share a normal and a place in the picture: one vertex a bone, as given. */
export function build(folder, name) {
  const d = JSON.parse(readFileSync(join(folder, name + ".json"), "utf8"));
  const textures = [], number = new Map();
  const picture = (n, size) => {
    if (!number.has(n)) {
      const t = smak.indexed({ width: size, height: size, rgb: new Uint8Array(readFileSync(join(folder, n + ".rgb"))) }, `${n}.bmp`);
      number.set(n, textures.push({ ...t, flags: FLAT }) - 1);
    }
    return number.get(n);
  };
  for (const p of d.pics) picture(p.name, p.size);
  const plain = d.pics.map((_, i) => i);
  const skins = [plain];
  if (d.pics.some((p) => p.strains.length)) for (const s of STRAINS) skins.push(d.pics.map((p, i) => (p.strains.includes(s) ? picture(`${p.name}_${s}`, p.size) : i)));
  const bodyparts = d.parts.map((g) => ({
    name: g.name,
    models: g.models.map((m) => (m.v ? {
      name: m.name, verts: m.v, vertBones: m.b,
      meshes: [{ skin: number.get(m.pic), norms: m.n, normBones: m.b, tris: m.t.map(([a, b, c]) => [a, c, b].map(([v, s, t]) => [v, v, s, t])) }],
    } : { name: m.name, verts: [], vertBones: [], meshes: [] })),
  }));
  // the rest pose is the first movement's first frame: no bone's channel swings further than it must, and the limbs are found on it
  const first = d.sequences.find((s) => /(^|_)idle$/.test(s.name)).frames[0];
  const bones = d.bones.map((b, i) => ({ name: b.name, parent: b.parent, pos: first[i].slice(0, 3), rot: first[i].slice(3) }));
  const boxes = smak.autoHitboxes({ bones, bodyparts }, { groups: GROUP, least: 4 }).filter((b) => GROUP[typeof b.bone === "number" ? bones[b.bone].name : b.bone]);
  const wide = 22 * d.scale;
  const mdl = smak.writeMdl({
    name: `msscript/monsters/${name}.mdl`, bones, textures, skins, bodyparts, hitboxes: boxes,
    sequences: d.sequences.map((s) => ({ ...s, activity: ACT[s.name] ?? 0, actweight: ACT[s.name] ? 1 : 0, motiontype: s.movement[0] ? 64 : 0 })),
    attachments: d.attachments.map(([bone, pos], i) => ({ name: String(i), bone, pos })),
    controllers: [{ bone: d.bones.findIndex((b) => b.name === "jaw"), type: smak.MOTION.YR, start: 0, end: 24, rest: 0, index: 4 }],
    eyes: [8 * d.scale, 0, d.tall * 0.9], min: [-wide, -wide, 0], max: [wide, wide, d.tall],
  });
  return { mdl, d, textures: textures.length };
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [folder, out = join(dirname(fileURLToPath(import.meta.url)), "built/msscript/monsters")] = process.argv.slice(2);
  mkdirSync(out, { recursive: true });
  for (const name of NAMES) {
    const { mdl, d, textures } = build(folder, name);
    writeFileSync(join(out, name + ".mdl"), mdl);
    const r = smak.check(mdl, "goldsrc", { name });
    const bad = (r.problems ?? r.findings ?? r.list ?? []).filter((p) => /error|fail/i.test(p.level ?? p.severity ?? "error"));
    console.log(`${name}: ${(mdl.length / 1e6).toFixed(1)} MB, ${d.bones.length} bones, ${d.sequences.length} movements, ${textures} pictures, check ${r.ok ?? "?"} ${bad.map((p) => p.message ?? p.text ?? JSON.stringify(p)).slice(0, 6).join(" | ")}`);
  }
}
