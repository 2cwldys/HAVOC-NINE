// The sentry kit's v_, p_ and w_ models. The kit (kit.mjs) is the placed turret's own head with the gun level, carried by two round grips;
// its picture is painted by bake.mjs and paints.mjs. The hands are The Specialists' own (v_mp5k.mdl: both of its hands close on upright
// grips); each is carried, fist and forearm, onto the kit's grip and stays closed on it in every frame.
//   node export-weapons/sentrykit/build/models.mjs [--out <folder>] [--draft]      (--draft: thinner shade, for looking at the shape)
//
// THE v_ SEQUENCES   0 idle: a slow sway of the weight, looping   1 draw: heaved up from below into the hold   2 holster: let down out of sight
//                    3 place: lifted a little, swung out and down to the ground ahead, let go (it ends out of sight below; follow it with draw)
// THE SKINS (v_, p_, w_)   0 neutral (olive, amber), 1 blue (Republic), 2 red (Insurrection)
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { join } from "node:path";
import { K, lay, sample, paint } from "./bake.mjs";
import { parts, count, GRIP, HELD, BARREL, LOW } from "./kit.mjs";
import { colourOf, glowPicture, SIDES } from "./paints.mjs";
import { skinFamilies } from "./skins.mjs";
import { pruneVerts } from "../../smartpistol/build/smartgun.mjs";
import { putRigid } from "../../../SMAK/make/bodies.mjs";
import * as A from "../../../SMAK/make/animate.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const argv = process.argv.slice(2), draft = argv.includes("--draft");
const out = argv.includes("--out") ? argv[argv.indexOf("--out") + 1] : here("../ts/models/h9");
const src = here("../source"), models = here("../../../H9XASH/ts/models");
mkdirSync(out, { recursive: true }); mkdirSync(src, { recursive: true });
const S = K.solids, { add, sub, mul, dot, cross, unit } = S;
const ORDER = ["neutral", "blue", "red"];

// ---- the two shapes with their pictures: the full one for the hands, the light one for a player's and the floor
/** The layout kept from an earlier run, null when there is none yet (read straight away: no look first, then use). */
const kept = (file) => { try { return JSON.parse(readFileSync(file, "utf8")); } catch (e) { if (e.code === "ENOENT") return null; throw e; } };
function pictured(low) {
  const all = parts({ low }), size = low ? 256 : 512;
  const main = all.filter((p) => p.mat !== "lamp"), lamps = all.filter((p) => p.mat === "lamp");
  // the layout is slow to find: kept beside the sources, for the same shape
  const key = hashOf(JSON.stringify(main.map((p) => [p.name, p.tris.flat(2).map((v) => Math.round(v * 1000))])));
  const cache = join(src, `layout_${low ? "low" : "full"}.json`);
  let layout = kept(cache);
  if (layout?.key !== key) {
    const l = lay(main, { size, from: low ? 5 : 9 });
    layout = { key, size, density: l.density, pieces: l.pieces.map(({ uv, primary }) => ({ uv, primary })) };
    writeFileSync(cache, JSON.stringify(layout));
  }
  const texels = sample(main, layout, { rays: draft ? 6 : 28, solid: lamps.flatMap((p) => p.tris) });
  const pictures = ORDER.map((side) => ({ main: paint(texels, (t) => colourOf(t, SIDES[side])), glow: glowPicture(SIDES[side]) }));
  const tris = {
    main: main.map((q, n) => ({ name: q.name, tris: q.tris.map((t, i) => t.map((p, k) => ({ p, uv: layout.pieces[n].uv[i][k].map((v) => v / size) }))) })),
    glow: lamps.map((q) => ({ name: q.name, tris: lampUV(q.tris) })),
  };
  return { tris, pictures, count: count(all), density: layout.density };
}
function hashOf(s) { let h = 2166136261; for (let i = 0; i < s.length; i++) h = Math.imul(h ^ s.charCodeAt(i), 16777619); return (h >>> 0).toString(16); }
function pngOf({ width, height, rgb }) { const o = new Uint8Array(width * height * 4); for (let i = 0; i < width * height; i++) { o.set(rgb.subarray(i * 3, i * 3 + 3), i * 4); o[i * 4 + 3] = 255; } return K.png(width, height, o); }
/** A lamp's box: the glow's whole picture on each of its faces. */
function lampUV(tris) {
  const all = tris.flat(), lo = [0, 1, 2].map((a) => Math.min(...all.map((p) => p[a]))), hi = [0, 1, 2].map((a) => Math.max(...all.map((p) => p[a])));
  return tris.map((t) => {
    const n = cross(sub(t[1], t[0]), sub(t[2], t[0])).map(Math.abs), k = n.indexOf(Math.max(...n)), [a, b] = [0, 1, 2].filter((i) => i !== k);
    return t.map((p) => ({ p, uv: [a, b].map((i) => 0.06 + 0.88 * (p[i] - lo[i]) / (hi[i] - lo[i] || 1)) }));
  });
}
const texture = (pic, name, flags) => { const t = K.indexed(pic, name); t.flags = flags; return t; };
/** The kit put on one bone: `at` carries its points into that bone's space; its three skins. */
function dress(mdl, shape, bone, at, name) {
  for (const key of ["main", "glow"]) {
    const pieces = shape.tris[key].map((q) => ({ bone, name: q.name, tris: q.tris.map((t) => t.map((c) => ({ p: at(c.p), uv: c.uv }))) }));
    mdl = putRigid(mdl, { pieces, texture: texture(shape.pictures[0][key], `${name}_${key}.bmp`, key === "glow" ? 4 : 0), space: "bone", name: `${name}_${key}`, smooth: 40 }).mdl;
  }
  return skinFamilies(mdl, ["main", "glow"].map((key) => ({ name: `${name}_${key}.bmp`, others: [1, 2].map((s) => texture(shape.pictures[s][key], `${name}_${key}_${ORDER[s]}.bmp`, key === "glow" ? 4 : 0)) })));
}

