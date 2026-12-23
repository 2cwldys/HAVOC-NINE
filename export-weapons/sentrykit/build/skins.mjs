// More skins in a model that has one: each texture named gets its other pictures, and the family table a row for each.
//   skinFamilies(mdl, [{ name: "sentrykit_main.bmp", others: [texture, texture] }, ...])   family 0 as the model is, 1 and 2 the others
// The tables are written with the header's offsets (SMAK/core/mdl.mjs) at the file's end; SMAK's layout pass then puts them in order.
import { pathToFileURL, fileURLToPath } from "node:url";
const { engineLayout } = await import(pathToFileURL(fileURLToPath(new URL("../../../SMAK/core/layout.mjs", import.meta.url))).href);
const HDR = { length: 72, textures: 180, textureAt: 184, refs: 192, families: 196, skinAt: 200 };

export function skinFamilies(mdl, list) {
  const src = Buffer.from(mdl), i32 = (at) => src.readInt32LE(at);
  const count = i32(HDR.textures), tableAt = i32(HDR.textureAt), refs = i32(HDR.refs), skinAt = i32(HDR.skinAt);
  const nameOf = (i) => src.subarray(tableAt + i * 80, tableAt + i * 80 + 64).toString("latin1").replace(/\0.*$/s, "");
  const chunks = [src], entries = [src.subarray(tableAt, tableAt + count * 80)];
  let end = src.length, next = count;
  const push = (b) => { const at = end; chunks.push(b); end += b.length; return at; };
  const own = Array.from({ length: refs }, (_, r) => src.readInt16LE(skinAt + r * 2));
  const rows = [own, ...list[0].others.map(() => [...own])];
  for (const { name, others } of list) {
    const was = Array.from({ length: count }, (_, i) => i).find((i) => nameOf(i) === name);
    if (was === undefined) throw new Error(`skinFamilies: no texture ${name}`);
    others.forEach((t, k) => {
      const e = Buffer.alloc(80);
      e.write(t.name, 0, 63, "latin1");
      e.writeInt32LE(t.flags ?? 0, 64); e.writeInt32LE(t.width, 68); e.writeInt32LE(t.height, 72);
      e.writeInt32LE(push(Buffer.concat([Buffer.from(t.pixels), Buffer.from(t.palette)])), 76);
      entries.push(e);
      own.forEach((v, r) => { if (v === was) rows[k + 1][r] = next; });
      next++;
    });
  }
  const table = push(Buffer.concat(entries));
  const skins = Buffer.alloc(rows.length * refs * 2);
  rows.forEach((row, f) => row.forEach((v, r) => skins.writeInt16LE(v, (f * refs + r) * 2)));
  const skinsAt = push(skins), out = Buffer.concat(chunks);
  for (const [at, v] of [[HDR.textures, next], [HDR.textureAt, table], [HDR.families, rows.length], [HDR.skinAt, skinsAt], [HDR.length, out.length]]) out.writeInt32LE(v, at);
  return engineLayout(out);
}
