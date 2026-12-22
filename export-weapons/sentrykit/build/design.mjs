// The sentry kit: the placed turret (H9XASH/ts/models/tsm_turret_blue.mdl, what st_sentry.sma places for side 1), PACKED and carried. Built
// from the turret's own triangles and its own textures (not redrawn). The kit is the HEAD, not the tower: the head whole (housing, vents,
// round side cover, sight and lens, the ringed barrel and its muzzle, the antenna laid back), a short belt of three links, the olive box,
// the dark collar and one ring of the column (the top of it), and three legs folded back flat under the collar. The head pitches down so
// the barrel is LEVEL, and the kit turns 18 degrees to the left, as a heavy gun carried at the hip. Two dark bar grips: one behind the head
// for the right hand, one under the collar in front for the left, at the centres of the MP5K's own hands (measured on v_mp5k.mdl).
//   node export-weapons/sentrykit/build/design.mjs
// writes ../source/v_gun.json (the whole kit), p_gun.json (the main picture reduced to about 1000 triangles, for the third person and the
// floor), sentrykit.png (the turret's blue texture, 256), sentrykit_glow.png (its lens, 16, fullbright), and ../source/design.png (four views).
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const SRC = join(HERE, "../source");
const SMAK = join(HERE, "../../../SMAK");
const K = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
const Q = await import(pathToFileURL(join(SMAK, "make/qem.mjs")).href);
const TURRET = join(HERE, "../../../H9XASH/ts/models/tsm_turret_blue.mdl");

// ---- the kit's place. Design coordinates: x forward, y left, z up, the eye at 0, y 0 on the MP5K's bore (donor y -6.15)
const SHIFT = [0, -6.15, 0];
const S = 0.3;                           // the turret's own scale, so the head and barrel fill the lower right third
const AX = 12.0, AY = 0, AZ = -7.5;      // the column's axis, and the collar's underside
const COLLAR = 22;                       // turret units: the collar's underside; the column above it is kept, the rest is left out
const YAW = (18 * Math.PI) / 180;        // turned to the left
const FOLD = (31 * Math.PI) / 180;       // the head pitched down so the barrel is level (its rest pitch is about 31 up)
const HEAD_PIVOT = [0, -2.5, 31.5];      // the turret's head bone (Dummy02)

// the hands, measured on the MP5K's v_mp5k.mdl (arm vertices, donor space): right centre (8.1, -6.85, -8.9), left (18.0, -5.1, -7.8)
const GRIP_R = [8.1, -0.7, -8.9];        // design coordinates: the right hand's grip, behind the head
const GRIP_L = [18.0, 1.05, -7.8];       // the left hand's grip, under the collar in front

const fold = (p) => {
  const c = Math.cos(FOLD), s = Math.sin(FOLD);
  const x = p[0] - HEAD_PIVOT[0], z = p[2] - HEAD_PIVOT[2];
  return [HEAD_PIVOT[0] + x * c + z * s, p[1], HEAD_PIVOT[2] - x * s + z * c];
};
const toV = (p) => [p[0] + SHIFT[0], p[1] + SHIFT[1], p[2] + SHIFT[2]];
// a turret point to the kit: the head, barrel and belt folded; the legs tucked back flat under the collar; then turned and scaled
const place = (p, group) => {
  let q = group === "head" || group === "barrel" || group === "ammo" ? fold(p) : p;
  if (group === "legs") q = [q[0] * 0.5 - 3, q[1] * 0.5, 19.5 + (q[2] / COLLAR) * 2.0];
  const c = Math.cos(YAW), s = Math.sin(YAW);
  const x = q[0] * S, y = q[1] * S;
  return toV([AX + x * c - y * s, AY + x * s + y * c, AZ + (q[2] - COLLAR) * S]);
};

// ---- the turret's own triangles, by what they are
const src = readFileSync(TURRET);
const info = K.readMdl(src);
const { tris } = K.posed(src, { seq: 0, frame: 0 });
const SHEET_OF = { "turret_blue.bmp": "main", "turret_blue_glow.bmp": "glow" };
const groupOf = (t) => {
  const b = t.c[0].bone;
  if (b === 1) return "head";
  if (b === 10 || b === 11) return "barrel";
  if (b >= 2 && b <= 4) return "ammo";     // a short belt: three links
  if (b >= 5 && b <= 9) return null;       // the rest of the belt is left out
  const p = t.c.map((c) => c.p);
  const z = Math.min(...p.map((q) => q[2]));
  const r = Math.min(...p.map((q) => Math.hypot(q[0], q[1])));
  if (z >= COLLAR) return "column";        // the top of the column, the collar and the ring
  if (r > 3.5) return "legs";              // the legs and their feet, outside the column
  return null;                             // the footplate and the lower column are left out
};

const parts = new Map();
for (const t of tris) {
  const sheet = SHEET_OF[t.tex?.name];
  if (!sheet) continue;
  const group = groupOf(t);
  if (!group) continue;
  const key = `${group}|${sheet}`;
  if (!parts.has(key)) parts.set(key, { name: `sk_${group}_${sheet}`, bone: "mp5", texture: sheet, tris: [] });
  const size = sheet === "main" ? 256 : 16;
  parts.get(key).tris.push(t.c.map((c) => ({ p: place(c.p, group), uv: [c.u / size, c.v / size] })));
}

