// What the satchel charge and the light rocket launcher share: their pictures laid out and painted (the sentry kit's painter), the lamps and
// screens, three skins, and The Specialists' two hands (v_mp5k.mdl's, the same mesh as the Glock-18's) closed on any two bars.
import { readFileSync, writeFileSync } from "node:fs";
import { K, lay, sample, paint } from "../../sentrykit/build/bake.mjs";
import { skinFamilies } from "../../sentrykit/build/skins.mjs";
import { putRigid } from "../../../SMAK/make/bodies.mjs";
import * as A from "../../../SMAK/make/animate.mjs";
export { K, A };
const { add, sub, mul, dot, cross, unit } = K.solids;
export const DEG = Math.PI / 180, ORDER = ["neutral", "blue", "red"];
export const count = (list) => list.reduce((s, p) => s + p.tris.length, 0);
export const turnOf = (h) => A.qmul(A.qabout([0, 0, 1], (h.yaw ?? 0) * DEG), A.qmul(A.qabout([0, 1, 0], -(h.pitch ?? 0) * DEG), A.qabout([1, 0, 0], (h.roll ?? 0) * DEG)));
/** Two carries after one another: first b, then a. A carry is { q, p }. */
export const after = (a, b) => ({ q: A.qmul(a.q, b.q), p: add(a.p, A.qturn(a.q, b.p)) });
export const carry = ({ move = [0, 0, 0], about = [0, 0, 0], ...t }) => { const q = turnOf(t); return { q, p: add(add(about, A.qturn(q, mul(about, -1))), move) }; };

const hashOf = (s) => { let h = 2166136261; for (let i = 0; i < s.length; i++) h = Math.imul(h ^ s.charCodeAt(i), 16777619); return (h >>> 0).toString(16); };
export const pngOf = ({ width, height, rgb }) => { const o = new Uint8Array(width * height * 4); for (let i = 0; i < width * height; i++) { o.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); o[i * 4 + 3] = 255; } return K.png(width, height, o); };

/** The layout kept from an earlier run, null when there is none yet (read straight away: no look first, then use). */
const kept = (file) => { try { return JSON.parse(readFileSync(file, "utf8")); } catch (e) { if (e.code === "ENOENT") return null; throw e; } };
/**
 * A shape with its pictures. `flat`: { mat: picture(side) } for the pieces that wear a whole small picture on each face (lamps, screens);
 * the others share one painted picture, `colour(texel, side)`.
 */
export function pictured(all, { size, from, cache, colour, flat, rays = 28, reach = 5 }) {
  const main = all.filter((p) => !flat[p.mat]);
  const key = hashOf(JSON.stringify([size, main.map((p) => [p.name, p.share, p.tris.flat(2).map((v) => Math.round(v * 1000))])]));
  let layout = kept(cache); // slow to find: kept for the same shape
  if (layout?.key !== key) {
    const l = lay(main, { size, from });
    layout = { key, size, density: l.density, pieces: l.pieces.map(({ uv, primary }) => ({ uv, primary })) };
    writeFileSync(cache, JSON.stringify(layout));
  }
  const texels = sample(main, layout, { rays, reach, solid: all.filter((p) => flat[p.mat]).flatMap((p) => p.tris) });
  const keys = ["main", ...Object.keys(flat)];
  const tris = { main: main.map((q, n) => ({ q, tris: q.tris.map((t, i) => t.map((p, k) => ({ p, uv: layout.pieces[n].uv[i][k].map((v) => v / size) }))) })) };
  for (const m of keys.slice(1)) tris[m] = all.filter((p) => p.mat === m).map((q) => ({ q, tris: faceUV(q.tris, q.along) }));
  return { tris, keys: keys.filter((k) => tris[k].length), pictures: ORDER.map((side) => ({ main: paint(texels, (t) => colour(t, side, 1 / layout.density)), ...Object.fromEntries(keys.slice(1).map((m) => [m, flat[m](side)])) })), count: count(all), density: layout.density };
}
/** The whole picture on each face; `along` [right, down] says which way it lies on the main one. */
function faceUV(tris, along) {
  const pts = tris.flat();
  return tris.map((t) => {
    const n = cross(sub(t[1], t[0]), sub(t[2], t[0])).map(Math.abs), k = n.indexOf(Math.max(...n)), ax = [0, 1, 2].filter((i) => i !== k).map((i) => [0, 1, 2].map((j) => +(i === j)));
    const d = along && Math.abs(dot(unit(cross(...along)), unit(n))) > 0.8 ? along : ax;
    return t.map((p) => ({ p, uv: d.map((a) => { const v = pts.map((q) => dot(q, a)), lo = Math.min(...v), hi = Math.max(...v); return 0.02 + 0.96 * (dot(p, a) - lo) / (hi - lo || 1); }) }));
  });
}
export const texture = (pic, name, flags = 0) => { const t = K.indexed(pic, name); t.flags = flags; return t; };
/** The shape put on a model's bones with its three skins: `boneOf(piece)`, `at(piece, point)` into that bone's space; the lamps full bright. */
export function dress(mdl, shape, boneOf, at, name) {
  for (const key of shape.keys) {
    const pieces = shape.tris[key].map(({ q, tris }) => ({ bone: boneOf(q), name: q.name, tris: tris.map((t) => t.map((c) => ({ p: at(q, c.p), uv: c.uv }))) }));
    mdl = putRigid(mdl, { pieces, texture: texture(shape.pictures[0][key], `${name}_${key}.bmp`, key === "main" ? 0 : 4), space: "bone", name: `${name}_${key}`, smooth: 40 }).mdl;
  }
  return skinFamilies(mdl, shape.keys.map((key) => ({ name: `${name}_${key}.bmp`, others: [1, 2].map((s) => texture(shape.pictures[s][key], `${name}_${key}_${ORDER[s]}.bmp`, key === "main" ? 0 : 4)) })));
}

