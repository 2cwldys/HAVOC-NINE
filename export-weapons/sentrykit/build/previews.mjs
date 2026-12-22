// The sentry kit's pictures in previews\ (SMAK's renderer; the game's first-person eye: 16:9, fov 90, as gameEye gives it). The skins:
// 0 neutral (olive, amber lamp), 1 blue (Republic), 2 red (Insurrection). Every picture is from the current build; the folder is cleared first.
//   node export-weapons/sentrykit/build/previews.mjs [--out <folder>]
//   v_sentrykit_idle_<skin>.png          first person, 1280 x 720, the idle (frame 0), skins neutral, blue and red
//   v_sentrykit_draw_middle.png          the draw's middle frame (neutral)
//   v_sentrykit_place_middle.png         the place's push (its peak, frame 8) (neutral)
//   v_sentrykit_holster_middle.png       the holster's frame 8 (neutral)
//   p_sentrykit_hand_<player>_<skin>.png in a player's hands: the p_ model's bones take the player's of the same name, the player in
//                                        idle_twohanded, from the right, three quarters in front and the left
//   w_sentrykit_floor_<skin>.png         on the floor, from above and from the side
//   sentrykit_beside_turret.png          the packed kit (neutral, on the floor) beside the placed turret (blue, at rest)
// Takes the heavy-job lock (export-map/heavy.mjs).
import { readFileSync, writeFileSync, mkdirSync, existsSync, readdirSync, unlinkSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { heavyLock } from "../../../export-map/heavy.mjs";

heavyLock("sentrykit previews (export-weapons/sentrykit/build/previews.mjs)");
const K = await import(pathToFileURL(fileURLToPath(new URL("../../../SMAK/src/index.mjs", import.meta.url))).href);
const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const a = process.argv.slice(2);
const out = a.includes("--out") ? a[a.indexOf("--out") + 1] : here("../previews");
const dir = here("../ts/models/h9");
const players = here("../../../H9XASH/ts/models/player");
const turretFile = here("../../../H9XASH/ts/models/tsm_turret_blue.mdl");
mkdirSync(out, { recursive: true });
for (const f of readdirSync(out)) if (f.endsWith(".png")) unlinkSync(join(out, f));

const SKINS = [["neutral", 0], ["blue", 1], ["red", 2]];
const save = (file, img) => { writeFileSync(join(out, file), K.png(img.width, img.height, img.rgba)); return join(out, file); };
const v = readFileSync(join(dir, "v_sentrykit.mdl"));
const p = readFileSync(join(dir, "p_sentrykit.mdl"));
const w = readFileSync(join(dir, "w_sentrykit.mdl"));
const first = { view: "first", screen: "16:9", fov: 90, width: 1280, height: 720 };
const written = [];

// first person: the idle in all three skins, then the middle of the draw, the place's push and the holster (neutral)
const seqIndex = (name) => K.sequences(v).findIndex((s) => s.name === name);
const midOf = (name) => Math.floor(K.sequences(v)[seqIndex(name)].frames / 2);
for (const [name, skin] of SKINS) written.push(save(`v_sentrykit_idle_${name}.png`, K.render(v, { ...first, seq: 0, frame: 0, skin })));
written.push(save("v_sentrykit_draw_middle.png", K.render(v, { ...first, seq: seqIndex("draw"), frame: midOf("draw"), skin: 0 })));
written.push(save("v_sentrykit_place_middle.png", K.render(v, { ...first, seq: seqIndex("place"), frame: 8, skin: 0 })));
written.push(save("v_sentrykit_holster_middle.png", K.render(v, { ...first, seq: seqIndex("holster"), frame: 8, skin: 0 })));

// the same models' tris, each texture given its own pixels, so several models can be drawn in one picture
function ownTris(src, opts) {
  const info = K.readMdl(src);
  const { tris, pose } = K.posed(src, opts);
  const cache = new Map();
  for (const t of tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!cache.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n);
      const tx = K.textureOf(src, i);
      const rgba = new Uint8Array(tx.width * tx.height * 4);
      for (let k = 0; k < tx.pixels.length; k++) {
        const c = tx.pixels[k] * 3;
        rgba.set([tx.palette[c], tx.palette[c + 1], tx.palette[c + 2], 255], k * 4);
      }
      cache.set(n, { ...info.textures[i], rgba, width: tx.width, height: tx.height });
    }
    t.tex = cache.get(n);
  }
  return { tris, pose, info };
}
/** The p_ model's triangles in the player's hands: each of its bones takes the posed player's bone of that name. */
function heldTris(player, pSrc, seq, frame, skin) {
  const pl = ownTris(player, { seq, frame });
  const pInfo = K.readMdl(pSrc);
  const rest = K.posed(pSrc, { seq: 0, frame: 0 }).pose;
  const pose = pInfo.bones.map((name, b) => {
    const k = pl.info.bones.indexOf(name);
    return k >= 0 ? pl.pose[k] : rest[b];
  });
  return [...pl.tris, ...ownTris(pSrc, { pose, skin }).tris];
}

