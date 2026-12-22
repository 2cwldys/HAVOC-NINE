// The sentry kit's three skins in one model: skin 0 NEUTRAL (the turret's blue zones repainted worn olive and grey, the lens amber),
// skin 1 BLUE (the placed blue turret's own texture and lens, Republic), skin 2 RED (tsm_turret_red.mdl's own texture and lens,
// Insurrection). The meshes keep their one texture reference; only the skin table (the families) and the texture table grow.
//   addSkins(file, { main: "sentrykit.bmp", glow: "sentrykit_glow.bmp" })   (the names the model's own textures have)
// The family table and texture table are written with the header offsets of SMAK's mdl layout (core/mdl.mjs, HDR and TEXTURE).
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { join, dirname } from "node:path";
const { engineLayout } = await import(pathToFileURL(join(dirname(fileURLToPath(import.meta.url)), "../../../SMAK/core/layout.mjs")).href);

const HERE = dirname(fileURLToPath(import.meta.url));
const K = await import(pathToFileURL(join(HERE, "../../../SMAK/src/index.mjs")).href);
const RED = join(HERE, "../../../H9XASH/ts/models/tsm_turret_red.mdl");
const BLUE = join(HERE, "../../../H9XASH/ts/models/tsm_turret_blue.mdl");

const HDR = { length: 72, numtextures: 180, textureindex: 184, texturedataindex: 188, numskinref: 192, numskinfamilies: 196, skinindex: 200 };
const TEX = { name: 0, flags: 64, width: 68, height: 72, index: 76, sizeof: 80 };
const PALETTE = 768;

const i32 = (b, at) => b.readInt32LE(at);
const put32 = (b, at, v) => b.writeInt32LE(v, at);

/** A colour from the turret's blue to worn olive and grey (neutral); the rest of the palette (rust, dark steel) unchanged. */
function neutralPalette(pal) {
  const out = Buffer.from(pal);
  for (let c = 0; c < 256; c++) {
    const r = pal[c * 3], g = pal[c * 3 + 1], b = pal[c * 3 + 2];
    if (b > r + 15 && b > g) {
      const L = 0.3 * r + 0.59 * g + 0.11 * b;
      out[c * 3] = Math.min(255, L * 0.98);
      out[c * 3 + 1] = Math.min(255, L * 0.94);
      out[c * 3 + 2] = Math.min(255, L * 0.72);
    }
  }
  return out;
}
/** The lens: cyan to amber (the neutral turret's lamp). */
function amberPalette(pal) {
  const out = Buffer.from(pal);
  for (let c = 0; c < 256; c++) {
    const r = pal[c * 3], g = pal[c * 3 + 1], b = pal[c * 3 + 2];
    if (b > r + 15) {
      const L = 0.3 * r + 0.59 * g + 0.11 * b;
      out[c * 3] = Math.min(255, L * 1.25);
      out[c * 3 + 1] = Math.min(255, L * 0.72);
      out[c * 3 + 2] = Math.min(255, L * 0.2);
    }
  }
  return out;
}

/** Reads a texture of a model file by name: { pixels, palette, width, height }. */
function textureNamed(file, name) {
  const src = readFileSync(file);
  const info = K.readMdl(src);
  const i = info.textures.findIndex((t) => t.name === name);
  if (i < 0) throw new Error(`${file}: no texture ${name}`);
  const t = K.textureOf(src, i);
  return { width: t.width, height: t.height, pixels: Buffer.from(t.pixels), palette: Buffer.from(t.palette) };
}

/**
 * Adds the three skin families to the model at `file` (in place). `names` says which of its textures are the kit's picture and its lens.
 * Returns what it wrote: the texture numbers of each family.
 */
