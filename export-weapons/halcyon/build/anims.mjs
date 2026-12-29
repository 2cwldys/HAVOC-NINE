// The HR-7 Halcyon's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m4's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// The gun's own way of loading, one reload for a dry gun and for one with rounds left (TS plays the same sequence for
// both): the bolt opens by itself when the magazine leaves the well (the handle snaps back) and a slap on the receiver's
// left side lets it go once the new magazine is in.
import { mat } from "../../../tools/viewanim/rig.mjs";
import { ring, unit, cross, mul, sub, add } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/halcyon/${name}.wav`;
const C = -5.29; // the gun's centre line (y)
const UP = unit([-0.1, 0, 0.995]); // the magazine's own axis, up into the well

/** A left hand laid on a place: `palm` (hand's own point) at `at`, the palm facing `faces`, the fingers along `fingers`. */
const lay = (at, faces, fingers, palm) => {
  const Z = mul(unit(faces), -1);
  const Y = mul(unit(sub(fingers, mul(Z, fingers[0] * Z[0] + fingers[1] * Z[1] + fingers[2] * Z[2]))), -1);
  const X = cross(Y, Z);
  const to = add(add(mul(X, palm[0]), mul(Y, palm[1])), mul(Z, palm[2]));
  return mat(X, Y, Z, sub(at, to));
};

export const gunDef = (rig) => ({
  pivot: [5.5, C, -5.2],
  mag: { bone: "car", centre: [13.6, C, -8.6], axis: UP },
  bolt: { bone: "ott", axis: [-1, 0, 0] },
  trigger: { bone: "grill", pivot: [10.05, C, -5.5] },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    mag: { on: "mag", m: lay([13.75, C + 0.42, -9.85], [0, -1, 0], [0.995, 0, 0.1], [0.1, -3.1, -0.02]) },
    slap: { on: "gun", m: lay([11.6, C + 0.9, -3.75], [0, -1, 0], [0.93, 0, 0.37], [0, -2.4, 0]) },
    low: { on: "eye", m: lay([11, 3, -15], [0, -1, 0], [0.9, -0.1, 0.3], [0, -3, 0]) },
  },
  grips: {
    guard: null,
    mag: {
      thumb: [[0, 0, -20], [0, 0, -12], [0, 0, -14]],
      index: [[16, 0, 8], [78, 0, 0], [52, 0, 0]],
      middle: [[14, 0, 3], [82, 0, 0], [58, 0, 0]],
      ring: [[15, 0, -2], [84, 0, 0], [58, 0, 0]],
      little: [[20, 0, -8], [82, 0, 0], [55, 0, 0]],
    },
    open: {
      thumb: [[0, 0, 6], [0, 0, 0], [0, 0, -4]],
      index: [[-4, 0, 12], [18, 0, 0], [14, 0, 0]],
      middle: [[-2, 0, 4], [22, 0, 0], [18, 0, 0]],
      ring: [[2, 0, -4], [26, 0, 0], [20, 0, 0]],
      little: [[6, 0, -14], [28, 0, 0], [20, 0, 0]],
    },
  },
});

// How the gun sits when nothing happens. From the hip: the donor's place, the muzzle turned in towards the crosshair and
// canted a little. Raised (TS's second stance): the gun under the crosshair, its sight's ring on the screen's middle line.
const HIP = [0.5, -0.4, 0.25, 0.6, 2.6, -2];
const RAISED = [0, 0, 0.1, 0, 0, 0];
const TO_RAISED = [-1.9, 5.29, 0.32];
const partWay = (k) => TO_RAISED.map((v) => v * k);

// ---- idle: one breath in three seconds, which is how often TS starts the idle again, so it never shows ------------------
const breath = (size) => (f) => {
  const u = (2 * Math.PI * f) / 90;
  const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 0.9), side = Math.sin(u + 1.9);
  return [0.03 * late, 0.05 * side, 0.11 * s, 0.32 * late, 0.16 * side, 0.4 * Math.sin(u - 0.5)].map((v) => v * size);
};
const IDLE = { name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]], sway: breath(1) };
const IDLE2 = { name: "idle2", frames: 91, fps: 30, loops: true, base: [[0, RAISED]], stance: TO_RAISED, sway: breath(0.55) };

// ---- fire: a shot every 85 ms starts it again, so what is seen in a burst is frames 0 to 5: the kick is already there at
// frame 0 and frame 5 is back where frame 0 starts. The rest is a single shot's settling ----------------------------------
const kick = (k, turn) => [
  [0, [-0.5 * k, 0, 0.05 * k, 0.75 * k, 0, 0.2 * turn]],
  [1.5, [-1.45 * k, 0, 0.14 * k, 2.2 * k, -0.35 * turn, 1.9 * turn]],
  [3, [-1.05 * k, 0, 0.12 * k, 1.75 * k, -0.25 * turn, 1.2 * turn]],
  [5, [-0.45 * k, 0, 0.05 * k, 0.8 * k, 0, 0.1 * turn]],
  [9, [0.1 * k, 0, -0.05 * k, -0.28 * k, 0.05 * turn, -0.35 * turn]],
  [15, [-0.02 * k, 0, 0.01, 0.08 * k, 0, 0.08 * turn]],
  [21, [0, 0, 0, 0, 0, 0]],
];
const pull = [[0, 1], [3, 1], [6, 0]];
const SHOOT = { name: "shoot1", frames: 25, fps: 60, base: [[0, HIP]], gun: kick(1, 1), trigger: pull, bolt: [[0, 0.25], [1, 0.6], [2, 0.58], [4, 0], [24, 0]] };
// the magazine's last round: the handle stays back
const LAST = { ...SHOOT, name: "shoot2", gun: kick(1.15, 1.2), bolt: [[0, 0.25], [1, 0.6], [24, 0.6]] };
// raised, the receiver is a hand from the eye: a long way back would take the handle behind the near plane and cut the gun open,
// so the gun and its bolt travel less there and the muzzle does the kicking
const raised = (clip, name, k) => ({
  ...clip, name, base: [[0, RAISED]], stance: TO_RAISED,
  gun: kick(k, 0.6).map(([f, v]) => [f, [v[0] * 0.3, ...v.slice(1)]]), bolt: clip.bolt.map(([f, v]) => [f, v * 0.7]),
});

// ---- draw: up from under the right side, the left hand meeting the handguard -------------------------------------------
const DRAW = {
  name: "draw", frames: 31, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-2.5, -1.5, -8.5, -30, 16, -34]],
    [4, [-1.2, -0.7, -4.2, -14, 11, -24]],
    [9, [0.3, -0.2, 0.35, 5, 2.5, -5]],
    [13, [0.1, 0.05, 0.35, 3, 0.5, 3]],
    [19, [-0.05, 0, -0.12, -0.7, -0.2, -0.8]],
    [25, [0, 0, 0.02, 0.1, 0, 0.1]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(11, { period: 8, decay: 4 }), by: [0, -0.1, 0.1, 0.7, -0.3, 1.8] }],
  left: [[0, { hold: "low" }], [4, { hold: "low", by: [1, -1.5, 2.5] }], [9, { hold: "guard", by: [-0.6, 1.5, -1.6] }], [11.5, { hold: "guard" }], [30, { hold: "guard" }]],
  fingers: [[0, "open"], [8, "open"], [12, "guard"], [30, "guard"]],
};

// ---- the reload ---------------------------------------------------------------------------------------------------------
const RELOAD = {
  name: "reload", frames: 96, fps: 35, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [4, [-0.3, -0.05, -0.45, -2.5, -0.5, -4]],         // a dip before the lift
    [13, [1.0, -0.3, 2.2, 15, 12, 24]],
    [17, [1.0, -0.35, 2.1, 14, 12, 23]],                // held out to the hand
    [22, [0.7, -0.2, 2.15, 16, 12, 25]],                 // lighter with the magazine gone
    [31, [0.7, -0.6, 1.5, 10, 10, 16]],                 // sinks while the hand is at the pouch
    [36, [0.8, -0.6, 1.6, 11, 10, 17]],
    [44, [1.0, -0.3, 2.3, 15, 12, 26]],                 // turned to meet the new one
    [50, [1.0, -0.3, 2.1, 13, 12, 24]],
    [60, [1.0, -0.5, 2.0, 13, 11, 20]],
    [66, [1.0, -0.4, 1.9, 12, 11, 17]],                 // leaned into the slap
    [74, [0.6, -0.2, 1.0, 6, 5, 5]],
    [82, [0.1, 0, 0.15, 0.8, -0.4, -3]],
    [88, [0, 0, -0.08, -0.4, 0, 0.6]],
    [95, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(17, { period: 9, decay: 5 }), by: [0, 0, -0.4, -2.4, 0, 1.5] },    // the magazine pulled
    { f: ring(33, { period: 10, decay: 5 }), by: [0, 0.05, -0.12, -0.5, 0.3, 0.9] }, // the other hand's tug at the pouch
    { f: ring(50.5, { period: 5, decay: 2.5 }), by: [0, 0, 0.12, 0.6, 0, 0.6] },  // its lip found
    { f: ring(53, { period: 8, decay: 5 }), by: [0, 0, 0.6, 2.8, 0, -2.2] },      // pushed home
    { f: ring(70, { period: 8, decay: 5 }), by: [0.1, -0.4, -0.1, -0.8, -1.8, 4.5] }, // slapped
  ],
  mag: [
    [0, {}], [17, {}], [18.2, { slide: 1.3 }], [21, { slide: 4.4, by: [0, 0.4, 0] }],
    [28, { on: "eye", by: [-2, 5, -8.5], turn: [-26, 0, 8] }],
    [35, { on: "eye", by: [-2, 5, -9], turn: [-26, 0, 8] }],
    [43.5, { slide: 5.4, by: [0.3, 1.2, 0], turn: [-10, 0, 6] }],
    [49, { slide: 3.1, by: [0, 0.1, 0], turn: [-3, 0, 0] }], [50.5, { slide: 2.7 }], [51.5, { slide: 2.6 }], [53.5, { slide: 0 }], [95, {}],
  ],
  left: [
    [0, { hold: "guard" }], [4.5, { hold: "guard" }],
    [12, { hold: "mag", by: [-0.4, 1.8, -0.8] }], [15, { hold: "mag" }], [56, { hold: "mag" }],
    [61, { hold: "slap", by: [-0.4, 2.4, -2.4] }],
    [66, { hold: "slap", by: [-0.6, 3.9, -1.9], turn: [-16, 0, 0] }],
    [70, { hold: "slap" }], [71.5, { hold: "slap" }],
    [76, { hold: "guard", by: [-1.2, 1.6, -1.0] }], [81, { hold: "guard" }], [95, { hold: "guard" }],
  ],
  fingers: [[0, "guard"], [4, "guard"], [8, "open"], [12, "open"], [15.5, "mag"], [55, "mag"], [59, "open"], [77, "open"], [82, "guard"], [95, "guard"]],
  sounds: [[2, SND("handle")], [17, SND("magout")], [28, SND("pouch")], [50, SND("magin")], [70, SND("bolt")]], // make_reload_sounds.py is timed on these
  bolt: [[0, 0], [18, 0], [19.2, 0.6], [70, 0.6], [71.2, 0], [95, 0]],
};
// Raised: down to the hip before the lift, and lifted down again before it goes back. Both at once would swing the stock through the
// near plane, which cuts it open (tools/viewanim/cut.mjs finds that)
const RELOAD2 = {
  ...RELOAD, name: "reload2", base: [[0, RAISED], [8, HIP], [78, HIP], [88, RAISED]],
  stance: [[0, TO_RAISED], [8, partWay(0)], [78, partWay(0)], [88, TO_RAISED], [95, TO_RAISED]],
  gun: [[0, [0, 0, 0, 0, 0, 0]], [4, [-0.3, 0, -0.5, -1.5, 0, -3]], [7, [0, -0.1, -0.2, 1, 2, 3]], ...RELOAD.gun.slice(2, 11), [73, [0.6, -0.2, 0.8, 5, 4, 4]], [79, [0, -0.1, -0.2, 0, 1, -1]], [82, [-0.4, 0, -0.75, -2, 0, -3]], [88, [-0.05, 0, -0.1, 0.4, 0, 1]], [95, [0, 0, 0, 0, 0, 0]]],
};

// ---- from the hip to the raised stance and back -------------------------------------------------------------------------
const turnOver = (name, from, to, a, b) => ({
  name, frames: 21, fps: 60, base: [[0, a], [15, b], [20, b]], stance: [[0, from], [15, to], [20, to]],
  gun: [[0, [0, 0, 0, 0, 0, 0]], [7, [-0.3, 0, -0.3, 1.2, 0, 3 * Math.sign(to[1] - from[1])]], [15, [0.05, 0, 0.08, -0.4, 0, -0.5]], [20, [0, 0, 0, 0, 0, 0]]],
});

// ---- the blow with the gun: shoved out across the body, both hands on it. The hit is the server's at once, so it is out by frame 4
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [1.5, [-0.4, 0.4, 0.3, 6, 18, -8]],
    [4, [3.7, 3.1, 1.1, 18, 56, -22]],
    [6, [3.9, 3.3, 1.1, 19, 60, -24]],
    [11, [2.6, 2.6, 0.2, 11, 34, -12]],
    [18, [0, 0.2, -0.4, -1.5, 2, 4]],
    [24, [0, 0, 0.05, 0.4, 0, -0.6]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m4's sixteen, names and order kept). */
export const CLIPS = {
  0: IDLE, 1: RELOAD, 2: DRAW, 3: SHOOT, 4: LAST, 5: { ...SHOOT, name: "sshoot1" }, 6: { ...LAST, name: "sshoot2" }, 7: IDLE2,
  8: turnOver("change", [0, 0, 0], TO_RAISED, HIP, RAISED), 9: turnOver("rechange", TO_RAISED, [0, 0, 0], RAISED, HIP),
  10: raised(SHOOT, "shoot3", 0.85), 11: raised(LAST, "shoot4", 0.95), 12: raised(SHOOT, "sshoot3", 0.85), 13: raised(LAST, "sshoot4", 0.95),
  14: RELOAD2, 15: STOCK,
};
