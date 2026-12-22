// Draws st_parachute.mdl as the game will, with a soldier hanging under it (a player model from the game's own folder, at the
// player's origin: the parachute's origin is (-9, 0, +12) from it): previews/sheet.png (both colours: side, front, from below, three
// quarters), previews/movement.png (open and close) and previews/details.png (the harness, the neutral skin).
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
const HERE = dirname(fileURLToPath(import.meta.url)), DIR = join(HERE, ".."), ROOT = join(DIR, "../../..");
const K = await import(pathToFileURL(join(process.env.SMAK_DIR ?? join(ROOT, "SMAK"), "src/index.mjs")).href);
const { readMdl, posed, textureOf, sequences, render, tile, png } = K;

/** A model's triangles, each texture with its own pixels, so that several models are drawn in one picture. */
function own(src, o) {
  const info = readMdl(src), r = posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], x.flags & 64 && x.pixels[k] === 255 ? 0 : 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return r.tris;
}
const chute = readFileSync(join(DIR, "st_parachute.mdl"));
const soldier = (name) => {
  const m = readFileSync(join(ROOT, "H9XASH/ts/models/player", name, `${name}.mdl`));
  const tris = own(m, { seq: Math.max(0, sequences(m).findIndex((s) => s.name === "morfy_jump")), frame: 0 });
  for (const t of tris) for (const c of t.c) c.p = c.p.map((v, k) => v + [9, 0, -12][k]);
  return tris;
};
const MEN = { 0: "MSR_Recon", 1: "MSR_Recon", 2: "ins_proletarian" }, BG = [128, 136, 142];
const shot = (skin, seq, frame, o) => render(null, { tris: [...own(chute, { seq, frame, skin }), ...soldier(MEN[skin])], view: "orbit", background: BG, width: 720, height: 620, zoom: 1.15, target: [0, 0, 60], ...o });
const save = (file, cells, cols, names) => { const t = tile(cells, cols, names); writeFileSync(join(DIR, "previews", file), png(t.width, t.height, t.rgba)); };
mkdirSync(join(DIR, "previews"), { recursive: true });
const V = [["three quarters", { yaw: 38, pitch: 12 }], ["side", { yaw: 90, pitch: 0 }], ["front", { yaw: 0, pitch: 0 }], ["from below", { yaw: 25, pitch: -52 }]];
save("sheet.png", [1, 2].flatMap((s) => V.map(([, o]) => shot(s, 1, 0, o))), 4, [1, 2].flatMap((s) => V.map(([n]) => `${s === 1 ? "MSR (skin 1)" : "Insurgents (skin 2)"}: ${n}`)));
const small = { width: 480, height: 420, yaw: 40, pitch: 5 }, open = [0, 3, 5, 7, 9, 15], close = [0, 3, 5, 7, 9, 12];
save("movement.png", [...open.map((f) => shot(1, 0, f, small)), ...close.map((f) => shot(2, 2, f, small))], 6, [...open.map((f) => `open, frame ${f}`), ...close.map((f) => `close, frame ${f}`)]);
save("details.png", [shot(1, 1, 0, { yaw: 205, pitch: 8, zoom: 4.2, target: [6, 0, 10] }), shot(2, 1, 0, { yaw: 25, pitch: 8, zoom: 4.2, target: [6, 0, 10] }), shot(0, 1, 0, { yaw: 38, pitch: 12 }), shot(0, 1, 0, { yaw: 25, pitch: -52 })], 4,
  ["harness, back", "harness, front", "neutral (skin 0), for tinting", "neutral, from below"]);
