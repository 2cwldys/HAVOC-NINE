// h9ship.wad: the ship's own new textures ({h9_window, h9_starstreak, {h9_clear: all see-through, for the bubble that seals a ship's outside), from gen_space.py's raw RGBA pictures,
// and the transporter pad's (padtex.mjs). Without gen_space.py's pictures (out\space; it needs Pillow) the three are taken from h9ship.wad as it is.
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { readFileSync, writeFileSync, existsSync } from "node:fs";
import { padTextures } from "./padtex.mjs";
const SMAK = process.env.SMAK ? pathToFileURL(resolve(process.env.SMAK) + "/").href : new URL("../../SMAK/", import.meta.url).href;
const HERE = fileURLToPath(new URL("./", import.meta.url));
const { writeWad, readWad } = await import(SMAK + "core/maps/wad.mjs");
const DIR = HERE + "out/space/";
const WADFILE = HERE + "h9ship.wad";
const old = existsSync(WADFILE) ? readWad(readFileSync(WADFILE)).textures : [];
// a texture of the WAD as it is, as RGBA: its palette's colours, the last one see-through in a { texture
const rgbaOf = (t) => {
  const rgba = new Uint8Array(t.width * t.height * 4);
  for (let i = 0; i < t.width * t.height; i++) {
    const k = t.pixels[i];
    rgba.set([t.palette[k * 3], t.palette[k * 3 + 1], t.palette[k * 3 + 2], t.name.startsWith("{") && k === 255 ? 0 : 255], i * 4);
  }
  return rgba;
};
const space = [["{h9_window", 128], ["h9_starstreak", 256], ["{h9_clear", 16]].map(([name, size]) => {
  if (existsSync(DIR + name + ".rgba")) return { name, image: { width: size, height: size, rgba: new Uint8Array(readFileSync(DIR + name + ".rgba")) } };
  const was = old.find((t) => t.name.toLowerCase() === name.toLowerCase());
  if (!was) throw new Error(name + ": no " + DIR + name + ".rgba and not in h9ship.wad: run gen_space.py");
  return { name, image: { width: was.width, height: was.height, rgba: rgbaOf(was) } };
});
const textures = [...space, ...padTextures()];
writeFileSync(WADFILE, writeWad(textures));
console.log("h9ship.wad:", textures.map((t) => t.name).join(", "));
