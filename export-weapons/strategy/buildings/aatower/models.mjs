// st_aatower.mdl (HAVOC 9 Strategy): the Anti-Air Tower, four bones, built with SMAK:   node models.mjs [--draft]
//
//   bones        base, head (turns about z), launcher (tilts about y), radar (the search radar: the animations turn it)
//   controllers  0 the head's yaw: SetController(0, yaw), -180 to 180, wrapping, 0 along +x; 1 the launchers' elevation: SetController(1, up),
//                -5 (down) to 75 (up) degrees; the model is drawn level
//   attachments  0 muzzle_l and 1 muzzle_r: before the left and the right box; 2 the tracking radar's horn; 3 the smoke behind the boxes
//   sequences    0 idle: the search radar turns (once in 4 seconds)   1 fire: the boxes kick back and settle   2 off: no power, the radar still,
//                the launchers drooped
//   skins        3 x side + stage, as every building (../lib.mjs): side 0 neutral, 1 Republic, 2 Insurrection; stage 0 intact, 1 damaged, 2 heavily
// Three textures: what is the same for every side (one a stage), the armour (one a side and stage), the lamps (one a side).
// Out: st_aatower.mdl in this folder; it goes into the game only when the owner has seen it.
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { K, lay, sample, paint } from "../../../sentrykit/build/bake.mjs";
import { glowPicture } from "../../../sentrykit/build/paints.mjs";
import { parts, BONES, PIVOT, BOX } from "./shape.mjs";
import { colourOf, SIDES } from "./paints.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url)), draft = process.argv.includes("--draft");
const S = K.solids, { sub, cross } = S, RAD = Math.PI / 180;
const all = parts(), NAMES = Object.keys(SIDES);
const hash = (s) => { let h = 2166136261; for (let i = 0; i < s.length; i++) h = Math.imul(h ^ s.charCodeAt(i), 16777619); return (h >>> 0).toString(16); };

/** The layout kept from an earlier run, null when there is none yet (read straight away: no look first, then use). */
const kept = (file) => { try { return JSON.parse(readFileSync(file, "utf8")); } catch (e) { if (e.code === "ENOENT") return null; throw e; } };
/** One set of parts on a picture of its own; the layout is slow to find and is kept beside the scripts while the shape stays. */
function pictured(tex, size) {
  const main = all.filter((p) => p.tex === tex), file = here(`layout_${tex}.json`);
  const key = hash(JSON.stringify(main.map((p) => [p.name, p.share, p.tris.flat(2).map((v) => Math.round(v * 1000))])));
  let layout = kept(file);
  if (layout?.key !== key) {
    const l = lay(main, { size, from: 8 });
    layout = { key, size, density: l.density, pieces: l.pieces.map(({ uv, primary }) => ({ uv: uv.map((t) => t.map((c) => c.map((v) => Math.round(v * 100) / 100))), primary })) };
    writeFileSync(file, JSON.stringify(layout));
  }
  const texels = sample(main, layout, { reach: 14, rays: draft ? 5 : 28, solid: all.filter((p) => p.tex !== tex).flatMap((p) => p.tris) });
  console.log(`${tex}: ${main.reduce((s, p) => s + p.tris.length, 0)} triangles, ${layout.density.toFixed(2)} texels a unit`);
  return { texels, tris: main.flatMap((q, n) => q.tris.map((t, i) => t.map((p, k) => ({ p, bone: BONES[q.bone].name, uv: layout.pieces[n].uv[i][k].map((v) => v / size) })))) };
}
const main = pictured("main", 512), team = pictured("team", 256);
const pic = (m, side, stage, name) => K.indexed(paint(m.texels, (t) => colourOf(t, SIDES[side], stage)), name);
const mains = [0, 1, 2].map((s) => pic(main, "neutral", s, `st_aatower${s || ""}.bmp`));
const teams = NAMES.map((side) => [0, 1, 2].map((s) => pic(team, side, s, `st_aatower_${side}${s || ""}.bmp`)));
const lamps = NAMES.map((side) => ({ ...K.indexed(glowPicture(SIDES[side]), `st_aatower_glow_${side}.bmp`), flags: 4 }));
const lampTris = all.filter((p) => p.tex === "lamp").flatMap((q) => {
  const f = q.tris.flat(), lo = [0, 1, 2].map((a) => Math.min(...f.map((p) => p[a]))), hi = [0, 1, 2].map((a) => Math.max(...f.map((p) => p[a])));
  return q.tris.map((t) => {
    const n = cross(sub(t[1], t[0]), sub(t[2], t[0])).map(Math.abs), k = n.indexOf(Math.max(...n)), [a, b] = [0, 1, 2].filter((i) => i !== k);
    return t.map((p) => ({ p, bone: BONES[q.bone].name, uv: [a, b].map((i) => 0.06 + (0.88 * (p[i] - lo[i])) / (hi[i] - lo[i] || 1)) }));
  });
});

