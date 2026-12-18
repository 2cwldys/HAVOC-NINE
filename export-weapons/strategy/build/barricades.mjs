// The Strategy mode's barricades (HAVOC 9): the four pieces the engineers build, and the destructible ones the game swaps. Each
// is one model with three skin families: 0 intact, 1 damaged, 2 wrecked (the same triangles, painted worn; the game picks the
// family with the entity's skin). Sizes in units (about an inch; a player is 72 tall):
//   st_barrier.mdl    a concrete jersey barrier, 96 long, 40 tall, olive top, hazard band
//   st_sandbags.mdl   a sandbag wall, 64 long, 40 tall: four courses of bags, two bags deep
//   st_hedgehog.mdl   a steel tank-trap hedgehog, 48 wide (three crossed angle-iron girders)
//   st_scrapwall.mdl  a scrap-metal wall panel, 96 long, 72 tall: posts, corrugated sheets, braces, loose scrap
import { S, bar, block, trisOf, propMdl, writeProp } from "./lib.mjs";
import { concrete, canvas, olive, sheetSteel, hazard, scorch, chips, crack, hole, BARE, RUSTBROWN, OLIVE, rustOf } from "./paint.mjs";
import { W } from "./lib.mjs";
const { fbm, mix, times, step } = W;

// a small deterministic generator, so the scrap is the same every build
const rng = (seed) => () => ((seed = (seed * 16807) % 2147483647) / 2147483647);

/** The wear shared by the barricades: cracks, chips to the base, scorch and holes, by the skin family (0 to 2). */
function wear(c, a, b, s, level, base = [0.66, 0.65, 0.62]) {
  if (level === 0) return c;
  let out = times(c, crack(a, b, s, level));
  const chip = chips(a, b, s + level, 0.12 * level);
  out = mix(out, base, chip * 0.7);
  out = mix(out, RUSTBROWN, chip * step(0.55, 0.8, fbm(a * 3, b * 3, s + 5, 2)) * (level - 0.5) * 0.9);
  out = scorch(out, a, b, s + 3, 0.22 * level);
  if (level === 2) {
    out = hole(out, a, b, 6 + 3 * Math.sin(b), 6, 2.4);
    out = hole(out, a, b, -10 + 2 * Math.cos(a), 4, 1.8);
  }
  return out;
}

// ---- st_barrier: a jersey barrier. Profile (across, up) convex, 24 wide at the foot, 10 at the top, 40 tall.
const BARRIER_PROFILE = [[-12, 0], [12, 0], [10, 12], [5, 40], [-5, 40], [-10, 12]];
function barrier() {
  const pl = S.place([-48, 0, 0], [1, 0, 0], [0, 1, 0]); // along x; the profile's (across, up) on y, z
  const body = trisOf([S.prism(pl, BARRIER_PROFILE, 0, 96)]);
  return propMdl({
    name: "st_barrier",
    parts: [{ tex: "st_barrier", tris: body }],
    textures: {
      st_barrier: {
        file: "st_barrier",
        suffixes: ["", "_dmg", "_wreck"],
        paint(axis, a, b, level) {
          const s = 11;
          if (axis === "z") return wear(olive(a, b, s, 1, 0.45 + 0.2 * level), a, b, s, level, BARE); // the top: olive, rubbed
          if (axis === "x") return wear(times(concrete(a, b, s), 0.95 + 0.05 * step(0.6, 0.75, fbm(a * 0.4, b * 0.4, s, 2))), a, b, s, level); // the ends
          // the sides: concrete, with a hazard band across the upper slope
          if (b > 26 && b < 33) return wear(hazard(a, b, s, 8, 0.2 + 0.3 * level), a, b, s, level);
          return wear(concrete(a, b, s), a, b, s, level);
        },
      },
    },
  });
}

// ---- st_sandbags: four courses of bags (10 tall), two bags deep, each bag 16 long, the ends half-bags, alternate courses offset.
function sandbags() {
  const parts = [];
  const bag = (x0, x1, y0, y1, z0) => trisOf([block(x0, x1, y0, y1, z0, z0 + 10, { bevel: 2.5 })]);
  for (let course = 0; course < 4; course++) {
    const z0 = course * 10;
    const spans = course % 2 === 0
      ? [[-32, -16], [-16, 0], [0, 16], [16, 32]]
      : [[-32, -24], [-24, -8], [-8, 8], [8, 24], [24, 32]];
    for (const [x0, x1] of spans)
      for (const [y0, y1] of [[-9, 0], [0, 9]]) parts.push({ tex: "st_sandbags", tris: bag(x0, x1, y0, y1, z0) });
  }
  const khaki = [0.6, 0.55, 0.39], olivebag = [0.4, 0.41, 0.28];
  return propMdl({
    name: "st_sandbags",
    parts,
    textures: {
      st_sandbags: {
        file: "st_sandbags",
        suffixes: ["", "_dmg", "_wreck"],
        paint(axis, a, b, level) {
          const s = 23;
          const course = Math.floor(b / 10);
          const offset = course % 2 === 0 ? 0 : 8;
          const alt = (Math.floor((a + offset) / 16) + course) % 2 === 0;
          let c = canvas(a, b, s, alt ? khaki : olivebag);
          // torn canvas shows the sand under it; a burnt sack is black
          const torn = chips(a, b, s + level, 0.15 * level);
          c = mix(c, [0.7, 0.6, 0.42], torn * 0.8);
          c = scorch(c, a, b, s + 4, 0.3 * level);
          if (level === 2) c = hole(c, a, b, Math.round(a / 16) * 16 + 4, 5, 2.2);
          return c;
        },
      },
    },
  });
}

