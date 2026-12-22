// Looks for gaps in a mutant, in every frame of every sequence from ten sides: pixels where one looks through a hole (the nearest face there is one
// seen from its back, which the game does not draw) and pixels that are black.   node gaps.mjs <model.mdl>...   [LIST=1: the worst views of each sequence]
import { readFileSync } from "node:fs"; import { basename } from "node:path"; import { VIEWS, W, H, see, frameOf } from "./see.mjs";
const { K } = await import("../../vehicles/lib/vehicle.mjs"); const { heavyLock } = await import("../../../../export-map/heavy.mjs"); heavyLock("mutants: gaps in every frame");
for (const file of process.argv.slice(2)) {
  const mdl = readFileSync(file), tex = K.textureOf(mdl, 0), lum = Uint8Array.from(tex.pixels, (p) => Math.max(tex.palette[p * 3], tex.palette[p * 3 + 1], tex.palette[p * 3 + 2])), total = [0, 0, 0]; console.log(basename(file));
  for (const [i, s] of K.sequences(mdl).entries()) {
    const found = [];
    for (let frame = 0; frame < s.frames; frame++) {
      const tris = K.posed(mdl, { seq: i, frame }).tris, T = tris.map((t) => t.c.map((c) => c.p)), F = frameOf(T);
      for (const v of VIEWS) {
        const { face, back, w } = see(T, F, v); let n = 0, dark = 0, hole = 0;
        for (let o = 0; o < W * H; o++) {
          if (!face[o]) continue; n++; if (back[o]) { hole++; continue; } const c = tris[face[o] - 1].c, b = w[o * 2], d = w[o * 2 + 1], at = (k, m) => Math.min(m - 1, Math.max(0, Math.floor(c[0][k] * (1 - b - d) + c[1][k] * b + c[2][k] * d)));
          dark += lum[at("v", tex.height) * tex.width + at("u", tex.width)] < 20;
        }
        found.push({ frame, name: v[0], dark: dark / n, hole: hole / n }); total[0]++; total[1] += dark / n; total[2] += hole / n;
      }
    }
    const top = (k) => found.toSorted((a, b) => b[k] - a[k]).slice(0, process.env.LIST ? 4 : 1).map((f) => `${(f[k] * 100).toFixed(2)}% (${f.frame}, ${f.name})`).join("; "); console.log(`  ${s.name.padEnd(8)} ${String(s.frames).padStart(3)} frames | black at most ${top("dark")} | through at most ${top("hole")}`);
  }
  console.log(`  ${total[0]} pictures, on average ${(total[1] / total[0] * 100).toFixed(3)}% black, ${(total[2] / total[0] * 100).toFixed(3)}% through`);
}
