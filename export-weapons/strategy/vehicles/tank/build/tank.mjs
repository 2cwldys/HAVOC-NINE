// The tank's .mdl files from what Blender made (../source/st_tank.obj and rig.json, ../work/*.png), with SMAK:
//
//   node tank.mjs            (run.mjs runs it as the "mdl" step, after Blender)
//
// Writes:
//   ../source/st_tank*.bmp                          the textures, 8-bit indexed (SMAK's palette): the body 512x512 in four paints,
//                                                   the track band 512x64 in three tread phases and burnt
//   ts/models/h9/strategy/st_tank.mdl                the tank: six bones, two bone controllers, eight attachments, three
//                                                   sequences, twelve skin families (four paints x three tread phases)
//   ts/models/h9/strategy/st_tank_wreck.mdl          the burnt wreck: the same shape less what burnt or fell off, posed as
//                                                   it came to rest, one skin
// (ts/ is export-weapons/strategy/ts, beside the other Strategy props.) See ../README.txt for what the game needs.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { K, rig, SRC, WORK, OUT, BONES, worldOf, minus } from "./common.mjs";

const { readObj, buildMdl, indexed, unpng, rgbOf, bmp, check, MOTION } = K;
const RAD = Math.PI / 180;
const REST = BONES.map((b) => [...b.pos, 0, 0, 0]);

// ---------------------------------------------------------------- the textures
const texOf = (png, name) => indexed(rgbOf(unpng(readFileSync(join(WORK, png)))), name);
const PAINTS = ["neutral", "msr", "ins", "burnt"];
const body = Object.fromEntries(PAINTS.map((p) => [p, texOf(`paint_${p}.png`, p === "neutral" ? "st_tank.bmp" : `st_tank_${p}.bmp`)]));
const track = [0, 1, 2].map((ph) => texOf(`track_std_${ph}.png`, ph ? `st_tank_track${ph}.bmp` : "st_tank_track.bmp"));
const trackBurnt = texOf("track_burnt_0.png", "st_tank_trackb.bmp");
// the wreck's own paints: burnt (st_tank_burnt.bmp, as the tank's skin 3), and old rusted ones, plain and with the sides' faded paint
const WRECK_PAINTS = ["burnt", "rust", "rust_msr", "rust_ins"];
const wreckTex = Object.fromEntries(WRECK_PAINTS.map((p) => [p, p === "burnt" ? body.burnt : texOf(`paint_${p}.png`, `st_tank_wreck_${p}.bmp`)]));
for (const t of [...Object.values(body), ...track, trackBurnt, ...Object.values(wreckTex)]) writeFileSync(join(SRC, t.name), bmp(t));

// ---------------------------------------------------------------- the shape, each part on its bone
const obj = readObj(readFileSync(join(SRC, "st_tank.obj"), "utf8"), { mtl: readFileSync(join(SRC, "st_tank.mtl"), "utf8") });
const partsOf = (keep) =>
  obj.groups
    .filter((g) => keep(g.object))
    .map((g) => {
      const info = rig.parts[g.object];
      if (!info) throw new Error(`${g.object}: not in rig.json`);
      return { bone: info.bone, material: g.material, tris: g.tris.map((t) => t.map((c) => ({ ...c, bone: info.bone }))) };
    });
const meshesOf = (parts, bodyTex, trackTex) => [
  { texture: bodyTex, tris: parts.filter((p) => p.material === "st_tank").flatMap((p) => p.tris) },
  { texture: trackTex, tris: parts.filter((p) => p.material === "st_tank_track").flatMap((p) => p.tris) },
];

// hit boxes: each bone's parts' box, in the bone's space
const hitboxesOf = (parts) =>
  BONES.map((b) => {
    const pts = parts.filter((p) => p.bone === b.name).flatMap((p) => p.tris.flat().map((c) => minus(c.p, worldOf(b.name))));
    if (!pts.length) return null;
    const min = [0, 1, 2].map((k) => Math.min(...pts.map((q) => q[k])));
    const max = [0, 1, 2].map((k) => Math.max(...pts.map((q) => q[k])));
    return { bone: b.name, group: 0, min, max };
  }).filter(Boolean);

// ---------------------------------------------------------------- sequences: [frame][bone][x, y, z, about x, about y, about z]
/** A frame from the rest pose and changes { bone: [dx, dy, dz, rx, ry, rz] } (degrees). */
const frame = (changes = {}) =>
  REST.map((v, i) => {
    const c = changes[BONES[i].name];
    return c ? v.map((x, k) => x + (k < 3 ? c[k] : c[k] * RAD)) : [...v];
  });