// in a player's hands, in each skin (the two-handed grip the MP5K's row gives)
for (const [label, file] of [["merc", `${players}/merc/merc.mdl`], ["MSR_Recon", `${players}/MSR_Recon/MSR_Recon.mdl`], ["RHEngineer", `${players}/RHEngineer/RHEngineer.mdl`]]) {
  if (!existsSync(file)) continue;
  const player = readFileSync(file);
  for (const [skinName, skin] of SKINS) {
    const shots = [];
    for (const view of [{ view: "side", yaw: 180 }, { view: "orbit", yaw: 40, pitch: 8 }, { view: "side" }]) {
      const tris = heldTris(player, p, "idle_twohanded", 0, skin);
      shots.push(K.render(null, { ...view, tris, width: 640, height: 720, background: [96, 98, 104] }));
    }
    written.push(save(`p_sentrykit_hand_${label}_${skinName}.png`, K.tile(shots, 3, ["right side", "three quarters, in front", "left side"])));
  }
}

// on the floor, in each skin: from above and from the side
for (const [skinName, skin] of SKINS) {
  const a1 = K.render(w, { view: "top", width: 640, height: 480, skin });
  const b1 = K.render(w, { view: "side", ground: "low", width: 640, height: 480, skin });
  written.push(save(`w_sentrykit_floor_${skinName}.png`, K.tile([a1, b1], 2, ["from above", "from the side"])));
}

// the packed kit (neutral, on the floor) beside the placed turret (blue, at rest): the turret at the origin, the kit to its right
{
  const turret = ownTris(readFileSync(turretFile), { seq: 0, frame: 0 }).tris;
  const kit = ownTris(w, { seq: 0, frame: 0, skin: 0 }).tris;
  const shift = (tris, dx, dy) => { for (const t of tris) for (const c of t.c) c.p = [c.p[0] + dx, c.p[1] + dy, c.p[2]]; return tris; };
  const kitBox = (() => {
    const xs = kit.flatMap((t) => t.c.map((c) => c.p));
    return [0, 1].map((k) => (Math.min(...xs.map((q) => q[k])) + Math.max(...xs.map((q) => q[k]))) / 2);
  })();
  shift(kit, -kitBox[0] + 52, -kitBox[1] - 6);
  const all = [...turret, ...kit];
  const views = [{ view: "side", yaw: 0, ground: "low" }, { view: "orbit", yaw: 32, pitch: 12 }, { view: "top" }];
  const shots = views.map((o) => K.render(null, { ...o, tris: all, width: 640, height: 640, background: [96, 98, 104] }));
  written.push(save("sentrykit_beside_turret.png", K.tile(shots, 3, ["side, the floor's line", "three quarters", "from above"])));
}

for (const f of written) console.log(f);
