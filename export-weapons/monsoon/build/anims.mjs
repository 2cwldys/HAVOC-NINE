// The HR-9 Monsoon's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m60's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Its character: a heavy gun with everything in its place. The ammunition box is the "mag" (it rides on the belt's last bone,
// source/model_monsoon.py) and the belt's other six rounds ride on it: they lie in the feed, or hang over the box's side.
import { lay } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/monsoon/${name}.wav`;
const C = -2.85; // the gun's centre line (y)
const BOX = [9.6, C, -6.6];

// ---- the belt: where each round lies (source/model_monsoon.py's cartridge), where it hangs when its box is off the gun, and the
// place the one before it has, which it takes while a shot feeds it --------------------------------------------------------------
const FED = [[0.30, -2.72], [0.62, -2.82], [0.86, -3.05], [0.96, -3.36], [0.98, -3.70], [0.98, -4.04]];
const HUNG = [[1.40, -6.18], [1.42, -5.84], [1.42, -5.50], [1.42, -5.16], [1.40, -4.82], [1.26, -4.50]];
const NEXT = [[0.02, -2.78], ...FED.slice(0, 5)];
const ROUNDS = [1, 2, 3, 4, 5, 6];
const away = (k, to, more = [0, 0]) => ({ by: [0, to[k][0] - FED[k][0] + more[0], to[k][1] - FED[k][1] + more[1]] });
/** The belt's keys: [[frame, "fed" | "hung" | "over"]], each round a little after the one before it. */
const beltOf = (keys, lag = 0.5) => Object.fromEntries(ROUNDS.map((n, k) => [`r${n}`, keys.map(([f, how]) => {
  const at = f === 0 ? 0 : f + k * lag;
  if (how === "fed") return [at, {}];
  if (how === "hung") return [at, away(k, HUNG)];
  return [at, { by: [0, 0.75 * (HUNG[k][0] - FED[k][0]) + 0.5 - k * 0.05, (5 - k) * 0.12 + (HUNG[k][1] - FED[k][1]) * 0.12] }]; // lifted over the feed's side
})]));

export const gunDef = (rig) => ({
  pivot: [4.0, C, -5.6],
  mag: { bone: "bullet7", centre: BOX, axis: unit([0, 0, 1]) },
  trigger: { bone: "trigg", pivot: [5.4, C, -4.7] },
  parts: {
    cover: { bone: "cover", pivot: [8.35, C, -2.45] },
    ...Object.fromEntries(ROUNDS.map((n, k) => [`r${n}`, { bone: `bullet${n}`, pivot: [7.2, C + FED[k][0], FED[k][1]], on: "mag" }])),
  },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    // the fingers hooked over the cover's back edge
    lift: { on: "cover", m: lay([5.0, C + 0.25, -2.35], [0.62, -0.1, -0.78], [0.6, -0.8, 0.05], [0, -4.2, -0.9]) },
    // the palm flat on its top
    top: { on: "cover", m: lay([6.6, C + 0.2, -1.95], [0, 0, -1], [0.62, -0.78, 0], [0, -2.9, -0.55]) },
    // the belt's end between the thumb and the fingers
    belt: { on: "r1", m: lay([6.9, C + 0.35, -2.7], [0.1, -0.45, -0.9], [0.4, -0.88, 0.25], [-0.3, -4.5, -1.35]) },
    // the box carried in the palm, its foot on it
    box: { on: "mag", m: lay([9.3, C + 0.35, -8.6], [0.05, -0.25, 0.97], [0.75, -0.62, 0.0], [0.1, -2.9, -0.5]) },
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
  },
});

// a little ahead of the donor's place: the kick must not bring the cover's tail nearer than 4 units, where the near plane cuts it open
const HIP = [0.5, -0.15, 0, -0.2, 0.8, -1.5];

const IDLE = {
  name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]],
  sway: (f) => {
    const u = (2 * Math.PI * f) / 90;
    const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 1.2), side = Math.sin(u + 1.9);
    return [0.04 * late, 0.07 * side, 0.17 * s, 0.35 * late, 0.2 * side, 0.45 * Math.sin(u - 0.5)];
  },
};

// ---- fire: 0.092 s to the next shot, which starts this again at frame 5.5: a short hard shove that is half given back by then. The belt
// moves up by one round, and is put back a round lower between two frames, where it looks the same ---------------------------------
const feed = Object.fromEntries(ROUNDS.map((n, k) => [`r${n}`, [[0, {}], [0.5, {}], [4.4, away(k, NEXT)], [5, away(k, NEXT)], [6, {}]]]));
const shot = (name) => ({
  name, frames: 37, fps: 60, base: [[0, HIP]],
  gun: [
    [0, [-0.4, 0, 0.06, 0.6, 0, 0.7]],
    [1.3, [-0.75, 0.05, 0.2, 1.9, -0.3, 2.0]],
    [3, [-0.55, 0.02, 0.14, 1.3, -0.2, 1.2]],
    [5.5, [-0.3, 0, 0.04, 0.45, 0, 0.4]],
    [11, [0.08, 0, -0.06, -0.45, 0.05, -0.4]],
    [18, [0, 0, 0.01, 0.08, 0, 0.1]],
    [36, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(0.5, { period: 5, decay: 3 }), by: [0, 0, 0.03, 0, 0.1, 0.5] }],
  parts: { ...feed, cover: [[0, {}], [1.2, { turn: [-1.4, 0, 0] }], [3, {}]] },
  trigger: [[0, 1], [7, 1], [10, 0]],
});

const DRAW = {
  name: "draw", frames: 38, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-3, -2, -10, 22, -16, 16]],
    [6, [-1.3, -1, -4.4, 18, -8, 11]],
    [13, [0.2, 0, 0.6, 8, 0, 3]],
    [19, [0.1, 0, -0.5, -2.6, 0.3, -2.2]],
    [26, [0, 0, 0.1, 0.5, 0, 0.5]],
    [32, [0, 0, 0, 0, 0, 0]],
    [37, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(16, { period: 9, decay: 4 }), by: [0, -0.1, -0.2, -1.1, -0.3, 1.8] }],
  left: [[0, { hold: "low" }], [6, { hold: "low", by: [1.5, -1.5, 3] }], [13, { hold: "guard", by: [-0.4, 1.2, -2.2] }], [16, { hold: "guard" }], [37, { hold: "guard" }]],
  fingers: [[0, "open"], [12, "open"], [16.5, "guard"], [37, "guard"]],
};

// ---- the reload: the game waits 3.0 s -----------------------------------------------------------------------------------------
const RELOAD = {
  name: "reload", frames: 105, fps: 35, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [4, [-0.2, 0, -0.5, -2, 0, -3]],
    [12, [4.2, 0.1, -0.3, 9, 5, 8]],                      // pushed out, its tail down out of the picture, the cover before the eye
    [17, [4.3, 0.1, -1.3, 8, 5, 9]],
    [27, [4.2, 0, 0.4, 11, 6, 14]],
    [33, [4.0, -0.2, 1.0, 16, 8, 22]],                   // the box towards him
    [39, [4.0, -0.2, 1.3, 17, 8.5, 23]],
    [47, [3.9, -0.3, 0.7, 14, 8, 20]],
    [55, [4.0, -0.2, 1.1, 16.5, 8, 22]],
    [64, [4.2, 0.1, 0.2, 9, 5, 10]],                     // back for the belt
    [76, [4.3, 0.1, -0.9, 8, 5, 9]],
    [82, [4.0, 0.1, -0.8, 5, 4, 6]],
    [91, [1.0, 0, 0, 1.0, 0.6, 1]],
    [98, [-0.05, 0, -0.1, -0.5, 0, -0.5]],
    [104, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(19, { period: 8, decay: 4 }), by: [0.1, 0, -0.1, -1.0, 0, 0.6] },    // the cover against its stop
    { f: ring(35, { period: 8, decay: 4 }), by: [0, 0, -0.25, -1.3, 0, 1.0] },     // the box off its catch
    { f: ring(57, { period: 8, decay: 4.5 }), by: [0, 0, 0.5, 2.2, 0, -1.8] },     // the new one home
    { f: ring(81, { period: 8, decay: 4.5 }), by: [0, 0, -0.5, -1.8, 0, 1.2] },    // the cover shut
  ],
  mag: [
    [0, {}], [34, {}], [38, { slide: 2.4 }], [41, { slide: 5.2, by: [-0.4, 1.2, 0], turn: [-4, 0, 8] }],
    [45, { on: "eye", by: [1, 3.5, -10], turn: [-20, 0, 10] }], [46, { on: "eye", by: [1, 3.5, -10], turn: [-20, 0, 10] }],
    [51.5, { slide: 4.0, by: [-0.2, 1.0, 0], turn: [-5, 0, 7] }], [54.5, { slide: 1.7 }], [57, { slide: 0 }], [104, {}],
  ],
  parts: {
    cover: [[0, {}], [13, {}], [19, { turn: [-104, 0, 0] }], [76, { turn: [-104, 0, 0] }], [81, {}], [104, {}]],
    ...beltOf([[0, "fed"], [23, "fed"], [26, "over"], [29, "hung"], [65, "hung"], [69, "over"], [72, "fed"], [104, "fed"]]),
  },
  left: [
    [0, { hold: "guard" }], [3, { hold: "guard" }],
    [10, { hold: "lift", by: [0.2, 1.4, -0.2] }], [12.5, { hold: "lift" }], [15.3, { hold: "lift" }],
    [22.5, { hold: "belt" }], [28, { hold: "belt" }],
    [33.5, { hold: "box" }], [57.5, { hold: "box" }],
    [64, { hold: "belt" }], [72.5, { hold: "belt" }],
    [76, { hold: "lift" }], [78.5, { hold: "lift" }], [81, { hold: "top" }], [84, { hold: "top" }],
    [90, { hold: "guard", by: [-0.6, 1.5, -1.6] }], [94, { hold: "guard" }], [104, { hold: "guard" }],
  ],
  fingers: [
    [0, "guard"], [2.5, "guard"], [7, "open"], [10, "open"], [12.5, "hook"], [16, "hook"], [19, "open"], [21, "open"], [23, "pinch"], [28, "pinch"], [30, "open"],
    [32, "open"], [34.5, "cradle"], [57, "cradle"], [60, "open"], [62.5, "open"], [64.5, "pinch"], [72, "pinch"], [74.5, "open"], [76, "hook"], [78, "hook"], [80.5, "flat"], [83, "flat"], [87, "open"], [91, "open"], [95, "guard"], [104, "guard"],
  ],
  sounds: [[1, SND("handle")], [12, SND("open")], [23, SND("belt")], [34, SND("boxout")], [45, SND("pouch")], [54, SND("boxin")], [65, SND("belt")], [76, SND("close")]], // make_reload_sounds.py is timed on these
};

// ---- the blow with the gun, out by frame 4 (the server's hit is at once) ------------------------------------------------------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [1.5, [-0.6, 0.2, 0.3, 5, 12, -4]],
    [4, [4.6, 2.4, 1.0, 10, 44, -20]],
    [6.5, [5.0, 2.6, 0.9, 9, 48, -23]],
    [13, [2.4, 1.4, -0.5, 1, 22, -8]],
    [20, [0, 0.1, -0.55, -2.0, 1, 3]],
    [26, [0, 0, 0.08, 0.5, 0, -0.5]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m60's six, names and order kept). */
export const CLIPS = { 0: IDLE, 1: DRAW, 2: shot("shoot"), 3: shot("shoot2"), 4: RELOAD, 5: STOCK };
