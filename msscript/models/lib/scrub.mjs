// A model made by swapping a weapon's mesh in one of TS's keeps, inside the file, what SMAK's edits leave unused: the
// old texture pictures, the old mesh's commands and its points. This takes those bytes out (zero), so that none of
// TS's weapon art travels in our files (TS's arms, skeleton and animations are meant to stay). It checks that
// every picture drawn from the file is the same after it.
import { smak } from "./common.mjs";

const MODEL = { numverts: 80, vertinfoindex: 84, vertindex: 88, numnorms: 92, norminfoindex: 96, normindex: 100, meshindex: 76 };
const MESH = { numtris: 0, triindex: 4 };
const i32 = (b, at) => b.readInt32LE(at);

/** The end of a list of triangle commands that starts at `at`. */
function commandsEnd(buf, at) {
  for (;;) {
    const n = Math.abs(buf.readInt16LE(at));
    at += 2;
    if (!n) return at;
    at += n * 8;
  }
}
/** The vertex numbers a model's meshes draw. */
function drawn(buf, model) {
  const set = new Set();
  for (const mesh of model.meshes) {
    let at = mesh.triindex;
    for (;;) {
      const n = Math.abs(buf.readInt16LE(at));
      at += 2;
      if (!n) break;
      for (let i = 0; i < n; i++, at += 8) set.add(buf.readInt16LE(at));
    }
  }
  return set;
}
function zeroAll(buf, needle, skipAt = new Set()) {
  if (needle.length < 24) return 0;
  let n = 0, from = 0;
  for (;;) {
    const at = buf.indexOf(needle, from);
    if (at < 0) return n;
    from = at + 1;
    if (skipAt.has(at)) continue;
    buf.fill(0, at, at + needle.length);
    n++;
  }
}

/**
 * `final`: the edited file; `original`: the file it was made from; `blank`: names of textures whose pictures
 * were replaced (their old pixels are zeroed).
 */
export function scrub(final, original, { blank = [] } = {}) {
  const out = Buffer.from(final);
  const was = smak.readMdl(original), now = smak.readMdl(out);
  // the arrays the final file's models use now: a prefix match at these places is the live array, not the old
  const live = new Set();
  for (const bp of now.bodyparts) for (const m of bp.models) for (const f of [MODEL.vertinfoindex, MODEL.vertindex, MODEL.norminfoindex, MODEL.normindex]) live.add(i32(out, m.at + f));
  let zeroed = 0;
  // 1. the old pictures
  for (const name of blank) {
    const t = was.textures.find((x) => x.name === name);
    if (t) zeroed += zeroAll(out, original.subarray(t.index, t.index + t.width * t.height + 768));
  }
  // 2. the old submodels' arrays and the commands of meshes the new file no longer has
  const keptCommands = new Set(now.bodyparts.flatMap((bp) => bp.models.flatMap((m) => m.meshes.map((x) => x.triindex))));
  for (const bp of was.bodyparts) for (const m of bp.models) {
    const nv = i32(original, m.at + MODEL.numverts), nn = i32(original, m.at + MODEL.numnorms);
    const arr = (f, per, count) => original.subarray(i32(original, m.at + f), i32(original, m.at + f) + per * count);
    for (const a of [arr(MODEL.vertindex, 12, nv), arr(MODEL.normindex, 12, nn)]) zeroed += zeroAll(out, a, live);
    for (const mesh of m.meshes) {
      const cmd = original.subarray(mesh.triindex, commandsEnd(original, mesh.triindex));
      const here = out.indexOf(cmd);
      if (here >= 0 && !keptCommands.has(here) && !live.has(here)) zeroed += zeroAll(out, cmd, keptCommands);
    }
  }
  // 3. points of the live arrays that no triangle draws (the old weapon's, left among the hands' points)
  for (const bp of now.bodyparts) for (const m of bp.models) {
    const used = drawn(out, m), nv = i32(out, m.at + MODEL.numverts), v = i32(out, m.at + MODEL.vertindex);
    for (let i = 0; i < nv; i++) if (!used.has(i)) { out.fill(0, v + i * 12, v + i * 12 + 12); zeroed++; }
  }
  // 4. nothing drawn may differ
  for (const view of [{ view: "first", seq: 0, frame: 5 }, { view: "orbit", seq: 0, frame: 0 }, { view: "first", seq: Math.min(2, smak.sequences(final).length - 1), frame: 0 }]) {
    const a = smak.render(final, { ...view, width: 320, height: 240 }), b = smak.render(out, { ...view, width: 320, height: 240 });
    if (Buffer.compare(Buffer.from(a.rgba), Buffer.from(b.rgba))) throw new Error(`scrub: the picture changed (${JSON.stringify(view)}): a zeroed range was still in use`);
  }
  return { mdl: out, zeroed };
}
