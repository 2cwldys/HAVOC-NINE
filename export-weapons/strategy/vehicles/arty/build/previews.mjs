// SMAK's own pictures of the artillery piece's .mdl files: what the game will draw (shape, paint, bones and poses; not its light).
//
//   node previews.mjs [--out <folder>] [--player <a TS player .mdl>]
//
//   smak_damage.png        every colour at every damage state (skins 0..8) and burnt (9), front three-quarter
//   smak_damage_side.png   the same from the right side (the torn fenders and gun house plates are real holes: a masked texture)
//   smak_skin_<n>.png      skins 0, 1, 2 (whole), 4 (MSR damaged), 8 (Insurrection heavily damaged), 9 (burnt), larger
//   smak_sheet.png         six views of skin 0
//   smak_aim.png           the gun at 0, 35 and 70 degrees (controller 1), the gun house turned (controller 0), the wheels steered
//   smak_clear.png         the barrel over the cab: in the travel lock (0), traversing at the lowest safe elevation, from above
//   smak_deployed.png      deployed (legs and spade down) with the gun laid, from the back three-quarter and the side
//   smak_deploy.png        the deploy sequence: the spade and legs going down (back three-quarter)
//   smak_fire.png          the fire sequence: the barrel's recoil and the hull rocking on its legs (side)
//   smak_drive.png         the drive sequence: the wheels turning
//   smak_fx.png            the fx points of rig.json (magenta)
//   smak_wreck.png         st_arty_wreck.mdl in its four skins, from two sides
//   smak_scale.png         beside a TS player model (merc.mdl, 72 tall), from the side and the front three-quarter
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, ROOT, vehicle } from "../../lib/vehicle.mjs";
import { look } from "../../lib/look.mjs";

