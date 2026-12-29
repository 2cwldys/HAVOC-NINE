// The HR-7 Halcyon's v_, p_ and w_ models on the M4A1's (../../smartpistol/build/smartgun.mjs says how).
//   node models.mjs [--models <folder with v_/p_/w_m4.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "halcyon",
    donor: "m4",
    root: "m4",
    textures: { main: ["halcyon.png", "halcyon.bmp", 0], glow: ["halcyon_glow.png", "halcyon_glow.bmp", 4] },
    pTextures: { main: ["halcyon_p.png", "halcyon_p.bmp", 0], glow: ["halcyon_p_glow.png", "halcyon_p_glow.bmp", 4] },
  },
  dirs,
);
console.log(JSON.stringify(facts));
