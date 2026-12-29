// Pictures of a view model's animations by the game's eye: contact sheets, close-ups from the side, and frames for a film.
//   node tools/viewanim/sheet.mjs <v_model.mdl> --seq n [--frames a,b,c | --count n | --every] [--cols 4] [--screen 16:9|4:3]
//        [--fov 90] [--width 480] [--orbit yaw,pitch,zoom] [--beside other.mdl] -o out.png
//   node tools/viewanim/sheet.mjs <v_model.mdl> --seq n --film <folder> [--rate 30] [--screen ..] [--fov ..] [--width ..]
// GPL-3.0-or-later.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { render, sequences, png, tile } from "../../SMAK/src/index.mjs";

const args = process.argv.slice(2);
const opt = (k, d) => (args.includes(k) ? args[args.indexOf(k) + 1] : d);
const file = args[0], seq = Number(opt("--seq", 0));
const src = readFileSync(file), info = sequences(src)[seq];
const last = info.frames - 1;
const width = Number(opt("--width", 480));
const orbit = opt("--orbit", null)?.split(",").map(Number);
const look = orbit
  ? { view: "orbit", yaw: orbit[0], pitch: orbit[1], zoom: orbit[2] ?? 1, width, height: Math.round(width * 0.75) }
  : { view: "first", screen: opt("--screen", "16:9"), fov: Number(opt("--fov", 90)), width };
const shot = (mdl, frame) => render(mdl, { ...look, seq, frame });
const film = opt("--film", null);
if (film) {
  mkdirSync(film, { recursive: true });
  const rate = Number(opt("--rate", 30)), n = Math.round((last / info.fps) * rate);
  for (let i = 0; i <= n; i++) {
    const img = shot(src, Math.min(last, (i / rate) * info.fps));
    writeFileSync(`${film}/${String(i).padStart(4, "0")}.png`, png(img.width, img.height, img.rgba));
  }
  console.log(`${n + 1} frames`);
} else {
  const count = Number(opt("--count", 12));
  const frames = opt("--frames", null)?.split(",").map(Number) ?? (args.includes("--every") ? Array.from({ length: last + 1 }, (_, i) => i) : Array.from({ length: count }, (_, i) => Math.round((i * last) / (count - 1))));
  const other = opt("--beside", null);
  const list = other ? [src, readFileSync(other)] : [src];
  const images = list.flatMap((m) => frames.map((f) => shot(m, f)));
  const names = list.flatMap((_, k) => frames.map((f) => `${k ? "WAS " : ""}${info.name} ${f} ${(f / info.fps).toFixed(2)}S`));
  const img = tile(images, Number(opt("--cols", 4)), names);
  writeFileSync(opt("-o", "sheet.png"), png(img.width, img.height, img.rgba));
}
