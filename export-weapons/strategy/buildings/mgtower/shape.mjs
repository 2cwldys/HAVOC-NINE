// The MG Tower's shape (HAVOC 9 Strategy, st_tower.mdl) with room for a man at its gun: three courses of sandbags round a steel foot, four
// braced legs, an eight-sided platform with an armoured skirt and a low rail (open at the ladder, -x), and on it a mount that turns: the gun
// on its pillar and an open-topped shield of two wings, a slot between them for the barrel and for his eyes. The man himself is not here:
// the game draws the side's own player model at rig(). Units: the player's 72 tall world; origin on the floor in the middle, +x the way it
// aims, +y the left, +z up; the gun drawn level. On the ground within x and y -31..31; the collision box is 64 x 60.
//   parts()   [{ name, bone, mat, tex: "main" | "team" | "lamp", tris, share }]        rig()   the numbers the game's code needs
import { K } from "../../../sentrykit/build/bake.mjs";
const S = K.solids;
const { add, sub, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0];
const pl = (p, z = up, x = fwd) => S.place(p, z, x);

export const P = 40;                    // the platform's top: the floor he stands on
export const PIN = [5, 0, P + 52];      // the gun tilts about y here
export const GRIP = [1, 3.2, P + 53.4]; // the left hand's; the right one's is at -y
export const BORE = P + 54;             // the barrel's line
export const MUZZLE = 42;
export const HIP = [-16, 0, P + 39.2];
export const BONES = [
  { name: "base", parent: -1, at: [0, 0, 0] },
  { name: "turret", parent: 0, at: [0, 0, P] },  // turns about z, the man with it
  { name: "gun", parent: 1, at: PIN },           // tilts about y
];

export function rig() {
  const local = (b, p) => sub(p, BONES[b].at), [x, y, z] = GRIP, m = [MUZZLE, 0, BORE], foot = [HIP[0] + 0.5, 0, P], eye = add(HIP, [10, 0, 29]);
  const grip = (side, s) => ({ name: `mg_${side}`, bone: "gun", at: [x, s * y, z], local: local(2, [x, s * y, z]), axis: up, radius: 0.9, length: 6, modelled: true });
  return {
    bones: BONES.map((b) => ({ name: b.name, parent: b.parent < 0 ? null : BONES[b.parent].name, at: b.at })),
    controllers: { 0: "turret, yaw: byte 0..255 = 0..360 degrees, + to the left", 1: "gun, pitch: byte 0..255 = -60..60 degrees, + up; the whole range is free" },
    floor: P,
    crew_points: {
      grips: [grip("left", 1), grip("right", -1)],
      guns: [{ name: "mg", yaw: "turret", pitch: "gun", axis: "y", sign: 1, pivot: PIN, pivot_local: local(1, PIN), bore: BORE, muzzle: m, muzzle_local: local(2, m) }],
      seats: [{ name: "gunner", bone: "turret", pose: "stand", hip: HIP, hip_local: local(1, HIP), eye, eye_local: local(1, eye), foot, foot_local: local(1, foot), face: 0, gun: "mg", lean: 12, leanDown: 0.1, hidden: false }],
    },
  };
}

