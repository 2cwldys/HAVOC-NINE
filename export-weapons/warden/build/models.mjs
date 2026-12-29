// The S-9 Warden's v_, p_ and w_ models on the Mk23's (../../smartpistol/build/smartgun.mjs says how), then its own animations.
//   node models.mjs [--models <folder with v_/p_/w_mk23.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
// The Mk23's w_ gun is another mesh than its p_ gun, so smartgun's fit of one onto the other finds nothing: the floor model is laid
// here by the donor's own directions (muzzle, top), length, middle and lowest point.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import {
  readMdl, clearModel, posed, apply34, inverse34, HANDS, setModelName, unpng, rgbOf, indexed, png, sheet,
} from "../../../SMAK/src/index.mjs";
import { putRigid } from "../../../SMAK/make/bodies.mjs";
import { applyClips } from "../../../tools/viewanim/apply.mjs";
import { gunDef, CLIPS } from "./anims.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const gun = {
  name: "warden",
  donor: "mk23",
  root: "mk23",
  textures: { main: ["warden.png", "warden.bmp", 0], glow: ["warden_glow.png", "warden_glow.bmp", 4] },
  pTextures: { main: ["warden_p.png", "warden_p.bmp", 0], glow: ["warden_p_glow.png", "warden_p_glow.bmp", 4] },
};
// how the donor's w_ lies on the floor (measured): where its muzzle and its top point
const FLOOR = { ahead: [1, 0, 0], up: [0, -1, 0] };

function layOnFloor() {
  const src = readFileSync(`${dirs.models}/w_${gun.donor}.mdl`);
  const info = readMdl(src);
  const { pose, tris } = posed(src, { seq: 0, frame: 0 });
  const donorV = posed(readFileSync(`${dirs.models}/v_${gun.donor}.mdl`), { seq: 0, frame: 0 }).tris.filter((t) => !HANDS.test(t.tex?.name ?? ""));
  const low = JSON.parse(readFileSync(`${dirs.src}/p_gun.json`, "utf8"));
  const { ahead: f, up: u } = FLOOR;
  const l = [u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0]];
  const turn = (p) => [0, 1, 2].map((k) => f[k] * p[0] + l[k] * p[1] + u[k] * p[2]);
  const span = (pts, d) => {
    const q = pts.map((p) => p[0] * d[0] + p[1] * d[1] + p[2] * d[2]);
    return [Math.min(...q), Math.max(...q)];
  };
  const W = tris.flatMap((t) => t.c.map((c) => c.p));
  const V = donorV.flatMap((t) => t.c.map((c) => c.p));
  const wl = span(W, f), vl = span(V, [1, 0, 0]);
  const scale = (wl[1] - wl[0]) / (vl[1] - vl[0]);
  const turned = low.parts.flatMap((pt) => pt.tris.flatMap((t) => t.map((c) => turn(c.p).map((x) => x * scale))));
  const mid = ([a, b]) => (a + b) / 2;
  const df = mid(wl) - mid(span(turned, f)), du = mid(span(W, u)) - mid(span(turned, u));
  const dz = span(W, [0, 0, 1])[0] - span(turned, [0, 0, 1])[0];
  const place = (p) => turn(p).map((x, k) => x * scale + f[k] * df + u[k] * du + (k === 2 ? dz : 0));
  const inv = inverse34(pose[0]);
  let mdl = clearModel(src, { bodypart: 0, model: 0 });
  const report = [];
  for (const [key, [file, name, flags]] of Object.entries(gun.pTextures)) {
    const pieces = low.parts.filter((pt) => pt.texture === key).map((pt) => ({
      bone: info.bones[0], name: pt.name, texture: key,
      tris: pt.tris.map((t) => t.map((c) => ({ p: apply34(inv, place(c.p)), uv: c.uv }))),
    }));
    const texture = indexed(rgbOf(unpng(readFileSync(`${dirs.src}/${file}`))), name);
    texture.flags = flags;
    const r = putRigid(mdl, { pieces, texture, space: "bone", name: `${gun.name}_${key}`, smooth: 40 });
    mdl = r.mdl;
    report.push(...r.report);
  }
  mdl = setModelName(mdl, `w_${gun.name}.mdl`);
  writeFileSync(`${dirs.out}/w_${gun.name}.mdl`, mdl);
  if (dirs.previews) {
    const img = sheet(mdl, { size: 480 });
    writeFileSync(`${dirs.previews}/w_${gun.name}_sheet.png`, png(img.width, img.height, img.rgba));
  }
  return { tris: low.parts.reduce((s, p) => s + p.tris.length, 0), scale, pieces: report, bytes: mdl.length };
}

mkdirSync(here("../ts/sprites/weapons"), { recursive: true });   // hudsprite.mjs writes there
const facts = buildGun(gun, dirs);
// its own first-person animations (anims.mjs) in place of the Mk23's; the left arm is the M4A1's, for the Mk23's hangs in its idle
facts.anims = applyClips(`${dirs.out}/v_warden.mdl`, { gun: "mk23", gunDef, clips: CLIPS, leftFrom: { file: `${dirs.models}/v_m4.mdl`, gun: "m4" } }).bytes;
facts.w = layOnFloor();
facts.bytes.w = facts.w.bytes;
console.log(JSON.stringify(facts));
