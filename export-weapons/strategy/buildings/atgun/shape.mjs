// The Anti-Tank Gun's shape (HAVOC 9 Strategy, st_atgun.mdl): a long gun with a muzzle brake, low on the ground in a ring of sandbags that is
// open behind, on a round floor that turns. A shield of two swept wings with a slit to look through, a rack of shells on the right, and on
// the left, beside the breech, the gunner's seat. The man himself is not here: the game draws the side's own player model at rig().
// Our own design. Units: the player's 72 tall world; origin on the floor in the middle, +x the way it aims, +y the left, +z up; the gun drawn
// level. On the ground within a circle of 49; the muzzle stands out before it.
//   parts()   [{ name, bone, mat, tex: "main" | "team" | "lamp", tris, share }]        rig()   the numbers the game's code needs
import { K } from "../../../sentrykit/build/bake.mjs";
const S = K.solids;
const { add, sub, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0];
const pl = (p, z = up, x = fwd) => S.place(p, z, x);

export const P = 7;                     // the turning floor's top
export const PIN = [3, 0, 44];          // the gun tilts about y here
export const BORE = 46;                 // the barrel's line
export const MUZZLE = 118;
export const SEAT = 21;                 // the gunner's line, left of the barrel's
export const GRIP = [-6.5, 3.4, 40.5];    // the left hand's from the gunner's line; the right one's is at -y
export const HIP = [-23.5, SEAT, 24.6];
export const RECOIL = 13;
export const BONES = [
  { name: "base", parent: -1, at: [0, 0, 0] },
  { name: "turret", parent: 0, at: [0, 0, P] },             // turns about z: floor, shield, seat, and the man with it
  { name: "gun", parent: 1, at: PIN },                      // tilts about y: the cradle, the sight, the grips
  { name: "barrel", parent: 2, at: [PIN[0], 0, BORE] },     // slides back in the cradle when it fires
];
// the shield: each wing's plane, from the slot's edge at its foot
const WING = (s) => { const t0 = unit([-0.34, s, 0]), n = unit([1, s * 0.34, 0.14]), u = unit(sub(t0, mul(n, S.dot(t0, n)))), v0 = S.cross(n, u), v = v0[2] > 0 ? v0 : mul(v0, -1); return { n, u, v, o: [18.5, s * 8.6, 11] }; };
const onWing = (s, a, b, d = 0) => { const w = WING(s); return add(add(w.o, mul(w.u, a)), add(mul(w.v, b), mul(w.n, d))); };

export function rig() {
  const local = (b, p) => sub(p, BONES[b].at), [x, y, z] = GRIP, m = [MUZZLE, 0, BORE], foot = [HIP[0] + 20, SEAT, P], eye = add(HIP, [10, 0, 29]);
  const grip = (side, s) => ({ name: `at_${side}`, bone: "gun", at: [x, SEAT + s * y, z], local: local(2, [x, SEAT + s * y, z]), axis: up, radius: 0.9, length: 6, modelled: true });
  return {
    bones: BONES.map((b) => ({ name: b.name, parent: b.parent < 0 ? null : BONES[b.parent].name, at: b.at })),
    controllers: { 0: "turret, yaw: byte 0..255 = 0..360 degrees, + to the left", 1: "gun, pitch: byte 0..255 = -60..60 degrees, + up; free from 20 down to 25 up" },
    floor: P, recoil: RECOIL,
    crew_points: {
      grips: [grip("left", 1), grip("right", -1)],
      guns: [{ name: "at", yaw: "turret", pitch: "gun", axis: "y", sign: 1, pivot: PIN, pivot_local: local(1, PIN), bore: BORE, muzzle: m, muzzle_local: local(2, m) }],
      seats: [{ name: "gunner", bone: "turret", pose: "sit", hip: HIP, hip_local: local(1, HIP), eye, eye_local: local(1, eye), foot, foot_local: local(1, foot), face: 0, gun: "at", lean: 8, leanDown: 0.1, splay: 0.24, feet: { l: [0, 5.5, 0], r: [0, -4.5, 0] }, hidden: false }],
    },
  };
}