export function parts() {
  const list = [];
  const put = (name, bone, mat, solids, o = {}) => list.push({ name, bone, mat, tex: "main", up, tris: [solids].flat().flatMap((s) => S.trisOf(s).map((t) => t.map((c) => c.p ?? c))), ...o });
  const team = { tex: "team" }, lamp = { tex: "lamp" }, sh = (share) => ({ share });
  const oct = (r) => Array.from({ length: 8 }, (_, k) => { const a = ((k + 0.5) / 8) * 2 * Math.PI, q = r / Math.cos(Math.PI / 8); return [q * Math.cos(a), q * Math.sin(a)]; });

  // ---- the ground: the foot plate, sandbags in bond, three courses, open at the back for the ladder
  put("foot", 0, "dark", S.plate(pl([0, 0, 0]), S.rect(46, 46, 6), 3, { bevel: 0.8 }));
  let k = 0;
  const bag = (x, y, z, deg, len = 14.6) => {
    const a = ((deg + (((k * 37) % 7) - 3)) * Math.PI) / 180;
    put("bag", 0, "sand", S.box(pl([x, y, z + 3.6], up, [Math.cos(a), Math.sin(a), 0]), len, 8.6, 7.6, { bevel: 1.8 }), sh(`bag${k % 3}${len < 12 ? "s" : ""}`));
    k++;
  };
  for (const [c, off] of [[0, 0], [1, 7], [2, 0]]) {
    const z = c * 7, q = 26.4 - c * 0.5, less = off ? 1 : 0;
    for (let i = 0; i < 4 - less; i++) bag(q, -21 + i * 14 + off, z, 90);
    for (const s of [1, -1]) for (let i = 0; i < (less ? 4 : 3); i++) bag(-20 + i * 14 - (less ? 7 : 0) + 7, s * q, z, 0, less && (i === 0 || i === 3) ? 11.5 : 14.6);
    for (const s of [1, -1]) if (c < 2) bag(-q, s * (17.5 - less * 1.5), z, 90, less ? 11.5 : 14.6);
  }
  // ---- the legs, splayed, braced in X on three faces, the ring they carry; the ladder behind, up to the gap in the rail
  const L = (sx, sy, z) => { const q = 18.4 - 2.6 * ((z - 3) / (P - 7)); return [sx * q, sy * q, z]; };
  const four = [[1, 1], [1, -1], [-1, 1], [-1, -1]];
  for (const [sx, sy] of four) {
    put("leg", 0, "steelpaint", S.beam(L(sx, sy, 2.6), L(sx, sy, P - 4), 4.2, 4.2, fwd, { bevel: 0.5 }), sh("leg"));
    put("shoe", 0, "steel", S.box(pl(L(sx, sy, 3)), 7, 7, 1.6, { foot: true, bevel: 0.4 }), sh("shoe"));
  }
  for (const [a, b] of [[[1, 1], [1, -1]], [[-1, 1], [1, 1]], [[1, -1], [-1, -1]]]) {
    for (const [p, q] of [[a, b], [b, a]]) put("brace", 0, "steel", S.beam(L(...p, 8), L(...q, P - 8), 1.7, 1.1, up, {}), sh("brace"));
  }
  for (const s of [1, -1]) put("rung", 0, "steel", S.beam([-29.4, s * 5.4, 0], [-27.4, s * 5.4, P + 13], 1.5, 1.5, fwd, {}), sh("rail"));
  for (let z = 7; z < P - 2; z += 7) put("step", 0, "steel", S.beam([-29.4 + (2 * z) / (P + 13), -5, z], [-29.4 + (2 * z) / (P + 13), 5, z], 1.1, 1.1, up, {}), sh("step"));

  // ---- the platform: beams, the floor's tread plate, the armoured skirt (plates in the side's colour, a pale line), the low rail
  for (const s of [1, -1]) { put("beam", 0, "dark", S.beam([-24, s * 13, P - 5.4], [24, s * 13, P - 5.4], 3, 3.4, up, {}), sh("beam")); put("beam", 0, "dark", S.beam([s * 13, -24, P - 5.4], [s * 13, 24, P - 5.4], 3, 3.4, up, {}), sh("beam")); }
  put("floor", 0, "floor", S.plate(pl([0, 0, P - 2.6]), oct(27), 2.6, { bevel: 0.3 }));
  for (let i = 0; i < 8; i++) {
    const a = (i / 8) * 2 * Math.PI, d = [Math.cos(a), Math.sin(a), 0], side = [-Math.sin(a), Math.cos(a), 0], half = 27 * Math.tan(Math.PI / 8);
    if (i === 4) { for (const s of [1, -1]) put("skirtstub", 0, "hull", S.box(S.place(add(mul(d, 27.7), add(mul(side, s * 8.9), [0, 0, P - 3])), d, up), 13.6, 4.4, 1.5, { bevel: 0.3 }), { ...team, share: "skirtstub" }); continue; }
    put("skirt", 0, "hull", S.box(S.place(add(mul(d, 27.7), [0, 0, P - 3]), d, up), 13.6, 2 * half + 0.5, 1.5, { bevel: 0.35 }), { ...team, share: i % 2 ? "skirtd" : "skirt" });
    put("skirtfoot", 0, "hazard", S.box(S.place(add(mul(d, 28.6), [0, 0, P - 8.4]), d, up), 2.4, 2 * half - 1.4, 0.7, {}), sh("skirtfoot"));
  }
  const post = [];
  for (let i = 0; i < 8; i++) { const a = ((i + 0.5) / 8) * 2 * Math.PI, r = 27.4 / Math.cos(Math.PI / 8); post.push([r * Math.cos(a), r * Math.sin(a)]); }
  post.forEach(([x, y], i) => {
    put("post", 0, "steel", S.beam([x, y, P - 1], [x, y, P + 13], 1.7, 1.7, fwd, {}), sh("post"));
    const [u, v] = post[(i + 1) % 8];
    if (i !== 3) put("railbar", 0, "steel", S.beam([x, y, P + 13], [u, v, P + 13], 1.6, 1.6, up, {}), sh("railbar"));
  });
  for (const s of [1, -1]) put("railend", 0, "steel", S.beam([post[3][0], s * post[3][1], P + 13], [-27.4, s * 5.4, P + 13], 1.6, 1.6, up, {}), sh("railend"));
  for (const i of [0, 7]) put("raillamp", 0, "lamp", S.box(pl([post[i][0] * 1.035, post[i][1] * 1.035, P + 10]), 1.4, 1.4, 3), lamp);
  // under the platform: the turning gear, its motor and cable
  put("gear", 0, "steel", S.cyl(pl([0, 0, P - 9]), 8.4, 0, 6.4, { n: 14, bevel: 0.6 }));
  put("motor", 0, "olive", S.box(pl([-10.5, 0, P - 8.6]), 8, 7, 5.6, { foot: true, bevel: 0.6 }));
  put("cable", 0, "black", [S.tube([-10, 3, P - 7], [-15.4, 13, P - 12], 0.7, { n: 5 }), S.tube([-15.4, 13, P - 12], [-18.4, 15.6, 4], 0.7, { n: 5 })]);
  // a chest of belts under the platform, between the legs
  put("chest", 0, "olive", S.box(pl([4, 6, 3]), 18, 11, 9, { foot: true, bevel: 0.7 }));
  put("chestlid", 0, "olive", S.box(pl([4, 6, 11.6]), 18.6, 11.6, 1.8, { foot: true, bevel: 0.4 }));

  // ---- the mount (turns): a turntable, the pillar, leaning forward from the middle to under the gun, its yoke; the shield on two arms
  put("turntable", 1, "dark", S.cyl(pl([0, 0, P - 0.3]), 9.6, 0, 2.2, { n: 18, bevel: 0.6 }));
  put("collar", 1, "steel", S.cyl(pl([1, 0, P + 1.8]), 6.4, 0, 3, { n: 12, r1: 4.6 }));
  put("pillar", 1, "steelpaint", S.cyl(S.place([1.4, 0, P + 3.6], unit([PIN[0] + 1 - 1.4, 0, 39]), up), 3.7, 0, 39.4, { n: 10, r1: 3.0, bevel: 0.3 }));
  put("pillarring", 1, "steel", S.cyl(S.place([3.2, 0, P + 21], unit([4.6, 0, 39]), up), 4.1, 0, 2.2, { n: 10, bevel: 0.3 }));
  put("yokefoot", 1, "dark", S.box(pl([PIN[0] + 1.4, 0, P + 42]), 7.4, 11, 2.8, { foot: true, bevel: 0.6 }));
  for (const s of [1, -1]) {
    put("cheek", 1, "dark", S.beam([PIN[0] + 1.6, s * 4.9, P + 43.4], [PIN[0] + 0.5, s * 4.9, P + 53.4], 1.5, 4.0, [0, 1, 0], { bevel: 0.3 }), sh("cheek"));
    put("pin", 1, "steel", S.cyl(S.place([PIN[0] + 0.6, s * 5.4, PIN[2]], [0, s, 0], fwd), 1.7, 0, 1.0, { n: 10, bevel: 0.25 }), sh("pin"));
    // the shield's arms from the yoke, its wing: armour swept back from the slot, the outer top corner cut
    put("shieldarm", 1, "steel", S.beam([PIN[0] + 4, s * 4.6, P + 43.6], [17.2, s * 9, P + 43.6], 1.8, 1.8, up, {}), sh("shieldarm"));
    put("shieldstay", 1, "steel", S.beam([PIN[0] - 1.4, s * 3.2, P + 24], [16.4, s * 9, P + 33], 1.5, 1.5, up, {}), sh("shieldstay"));
    const t = unit([-0.3, s * 1, 0]), n = unit([1, s * 0.3, 0.1]);
    // outline in the wing's plane: along t from the slot outward, and up
    const u = unit(sub(t, mul(n, S.dot(t, n)))), v = S.cross(n, u), sg = v[2] > 0 ? 1 : -1, o = [18.6, s * 4.6, P + 47];
    const out = [[0, -17], [9.5, -17], [14.6, -11], [14.6, 11.5], [9.4, 19.6], [0, 19.6]].map(([a, b]) => [a, b * sg]);
    put("wing", 1, "hull", S.plate(S.place(o, n, u), S.area2(out) < 0 ? out.reverse() : out, 1.5, { bevel: 0.4 }), { ...team, share: undefined });
    put("wingedge", 1, "steel", S.beam([19.2, s * 4.4, P + 30.4], [16.2 - 0.3, s * 4.4, P + 66.4], 1.7, 1.5, fwd, {}), sh("wingedge"));
  }
  put("lowplate", 1, "hull", S.plate(S.place([18.9, 0, P + 24], unit([1, 0, -0.12]), up), S.rect(11.6, 13, 2.2), 1.4, { bevel: 0.4 }), team);
  put("shieldlamp", 1, "lamp", S.box(S.place([20.6, 0, P + 27], fwd, up), 1.2, 5, 0.8), lamp);

  // ---- the gun (tilts): the receiver, its cover, the jacket with its rings, barrel and brake, the belt box on the left, the two grips
  const bx = (x, z = BORE) => S.place([x, 0, z], fwd, up);
  put("receiver", 2, "gun", S.box(bx(4.2, BORE - 0.4), 7.2, 6.0, 13, { foot: true, bevel: 0.6 }));
  put("cover", 2, "gun", S.box(pl([10, 0, BORE + 3.1]), 9.6, 4.8, 1.3, { foot: true, bevel: 0.5 }));
  put("cradle", 2, "dark", S.box(bx(3.4, BORE - 4.2), 1.8, 7.2, 11, { foot: true, bevel: 0.4 }));
  put("jacket", 2, "gun", S.cyl(bx(17), 2.5, 0, 15.4, { n: 12, bevel: 0.3 }));
  for (let x = 18.4; x < 31; x += 2.9) put("fin", 2, "gunsteel", S.cyl(bx(x), 3.1, 0, 0.9, { n: 12 }), sh("fin"));
  put("barrel", 2, "gunsteel", S.cyl(bx(32), 1.25, 0, MUZZLE - 32 - 1, { n: 8 }));
  put("brake", 2, "gun", S.cyl(bx(MUZZLE - 4.4), 1.95, 0, 4.4, { n: 8, bevel: 0.35 }));
  put("bore", 2, "bore", S.cyl(bx(MUZZLE), 0.95, 0, 0.12, { n: 8 }));
  put("beltbox", 2, "olive", S.box(pl([10.6, 6.6, BORE - 5.6]), 8.4, 5.2, 7, { foot: true, bevel: 0.6 }));
  put("beltboxlid", 2, "olive", S.box(pl([10.6, 6.6, BORE + 1.4]), 8.8, 5.6, 0.7, { foot: true, bevel: 0.2 }));
  for (const [i, [y, z, r]] of [[5.4, 2.6, 0.3], [4.3, 3.0, -0.1], [3.2, 2.7, -0.5]].entries()) { const t = [0, Math.cos(r), -Math.sin(r)]; put("round", 2, "brass", S.cyl(S.place([8, y, BORE + z], fwd, t), 0.62, 0, 5, { n: 6, r1: 0.4 }), sh(`round${i % 1}`)); }
  put("backplate", 2, "gunsteel", S.box(bx(3.3, BORE - 0.6), 3.4, 7.8, 1, { foot: true, bevel: 0.25 }));
  for (const s of [1, -1]) {
    put("griparm", 2, "gunsteel", S.beam([3.6, s * GRIP[1], GRIP[2]], [GRIP[0] + 0.4, s * GRIP[1], GRIP[2]], 1.1, 1.1, up, {}), sh("griparm"));
    put("grip", 2, "rubber", S.cyl(pl([GRIP[0], s * GRIP[1], GRIP[2] - 3]), 0.95, 0, 6, { n: 8, bevel: 0.25 }), sh("grip"));
  }
  put("trigger", 2, "gunsteel", S.box(pl([GRIP[0] + 1.6, 0, GRIP[2]]), 0.6, 3.4, 1.8, {}));
  // the ring sight: he looks through it, or over it, from 11 to 14 above the barrel's line
  const c = [13, 0, BORE + 11];
  put("sightpost", 2, "gunsteel", S.beam([13, 0, BORE + 4], [13, 0, BORE + 7.8], 0.9, 0.9, fwd, {}));
  for (let i = 0; i < 10; i++) { const a = (i / 10) * 2 * Math.PI, b = ((i + 1) / 10) * 2 * Math.PI, q = (t) => add(c, [0, 3.2 * Math.cos(t), 3.2 * Math.sin(t)]); put("ring", 2, "gunsteel", S.beam(q(a), q(b), 0.75, 0.75, fwd, {}), sh("ring")); }
  put("sightcross", 2, "gunsteel", [S.beam(add(c, [0, -3, 0]), add(c, [0, 3, 0]), 0.3, 0.3, up, {}), S.beam(add(c, [0, 0, -3]), add(c, [0, 0, 3]), 0.3, 0.3, fwd, {})]);
  return list;
}
