// The rock and ground pictures of The Specialists' own specialists.wad that textures.py recolours: written into out/sources as raw RGB.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { GAME, M, OUT } from "./lib.mjs";
const dir = join(OUT, "sources"); mkdirSync(dir, { recursive: true });
const wad = M.readWad(readFileSync(join(GAME, "ts/specialists.wad")));
const list = [];
for (const name of ["rocks", "rocks3", "rocks4", "snowrocks", "canyon_bryce2", "dusty1", "redground", "masphalt5", "masphalt2"]) {
  const t = M.textureFromWad(wad, name);
  if (!t) { console.log("no", name); continue; }
  const p = M.textureRgba(t), rgb = Buffer.alloc(p.width * p.height * 3);
  for (let i = 0; i < p.width * p.height; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = p.rgba[i * 4 + k];
  writeFileSync(join(dir, name + ".rgb"), rgb); list.push(`${name} ${p.width} ${p.height}`);
}
writeFileSync(join(dir, "list.txt"), list.join("\n")); console.log(list.join(", "));
