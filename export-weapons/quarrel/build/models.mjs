// The S-4 Quarrel's v_, p_ and w_ models on the M60's (../../smartpistol/build/smartgun.mjs says how), then its own first-person
// animations (anims.mjs, played by ../../../tools/viewanim). GPL-3.0-or-later.
//   node models.mjs [--models <folder with v_/p_/w_m60.mdl>] [--src <folder>] [--out <folder>] [--previews <folder>]
import { mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { applyClips } from "../../../tools/viewanim/apply.mjs";
import { gunDef, CLIPS } from "./anims.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
mkdirSync(here("../ts/sprites/weapons"), { recursive: true });   // hudsprite.mjs writes there
const facts = buildGun(
  {
    name: "quarrel",
    donor: "m60",
    root: "m60",
    lined: { to: 6.5, uv: [0.2422, 0.3555] },
    textures: { main: ["quarrel.png", "quarrel.bmp", 0], glow: ["quarrel_glow.png", "quarrel_glow.bmp", 4] },
    pTextures: { main: ["quarrel_p.png", "quarrel_p.bmp", 0], glow: ["quarrel_p_glow.png", "quarrel_p_glow.bmp", 4] },
  },
  dirs,
);
const made = applyClips(`${dirs.out}/v_quarrel.mdl`, { gun: "m60", gunDef, clips: CLIPS });
facts.anims = made.bytes;
console.log(JSON.stringify(facts.bytes), "p_ scale", facts.p.scale.toFixed(3), "w_ fit", facts.w.fit.err.toFixed(3), `${facts.v.tris} / ${facts.p.tris} triangles`);
