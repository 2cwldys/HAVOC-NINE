// Pictures of the combat shielding in use, made without the game (draw.mjs says how).
//
//     node preview.mjs <what> <output folder> [sprite folder]
//       look      a few stills, to judge a change by
//       life      the three kinds side by side: on, at rest, a hit, off and on again, hits until it cracks, and the end
//       sheet     the same as stills, a row a kind
//       blue      one life of a blue one: a fight, the recharge (faster than in the game), and the end
//       first     the wearer's own view with a gun in hand
//       poses     the shell about one who stands, crouches, lies and dives, about a short and a tall model, and the wearer's own view in three poses
//
// Frames go to <output>/<what>/NNN.png at 15 a second; make-gif.py makes the film of them. Set TS_GAME to the folder that holds models and maps.
// Not shown: the engine's own light on the models (a plain stand-in), muzzle flashes, tracers, blood and sound.
import { Scene, fitOf, stateAt, save, model, K, add, spin, first, WHAT } from "./draw.mjs";

const FPS = 15;
// where it plays, in h9_tsrp_hive: the eye, the way it looks (degrees), the floor, how bright the map is drawn and the light it throws on a model
const HALL = { eye: [100, -300, 1039], yaw: 0, floor: 979, bright: 2.4, light: [0.72, 0.86, 0.7] };      // Xenon City, before the Green Dragon
const GATE = { eye: [160, 1540, -246], yaw: 165, floor: -306, bright: 2.4, light: [0.95, 0.82, 0.68] }; // by the Insurrection's recruiter
const PLACE = WHAT === "life" || WHAT === "look" ? HALL : GATE;
const ahead = spin([1, 0, 0], PLACE.yaw), across = [ahead[1], -ahead[0], 0], facing = PLACE.yaw + 180;
const stand = (far, aside) => [...add(add(PLACE.eye, ahead, far), across, aside).slice(0, 2), PLACE.floor + 36];
const SMALL = process.env.SMALL ? 12 : 1; // a check of the script alone: tiny pictures without the map
if (SMALL > 1) Scene.noMap = true;
const size = (n) => Math.ceil(n / SMALL);

const YELLOW = 0, GREEN = 1, BLUE = 2;
const EYE_PRONE = 0; // the eye over the origin of one who lies (pm_shared)
const PEOPLE = [
  { name: "yellow", model: "PMC1", gun: "p_m4.mdl", seq: "idle_twohanded", dim: PLACE.light },
  { name: "green", model: "ins_proletarian", gun: "p_ak47.mdl", seq: "idle_twohanded", dim: PLACE.light },
  { name: "blue", model: "RepuHeavy", gun: "p_m60.mdl", seq: "idle_twohanded", dim: PLACE.light },
];
// where hits come from, in the shell's own directions: ahead, to its left, up
const CHEST = [1, 0.25, 0.35], LEFT = [0.55, 0.85, 0.1], LOW = [1, -0.35, -0.5], HEAD = [0.9, -0.1, 1.1], RIGHT = [0.6, -0.8, 0.25];
const LIFE = [
  [0.6, "on"], [2.6, "hit", 0.12, CHEST], [4.2, "off"], [5.2, "on"],
  [6.4, "hit", 0.12, RIGHT], [6.8, "hit", 0.1, CHEST], [7.1, "hit", 0.12, LOW], [7.9, "hit", 0.12, LEFT], [8.2, "hit", 0.1, HEAD],
  [9.0, "hit", 0.1, CHEST], [9.5, "hit", 0.1, RIGHT], [10.3, "hit", 0.2, CHEST],
];
const shifted = (k) => LIFE.map(([t, ...rest]) => [t + k, ...rest]);
const log = (...a) => console.log(...a);

if (WHAT === "look") {
  const s = new Scene(add(PLACE.eye, [0, 0, 0]), add(stand(150, 0), [0, 0, 4]), 70, size(900), size(500), PLACE.floor, PLACE.bright);
  const trio = (make) => PEOPLE.map((p, i) => ({ ...p, at: stand(150, (i - 1) * 62), yaw: facing + (1 - i) * 14, shell: make(i) }));
  let n = 0;
  for (const t of [0.9, 1.9, 2.67, 2.85, 8.6, 9.9, 10.4, 10.55, 10.8]) {
    const t0 = Date.now();
    save(n++, s.frame(trio((i) => stateAt(LIFE, t, i, 11 + i * 7)), t));
    log("t", t, Date.now() - t0, "ms");
  }
}

