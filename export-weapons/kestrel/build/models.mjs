// The HR-3 Kestrel's v_, p_ and w_ models on the MP5K's (../../smartpistol/build/smartgun.mjs says how).
//   node models.mjs [--models <folder with v_/p_/w_mp5k.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "kestrel",
    donor: "mp5k",
    root: "mp5",
    textures: { main: ["kestrel.png", "kestrel.bmp", 0], glow: ["kestrel_glow.png", "kestrel_glow.bmp", 4] },
    pTextures: { main: ["kestrel_p.png", "kestrel_p.bmp", 0], glow: ["kestrel_p_glow.png", "kestrel_p_glow.bmp", 4] },
  },
  dirs,
);
console.log(JSON.stringify(facts));
