// st_heli.mdl and st_heli_wreck.mdl (HAVOC 9 Strategy): the helicopter's STAND-IN, made by SMAK alone from boxes, for M4's flight
// spike (docs/STRATEGY.txt 8.11). Our own shape; nothing is copied. The art comes later, on the vehicles' library (..\README.txt):
// this file only has to be the right size, wear the sides' colours and turn its rotors.
//
//   node build/heli.mjs [--previews <folder>]
//
// Model space: x ahead, y left, z up; the origin under the skids at the middle (where reTS holds it). Bones: 0 root, 1 hull,
// 2 rotor (0, 0, 136: the hub; spins about z), 3 tailrotor (-250, 9, 118; spins about y). Sequences: 0 idle (rotors still),
// 1 spin (a half turn of the main rotor, 6 frames at 60 a second: reTS plays it at the rotor's speed, framerate 0..1).
// Skins, as every vehicle's: colour + 3 x damage (colour 0 neutral, 1 MSR, 2 Insurrection), 9 burnt. The wreck: skin 0 burnt.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { K, S, block, bar, trisOf, OUT } from "../../../build/lib.mjs";
const { buildMdl, indexed, check, render, tile, png } = K;

const HUB = [0, 0, 136], TAIL = [-250, 9, 118];
const BONES = [
  { name: "root", parent: -1, pos: [0, 0, 0], rot: [0, 0, 0] },
  { name: "hull", parent: 0, pos: [0, 0, 0], rot: [0, 0, 0] },
  { name: "rotor", parent: 1, pos: HUB, rot: [0, 0, 0] },
  { name: "tailrotor", parent: 1, pos: TAIL, rot: [0, 0, 0] },
];
const on = (bone, solids) => trisOf(solids).map((t) => t.map((c) => ({ p: c.p, uv: [0.5, 0.5], bone })));

