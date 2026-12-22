// The bone controllers of a skeleton's file, put into a model built on it: the engine turns the upper body with them (Dorso to Dorso3), so
// without them a player's whole body turns the way he walks. K.buildMdl writes none.
//   node controllers.mjs <skeleton.mdl> <model.mdl>       mends the model in place
import { readFileSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
const NUMBONES = 140, NUMCTL = 148, NUMTEX = 180, LENGTH = 72, OFFSETS = [144, 152, 160, 168, 176, 184, 188, 200, 208, 216, 220, 228, 236], BONE = 112, CTL = 24, TEX = 80;
const names = (b) => Array.from({ length: b.readInt32LE(NUMBONES) }, (_, i) => { const o = b.readInt32LE(NUMBONES + 4) + BONE * i; return b.toString("latin1", o, o + 32).split("\0")[0]; });
export function addControllers(model, skeleton) {
  const S = Buffer.from(skeleton), M = Buffer.from(model), n = S.readInt32LE(NUMCTL), from = names(S), to = names(M);
  if (M.readInt32LE(NUMCTL)) throw new Error("the model has bone controllers already");
  if (!n) throw new Error("the skeleton has no bone controllers");
  // before the pictures: the engine keeps the file only up to there once they are loaded
  const at = M.readInt32LE(188), table = Buffer.alloc(n * CTL); if (at % 4 || !M.readInt32LE(NUMTEX)) throw new Error("no place before the pictures");
  S.copy(table, 0, S.readInt32LE(NUMCTL + 4), S.readInt32LE(NUMCTL + 4) + n * CTL);
  for (let i = 0; i < n; i++) { const b = to.indexOf(from[table.readInt32LE(i * CTL)]); if (b < 0) throw new Error("a controller's bone is missing"); table.writeInt32LE(b, i * CTL); }
  for (const o of OFFSETS) if (o !== 188 && M.readInt32LE(o) >= at) throw new Error(`header field ${o} points behind the pictures`);
  const out = Buffer.concat([M.subarray(0, at), table, M.subarray(at)]);
  out.writeInt32LE(out.length, LENGTH); out.writeInt32LE(n, NUMCTL); out.writeInt32LE(at, NUMCTL + 4); out.writeInt32LE(at + table.length, 188);
  for (let i = 0, t = M.readInt32LE(184); i < M.readInt32LE(NUMTEX); i++) out.writeInt32LE(M.readInt32LE(t + TEX * i + 76) + table.length, t + TEX * i + 76);
  from.forEach((name, i) => { const b = to.indexOf(name); if (b < 0) return; S.copy(out, M.readInt32LE(NUMBONES + 4) + BONE * b + 40, S.readInt32LE(NUMBONES + 4) + BONE * i + 40, S.readInt32LE(NUMBONES + 4) + BONE * i + 64); });
  return out;
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) { const [s, m] = process.argv.slice(2); writeFileSync(m, addControllers(readFileSync(m), readFileSync(s))); console.log(m, "mended"); }
