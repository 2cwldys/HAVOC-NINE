// The Smart Pistol's v_, p_ and w_ models on the Glock-18's (smartgun.mjs says how).
//   node models.mjs [--models <folder with v_/p_/w_glock18.mdl>] [--src <folder with v_gun.json, p_gun.json and
//                   the pictures>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "./smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "smartpistol",
    donor: "glock18",
    root: "pistolaz",
    textures: { main: ["smartpistol.png", "smartpistol.bmp", 0], glow: ["smartpistol_glow.png", "smartpistol_glow.bmp", 4] },
    pTextures: { main: ["smartpistol_p.png", "smartpistol_p.bmp", 0], glow: ["smartpistol_p_glow.png", "smartpistol_p_glow.bmp", 4] },
  },
  dirs,
);
console.log(JSON.stringify(facts, null, 1));
