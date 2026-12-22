// The Anti-Air Tower's shape (HAVOC 9 Strategy, st_aatower.mdl): a sandbagged steel base on four outriggers, an armoured column, a head
// that turns on it with a tracking radar's dish before it, a box of four missiles tilting on each side, a search radar turning on its mast.
// Our own design. Units: the player's 72 tall world; the origin on the floor in the middle, +x the way it aims, +y the left, +z up; the
// launchers are drawn level (elevation 0). Within x and y -34..34 on the ground.
//   parts()   [{ name, bone, mat, tex: "main" | "team" | "lamp", tris, share }]
import { K } from "../../../sentrykit/build/bake.mjs";
const S = K.solids;
const { add, sub, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0];
const pl = (p, z = up, x = fwd) => S.place(p, z, x);

export const BONES = [
  { name: "base", parent: -1, at: [0, 0, 0] },
  { name: "head", parent: 0, at: [0, 0, 44] },          // turns about z
  { name: "launcher", parent: 1, at: [-2, 0, 66] },     // tilts about y
  { name: "radar", parent: 1, at: [-13, 0, 99] },       // the search radar, turns about z
];
export const PIVOT = [-2, 0, 66];
export const BOX = { x0: -24, x1: 27, y: 22.5, w: 18, h: 18 };

