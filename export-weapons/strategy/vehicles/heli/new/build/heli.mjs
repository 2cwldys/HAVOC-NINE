// The helicopter's .mdl files from what Blender made (../source/st_heli.obj and rig.json, ../work/*.png), with SMAK and the vehicles'
// library (./vehicle.mjs, a copy of ../../../lib/vehicle.mjs whose output is this folder):
//
//   node build/heli.mjs        (from heli/new; build/run.mjs runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into heli/new:
//   st_heli.mdl        four bones (root, hull, rotor, tailrotor), sequences idle and spin, 10 skin families (colour + 3 x damage,
//                      9 burnt): the same as the stand-in's contract (../../README.txt, "What reTS reads")
//   st_heli_wreck.mdl  the burnt wreck: the hull and its guns, no rotor and no tail rotor; skins 0 burnt, 1..3 aged per colour
import { vehicle } from "./vehicle.mjs";

const V = await vehicle(".");
const { frame } = V;
V.writeTextures();

// rotor: a quarter turn of the four blades in frames (every 90 is the same picture); the tail rotor turns twice as fast
const SEQS = [
  { name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [frame({}), frame({})] },
  // four blades repeat every 90 degrees, so a quarter turn in four frames looks like the whole loop, and the last frame is the first again
  { name: "spin", fps: 60, loops: true, frames: [0, 22.5, 45, 67.5, 0].map((d) => frame({ rotor: [0, 0, 0, 0, 0, d], tailrotor: [0, 0, 0, 0, 2 * d, 0] })) },
];

V.model({ sequences: SEQS });
V.wreck({
  // the wreck came down on its right skid and lies leaned over on it, the left side up in the air (roll 14 degrees)
  pose: frame({ hull: [0, 0, 7.3, 14.0, 0, 0] }),
  attachments: [
    { name: "smoke_engine", bone: "hull", at: [-12, 9, 118] },
    { name: "smoke_boom", bone: "hull", at: [-150, 0, 96] },
    { name: "fire_cabin", bone: "hull", at: [40, 40, 60] },
  ],
});
