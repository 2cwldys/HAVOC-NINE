// The paint of the hive's monsters (the ants, the demonwings, the tubes, the ravenous ones and the rest): the Mutant's
// look (mutant.mjs) carried over to other bodies. Each model's script says which material each part of the body is
// (zone); this paints the materials over the old model's broad shading (blurred: none of its detail is kept), puts the
// hive's green growths on the flesh and bakes it to few levels as base.mjs's standard asks. Then the variants' skins
// (skins.mjs) are added. Nothing here is Classic's art.
import { smak, ramp, DARK, DUST, RED, GLOW, HAZ, STEEL, lum, hash, scratch, bake, clamp, mix, hex, fillUnworn } from "./base.mjs";
import { FLESH } from "../mutant.mjs";
import { withVariantSkins } from "./skins.mjs";

// hard shell: near black, rust red in the light
export const CHITIN = [[0, hex(0x0c0606)], [0.35, hex(0x3a1a10)], [0.7, hex(0x7a3a20)], [1, hex(0xb8683c)]];
// bone stained by the red dust
export const BONE = [[0, hex(0x1a120c)], [0.35, hex(0x4e3c2c)], [0.7, hex(0x8f7656)], [1, hex(0xc9b48e)]];
// a wing's skin: dark red, lit through
export const MEMBRANE = [[0, hex(0x120404)], [0.45, hex(0x3e0f0c)], [0.8, hex(0x7a2618)], [1, hex(0xb04a2a)]];
// raw inside: a mouth, a wound
export const GUT = [[0, hex(0x1c0204)], [0.5, hex(0x6a0c10)], [1, hex(0xc83a30)]];

/**
 * A painter for smak.paint. `zone(q)` names the material at a point: "flesh", "chitin", "bone", "membrane", "suit", "dark",
 * "steel", "gut" or "eye" (anything else: flesh). `growths`: green nodules on flesh, chitin and membrane, placed by cells of
 * `cell` units in the model's space with `chance` each and radii between r0 and r1; `seed` makes one model's places its own.
 * `ramps`: another colour ramp for a material ({ bone: ... }). `gain`: how much the old picture's brightness is raised for the
 * shading (a dark old picture needs more).
 */
export function hivePainter(zone, { cell = 10, chance = 0.16, r0 = 1.2, r1 = 2.6, seed = 1, dust = 0.45, ramps = {}, gain = 1.5 } = {}) {
  const R = { chitin: CHITIN, bone: BONE, membrane: MEMBRANE, gut: GUT, flesh: FLESH, eye: GLOW, ...ramps };
  const near = (p) => {
    let best = Infinity, bestR = 1;
    const cx = Math.floor(p[0] / cell), cy = Math.floor(p[1] / cell), cz = Math.floor(p[2] / cell);
    for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) for (let dz = -1; dz <= 1; dz++) {
      const x = cx + dx, y = cy + dy, z = cz + dz, s = seed * 7919 + z * 104729;
      if (hash(x, y, s) > chance) continue;
      const g = [(x + hash(x, y, s + 1)) * cell, (y + hash(x, y, s + 2)) * cell, (z + hash(x, y, s + 3)) * cell];
      const r = r0 + (r1 - r0) * hash(x, y, s + 4);
      const d = Math.hypot(p[0] - g[0], p[1] - g[1], p[2] - g[2]) / r;
      if (d < best) { best = d; bestR = r; }
    }
    return { d: best, r: bestR };
  };
  return (q) => {
    const { u, v, p, n } = q;
    const L = clamp(lum(q.blur(2, { orig: true })) * gain, 0, 1);
    const m = zone(q, L);
    if (m === "keep") return undefined;
    let c;
    if (m === "chitin") {
      c = ramp(R.chitin, 0.15 + 0.7 * L);
      if (q.edge < 1.2) c = ramp(R.chitin, 0.04 + 0.2 * L); // the seams between plates
      if (scratch(u, v, seed + 11, 0.1)) c = ramp(R.chitin, 0.55 + 0.4 * L);
    } else if (m === "bone") {
      c = ramp(R.bone, 0.12 + 0.62 * L);
      if (L < 0.22) c = mix(c, ramp(RED, 0.15), 0.45); // grime in the hollows
      if (scratch(u, v, seed + 13, 0.08)) c = ramp(R.bone, 0.2 + 0.2 * L);
    } else if (m === "membrane") {
      c = ramp(R.membrane, 0.12 + 0.6 * L);
      if ((u + Math.floor(hash(Math.floor(v / 6), 0, seed) * 7)) % 9 < 1) c = ramp(R.membrane, 0.03 + 0.2 * L); // veins
    } else if (m === "suit") {
      c = ramp(HAZ, 0.22 + 0.6 * L);
      if (scratch(u, v, seed + 17, 0.14)) c = ramp(DARK, 0.4);
    } else if (m === "dark") c = ramp(DARK, 0.15 + 0.7 * L);
    else if (m === "steel") c = ramp(STEEL, 0.2 + 0.6 * L);
    else if (m === "gut") c = ramp(R.gut, 0.2 + 0.6 * L);
    else if (m === "eye") return ramp(R.eye, 0.6 + 0.4 * L);
    else {
      c = ramp(R.flesh, 0.1 + 0.56 * L);
      if ((u + Math.floor(hash(Math.floor(v / 8), 0, seed + 5) * 6)) % 13 < 1) c = ramp(R.flesh, 0.03 + 0.25 * L); // veins
    }
    // the red dust where it settles: on what faces up
    if (m !== "eye" && m !== "gut" && n[2] > 0.55) c = mix(c, ramp(DUST, 0.3 + 0.5 * L), dust * (n[2] - 0.55) / 0.45);
    if (m === "flesh" || m === "chitin" || m === "membrane") {
      const g = near(p);
      if (g.d < 1) c = ramp(GLOW, 0.5 + 0.5 * (1 - g.d));
      else if (g.d < 1.5) c = mix(c, ramp(GLOW, 0.15), 0.55);
    }
    return c;
  };
}