if (WHAT === "life") {
  const s = new Scene(PLACE.eye, add(stand(150, 0), [0, 0, 4]), 70, size(840), size(466), PLACE.floor, PLACE.bright);
  const ev = [0, 0.18, 0.36].map(shifted);
  const people = PEOPLE.map((p, i) => ({ ...p, at: stand(150, (i - 1) * 62), yaw: facing + (1 - i) * 14 }));
  for (let f = 0; f < 12.6 * FPS; f++) save(f, s.frame(people.map((p, i) => ({ ...p, shell: stateAt(ev[i], f / FPS, i, 11 + i * 7) })), f / FPS));
}

if (WHAT === "sheet") {
  const names = ["SWITCHING ON", "ON", "A HIT", "0.2 S LATER", "CRACKS", "NEARLY GONE", "IT BREAKS", "0.25 S LATER", "0.6 S LATER"];
  const at = [0.92, 1.9, 2.64, 2.84, 8.65, 9.95, 10.36, 10.55, 10.9];
  const s = new Scene(add(PLACE.eye, ahead, 30), add(stand(150, 0), [0, 0, 3]), 40, size(300), size(400), PLACE.floor, PLACE.bright);
  const pics = [];
  for (const i of [YELLOW, GREEN, BLUE]) for (const t of at) pics.push(s.frame([{ ...PEOPLE[i], at: stand(150, 0), yaw: facing + 16, shell: stateAt(LIFE, t, i, 11 + i * 7) }], t));
  save("sheet", K.tile(pics, at.length, [...names, ...names, ...names]));
}

if (WHAT === "blue") {
  const s = new Scene(add(PLACE.eye, ahead, 30), add(stand(150, 0), [0, 0, 3]), 46, size(420), size(480), PLACE.floor, PLACE.bright);
  const ev = [
    [0.4, "on"], [1.9, "hit", 0.14, CHEST], [2.5, "hit", 0.14, RIGHT], [2.8, "hit", 0.14, LOW], [3.4, "hit", 0.16, LEFT], [3.8, "hit", 0.17, CHEST],
    [5.2, "recharge"], [10.4, "hit", 0.2, RIGHT], [10.8, "hit", 0.2, CHEST], [11.2, "hit", 0.2, HEAD], [11.6, "hit", 0.2, LOW], [12.5, "hit", 0.3, CHEST],
  ];
  for (let f = 0; f < 14.4 * FPS; f++) save(f, s.frame([{ ...PEOPLE[BLUE], at: stand(150, 0), yaw: facing + 16, shell: stateAt(ev, f / FPS, BLUE, 25) }], f / FPS));
}

