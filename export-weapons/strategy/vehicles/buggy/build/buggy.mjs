// The light buggy's .mdl files from what Blender made (../source/st_buggy.obj and rig.json, ../work/*.png), with SMAK and the
// vehicles' library (../../lib/vehicle.mjs):
//
//   node buggy.mjs           (node ../../run.mjs buggy runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into export-weapons/strategy/ts/models/h9/strategy:
//   st_buggy.mdl         8 bones (root, hull, turret = the gunner's ring, gun = the MG, four wheels), four bone controllers (ring, MG,
//                        the front wheels' steering), 8 attachments, four sequences, 10 skin families: skin = colour + 3 x damage,
//                        burnt 9. Three bodyparts: 0 body, 1 driver, 2 gunner (each 0 nobody, 1 the figure): body = driver + 2 x gunner
//   st_buggy_wreck.mdl   the burnt wreck, two sequences: 0 upright (down on the front right, its wheel lying beside it), 1 rolled
//                        onto its roof; skins 0 burnt, 1 old and rusted, 2 the same with faded MSR blue, 3 with faded Insurrection red
import { vehicle } from "../../lib/vehicle.mjs";

const V = await vehicle("buggy");
const { K, frame, rig } = V;
const { MOTION, posed, poseOf } = K;
V.writeTextures();

