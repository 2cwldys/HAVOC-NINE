// The medpack's v_, p_ and w_ models on the Glock-18's (../../smartpistol/build/smartgun.mjs says how): the Glock-18's hands, bones
// and animations stay, its gun goes, ours goes in on its bones (design.mjs writes the parts and pictures).
//   node models.mjs [--models <folder with v_/p_/w_glock18.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9. Takes the heavy-job lock (export-map/heavy.mjs).
import { fileURLToPath } from "node:url";
import { heavyLock } from "../../../export-map/heavy.mjs";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { setTip } from "../../sapperstorch/build/ptip.mjs";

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
console.log(JSON.stringify(facts));
