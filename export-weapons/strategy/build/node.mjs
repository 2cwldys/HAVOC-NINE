// The Strategy mode's resource node (HAVOC 9): a glowing crystalline-ore vent in the ground, about 128 wide. The map places it;
// a refinery is built on it. Two textures: the vent's rock and iron (st_node), and the crystals and the core of the vent
// (st_node_glow, fullbright: it glows in the dark). One skin family (it does not change).
//   st_node.mdl   128 wide (a 64 radius), about 36 tall at the top crystal
import { S, bar, trisOf, propMdl, writeProp, W } from "./lib.mjs";
import { olive, BARE, RUSTBROWN } from "./paint.mjs";
const { fbm, mix, times, step } = W;

const ROCK = [0.3, 0.3, 0.28], ROCK_DARK = [0.16, 0.16, 0.155];
const PAD_R = 64, RIM_R = 40;

// the crystals: [x, y, length, lean (degrees), direction of the lean (degrees), radius]; deterministic
const CRYSTALS = [
  [0, 0, 36, 0, 0, 5.5],
  [-9, 4, 26, 18, 200, 4.5],
  [8, -5, 28, 14, 40, 4.6],
  [-4, -10, 22, 24, 290, 4],
  [5, 10, 24, 22, 120, 4],
  [-13, -6, 17, 30, 250, 3.4],
  [13, 6, 18, 28, 70, 3.4],
];

function node() {
  const up = [0, 0, 1];
  const pl = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
  const body = [];
  const glow = [];
  // the pad: the cracked slab the vent is in, its rim bevelled
  body.push(...trisOf([S.cyl(pl(0, 0, 0), PAD_R, 0, 3, { n: 16, bevel: 0.8 })]));
  // the iron ring round the vent: a ring of short steel beams on the pad
  for (let i = 0; i < 16; i++) {
    const a0 = (i / 16) * Math.PI * 2, a1 = ((i + 1) / 16) * Math.PI * 2;
    const p0 = [RIM_R * Math.cos(a0), RIM_R * Math.sin(a0), 5], p1 = [RIM_R * Math.cos(a1), RIM_R * Math.sin(a1), 5];
    body.push(...trisOf([bar(p0, p1, 4.4, 4.4, { bevel: 0.7 })]));
  }
  // loose rock about the pad's edge
  for (const [x, y, r] of [[50, 20, 6], [-48, -26, 5.5], [24, -52, 6.5], [-30, 46, 5], [44, -34, 4]])
    body.push(...trisOf([S.ball([x, y, 2], r, up, { n: 6 })]));
  // the vent's glowing core, flat in the middle of the ring
  glow.push(...trisOf([S.cyl(pl(0, 0, 0), RIM_R - 4, 2.9, 3.4, { n: 12 })]));
  // the crystals: six-sided, pointed, leaning out of the core
  for (const [x, y, len, lean, dir, r] of CRYSTALS) {
    const t = (lean * Math.PI) / 180, d = (dir * Math.PI) / 180;
    const axis = [Math.sin(t) * Math.cos(d), Math.sin(t) * Math.sin(d), Math.cos(t)];
    const place = S.place([x, y, 3.2], axis, [1, 0, 0]);
    glow.push(...trisOf([S.lathe(place, [[r, 0], [r * 0.85, len * 0.6], [0.2, len]], { n: 6 })]));
  }
  return propMdl({
    name: "st_node",
    parts: [
      { tex: "st_node", tris: body },
      { tex: "st_node_glow", tris: glow },
    ],
    textures: {
      st_node: {
        file: "st_node",
        suffixes: [""],
        paint(axis, a, b) {
          const s = 67;
          const r = Math.hypot(a, b);
          // the top: rock, its crack lines, and the iron ring where the vent's rim is
          if (axis === "z") {
            if (r > RIM_R - 2.5 && r < RIM_R + 2.5) return olive(a, b, s, 0.95, 0.4);
            let c = times(mix(ROCK_DARK, ROCK, fbm(a * 0.2, b * 0.2, s, 3)), 0.9 + 0.2 * (fbm(a * 2, b * 2, s + 3, 2) - 0.5));
            if (Math.abs(fbm(a * 0.25, b * 0.25, s + 9, 3) - 0.5) < 0.012) c = times(c, 0.55); // a crack
            return mix(c, RUSTBROWN, step(0.7, 0.85, fbm(a * 1.5, b * 1.5, s + 12, 3)) * 0.4 * (r > RIM_R ? 1 : 0));
          }
          // the sides: strata of the rock, darker towards the foot, and the steel of the ring
          const strata = 0.85 + 0.25 * (fbm(a * 0.4, b * 3, s + 20, 2) - 0.5);
          return times(mix(ROCK_DARK, ROCK, fbm(a * 0.5, b * 1.2, s + 21, 3)), strata);
        },
      },
      st_node_glow: {
        file: "st_node_glow",
        suffixes: [""],
        flags: 4, // fullbright: the crystals and the core glow in the dark
        paint(axis, a, b) {
          const s = 79;
          const r = Math.hypot(a, b);
          const k = fbm(a * 0.25, b * 0.25 + 0.5 * (axis === "z" ? 1 : 0), s, 2);
          const cyan = [0.42, 0.95, 1.0], violet = [0.72, 0.36, 1.0];
          // the crystal's facets: bands of light that run down a crystal, and its lit tip
          const band = 0.75 + 0.25 * Math.sin((a + b) * 1.7 + k * 4);
          let c = times(mix(cyan, violet, step(0.5, 0.7, k)), band);
          if (axis === "z" && r < RIM_R - 4) c = [0.6, 1, 1]; // the core: the brightest
          return c;
        },
      },
    },
  });
}

export function nodeProp() {
  return { prop: node(), file: "st_node.mdl" };
}

if (process.argv[1] && process.argv[1].endsWith("node.mjs")) {
  const { prop, file } = nodeProp();
  writeProp(prop, file);
}
