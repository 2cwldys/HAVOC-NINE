// The HR-3 Kestrel's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_mp5k's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// A small, light gun, and nothing in its reload waits for anything else: a turn of the wrist throws the empty magazine out while the
// left hand is already at the pouch, the new one goes up in a single push, two fingers flick the cocking handle and it is done.
// Its second stance is one-handed (as the MP5K's is): the left hand is out of sight and the gun held out by the right.
import { ring } from "../../../tools/viewanim/curves.mjs";
import { lay, breath } from "../../../tools/viewanim/shapes.mjs";

const SND = (name) => `h9/kestrel/${name}.wav`;
const C = -6.15;                       // the gun's centre line (y)
const PULL = 2.1;                      // the cocking handle's way

export const gunDef = (rig) => ({
  pivot: [8.2, C, -8],
  mag: { bone: "car", centre: [16.35, C, -9.2], axis: [-0.25, 0, 0.968] },
  bolt: { bone: "ott", axis: [-1, 0, 0] },
  trigger: { bone: "grill", pivot: [11.9, C, -7.68] },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    mag: { on: "mag", m: lay([16.75, C + 0.36, -11.2], [0, -1, 0], [0.97, 0, 0.24], [0.1, -3.1, -0.02]) },
    handle: { on: "gun", m: lay([19.75, C + 1.2, -3.6], [-0.45, -0.8, -0.35], [0.7, -0.25, 0.68], [0, -3.5, -0.5]) },
    low: { on: "eye", m: lay([9, 5, -16], [0, -1, 0], [0.9, -0.1, 0.3], [0, -3, 0]) },
  },
  grips: {
    guard: null,
    mag: {
      thumb: [[0, 0, -20], [0, 0, -14], [0, 0, -16]],
      index: [[18, 0, 8], [82, 0, 0], [54, 0, 0]],
      middle: [[16, 0, 3], [86, 0, 0], [60, 0, 0]],
      ring: [[18, 0, -2], [88, 0, 0], [60, 0, 0]],
      little: [[24, 0, -8], [86, 0, 0], [58, 0, 0]],
    },
    // two fingers hooked on the handle, the rest out of the way
    flick: {
      thumb: [[0, 0, 14], [0, 0, 4], [0, 0, 0]],
      index: [[26, 0, 4], [72, 0, 0], [34, 0, 0]],
      middle: [[30, 0, 2], [76, 0, 0], [38, 0, 0]],
      ring: [[14, 0, -4], [40, 0, 0], [26, 0, 0]],
      little: [[8, 0, -14], [30, 0, 0], [22, 0, 0]],
    },
    open: {
      thumb: [[0, 0, 8], [0, 0, 0], [0, 0, -4]],
      index: [[-4, 0, 10], [16, 0, 0], [12, 0, 0]],
      middle: [[-2, 0, 3], [20, 0, 0], [16, 0, 0]],
      ring: [[2, 0, -4], [24, 0, 0], [18, 0, 0]],
      little: [[6, 0, -13], [26, 0, 0], [18, 0, 0]],
    },
  },
});

// How the gun sits: at the hip, tucked in and level; one-handed, held out ahead and tipped inwards.
const HIP = [0.3, -0.1, 0.35, 0.3, 3, -1.5];
const ONE = [2.0, 0.9, 0.9, 1.6, 3.4, -11];
const still = [0, 0, 0, 0, 0, 0];
const AWAY = [[0, { hold: "low" }]];

const IDLE = { name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]], sway: breath(0.85) };
// a gun on one hand wanders more
const IDLE2 = { name: "idleb", frames: 91, fps: 30, loops: true, base: [[0, ONE]], sway: breath(1.6), left: AWAY, fingers: [[0, "open"]] };

