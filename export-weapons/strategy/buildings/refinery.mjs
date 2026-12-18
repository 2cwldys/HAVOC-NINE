// st_refinery.mdl (HAVOC 9 Strategy): a shell over a resource node. An open steel deck (126 square, the vent's opening in the
// middle), four posts, a roof of team-coloured sheet with the vent open under it, two storage tanks, a pumping rig (a walking
// beam with a horsehead and a counterweight), pipes and a glowing core. 126 wide (x and y), 96 tall. Origin: the floor at the
// centre, the node's own (st_node, 126 wide) under it. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, hazard, rustOf, times, stageOf, fbm, mix, step } from "./lib.mjs";

const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
const TANKS = [[38, -30], [-38, 30]];

export function refinery() {
  // the deck: a square of steel, its middle open for the vent (the node's crystals and core show through)
  const deck = [block(-63, 63, -63, -42, 0, 8), block(-63, 63, 42, 63, 0, 8), block(-63, -42, -42, 42, 0, 8), block(42, 63, -42, 42, 0, 8)];
  const posts = [-55, 55].flatMap((x) => [-55, 55].map((y) => block(x - 4, x + 4, y - 4, y + 4, 8, 90)));
  // the roof: four strips round an opening 60 square; team-coloured, it reads from above
  const roof = [block(-63, 63, 30, 63, 90, 96, { bevel: 1.5 }), block(-63, 63, -63, -30, 90, 96, { bevel: 1.5 }), block(-63, -30, -30, 30, 90, 96, { bevel: 1.5 }), block(30, 63, -30, 30, 90, 96, { bevel: 1.5 })];
  const walls = [block(-59, 59, 55, 59, 8, 88), block(-59, -55, -54, 54, 8, 88)]; // the back and the left: corrugated
  // the tanks: a cylinder on the deck, a domed cap, two bands
  const tanks = TANKS.flatMap(([x, y]) => [
    S.cyl(at(x, y, 8), 13, 0, 62, { n: 12 }),
    S.lathe(at(x, y, 70), [[13, 0], [9, 3], [4, 6], [0, 7]], { n: 12 }),
    S.cyl(at(x, y, 8), 13.8, 14, 17, { n: 12 }),
    S.cyl(at(x, y, 8), 13.8, 42, 45, { n: 12 }),
  ]);
  // the pumping rig: an upright, a walking beam, a horsehead and a counterweight
  const rig = [
    block(-18, -12, -6, 6, 8, 64),
    bar([-50, 0, 62], [18, 0, 70], 5, 5),
    block(14, 24, -7, 7, 66, 76),
    block(-56, -46, -10, 10, 40, 58),
  ];
  // the pipes: from each tank to the standpipe, the standpipe, and a branch over to the far tank
  const pipes = [
    S.tube([38, -30, 14], [0, 0, 14], 3.2, { n: 6 }),
    S.tube([-38, 30, 14], [0, 0, 14], 3.2, { n: 6 }),
    S.tube([0, 0, 14], [0, 0, 74], 4, { n: 6 }),
    S.tube([0, 0, 74], [38, -30, 74], 2.6, { n: 6 }),
  ];
  // the glowing parts (fullbright): the core in the opening, a collar on the standpipe, four lamps on the deck's corners
  const glow = [
    S.cyl(at(0, 0, 8), 16, 0, 10, { n: 12 }),
    S.cyl(at(0, 0, 64), 6.5, 0, 12, { n: 10 }),
    ...[[-60, -60], [60, -60], [-60, 60], [60, 60]].map(([x, y]) => S.ball([x, y, 10], 3, [0, 0, 1], { n: 6 })),
  ];
  return {
    name: "st_refinery",
    parts: [
      { tex: "st_refinery", tris: trisOf([...deck, ...posts, ...walls, ...rig]) },
      { tex: "st_refinery_roof", tris: trisOf(roof) },
      { tex: "st_refinery_tank", tris: trisOf(tanks) },
      { tex: "st_refinery_pipe", tris: trisOf(pipes) },
      { tex: "st_refinery_glow", tris: trisOf(glow) },
    ],
    textures: {
      st_refinery: tex("st_refinery", (axis, a, b, f) => {
        const s = 71, stage = stageOf(f);
        if (axis === "z") return wear(hazard(a, b, s, 10, 0.2), a, b, s, stage); // the deck's top: hazard stripes
        return wear(olive(a, b, s, 1, 0.5), a, b, s, stage);
      }),
      st_refinery_roof: tex("st_refinery_roof", (axis, a, b, f) => {
        const s = 73;
        return axis === "z" ? panel(a, b, s, f) : wear(sheetSteel(a, b, s, 0.95, 0.25), a, b, s, stageOf(f));
      }),
      st_refinery_tank: tex("st_refinery_tank", (axis, a, b, f) => {
        const s = 79;
        if (axis !== "z" && b > 20 && b < 25) return wear(hazard(a, b, s, 7, 0.2), a, b, s, stageOf(f)); // a hazard band round each tank
        return panel(a, b, s, f);
      }),
      st_refinery_pipe: tex("st_refinery_pipe", (axis, a, b, f) => {
        const s = 83;
        return olive(a, b, s, 0.9, 0.7).map((v, k) => 0.55 * v + 0.45 * rustOf(a, b, s)[k]);
      }),
      st_refinery_glow: tex("st_refinery_glow", (axis, a, b) => {
        const s = 89;
        const k = fbm(a * 0.25, b * 0.25, s, 2);
        const c = mix([0.42, 0.95, 1.0], [0.72, 0.36, 1.0], step(0.5, 0.7, k));
        return axis === "z" ? [0.6, 1, 1] : c;
      }, 4), // fullbright: it glows in the dark
    },
  };
}