// ==== the hands ==========================================================================================================
export const GAME = new URL("../../../H9XASH/ts/models/", import.meta.url);
export const donor = readFileSync(new URL("v_mp5k.mdl", GAME));
export const rig = A.rigOf(donor);
export const bone = (n) => rig.index(n);
const idle0 = A.poseOfValues(rig, K.readSequence(donor, "idle").frames[0]);
const W0 = A.worldOf(rig, idle0);
/** The upright bar a fist is closed on: through the middles of its curled fingers (each finger's three joints' circle), up along it. */
function fist(fingers) {
  const mids = fingers.map((names) => {
    const [a, b, c] = names.map((n) => W0[bone(n)].p), u = sub(b, a), v = sub(c, a), n = cross(u, v), k = 1 / (2 * dot(n, n));
    return add(a, mul(add(mul(cross(n, u), dot(v, v)), mul(cross(v, n), dot(u, u))), k));
  });
  return { at: mul(mids.reduce(add), 1 / mids.length), axis: unit(sub(mids[0], mids[mids.length - 1])) };
}
const F = (n) => [n, n + 1, n + 2].map((i) => `Bone${String(i).padStart(2, "0")}`);
export const HAND = {
  left: { root: "Bone01", palm: "Bone02", thumb: F(3), fingers: [F(7), F(11), F(15), F(19)], fist: fist([F(7), F(11), F(15), F(19)]) },
  right: { root: "Bone23", palm: "Bone24", thumb: F(25), fingers: [F(29), F(33), F(37), F(41)], fist: fist([F(33), F(37), F(41)]) },
};
// the right hand's first finger closes with the others (it lay on the MP5K's trigger); `trigger` keeps it there
const closed = { q: idle0.q.map((q) => [...q]), p: idle0.p.map((p) => [...p]) };
F(29).forEach((n, i) => { closed.q[bone(n)] = [...idle0.q[bone(F(33)[i])]]; });

/**
 * A pose of the arms: `left`, `right`: { grip: { at, axis } in the eye's space, about (degrees round the bar), along, off, tilt (degrees,
 * the forearm's own), then: a carry after it all, open 0..1 (fingers let go), thumb: [degrees, degrees, degrees], trigger }.
 * `things`: { bone: { q, p } } where other bones are in the eye's space.
 */
