// More skin families on a finished model, so that the game changes its look by pev->skin alone: the damaged mechs (make-mech-damage.mjs) and the
// damaged benches (make-craftbench.mjs).
import * as K from "../smak/src/index.mjs";

// The model with one more skin family for each step: the first family with each painted texture's
// references pointing at its copy for that step.
export function withFamilies(src, steps) {
  const info = K.readMdl(src);
  const first = K.skinFamilies(src)[0];
  const count = src.readInt32LE(180), table = src.readInt32LE(184);
  const parts = [src];
  let size = src.length;
  const add = (buf) => {
    const pad = (4 - (size % 4)) % 4;
    if (pad) parts.push(Buffer.alloc(pad));
    size += pad;
    const at = size;
    parts.push(buf);
    size += buf.length;
    return at;
  };
  const entries = [Buffer.from(src.subarray(table, table + count * 80))];
  const families = [first];
  let next = count;
  for (const step of steps) {
    const family = first.slice();
    for (const [name, tex] of Object.entries(step)) {
      const was = info.textures.findIndex((t) => t.name === name);
      const entry = Buffer.alloc(80);
      entry.write(tex.name, 0, 63, "latin1");
      entry.writeInt32LE(info.textures[was].flags, 64);
      entry.writeInt32LE(tex.width, 68);
      entry.writeInt32LE(tex.height, 72);
      entry.writeInt32LE(add(Buffer.concat([Buffer.from(tex.pixels), Buffer.from(tex.palette)])), 76);
      entries.push(entry);
      first.forEach((t, ref) => { if (t === was) family[ref] = next; });
      next++;
    }
    families.push(family);
  }
  const tableAt = add(Buffer.concat(entries));
  const skins = Buffer.alloc(families.length * first.length * 2);
  families.forEach((f, i) => f.forEach((t, ref) => skins.writeInt16LE(t, (i * first.length + ref) * 2)));
  const skinAt = add(skins);
  const out = Buffer.concat(parts, size);
  out.writeInt32LE(next, 180);
  out.writeInt32LE(tableAt, 184);
  out.writeInt32LE(families.length, 196);
  out.writeInt32LE(skinAt, 200);
  out.writeInt32LE(out.length, 72);
  return K.engineLayout(out);
}
