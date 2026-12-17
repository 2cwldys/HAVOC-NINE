// The ARP Flashlight's v_, p_ and w_ models (weapon 46), with SMAK: the torch design.mjs draws (source/torch.json), held overhand.
//   node models.mjs [--models <H9XASH/ts/models>] [--src <folder>] [--out <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
//
// THE v_ MODEL. One arm: the right forearm and hand of TS's own first-person arms (v_glock18.mdl's Bone23 and Bone24, with its
// fingers and its arms256.bmp skin, which the team hands copies recolour); the pistol and its silencer and light are taken out, and
// the left arm is kept but parked out of sight for the client's wrist raise (PARK, below). The torch goes in the fist through the hole the pistol's grip made, its lens out of the little finger's side and its
// tail cap at the thumb: the overhand ("ice pick") grip police use. None of the pistol's animations stay: every animation here is
// our own, keyed on the forearm and the wrist (armPose, below) and the thumb:
//   0 idle     the hold low on the right where a pistol is held, the lens forward, a slow breathing sway (61 frames at 30, a loop)
//   1 draw     brought up from below the screen into the hold
//   2 holster  taken down out of sight
//   3 toggle   the thumb presses the tail cap's button, a small click of the fist
//   4 swing    the smack (primary attack): a short chop, the fist lifted a little, then forward and down, the head of the torch leading
//   5 swing2   the second smack (the miss): the same chop a little across, toward the middle
// Attachment 0 is the middle of the lens front (where the client starts the beam), 1 six units ahead of it along the torch.
//
// The arm is TS's own at its own length: the forearm lies where the Glock-18's lies (from the lower right, its open end behind the
// eye) and the fist where the pistol's grip is, so the torch is seen as big, as low and as far to the right as a pistol, with no
// more of the arm (check_arm.mjs tests that against v_glock18.mdl itself, and that no bone is stretched).
//
// THE p_ MODEL is the torch alone on one bone, in its own space (the fist at the origin, the lens along +x): the client puts that
// bone in the holder's fist (reTS/cl_dll/h9_flashlightpose_calc.h), so no player model needs a bone name or an animation for it.
// Attachments 0 and 1 as the v_ model's. THE w_ MODEL is the torch alone, lying flat.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import {
  readMdl, emptyMesh, clearModel, setModelName, setAttachments, attachments, readSequence, replaceSequence,
  setEvents, sequences, animate, unpng, rgbOf, indexed, HANDS, buildMdl,
} from "../../../SMAK/src/index.mjs";
import { putRigid } from "../../../SMAK/make/bodies.mjs";
import { pruneVerts, argsOf } from "../../smartpistol/build/smartgun.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
mkdirSync(dirs.out, { recursive: true });
const A = animate;
const add = (a, b) => a.map((x, k) => x + b[k]);
const sub = (a, b) => a.map((x, k) => x - b[k]);
const mul = (a, s) => a.map((x) => x * s);
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit = (a) => mul(a, 1 / (Math.hypot(...a) || 1));

const torch = JSON.parse(readFileSync(`${dirs.src}/torch.json`, "utf8"));
const texOf = (file, name, flags) => Object.assign(indexed(rgbOf(unpng(readFileSync(`${dirs.src}/${file}`))), name), { flags });

/** A frame for the torch: its axis `x` (the lens's way), `upHint` a way across it, its middle (the fist) at `at`. */
const frameOf = (at, x, upHint) => {
  const X = unit(x);
  const Y = unit(cross(upHint, X));
  const Z = cross(X, Y);
  return { at, X, Y, Z, place: (p) => add(at, add(mul(X, p[0]), add(mul(Y, p[1]), mul(Z, p[2])))) };
};
/** The torch's parts carried into a bone's space by `toBone` (torch space -> bone space), one piece a texture. */
const piecesOf = (parts, bone, toBone) =>
  ["main", "glow"].map((texture) => ({
    texture,
    bone,
    name: `torch_${texture}`,
    tris: parts.filter((p) => p.texture === texture).flatMap((p) => p.tris.map((t) => t.map((c) => ({ p: toBone(c.p), uv: c.uv })))),
  }));
