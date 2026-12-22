// The sentry kit's shape: the placed turret's own head (export-map/h9_drainage/turret.mjs, bones 1, 10 and 11), part for part and in its own
// units, lifted off its column with the gun level, and made to be carried: the yoke and the turntable under it, a stub of the column's
// collar, the three legs folded up along it, the olive ammunition box slung on the right with its belt, and two round grips.
// Units: the turret's (the player's 72 tall world). Origin: the gun's pitch pivot; +x the muzzle, +y the left, +z up.
//   parts({ low })   [{ name, mat, tris, up }]     mat: hull dark steel black brass hazard olive rust rubber lamp
import { K } from "./bake.mjs";
const S = K.solids;
const { add, sub, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0];

// where the hands hold it: the middle of each grip, its axis (up along it) and its radius
export const GRIP = {
  right: { at: [-9.6, 1.7, 1.2], axis: unit([0.3, 0, 1]), r: 0.92, len: 5.0 },
  left: { at: [1.8, 9.0, -0.6], axis: unit([0, 0, 1]), r: 0.92, len: 5.6 },
};
// in a player's hands: the players' left hand lies open under a rifle's fore-end, so there the left grip is a bar along the gun that lies in that palm
export const HELD = { right: { ...GRIP.right, at: [-9.6, 5.4, 1.2] }, left: { ...GRIP.left, at: [2.2, 7.7, 2.5], axis: [1, 0, 0], r: 1.0, len: 9.0 } };
export const BARREL = { root: 8.97, tip: 22.4, y: -0.2 };
export const LOW = -15.4; // the lowest point: the collar's foot