// ---- the textures: the turret's own pictures as RGBA at their own size
const tex = (name) => {
  const i = info.textures.findIndex((x) => x.name === name);
  const t = K.textureOf(src, i);
  const rgba = new Uint8Array(t.width * t.height * 4);
  for (let k = 0; k < t.pixels.length; k++) {
    const c = t.pixels[k] * 3;
    rgba.set([t.palette[c], t.palette[c + 1], t.palette[c + 2], 255], k * 4);
  }
  return { width: t.width, height: t.height, rgba };
};
const main = tex("turret_blue.bmp"), glow = tex("turret_blue_glow.bmp");

// the grips: dark bars, their uv on the darkest place of the turret's own picture (a rubber black)
let dark = [0.5, 0.5], darkL = Infinity;
for (let y = 0; y < main.height; y += 2) for (let x = 0; x < main.width; x += 2) {
  const i = (y * main.width + x) * 4, L = main.rgba[i] + main.rgba[i + 1] + main.rgba[i + 2];
  if (L < darkL) { darkL = L; dark = [x + 0.5, y + 0.5]; }
}
const DARK_UV = [dark[0] / main.width, dark[1] / main.height];
// a bar from a to b (design coordinates), w wide along y, as two triangles on each of its four sides
const bar = (a, b, w) => {
  const h = w / 2;
  const corners = [
    [a[0], a[1] - h, a[2]], [a[0], a[1] + h, a[2]], [b[0], b[1] + h, b[2]], [b[0], b[1] - h, b[2]],
  ];
  const top = corners, bottom = corners.map(([x, y, z]) => [x + 0.3, y, z]);
  const quads = [];
  for (let i = 0; i < 4; i++) {
    const j = (i + 1) % 4;
    quads.push([top[i], top[j], bottom[j], bottom[i]]);
  }
  quads.push(top, bottom.slice().reverse());
  return quads.flatMap((q) => [[q[0], q[1], q[2]], [q[0], q[2], q[3]]])
    .map((t) => t.map((p) => ({ p: toV(p), uv: DARK_UV })));
};
parts.set("grip|main", {
  name: "sk_grip_main",
  bone: "mp5",
  texture: "main",
  tris: [
    ...bar([GRIP_R[0], GRIP_R[1], GRIP_R[2] + 1.0], [GRIP_R[0], GRIP_R[1], GRIP_R[2] - 2.0], 1.5),
    ...bar([GRIP_L[0], GRIP_L[1], GRIP_L[2] + 0.4], [GRIP_L[0], GRIP_L[1], GRIP_L[2] - 2.0], 1.4),
  ],
});
const partList = [...parts.values()];

mkdirSync(SRC, { recursive: true });
const MUZZLE = place([17.4, 0, 42.0], "barrel");
const SCREEN = place([9.0, 0, 42.0], "head");
writeFileSync(join(SRC, "v_gun.json"), JSON.stringify({ parts: partList, muzzle: MUZZLE, screen: SCREEN }));
// the third person and the floor: the main picture reduced to about a thousand triangles, its shape and border kept; the lens and the grips too
const mainTris = partList.filter((p) => p.texture === "main").flatMap((p) => p.tris);
const reduced = Q.reduce(mainTris, { target: 1000 });
const pParts = [
  { name: "sk_main_reduced", bone: "mp5", texture: "main", tris: reduced.tris },
  ...partList.filter((p) => p.texture === "glow"),
];
writeFileSync(join(SRC, "p_gun.json"), JSON.stringify({ parts: pParts, muzzle: MUZZLE, screen: SCREEN }));
writeFileSync(join(SRC, "sentrykit.png"), K.png(main.width, main.height, main.rgba));
writeFileSync(join(SRC, "sentrykit_glow.png"), K.png(glow.width, glow.height, glow.rgba));

function rgbOf(img) {
  const out = new Uint8Array(img.width * img.height * 3);
  for (let i = 0; i < img.width * img.height; i++) out.set(img.rgba.subarray(i * 4, i * 4 + 3), i * 3);
  return out;
}
const meshes = ["main", "glow"].map((key) => {
  const img = key === "main" ? main : glow;
  const texture = { ...K.indexed({ width: img.width, height: img.height, rgb: rgbOf(img) }, `sk_${key}.bmp`), flags: key === "glow" ? 4 : 0 };
  return { texture, tris: partList.filter((p) => p.texture === key).flatMap((p) => p.tris) };
});
const mdl = K.buildMdl({ name: "sentrykit_design.mdl", bodyparts: [{ name: "kit", models: [{ name: "kit", meshes }] }], smooth: 50, quiet: true });
const views = [["left side", { view: "side", yaw: 0 }], ["three quarters, front", { view: "orbit", yaw: 32, pitch: 14 }], ["right side", { view: "side", yaw: 180 }], ["from behind, above", { view: "orbit", yaw: 212, pitch: 34 }]];
const shots = views.map(([, o]) => K.render(mdl, { ...o, width: 800, height: 420, background: [104, 100, 96] }));
const sheet = K.tile(shots, 2, views.map(([n]) => n));
writeFileSync(join(SRC, "design.png"), K.png(sheet.width, sheet.height, sheet.rgba));
const count = (list) => list.reduce((s, p) => s + p.tris.length, 0);
console.log(`v_: ${count(partList)} triangles; p_/w_: ${reduced.tris.length} main, ${count(pParts.filter((p) => p.texture === "glow"))} glow; scale ${S}`);