const putTorch = (src, pieces, textures, name) => {
  let mdl = src;
  for (const piece of pieces)
    mdl = putRigid(mdl, { pieces: [piece], texture: textures[piece.texture], space: "bone", name: `${name}_${piece.texture}`, smooth: 40 }).mdl;
  return mdl;
};
/** Renames sequence `i` (32 Latin-1 letters at the start of its description; the header's seqindex at 168, 176 bytes each). */
const renameSequence = (src, i, name) => {
  const buf = Buffer.from(src);
  const at = buf.readInt32LE(168) + i * 176;
  buf.fill(0, at, at + 32);
  buf.write(name, at, "latin1");
  return buf;
};
const inBone = (w, p) => A.qturn(A.qconj(w.q), sub(p, w.p));
const vTex = { main: texOf("flashlight.png", "torch.bmp", 0), glow: texOf("flashlight_glow.png", "torch_glow.bmp", 4) };

// ======================================================================================== first person
const vDonor = readFileSync(`${dirs.models}/v_glock18.mdl`);
const vInfo = readMdl(vDonor);
const rig = A.rigOf(vDonor);
const B = (name) => rig.index(name);
const ROOT = B("Bone45"), FORE = B("Bone23"), HAND = B("Bone24");
const THUMB = [B("Bone25"), B("Bone26"), B("Bone27")];
const INDEX = [B("Bone29"), B("Bone30"), B("Bone31")], MIDDLE = [B("Bone33"), B("Bone34"), B("Bone35")];
const idle0 = A.poseOfValues(rig, readSequence(vDonor, "idle").frames[0]);
const W0 = A.worldOf(rig, idle0);

// The fist's hole at the donor's idle frame 0, in the model: the middle of the pistol's grip under the fingers' roots, and the way
// through it from the thumb's side to the little finger's (the line of the fingers' roots, Bone29 the index to Bone41 the little
// finger); the palm faces the grip from the right, so +y (left) is the way the palm looks.
const GRIP = { at: [9.4, -5.6, -5.8], through: unit([-0.2, 0.05, -0.98]), palm: [0, 1, 0] };
const gripFrame = frameOf(GRIP.at, GRIP.through, GRIP.palm);
// The torch's own seat in the fist: the pistol's grip is wider than the torch, so the middle of the hole the curled fingers leave
// is not where the pistol's grip middle was; the torch is moved across its axis (along the grip frame's Y and Z) into that middle,
// so the fingers wrap round the knurling (seen in the hold: toward the thumb's side, a little left on the screen). The hand and the
// arm's poses are still placed by GRIP.at, so only the torch moves.
const SEAT = [-1.1, 0]; // measured: the hole's middle was 1.1 units off the axis, toward the thumb (the largest circle free of the hand)
const torchFrame = frameOf(gripFrame.place([0, SEAT[0], SEAT[1]]), GRIP.through, GRIP.palm);

const LEFT_FORE = B("Bone01"), LEFT_HAND = B("Bone02");
// The left arm (the donor's Bone01, its forearm, and the hand and fingers under it) stays in the model, out of sight in every
// animation: the client's wrist raise (reTS/cl_dll/h9_ctxanim_pose.h ViewArm, on the inventory and the Apollo RP menu, the key J's
// grenade and the implant gestures) brings a view model's left arm up into the picture and needs its skinned bones. It is parked
// whole, as the donor holds it, with its hand where the raise takes a left arm out of the picture first (h9_ctxanim_table.h and
// h9_implantpose_table.h: view.side, 4 11 -26), below the bottom of the picture at every field of view (check_arm.mjs LEFT).
const PARK = [4, 11, -26];

