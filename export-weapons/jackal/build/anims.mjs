// The KV-3 Jackal's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms (the UMP's, which
// have other bones than most: rig.mjs, MAX_ARMS). Everything is in the eye's space with the gun at rest (v_ump's idle, frame 0):
// x ahead, y left, z up; frames at each sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Welded up from scrap, and it fights back: the drum sticks and needs a second, harder tug; the new one goes in crooked and stops short
// until a palm hammers it up from below; then the handle is ripped back along its slot and let fly. Nothing holds its bolt open.
import { ring } from "../../../tools/viewanim/curves.mjs";
import { lay, breath } from "../../../tools/viewanim/shapes.mjs";

const SND = (name) => `h9/jackal/${name}.wav`;
const C = -6.22;                       // the gun's centre line (y)
const PULL = 4.2;                      // the handle's way along the jacket's slot

export const gunDef = (rig) => ({
  pivot: [9, C, -8],
  mag: { bone: "Box25", centre: [17.8, C, -11], axis: [-0.213, 0, 0.977] },
  bolt: { bone: "Box08", axis: [-1, 0, 0] },
  trigger: { bone: "Box05", pivot: [12, C, -7.3] },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    drum: { on: "mag", m: lay([18.4, C + 1.12, -14.4], [0, -1, 0.05], [0.93, 0, 0.36], [0.1, -3.0, -0.35]) },
    under: { on: "gun", m: lay([18.5, C + 0.1, -16.7], [0, 0, 1], [0.8, -0.6, 0], [0, -2.0, -0.5]) },
    handle: { on: "gun", m: lay([23.4, C + 1.35, -3.5], [-0.6, -0.75, -0.25], [0.6, -0.3, 0.74], [0, -3.4, -0.6]) },
    low: { on: "eye", m: lay([11, 4, -16], [0, -1, 0], [0.9, -0.1, 0.3], [0, -3, 0]) },
  },
  grips: {
    guard: null,
    // spread over the drum's face, the finger ends over its rim
    drum: {
      thumb: [[14, 24, -34], [0, -1, 4], [0, 0, 6]],
      index: [[8, 12, 9], [0, 38, 2], [0, 34, -2]],
      middle: [[0, 10, 1], [0, 40, 0], [0, 36, -1]],
      ring: [[0, 12, -6], [0, 42, -4], [1, 36, -2]],
      little: [[0, 14, -14], [0, 42, -3], [0, 34, 0]],
    },
    fist: {
      thumb: [[17, 30, -8], [0, -1, 26], [0, 0, 24]],
      index: [[11, 46, 4], [0, 96, 2], [0, 44, -2]],
      middle: [[0, 44, -1], [0, 100, 0], [0, 46, -1]],
      ring: [[0, 46, 1], [0, 100, -4], [1, 46, -2]],
      little: [[0, 46, 1], [0, 96, -3], [0, 46, 0]],
    },
    hook: {
      thumb: [[14, 20, -26], [0, -1, 10], [0, 0, 6]],
      index: [[8, 32, 2], [0, 74, 2], [0, 32, -2]],
      middle: [[0, 34, -1], [0, 78, 0], [0, 34, -1]],
      ring: [[0, 38, 1], [0, 82, -4], [1, 36, -2]],
      little: [[0, 42, 1], [0, 84, -3], [0, 38, 0]],
    },
    open: {
      thumb: [[12, 18, -30], [0, -1, 14], [0, 0, 8]],
      index: [[7, 0, 8], [0, 16, 2], [0, 12, -2]],
      middle: [[0, 2, 1], [0, 20, 0], [0, 16, -1]],
      ring: [[0, 6, -5], [0, 24, -4], [1, 18, -2]],
      little: [[0, 10, -12], [0, 26, -3], [0, 18, 0]],
    },
  },
});

const HIP = [0.9, -0.2, 0.2, 0.4, 2.6, -4];
const still = [0, 0, 0, 0, 0, 0];

// the drum hangs off it: it rolls more than it bobs
const slow = breath(1.1);
const IDLE = { name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]], sway: (f) => slow(f).map((v, i) => (i === 5 ? v * 2.2 : v)) };