export function addSkins(file, names) {
  const src = readFileSync(file);
  const count = i32(src, HDR.numtextures);
  const tIndex = i32(src, HDR.textureindex);
  const refs = i32(src, HDR.numskinref);
  const families = i32(src, HDR.numskinfamilies);
  const sIndex = i32(src, HDR.skinindex);

  // the model's own textures
  const own = [];
  for (let i = 0; i < count; i++) {
    const e = tIndex + i * TEX.sizeof;
    const name = src.subarray(e, e + 64).toString("latin1").replace(/\0.*$/, "");
    const width = i32(src, e + TEX.width), height = i32(src, e + TEX.height), at = i32(src, e + TEX.index);
    const flags = i32(src, e + TEX.flags);
    own.push({ name, width, height, flags, data: src.subarray(at, at + width * height + PALETTE) });
  }
  const mainI = own.findIndex((t) => t.name === names.main), glowI = own.findIndex((t) => t.name === names.glow);
  if (mainI < 0 || glowI < 0) throw new Error(`${file}: textures ${names.main} and ${names.glow} not found`);
  const main = own[mainI], glow = own[glowI];

  // the new textures: the neutral pair from the blue pair, the red pair from the red turret's own
  const pixelsOf = (d, w, h) => d.subarray(0, w * h);
  const paletteOf = (d, w, h) => d.subarray(w * h, w * h + PALETTE);
  const redMain = textureNamed(RED, "turret_red.bmp"), redGlow = textureNamed(RED, "turret_red_glow.bmp");
  const news = [
    { name: `${names.main.replace(/\.bmp$/, "")}_neutral.bmp`, width: main.width, height: main.height, flags: main.flags, pixels: pixelsOf(main.data, main.width, main.height), palette: neutralPalette(paletteOf(main.data, main.width, main.height)) },
    { name: `${names.glow.replace(/\.bmp$/, "")}_neutral.bmp`, width: glow.width, height: glow.height, flags: glow.flags, pixels: pixelsOf(glow.data, glow.width, glow.height), palette: amberPalette(paletteOf(glow.data, glow.width, glow.height)) },
    { name: "turret_red.bmp", width: redMain.width, height: redMain.height, flags: main.flags, pixels: redMain.pixels, palette: redMain.palette },
    { name: "turret_red_glow.bmp", width: redGlow.width, height: redGlow.height, flags: glow.flags, pixels: redGlow.pixels, palette: redGlow.palette },
  ];
  const neutralMain = count, neutralGlow = count + 1, redMainI = count + 2, redGlowI = count + 3;

  // the file, grown at its end: the new textures' data, the texture table with four more entries, the family table with three families
  const parts = [src];
  let at = src.length;
  const addData = (buf) => { const from = at; parts.push(buf); at += buf.length; return from; };
  const dataAt = news.map((t) => addData(Buffer.concat([t.pixels, t.palette])));
  const table = Buffer.alloc((count + news.length) * TEX.sizeof);
  src.copy(table, 0, tIndex, tIndex + count * TEX.sizeof);
  news.forEach((t, k) => {
    const e = (count + k) * TEX.sizeof;
    Buffer.from(t.name, "latin1").copy(table, e + TEX.name, 0, 63);
    put32(table, e + TEX.flags, t.flags);
    put32(table, e + TEX.width, t.width);
    put32(table, e + TEX.height, t.height);
    put32(table, e + TEX.index, dataAt[k]);
  });
  const tableAt = addData(table);

  // the families: 0 neutral, 1 blue (the model's own), 2 red
  const own0 = []; // family 0 of the model: skinref -> texture number
  for (let r = 0; r < refs; r++) own0.push(src.readInt16LE(sIndex + r * 2));
  const remap = (map) => own0.map((t) => (map[t] !== undefined ? map[t] : t));
  const toNeutral = remap({ [mainI]: neutralMain, [glowI]: neutralGlow });
  const toRed = remap({ [mainI]: redMainI, [glowI]: redGlowI });
  const fam = [toNeutral, own0, toRed];
  const skins = Buffer.alloc(fam.length * refs * 2);
  fam.forEach((f, k) => f.forEach((t, r) => skins.writeInt16LE(t, (k * refs + r) * 2)));
  const skinsAt = addData(skins);

  const out = Buffer.concat(parts);
  put32(out, HDR.numtextures, count + news.length);
  put32(out, HDR.textureindex, tableAt);
  put32(out, HDR.numskinfamilies, fam.length);
  put32(out, HDR.skinindex, skinsAt);
  put32(out, HDR.length, out.length);
  // the engine wants the texture table before the texture data: SMAK's own layout pass puts the parts in the engine's order
  const laid = engineLayout(out);
  writeFileSync(file, laid);
  return { families: fam.length, textures: count + news.length, neutral: toNeutral, blue: own0, red: toRed };
}