let v = vDonor;
vInfo.bodyparts[0].models[0].meshes.forEach((mesh, k) => {
  if (!mesh.numtris) return;
  if (!HANDS.test(mesh.texture.name)) v = emptyMesh(v, { bodypart: 0, model: 0, mesh: k });
});
for (let bp = 1; bp < vInfo.bodyparts.length; bp++)
  for (let m = 1; m < vInfo.bodyparts[bp].models.length; m++) v = clearModel(v, { bodypart: bp, model: m });
v = pruneVerts(v);
v = putTorch(v, piecesOf(torch.first, "Bone24", (p) => inBone(W0[HAND], torchFrame.place(p))), vTex, "torch");

/**
 * A pose of the arm: the fist's middle `at`, the torch's lens pointing `aim`, the palm facing `palm` (all in the model: x forward,
 * y left, z up, the eye at 0); the forearm comes to the wrist from `elbow` (where the elbow is from the fist: behind it, below it
 * and to the right), the same way in every frame, so it always points into the picture from the lower right and looks its own
 * length, never laid across it; `thumb` 0 to 1,
 * how far the thumb is pressed onto the tail cap. The hand is placed whole (its grip round the torch is the donor's round the
 * pistol's grip) and bends at the wrist to meet the forearm. Only the forearm's turn and place and the hand's turn are keyed.
 */
export const ELBOW = sub(W0[FORE].p, W0[HAND].p); // the Glock-18's own forearm, from the wrist back to the elbow
export function armPose({ at, aim, palm, elbow = ELBOW, thumb = 0 }) {
  const R = A.qframes(GRIP.through, GRIP.palm, aim, palm);
  const pose = { q: idle0.q.map((q) => [...q]), p: idle0.p.map((p) => [...p]) };
  // the index finger (on the pistol's trigger in the donor) curled round the torch as the middle finger is
  INDEX.forEach((b, k) => (pose.q[b] = [...idle0.q[MIDDLE[k]]]));
  const handQ = A.qmul(R, W0[HAND].q);
  const wrist = add(A.qturn(R, sub(W0[HAND].p, GRIP.at)), at);
  const fore = unit(mul(elbow, -1));
  const rigidQ = A.qmul(R, W0[FORE].q);
  const rigidDir = A.qturn(R, sub(W0[HAND].p, W0[FORE].p));
  const foreQ = A.qmul(A.qarc(rigidDir, fore), rigidQ);
  const foreP = sub(wrist, A.qturn(foreQ, idle0.p[HAND]));
  const root = W0[ROOT];
  pose.q[FORE] = A.qunit(A.qmul(A.qconj(root.q), foreQ));
  pose.p[FORE] = inBone(root, foreP);
  pose.q[HAND] = A.qunit(A.qmul(A.qconj(foreQ), handQ));
  pose.p[LEFT_FORE] = inBone(root, add(W0[LEFT_FORE].p, sub(PARK, W0[LEFT_HAND].p)));
  if (!thumb) return pose;
  const changes = {};
  THUMB.forEach((b, k) => (changes[rig.names[b]] = { turn: { z: -thumb * [6, 14, 18][k] } }));
  return A.poseOf(rig, changes, pose);
}

// the hold: the fist where the pistol's grip is, a little higher; the torch lies along the top of the forearm, its lens forward into
// the scene (about 12 degrees in toward the middle and up), its body seen whole; the palm down
export const HOLD = { at: [9.6, -5.6, -5.4], aim: unit([1, 0.13, 0.15]), palm: unit([0, 0.25, -1]) };
const hold = (more = {}) => armPose({ ...HOLD, ...more });
const moved = (d, more = {}) => hold({ at: add(HOLD.at, d), ...more });