// ---- fire: every 0.095 s, under six frames. It jolts and rattles: back in two steps, and never straight --------------------------------------
const jolt = [
  [0, [-0.7, 0, 0.02, 0.4, -0.3, 0.8]],
  [1, [-1.6, 0.1, 0.1, 1.9, -0.9, 2.6]],
  [2, [-1.0, -0.06, 0.02, 1.2, 0.5, -1.6]],
  [3, [-1.35, 0.03, 0.1, 1.8, 0.2, 1.2]],
  [4.5, [-0.7, 0, 0, 0.5, -0.4, -0.9]],
  [5.7, [-0.6, 0, 0.02, 0.4, -0.3, 0.7]],
  [8, [0.15, 0, -0.08, -0.7, 0.2, -1.2]],
  [11, [-0.05, 0, 0.03, 0.4, -0.1, 0.9]],
  [15, [0, 0, 0, -0.1, 0, -0.3]],
  [20, still],
];
const SHOOT = { name: "shoot1", frames: 25, fps: 60, base: [[0, HIP]], gun: jolt, trigger: [[0, 1], [4, 1], [7, 0]], bolt: [[0, 0.7], [1, 1.9], [2, 1.7], [4, 0], [24, 0]] };

// ---- draw: swung up by the grip with the drum's weight behind it, and it goes on wobbling ------------------------------------------------------
const DRAW = {
  name: "draw", frames: 31, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-2, 2, -10, -30, -14, 36]],
    [4, [-0.8, 1, -4.6, -14, -8, 28]],
    [8.5, [0.4, 0, 0.8, 7, 2, -9]],
    [12, [0.1, 0, 0, -1, 0.5, 5]],
    [17, [0, 0, 0.12, 1, 0, -2.4]],
    [23, [0, 0, -0.03, -0.3, 0, 0.8]],
    [30, still],
  ],
  left: [[0, { hold: "low" }], [4, { hold: "low", by: [2, -1, 4] }], [8.5, { hold: "guard", by: [-0.6, 1.6, -1] }], [11, { hold: "guard" }], [30, { hold: "guard" }]],
  fingers: [[0, "open"], [9, "open"], [12, "guard"], [30, "guard"]],
};

