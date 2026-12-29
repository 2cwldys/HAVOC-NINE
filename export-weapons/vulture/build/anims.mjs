// The KV-50 Vulture's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m82's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Its character: a heavy, salvaged brute, worked by force. The shot throws the whole gun, and the right hand works the bolt before
// the next one (the game waits 1.4 s). In the reload the magazine is wrenched out by its front and thrown away, the new one is hooked
// in by its front and heaved home, and the bolt is worked again.
import { lay } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/vulture/${name}.wav`;
const C = -4.86; // the gun's centre line (y)

export const gunDef = (rig) => ({
  pivot: [5.8, C, -8.5],
  mag: { bone: "caric", centre: [13.6, C, -9.4], axis: unit([-0.01, 0, 1]) },
  trigger: { bone: "Bone49", pivot: [9.1, C, -8.0] },
  parts: { bolt: { bone: "ottura", pivot: [7.3, C, -4.55] } },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    // the palm on the magazine's front, the fingers round its far side: a hold to wrench with
    mag: { on: "mag", m: lay([15.75, C + 0.35, -10.5], [-0.97, 0.05, 0.2], [0.02, -0.94, 0.34], [0.1, -2.9, -0.3]) },
    low: { on: "eye", m: lay([12, 4, -16], [0, -1, 0.1], [0.9, -0.1, 0.3], [0, -3, 0]) },
    // the right palm behind the bolt's brass ball, the fingers over it
    knob: { on: "bolt", m: lay([7.25, -6.95, -5.35], [0.42, 0.75, -0.4], [0.66, 0.1, 0.74], [0.25, -3.3, -1.35]) },
  },
  grips: {
    guard: null,
    mag: {
      thumb: [[0, 10, -4], [0, 0, -6], [0, 0, -6]],
      index: [[14, 0, 6], [66, 0, 0], [44, 0, 0]],
      middle: [[14, 0, 2], [70, 0, 0], [48, 0, 0]],
      ring: [[15, 0, -2], [72, 0, 0], [48, 0, 0]],
      little: [[20, 0, -8], [72, 0, 0], [46, 0, 0]],
    },
    open: {
      thumb: [[0, 0, 6], [0, 0, 0], [0, 0, -4]],
      index: [[-4, 0, 12], [18, 0, 0], [14, 0, 0]],
      middle: [[-2, 0, 4], [22, 0, 0], [18, 0, 0]],
      ring: [[2, 0, -4], [26, 0, 0], [20, 0, 0]],
      little: [[6, 0, -14], [28, 0, 0], [20, 0, 0]],
    },
    reach: { // the right hand between the grip and the bolt
      thumb: [[0, 0, 0], [0, 0, 0], [0, 0, 0]],
      index: [[6, 0, -6], [30, 0, 0], [20, 0, 0]],
      middle: [[8, 0, -2], [34, 0, 0], [24, 0, 0]],
      ring: [[10, 0, 2], [36, 0, 0], [26, 0, 0]],
      little: [[14, 0, 8], [36, 0, 0], [26, 0, 0]],
    },
    knob: {
      thumb: [[0, 0, 14], [0, 0, 16], [0, 0, 14]],
      index: [[34, 0, -2], [62, 0, 0], [40, 0, 0]],
      middle: [[36, 0, 0], [66, 0, 0], [44, 0, 0]],
      ring: [[38, 0, 2], [68, 0, 0], [46, 0, 0]],
      little: [[42, 0, 6], [66, 0, 0], [46, 0, 0]],
    },
  },
});

// How the gun sits when nothing happens: the donor's place, canted, its nose a little heavy.
const HIP = [0.3, -0.3, 0.1, 0.1, 1.2, -3];

// ---- idle: a heavy breath in three seconds, which is how often TS starts the idle again: the long barrel lags behind the hands ---
const IDLE = {
  name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]],
  sway: (f) => {
    const u = (2 * Math.PI * f) / 90;
    const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 1.2), side = Math.sin(u + 1.9);
    return [0.04 * late, 0.07 * side, 0.17 * s, 0.42 * late, 0.2 * side, 0.5 * Math.sin(u - 0.5)];
  },
};

/** The bolt worked from frame `a` (the hand on the ball): lifted, hauled back, shoved home, let down; the hand and the gun with it. */
const BACK = 3.1, LIFT = -38;
const boltFrom = (a) => [[a, {}], [a + 1.5, { turn: [0, 0, LIFT] }], [a + 4.5, { by: [-BACK, 0, 0], turn: [0, 0, LIFT] }], [a + 5.5, { by: [-BACK, 0, 0], turn: [0, 0, LIFT] }], [a + 8.5, { turn: [0, 0, LIFT] }], [a + 10, {}]];
const handFrom = (a) => [
  [a - 5, { hold: "grip" }], [a - 2, { hold: "knob", by: [-1.6, -0.9, -0.8] }], [a, { hold: "knob" }], [a + 10, { hold: "knob" }],
  [a + 13, { hold: "grip", by: [-0.3, -1.4, 0.9] }], [a + 16, { hold: "grip" }],
];
const fingersFrom = (a) => [[a - 5, null], [a - 3, "reach"], [a - 1.5, "reach"], [a + 0.5, "knob"], [a + 9.5, "knob"], [a + 12, "reach"], [a + 16.5, null]];
const boltRings = (a) => [
  { f: ring(a + 0.5, { period: 6, decay: 3 }), by: [0, 0.05, 0.12, 0.5, 0, 1.6] },
  { f: ring(a + 4, { period: 8, decay: 4 }), by: [-0.5, 0, 0, 1.4, 0.3, -1.4] },   // against its stop
  { f: ring(a + 8, { period: 8, decay: 4 }), by: [0.6, 0, -0.1, -1.6, -0.3, 1.2] }, // shoved home
];

// ---- fire: one shot in 1.4 s (49 frames of 35): thrown back and up, it falls heavily; the bolt; and it is on its line again ---------
const thrown = [
  [0, [-0.7, 0, 0.3, 2.4, 0, 0.8]],
  [1.6, [-1.6, -0.1, 1.5, 9.5, -1.6, 6]],
  [4, [-1.45, -0.1, 1.5, 9.2, -1.8, 6.5]],
  [9, [-0.5, 0, 0.1, 2.4, -0.6, 1]],
];
const SHOOT = {
  name: "shoot", frames: 49, fps: 35, base: [[0, HIP]], sounds: [[13, SND("bolt")]],
  gun: [
    ...thrown,
    [13.5, [3.9, 1.1, 0.4, -1.6, 1.5, -13]],            // brought over to the left, the bolt up towards the hand
    [23, [4.0, 1.1, 0.55, -1.2, 1.5, -13]],
    [29, [1.1, 0.3, 0.2, -0.9, 0.4, -4]],
    [36, [0, 0, -0.12, -0.5, 0, 0.8]],
    [43, [0, 0, 0.02, 0.1, 0, 0]],
    [48, [0, 0, 0, 0, 0, 0]],
  ],
  rings: boltRings(14),
  trigger: [[0, 1], [7, 1], [10, 0]],
  parts: { bolt: [[0, {}], ...boltFrom(14)] },
  right: [[0, { hold: "grip" }], ...handFrom(14), [48, { hold: "grip" }]],
  rightFingers: [[0, null], ...fingersFrom(14), [48, null]],
};
// the magazine's last round: nothing to work the bolt for, the reload does it
const LAST = {
  name: "shoot2", frames: 49, fps: 35, base: [[0, HIP]], trigger: SHOOT.trigger,
  gun: [...thrown, [15, [0.15, 0, -0.35, -1.6, 0.1, -1.6]], [23, [0, 0, 0.06, 0.3, 0, 0.3]], [32, [0, 0, 0, 0, 0, 0]], [48, [0, 0, 0, 0, 0, 0]]],
};

// ---- draw: hauled up by the grip, the barrel overshooting, caught by the left hand -------------------------------------------
const DRAW = {
  name: "draw", frames: 37, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-3, -2.5, -10, 24, -18, 18]],
    [6, [-1.4, -1.2, -4.4, 20, -9, 12]],
    [13, [0.2, 0, 0.7, 9.5, 0, 3]],
    [19, [0.1, 0, -0.5, -3, 0.3, -2.5]],
    [26, [0, 0, 0.12, 0.6, 0, 0.6]],
    [31, [0, 0, -0.02, -0.1, 0, 0]],
    [36, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(16, { period: 9, decay: 4 }), by: [0, -0.12, -0.2, -1.2, -0.4, 2.0] }],
  left: [[0, { hold: "low" }], [6, { hold: "low", by: [1.5, -1.5, 3] }], [13, { hold: "guard", by: [-0.4, 1.4, -2.2] }], [16, { hold: "guard" }], [36, { hold: "guard" }]],
  fingers: [[0, "open"], [12, "open"], [16.5, "guard"], [36, "guard"]],
};

// ---- the reload: the game waits 2.0 s ---------------------------------------------------------------------------------------
const B = 43; // the hand on the bolt's ball
const RELOAD = {
  name: "reload", frames: 69, fps: 35, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [3, [-0.3, 0, -0.6, -2.4, 0, -4]],
    [10, [0.4, -0.3, 2.9, 11, 7, 23]],                  // heaved up and over
    [13.5, [0.5, -0.2, 2.3, 5.5, 6, 17]],               // dragged down by the wrench
    [17, [0.3, -0.5, 3.4, 13.5, 8.5, 28]],              // it comes free: the gun jumps
    [23, [0.2, -0.6, 2.2, 8, 7, 19]],
    [30, [0.4, -0.3, 3.1, 11, 8, 25]],                  // turned to meet the new one
    [34, [0.4, -0.3, 2.8, 8.5, 7.5, 24]],
    [38, [0.5, -0.2, 3.3, 12, 6.5, 17]],                // heaved home
    [40.5, [3.0, 0.2, 1.9, 7.5, 5, 3]],                 // out first: rolled where it was, the near plane would cut the stock open
    [43, [3.8, 1.0, 1.2, 1.5, 3, -11]],                    // rolled the other way, the bolt up towards the hand
    [52, [4.0, 1.1, 0.8, -0.6, 2, -13]],
    [58, [1.1, 0.3, 0.3, -0.9, 0.5, -4]],
    [63, [0, 0, -0.12, -0.5, 0, 0.7]],
    [68, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(9, { period: 6, decay: 3 }), by: [0, -0.1, 0.1, 0.6, -0.4, 1.4] },    // the hand clapped on the magazine
    { f: ring(15, { period: 7, decay: 4 }), by: [0.2, 0.1, 0.2, 1.6, 0.8, -2.2] },
    { f: ring(33, { period: 6, decay: 3 }), by: [0, 0, 0.15, -1.2, 0, 1.0] },       // hooked
    { f: ring(37, { period: 8, decay: 4.5 }), by: [-0.1, 0, 0.75, 3.4, 0, -3.0] },  // home
    ...boltRings(B),
  ],
  mag: [
    [0, {}], [11, {}], [13.5, { slide: 0.5, by: [0.3, 0, 0], turn: [13, 0, 0] }], [15, { slide: 2.2, by: [0.6, 0.3, 0], turn: [15, 0, 0] }],
    [17, { slide: 4.6, by: [0.8, 1.6, 0], turn: [10, 0, 10] }],
    [19.5, { on: "eye", by: [0.5, 8, -3.5], turn: [-30, 20, 40] }], [22, { on: "eye", by: [-1, 13, -13], turn: [-80, 30, 70] }],
    [23, { on: "eye", by: [-2, 7, -14], turn: [-20, 0, 8] }], [25, { on: "eye", by: [-2, 5.5, -10], turn: [-20, 0, 8] }],
    [30.5, { slide: 5.0, by: [0.9, 1.1, 0], turn: [16, 0, 7] }], [33, { slide: 2.0, by: [0.45, 0.1, 0], turn: [16, 0, 0] }], [34.5, { slide: 1.4, by: [0.4, 0, 0], turn: [15, 0, 0] }],
    [37, { slide: 0 }], [68, {}],
  ],
  left: [
    [0, { hold: "guard" }], [2.5, { hold: "guard" }],
    [7, { hold: "mag", by: [1.6, 1.8, -0.4] }], [9, { hold: "mag" }], [17, { hold: "mag" }],
    [20.5, { hold: "low", by: [1, 2.5, 4] }], [23.5, { hold: "low", by: [0, 2, 0] }],
    [26, { hold: "mag" }], [38, { hold: "mag" }],
    [41, { hold: "guard", by: [-0.6, 1.8, -1.8] }], [44.5, { hold: "guard" }], [68, { hold: "guard" }],
  ],
  fingers: [[0, "guard"], [2, "guard"], [5.5, "open"], [7.5, "open"], [9.5, "mag"], [16.5, "mag"], [18.5, "open"], [24, "open"], [26.5, "mag"], [37.5, "mag"], [40, "open"], [42, "open"], [45.5, "guard"], [68, "guard"]],
  sounds: [[1, SND("handle")], [9, SND("magout")], [22, SND("pouch")], [32, SND("magin")], [B - 1, SND("bolt")]], // make_reload_sounds.py is timed on these
  parts: { bolt: [[0, {}], ...boltFrom(B)] },
  right: [[0, { hold: "grip" }], ...handFrom(B), [68, { hold: "grip" }]],
  rightFingers: [[0, null], ...fingersFrom(B), [68, null]],
};

// ---- the blow with the gun: its whole weight swung across, out by frame 4 (the server's hit is at once) ------------------------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [1.5, [-0.6, 0.2, 0.4, 6, 14, -4]],
    [4, [4.8, 3.0, 1.2, 10, 50, -26]],
    [6.5, [5.2, 3.3, 1.1, 9, 54, -29]],
    [13, [2.6, 1.8, -0.5, 1, 26, -10]],
    [20, [0, 0.1, -0.6, -2.2, 1, 4]],
    [26, [0, 0, 0.08, 0.5, 0, -0.6]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m82's six, names and order kept). */
export const CLIPS = { 0: IDLE, 1: RELOAD, 2: DRAW, 3: SHOOT, 4: LAST, 5: STOCK };
