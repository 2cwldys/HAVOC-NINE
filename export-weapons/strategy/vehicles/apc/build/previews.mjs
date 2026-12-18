// SMAK's own pictures of the APC's .mdl files: what the game will draw (shape, paint, bones and poses; not the game's light).
//
//   node previews.mjs [--out <folder>] [--player <a TS player .mdl>]
//
//   smak_damage.png        every colour at every damage state (skins 0..8) and burnt (9), front three-quarter
//   smak_damage_side.png   the same from the right side (the torn appliqué plates are real holes: a masked texture)
//   smak_skin_<n>.png      skins 0, 1, 2 (whole), 8 (Insurrection heavily damaged), 9 (burnt), larger
//   smak_sheet.png         six views of skin 0
//   smak_aim.png           the turret turned (controller 0), the MG raised (controller 1), the front wheels steered (2, 3)
//   smak_ramp.png          ramp_open frame by frame from the side; smak_deployed.png: deployed, from behind
//   smak_drive.png         the drive sequence: the wheels turning (a third of a turn apart)
//   smak_fx.png            the fx points of rig.json (magenta) and the spawn points behind the ramp (also magenta, on the ground)
//   smak_wreck.png         st_apc_wreck.mdl upright and rolled onto its side, in its four skins
//   smak_scale.png         beside a TS player model (merc.mdl, 72 tall)
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, ROOT, vehicle, skinOf } from "../../lib/vehicle.mjs";
import { look } from "../../lib/look.mjs";

const { render, sheet, strip, tile, readSequence, poseOf, sequences } = K;
const args = process.argv.slice(2);
const opt = (name, d) => (args.includes(name) ? args[args.indexOf(name) + 1] : d);
const L = look(K, opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_apc"));
const PLAYER = opt("--player", join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl"));
const { rig, BONE } = await vehicle("apc");

const apc = readFileSync(join(OUT, "st_apc.mdl"));
const wreck = readFileSync(join(OUT, "st_apc_wreck.mdl"));
const RAD = Math.PI / 180;
const posedBy = (changes) => {
  const values = readSequence(apc, "idle").frames[0].map((v) => [...v]);
  for (const [bone, [axis, deg]] of Object.entries(changes)) values[BONE[bone]][axis] += deg * RAD;
  return poseOf(apc, values);
};
const Q = { yaw: 35, pitch: 16 };

const grid = L.damageGrid(apc);
const burnt = render(apc, { ...Q, skin: skinOf({ burnt: true }), seq: 0, width: 560, height: 400, zoom: 1.2 });
L.save("smak_damage.png", tile([grid, tile([burnt], 1, ["skin 9: burnt out"])], 1, ["", ""]));
L.save("smak_damage_side.png", L.damageGrid(apc, { yaw: 255, pitch: 6 }));
for (const [skin, what] of [[0, "neutral"], [1, "MSR"], [2, "Insurrection"], [8, "Insurrection heavily damaged"], [9, "burnt"]])
  L.save(`smak_skin_${skin}.png`, tile([render(apc, { ...Q, skin, seq: "idle", width: 1100, height: 760, zoom: 1.3 })], 1, [`st_apc.mdl skin ${skin}: ${what}`]));
L.save("smak_sheet.png", sheet(apc, { seq: "idle", size: 420 }));

// controllers: 0 turret yaw (about z), 1 MG elevation (a negative turn about y raises it), 2 and 3 the front wheels' steering
const views = [
  ["turret 60 left (controller 0 = 60)", posedBy({ turret: [5, 60] }), Q],
  ["MG raised 40 (controller 1 = 40)", posedBy({ gun: [4, -40] }), { view: "side", zoom: 1.0 }],
  ["front wheels steered 25 left (controllers 2, 3)", posedBy({ wheel_l1: [5, 25], wheel_r1: [5, 25] }), { yaw: 15, pitch: 6, zoom: 2.4, target: [100, 0, 22] }],
  ["turret -90, MG raised 15", posedBy({ turret: [5, -90], gun: [4, -15] }), { yaw: 330, pitch: 14 }],
];
L.save("smak_aim.png", tile(views.map(([, pose, v]) => render(apc, { zoom: 1.15, ...v, pose, width: 560, height: 420 })), 2, views.map((v) => v[0])));
L.save("smak_ramp.png", strip(apc, { seq: "ramp_open", count: 6, cols: 3, view: "side", width: 380, height: 260, zoom: 1.6, target: [-140, 0, 40] }));
L.save("smak_deployed.png", tile([render(apc, { yaw: 200, pitch: 14, seq: "deployed", width: 900, height: 600, zoom: 1.2 })], 1, ["deployed (the ramp down, the doorway behind it), from behind"]));
L.save("smak_drive.png", strip(apc, { seq: "drive", count: 4, cols: 4, view: "side", width: 380, height: 260, zoom: 3, target: [52, 66, 19] }));

const markers = [...rig.fx.map((f) => f.at), ...rig.spawn];
const fx = L.markers(apc, markers, 3);
L.save("smak_fx.png", tile([
  render(fx, { yaw: 40, pitch: 22, width: 800, height: 560, zoom: 1.0, seq: null, cull: false }),
  render(fx, { yaw: 220, pitch: 22, width: 800, height: 560, zoom: 1.0, seq: null, cull: false }),
], 2, [`rig.json fx: ${rig.fx.length} points, spawn: ${rig.spawn.length} (magenta), front left`, "back right"]));

const WRECKS = ["skin 0 burnt", "1 old, rusted", "2 old, faded MSR blue", "3 old, faded Insurrection red"];
L.save("smak_wreck.png", tile([
  ...WRECKS.map((_, s) => render(wreck, { ...Q, skin: s, seq: "idle", width: 600, height: 420, zoom: 1.1 })),
  ...WRECKS.map((_, s) => render(wreck, { yaw: 70, pitch: 20, skin: s, seq: "rolled", width: 600, height: 420, zoom: 1.0 })),
], 4, [...WRECKS.map((w) => `upright (seq 0), ${w}`), ...WRECKS.map((w) => `rolled (seq 1), ${w}`)]));

const player = readFileSync(PLAYER);
const idle = Math.max(0, sequences(player).findIndex((s) => /idle/i.test(s.name)));
const both = L.merged([[apc, {}], [player, { seq: idle, move: [176, 50], ground: true }]]);
L.save("smak_scale.png", tile([
  render(both, { view: "side", ground: true, width: 900, height: 420, zoom: 1.1, seq: null }),
  render(both, { yaw: 40, pitch: 12, width: 900, height: 620, zoom: 0.8, target: [30, 20, 45], seq: null }),
], 1, ["st_apc beside merc.mdl (72 tall), from the left", "front three-quarter"]));
