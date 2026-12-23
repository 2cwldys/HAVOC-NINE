// The placed turret in more colours, from the two that are there: ts\models\tsm_turret_neutral.mdl (olive, amber lamps).
//
//   node export-weapons/sentrykit/build/turret_neutral.mjs
//
// turret.mjs (export-map/h9_drainage) needs the model it took its rig from, which is not in the repository; but its blue and its red
// picture are the same painting with another hull colour in it, so every texel tells how much hull colour it has (what the two differ by)
// and what else (rust, soot, bare metal). The new picture is the same with this side's hull. Shape, bones, animations stay byte for byte.
// Another side (yellow, green) is one more line in SIDES.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { K } from "./bake.mjs";
import { glowPicture } from "./paints.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const HULL = { blue: [0.2, 0.3, 0.42], red: [0.47, 0.14, 0.1] };            // turret.mjs, SIDES
const SIDES = { neutral: { hull: [0.29, 0.285, 0.2], glow: [1, 0.66, 0.16] } };
const [blue, red] = ["blue", "red"].map((s) => readFileSync(here(`../../../H9XASH/ts/models/tsm_turret_${s}.mdl`)));
const rgbAt = (x, k) => [0, 1, 2].map((c) => x.palette[x.pixels[k] * 3 + c] / 255);
mkdirSync(here("../ts/models"), { recursive: true });
for (const [name, side] of Object.entries(SIDES)) {
  let out = Buffer.from(blue);
  const list = K.readMdl(blue).textures;
  for (let i = 0; i < list.length; i++) {
    const b = K.textureOf(blue, i), r = K.textureOf(red, i), t = list[i];
    let pic;
    if (t.width === 16) pic = glowPicture(side);
    else {
      pic = { width: t.width, height: t.height, rgb: new Uint8Array(t.width * t.height * 3) };
      const d = HULL.blue.map((v, c) => v - HULL.red[c]), dd = d.reduce((s, v) => s + v * v, 0);
      for (let k = 0; k < b.pixels.length; k++) {
        const pb = rgbAt(b, k), pr = rgbAt(r, k), much = Math.max(0, pb.reduce((s, v, c) => s + (v - pr[c]) * d[c], 0) / dd);
        // (under a hundredth is the palettes' rounding, not hull colour)
        pic.rgb.set(pb.map((v, c) => Math.round(255 * Math.min(1, Math.max(0, much < 0.02 ? v : v + much * (side.hull[c] - HULL.blue[c]))))), k * 3);
      }
    }
    // the picture goes where the blue one was: same size, its own palette
    const q = K.indexed(pic, t.name), at = out.readInt32LE(184) + i * 80, data = out.readInt32LE(at + 76);
    Buffer.from(q.pixels).copy(out, data); Buffer.from(q.palette).copy(out, data + t.width * t.height);
  }
  // the model's own name
  const own = `tsm_turret_${name}.mdl`; out.fill(0, 8, 72); out.write(own, 8, "latin1");
  writeFileSync(here(`../ts/models/${own}`), out);
  for (const e of ["goldsrc", "xash"]) { const c = K.check(out, e, { name: own }); console.log(own, e, "errors", c.errors, "warnings", c.warnings); }
}
// its picture beside the two that are there: previews\turret_sheet.png, each 960 wide
const shots = [], names = [];
for (const [name, file] of [["neutral (new)", here("../ts/models/tsm_turret_neutral.mdl")], ["blue (in the game)", here("../../../H9XASH/ts/models/tsm_turret_blue.mdl")], ["red (in the game)", here("../../../H9XASH/ts/models/tsm_turret_red.mdl")]]) {
  const m = readFileSync(file);
  for (const [v, yaw] of [["three quarters", 40], ["side", 90], ["from behind", 215]]) { shots.push(K.render(m, { view: "orbit", yaw, pitch: 10, seq: 1, frame: 0, width: 960, height: 900, zoom: 1.05, background: [128, 136, 142] })); names.push(`${name}, ${v}`); }
}
const sheet = K.tile(shots, 3, names);
writeFileSync(here("../previews/turret_sheet.png"), K.png(sheet.width, sheet.height, sheet.rgba));