export function parts() {
  const list = [];
  const put = (name, bone, mat, solids, o = {}) => list.push({ name, bone, mat, tex: "main", up, tris: [solids].flat().flatMap((s) => S.trisOf(s).map((t) => t.map((c) => c.p ?? c))), ...o });
  const team = { tex: "team" }, lamp = { tex: "lamp" };

  // ---- the base: a foot plate, four outriggers with their jacks, the armoured column, its collar
  put("foot", 0, "dark", S.plate(pl([0, 0, 0]), S.rect(44, 44, 9), 3.2, { bevel: 0.8 }));
  for (const [sx, sy] of [[1, 1], [1, -1], [-1, 1], [-1, -1]]) {
    const d = unit([sx, sy, 0]);
    put("outrigger", 0, "dark", S.beam([sx * 12, sy * 12, 5.4], [sx * 25, sy * 25, 5.4], 4.6, 3.8, up, { bevel: 0.4 }), { share: "outrigger" });
    put("jack", 0, "steel", S.cyl(pl([sx * 26.2, sy * 26.2, 1.2]), 1.7, 0, 10.4, { n: 8, bevel: 0.3 }), { share: "jack" });
    put("jackfoot", 0, "steel", S.cyl(pl([sx * 26.2, sy * 26.2, 0], up, d), 4.4, 0, 1.4, { n: 8, r1: 3.6 }), { share: "jackfoot" });
    put("brace", 0, "steel", S.beam([sx * 17, sy * 17, 6], [sx * 7.6, sy * 7.6, 24], 2.4, 1.6, up, {}), { share: "brace" });
  }
  put("column", 0, "hull", S.cyl(pl([0, 0, 3.2], up, unit([1, Math.tan(Math.PI / 8), 0])), 14.5, 0, 33, { n: 8, r1: 10.6, bevel: 0.8 }), team);
  put("band", 0, "pale", S.cyl(pl([0, 0, 28.2], up, unit([1, Math.tan(Math.PI / 8), 0])), 12.05, 0, 4.2, { n: 8, r1: 11.55 }), team);
  put("collar", 0, "dark", S.cyl(pl([0, 0, 35.4]), 12.6, 0, 3.4, { n: 16, bevel: 0.5 }));
  put("collarring", 0, "steel", S.cyl(pl([0, 0, 38.8]), 11.2, 0, 3.4, { n: 16 }));
  for (let k = 0; k < 8; k++) { const a = ((k + 0.5) / 8) * 2 * Math.PI; put("lug", 0, "steel", S.box(pl([Math.cos(a) * 12.2, Math.sin(a) * 12.2, 38.6], up, [Math.cos(a), Math.sin(a), 0]), 2.0, 2.4, 1.2, { foot: true }), { share: "lug" }); }
  // a hatch on the column's front, a lamp over it; the generator behind, its pipe, its cables up the column
  put("hatch", 0, "hazard", S.plate(pl([12.6, 0, 15], unit([1, 0, 0.12]), up), S.rect(13, 8.2, 0.8), 1.0, { bevel: 0.25 }));
  put("hatchlamp", 0, "lamp", S.box(pl([11.9, 0, 25]), 1.6, 4.6, 1.3), lamp);
  put("generator", 0, "olive", S.box(pl([-21.5, 0, 3.2]), 12, 21, 14.5, { foot: true, bevel: 0.8, cut: 0.8 }));
  put("grille", 0, "grille", S.plate(pl([-27.4, 0, 10.4], [-1, 0, 0], up), S.rect(9, 15, 0.6), 0.5, {}));
  put("genlamp", 0, "lamp", S.box(pl([-19.5, 7.5, 18.2]), 1.6, 1.6, 1.2), lamp);
  put("exhaust", 0, "rust", [S.tube([-24, -7, 17], [-24, -7, 24], 1.3, { n: 8 }), S.tube([-24, -7, 24], [-26.6, -8, 26.4], 1.3, { n: 8 })]);
  for (const y of [-3, 0, 3]) put("cable", 0, "black", [S.tube([-17, y, 17.6], [-13.2, y * 0.8, 26], 0.75, { n: 5 }), S.tube([-13.2, y * 0.8, 26], [-11.6, y * 0.7, 37], 0.75, { n: 5 })], { share: "cable" });
  // sandbags: two courses before and at the sides, laid in bond, one more on each side
  let k = 0;
  const bag = (x, y, z, deg) => {
    const a = ((deg + (((k * 37) % 9) - 4)) * Math.PI) / 180;
    put("bag", 0, "sand", S.box(pl([x, y, z + 2.7], up, [Math.cos(a), Math.sin(a), 0]), 12.4, 7.2, 5.6, { bevel: 1.5, cut: 1.6 }), { share: `bag${k % 3}` });
    k++;
  };
  for (const [z, off] of [[0, 0], [5.2, 6]]) {
    const less = off ? 1 : 0;
    for (let i = 0; i < 4 - less; i++) bag(29.5 - less * 0.6, -17.6 + i * 11.7 + off, z, 90);
    for (const s of [1, -1]) for (let i = 0; i < 3 - less; i++) bag(-4.6 + i * 11.7 + off, s * (29.5 - less * 0.6), z, 0);
  }
  for (const s of [1, -1]) bag(7, s * 28.6, 10.4, 0);

  // ---- the head: the turntable, the fire control's armoured cabin, the tracking radar before it, the trunnion's yoke
  put("turntable", 1, "dark", S.cyl(pl([0, 0, 42.2]), 14.2, 0, 4.2, { n: 18, bevel: 0.6 }));
  const prof = [[-15, 0], [11, 0], [13, 5], [13, 20], [7, 27.5], [-10, 27.5], [-15, 22]];
  put("cabin", 1, "hull", S.plate(S.place([0, 9, 46.4], [0, 1, 0], fwd), orient(prof.map(([x, z]) => [x, -z])), 18, { bevel: 0.9, foot: false }), team);
  for (const t of list.at(-1).tris) for (const [i, p] of t.entries()) t[i] = [p[0], p[1] - 18, p[2]];            // the plate stands up along +y from y 9: slid back over the middle
  put("roofbox", 1, "dark", S.box(pl([-1, 0, 73.6]), 11, 11, 3.6, { foot: true, bevel: 0.6 }));
  put("eye", 1, "dark", S.box(pl([4.2, 0, 77]), 6, 5, 4, { foot: true, bevel: 0.6 }));
  put("eyeglass", 1, "lamp", S.box(pl([7.3, 0, 79.2]), 0.4, 3.4, 1.6), lamp);
  put("dishback", 1, "steel", S.cyl(S.place([12.6, 0, 58.5], fwd, up), 5, 0, 3.2, { n: 12, r1: 7.4 }));
  put("dish", 1, "dish", S.cyl(S.place([15.8, 0, 58.5], fwd, up), 7.8, 0, 1.6, { n: 18, bevel: 0.4 }));
  put("horn", 1, "steel", [S.tube([17.2, 0, 58.5], [22.4, 0, 58.5], 0.9, { n: 6 }), S.cyl(S.place([22, 0, 58.5], fwd, up), 1.7, 0, 1.4, { n: 8 })]);
  for (const a of [0.52, 2.62, 4.71]) put("hornstay", 1, "steel", S.beam([17.2, 6.2 * Math.cos(a), 58.5 + 6.2 * Math.sin(a)], [22.6, 1.2 * Math.cos(a), 58.5 + 1.2 * Math.sin(a)], 0.6, 0.6, up, {}), { share: "hornstay" });
  put("backplate", 1, "grille", S.plate(pl([-15, 0, 57], [-1, 0, 0], up), S.rect(13, 12, 0.8), 0.7, {}));
  for (const s of [1, -1]) {
    put("yoke", 1, "steel", S.cyl(S.place([PIVOT[0], s * 8.6, PIVOT[2]], [0, s, 0], fwd), 5.4, 0, 1.8, { n: 12, bevel: 0.4 }), { share: "yoke" });
    put("ram", 1, "steel", S.tube([8, s * 10.4, 50], [10.6, s * 10.8, 58.5], 0.9, { n: 6 }), { share: "ram" });
    put("ramcase", 1, "black", S.tube([5.4, s * 10.0, 47], [8.6, s * 10.5, 53], 1.5, { n: 8 }), { share: "ramcase" });
  }
  // the mast of the search radar at the back, a whip antenna, a warning lamp
  put("mast", 1, "dark", [S.cyl(pl([-13, 0, 70]), 2.4, 0, 27, { n: 8, r1: 1.7 }), S.cyl(pl([-13, 0, 96]), 3.0, 0, 2.6, { n: 10, bevel: 0.3 })]);
  for (const s of [1, -1]) put("maststay", 1, "steel", S.beam([-8, s * 5, 73.4], [-12.6, s * 1.2, 87], 0.8, 0.8, up, {}), { share: "maststay" });
  put("whip", 1, "black", S.tube([-13, -7, 73], [-16.5, -8.2, 100], 0.3, { n: 4 }));
  put("mastlamp", 1, "lamp", S.box(pl([-13, 0, 93.4]), 5.8, 1.2, 1.2), lamp);

  // ---- the launchers: the cross shaft, a box of four on each side with its frames, team armour outside, the missiles in it
  put("shaft", 2, "steel", S.cyl(S.place([PIVOT[0], -14, PIVOT[2]], [0, 1, 0], fwd), 3.0, 0, 28, { n: 12 }));
  const { x0, x1, y, w, h } = BOX, zc = PIVOT[2];
  for (const s of [1, -1]) {
    const c = s * y, sh = (n) => ({ share: n });
    put("box", 2, "olive", S.box(S.place([x0, c, zc], fwd, up), h, w, x1 - x0, { foot: true, bevel: 0.6, cut: 1.2 }));
    put("frame", 2, "dark", S.box(S.place([x1 - 3.6, c, zc], fwd, up), h + 1.8, w + 1.8, 3.2, { foot: true, bevel: 0.4, cut: 1.4 }), sh("frame"));
    put("frameback", 2, "dark", S.box(S.place([x0 + 0.6, c, zc], fwd, up), h + 1.6, w + 1.6, 3.0, { foot: true, bevel: 0.4, cut: 1.4 }), sh("frameback"));
    put("face", 2, "tubes", S.plate(S.place([x1, c, zc], fwd, up), S.rect(h - 1.6, w - 1.6, 0.6), 0.5, {}), sh("face"));
    put("backdoors", 2, "backdoors", S.plate(S.place([x0, c, zc], [-1, 0, 0], up), S.rect(h - 1.6, w - 1.6, 0.6), 0.6, {}), sh("backdoors"));
    put("armour", 2, "hull", S.plate(S.place([1.5, c + s * (w / 2 + 0.1), zc], [0, s, 0], fwd), S.rect(35, 15, 2.4), 1.7, { bevel: 0.5 }), team);
    put("armourtop", 2, "hull", S.plate(S.place([1.5, c, zc + h / 2], up, fwd), S.rect(35, 12.6, 1.6), 1.0, { bevel: 0.4 }), { ...team, share: "armourtop" });
    for (const dy of [-4.1, 4.1]) for (const dz of [-4.1, 4.1]) {
      put("tube", 2, "steel", S.cyl(S.place([x1 - 0.2, c + dy, zc + dz], fwd, up), 3.7, 0, 1.6, { n: 12 }), sh("tube"));
      put("missile", 2, "missile", S.cyl(S.place([x1 + 1.2, c + dy, zc + dz], fwd, up), 2.5, 0, 2.6, { n: 8, r1: 1.7 }), sh("missile"));
      put("nose", 2, "nose", S.cyl(S.place([x1 + 3.8, c + dy, zc + dz], fwd, up), 1.7, 0, 3.0, { n: 8, r1: 0.35 }), sh("nose"));
    }
  }

  // ---- the search radar: a shallow curved face on its arm, its horn before it
  const R = BONES[3].at;
  put("radarhub", 3, "steel", S.cyl(pl([R[0], R[1], R[2] - 0.4]), 2.6, 0, 2.6, { n: 10 }));
  const seg = 5, arc = 17, dx = (q) => R[0] + 1.5 + 5 * (q / arc) ** 2;
  for (let i = 0; i < seg; i++) {
    const y0 = -arc + (2 * arc * i) / seg, y1 = -arc + (2 * arc * (i + 1)) / seg;
    const a = [dx(y0), y0, R[2] + 5.6], b = [dx(y1), y1, R[2] + 5.6], t = unit(sub(b, a));
    put("radarface", 3, "mesh", S.box(S.place(mul(add(a, b), 0.5), S.cross(t, up), t), Math.hypot(...sub(b, a)) + 0.15, 7.4, 0.8, {}));
  }
  put("radarspine", 3, "steel", [S.beam([R[0] + 0.6, -9, R[2] + 3.4], [R[0] + 0.6, 9, R[2] + 3.4], 1.0, 1.0, up, {}), S.beam([R[0], 0, R[2] + 2], [R[0] + 1, 0, R[2] + 9], 1.8, 1.4, fwd, {}), S.beam([R[0] + 1, 0, R[2] + 1.6], [R[0] + 9.4, 0, R[2] + 3.4], 0.9, 0.9, up, {})]);
  put("radarhorn", 3, "dark", S.box(pl([R[0] + 9.6, 0, R[2] + 3]), 2.0, 5.0, 2.4, { foot: true }));
  return list;
}
/** An outline turned counterclockwise. */
function orient(poly) { return S.area2(poly) < 0 ? [...poly].reverse() : poly; }
