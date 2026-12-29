// The S-12 Breaker's own first-person animations, keyed here and played by tools/viewanim onto TS's view-model arms.
// Everything is in the eye's space with the gun at rest (v_m3's idle, frame 0): x ahead, y left, z up; frames at each
// sequence's own rate. GPL-3.0-or-later (it stands on tools/viewanim).
//
// The game plays a shot and a rack by turns, 0.225 s apart, and a reload as three sequences: open, one insert for each shell,
// close, 0.3 s each. Two different sequences are blended for 0.2 s by the client, so a kick or a stroke that is over sooner is
// keyed longer than it is meant to be seen: at 0.1 s half of it shows.
import { mul34 } from "../../../SMAK/src/index.mjs";
import { lay, move, turnAbout } from "../../../tools/viewanim/rig.mjs";
import { ring, unit } from "../../../tools/viewanim/curves.mjs";

const SND = (name) => `h9/breaker/${name}.wav`;
const C = -5.57; // the gun's centre line (y)
const SHELL = [13.5, C, -4.35];

// the shell's nose in the loading port, under the receiver ahead of the trigger guard
const MOUTH = { by: [-0.9, 0, -2.0], turn: [30, 0, 0] };
const onShell = lay(SHELL, [0.05, -0.5, 0.86], [0.95, 0.1, 0.12], [-0.55, -4.9, -1.5]);

export const gunDef = (rig) => ({
  pivot: [6.0, C, -6.2],
  mag: { bone: "bossolo", centre: SHELL, axis: unit([0, 0, 1]) },
  trigger: { bone: "grill", pivot: [9.4, C, -5.0] },
  parts: { pump: { bone: "pompa", pivot: [20.89, C, -4.07] }, bolt: { bone: "winsozz", pivot: [14.4, -6.6, -3.0] } },
  holds: {
    guard: { on: "pump", m: rig.arms.L.restHand },
    shell: { on: "mag", m: onShell },
    // where the hand is when its thumb has sent the shell home
    port: { on: "gun", m: mul34(mul34(move([MOUTH.by[0] + 0.5, 0, MOUTH.by[2] + 0.5]), turnAbout(MOUTH.turn, SHELL)), onShell) },
  },
  grips: {
    guard: null,
    pinch: {
      thumb: [[0, 0, 8], [0, 0, 10], [0, 0, 8]],
      index: [[26, 0, 2], [34, 0, 0], [22, 0, 0]],
      middle: [[30, 0, 0], [38, 0, 0], [24, 0, 0]],
      ring: [[38, 0, -2], [46, 0, 0], [28, 0, 0]],
      little: [[46, 0, -8], [50, 0, 0], [30, 0, 0]],
    },
    push: {
      thumb: [[0, 0, -4], [0, 0, 0], [0, 0, 0]],
      index: [[30, 0, 4], [46, 0, 0], [30, 0, 0]],
      middle: [[34, 0, 0], [50, 0, 0], [32, 0, 0]],
      ring: [[42, 0, -2], [54, 0, 0], [34, 0, 0]],
      little: [[48, 0, -8], [56, 0, 0], [34, 0, 0]],
    },
    open: {
      thumb: [[0, 0, 4], [0, 0, 0], [0, 0, -4]],
      index: [[0, 0, 10], [22, 0, 0], [16, 0, 0]],
      middle: [[2, 0, 4], [26, 0, 0], [18, 0, 0]],
      ring: [[6, 0, -4], [30, 0, 0], [20, 0, 0]],
      little: [[10, 0, -12], [32, 0, 0], [22, 0, 0]],
    },
  },
});

// half a unit to the right of the donor's place: nearer than 4 units the eye's near plane cuts the stock open, and there it is off the screen
const HIP = [0, -0.65, 0, 0.3, 1.6, -1.5];
const LOAD = [0.9, 0.1, 2.6, 13, 9, 38];                // how it is held for the shells: up, its belly towards him
const at = (g, k) => g.map((v, i) => v + (k[i] ?? 0));

const idle = (name) => ({
  name, frames: 91, fps: 30, loops: true, base: [[0, HIP]],
  sway: (f) => {
    const u = (2 * Math.PI * f) / 90;
    const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 1.0), side = Math.sin(u + 1.9);
    return [0.04 * late, 0.06 * side, 0.15 * s, 0.35 * late, 0.2 * side, 0.5 * Math.sin(u - 0.5)];
  },
});

