// The supply truck's .mdl files from what Blender made (../source/st_supply.obj and rig.json, ../work/*.png), with SMAK and the
// vehicles' library (../../lib/vehicle.mjs):
//
//   node supply.mjs          (node ../../run.mjs supply runs it as the "mdl" step, after Blender)
//
// Writes the 8-bit BMPs into ../source and, into export-weapons/strategy/ts/models/h9/strategy (or VEH_OUT):
//   st_supply.mdl         10 bones (root, hull, eight wheels), two bone controllers (steering), 11 attachments, two sequences, 10 skin
//                         families: skin = colour + 3 x damage, burnt 9. Bodyparts: 0 the truck (one submodel), 1 "load" (four: 0
//                         empty, 1 up to a third, 2 up to two thirds, 3 full), so pev->body is the load's number itself
//   st_supply_wreck.mdl   the burnt wreck, its crates on the ground; skins 0 burnt, 1..3 old in each colour
import { readFileSync, writeFileSync, existsSync } from "node:fs";
import { join } from "node:path";
import { vehicle } from "../../lib/vehicle.mjs";

const V = await vehicle("supply");
const { K, rig, frame } = V;
const { MOTION } = K;
V.writeTextures();

// the load's own pictures (the same in every colour and damage), and the net's: ropes in a square mesh, holes between
const pic = (png, name) => {
  if (existsSync(join(V.WORK, png))) {
    const t = K.indexed(K.rgbOf(K.unpng(readFileSync(join(V.WORK, png)))), name);
    writeFileSync(join(V.SRC, name), K.bmp(t));
    return t;
  }
  const t = K.unbmp(readFileSync(join(V.SRC, name)));
  return { name, width: t.width, height: t.height, pixels: t.pixels, palette: t.palette, flags: 0 };
};
const load = pic("load.png", "st_supply_load.bmp"), loadBurnt = pic("load_burnt.png", "st_supply_loadb.bmp");
const NET = 128, CELL = 16;
const netTexture = (name, k, under) => {
  const rgba = new Uint8Array(NET * NET * 4);
  for (let y = 0; y < NET; y++) for (let x = 0; x < NET; x++) {
    const a = (x % CELL) - CELL / 2 + 0.5, b = (y % CELL) - CELL / 2 + 0.5;
    const da = Math.abs(a), db = Math.abs(b), knot = da * da + db * db < 7.5;
    const on = da < 1.6 || db < 1.6 || knot;
    // a rope's twist, lighter in its middle; rags tied into some meshes
    const cell = (Math.floor(x / CELL) * 7 + Math.floor(y / CELL) * 13) % 11;
    const rag = cell === 3 && da < 6 && db < 7 && (x * 3 + y * 5) % 7 > 1;
    const t = 0.72 + 0.28 * (((x + y) % 4) / 3) + (knot ? 0.12 : 0);
    const c = rag ? [70, 74, 46] : [118, 104, 70];
    rgba.set([c[0] * t * k, c[1] * t * k, c[2] * t * k, on || rag ? 255 : 0], (y * NET + x) * 4);
  }
  return K.masked({ width: NET, height: NET, rgba }, name, under);
};
const net = netTexture("st_supply_net.bmp", 1, [60, 53, 36]), netBurnt = netTexture("st_supply_netb.bmp", 0.3, [18, 16, 11]);
for (const t of [net, netBurnt]) writeFileSync(join(V.SRC, t.name), K.bmp(t));
// seen from both sides (the hem hangs free): each triangle twice, the second turned round
const netTris = rig.net.flatMap((t) => {
  const c = t.map((q) => ({ p: q.p, uv: q.uv, n: q.n, bone: "hull" }));
  return [c, [c[0], c[2], c[1]].map((q) => ({ ...q, n: q.n.map((v) => -v * 0.4 + (0)) }))];
});

const WHEELS = V.BONES.filter((b) => b.name.startsWith("wheel_")).map((b) => b.name);
const spin = (deg) => Object.fromEntries(WHEELS.map((w) => [w, [0, 0, 0, 0, deg, 0]]));
const SEQS = [];
{
  // 0 idle: the big engine turning over, the body shaking on its springs; a loop
  const F = 31;
  SEQS.push({
    name: "idle", fps: 15, loops: true, activity: 1, actweight: 1,
    frames: Array.from({ length: F }, (_, f) => {
      const t = (f / (F - 1)) * 2 * Math.PI;
      return frame({ hull: [0, 0, 0.18 * Math.sin(4 * t), 0.12 * Math.sin(2 * t), 0.05 * Math.sin(4 * t + 1), 0] });
    }),
  });
  // 1 drive: every wheel one turn (155 units round; + forward), the body rolling slowly and heavily, the two axle pairs over the bumps
  // one after the other. At framerate 1 that is 77 units a second: the code sets pev->framerate = speed / 77
  const D = 31;
  SEQS.push({
    name: "drive", fps: 15, loops: true, activity: 0,
    frames: Array.from({ length: D }, (_, f) => {
      const t = (f / (D - 1)) * 2 * Math.PI;
      const w = spin((f / (D - 1)) * 360);
      for (const n of WHEELS) w[n] = [0, 0, 0.35 + 0.35 * Math.sin(2 * t + 1.4 * +n.at(-1) + (n.includes("_r") ? 1.1 : 0)), 0, w[n][4], 0];
      return frame({ ...w, hull: [0, 0, 0.5 * Math.sin(2 * t), 0.8 * Math.sin(t + 0.4), 0.45 * Math.sin(2 * t + 1.1), 0] });
    }),
  });
}
// 2 and 3, as on the command truck: the steering, -30..30 (+ left), both set to the same value: 2 the left wheels, 3 the right ones.
// The second axle hangs on the same two and turns 0.6 as far
export const CONTROLLERS = [
  { bone: "wheel_l1", type: MOTION.ZR, start: -30, end: 30, rest: 128, index: 2 },
  { bone: "wheel_r1", type: MOTION.ZR, start: -30, end: 30, rest: 128, index: 3 },
  { bone: "wheel_l2", type: MOTION.ZR, start: -18, end: 18, rest: 128, index: 2 },
  { bone: "wheel_r2", type: MOTION.ZR, start: -18, end: 18, rest: 128, index: 3 },
];
const upTo = (k) => (name) => { const m = /__load(\d)_/.exec(name); return !!m && +m[1] <= k; };
V.model({
  sequences: SEQS, controllers: CONTROLLERS, burnt: { [load.name]: loadBurnt, [net.name]: netBurnt }, second: load,
  extraBodyparts: [{ name: "load", models: [
    { name: "load_empty", keep: () => false, texture: load },
    { name: "load_third", keep: upTo(1), texture: load },
    { name: "load_two_thirds", keep: upTo(2), texture: load },
    { name: "load_full", keep: upTo(3), texture: load, more: [{ texture: net, tris: netTris }] },
  ] }],
});

// the wreck: down on its burst tyres at the back right, nose turned, one front wheel hanging out
V.wreck({
  second: loadBurnt,
  pose: frame({ hull: [0, 0, -4.5, -2.6, -1.8, 1.5], wheel_r3: [0, 0, -3, 0, 40, 0], wheel_r4: [0, -2, -1.5, -7, 70, 0], wheel_l1: [0, 2, 0, 6, 0, 24], wheel_r1: [0, 0, 0, 0, 0, 20] }),
  attachments: [
    { name: "smoke_cab", bone: "hull", at: [140, 0, 142] },
    { name: "smoke_engine", bone: "hull", at: [80, -20, 90] },
    { name: "fire_bed", bone: "hull", at: [-70, 0, 80] },
  ],
});
