// The Strategy mode's capture zone beacon (HAVOC 9): a tall radio mast with a light on its top, about 160 tall. Its team housing is
// the team's colour, by skin: 0 neutral grey, 1 MSR blue, 2 Insurrection red. The lamp on top is fullbright.
//   st_beacon.mdl   28 wide at the pad, 160 tall; three skin families (0 grey, 1 MSR blue, 2 Insurrection red)
import { S, bar, block, trisOf, propMdl, writeProp, W } from "./lib.mjs";
import { olive, sheetSteel, concrete, BARE } from "./paint.mjs";
const { fbm, mix, times, step } = W;

// the housing's colour by skin: neutral grey, MSR blue, Insurrection red (dull, worn paint, not a bright team badge)
const TEAM = [[0.42, 0.43, 0.43], [0.17, 0.32, 0.58], [0.55, 0.14, 0.11]];

function beacon() {
  const body = [], team = [], glow = [], base = [];
  // the pad the mast stands on, concrete
  base.push(...trisOf([block(-14, 14, -14, 14, 0, 4, { bevel: 0.8 })]));
  // the mast: four legs that narrow from the pad to the top, cross frames and diagonal braces between them
  const LEVELS = [4, 28, 52, 76, 100, 124, 148];
  const half = (z) => 12 - (12 - 3.5) * ((z - 4) / 144);
  const corner = (z, sx, sy) => [sx * half(z), sy * half(z), z];
  for (const [sx, sy] of [[1, 1], [-1, 1], [-1, -1], [1, -1]])
    body.push(...trisOf([bar(corner(4, sx, sy), corner(150, sx, sy), 3.2, 3.2)]));
  for (const z of LEVELS.slice(1)) {
    const c = [corner(z, 1, 1), corner(z, -1, 1), corner(z, -1, -1), corner(z, 1, -1)];
    for (let i = 0; i < 4; i++) body.push(...trisOf([bar(c[i], c[(i + 1) % 4], 2.4, 2.4)]));
  }
  // the four faces' corners, as signs: the face f runs from corner f to corner f + 1
  const SIGNS = [[1, 1], [-1, 1], [-1, -1], [1, -1]];
  for (let i = 0; i + 1 < LEVELS.length; i++) {
    const lo = LEVELS[i], hi = LEVELS[i + 1];
    for (let f = 0; f < 4; f++) {
      const [a0, a1] = [SIGNS[f], SIGNS[(f + 1) % 4]];
      // a brace from one corner of the level below to the other corner of the level above, alternately on each face
      const [p0, p1] = (f + i) % 2 === 0 ? [corner(lo, ...a0), corner(hi, ...a1)] : [corner(lo, ...a1), corner(hi, ...a0)];
      body.push(...trisOf([bar(p0, p1, 1.8, 1.8)]));
    }
  }
  // the housing: a box at the team's height on the mast, the one part that takes the team's colour
  team.push(...trisOf([block(-7, 7, -7, 7, 100, 118, { bevel: 1 })]));
  // the lamp housing and its lens on top, and the mast's whip
  body.push(...trisOf([block(-4.5, 4.5, -4.5, 4.5, 146, 152, { bevel: 0.6 })]));
  glow.push(...trisOf([S.cyl(S.place([0, 0, 152], [0, 0, 1], [1, 0, 0]), 3.4, 0, 4, { n: 8, bevel: 0.4 })]));
  body.push(...trisOf([S.tube([0, 0, 156], [0, 0, 160], 0.6, { n: 4 })]));
  return propMdl({
    name: "st_beacon",
    parts: [
      { tex: "st_beacon_base", tris: base },
      { tex: "st_beacon", tris: body },
      { tex: "st_beacon_team", tris: team },
      { tex: "st_beacon_glow", tris: glow },
    ],
    textures: {
      st_beacon_base: {
        file: "st_beacon_base",
        suffixes: [""],
        paint: (axis, a, b) => concrete(a, b, 83),
      },
      st_beacon: {
        file: "st_beacon",
        suffixes: [""],
        paint(axis, a, b) {
          const s = 89;
          // the lattice: olive where the steel shows through, grey steel in the rubs
          return axis === "z" ? sheetSteel(a, b, s, 1, 0.1) : olive(a, b, s, 1, 0.55);
        },
      },
      st_beacon_team: {
        file: "st_beacon_team",
        suffixes: ["", "_blue", "_red"],
        paint(axis, a, b, level) {
          const s = 97;
          const colour = TEAM[level];
          // the housing's sheet, a darker band round it, a light panel in the middle
          const n = 0.9 + 0.16 * (fbm(a * 0.7, b * 0.7, s, 3) - 0.5);
          let c = times(colour, n);
          const edge = Math.abs(b) > 5.5 || Math.abs(a) > 5.5;
          if (edge && axis !== "z") c = times(c, 0.6);
          if (axis === "z") c = times(colour, 0.7);
          return c;
        },
      },
      st_beacon_glow: {
        file: "st_beacon_glow",
        suffixes: [""],
        flags: 4,
        paint(axis, a, b) {
          // the lens: a warm white, with the cell's ribs in it
          const ribs = 0.85 + 0.15 * Math.cos(Math.hypot(a, b) * 2.2);
          return times([1, 0.95, 0.74], ribs);
        },
      },
    },
  });
}

export function beaconProp() {
  return { prop: beacon(), file: "st_beacon.mdl" };
}

if (process.argv[1] && process.argv[1].endsWith("beacon.mjs")) {
  const { prop, file } = beaconProp();
  writeProp(prop, file);
}
