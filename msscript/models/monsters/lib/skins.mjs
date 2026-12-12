// The skin families of the hive's monsters: the painted picture as skin 0 and, after it, the same pictures in the tints of the
// variants (toxic, acid, alpha), so that one model file carries every kind of a monster and the script picks one with
// "setprop ent_me skin N". A tint is a new palette for a copy of each picture; the pixels are the painted ones.
import { smak, ramp, lum, clamp, mix, hex } from "./base.mjs";

const HDR = { numtextures: 180, textureindex: 184, texturedataindex: 188, numskinref: 192, numskinfamilies: 196, skinindex: 200 };
const TEXTURE = { name: 0, flags: 64, width: 68, height: 72, index: 76, sizeof: 80 };
const SKINREF = 2;

// The variants' tints, each a ramp over the colour's brightness and how much of the painted colour stays under it
export const TINTS = {
  // toxic: a sick green, the growths brighter
  toxic: { stops: [[0, hex(0x061204)], [0.35, hex(0x1f4410)], [0.7, hex(0x5e9a1c)], [1, hex(0xc4ff5a)]], keep: 0.25, lift: 1.15 },
  // acid: a burning yellow over dark brown
  acid: { stops: [[0, hex(0x140c02)], [0.35, hex(0x4a3406)], [0.7, hex(0xb08a10)], [1, hex(0xfff04a)]], keep: 0.25, lift: 1.2 },
  // alpha: near black with red heat in the light parts
  alpha: { stops: [[0, hex(0x060202)], [0.4, hex(0x380806)], [0.75, hex(0x9a1a0a)], [1, hex(0xff5a2a)]], keep: 0.15, lift: 1.35 },
};
export const VARIANTS = ["toxic", "acid", "alpha"];

/** A colour of the painted picture in a tint (0 to 1 each). */
export function tinted(c, tint) {
  const t = clamp(lum(c) * tint.lift, 0, 1);
  return mix(ramp(tint.stops, t), c, tint.keep);
}

/**
 * The model with `keep` skin families (the first ones, as painted) followed by those families again in each of `tints`
 * (TINTS' entries): families keep * (1 + tints.length). A picture worn by a kept family is copied once a tint, its palette
 * tinted; a picture no kept family wears is cleared to one dark colour, so no old picture stays in the file. Holes (a
 * masked picture's last colour) stay holes. `drop`: names of pictures to clear all the same (those of a body no script shows).
 */
export function withVariantSkins(mdl, { keep = 1, tints = VARIANTS.map((v) => TINTS[v]), drop = [] } = {}) {
  const src = Buffer.from(mdl);
  const i32 = (at) => src.readInt32LE(at);
  const count = i32(HDR.numtextures), refs = i32(HDR.numskinref);
  const families = smak.skinFamilies(src).slice(0, keep);
  const info = smak.readMdl(src);
  const worn = [...new Set(families.flat())].filter((i) => !drop.includes(info.textures[i].name)).sort((a, b) => a - b);
  // the pictures no kept family wears: one dark colour, at their own size
  let out = src;
  for (let i = 0; i < count; i++) {
    if (worn.includes(i)) continue;
    const t = info.textures[i];
    const palette = new Uint8Array(768);
    palette.set([12, 10, 9], 0);
    if (t.flags & 64) palette.set([0, 0, 255], 765);
    out = smak.replaceTexture(out, t.name, { name: t.name, width: t.width, height: t.height, pixels: new Uint8Array(t.width * t.height), palette, flags: t.flags }, { quiet: true });
  }
  // the copies, appended after the file's own pictures: one table entry and one block of pixels and palette each
  const parts = [out];
  let length = out.length;
  const add = (buf) => { const at = length; parts.push(buf); length += buf.length; return at; };
  const entries = [];
  const copyOf = new Map(); // `${tint}:${texture}` -> its number
  tints.forEach((tint, k) => {
    for (const i of worn) {
      const t = smak.textureOf(out, info.textures[i].name);
      const palette = Uint8Array.from(t.palette);
      const last = info.textures[i].flags & 64 ? 255 : 256;
      for (let c = 0; c < last; c++) {
        const rgb = tinted([palette[c * 3] / 255, palette[c * 3 + 1] / 255, palette[c * 3 + 2] / 255], tint);
        for (let a = 0; a < 3; a++) palette[c * 3 + a] = Math.round(clamp(rgb[a], 0, 1) * 255);
      }
      const data = Buffer.concat([Buffer.from(t.pixels), Buffer.from(palette)]);
      const entry = Buffer.alloc(TEXTURE.sizeof);
      const name = `v${k + 1}_${info.textures[i].name}`.slice(0, 63);
      entry.write(name, TEXTURE.name, "latin1");
      entry.writeInt32LE(info.textures[i].flags, TEXTURE.flags);
      entry.writeInt32LE(t.width, TEXTURE.width);
      entry.writeInt32LE(t.height, TEXTURE.height);
      entry.writeInt32LE(add(data), TEXTURE.index);
      copyOf.set(`${k}:${i}`, count + entries.length);
      entries.push(entry);
    }
  });
  const oldTable = out.readInt32LE(HDR.textureindex);
  const table = Buffer.concat([out.subarray(oldTable, oldTable + count * TEXTURE.sizeof), ...entries]);
  const tableAt = add(table);
  const all = [...families, ...tints.flatMap((_, k) => families.map((f) => f.map((i) => copyOf.get(`${k}:${i}`) ?? i)))];
  const skins = Buffer.alloc(all.length * refs * SKINREF);
  all.forEach((f, n) => f.forEach((tex, r) => skins.writeInt16LE(tex, (n * refs + r) * SKINREF)));
  const skinsAt = add(skins);
  const whole = Buffer.concat(parts);
  whole.writeInt32LE(count + entries.length, HDR.numtextures);
  whole.writeInt32LE(tableAt, HDR.textureindex);
  whole.writeInt32LE(all.length, HDR.numskinfamilies);
  whole.writeInt32LE(skinsAt, HDR.skinindex);
  whole.writeInt32LE(whole.length, 72); // the header's length
  return smak.engineLayout(whole);
}
