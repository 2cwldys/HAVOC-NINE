// EntMod's phaser in TS's own hands: the Glock-18's v_ model (its right arm, bones, idle and draw; the left arm out of the picture) with its gun taken out and the phaser of
// EntMod's v_phaser.mdl put on its gun bone, in rigid pieces, one for each of the phaser's pictures (SMAK's putRigid; no studiomdl).
// The animations stand at EntMod's numbers: 0 idle, 9 draw, 10 holster (the draw played backwards); every other number is the idle, as
// nothing of the Glock's (its reload, its shots) belongs to this tool.
//   node models.mjs [--out <folder>] [--previews <folder>] [--at x,y,z] [--scale n] [--wide n] [--turn pitch,yaw]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import {
  readMdl, emptyMesh, posed, apply34, inverse34, HANDS, setModelName, attachments, setAttachments, readSequence, addSequence, textureOf,
  replaceSequence, setEvents, events, render, png,
} from "../../../SMAK/src/index.mjs";
import { putRigid } from "../../../SMAK/make/bodies.mjs";
import { pruneVerts } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const args = process.argv.slice(2);
const get = (k, d) => (args.includes(k) ? args[args.indexOf(k) + 1] : d);
const nums = (s) => s.split(",").map(Number);
const game = here("../../../H9XASH/ts");
const out = get("--out", here("../ts/models/h9"));
const AT = nums(get("--at", "14.9,-5.6,-3.8"));  // where the middle of the phaser goes, in the Glock's space (x ahead, y left, z up)
const SCALE = Number(get("--scale", "0.7"));     // its size in the hand
const WIDE = Number(get("--wide", "0.58"));       // and how wide it is of that: its grip is wider than a pistol's
const [PITCH, YAW] = nums(get("--turn", "23,3")).map((d) => (d * Math.PI) / 180); // tipped back, so that its handle runs down through the fist and not its body

const phaser = readFileSync(`${game}/addons/EntMod/models/v_phaser.mdl`);
const glock = readFileSync(`${game}/models/v_glock18.mdl`);

// The left arm (Bone01, its forearm, and all under it) stays in the model for the client's wrist raise (cl_h9_wrist), parked below the
// picture as the held flashlight parks its own (../../flashlight/build/models.mjs): the phaser is held in the right hand alone.
const PARK = [4, 11, -26];

// the phaser's own triangles as it is held in its idle, turned, scaled and moved into the Glock's hand
const gun = posed(phaser, { seq: 0, frame: 0 }).tris.filter((t) => !HANDS.test(t.tex?.name ?? ""));
const points = gun.flatMap((t) => t.c.map((c) => c.p));
const mid = [0, 1, 2].map((a) => (Math.min(...points.map((p) => p[a])) + Math.max(...points.map((p) => p[a]))) / 2);
const place = (p) => {
  let [x, y, z] = p.map((v, a) => (v - mid[a]) * SCALE * (a === 1 ? WIDE : 1));
  [x, y] = [x * Math.cos(YAW) - y * Math.sin(YAW), x * Math.sin(YAW) + y * Math.cos(YAW)];
  [x, z] = [x * Math.cos(PITCH) - z * Math.sin(PITCH), x * Math.sin(PITCH) + z * Math.cos(PITCH)];
  return [x + AT[0], y + AT[1], z + AT[2]];
};

const info = readMdl(glock);
const { pose } = posed(glock, { seq: 0, frame: 0 });
const root = info.bones.indexOf("pistolaz");
const into = inverse34(pose[root]);
let mdl = glock;
info.bodyparts.forEach((part, bp) => part.models.forEach((model, m) => model.meshes.forEach((mesh, k) => {
  if (mesh.numtris && !HANDS.test(mesh.texture.name)) mdl = emptyMesh(mdl, { bodypart: bp, model: m, mesh: k });
})));
mdl = pruneVerts(mdl);

const pictures = [...new Set(gun.map((t) => t.tex.name))];
for (const name of pictures) {
  const mine = gun.filter((t) => t.tex.name === name);
  const { width, height } = mine[0].tex;
  mdl = putRigid(mdl, {
    pieces: [{ bone: "pistolaz", name, tris: mine.map((t) => [...t.c].reverse().map((c) => ({ p: apply34(into, place(c.p)), uv: [c.u / width, c.v / height] }))) }],
    texture: textureOf(phaser, name), space: "bone", name: `phaser_${name.replace(/\W.*$/, "")}`, smooth: 40,
  }).mdl;
}

// the muzzle: the middle of the phaser's front, and a point 6 units ahead of it
const front = gun.filter((t) => t.tex.name === "muzzle.bmp").flatMap((t) => t.c.map((c) => place(c.p)));
const muzzle = [Math.max(...front.map((p) => p[0])), ...[1, 2].map((a) => front.reduce((s, p) => s + p[a], 0) / front.length)];
const list = attachments(mdl);
list[0] = { ...list[0], bone: root, pos: apply34(into, muzzle) };
list[1] = { ...list[1], bone: root, pos: apply34(into, [muzzle[0] + 6, muzzle[1], muzzle[2]]) };
mdl = setAttachments(mdl, list);

const fore = info.bones.indexOf("Bone01"), hand = info.bones.indexOf("Bone02");
const parent = glock.readInt32LE(glock.readInt32LE(144) + fore * 112 + 32);
const shift = [0, 1, 2].map((a) => PARK[a] - pose[hand][a][3]);
const parked = apply34(inverse34(pose[parent]), [0, 1, 2].map((a) => pose[fore][a][3] + shift[a]));
const oneHanded = (sequence) => {
  const still = readSequence(glock, "idle").frames[0][fore];
  return { ...sequence, frames: sequence.frames.map((f) => f.map((six, b) => (b === fore ? [...parked, ...still.slice(3)] : [...six]))) };
};
const idle = oneHanded(readSequence(glock, "idle")), draw = oneHanded(readSequence(glock, "draw")), drawEvents = events(glock, "draw");
const count = 6;
for (let n = 0; n < count; n++) {
  mdl = replaceSequence(mdl, n, { frames: idle.frames, fps: idle.fps });
  mdl = setEvents(mdl, n, []);
}
for (const [name, frames, ev] of [["idle6", idle.frames], ["idle7", idle.frames], ["idle8", idle.frames], ["draw9", draw.frames, drawEvents],
  ["holster", [...draw.frames].reverse()]])
  mdl = addSequence(mdl, { name, frames, fps: name === "draw9" || name === "holster" ? draw.fps : idle.fps, events: ev ?? [] });
mdl = setModelName(mdl, "v_entmover.mdl");

mkdirSync(out, { recursive: true });
writeFileSync(`${out}/v_entmover.mdl`, mdl);
const previews = get("--previews", null);
if (previews) {
  mkdirSync(previews, { recursive: true });
  const save = (name, opts) => { const i = render(mdl, { frame: 0, seq: 0, ...opts }); writeFileSync(`${previews}/${name}.png`, png(i.width, i.height, i.rgba)); };
  save("first", { view: "first", width: 960, height: 540 });
  save("side", { view: "side", pitch: 0, width: 700, height: 500, zoom: 1.6 });
  save("draw", { view: "first", seq: 9, frame: 14, width: 960, height: 540 });
}
console.log(JSON.stringify({ bytes: mdl.length, pictures, tris: gun.length, muzzle }));
