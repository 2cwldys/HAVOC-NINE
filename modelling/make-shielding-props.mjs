// The world models of combat shielding (ARP_H9Shielding, docs\ARP_SHIELDING.txt), made with SMAK after the items' pictures in arpicons\arpicons_art.py: a belt
// emitter that lies on its back, a lens lit in the kind's colour and a lit cell for each step of strength.
//   w_shield_yellow.mdl, w_shield_green.mdl, w_shield_blue.mdl, w_shield_violet.mdl (made of Voidstone: four cells)
// The origin is on the floor, in the middle: a dropped item's origin comes to rest on the floor itself (configs\arp\itemmodels.ini names them).
// One bone, one idle sequence, textures inside.
//
//   node modelling/make-shielding-props.mjs [output folder, default H9ApolloRP/base/models/arp] [--look <folder>]     (needs the smak folder beside modelling)
//
// --look also writes w_shield_look.png there: the four from two sides.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, workshop } from "../smak/src/index.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const args = process.argv.slice(2);
const looks = args.indexOf("--look");
const LOOK = looks < 0 ? "" : args.splice(looks, 2)[1];
const OUT = args[0] ?? join(HERE, "..", "H9ApolloRP", "base", "models", "arp");
mkdirSync(OUT, { recursive: true });
const { fbm, bell, mix, step, times } = workshop;

const rgb = (r, g, b) => [r / 255, g / 255, b / 255];
const CASE = rgb(62, 62, 78), STEEL = rgb(176, 178, 194), DARK = rgb(30, 28, 38), WEB = rgb(58, 54, 60);
const KINDS = [
  { name: "w_shield_yellow", colour: rgb(246, 200, 60), hot: rgb(255, 246, 200), cells: 1 },
  { name: "w_shield_green", colour: rgb(60, 214, 100), hot: rgb(220, 255, 226), cells: 2 },
  { name: "w_shield_blue", colour: rgb(64, 140, 255), hot: rgb(214, 234, 255), cells: 3 },
  { name: "w_shield_violet", colour: rgb(170, 70, 255), hot: rgb(236, 214, 255), cells: 4 },
];

const ring = (n, r, turn = 0) => Array.from({ length: n }, (_, k) => [r * Math.cos(((k + turn) / n) * 2 * Math.PI), r * Math.sin(((k + turn) / n) * 2 * Math.PI)]);
const box = (x, y, cut) => [[x - cut, -y], [x, -y + cut], [x, y - cut], [x - cut, y], [-x + cut, y], [-x, y - cut], [-x, -y + cut], [-x + cut, -y]];

/** Rings of one outline from the foot up, [[height, scale], ...], moved to `at`; the top closed. `pixel(x, y, height share, along)` is a place's texture pixel. */
function tower(mesh, outline, rings, at, pixel) {
  const n = outline.length, low = rings[0][0], high = rings.at(-1)[0];
  const V = (r, i, top) => {
    const [z, k] = rings[r], [x, y] = outline[i % n];
    return mesh.V([at[0] + x * k, at[1] + y * k, z], pixel(x * k, y * k, top ? 2 : (z - low) / (high - low || 1), i / n));
  };
  for (let r = 0; r + 1 < rings.length; r++)
    for (let i = 0; i < n; i++) mesh.quad(V(r, i), V(r, i + 1), V(r + 1, i + 1), V(r + 1, i), [at[0], at[1], (rings[r][0] + rings[r + 1][0]) / 2 - 0.05]);
  const last = rings.length - 1;
  for (let i = 1; i + 1 < n; i++) mesh.tri(V(last, 0, true), V(last, i, true), V(last, i + 1, true), [at[0], at[1], low - 10]);
}

