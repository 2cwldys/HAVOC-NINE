// The KV-50 Vulture's v_, p_ and w_ models on the M82's (../../smartpistol/build/smartgun.mjs says how), then its
// own first-person animations (anims.mjs, played by ../../../tools/viewanim).
//   node models.mjs [--models <folder with v_/p_/w_m82.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { applyClips } from "../../../tools/viewanim/apply.mjs";
import { gunDef, CLIPS } from "./anims.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "vulture",
    donor: "m82",
    root: "m82",
    pPart: { match: /mag/i, scale: [0.85, 0.8, 1], shift: [-0.7, -0.2, 0] }, // in a player's hands: clear of the left sleeve
    textures: { main: ["vulture.png", "vulture.bmp", 0], glow: ["vulture_glow.png", "vulture_glow.bmp", 4] },
    pTextures: { main: ["vulture_p.png", "vulture_p.bmp", 0], glow: ["vulture_p_glow.png", "vulture_p_glow.bmp", 4] },
  },
  dirs,
);
facts.anims = applyClips(`${dirs.out}/v_vulture.mdl`, { gun: "m82", gunDef, clips: CLIPS }).bytes;
console.log(JSON.stringify(facts));
