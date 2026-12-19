// The self-propelled artillery piece's .mdl files from what Blender made (../source/st_arty.obj and rig.json, ../work/*.png), with
// SMAK and the vehicles' library (../../lib/vehicle.mjs):
//
//   node arty.mjs            (node ../../run.mjs arty runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into export-weapons/strategy/ts/models/h9/strategy:
//   st_arty.mdl         14 bones (root, hull, turret = the gun house, gun = the cradle, barrel, six wheels, leg_l, leg_r, spade),
//                       four bone controllers (gun house yaw, gun elevation, the front wheels' steering), 12 attachments, six
//                       sequences (idle, drive, fire, deploy, undeploy, deployed), 10 skin families: skin = colour + 3 x damage, burnt 9
//   st_arty_wreck.mdl   the burnt wreck: the barrel broken off (its outer half on the ground), the gun house's roof blown off, a tyre
//                       burnt away and another burst, a leg collapsed; skins 0 burnt, 1..3 old in each colour
import { vehicle } from "../../lib/vehicle.mjs";

const V = await vehicle("arty");
const { K, frame, rig } = V;
const { MOTION } = K;
V.writeTextures();

const WHEELS = V.BONES.filter((b) => b.name.startsWith("wheel_")).map((b) => b.name);
const spin = (deg) => Object.fromEntries(WHEELS.map((w) => [w, [0, 0, 0, 0, deg, 0]]));
const RAD = Math.PI / 180;
const DEP = rig.deploy; // the turns that put the legs and the spade on the ground, and the hull's lift on them
const scale = (a, u) => a.map((v) => v * u);
const plus = (a, b) => a.map((v, k) => v + b[k]);
const ease = (u) => u * u * (3 - 2 * u);
const part = (u, a, b) => ease(Math.min(1, Math.max(0, (u - a) / (b - a))));
/** The stabilisers `u` of the way down (0 travelling, 1 deployed): the spade first, then the legs, the hull lifting on them last. */
const stabilised = (u) => ({
  spade: scale(DEP.spade, part(u, 0, 0.55)),
  leg_l: scale(DEP.leg_l, part(u, 0.15, 0.85)),
  leg_r: scale(DEP.leg_r, part(u, 0.15, 0.85)),
  hull: scale(DEP.hull, part(u, 0.72, 1)),
});
/** The hull deployed and turned `alpha` degrees about y about a point on the ground at its tail (the pads and the spade stay put). */
const rocked = (alpha, shove = 0) => {
  const Q = [-185, 0, 0];
  const at = [0, 0, 40 + DEP.hull[2]];
  const a = alpha * RAD, c = Math.cos(a), s = Math.sin(a);
  const r = [at[0] - Q[0], at[2] - Q[2]];
  const moved = [Q[0] + r[0] * c + r[1] * s, Q[2] - r[0] * s + r[1] * c];
  return [moved[0] + shove, 0, moved[1] - 40, 0, DEP.hull[4] + alpha, 0];
};

