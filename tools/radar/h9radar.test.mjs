// The radar maker without a game: a small map made here (version 30 and BSP2, and a .map), read, drawn and checked against the client's
// transform, so a change that moves the picture by a pixel or flips it fails here first.
//
//   node --test tools/radar/h9radar.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import {
  readBsp, parseMap, brushPolygons, planeFromPoints, mapTexVecs, overviewUV, overviewText, readOverviewText, playBounds, makeOverview,
  decodeSprite, encodeSprite, quantize, encodePng, entityShown, skipTexture, waterTexture, BSP2_VERSION, DARK,
} from "./h9radar.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));

/** A compiled map of flat quads facing up: { x0, y0, x1, y1, z, tex, model }; textures [{ name, rgb }]; entities text. */
function makeBsp({ bsp2 = false, quads, textures, entities }) {
  const planes = [], verts = [], edges = [], surfedges = [], faces = [], texinfo = [];
  const models = [[], []];
  for (const q of quads) {
    const v0 = verts.length / 3;
    verts.push(q.x0, q.y0, q.z, q.x1, q.y0, q.z, q.x1, q.y1, q.z, q.x0, q.y1, q.z); // counter-clockwise seen from above
    const e0 = edges.length / 2 + 1; // edge 0 is never used
    for (let k = 0; k < 4; k++) { edges.push(v0 + k, v0 + ((k + 1) % 4)); }
    const se = surfedges.length;
    for (let k = 0; k < 4; k++) surfedges.push(e0 + k);
    planes.push(0, 0, 1, q.z);
    faces.push({ plane: planes.length / 4 - 1, first: se, num: 4, texinfo: q.tex });
    models[q.model ?? 0].push(faces.length - 1);
  }
  for (let t = 0; t < textures.length; t++) texinfo.push([1, 0, 0, 0, 0, -1, 0, 0, t, 0]);
  // the faces in model order: model 0's, then model 1's
  const order = [...models[0], ...models[1]];
  const f32 = (arr) => { const b = Buffer.alloc(arr.length * 4); arr.forEach((v, i) => b.writeFloatLE(v, i * 4)); return b; };
  const i32 = (arr) => { const b = Buffer.alloc(arr.length * 4); arr.forEach((v, i) => b.writeInt32LE(v, i * 4)); return b; };
  const L = [];
  L[0] = Buffer.from(entities + "\0", "latin1");
  const pl = Buffer.alloc((planes.length / 4) * 20);
  for (let i = 0; i < planes.length / 4; i++) { for (let k = 0; k < 4; k++) pl.writeFloatLE(planes[i * 4 + k], i * 20 + k * 4); pl.writeInt32LE(2, i * 20 + 16); }
  L[1] = pl;
  // textures: each 16 x 16 of palette index 0, whose colour is the texture's
  const mips = textures.map((t) => {
    const b = Buffer.alloc(40 + 256 + 64 + 16 + 4 + 2 + 768 + 2);
    b.write(t.name, 0, "latin1"); b.writeUInt32LE(16, 16); b.writeUInt32LE(16, 20);
    [40, 296, 360, 376].forEach((o, k) => b.writeUInt32LE(o, 24 + k * 4));
    b.writeInt16LE(256, 380); b[382] = t.rgb[0]; b[383] = t.rgb[1]; b[384] = t.rgb[2];
    return b;
  });
  const dir = Buffer.alloc(4 + 4 * mips.length);
  dir.writeInt32LE(mips.length, 0);
  let at = dir.length;
  mips.forEach((m, i) => { dir.writeInt32LE(at, 4 + i * 4); at += m.length; });
  L[2] = Buffer.concat([dir, ...mips]);
  L[3] = f32(verts);
  L[4] = Buffer.alloc(0); L[5] = Buffer.alloc(0);
  L[6] = Buffer.concat(texinfo.map((t) => { const b = Buffer.alloc(40); for (let k = 0; k < 8; k++) b.writeFloatLE(t[k], k * 4); b.writeInt32LE(t[8], 32); return b; }));
  L[7] = Buffer.concat(order.map((fi) => {
    const f = faces[fi], b = Buffer.alloc(bsp2 ? 28 : 20);
    if (bsp2) { b.writeInt32LE(f.plane, 0); b.writeInt32LE(0, 4); b.writeInt32LE(f.first, 8); b.writeInt32LE(f.num, 12); b.writeInt32LE(f.texinfo, 16); b.fill(255, 20, 24); b.writeInt32LE(-1, 24); }
    else { b.writeUInt16LE(f.plane, 0); b.writeInt16LE(0, 2); b.writeInt32LE(f.first, 4); b.writeInt16LE(f.num, 8); b.writeInt16LE(f.texinfo, 10); b.fill(255, 12, 16); b.writeInt32LE(-1, 16); }
    return b;
  }));
  L[8] = Buffer.alloc(0); L[9] = Buffer.alloc(0); L[10] = Buffer.alloc(0); L[11] = Buffer.alloc(0);
  const ed = Buffer.alloc((edges.length / 2 + 1) * (bsp2 ? 8 : 4));
  for (let i = 0; i < edges.length / 2; i++) for (let k = 0; k < 2; k++) { if (bsp2) ed.writeUInt32LE(edges[i * 2 + k], (i + 1) * 8 + k * 4); else ed.writeUInt16LE(edges[i * 2 + k], (i + 1) * 4 + k * 2); }
  L[12] = ed;
  L[13] = i32(surfedges);
  const mdl = (first, num) => { const b = Buffer.alloc(64); b.writeInt32LE(first, 56); b.writeInt32LE(num, 60); return b; };
  L[14] = Buffer.concat([mdl(0, models[0].length), mdl(models[0].length, models[1].length)]);
  const head = Buffer.alloc(4 + 15 * 8);
  head.writeInt32LE(bsp2 ? BSP2_VERSION : 30, 0);
  let ofs = head.length;
  L.forEach((l, i) => { head.writeInt32LE(ofs, 4 + i * 8); head.writeInt32LE(l.length, 8 + i * 8); ofs += l.length; });
  return Buffer.concat([head, ...L]);
}

