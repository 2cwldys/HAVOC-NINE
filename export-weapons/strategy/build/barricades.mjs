// The Strategy mode's barricades (HAVOC 9): the four pieces the engineers build, and the destructible ones the game swaps. Each
// is one model with three skin families: 0 intact, 1 damaged, 2 wrecked (the same triangles, painted worn; the game picks the
// family with the entity's skin). Sizes in units (about an inch; a player is 72 tall):
//   st_barrier.mdl    a concrete jersey barrier, 96 long, 24 wide, 40 tall: chamfered ends, forklift slots at its foot, two steel
//                     lifting loops on top, a hazard band, a stencilled number, an orange reflector
//   st_sandbags.mdl   a sandbag wall, 64 long, 18 deep, 40 tall: four courses of bags, two bags deep, each bag a little different
//                     (its size, its sag), khaki and olive sacks, tied ends, dirt
//   st_hedgehog.mdl   a steel tank-trap hedgehog, 48 wide, 43 deep, 39 tall: three crossed girders of angle iron (an L section,
//                     its two legs), gusset plates at the crossing, foot plates
//   st_scrapwall.mdl  a scrap-metal wall panel, 96 long, 8.5 thick, 72 tall: posts, four corrugated sheets (olive, grey, a rusted
//                     one, one hazard-painted with a stencil), braces, a sill and top rail, loose scrap plates
// The layout is build/lib.mjs's packed one (each texture on its own triangles, a zone for each way a face looks).
import { S, bar, block, trisOf, propMdl, writeProp } from "./lib.mjs";
import { concrete, canvas, olive, sheetSteel, hazard, scorch, chips, crack, hole, BARE, RUSTBROWN, OLIVE, YELLOW, BLACK, rustOf } from "./paint.mjs";
import { W } from "./lib.mjs";
const { fbm, mix, times, step, noise } = W;

// a small deterministic generator, so the scrap is the same every build
const rng = (seed) => () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
const SUF = ["", "_dmg", "_wreck"];

/** The wear shared by the barricades: cracks, chips to the base, scorch and holes, by the skin family (0 to 2). */
function wear(c, a, b, s, level, base = [0.66, 0.65, 0.62]) {
  if (level === 0) return c;
  let out = times(c, crack(a, b, s, level));
  const chip = chips(a, b, s + level, 0.12 * level);
  out = mix(out, base, chip * 0.7);
  out = mix(out, RUSTBROWN, chip * step(0.55, 0.8, fbm(a * 3, b * 3, s + 5, 2)) * (level - 0.5) * 0.9);
  out = scorch(out, a, b, s + 3, 0.22 * level);
  // strikes: a few at the first stage, many at the worst
  const C = 7, ca = Math.floor(a / C), cb = Math.floor(b / C);
  for (let i = -1; i <= 1; i++)
    for (let j = -1; j <= 1; j++) {
      if (W.rand(ca + i, cb + j, s + 70) > (level === 2 ? 0.22 : 0.05)) continue;
      const x = (ca + i + W.rand(ca + i, cb + j, s + 73)) * C, y = (cb + j + W.rand(ca + i, cb + j, s + 74)) * C;
      out = hole(out, a, b, x, y, 0.6 + (level === 2 ? 1.2 : 0.5) * W.rand(ca + i, cb + j, s + 75));
    }
  return out;
}
/** A stencilled digit or letter, 5 by 7, h tall, centred on (ca, cb); `m` -1 mirrors it (a face seen with a running left). */
const GLYPH = { 0: "01110100011001110101110011000101110", 1: "00100011000010000100001000010001110", 2: "01110100010000100110010001000011111", 3: "11110000010000101110000010000111110", 4: "00010001100101010010111110001000010", 7: "11111000010001000100010000100001000", 9: "01110100011000101111000010001001100", "-": "00000000000000011111000000000000000", E: "11111100001000011110100001000011111", K: "10001100101010011000101001001010001", O: "01110100011000110001100011000101110", P: "11110100011000111110100001000010000", T: "11111001000010000100001000010000100", U: "10001100011000110001100011000101110", H: "10001100011000111111100011000110001", " ": "00000000000000000000000000000000000" }; // prettier-ignore
function stencil(a, b, text, ca, cb, h, m = 1) {
  const cell = h / 7, w = text.length * 6 - 1;
  const col = Math.floor(((a - ca) * m) / cell + w / 2), row = Math.floor((cb + h / 2 - b) / cell);
  if (col < 0 || row < 0 || row >= 7 || col >= w || col % 6 === 5) return false;
  const g = GLYPH[text[Math.floor(col / 6)]];
  return !!g && g[row * 5 + (col % 6)] === "1";
}
const mir = (axis, sign) => (axis === "y" ? -sign : axis === "x" ? sign : 1);
/** A flat plate of the shape a gusset or a scrap: a box along p0 -> p1, w across and t thick. */
const plate = (p0, p1, w, t, o) => bar(p0, p1, w, t, o);