// parts alike wear the same place of the picture
const SHARED = new Set(["fin", "latch", "bolt", "tube", "bore", "ring", "trunnion", "trunnionpin", "knee", "foot", "link", "round", "cap", "bar"]);
export function parts({ low = false } = {}) {
  const list = [];
  const n = (full, less) => (low ? less : full);
  const put = (name, mat, solids, o = {}) => list.push({ name, mat, share: SHARED.has(name) ? name : undefined, tris: [solids].flat().flatMap((s) => S.trisOf(s).map((t) => t.map((c) => c.p ?? c))), up, ...o });
  const pl = (p, z = up, x = fwd) => S.place(p, z, x);
  const bv = (v) => (low ? 0 : v);

  // ---- the gun: the armoured receiver, its sensor and visor, the mantlet, the fins
  put("receiver", "hull", S.box(pl([-5.0, 0, 0], fwd, up), 8.4, 8.4, 12.5, { foot: true, cut: 1.0, bevel: 0.7, bevelFoot: 0.7 }));
  put("sensor", "dark", S.box(pl([1.0, 0, 4.2]), 5.6, 4.0, 2.2, { foot: true, bevel: 0.5, cut: bv(0.4) }));
  put("visor", "lamp", S.box(pl([3.85, 0, 5.3]), 0.5, 3.2, 0.9));
  put("mantlet", "dark", S.plate(pl([7.5, 0, 0.3], fwd, up), S.rect(9.6, 8.8, 1.6), 1.2, { bevel: 0.4, top: 0.92 }));
  for (const s of [1, -1]) for (const z of [-2.4, -0.4, 1.6]) {
    if (low && z === -0.4) continue;
    put("fin", "steel", S.box(pl([-1.6, s * 4.4, z]), 6.2, 0.6, 0.7, { bevel: bv(0.15) }));
  }
  // the top: a feed cover with its hinge and two latches, behind the sensor
  put("cover", "hull", S.box(pl([-3.3, 0, 4.2]), 2.6, 4.6, 0.7, { foot: true, bevel: 0.25 }));
  if (!low) for (const s of [1, -1]) put("latch", "steel", S.box(pl([-3.3, s * 1.6, 4.9]), 1.5, 0.5, 0.35, { foot: true, bevel: 0.1 }));
  // the back: a dark plate, bolted, a lamp that shows the side, the feed's steel stub (the turret's own), the bracket of the rear grip
  put("backplate", "dark", S.plate(pl([-4.9, 0, -0.2], [-1, 0, 0], up), S.rect(6.6, 6.6, 0.9), 0.7, { bevel: 0.25 }));
  put("backlamp", "lamp", S.box(pl([-5.65, -1.7, 2.1]), 0.35, 1.2, 0.8));
  put("backstub", "steel", S.cyl(pl([-5.5, -1.7, -1.3], [-1, 0, 0], up), 1.05, 0, 1.3, { n: n(10, 6), bevel: bv(0.25) }));
  if (!low) for (const y of [-2.7, 2.7]) for (const z of [-2.9]) put("bolt", "steel", S.cyl(pl([-5.6, y, z], [-1, 0, 0], up), 0.42, 0, 0.3, { n: 6 }));
  // the antenna, short, leaning back as on the turret
  put("antenna", "black", S.tube([-0.6, -3.1, 3.8], [-2.8, -3.7, 9.6], 0.2, { n: 4 }));
  put("antennatip", "lamp", S.box(pl([-2.85, -3.72, 9.8]), 0.55, 0.55, 0.6));

  // ---- the barrels: the core and the three tubes, the jacket with its rings, the muzzle block
  const bx = (x) => S.place([x, BARREL.y, 0], fwd, up);
  const B = BARREL.root;
  if (!low) put("core", "steel", S.cyl(bx(B - 1), 0.55, 0, 13.6, { n: 6 }));
  for (let k = 0; k < 3; k++) {
    const a = (k / 3) * 2 * Math.PI, y = BARREL.y + Math.sin(a) * 1.3, z = Math.cos(a) * 1.3;
    put("tube", "dark", S.tube([B + (low ? 6 : 0), y, z], [BARREL.tip - 0.1, y, z], 0.66, { n: n(8, 5) }));
    if (!low) put("bore", "bore", S.cyl(S.place([BARREL.tip - 0.12, y, z], fwd, up), 0.42, 0, 0.1, { n: 6 }));
  }
  put("jacket", "dark", S.cyl(bx(B - 0.4), 2.3, 0, 7.6, { n: n(14, 8), bevel: bv(0.2) }));
  for (const at of [1.4, 3.2, 5.0]) { if (low && at === 3.2) continue; put("ring", "steel", S.cyl(bx(B + at), 2.52, 0, 0.55, { n: n(14, 8) })); }
  put("spacer", "steel", S.cyl(bx(B + 9.0), 2.0, 0, 0.8, { n: n(12, 7), bevel: bv(0.2) }));
  put("muzzle", "dark", S.cyl(bx(BARREL.tip - 2.8), 2.1, 0, 2.4, { n: n(12, 7), bevel: bv(0.3) }));
  put("muzzlering", "black", S.cyl(bx(BARREL.tip - 2.0), 2.32, 0, 0.6, { n: n(12, 7) }));

  // ---- the yoke: its two cheeks and trunnions, the turntable, the collar it lifts off by, the ring under it
  const cheek = [[-3.6, -10.1], [4.0, -10.1], [2.1, 1.9], [-2.1, 1.9]];
  for (const s of [1, -1]) {
    const poly = cheek.map(([x, z]) => [x, -z]);
    put("cheek", "hull", S.plate(S.place([0, s > 0 ? 4.6 : -6.3, 0], [0, 1, 0], fwd), S.area2(poly) < 0 ? poly.reverse() : poly, 1.7, { bevel: 0 }));
    if (!low || s < 0) put("trunnion", "steel", S.cyl(S.place([0, s * 6.3, 0], [0, s, 0], fwd), 2.0, 0, 0.8, { n: n(12, 8), bevel: bv(0.25) }));
    if (!low) put("trunnionpin", "dark", S.cyl(S.place([0, s * 7.05, 0], [0, s, 0], fwd), 0.8, 0, 0.35, { n: 6 }));
  }
  put("turntable", "dark", S.cyl(pl([0.3, 0, -11.9]), 6.4, 0, 1.8, { n: n(16, 10), bevel: bv(0.4) }));
  put("collar", "dark", S.cyl(pl([0.3, 0, -15.0]), 4.6, 0, 3.1, { n: n(14, 9), r1: 5.6 }));
  put("collarring", "steel", S.cyl(pl([0.3, 0, LOW]), 4.9, 0, 0.8, { n: n(14, 9), bevel: bv(0.2) }));

  // ---- the three legs, folded up: two forward along the barrel's sides, one back under the grip; the turret's beams and steel feet
  const leg = (root, foot, name) => {
    const d = unit(sub(foot, root));
    put(name, "dark", S.beam(root, foot, 2.4, 1.9, up, { bevel: bv(0.3) }));
    put("knee", "steel", S.cyl(S.place(add(root, [0, -1.3, 0]), [0, 1, 0], fwd), 1.25, 0, 2.6, { n: n(10, 6), bevel: bv(0.2) }));
    put("foot", "steel", S.box(S.place(foot, d, up), 4.4, 3.4, 1.4, { bevel: 0.45, cut: bv(0.5) }));
  };
  leg([4.6, 4.0, -11.4], [15.6, 4.9, -6.4], "leg");
  leg([4.6, -4.0, -11.4], [15.6, -4.9, -6.4], "leg");
  leg([-4.6, 0, -11.6], [-11.6, 0, -8.6], "leg");

  // ---- the olive ammunition box on the right, its hazard plate, the belt from it over into the feed
  put("ammobox", "olive", S.box(pl([-1.8, -9.6, -8.6]), 6.6, 4.4, 6.4, { foot: true, bevel: 0.5, cut: 0.5 }));
  put("ammolid", "olive", S.box(pl([-1.8, -9.6, -2.3]), 6.9, 4.7, 0.6, { foot: true, bevel: 0.2 }));
  put("ammohaz", "hazard", S.plate(pl([-1.8, -11.8, -5.6], [0, -1, 0], up), S.rect(3.6, 4.6, 0.4), 0.15, {}));
  put("ammohaz", "hazard", S.plate(pl([-5.1, -9.6, -5.6], [-1, 0, 0], up), S.rect(3.0, 3.0, 0.4), 0.15, {}));
  const belt = low ? [[-1.8, -8.6, -1.2], [-1.8, -6.4, 2.6], [-2.2, -3.6, 4.6]] : [[-1.8, -9.2, -1.5], [-1.8, -8.7, 0.5], [-1.8, -7.6, 2.4], [-1.8, -6.0, 3.8], [-2.0, -4.2, 4.6]];
  belt.forEach((p, i) => {
    const a = belt[Math.max(0, i - 1)], b = belt[Math.min(belt.length - 1, i + 1)], t = unit(sub(b, a));
    put("link", "black", S.box(S.place(p, S.cross(t, [1, 0, 0]), t), low ? 4.0 : 1.7, 3.4, 0.5));
    if (!low || i === 1) put("round", "brass", S.cyl(S.place(add(p, add(mul(S.cross(t, [1, 0, 0]), 0.42), [-1.9, 0, 0])), fwd, up), 0.68, 0, 3.8, { n: n(8, 5), r1: 0.6 }));
  });

  // ---- the grips: a rubbered round bar between two steel arms, collars at its ends
  const grip = (g, arms) => {
    const a = add(g.at, mul(g.axis, -g.len / 2)), b = add(g.at, mul(g.axis, g.len / 2));
    put("bar", "rubber", S.tube(a, b, g.r, { n: n(10, 6), up: fwd }));
    for (const e of [a, b]) put("cap", "steel", S.cyl(S.place(add(e, mul(g.axis, -0.3)), g.axis, fwd), g.r + 0.2, 0, 0.6, { n: n(10, 6), bevel: bv(0.12) }));
    for (const [from, e] of [[arms[0], a], [arms[1], b]]) put("arm", "steel", S.beam(from, e, 1.15, 0.8, up, { bevel: 0 }));
  };
  const G = low ? HELD : GRIP, ry = G.right.at[1];
  grip(G.right, low ? [[-5.2, 3.0, -1.7], [-5.2, 3.0, 2.6]] : [[-5.2, ry, -1.7], [-5.2, ry, 2.6]]);
  grip(G.left, low ? [[-2.3, 4.0, 1.6], [6.7, 4.0, 1.6]] : [[1.8, 6.2, -3.1], [1.8, 4.2, 2.3]]);
  if (!low) put("trigger", "black", S.beam([-7.4, 1.7, 2.5], [-7.7, 1.7, 0.8], 0.55, 0.35, fwd, {}));
  return list;
}
export const count = (list) => list.reduce((s, p) => s + p.tris.length, 0);