// ==== first person =======================================================================================================
// where the kit is held: its pivot before the eye, its size, turned a little to the left and up so that the barrels are seen past the armour
const HOLD = { at: [22.8, -9.8, -11.6], scale: 0.86, yaw: 13, pitch: 10.5, roll: -2, ...(process.env.KIT_HOLD ? JSON.parse(process.env.KIT_HOLD) : {}) };
const DEG = Math.PI / 180;
const turnOf = (h) => A.qmul(A.qabout([0, 0, 1], (h.yaw ?? 0) * DEG), A.qmul(A.qabout([0, 1, 0], -(h.pitch ?? 0) * DEG), A.qabout([1, 0, 0], (h.roll ?? 0) * DEG)));
const holdTurn = turnOf(HOLD);
// the barrels are drawn a third longer ahead of the armour in this view alone: seen from behind it they would hardly show
const FORE = 8.7, STRETCH = 1.32;
const toEye = ([x, y, z]) => add(HOLD.at, A.qturn(holdTurn, mul([x > FORE && Math.abs(y) < 3 && z > -3.2 ? FORE + (x - FORE) * STRETCH : x, y, z], HOLD.scale)));

const donor = readFileSync(join(models, "v_mp5k.mdl"));
const rig = A.rigOf(donor);
const bone = (n) => rig.index(n);
const idle0 = A.poseOfValues(rig, K.readSequence(donor, "idle").frames[0]);
const W0 = A.worldOf(rig, idle0);

/** The upright bar a fist is closed on: through the middles of three curled fingers (their three joints' circles), up along it. */
function fist(world, fingers) {
  const mids = fingers.map((names) => {
    const [a, b, c] = names.map((n) => world[bone(n)].p);
    const u = sub(b, a), v = sub(c, a), n = cross(u, v), k = 1 / (2 * dot(n, n));
    const m = add(a, mul(add(mul(cross(n, u), dot(v, v)), mul(cross(v, n), dot(u, u))), k));
    return { m, r: Math.hypot(...sub(m, a)) };
  });
  const at = mul(mids.reduce((s, q) => add(s, q.m), [0, 0, 0]), 1 / mids.length);
  return { at, axis: unit(sub(mids[0].m, mids[mids.length - 1].m)), r: mids.map((q) => q.r) };
}
const FIST = {
  left: fist(W0, [["Bone07", "Bone08", "Bone09"], ["Bone11", "Bone12", "Bone13"], ["Bone15", "Bone16", "Bone17"], ["Bone19", "Bone20", "Bone21"]]),
  right: fist(W0, [["Bone33", "Bone34", "Bone35"], ["Bone37", "Bone38", "Bone39"], ["Bone41", "Bone42", "Bone43"]]),
};
// each arm: turned about the grip (`about`, degrees), moved along it (`along`), and off it (`off`)
const ARM = { left: { about: 0, along: 0, off: [0, 0, 0] }, right: { about: 0, along: 0, off: [0, 0, 0] }, ...(process.env.KIT_ARM ? JSON.parse(process.env.KIT_ARM) : {}) };
const held = { q: idle0.q.map((q) => [...q]), p: idle0.p.map((p) => [...p]) };
for (const [side, root] of [["left", "Bone01"], ["right", "Bone23"]]) {
  const f = FIST[side], g = GRIP[side], w = ARM[side];
  const axis = A.qturn(holdTurn, g.axis), at = add(add(toEye(g.at), mul(axis, w.along ?? 0)), w.off ?? [0, 0, 0]);
  const turn = A.qmul(A.qabout(axis, (w.about ?? 0) * DEG), A.qarc(f.axis, axis));
  const b = bone(root), par = rig.bones[b].parent, B = par < 0 ? { q: [1, 0, 0, 0], p: [0, 0, 0] } : W0[par];
  const q = A.qmul(turn, W0[b].q), p = add(at, A.qturn(turn, sub(W0[b].p, f.at)));
  held.q[b] = A.qmul(A.qconj(B.q), q); held.p[b] = A.qturn(A.qconj(B.q), sub(p, B.p));
}
// the right hand's first finger closes with the others (it lay on the MP5K's trigger)
for (const [to, from] of [["Bone29", "Bone33"], ["Bone30", "Bone34"], ["Bone31", "Bone35"]]) held.q[bone(to)] = [...idle0.q[bone(from)]];