// rotation about y: in this kit's and the engine's angles, a positive turn about y takes the gun's muzzle (+x) DOWN; so a
// negative turn raises it (checked by drawing it: previews.mjs, "gun raised")
const SEQS = [];
{
  // 0 idle: the engine running, a fine shiver of the hull on its suspension; a loop (its last frame is its first)
  const F = 31;
  SEQS.push({
    name: "idle", fps: 15, loops: true, activity: 1, actweight: 1,
    frames: Array.from({ length: F }, (_, f) => {
      const t = (f / (F - 1)) * 2 * Math.PI;
      return frame({ hull: [0, 0, 0.12 * Math.sin(3 * t), 0.06 * Math.sin(2 * t), 0.05 * Math.sin(3 * t + 1), 0] });
    }),
  });
  // 1 fire: the gun recoils 11 units and runs out again; the hull rocks back on its suspension and settles
  const R = 24;
  SEQS.push({
    name: "fire", fps: 30, loops: false,
    frames: Array.from({ length: R }, (_, f) => {
      const recoil = f === 0 ? 0 : f <= 2 ? -11 * (f / 2) : -11 * Math.pow(1 - (f - 2) / (R - 3), 2.2);
      const rock = f === 0 ? 0 : -1.4 * Math.exp(-(f - 1) / 6) * Math.cos(((f - 1) / 9) * Math.PI);
      return frame({ gun: [recoil, 0, 0, 0, 0, 0], hull: [rock * 0.5, 0, rock * 0.25, 0, rock, 0] });
    }),
  });
  // 2 drive: moving over rough ground, the hull pitching and bobbing, each track's wheels riding up and down; a loop
  const D = 31;
  SEQS.push({
    name: "drive", fps: 15, loops: true, activity: 0,
    frames: Array.from({ length: D }, (_, f) => {
      const t = (f / (D - 1)) * 2 * Math.PI;
      return frame({
        hull: [0, 0, 0.4 * Math.sin(2 * t), 0.35 * Math.sin(t + 0.5), 0.5 * Math.sin(2 * t + 1.2), 0],
        track_l: [0, 0, 0.35 * Math.sin(2 * t + 0.4), 0, 0, 0],
        track_r: [0, 0, 0.35 * Math.sin(2 * t + 2.1), 0, 0, 0],
      });
    }),
  });
}

// ---------------------------------------------------------------- attachments, controllers
const ATTACHMENTS = rig.attachments.map((a) => ({ name: a.name, bone: a.bone, pos: minus(a.at, worldOf(a.bone)) }));
// controller 0: the turret's yaw, wrapping round: SetController(0, yaw), -180..180 degrees, 0 straight ahead, + to the left
// controller 1: the gun's elevation: SetController(1, elevation), -10 (down) .. +20 (up). The range is given from +10 to -20 about
// y (end < start): the engine's SetController then turns the sign, so the game's code passes elevation in degrees, + up.
export const CONTROLLERS = [
  { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
  { bone: "gun", type: MOTION.YR, start: 10, end: -20, rest: 85, index: 1 },
];

// ---------------------------------------------------------------- the tank
const families = [];
for (let phase = 0; phase < 3; phase++)
  for (const paint of PAINTS) {
    if (!phase && paint === "neutral") continue; // family 0: what the meshes wear
    const fam = {};
    if (paint !== "neutral") fam["st_tank.bmp"] = body[paint];
    const tr = paint === "burnt" ? trackBurnt : track[phase];
    if (tr !== track[0]) fam["st_tank_track.bmp"] = tr;
    families.push(fam);
  }
const all = partsOf((name) => !rig.wreck_only.includes(name));
const tank = buildMdl({
  name: "st_tank.mdl",
  bones: BONES,
  bodyparts: [{ name: "tank", models: [{ name: "st_tank", meshes: meshesOf(all, body.neutral, track[0]) }] }],
  sequences: SEQS,
  ownNormals: true,
  attachments: ATTACHMENTS,
  controllers: CONTROLLERS,
  hitboxes: hitboxesOf(all),
  skins: families,
  quiet: true,
});

// ---------------------------------------------------------------- the wreck: what burnt or fell off left out, settled askew
const wreckParts = partsOf((name) => !rig.wreck_drops.includes(name));
const wreckPose = frame({
  hull: [0, 0, -3.2, 2.2, 0.8, 0],              // down on its broken suspension, listing to the right where the track is gone
  track_r: [0, 0, -3.5, 0, 0, 0],                // the right wheels down on the ground, their track thrown (wreck__thrown_track_r)
  turret: [-2, 1.5, 0.7, -1.2, 1.2, 21],         // knocked a little off its ring and turned
  gun: [0, 0, 0, 0, 8, 0],                       // drooping
});
const wreck = buildMdl({
  name: "st_tank_wreck.mdl",
  bones: BONES,
  bodyparts: [{ name: "wreck", models: [{ name: "st_tank_wreck", meshes: meshesOf(wreckParts, body.burnt, trackBurnt) }] }],
  sequences: [{ name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [wreckPose, wreckPose] }],
  ownNormals: true,
  // skins: 0 freshly burnt, 1 an old rusted wreck, 2 the same in MSR's faded blue, 3 in the Insurrection's faded red
  skins: WRECK_PAINTS.slice(1).map((p) => ({ "st_tank_burnt.bmp": wreckTex[p] })),
  attachments: [
    { name: "smoke_turret", bone: "turret", pos: [-30, 0, 34] },   // smoke and flames out of the hatch
    { name: "smoke_engine", bone: "hull", pos: [-130, 0, 37] },     // and out of the engine deck
  ],
  hitboxes: hitboxesOf(wreckParts),
  quiet: true,
});

// ---------------------------------------------------------------- check and write
mkdirSync(OUT, { recursive: true });
for (const [file, mdl, tris] of [["st_tank.mdl", tank, all], ["st_tank_wreck.mdl", wreck, wreckParts]]) {
  const r = check(mdl, "goldsrc", { name: file, kind: "vehicles" });
  const n = tris.reduce((s, p) => s + p.tris.length, 0);
  writeFileSync(join(OUT, file), mdl);
  console.log(`${file}: ${n} triangles, ${mdl.length} bytes`);
  for (const f of r.facts) if (/form|texture|skin|bone|attach|controller|sequence|box/i.test(f)) console.log(`  ${f}`);
  for (const w of r.warnings) console.log(`  WARN: ${w}`);
  for (const e of r.errors) console.log(`  ERROR: ${e}`);
  if (r.errors.length) process.exitCode = 1;
}
