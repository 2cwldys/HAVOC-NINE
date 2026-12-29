// The S-4 Quarrel's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m60's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Its character: a long, heavy thing on the shoulder. The gun is modelled about the donor's grip and carried from there to the right of
// the eye (HIP), so that the tube which goes back over the shoulder passes beside the screen and the near plane never opens it. The
// cassette of four rockets is the "mag" (it rides on the belt's last bone), the sight's window a part that is folded up in the draw.
import { lay } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/quarrel/${name}.wav`;
const C = -2.85; // the gun's centre line (y)
const BOX = [9.6, C, -6.6];

export const gunDef = (rig) => ({
  pivot: [4.0, C, -5.6],
  mag: { bone: "bullet7", centre: BOX, axis: unit([0, 0, 1]) },
  trigger: { bone: "trigg", pivot: [5.4, C, -4.7] },
  parts: { sight: { bone: "cover", pivot: [11.7, C + 1.6, -2.0] } },
  holds: {
    guard: { on: "gun", m: rig.arms.L.restHand },
    // the cassette carried in the palm, its foot on it
    box: { on: "mag", m: lay([9.6, C + 0.35, -8.6], [0.05, -0.25, 0.97], [0.75, -0.62, 0.0], [0.1, -2.9, -0.5]) },
    // the heel of the open hand under it, for the blow that seats it
    foot: { on: "gun", m: lay([9.7, C + 0.3, -8.6], [0.0, -0.12, 0.99], [0.86, -0.5, 0.0], [0, -2.4, -0.45]) },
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

const HIP = [1.0, -4.1, -0.9, 0.6, 4.0, -1.5];

const IDLE = {
  name: "idle", frames: 91, fps: 30, loops: true, base: [[0, HIP]],
  sway: (f) => {
    const u = (2 * Math.PI * f) / 90;
    const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 1.2), side = Math.sin(u + 1.9);
    return [0.05 * late, 0.08 * side, 0.19 * s, 0.38 * late, 0.22 * side, 0.4 * Math.sin(u - 0.5)];
  },
};

// ---- a rocket leaves: a salvo's next one starts this again 0.12 s later (frame 7.2), so by then the launcher is most of the way back;
// the last one is followed by the whole of it: the shoulder pushed back, the muzzles up, a slow settling -------------------------
const shot = (name) => ({
  name, frames: 37, fps: 60, base: [[0, HIP]],
  gun: [
    [0, [-0.5, 0, 0.05, 0.7, 0, 0.4]],
    [1.5, [-1.5, 0.05, 0.35, 3.2, -0.7, 2.2]],
    [4, [-1.1, 0.03, 0.30, 2.6, -0.5, 1.5]],
    [7.2, [-0.6, 0.0, 0.10, 1.1, -0.1, 0.6]],
    [14, [0.15, 0, -0.16, -1.0, 0.1, -0.7]],
    [23, [0.02, 0, 0.04, 0.25, 0, 0.2]],
    [36, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(0.5, { period: 5, decay: 3 }), by: [0, 0, 0.05, 0, 0.15, 0.7] }],
  parts: { sight: [[0, {}], [1.5, { turn: [0, 0, -2.5] }], [4.5, { turn: [0, 0, 1.2] }], [8, {}]] },
  trigger: [[0, 1], [8, 1], [12, 0]],
});

const DRAW = {
  name: "draw", frames: 38, fps: 35, base: [[0, HIP]], sounds: [[1, SND("handle")], [20, SND("sight")]],
  gun: [
    [0, [-2, -4, -13, 26, -14, 14]],
    [7, [-0.8, -1.8, -5.5, 20, -7, 9]],
    [14, [0.2, 0, 0.7, 8, 0, 2]],
    [20, [0.1, 0, -0.55, -2.8, 0.3, -1.8]],
    [27, [0, 0, 0.1, 0.5, 0, 0.4]],
    [33, [0, 0, 0, 0, 0, 0]],
    [37, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(17, { period: 9, decay: 4 }), by: [0, -0.1, -0.25, -1.1, -0.3, 1.4] }],
  parts: { sight: [[0, { turn: [0, 0, -96] }], [19, { turn: [0, 0, -96] }], [24, { turn: [0, 0, 5] }], [27, {}], [37, {}]] },
  left: [[0, { hold: "low" }], [6, { hold: "low", by: [1.5, -1.5, 3] }], [13, { hold: "guard", by: [-0.4, 1.2, -2.2] }], [16.5, { hold: "guard" }], [37, { hold: "guard" }]],
  fingers: [[0, "open"], [12, "open"], [17, "guard"], [37, "guard"]],
};

// ---- the reload: the game waits 3.0 s. The launcher is tipped so that its belly looks at him; the empty cassette is drawn down and
// thrown away, a full one comes up from below, its noses first, is pushed home and struck with the heel of the hand --------------
const RELOAD = {
  name: "reload", frames: 105, fps: 35, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [4, [-0.2, 0, -0.5, -2, 0, -3]],
    [13, [2.0, 0.8, 2.0, 13, 7, 17]],
    [19, [2.2, 0.9, 2.6, 15, 8, 20]],
    [27, [2.0, 0.8, 2.0, 13, 7.5, 18]],
    [38, [1.8, 0.4, 0.9, 11, 6, 14]],                  // while the hand is away it sinks and turns
    [49, [2.1, 0.8, 2.3, 15, 8, 20]],                  // and comes up to meet the new one
    [58, [2.2, 0.9, 2.6, 16, 8.5, 21]],
    [66, [2.0, 0.8, 2.1, 13.5, 8, 19]],
    [73, [1.8, 0.7, 2.0, 13, 7.5, 18]],
    [84, [0.8, 0.2, 0.2, 5, 2.5, 5]],
    [94, [-0.1, 0, -0.35, -1.2, 0, -1]],
    [100, [0, 0, 0.05, 0.2, 0, 0.1]],
    [104, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(18, { period: 8, decay: 4 }), by: [0, 0, -0.4, -1.8, 0, 1.3] },       // off its catch
    { f: ring(56, { period: 8, decay: 4 }), by: [0, 0, 0.25, 1.0, 0, -0.8] },       // against the well's lip
    { f: ring(61, { period: 8, decay: 4.5 }), by: [0, 0, 0.55, 2.2, 0, -1.8] },     // home
    { f: ring(72, { period: 8, decay: 4.5 }), by: [0, 0, 0.7, 2.6, 0.4, -2.2] },    // the blow
  ],
  mag: [
    [0, {}], [17.5, {}], [21, { slide: 1.8 }], [25, { slide: 5.0, by: [-0.4, 1.6, 0], turn: [-8, 0, 8] }],
    [31, { on: "eye", by: [0, 6, -13], turn: [-30, 0, 24] }], [40, { on: "eye", by: [-1, 5.5, -15], turn: [18, 0, 8] }],
    [51, { slide: 6.0, by: [-0.6, 1.2, 0], turn: [9, 0, 7] }], [55.5, { slide: 1.9, by: [-0.1, 0.1, 0], turn: [3, 0, 1] }], [58, { slide: 1.4 }], [61, { slide: 0.25 }], [71.5, { slide: 0.25 }], [72.5, {}], [104, {}],
  ],
  left: [
    [0, { hold: "guard" }], [4, { hold: "guard" }],
    [12.5, { hold: "box", by: [0, 0.8, -1.4] }], [15, { hold: "box" }], [62.5, { hold: "box" }],
    [67.5, { hold: "foot", by: [0, 0.6, -3.4] }], [72, { hold: "foot" }], [74, { hold: "foot", by: [0, 0.1, -0.15] }],
    [83, { hold: "guard", by: [-1.4, 1.6, -2.4] }], [89, { hold: "guard" }], [104, { hold: "guard" }],
  ],
  fingers: [
    [0, "guard"], [3.5, "guard"], [8, "open"], [12, "open"], [15.5, "cradle"], [62, "cradle"], [65, "open"], [70, "flat"], [75, "flat"], [80, "open"], [85, "open"], [90, "guard"], [104, "guard"],
  ],
  sounds: [[2, SND("handle")], [18, SND("boxout")], [38, SND("pouch")], [55, SND("boxin")], [72, SND("strike")]], // make_sounds.py is timed on these
};

// ---- a shove with it (the game does not ask for it today: the launcher cannot bash) ------------------------------------------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]], [2, [1.6, 0.4, 0.3, 3, 6, -4]], [5, [3.8, 1.8, 0.9, 7, 26, -14]], [8, [4.0, 1.9, 0.8, 6, 27, -15]],
    [16, [1.6, 0.8, -0.4, 1, 10, -5]], [23, [0, 0.1, -0.4, -1.4, 0.5, 1.6]], [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m60's six, names and order kept; v_mechrocket.mdl has the same six). */
export const CLIPS = { 0: IDLE, 1: DRAW, 2: shot("shoot"), 3: shot("shoot2"), 4: RELOAD, 5: STOCK };