const ROOT = bone("Bone45"); // the arms and the gun all hang from it
/** The whole hold (hands and kit) moved and turned about a point of the eye's space. */
function carried(pose, { move = [0, 0, 0], pitch = 0, yaw = 0, roll = 0, about = [8, -8, -14] }) {
  const t = turnOf({ yaw, pitch, roll }), o = { q: pose.q.map((q) => [...q]), p: pose.p.map((p) => [...p]) };
  o.q[ROOT] = A.qmul(t, pose.q[ROOT]);
  o.p[ROOT] = add(add(about, A.qturn(t, sub(pose.p[ROOT], about))), move);
  return o;
}
const keyed = (frames, keys, loops = false) => A.animate(rig, { frames, loops, keys: keys.map(([at, m, ease]) => ({ at, pose: carried(held, m), ease })) });
const idleFrames = Array.from({ length: 91 }, (_, f) => {
  const a = (f / 90) * 2 * Math.PI;
  return A.valuesOf(rig, carried(held, { move: [0.1 * Math.sin(a), 0.16 * Math.sin(a), 0.22 * Math.sin(2 * a)], pitch: 0.55 * Math.sin(2 * a), yaw: 0.5 * Math.sin(a), roll: 0.8 * Math.sin(a) }));
});
const SEQ = [
  { name: "idle", fps: 22, loops: true, frames: idleFrames },
  { name: "draw", fps: 30, frames: keyed(31, [[0, { move: [-6, -5, -24], pitch: 34, yaw: -14, roll: 12 }], [14, { move: [0.6, 0.5, 1.3], pitch: 4, yaw: 1.5, roll: -3 }, "out"], [21, { move: [-0.1, -0.2, -0.75], pitch: -1.6, roll: 0.8 }], [30, {}]]) },
  { name: "holster", fps: 30, frames: keyed(19, [[0, {}], [4, { move: [0, 0.2, 0.6], pitch: 1.5 }], [18, { move: [-6, -4, -25], pitch: 26, yaw: -10, roll: 10 }, "in"]]) },
  { name: "place", fps: 30, frames: keyed(41, [[0, {}], [7, { move: [-1.4, 0.6, 1.6], pitch: 5, roll: -2 }], [18, { move: [8, 5, -4], pitch: -12, yaw: 2, roll: 1 }, "in"], [25, { move: [13, 7.4, -13.6], pitch: -6, roll: 1.5 }, "in"], [27, { move: [13, 7.4, -12.9], pitch: -6.8, roll: 0.5 }], [31, { move: [13, 7.4, -13.3], pitch: -6.5 }], [40, { move: [6, 5, -40] }, "in"]]) },
];