const TEXTURES = [{ name: "ground", rgb: [200, 40, 40] }, { name: "roof", rgb: [40, 60, 220] }, { name: "sky", rgb: [0, 255, 0] }, { name: "aaatrigger", rgb: [255, 0, 255] }];
const QUADS = [
  { x0: 1000, y0: 2000, x1: 3048, y1: 4048, z: 0, tex: 0 }, // the ground, off the world's origin
  { x0: 2048, y0: 3200, x1: 2560, y1: 3712, z: 128, tex: 1 }, // a roof in its north-east part
  { x0: 1000, y0: 2000, x1: 3048, y1: 4048, z: 512, tex: 2 }, // sky above everything: left out
  { x0: 1200, y0: 2200, x1: 1600, y1: 2600, z: 64, tex: 3, model: 1 }, // a trigger: left out
];
const ENTS = '{\n"classname" "worldspawn"\n"wad" "nothere.wad"\n}\n{\n"classname" "trigger_once"\n"model" "*1"\n}\n';

function scratch() { return fs.mkdtempSync(path.join(HERE, ".test-")); }
const pixel = (spr, u, v) => { const x = Math.floor(u * spr.w), y = Math.floor(v * spr.h), o = (y * spr.w + x) * 3; return [spr.rgb[o], spr.rgb[o + 1], spr.rgb[o + 2]]; };
const reddish = (c) => c[0] > c[1] * 1.6 && c[0] > c[2] * 1.6;
const bluish = (c) => c[2] > c[0] * 1.6 && c[2] > c[1];