function emitter({ name, colour, hot, cells }) {
  const body = workshop.sheet(128, 128, CASE), solid = workshop.shape(128, 128);
  const FACE = { x: 0, y: 0, w: 88, h: 88 }, WALL = { x: 0, y: 90, w: 128, h: 18 }, METAL = { x: 0, y: 110, w: 62, h: 18 }, STRAP = { x: 64, y: 110, w: 64, h: 18 };
  const worn = (u, v, seed, more) => step(0.74, 0.9, fbm(u / 5, v / 5, seed) + more);
  body.zone(FACE, (u, v) => {
    const x = Math.abs(u - 44) / 44, y = Math.abs(v - 44) / 44, rim = Math.max(x, y);
    let c = times(CASE, 0.92 + 0.22 * fbm(u / 16, v / 16, 3));
    if (Math.abs(x - 0.8) < 0.025 || Math.abs(y - 0.8) < 0.025) c = times(c, 0.55);
    if (Math.hypot(x - 0.86, y - 0.86) < 0.07) c = times(STEEL, 0.8);
    return mix(c, times(STEEL, 0.75), 0.75 * worn(u, v, 9, 0.35 * bell(rim - 0.97, 0.06)));
  }, 0);
  body.zone(WALL, (u, v) => mix(times(CASE, 0.98 - 0.4 * (v / 18) - 0.5 * bell(v - 9, 1)), times(STEEL, 0.7), 0.6 * worn(u, v, 21, 0.3 * bell(v - 1, 2))), 0);
  body.zone(METAL, (u, v) => times(STEEL, 0.55 + 0.45 * bell(v - 5, 4) + 0.08 * Math.sin(u)), 0);
  body.zone(STRAP, (u, v) => times(WEB, (v < 2 || v > 15 ? 0.7 : 1) * (0.8 + 0.2 * ((u + v) % 3 < 1)) + 0.12 * fbm(u / 6, v / 6, 5)), 0);

  const light = workshop.sheet(64, 64, DARK), lit = workshop.shape(64, 64);
  const LENS = { x: 0, y: 0, w: 44, h: 44 }, ON = { x: 46, y: 0, w: 16, h: 16 }, OFF = { x: 46, y: 20, w: 16, h: 16 };
  light.zone(LENS, (u, v) => {
    const r = Math.hypot(u - 22, v - 22) / 22, a = Math.atan2(v - 22, u - 22);
    const web = Math.max(bell(Math.cos(a * 3), 0.08) * step(0.3, 0.5, r), bell(r - 0.55, 0.05)); // the field's cells, under the glass
    const c = mix(mix(times(colour, 0.55), colour, 1 - r), hot, Math.min(1, 0.9 * bell(r, 0.3) + 0.5 * web));
    return mix(c, [1, 1, 1], 0.7 * bell(Math.hypot(u - 15, v - 13), 3.4));
  }, 0);
  light.zone(ON, (u, v) => mix(colour, hot, bell(Math.hypot(u - 8, v - 8), 5)), 0);
  light.zone(OFF, () => times(DARK, 0.7), 0);

  const wall = (along, high) => [WALL.x + 1 + along * 126, WALL.y + 1 + (1 - Math.min(1, high)) * 16];
  const metal = (x, y, high, along) => [METAL.x + 1 + along * 60, METAL.y + 1 + (1 - Math.min(1, high)) * 15];
  // the belt to both sides, then the case on it
  for (const s of [-1, 1]) tower(solid, box(1.9, 2.6, 0.3), [[0.02, 1], [0.7, 1], [0.85, 0.92]], [0, s * 7.4], (x, y) => [STRAP.x + 32 + y * 10, STRAP.y + 9 + x * 4]);
  for (const s of [-1, 1]) tower(solid, box(2.5, 0.55, 0.2), [[0.02, 1], [1.2, 1], [1.4, 0.9]], [0, s * 5.6], metal);
  tower(solid, box(5.2, 5, 1.1), [[0.02, 0.94], [0.5, 1], [2.3, 1], [2.9, 0.9]], [0, 0], (x, y, high, along) => (high > 1 || high === 1 ? [FACE.x + 44 + y * 8.6, FACE.y + 44 - x * 8.2] : wall(along, high)));
  // the collar and the lens in it
  tower(solid, ring(14, 3.3), [[2.85, 1], [3.6, 0.96], [3.75, 0.82]], [0.9, 0], metal);
  tower(lit, ring(14, 2.65), [[3.7, 1], [4.3, 0.86], [4.75, 0.56], [4.92, 0.2]], [0.9, 0], (x, y) => [LENS.x + 22 + y * 8, LENS.y + 22 - x * 8]);
  for (let k = 0; k < 3; k++) {
    const zone = k < cells ? ON : OFF;
    tower(lit, box(0.5, 0.85, 0.15), [[2.85, 1], [3.15, 0.9]], [-3.55, 2.3 - k * 2.3], (x, y) => [zone.x + 8 + y * 7, zone.y + 8 - x * 10]);
  }
  return { name, meshes: [{ mesh: solid, canvas: body, flags: 0 }, { mesh: lit, canvas: light, flags: 4 }] }; // 4: drawn at full light in the dark
}

const shots = [];
for (const kind of KINDS) {
  const { name, meshes } = emitter(kind);
  const mdl = buildMdl({
    name: `${name}.mdl`,
    bodyparts: [{ name: "body", models: [{ name, meshes: meshes.map(({ mesh, canvas, flags }, i) => ({ tris: mesh.tris.map((t) => t.map((p) => ({ ...p }))), texture: { ...indexed(canvas.image(), `${name}${i ? "_lit" : ""}.bmp`), ...(flags ? { flags } : {}) } })) }] }],
    smooth: 34,
  });
  const report = check(mdl, "goldsrc");
  for (const line of [...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(name, line);
  if (report.errors.length) process.exit(1);
  writeFileSync(join(OUT, `${name}.mdl`), mdl);
  console.log(`${join(OUT, `${name}.mdl`)} (${mdl.length} bytes, ${meshes.reduce((s, m) => s + m.mesh.tris.length, 0)} triangles)`);
  if (LOOK) shots.push(render(mdl, { width: 420, height: 330, yaw: 205, pitch: 42 }), render(mdl, { width: 420, height: 330, yaw: 40, pitch: 20 }));
}
if (LOOK) {
  mkdirSync(LOOK, { recursive: true });
  const order = [0, 2, 4, 6, 1, 3, 5, 7].map((i) => shots[i]);
  const views = tile(order, 4, ["YELLOW", "GREEN", "BLUE", "VIOLET", "", "", "", ""]);
  writeFileSync(join(LOOK, "w_shield_look.png"), png(views.width, views.height, views.rgba));
}
