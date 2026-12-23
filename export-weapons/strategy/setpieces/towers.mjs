// The two pieces of the broken stack and tower (HAVOC 9's Rustwater set pieces). Both are concrete, sooted, and broken along the top.
//   st_towershell.mdl   a curved shell fragment of a cooling tower: an arc of about 80 degrees on a radius of 120, a wall 12 thick,
//                       256 tall at its highest point, its top broken to an uneven edge; two reinforcing bands (ribs) on its face.
//   st_stackcrown.mdl   the top ring of a broken chimney stack, 192 across (a 12-thick wall, 24 tall, a band at its foot), lying on its
//                       side (tipped 75 degrees), its rim broken unevenly.
// Two skins each: 0 intact (soot runs), 1 damaged (cracks, chips to the aggregate, scorch, a hole).
import { sweepOf, grounded, propMdl, rollX } from "./lib.mjs";
import { towerOf, ironRust } from "./paint.mjs";

const SKINS = ["", "_dmg"];

function towershell() {
  const RC = 120, T = 12;
  const path = Array.from({ length: 7 }, (_, i) => {
    const a = ((-40 + (i * 80) / 6) * Math.PI) / 180;
    return [RC * Math.cos(a), RC * Math.sin(a), 0];
  });
  const TOP = [256, 232, 248, 214, 240, 222, 250]; // the broken top, uneven: each path point's height
  const wall = sweepOf((i) => [[-T / 2, 0], [T / 2, 0], [T / 2, TOP[i]], [0, TOP[i] - 14], [-T / 2, TOP[i] - 4]], path, {});
  const band = (z0) => sweepOf([[-T / 2 - 4, z0], [T / 2 + 4, z0], [T / 2 + 4, z0 + 8], [-T / 2 - 4, z0 + 8]], path, {});
  return grounded([
    { tex: "st_towershell", tris: [...wall, ...band(60), ...band(150)] },
  ]);
}

function stackcrown() {
  const RR = 90, H = 12, W = 6, N = 24;
  const path = Array.from({ length: N }, (_, i) => {
    const a = (2 * Math.PI * i) / N;
    return [RR * Math.cos(a), RR * Math.sin(a), 0];
  });
  const top = (i) => H - (i % 6 === 2 ? 9 : i % 6 === 3 ? 5 : i % 6 === 5 ? 2 : 0); // the rim broken unevenly
  const ring = sweepOf((i) => [[-W, -H], [W, -H], [W, top(i)], [-W, top(i)]], path, { closed: true });
  const foot = sweepOf([[-W - 2, -H], [W + 2, -H], [W + 2, -H + 6], [-W - 2, -H + 6]], path, { closed: true });
  const mid = sweepOf([[-W - 2, -3], [W + 2, -3], [W + 2, 3], [-W - 2, 3]], path, { closed: true });
  const lying = rollX((75 * Math.PI) / 180, 0, 0);
  const parts = [{ tex: "st_stackcrown", tris: ring }, { tex: "st_stackcrown_band", tris: [...foot, ...mid] }];
  return grounded(parts.map((p) => ({ ...p, tris: p.tris.map((t) => t.map((c) => ({ p: lying(c.p) }))) })));
}

export function towers() {
  const shell = propMdl({
    name: "st_towershell",
    parts: towershell(),
    textures: { st_towershell: { file: "st_towershell", suffixes: SKINS, paint: (axis, a, b, level) => towerOf(a, b, 83, level) } },
  });
  const crown = propMdl({
    name: "st_stackcrown",
    parts: stackcrown(),
    textures: {
      st_stackcrown: { file: "st_stackcrown", suffixes: SKINS, paint: (axis, a, b, level) => towerOf(a, b, 89, level) },
      st_stackcrown_band: { file: "st_stackcrown_band", suffixes: SKINS, paint: (axis, a, b, level) => ironRust(a, b, 97, level, 0.6) },
    },
  });
  return [
    { prop: shell, file: "st_towershell.mdl" },
    { prop: crown, file: "st_stackcrown.mdl" },
  ];
}
