// The Mining Laser's v_, p_ and w_ models on the M60's (../../smartpistol/build/smartgun.mjs says how): the M60's hands, bones and
// animations stay, its gun goes, ours goes in on its bones (design.mjs writes the parts and pictures).
//   node models.mjs [--models <folder with v_/p_/w_m60.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "mininglaser",
    donor: "m60",
    root: "m60",
    textures: { main: ["mininglaser.png", "mininglaser.bmp", 0], glow: ["mininglaser_glow.png", "mininglaser_glow.bmp", 4] },
    pTextures: { main: ["mininglaser.png", "mininglaser_p.bmp", 0], glow: ["mininglaser_glow.png", "mininglaser_p_glow.bmp", 4] },
  },
  dirs,
);
console.log(JSON.stringify(facts));
