// The construction kit's v_, p_ and w_ models on the MP5K's (../../smartpistol/build/smartgun.mjs says how): the MP5K's hands, bones
// and animations stay, its gun goes, ours goes in on its bones (design.mjs writes the parts and pictures).
//   node models.mjs [--models <folder with v_/p_/w_mp5k.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { setTip } from "../../sapperstorch/build/ptip.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "buildkit",
    donor: "mp5k",
    root: "mp5",
    textures: { main: ["buildkit.png", "buildkit.bmp", 0], glow: ["buildkit_glow.png", "buildkit_glow.bmp", 4] },
    pTextures: { main: ["buildkit.png", "buildkit_p.bmp", 0], glow: ["buildkit_glow.png", "buildkit_p_glow.bmp", 4] },
  },
  dirs,
);
facts.p.tip = setTip("buildkit", dirs.src, dirs.out, facts);
console.log(JSON.stringify(facts));