const at = (i) => BONES[i].at, bones = BONES.map((b) => ({ name: b.name, parent: b.parent, pos: b.parent < 0 ? b.at : sub(b.at, at(b.parent)), rot: [0, 0, 0] }));
const frame = (ch = {}) => bones.map((b) => { const c = ch[b.name] ?? [0, 0, 0, 0, 0, 0]; return [...b.pos.map((v, k) => v + c[k]), ...c.slice(3).map((d) => d * RAD)]; });
const N = 49;
const sequences = [
  { name: "idle", fps: 12, loops: true, activity: 1, actweight: 1, frames: Array.from({ length: N }, (_, f) => frame({ radar: [0, 0, 0, 0, 0, (360 * f) / (N - 1)] })) },
  { name: "fire", fps: 30, loops: false, frames: Array.from({ length: 22 }, (_, f) => { const k = f === 0 ? 0 : f <= 2 ? f / 2 : Math.exp(-(f - 2) / 4) * Math.cos((f - 2) / 3.2); return frame({ launcher: [-3.2 * Math.max(0, k), 0, 0, 0, -2.2 * k, 0], head: [-0.4 * k, 0, 0, 0, -0.5 * k, 0], radar: [0, 0, 0, 0, 0, 5.5 * f] }); }) },
  { name: "off", fps: 1, loops: true, frames: [0, 1].map(() => frame({ launcher: [0, 0, 0, 0, 12, 0], radar: [0, 0, 0, 0, 0, 34] })) },
];
const box = (i) => { const f = all.filter((p) => p.bone === i).flatMap((p) => p.tris.flat()).map((p) => sub(p, at(i))); return { bone: BONES[i].name, group: 0, min: [0, 1, 2].map((a) => f.reduce((m, p) => Math.min(m, p[a]), 1e9)), max: [0, 1, 2].map((a) => f.reduce((m, p) => Math.max(m, p[a]), -1e9)) }; };
const rel = (i, p) => ({ bone: BONES[i].name, pos: sub(p, at(i)) });
const { MOTION } = K, name = "st_aatower.mdl";
const mdl = K.buildMdl({
  name, bones, sequences, hitboxes: [0, 1, 2, 3].map(box), quiet: true,
  bodyparts: [{ name: "body", models: [{ name: "st_aatower", meshes: [{ texture: mains[0], tris: main.tris }, { texture: teams[0][0], tris: team.tris }, { texture: lamps[0], tris: lampTris }] }] }],
  controllers: [
    { bone: "head", type: MOTION.ZR | MOTION.RLOOP, start: -180, end: 180, rest: 128, index: 0 },
    // up is a negative turn about y; given from +5 to -75 (end < start), so SetController turns the sign and takes the elevation in degrees, + up
    { bone: "launcher", type: MOTION.YR, start: 5, end: -75, rest: 16, index: 1 },
  ],
  attachments: [{ name: "muzzle_l", ...rel(2, [BOX.x1 + 8, BOX.y, PIVOT[2]]) }, { name: "muzzle_r", ...rel(2, [BOX.x1 + 8, -BOX.y, PIVOT[2]]) }, { name: "tracker", ...rel(1, [24, 0, 58.5]) }, { name: "backblast", ...rel(2, [BOX.x0 - 4, 0, PIVOT[2]]) }],
  skins: Array.from({ length: 8 }, (_, i) => i + 1).map((f) => { const side = Math.floor(f / 3), stage = f % 3; return { ...(stage ? { [mains[0].name]: mains[stage] } : {}), [teams[0][0].name]: teams[side][stage], ...(side ? { [lamps[0].name]: lamps[side] } : {}) }; }),
});
writeFileSync(here(name), mdl);
console.log(`${name}: ${all.reduce((s, p) => s + p.tris.length, 0)} triangles, ${mdl.length} bytes`);
for (const e of ["goldsrc", "xash"]) { const r = K.check(mdl, e, { name }); console.log(`  ${e}: ${r.errors.length} errors, ${r.warnings.length} warnings`); for (const l of [...r.errors, ...r.warnings]) console.log(`    ${l}`); }
