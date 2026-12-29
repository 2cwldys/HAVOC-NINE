// The KV-7 Ripsaw's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_ak47's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// A heavy, rough gun: it sags before it moves and swings past where it stops. The magazine hangs on a hook at the front of its
// collar: it is rocked out by its foot, the new one hooked in and rocked home hard; then the gun is rolled over and the left hand
// reaches across it, yanks the handle on its right side and lets it slam. Nothing holds its bolt open, so every reload ends so.
import { ring } from "../../../tools/viewanim/curves.mjs";
import { lay, rocked, breath, seenAt } from "../../../tools/viewanim/shapes.mjs";

const SND = (name) => `h9/ripsaw/${name}.wav`;
const C = -5.57;                       // the gun's centre line (y)
const MAG = [14.9, C, -9.2];           // the magazine's middle
const LIP = [15.7, C, -5.95];          // the hook at the front of its collar
const PULL = 3.6;                      // the handle's whole way

const ROLLED = [13, 18, -50];            // how the gun is turned when the hand takes its handle

export const gunDef = (rig) => ({
  pivot: [5.5, C, -6],
  mag: { bone: "carrazio", centre: MAG, axis: [-0.31, 0, 0.95] },
  bolt: { bone: "otturazio", axis: [-1, 0, 0] },
  trigger: { bone: "grillazio", pivot: [9.27, C, -5.86] },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    mag: { on: "mag", m: lay([15.0, C + 0.66, -9.9], [0, -1, 0], [0.96, 0, 0.28], [0.1, -3.0, -0.05]) },
    handle: { on: "gun", m: lay([15.6, C - 1.4, -3.65], seenAt(ROLLED, [0.05, -0.35, -0.95]), seenAt(ROLLED, [0.85, -0.45, 0.2]), [0, -3.5, -0.55]) },
    low: { on: "eye", m: lay([11, 3, -15], [0, -1, 0], [0.9, -0.1, 0.3], [0, -3, 0]) },
  },
  grips: {
    guard: null,
    mag: {
      thumb: [[0, 0, -14], [0, 0, -10], [0, 0, -12]],
      index: [[12, 0, 8], [62, 0, 0], [46, 0, 0]],
      middle: [[10, 0, 3], [66, 0, 0], [50, 0, 0]],
      ring: [[12, 0, -2], [68, 0, 0], [50, 0, 0]],
      little: [[16, 0, -8], [68, 0, 0], [48, 0, 0]],
    },
    hook: {
      thumb: [[0, 0, 10], [0, 0, 4], [0, 0, 0]],
      index: [[34, 0, 6], [70, 0, 0], [40, 0, 0]],
      middle: [[36, 0, 2], [74, 0, 0], [44, 0, 0]],
      ring: [[40, 0, -2], [78, 0, 0], [46, 0, 0]],
      little: [[46, 0, -8], [80, 0, 0], [46, 0, 0]],
    },
    open: {
      thumb: [[0, 0, 6], [0, 0, 0], [0, 0, -4]],
      index: [[-4, 0, 12], [22, 0, 0], [16, 0, 0]],
      middle: [[-2, 0, 4], [26, 0, 0], [20, 0, 0]],
      ring: [[2, 0, -4], [30, 0, 0], [22, 0, 0]],
      little: [[6, 0, -14], [32, 0, 0], [22, 0, 0]],
    },
  },
});

// How the gun sits when nothing happens: from the hip, low and canted, its muzzle turned in; raised, under the crosshair.
const HIP = [0.6, -0.3, 0.1, 0.9, 2.2, -3];
const RAISED = [0, 0, 0, 0.4, 0, -1];
const TO_RAISED = [-1.2, 5.57, -0.1];
const partWay = (k) => TO_RAISED.map((v) => v * k);
const still = [0, 0, 0, 0, 0, 0];

const IDLE = { name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]], sway: breath(1.35) };
const IDLE2 = { name: "idle2", frames: 91, fps: 30, loops: true, base: [[0, RAISED]], stance: TO_RAISED, sway: breath(0.75) };

