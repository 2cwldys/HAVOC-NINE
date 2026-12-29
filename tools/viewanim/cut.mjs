// Where the near plane cuts a gun open: the frames in which the game's eye sees the inside of a gun's mesh, and how much of it.
//   node tools/viewanim/cut.mjs <v_model.mdl> --gun <the gun's bone> [--seq 1,14 | all] [--screen 16:9|4:3] [--fov 90] [--over 60] [--arms]
// The arms are left out; --arms asks about them instead: the frames in which a forearm's open end (these arms stop at the elbow) is on
// the screen. A dot is one of a 480 wide picture's; under --over they are not said.
// GPL-3.0-or-later.
import { readFileSync } from "node:fs";
import { render, sequences, bones } from "../../SMAK/src/index.mjs";

const args = process.argv.slice(2);
const opt = (k, d) => (args.includes(k) ? args[args.indexOf(k) + 1] : d);
const mdl = readFileSync(args[0]), list = bones(mdl), all = sequences(mdl);
const root = list.findIndex((b) => b.name === opt("--gun", ""));
if (root < 0) throw new Error(`--gun: one of ${list.map((b) => b.name).join(" ")}`);
const isGun = list.map((_, i) => { let b = i; while (b >= 0 && b !== root) b = list[b].parent; return b === root; });
const which = opt("--seq", "all") === "all" ? all.map((_, i) => i) : opt("--seq").split(",").map(Number);
const arms = args.includes("--arms");
const over = Number(opt("--over", 60));
for (const seq of which) {
  const bad = [];
  for (let frame = 0; frame < all[seq].frames; frame++) {
    const r = render(mdl, { view: "first", screen: opt("--screen", "16:9"), fov: Number(opt("--fov", 90)), width: 480, seq, frame, depth: true, inside: true });
    let n = 0;
    for (const b of r.inside) if (b && isGun[b - 1] !== arms) n++;
    if (n > over) bad.push(`${frame}:${n}`);
  }
  console.log(`${bad.length ? (arms ? "OPEN" : "CUT") : "ok "} ${seq} ${all[seq].name}${bad.length ? "  frame:dots " + bad.join(" ") : ""}`);
}
