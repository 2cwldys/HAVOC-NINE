// The Crystal Lobber Mutant: the Lobber (lobber_mutant.mjs: Classic's troll, MSRevive/assets, GPLv3, painted again) in the alpha's tint,
// grown through with the asteroid's crystal. What it holds up to throw (body 1, where the Lobber holds its rock) is a cluster of the map's
// crystals broken off at its foot, and crystals of the same kind grow out of its back, its shoulders and its forearms. The crystals are
// adv_space_asteroid's own (modelling/make-crystals.mjs: the same hexagonal prisms with pointed ends, the same pictures, lit sides about
// a full-bright core), so the cluster in its hand is the one it throws (items/proj_crystal_chunk: models/h9/w_crystal.mdl, of its kind).
// Skins 0 to 5 are the kinds, in w_crystal's order: 0 quartz, 1 azurite, 2 verdite, 3 aurite, 4 pyrope, 5 voidstone; its body is the
// alpha's in each (monsters/lobber_mutant_crystal picks the skin by its crystal: mutant_variant_crystal's H9V_CRYSTAL_SKINS).
import { readFileSync } from "node:fs";
import { pathToFileURL, fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { smak, clamp, flatTexture } from "./lib/base.mjs";
import { hivePainter, repaint } from "./lib/hive.mjs";
import { TINTS, tinted } from "./lib/skins.mjs";
import { SOURCE, PAINT, REPAINT, zone } from "./lobber_mutant.mjs";

const MODELLING = join(dirname(fileURLToPath(import.meta.url)), "../../../modelling");
const C = await import(pathToFileURL(join(MODELLING, "make-crystals.mjs")).href);
const { withFamilies } = await import(pathToFileURL(join(MODELLING, "skin-families.mjs")).href);

const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit = (a) => mul(a, 1 / Math.hypot(...a));

const HELD_BONE = "GeoSphere01"; // the rock's bone: it follows the hands. Its y is up while the arms are raised, its x runs between the palms
const HELD_MID = [0, 0, 4]; // the middle of the rock, in that bone's space

/**
 * The cluster it holds: crystals from one foot, broken off flat under it (a broken face of glowing break), as long as the rock was
 * wide; in its own space z up, x towards the palms. { body, glow } triangles, as make-crystals.mjs gives them.
 */
function heldCluster() {
  const M = { body: [], glow: [], rock: [] };
  const FOOT = -12; // where it was broken off, under the palms
  const list = [
    // foot [x, y], tilt, towards (compass degrees), radius, prism, point, seed
    [[0.5, 0.5], 6, 30, 5.6, 22, 10, 61], // the tall one
    [[2.5, -1], 30, 5, 4.3, 16, 7.5, 62], // towards one palm
    [[-2.5, 1], 32, 185, 4.1, 15, 7, 63], // and the other
    [[0, 3], 34, 95, 3.8, 13, 6.5, 64], // forwards
    [[0.5, -3], 38, 265, 3.6, 12, 6, 65], // back
    [[3, 3], 52, 50, 2.8, 9, 5, 66],
    [[-3, -2.5], 55, 220, 2.7, 8.5, 4.6, 67],
    [[-2.5, 3], 50, 135, 2.5, 8, 4.4, 68],
    [[3, -3], 56, 310, 2.4, 7.5, 4.2, 69],
  ];
  for (const [[x, y], deg, toward, r, long, tip, seed] of list) {
    const dir = C.tilted(deg, toward);
    const at = [x, y, FOOT - 6];
    let c = C.crystal({ at, dir, r, long: long + 6, tip, seed });
    c = C.cut(c, [0, 0, -1], [0, 0, FOOT], 0.8); // what is under the foot is gone: a broken face
    C.crystalMeshes(c, M);
  }
  return M;
}

/** The pose matrix's inverse (a rotation and a move): from the model's space into the bone's. */
function inverse34(m) {
  const r = [0, 1, 2].map((i) => [m[0][i], m[1][i], m[2][i]]);
  const t = [m[0][3], m[1][3], m[2][3]];
  return r.map((row) => [...row, -dot(row, t)]);
}

/**
 * The growths: little clusters of crystal pushed out of its flesh where the shell is (its back, the tops of its shoulders) and on the
 * backs of its forearms, placed on the standing model (idle0, frame 0: it faces +x) and each hung on the bone under it, so they move
 * with it. { body, glow } triangles whose corners carry their bone and the matrix into its space.
 */
function growths(mdl) {
  const stand = smak.posed(mdl, { seq: 0, frame: 0, body: 0 });
  const bones = stand.info.bones;
  const pick = (bone, test) => {
    const b = bones.indexOf(bone);
    const spots = [];
    for (const t of stand.tris) {
      if (t.where.bodypart !== 0) continue;
      for (const c of t.c) if (c.bone === b && test(c.p, unit(c.n))) spots.push({ p: c.p, n: unit(c.n), bone: b });
    }
    return spots;
  };
  // the places: [bone, which points of it, how many, sizes [radius, prism, point]]
  const PLACES = [
    ["BodyUpper", (p, n) => n[0] < -0.55 && p[2] > 76, 5, [3.2, 10, 5.5]], // its back, high
    ["BodyLower", (p, n) => n[0] < -0.6 && p[2] > 58, 2, [2.6, 7, 4.5]], // its back, lower
    ["BodyUpper", (p, n) => p[1] < -12 && n[2] > 0.5, 2, [2.6, 8, 4.5]], // the tops of its shoulders
    ["BodyUpper", (p, n) => p[1] > 12 && n[2] > 0.5, 2, [2.6, 8, 4.5]],
    ["RArm", (p, n) => n[1] < -0.5 && p[2] > 70, 1, [2.2, 6, 4]], // its upper arms, outside
    ["LArm", (p, n) => n[1] > 0.5 && p[2] > 70, 1, [2.2, 6, 4]],
    ["RArm2", (p, n) => n[0] < -0.45, 2, [1.7, 4, 3]], // the backs of its forearms
    ["LArm2", (p, n) => n[0] < -0.45, 2, [1.7, 4, 3]],
  ];
  const M = { body: [], glow: [], rock: [] };
  let seed = 400;
  for (const [bone, test, count, [r, long, tip]] of PLACES) {
    const spots = pick(bone, test);
    if (!spots.length) throw new Error(`lobber_mutant_crystal: no place for growths on ${bone}`);
    // as far apart as they can be: the first the highest, then each the farthest from those chosen
    const chosen = [spots.reduce((a, b) => (b.p[2] > a.p[2] ? b : a))];
    while (chosen.length < count) {
      let best = null, far = -1;
      for (const s of spots) {
        const d = Math.min(...chosen.map((q) => Math.hypot(...sub(s.p, q.p))));
        if (d > far) { far = d; best = s; }
      }
      chosen.push(best);
    }
    const to = inverse34(stand.pose[chosen[0].bone]);
    for (const s of chosen) {
      const rnd = C.seeded(seed);
      // out of the flesh, leaning up and a little aside; one big crystal and one or two small beside it
      const lean = unit(add(add(s.n, [0, 0, 0.45]), [(rnd() - 0.5) * 0.5, (rnd() - 0.5) * 0.5, 0]));
      const side = unit(cross(lean, Math.abs(lean[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1]));
      const parts = [
        { dir: lean, k: 1, off: [0, 0, 0] },
        { dir: unit(add(lean, mul(side, 0.7))), k: 0.6, off: mul(side, r * 0.7) },
        { dir: unit(add(lean, mul(side, -0.6))), k: 0.5, off: mul(side, -r * 0.7) },
      ].slice(0, rnd() < 0.5 ? 2 : 3);
      for (const q of parts) {
        const sunk = 3;
        const at = add(sub(add(s.p, q.off), mul(q.dir, sunk)), mul(s.n, -1));
        const c = C.crystal({ at, dir: q.dir, r: r * q.k, long: long * q.k * (0.85 + 0.3 * rnd()) + sunk, tip: tip * q.k, seed: seed++ });
        const N = { body: [], glow: [] };
        C.crystalMeshes(c, N);
        for (const list of ["body", "glow"]) for (const t of N[list]) M[list].push(t.map((v) => ({ ...v, bone: s.bone, to })));
      }
    }
  }
  return M;
}

/** Triangles into one mesh of a submodel (`where`, replaced), wearing `texture`; `original`: a mesh of the model, whose winding they follow. */
function put(mdl, where, tris, texture, original) {
  const bone = tris[0][0].bone;
  return smak.replaceMesh(mdl, where, smak.meshOf(original, tris, texture, bone), texture);
}

export function build() {
  const src = readFileSync(SOURCE);
  // the Lobber's paint, alone (no variants' skins), then in the alpha's tint
  let mdl = repaint(src, hivePainter(zone, PAINT), { ...REPAINT, tints: false });
  for (const name of ["trollskin.bmp", "rock.bmp"]) {
    const t = smak.textureOf(mdl, name);
    const palette = Uint8Array.from(t.palette);
    const flags = smak.readMdl(mdl).textures.find((x) => x.name === name).flags;
    const last = flags & 64 ? 255 : 256; // a masked picture's last colour is its hole
    for (let c = 0; c < last; c++) {
      const rgb = tinted([palette[c * 3] / 255, palette[c * 3 + 1] / 255, palette[c * 3 + 2] / 255], TINTS.alpha);
      for (let a = 0; a < 3; a++) palette[c * 3 + a] = Math.round(clamp(rgb[a], 0, 1) * 255);
    }
    mdl = smak.replaceTexture(mdl, name, { ...t, name, palette, flags }, { quiet: true });
  }
  // the troll's stone skin, which nothing wears: no picture of it stays (repaint cleared it), and no room
  mdl = smak.replaceTexture(mdl, "trollskin_stone.bmp", flatTexture("trollskin_stone.bmp", 0x0c0a09), { quiet: true });

  const info = smak.readMdl(mdl);
  const bones = info.bones;
  const P = C.PICTURES[0];
  // the cluster in its hand, in the place of the rock (bodypart 1, submodel 1): its z up the bone's y, its x along the bone's x
  const rockModel = info.bodyparts[1].models[1];
  const rock = smak.readMesh(mdl, rockModel, rockModel.meshes[0]);
  const held = heldCluster();
  const b = bones.indexOf(HELD_BONE);
  const place = (list) => list.map((t) => t.map((v) => ({ ...v, p: add([v.p[0], v.p[2], -v.p[1]], HELD_MID), bone: b })));
  mdl = put(mdl, { bodypart: 1, model: 1, mesh: 0 }, place(held.body), P.body, rock);
  mdl = smak.addMesh(mdl, { bodypart: 1, model: 1 });
  mdl = put(mdl, { bodypart: 1, model: 1, mesh: 1 }, place(held.glow), P.glow, rock);
  // the growths, on the body (bodypart 0, submodel 0), after its own mesh
  const grown = growths(mdl);
  const bodyModel = smak.readMdl(mdl).bodyparts[0].models[0];
  const skin = smak.readMesh(mdl, bodyModel, bodyModel.meshes[0]);
  const n = bodyModel.meshes.length;
  mdl = smak.addMesh(mdl, { bodypart: 0, model: 0 });
  mdl = put(mdl, { bodypart: 0, model: 0, mesh: n }, grown.body, P.body, skin);
  mdl = smak.addMesh(mdl, { bodypart: 0, model: 0 });
  mdl = put(mdl, { bodypart: 0, model: 0, mesh: n + 1 }, grown.glow, P.glow, skin);
  // the kinds: skin k wears kind k's crystal pictures (make-crystals.mjs's order), the body the alpha's in each
  mdl = withFamilies(mdl, C.skins());
  return { mdl, src, blank: [] };
}
