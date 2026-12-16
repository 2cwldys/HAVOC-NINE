// Pictures of the built flashlight models, into ../previews (after models.mjs). Every one is drawn by SMAK's software renderer;
// the light's cone and beam in the first-person ones are worked out here with the new renderer's own sums (cone(), below).
//   node previews.mjs [--models <folder with the built models>] [--players <a.mdl,b.mdl>] [--posetool <flashlightpose_test.exe>] [--sprites <ts/sprites>] [--out <folder>]
// First person (16:9, the game's 90-degree eye):
//   v_flashlight_idle.png      the overhand hold (idle frame 0)
//   v_flashlight_draw.png      the draw, part way up
//   v_flashlight_toggle.png    the thumb on the tail cap's button
//   v_flashlight_swing.png     the smack landing (swing frame 8)
//   v_flashlight_swing_mid.png the smack part way down (swing frame 5)
//   v_flashlight_vs_glock{,_4x3,_21x9}.png  the idle beside v_glock18.mdl's idle at the same eye, on 16:9, 4:3 and 21:9
//   v_flashlight_light_on.png  the light on in a dark room: the cone on the floor and walls, the beam in the air, the lens's glow
//   v_sequences_sheet.png      every v_ animation, frame by frame
// Third person, for each player model (merc.mdl, Italian bones; Urban.mdl and soldier.mdl, English ones; unless told): his own animations
// (aim_onehanded, the crouch and run legs), the right arm in the client's hold (flashlightpose_test pose) with the torch in the fist:
//   p_<model>_{stand,crouch,run}_{frontside,side}.png   with the light on (its beam drawn as a soft cone from the lens)
//   p_<model>_swing.png        the smack landing (0.22 s in), front-side and side
//   p_<model>_sheet.png        looking down, level and up; the swing through its time; crouched and running
// On the floor: w_flashlight_floor.png.
import { readFileSync, writeFileSync, mkdirSync, mkdtempSync, rmSync } from "node:fs";
import { fileURLToPath } from "node:url";
import {
  readMdl, posed, render, png, tile, textureOf, attachments, apply34, sequences, readSequence, animate as A, maps,
} from "../../../SMAK/src/index.mjs";
import { DEFAULT_POSE_TOOL, heldPose, loadPlayer, playerPose } from "./pose.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const argv = process.argv.slice(2);
const opt = (k, d) => (argv.includes(k) ? argv[argv.indexOf(k) + 1] : d);
const MODELS = opt("--models", here("../ts/models/h9"));
const PLAYER_DIR = here("../../../H9XASH/ts/models/player");
const PLAYER_LIST = opt("--players", `${PLAYER_DIR}/merc/merc.mdl,${PLAYER_DIR}/Urban/Urban.mdl,${PLAYER_DIR}/soldier/soldier.mdl`).split(",");
const SPRITES = opt("--sprites", here("../../../H9XASH/ts/sprites"));
const OUT = opt("--out", here("../previews"));
mkdirSync(OUT, { recursive: true });
const save = (name, img) => writeFileSync(`${OUT}/${name}`, png(img.width, img.height, img.rgba));
const v = readFileSync(`${MODELS}/v_flashlight.mdl`);
const p = readFileSync(`${MODELS}/p_flashlight.mdl`);
const w = readFileSync(`${MODELS}/w_flashlight.mdl`);
const add = (a, b) => a.map((x, k) => x + b[k]);
const sub = (a, b) => a.map((x, k) => x - b[k]);
const mul = (a, s) => a.map((x) => x * s);
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit = (a) => mul(a, 1 / (Math.hypot(...a) || 1));
const clamp = (x, a, b) => Math.min(b, Math.max(a, x));
const smoothstep = (a, b, x) => { const t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };

