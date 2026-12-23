// The medpack's v_, p_ and w_ models on the Glock-18's (../../smartpistol/build/smartgun.mjs says how): the Glock-18's hands, bones
// and animations stay, its gun goes, ours goes in on its bones (design.mjs writes the parts and pictures).
//   node models.mjs [--models <folder with v_/p_/w_glock18.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9. Takes the heavy-job lock (export-map/heavy.mjs).
import { fileURLToPath } from "node:url";
import { heavyLock } from "../../../export-map/heavy.mjs";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { setTip } from "../../sapperstorch/build/ptip.mjs";
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { readMdl, posed, inverse34, apply34, addBodypart, replaceMesh, meshOf, indexed, rgbOf, unpng } from "../../../SMAK/src/index.mjs";

heavyLock("medpack models (export-weapons/medpack/build/models.mjs)");
const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "medpack",
    donor: "glock18",
    root: "pistolaz",
    textures: { main: ["medpack.png", "medpack.bmp", 0], glow: ["medpack_glow.png", "medpack_glow.bmp", 4] },
    pTextures: { main: ["medpack.png", "medpack_p.bmp", 0], glow: ["medpack_glow.png", "medpack_p_glow.bmp", 4] },
  },
  dirs,
);
facts.p.tip = setTip("medpack", dirs.src, dirs.out, facts);
facts.v.status = addStatus(join(dirs.out, "v_medpack.mdl"), dirs.src);
console.log(JSON.stringify(facts));

/**
 * The first person's status screen, live: a bodypart "medpack_status" of ten submodels, each the screen's plate on the gun bone
 * (pistolaz) showing one cell of medpack_status.png (fullbright): submodel bars + 5 * cooling, bars 0 to 4. The client picks one
 * each frame from what st_medic tells it (reTS cl_dll/h9_medpack_fx.cpp H9Medpack_ViewBody, the message H9StMed).
 */
function addStatus(file, src) {
  const { status } = JSON.parse(readFileSync(join(src, "v_gun.json"), "utf8"));
  const T = status.texture;
  const tex = indexed(rgbOf(unpng(readFileSync(join(src, "medpack_status.png")))), "medpack_status.bmp");
  tex.flags = 4;
  let mdl = readFileSync(file);
  const info = readMdl(mdl);
  const bone = info.bones.indexOf("pistolaz");
  const inv = inverse34(posed(mdl, { seq: 0, frame: 0 }).pose[bone]);
  const names = Array.from({ length: 10 }, (_, k) => `status${k}`);
  mdl = addBodypart(mdl, "medpack_status", names);
  const part = readMdl(mdl).bodyparts.length - 1;
  // the plate's eight corners (a thin box): x0 the face toward the eye, y left to right as the eye sees it, z top to bottom
  const P = (x, y, z) => apply34(inv, [x, y, z]);
  const { x0, x1, yLeft, yRight, zTop, zBottom } = status;
  for (let k = 0; k < 10; k++) {
    const col = k % 5, row = Math.floor(k / 5);
    const uv = (u, v) => [(col * T.cw + 0.5 + u * (T.cw - 1)) / T.width, (row * T.ch + 0.5 + v * (T.ch - 1)) / T.height];
    const c = (x, y, z) => ({ p: P(x, y, z), uv: uv((yLeft - y) / (yLeft - yRight), (zTop - z) / (zTop - zBottom)), bone });
    const face = [c(x0, yLeft, zTop), c(x0, yRight, zTop), c(x0, yRight, zBottom), c(x0, yLeft, zBottom)];
    const back = [c(x1, yLeft, zTop), c(x1, yLeft, zBottom), c(x1, yRight, zBottom), c(x1, yRight, zTop)];
    // the face toward the eye, wound so that it faces -x (meshOf turns them as the generators' are), and its back
    const tris = [[face[0], face[2], face[1]], [face[0], face[3], face[2]], [back[0], back[2], back[1]], [back[0], back[3], back[2]]];
    const mesh = meshOf(null, tris, tex, bone, 10);
    mdl = replaceMesh(mdl, { bodypart: part, model: k, mesh: 0 }, mesh, tex);
  }
  writeFileSync(file, mdl);
  const bp = readMdl(mdl).bodyparts[part];
  return { bodypart: part, models: bp.models.length, base: bp.base };
}
