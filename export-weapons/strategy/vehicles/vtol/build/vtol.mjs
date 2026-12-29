// The VTOL gunship's .mdl files from what Blender made (../source/st_vtol.obj and rig.json, ../work/*.png), with SMAK:
//
//   node build/vtol.mjs          (build/run.mjs runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into ../../../ts/models/h9/strategy (the game's own folder is copied from it):
//   st_vtol.mdl        eight bones, two controllers, sequences 0 idle and 1 spin, 10 skin families: colour + 3 x damage, 9 burnt
//   st_vtol_wreck.mdl  the burnt wreck; skins 0 burnt, 1 to 3 old and rusted, one per colour
// Three textures: the hull's (a paint per skin), the gear's (one, one burnt), the glass's (additive; whole, cracked, shattered, none).
import { readFileSync, writeFileSync, existsSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
export const DIR = join(HERE, ".."), ROOT = join(DIR, "../../../..");
export const K = await import(pathToFileURL(join(process.env.SMAK_DIR ?? join(ROOT, "SMAK"), "src/index.mjs")).href);
const { readObj, buildMdl, indexed, masked, unpng, rgbOf, bmp, check, MOTION } = K;
const SRC = join(DIR, "source"), WORK = join(DIR, "work");
export const rig = JSON.parse(readFileSync(join(SRC, "rig.json"), "utf8"));
export const OUT = join(ROOT, "export-weapons/strategy/ts/models/h9/strategy");
mkdirSync(OUT, { recursive: true });
const NAME = rig.name, COLOURS = ["neutral", "msr", "ins"], BURNT = 9, RAD = Math.PI / 180;

const minus = (a, b) => a.map((v, k) => v - b[k]);
const worldOf = (n) => rig.bones.find((b) => b.name === n).at;
const BONES = rig.bones.map((b) => ({ name: b.name, parent: b.parent === null ? -1 : rig.bones.findIndex((q) => q.name === b.parent), pos: b.parent === null ? b.at : minus(b.at, worldOf(b.parent)), rot: [0, 0, 0] }));
/** A frame from the rest pose and changes { bone: [dx, dy, dz, rx, ry, rz] } (degrees). */
const frame = (changes = {}) => BONES.map((b) => { const c = changes[b.name] ?? [0, 0, 0, 0, 0, 0]; return [...b.pos.map((v, k) => v + c[k]), ...c.slice(3).map((d) => d * RAD)]; });

// ---- textures (a missing paint, after a quick "--shape" run, is the neutral whole one)
const tex = (png, name, spare) => {
  const img = unpng(readFileSync(join(WORK, existsSync(join(WORK, png)) ? png : spare)));
  let holes = false;
  for (let i = 3; i < img.rgba.length && !holes; i += 4) holes = img.rgba[i] < 128;
  return holes ? masked(img, name, [24, 21, 18]) : indexed(rgbOf(img), name);
};
const hull = Array.from({ length: 10 }, (_, p) => {
  const c = COLOURS[p % 3], d = Math.floor(p / 3);
  return p === BURNT ? tex("paint_burnt.png", `${NAME}_burnt.bmp`, "paint_neutral_0.png") : tex(`paint_${c}_${d}.png`, `${NAME}${p % 3 ? `_${c}` : ""}${d ? `_d${d}` : ""}.bmp`, "paint_neutral_0.png");
});
const gear = [tex("gear.png", `${NAME}_gear.bmp`), tex("gear_burnt.png", `${NAME}_gearb.bmp`)];
const glass = [0, 1, 2].map((k) => ({ ...tex(`glass_${k}.png`, `${NAME}_glass${k || ""}.bmp`), flags: 32 }));
glass.push({ ...indexed({ width: 64, height: 64, rgb: new Uint8Array(64 * 64 * 3) }, `${NAME}_glassx.bmp`), flags: 32 });
const aged = COLOURS.map((c) => tex(`paint_aged_${c}.png`, `${NAME}_wreck_${c}.bmp`, "paint_neutral_0.png"));
for (const t of [...hull, ...gear, ...glass, ...aged]) writeFileSync(join(SRC, t.name), bmp(t));

// ---- the shape, each part on its bone
const obj = readObj(readFileSync(join(SRC, `${NAME}.obj`), "utf8"), { mtl: readFileSync(join(SRC, `${NAME}.mtl`), "utf8") });
const partsOf = (keep) => obj.groups.filter((g) => keep(g.object)).map((g) => ({ ...rig.parts[g.object], name: g.object, tris: g.tris.map((t) => t.map((c) => ({ ...c, bone: rig.parts[g.object].bone }))) }));
const mesh = (parts, mat, texture) => ({ texture, tris: parts.filter((p) => p.mat === mat).flatMap((p) => p.tris) });
const boxes = (parts) => BONES.map((b) => {
  const pts = parts.filter((p) => p.bone === b.name).flatMap((p) => p.tris.flat().map((c) => minus(c.p, worldOf(b.name))));
  return pts.length ? { bone: b.name, group: 0, min: [0, 1, 2].map((k) => pts.reduce((m, q) => Math.min(m, q[k]), Infinity)), max: [0, 1, 2].map((k) => pts.reduce((m, q) => Math.max(m, q[k]), -Infinity)) } : null;
}).filter(Boolean);
const attach = (list) => list.map((a) => ({ name: a.name, bone: a.bone, pos: minus(a.at, worldOf(a.bone)) }));
const write = (file, mdl, parts) => {
  writeFileSync(join(OUT, file), mdl);
  console.log(`${file}: ${parts.reduce((s, p) => s + p.tris.length, 0)} triangles, ${mdl.length} bytes`);
  for (const e of ["goldsrc", "xash"]) {
    const r = check(mdl, e, { name: file, kind: "vehicles" });
    console.log(`  ${e}: ${r.errors.length} errors, ${r.warnings.length} warnings`);
    for (const l of [...r.errors, ...r.warnings]) console.log(`    ${l}`);
    if (r.errors.length) process.exitCode = 1;
  }
};

// five blades: every 72 degrees is the same picture; the two fans turn against each other
const SEQS = [
  { name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [frame(), frame()] },
  { name: "spin", fps: 60, loops: true, frames: [0, 1, 2, 3, 0].map((k) => frame({ fan_l: [0, 0, 0, 0, 0, 18 * k], fan_r: [0, 0, 0, 0, 0, -18 * k] })) },
];
// The nacelles' tilt, degrees: 0 the fans blow down, 90 straight back. SetController(0, left) and (1, right).
export const CONTROLLERS = [
  { bone: "nacelle_l", type: MOTION.YR, start: -20, end: 90, rest: 46, index: 0 },
  { bone: "nacelle_r", type: MOTION.YR, start: -20, end: 90, rest: 46, index: 1 },
];
/** The bones' matrices with the fans tilted so many degrees (for the pictures). */
export const tilted = (deg) => BONES.map((b) => {
  const w = worldOf(b.name), side = /_([lr])$/.exec(b.name)?.[1], c = Math.cos(deg * RAD), s = Math.sin(deg * RAD);
  if (!side) return [[1, 0, 0, w[0]], [0, 1, 0, w[1]], [0, 0, 1, w[2]]];
  const p = worldOf(`nacelle_${side}`), d = minus(w, p);
  return [[c, 0, s, p[0] + c * d[0] + s * d[2]], [0, 1, 0, w[1]], [-s, 0, c, p[2] - s * d[0] + c * d[2]]];
});
const whole = partsOf((n) => !rig.wreck_only.includes(n));
write(`${NAME}.mdl`, buildMdl({
  name: `${NAME}.mdl`, bones: BONES, ownNormals: true, sequences: SEQS, controllers: CONTROLLERS, attachments: attach(rig.attachments), hitboxes: boxes(whole), quiet: true,
  bodyparts: [{ name: "body", models: [{ name: NAME, meshes: [mesh(whole, "hull", hull[0]), mesh(whole, "gear", gear[0])] }] }, { name: "glass", models: [{ name: `${NAME}_glass`, meshes: [mesh(whole, "glass", glass[0])] }] }],
  skins: Array.from({ length: 9 }, (_, i) => i + 1).map((p) => ({ [hull[0].name]: hull[p], ...(p === BURNT ? { [gear[0].name]: gear[1], [glass[0].name]: glass[3] } : p >= 3 ? { [glass[0].name]: glass[Math.floor(p / 3)] } : {}) })),
}), whole);

// the wreck: down on its belly and its left side, the nose dug in, one fan broken forward, the other hanging
const left = partsOf((n) => !rig.wreck_drops.includes(n));
const pose = frame({ hull: [0, 0, -15, 7, 4, 0], nacelle_l: [0, 0, -4, -8, 52, 0], nacelle_r: [0, 0, 0, 14, -18, 0], fan_l: [0, 0, 0, 0, 0, 25], chin_pitch: [0, 0, 6, 0, -12, 0], chin_yaw: [0, 0, 4, 0, 0, 24] });
write(`${NAME}_wreck.mdl`, buildMdl({
  name: `${NAME}_wreck.mdl`, bones: BONES, ownNormals: true, sequences: [{ name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [pose, pose] }], hitboxes: boxes(left), quiet: true,
  attachments: attach([{ name: "smoke_engine", bone: "hull", at: [-40, 17, 108] }, { name: "smoke_boom", bone: "hull", at: [-130, 0, 88] }, { name: "fire_cabin", bone: "hull", at: [40, 0, 92] }]),
  bodyparts: [{ name: "wreck", models: [{ name: `${NAME}_wreck`, meshes: [mesh(left, "hull", hull[BURNT]), mesh(left, "gear", gear[1])] }] }],
  skins: aged.map((t) => ({ [hull[BURNT].name]: t })),
}), left);
