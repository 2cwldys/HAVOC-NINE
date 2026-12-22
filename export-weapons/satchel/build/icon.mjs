// The weapon bar's picture, sprites/weapons/<name>.spr: 128 x 48, grey on black (additive: the hud paints it in its own colour), as
// smartpistol/build/hudsprite.mjs makes them, but of any view.   icon(tris, look, outSpr, previewPng)
import { writeFileSync } from "node:fs"; import { K } from "./lib.mjs";
export function icon(tris, look, out, preview, { floor = 24, gamma = 0.75 } = {}) {
  const o = { ...look, tris, width: 1400, height: 700 }, lit = K.render(null, { ...o, background: [0, 0, 0] }), sil = K.render(null, { ...o, background: [255, 0, 255] }), W = lit.width, H = lit.height;
  const lum = new Float32Array(W * H).fill(-1); let x0 = W, x1 = 0, y0 = H, y1 = 0;
  for (let i = 0; i < W * H; i++) {
    const [r, g, b] = sil.rgba.subarray(i * 4, i * 4 + 3); if (r > 240 && g < 20 && b > 240) continue;
    lum[i] = Math.max(0.3 * lit.rgba[i * 4] + 0.59 * lit.rgba[i * 4 + 1] + 0.11 * lit.rgba[i * 4 + 2], floor);
    const x = i % W, y = (i / W) | 0; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
  }
  const Wd = 128, Hd = 48, M = 3, cw = x1 - x0 + 1, ch = y1 - y0 + 1, k = Math.min((Wd - 2 * M) / cw, (Hd - 2 * M) / ch), nw = Math.round(cw * k), nh = Math.round(ch * k), ox = (Wd - nw) >> 1, oy = (Hd - nh) >> 1, px = new Float32Array(Wd * Hd);
  for (let ty = 0; ty < nh; ty++) for (let tx = 0; tx < nw; tx++) {
    let s = 0, n = 0;
    for (let y = Math.floor((ty / nh) * ch); y < ((ty + 1) / nh) * ch; y++) for (let x = Math.floor((tx / nw) * cw); x < ((tx + 1) / nw) * cw; x++) { s += Math.max(0, lum[(y0 + y) * W + x0 + x]); n++; }
    px[(oy + ty) * Wd + ox + tx] = s / n;
  }
  const lit2 = [...px].filter((v) => v > 10).sort((a, b) => a - b), hi = lit2[Math.floor(lit2.length * 0.97)], pixels = Uint8Array.from(px, (v) => (v < 10 ? 0 : Math.round(Math.min(255, Math.pow(v / hi, gamma) * 245))));
  const head = Buffer.alloc(40); head.write("IDSP", 0, "latin1"); [2, 2, 1].forEach((v, i) => head.writeInt32LE(v, 4 + i * 4)); head.writeFloatLE(Math.hypot(Wd / 2, Hd / 2), 16); [Wd, Hd, 1].forEach((v, i) => head.writeInt32LE(v, 20 + i * 4)); head.writeFloatLE(0, 32); head.writeInt32LE(1, 36);
  const pal = Buffer.alloc(770); pal.writeInt16LE(256, 0); for (let i = 0; i < 256; i++) pal.fill(i, 2 + i * 3, 5 + i * 3);
  const frame = Buffer.alloc(20); [0, -Wd / 2, Hd / 2, Wd, Hd].forEach((v, i) => frame.writeInt32LE(v, i * 4));
  writeFileSync(out, Buffer.concat([head, pal, frame, Buffer.from(pixels)]));
  const Z = 4, big = new Uint8Array(Wd * Hd * Z * Z * 4); for (let y = 0; y < Hd * Z; y++) for (let x = 0; x < Wd * Z; x++) { const v = pixels[((y / Z) | 0) * Wd + ((x / Z) | 0)] / 255; big.set([255 * v, 170 * v, 40 * v, 255], (y * Wd * Z + x) * 4); }
  if (preview) writeFileSync(preview, K.png(Wd * Z, Hd * Z, big));
  return { width: Wd * Z, height: Hd * Z, rgba: big };
}