// ---- fire: fifteen a second, four frames each. A buzz more than a kick: short, straight, the muzzle shivering ---------------------------
const buzz = (k) => [
  [0, [-0.45 * k, 0, 0.02 * k, 0.45 * k, 0.05 * k, 0.35 * k]],
  [1, [-0.95 * k, 0.02, 0.05 * k, 1.05 * k, 0.12 * k, 0.9 * k]],
  [2.5, [-0.6 * k, 0, 0.05 * k, 0.9 * k, -0.1 * k, -0.5 * k]],
  [4, [-0.4 * k, 0, 0.02 * k, 0.45 * k, 0, -0.2 * k]],
  [7, [0.08 * k, 0, -0.03 * k, -0.25 * k, 0, 0.25 * k]],
  [11, [0, 0, 0, 0.06 * k, 0, -0.05 * k]],
  [15, still],
];
const SHOOT = { name: "shoot1", frames: 21, fps: 60, base: [[0, HIP]], gun: buzz(1), trigger: [[0, 1], [3, 1], [6, 0]], bolt: [[0, 0.35], [1, 0.8], [2, 0.6], [3.5, 0], [20, 0]] };
const one = (k) => buzz(k).map(([f, v]) => [f, [v[0], v[1], v[2] * 2, v[3] * 1.7, v[4], v[5] * 1.8]]); // nothing holds its nose down
const SHOOT2 = { ...SHOOT, name: "shoot1b", base: [[0, ONE]], gun: one(1), left: AWAY, fingers: [[0, "open"]] };

// ---- draw: flipped up from the hip, the hand on its foregrip a fifth of a second later ----------------------------------------------------
const DRAW = {
  name: "draw", frames: 31, fps: 30, base: [[0, HIP]], sounds: [[0, SND("handle")]],
  gun: [
    [0, [-3, -0.6, -8, 26, -8, -40]],
    [3, [-1.2, -0.3, -3, 18, -4, -26]],
    [6, [0.3, 0, 0.45, 5, 1, -2]],
    [9, [0.1, 0, 0.1, -1.4, 0.4, 3]],
    [13, [0, 0, -0.05, 0.4, 0, -0.8]],
    [18, still], [30, still],
  ],
  left: [[0, { hold: "low" }], [3, { hold: "low", by: [2, -2, 5] }], [6, { hold: "guard", by: [-0.4, 1.6, -0.8] }], [8, { hold: "guard" }], [30, { hold: "guard" }]],
  fingers: [[0, "open"], [6, "open"], [8.5, "guard"], [30, "guard"]],
};

