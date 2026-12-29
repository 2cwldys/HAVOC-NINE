// A smart gun's three game models (v_, p_, w_) from the parts modelled in Blender (source/*.py, exported as
// v_gun.json and p_gun.json with their pictures) put on the donor's own models with SMAK, as the laser rifle's
// v2-models.mjs does: the donor's hands, bones and every animation stay; its gun meshes go; the new gun goes in as
// rigid pieces, each on the donor bone it was modelled for (putRigid). No studiomdl.
//
// The parts are in the donor v_ model's space at idle frame 0 (refkit.mjs). For p_ (the gun in another player's
// hand, on Bip01 DX Mano) the low copy is scaled and moved as the donor's v_ gun is onto its p_ gun (both lie along
// +x, top up: the ratio of their lengths, and their boxes' centres matched). For w_ (on the floor) the p_ gun
// is carried by the turn that takes the donor's p_ gun onto its w_ gun (the same mesh in both: fitted on the
// corners that share a texture place), so the new gun lies as the donor's does, the right way round.
//
// Called by smartpistol/build/models.mjs and smartsmg/build/models.mjs with the gun's settings.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import {
  readMdl, emptyMesh, clearModel, posed, restPose, apply34, inverse34, HANDS, setModelName, attachments,
  setAttachments, unpng, rgbOf, indexed, render, png, sheet,
} from "../../../SMAK/src/index.mjs";
import { putRigid } from "../../../SMAK/make/bodies.mjs";

const sub3 = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const add3 = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const boxOf = (points) => {
  const mn = [Infinity, Infinity, Infinity], mx = [-Infinity, -Infinity, -Infinity];
  for (const p of points) for (let a = 0; a < 3; a++) { mn[a] = Math.min(mn[a], p[a]); mx[a] = Math.max(mx[a], p[a]); }
  return { mn, mx };
};

/** Command line: --models <donor dir> --src <source dir> --out <dir> --previews <dir> */
export function argsOf(defaults) {
  const a = process.argv.slice(2);
  const get = (k, d) => (a.includes(k) ? a[a.indexOf(k) + 1] : d);
  return {
    models: get("--models", defaults.models),
    src: get("--src", defaults.src),
    out: get("--out", defaults.out),
    previews: get("--previews", null),
  };
}

/** Points no triangle uses are dropped and the rest numbered again (from v2-models.mjs). */
export function pruneVerts(src) {
  const buf = Buffer.from(src);
  const info = readMdl(buf);
  for (const bodypart of info.bodyparts)
    for (const model of bodypart.models) {
      const numverts = buf.readInt32LE(model.at + 80);
      if (!numverts) continue;
      const infoAt = buf.readInt32LE(model.at + 84);
      const vertAt = buf.readInt32LE(model.at + 88);
      const corners = [];
      const used = new Set();
      for (const mesh of model.meshes) {
        let at = mesh.triindex;
        for (;;) {
          const n = buf.readInt16LE(at);
          at += 2;
          if (n === 0) break;
          for (let i = 0; i < Math.abs(n); i++) {
            corners.push(at + i * 8);
            used.add(buf.readInt16LE(at + i * 8));
          }
          at += Math.abs(n) * 8;
        }
      }
      const keep = [...used].sort((x, y) => x - y);
      const renumber = new Map(keep.map((old, i) => [old, i]));
      const bones = Buffer.from(keep.map((old) => buf[infoAt + old]));
      const points = Buffer.concat(keep.map((old) => buf.subarray(vertAt + old * 12, vertAt + old * 12 + 12)));
      for (const at of corners) buf.writeInt16LE(renumber.get(buf.readInt16LE(at)), at);
      bones.copy(buf, infoAt);
      points.copy(buf, vertAt);
      buf.writeInt32LE(keep.length, model.at + 80);
    }
  return buf;
}