for (const bsp2 of [false, true]) {
  test(`a ${bsp2 ? "BSP2" : "version 30"} map is read, drawn where the client's transform puts it, north up`, () => {
    const buf = makeBsp({ bsp2, quads: QUADS, textures: TEXTURES, entities: ENTS });
    const bsp = readBsp(buf);
    assert.equal(bsp.format, bsp2 ? "BSP2" : "v30");
    assert.equal(bsp.faces.length, 4);
    assert.equal(bsp.textures[1].name, "roof");
    assert.equal(bsp.entities[1].classname, "trigger_once");
    const dir = scratch();
    try {
      const file = path.join(dir, "t_box.bsp");
      fs.writeFileSync(file, buf);
      const r = makeOverview(file, { size: 256, style: "terrain", wads: [], light: true, shadows: true, allParts: false }, () => {});
      // the square: round the ground's middle (2024, 3024), wide enough for it
      assert.equal(r.view.cx, 2024);
      assert.equal(r.view.cy, 3024);
      assert.ok(r.view.edge >= 1024 && r.view.edge < 1300, `edge ${r.view.edge}`);
      const txt = readOverviewText(fs.readFileSync(r.files.txt, "latin1"));
      assert.deepEqual(txt, { edge: r.view.edge, cx: 2024, cy: 3024 });
      const spr = decodeSprite(fs.readFileSync(r.files.spr));
      assert.equal(spr.w, 256);
      // the roof's middle is blue, the ground beside it red; the sky (green) and the trigger (magenta) are not drawn
      assert.ok(bluish(pixel(spr, ...overviewUV(2304, 3456, txt))), `roof ${pixel(spr, ...overviewUV(2304, 3456, txt))}`);
      assert.ok(reddish(pixel(spr, ...overviewUV(1800, 3456, txt))), "ground west of the roof");
      assert.ok(reddish(pixel(spr, ...overviewUV(2304, 2400, txt))), "ground south of the roof");
      assert.ok(reddish(pixel(spr, ...overviewUV(1400, 2400, txt))), "the trigger is not drawn");
      // north up: the roof is in the top-right quarter of the picture
      const [u, v] = overviewUV(2304, 3456, txt);
      assert.ok(u > 0.5 && v < 0.5);
      // outside the ground: the radar's dark
      const out = pixel(spr, ...overviewUV(2024, 3024 + r.view.edge - 10, txt));
      assert.ok(Math.abs(out[0] - DARK[0]) < 12 && Math.abs(out[2] - DARK[2]) < 12, `border ${out}`);
      assert.ok(fs.readFileSync(r.files.png).subarray(1, 4).toString() === "PNG");
    } finally { fs.rmSync(dir, { recursive: true, force: true }); }
  });
}

test("a .map's brushes become polygons; Valve 220 and the standard format; the top face looks up", () => {
  const cube = (fmt) => fmt === "valve"
    ? `( 0 0 64 ) ( 0 64 64 ) ( 64 0 64 ) ground [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 0 0 0 ) ( 64 0 0 ) ( 0 64 0 ) ground [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 0 0 0 ) ( 0 0 64 ) ( 64 0 0 ) ground [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 64 0 ) ( 64 64 0 ) ( 0 64 64 ) ground [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 0 0 ) ( 0 64 0 ) ( 0 0 64 ) ground [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 0 0 ) ( 64 0 64 ) ( 64 64 0 ) ground [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1`
    : `( 0 0 64 ) ( 0 64 64 ) ( 64 0 64 ) ground 0 0 0 1 1
( 0 0 0 ) ( 64 0 0 ) ( 0 64 0 ) ground 0 0 0 1 1
( 0 0 0 ) ( 0 0 64 ) ( 64 0 0 ) ground 0 0 0 1 1
( 0 64 0 ) ( 64 64 0 ) ( 0 64 64 ) ground 0 0 0 1 1
( 0 0 0 ) ( 0 64 0 ) ( 0 0 64 ) ground 0 0 0 1 1
( 64 0 0 ) ( 64 0 64 ) ( 64 64 0 ) ground 0 0 0 1 1`;
  for (const fmt of ["valve", "standard"]) {
    const ents = parseMap(`// a test\n{\n"classname" "worldspawn"\n"mapversion" "220"\n{\n${cube(fmt)}\n}\n}\n{\n"classname" "trigger_multiple"\n{\n${cube(fmt)}\n}\n}\n`);
    assert.equal(ents.length, 2);
    assert.equal(ents[0].brushes[0].length, 6);
    assert.equal(ents[0].brushes[0][0].valve, fmt === "valve");
    const polys = brushPolygons(ents[0].brushes[0]);
    assert.equal(polys.length, 6);
    const top = polys.find((p) => p.plane.n[2] > 0.99);
    assert.ok(top, "a face looks up");
    assert.equal(top.pts.length, 4);
    for (const p of top.pts) { assert.ok(Math.abs(p[2] - 64) < 1e-6); assert.ok(p[0] > -1e-6 && p[0] < 64 + 1e-6 && p[1] > -1e-6 && p[1] < 64 + 1e-6); }
    const tv = mapTexVecs(ents[0].brushes[0][0], top.plane.n);
    assert.deepEqual(tv.s.slice(0, 3), [1, 0, 0]);
    assert.ok(!entityShown(ents[1].keys));
  }
  assert.deepEqual(planeFromPoints([0, 0, 64], [0, 64, 64], [64, 0, 64]).n.map((v) => Math.round(v)), [0, 0, 1]);
});

