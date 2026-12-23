// The gunship's .mdl files from what Blender made (../source/st_gunship.obj and rig.json, ../work/*.png), with SMAK:
//
//   node build/gunship.mjs          (from the gunship folder; build/run.mjs runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into the gunship's folder (never into the game):
//   st_gunship.mdl        ten bones, four controllers, sequences 0 idle and 1 spin, 10 skin families: colour + 3 x damage, 9 burnt
//   st_gunship_wreck.mdl  the burnt wreck; skins 0 burnt, 1 to 3 old and rusted, one per colour
// Three textures: the hull's (a paint per skin), the gear's (one, one burnt), the glass's (additive; whole, cracked, shattered, none).
import { readFileSync, writeFileSync, existsSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
export const DIR = join(HERE, ".."), ROOT = join(DIR, "../../../..");
export const K = await import(pathToFileURL(join(process.env.SMAK_DIR ?? join(ROOT, "SMAK"), "src/index.mjs")).href);
const { readObj, buildMdl, indexed, masked, unpng, rgbOf, bmp, check, MOTION } = K;
const SRC = join(DIR, "source"), WORK = join(DIR, "work");
export const rig = JSON.parse(readFileSync(join(SRC, "rig.json"), "utf8"));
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
  writeFileSync(join(DIR, file), mdl);
  console.log(`${file}: ${parts.reduce((s, p) => s + p.tris.length, 0)} triangles, ${mdl.length} bytes`);
  for (const e of ["goldsrc", "xash"]) {
    const r = check(mdl, e, { name: file, kind: "vehicles" });
    console.log(`  ${e}: ${r.errors.length} errors, ${r.warnings.length} warnings`);
    for (const l of [...r.errors, ...r.warnings]) console.log(`    ${l}`);
    if (r.errors.length) process.exitCode = 1;
  }
};

// five blades: every 72 degrees is the same picture; the tail rotor's four turn a quarter in the same time
const SEQS = [
  { name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [frame(), frame()] },
  { name: "spin", fps: 60, loops: true, frames: [0, 1, 2, 3, 0].map((k) => frame({ rotor: [0, 0, 0, 0, 0, 18 * k], tailrotor: [0, 0, 0, 0, 22.5 * k, 0] })) },
];
// The door guns: SetController(0, yaw) and (1, elevation) the left, (2, yaw) and (3, elevation) the right; degrees, 0 straight out of
// the door, yaw + to the left (counterclockwise from above) and elevation + up on both. The right gun's elevation is given from +50 to
// -30 about x (end < start), so that the engine's SetController turns the sign.
export const CONTROLLERS = [
  { bone: "door_l_yaw", type: MOTION.ZR, start: -65, end: 65, rest: 128, index: 0 },
  { bone: "door_l_pitch", type: MOTION.XR, start: -50, end: 30, rest: 159, index: 1 },
  { bone: "door_r_yaw", type: MOTION.ZR, start: -65, end: 65, rest: 128, index: 2 },
  { bone: "door_r_pitch", type: MOTION.XR, start: 50, end: -30, rest: 159, index: 3 },
];
const whole = partsOf((n) => !rig.wreck_only.includes(n));
write(`${NAME}.mdl`, buildMdl({
  name: `${NAME}.mdl`, bones: BONES, ownNormals: true, sequences: SEQS, controllers: CONTROLLERS, attachments: attach(rig.attachments), hitboxes: boxes(whole), quiet: true,
  bodyparts: [{ name: "body", models: [{ name: NAME, meshes: [mesh(whole, "hull", hull[0]), mesh(whole, "gear", gear[0])] }] }, { name: "glass", models: [{ name: `${NAME}_glass`, meshes: [mesh(whole, "glass", glass[0])] }] }],
  skins: Array.from({ length: 9 }, (_, i) => i + 1).map((p) => ({ [hull[0].name]: hull[p], ...(p === BURNT ? { [gear[0].name]: gear[1], [glass[0].name]: glass[3] } : p >= 3 ? { [glass[0].name]: glass[Math.floor(p / 3)] } : {}) })),
}), whole);

// the wreck: down on its belly and its right side, the nose dug in, the door guns hanging
const left = partsOf((n) => !rig.wreck_drops.includes(n));
const pose = frame({ hull: [0, 0, -9.5, 9, 3.5, 0], door_l_pitch: [0, 0, 0, -24, 0, 0], door_r_yaw: [0, 0, 0, 0, 0, 38], door_r_pitch: [0, 0, 0, 20, 0, 0], chin_pitch: [0, 0, 6, 0, -12, 0], chin_yaw: [0, 0, 3, 0, 0, 24], rotor: [0, 0, -2, 5, 4, 20] });
write(`${NAME}_wreck.mdl`, buildMdl({
  name: `${NAME}_wreck.mdl`, bones: BONES, ownNormals: true, sequences: [{ name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [pose, pose] }], hitboxes: boxes(left), quiet: true,
  attachments: attach([{ name: "smoke_engine", bone: "hull", at: [-20, 15, 119] }, { name: "smoke_boom", bone: "hull", at: [-120, 0, 98] }, { name: "fire_cabin", bone: "hull", at: [8, 36, 60] }]),
  bodyparts: [{ name: "wreck", models: [{ name: `${NAME}_wreck`, meshes: [mesh(left, "hull", hull[BURNT]), mesh(left, "gear", gear[1])] }] }],
  skins: aged.map((t) => ({ [hull[BURNT].name]: t })),
}), left);
