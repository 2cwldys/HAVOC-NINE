// The light rocket launcher in a player's hands as the game poses him: the body's sequence from the spine up, the walk below it
// (StudioModelRenderer.cpp's split at "Bip01 Dorso"), looking up or down.
// AIM is weapon 41's standing aim: the LAST frame of shoot_twohanded. The Insurgents' and the women's aim_twohanded is that same pose; the
// male Republic soldiers' aim_twohanded (34 models: RepuHeavy, RepuTengu, MSR_Recon and theirs) is another one, the gun at the hip.
import { K, A } from "../../satchel/build/lib.mjs"; import { own } from "../../satchel/build/hands3.mjs";
export const AIM = { seq: "shoot_twohanded", frame: 20, legs: "idle_twohanded" };
const yawOf = ([x, y, z, w]) => Math.atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z));
// look: degrees up; the aim sequences' two blends are 60 down and 60 up. frame: of the body's sequence. legs, step: the gait sequence and its frame
export function stand(player, p, { seq, look = 0, frame = 0, legs = "", step = 0, skin = 0 }) {
  const list = K.sequences(player), rig = A.rigOf(player), find = (n) => list.findIndex((s) => s.name === n), i = find(seq);
  if (i < 0) throw new Error(`no sequence ${seq}`);
  const at = (b) => A.poseOfValues(rig, K.frameValues(player, i, frame, b)), pose = (list[i].blends ?? 1) > 1 ? A.between(at(0), at(1), (look + 60) / 120) : at(0);
  if (legs) {
    const g = A.poseOfValues(rig, K.frameValues(player, find(legs), step, 0)), spine = rig.names.findIndex((n) => n === "Bip01 Dorso" || n === "Bip01 Spine"), turn = yawOf(pose.q[0]) - yawOf(g.q[0]);
    for (let b = 0; b < spine; b++) { pose.q[b] = g.q[b]; pose.p[b] = g.p[b]; }
    pose.q[spine] = A.qmul(pose.q[spine], A.qabout([1, 0, 0], turn));
  }
  const P = own(player, { pose: A.matricesOf(rig, pose) }), bones = K.readMdl(p).bones, rest = K.posed(p, { seq: 0, frame: 0 }).pose;
  return [...P.tris, ...own(p, { pose: bones.map((n, b) => { const k = P.info.bones.indexOf(n); return k >= 0 ? P.pose[k] : rest[b]; }), skin }).tris];
}
