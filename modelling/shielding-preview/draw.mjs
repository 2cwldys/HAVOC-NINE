// What preview.mjs draws with: a view of a compiled map with its own textures and light, the real player models with a weapon in their hands, and over
// them the shell as the client's own code makes it (preview.cpp) with the sprites the game loads.
import { readFileSync, writeFileSync, mkdirSync, existsSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
const HERE = dirname(fileURLToPath(import.meta.url)), ROOT = join(HERE, "..", "..");
const K = await import("file:///" + join(ROOT, "smak", "src", "index.mjs").replaceAll("\\", "/"));
const M = K.maps;
const [WHAT = "look", OUT = join(HERE, "out"), SPR = join(ROOT, "sprites")] = process.argv.slice(2);
const GAME = process.env.TS_GAME ?? join(ROOT, "H9XASH", "ts");
const STEAM = "D:/SteamLibrary/steamapps/common/Half-Life/ts";
const model = (p) => readFileSync(existsSync(join(GAME, "models", p)) ? join(GAME, "models", p) : join(STEAM, "models", p));
const folder = join(OUT, WHAT);
mkdirSync(folder, { recursive: true });

// ---- the drawing part
const wasm = (await WebAssembly.instantiate(readFileSync(join(HERE, "preview.wasm")), new Proxy({}, { get: () => new Proxy({}, { get: () => () => 0 }) }))).instance.exports;
wasm._initialize?.();
const floats = (n) => wasm.Alloc(n * 4);
const put = (at, list) => new Float32Array(wasm.memory.buffer, at, list.length).set(list);
const ARG = floats(128), CAM = floats(16), FIT = floats(12);
["hex", "plasma", "crack", "shard", "impact", "glow"].forEach((name, t) => {
  const b = readFileSync(join(SPR, `h9_shield_${name}.spr`));
  const frames = b.readInt32LE(28);
  let at = 40 + 2 + 768;
  for (let f = 0; f < frames; f++) {
    const w = b.readInt32LE(at + 12), h = b.readInt32LE(at + 16), px = wasm.Alloc(w * h);
    new Uint8Array(wasm.memory.buffer, px, w * h).set(b.subarray(at + 20, at + 20 + w * h));
    wasm.Texture(t, w, h, px);
    at += 20 + w * h;
  }
});

// ---- small vectors
const add = (a, b, k = 1) => a.map((v, i) => v + b[i] * k), sub = (a, b) => a.map((v, i) => v - b[i]);
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], len = (a) => Math.hypot(...a), unit = (a) => a.map((v) => v / len(a));
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const rad = Math.PI / 180;
const spin = (v, yaw) => [v[0] * Math.cos(yaw * rad) - v[1] * Math.sin(yaw * rad), v[0] * Math.sin(yaw * rad) + v[1] * Math.cos(yaw * rad), v[2]];

// ---- a weapon on the player's bones, by their names, as the engine joins them
const mul = (a, b) => a.map((r) => [0, 1, 2, 3].map((c) => r[0] * b[0][c] + r[1] * b[1][c] + r[2] * b[2][c] + (c === 3 ? r[3] : 0)));
const inv = (m) => [0, 1, 2].map((r) => [m[0][r], m[1][r], m[2][r], -(m[0][r] * m[0][3] + m[1][r] * m[1][3] + m[2][r] * m[2][3])]);
function joined(player, pose, gun) {
  const names = K.bones(player).map((b) => b.name.toLowerCase()), own = K.bones(gun), rest = K.restPose(gun), out = [];
  own.forEach((b, i) => {
    const k = names.indexOf(b.name.toLowerCase());
    out[i] = k >= 0 ? pose[k] : b.parent >= 0 ? mul(out[b.parent], mul(inv(rest[b.parent]), rest[i])) : rest[i];
  });
  return out;
}

