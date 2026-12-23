// Pictures of the finished models, as the game poses them:   import { figure, shot } from "./look.mjs"
//   figure(name, { seq, frame, blend 0 (down) .. 1 (up), gait, gaitFrame, side, weapon })
// gait: the legs' own animation (run2, walk2); side: degrees between the way he looks and the way he walks. The legs are copied and the spine is
// turned by the four bone controllers as reTS\cl_dll\StudioModelRenderer.cpp does (StudioSetupBones, StudioProcessGait).
import { readFileSync, existsSync } from "node:fs"; import { join } from "node:path";
import { own, K } from "../../../vehicles/lib/crewpose.mjs"; export { K };
const HERE = import.meta.dirname, GAME = join(HERE, "../../../../../H9XASH/ts/models"), A = K.animate;
export const load = (n) => { const f = join(HERE, "../new", n, `${n}.mdl`); return readFileSync(existsSync(f) ? f : join(GAME, "player", n, `${n}.mdl`)); };
const wrap = (d) => ((((d + Math.PI) % (2 * Math.PI)) + 2 * Math.PI) % (2 * Math.PI)) - Math.PI, cache = new Map();
const zyx = (q) => { const m = [[1 - 2 * (q[2] ** 2 + q[3] ** 2), 2 * (q[1] * q[2] - q[0] * q[3]), 2 * (q[1] * q[3] + q[0] * q[2])]]; return Math.atan2(2 * (q[1] * q[2] + q[0] * q[3]), m[0][0]); }; // the yaw of a turn
export function figure(name, { seq = "aim_twohanded", frame = 0, blend = 0.5, gait, gaitFrame = 0, side = 0, weapon, at = [0, 0, 0], turn = 0 } = {}) {
  const b = cache.get(name) ?? load(name); cache.set(name, b);
  const names = K.bones(b).map((x) => x.name), parents = K.boneParents(b);
  if (seq === null) { const r = own(b, { seq: null }); return moved(r.tris, at, turn + 90); }
  const s = K.sequences(b), i = s.findIndex((q) => q.name === seq); if (i < 0) throw new Error(`${name}: no ${seq}`); const F = K.readSequence(b, i, 0).frames, f = F[frame % F.length];
  let v = f.map((r) => r.slice(0, 3)), q = f.map((r) => A.qofAngles(r.slice(3)));
  if (s[i].blends > 1) { const g = K.readSequence(b, i, 1).frames[frame % F.length]; v = v.map((p, j) => p.map((x, k) => x + (g[j][k] - x) * blend)); q = q.map((p, j) => A.qslerp(p, A.qofAngles(g[j].slice(3)), blend)); }
  let yaw = 0;
  if (gait) {
    const G = K.readSequence(b, s.findIndex((x) => x.name === gait), 0).frames, g = G[gaitFrame % G.length], split = names.indexOf("Bip01 Dorso"), root = zyx(q[0]);
    for (let j = 0; j < split; j++) { v[j] = g[j].slice(0, 3); q[j] = A.qofAngles(g[j].slice(3)); }
    const e = A.anglesOf(q[split]); e[0] += root - zyx(q[0]); q[split] = A.qofAngles(e); yaw = side;
    for (const c of K.boneControllers(b)) { const e = A.anglesOf(q[c.bone]); e[0] += ((side / 4) * Math.PI) / 180; q[c.bone] = A.qofAngles(e); }
  }
  const pose = K.poseOfValues(v.map((p, j) => [...p, ...A.anglesOf(q[j])]), parents), tris = own(b, { pose }).tris;
  if (weapon) { const w = cache.get(weapon) ?? readFileSync(join(GAME, `${weapon}.mdl`)); cache.set(weapon, w); tris.push(...own(w, { pose: K.bones(w).map((x) => pose[names.indexOf(x.name)] ?? pose[names.indexOf("Bip01 DX Mano")]) }).tris); }
  return moved(tris, at, turn - yaw);
}
const moved = (tris, at, deg) => { const c = Math.cos((deg * Math.PI) / 180), s = Math.sin((deg * Math.PI) / 180), r = ([x, y, z]) => [x * c - y * s, x * s + y * c, z]; return tris.map((t) => ({ ...t, c: t.c.map((p) => ({ ...p, p: r(p.p).map((v, k) => v + at[k]), n: p.n && r(p.n) })) })); };
/** One picture: h = how many units of height it shows, target its middle */
export const shot = (tris, { yaw = 0, pitch = 4, w = 400, h = 640, tall = 84, target = [0, 0, 0], background = [74, 82, 92], light = true } = {}) => { const far = 0.46 * Math.min(w, h) * tall / h; return K.render(null, { tris, view: "orbit", yaw, pitch, width: w, height: h, within: { mid: target, far }, target, background, light, cull: true }); };
