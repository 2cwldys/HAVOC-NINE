// h9safeast.wad, the safe asteroid's own textures, from the pictures textures.py draws into out/textures
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { HERE, M, OUT } from "./lib.mjs";
const dir = join(OUT, "textures");
const list = readFileSync(join(dir, "list.txt"), "utf8").trim().split(/\r?\n/).map((l) => l.split(" "));
writeFileSync(join(HERE, "h9safeast.wad"), M.writeWad(list.map(([name, w, h]) => ({ name, image: { width: +w, height: +h, rgb: new Uint8Array(readFileSync(join(dir, name + ".rgb"))) } }))));
console.log(`h9safeast.wad: ${list.length} textures`);
