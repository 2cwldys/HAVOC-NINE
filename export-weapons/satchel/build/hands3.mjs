// A player with a p_ model in his hands, looking straight ahead (halfway between the game's look-down and look-up blends), as triangles.
import { readFileSync } from "node:fs"; import { K, A, GAME } from "./lib.mjs";
export function own(src, o) { // a model's triangles, each texture with its own pixels, so that several models are drawn in one picture
  const info = K.readMdl(src), r = K.posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name; if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = K.textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return { ...r, info };
}
export const playerOf = (name) => readFileSync(new URL(`player/${name}/${name}.mdl`, GAME));
export function held(player, p, seq, skin = 0) {
  const list = K.sequences(player), i = list.findIndex((s) => s.name === seq), rig = A.rigOf(player), at = (b) => A.poseOfValues(rig, K.frameValues(player, i, 0, b));
  const P = own(player, { pose: A.matricesOf(rig, (list[i].blends ?? 1) > 1 ? A.between(at(0), at(1), 0.5) : at(0)) });
  const bones = K.readMdl(p).bones, rest = K.posed(p, { seq: 0, frame: 0 }).pose;
  return [...P.tris, ...own(p, { pose: bones.map((n, b) => { const k = P.info.bones.indexOf(n); return k >= 0 ? P.pose[k] : rest[b]; }), skin }).tris];
}