// ---- fire: a hard shove back and up, held until the blend shows it; the rack takes over at frame 13.5 ---------------------------
const shot = (name) => ({
  name, frames: 43, fps: 60, base: [[0, HIP]],
  gun: [
    [0, [-1.2, 0, 1.2, 14, -1, 6]],
    [2.5, [-1.7, -0.4, 1.7, 21, -1.2, 10]],
    [6, [-1.3, -0.4, 1.4, 17, -1.2, 8]],
    [13, [-0.2, 0, 0.4, 4.0, -0.5, 1.5]],
    [22, [0.1, 0, -0.15, -1.2, 0.1, -0.9]],
    [32, [0, 0, 0.02, 0.15, 0, 0.1]],
    [42, [0, 0, 0, 0, 0, 0]],
  ],
  trigger: [[0, 1], [6, 1], [10, 0]],
});

/** The stroke from frame `a`: back at +6 (0.10 s), home at +11.5 (0.19 s), as make_reload_sounds.py's rack.wav; `far` units. */
const stroke = (a, far) => ({
  pump: [[0, {}], [a + 1, {}], [a + 6, { by: [-far, 0, 0] }], [a + 7, { by: [-far, 0, 0] }], [a + 11.5, {}]],
  bolt: [[0, {}], [a + 1.5, {}], [a + 6, { by: [-Math.min(far, 3.1), 0, 0] }], [a + 7, { by: [-Math.min(far, 3.1), 0, 0] }], [a + 11.5, {}]],
});
const strokeRings = (a) => [
  { f: ring(a + 6, { period: 9, decay: 4 }), by: [-0.3, 0, -0.1, 1.6, 0, -2.0] },
  { f: ring(a + 11.5, { period: 9, decay: 4.5 }), by: [0.4, 0, 0, -1.4, 0, 1.6] },
];
const pump = (name) => ({
  name, frames: 37, fps: 60, base: [[0, HIP]],
  gun: [
    [0, [0.3, 0.3, 1.0, 8, 3, 8]],
    [6, [0.6, 0.5, 1.7, 13, 6, 15]],                    // the muzzle up and the gun laid over for the stroke
    [11.5, [0.6, -0.1, 0, -1.6, 1.2, -3]],
    [19, [0.1, 0, -0.1, -0.5, 0, 0.5]],
    [28, [0, 0, 0.01, 0, 0, 0]],
    [36, [0, 0, 0, 0, 0, 0]],
  ],
  rings: strokeRings(0),
  parts: stroke(0, 5.6),
});

