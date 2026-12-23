// The APC's .mdl files from what Blender made (../source/st_apc.obj and rig.json, ../work/*.png), with SMAK and the vehicles'
// library (../../lib/vehicle.mjs):
//
//   node apc.mjs             (node ../../run.mjs apc runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into export-weapons/strategy/ts/models/h9/strategy:
//   st_apc.mdl          13 bones (root, hull, turret, gun, ramp, eight wheels), four bone controllers (turret, MG, front wheels'
//                       steering), 17 attachments, six sequences, 10 skin families: skin = colour + 3 x damage, burnt 9
//   st_apc_wreck.mdl    the burnt wreck, two sequences: 0 upright (sagging, the ramp hanging open), 1 rolled onto its right side;
//                       skins 0 burnt, 1 old and rusted, 2 the same with faded MSR blue, 3 with faded Insurrection red
import { vehicle } from "../../lib/vehicle.mjs";

const V = await vehicle("apc");
const { K, frame } = V;
const { MOTION } = K;
V.writeTextures();

const WHEELS = V.BONES.filter((b) => b.name.startsWith("wheel_")).map((b) => b.name);
const spin = (deg) => Object.fromEntries(WHEELS.map((w) => [w, [0, 0, 0, 0, deg, 0]]));
const RAMP_OPEN = -114; // about y at its foot: the ramp's top falls back and its far edge meets the ground

const SEQS = [];
{
  // 0 idle: the engine running, the hull shivering on its springs; a loop
  const F = 31;
  SEQS.push({
    name: "idle", fps: 15, loops: true, activity: 1, actweight: 1,
    frames: Array.from({ length: F }, (_, f) => {
      const t = (f / (F - 1)) * 2 * Math.PI;
      return frame({ hull: [0, 0, 0.12 * Math.sin(3 * t), 0.08 * Math.sin(2 * t), 0.05 * Math.sin(3 * t + 1), 0] });
    }),
  });
  // 1 drive: every wheel turns once (360 degrees about y; + rolls forward), the hull pitching and rolling on its springs; a loop.
  // A wheel is 119 units round: at framerate 1 (2 seconds a turn) the APC goes 60 units a second; the code sets pev->framerate to
  // its speed / 60 (negative backwards)
  const D = 31;
  SEQS.push({
    name: "drive", fps: 15, loops: true, activity: 0,
    frames: Array.from({ length: D }, (_, f) => {
      const t = (f / (D - 1)) * 2 * Math.PI;
      return frame({ ...spin((f / (D - 1)) * 360), hull: [0, 0, 0.35 * Math.sin(2 * t), 0.5 * Math.sin(t + 0.4), 0.4 * Math.sin(2 * t + 1.1), 0] });
    }),
  });
  // 2 fire: the MG's short recoil, a burst's worth (the code loops it while firing)
  const R = 6;
  SEQS.push({
    name: "fire", fps: 30, loops: true,
    frames: Array.from({ length: R }, (_, f) => frame({ gun: [[0, -1.6, -0.8, -0.3, 0, 0][f], 0, 0, 0, [0, -0.6, -0.3, 0, 0, 0][f], 0] })),
  });
  // 3 ramp_open: the ramp lowered to the ground, slowing as it lands; 4 ramp_close: raised again; 5 deployed: held open (a loop)
  const ease = (u) => u * u * (3 - 2 * u);
  SEQS.push({ name: "ramp_open", fps: 30, loops: false, frames: Array.from({ length: 30 }, (_, f) => frame({ ramp: [0, 0, 0, 0, RAMP_OPEN * ease(f / 29), 0] })) });
  SEQS.push({ name: "ramp_close", fps: 30, loops: false, frames: Array.from({ length: 30 }, (_, f) => frame({ ramp: [0, 0, 0, 0, RAMP_OPEN * (1 - ease(f / 29)), 0] })) });
  SEQS.push({ name: "deployed", fps: 10, loops: true, frames: [frame({ ramp: [0, 0, 0, 0, RAMP_OPEN, 0] }), frame({ ramp: [0, 0, 0, 0, RAMP_OPEN, 0] })] });
}

// 0: the turret's yaw (wrapping, -180..180, + left); 1: the MG's elevation, the code passes -26 (down) .. +45 (up) (written +26..-45
// about y: SetController turns the sign); 2 and 3: the front wheels' steering, -30..30 degrees about z (+ to the left), both set
// to the same value (a controller turns one bone; the second axle does not steer)
export const CONTROLLERS = [
  { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
  { bone: "gun", type: MOTION.YR, start: 26, end: -45, rest: 46, index: 1 },
  { bone: "wheel_l1", type: MOTION.ZR, start: -30, end: 30, rest: 128, index: 2 },
  { bone: "wheel_r1", type: MOTION.ZR, start: -30, end: 30, rest: 128, index: 3 },
];

V.model({ sequences: SEQS, controllers: CONTROLLERS });

// the wreck: sagging on burst tyres, the turret turned, the ramp hanging half open; rolled: the same on its right side
const sag = { hull: [0, 0, -4, -1.8, 0.6, 0], turret: [0, 0, 0.5, 1.5, -1, 38], gun: [0, 0, 0, 0, 12, 0], ramp: [0, 0, 0, 0, -28, 0] };
const upright = frame(sag);
const rolled = frame({ ...sag, root: [0, 56, 76, 90, 0, 0] });
V.wreck({
  sequences: [
    { name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [upright, upright] },
    { name: "rolled", fps: 10, loops: true, frames: [rolled, rolled] },
  ],
  attachments: [
    { name: "smoke_hatch", bone: "hull", at: [-82, 22, 84] },
    { name: "smoke_engine", bone: "hull", at: [54, -38, 83] },
    { name: "fire_ramp", bone: "hull", at: [-140, 0, 50] },
  ],
});
