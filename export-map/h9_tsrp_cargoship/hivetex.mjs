// The hive's own textures, for the cargo ship: every texture h9_tsrp_hive.bsp embeds, written to hive.wad (unchanged,
// palette and all), and a contact sheet of them (hive_sheet_N.png, labelled) to choose from.
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
const SMAK = process.env.SMAK ? pathToFileURL(resolve(process.env.SMAK) + "/").href : new URL("../../SMAK/", import.meta.url).href;
const HERE = fileURLToPath(new URL("./", import.meta.url));
const { readBsp, embeddedTexture } = await import(SMAK + "core/maps/bsp.mjs");
const { writeWad } = await import(SMAK + "core/maps/wad.mjs");
const { textureRgba } = await import(SMAK + "core/maps/miptex.mjs");
const { png } = await import(SMAK + "core/image.mjs");

const OUT = HERE + "out";
mkdirSync(OUT, { recursive: true });
const bsp = readBsp(readFileSync(HERE + "../../H9XASH/ts/maps/h9_tsrp_hive.bsp"));
const textures = [];
for (let i = 0; i < bsp.textures.length; i++) {
  const t = embeddedTexture(bsp, i);
  if (t) textures.push(t);
}
// animated and random-tiling frames after the first (+1, +2 ... +a, +b) are left out of the sheet, kept in the wad
const shown = textures.filter((t) => !/^[+-][1-9b-j]/i.test(t.name));
writeFileSync(OUT + "/hive.wad", writeWad(textures));
console.log("hive.wad:", textures.length, "textures; sheet:", shown.length);

// the sheet: 96 x 96 cells, 12 across, the name under each; one sheet per 96 textures
const CELL = 96, LABEL = 12, ACROSS = 12, PER = 96;
const font = await import(SMAK + "core/font.mjs").catch(() => null);
for (let s = 0; s * PER < shown.length; s++) {
  const part = shown.slice(s * PER, (s + 1) * PER);
  const rows = Math.ceil(part.length / ACROSS);
  const W = ACROSS * CELL, H = rows * (CELL + LABEL);
  const rgba = new Uint8Array(W * H * 4).fill(24);
  part.forEach((t, k) => {
    const img = textureRgba(t);
    const x0 = (k % ACROSS) * CELL, y0 = Math.floor(k / ACROSS) * (CELL + LABEL);
    for (let y = 0; y < CELL; y++)
      for (let x = 0; x < CELL; x++) {
        const sx = Math.floor((x * img.width) / CELL), sy = Math.floor((y * img.height) / CELL);
        const si = (sy * img.width + sx) * 4, di = ((y0 + y) * W + x0 + x) * 4;
        rgba[di] = img.rgba[si]; rgba[di + 1] = img.rgba[si + 1]; rgba[di + 2] = img.rgba[si + 2]; rgba[di + 3] = 255;
      }
    if (font && font.drawText) font.drawText({ width: W, height: H, rgba }, t.name.slice(0, 15), x0 + 2, y0 + CELL + 2, [255, 220, 120]);
  });
  writeFileSync(OUT + "/hive_sheet_" + (s + 1) + ".png", png(W, H, rgba));
}
writeFileSync(OUT + "/hive_names.txt", shown.map((t) => t.name + " " + t.width + "x" + t.height).join("\n"));
