// st_atgun.mdl (HAVOC 9 Strategy): the Anti-Tank Gun, four bones, built with SMAK as the MG Tower:   node models.mjs [--draft]
//
//   bones        base, turret (turns about z: the floor, the shield, the seat, and the man the game draws), gun (tilts about y), barrel (slides
//                back in the cradle: the sequence "fire")
//   controllers  as st_build.sma sets the MG Tower's: 0 the yaw, byte 0..255 = 0..360 degrees, + to the left; 1 the pitch, byte 0..255 = -60..60,
//                + up. It is free from 20 down to 25 up
//   attachments  0 the muzzle, on the barrel; 1 the breech, where the spent case comes out
//   sequences    0 idle   1 fire: the barrel kicks back and runs out again (1.1 seconds)
//   skins        3 x side + stage, as every building (../lib.mjs): side 0 neutral, 1 blue, 2 red, and 3 yellow, 4 green
//   rig.json     where he sits and holds (hip, foot, eye in the turret's space, grips and muzzle in the gun's), as the vehicles' crew_points
// Out: st_atgun.mdl and rig.json in this folder; it goes into the game only when the owner has seen it.
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { K, lay, sample, paint } from "../../../sentrykit/build/bake.mjs";
import { glowPicture } from "../../../sentrykit/build/paints.mjs";
import { parts, rig, BONES, MUZZLE, BORE, RECOIL } from "./shape.mjs";
import { colourOf, SIDES } from "./paints.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url)), draft = process.argv.includes("--draft");
const S = K.solids, { sub, cross } = S;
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
const mains = [0, 1, 2].map((s) => pic(main, "neutral", s, `st_atgun${s || ""}.bmp`));
const teams = NAMES.map((side) => [0, 1, 2].map((s) => pic(team, side, s, `st_atgun_${side}${s || ""}.bmp`)));
const lamps = NAMES.map((side) => ({ ...K.indexed(glowPicture(SIDES[side]), `st_atgun_glow_${side}.bmp`), flags: 4 }));
const lampTris = all.filter((p) => p.tex === "lamp").flatMap((q) => {
  const f = q.tris.flat(), lo = [0, 1, 2].map((a) => Math.min(...f.map((p) => p[a]))), hi = [0, 1, 2].map((a) => Math.max(...f.map((p) => p[a])));
  return q.tris.map((t) => {
    const n = cross(sub(t[1], t[0]), sub(t[2], t[0])).map(Math.abs), k = n.indexOf(Math.max(...n)), [a, b] = [0, 1, 2].filter((i) => i !== k);
    return t.map((p) => ({ p, bone: BONES[q.bone].name, uv: [a, b].map((i) => 0.06 + (0.88 * (p[i] - lo[i])) / (hi[i] - lo[i] || 1)) }));
  });
});

const at = (i) => BONES[i].at, bones = BONES.map((b) => ({ name: b.name, parent: b.parent, pos: b.parent < 0 ? b.at : sub(b.at, at(b.parent)), rot: [0, 0, 0] }));
const frame = (back = 0) => bones.map((b) => [b.pos[0] - (b.name === "barrel" ? back : 0), b.pos[1], b.pos[2], 0, 0, 0]);
const kick = Array.from({ length: 34 }, (_, f) => frame(f === 0 ? 0 : f <= 2 ? (RECOIL * f) / 2 : RECOIL * (1 - Math.min(1, (f - 2) / 30) ** 1.6)));
const box = (i, names = /./) => { const f = all.filter((p) => p.bone === i && names.test(p.name)).flatMap((p) => p.tris.flat()).map((p) => sub(p, at(i))); return { bone: BONES[i].name, group: 0, min: [0, 1, 2].map((a) => f.reduce((m, p) => Math.min(m, p[a]), 1e9)), max: [0, 1, 2].map((a) => f.reduce((m, p) => Math.max(m, p[a]), -1e9)) }; };
// What a shot meets. The turning part is several boxes, so that its gunner behind the shield is not inside one of them: mp.dll's h9_tower_man is
// what can be hit of him (h9_towerman.cpp), from the side, from behind and through the slit.
const HITBOXES = [[0], [1, /^(edge|floor|collar)$/], [1, /^(wing|slotedge|lip|lowplate)$/], [1, /^visor$/], [1, /^(pedestal|yokefoot|cheek|trunnion)$/], [1, /^seatback/], [1, /^(rack|case|shell)/], [2, /^(cradle|recoilcyl)/], [3]];
const rel = (i, p) => ({ bone: BONES[i].name, pos: sub(p, at(i)) });
const { MOTION } = K, name = "st_atgun.mdl";
const mdl = K.buildMdl({
  name, bones, sequences: [{ name: "idle", fps: 1, loops: true, activity: 1, actweight: 1, frames: [frame(), frame()] }, { name: "fire", fps: 30, loops: false, frames: kick }], hitboxes: HITBOXES.map(([i, names]) => box(i, names)), quiet: true,
  bodyparts: [{ name: "body", models: [{ name: "st_atgun", meshes: [{ texture: mains[0], tris: main.tris }, { texture: teams[0][0], tris: team.tris }, { texture: lamps[0], tris: lampTris }] }] }],
  controllers: [
    { bone: "turret", type: MOTION.ZR | MOTION.RLOOP, start: 0, end: 360, rest: 0, index: 0 },
    // up is a negative turn about y: byte 0 is +60 about y (60 down), byte 255 -60 (60 up)
    { bone: "gun", type: MOTION.YR, start: 60, end: -60, rest: 128, index: 1 },
  ],
  attachments: [{ name: "muzzle", ...rel(3, [MUZZLE, 0, BORE]) }, { name: "breech", ...rel(2, [-23, 0, BORE]) }],
  skins: Array.from({ length: 3 * NAMES.length - 1 }, (_, i) => i + 1).map((f) => { const side = Math.floor(f / 3), stage = f % 3; return { ...(stage ? { [mains[0].name]: mains[stage] } : {}), [teams[0][0].name]: teams[side][stage], ...(side ? { [lamps[0].name]: lamps[side] } : {}) }; }),
});
writeFileSync(here(`${name}`), mdl);
writeFileSync(here("rig.json"), JSON.stringify(rig(), null, 1));
console.log(`${name}: ${all.reduce((s, p) => s + p.tris.length, 0)} triangles, ${mdl.length} bytes`);
for (const e of ["goldsrc", "xash"]) { const r = K.check(mdl, e, { name }); console.log(`  ${e}: ${r.errors.length} errors, ${r.warnings.length} warnings`); for (const l of [...r.errors, ...r.warnings]) console.log(`    ${l}`); }