// ======================================================================================== first person
const FIRST = { view: "first", screen: "16:9", width: 960, height: 540 };
const W = 960, H = 540;
save("v_flashlight_idle.png", render(v, { ...FIRST, seq: "idle", frame: 0 }));
save("v_flashlight_draw.png", render(v, { ...FIRST, seq: "draw", frame: 11 }));
save("v_flashlight_toggle.png", render(v, { ...FIRST, seq: "toggle", frame: 5 }));
save("v_flashlight_swing.png", render(v, { ...FIRST, seq: "swing", frame: 8 }));
save("v_flashlight_swing_mid.png", render(v, { ...FIRST, seq: "swing", frame: 5 }));
{ // beside TS's own pistol at the same eye (fov 90), on the three screen shapes: the fist sits where a pistol is held
  const glock = readFileSync(here("../../../H9XASH/ts/models/v_glock18.mdl"));
  for (const [screen, width, name] of [["16:9", 640, ""], ["4:3", 480, "_4x3"], ["21:9", 840, "_21x9"]]) {
    const at = { view: "first", screen, width, height: 360 };
    save(`v_flashlight_vs_glock${name}.png`, tile([render(glock, { ...at, seq: "idle", frame: 0 }), render(v, { ...at, seq: "idle", frame: 0 })],
      2, [`v_glock18 idle, ${screen}`, `v_flashlight idle, ${screen}`]));
  }
}
{
  const shots = [], labels = [];
  for (const s of sequences(v)) {
    const frames = [0, 0.2, 0.4, 0.6, 0.8, 1].map((t) => Math.round(t * (s.frames - 1)));
    for (const f of frames) { shots.push(render(v, { ...FIRST, seq: s.name, frame: f, width: 320, height: 180 })); labels.push(`${s.name} ${f}`); }
  }
  save("v_sequences_sheet.png", tile(shots, 6, labels));
}