export function parts() {
  const list = [];
  const put = (name, bone, mat, solids, o = {}) => list.push({ name, bone, mat, tex: "main", up, tris: [solids].flat().flatMap((s) => S.trisOf(s).map((t) => t.map((c) => c.p ?? c))), ...o });
  const team = { tex: "team" }, lamp = { tex: "lamp" }, sh = (share) => ({ share });
  const ccw = (poly) => (S.area2(poly) < 0 ? [...poly].reverse() : poly);

  // ---- the ground: the steel ring it turns on, a ring of sandbags in bond, open behind; four stakes hold the ring
  put("ring", 0, "dark", S.cyl(pl([0, 0, 0]), 39.5, 0, 3.4, { n: 20, r1: 38.4 }));
  let k = 0;
  const bags = (z, r, from, to, n) => {
    for (let i = 0; i < n; i++) {
      const a = ((from + ((to - from) * (i + 0.5)) / n) * Math.PI) / 180, w = ((((k * 37) % 7) - 3) * Math.PI) / 260;
      put("bag", 0, "sand", S.box(pl([Math.cos(a) * r, Math.sin(a) * r, z + 3.6], up, [-Math.sin(a + w), Math.cos(a + w), 0]), 15.2, 8.8, 7.7, { bevel: 1.8 }), sh(`bag${k % 3}`));
      k++;
    }
  };
  bags(0, 44.6, -132, 132, 14); bags(7, 44.3, -122, 122, 13); bags(14, 44, -76, 76, 8);
  for (const s of [1, -1]) {
    const d = unit([-1, s * 0.62, 0]);
    put("stake", 0, "steel", S.beam(add(mul(d, 37), [0, 0, 2.4]), add(mul(d, 47), [0, 0, 2.4]), 6, 2.2, up, { bevel: 0.4 }), sh("stake"));
    put("pin", 0, "steel", S.cyl(pl(add(mul(d, 44.6), [0, 0, 1])), 1.5, 0, 6, { n: 6, bevel: 0.3 }), sh("stakepin"));
    put("postlamp", 0, "lamp", S.box(pl(add(mul(d, 41), [0, 0, 3.4])), 3.2, 1.6, 1.4, { foot: true }), lamp);
  }

  // ---- what turns: the floor, its edge striped, the pedestal, the yoke
  put("edge", 1, "hazard", S.cyl(pl([0, 0, 3.2]), 36.6, 0, 2.6, { n: 20 }));
  put("floor", 1, "floor", S.cyl(pl([0, 0, 5.6]), 36.6, 0, P - 5.6, { n: 20 }));
  put("collar", 1, "steel", S.cyl(pl([1, 0, P - 0.2]), 11.5, 0, 2.6, { n: 14, bevel: 0.5 }));
  put("pedestal", 1, "steelpaint", S.cyl(pl([1.5, 0, P + 2]), 8.6, 0, 20.5, { n: 10, r1: 6.4, bevel: 0.4 }));
  put("yokefoot", 1, "dark", S.box(pl([2.4, 0, P + 21.4]), 13, 19, 3.4, { foot: true, bevel: 0.7 }));
  for (const s of [1, -1]) {
    put("cheek", 1, "dark", S.beam([2.8, s * 8.4, P + 24], [PIN[0], s * 8.4, PIN[2] + 3.6], 2.0, 8.4, [0, 1, 0], { bevel: 0.5 }), sh("cheek"));
    put("trunnion", 1, "steel", S.cyl(S.place([PIN[0], s * 9.2, PIN[2]], [0, s, 0], fwd), 3.0, 0, 1.5, { n: 10, bevel: 0.4 }), sh("trunnion"));
  }

  // ---- the shield: two wings under the slit, two over it that meet above the barrel, the bars between, a low plate, the arms that hold it
  for (const s of [1, -1]) {
    const w = WING(s), place = S.place(w.o, w.n, w.u), sg = S.dot(S.cross(w.n, w.u), w.v) > 0 ? 1 : -1;
    const plate = (name, pts, th) => put(name, 1, "hull", S.plate(place, ccw(pts.map(([a, b]) => [a, b * sg])), th, { bevel: 0.45 }), team);
    plate("wing", [[0, 2], [15, 2], [25.5, 12], [25.5, 36], [22.5, 40.2], [0, 40.2]], 1.8);
    plate("visor", [[-8.8, 46.6], [22, 46.6], [22, 51], [15, 58.2], [-8.8, 58.2]], 1.8);
    for (const a of [1.4, 7, 21.4]) put("bar", 1, "steel", S.beam(onWing(s, a, 36.5, -0.9), onWing(s, a, 49.8, -0.9), 1.5, 2.2, w.n, {}), sh("bar"));
    put("slotedge", 1, "steel", S.beam(onWing(s, 0.2, 2, 0.6), onWing(s, 0.2, 40.2, 0.6), 1.7, 3.2, w.n, {}), sh("slotedge"));
    put("arm", 1, "steel", S.beam([3, s * 7, P + 17], onWing(s, 5, 13, -0.6), 2.4, 2.0, up, {}), sh("arm"));
    put("armtop", 1, "steel", S.beam([PIN[0] + 2.4, s * 9.4, P + 31.5], onWing(s, 5, 29, -0.6), 2.2, 1.8, up, {}), sh("armtop"));
    put("lip", 1, "steel", S.beam(onWing(s, 1, 40.6, 0.2), onWing(s, 22.4, 40.6, 0.2), 1.3, 2.4, w.v, {}), sh("lip"));
  }
  put("lowplate", 1, "hull", S.plate(S.place([19, 0, P + 11.6], unit([1, 0, 0.14]), up), S.rect(17.6, 19, 1.2), 1.6, { bevel: 0.45 }), team);
  put("shieldlamp", 1, "lamp", S.box(S.place([20.4, 0, P + 16.2], unit([1, 0, 0.14]), up), 1.6, 6, 0.9), lamp);

  // ---- the gunner's seat on its arm, the rack of shells on the right
  put("seatpost", 1, "steel", S.beam([-24, SEAT, P], [-24, SEAT, P + 9.8], 3.6, 3.6, fwd, {}));
  put("seat", 1, "rubber", S.box(pl([-24.4, SEAT, P + 9.8]), 13, 14, 2.4, { foot: true, bevel: 0.9 }));
  put("seatback", 1, "rubber", S.box(pl([-33.6, SEAT, P + 14.6], unit([-0.12, 0, 1])), 2.2, 12.5, 9, { foot: true, bevel: 0.7 }));
  put("seatbackpost", 1, "steel", S.beam([-30, SEAT, P + 10.6], [-35, SEAT, P + 18.6], 1.6, 4, [0, 1, 0], {}));
  const R = [-15.5, -20];
  put("rack", 1, "olive", S.box(pl([R[0], R[1], P]), 21, 14.6, 5.4, { foot: true, bevel: 0.6 }));
  put("rackrail", 1, "steel", [S.beam([R[0] - 10, R[1] - 6.8, P + 13.4], [R[0] + 10, R[1] - 6.8, P + 13.4], 1.2, 1.2, up, {}), S.beam([R[0] - 10, R[1] + 6.8, P + 13.4], [R[0] + 10, R[1] + 6.8, P + 13.4], 1.2, 1.2, up, {})]);
  for (const a of [-10, 10]) for (const b of [-6.8, 6.8]) put("rackpost", 1, "steel", S.beam([R[0] + a, R[1] + b, P + 2], [R[0] + a, R[1] + b, P + 14], 1.2, 1.2, fwd, {}), sh("rackpost"));
  for (const a of [-6.4, 0, 6.4]) for (const b of [-3.3, 3.3]) {
    if (a > 0 && b > 0) continue; // one is gone: it is in the breech
    put("case", 1, "brass", S.cyl(pl([R[0] + a, R[1] + b, P + 4.6]), 2.55, 0, 15, { n: 8 }), sh("case"));
    put("shell", 1, "shell", [S.cyl(pl([R[0] + a, R[1] + b, P + 19.4]), 2.2, 0, 4.4, { n: 8, r1: 2.1 }), S.cyl(pl([R[0] + a, R[1] + b, P + 23.8]), 2.1, 0, 6, { n: 8, r1: 0.35 })], sh("shell"));
  }

  // ---- the gun (tilts): the cradle under the barrel with its two recoil cylinders, the sight and the grips on the gunner's side
  const bx = (x, y = 0, z = BORE) => S.place([x, y, z], fwd, up);
  put("cradle", 2, "steelpaint", S.box(bx(-13, 0, BORE - 7.2), 4.4, 11, 49, { foot: true, bevel: 0.8 }));
  for (const s of [1, -1]) put("recoilcyl", 2, "steel", S.cyl(bx(35, s * 2.7, BORE - 7), 2.1, 0, 7.5, { n: 8, bevel: 0.4 }), sh("recoilcyl"));
  for (const x of [-3, 29]) put("cradlering", 2, "dark", S.box(bx(x, 0, BORE - 1.4), 14.6, 12.2, 3.6, { foot: true, bevel: 2.2 }), sh("cradlering"));
  put("gripbar", 2, "gunsteel", S.beam([-1.5, 5, GRIP[2] - 2.2], [-1.5, SEAT + 4.2, GRIP[2] - 2.2], 2.0, 2.0, up, {}));
  for (const s of [1, -1]) {
    put("griparm", 2, "gunsteel", S.beam([-1.5, SEAT + s * GRIP[1], GRIP[2] - 2.6], [GRIP[0] + 0.5, SEAT + s * GRIP[1], GRIP[2] - 2.6], 1.3, 1.3, up, {}), sh("griparm"));
    put("grip", 2, "rubber", S.cyl(pl([GRIP[0], SEAT + s * GRIP[1], GRIP[2] - 3.2]), 1.0, 0, 6.2, { n: 8, bevel: 0.25 }), sh("grip"));
  }
  put("sightarm", 2, "gunsteel", S.beam([1, 5.4, BORE - 3], [1, SEAT - 0.6, BORE + 6.2], 2.2, 2.0, fwd, {}));
  put("sight", 2, "gun", [S.cyl(bx(-4.5, SEAT, BORE + 7.6), 1.9, 0, 15, { n: 8, bevel: 0.3 }), S.box(bx(-0.9, SEAT, BORE + 7.4), 5.4, 5, 6.4, { foot: true, bevel: 0.6 })]);
  put("eyepiece", 2, "rubber", S.cyl(bx(-7.1, SEAT, BORE + 7.6), 2.5, 0, 2.8, { n: 8, r1: 1.8 }));
  put("lens", 2, "lens", S.cyl(bx(10.5, SEAT, BORE + 7.6), 2.3, 0, 1.6, { n: 8, bevel: 0.3 }));

  // ---- the barrel (slides): the breech with its wedge and handle, the thick chamber, the long tube, the fume box, the two-baffle brake
  put("breech", 3, "gun", S.box(bx(-21, 0, BORE - 0.2), 12.6, 11.4, 14.6, { foot: true, bevel: 1.0 }));
  put("wedge", 3, "gunsteel", S.box(bx(-21.5, 0, BORE + 0.2), 8.6, 7.4, 2, { foot: true, bevel: 0.5 }));
  put("breechlever", 3, "gunsteel", [S.beam([-14, -5.6, BORE + 3], [-14, -8.4, BORE + 3], 1.4, 1.4, up, {}), S.beam([-14, -8.2, BORE + 3.4], [-19, -8.6, BORE + 9.4], 1.2, 1.2, up, {})]);
  put("chamber", 3, "gun", S.cyl(bx(-6.6), 5.0, 0, 24, { n: 12, r1: 4.5, bevel: 0.4 }));
  put("sleeve", 3, "gun", S.cyl(bx(17), 4.0, 0, 26, { n: 12, bevel: 0.4 }));
  put("tube", 3, "gunsteel", S.cyl(bx(42.6), 3.0, 0, MUZZLE - 16 - 42.6, { n: 10, r1: 2.55 }));
  put("fumebox", 3, "gun", S.cyl(bx(66), 4.3, 0, 12, { n: 10, bevel: 0.9 }));
  put("brake", 3, "gun", S.cyl(bx(MUZZLE - 16.6), 3.1, 0, 15.6, { n: 10 }));
  for (const x of [MUZZLE - 16.8, MUZZLE - 10.4, MUZZLE - 3.4]) put("baffle", 3, "gun", S.cyl(bx(x), 4.2, 0, 3.4, { n: 10, r1: 5.4, bevel: 0.3 }), sh("baffle"));
  put("bore", 3, "bore", S.cyl(bx(MUZZLE), 2.3, 0, 0.12, { n: 10 }));
  return list;
}