// ---- the reload ---------------------------------------------------------------------------------------------------------------------------
const RELOAD = {
  name: "reload", frames: 79, fps: 35, base: [[0, HIP]],
  gun: [
    [0, still],
    [4, [-0.4, 0.1, 0.5, 5, -3, -16]],                 // wound up
    [8, [0.8, 0, 1.5, 10, 9, 30]],                     // and flicked: the magazine flies
    [12, [0.7, -0.1, 1.7, 11, 8, 20]],
    [20, [0.8, 0, 2.0, 14, 10, 20]],                   // held up, open, for the next one
    [26, [0.9, 0.1, 2.1, 15, 11, 23]],
    [32, [0.8, 0, 1.8, 13, 10, 21]],
    [37, [0.8, 0, 2.3, 12, 9, 17]],
    [44, [1, 0.4, 1.7, 8, 10, 13]],                  // tipped so the handle is on top
    [50, [0.6, 0.4, 1.6, 8, 11, 15]],
    [56, [0.4, 0.1, 0.7, 3, 4, 2]],
    [62, [0, 0, -0.08, -0.7, 0, -1.5]],
    [67, [0, 0, 0.02, 0.2, 0, 0.4]],
    [78, still],
  ],
  rings: [
    { f: ring(8, { period: 7, decay: 3 }), by: [0, 0.1, 0.1, 1.2, 0.8, 4] },          // the flick's end
    { f: ring(36, { period: 6, decay: 3.5 }), by: [-0.05, 0, 0.45, 2.2, 0, -1.6] },   // pushed home
    { f: ring(47.5, { period: 5, decay: 2.5 }), by: [-0.2, 0, 0, 0.6, 0.5, 1] },
    { f: ring(50, { period: 6, decay: 3 }), by: [0.3, 0, 0, -1.1, -0.4, -1.4] },      // the bolt home
  ],
  mag: [
    [0, {}], [7, {}], [8.5, { slide: 2.2 }], [11, { slide: 5.5, by: [0.3, 1.2, 0], turn: [-14, 0, 14] }],
    [14.5, { on: "eye", by: [0.5, 5.5, -5], turn: [-55, 0, 40] }], [17.5, { on: "eye", by: [0, 7, -14], turn: [-90, 0, 60] }],
    [19, { on: "eye", by: [-3, 6, -13], turn: [-24, 0, 6] }], [22, { on: "eye", by: [-2, 5, -9], turn: [-20, 0, 6] }],
    [30, { slide: 5.6, by: [0.3, 0.9, 0], turn: [-7, 0, 4] }], [33.5, { slide: 3.2 }], [36, {}], [78, {}],
  ],
  left: [
    [0, { hold: "guard" }], [1.5, { hold: "guard" }], [5, { hold: "guard", by: [-2, 2.4, -2.4] }], [11, { hold: "low", by: [0, 0, 1] }], [16, { hold: "low" }],
    [20, { hold: "mag" }], [37.5, { hold: "mag" }],
    [42, { hold: "handle", by: [0.6, 2.4, -0.6], turn: [0, 0, 0] }], [45, { hold: "handle" }], [47.5, { hold: "handle", by: [-PULL, 0, 0] }],
    [50, { hold: "handle", by: [-PULL - 1.6, 1.5, 0.3] }], // flicked, not let down
    [56, { hold: "guard", by: [-0.8, 1.6, 0.2] }], [60, { hold: "guard" }], [78, { hold: "guard" }],
  ],
  fingers: [[0, "guard"], [1, "guard"], [4, "open"], [16, "open"], [19, "mag"], [37, "mag"], [40, "open"], [43, "open"], [45.5, "flick"], [47.8, "flick"], [50, "open"], [56, "open"], [61, "guard"], [78, "guard"]],
  bolt: [[0, 0], [45, 0], [47.5, PULL], [48.3, PULL], [49.8, 0], [78, 0]],
  sounds: [[1, SND("handle")], [7, SND("magout")], [15, SND("pouch")], [33, SND("magin")], [45, SND("rack")]], // make_reload_sounds.py is timed on these
};
// One-handed: the same, from the gun held out and back to it, the left hand coming up only for its work.
const RELOAD2 = {
  ...RELOAD, name: "reload2", base: [[0, ONE], [9, HIP], [52, HIP], [64, ONE]],
  left: [[0, { hold: "low" }], ...RELOAD.left.slice(4, 10), [56, { hold: "low", by: [3, 1, 6] }], [62, { hold: "low" }]],
  fingers: [[0, "open"], ...RELOAD.fingers.slice(3, 11)],
};

const CHANGE = {
  name: "change", frames: 21, fps: 40, base: [[0, HIP], [11, ONE], [20, ONE]], gun: [[0, still], [5, [-0.3, 0, -0.3, 3, 0, 5]], [12, [0.2, 0, 0.1, -1, 0, -2]], [20, still]],
  left: [[0, { hold: "guard" }], [2, { hold: "guard" }], [6, { hold: "guard", by: [-2, 2.4, -3] }], [13, { hold: "low" }]], fingers: [[0, "guard"], [4, "open"]],
};
const RECHANGE = {
  name: "rechange", frames: 21, fps: 40, base: [[0, ONE], [11, HIP], [20, HIP]], gun: [[0, still], [5, [-0.3, 0, 0.2, 3, 0, 4]], [12, [0, 0, 0.1, -0.8, 0, 2]], [20, still]],
  left: [[0, { hold: "low" }], [6, { hold: "low", by: [4, -2, 6] }], [11, { hold: "guard", by: [-0.3, 1, -0.6] }], [13, { hold: "guard" }]], fingers: [[0, "open"], [10, "open"], [14, "guard"]],
};

/** By the sequence's number in the donor (v_mp5k's eleven, names and order kept). */
export const CLIPS = {
  0: IDLE, 1: RELOAD, 2: DRAW, 3: SHOOT, 4: { ...SHOOT, name: "shoot2" }, 5: CHANGE, 6: RECHANGE, 7: IDLE2,
  8: SHOOT2, 9: { ...SHOOT2, name: "shoot2b" }, 10: RELOAD2,
};
