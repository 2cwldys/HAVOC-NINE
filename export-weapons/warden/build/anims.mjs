// The S-9 Warden's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_mk23's idleb, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// Held in both hands: the left one wraps the right one's fingers. The Mk23's left arm hangs out of sight in its idle, so
// the shoulder and the natural wrist are the M4A1's (models.mjs, leftFrom). TS plays one reload for a dry gun and a half-full
// one: the catch that drops the magazine also locks the slide open, and it runs home when the hands close again.
import { lay } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/warden/${name}.wav`;
const C = -5.93; // the gun's centre line (y)
const UP = unit([0.15, 0, 0.99]); // the magazine's own axis, up into the grip

export const gunDef = () => ({
  pivot: [11, C, -6],
  mag: { bone: "caric", centre: [11.6, C, -6.8], axis: UP },
  bolt: { bone: "carrel", axis: [-1, 0, 0] },
  trigger: { bone: "grill", pivot: [13.8, C, -4.3] },
  parts: { hammer: { bone: "cane", pivot: [10.3, C, -3.8] } },
  holds: {
    support: { on: "gun", m: lay([12.1, C + 1.35, -6.35], [-0.42, -0.9, 0.08], [0.88, -0.42, -0.14], [0, -2.5, -0.3]) },
    mag: { on: "mag", m: lay([11.3, C + 0.05, -9.05], [0.05, 0.4, 0.92], [0.6, -0.68, 0.36], [0.1, -2.5, -0.5]) },
    low: { on: "eye", m: lay([9, 1.5, -15], [0, -0.8, 0.5], [0.95, -0.1, 0.2], [0, -3, 0]) },
  },
  grips: {
    support: {
      thumb: [[0, 0, -4], [0, 0, 4], [0, 0, 2]],
      index: [[10, 0, 4], [58, 0, 0], [40, 0, 0]],
      middle: [[10, 0, 1], [60, 0, 0], [42, 0, 0]],
      ring: [[12, 0, -2], [62, 0, 0], [44, 0, 0]],
      little: [[16, 0, -6], [62, 0, 0], [44, 0, 0]],
    },
    mag: {
      thumb: [[0, 30, -6], [0, 20, -4], [0, 10, 0]],
      index: [[34, 0, 6], [44, 0, 0], [28, 0, 0]],
      middle: [[36, 0, 2], [46, 0, 0], [30, 0, 0]],
      ring: [[38, 0, -2], [48, 0, 0], [32, 0, 0]],
      little: [[42, 0, -8], [48, 0, 0], [32, 0, 0]],
    },
    open: {
      thumb: [[0, 0, 6], [0, 0, 0], [0, 0, -4]],
      index: [[-4, 0, 10], [18, 0, 0], [14, 0, 0]],
      middle: [[-2, 0, 3], [22, 0, 0], [18, 0, 0]],
      ring: [[2, 0, -4], [26, 0, 0], [20, 0, 0]],
      little: [[6, 0, -12], [28, 0, 0], [20, 0, 0]],
    },
  },
});

// How the gun sits when nothing happens. Low: out in front, a little in from the donor's place. Raised (TS's second stance, the
// gun laid on its side in the donor): brought up under the crosshair on straight arms, the three dots on the screen's middle line.
const HIP = [1.0, 0.9, 0.5, 1.2, 4.5, -3];
const RAISED = [0, 0, 0, 0, 0, 0];
const TO_RAISED = [2.6, -C, 0.75];
const HELD = [[0, { hold: "support" }]], GRIP = [[0, "support"]];

// ---- idle: one breath in three seconds, which is how often TS starts the idle again ------------------------------------
const breath = (size) => (f) => {
  const u = (2 * Math.PI * f) / 90;
  const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 0.9), side = Math.sin(u + 1.9);
  return [0.03 * late, 0.06 * side, 0.1 * s, 0.45 * late, 0.25 * side, 0.5 * Math.sin(u - 0.5)].map((v) => v * size);
};
const still = { left: HELD, fingers: GRIP };
const IDLE = { ...still, name: "idleb", frames: 91, fps: 30, loops: true, base: [[0, HIP]], sway: breath(1) };
const IDLE2 = { ...still, name: "idlec", frames: 91, fps: 30, loops: true, base: [[0, RAISED]], stance: TO_RAISED, sway: breath(0.5) };

// ---- fire: a shot every 0.13 s at the most (8 frames of 60): a hard flip of the muzzle, half of it gone by the next one -------
const kick = (k, turn) => [
  [0, [-0.35 * k, 0, 0.08 * k, 2 * k, 0, 0.3 * turn]],
  [1.5, [-0.95 * k, 0.03, 0.45 * k, 9 * k, -0.7 * turn, 2.6 * turn]],
  [3, [-0.8 * k, 0.02, 0.42 * k, 8.2 * k, -0.6 * turn, 2.0 * turn]],
  [8, [-0.25 * k, 0, 0.08 * k, 1.9 * k, 0, 0.3 * turn]],
  [13, [0.06 * k, 0, -0.06 * k, -1.0 * k, 0.1 * turn, -0.5 * turn]],
  [20, [0, 0, 0.01, 0.2 * k, 0, 0.1 * turn]],
  [28, [0, 0, 0, 0, 0, 0]],
];
const pull = [[0, 1], [4, 1], [8, 0]];
const SHOOT = {
  ...still, name: "shootb1", frames: 31, fps: 60, base: [[0, HIP]], gun: kick(1, 1), trigger: pull,
  bolt: [[0, 0.6], [1, 1.4], [2.5, 1.4], [5, 0], [30, 0]],
  parts: { hammer: [[0, { turn: [-18, 0, 0] }], [1.2, { turn: [34, 0, 0] }], [5, { turn: [34, 0, 0] }], [9, {}], [30, {}]] },
};
// the magazine's last round: the slide stays back, the gun settles later
const LAST = { ...SHOOT, name: "shootblast", gun: kick(1.12, 1.2), bolt: [[0, 0.6], [1, 1.4], [30, 1.4]] };
const raised = (clip, name, k) => ({
  ...clip, name, base: [[0, RAISED]], stance: TO_RAISED, gun: kick(k, 0.5).map(([f, v]) => [f, [v[0], ...v.slice(1)]]),
});

// ---- draw: up from the hip on the right, the left hand closing on the right one -------------------------------------------
const DRAW = {
  name: "drawb", frames: 31, fps: 40, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-3.5, -2.2, -8, -46, 6, 22]],
    [4, [-2.2, -1.1, -3.8, -18, 5, 14]],
    [9, [0.3, -0.05, 0.45, 9, 1, -4]],
    [13, [0.35, 0.05, 0.3, 4, 0, -2]],
    [18, [-0.08, 0, -0.14, -1.2, 0, 0.6]],
    [24, [0, 0, 0.02, 0.2, 0, 0]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(12, { period: 8, decay: 4 }), by: [0.1, -0.12, 0.06, 0.9, -0.8, 1.6] }],
  left: [[0, { hold: "low" }], [4, { hold: "low", by: [1, -1, 3] }], [9, { hold: "support", by: [-0.6, 1.9, -1.6] }], [12, { hold: "support" }], [30, { hold: "support" }]],
  fingers: [[0, "open"], [8, "open"], [13, "support"], [30, "support"]],
  bolt: [[0, 0]],
};

// ---- the reload: 1.5 s, the game's own ------------------------------------------------------------------------------------
const RELOAD = {
  name: "reload", frames: 60, fps: 40, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [3, [-0.2, 0, -0.25, -2, 0, -3]],                  // a dip, the thumb on the catch
    [8, [-1.4, -0.3, 1.9, 17, 8, 15]],                 // flicked up: the magazine flies out below
    [13, [-1.7, -0.4, 2.0, 14, 9, 20]],
    [18, [-1.9, -0.5, 1.7, 10, 9, 17]],                // sinks while the hand is at the pouch
    [24, [-1.6, 0, 3.2, 17, 10, 21]],               // turned up to meet the new one
    [30, [-1.6, 0, 3.0, 15, 10, 20]],
    [37, [-1.2, -0.1, 2.3, 12, 8, 12]],
    [43, [-0.4, 0, 1.2, 5, 3, 2]],
    [50, [0.05, 0, -0.1, -0.8, 0, -1]],
    [59, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [
    { f: ring(5, { period: 7, decay: 4 }), by: [0, 0, 0.15, 1.6, 0, -1.5] },
    { f: ring(28.5, { period: 5, decay: 2.5 }), by: [0, 0, 0.1, 0.7, 0, 0.7] },
    { f: ring(31.5, { period: 8, decay: 4.5 }), by: [0, 0, 0.65, 4.2, 0, -2.5] }, // the palm drives it home
    { f: ring(43, { period: 7, decay: 4 }), by: [0.35, 0, -0.1, -3.0, 0.3, 1.8] },  // the slide runs home
  ],
  mag: [
    [0, {}], [4, {}], [5.5, { slide: 1.2 }], [8, { slide: 4.6, by: [0, 0.1, 0] }],
    [13, { on: "eye", by: [-1.5, 1.2, -13], turn: [-24, 0, 10] }],
    [16, { on: "eye", by: [-1.5, 5, -10], turn: [-20, 0, 0] }],
    [19, { on: "eye", by: [-1, 5, -8.5], turn: [-20, 0, 0] }],
    [26, { slide: 5.6, by: [0.2, 0.9, 0], turn: [-9, 0, 5] }],
    [28.5, { slide: 4.3, turn: [-2, 0, 0] }], [29.5, { slide: 3.9 }], [32, { slide: 0 }], [59, {}],
  ],
  left: [
    [0, { hold: "support" }], [2, { hold: "support" }],
    [8, { hold: "low", by: [1.5, 0.5, 3] }], [13, { hold: "low", by: [0, 2.5, 0] }],
    [17, { hold: "mag" }], [33.5, { hold: "mag" }],
    [37.5, { hold: "support", by: [-0.6, 1.7, -1.9] }], [42, { hold: "support" }], [59, { hold: "support" }],
  ],
  fingers: [[0, "support"], [1, "support"], [5, "open"], [14, "open"], [18, "mag"], [33, "mag"], [36.5, "open"], [42.5, "support"], [59, "support"]],
  sounds: [[1, SND("handle")], [3, SND("magout")], [14, SND("pouch")], [28, SND("magin")], [42, SND("slide")]], // make_reload_sounds.py is timed on these
  bolt: [[0, 0], [2, 0], [3.5, 1.4], [42, 1.4], [43.2, 0], [59, 0]],
};
const RELOAD2 = {
  ...RELOAD, name: "reloadb", base: [[0, RAISED], [9, HIP], [38, HIP], [50, RAISED]],
  stance: [[0, TO_RAISED], [9, [0, 0, 0]], [38, [0, 0, 0]], [50, TO_RAISED], [59, TO_RAISED]],
};

// ---- from the low stance to the raised one and back -----------------------------------------------------------------------
const turnOver = (name, from, to, a, b) => ({
  ...still, name, frames: 21, fps: 60, base: [[0, a], [13, b], [20, b]], stance: [[0, from], [13, to], [20, to]],
  gun: [[0, [0, 0, 0, 0, 0, 0]], [6, [-0.5, 0, -0.25, 2.5, 0, 3 * Math.sign(to[1] - from[1])]], [14, [0.08, 0, 0.08, -0.6, 0, -0.5]], [20, [0, 0, 0, 0, 0, 0]]],
});

/** By the sequence's number in the donor (v_mk23's thirteen, names and order kept). */
export const CLIPS = {
  0: IDLE, 1: SHOOT, 2: { ...SHOOT, name: "shootb2" }, 3: LAST, 4: DRAW, 5: IDLE2,
  6: raised(SHOOT, "shootc1", 0.8), 7: raised(SHOOT, "shootc2", 0.8), 8: raised(LAST, "shootclast", 0.9),
  9: turnOver("change", [0, 0, 0], TO_RAISED, HIP, RAISED), 10: turnOver("rechange", TO_RAISED, [0, 0, 0], RAISED, HIP),
  11: RELOAD, 12: RELOAD2,
};