/** The best turn and shift taking points A onto B (Horn's quaternion method; Jacobi for the 4x4). */
function rigidFit(A, B) {
  const n = A.length;
  const ca = [0, 1, 2].map((k) => A.reduce((s, p) => s + p[k], 0) / n);
  const cb = [0, 1, 2].map((k) => B.reduce((s, p) => s + p[k], 0) / n);
  const S = [[0, 0, 0], [0, 0, 0], [0, 0, 0]];
  for (let i = 0; i < n; i++) {
    const a = sub3(A[i], ca), b = sub3(B[i], cb);
    for (let r = 0; r < 3; r++) for (let c = 0; c < 3; c++) S[r][c] += a[r] * b[c];
  }
  const [[xx, xy, xz], [yx, yy, yz], [zx, zy, zz]] = S;
  const N = [
    [xx + yy + zz, yz - zy, zx - xz, xy - yx],
    [yz - zy, xx - yy - zz, xy + yx, zx + xz],
    [zx - xz, xy + yx, -xx + yy - zz, yz + zy],
    [xy - yx, zx + xz, yz + zy, -xx - yy + zz],
  ];
  // Jacobi eigenvalues of the symmetric 4x4
  const V = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]];
  const M = N.map((r) => [...r]);
  for (let sweep = 0; sweep < 60; sweep++)
    for (let p = 0; p < 3; p++)
      for (let q = p + 1; q < 4; q++) {
        if (Math.abs(M[p][q]) < 1e-12) continue;
        const th = (M[q][q] - M[p][p]) / (2 * M[p][q]);
        const t = Math.sign(th || 1) / (Math.abs(th) + Math.sqrt(th * th + 1));
        const c = 1 / Math.sqrt(t * t + 1), s = t * c;
        for (let k = 0; k < 4; k++) {
          const mkp = M[k][p], mkq = M[k][q];
          M[k][p] = c * mkp - s * mkq;
          M[k][q] = s * mkp + c * mkq;
        }
        for (let k = 0; k < 4; k++) {
          const mpk = M[p][k], mqk = M[q][k];
          M[p][k] = c * mpk - s * mqk;
          M[q][k] = s * mpk + c * mqk;
        }
        for (let k = 0; k < 4; k++) {
          const vkp = V[k][p], vkq = V[k][q];
          V[k][p] = c * vkp - s * vkq;
          V[k][q] = s * vkp + c * vkq;
        }
      }
  let best = 0;
  for (let i = 1; i < 4; i++) if (M[i][i] > M[best][best]) best = i;
  const [w, x, y, z] = [0, 1, 2, 3].map((k) => V[k][best]);
  const R = [
    [w * w + x * x - y * y - z * z, 2 * (x * y - w * z), 2 * (x * z + w * y)],
    [2 * (x * y + w * z), w * w - x * x + y * y - z * z, 2 * (y * z - w * x)],
    [2 * (x * z - w * y), 2 * (y * z + w * x), w * w - x * x - y * y + z * z],
  ];
  const rot = (p) => R.map((r) => r[0] * p[0] + r[1] * p[1] + r[2] * p[2]);
  const t = sub3(cb, rot(ca));
  const err = Math.max(...A.map((p, i) => Math.hypot(...sub3(add3(rot(p), t), B[i]))));
  return { R, t, rot, apply: (p) => add3(rot(p), t), err };
}

/** The donor's p_ to w_ placement: the same gun mesh in both, matched corner by corner on its texture places. */
function pToW(pSrc, wSrc) {
  const keyed = (src) => {
    const map = new Map();
    for (const t of posed(src, { seq: 0, frame: 0 }).tris) {
      const key = (t.tex?.name ?? "") + "|" + t.c.map((c) => `${c.u},${c.v}`).sort().join(";");
      (map.get(key) ?? map.set(key, []).get(key)).push(t);
    }
    return map;
  };
  const P = keyed(pSrc), Wk = keyed(wSrc);
  const A = [], B = [];
  for (const [key, list] of P) {
    const other = Wk.get(key);
    if (list.length !== 1 || other?.length !== 1) continue;
    for (const c of list[0].c) {
      const d = other[0].c.find((o) => o.u === c.u && o.v === c.v);
      if (d) { A.push(c.p); B.push(d.p); }
    }
  }
  let fit = rigidFit(A, B);
  // a second pass without the corners the first fit leaves far (texture places shared by two corners)
  const keep = A.map((p, i) => Math.hypot(...sub3(fit.apply(p), B[i])) < 0.05);
  if (keep.filter(Boolean).length >= 12) fit = rigidFit(A.filter((_, i) => keep[i]), B.filter((_, i) => keep[i]));
  return { ...fit, used: keep.filter(Boolean).length, of: A.length };
}

