// SMAK's own pictures of the light buggy's .mdl files: what the game will draw (shape, paint, bones and poses; not the game's light).
//
//   node previews.mjs [--out <folder>] [--player <a TS player .mdl>]
//
//   smak_damage.png        every colour at every damage state (skins 0..8) and burnt (9), front three-quarter (no crew)
//   smak_damage_side.png   the same from the right side (the torn armour plates are real holes: a masked texture)
//   smak_skin_<n>.png      skins 0, 1, 2 (whole), 4 (MSR damaged), 8 (Insurrection heavily damaged) with both crew; 9 (burnt), empty
//   smak_sheet.png         six views of skin 0, both crew aboard
//   smak_crew.png          the crew bodyparts: body 0 (nobody), 1 (the driver), 2 (the gunner), 3 (both); and the cockpit close
//   smak_aim.png           the ring turned (controller 0), the MG raised and lowered (1), the front wheels steered (2, 3)
//   smak_ring.png          the ring turned all the way round in eight steps, from above: the gunner, his shield and the MG clear
//   smak_drive.png         the drive sequence: the front wheel turning, the body on its springs
//   smak_land.png          the land sequence: the body sinking on the coil-overs and bouncing back
//   smak_fx.png            the fx points of rig.json (magenta)
//   smak_wreck.png         st_buggy_wreck.mdl upright and on its roof, in its four skins
//   smak_scale.png         beside a TS player model (merc.mdl, 72 tall), both crew aboard
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, ROOT, vehicle } from "../../lib/vehicle.mjs";
import { look } from "../../lib/look.mjs";

