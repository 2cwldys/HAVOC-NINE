// Pictures of one of Strategy's two tools (the Sapper's Torch, the construction kit), as the game shows them:
//   v_<name>_idle.png      first person, the idle, a 16:9 screen at fov 90 (the game's eye: SMAK gameEye)
//   v_<name>_use.png       the same with what the client draws as it is used (reTS/cl_dll/ev_ts.cpp EV_H9StWork): the torch's flame at
//                          its tip and the sparks where it works, the kit's screen and lens lit up
//   v_<name>_draw.png      the draw's middle frame
//   p_<name>_hand_<player>.png   in a player's hands, the p_ model's bones taking the player's of the same name (the engine's bone merge),
//                          the player in idle_twohanded (the "twohanded" grip the weapon's row gives; tool.hold names another, the
//                          medpack's idle_onehanded), from both sides and three quarters in front
//   w_<name>_floor.png     on the floor, from above and from the side
// Called by each tool's previews.mjs.
import { readFileSync, writeFileSync, mkdirSync, existsSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL, fileURLToPath } from "node:url";

const SMAK = fileURLToPath(new URL("../../../SMAK/src/index.mjs", import.meta.url));
const K = await import(pathToFileURL(SMAK).href);

const rgbaOfTex = (src, info, name) => {
  const i = info.textures.findIndex((t) => t.name === name);
  const t = K.textureOf(src, i);
  const rgba = new Uint8Array(t.width * t.height * 4);
  for (let k = 0; k < t.pixels.length; k++) {
    const c = t.pixels[k] * 3;
    rgba.set([t.palette[c], t.palette[c + 1], t.palette[c + 2], 255], k * 4);
  }
  return { ...info.textures[i], rgba, width: t.width, height: t.height };
};
/** posed() triangles whose textures carry their own pixels, so several models can be drawn in one picture. */
function ownTris(src, opts) {
  const info = K.readMdl(src);
  const { tris, pose } = K.posed(src, opts);
  const cache = new Map();
  for (const t of tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!cache.has(n)) cache.set(n, rgbaOfTex(src, info, n));
    t.tex = cache.get(n);
  }
  return { tris, pose, info };
}

/** The p_ model's triangles in the player's hands: each of its bones takes the posed player's bone of that name. */
function heldTris(player, pSrc, seq, frame) {
  const pl = ownTris(player, { seq, frame });
  const pInfo = K.readMdl(pSrc);
  const rest = K.posed(pSrc, { seq: 0, frame: 0 }).pose;
  const pose = pInfo.bones.map((name, b) => {
    const k = pl.info.bones.indexOf(name);
    return k >= 0 ? pl.pose[k] : rest[b];
  });
  return [...pl.tris, ...ownTris(pSrc, { pose }).tris];
}

