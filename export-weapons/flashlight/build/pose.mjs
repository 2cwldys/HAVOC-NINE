// The client's own hold for another player's flashlight (reTS/cl_dll/h9_flashlightpose_calc.h), run by its test program on a
// player's bones (flashlightpose_test pose), for previews.mjs and check_pose.mjs: the arms posed, the bone p_flashlight.mdl is put
// on in the fist, and how it went. The model's own animation does the rest, as in the game.
import { readFileSync, writeFileSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { sequences, readSequence, animate as A } from "../../../SMAK/src/index.mjs";

export const DEFAULT_POSE_TOOL = fileURLToPath(new URL("../../../reTS/build-win32/cl_dll/Release/flashlightpose_test.exe", import.meta.url));
const clamp = (x, a, b) => Math.min(b, Math.max(a, x));

/** A player model read for posing. */
export function loadPlayer(file) {
  const src = readFileSync(file);
  return { file, src, rig: A.rigOf(src), list: sequences(src), name: file.replace(/.*[\\/]/, "").replace(/\.mdl$/i, "") };
}

/** A player's own pose (the world, facing +x): `seq` at `frame`, its blends mixed for the look (0 level); `gait` and its frame for
 * every bone but the spine and what hangs on it (the legs come before it in an Italian rig, after it in some English ones). */
export function playerPose(pl, { seq, frame, lookUp = 0, gait, gaitFrame = 0 }) {
  const s = pl.list.find((x) => x.name === seq);
  if (!s) throw new Error(`${pl.name} has no ${seq}`);
  const at = (b) => A.poseOfValues(pl.rig, readSequence(pl.src, seq, b).frames[Math.min(frame, s.frames - 1)]);
  let pose = at(0);
  if (s.blends > 1) pose = A.between(at(0), at(1), clamp((lookUp - s.blendstart[0]) / (s.blendend[0] - s.blendstart[0]), 0, 1));
  if (gait) {
    const spine = pl.rig.names.findIndex((x) => x === "Bip01 Dorso" || x === "Bip01 Spine");
    const upper = (i) => { for (let k = i; k >= 0; k = pl.rig.bones[k].parent) if (k === spine) return true; return false; };
    const g = pl.list.find((x) => x.name === gait);
    const gp = A.poseOfValues(pl.rig, readSequence(pl.src, gait, 0).frames[Math.min(gaitFrame, g.frames - 1)]);
    for (let i = 0; i < pl.rig.names.length; i++) if (!upper(i)) { pose.q[i] = gp.q[i]; pose.p[i] = gp.p[i]; }
  }
  return A.matricesOf(pl.rig, pose);
}

/** The bones through the pose tool (tmp: a folder for the files handed over). Out the bones, the torch's bone, and the report:
 * the head's clearance from the torch, the right wrist's bend and twist, the hand's degrees from the turn wanted, the fist right of
 * and over the head's middle, the left wrist's bend and twist. Null when the model has no right arm to pose. */
export function heldPose(tool, tmp, file, mats, lookUp, t) {
  const n = mats.length, inFile = `${tmp}/in.bin`, outFile = `${tmp}/out.bin`;
  const buf = Buffer.alloc(n * 48);
  mats.forEach((m, i) => m.forEach((row, r) => row.forEach((x, k) => buf.writeFloatLE(x, i * 48 + r * 16 + k * 4))));
  writeFileSync(inFile, buf);
  const r = spawnSync(tool, ["pose", file, inFile, "0", String(lookUp), String(t), outFile]);
  if (r.status !== 0) return null;
  const out = readFileSync(outFile);
  const read = (i) => [0, 1, 2].map((rr) => [0, 1, 2, 3].map((k) => out.readFloatLE(i * 48 + rr * 16 + k * 4)));
  const info = Array.from({ length: 8 }, (_, k) => out.readFloatLE((n + 1) * 48 + k * 4));
  const [clear, bend, twist, aim, side, above, bendLeft, twistLeft] = info;
  return { body: Array.from({ length: n }, (_, i) => read(i)), torch: [read(n)], report: { clear, bend, twist, aim, side, above, bendLeft, twistLeft } };
}