const SEQS = [];
// 0 idle: breathing, a slow swell of the fist
{
  const keys = [[0, [0, 0, 0], 0], [15, [0.1, 0.05, 0.25], -0.8], [30, [0, 0, 0.05], 0], [45, [-0.08, -0.05, -0.15], 0.6]].map(([f, d, pitch]) => ({
    at: f,
    pose: moved(d, { aim: unit(add(HOLD.aim, [0, 0, pitch * 0.01])) }),
  }));
  SEQS.push({ name: "idle", fps: 30, loops: true, frames: A.animate(rig, { frames: 61, loops: true, keys }) });
}
const LOW = { d: [-4, -2, -12], aim: unit([0.8, 0.1, -0.6]) };
// 1 draw: up from below the screen, the lens tipped down, into the hold
SEQS.push({
  name: "draw", fps: 30, frames: A.animate(rig, {
    frames: 22,
    keys: [{ at: 0, pose: moved(LOW.d, { aim: LOW.aim }) }, { at: 9, pose: moved([-1.5, -0.8, -4], { aim: unit([1, 0.1, -0.25]) }), ease: "out" }, { at: 21, pose: hold() }],
  }),
});
// 2 holster: down out of sight
SEQS.push({
  name: "holster", fps: 30, frames: A.animate(rig, { frames: 16, keys: [{ at: 0, pose: hold() }, { at: 15, pose: moved(LOW.d, { aim: LOW.aim }), ease: "in" }] }),
});
// 3 toggle: the thumb presses the button, the fist gives a small click
SEQS.push({
  name: "toggle", fps: 30, frames: A.animate(rig, {
    frames: 16,
    keys: [{ at: 0, pose: hold() }, { at: 4, pose: moved([0, 0, -0.15], { thumb: 1 }), ease: "in" }, { at: 6, pose: moved([0, 0, -0.25], { thumb: 1 }) }, { at: 15, pose: hold() }],
  }),
});
// 4 swing: up and back, then down and forward, the head of the torch leading
{
  const up = moved([-1.5, -0.3, 0.5], { aim: unit([0.85, 0.1, 0.5]) });
  const hit = moved([2.5, 1.5, -2.5], { aim: unit([0.75, 0.15, -0.62]) });
  SEQS.push({
    name: "swing", fps: 30, frames: A.animate(rig, {
      frames: 19,
      keys: [{ at: 0, pose: hold() }, { at: 5, pose: up, ease: "out" }, { at: 8, pose: hit, ease: "in" }, { at: 10, pose: hit }, { at: 18, pose: hold() }],
    }),
  });
}
// 5 swing2: a longer swing across, following through to the left
{
  const up = moved([-1.3, -0.5, 0.5], { aim: unit([0.85, 0.06, 0.52]) });
  const hit = moved([2.5, 2.2, -2.8], { aim: unit([0.72, 0.28, -0.62]) });
  const through = moved([2, 3, -4.5], { aim: unit([0.6, 0.38, -0.7]) });
  SEQS.push({
    name: "swing2", fps: 30, frames: A.animate(rig, {
      frames: 25,
      keys: [{ at: 0, pose: hold() }, { at: 5, pose: up, ease: "out" }, { at: 9, pose: hit, ease: "in" }, { at: 12, pose: through, ease: "out" }, { at: 24, pose: hold() }],
    }),
  });
}
if (sequences(v).length !== SEQS.length) throw new Error(`the donor has ${sequences(v).length} animations, ${SEQS.length} are made`);
SEQS.forEach((s, i) => {
  v = replaceSequence(v, i, { frames: s.frames, fps: s.fps, loops: !!s.loops });
  v = setEvents(v, i, []);
  v = renameSequence(v, i, s.name);
});
// the lens: attachment 0, and 1 six units ahead of it, on the hand
{
  const lens = torchFrame.place(torch.lens);
  const ahead = add(lens, mul(GRIP.through, 6));
  const list = attachments(v);
  list[0] = { ...list[0], bone: HAND, pos: inBone(W0[HAND], lens) };
  list[1] = { ...list[1], bone: HAND, pos: inBone(W0[HAND], ahead) };
  v = setAttachments(v, list);
}
v = setModelName(v, "v_flashlight.mdl");
writeFileSync(`${dirs.out}/v_flashlight.mdl`, v);
console.log(`v_flashlight.mdl ${v.length} bytes, ${sequences(v).map((s) => `${s.name}:${s.frames}`).join(" ")}`);

