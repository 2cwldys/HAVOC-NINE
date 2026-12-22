// The tank with its tracks shot off, from the built models, each picture 960 wide: tank\new\tracks_sheet.png.
//   node build/tracks_previews.mjs [<folder of st_tank.mdl and st_track_piece.mdl>]      (default ../new)
// Leaned as its code should lean it: a track's thickness (3.5) down on the side that is off.
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { K, ROOT } from "../../lib/vehicle.mjs";
const dir = process.argv[2] ?? fileURLToPath(new URL("../new", import.meta.url)), W = 960, H = 600, BG = [128, 136, 142];
const tank = readFileSync(join(dir, "st_tank.mdl")), piece = readFileSync(join(dir, "st_track_piece.mdl"));
function lean(body) {
  const rest = K.posed(tank, { seq: 0, frame: 0 }).pose, l = body & 1, r = body >> 1;
  if (!body) return rest;
  const a = l && r ? 0 : ((l ? -1 : 1) * Math.atan(3.5 / 128) * -1), y0 = l && r ? 0 : l ? -64 : 64, c = Math.cos(a), s = Math.sin(a), dz = l && r ? -3.5 : 0;
  const M = l && r ? [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, dz]] : [[1, 0, 0, 0], [0, c, s, y0 - c * y0], [0, -s, c, s * y0]];
  return rest.map((b) => K.mul34(M, b));
}
function own(src, o) {
  const info = K.readMdl(src), r = K.posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = K.textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], (info.textures[i].flags & 64) && x.pixels[k] === 255 ? 0 : 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return r.tris;
}
const shift = (tris, d) => { for (const t of tris) for (const c of t.c) c.p = c.p.map((v, k) => v + d[k]); return tris; };
const shot = (body, skin, o, more = []) => K.render(null, { view: "orbit", width: W, height: H, background: BG, zoom: 1.75, target: [0, 0, 45], ...o, tris: [...own(tank, { pose: lean(body), body, skin }), ...more] });
const Q = { yaw: 48, pitch: 9 }, loose = () => shift(own(piece, { seq: 0, frame: 0 }), [-40, 135, 0]);
const player = (() => { const m = readFileSync(join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl")); const t = own(m, { seq: K.sequences(m).findIndex((s) => s.name === "idle_twohanded"), frame: 0 }); return shift(t, [40, 150, -Math.min(...t.flatMap((q) => q.c.map((c) => c.p[2])))]); })();
const S = [
  ["whole (body 0, skin 1)", shot(0, 1, Q)], ["left off (body 1), the loose piece beside it, a player", shot(1, 1, Q, [...loose(), ...player])], ["right off (body 2, skin 2)", shot(2, 2, { yaw: -48, pitch: 9 })],
  ["both off (body 3, skin 2)", shot(3, 2, Q)], ["left off, left side", shot(1, 1, { yaw: 90, pitch: 2 })], ["right off, right side", shot(2, 2, { yaw: -90, pitch: 2 })],
  ["left off, front", shot(1, 1, { yaw: 0, pitch: 4, zoom: 2.6 })], ["left off, rear", shot(1, 1, { yaw: 180, pitch: 6, zoom: 2.6 })], ["left off, heavily damaged (skin 7)", shot(1, 7, Q)],
  ["the sprocket, links hanging", shot(1, 1, { yaw: 140, pitch: 8, zoom: 5, target: [-110, 64, 24] })], ["the idler", shot(1, 1, { yaw: 38, pitch: 8, zoom: 5, target: [110, 64, 24] })], ["st_track_piece", K.render(piece, { view: "orbit", yaw: 40, pitch: 25, seq: 0, zoom: 1.1, width: W, height: H, background: BG })],
];
const t = K.tile(S.map((s) => s[1]), 3, S.map((s) => s[0]));
writeFileSync(join(dir, "tracks_sheet.png"), K.png(t.width, t.height, t.rgba));