// ---- fire: every 0.1 s, six frames. A hard shove straight back, the muzzle up after it and the whole gun wrung to one side -----------
const kick = (back, turn) => [
  [0, [-0.8 * back, 0, 0, 0.7 * turn, 0.1 * turn, -0.6 * turn]],
  [1, [-2.0 * back, 0.05, 0.05, 1.7 * turn, 0.3 * turn, -2.2 * turn]],
  [2.5, [-1.7 * back, 0.08, 0.16, 3.0 * turn, 0.5 * turn, -2.8 * turn]],
  [4, [-0.9 * back, 0.03, 0.12, 2.1 * turn, 0.2 * turn, -0.4 * turn]],
  [6, [-0.55 * back, 0, 0.02, 0.8 * turn, 0, 0.9 * turn]],
  [11, [0.2 * back, 0, -0.1, -0.9 * turn, -0.1 * turn, 1.0 * turn]],
  [17, [0, 0, 0.03, 0.3 * turn, 0, -0.35 * turn]],
  [24, still],
];
const SHOOT = {
  name: "shoot", frames: 31, fps: 60, base: [[0, HIP]], gun: kick(1, 1), trigger: [[0, 1], [4, 1], [8, 0]],
  bolt: [[0, 1.2], [1, 2.6], [2, 2.4], [4, 0], [30, 0]],
};
const SHOOT2 = { ...SHOOT, name: "shoot2", base: [[0, RAISED]], stance: TO_RAISED, gun: kick(0.4, 0.75) };

// ---- draw: hauled up by the grip, too far, and caught by the other hand ------------------------------------------------------------------
const DRAW = {
  name: "draw", frames: 31, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-2, -1, -9.5, -24, 14, 24]],
    [5, [-1, -0.6, -4.6, -10, 12, 20]],
    [10, [0.2, -0.2, 0.7, 9, 5, 8]],
    [13, [0.3, 0, 0.75, 8, 2, -2]],
    [18, [-0.1, 0, -0.45, -2.4, -0.4, -2]],
    [24, [0, 0, 0.08, 0.6, 0, 0.6]],
    [30, still],
  ],
  rings: [{ f: ring(13, { period: 10, decay: 5 }), by: [0, -0.15, 0.2, 1.6, -0.6, 2.6] }],
  left: [[0, { hold: "low" }], [5, { hold: "low", by: [2, -1, 3.5] }], [10, { hold: "guard", by: [0.4, 1.8, -2.0] }], [13, { hold: "guard" }], [30, { hold: "guard" }]],
  fingers: [[0, "open"], [10, "open"], [14, "guard"], [30, "guard"]],
};

