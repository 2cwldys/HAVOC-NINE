// SMAK's own pictures of the finished .mdl files: what the game will draw (shape, paint, bones and poses; not the game's light).
//
//   node previews.mjs [--out <folder>] [--player <a TS player .mdl>]
//
//   smak_skins.png        the four paints (skins 0 neutral, 1 MSR, 2 Insurrection, 3 burnt), front three-quarter
//   smak_skin_<n>.png     each paint alone, larger
//   smak_sheet.png        six views of skin 0
//   smak_aim.png          the turret turned 45 degrees (controller 0), the gun raised 18 (controller 1), both, and the gun down
//   smak_fire.png         the "fire" sequence frame by frame, from the side
//   smak_treads.png       the tread phases (skins 0, 4, 8), close on the track
//   smak_wreck.png        st_tank_wreck.mdl: its four skins from behind (the thrown track), the front three-quarter, the front
//   smak_scale.png        beside a TS player model (merc.mdl, 72 tall), from the side and the front three-quarter
// The poses use the very bone values the controllers change (turret: about z; gun: about y), as the engine adds them.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, ROOT, BONE } from "./common.mjs";

const { render, sheet, strip, tile, png, label, readSequence, poseOf, posed, textureOf, buildMdl, sequences } = K;
const args = process.argv.slice(2);
const opt = (name, d) => (args.includes(name) ? args[args.indexOf(name) + 1] : d);
const DIR = opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_tank");
const PLAYER = opt("--player", join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl"));
mkdirSync(DIR, { recursive: true });

const tank = readFileSync(join(OUT, "st_tank.mdl"));
const wreck = readFileSync(join(OUT, "st_tank_wreck.mdl"));
const save = (name, img) => {
  const path = join(DIR, name);
  writeFileSync(path, png(img.width, img.height, img.rgba));
  console.log(path);
};
const RAD = Math.PI / 180;
/** The idle's first frame with the turret turned `yaw` degrees and the gun raised `elev` degrees, as matrices. */
const aimed = (yaw, elev) => {
  const values = readSequence(tank, "idle").frames[0].map((v) => [...v]);
  values[BONE.turret][5] += yaw * RAD;
  values[BONE.gun][4] -= elev * RAD; // a negative turn about y raises the muzzle
  return poseOf(tank, values);
};
const Q = { yaw: 35, pitch: 16 };

// the four paints
const SKINS = ["0 neutral", "1 MSR (blue)", "2 Insurrection (red)", "3 burnt"];
save("smak_skins.png", tile(SKINS.map((_, s) => render(tank, { ...Q, skin: s, seq: "idle", width: 640, height: 440, zoom: 1.25 })), 2, SKINS));
SKINS.forEach((name, s) => save(`smak_skin_${s}.png`, tile([render(tank, { ...Q, skin: s, seq: "idle", width: 1100, height: 760, zoom: 1.3 })], 1, [`st_tank.mdl skin ${name}`])));
save("smak_sheet.png", sheet(tank, { seq: "idle", size: 420 }));

// aiming: the controllers' bones turned
const views = [
  ["turret 45 left (controller 0 = 45)", aimed(45, 0), Q],
  ["turret 45, from above", aimed(45, 0), { yaw: 0, pitch: 90 }],
  ["gun raised 18 (controller 1 = 18)", aimed(0, 18), { view: "side" }],
  ["turret -60, gun raised 12", aimed(-60, 12), { yaw: 20, pitch: 14 }],
  ["gun down 8 (controller 1 = -8)", aimed(0, -8), { view: "side" }],
  ["turret 180 (backwards)", aimed(180, 0), Q],
];
save("smak_aim.png", tile(views.map(([, pose, v]) => render(tank, { ...v, pose, width: 560, height: 420, zoom: 1.15 })), 3, views.map((v) => v[0])));

// the fire sequence
save("smak_fire.png", strip(tank, { seq: "fire", count: 8, cols: 4, view: "side", width: 420, height: 300 }));

// the treads: skins 0, 4 and 8 (the same paint, the track a third of a link on each time), close on the front of the left track
const tread = [0, 4, 8].map((s) => render(tank, { yaw: 90, pitch: 0, skin: s, seq: "idle", zoom: 5, target: [95, 70, 14], width: 420, height: 300 }));
save("smak_treads.png", tile(tread, 3, ["tread phase 0 (skin 0)", "phase 1 (skin 4)", "phase 2 (skin 8)"]));

// the wreck
const WRECKS = ["wreck skin 0 burnt", "1 old, rusted", "2 old, faded MSR blue", "3 old, faded Insurrection red"];
save("smak_wreck.png", tile([
  ...WRECKS.map((_, s) => render(wreck, { yaw: 215, pitch: 18, skin: s, width: 640, height: 440, zoom: 1.1 })),
  render(wreck, { ...Q, width: 640, height: 440, zoom: 1.1 }),
  render(wreck, { view: "front", ground: true, width: 640, height: 440, zoom: 1.1 }),
], 2, [...WRECKS, "skin 0, front three-quarter", "from the front: listing on its bare right wheels"]));

// beside a TS player: both models' triangles as they stand, put into one model, the player stood on the ground before the left track
const player = readFileSync(PLAYER);
const idleOf = (mdl) => sequences(mdl).findIndex((s) => /idle/i.test(s.name));
const meshesFrom = (mdl, seq, move) => {
  const { tris } = posed(mdl, { seq });
  const low = move ? Math.min(...tris.flatMap((t) => t.c.map((c) => c.p[2]))) : 0;
  const byTex = new Map();
  for (const t of tris) {
    if (!byTex.has(t.tex.name)) byTex.set(t.tex.name, { texture: textureOf(mdl, t.tex.name), tris: [] });
    const m = byTex.get(t.tex.name);
    // posed() gives the corners in the file's order, the other way round from what buildMdl takes: turned back
    m.tris.push(t.c.map((c) => ({ p: move ? [c.p[0] + move[0], c.p[1] + move[1], c.p[2] - low] : c.p, uv: [c.u / t.tex.width, c.v / t.tex.height] })).reverse());
  }
  return [...byTex.values()];
};
const both = buildMdl({
  name: "scale.mdl",
  bodyparts: [{ name: "all", models: [{ name: "all", meshes: [...meshesFrom(tank, 0), ...meshesFrom(player, Math.max(0, idleOf(player)), [178, 62, 0])] }] }],
  quiet: true,
});
save("smak_scale.png", tile([
  render(both, { view: "side", ground: true, width: 900, height: 420, zoom: 1.1, seq: null }),
  render(both, { yaw: 40, pitch: 12, width: 900, height: 620, zoom: 0.8, seq: null }),
], 1, ["st_tank beside merc.mdl (72 tall), from the left", "front three-quarter"]));
