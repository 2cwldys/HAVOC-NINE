// The KV-7 Ripsaw's v_, p_ and w_ models on the AK-47's (../../smartpistol/build/smartgun.mjs says how), then its own first-person
// animations in place of the donor's (anims.mjs, played by ../../../tools/viewanim).
//   node models.mjs [--models <folder with v_/p_/w_ak47.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { applyClips } from "../../../tools/viewanim/apply.mjs";
import { gunDef, CLIPS } from "./anims.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "ripsaw",
    donor: "ak47",
    root: "ak",
    pShift: [-2, -0.3, 0], // in a player's hands: back, so that the wide magazine clears the left sleeve
    textures: { main: ["ripsaw.png", "ripsaw.bmp", 0], glow: ["ripsaw_glow.png", "ripsaw_glow.bmp", 4] },
    pTextures: { main: ["ripsaw_p.png", "ripsaw_p.bmp", 0], glow: ["ripsaw_p_glow.png", "ripsaw_p_glow.bmp", 4] },
  },
  dirs,
);
facts.anims = applyClips(`${dirs.out}/v_ripsaw.mdl`, { gun: "ak", gunDef, clips: CLIPS }).bytes;
console.log(JSON.stringify(facts));