// a flat swatch: the stand-in's whole paint is one colour a part, shaded by the engine's light
const swatch = (name, c, flags = 0) => {
  const rgb = new Uint8Array(8 * 8 * 3);
  for (let i = 0; i < 64; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = Math.round(Math.max(0, Math.min(1, c[k])) * 255);
  return { ...indexed({ width: 8, height: 8, rgb }, name), flags };
};
const PAINT = [[0.42, 0.44, 0.36], [0.16, 0.3, 0.56], [0.56, 0.16, 0.12]]; // neutral, MSR, Insurrection
const dim = (c, k) => c.map((v) => v * k);
const bodyOf = (p) => (p === 9 ? [0.09, 0.08, 0.07] : dim(PAINT[p % 3], [1, 0.72, 0.5][Math.floor(p / 3)]));

function parts(wreck) {
  const body = [
    block(-70, 110, -38, 38, 14, 96, { bevel: 8 }),  // the cabin
    block(110, 150, -27, 27, 22, 62, { bevel: 8 }),  // the nose
    block(-60, 40, -24, 24, 96, 118, { bevel: 6 }),  // the engine housing
    bar([-70, 0, 80], [-256, 0, 96], 20, 20),        // the boom
    block(-264, -234, -3, 3, 84, 152),               // the fin
    block(-216, -194, -40, 40, 90, 94),              // the tailplane
  ];
  const trim = [
    bar([-60, 42, 3], [96, 42, 3], 6, 6), bar([-60, -42, 3], [96, -42, 3], 6, 6), // the skids
    bar([-40, 42, 4], [-40, 30, 16], 4, 4), bar([60, 42, 4], [60, 30, 16], 4, 4),
    bar([-40, -42, 4], [-40, -30, 16], 4, 4), bar([60, -42, 4], [60, -30, 16], 4, 4),
    block(-7, 7, -7, 7, 118, 134),                   // the mast
  ];
  const glass = [block(104, 141, -29, 29, 62, 90, { bevel: 10 }), block(40, 100, -39, 39, 56, 88), block(-50, 20, -39, 39, 56, 88)];
  const rotor = wreck ? [] : [bar([-230, 0, 136], [230, 0, 136], 16, 2.5), bar([0, -230, 136], [0, 230, 136], 16, 2.5), block(-10, 10, -10, 10, 132, 140)];
  const tail = wreck ? [] : [bar([-250, 9, 84], [-250, 9, 152], 2, 9), bar([-284, 9, 118], [-216, 9, 118], 2, 9)];
  return { body, trim, glass, rotor, tail };
}

function make(wreck) {
  const name = wreck ? "st_heli_wreck" : "st_heli";
  const P = parts(wreck);
  const tex = {
    body: swatch(`${name}_body.bmp`, bodyOf(wreck ? 9 : 0)),
    trim: swatch(`${name}_trim.bmp`, wreck ? [0.06, 0.06, 0.06] : [0.12, 0.12, 0.13]),
    glass: swatch(`${name}_glass.bmp`, wreck ? [0.03, 0.03, 0.03] : [0.1, 0.17, 0.22]),
    rotor: swatch(`${name}_rotor.bmp`, [0.07, 0.07, 0.08]),
  };
  const meshes = [
    { texture: tex.body, tris: on("hull", P.body) },
    { texture: tex.trim, tris: on("hull", P.trim) },
    { texture: tex.glass, tris: on("hull", P.glass) },
    { texture: tex.rotor, tris: [...on("rotor", P.rotor), ...on("tailrotor", P.tail)] },
  ].filter((m) => m.tris.length);
  const rest = BONES.map((b) => [...b.pos, 0, 0, 0]);
  const turned = (deg) => rest.map((v, i) => (i === 2 ? [v[0], v[1], v[2], 0, 0, (deg * Math.PI) / 180] : i === 3 ? [v[0], v[1], v[2], 0, (deg * 2 * Math.PI) / 180, 0] : [...v]));
  const sequences = wreck
    ? [{ name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [rest, rest] }]
    : [
        { name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [rest, rest] },
        // a half turn (the two blades of each pair are alike), the last frame the first again
        { name: "spin", fps: 60, loops: true, frames: [0, 30, 60, 90, 120, 150, 180].map(turned) },
      ];
  const skins = wreck ? undefined : Array.from({ length: 9 }, (_, i) => ({ [tex.body.name]: swatch(`st_heli_body_${i + 1}.bmp`, bodyOf(i + 1)) }));
  const mdl = buildMdl({ name: `${name}.mdl`, bones: BONES, bodyparts: [{ name: "body", models: [{ name, meshes }] }], sequences, skins, smooth: 40, quiet: true });
  const r = check(mdl, "goldsrc", { name: `${name}.mdl`, kind: "vehicles" });
  mkdirSync(OUT, { recursive: true });
  writeFileSync(join(OUT, `${name}.mdl`), mdl);
  console.log(`${name}.mdl: ${meshes.reduce((s, m) => s + m.tris.length, 0)} triangles, ${mdl.length} bytes`);
  for (const w of r.warnings) console.log(`  WARN: ${w}`);
  for (const e of r.errors) console.log(`  ERROR: ${e}`);
  if (r.errors.length) process.exitCode = 1;
  return mdl;
}

const heli = make(false), wreck = make(true);
const at = process.argv.indexOf("--previews");
if (at > 0) {
  const DIR = process.argv[at + 1];
  mkdirSync(DIR, { recursive: true });
  const save = (file, img) => { const p = join(DIR, file); writeFileSync(p, png(img.width, img.height, img.rgba)); console.log(p); }; // prettier-ignore
  const BG = [104, 100, 96];
  const shot = (mdl, o) => render(mdl, { width: 640, height: 440, background: BG, ...o });
  save("st_heli_views.png", tile([shot(heli, { yaw: 35, pitch: 16, skin: 1, seq: 1 }), shot(heli, { view: "side", skin: 1 }), shot(heli, { view: "front", skin: 2 }), shot(heli, { yaw: 30, pitch: 60, skin: 2, seq: 1 })], 2,
    ["skin 1 (MSR), rotor turning", "skin 1, side", "skin 2 (Insurrection), front", "skin 2, from above"]));
  save("st_heli_skins.png", tile([0, 1, 2, 3, 4, 5, 6, 7, 8, 9].map((skin) => shot(heli, { yaw: 35, pitch: 16, skin, width: 420, height: 300 })).concat([shot(wreck, { yaw: 35, pitch: 16, width: 420, height: 300 })]), 4,
    [0, 1, 2, 3, 4, 5, 6, 7, 8, 9].map((s) => `skin ${s}`).concat(["the wreck"])));
}