const texOf = (src, name, flags = 0) => {
  const t = indexed(rgbOf(unpng(readFileSync(src))), name);
  t.flags = flags;
  return t;
};

/** Pieces for putRigid: each part's triangles (model space at frame 0) carried into its bone's space. */
function piecesFor(parts, bones, pose, place, boneOverride) {
  const out = [];
  for (const part of parts) {
    const boneName = boneOverride ?? part.bone;
    const b = bones.indexOf(boneName);
    if (b < 0) throw new Error(`no bone ${boneName} for ${part.name}`);
    const inv = inverse34(pose[b]);
    out.push({
      bone: boneName,
      name: part.name,
      texture: part.texture,
      tris: part.tris.map((tri) => tri.map((c) => ({ p: apply34(inv, place(c.p)), uv: c.uv }))),
    });
  }
  return out;
}

/** Each texture's pieces in their own bodyparts (putRigid once a texture). */
function putAll(bare, pieces, textures, name) {
  let mdl = bare;
  const reports = [];
  for (const [key, tex] of Object.entries(textures)) {
    const mine = pieces.filter((p) => p.texture === key);
    if (!mine.length) continue;
    const r = putRigid(mdl, { pieces: mine, texture: tex, space: "bone", name: `${name}_${key}`, smooth: 40 });
    mdl = r.mdl;
    reports.push(...r.report);
  }
  return { mdl, reports };
}

const gunTris = (src) =>
  posed(src, { seq: 0, frame: 0 }).tris.filter((t) => !HANDS.test(t.tex?.name ?? ""));

/**
 * The parts whose names match, scaled about the middle of their top and moved (the v_ model's units). For p_ alone (gun.pPart): a wide
 * magazine or ammunition box goes into the left sleeve of a player's fixed pose. First person and the gun on the floor keep it whole.
 */
export function movedPart(parts, { match, scale = [1, 1, 1], shift = [0, 0, 0] }) {
  const b = boxOf(parts.filter((x) => match.test(x.name)).flatMap((x) => x.tris.flatMap((t) => t.map((c) => c.p))));
  const about = [(b.mn[0] + b.mx[0]) / 2, (b.mn[1] + b.mx[1]) / 2, b.mx[2]];
  const at = (p) => p.map((x, k) => about[k] + (x - about[k]) * scale[k] + shift[k]);
  return parts.map((x) => (match.test(x.name) ? { ...x, tris: x.tris.map((t) => t.map((c) => ({ ...c, p: at(c.p) }))) } : x));
}

/**
 * The stock made small: behind x = behind, k times as long, its lowest point `low` under its top and the whole of it raised by lift. The change
 * comes in over the first 1.5 units, so that nothing tears at the grip. For p_ alone (gun.pStock): held at the hip a deep stock goes through
 * the right sleeve.
 */
export function smallStock(parts, { behind, k, top, low, lift = 0 }) {
  const deep = top - Math.min(...parts.flatMap((x) => x.tris.flatMap((t) => t.map((c) => (c.p[0] < behind ? c.p[2] : top)))));
  const at = (p) => {
    if (p[0] >= behind) return p;
    const w = Math.min(1, (behind - p[0]) / 1.5), under = Math.max(0, top - p[2]);
    return [behind - (behind - p[0]) * k, p[1], p[2] + w * (under * (1 - Math.min(1, low / deep)) + lift)];
  };
  return parts.map((x) => ({ ...x, tris: x.tris.map((t) => t.map((c) => ({ ...c, p: at(c.p) }))) }));
}

/**
 * The stock's inside made solid, first person only (gun.lined): aimed, the gun comes up to the eye, the near plane cuts its stock open and one
 * would look through it. Every face with a corner behind x = to (frame 0, the eye at 0) has a dark one looking inward, at the texel uv.
 */