/**
 * A chrome picture (texture flag 2) is drawn by the engine as a reflection, not where its triangles say: paint() cannot place
 * marks on it. Each is replaced whole by a picture of our own: a rough dark surface of the material its name suggests (bone
 * for teeth, shell otherwise) with a few bright specks.
 */
export function chromeRepainted(mdl, seed = 1) {
  for (const t of smak.readMdl(mdl).textures) {
    if (!(t.flags & 2)) continue;
    const stops = /teeth|tooth|fang/i.test(t.name) ? BONE : CHITIN;
    const palette = new Uint8Array(768);
    for (let c = 0; c < 256; c++) {
      const rgb = c < 240 ? ramp(stops, 0.1 + 0.8 * (c / 239)) : ramp(GLOW, 0.4 + 0.6 * ((c - 240) / 15));
      for (let a = 0; a < 3; a++) palette[c * 3 + a] = Math.round(clamp(rgb[a], 0, 1) * 255);
    }
    const pixels = new Uint8Array(t.width * t.height);
    for (let y = 0; y < t.height; y++) for (let x = 0; x < t.width; x++) {
      const k = 0.55 * hash(x >> 2, y >> 2, seed) + 0.3 * hash(x >> 1, y >> 1, seed + 1) + 0.15 * hash(x, y, seed + 2);
      pixels[y * t.width + x] = hash(x >> 1, y >> 1, seed + 3) > 0.985 ? 240 + Math.floor(hash(x, y, seed + 4) * 15) : Math.floor(k * 239);
    }
    mdl = smak.replaceTexture(mdl, t.name, { name: t.name, width: t.width, height: t.height, pixels, palette, flags: t.flags }, { quiet: true });
  }
  return mdl;
}

/**
 * The whole repaint: `painter` over every pose in `poses` (the first is the model's own: seq 0, body 0, skin 0; the others
 * show the pictures only another body or skin wears), baked, the unworn pixels filled from the worn ones, then the
 * variants' skins after the first `keep` families (tints: false for none). `drop`: pictures cleared, not painted (skins.mjs).
 */
export function repaint(mdl, painter, { poses = [{ seq: 0, frame: 0, body: 0 }], keep = 1, tints = true, seed = 1, drop = [] } = {}) {
  mdl = chromeRepainted(mdl, seed);
  const chrome = smak.readMdl(mdl).textures.filter((t) => t.flags & 2).map((t) => t.name);
  const only = smak.readMdl(mdl).textures.map((t) => t.name).filter((n) => !chrome.includes(n));
  const passes = poses.flatMap((pose) => [{ fn: painter, pose }, { fn: bake(20, 0.5), pose }]);
  mdl = smak.paint(mdl, passes, { pose: poses[0], only }).mdl;
  for (const pose of poses) mdl = fillUnworn(mdl, { pose, skip: chrome }).mdl;
  return withVariantSkins(mdl, tints ? { keep, drop } : { keep, drop, tints: [] });
}