// ---- st_barrier: a jersey barrier. Profile (across, up) convex, 24 wide at the foot, 10 at the top, 40 tall. The ends chamfered
// (the profile shrunk over the last 4 units), forklift slots cut by paint, two lifting loops.
const BARRIER_PROFILE = [[-12, 0], [12, 0], [10, 12], [5, 40], [-5, 40], [-10, 12]];
function barrier() {
  const pl = S.place([0, 0, 0], [1, 0, 0], [0, 1, 0]); // along x; the profile's (across, up) on y, z
  const shrink = (k) => BARRIER_PROFILE.map(([y, z]) => [y * k, z === 0 ? 0 : z - (1 - k) * 22]);
  const body = S.loft(pl, [{ z: -48, poly: shrink(0.88) }, { z: -44, poly: BARRIER_PROFILE }, { z: 44, poly: BARRIER_PROFILE }, { z: 48, poly: shrink(0.88) }]);
  const loops = [-30, 30].flatMap((x) => [bar([x - 4, 0, 36.5], [x - 3, 0, 39.3], 1.2, 1.2), bar([x - 3, 0, 39.3], [x + 3, 0, 39.3], 1.2, 1.2), bar([x + 3, 0, 39.3], [x + 4, 0, 36.5], 1.2, 1.2)]);
  return propMdl({
    name: "st_barrier",
    layout: "packed",
    parts: [{ tex: "st_barrier", tris: trisOf([body]) }, { tex: "st_barrier_loop", tris: trisOf(loops) }],
    textures: {
      st_barrier: {
        file: "st_barrier",
        suffixes: SUF,
        paint(axis, a, b, level, sign) {
          const s = 11, m = mir(axis, sign);
          if (axis === "z") return wear(times(olive(a, b, s, 1, 0.45 + 0.2 * level), 0.95), a, b, s, level, BARE); // the top: olive, rubbed
          let c = concrete(a, b, s, 1.02);
          c = mix(c, [0.3, 0.26, 0.2], 0.5 * Math.max(0, 1 - b / 10) * (0.6 + 0.4 * fbm(a * 0.2, b * 0.3, s + 3, 3))); // dirt at the foot
          if (axis === "x") return wear(c, a, b, s, level);
          // the sides: forklift slots, the hazard band, a number, a reflector, rust under the loops
          if (b < 5 && Math.abs(Math.abs(a) - 24) < 7) return wear([0.06, 0.06, 0.05], a, b, s, level);
          if (b > 26 && b < 33) c = hazard(a, b, s, 8, 0.2 + 0.3 * level);
          else if (stencil(a, b, "H9-7", -18, 18, 7, m)) c = times(c, 0.35);
          if (Math.abs(a - 36) < 2.4 && Math.abs(b - 18) < 2.4) c = [0.95, 0.42, 0.06];
          c = mix(c, RUSTBROWN, Math.abs(Math.abs(a) - 30) < 4 && b > 22 ? 0.4 * step(0.4, 0.7, noise(a * 1.4, b * 0.2, s + 6)) : 0);
          return wear(c, a, b, s, level);
        },
      },
      st_barrier_loop: { file: "st_barrier_loop", suffixes: [""], size: 32, paint: (axis, a, b) => mix(rustOf(a, b, 13), [0.25, 0.24, 0.22], 0.4) },
    },
  });
}

