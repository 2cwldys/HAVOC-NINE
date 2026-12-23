// The tank's .mdl files from what Blender made (../source/st_tank.obj and rig.json, ../work/*.png), with SMAK and the vehicles'
// library (../../lib/vehicle.mjs):
//
//   node tank.mjs            (node ../../run.mjs tank runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into export-weapons/strategy/ts/models/h9/strategy:
//   st_tank.mdl         eight bones, four bone controllers, twelve attachments, three sequences, 30 skin families:
//                       skin = colour + 3 x damage + 10 x tread phase, or 9 + 10 x phase burnt (see ../README.txt)
//   st_tank_wreck.mdl   the burnt wreck: the same shape less what burnt or fell off, its right track thrown, posed as it came to rest;
//                       skins 0 burnt, 1 old and rusted, 2 the same with faded MSR blue, 3 with faded Insurrection red
//   st_track_piece.mdl  a length of thrown track lying on the ground (skins 0 as the tank's, 1 burnt); its origin on the ground
// The tracks are body groups: body = 1 x left + 2 x right, 0 whole, 1 shot off (tracks.mjs): 0 both on, 3 both off. With one off the tank's
// code leans the entity a degree or two to that side (its road wheels then stand on the ground, a track's thickness lower).
// VEH_OUT=<folder> writes the models there instead.
import { vehicle } from "../../lib/vehicle.mjs";
import { remnants, piece } from "./tracks.mjs";

const V = await vehicle("tank");
const { K, frame } = V;
const { MOTION } = K;
V.writeTextures();

// ---------------------------------------------------------------- sequences: [frame][bone][x, y, z, about x, about y, about z]
// rotation about y: a positive turn takes the gun's muzzle (+x) DOWN, so a negative one raises it (previews.mjs draws it)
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

// controller 0: the turret's yaw, wrapping round: SetController(0, yaw), -180..180 degrees, 0 straight ahead, + to the left
// controller 1: the gun's elevation: SetController(1, elevation), -10 (down) .. +20 (up). The range is given from +10 to -20 about
// y (end < start): the engine's SetController then turns the sign, so the game's code passes elevation in degrees, + up.
// controllers 2 and 3: the commander's gun, its yaw (the turret's frame, wrapping round, + to the left) and its elevation, -25 (down) .. +60
export const CONTROLLERS = [
  { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
  { bone: "gun", type: MOTION.YR, start: 10, end: -20, rest: 85, index: 1 },
  { bone: "cmd_ring", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 2 },
  { bone: "cmd_gun", type: MOTION.YR, start: 25, end: -60, rest: 75, index: 3 },
];

// what hangs on a side whose track is off wears the band's picture under a name of its own, so the tread's phases do not move it
const left = { ...V.track[0], name: "st_tank_trackoff.bmp" };
const gone = (side, tag) => ({ name: `track_${tag}`, keep: (n) => n === `track_${tag}__band`, instead: remnants(K, V.rig, side, `track_${tag}`), texture: left });
V.model({ sequences: SEQS, controllers: CONTROLLERS, extraBodyparts: [gone(1, "l"), gone(-1, "r")], burnt: { [left.name]: V.trackBurnt } });
{
  const tris = piece(K, V.rig);
  V.write("st_track_piece.mdl", K.buildMdl({
    name: "st_track_piece.mdl", bones: [{ name: "root", parent: -1, pos: [0, 0, 0], rot: [0, 0, 0] }], quiet: true,
    bodyparts: [{ name: "body", models: [{ name: "st_track_piece", meshes: [{ texture: V.track[0], tris }] }] }],
    sequences: [{ name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [[[0, 0, 0, 0, 0, 0]], [[0, 0, 0, 0, 0, 0]]] }],
    skins: [{ [V.track[0].name]: V.trackBurnt }],
  }), [{ tris }]);
}
V.wreck({
  pose: frame({
    hull: [0, 0, -3.2, 2.2, 0.8, 0],              // down on its broken suspension, listing to the right where the track is gone
    track_r: [0, 0, -3.5, 0, 0, 0],                // the right wheels down on the ground, their track thrown (root__thrown_track_r)
    turret: [-2, 1.5, 0.7, -1.2, 1.2, 21],         // knocked a little off its ring and turned
    gun: [0, 0, 0, 0, 8, 0],                       // drooping
  }),
  attachments: [
    { name: "smoke_turret", bone: "turret", at: V.worldOf("turret").map((v, k) => v + [-34, 25, 40][k]) },   // out of the hatch
    { name: "smoke_engine", bone: "hull", at: [-100, 0, 66.5] },                                             // off the engine deck
    { name: "fire_skirt", bone: "hull", at: [-6, -84, 30] },                                                 // the torn skirt
  ],
});
