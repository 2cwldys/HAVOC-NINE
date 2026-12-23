// SMAK's pictures of the finished helicopter .mdl files (node build/previews.mjs [--out <folder>]): what the game will draw (shape,
// paint, bones, poses; not the game's light). Written to --out (default: ../previews).
//   heli_damage.png       every colour at every damage state and burnt, front three-quarter (skins 0..9)
//   heli_damage_side.png  the same from the left side
//   heli_views.png        front three-quarter, side, rear three-quarter, from above, front: skin 0 (neutral), idle
//   heli_sides.png        the MSR (skin 1) and Insurrection (skin 2) whole paints, the MSR and Insurrection heavily damaged (7, 8)
//   heli_rotor.png        the rotor turning: the spin sequence's first and middle frames, the tail rotor's disc
//   heli_scale.png        beside the stock tank (st_tank.mdl, the game's own), from the side and the front three-quarter
//   heli_wreck.png        st_heli_wreck.mdl: its four skins from behind and the front three-quarter
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, ROOT, vehicle } from "./vehicle.mjs";
import { look } from "../../../lib/look.mjs";

const { render, tile, poseOf, readSequence, sequences } = K;
const args = process.argv.slice(2);
const opt = (name, d) => (args.includes(name) ? args[args.indexOf(name) + 1] : d);
const OUTDIR = opt("--out", join(OUT, "previews"));
const L = look(K, OUTDIR);
const TANK = join(ROOT, "export-weapons/strategy/ts/models/h9/strategy/st_tank.mdl");
const { rig, BONE } = await vehicle(".");

const heli = readFileSync(join(OUT, "st_heli.mdl"));
const wreck = readFileSync(join(OUT, "st_heli_wreck.mdl"));
const tank = readFileSync(TANK);
const Q = { yaw: 35, pitch: 16 };
const SZ = { width: 760, height: 500, zoom: 1.15 };

L.save("heli_damage.png", L.damageGrid(heli));
L.save("heli_damage_side.png", L.damageGrid(heli, { yaw: 72, pitch: 6 }));

const views = [
  ["front three-quarter (skin 0)", { ...Q, skin: 0, seq: 0 }],
  ["side, the left (skin 0)", { view: "side", skin: 0, seq: 0 }],
  ["rear three-quarter (skin 0)", { yaw: 215, pitch: 16, skin: 0, seq: 0 }],
  ["from above (skin 0)", { yaw: 0, pitch: 90, skin: 0, seq: 0 }],
  ["front (skin 0)", { view: "front", skin: 0, seq: 0 }],
];
L.save("heli_views.png", tile(views.map(([, o]) => render(heli, { ...SZ, ...o })), 3, views.map((v) => v[0])));

const sides = [
  ["MSR whole (skin 1)", { view: "side", skin: 1 }],
  ["Insurrection whole (skin 2)", { view: "side", skin: 2 }],
  ["MSR heavily damaged (skin 7)", { ...Q, skin: 7 }],
  ["Insurrection heavily damaged (skin 8)", { ...Q, skin: 8 }],
];
L.save("heli_sides.png", tile(sides.map(([, o]) => render(heli, { ...SZ, ...o })), 2, sides.map((v) => v[0])));

// the rotor: the spin sequence (frame 0 and frame 3 of 7) from above and a side view
const spinIdx = Math.max(0, sequences(heli).findIndex((s) => /spin/i.test(s.name)));
L.save("heli_rotor.png", tile([
  render(heli, { yaw: 30, pitch: 40, skin: 1, seq: spinIdx, ...SZ, frame: 0 }),
  render(heli, { yaw: 30, pitch: 40, skin: 1, seq: spinIdx, ...SZ, frame: 3 }),
  render(heli, { view: "side", skin: 1, seq: spinIdx, ...SZ, frame: 0 }),
], 3, ["spin frame 0", "spin frame 3 (a quarter turn on)", "side, skin 1"]));

// beside the stock tank: the helicopter moved 520 units along x (its nose way), both on the ground, side by side in the side view
const both = L.merged([[tank, { seq: 0 }], [heli, { seq: 0, move: [520, 0] }]]);
L.save("heli_scale.png", tile([
  render(both, { view: "side", width: 1100, height: 420, zoom: 1.0, seq: null }),
  render(both, { yaw: 40, pitch: 14, width: 1100, height: 620, zoom: 0.8, seq: null }),
], 1, ["the stock tank (left) and the new helicopter (right), from the left", "front three-quarter"]));

// the installed helicopter (the stand-in, ts\models\h9\strategy\st_heli.mdl) beside the new one, the same angle, not overlapping
const STANDIN = join(ROOT, "export-weapons/strategy/ts/models/h9/strategy/st_heli.mdl");
const standin = readFileSync(STANDIN);
// (each is drawn alone at the same angle and framed to its own size: the merged view blurs the textures of one of them)
const CMP = [["side", { view: "side" }], ["front", { view: "front" }], ["top", { yaw: 0, pitch: 90 }]];
L.save("heli_compare.png", tile(CMP.map(([, o]) => [standin, heli].map((m) => render(m, { ...o, skin: 0, seq: 0, width: 520, height: 300, zoom: 1.1 }))).flat(), 2,
  CMP.flatMap(([n]) => [`installed stand-in, ${n}`, `new, ${n}`])));

// the wreck
const WRECKS = ["wreck skin 0 burnt", "1 old, rusted", "2 old, faded MSR blue", "3 old, faded Insurrection red"];
L.save("heli_wreck.png", tile([
  ...WRECKS.map((_, s) => render(wreck, { yaw: 215, pitch: 18, skin: s, width: 640, height: 440, zoom: 1.1 })),
  render(wreck, { ...Q, width: 640, height: 440, zoom: 1.1 }),
], 2, [...WRECKS, "skin 0, front three-quarter"]));

// close crops of the nose: the glazing and its frame, straight on and from the front three-quarter, each paint
for (const [k, name] of [[0, "neutral"], [1, "msr"], [2, "ins"]]) {
  L.save(`nose_front_${name}.png`, render(heli, { view: "front", skin: k, seq: 0, target: [150, 0, 50], zoom: 5, width: 640, height: 480 }));
  L.save(`nose_34_${name}.png`, render(heli, { yaw: 35, pitch: 16, skin: k, seq: 0, target: [135, 0, 50], zoom: 4, width: 640, height: 480 }));
}
console.log(`pictures in ${OUTDIR}`);
void poseOf; void readSequence; void BONE; void rig;