// ---- st_sandbags: four courses of bags (10 tall), two bags deep, each bag 16 long, the ends half-bags, alternate courses offset;
// each bag's own size and sag from the generator, its corners rounded by its bevels.
function sandbags() {
  const tris = [], r = rng(5);
  for (let course = 0; course < 4; course++) {
    const z0 = course * 10;
    const spans = course % 2 === 0 ? [[-32, -16], [-16, 0], [0, 16], [16, 32]] : [[-32, -24], [-24, -8], [-8, 8], [8, 24], [24, 32]];
    for (const [x0, x1] of spans)
      for (const [y0, y1] of [[-9, 0], [0, 9]]) {
        const j = () => (r() - 0.5) * 0.9, top = z0 + 10.4 - r() * 0.8;
        const ex = (x, k) => (Math.abs(x) >= 32 ? x : x + j() + k); // the wall's own ends and faces stay true to its size
        const ey = (y, k) => (Math.abs(y) >= 9 ? y : y + k);
        tris.push(...trisOf([block(ex(x0, 0.3), ex(x1, -0.3), ey(y0, 0.3 + Math.abs(j()) * 0.5), ey(y1, -0.3 - Math.abs(j()) * 0.5), z0, Math.min(40, top), { bevel: 2.6 })]));
      }
  }
  const khaki = [0.6, 0.55, 0.39], olivebag = [0.4, 0.41, 0.28];
  return propMdl({
    name: "st_sandbags",
    layout: "packed",
    parts: [{ tex: "st_sandbags", tris }],
    textures: {
      st_sandbags: {
        file: "st_sandbags",
        suffixes: SUF,
        paint(axis, a, b, level) {
          const s = 23;
          const course = Math.floor(b / 10);
          const offset = course % 2 === 0 ? 0 : 8;
          const alt = W.rand(Math.floor((a + offset) / 16), course, s) < 0.55;
          let c = canvas(a, b, s, alt ? khaki : olivebag);
          if (axis !== "z") c = times(c, 0.8 + 0.3 * (((b / 10) % 1 + 1) % 1)); // each bag lit on its top, in shade at its foot
          const tie = (((a + offset) % 16) + 16) % 16;
          if (axis !== "z" && (tie < 1.2 || tie > 14.8) && Math.abs((((b / 10) % 1) + 1) % 1 - 0.5) < 0.2) c = times(c, 0.55); // the tied ends
          c = mix(c, [0.4, 0.34, 0.24], 0.4 * Math.max(0, 1 - b / 9) * fbm(a * 0.3, b, s + 2, 2)); // dirt splashed up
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

// ---- st_hedgehog: three angle-iron girders (an L: two legs 4 wide, 1 thick), each from the ground on one side to the top on the
// other, through a hub at 18 where gussets join them; a foot plate under each foot.
function hedgehog() {
  const steel = [];
  const beams = [0, 60, 120].map((deg) => {
    const t = (deg * Math.PI) / 180;
    return [[-21.7 * Math.cos(t), -21.7 * Math.sin(t), 0], [21.7 * Math.cos(t), 21.7 * Math.sin(t), 35.3]];
  });
  for (const [g, top] of beams) {
    const d = [top[0] - g[0], top[1] - g[1], 0], L = Math.hypot(d[0], d[1]), side = [-d[1] / L, d[0] / L, 0];
    // the L: one leg upright (along up), one lying across (along `side`), sharing the heel
    steel.push(S.beam(g, top, 4.2, 1.1, [0, 0, 1], { bevel: 0.3 }));
    const off = (p) => [p[0] + side[0] * 1.6, p[1] + side[1] * 1.6, p[2] - 1.6];
    steel.push(S.beam(off(g), off(top), 1.1, 4.2, [0, 0, 1], { bevel: 0.3 }));
    steel.push(block(g[0] - 3.2, g[0] + 3.2, g[1] - 3.2, g[1] + 3.2, 0, 1.6, { bevel: 0.4 })); // a foot plate
  }
  steel.push(block(-4, 4, -4, 4, 14.5, 21.5, { bevel: 1.2, cut: 1.5 })); // the hub, its corners cut
  for (const deg of [30, 90, 150]) {
    const t = (deg * Math.PI) / 180;
    steel.push(plate([-6 * Math.cos(t), -6 * Math.sin(t), 18], [6 * Math.cos(t), 6 * Math.sin(t), 18], 7, 0.8)); // gussets
  }
  return propMdl({
    name: "st_hedgehog",
    layout: "packed",
    parts: [{ tex: "st_hedgehog", tris: trisOf(steel) }],
    textures: {
      st_hedgehog: {
        file: "st_hedgehog",
        suffixes: SUF,
        paint(axis, a, b, level) {
          const s = 37;
          // olive paint worn through to rusting iron, a hazard band near the top of each girder, rivets
          let c = olive(a, b, s, 1, 0.6 + 0.15 * level);
          if (b > 28 && b < 32) c = hazard(a, b, s, 4, 0.4);
          if (((((a * 0.7 + b) / 3) % 1) + 1) % 1 < 0.12 && Math.abs(b - 18) < 6) c = times(c, 1.5);
          c = mix(c, rustOf(a, b, s), step(0.55, 0.8, fbm(a * 0.6, b * 0.6, s + 5, 3)) * (0.35 + 0.25 * level));
          return wear(c, a, b, s, level, BARE);
        },
      },
    },
  });
}

// ---- st_scrapwall: a 96 x 6 x 72 wall. Posts at x = -46, -23, 0, 23, 46; the sheets between them, each a little off plumb; a sill,
// a top rail, braces, and loose scrap plates across the face.
function scrapwall() {
  const frame = [], sheets = [], scrap = [];
  frame.push(block(-48, 48, -3, 3, 0, 4, { bevel: 0.8 }), block(-48, 48, -3, 3, 70, 72, { bevel: 0.8 }));
  const posts = [-46, -23, 0, 23, 46];
  for (const x of posts) frame.push(block(x - 2, x + 2, -3, 3, 4, 70, { bevel: 0.8 }));
  const r = rng(7);
  for (let i = 0; i < 4; i++) {
    const x0 = posts[i] + 2, x1 = posts[i + 1] - 2, lean = (r() - 0.5) * 0.9;
    sheets.push(S.loft(S.place([0, 0, 0], [0, 0, 1], [1, 0, 0]), [
      { z: 4, poly: [[x0, -1], [x1, -1], [x1, 1], [x0, 1]] },
      { z: 70, poly: [[x0, -1 + lean], [x1, -1 + lean], [x1, 1 + lean], [x0, 1 + lean]] },
    ]));
    for (let z = 10; z < 70; z += 9) sheets.push(block(x0, x1, 1 + lean * (z - 4) / 66, 2.6 + lean * (z - 4) / 66, z, z + 1.6)); // ribs
  }
  frame.push(bar([-46, -3.5, 6], [46, -3.5, 66], 2, 2), bar([46, -3.5, 6], [-46, -3.5, 66], 2, 2)); // braces across the back
  for (let k = 0; k < 8; k++) {
    const x = -32 + r() * 64, z = 12 + r() * 52, ang = (r() - 0.5) * 1.2, len = 6 + r() * 5;
    const p0 = [x - Math.cos(ang) * len, 3.05 + r() * 0.6, z - Math.sin(ang) * len];
    const p1 = [x + Math.cos(ang) * len, 3.05 + r() * 0.6, z + Math.sin(ang) * len];
    scrap.push(bar(p0, p1, 3 + r() * 3, 0.8, { bevel: 0.3 }));
  }
  return propMdl({
    name: "st_scrapwall",
    layout: "packed",
    parts: [{ tex: "st_scrapwall", tris: trisOf(sheets) }, { tex: "st_scrapwall_frame", tris: trisOf(frame) }, { tex: "st_scrapwall_scrap", tris: trisOf(scrap) }],
    textures: {
      st_scrapwall: {
        file: "st_scrapwall",
        suffixes: SUF,
        paint(axis, a, b, level, sign) {
          const s = 53, m = mir(axis, sign);
          // the panels by their place along the wall (21.5 a panel): olive, grey, rusted through, and one painted with hazard
          // stripes and a stencil (on the face seen from +y)
          const panel = Math.max(0, Math.min(3, Math.floor((a + 48) / 23)));
          let c = [olive(a, b, s, 1, 0.5 + 0.2 * level), sheetSteel(a, b, s, 1, -0.3 + 0.25 * level), mix(rustOf(a, b, s), [0.3, 0.2, 0.12], 0.3), olive(a, b, s + 3, 0.85, 0.6)][panel];
          if (panel === 3 && axis === "y" && sign > 0) {
            if (b > 52 && b < 62) c = hazard(a, b, s, 6, 0.35);
            else if (stencil(a, b, "KEEP OUT", 34.5, 40, 5, m)) c = times(YELLOW, 0.95);
          }
          if (axis !== "y") c = sheetSteel(a, b, s, 1, -0.1 + 0.2 * level);
          c = mix(c, RUSTBROWN, 0.5 * step(0.5, 0.8, noise(a * 0.5, b * 0.05, s + 4)) * Math.max(0, 1 - Math.abs(((b - 4) % 9) - 1) / 6)); // runs under the ribs
          if (level > 0) c = mix(c, rustOf(a, b, s + 2), step(0.6, 0.8, fbm(a * 2, b * 2, s + 8, 3)) * 0.4 * level);
          return wear(c, a, b, s, level, BARE);
        },
      },
      st_scrapwall_frame: { file: "st_scrapwall_frame", suffixes: SUF, size: 128, paint: (axis, a, b, level) => wear(mix(sheetSteel(a, b, 57, 0.7, 0.3), BLACK, 0.2), a, b, 57, level, BARE) },
      st_scrapwall_scrap: { file: "st_scrapwall_scrap", suffixes: SUF, size: 128, paint: (axis, a, b, level) => wear(mix(rustOf(a, b, 59), [0.5, 0.48, 0.44], step(0.5, 0.6, noise(a * 0.15, b * 0.15, 59))), a, b, 59, level, BARE) },
    },
  });
}
void OLIVE;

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
