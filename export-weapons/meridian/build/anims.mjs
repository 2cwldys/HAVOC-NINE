// The HR-11 Meridian's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m82's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Its character: a precise machine. Nothing is struck or shaken: the magazine is drawn straight down and slides straight up to a
// double click, and the bolt, which opened by itself when the magazine left, glides home by itself. The shot is one long straight
// push that settles back on the same point.
import { lay } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/meridian/${name}.wav`;
const C = -4.9; // the gun's centre line (y)

export const gunDef = (rig) => ({
  pivot: [5.8, C, -8.5],
  mag: { bone: "caric", centre: [13.4, C, -9.3], axis: unit([-0.03, 0, 1]) },
  bolt: { bone: "ottura", axis: [-1, 0, 0] },
  trigger: { bone: "Bone49", pivot: [9.1, C, -8.0] },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    mag: { on: "mag", m: lay([13.5, C + 0.1, -11.95], [0.15, 0.32, 0.93], [0.7, -0.62, 0.2], [0.1, -2.7, -0.5]) },
    low: { on: "eye", m: lay([12, 3, -16], [0, -1, 0.1], [0.9, -0.1, 0.3], [0, -3, 0]) },
  },
  grips: {
    guard: null,
    mag: {
      thumb: [[0, 30, -6], [0, 20, -4], [0, 10, 0]],
      index: [[30, 0, 6], [46, 0, 0], [30, 0, 0]],
      middle: [[32, 0, 2], [48, 0, 0], [32, 0, 0]],
      ring: [[34, 0, -2], [50, 0, 0], [34, 0, 0]],
      little: [[38, 0, -8], [50, 0, 0], [34, 0, 0]],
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

// How the gun sits when nothing happens: the donor's place, the muzzle turned in a little.
const HIP = [0.3, -0.3, 0.2, 0.3, 1.2, -1.5];

// ---- idle: one slow breath in three seconds, which is how often TS starts the idle again ----------------------------------
const breath = (size) => (f) => {
  const u = (2 * Math.PI * f) / 90;
  const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 0.9), side = Math.sin(u + 1.9);
  return [0.03 * late, 0.05 * side, 0.12 * s, 0.22 * late, 0.12 * side, 0.3 * Math.sin(u - 0.5)].map((v) => v * size);
};
const IDLE = { name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]], sway: breath(1) };

// ---- fire: one shot a second, so all of it is seen: a straight push back, the muzzle up and back on its point with one small overrun
const SHOOT = {
  name: "shoot", frames: 55, fps: 60, base: [[0, HIP]],
  gun: [
    [0, [-0.4, 0, 0.05, 0.6, 0, 0]],
    [2.5, [-2.6, 0, 0.42, 4.2, -0.4, 1.0]],
    [6, [-2.3, 0, 0.46, 4.6, -0.5, 1.2]],
    [16, [-0.75, 0, 0.12, 1.5, -0.1, 0.4]],
    [26, [0.12, 0, -0.10, -0.55, 0.05, -0.3]],
    [38, [0.0, 0, 0.02, 0.1, 0, 0.05]],
    [54, [0, 0, 0, 0, 0, 0]],
  ],
  trigger: [[0, 1], [9, 1], [16, 0]],
  bolt: [[0, 0], [1.5, 2.6], [5, 2.6], [11, 0], [54, 0]],
};
// the magazine's last round: the bolt stays open
const LAST = { ...SHOOT, name: "shoot2", bolt: [[0, 0], [1.5, 2.6], [54, 2.6]] };

// ---- draw: the long barrel swung up from the right and lowered onto its line ------------------------------------------------
const DRAW = {
  name: "draw", frames: 36, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-3, -2.5, -9.5, 24, -18, -20]],
    [5, [-1.6, -1.4, -4.6, 17, -11, -16]],
    [12, [0.1, -0.2, 0.25, 5.5, -1.5, -4]],
    [17, [0.1, 0, 0.3, 2.2, 0.2, 1.4]],
    [24, [0, 0, -0.08, -0.5, 0, -0.4]],
    [30, [0, 0, 0.01, 0.1, 0, 0]],
    [35, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(14, { period: 9, decay: 4 }), by: [0, -0.06, 0.08, 0.5, -0.2, 1.0] }],
  left: [[0, { hold: "low" }], [5, { hold: "low", by: [1.5, -1.5, 3] }], [11, { hold: "guard", by: [-0.8, 1.4, -1.8] }], [14.5, { hold: "guard" }], [35, { hold: "guard" }]],
  fingers: [[0, "open"], [10, "open"], [15, "guard"], [35, "guard"]],
};

// ---- the reload: the game waits 2.0 s --------------------------------------------------------------------------------------
const RELOAD = {
  name: "reload", frames: 69, fps: 35, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [4, [-0.2, 0, -0.4, -1.4, 0, -3]],
    [12, [0.5, -0.4, 3.2, 10.5, 7, 25]],                  // laid over, the well towards him
    [16, [0.5, -0.4, 3.1, 10, 7, 25]],
    [21, [0.4, -0.35, 3.4, 11, 7.5, 27]],               // lighter with the magazine gone
    [27, [0.3, -0.5, 2.4, 8, 6.5, 21]],
    [34, [0.4, -0.35, 3.4, 11, 7.5, 26]],             // turned to meet the new one
    [42, [0.4, -0.4, 3.2, 10.5, 7, 25]],
    [47, [0.4, -0.35, 2.6, 9, 5.5, 19]],
    [55, [0.1, -0.1, 0.8, 2.6, 1, 3]],
    [61, [0, 0, -0.08, -0.4, -0.1, -0.8]],
    [68, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(14, { period: 9, decay: 4.5 }), by: [0, 0, -0.22, -1.0, 0, 0.8] },  // drawn down
    { f: ring(42, { period: 8, decay: 4 }), by: [0, 0, 0.32, 1.3, 0, -1.2] },     // the double click
    { f: ring(48, { period: 7, decay: 3.5 }), by: [0.35, 0, 0, -0.5, 0, 0.7] },   // the bolt home
  ],
  mag: [
    [0, {}], [14, {}], [18, { slide: 4.6 }], [20.5, { slide: 6.2, by: [0, 0.9, 0], turn: [-4, 0, 5] }],
    [25, { on: "eye", by: [-2, 4.5, -9], turn: [-18, 0, 6] }], [28, { on: "eye", by: [-2, 4.5, -9], turn: [-18, 0, 6] }],
    [33.5, { slide: 4.8, by: [0.1, 1.4, 0], turn: [-7, 0, 7] }],
    [38, { slide: 2.3 }], [42, { slide: 0 }], [68, {}],
  ],
  left: [
    [0, { hold: "guard" }], [3.5, { hold: "guard" }],
    [9.5, { hold: "mag", by: [-0.3, 1.5, -0.8] }], [12, { hold: "mag" }], [44, { hold: "mag" }],
    [49.5, { hold: "guard", by: [-1.4, 1.7, -1.6] }], [54.5, { hold: "guard" }], [68, { hold: "guard" }],
  ],
  fingers: [[0, "guard"], [3, "guard"], [7, "open"], [9.5, "open"], [12.5, "mag"], [43, "mag"], [46, "open"], [50.5, "open"], [55.5, "guard"], [68, "guard"]],
  sounds: [[1, SND("handle")], [13, SND("magout")], [23, SND("pouch")], [37, SND("magin")], [44, SND("bolt")]], // make_reload_sounds.py is timed on these
  bolt: [[0, 0], [15, 0], [17, 2.6], [44.5, 2.6], [48, 0], [68, 0]],
};

// ---- the blow with the gun: a straight thrust of the receiver across the body, out by frame 4 (the server's hit is at once) ------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [1.5, [-0.5, 0.2, 0.2, 4, 12, -6]],
    [4, [4.6, 2.6, 1.4, 14, 44, -18]],
    [6, [4.9, 2.8, 1.5, 15, 47, -20]],
    [12, [2.4, 1.6, 0.1, 6, 22, -8]],
    [19, [0, 0.1, -0.35, -1.2, 1, 3]],
    [25, [0, 0, 0.05, 0.3, 0, -0.4]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m82's six, names and order kept). */
export const CLIPS = { 0: IDLE, 1: RELOAD, 2: DRAW, 3: SHOOT, 4: LAST, 5: STOCK };
