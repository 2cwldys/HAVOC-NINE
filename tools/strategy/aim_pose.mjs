// Draws the eight guns that aim (docs/STRATEGY.txt 10.2f) as their owner sees them aimed, with the crosshair, from h9_aim.h's table.
//   SMAK=<the kit> TS_MODELS=<ts/models/player> node tools/strategy/aim_pose.mjs <out.png> [<frame> [fire]]
// `fire`: the first shot's sequence of that stance instead of the idle. Written for the modelling kit (modelling/README.txt). GPLv3.
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "../..");
const { K } = await import(pathToFileURL(join(ROOT, "modelling/lib.mjs")).href);
const { posed } = await import(pathToFileURL(join(process.env.SMAK, "make/render.mjs")).href);

// the sequences of idle and of a shot, aimed (the raised stance's for the first two)
const SEQ = { Halcyon: [7, 10], Ripsaw: [4, 7], Kestrel: [0, 3], Jackal: [0, 3], Monsoon: [0, 2], Mauler: [0, 2], Warden: [0, 1], Breaker: [0, 7] };
const [out, frame = "0", what] = process.argv.slice(2);
const table = readFileSync(join(ROOT, "reTS/common/h9_aim.h"), "utf8");
const shots = [], names = [], w = 640, h = 360;
for (const m of table.matchAll(/^\s*\{true, (?:true|false), ([-\d.f, ]+)\},\s*\/\/ (\w+)/gm)) {
  const [, , , , zoom, left, up, ahead] = m[1].split(",").map(parseFloat);
  const model = readFileSync(join(ROOT, `H9XASH/ts/models/h9/v_${m[2].toLowerCase()}.mdl`));
  const pose = { seq: SEQ[m[2]][what === "fire" ? 1 : 0], frame: +frame };
  // the view model stands one unit under the eye (cl_dll/view.cpp)
  const tris = posed(model, pose).tris.map((t) => ({ ...t, c: t.c.map((c) => ({ ...c, p: [c.p[0] + ahead, c.p[1] + left, c.p[2] + up - 1] })) }));
  const fov = (2 * Math.atan((Math.tan((40 * Math.PI) / 180) / zoom) * (w / h / (4 / 3))) * 180) / Math.PI;
  const shot = K.render(model, { view: "first", tris, width: w, height: h, fov, near: 4 });
  for (let i = -14; i <= 14; i++) if (Math.abs(i) >= 6) for (const [x, y] of [[w / 2 + i, h / 2], [w / 2, h / 2 + i]]) shot.rgba.set([60, 255, 90], (y * w + x) * 4);
  shots.push(shot);
  names.push(m[2]);
}
const sheet = K.tile(shots, 2, names);
writeFileSync(out, K.png(sheet.width, sheet.height, sheet.rgba));