// The light on, first person. The eye at 0 looking along +x (the model's space is the eye's: x forward, y left, z up), in a dark
// room: the floor 64 below the eye, walls 200 to each side, 320 ahead, the ceiling 136 above. The flashlight is as the client gives
// it to the renderer (h9_spotlight.h): from attachment 0 (the lens) along the view, a 22-degree cone (soft from 55% of it), 1024
// units long, warm white, times the gain (h9_nr_flashlights 1: 2). Each dot of a surface: albedo x the light x the cone x the
// window (1 - (d/range)^4)^2 / (1 + d^2/25600) x the facing; the beam in the air: 24 steps along the eye's ray, the same sums,
// times the step, the phase (0.6 + 0.8 (cos)^4), the thickness (h9_nr_flashlight_beam 1: 0.0015) and 0.35 (the player's own).
// Then the view model over it (its own picture, cut out by drawing it on black and on white), and the lens's flash.spr glow (half
// size 6, a unit below attachment 0, grey 0.7, added).
function cone() {
  const { pose } = posed(v, { seq: "idle", frame: 0 });
  const [a0] = attachments(v).slice(0, 1).map((t) => apply34(pose[t.bone], t.pos));
  const S = { at: a0, dir: [1, 0, 0], cosOut: Math.cos((22 * Math.PI) / 180), cosIn: Math.cos((22 * 0.55 * Math.PI) / 180), range: 1024, col: mul([1, 0.93, 0.8], 2) };
  const half = Math.tan(Math.PI / 4) * (16 / 9) / (4 / 3);
  const planes = [
    { n: [0, 0, 1], d: -64, albedo: [0.34, 0.32, 0.3], tiles: [0, 1, 32] }, // floor: tiles of 32
    { n: [0, 0, -1], d: -136, albedo: [0.4, 0.4, 0.4], tiles: [0, 1, 64] }, // ceiling
    { n: [-1, 0, 0], d: -320, albedo: [0.42, 0.4, 0.36], tiles: [1, 2, 16] }, // the far wall: courses of blocks
    { n: [0, -1, 0], d: -200, albedo: [0.38, 0.37, 0.35], tiles: [0, 2, 16] }, // left
    { n: [0, 1, 0], d: -200, albedo: [0.38, 0.37, 0.35], tiles: [0, 2, 16] }, // right
  ];
  // a dark joint between tiles or blocks, so the surfaces read as surfaces
  const joint = (pl, X) => {
    const [a, b, size] = pl.tiles;
    const u = X[a] / (size * 2), v = X[b] / size;
    const row = Math.floor(v), du = u + (row % 2) * 0.5;
    return Math.min(du - Math.floor(du), Math.ceil(du) - du) * size * 2 < 0.8 || Math.min(v - row, row + 1 - v) * size < 0.8 ? 0.55 : 1;
  };
  const lightAt = (X) => {
    const D = sub(X, S.at), dist = Math.hypot(...D);
    if (dist >= S.range || dist < 1) return 0;
    const c = smoothstep(S.cosOut, S.cosIn, dot(mul(D, 1 / dist), S.dir));
    if (c <= 0) return 0;
    const x = dist / S.range, win = clamp(1 - x ** 4, 0, 1);
    return (c * win * win) / (1 + (dist * dist) / 25600);
  };
  const hdr = new Float32Array(W * H * 3);
  for (let py = 0; py < H; py++)
    for (let px = 0; px < W; px++) {
      const R = unit([1, -((px + 0.5 - W / 2) / (W / 2)) * half, -((py + 0.5 - H / 2) / (W / 2)) * half]);
      let t = Infinity, hit = null;
      for (const pl of planes) {
        const dn = dot(R, pl.n);
        if (dn >= 0) continue;
        const tt = -pl.d / -dn; // the plane n.X = d: n.(tR) = d
        const tp = pl.d / dn;
        const use = tp > 0 ? tp : tt;
        if (use > 0 && use < t) { t = use; hit = pl; }
      }
      const X = mul(R, t);
      let rgb = [0, 0, 0];
      if (hit) {
        const L = unit(sub(S.at, X));
        const facing = Math.max(0, dot(hit.n, L));
        const lit = lightAt(X) * facing;
        const j = joint(hit, X);
        rgb = hit.albedo.map((a, k) => a * j * (S.col[k] * lit + 0.03));
      }
      // the beam
      const L = Math.min(t, 2048), step = L / 24, jit = ((px * 0.06711056 + py * 0.00583715) * 52.9829189) % 1;
      let sum = 0;
      for (let i = 0; i < 24; i++) sum += lightAt(mul(R, step * (i + jit)));
      const g = 0.6 + 0.8 * Math.max(0, dot(R, S.dir)) ** 4;
      const beam = sum * step * g * 0.0015 * 0.35;
      for (let k = 0; k < 3; k++) hdr[(py * W + px) * 3 + k] = rgb[k] + S.col[k] * beam;
    }
  // the view model, cut out: on black it is colour x alpha, on white colour x alpha + (1 - alpha)
  const black = render(v, { ...FIRST, seq: "idle", frame: 0, background: [0, 0, 0] });
  const white = render(v, { ...FIRST, seq: "idle", frame: 0, background: [255, 255, 255] });
  const img = { width: W, height: H, rgba: new Uint8Array(W * H * 4) };
  const tone = (x) => Math.round(255 * Math.pow(x / (1 + x), 1 / 1.6) * 1.15);
  for (let i = 0; i < W * H; i++) {
    const alpha = 1 - (white.rgba[i * 4] - black.rgba[i * 4]) / 255;
    for (let k = 0; k < 3; k++) {
      const scene = clamp(tone(hdr[i * 3 + k]), 0, 255);
      img.rgba[i * 4 + k] = clamp(Math.round(black.rgba[i * 4 + k] + scene * (1 - alpha)), 0, 255);
    }
    img.rgba[i * 4 + 3] = 255;
  }
  // the lens's glow: flash.spr, a quad of half size 6 facing the eye, a unit below attachment 0, grey 0.7, added
  const spr = maps.readSpr(readFileSync(`${SPRITES}/flash.spr`));
  const fr = spr.frames[0];
  const c = sub(a0, [0, 0, 1]);
  const toScreen = (q) => [W / 2 - (q[1] / q[0]) * (W / 2) / half, H / 2 - (q[2] / q[0]) * (W / 2) / half];
  const [cx, cy] = toScreen(c), size = ((6 / c[0]) * (W / 2)) / half;
  for (let y = Math.floor(cy - size); y <= cy + size; y++)
    for (let x = Math.floor(cx - size); x <= cx + size; x++) {
      if (x < 0 || y < 0 || x >= W || y >= H) continue;
      const u = Math.floor(((x - (cx - size)) / (2 * size)) * fr.width), vv = Math.floor(((y - (cy - size)) / (2 * size)) * fr.height);
      if (u < 0 || vv < 0 || u >= fr.width || vv >= fr.height) continue;
      const idx = fr.pixels[vv * fr.width + u];
      for (let k = 0; k < 3; k++) img.rgba[(y * W + x) * 4 + k] = clamp(img.rgba[(y * W + x) * 4 + k] + Math.round(spr.palette[idx * 3 + k] * 0.7), 0, 255);
    }
  return img;
}
save("v_flashlight_light_on.png", cone());

