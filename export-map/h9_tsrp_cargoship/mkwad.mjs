// h9ship.wad: the ship's own new textures ({h9_window, h9_starstreak, {h9_clear: all see-through, for the bubble that seals a ship's outside), from gen_space.py's raw RGBA pictures.
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { readFileSync, writeFileSync } from "node:fs";
const SMAK = process.env.SMAK ? pathToFileURL(resolve(process.env.SMAK) + "/").href : new URL("../../SMAK/", import.meta.url).href;
const HERE = fileURLToPath(new URL("./", import.meta.url));
const { writeWad } = await import(SMAK + "core/maps/wad.mjs");
const DIR = HERE + "out/space/";
const textures = [["{h9_window", 128], ["h9_starstreak", 256], ["{h9_clear", 16]].map(([name, size]) => ({
  name,
  image: { width: size, height: size, rgba: new Uint8Array(readFileSync(DIR + name + ".rgba")) },
}));
writeFileSync(HERE + "h9ship.wad", writeWad(textures));
console.log("h9ship.wad:", textures.map((t) => t.name).join(", "));
