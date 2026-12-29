// The KV-12 Mauler's v_, p_ and w_ models on the M60's (../../smartpistol/build/smartgun.mjs says how), then its
// own first-person animations (anims.mjs, played by ../../../tools/viewanim).
//   node models.mjs [--models <folder with v_/p_/w_m60.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { applyClips } from "../../../tools/viewanim/apply.mjs";
import { gunDef, CLIPS } from "./anims.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "mauler",
    donor: "m60",
    root: "m60",
    pPart: { match: /box/i, scale: [0.72, 0.72, 1], shift: [-1.1, -0.4, 0] }, // in a player's hands: clear of the left sleeve
    pStock: { behind: 1.9, k: 0.8, top: -3, low: 1.6 }, // and a slim stock: the Republic's soldiers hold it at the hip, and it went through the right sleeve
    textures: { main: ["mauler.png", "mauler.bmp", 0], glow: ["mauler_glow.png", "mauler_glow.bmp", 4] },
    pTextures: { main: ["mauler_p.png", "mauler_p.bmp", 0], glow: ["mauler_p_glow.png", "mauler_p_glow.bmp", 4] },
  },
  dirs,
);
facts.anims = applyClips(`${dirs.out}/v_mauler.mdl`, { gun: "m60", gunDef, clips: CLIPS }).bytes;
console.log(JSON.stringify(facts));
