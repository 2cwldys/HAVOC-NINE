// The Smart SMG's v_, p_ and w_ models on the MP7-PDW's (../../smartpistol/build/smartgun.mjs says how).
//   node models.mjs [--models <folder with v_/p_/w_pdw.mdl>] [--src <folder with v_gun.json, p_gun.json and the
//                   pictures>] [--out <folder>] [--previews <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "smartsmg",
    donor: "pdw",
    root: "pdw",
    textures: { main: ["smartsmg.png", "smartsmg.bmp", 0], glow: ["smartsmg_glow.png", "smartsmg_glow.bmp", 4] },
    pTextures: { main: ["smartsmg_p.png", "smartsmg_p.bmp", 0], glow: ["smartsmg_p_glow.png", "smartsmg_p_glow.bmp", 4] },
  },
  dirs,
);
console.log(JSON.stringify(facts));
