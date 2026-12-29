// The KV-12 Mauler's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m60's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Its character: a welded brute, worked by blows. The cover is thrown open, the belt ripped out, the old box let fall, the new one
// swung in and hit home, the cover slammed and hit once more. The ammunition box is the "mag" (it rides on the belt's last bone,
// source/model_mauler.py) and the belt's other six rounds ride on it: they lie in the feed, or hang over the box's chute.
import { lay } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/mauler/${name}.wav`;
const C = -2.86; // the gun's centre line (y)
const BOX = [9.7, C, -6.9];

// ---- the belt [y, z]: where each round lies (source/model_mauler.py's ROUNDS), where it hangs when its box is off the gun, and the
// place the one before it has, which it takes while a shot feeds it --------------------------------------------------------------
const FED = [[-2.22, -2.59], [-1.94, -2.83], [-1.65, -3.01], [-1.45, -3.29], [-1.37, -3.64], [-1.345, -4.00]];
const HUNG = [[-0.72, -5.86], [-0.70, -5.50], [-0.72, -5.14], [-0.76, -4.78], [-0.88, -4.42], [-1.12, -4.16]];
const NEXT = [[-2.6, -2.62], ...FED.slice(0, 5)];
const ROUNDS = [1, 2, 3, 4, 5, 6];
const away = (k, to) => ({ by: [0, to[k][0] - FED[k][0], to[k][1] - FED[k][1]] });
/** The belt's keys: [[frame, "fed" | "hung" | "over"]], each round a little after the one before it. */
const beltOf = (keys, lag = 0.45) => Object.fromEntries(ROUNDS.map((n, k) => [`r${n}`, keys.map(([f, how]) => {
  const at = f === 0 ? 0 : f + k * lag;
  if (how === "fed") return [at, {}];
  if (how === "hung") return [at, away(k, HUNG)];
  return [at, { by: [0, 0.75 * (HUNG[k][0] - FED[k][0]) + 0.6 - k * 0.06, (5 - k) * 0.2 + (HUNG[k][1] - FED[k][1]) * 0.1] }]; // flung over the feed's side
})]));

export const gunDef = (rig) => ({
  pivot: [4.0, C, -5.6],
  mag: { bone: "bullet7", centre: BOX, axis: unit([0, 0, 1]) },
  trigger: { bone: "trigg", pivot: [5.4, -2.74, -4.8] },
  parts: {
    cover: { bone: "cover", pivot: [8.3, C, -2.42] },
    ...Object.fromEntries(ROUNDS.map((n, k) => [`r${n}`, { bone: `bullet${n}`, pivot: [6.4, FED[k][0], FED[k][1]], on: "mag" }])),
  },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    // the fingers hooked over the cover's back edge
    lift: { on: "cover", m: lay([5.0, C + 0.25, -2.35], [0.62, -0.1, -0.78], [0.6, -0.8, 0.05], [0, -4.2, -0.9]) },
    // the hand, or the fist, on its top
    top: { on: "cover", m: lay([6.2, C + 0.2, -2.0], [0.1, 0, -1], [0.62, -0.78, 0], [0, -3.4, -0.95]) },
    // the belt's end in the hand
    belt: { on: "r1", m: lay([6.0, C + 0.95, -2.5], [0.1, -0.45, -0.9], [0.4, -0.88, 0.25], [-0.3, -4.3, -1.3]) },
    // the box slung in the palm, its foot on it
    box: { on: "mag", m: lay([9.5, C + 0.45, -8.95], [0.05, -0.25, 0.97], [0.75, -0.62, 0.0], [0.1, -2.9, -0.5]) },
    // the heel of the hand under it, to hit it
    heel: { on: "mag", m: lay([9.5, C + 0.5, -8.95], [0.05, -0.12, 0.99], [0.78, -0.6, 0.1], [0.05, -1.9, -0.55]) },
    low: { on: "eye", m: lay([12, 4, -16], [0, -1, 0.1], [0.9, -0.1, 0.3], [0, -3, 0]) },
  },
  grips: {
    guard: null,
    open: {
      thumb: [[0, 0, 4], [0, 0, 0], [0, 0, -4]],
      index: [[-2, 0, 10], [18, 0, 0], [14, 0, 0]],
      middle: [[0, 0, 4], [22, 0, 0], [16, 0, 0]],
      ring: [[4, 0, -4], [26, 0, 0], [18, 0, 0]],
      little: [[8, 0, -12], [28, 0, 0], [20, 0, 0]],
    },
    hook: {
      thumb: [[0, 0, -2], [0, 0, 6], [0, 0, 4]],
      index: [[18, 0, 6], [48, 0, 0], [36, 0, 0]],
      middle: [[18, 0, 2], [52, 0, 0], [38, 0, 0]],
      ring: [[20, 0, -2], [54, 0, 0], [38, 0, 0]],
      little: [[24, 0, -8], [54, 0, 0], [38, 0, 0]],
    },
    pinch: {
      thumb: [[0, 0, 8], [0, 0, 12], [0, 0, 8]],
      index: [[28, 0, 4], [38, 0, 0], [24, 0, 0]],
      middle: [[30, 0, 0], [40, 0, 0], [26, 0, 0]],
      ring: [[34, 0, -2], [44, 0, 0], [28, 0, 0]],
      little: [[40, 0, -8], [46, 0, 0], [30, 0, 0]],
    },
    cradle: {
      thumb: [[0, 0, -8], [0, 0, 0], [0, 0, 4]],
      index: [[8, 0, 6], [30, 0, 0], [26, 0, 0]],
      middle: [[8, 0, 2], [32, 0, 0], [28, 0, 0]],
      ring: [[10, 0, -3], [34, 0, 0], [28, 0, 0]],
      little: [[14, 0, -10], [34, 0, 0], [28, 0, 0]],
    },
    flat: {
      thumb: [[0, 0, -6], [0, 0, 0], [0, 0, 0]],
      index: [[-4, 0, 6], [10, 0, 0], [8, 0, 0]],
      middle: [[-4, 0, 1], [10, 0, 0], [8, 0, 0]],
      ring: [[-2, 0, -4], [12, 0, 0], [10, 0, 0]],
      little: [[0, 0, -10], [14, 0, 0], [12, 0, 0]],
    },
    fist: {
      thumb: [[0, 10, 6], [0, 0, 20], [0, 0, 24]],
      index: [[52, 0, 0], [84, 0, 0], [58, 0, 0]],
      middle: [[54, 0, 0], [86, 0, 0], [58, 0, 0]],
      ring: [[56, 0, 0], [86, 0, 0], [58, 0, 0]],
      little: [[58, 0, 0], [84, 0, 0], [56, 0, 0]],
    },
  },
});

const HIP = [0.55, -0.25, -0.05, -0.4, 1.0, -2.5];

const IDLE = {
  name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]],
  sway: (f) => {
    const u = (2 * Math.PI * f) / 90;
    const s = Math.sin(u) - 0.2 * Math.sin(2 * u), late = Math.sin(u - 1.3), side = Math.sin(u + 1.9);
    return [0.05 * late, 0.09 * side, 0.2 * s, 0.45 * late, 0.25 * side, 0.65 * Math.sin(u - 0.5)];
  },
};

// ---- fire: 0.12 s to the next shot, which starts this again at frame 7.2: it bucks, sideways too, and never quite comes back. The belt
// moves up by one round, and is put back a round lower between two frames, where it looks the same ---------------------------------
const feed = Object.fromEntries(ROUNDS.map((n, k) => [`r${n}`, [[0, {}], [0.6, {}], [5.4, away(k, NEXT)], [6, away(k, NEXT)], [7, {}]]]));
const shot = (name) => ({
  name, frames: 43, fps: 60, base: [[0, HIP]],
  gun: [
    [0, [-0.25, 0, 0.1, 1.0, 0.1, 1.2]],
    [1.5, [-0.42, 0.12, 0.34, 3.4, -0.8, 4.2]],
    [3.4, [-0.35, -0.04, 0.26, 2.6, 0.5, 0.6]],
    [7.2, [-0.2, 0, 0.08, 0.8, 0.1, 1.0]],
    [13, [0.12, 0, -0.12, -0.9, 0.1, -0.9]],
    [21, [0, 0, 0.02, 0.15, 0, 0.2]],
    [42, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(0.5, { period: 6, decay: 3.5 }), by: [0, 0.03, 0.05, 0, 0.2, 0.9] }],
  parts: { ...feed, cover: [[0, {}], [1.3, { turn: [-1.6, 0, 0] }], [3.2, {}], [4.4, { turn: [-0.6, 0, 0] }], [5.6, {}]] },
  trigger: [[0, 1], [8, 1], [11, 0]],
});

const DRAW = {
  name: "draw", frames: 38, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-3, -2.5, -10.5, 24, -18, 20]],
    [6, [0.2, -1.2, -5.2, 20, -8, 14]],
    [13, [1.0, -0.1, 0.5, 7.5, 0, 4]],
    [19, [0.35, 0, -0.65, -3.0, 0.4, -3]],
    [26, [0, 0, 0.14, 0.7, 0, 0.7]],
    [32, [0, 0, -0.02, -0.1, 0, 0]],
    [37, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(16, { period: 9, decay: 4 }), by: [0, -0.14, -0.26, -1.4, -0.4, 2.4] }],
  left: [[0, { hold: "low" }], [6, { hold: "low", by: [1.5, -1.5, 3] }], [13, { hold: "guard", by: [-0.4, 1.3, -2.4] }], [16, { hold: "guard" }], [37, { hold: "guard" }]],
  fingers: [[0, "open"], [12, "open"], [16.5, "guard"], [37, "guard"]],
};

// ---- the reload: the game waits 3.0 s -----------------------------------------------------------------------------------------
const OPEN = { turn: [-112, 0, 0] };
const RELOAD = {
  name: "reload", frames: 105, fps: 35, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [4, [-0.2, 0, -0.7, -3, 0, -4]],
    [11, [4.0, 0, -0.5, 8.5, 5, 8]],                      // shoved out, its tail down out of the picture
    [17, [4.2, 0, -1.3, 7.5, 5, 9]],
    [23, [4.0, -0.1, 0.3, 10.5, 6, 13]],
    [30, [3.9, -0.45, 0.8, 16.5, 7.5, 23]],               // the box towards him
    [37, [3.9, -0.6, 1.1, 18.0, 7.5, 26]],               // lighter without it
    [46, [3.8, -0.4, 0.6, 14, 9, 21]],
    [54, [3.9, -0.5, 0.8, 16.5, 7.5, 23]],
    [59, [3.9, -0.5, 0.8, 16.5, 7.5, 22]],
    [66, [4.1, 0, 0.2, 9.5, 5.5, 11]],                   // back for the belt
    [75, [4.2, 0, -1.3, 8, 5, 9]],
    [80, [4.0, 0, -1.4, 5, 4.5, 6]],
    [86, [3.6, 0, -1.3, 5, 4, 5]],
    [94, [0.9, 0, -0.1, 1.0, 0.6, 0.5]],
    [99, [-0.05, 0, -0.12, -0.6, 0, -0.6]],
    [104, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(17, { period: 8, decay: 4.5 }), by: [0.2, 0, -0.2, -1.8, 0, 1.4] },    // the cover thrown against its stop
    { f: ring(22, { period: 6, decay: 3 }), by: [0, 0.2, 0.1, 0.6, 0.8, -2.0] },     // the belt ripped out
    { f: ring(33, { period: 9, decay: 4.5 }), by: [0, 0, 0.35, 1.6, 0, -1.6] },      // the box off, the gun springs up
    { f: ring(54, { period: 7, decay: 4 }), by: [0, 0, 0.45, 2.0, 0, -1.8] },        // the new one on its hook
    { f: ring(60, { period: 8, decay: 4.5 }), by: [0, 0, 0.85, 3.6, 0, -2.8] },      // hit home
    { f: ring(79, { period: 8, decay: 4.5 }), by: [0, 0, -0.7, -2.6, 0, 1.6] },      // the cover slammed
    { f: ring(85, { period: 7, decay: 4 }), by: [0, 0, -0.55, -2.2, 0, 1.8] },       // and hit
  ],
  mag: [
    [0, {}], [32.5, {}], [35, { slide: 1.8, turn: [6, 0, 0] }], [38, { slide: 6.0, by: [-0.4, 0.8, 0], turn: [24, 0, 14] }],
    [41, { on: "eye", by: [-0.5, 3, -11], turn: [50, 10, 40] }], [44, { on: "eye", by: [1, 4, -11], turn: [-24, 0, 12] }], [45, { on: "eye", by: [1, 4, -11], turn: [-24, 0, 12] }],
    [51, { slide: 3.6, by: [0.3, 1.2, 0], turn: [-14, 0, 9] }], [54, { slide: 0.8, by: [0.1, 0, 0], turn: [-7, 0, 0] }], [57.5, { slide: 0.8, by: [0.1, 0, 0], turn: [-7, 0, 0] }],
    [60, { slide: 0 }], [104, {}],
  ],
  parts: {
    cover: [[0, {}], [12, {}], [17, OPEN], [75, OPEN], [79, {}], [104, {}]],
    ...beltOf([[0, "fed"], [21, "fed"], [23.5, "over"], [26.5, "hung"], [67, "hung"], [70, "over"], [72.5, "fed"], [104, "fed"]]),
  },
  left: [
    [0, { hold: "guard" }], [2.5, { hold: "guard" }],
    [9, { hold: "lift", by: [0.2, 1.4, -0.2] }], [11, { hold: "lift" }], [13.8, { hold: "lift" }],
    [20.5, { hold: "belt" }], [25, { hold: "belt" }],
    [31, { hold: "heel", by: [0.8, 0.6, -0.4] }], [33.5, { hold: "heel", by: [0.6, 0.4, -0.2] }],      // the catch pulled, the box let go
    [37.5, { hold: "low", by: [1, 0.5, 5] }], [42, { hold: "low", by: [0, 1, 1] }],
    [45, { hold: "box" }], [54, { hold: "box" }], [57.2, { hold: "heel", by: [0, 0.8, -2.6] }], [59.6, { hold: "heel" }], [61, { hold: "heel" }],
    [66, { hold: "belt" }], [72.5, { hold: "belt" }],
    [75.5, { hold: "lift" }], [77, { hold: "lift" }], [79, { hold: "top" }], [80, { hold: "top" }],
    [82.5, { hold: "top", by: [0, 0.3, 1.9] }], [85, { hold: "top" }], [86.5, { hold: "top" }],
    [92, { hold: "guard", by: [-0.6, 1.5, -1.6] }], [95.5, { hold: "guard" }], [104, { hold: "guard" }],
  ],
  fingers: [
    [0, "guard"], [2, "guard"], [6, "open"], [9, "open"], [11, "hook"], [13.5, "hook"], [16, "open"], [18.5, "open"], [21, "pinch"], [25, "pinch"], [27, "open"],
    [34, "open"], [43, "open"], [45, "cradle"], [54, "cradle"], [56, "flat"], [61, "flat"], [63, "open"], [64.5, "open"], [66.5, "pinch"], [72, "pinch"], [73.5, "open"],
    [75.5, "hook"], [77, "hook"], [79, "flat"], [80, "flat"], [82.5, "fist"], [86.5, "fist"], [89.5, "open"], [92.5, "open"], [96.5, "guard"], [104, "guard"],
  ],
  sounds: [[1, SND("handle")], [11, SND("open")], [21, SND("belt")], [32, SND("boxout")], [43, SND("pouch")], [53, SND("boxin")], [67, SND("belt")], [75, SND("close")]], // make_reload_sounds.py is timed on these
};

// ---- the blow with the gun, out by frame 4 (the server's hit is at once) ------------------------------------------------------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [1.5, [0.4, 0.2, 0.0, 5, 13, -5]],
    [4, [4.9, 2.4, 1.0, 10, 46, -24]],
    [6.5, [4.6, 2.8, 0.9, 9, 50, -27]],
    [13, [2.4, 1.5, -0.6, 1, 24, -9]],
    [20, [0, 0.1, -0.65, -2.4, 1, 4]],
    [26, [0, 0, 0.1, 0.6, 0, -0.6]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m60's six, names and order kept). */
export const CLIPS = { 0: IDLE, 1: DRAW, 2: shot("shoot"), 3: shot("shoot2"), 4: RELOAD, 5: STOCK };