const { render, sheet, strip, tile, readSequence, poseOf, sequences, posed, textureOf, buildMdl } = K;
const args = process.argv.slice(2);
const opt = (name, d) => (args.includes(name) ? args[args.indexOf(name) + 1] : d);
const L = look(K, opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_buggy"));
const PLAYER = opt("--player", join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl"));
const { rig, BONE } = await vehicle("buggy");

const buggy = readFileSync(join(OUT, "st_buggy.mdl"));
const wreck = readFileSync(join(OUT, "st_buggy_wreck.mdl"));
const RAD = Math.PI / 180;
const BOTH = 3; // body: driver (1) + 2 x gunner (1)
const posedBy = (changes) => {
  const values = readSequence(buggy, "idle").frames[0].map((v) => [...v]);
  for (const [bone, [axis, deg]] of Object.entries(changes)) values[BONE[bone]][axis] += deg * RAD;
  return poseOf(buggy, values);
};
const Q = { yaw: 35, pitch: 16 };

L.save("smak_damage.png", L.damageGrid(buggy));
L.save("smak_damage_side.png", L.damageGrid(buggy, { yaw: 255, pitch: 6 }));
for (const [skin, what, body] of [[0, "neutral", BOTH], [1, "MSR", BOTH], [2, "Insurrection", BOTH], [4, "MSR damaged", BOTH], [8, "Insurrection heavily damaged", BOTH], [9, "burnt", 0]])
  L.save(`smak_skin_${skin}.png`, tile([render(buggy, { ...Q, skin, body, seq: "idle", width: 1100, height: 760, zoom: 1.3 })], 1, [`st_buggy.mdl skin ${skin}: ${what}, body ${body}`]));
L.save("smak_sheet.png", sheet(buggy, { seq: "idle", size: 420, body: BOTH }));

// the crew bodyparts, and the cockpit close up
const crew = [0, 1, 2, 3].map((body) => render(buggy, { yaw: 30, pitch: 14, skin: 1, body, seq: "idle", width: 560, height: 420, zoom: 1.2 }));
crew.push(render(buggy, { yaw: 60, pitch: 18, skin: 2, body: BOTH, seq: "idle", width: 560, height: 420, zoom: 3.0, target: [-10, 8, 60] }));
crew.push(render(buggy, { yaw: 120, pitch: 10, skin: 0, body: BOTH, seq: "idle", width: 560, height: 420, zoom: 3.0, target: [-15, 0, 60] }));
L.save("smak_crew.png", tile(crew, 3, ["body 0: nobody aboard", "body 1: the driver", "body 2: the gunner", "body 3: both", "close: the cockpit (Insurrection)", "close: from behind left (neutral)"]));

// controllers: 0 ring yaw (about z), 1 MG elevation (a negative turn about y raises it), 2 and 3 the front wheels' steering
const views = [
  ["ring 90 left (controller 0 = 90)", posedBy({ turret: [5, 90] }), Q],
  ["MG raised 50 (controller 1 = 50)", posedBy({ gun: [4, -50] }), { view: "side", zoom: 1.0 }],
  ["MG lowered 10 ahead (controller 1 = -10): over the cage", posedBy({ gun: [4, 10] }), { view: "side", zoom: 2.2, target: [-10, 0, 75] }],
  ["front wheels steered 32 left (controllers 2, 3)", posedBy({ wheel_l1: [5, 32], wheel_r1: [5, 32] }), { yaw: 0, pitch: 60, zoom: 2.0, target: [60, 0, 20] }],
  ["ring 180, MG raised 20", posedBy({ turret: [5, 180], gun: [4, -20] }), { yaw: 150, pitch: 14 }],
  ["ring -120, raised 10", posedBy({ turret: [5, -120], gun: [4, -10] }), { yaw: 330, pitch: 14 }],
];
L.save("smak_aim.png", tile(views.map(([, pose, v]) => render(buggy, { zoom: 1.15, ...v, pose, body: BOTH, width: 560, height: 420 })), 3, views.map((v) => v[0])));
const turns = [0, 45, 90, 135, 180, -135, -90, -45];
L.save("smak_ring.png", tile(turns.map((a) => render(buggy, { yaw: 0, pitch: 70, zoom: 2.2, target: [-30, 0, 60], pose: posedBy({ turret: [5, a] }), body: BOTH, width: 420, height: 420 })), 4,
  turns.map((a) => `ring ${a}`)));
L.save("smak_drive.png", strip(buggy, { seq: "drive", count: 4, cols: 4, view: "side", width: 380, height: 260, zoom: 2.6, target: [68, 47, 22], body: BOTH }));
L.save("smak_land.png", strip(buggy, { seq: "land", count: 8, cols: 4, view: "side", width: 420, height: 260, zoom: 1.1, ground: true, body: BOTH }));

const markers = rig.fx.map((f) => f.at);
const fx = L.markers(buggy, markers, 2.5);
L.save("smak_fx.png", tile([
  render(fx, { yaw: 40, pitch: 22, width: 800, height: 560, zoom: 1.0, seq: null, cull: false }),
  render(fx, { yaw: 220, pitch: 22, width: 800, height: 560, zoom: 1.0, seq: null, cull: false }),
], 2, [`rig.json fx: ${rig.fx.length} points (magenta), front left`, "back right"]));

const WRECKS = ["skin 0 burnt", "1 old, rusted", "2 old, faded MSR blue", "3 old, faded Insurrection red"];
L.save("smak_wreck.png", tile([
  ...WRECKS.map((_, s) => render(wreck, { ...Q, skin: s, seq: "idle", width: 600, height: 420, zoom: 1.0 })),
  ...WRECKS.map((_, s) => render(wreck, { yaw: 70, pitch: 20, skin: s, seq: "rolled", width: 600, height: 420, zoom: 1.0 })),
], 4, [...WRECKS.map((w) => `upright (seq 0), ${w}`), ...WRECKS.map((w) => `on its roof (seq 1), ${w}`)]));

// look.mjs's merged(), with the bodies chosen: the crew aboard beside the player
const merged = (list) => {
  const meshes = [];
  for (const [mdl, o = {}] of list) {
    const { tris } = posed(mdl, { seq: o.seq ?? 0, skin: o.skin ?? 0, body: o.body ?? 0 });
    const low = o.ground ? Math.min(...tris.flatMap((t) => t.c.map((c) => c.p[2]))) : 0;
    const move = o.move ?? [0, 0];
    const byTex = new Map();
    for (const t of tris) {
      if (!byTex.has(t.tex.name)) byTex.set(t.tex.name, { texture: textureOf(mdl, t.tex.name), tris: [] });
      byTex.get(t.tex.name).tris.push(t.c.map((c) => ({ p: [c.p[0] + move[0], c.p[1] + move[1], c.p[2] - low], uv: [c.u / t.tex.width, c.v / t.tex.height] })).reverse());
    }
    meshes.push(...byTex.values());
  }
  return buildMdl({ name: "merged.mdl", bodyparts: [{ name: "all", models: [{ name: "all", meshes }] }], quiet: true });
};
const player = readFileSync(PLAYER);
const idle = Math.max(0, sequences(player).findIndex((s) => /idle/i.test(s.name)));
const both = merged([[buggy, { body: BOTH, skin: 1 }], [player, { seq: idle, move: [130, 40], ground: true }]]);
L.save("smak_scale.png", tile([
  render(both, { view: "side", ground: true, width: 900, height: 420, zoom: 1.1, seq: null }),
  render(both, { yaw: 40, pitch: 12, width: 900, height: 620, zoom: 0.8, target: [30, 20, 45], seq: null }),
], 1, ["st_buggy (MSR, both crew) beside merc.mdl (72 tall), from the left", "front three-quarter"]));