// ---- the reload ---------------------------------------------------------------------------------------------------------------------------
const lip = (degrees, more) => rocked(degrees, LIP, MAG, more);
const RELOAD = {
  name: "reload", frames: 86, fps: 35, base: [[0, HIP]],
  gun: [
    [0, still],
    [5, [-0.4, 0, -0.9, -4, 0, -5]],                  // it sags first
    [13, [1.2, -0.3, 2.3, 14, 11, 22]],               // heaved up, its collar to the player
    [17, [1.1, -0.3, 2.0, 12, 11, 21]],
    [22, [0.9, -0.3, 2.6, 17, 13, 27]],               // the weight gone from under it
    [30, [0.7, -0.7, 1.2, 9, 9, 15]],
    [35, [0.7, -0.7, 1.2, 9, 9, 14]],
    [42, [1.1, -0.3, 2.3, 15, 12, 25]],
    [46, [1.1, -0.2, 2.2, 16, 12, 25]],
    [50, [1.1, -0.4, 2.6, 13, 11, 20]],
    [57, [2.2, 1.7, 0.7, 11, 15, -42]],               // rolled over, the handle up
    [61, [2.4, 1.9, 0.7, 12, 16, -47]],
    [65, [1.0, 2.0, 0.5, 16, 19, -50]],               // dragged back by the pull
    [70, [1.4, 1.2, 0.3, 8, 9, -34]],
    [77, [0.1, 0, -0.3, -1.6, -0.5, 3]],
    [81, [0, 0, 0.06, 0.5, 0, -0.8]],
    [85, still],
  ],
  rings: [
    { f: ring(12.5, { period: 8, decay: 4 }), by: [0, -0.2, 0.15, 0.8, -0.6, 1.6] },   // the hand hits the magazine
    { f: ring(16, { period: 9, decay: 5 }), by: [0.1, 0, -0.35, -2.6, 0, 1.8] },       // wrenched off its catch
    { f: ring(43.5, { period: 7, decay: 3 }), by: [-0.1, 0, 0.12, 1.0, 0, 1] },        // hooked
    { f: ring(48.5, { period: 9, decay: 6 }), by: [-0.35, 0.1, 0.5, 3.4, 0.8, -4] },   // rocked home
    { f: ring(64.3, { period: 6, decay: 3 }), by: [-0.3, 0, 0, 0.6, 0.4, -1.5] },      // the handle at its end
    { f: ring(67.3, { period: 8, decay: 5 }), by: [0.55, 0, -0.1, -2.2, -0.8, 3.4] },  // and slammed
  ],
  mag: [
    [0, {}], [15.5, {}], [18.5, lip(24)], [20, lip(27, { slide: 1.2 })], [22.5, lip(30, { slide: 4.6, by: [0.6, 0.6, 0] })],
    [28, { on: "eye", by: [-2, 5, -9.5], turn: [10, 0, 10] }], [34, { on: "eye", by: [-2, 5, -10], turn: [10, 0, 10] }],
    [40.5, lip(30, { slide: 3.4, by: [0.5, 0.9, 0] })], [43.5, lip(26, { slide: 0.25 })], [45.5, lip(27)], [48.5, {}], [85, {}],
  ],
  left: [
    [0, { hold: "guard" }], [4, { hold: "guard" }],
    [9.5, { hold: "mag", by: [0.4, 2.0, -1.2] }], [12.5, { hold: "mag" }], [50, { hold: "mag" }],
    [55, { hold: "handle", by: [-0.6, 3.6, 3.8], turn: [-14, 0, 0] }],
    [59, { hold: "handle", by: [0.7, 0.5, 0.5] }], [61, { hold: "handle" }],
    [64.3, { hold: "handle", by: [-PULL, 0, 0] }], [65.6, { hold: "handle", by: [-PULL, 0, 0] }],
    [68, { hold: "handle", by: [-PULL - 1.2, 1.4, 2.0], turn: [-12, 0, 0] }],
    [72.5, { hold: "guard", by: [-1.4, 2.6, 0.2], turn: [0, -80, 0] }], [79, { hold: "guard" }], [85, { hold: "guard" }],
  ],
  fingers: [[0, "guard"], [3, "guard"], [7, "open"], [10, "open"], [13, "mag"], [49.5, "mag"], [53, "open"], [58, "open"], [61, "hook"], [65.6, "hook"], [67.5, "open"], [75, "open"], [80, "guard"], [85, "guard"]],
  bolt: [[0, 0], [61, 0], [64.3, PULL], [65.8, PULL], [67.3, 0], [85, 0]],
  sounds: [[2, SND("handle")], [15, SND("magout")], [27, SND("pouch")], [43, SND("magin")], [61, SND("rack")]], // make_reload_sounds.py is timed on these
};
// Raised: down to the hip before the lift and lifted back after it, clear of the near plane (tools/viewanim/cut.mjs).
const RELOAD2 = {
  ...RELOAD, name: "reloadb", base: [[0, RAISED], [8, HIP], [76, HIP], [83, RAISED]],
  stance: [[0, TO_RAISED], [8, partWay(0)], [74, partWay(0)], [83, TO_RAISED], [85, TO_RAISED]],
};

const turnOver = (name, from, to, a, b) => ({
  name, frames: 21, fps: 60, base: [[0, a], [16, b], [20, b]], stance: [[0, from], [16, to], [20, to]],
  gun: [[0, still], [8, [-0.4, 0, -0.6, 1.6, 0, 5 * Math.sign(to[1] - from[1])]], [16, [0.05, 0, 0.1, -0.7, 0, -0.8]], [20, still]],
});

/** By the sequence's number in the donor (v_ak47's nine, names and order kept). */
export const CLIPS = {
  0: IDLE, 1: RELOAD, 2: DRAW, 3: SHOOT, 4: IDLE2,
  5: turnOver("change", [0, 0, 0], TO_RAISED, HIP, RAISED), 6: turnOver("rechange", TO_RAISED, [0, 0, 0], RAISED, HIP),
  7: SHOOT2, 8: RELOAD2,
};