// ---- a scene: the map behind, and what stands in it
let bsp;
function backdrop(cam, W, H, brightness) {
  bsp ??= M.readBsp(readFileSync(join(GAME, "maps", "h9_tsrp_hive.bsp")));
  const img = M.drawMap(bsp, { from: cam.eye, to: add(cam.eye, cam.fwd, 100), width: W, height: H, fov: cam.fov, brightness });
  return img.rgba;
}
function camera(eye, to, fov, W) {
  const fwd = unit(sub(to, eye)), right = unit(cross(fwd, [0, 0, 1])), up = cross(right, fwd);
  return { eye, fwd, right, up, fov, scale: W / 2 / Math.tan((fov * rad) / 2) };
}
/** A player drawn once for a pose: his colours and depth over the whole picture, and the shell his skeleton asks for. */
function body(who, cam, W, H, frame, dim) {
  const src = who.src ??= model(`player/${who.model}/${who.model}.mdl`), gun = who.gunSrc ??= model(who.gun);
  const bodyPose = K.posed(src, { seq: who.seq, frame });
  const tris = [...bodyPose.tris.map((t) => ({ ...t, tex: t.tex && pictured(src, t.tex) })), ...K.posed(gun, { pose: joined(src, bodyPose.pose, gun) }).tris.map((t) => ({ ...t, tex: t.tex && pictured(gun, t.tex) }))];
  const eye = spin(sub(cam.eye, who.at), -who.yaw), fwd = spin(cam.fwd, -who.yaw), dist = 100;
  const back = fwd.map((v) => -v);
  const img = K.render(src, { tris, view: "orbit", target: add(eye, fwd, dist), dist, yaw: Math.atan2(back[1], back[0]) / rad, pitch: Math.asin(back[2]) / rad, fov: cam.fov, width: W, height: H, background: [0, 0, 0], depth: true, near: 4, cull: "solid" });
  const depth = new Float32Array(W * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) depth[y * W + x] = img.depth[y * img.dots * W * img.dots + x * img.dots];
  return { rgba: img.rgba, depth, fit: fitOf(bodyPose.pose, who), dim };
}
/** The shell a pose asks for; with an eye, the wearer's own in first person */
function fitOf(pose, who, eye) {
  const points = pose.map((m) => add(who.at, spin([m[0][3], m[1][3], m[2][3]], who.yaw))).flat();
  const at = floats(points.length);
  put(at, points);
  wasm.Fit(at, points.length / 3, FIT);
  if (eye) { put(FIT + 32, eye); wasm.Own(FIT); }
  return [...new Float32Array(wasm.memory.buffer, FIT, 8)];
}
const seenTex = new Map();
function pictured(src, tex) {
  const key = `${src.length} ${tex.index}`;
  if (!seenTex.has(key)) seenTex.set(key, { ...tex, rgba: rgbaOf(src, tex) });
  return seenTex.get(key);
}
function rgbaOf(src, tex) {
  const n = tex.width * tex.height, at = tex.index, pal = at + n, out = new Uint8Array(n * 4);
  for (let i = 0; i < n; i++) {
    const k = src[at + i];
    out[i * 4] = src[pal + k * 3];
    out[i * 4 + 1] = src[pal + k * 3 + 1];
    out[i * 4 + 2] = src[pal + k * 3 + 2];
    out[i * 4 + 3] = tex.flags & 64 && k === 255 ? 0 : 255;
  }
  return out;
}
/** The map's floor hides what is under it, and takes a soft shadow */
function floorDepth(cam, W, H, z) {
  const d = new Float32Array(W * H).fill(1e9);
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      const ray = add(add(cam.fwd, cam.right, (x + 0.5 - W / 2) / cam.scale), cam.up, (H / 2 - y - 0.5) / cam.scale);
      if (ray[2] < -1e-4) d[y * W + x] = (z - cam.eye[2]) / ray[2];
    }
  return d;
}
class Scene {
  constructor(eye, to, fov, w, h, floor, brightness) {
    this.w = w; this.h = h; this.W = w * 2; this.H = h * 2; this.floor = floor;
    this.cam = camera(eye, to, fov, this.W);
    this.back = Scene.noMap ? new Uint8Array(this.W * this.H * 4).fill(40) : backdrop(this.cam, this.W, this.H, brightness);
    this.ground = floorDepth(this.cam, this.W, this.H, floor);
    this.rgb = floats(this.W * this.H * 3);
    this.depth = floats(this.W * this.H);
    this.bodies = new Map();
  }
  /** who: the players, each with its `shell` (or none) */
  frame(whos, clock, overlay) {
    const { W, H, cam } = this, n = W * H;
    const rgb = new Float32Array(n * 3), depth = new Float32Array(this.ground);
    for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = this.back[i * 4 + k];
    const parts = whos.map((who) => {
      const f = who.still ?? (Math.floor(clock * 8) % 8) * (30 / 8), key = `${who.name} ${f}`;
      if (!this.bodies.has(key)) this.bodies.set(key, body(who, cam, W, H, f, who.dim ?? [0.8, 0.8, 0.8]));
      return this.bodies.get(key);
    });
    for (const who of whos) this.shade(rgb, who);
    for (const p of parts)
      for (let i = 0; i < n; i++)
        if (p.depth[i] < depth[i]) {
          depth[i] = p.depth[i];
          for (let k = 0; k < 3; k++) rgb[i * 3 + k] = p.rgba[i * 4 + k] * p.dim[k];
        }
    put(this.rgb, rgb);
    put(this.depth, depth);
    put(CAM, [...cam.eye, ...cam.right, ...cam.up, ...cam.fwd, cam.scale]);
    wasm.Target(W, H, this.rgb, this.depth, CAM);
    whos.forEach((who, i) => who.shell && drawShell(who.shell, parts[i].fit, who.yaw));
    if (who1st) drawShell(...who1st);
    const lit = new Float32Array(wasm.memory.buffer, this.rgb, n * 3);
    if (overlay) for (let i = 0; i < n; i++) if (overlay.depth[i] < 1e8) for (let k = 0; k < 3; k++) lit[i * 3 + k] = overlay.rgba[i * 4 + k] * overlay.dim[k];
    const out = new Uint8Array(this.w * this.h * 4);
    for (let y = 0; y < this.h; y++)
      for (let x = 0; x < this.w; x++) {
        const o = (y * this.w + x) * 4, a = (2 * y * W + 2 * x) * 3, b = a + W * 3;
        for (let k = 0; k < 3; k++) out[o + k] = (lit[a + k] + lit[a + 3 + k] + lit[b + k] + lit[b + 3 + k]) / 4;
        out[o + 3] = 255;
      }
    return { width: this.w, height: this.h, rgba: out };
  }
  shade(rgb, who) {
    const { W, H, cam } = this;
    for (let y = H >> 1; y < H; y++)
      for (let x = 0; x < W; x++) {
        const i = y * W + x, d = this.ground[i];
        if (d > 1e8) continue;
        const px = cam.eye[0] + d * (cam.fwd[0] + (cam.right[0] * (x + 0.5 - W / 2)) / cam.scale + (cam.up[0] * (H / 2 - y - 0.5)) / cam.scale) - who.at[0];
        const py = cam.eye[1] + d * (cam.fwd[1] + (cam.right[1] * (x + 0.5 - W / 2)) / cam.scale + (cam.up[1] * (H / 2 - y - 0.5)) / cam.scale) - who.at[1];
        const r = Math.hypot(px, py);
        if (r < 26) { const k = 1 - 0.5 * (1 - r / 26) ** 0.8; rgb[i * 3] *= k; rgb[i * 3 + 1] *= k; rgb[i * 3 + 2] *= k; }
      }
  }
}
let who1st = null;
function drawShell(s, fit, yaw) {
  const axis = fit.slice(3, 6);
  put(FIT, axis);
  wasm.Across(FIT, yaw, FIT + 12);
  const [front, side] = [3, 6].map((n) => [...new Float32Array(wasm.memory.buffer, FIT + n * 4, 3)]);
  put(ARG, [...fit.slice(0, 3), ...axis, ...front, ...side, fit[6], fit[7], s.colour, s.up, s.left, s.recharging ? 1 : 0, s.broken, s.time, s.seed, s.strength ?? 1, s.detail ?? 2,
    s.inside ? 1 : 0, ...(s.look ?? [0, 0, 0]), s.hits.length, ...s.hits.flatMap((h) => [...unit(h.dir), h.age, h.power])]);
  return wasm.Draw(ARG);
}

