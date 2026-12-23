// The Sapper's Torch's v_, p_ and w_ models on the UMP's (../../smartpistol/build/smartgun.mjs says how): the UMP's hands, bones
// and animations stay, its gun goes, ours goes in on its bones (design.mjs writes the parts and pictures).
//   node models.mjs [--models <folder with v_/p_/w_ump.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { setTip } from "./ptip.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "sapperstorch",
    donor: "ump",
    root: "Box04",
    textures: { main: ["sapperstorch.png", "sapperstorch.bmp", 0], glow: ["sapperstorch_glow.png", "sapperstorch_glow.bmp", 4] },
    pTextures: { main: ["sapperstorch.png", "sapperstorch_p.bmp", 0], glow: ["sapperstorch_glow.png", "sapperstorch_p_glow.bmp", 4] },
  },
  dirs,
);
facts.p.tip = setTip("sapperstorch", dirs.src, dirs.out, facts);
console.log(JSON.stringify(facts));
