// Reshaping a rigged model without touching its bones, animations, texture coordinates or triangles: the points
// are scaled in their own bone's space, in the file itself (studio format, version 10: a submodel's points and
// normals are stored as floats, each with the bone it follows).
import { smak } from "./base.mjs";

const OFF = { numverts: 80, vertinfoindex: 84, vertindex: 88, numnorms: 92, norminfoindex: 96, normindex: 100 };
/**
 * Scales the points of some bones, in the bone's own axes (a Biped bone's x runs down its length, so [1, k, k]
 * thickens a limb without changing its length, and the joints stay where the animations put them).
 * `factors`: { boneNamePattern: [x, y, z] | number } (first match wins), `bodies`: submodel names to leave alone.
 * The normals are scaled the other way and made one long again. Returns a new file.
 */
export function girth(src, factors, { skip = [] } = {}) {
  const out = Buffer.from(src);
  const info = smak.readMdl(src);
  const rules = Object.entries(factors).map(([k, f]) => [new RegExp(k), typeof f === "number" ? [f, f, f] : f]);
  const factorOf = (bone) => rules.find(([re]) => re.test(info.bones[bone]))?.[1];
  const done = new Set();
  for (const bp of info.bodyparts) for (const m of bp.models) {
    if (skip.includes(m.name)) continue;
    const nv = out.readInt32LE(m.at + OFF.numverts), nn = out.readInt32LE(m.at + OFF.numnorms);
    const vi = out.readInt32LE(m.at + OFF.vertinfoindex), v = out.readInt32LE(m.at + OFF.vertindex);
    const ni = out.readInt32LE(m.at + OFF.norminfoindex), n = out.readInt32LE(m.at + OFF.normindex);
    if (done.has(v)) continue;
    done.add(v);
    for (let i = 0; i < nv; i++) {
      const f = factorOf(out[vi + i]);
      if (f) for (let a = 0; a < 3; a++) out.writeFloatLE(out.readFloatLE(v + i * 12 + a * 4) * f[a], v + i * 12 + a * 4);
    }
    for (let i = 0; i < nn; i++) {
      const f = factorOf(out[ni + i]);
      if (!f) continue;
      const w = [0, 1, 2].map((a) => out.readFloatLE(n + i * 12 + a * 4) / f[a]), len = Math.hypot(...w) || 1;
      for (let a = 0; a < 3; a++) out.writeFloatLE(w[a] / len, n + i * 12 + a * 4);
    }
  }
  return out;
}

/**
 * Moves the points of a bone by a function of the point in the bone's own space: `fn(boneName, [x, y, z])` returns the new
 * point or nothing to leave it. Normals are kept (flat caps made this way are lit as the old shape was).
 */
export function mapPoints(src, fn) {
  const out = Buffer.from(src);
  const info = smak.readMdl(src);
  const done = new Set();
  for (const bp of info.bodyparts) for (const m of bp.models) {
    const nv = out.readInt32LE(m.at + OFF.numverts);
    const vi = out.readInt32LE(m.at + OFF.vertinfoindex), v = out.readInt32LE(m.at + OFF.vertindex);
    if (done.has(v)) continue;
    done.add(v);
    for (let i = 0; i < nv; i++) {
      const o = v + i * 12, p = [0, 1, 2].map((a) => out.readFloatLE(o + a * 4));
      const q = fn(info.bones[out[vi + i]], p);
      if (q) for (let a = 0; a < 3; a++) out.writeFloatLE(q[a], o + a * 4);
    }
  }
  return out;
}
/** The box of a bone's points in its own space, over the bodies given by `bodyOk(modelName)`. */
export function boneBox(src, bone, bodyOk = () => true) {
  const mn = [1e9, 1e9, 1e9], mx = [-1e9, -1e9, -1e9];
  const info = smak.readMdl(src);
  const re = new RegExp(bone);
  for (const bp of info.bodyparts) for (const m of bp.models) {
    if (!bodyOk(m.name)) continue;
    for (const mesh of m.meshes) for (const tri of smak.readMesh(src, m, mesh)) for (const c of tri)
      if (re.test(info.bones[c.bone])) for (let a = 0; a < 3; a++) { mn[a] = Math.min(mn[a], c.p[a]); mx[a] = Math.max(mx[a], c.p[a]); }
  }
  return { mn, mx };
}
