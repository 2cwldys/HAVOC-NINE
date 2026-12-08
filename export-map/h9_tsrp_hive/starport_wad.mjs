// wads/h9port.wad, the starport's own textures, from the pictures starport_tex.py draws into out/starport_tex
//   python starport_tex.py && node starport_wad.mjs
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { SMAK } from "../lib.mjs";
const { writeWad } = await import(pathToFileURL(join(SMAK, "core/maps/wad.mjs")).href);
const HERE = dirname(fileURLToPath(import.meta.url)), DIR = join(HERE, "out", "starport_tex");
const list = readFileSync(join(DIR, "list.txt"), "utf8").trim().split(/\r?\n/).map((l) => l.split(" "));
writeFileSync(join(HERE, "wads", "h9port.wad"), writeWad(list.map(([name, w, h]) => ({ name, image: { width: +w, height: +h, rgb: new Uint8Array(readFileSync(join(DIR, name + ".rgb"))) } }))));
console.log(list.length, "textures");
