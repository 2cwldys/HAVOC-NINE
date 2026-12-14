// The p_ model in a player's hand, as the game shows it: the p_ model's bones take the player model's bones of
// the same name (the engine's bone merge), the player posed in one of its animations. Written as an OBJ with
// its pictures (the player and the p_ gun, and the donor's p_ for comparison, each its own object) to look at
// in Blender, and a side picture by SMAK's renderer of the player alone for scale.
//   node holdkit.mjs <player.mdl> <p_new.mdl> <p_donor.mdl> <outdir> [--seq aim_onehanded] [--frame 0]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { basename } from "node:path";
import { readMdl, posed, textureOf, png } from "../../../SMAK/src/index.mjs";

const a = process.argv.slice(2);
const opt = (k, d) => (a.includes(k) ? a[a.indexOf(k) + 1] : d);
const [playerFile, pFile, donorFile, out] = a.filter((x, i) => !x.startsWith("--") && !(i > 0 && a[i - 1].startsWith("--")));
const seq = opt("--seq", "aim_onehanded");
const frame = Number(opt("--frame", 0));
mkdirSync(out, { recursive: true });

const player = readFileSync(playerFile);
const pInfo = readMdl(player);
const { tris: playerTris, pose: playerPose } = posed(player, { seq, frame });

const lines = ["mtllib hold.mtl"];
const mtl = [];
let v = 1;
const texDone = new Set();
function emit(label, src, tris) {
  const stem = basename(label);
  const info = readMdl(src);
  const groups = new Map();
  for (const t of tris) {
    const n = t.tex?.name ?? "none";
    (groups.get(n) ?? groups.set(n, []).get(n)).push(t);
  }
  for (const [texName, list] of groups) {
    const i = info.textures.findIndex((t) => t.name === texName);
    const tex = textureOf(src, i);
    const mat = `${stem}_${texName.replace(/\.bmp$/i, "")}`;
    if (!texDone.has(mat)) {
      const rgba = new Uint8Array(tex.width * tex.height * 4);
      for (let k = 0; k < tex.pixels.length; k++) {
        const c = tex.pixels[k] * 3;
        rgba.set([tex.palette[c], tex.palette[c + 1], tex.palette[c + 2], 255], k * 4);
      }
      writeFileSync(`${out}/${mat}.png`, png(tex.width, tex.height, rgba));
      mtl.push(`newmtl ${mat}`, "Kd 1 1 1", `map_Kd ${mat}.png`, "");
      texDone.add(mat);
    }
    lines.push(`o ${mat}`, `usemtl ${mat}`);
    for (const t of list) {
      for (const c of t.c) lines.push(`v ${c.p.map((x) => x.toFixed(4)).join(" ")}`);
      for (const c of t.c) lines.push(`vt ${(c.u / tex.width).toFixed(5)} ${(1 - c.v / tex.height).toFixed(5)}`);
      lines.push(`f ${v}/${v} ${v + 1}/${v + 1} ${v + 2}/${v + 2}`);
      v += 3;
    }
  }
}
emit("player", player, playerTris);
for (const [label, file] of [["p_new", pFile], ["p_donor", donorFile]]) {
  const src = readFileSync(file);
  const info = readMdl(src);
  const pose = info.bones.map((name) => {
    const k = pInfo.bones.indexOf(name);
    if (k < 0) throw new Error(`${file}: bone ${name} not in the player model`);
    return playerPose[k];
  });
  emit(label, src, posed(src, { pose }).tris);
}
writeFileSync(`${out}/hold.obj`, lines.join("\n") + "\n");
writeFileSync(`${out}/hold.mtl`, mtl.join("\n"));
console.log(`hold kit: ${playerTris.length} player triangles, ${seq} frame ${frame} -> ${out}/hold.obj`);