// ---- the reload --------------------------------------------------------------------------------------------------------------------------------
const RELOAD = {
  name: "reload", frames: 86, fps: 35, base: [[0, HIP]],
  gun: [
    [0, still],
    [4, [-0.2, 0.1, -0.5, -3, 1, 7]],
    [11, [1.0, -0.2, 2.7, 13, 11, 20]],                // the drum brought into sight
    [13.5, [0.9, -0.1, 1.9, 10, 10, 16]],              // hauled down after the hand: the drum sticks
    [16, [1.0, -0.2, 2.8, 15, 11, 22]],                // back up for more
    [19, [0.8, 0, 1.7, 8, 9, 13]],                     // and out it comes
    [22, [0.8, -0.2, 3.2, 19, 13, 27]],
    [29, [0.7, -0.6, 1.9, 11, 9, 13]],
    [35, [0.8, -0.5, 2.1, 12, 10, 16]],
    [41, [0.9, -0.2, 2.6, 15, 12, 23]],
    [45, [0.9, -0.2, 2.9, 14, 11, 20]],
    [50, [0.8, -0.2, 2.4, 12, 11, 17]],
    [53, [0.8, -0.2, 3.1, 15, 11, 15]],                // jumped by the blow
    [58, [-0.6, 0.6, 0.6, 4, 21, 10]],                 // swung in, its handle within the left hand's reach
    [61, [-0.5, 0.7, 0.7, 4, 22, 11]],
    [64, [-1.7, 0.9, 0.9, 9, 25, 17]],                 // dragged back with the handle
    [68, [0.2, 0.4, 0.5, 1, 12, 2]],
    [75, [0, 0, -0.25, -1.4, 0, -4]],
    [80, [0, 0, 0.06, 0.4, 0, 1.4]],
    [85, still],
  ],
  rings: [
    { f: ring(13, { period: 5, decay: 3 }), by: [0, 0.1, -0.25, -1.2, 0.8, 4] },
    { f: ring(18.5, { period: 7, decay: 4 }), by: [0, 0, 0.4, 2.4, 0, 5] },
    { f: ring(41.5, { period: 5, decay: 3 }), by: [0, -0.1, 0.15, 0.8, -0.6, 3] },    // in, crooked
    { f: ring(45, { period: 5, decay: 2.5 }), by: [0, 0, 0.25, 1, 0, -2.5] },         // stopped short
    { f: ring(51.5, { period: 6, decay: 5 }), by: [-0.1, 0.1, 0.75, 3.6, 0.6, -6] },  // hammered home
    { f: ring(63.7, { period: 5, decay: 3 }), by: [-0.35, 0, 0, 0.8, 0.6, 3] },
    { f: ring(66.6, { period: 6, decay: 5 }), by: [0.5, 0, 0, -1.8, -0.9, -5] },      // the bolt home, everything rattling
  ],
  mag: [
    [0, {}], [12, {}], [13.5, { slide: 0.35, turn: [4, 0, 3] }], [15.5, { slide: 0.1 }], [17.5, { slide: 0.4, turn: [-4, 0, 0] }],
    [19, { slide: 3.4, by: [0, 0.3, 0], turn: [-6, 0, 5] }], [21, { slide: 6.5, by: [0, 1.6, 0], turn: [-12, 0, 10] }],
    [27, { on: "eye", by: [-3, 6, -10], turn: [-24, 0, 12] }], [33, { on: "eye", by: [-3, 6, -10], turn: [-20, 0, 12] }],
    [39, { slide: 5.2, by: [0.6, 1.0, 0], turn: [-13, 0, 10] }], [41.5, { slide: 2.6, by: [0.3, 0.1, 0], turn: [-7, 0, 5] }],
    [45, { slide: 0.75, turn: [-2.5, 0, 2] }], [51.2, { slide: 0.75, turn: [-2.5, 0, 2] }], [52, {}], [85, {}],
  ],
  left: [
    [0, { hold: "guard" }], [2.5, { hold: "guard" }], [8, { hold: "drum", by: [-0.2, 2.2, -0.6] }], [11, { hold: "drum" }], [45.6, { hold: "drum" }],
    [48.6, { hold: "under", by: [-0.6, 1.6, -4.2] }], [51.5, { hold: "under" }], [53, { hold: "under", by: [0, 0.2, -0.5] }],
    [58.5, { hold: "handle", by: [0.8, 2.4, -0.4] }], [61, { hold: "handle" }],
    [63.7, { hold: "handle", by: [-PULL, 0, 0] }], [65, { hold: "handle", by: [-PULL, 0, 0] }], [67, { hold: "handle", by: [-PULL - 1.8, 2.2, 0.2] }],
    [73, { hold: "guard", by: [-1.2, 2.2, 0.4] }], [77.5, { hold: "guard" }], [85, { hold: "guard" }],
  ],
  fingers: [
    [0, "guard"], [2, "guard"], [6, "open"], [9, "open"], [11.5, "drum"], [45, "drum"], [47.5, "open"], [57, "open"], [58.5, "open"], [61, "hook"],
    [65, "hook"], [67, "open"], [74, "open"], [78, "guard"], [85, "guard"],
  ],
  bolt: [[0, 0], [61, 0], [63.7, PULL], [65.1, PULL], [66.6, 0], [85, 0]],
  sounds: [[2, SND("handle")], [12, SND("magout")], [27, SND("pouch")], [41, SND("magin")], [61, SND("rack")]], // make_reload_sounds.py is timed on these
};

// ---- the blow with the gun: swung out drum first by the right hand alone (these arms are too short to follow it with both without
// their open ends coming into sight). The hit is the server's at once, so it is out by frame 4 ---------------------------------------------------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, still],
    [1.5, [-1.2, 0.2, 0.6, 14, -6, -14]],
    [4, [4.6, 4.2, 3.2, 38, 34, 38]],
    [6, [4.8, 4.6, 3.1, 40, 38, 44]],
    [10, [2.4, 2.6, 0.8, 20, 18, 14]],
    [16, [0, 0.2, -0.5, -4, 0, -7]],
    [22, [0, 0, 0.1, 0.8, 0, 2]],
    [30, still],
  ],
  left: [[0, { hold: "guard" }], [1.5, { hold: "guard", by: [-2, 2, -3] }], [3.5, { hold: "low" }], [11, { hold: "low" }], [16, { hold: "guard", by: [-0.8, 1.8, -1.2] }], [19, { hold: "guard" }], [30, { hold: "guard" }]],
  fingers: [[0, "guard"], [1.5, "open"], [16, "open"], [20, "guard"]],
};

/** By the sequence's number in the donor (v_ump's seven, names and order kept). */
export const CLIPS = { 0: IDLE, 1: DRAW, 2: RELOAD, 3: SHOOT, 4: { ...SHOOT, name: "shoot2" }, 5: { ...SHOOT, name: "shoot3" }, 6: STOCK };