// ---- the reload ----------------------------------------------------------------------------------------------------------
const POUCH = { on: "eye", by: [-2.5, 4.5, -8.5], turn: [10, -20, 0] };
const OPEN = {
  name: "reload1", frames: 19, fps: 60, base: [[0, HIP]],
  gun: [[0, [0, 0, 0, 0, 0, 0]], [3, [-0.1, 0, -0.3, -1, 0, 3]], [12, at(LOAD, [0, 0, 0.35, 1.5, 0, 4])], [18, LOAD]],
  mag: [[0, {}], [8, {}], [9, POUCH], [11, POUCH], [18, MOUTH]],
  left: [[0, { hold: "guard" }], [2, { hold: "guard" }], [9, { hold: "shell" }], [18, { hold: "shell" }]],
  fingers: [[0, "guard"], [4, "open"], [8, "open"], [11, "pinch"], [18, "pinch"]],
};
// one shell, begun and ended with its nose in the port: the game's click is at its start, its second one, the shell caught, at 0.13 s
const INSERT = {
  name: "reload2", frames: 19, fps: 60, base: [[0, HIP]],
  gun: [[0, LOAD], [7.5, at(LOAD, [0.25, 0, 0.35, 1.6, -0.3, -2])], [12, at(LOAD, [0, 0, -0.12, -0.6, 0.2, 1.4])], [18, LOAD]],
  mag: [[0, MOUTH], [4, { by: [-0.6, 0, -0.9], turn: [22, 0, 0] }], [7.5, {}], [11.5, {}], [12.5, POUCH], [13.5, POUCH], [18, MOUTH]],
  left: [[0, { hold: "shell" }], [4, { hold: "shell" }], [7.5, { hold: "port" }], [9, { hold: "port" }], [12.5, { hold: "shell" }], [18, { hold: "shell" }]],
  fingers: [[0, "pinch"], [3, "pinch"], [7, "push"], [9, "push"], [11, "open"], [13.5, "pinch"], [18, "pinch"]],
};
// the last one sent in, the hand back on the forend, and one stroke to chamber it
const P = 18;
const CLOSE = {
  name: "reload3", frames: 57, fps: 60, base: [[0, HIP]], sounds: [[P, SND("rack")]],
  gun: [
    [0, LOAD],
    [5, at(LOAD, [0.25, 0, 0.35, 1.6, -0.3, -2])],
    [9, at(LOAD, [0, 0, -0.2, -1, -0.5, -5])],
    [P, [0.5, 0.2, 1.4, 7, 5, 13]],
    [P + 6, [0.6, 0.4, 1.5, 8.5, 5, 11]],
    [P + 11.5, [0.6, -0.1, 0.2, -0.6, 1.4, -3]],
    [P + 20, [0.1, 0, -0.12, -0.7, 0, 0.7]],
    [P + 29, [0, 0, 0.02, 0.1, 0, 0]],
    [56, [0, 0, 0, 0, 0, 0]],
  ],
  rings: strokeRings(P),
  parts: stroke(P, 3.1),
  mag: [[0, MOUTH], [5, {}]],
  left: [[0, { hold: "shell" }], [3, { hold: "shell" }], [5.5, { hold: "port" }], [7.5, { hold: "port" }], [12.5, { hold: "guard", by: [-2, 1.5, -1.8] }], [16.5, { hold: "guard" }], [56, { hold: "guard" }]],
  fingers: [[0, "pinch"], [2, "pinch"], [5, "push"], [7.5, "push"], [10, "open"], [13.5, "open"], [17.5, "guard"], [56, "guard"]],
};

const DRAW = {
  name: "draw", frames: 38, fps: 40, base: [[0, HIP]], sounds: [[1, SND("handle")]],
  gun: [
    [0, [-3, -2, -9.5, 20, -20, 24]],
    [6, [-1.2, -0.9, -3.4, 15, -9, 14]],
    [12, [0.2, 0, 0.5, 6, 0, -4]],
    [18, [0.1, 0, -0.3, -2, 0.3, -2]],
    [25, [0, 0, 0.08, 0.5, 0, 0.6]],
    [31, [0, 0, 0, 0, 0, 0]],
    [37, [0, 0, 0, 0, 0, 0]],
  ],
  rings: [{ f: ring(13, { period: 8, decay: 4 }), by: [0, -0.1, -0.15, -1.0, -0.3, 1.8] }],
  left: [[0, { hold: "guard", by: [-5, 4, -9] }], [5, { hold: "guard", by: [-3, 3, -6] }], [10, { hold: "guard", by: [-0.5, 1.3, -1.8] }], [13, { hold: "guard" }], [37, { hold: "guard" }]],
  fingers: [[0, "open"], [9.5, "open"], [13.5, "guard"], [37, "guard"]],
};

// ---- the blow with the gun, out by frame 4 (the server's hit is at once) ------------------------------------------------------
const STOCK = {
  name: "stock", frames: 31, fps: 30, base: [[0, HIP]],
  gun: [
    [0, [0, 0, 0, 0, 0, 0]],
    [1.5, [-0.6, 0.2, 0.3, 5, 14, -5]],
    [4, [4.8, 2.8, 1.4, 12, 48, -22]],
    [6, [5.1, 3.0, 1.4, 12, 51, -24]],
    [12, [2.4, 1.6, -0.1, 4, 23, -9]],
    [19, [0, 0.1, -0.45, -1.6, 1, 3]],
    [25, [0, 0, 0.06, 0.4, 0, -0.5]],
    [30, [0, 0, 0, 0, 0, 0]],
  ],
};

/** By the sequence's number in the donor (v_m3's eleven, names and order kept). */
export const CLIPS = { 0: idle("idle"), 1: idle("idle2"), 2: OPEN, 3: INSERT, 4: CLOSE, 5: DRAW, 6: shot("shootsemi"), 7: shot("shootpump"), 8: pump("pump"), 9: pump("pump2"), 10: STOCK };
