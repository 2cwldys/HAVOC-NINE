// A made model's picture put in again, after it was edited (the window's texture editor): nothing else in the .mdl changes.
//
//   node smak_retexture.mjs job.json
//
// job.json: { smak: "<SMAK>/src/index.mjs", mdl: "NAME.mdl", texture: "NAME.bmp" (8 bit, the same size), out: "NAME.mdl",
//             preview: "NAME_preview_after.png" or null, previewSeq: N or null }
// Prints one line of JSON: { ok, texture, errors }.
// ASCII only.
import { readFileSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";

const job = JSON.parse(readFileSync(process.argv[2], "utf8"));
const S = await import(pathToFileURL(job.smak).href);
let mdl = readFileSync(job.mdl);
const info = S.readMdl(mdl);
let worn = null;
for (const part of info.bodyparts)
  for (const model of part.models) for (const m of model.meshes) if (!worn && m.numtris && m.texture) worn = m.texture.name;
if (!worn) {
  console.log(JSON.stringify({ ok: false, texture: null, errors: ["the model wears no texture"] }));
  process.exit(0);
}
const texture = S.textureFrom(readFileSync(job.texture), worn);
mdl = S.replaceTexture(mdl, worn, { ...texture, name: worn, flags: 0 }, { quiet: true });
const found = S.check(mdl, "goldsrc", {});
writeFileSync(job.out, mdl);
if (job.preview) {
  const pic = S.sheet(mdl, { seq: job.previewSeq ?? null, frame: 0, size: 320 });
  writeFileSync(job.preview, S.png(pic.width, pic.height, pic.rgba));
}
console.log(JSON.stringify({ ok: found.errors.length === 0, texture: worn, errors: found.errors }));