const WHEELS = V.BONES.filter((b) => b.name.startsWith("wheel_")).map((b) => b.name);
const spin = (deg) => Object.fromEntries(WHEELS.map((w) => [w, [0, 0, 0, 0, deg, 0]]));
const R = rig.wheels.radius;
const ROUND = 2 * Math.PI * R; // one turn of a wheel, in units
const SEQS = [];
{
  // 0 idle: the engine running, the light body shivering on its long springs; a loop
  const F = 31;
  SEQS.push({
    name: "idle", fps: 15, loops: true, activity: 1, actweight: 1,
    frames: Array.from({ length: F }, (_, f) => {
      const t = (f / (F - 1)) * 2 * Math.PI;
      return frame({ hull: [0, 0, 0.22 * Math.sin(3 * t) + 0.08 * Math.sin(7 * t), 0.16 * Math.sin(2 * t), 0.1 * Math.sin(3 * t + 1), 0] });
    }),
  });
  // 1 drive: every wheel one turn (2 pi 18 = 113 units round; + forward) in 2 seconds, the body pitching and rolling on its long
  // springs (the wishbones and coil-overs follow it). At framerate 1 that is 56.5 units a second: pev->framerate = speed / 56.5
  const D = 31;
  SEQS.push({
    name: "drive", fps: 15, loops: true, activity: 0,
    frames: Array.from({ length: D }, (_, f) => {
      const t = (f / (D - 1)) * 2 * Math.PI;
      return frame({
        ...spin((f / (D - 1)) * 360),
        hull: [0, 0, 0.9 * Math.sin(2 * t) + 0.3 * Math.sin(5 * t + 0.7), 1.1 * Math.sin(t + 0.4) + 0.3 * Math.sin(3 * t), 0.7 * Math.sin(2 * t + 1.1), 0],
      });
    }),
  });
  // 2 fire: the MG's recoil, played while it fires (a loop)
  SEQS.push({
    name: "fire", fps: 30, loops: true,
    frames: Array.from({ length: 6 }, (_, f) => frame({ gun: [[0, -1.5, -0.7, -0.25, 0, 0][f], 0, [0, 0.15, 0.05, 0, 0, 0][f], 0, [0, -0.9, -0.4, 0, 0, 0][f], 0] })),
  });
  // 3 land: down from a jump, the body sinking on the springs and bouncing back (once, not a loop)
  const LZ = [0, -4.5, -7.5, -8, -6, -2.5, 1, 2.4, 2.2, 1.2, 0, -0.8, -1, -0.7, -0.3, 0, 0.2, 0.2, 0.1, 0];
  SEQS.push({
    name: "land", fps: 30, loops: false,
    frames: LZ.map((z, f) => frame({ hull: [0, 0, z, 0, -0.25 * z, 0] })),
  });
}
// 0: the ring's yaw (wrapping, -180..180, + left); 1: the MG's elevation, -24 (down) .. +50 (up) as the code passes it (written
// +24..-50 about y: the engine turns the sign); 2 and 3: the front wheels' steering, -32..32 (+ left), both set to the same value
export const CONTROLLERS = [
  { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
  { bone: "gun", type: MOTION.YR, start: 24, end: -50, rest: 43, index: 1 },
  { bone: "wheel_l1", type: MOTION.ZR, start: -32, end: 32, rest: 128, index: 2 },
  { bone: "wheel_r1", type: MOTION.ZR, start: -32, end: 32, rest: 128, index: 3 },
];

// the crew: bodypart 1 the driver, 2 the gunner (each 0 nobody, 1 the figure)
const extraBodyparts = [
  { name: "driver", keep: (n) => rig.crew.driver.includes(n) },
  { name: "gunner", keep: (n) => rig.crew.gunner.includes(n) },
];
V.model({ sequences: SEQS, controllers: CONTROLLERS, extraBodyparts });
console.log(`  drive: one turn ${ROUND.toFixed(1)} units; at framerate 1, ${(ROUND / 2).toFixed(1)} units a second`);

// ---- the wreck. Upright: down on its front right (that wheel torn off, lying beside it, the wreck's own), the front left wheel
// splayed out on a broken wishbone, the rear right leaning, the ring turned. Rolled: the same on its roof. Each pose is set on the
// ground by measuring it: the body's lowest point, each splayed wheel's, the whole rolled wreck's.
const WRECK_ATT = [
  { name: "smoke_engine", bone: "hull", at: [-71, 0, 58] },
  { name: "smoke_cockpit", bone: "hull", at: [10, 0, 40] },
  { name: "fire_fuel", bone: "hull", at: [-30, 30, 34] },
];
const sagOf = (hullDz) => ({
  hull: [0, 0, hullDz, 6.5, 4.2, 3],
  turret: [0, 0, 0, 0, 0, 70],
  wheel_l1: [0, 3, 0, 17, 0, 12],
  wheel_r2: [0, -1.5, 0, -9, 0, -5],
});
const seqs = (upright, rolled) => [
  { name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [upright, upright] },
  { name: "rolled", fps: 10, loops: true, frames: [rolled, rolled] },
];
const BONE = V.BONE;
const lowOf = (mdl, values, keep = () => true) => {
  const tris = posed(mdl, { pose: poseOf(mdl, values) }).tris.filter((t) => keep(t.c[0].bone));
  return Math.min(...tris.flatMap((t) => t.c.map((c) => c.p[2])));
};
{
  // a first wreck to measure the poses on (rewritten below)
  const probe = V.wreck({ sequences: seqs(frame(), frame()), attachments: WRECK_ATT });
  // upright: the body's lowest point 0.4 above the ground; each splayed wheel on the ground
  const sag = sagOf(0);
  const hullBones = new Set([BONE.hull, BONE.turret, BONE.gun]);
  sag.hull[2] = 0.4 - lowOf(probe, frame(sag), (b) => hullBones.has(b));
  for (const w of ["wheel_l1", "wheel_r2"]) sag[w][2] = -lowOf(probe, frame(sag), (b) => b === BONE[w]);
  // the torn-off wheel (on the free wheel_r1 bone) on the ground where it lies
  const fallen = (pose) => {
    const low = (dz) => lowOf(probe, frame({ ...pose, wheel_r1: [pose.wheel_r1[0], pose.wheel_r1[1], dz, ...pose.wheel_r1.slice(3)] }), (b) => b === BONE.wheel_r1);
    const l0 = low(0), slope = low(1) - l0;
    pose.wheel_r1[2] = -l0 / slope;
  };
  sag.wheel_r1 = [0, 0, 0, 0, 0, 0];
  fallen(sag);
  const upright = frame(sag);
  // rolled onto its roof: tilted so that it rests on the cage's roof and its rear hoop alike, then set on the ground; the torn-off
  // wheel turned back over (against the root's roll) and put down beside it, on its right
  const flat = { ...sagOf(-2), wheel_l1: [0, 3, -2, 24, 0, 12], wheel_r1: [-40, 100, 0, 180, 0, 0] };
  const notFallen = (b) => b !== BONE.wheel_r1;
  let best = null;
  for (let tilt = -16; tilt <= 16; tilt += 0.5) {
    const tris = posed(probe, { pose: poseOf(probe, frame({ ...flat, root: [0, 0, 0, 180, tilt, 0] })) }).tris.filter((t) => notFallen(t.c[0].bone));
    const low = (keep) => Math.min(...tris.filter((t) => t.c.every(keep)).flatMap((t) => t.c.map((c) => c.p[2])));
    const front = low((c) => c.p[0] > -12), rear = low((c) => c.p[0] < -70);
    if (!best || Math.abs(front - rear) < best.gap) best = { tilt, gap: Math.abs(front - rear), low: Math.min(front, rear) };
  }
  const rolledPose = { ...flat, root: [0, 0, 0, 180, best.tilt, 0] };
  rolledPose.root[2] = -lowOf(probe, frame(rolledPose), notFallen);
  fallen(rolledPose);
  const rolled = frame(rolledPose);
  console.log(`  wreck: upright hull dz ${sag.hull[2].toFixed(2)}, l1 dz ${sag.wheel_l1[2].toFixed(2)}, r2 dz ${sag.wheel_r2[2].toFixed(2)}, fallen wheel dz ${sag.wheel_r1[2].toFixed(2)}; rolled tilt ${best.tilt}, lifted ${rolledPose.root[2].toFixed(2)}, its fallen wheel dz ${rolledPose.wheel_r1[2].toFixed(2)}`);
  V.wreck({ sequences: seqs(upright, rolled), attachments: WRECK_ATT });
}
