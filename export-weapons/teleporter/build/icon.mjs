// The weapon bar's picture: ts/sprites/weapons/teleporter.spr, 128 x 48, of the w_ model seen from above (satchel/build/icon.mjs makes it).
//   node export-weapons/teleporter/build/icon.mjs
import { readFileSync } from "node:fs"; import { fileURLToPath } from "node:url";
import { K } from "../../sentrykit/build/bake.mjs"; import { icon } from "../../satchel/build/icon.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const w = readFileSync(here("../ts/models/h9/v_teleporter.mdl")), r = K.posed(w, { seq: 0, frame: 0, skin: 0 }), info = K.readMdl(w);
const tris = r.tris.filter((t) => !K.HANDS.test(t.tex?.name ?? ""));
for (const t of tris) { const i = info.textures.findIndex((x) => x.name === t.tex?.name), x = K.textureOf(w, i), rgba = new Uint8Array(x.width * x.height * 4); if (!t.tex.rgba) { for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], 255], k * 4); } Object.assign(t.tex, { rgba, width: x.width, height: x.height }); } }
icon(tris, { view: "orbit", yaw: 180, pitch: 0 }, here("../ts/sprites/weapons/teleporter.spr"), here("../previews/hud_teleporter.png"));