const facts = {};
const full = pictured(false), light = pictured(true);
{
  const info = K.readMdl(donor);
  let mdl = donor;
  info.bodyparts[0].models[0].meshes.forEach((m, k) => { if (m.numtris && !K.HANDS.test(m.texture.name)) mdl = K.emptyMesh(mdl, { bodypart: 0, model: 0, mesh: k }); });
  for (let b = 1; b < info.bodyparts.length; b++) for (let m = 1; m < info.bodyparts[b].models.length; m++) mdl = K.clearModel(mdl, { bodypart: b, model: m });
  mdl = pruneVerts(mdl);
  // the kit on the gun's bone: carried there from the eye's space in the hold
  const gun = bone("mp5"), G = A.worldOf(rig, held)[gun], inGun = (p) => A.qturn(A.qconj(G.q), sub(p, G.p));
  mdl = dress(mdl, full, "mp5", (p) => inGun(toEye(p)), "sentrykit");
  const tip = toEye([BARREL.tip, BARREL.y, 0]), ahead = toEye([BARREL.tip + 6, BARREL.y, 0]), lamp = toEye([-5.8, -1.7, 2.1]), foot = toEye([0.3, 0, LOW]);
  mdl = K.setAttachments(mdl, [tip, ahead, lamp, foot].map((p, i) => ({ name: `a${i}`, bone: gun, pos: inGun(p) })));
  const total = K.sequences(mdl).length;
  for (let i = 0; i < total; i++) {
    const s = SEQ[i] ?? { name: `spare${i}`, fps: 10, loops: true, frames: [idleFrames[0], idleFrames[0]] }; // the donor's other slots: the hold, still
    mdl = K.replaceSequence(mdl, i, { frames: s.frames, fps: s.fps, loops: !!s.loops, activity: 0, actweight: 0 });
    mdl = Buffer.from(K.setEvents(mdl, i, []));
    const at = mdl.readInt32LE(168) + i * 176;
    mdl.fill(0, at, at + 32); mdl.write(s.name, at, "latin1");
  }
  mdl = K.setModelName(mdl, "v_sentrykit.mdl");
  writeFileSync(join(out, "v_sentrykit.mdl"), mdl);
  facts.v = { tris: full.count, density: full.density, bytes: mdl.length, fists: FIST };
}

// ==== in a player's hands, and on the floor ===============================================================================
// the player's right hand closes on the MP5K's pistol grip where the p_ model has it; the kit's rear grip goes there, level with that gun's
// bore, turned a little so that its side grip lies in the left hand of the two-handed poses (measured: 9.5 ahead, 3.5 to the left)
const WORLD = { scale: 0.92, yaw: -8, pitch: 0 };
{
  const pSrc = readFileSync(join(models, "p_mp5k.mdl")), pose = K.posed(pSrc, { seq: 0, frame: 0 }).pose, info = K.readMdl(pSrc);
  const hand = info.bones.indexOf("Bip01 DX Mano"), inv = K.inverse34(pose[hand]);
  const boxX = (s) => { const x = K.posed(s, { seq: 0, frame: 0 }).tris.filter((t) => !K.HANDS.test(t.tex?.name ?? "")).flatMap((t) => t.c.map((c) => c.p)); return [0, 1, 2].map((a) => [Math.min(...x.map((p) => p[a])), Math.max(...x.map((p) => p[a]))]); };
  const vb = boxX(donor), pb = boxX(pSrc), k = (pb[0][1] - pb[0][0]) / (vb[0][1] - vb[0][0]);
  const palm = [0, 1, 2].map((a) => (pb[a][0] + pb[a][1]) / 2 + k * (FIST.right.at[a] - (vb[a][0] + vb[a][1]) / 2)); // where the fist is on the p_ gun
  const t = turnOf(WORLD), toP = (p) => add(palm, A.qturn(t, mul(sub(p, HELD.right.at), WORLD.scale)));
  let mdl = K.clearModel(pSrc, { bodypart: 0, model: 0 });
  mdl = dress(mdl, light, "Bip01 DX Mano", (p) => K.apply34(inv, toP(p)), "sentrykit_p");
  mdl = K.setAttachments(mdl, [[BARREL.tip, BARREL.y, 0], [BARREL.tip + 6, BARREL.y, 0]].map((p, i) => ({ name: `tip${i}`, bone: hand, pos: K.apply34(inv, toP(p)) })));
  writeFileSync(join(out, "p_sentrykit.mdl"), K.setModelName(mdl, "p_sentrykit.mdl"));
  facts.p = { tris: light.count, density: light.density, palm };
  // on the floor: standing on its collar, as it would be set down
  const wSrc = readFileSync(join(models, "w_mp5k.mdl")), wi = K.readMdl(wSrc), wInv = K.inverse34(K.posed(wSrc, { seq: 0, frame: 0 }).pose[0]);
  let w = K.clearModel(wSrc, { bodypart: 0, model: 0 });
  w = dress(w, light, wi.bones[0], (p) => K.apply34(wInv, mul(sub(p, [2, 0, LOW]), WORLD.scale)), "sentrykit_p");
  writeFileSync(join(out, "w_sentrykit.mdl"), K.setModelName(w, "w_sentrykit.mdl"));
}
if (!draft) writeFileSync(join(src, "sentrykit.png"), pngOf(full.pictures[0].main));
console.log(JSON.stringify(facts));
