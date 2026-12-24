// The sentry kit's pictures, by the game's own eye (16:9, fov 90) and from outside: previews\sheet.png, each picture 960 wide, from the built
// models. A player's poses are drawn looking straight ahead (halfway between the game's look-down and look-up blends).
//   node export-weapons/sentrykit/build/previews.mjs [--models <folder>] [--out <folder>]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { K } from "../../sentrykit/build/bake.mjs";
import * as A from "../../../SMAK/make/animate.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url)), a = process.argv.slice(2);
const get = (k, d) => (a.includes(k) ? a[a.indexOf(k) + 1] : d);
const dir = get("--models", here("../ts/models/h9")), out = get("--out", here("../previews")), game = here("../../../H9XASH/ts/models");
mkdirSync(out, { recursive: true });
const SKIN = ["neutral", "blue (Republic)", "red (Insurrection)"], W = 960, H = 540, BG = [104, 100, 96];
const [v, p, w] = ["v", "p", "w"].map((k) => readFileSync(join(dir, `${k}_teleporter.mdl`)));

/** A model's triangles, each texture with its own pixels, so that several models are drawn in one picture. */
function own(src, o) {
  const info = K.readMdl(src), r = K.posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = K.textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return { ...r, info };
}
function level(player, seq, frame) {
  const list = K.sequences(player), i = list.findIndex((s) => s.name === seq), rig = A.rigOf(player);
  const at = (b) => A.poseOfValues(rig, K.frameValues(player, i, frame, b));
  return A.matricesOf(rig, (list[i].blends ?? 1) > 1 ? A.between(at(0), at(1), 0.5) : at(0));
}
function held(player, seq, skin) {
  const P = own(player, { pose: level(player, seq, 0) }), bones = K.readMdl(p).bones, rest = K.posed(p, { seq: 0, frame: 0 }).pose;
  return [...P.tris, ...own(p, { pose: bones.map((n, b) => { const k = P.info.bones.indexOf(n); return k >= 0 ? P.pose[k] : rest[b]; }), skin }).tris];
}
const shots = [], names = [];
const put = (name, img) => { shots.push(img); names.push(name); };
const eye = (seq, frame, skin) => K.render(v, { view: "first", screen: "16:9", fov: 90, width: W, height: H, seq, frame, skin });
for (const [seq, frame, what] of [[0, 0, "idle"], [3, 23, "place, going down"]]) for (const s of [0, 1, 2]) put(`${what}: ${SKIN[s]}`, eye(seq, frame, s));
for (const [player, seq, skin] of [["MSR_Recon", "idle_twohanded", 1], ["merc", "aim_twohanded", 2]]) {
  const tris = held(readFileSync(join(game, `player/${player}/${player}.mdl`)), seq, skin);
  for (const [n, o] of [["three quarters", { view: "orbit", yaw: 40, pitch: 8 }], ["left", { view: "side" }], ["right", { view: "side", yaw: 180 }]])
    put(`${player}, ${seq}: ${n}`, K.render(null, { ...o, tris, width: W, height: H * 1.5, zoom: 1.05, background: BG }));
}
{
  const turret = own(readFileSync(join(game, "tsm_turret_blue.mdl")), { seq: 1, frame: 0 }).tris;
  const span = (q, i) => q.reduce(([lo, hi], t) => t.c.reduce(([l, h], c) => [Math.min(l, c.p[i]), Math.max(h, c.p[i])], [lo, hi]), [1e9, -1e9]);
  [0, 1, 2].forEach((skin) => {
    const kit = own(w, { seq: 0, frame: 0, skin }).tris, gap = span(turret, 1)[1] + 5 - span(kit, 1)[0];
    for (const q of kit) for (const c of q.c) c.p = [c.p[0], c.p[1] + gap, c.p[2]];
    const all = [...turret, ...kit], mid = [0, 1, 2].map((i) => span(all, i).reduce((x, y) => x + y) / 2);
    put(`w_, ${SKIN[skin]}, beside the placed turret`, K.render(null, { view: "orbit", yaw: [150, 215, 145][skin], pitch: 14, target: mid, tris: all, width: W, height: H * 1.4, zoom: 1.35, background: BG }));
  });
}
// rows of three, each row its own height
const rows = [];
for (let i = 0; i < shots.length; i += 3) rows.push(K.tile(shots.slice(i, i + 3), 3, names.slice(i, i + 3)));
const total = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(rows[0].width * total * 4);
let y = 0;
for (const r of rows) { rgba.set(r.rgba, y * r.width * 4); y += r.height; }
writeFileSync(join(out, "sheet.png"), K.png(rows[0].width, total, rgba));
