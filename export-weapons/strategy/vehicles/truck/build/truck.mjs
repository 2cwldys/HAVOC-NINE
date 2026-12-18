// The truck's .mdl files from what Blender made (../source/st_truck.obj and rig.json, ../work/*.png), with SMAK and the vehicles'
// library (../../lib/vehicle.mjs):
//
//   node truck.mjs           (node ../../run.mjs truck runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into export-weapons/strategy/ts/models/h9/strategy:
//   st_truck.mdl         10 bones (root, hull, turret = the MG ring, gun, six wheels), four bone controllers (ring, MG, the front
//                        wheels' steering), 10 attachments, three sequences, 10 skin families: skin = colour + 3 x damage, burnt 9
//   st_truck_wreck.mdl   the burnt wreck, its load thrown on the ground beside it; skins 0 burnt, 1..3 old in each colour
import { vehicle } from "../../lib/vehicle.mjs";

const V = await vehicle("truck");
const { K, frame } = V;
const { MOTION } = K;
V.writeTextures();

const WHEELS = V.BONES.filter((b) => b.name.startsWith("wheel_")).map((b) => b.name);
const spin = (deg) => Object.fromEntries(WHEELS.map((w) => [w, [0, 0, 0, 0, deg, 0]]));
const SEQS = [];
{
  // 0 idle: the engine running, the body shivering on its springs; a loop
  const F = 31;
  SEQS.push({
    name: "idle", fps: 15, loops: true, activity: 1, actweight: 1,
    frames: Array.from({ length: F }, (_, f) => {
      const t = (f / (F - 1)) * 2 * Math.PI;
      return frame({ hull: [0, 0, 0.15 * Math.sin(3 * t), 0.1 * Math.sin(2 * t), 0.06 * Math.sin(3 * t + 1), 0] });
    }),
  });
  // 1 drive: every wheel one turn (126 units round; + forward), the body pitching and rolling. At framerate 1 that is 63 units a
  // second: the code sets pev->framerate = speed / 63
  const D = 31;
  SEQS.push({
    name: "drive", fps: 15, loops: true, activity: 0,
    frames: Array.from({ length: D }, (_, f) => {
      const t = (f / (D - 1)) * 2 * Math.PI;
      return frame({ ...spin((f / (D - 1)) * 360), hull: [0, 0, 0.45 * Math.sin(2 * t), 0.7 * Math.sin(t + 0.4), 0.5 * Math.sin(2 * t + 1.1), 0] });
    }),
  });
  // 2 fire: the MG's recoil, played while it fires (a loop)
  SEQS.push({
    name: "fire", fps: 30, loops: true,
    frames: Array.from({ length: 6 }, (_, f) => frame({ gun: [[0, -1.6, -0.8, -0.3, 0, 0][f], 0, 0, 0, [0, -0.8, -0.4, 0, 0, 0][f], 0] })),
  });
}
// 0: the MG ring's yaw (wrapping, -180..180, + left); 1: the MG's elevation, -10 (down) .. +50 (up) as the code passes it;
// 2 and 3: the front wheels' steering, -30..30 (+ left), both set to the same value
export const CONTROLLERS = [
  { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
  { bone: "gun", type: MOTION.YR, start: 10, end: -50, rest: 43, index: 1 },
  { bone: "wheel_l1", type: MOTION.ZR, start: -30, end: 30, rest: 128, index: 2 },
  { bone: "wheel_r1", type: MOTION.ZR, start: -30, end: 30, rest: 128, index: 3 },
];
V.model({ sequences: SEQS, controllers: CONTROLLERS });

// the wreck: down at the front left on a burst tyre, the ring turned, the cab and bed a little twisted
V.wreck({
  pose: frame({ hull: [0, 0, -3.5, 1.8, -1.6, 2], wheel_l1: [0, 0, -2.5, 0, 0, 14], turret: [0, 0, 0, 0, 0, 64] }),
  attachments: [
    { name: "smoke_cab", bone: "hull", at: [70, 0, 120] },
    { name: "smoke_engine", bone: "hull", at: [128, 0, 85] },
    { name: "fire_bed", bone: "hull", at: [-60, 0, 52] },
  ],
});
