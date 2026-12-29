// The weapon's picture for the weapon select bar and the buy menu, sprites/weapons/<name>.spr, as TS's own: 128 x 48,
// grey on black (additive: the hud paints it in its own colour), the gun from its left side, muzzle to the right.
// Drawn from the p_ model by SMAK's renderer; where the model is dark a floor of grey so the whole gun reads (as the
// laser rifle's v2-icon-src.mjs). The header is the stock glock18.spr's (IDSP 2, parallel, additive, one frame).
//   node hudsprite.mjs <p_model.mdl> <out.spr> [preview.png] [level]
// level: a blade held at a slant is turned to lie flat
import { readFileSync, writeFileSync } from "node:fs";
import { render, png } from "../../../SMAK/src/index.mjs";

const [mdlFile, outFile, previewFile, level] = process.argv.slice(2);
if (!mdlFile || !outFile) {
  console.error("usage: node hudsprite.mjs <p_model.mdl> <out.spr> [preview.png] [level]");
  process.exit(2);
}
const src = readFileSync(mdlFile);
const o = { view: "side", pitch: 0, width: 1400, height: 700, zoom: 1.5 };
const lit = render(src, { ...o, background: [0, 0, 0] });
const sil = render(src, { ...o, background: [255, 0, 255] });
const W = lit.width, H = lit.height;
let lum = new Float32Array(W * H);
let inside = new Uint8Array(W * H);
for (let i = 0; i < W * H; i++) {
  const r = sil.rgba[i * 4], g = sil.rgba[i * 4 + 1], b = sil.rgba[i * 4 + 2];
  if (r > 240 && g < 20 && b > 240) continue;
  inside[i] = 1;
  const l = 0.3 * lit.rgba[i * 4] + 0.59 * lit.rgba[i * 4 + 1] + 0.11 * lit.rgba[i * 4 + 2];
  lum[i] = Math.max(l, 78);
}
if (level) {
  let n = 0, mx = 0, my = 0, xx = 0, yy = 0, xy = 0;
  for (let i = 0; i < W * H; i++) if (inside[i]) { n++; mx += i % W; my += Math.floor(i / W); }
  mx /= n; my /= n;
  for (let i = 0; i < W * H; i++) if (inside[i]) { const x = i % W - mx, y = Math.floor(i / W) - my; xx += x * x; yy += y * y; xy += x * y; }
  const a = 0.5 * Math.atan2(2 * xy, xx - yy), c = Math.cos(a), s = Math.sin(a), l2 = new Float32Array(W * H), i2 = new Uint8Array(W * H);
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      const u = x - W / 2, v = y - H / 2, sx = Math.round(mx + c * u - s * v), sy = Math.round(my + s * u + c * v);
      if (sx < 0 || sy < 0 || sx >= W || sy >= H) continue;
      l2[y * W + x] = lum[sy * W + sx]; i2[y * W + x] = inside[sy * W + sx];
    }
  lum = l2; inside = i2;
}
// the side view has the muzzle to the left: mirror, then crop to the gun
let x0 = W, x1 = 0, y0 = H, y1 = 0;
for (let y = 0; y < H; y++)
  for (let x = 0; x < W; x++)
    if (inside[y * W + x]) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
const cw = x1 - x0 + 1, ch = y1 - y0 + 1;
const Wd = 128, Hd = 48, M = 4;
const scale = Math.min((Wd - 2 * M) / cw, (Hd - 2 * M) / ch);
const nw = Math.max(1, Math.round(cw * scale)), nh = Math.max(1, Math.round(ch * scale));
const ox = Math.floor((Wd - nw) / 2), oy = Math.floor((Hd - nh) / 2);
const out = new Float32Array(Wd * Hd);
// area average of the source pixels under each target pixel (mirrored)
for (let ty = 0; ty < nh; ty++)
  for (let tx = 0; tx < nw; tx++) {
    const sx0 = Math.floor((tx / nw) * cw), sx1 = Math.max(sx0 + 1, Math.floor(((tx + 1) / nw) * cw));
    const sy0 = Math.floor((ty / nh) * ch), sy1 = Math.max(sy0 + 1, Math.floor(((ty + 1) / nh) * ch));
    let s = 0, n = 0;
    for (let y = sy0; y < sy1; y++)
      for (let x = sx0; x < sx1; x++) {
        const sxm = x1 - x; // mirrored
        s += lum[(y0 + y) * W + sxm];
        n++;
      }
    out[(oy + ty) * Wd + ox + tx] = s / n;
  }
let hi = 0;
for (const v of out) hi = Math.max(hi, v);
const pixels = new Uint8Array(Wd * Hd);
for (let i = 0; i < pixels.length; i++) {
  const v = out[i] < 10 ? 0 : Math.pow(out[i] / hi, 0.8) * 245;
  pixels[i] = Math.max(0, Math.min(255, Math.round(v)));
}
// IDSP version 2, parallel (2), additive (1), one frame, the grey ramp for a palette
const head = Buffer.alloc(40);
head.write("IDSP", 0, "latin1");
head.writeInt32LE(2, 4);
head.writeInt32LE(2, 8);
head.writeInt32LE(1, 12);
head.writeFloatLE(Math.hypot(Wd / 2, Hd / 2), 16);
head.writeInt32LE(Wd, 20);
head.writeInt32LE(Hd, 24);
head.writeInt32LE(1, 28);
head.writeFloatLE(0, 32);
head.writeInt32LE(1, 36);
const pal = Buffer.alloc(2 + 768);
pal.writeInt16LE(256, 0);
for (let i = 0; i < 256; i++) pal.fill(i, 2 + i * 3, 5 + i * 3);
const frame = Buffer.alloc(20);
frame.writeInt32LE(0, 0);
frame.writeInt32LE(-Wd / 2, 4);
frame.writeInt32LE(Hd / 2, 8);
frame.writeInt32LE(Wd, 12);
frame.writeInt32LE(Hd, 16);
writeFileSync(outFile, Buffer.concat([head, pal, frame, Buffer.from(pixels)]));
if (previewFile) {
  const k = 4, rgba = new Uint8Array(Wd * k * Hd * k * 4);
  for (let y = 0; y < Hd * k; y++)
    for (let x = 0; x < Wd * k; x++) {
      const v = pixels[Math.floor(y / k) * Wd + Math.floor(x / k)];
      rgba.set([v, v, v, 255], (y * Wd * k + x) * 4);
    }
  writeFileSync(previewFile, png(Wd * k, Hd * k, rgba));
}
console.log(`${outFile}: ${Wd}x${Hd}`);
