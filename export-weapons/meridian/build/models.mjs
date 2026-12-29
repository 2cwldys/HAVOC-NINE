// The HR-11 Meridian's v_, p_ and w_ models on the M82's (../../smartpistol/build/smartgun.mjs says how).
//   node models.mjs [--models <folder with v_/p_/w_m82.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "meridian",
    donor: "m82",
    root: "m82",
    textures: { main: ["meridian.png", "meridian.bmp", 0], glow: ["meridian_glow.png", "meridian_glow.bmp", 4] },
    pTextures: { main: ["meridian_p.png", "meridian_p.bmp", 0], glow: ["meridian_p_glow.png", "meridian_p_glow.bmp", 4] },
  },
  dirs,
);
console.log(JSON.stringify(facts));