/** Adds a soft round light to a picture (additive): centre, radius in pixels, colour 0..1, strength. */
function glow(img, cx, cy, r, col, k = 1) {
  const { width, height, rgba } = img;
  for (let y = Math.max(0, Math.floor(cy - r)); y < Math.min(height, Math.ceil(cy + r)); y++)
    for (let x = Math.max(0, Math.floor(cx - r)); x < Math.min(width, Math.ceil(cx + r)); x++) {
      const d = Math.hypot(x - cx, y - cy) / r;
      if (d >= 1) continue;
      const a = k * (1 - d) * (1 - d);
      for (let c = 0; c < 3; c++) rgba[(y * width + x) * 4 + c] = Math.min(255, rgba[(y * width + x) * 4 + c] + 255 * col[c] * a);
    }
}
/** A spark: a short bright streak from (x0, y0) of length len along angle a. */
function streak(img, x0, y0, a, len, col) {
  for (let s = 0; s < len; s += 0.5) {
    const x = Math.round(x0 + Math.cos(a) * s), y = Math.round(y0 + Math.sin(a) * s);
    if (x < 0 || y < 0 || x >= img.width || y >= img.height) continue;
    const k = 1 - s / len;
    for (let c = 0; c < 3; c++) img.rgba[(y * img.width + x) * 4 + c] = Math.min(255, img.rgba[(y * img.width + x) * 4 + c] + 255 * col[c] * k);
  }
}
/** Where a point of the view model lands on a first-person picture (the eye at 0, looking along +x, y to the left). */
function project(p, eye, width, height) {
  const f = width / 2 / Math.tan((eye.fov * Math.PI) / 360);
  return [width / 2 - (p[1] / p[0]) * f, height / 2 - (p[2] / p[0]) * f];
}
let seed = 7;
const rnd = () => ((seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648);

/**
 * tool: { name, kind: "torch" | "kit" | "medpack", hold (the player's idle sequence, default idle_twohanded), dir (its ts/models/h9), out (the previews folder), players: [[label, path]...],
 *         drawSeq (the draw's sequence), screen (the kit: its screen's middle in the view model's space, design.mjs's v_gun.json) }
 */
export function previews(tool) {
  const { name, kind, dir, out, players, drawSeq } = tool;
  mkdirSync(out, { recursive: true });
  const save = (file, img) => { writeFileSync(join(out, file), K.png(img.width, img.height, img.rgba)); return join(out, file); };
  const written = [];
  const v = readFileSync(join(dir, `v_${name}.mdl`));
  const p = readFileSync(join(dir, `p_${name}.mdl`));
  const w = readFileSync(join(dir, `w_${name}.mdl`));
  const eye = K.gameEye({ screen: "16:9", fov: 90, width: 1280 });
  const first = { view: "first", screen: "16:9", fov: 90, width: 1280 };

  written.push(save(`v_${name}_idle.png`, K.render(v, { ...first, seq: 0, frame: 0 })));
  // in use: the client's effects drawn where its attachment 0 (the tip, the lens) lands
  {
    const img = K.render(v, { ...first, seq: 0, frame: 0 });
    const { pose } = K.posed(v, { seq: 0, frame: 0 });
    const att = K.attachments(v)[0];
    const tip = K.apply34(pose[att.bone], att.pos);
    const [sx, sy] = project(tip, eye, img.width, img.height);
    if (kind === "torch") {
      // the flame: a white core in an orange body and a blue-white halo (the dim muzzle sprite tinted, and the light)
      glow(img, sx, sy, 150, [0.35, 0.45, 0.75], 0.5);
      glow(img, sx, sy, 60, [1, 0.6, 0.25], 0.9);
      glow(img, sx, sy, 22, [1, 0.95, 0.85], 1);
      // the sparks off what it works on, just ahead of the tip, and the hot spot there
      const hx = sx - 18, hy = sy + 10;
      glow(img, hx, hy, 70, [1, 0.55, 0.2], 0.7);
      for (let i = 0; i < 70; i++) {
        const a = -Math.PI / 2 + (rnd() - 0.5) * Math.PI * 1.6 + (rnd() < 0.5 ? Math.PI : 0) * 0.3;
        streak(img, hx, hy, a + Math.PI * (rnd() < 0.35 ? 1 : 0), 10 + rnd() * 70, rnd() < 0.5 ? [1, 0.85, 0.4] : [1, 0.6, 0.2]);
      }
    } else if (kind === "medpack") {
      // the medpack: the emitter ring glows and the heal beam (the client's green beam and motes, ev_ts.cpp EV_H9StWork) leaves its
      // nozzle toward a teammate ahead, a little left of the middle of the screen
      const tx = img.width * 0.47, ty = img.height * 0.46;
      glow(img, sx, sy, 90, [0.2, 1, 0.5], 0.6);
      glow(img, sx, sy, 24, [0.7, 1, 0.85], 1);
      for (let s = 0; s <= 1; s += 0.004) {
        const x = sx + (tx - sx) * s, y = sy + (ty - sy) * s + Math.sin(s * 18) * 6 * (1 - s);
        glow(img, x, y, 9 - 5 * s, [0.3, 1, 0.55], 0.5);
      }
      for (let i = 0; i < 40; i++) {
        const s = rnd(), x = sx + (tx - sx) * s + (rnd() - 0.5) * 40, y = sy + (ty - sy) * s + (rnd() - 0.5) * 40;
        glow(img, x, y, 3 + rnd() * 4, [0.5, 1, 0.7], 0.9);
      }
      glow(img, tx, ty, 120, [0.2, 0.9, 0.45], 0.45);
      if (tool.screen) {
        const [qx, qy] = project(tool.screen, eye, img.width, img.height);
        glow(img, qx, qy, 50, [0.2, 1, 0.5], 0.35);
      }
    } else {
      // the kit: the screen's light comes up and the lens throws its cyan light ahead
      glow(img, sx, sy, 120, [0.25, 0.75, 1], 0.55);
      glow(img, sx, sy, 30, [0.7, 0.95, 1], 0.9);
      if (tool.screen) {
        const [qx, qy] = project(tool.screen, eye, img.width, img.height);
        glow(img, qx, qy, 110, [0.2, 0.7, 1], 0.45);
      }
    }
    written.push(save(`v_${name}_use.png`, img));
  }
  {
    const seqs = K.sequences(v);
    const d = seqs[drawSeq];
    written.push(save(`v_${name}_draw.png`, K.render(v, { ...first, seq: drawSeq, frame: Math.floor(d.frames * 0.55) })));
  }
  // in a player's hands
  for (const [label, file] of players) {
    if (!existsSync(file)) continue;
    const player = readFileSync(file);
    const shots = [];
    const hold = tool.hold ?? "idle_twohanded";
    for (const [seq, view] of [[hold, { view: "side", yaw: 180 }], [hold, { view: "orbit", yaw: 40, pitch: 8 }], [hold, { view: "side" }]]) {
      const tris = heldTris(player, p, seq, 0);
      shots.push(K.render(null, { ...view, tris, width: 640, height: 720, background: [96, 98, 104] }));
    }
    const sheet = K.tile(shots, 3, ["right side", "three quarters, in front", "left side"]);
    written.push(save(`p_${name}_hand_${label}.png`, sheet));
  }
  // on the floor
  {
    const a = K.render(w, { view: "top", width: 640, height: 480 });
    const b = K.render(w, { view: "side", ground: "low", width: 640, height: 480 });
    written.push(save(`w_${name}_floor.png`, K.tile([a, b], 2, ["from above", "from the side"])));
  }
  return written;
}