function linedStock(parts, root, { to, uv }) {
  const inner = (t) => {
    const [a, b, c] = t.map((v) => v.p), u = sub3(b, a), w = sub3(c, a);
    const n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]], l = Math.hypot(...n) || 1;
    return [t[0], t[2], t[1]].map((v) => ({ p: v.p.map((x, k) => x - (n[k] / l) * 0.02), uv }));
  };
  const more = parts.filter((pt) => pt.bone === root && pt.texture === "main")
    .map((pt) => ({ ...pt, name: `${pt.name}_in`, tris: pt.tris.filter((t) => t.some((c) => c.p[0] < to)).map(inner) }));
  return [...parts, ...more.filter((pt) => pt.tris.length)];
}

/**
 * gun: { name: "smartpistol", donor: "glock18", root: "pistolaz", textures: { main: [png, bmpName, flags] ... },
 *        pTextures: {...} }
 */
export function buildGun(gun, dirs) {
  const { models, src, out, previews } = dirs;
  mkdirSync(out, { recursive: true });
  const v = JSON.parse(readFileSync(`${src}/v_gun.json`, "utf8"));
  const low = JSON.parse(readFileSync(`${src}/p_gun.json`, "utf8"));
  const vTex = Object.fromEntries(Object.entries(gun.textures).map(([k, [file, name, flags]]) => [k, texOf(`${src}/${file}`, name, flags)]));
  const pTex = Object.fromEntries(Object.entries(gun.pTextures).map(([k, [file, name, flags]]) => [k, texOf(`${src}/${file}`, name, flags)]));
  const count = (parts) => parts.reduce((s, p) => s + p.tris.length, 0);
  const facts = { v: {}, p: {}, w: {} };

  // -- first person --
  const vSrc = readFileSync(`${models}/v_${gun.donor}.mdl`);
  const vInfo = readMdl(vSrc);
  const { pose: vPose } = posed(vSrc, { seq: 0, frame: 0 });
  let bare = vSrc;
  vInfo.bodyparts[0].models[0].meshes.forEach((mesh, k) => {
    if (mesh.numtris && !HANDS.test(mesh.texture.name)) bare = emptyMesh(bare, { bodypart: 0, model: 0, mesh: k });
  });
  for (let bp = 1; bp < vInfo.bodyparts.length; bp++)
    for (let m = 1; m < vInfo.bodyparts[bp].models.length; m++) bare = clearModel(bare, { bodypart: bp, model: m });
  bare = pruneVerts(bare);
  const vPieces = piecesFor(gun.lined ? linedStock(v.parts, gun.root, gun.lined) : v.parts, vInfo.bones, vPose, (p) => p);
  let { mdl: vMdl, reports: vRep } = putAll(bare, vPieces, vTex, gun.name);
  // attachments 0 and 1: the new muzzle and a point 6 units ahead of it along the barrel (+x at frame 0)
  {
    const list = attachments(vMdl);
    const root = vInfo.bones.indexOf(gun.root);
    const inv = inverse34(vPose[root]);
    const m0 = apply34(inv, v.muzzle);
    const m1 = apply34(inv, add3(v.muzzle, [6, 0, 0]));
    facts.v.attachments = { from: list.slice(0, 2).map((a) => a.pos), to: [m0, m1] };
    list[0] = { ...list[0], bone: root, pos: m0 };
    list[1] = { ...list[1], bone: root, pos: m1 };
    vMdl = setAttachments(vMdl, list);
  }
  vMdl = setModelName(vMdl, `v_${gun.name}.mdl`);
  facts.v.tris = count(v.parts);
  facts.v.pieces = vRep;

  // -- in a player's hand --
  const pSrc = readFileSync(`${models}/p_${gun.donor}.mdl`);
  const pInfo = readMdl(pSrc);
  const { pose: pPose } = posed(pSrc, { seq: 0, frame: 0 });
  const vBox = boxOf(gunTris(vSrc).flatMap((t) => t.c.map((c) => c.p)));
  const pBox = boxOf(gunTris(pSrc).flatMap((t) => t.c.map((c) => c.p)));
  // the donor's p_ gun is drawn a little smaller than its v_ gun (the MP7's 14.0 long against 14.8): the new gun is
  // scaled by the same ratio of lengths, and its box centred where the donor's v_ gun box lands on the p_ gun's
  const scale = (pBox.mx[0] - pBox.mn[0]) / (vBox.mx[0] - vBox.mn[0]);
  const mid = (b) => [0, 1, 2].map((k) => (b.mn[k] + b.mx[k]) / 2);
  const T = sub3(mid(pBox), mid(vBox).map((x) => x * scale)).map((x, k) => x + (gun.pShift?.[k] ?? 0));
  facts.p.shift = T;
  facts.p.scale = scale;
  facts.p.donorSize = { v: sub3(vBox.mx, vBox.mn), p: sub3(pBox.mx, pBox.mn) };
  const toP = (p) => add3(p.map((x) => x * scale), T);
  const short = (parts) => (gun.pStock ? smallStock(parts, gun.pStock) : parts);
  const pPieces = piecesFor(short(gun.pPart ? movedPart(low.parts, gun.pPart) : low.parts), pInfo.bones, pPose, toP, "Bip01 DX Mano");
  let { mdl: pMdl, reports: pRep } = putAll(clearModel(pSrc, { bodypart: 0, model: 0 }), pPieces, pTex, gun.name);
  pMdl = setModelName(pMdl, `p_${gun.name}.mdl`);
  facts.p.tris = count(low.parts);
  facts.p.pieces = pRep;

  // -- on the floor --
  const wSrc = readFileSync(`${models}/w_${gun.donor}.mdl`);
  const wInfo = readMdl(wSrc);
  const { pose: wPose } = posed(wSrc, { seq: 0, frame: 0 });
  const fit = pToW(pSrc, wSrc);
  facts.w.fit = { err: fit.err, used: fit.used, of: fit.of };
  const toW0 = (p) => fit.apply(toP(p));
  // lie on the floor as the donor does: its lowest point where the donor's is
  const lowZ = Math.min(...low.parts.flatMap((pt) => pt.tris.flatMap((t) => t.map((c) => toW0(c.p)[2]))));
  const wDonor = boxOf(gunTris(wSrc).flatMap((t) => t.c.map((c) => c.p)));
  const dz = wDonor.mn[2] - lowZ;
  const toW = (p) => add3(toW0(p), [0, 0, dz]);
  const wPieces = piecesFor(low.parts, wInfo.bones, wPose, toW, wInfo.bones[0]);
  let { mdl: wMdl, reports: wRep } = putAll(clearModel(wSrc, { bodypart: 0, model: 0 }), wPieces, pTex, gun.name);
  wMdl = setModelName(wMdl, `w_${gun.name}.mdl`);
  facts.w.tris = count(low.parts);
  facts.w.pieces = wRep;
  facts.w.box = boxOf(low.parts.flatMap((pt) => pt.tris.flatMap((t) => t.map((c) => toW(c.p)))));

  writeFileSync(`${out}/v_${gun.name}.mdl`, vMdl);
  writeFileSync(`${out}/p_${gun.name}.mdl`, pMdl);
  writeFileSync(`${out}/w_${gun.name}.mdl`, wMdl);
  facts.bytes = { v: vMdl.length, p: pMdl.length, w: wMdl.length };
  if (previews) {
    mkdirSync(previews, { recursive: true });
    const save = (name, img) => writeFileSync(`${previews}/${name}`, png(img.width, img.height, img.rgba));
    save(`v_${gun.name}_idle.png`, render(vMdl, { view: "first", seq: 0, frame: 0, width: 960, height: 540 }));
    save(`p_${gun.name}_side.png`, render(pMdl, { view: "side", pitch: 0, seq: 0, frame: 0, width: 900, height: 600, zoom: 1.2 }));
    save(`w_${gun.name}_sheet.png`, sheet(wMdl, { size: 480 }));
  }
  return facts;
}