export function pose({ left, right, things = {} }) {
  const o = { q: closed.q.map((q) => [...q]), p: closed.p.map((p) => [...p]) }, B0 = W0[rig.bones[bone("Bone01")].parent] ?? { q: [1, 0, 0, 0], p: [0, 0, 0] };
  const world = {};
  for (const [side, w] of [["left", left], ["right", right]]) {
    const h = HAND[side], f = h.fist, b = bone(h.root), at = add(add(w.grip.at, mul(w.grip.axis, w.along ?? 0)), w.off ?? [0, 0, 0]);
    const turn = A.qmul(A.qabout(w.grip.axis, (w.about ?? 0) * DEG), A.qarc(f.axis, w.grip.axis));
    let c = { q: turn, p: sub(at, A.qturn(turn, f.at)) };
    if (w.then) c = after(w.then, c);
    const W = after(c, W0[b]);
    o.q[b] = A.qmul(A.qconj(B0.q), W.q); o.p[b] = A.qturn(A.qconj(B0.q), sub(W.p, B0.p));
    if (w.trigger) for (const n of F(29)) o.q[bone(n)] = [...idle0.q[bone(n)]];
    // fingers: each joint turned about the axis it is curled round, back towards straight
    const loosen = (names, deg) => names.forEach((n, i) => {
      const k = bone(n), P = W0[rig.bones[k].parent], js = names.map((m) => W0[bone(m)].p), ax = unit(cross(sub(js[1], js[0]), sub(js[2], js[1])));
      const local = A.qturn(A.qconj(P.q), ax);
      o.q[k] = A.qmul(A.qabout(local, -(deg[i] ?? 0) * DEG), o.q[k]);
    });
    if (w.open) h.fingers.forEach((names, i) => loosen(names, [34, 46, 30].map((d) => d * w.open * (1 - i * 0.07))));
    if (w.thumbTo) { // the thumb laid with its tip on a point: its last two joints bent so far, then the whole of it turned there
      const [a1, a2, a3] = h.thumb.map(bone), P = A.worldOf(rig, o), J = [a1, a2, a3].map((k) => W0[k].p), ax = unit(cross(sub(J[1], J[0]), sub(J[2], J[1])));
      for (const [k, d] of [[a2, w.thumbTo.bend[0]], [a3, w.thumbTo.bend[1]]]) { const B = W0[rig.bones[k].parent]; o.q[k] = A.qmul(A.qabout(A.qturn(A.qconj(B.q), ax), -d * DEG), o.q[k]); }
      for (let n = 0; n < 3; n++) {
        const Q = A.worldOf(rig, o), tip = add(Q[a3].p, A.qturn(Q[a3].q, [w.thumbTo.tip ?? 1.1, 0, 0])), from = Q[a1].p, arc = A.qarc(unit(sub(tip, from)), unit(sub(w.thumbTo.at, from))), B = Q[rig.bones[a1].parent];
        o.q[a1] = A.qmul(A.qconj(B.q), A.qmul(arc, Q[a1].q));
      }
      if (w.thumbTo.roll) { const Q = A.worldOf(rig, o), B = Q[rig.bones[a1].parent], u = unit(sub(w.thumbTo.at, Q[a1].p)); o.q[a1] = A.qmul(A.qconj(B.q), A.qmul(A.qabout(u, w.thumbTo.roll * DEG), Q[a1].q)); }
    }
    const t = w.thumbTo ? null : w.thumb ?? [0, 0, 0]; if (t) loosen(h.thumb, t.map((d, i) => d + (w.open ?? 0) * [14, 10, 6][i]));
    if (w.thumbSide) { const k = bone(h.thumb[0]), P = W0[rig.bones[k].parent]; o.q[k] = A.qmul(A.qabout(A.qturn(A.qconj(P.q), f.axis), w.thumbSide * DEG), o.q[k]); }
    world[h.root] = W;
  }
  // other bones, a parent before its child
  const all = A.worldOf(rig, o);
  for (let i = 0; i < rig.names.length; i++) {
    const n = rig.names[i], par = rig.bones[i].parent, P = par < 0 ? { q: [1, 0, 0, 0], p: [0, 0, 0] } : all[par];
    if (things[n]) { o.q[i] = A.qmul(A.qconj(P.q), things[n].q); o.p[i] = A.qturn(A.qconj(P.q), sub(things[n].p, P.p)); all[i] = { q: things[n].q, p: things[n].p }; }
  }
  return o;
}
/** The donor with its hands alone. */
export function handsOnly(prune) {
  const info = K.readMdl(donor); let mdl = donor;
  info.bodyparts[0].models[0].meshes.forEach((m, k) => { if (m.numtris && !K.HANDS.test(m.texture.name)) mdl = K.emptyMesh(mdl, { bodypart: 0, model: 0, mesh: k }); });
  for (let b = 1; b < info.bodyparts.length; b++) for (let m = 0; m < info.bodyparts[b].models.length; m++) if (info.bodyparts[b].models[m].meshes.length) mdl = K.clearModel(mdl, { bodypart: b, model: m });
  return prune(mdl);
}
/** The donor's animations replaced by ours; its other slots hold `still` and are called spare. */
export function animated(mdl, list, still) {
  const total = K.sequences(mdl).length;
  if (list.length > total) throw new Error(`the donor has ${total} slots`);
  for (let i = 0; i < total; i++) {
    const s = list[i] ?? { name: `spare${i}`, fps: 10, loops: true, frames: [still, still] };
    mdl = K.replaceSequence(mdl, i, { frames: s.frames, fps: s.fps, loops: !!s.loops, activity: 0, actweight: 0 });
    mdl = Buffer.from(K.setEvents(mdl, i, []));
    const at = mdl.readInt32LE(168) + i * 176;
    mdl.fill(0, at, at + 32); mdl.write(s.name, at, "latin1");
  }
  return mdl;
}
// ---- labels: a grey sheet of printed cells (source/labels.png beside its labels.json), read at a place of a cell
export function labels(dir) {
  const im = K.unpng(readFileSync(new URL("labels.png", dir))), cells = JSON.parse(readFileSync(new URL("labels.json", dir), "utf8")), c = im.rgba.length / (im.width * im.height);
  /** How much of the place is printed, averaged over a texel `du` by `dv` of the cell. */
  return (name, u, v, du = 0, dv = 0) => {
    const [x, y, w, h] = cells[name];
    if (u < 0 || v < 0 || u >= 1 || v >= 1) return 0;
    const N = 5; let s = 0;
    for (let i = 0; i < N; i++) for (let j = 0; j < N; j++) {
      const X = Math.floor(x + (u + ((i + 0.5) / N - 0.5) * du) * w), Y = Math.floor(y + (v + ((j + 0.5) / N - 0.5) * dv) * h);
      if (X >= x && X < x + w && Y >= y && Y < y + h) s += im.rgba[(Y * im.width + X) * c];
    }
    return s / (N * N * 255);
  };
}