// ---- st_hedgehog: three angle-iron girders, each from the ground on one side to the top on the other, through a hub at 18.
function hedgehog() {
  const parts = [];
  const beams = [0, 60, 120].map((deg) => {
    const t = (deg * Math.PI) / 180;
    return [[-22 * Math.cos(t), -22 * Math.sin(t), 0], [22 * Math.cos(t), 22 * Math.sin(t), 36]];
  });
  for (const [g, top] of beams) {
    parts.push({ tex: "st_hedgehog", tris: trisOf([bar(g, top, 4, 4, { bevel: 0.6 })]) });
    parts.push({ tex: "st_hedgehog", tris: trisOf([block(g[0] - 3, g[0] + 3, g[1] - 3, g[1] + 3, 0, 2)]) }); // a foot plate
  }
  parts.push({ tex: "st_hedgehog", tris: trisOf([block(-3.5, 3.5, -3.5, 3.5, 15, 21, { bevel: 1 })]) }); // the hub
  return propMdl({
    name: "st_hedgehog",
    parts,
    textures: {
      st_hedgehog: {
        file: "st_hedgehog",
        suffixes: ["", "_dmg", "_wreck"],
        paint(axis, a, b, level) {
          const s = 37;
          return wear(olive(a, b, s, 1, 0.6 + 0.15 * level), a, b, s, level, BARE);
        },
      },
    },
  });
}

// ---- st_scrapwall: a 96 x 6 x 72 wall. Posts at x = -46, -23, 0, 23, 46; the sheets between them; a sill, a top rail, braces,
// and loose scrap plates across the face.
function scrapwall() {
  const parts = [];
  const add = (solids) => parts.push({ tex: "st_scrapwall", tris: trisOf(solids) });
  add([block(-48, 48, -3, 3, 0, 4, { bevel: 0.8 })]);
  add([block(-48, 48, -3, 3, 70, 72, { bevel: 0.8 })]);
  for (const x of [-46, -23, 0, 23, 46]) add([block(x - 2, x + 2, -3, 3, 4, 70, { bevel: 0.8 })]);
  const posts = [-46, -23, 0, 23, 46];
  for (let i = 0; i < 4; i++) {
    const x0 = posts[i] + 2, x1 = posts[i + 1] - 2;
    add([block(x0, x1, -1, 1, 4, 70)]);                      // the sheet
    for (let z = 10; z < 70; z += 9) add([block(x0, x1, 1, 2.6, z, z + 1.6)]); // corrugation ribs on the face
  }
  add([bar([-46, -3.5, 6], [46, -3.5, 66], 2, 2)]);            // braces across the back
  add([bar([46, -3.5, 6], [-46, -3.5, 66], 2, 2)]);
  const r = rng(7);
  for (let k = 0; k < 7; k++) {                                 // loose scrap: plates set at angles across the face
    const x = -30 + r() * 60, z = 12 + r() * 52, ang = (r() - 0.5) * 1.2, len = 6 + r() * 4;
    const p0 = [x - Math.cos(ang) * len, -4.4 - r() * 0.6, z - Math.sin(ang) * len];
    const p1 = [x + Math.cos(ang) * len, -4.4 - r() * 0.6, z + Math.sin(ang) * len];
    add([bar(p0, p1, 1.4, 1.2, { bevel: 0.3 })]);
  }
  return propMdl({
    name: "st_scrapwall",
    parts,
    textures: {
      st_scrapwall: {
        file: "st_scrapwall",
        suffixes: ["", "_dmg", "_wreck"],
        paint(axis, a, b, level) {
          const s = 53;
          // the panels alternate olive and grey by their place along the wall (21.5 a panel, the posts between)
          const panel = Math.floor((a + 48) / 21.5);
          let c = panel % 2 === 0 ? olive(a, b, s, 1, 0.5 + 0.2 * level) : sheetSteel(a, b, s, 1, -0.3 + 0.25 * level);
          if (axis !== "y") c = sheetSteel(a, b, s, 1, -0.1 + 0.2 * level);
          if (level > 0) c = mix(c, rustOf(a, b, s + 2), step(0.6, 0.8, fbm(a * 2, b * 2, s + 8, 3)) * 0.4 * level);
          return wear(c, a, b, s, level, BARE);
        },
      },
    },
  });
}

/** The four barricades, built: [{ prop, file }]. */
export function barricades() {
  return [
    { prop: barrier(), file: "st_barrier.mdl" },
    { prop: sandbags(), file: "st_sandbags.mdl" },
    { prop: hedgehog(), file: "st_hedgehog.mdl" },
    { prop: scrapwall(), file: "st_scrapwall.mdl" },
  ];
}

if (process.argv[1] && process.argv[1].endsWith("barricades.mjs")) {
  for (const { prop, file } of barricades()) writeProp(prop, file);
}