// ======================================================================================== in another player's hand
// One bone, the torch in its own space: the fist's middle at the origin, the lens along +x. No player model has an animation for
// it: the client turns the holder's right arm into the overhand hold and sets this bone to the fist (reTS/cl_dll/
// h9_flashlightpose_calc.h: x the lens's way, z the back of the hand). Attachment 0 the lens, 1 six units ahead of it.
// The fist holds the barrel just behind the head, as the police overhand grip does (the long body back past the thumb, over the
// shoulder): P_GRIP units nearer the lens than design.mjs's fist (the knurl's middle), so a fist about 4.4 units across closes
// right behind the cone (CONE 6.1) and the fist and the head are one shape, in a shadow too. The client's kTorchBack and kTorchFront
// (the tail cap 7.55 and the lens 5.7 from the fist) follow it.
export const P_GRIP = 4.0;
{
  const grip = (q) => [q[0] - P_GRIP, q[1], q[2]];
  const meshes = ["main", "glow"].map((key) => ({
    texture: vTex[key],
    tris: torch.third.filter((part) => part.texture === key).flatMap((part) => part.tris.map((t) => t.map((c) => ({ p: grip(c.p), uv: c.uv })))),
  }));
  const p = buildMdl({
    name: "p_flashlight.mdl",
    bones: [{ name: "torch", parent: -1 }],
    bodyparts: [{ name: "torch", models: [{ name: "torch", meshes }] }],
    attachments: [{ name: "", bone: 0, pos: grip(torch.lens) }, { name: "", bone: 0, pos: grip(add(torch.lens, [6, 0, 0])) }],
    quiet: true,
  });
  writeFileSync(`${dirs.out}/p_flashlight.mdl`, p);
  console.log(`p_flashlight.mdl ${p.length} bytes`);
}

// ======================================================================================== on the floor
// The torch alone, lying on its side: the bezel and the tail cap both on the floor (z 0), the lens along +x.
{
  const pts = torch.third.flatMap((part) => part.tris.flatMap((t) => t.map((c) => c.p)));
  const radiusAt = (test) => Math.max(...pts.filter((p) => test(p[0])).map((p) => Math.hypot(p[1], p[2])));
  const head = radiusAt((x) => x > 9), tail = radiusAt((x) => x < -3);
  const tilt = Math.atan2(head - tail, torch.lens[0] - torch.tail);
  const middle = (torch.lens[0] + torch.tail) / 2;
  // turned about y by the tilt (the head end down), raised so the lowest points touch the floor, centred on the origin
  const lie = (p) => {
    const x = p[0] - middle, z = p[2];
    return [x * Math.cos(tilt) + z * Math.sin(tilt), p[1], -x * Math.sin(tilt) + z * Math.cos(tilt)];
  };
  const lowest = Math.min(...pts.map((p) => lie(p)[2]));
  const toFloor = (p) => sub(lie(p), [0, 0, lowest]);
  const meshes = ["main", "glow"].map((key) => ({
    texture: vTex[key],
    tris: torch.third.filter((part) => part.texture === key).flatMap((part) => part.tris.map((t) => t.map((c) => ({ p: toFloor(c.p), uv: c.uv })))),
  }));
  const lens = toFloor(torch.lens);
  const w = buildMdl({
    name: "w_flashlight.mdl",
    bones: [{ name: "torch", parent: -1 }],
    bodyparts: [{ name: "torch", models: [{ name: "torch", meshes }] }],
    attachments: [{ name: "", bone: 0, pos: lens }, { name: "", bone: 0, pos: add(lens, [6 * Math.cos(tilt), 0, -6 * Math.sin(tilt)]) }],
    quiet: true,
  });
  writeFileSync(`${dirs.out}/w_flashlight.mdl`, w);
  console.log(`w_flashlight.mdl ${w.length} bytes, lying ${((tilt * 180) / Math.PI).toFixed(1)} degrees`);
}
