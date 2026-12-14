// The reference kit: a donor model posed at its first animation's first frame (idle frame 0), written as a
// Wavefront OBJ (one group per texture and bone, so the gun's parts come apart by bone), its textures as PNG
// and a JSON with every bone's matrix at that frame and the attachments. Imported into Blender, the smart gun
// is modelled over it at the donor's size and place (1 Blender unit = 1 game unit, the model's own axes).
//
//   node refkit.mjs <donor.mdl> <outdir> [--seq n] [--frame n]
//
// Shared by export-weapons/smartsmg/build (the same script, another donor).
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { basename } from "node:path";
import { readMdl, posed, attachments, textureOf, png } from "../../../SMAK/src/index.mjs";

const args = process.argv.slice(2);
const opt = (name, fallback) => {
  const i = args.indexOf(name);
  return i >= 0 ? Number(args[i + 1]) : fallback;
};
const [file, outdir] = args.filter((a, i) => !a.startsWith("--") && !(i > 0 && args[i - 1].startsWith("--")));
if (!file || !outdir) {
  console.error("usage: node refkit.mjs <donor.mdl> <outdir> [--seq n] [--frame n]");
  process.exit(2);
}
mkdirSync(outdir, { recursive: true });
const src = readFileSync(file);
const stem = basename(file, ".mdl");
const info = readMdl(src);
const { tris, pose } = posed(src, { seq: opt("--seq", 0), frame: opt("--frame", 0) });

// textures as PNG
const texFile = new Map();
info.textures.forEach((t, i) => {
  const tex = textureOf(src, i);
  const rgba = new Uint8Array(tex.width * tex.height * 4);
  for (let k = 0; k < tex.pixels.length; k++) {
    const c = tex.pixels[k] * 3;
    rgba.set([tex.palette[c], tex.palette[c + 1], tex.palette[c + 2], 255], k * 4);
  }
  const name = `${stem}_${t.name.replace(/\.bmp$/i, "")}.png`;
  writeFileSync(`${outdir}/${name}`, png(tex.width, tex.height, rgba));
  texFile.set(t.name, { name, width: tex.width, height: tex.height });
});

// the OBJ, grouped by texture and bone
const groups = new Map();
for (const t of tris) {
  const texName = t.tex?.name ?? "none";
  const boneName = info.bones[t.c[0].bone];
  const key = `${texName.replace(/\.bmp$/i, "")}__${boneName}`.replace(/\s+/g, "_");
  (groups.get(key) ?? groups.set(key, { texName, tris: [] }).get(key)).tris.push(t);
}
const lines = [`# ${stem} at seq ${opt("--seq", 0)} frame ${opt("--frame", 0)}, game units`, `mtllib ${stem}.mtl`];
const mtl = [];
let v = 1;
for (const [key, g] of groups) {
  const tf = texFile.get(g.texName);
  lines.push(`o ${key}`, `usemtl ${g.texName.replace(/\.bmp$/i, "")}`);
  for (const t of g.tris) {
    for (const c of t.c) lines.push(`v ${c.p.map((x) => x.toFixed(5)).join(" ")}`);
    for (const c of t.c) lines.push(`vt ${(c.u / tf.width).toFixed(6)} ${(1 - c.v / tf.height).toFixed(6)}`);
    lines.push(`f ${v}/${v} ${v + 1}/${v + 1} ${v + 2}/${v + 2}`);
    v += 3;
  }
}
for (const [name, tf] of texFile) mtl.push(`newmtl ${name.replace(/\.bmp$/i, "")}`, "Kd 1 1 1", `map_Kd ${tf.name}`, "");
writeFileSync(`${outdir}/${stem}.obj`, lines.join("\n") + "\n");
writeFileSync(`${outdir}/${stem}.mtl`, mtl.join("\n"));
writeFileSync(
  `${outdir}/${stem}_bones.json`,
  JSON.stringify(
    {
      model: stem,
      bones: info.bones.map((name, i) => ({ name, parent: info.boneParents?.[i] ?? null, matrix: pose[i] })),
      attachments: attachments(src).map((a) => ({ ...a, boneName: info.bones[a.bone] })),
    },
    null,
    1,
  ),
);
console.log(`${stem}: ${tris.length} triangles in ${groups.size} groups, ${info.bones.length} bones -> ${outdir}`);
