// The KV-3 Jackal's v_, p_ and w_ models on the UMP's (../../smartpistol/build/smartgun.mjs says how), then its own first-person
// animations in place of the donor's (anims.mjs, played by ../../../tools/viewanim).
//   node models.mjs [--models <folder with v_/p_/w_ump.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { applyClips } from "../../../tools/viewanim/apply.mjs";
import { MAX_ARMS } from "../../../tools/viewanim/rig.mjs";
import { gunDef, CLIPS } from "./anims.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const facts = buildGun(
  {
    name: "jackal",
    donor: "ump",
    root: "Box04",
    lined: { to: 9, uv: [0.3721, 0.0049] },
    textures: { main: ["jackal.png", "jackal.bmp", 0], glow: ["jackal_glow.png", "jackal_glow.bmp", 4] },
    pTextures: { main: ["jackal_p.png", "jackal_p.bmp", 0], glow: ["jackal_p_glow.png", "jackal_p_glow.bmp", 4] },
  },
  dirs,
);
facts.anims = applyClips(`${dirs.out}/v_jackal.mdl`, { gun: "Box04", names: MAX_ARMS, gunDef, clips: CLIPS }).bytes;
console.log(JSON.stringify(facts));