const SEQS = [];
{
  // 0 idle: travelling, the engine running, the body shivering on its springs; a loop
  const F = 31;
  SEQS.push({
    name: "idle", fps: 15, loops: true, activity: 1, actweight: 1,
    frames: Array.from({ length: F }, (_, f) => {
      const t = (f / (F - 1)) * 2 * Math.PI;
      return frame({ hull: [0, 0, 0.14 * Math.sin(3 * t), 0.09 * Math.sin(2 * t), 0.06 * Math.sin(3 * t + 1), 0] });
    }),
  });
  // 1 drive: every wheel one turn (132 units round; + forward), the body pitching and rolling. At framerate 1 that is 66 units a
  // second: the code sets pev->framerate = speed / 66
  const D = 31;
  SEQS.push({
    name: "drive", fps: 15, loops: true, activity: 0,
    frames: Array.from({ length: D }, (_, f) => {
      const t = (f / (D - 1)) * 2 * Math.PI;
      return frame({ ...spin((f / (D - 1)) * 360), hull: [0, 0, 0.45 * Math.sin(2 * t), 0.6 * Math.sin(t + 0.4), 0.45 * Math.sin(2 * t + 1.1), 0] });
    }),
  });
  // 2 fire (deployed): the barrel slams back `most` along the bore in two frames and runs out again over 1.3 seconds; the hull rocks
  // back on its legs and spade and settles; 1.8 seconds, not a loop. The gun's elevation is a controller, so a sequence cannot know it:
  // laid high, a full recoil would drive the breech down through the gun house's floor (z 83; the breech's lowest corner is 26 behind
  // and 9 under the trunnions). So there are four, by how high the gun is laid, each with the recoil its band leaves room for at its
  // top (a unit over the floor: (25 - 9 cos e) / sin e - 26), and the hull rocking the harder the less the barrel takes:
  //   2 fire      under 14 degrees   36            6 fire_mid   14 to 22   18
  //   7 fire_high 22 to 32           6             8 fire_top   32 and up  2.5
  // The code (h9_vehicle_calc.h FireSeqFor) plays the one for the gun's elevation as it fires.
  const R = 54;
  const fireSeq = (name, most) => ({
    name, fps: 30, loops: false,
    frames: Array.from({ length: R }, (_, f) => {
      const recoil = f === 0 ? 0 : f === 1 ? -most * (26 / 36) : f <= 4 ? -most : -most * (1 - ease(Math.min(1, (f - 4) / 40)));
      const k = f - 1, rock = 1 + 0.6 * (1 - most / 36); // what the barrel does not take, the hull and its legs do
      const alpha = f === 0 ? 0 : -1.0 * rock * Math.exp(-k / 11) * Math.cos((k / 17) * Math.PI);
      const shove = f === 0 ? 0 : -1.6 * rock * Math.exp(-k / 7);
      return frame({ ...stabilised(1), hull: rocked(alpha, shove), barrel: [recoil, 0, 0, 0, 0, 0] });
    }),
  });
  SEQS.push(fireSeq("fire", 36));
  // 3 deploy: the spade swings down and digs in, the legs swing out and down to the ground, the hull lifts a little on them;
  // 2 seconds (the code may play it slower), not a loop. 4 undeploy: the same backwards. 5 deployed: held down, a slow loop
  const N = 41;
  SEQS.push({ name: "deploy", fps: 20, loops: false, frames: Array.from({ length: N }, (_, f) => frame(stabilised(f / (N - 1)))) });
  SEQS.push({ name: "undeploy", fps: 20, loops: false, frames: Array.from({ length: N }, (_, f) => frame(stabilised(1 - f / (N - 1)))) });
  const H = 21;
  SEQS.push({
    name: "deployed", fps: 10, loops: true,
    frames: Array.from({ length: H }, (_, f) => {
      const t = (f / (H - 1)) * 2 * Math.PI;
      return frame({ ...stabilised(1), hull: plus(DEP.hull, [0, 0, 0.08 * Math.sin(2 * t), 0.04 * Math.sin(t), 0, 0]) });
    }),
  });
  // 6, 7, 8: the fire laid higher (above), after the others so their numbers stay
  SEQS.push(fireSeq("fire_mid", 18));
  SEQS.push(fireSeq("fire_high", 6));
  SEQS.push(fireSeq("fire_top", 2.5));
}

// 0: the gun house's yaw (wrapping, -180..180, + left); 1: the gun's elevation, the code passes -5 (down) .. +70 (up) (written +5..-70
// about y: SetController turns the sign; rest 17 = level); 2 and 3: the front wheels' steering, -28..28 (+ left), both the same value
export const CONTROLLERS = [
  { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
  { bone: "gun", type: MOTION.YR, start: 5, end: -70, rest: 17, index: 1 },
  { bone: "wheel_l1", type: MOTION.ZR, start: -28, end: 28, rest: 128, index: 2 },
  { bone: "wheel_r1", type: MOTION.ZR, start: -28, end: 28, rest: 128, index: 3 },
];
V.model({ sequences: SEQS, controllers: CONTROLLERS });

// the wreck: down at the right rear where the tyre burnt away (its hub on the ground), the front left tyre burst, the gun house
// turned and its broken barrel drooping, the right leg collapsed half out, the spade hanging
V.wreck({
  pose: frame({
    hull: [0, 0, -3.5, 1.6, 0.6, 1.5],
    wheel_l1: [0, 0, -2.5, 0, 0, 9],
    wheel_r3: [0, 0, -8, 0, 0, 0],
    turret: [0, 0, 0, 0, 0, 34],
    gun: [0, 0, 0, 0, 13, 0],
    barrel: [-9, 0, 0, 0, 0, 0],
    leg_r: [0, 0, 0, DEP.leg_r[3] * 0.62, 0, 0],
    spade: [0, 0, 0, 0, DEP.spade[4] * 0.45, 0],
  }),
  attachments: [
    { name: "smoke_house", bone: "turret", at: V.worldOf("turret").map((v, k) => v + [-10, 0, 40][k]) },
    { name: "smoke_engine", bone: "hull", at: [36, 0, 87] },
    { name: "fire_cab", bone: "hull", at: [96, 0, 100] },
  ],
});