const { render, sheet, strip, tile, readSequence, poseOf, sequences } = K;
const args = process.argv.slice(2);
const opt = (name, d) => (args.includes(name) ? args[args.indexOf(name) + 1] : d);
const L = look(K, opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_arty"));
const PLAYER = opt("--player", join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl"));
const { rig, BONE } = await vehicle("arty");

const arty = readFileSync(join(OUT, "st_arty.mdl"));
const wreck = readFileSync(join(OUT, "st_arty_wreck.mdl"));
const RAD = Math.PI / 180;
/** A sequence's first frame with the gun house turned `yaw` (controller 0) and the gun raised `elev` (controller 1), as the engine adds them. */
const aimed = (yaw, elev, seq = "idle", f = 0) => {
  const values = readSequence(arty, seq).frames[f].map((v) => [...v]);
  values[BONE.turret][5] += yaw * RAD;
  values[BONE.gun][4] -= elev * RAD; // a negative turn about y raises the muzzle
  return poseOf(arty, values);
};
const Q = { yaw: 35, pitch: 16 };
const BACK = { yaw: 215, pitch: 18 };

L.save("smak_damage.png", L.damageGrid(arty));
L.save("smak_damage_side.png", L.damageGrid(arty, { yaw: 255, pitch: 6 }));
for (const [skin, what] of [[0, "neutral"], [1, "MSR"], [2, "Insurrection"], [4, "MSR damaged"], [8, "Insurrection heavily damaged"], [9, "burnt"]])
  L.save(`smak_skin_${skin}.png`, tile([render(arty, { ...Q, skin, seq: "idle", width: 1100, height: 760, zoom: 1.3 })], 1, [`st_arty.mdl skin ${skin}: ${what}`]));
L.save("smak_sheet.png", sheet(arty, { seq: "idle", size: 420 }));

const views = [
  ["gun at 0 (controller 1 = 0): in the travel lock", aimed(0, 0), { view: "side" }],
  ["gun at 35", aimed(0, 35), { view: "side" }],
  ["gun at 70", aimed(0, 70), { view: "side" }],
  ["gun at -5 over the back (controller 0 = 180)", aimed(180, -5), { view: "side" }],
  ["gun house 60 left, gun at 10", aimed(60, 10), Q],
  ["gun house -120, gun at 35, deployed", aimed(-120, 35, "deployed"), { yaw: 330, pitch: 14 }],
  ["gun house 90, gun at 70, deployed", aimed(90, 70, "deployed"), BACK],
  ["front wheels steered 25 left (controllers 2, 3)", poseOf(arty, readSequence(arty, "idle").frames[0].map((v, i) => (i === BONE.wheel_l1 || i === BONE.wheel_r1 ? v.map((x, k) => (k === 5 ? x + 25 * RAD : x)) : [...v]))), { yaw: 30, pitch: 12, zoom: 1.6, target: [110, 0, 30] }],
];
L.save("smak_aim.png", tile(views.map(([, pose, v]) => render(arty, { zoom: 1.15, ...v, pose, width: 560, height: 420 })), 2, views.map((v) => v[0])));

const clear = [
  ["straight ahead at 0: resting in the travel lock", aimed(0, 0), { yaw: 90, pitch: 4, zoom: 2.2, target: [100, 0, 104] }],
  ["20 left at 2: clears the lock's arms", aimed(20, 2), { yaw: 60, pitch: 6, zoom: 2.0, target: [90, 30, 104] }],
  ["45 left at 0, from above", aimed(45, 0), { yaw: 0, pitch: 90, zoom: 1.1 }],
  ["90 left at -5, from the front", aimed(90, -5), { view: "front", zoom: 1.1 }],
];
L.save("smak_clear.png", tile(clear.map(([, pose, v]) => render(arty, { ...v, pose, width: 560, height: 420 })), 2, clear.map((v) => v[0])));

L.save("smak_deployed.png", tile([
  render(arty, { ...BACK, pose: aimed(15, 40, "deployed"), width: 900, height: 620, zoom: 1.05 }),
  render(arty, { view: "side", pose: aimed(0, 40, "deployed"), width: 900, height: 620, zoom: 1.05, ground: true }),
  render(arty, { yaw: 180, pitch: 10, pose: aimed(0, 20, "deployed"), width: 900, height: 620, zoom: 1.2 }),
  render(arty, { yaw: 150, pitch: 8, pose: aimed(0, 20, "deployed"), width: 900, height: 620, zoom: 2.4, target: [-175, -60, 25] }),
], 2, ["deployed, gun house 15 left, gun at 40: back three-quarter", "deployed, gun at 40: the left side", "deployed, from behind", "the right leg's pad and the spade on the ground"]));
L.save("smak_deploy.png", strip(arty, { seq: "deploy", count: 6, cols: 3, yaw: 215, pitch: 14, width: 560, height: 400, zoom: 1.5, target: [-130, 0, 50] }));
L.save("smak_deploy_side.png", strip(arty, { seq: "deploy", count: 6, cols: 3, view: "side", width: 560, height: 360, zoom: 1.8, target: [-150, 0, 50], ground: true }));
L.save("smak_fire.png", strip(arty, { seq: "fire", from: 0, to: 7, count: 8, cols: 4, view: "side", width: 480, height: 320, ground: true }));
L.save("smak_fire_all.png", strip(arty, { seq: "fire", count: 8, cols: 4, view: "side", width: 480, height: 320, ground: true }));
// the recoil at its fullest (frame 3) for each band of elevation, at the band's top and at 70: the breech stays over the floor
const BANDS = [[0, "fire"], [14, "fire"], [22, "fire_mid"], [32, "fire_high"], [45, "fire_top"], [70, "fire_top"]];
L.save("smak_fire_elev.png", tile(BANDS.map(([e, s]) => render(arty, { pose: aimed(0, e, s, 3), yaw: 200, pitch: 6, width: 520, height: 360, zoom: 3.2, target: [-45, 0, 95] })), 3,
  BANDS.map(([e, s]) => `${s} at ${e} degrees, frame 3 (fullest recoil), from behind`)));
L.save("smak_drive.png", strip(arty, { seq: "drive", count: 4, cols: 4, view: "side", width: 380, height: 260, zoom: 3, target: [110, 52, 20] }));

const fx = L.markers(arty, rig.fx.map((f) => f.at), 3);
L.save("smak_fx.png", tile([
  render(fx, { yaw: 40, pitch: 22, width: 800, height: 560, zoom: 1.0, seq: null, cull: false }),
  render(fx, { yaw: 220, pitch: 22, width: 800, height: 560, zoom: 1.0, seq: null, cull: false }),
], 2, [`rig.json fx: ${rig.fx.length} points (magenta), front left`, "back right"]));

const WRECKS = ["skin 0 burnt", "1 old, rusted", "2 old, faded MSR blue", "3 old, faded Insurrection red"];
L.save("smak_wreck.png", tile([
  ...WRECKS.map((_, s) => render(wreck, { ...Q, skin: s, seq: "idle", width: 600, height: 420, zoom: 1.0 })),
  ...WRECKS.map((_, s) => render(wreck, { yaw: 230, pitch: 22, skin: s, seq: "idle", width: 600, height: 420, zoom: 1.0 })),
], 4, [...WRECKS.map((w) => `front left, ${w}`), ...WRECKS.map((w) => `back right, ${w}`)]));

L.save("smak_wreck_big.png", tile([
  render(wreck, { yaw: 50, pitch: 20, skin: 0, seq: "idle", width: 900, height: 620, zoom: 1.0 }),
  render(wreck, { yaw: 230, pitch: 20, skin: 0, seq: "idle", width: 900, height: 620, zoom: 1.0 }),
  render(wreck, { view: "side", ground: true, skin: 1, seq: "idle", width: 900, height: 420, zoom: 1.0 }),
  render(wreck, { yaw: 310, pitch: 16, skin: 3, seq: "idle", width: 900, height: 620, zoom: 1.0 }),
], 2, ["wreck skin 0 burnt, front left", "back right", "skin 1 old, from the left", "skin 3 old Insurrection, front right"]));

// the crew's points: the eyes (attachments 2, 3) and the seats (4, 5), magenta
const crew = L.markers(arty, rig.attachments.slice(2, 6).map((a) => a.at), 2.5);
L.save("smak_crew.png", tile([
  render(crew, { view: "side", width: 900, height: 500, zoom: 1.0, seq: null, cull: false }),
  render(crew, { yaw: 120, pitch: 30, width: 900, height: 500, zoom: 1.6, target: [20, 10, 100], seq: null, cull: false }),
], 1, ["the eyes and seats (gunner_eye, driver_eye, driver_seat, gunner_seat): from the left", "from behind the gun house"]));

const player = readFileSync(PLAYER);
const idle = Math.max(0, sequences(player).findIndex((s) => /idle/i.test(s.name)));
const both = L.merged([[arty, {}], [player, { seq: idle, move: [185, 95], ground: true }]]);
L.save("smak_scale.png", tile([
  render(both, { view: "side", ground: true, width: 1000, height: 420, zoom: 1.1, seq: null }),
  render(both, { yaw: 40, pitch: 12, width: 1000, height: 640, zoom: 0.85, target: [30, 20, 55], seq: null }),
], 1, ["st_arty beside merc.mdl (72 tall), from the left", "front three-quarter"]));