// ======================================================================================== third person
// a model's pictures as rgba, for triangles drawn together from several files
const withPictures = (src, tris) => {
  const info = readMdl(src);
  const cache = new Map();
  for (const t of tris) {
    if (!t.tex) continue;
    if (!cache.has(t.tex.name)) {
      const tex = textureOf(src, info.textures.findIndex((x) => x.name === t.tex.name));
      const rgba = new Uint8Array(tex.width * tex.height * 4);
      for (let k = 0; k < tex.pixels.length; k++) {
        const c = tex.pixels[k] * 3;
        rgba.set([tex.palette[c], tex.palette[c + 1], tex.palette[c + 2], 255], k * 4);
      }
      cache.set(t.tex.name, { ...t.tex, rgba });
    }
    t.tex = cache.get(t.tex.name);
  }
  return tris;
};
const POSE_TOOL = opt("--posetool", DEFAULT_POSE_TOOL);
const TMP = mkdtempSync(here("./.pose-")); // the bones handed to the pose and back, removed at the end
const PLAYERS = PLAYER_LIST.map(loadPlayer);
/** The triangles of the player posed by the client's rule with the torch in his fist, framed by him; the beam from the lens. */
function scene(pl, state, beam = true, close = false) {
  const held = heldPose(POSE_TOOL, TMP, pl.file, playerPose(pl, state), state.lookUp ?? 0, state.t ?? -1);
  const body = withPictures(pl.src, posed(pl.src, { pose: held.body }).tris);
  const torch = withPictures(p, posed(p, { pose: held.torch }).tris);
  const [a0, a1] = attachments(p).slice(0, 2).map((t) => apply34(held.torch[t.bone], t.pos));
  const tris = [...body, ...torch];
  const pts = tris.flatMap((t) => t.c.map((c) => c.p));
  const lo = [0, 1, 2].map((k) => Math.min(...pts.map((q) => q[k]))), hi = [0, 1, 2].map((k) => Math.max(...pts.map((q) => q[k])));
  const mid = lo.map((x, k) => (x + hi[k]) / 2);
  tris.within = { mid, far: Math.max(...pts.map((q) => Math.hypot(...sub(q, mid)))) };
  // a close-up: the fist and the torch alone in the frame
  if (close) tris.within = { mid: held.torch[0].map((row) => row[3]), far: 9 };
  if (beam) tris.push(...beamTris(a0, unit(sub(a1, a0))));
  return tris;
}
// The beam in the air as others see it: a cone 22 degrees about the lens's way, 90 units long, its picture bright at the lens and
// fading along it, drawn added (flag 32)
const BEAM_TEX = (() => {
  const width = 8, height = 64, rgba = new Uint8Array(width * height * 4);
  for (let y = 0; y < height; y++) {
    const f = Math.pow(1 - y / (height - 1), 1.8) * 0.32;
    for (let x = 0; x < width; x++) rgba.set([Math.round(255 * f), Math.round(238 * f), Math.round(204 * f), 255], (y * width + x) * 4);
  }
  return { name: "beam", width, height, rgba, flags: 32 };
})();
function beamTris(at, dir, length = 90, deg = 22, n = 24) {
  const s = unit(cross(dir, Math.abs(dir[2]) < 0.9 ? [0, 0, 1] : [1, 0, 0])), u = cross(s, dir);
  const r = length * Math.tan((deg * Math.PI) / 180);
  const ring = (k) => { const a = (k / n) * 2 * Math.PI; return add(at, add(mul(dir, length), add(mul(s, Math.cos(a) * r), mul(u, Math.sin(a) * r)))); };
  const tris = [];
  for (let k = 0; k < n; k++) {
    const b0 = ring(k), b1 = ring(k + 1);
    const corner = (q, vv) => ({ p: q, n: dir, u: 4, v: vv * 63 });
    tris.push({ tex: BEAM_TEX, c: [corner(at, 0), corner(b0, 1), corner(b1, 1)] });
  }
  return tris;
}
const VIEWS = {
  frontside: { view: "orbit", yaw: -40, pitch: 8 }, side: { view: "orbit", yaw: -90, pitch: 0 },
  above: { view: "orbit", yaw: -60, pitch: 45 }, behind: { view: "orbit", yaw: -140, pitch: 20 },
};
const HAND_ONLY = argv.includes("--hand-only"); // (while working on the hold: the close-ups alone)
const shot = (tris, view, size = 720) => render(null, { tris, within: tris.within, ...VIEWS[view], width: size, height: size, cull: false, background: [40, 44, 52] });
const STATES = [
  ["stand", { seq: "aim_onehanded", frame: 0 }],
  ["crouch", { seq: "crouch_aim_onehanded", frame: 0, gait: "crouch_idle" }],
  ["run", { seq: "aim_onehanded", frame: 0, gait: "run2", gaitFrame: 8 }],
];
for (const pl of PLAYERS) {
  {
    const views = ["frontside", "side", "above", "behind"];
    const states = [["stand", STATES[0][1]], ["run", STATES[2][1]], ["swing", { seq: "aim_onehanded", frame: 0, t: 0.22 }]];
    const shots = [], labels = [];
    for (const [name, state] of states) for (const view of views) { shots.push(shot(scene(pl, state, false, true), view, 320)); labels.push(`${name} ${view}`); }
    save(`p_${pl.name}_hand.png`, tile(shots, 4, labels));
  }
  if (HAND_ONLY) continue;
  for (const [name, state] of STATES) {
    const tris = scene(pl, state);
    for (const view of ["frontside", "side"]) save(`p_${pl.name}_${name}_${view}.png`, shot(tris, view));
  }
  const tris = scene(pl, { seq: "aim_onehanded", frame: 0, t: 0.22 }, false);
  save(`p_${pl.name}_swing.png`, tile([shot(tris, "frontside", 640), shot(tris, "side", 640)], 2, ["front-side", "side"]));
  // the sheet: the look down, level and up; the swing through its time; crouched and running
  const shots = [], labels = [];
  const add1 = (state, label, view = "frontside") => { shots.push(shot(scene(pl, state, false), view, 260)); labels.push(label); };
  for (const lookUp of [-45, 0, 45]) for (const view of ["frontside", "side"]) add1({ seq: "aim_onehanded", frame: 0, lookUp }, `look ${lookUp} ${view}`, view);
  for (const t of [0, 0.06, 0.12, 0.17, 0.22, 0.3, 0.38, 0.44, 0.5]) add1({ seq: "aim_onehanded", frame: 0, t }, `swing ${t.toFixed(2)} s`, "side");
  for (const [name, state] of STATES.slice(1)) for (const view of ["frontside", "side"]) add1(state, `${name} ${view}`, view);
  save(`p_${pl.name}_sheet.png`, tile(shots, 6, labels));
}
rmSync(TMP, { recursive: true, force: true });

// ======================================================================================== on the floor
{
  const tris = withPictures(w, posed(w, { seq: 0, frame: 0 }).tris);
  const size = 32, rgba = new Uint8Array(size * size * 4);
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    const g = 92 + ((x * 7 + y * 13) % 11) + ((x >> 3) + (y >> 3)) % 2 * 10;
    rgba.set([g, g - 2, g - 6, 255], (y * size + x) * 4);
  }
  const floorTex = { name: "floor", width: size, height: size, rgba, flags: 0 };
  const F = 18, corner = (x, y) => ({ p: [x, y, 0], n: [0, 0, 1], u: (x + F) * 2, v: (y + F) * 2 });
  tris.push({ tex: floorTex, c: [corner(-F, -F), corner(F, -F), corner(F, F)] }, { tex: floorTex, c: [corner(-F, -F), corner(F, F), corner(-F, F)] });
  save("w_flashlight_floor.png", render(null, { tris, view: "orbit", yaw: 35, pitch: 35, width: 900, height: 600, cull: false, background: [40, 44, 52] }));
}
console.log(`previews -> ${OUT}`);
