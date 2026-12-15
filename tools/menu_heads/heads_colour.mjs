// A header picture from a text mask: the letters in CORE, a thin glow of GLOW around them (the mask blurred by RADIUS, times
// STRENGTH), on black; written as a plain 24-bit TGA, rows from the top. The menu draws it adding light, so black is unseen.
import { readFileSync, writeFileSync } from "node:fs";
const [maskFile, dst, coreArg, glowArg, radiusArg, strengthArg] = process.argv.slice(2);
const W = 460, H = 80;
const CORE = coreArg.split(",").map(Number), GLOW = glowArg.split(",").map(Number);
const R = Number(radiusArg), STRENGTH = Number(strengthArg);
const mask = readFileSync(maskFile);
// a box blur twice each way, near a gaussian
const blur = (src) => {
  let a = Float32Array.from(src, (v) => v / 255);
  for (let pass = 0; pass < 2; pass++) for (const horizontal of [true, false]) {
    const b = new Float32Array(W * H);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      let sum = 0, n = 0;
      for (let d = -R; d <= R; d++) {
        const xx = horizontal ? x + d : x, yy = horizontal ? y : y + d;
        if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
        sum += a[yy * W + xx]; n++;
      }
      b[y * W + x] = sum / n;
    }
    a = b;
  }
  return a;
};
const glow = blur(mask);
const out = Buffer.alloc(18 + W * H * 3);
out[2] = 2; out.writeUInt16LE(W, 12); out.writeUInt16LE(H, 14); out[16] = 24; out[17] = 0x20;
for (let i = 0; i < W * H; i++) {
  const m = mask[i] / 255, gl = Math.min(1, glow[i] * STRENGTH) * (1 - m);
  const rgb = CORE.map((c, k) => Math.round(Math.min(255, c * m + GLOW[k] * gl)));
  out[18 + i * 3] = rgb[2]; out[18 + i * 3 + 1] = rgb[1]; out[18 + i * 3 + 2] = rgb[0];
}
writeFileSync(dst, out);
