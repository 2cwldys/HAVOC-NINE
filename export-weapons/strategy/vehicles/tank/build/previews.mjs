// SMAK's own pictures of the finished .mdl files: what the game will draw (shape, paint, bones and poses; not the game's light).
//
//   node previews.mjs [--out <folder>] [--player <a TS player .mdl>]
//
//   smak_damage.png         every colour at every damage state (skins 0..8 by the formula) and burnt (9), front three-quarter
//   smak_damage_side.png    the same from the left side, where the torn skirts show (real holes: a masked texture)
//   smak_skin_<n>.png       skins 0, 1, 2 (whole), 5 (MSR heavily damaged) and 9 (burnt), larger
//   smak_sheet.png          six views of skin 0
//   smak_aim.png            the turret turned 45 degrees (controller 0), the gun raised 18 (controller 1), both, and the gun down
//   smak_fire.png           the "fire" sequence frame by frame, from the side
//   smak_treads.png         the tread phases (skins 0, 10, 20), close on the track
//   smak_fx.png             the fx points of rig.json (smoke and sparks) marked in magenta, and attachments 8..11
//   smak_wreck.png          st_tank_wreck.mdl: its four skins from behind (the thrown track), the front three-quarter, the front
//   smak_scale.png          beside a TS player model (merc.mdl, 72 tall), from the side and the front three-quarter
// The poses use the very bone values the controllers change (turret: about z; gun: about y), as the engine adds them.
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, ROOT, vehicle, skinOf } from "../../lib/vehicle.mjs";
import { look } from "../../lib/look.mjs";

const { render, sheet, strip, tile, readSequence, poseOf, sequences } = K;
const args = process.argv.slice(2);
const opt = (name, d) => (args.includes(name) ? args[args.indexOf(name) + 1] : d);
const L = look(K, opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_tank"));
const PLAYER = opt("--player", join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl"));
const { rig, BONE } = await vehicle("tank");

const tank = readFileSync(join(OUT, "st_tank.mdl"));
const wreck = readFileSync(join(OUT, "st_tank_wreck.mdl"));
const RAD = Math.PI / 180;
/** The idle's first frame with the turret turned `yaw` degrees and the gun raised `elev` degrees, as matrices. */
const aimed = (yaw, elev) => {
  const values = readSequence(tank, "idle").frames[0].map((v) => [...v]);
  values[BONE.turret][5] += yaw * RAD;
  values[BONE.gun][4] -= elev * RAD; // a negative turn about y raises the muzzle
  return poseOf(tank, values);
};
const Q = { yaw: 35, pitch: 16 };

// the damage states: the grid, then from the side (the skirts), then some alone
const grid = L.damageGrid(tank);
const burnt = render(tank, { ...Q, skin: skinOf({ burnt: true }), seq: 0, width: 560, height: 400, zoom: 1.2 });
L.save("smak_damage.png", tile([grid, tile([burnt], 1, ["skin 9: burnt out"])], 1, ["", ""]));
L.save("smak_damage_side.png", L.damageGrid(tank, { yaw: 72, pitch: 6 }));
for (const [skin, what] of [[0, "neutral"], [1, "MSR"], [2, "Insurrection"], [7, "MSR heavily damaged"], [9, "burnt"]])
  L.save(`smak_skin_${skin}.png`, tile([render(tank, { ...Q, skin, seq: "idle", width: 1100, height: 760, zoom: 1.3 })], 1, [`st_tank.mdl skin ${skin}: ${what}`]));
L.save("smak_sheet.png", sheet(tank, { seq: "idle", size: 420 }));

// aiming: the controllers' bones turned
const views = [
  ["turret 45 left (controller 0 = 45)", aimed(45, 0), Q],
  ["turret 45, from above", aimed(45, 0), { yaw: 0, pitch: 90 }],
  ["gun raised 18 (controller 1 = 18)", aimed(0, 18), { view: "side" }],
  ["turret -60, gun raised 12", aimed(-60, 12), { yaw: 20, pitch: 14 }],
  ["gun down 8 (controller 1 = -8)", aimed(0, -8), { view: "side" }],
  ["turret 180, heavily damaged MSR (skin 7)", aimed(180, 0), { ...Q, skin: 7 }],
];
L.save("smak_aim.png", tile(views.map(([, pose, v]) => render(tank, { ...v, pose, width: 560, height: 420, zoom: 1.15 })), 3, views.map((v) => v[0])));
L.save("smak_fire.png", strip(tank, { seq: "fire", count: 8, cols: 4, view: "side", width: 420, height: 300 }));

// the treads: skins 0, 10 and 20 (the same paint, the track a third of a link on each time), close on the front of the left track
const tread = [0, 1, 2].map((phase) => render(tank, { yaw: 90, pitch: 0, skin: skinOf({ phase }), seq: "idle", zoom: 5, target: [95, 70, 14], width: 420, height: 300 }));
L.save("smak_treads.png", tile(tread, 3, ["tread phase 0 (skin 0)", "phase 1 (skin 10)", "phase 2 (skin 20)"]));

// the fx points
const fx = L.markers(tank, rig.fx.map((f) => f.at), 3);
L.save("smak_fx.png", tile([
  render(fx, { yaw: 40, pitch: 22, width: 800, height: 560, zoom: 1.2, seq: null, cull: false }),
  render(fx, { yaw: 220, pitch: 22, width: 800, height: 560, zoom: 1.2, seq: null, cull: false }),
], 2, [`rig.json fx: ${rig.fx.length} points (magenta), front left`, "back right"]));

// the wreck
const WRECKS = ["wreck skin 0 burnt", "1 old, rusted", "2 old, faded MSR blue", "3 old, faded Insurrection red"];
L.save("smak_wreck.png", tile([
  ...WRECKS.map((_, s) => render(wreck, { yaw: 215, pitch: 18, skin: s, width: 640, height: 440, zoom: 1.1 })),
  render(wreck, { ...Q, width: 640, height: 440, zoom: 1.1 }),
  render(wreck, { view: "front", ground: true, width: 640, height: 440, zoom: 1.1 }),
], 2, [...WRECKS, "skin 0, front three-quarter", "from the front: listing on its bare right wheels"]));

// beside a TS player, stood on the ground before the left track
const player = readFileSync(PLAYER);
const idle = Math.max(0, sequences(player).findIndex((s) => /idle/i.test(s.name)));
const both = L.merged([[tank, {}], [player, { seq: idle, move: [178, 62], ground: true }]]);
L.save("smak_scale.png", tile([
  render(both, { view: "side", ground: true, width: 900, height: 420, zoom: 1.1, seq: null }),
  render(both, { yaw: 40, pitch: 12, width: 900, height: 620, zoom: 0.8, seq: null }),
], 1, ["st_tank beside merc.mdl (72 tall), from the left", "front three-quarter"]));