// ---- one life of a shield, as the server and the client run it: events are [time, what, share of the points, direction]
const HIT_TIME = 0.55, RAISE = 0.55, LOWER = 0.35;
function stateAt(events, t, colour, seed) {
  let left = 1, on = false, since = -9, broken = -1, recharge = null;
  const hits = [];
  for (const [at, what, share, dir] of events) {
    if (at > t) break;
    if (recharge !== null) { left = Math.min(1, left + (at - recharge) * RECHARGE); recharge = null; }
    if (what === "on" || what === "off") { on = what === "on"; since = at; }
    else if (what === "recharge") recharge = at;
    else if (what === "hit") {
      left = Math.max(0, left - share);
      hits.unshift({ dir, age: t - at, power: Math.min(1, share * 3 + 0.25) });
      if (left <= 0.0001 && broken < 0) broken = at;
    }
  }
  if (recharge !== null) left = Math.min(1, left + (t - recharge) * RECHARGE);
  const part = (t - since) / (on ? RAISE : LOWER);
  const up = since < 0 ? 0 : on ? Math.min(1, part) : Math.max(0, 1 - part);
  return { colour, up, left, recharging: recharge !== null && left < 1, broken: broken < 0 ? -1 : t - broken, time: t, seed, hits: hits.filter((h) => h.age < HIT_TIME || broken >= 0).slice(0, 4) };
}
const RECHARGE = 0.18; // faster than the game's, so that the film is short
const save = (n, img) => writeFileSync(join(folder, typeof n === "number" ? `${String(n).padStart(3, "0")}.png` : `${n}.png`), K.png(img.width, img.height, img.rgba));

export { Scene, fitOf, stateAt, save, model, K, M, unit, add, sub, spin, cross, body, joined, folder, WHAT, OUT };
export const first = (v) => (who1st = v);
