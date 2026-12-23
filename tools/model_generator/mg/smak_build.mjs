// The H9 Model Generator's .mdl writer: the made mesh put on a skeleton's model with SMAK (putBody), nothing written by hand.
//
//   node smak_build.mjs job.json
//
// job.json: { smak: "<SMAK>/src/index.mjs", skeleton: "player.mdl", out: "NAME.mdl", name: "NAME",
//             pose: { seq: N } or { seq: null } (rest), pos: [x, y, z, ...] (model space in that pose), uv: [u, v, ...] (0 to 1,
//             from the picture's top left), faces: [a, b, c, ...] (counter-clockwise seen from outside), bone: [b, ...] (one a
//             point), texture: "NAME.bmp" (8 bit), preview: "NAME_preview.png" or null,
//             previewSeq: the animation the preview is drawn in }
//
// What it does: the skeleton model's body 0 of the first bodypart takes the triangles (its other meshes emptied, points and
// normals too) and its picture takes the place of the texture that body wore, every other submodel of every bodypart is
// emptied (the made body is the whole look), the model's own name is set, and it is checked for GoldSrc. The bones, hit
// boxes, attachments, bone controllers and every animation stay the skeleton model's, byte for byte.
// Prints one line of JSON: { ok, tris, verts, norms, bones, sequences, textures, errors, warnings, inherited, emptied, unworn }.
// ASCII only.
import { readFileSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";

const job = JSON.parse(readFileSync(process.argv[2], "utf8"));
const S = await import(pathToFileURL(job.smak).href);

const src = readFileSync(job.skeleton);
const corner = (i) => ({
  p: [job.pos[3 * i], job.pos[3 * i + 1], job.pos[3 * i + 2]],
  uv: [job.uv[2 * i], job.uv[2 * i + 1]],
  bone: job.bone[i],
});
const tris = [];
for (let f = 0; f < job.faces.length; f += 3) tris.push([corner(job.faces[f]), corner(job.faces[f + 1]), corner(job.faces[f + 2])]);

const texName = `${job.name}.bmp`.slice(0, 63);
const texture = S.textureFrom(readFileSync(job.texture), texName);
// the made picture takes the place of the texture the skeleton model's body wears (its first mesh with triangles), so the
// old picture's bytes are written over, not left in the file; corners are given 0 to 1, so any size fits
const first = S.readMdl(src).bodyparts[0];
const shown = first.models[S.bodyOf(src, 0)[0]];
const own = shown?.meshes.find((m) => m.numtris && m.texture)?.texture?.name;
// normals shared over every bend up to 110 degrees: a fold sharper than that (an armpit, a cuff) is lit from both its own sides. Where that makes
// more normals than the engine holds in a submodel (2048), one a point
const body = (smooth) => S.putBody(src, { body: 0, bodypart: 0, tris, texture: own ?? texture, pose: job.pose, smooth, quiet: true });
let put;
try {
  put = body(110);
  if (Math.max(...S.readMdl(put.mdl).bodyparts[0].models.map((m) => m.numnorms)) > 2048) throw new Error("normals");
} catch {
  put = body(180);
}
let mdl = put.mdl;
if (own) mdl = S.replaceTexture(mdl, own, { ...texture, name: texName, flags: 0 }, { quiet: true });

// every other submodel emptied
const emptied = [];
let info = S.readMdl(mdl);
info.bodyparts.forEach((part, b) => {
  part.models.forEach((model, k) => {
    if (b === 0 && k === S.bodyOf(mdl, 0)[0]) return;
    if (!model.meshes.some((m) => m.numtris)) return;
    mdl = S.clearModel(mdl, { bodypart: b, model: k });
    emptied.push(`${part.name}/${model.name}`);
  });
});

// textures no mesh wears any more stay as they are (the skin table names them; making them smaller would only add bytes)
info = S.readMdl(mdl);
const worn = new Set();
for (const part of info.bodyparts)
  for (const model of part.models) for (const m of model.meshes) if (m.numtris && m.texture) worn.add(m.texture.name);
const unworn = info.textures.map((t) => t.name).filter((n) => !worn.has(n));

mdl = S.setModelName(mdl, `${job.name}.mdl`.slice(0, 63));
// warnings the skeleton's own model has too (its animations) are counted, not listed
const found = S.check(mdl, "goldsrc", { source: src });
const isInherited = (w) => /^inherited/i.test(w);
const inherited = found.warnings.filter(isInherited).length;
found.warnings = found.warnings.filter((w) => !isInherited(w));
writeFileSync(job.out, mdl);
if (job.preview) {
  // drawn in a standing animation (it faces +X, the sheet's front); the rest pose of a skeleton may face elsewhere
  const pic = S.sheet(mdl, { seq: job.previewSeq ?? job.pose.seq ?? null, frame: 0, size: 320 });
  writeFileSync(job.preview, S.png(pic.width, pic.height, pic.rgba));
}
info = S.readMdl(mdl);
console.log(
  JSON.stringify({
    ok: found.errors.length === 0,
    tris: put.report.tris,
    verts: put.report.verts,
    norms: put.report.norms,
    bones: info.bones.length,
    sequences: S.sequences(mdl).length,
    textures: info.textures.map((t) => `${t.name} ${t.width}x${t.height}`),
    errors: found.errors,
    // putBody's warning that the old picture no longer fits the new corners is moot: the picture is replaced
    warnings: found.warnings.concat(own ? [] : put.warnings),
    inherited,
    emptied,
    unworn,
  }),
);