if (WHAT === "poses") {
  const s = new Scene(add(add(PLACE.eye, ahead, 14), [0, 0, 6]), add(stand(150, 0), [0, 0, -4]), 56, size(420), size(400), PLACE.floor, PLACE.bright);
  const TWO = { gun: "p_m4.mdl", dim: PLACE.light };
  const HIT = [[0, "on"], [2.8, "hit", 0.14, [1, 0.5, 0.35]], [2.88, "hit", 0.14, RIGHT]]; // his own view shows little but hits
  // over: the player's origin over the floor, 36 for one who stands, 18 for one who crouches or lies
  const CELLS = [
    ["STANDING", { ...TWO, model: "PMC1", seq: "idle_twohanded", over: 36, turn: 24 }],
    ["CROUCHED", { ...TWO, model: "PMC1", seq: "crouch_aim_twohanded", over: 18, turn: 24 }],
    ["PRONE", { ...TWO, model: "PMC1", seq: "slide_f_twohanded", over: 18, turn: 68 }],
    ["A DIVE FORWARD", { ...TWO, model: "PMC1", seq: "dive_f_twohanded", still: 14, over: 40, turn: 68 }],
    ["A DIVE TO THE SIDE", { ...TWO, model: "PMC1", seq: "dive_l_twohanded", still: 14, over: 40, turn: 10 }],
    ["A SHORT MODEL", { ...TWO, model: "hero_small", seq: "idle_twohanded", over: 36, turn: 24 }],
    ["A TALL MODEL", { ...TWO, model: "Kilo", seq: "idle_twohanded", over: 36, turn: 24 }],
  ];
  const pics = [], names = [];
  for (const [name, c] of CELLS) {
    const who = { still: 0, ...c, name, at: add(stand(150, 0), [0, 0, c.over - 36]), yaw: facing + c.turn, shell: { ...stateAt([[0, "on"]], 3, GREEN, 18) } };
    pics.push(s.frame([who], 3));
    names.push(name);
  }
  // his own view: the eye over the origin as TS has it, the shell by the same pose
  for (const [name, seq, over, high] of [["OWN VIEW, STANDING", "idle_twohanded", 36, 28], ["OWN VIEW, CROUCHED", "crouch_aim_twohanded", 18, 12], ["OWN VIEW, PRONE", "slide_f_twohanded", 18, EYE_PRONE]]) {
    const at = [PLACE.eye[0], PLACE.eye[1], PLACE.floor + over], eye = add(at, [0, 0, high]), yaw = PLACE.yaw;
    const v = new Scene(eye, add(eye, ahead, 100), 90, size(420), size(400), PLACE.floor - 400, PLACE.bright);
    const src = model("player/PMC1/PMC1.mdl"), fit = fitOf(K.posed(src, { seq, frame: 0 }).pose, { at, yaw }, eye);
    log(name, "shell", fit.map((n) => n.toFixed(1)).join(" "), "eye", eye.join(" "));
    first([{ ...stateAt(HIT, 3, GREEN, 18), inside: true, look: v.cam.fwd }, fit, yaw]);
    pics.push(v.frame([], 3));
    first(null);
    names.push(name);
  }
  save("poses", K.tile(pics, 5, names));
}

if (WHAT === "first") {
  // the game's eye on a 16:9 screen; the weapon is drawn after the shell and over it, as the engine does
  const eye = [PLACE.eye[0], PLACE.eye[1], PLACE.floor + 64], w = size(800), h = size(450);
  const g = K.gameEye({ screen: "16:9", fov: 90, width: w * 2 });
  const s = new Scene(eye, add(add(eye, ahead, 100), [0, 0, -4]), g.fov, w, h, PLACE.floor - 400, PLACE.bright);
  const gun = model("v_ak47.mdl");
  const guns = [0, 6, 12, 18, 24, 30].map((frame) => {
    const img = K.render(gun, { view: "first", seq: 0, frame, width: w * 2, height: h * 2, fov: g.fov, near: 1, background: [0, 0, 0], depth: true, cull: "solid" });
    const depth = new Float32Array(w * h * 4);
    for (let y = 0; y < h * 2; y++) for (let x = 0; x < w * 2; x++) depth[y * w * 2 + x] = Math.min(1e9, img.depth[y * img.dots * w * 2 * img.dots + x * img.dots]);
    return { rgba: img.rgba, depth, dim: PLACE.light };
  });
  const yaw = facing + 180, FRONT = [1, 0.5, 0.35];
  const ev = [[0.5, "on"], [2.4, "hit", 0.14, FRONT], [3.8, "hit", 0.12, LEFT], [5.0, "hit", 0.14, RIGHT], [5.4, "hit", 0.14, CHEST], [5.8, "hit", 0.12, LEFT], [7.6, "hit", 0.14, RIGHT], [8.8, "hit", 0.25, CHEST]];
  const fit = [eye[0], eye[1], PLACE.floor + 37, 0, 0, 1, 25, 41];
  for (let f = 0; f < 10.6 * FPS; f++) {
    const t = f / FPS;
    first([{ ...stateAt(ev, t, BLUE, 25), inside: true, look: s.cam.fwd }, fit, yaw]);
    save(f, s.frame([], t, guns[Math.floor(t * 6) % 6]));
  }
}