test("a .map is drawn on its own (no WADs: colours by texture name)", () => {
  const dir = scratch();
  try {
    const file = path.join(dir, "t_cube.map");
    const box = (x0, y0, z0, x1, y1, z1, tex) => `{
( ${x0} ${y0} ${z1} ) ( ${x0} ${y1} ${z1} ) ( ${x1} ${y0} ${z1} ) ${tex} 0 0 0 1 1
( ${x0} ${y0} ${z0} ) ( ${x1} ${y0} ${z0} ) ( ${x0} ${y1} ${z0} ) ${tex} 0 0 0 1 1
( ${x0} ${y0} ${z0} ) ( ${x0} ${y0} ${z1} ) ( ${x1} ${y0} ${z0} ) ${tex} 0 0 0 1 1
( ${x0} ${y1} ${z0} ) ( ${x1} ${y1} ${z0} ) ( ${x0} ${y1} ${z1} ) ${tex} 0 0 0 1 1
( ${x0} ${y0} ${z0} ) ( ${x0} ${y1} ${z0} ) ( ${x0} ${y0} ${z1} ) ${tex} 0 0 0 1 1
( ${x1} ${y0} ${z0} ) ( ${x1} ${y0} ${z1} ) ( ${x1} ${y1} ${z0} ) ${tex} 0 0 0 1 1
}`;
    fs.writeFileSync(file, `{\n"classname" "worldspawn"\n${box(-1024, -1024, -16, 1024, 1024, 0, "grass01")}\n${box(-1024, -1024, 0, 1024, 1024, 16, "!waterblue")}\n${box(-1024, -1024, 400, 1024, 1024, 416, "sky")}\n}\n`);
    const r = makeOverview(file, { size: 256, style: "tactical", wads: [], light: true, shadows: true, allParts: false }, () => {});
    assert.equal(r.view.cx, 0);
    assert.equal(r.view.cy, 0);
    assert.equal(fs.readFileSync(r.files.txt, "latin1").includes("centre"), false); // round the origin: no centre line, as before
    const spr = decodeSprite(fs.readFileSync(r.files.spr));
    const c = pixel(spr, ...overviewUV(0, 0, r.view));
    assert.ok(bluish(c), `water over the grass ${c}`);
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
});

test("far-off small parts are left out of the square; --all-parts keeps them", () => {
  const sq = (x0, y0, x1, y1) => ({ pts: Float64Array.from([x0, y0, 0, x1, y0, 0, x1, y1, 0, x0, y1, 0]), n: [0, 0, 1] });
  const surf = [sq(-2000, -2000, 2000, 2000), sq(-1000, -1000, 0, 0), sq(14000, 14000, 14100, 14100), sq(500, 500, 900, 900)];
  const a = playBounds(surf);
  assert.equal(a.dropped.length, 1);
  assert.ok(Math.abs(a.cx) <= 96 && Math.abs(a.cy) <= 96, `centre ${a.cx}, ${a.cy}`); // the far part's grid cell is coarse
  assert.ok(a.edge >= 2000 && a.edge < 2500);
  const b = playBounds(surf, { keepAll: true });
  assert.equal(b.dropped.length, 0);
  assert.ok(b.edge > 8000);
});

test("the .txt and the transform: edge alone is round the origin, centre moves it", () => {
  assert.equal(overviewText("m", "m.bsp", { cx: 0, cy: 0, edge: 27904 }).split("\n").filter((l) => !l.startsWith("//")).join("|"), "edge 27904|");
  assert.deepEqual(readOverviewText("// x\nedge 27904\n"), { edge: 27904, cx: 0, cy: 0 });
  assert.deepEqual(readOverviewText(overviewText("m", "m.bsp", { cx: 792, cy: -1432, edge: 2102 })), { edge: 2102, cx: 792, cy: -1432 });
  // the old pipeline's transform (export-map/st_overview.mjs): col = (x + edge) / (2 edge) W, row = (edge - y) / (2 edge) W
  assert.deepEqual(overviewUV(-27904, 27904, { edge: 27904 }), [0, 0]);
  assert.deepEqual(overviewUV(13952, -13952, { edge: 27904 }), [0.75, 0.75]);
  assert.deepEqual(overviewUV(792 + 2102, 1432 - 2102, { cx: 792, cy: 1432, edge: 2102 }), [1, 1]);
});

test("256 colours, the sprite's bytes and a PNG", () => {
  const W = 64, rgb = new Uint8Array(W * W * 3);
  for (let p = 0; p < W * W; p++) { rgb[p * 3] = (p * 7) & 255; rgb[p * 3 + 1] = (p >> 4) & 255; rgb[p * 3 + 2] = 128; }
  const { pal, idx } = quantize(rgb, W, W);
  assert.equal(pal.length, 768);
  assert.equal(idx.length, W * W);
  const spr = encodeSprite(W, W, pal, idx);
  assert.equal(spr.toString("latin1", 0, 4), "IDSP");
  assert.equal(spr.length, 40 + 2 + 768 + 20 + W * W);
  const back = decodeSprite(spr);
  let err = 0;
  for (let i = 0; i < rgb.length; i++) err += Math.abs(back.rgb[i] - rgb[i]);
  assert.ok(err / rgb.length < 12, `mean error ${err / rgb.length}`);
  assert.equal(encodePng(W, W, rgb).subarray(1, 4).toString(), "PNG");
});

test("what is drawn: tool textures, water, brush entities", () => {
  for (const t of ["sky", "SKY", "clip", "AAATRIGGER", "null", "origin", "hint", "skip", "nodraw"]) assert.ok(skipTexture(t), t);
  for (const t of ["ground", "{fence", "!water", "+0button"]) assert.ok(!skipTexture(t), t);
  assert.ok(waterTexture("!water1") && waterTexture("*04water") && !waterTexture("!lava") && !waterTexture("concrete"));
  assert.ok(entityShown({ classname: "func_wall" }) && entityShown({ classname: "func_door" }) && entityShown({ classname: "func_illusionary", rendermode: "4", renderamt: "255" }));
  assert.ok(!entityShown({ classname: "trigger_hurt" }) && !entityShown({ classname: "func_ladder" }) && !entityShown({ classname: "func_wall", rendermode: "2", renderamt: "0" }));
  assert.ok(!entityShown({ classname: "func_illusionary", rendermode: "2" }) && entityShown({ classname: "func_wall", rendermode: "2", renderamt: "200" })); // no amount: 0
});
