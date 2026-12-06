// The mech's gear: a rotary gun on each forearm and a rocket pod on the right shoulder, made with SMAK's workshop in
// model space as the model stands in POSE, each corner on the bone that carries it (the forearms', the torso's).
// One picture (mech_gear.bmp, 256x256) painted zone by zone: flat paint, edges and wear lines placed by hand.
// makeGear(smak, src, pose, { podAt }) -> { tris, texture }; podAt: the right pauldron slab's top (shell.mjs)
const ZONES = {
  HOUSING: { x: 2, y: 2, w: 150, h: 60 },
  HOUSING_CAP: { x: 156, y: 2, w: 44, h: 44 },
  BARREL: { x: 2, y: 66, w: 150, h: 22 },
  MUZZLE: { x: 156, y: 50, w: 96, h: 38 },
  POD: { x: 2, y: 92, w: 190, h: 84 },
  POD_FRONT: { x: 196, y: 92, w: 56, h: 56 },
  POD_BACK: { x: 196, y: 152, w: 56, h: 56 },
  TUBE: { x: 2, y: 180, w: 120, h: 24 },
  TUBE_CAP: { x: 126, y: 180, w: 32, h: 32 },
  STRUT: { x: 2, y: 214, w: 160, h: 40 },
};

const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => mul(a, 1 / Math.hypot(...a));
const hex = (h) => [((h >> 16) & 255) / 255, ((h >> 8) & 255) / 255, (h & 255) / 255];

// a frame: o the origin, X the axis a part is turned along, Y and Z across it
const frame = (o, X, upHint) => {
  X = norm(X);
  const Z = norm(sub(upHint, mul(X, dot(upHint, X))));
  return { o, X, Y: cross(Z, X), Z };
};
const at = (F) => (s, a, b) => add(F.o, add(mul(F.X, s), add(mul(F.Y, a), mul(F.Z, b))));

export function makeGear(smak, src, pose, { podAt } = {}) {
  const { workshop: W } = smak;
  const M = W.shape(256, 256), S = W.sheet(256, 256, hex(0x2a2522));
  const P = smak.posed(src, pose);
  const bones = smak.readMdl(src).bones;
  const bonePos = (name) => { const m = P.pose[bones.indexOf(name)]; return [m[0][3], m[1][3], m[2][3]]; };
  const parts = []; // [first tri, last tri, bone]
  const piece = (bone, build) => { const a = M.tris.length; build(); parts.push([a, M.tris.length, bone]); };

  // How far the forearm's own mesh reaches from its line, towards the outside: the gun sits beyond it
  function reach(F, boneNames, len) {
    const ids = boneNames.map((n) => bones.indexOf(n));
    let out = 0;
    for (const t of P.tris) for (const c of t.c) {
      if (!ids.includes(c.bone)) continue;
      const d = sub(c.p, F.o), s = dot(d, F.X);
      if (s < -4 || s > len) continue;
      out = Math.max(out, dot(d, F.Z));
    }
    return out;
  }

  // A rotary gun along a forearm: a housing as long as the forearm, three barrels past the hand, a muzzle ring
  function gun(side) {
    const fore = side === "R" ? "IroGolem_Rforearm" : "IroGolem_Lforearm";
    const hand = side === "R" ? "rhand_g" : "IroGolem_Lhand";
    const elbow = bonePos(fore), wrist = bonePos(hand);
    const along = norm(sub(wrist, elbow)), len = Math.hypot(...sub(wrist, elbow));
    const outside = side === "R" ? [0, -1, 0] : [0, 1, 0];
    const F0 = frame(elbow, along, outside);
    const lift = reach(F0, [fore, hand], len + 10) + 3; // the gun's middle line, out from the forearm's
    const F = { ...F0, o: add(elbow, mul(F0.Z, lift + 5)) };
    const p = at(F);
    piece(fore, () => {
      // the housing: an eight-sided body, its edges cut, thicker at the elbow end where the feed is
      const sq = (half) => (a) => half / Math.pow(Math.abs(Math.cos(a)) ** 5 + Math.abs(Math.sin(a)) ** 5, 1 / 5);
      M.turn([{ s: 2, r: sq(6) }, { s: 3.5, r: sq(7.6), crease: true }, { s: len * 0.55, r: sq(7.6) }, { s: len * 0.62, r: sq(6.8), crease: true },
        { s: len + 4, r: sq(6.4) }, { s: len + 5.5, r: sq(5.2), crease: true }], ZONES.HOUSING,
      { name: `housing${side}`, sides: 16, seam: Math.PI, at: p, caps: [{ dome: 0.6, zone: ZONES.HOUSING_CAP }, { dome: 0.4, zone: ZONES.HOUSING_CAP }] });
      // three barrels round the middle line, standing well out of the housing's end: long, dark, apart from each other
      for (let k = 0; k < 3; k++) {
        const a = (2 * Math.PI * k) / 3 + 0.5, ca = 3.1 * Math.cos(a), sa = 3.1 * Math.sin(a);
        M.turn([[len + 4, 1.55], [len + 38, 1.55], { s: len + 38.6, r: 1.15, crease: true }], ZONES.BARREL,
          { name: `barrel${side}${k}`, sides: 8, at: (s, y, z) => p(s, y + ca, z + sa), caps: [false, { dome: -0.6, zone: ZONES.TUBE_CAP }] });
      }
      // the muzzle ring holding their ends, a clamp ring half way, and the drum where they leave the housing
      for (const [s0, s1, r] of [[len + 32, len + 36.5, 5.6], [len + 18, len + 20.5, 5.0], [len + 4.5, len + 8, 5.4]])
        M.turn([{ s: s0, r: r - 0.8 }, { s: s0 + 0.6, r, crease: true }, { s: s1 - 0.6, r }, { s: s1, r: r - 0.8, crease: true }], ZONES.MUZZLE,
          { name: `ring${side}${s0}`, sides: 12, at: p, caps: [true, true] });
    });
  }
  gun("R");
  gun("L");

  // The rocket pod on the right shoulder: a box of six tubes, its corners rounded, standing on the right pauldron's flat
  // slab (shell.mjs) on a squat saddle; hung on the shoulder cover's bone, as the slab is
  piece("IroGolem_shouldercover", () => {
    const top = podAt ?? [-10, -40, 200];
    const centre = [top[0] - 1, top[1], top[2] + 11.5];
    const F = frame(centre, [1, 0, 0.12], [0, 0, 1]);
    const p = at(F);
    const box = (hy, hz, n = 6) => (a) => 1 / Math.pow(Math.abs(Math.cos(a) / hy) ** n + Math.abs(Math.sin(a) / hz) ** n, 1 / n);
    M.turn([{ s: -16, r: box(10.5, 8.5) }, { s: -14.8, r: box(11.5, 9.5), crease: true }, { s: 13.5, r: box(11.5, 9.5) },
      { s: 15, r: box(10.8, 8.9), crease: true }], ZONES.POD,
    { name: "pod", sides: 20, seam: Math.PI, at: p, caps: [{ dome: 0.5, zone: ZONES.POD_BACK }, { dome: 0.01, zone: ZONES.POD_FRONT }] });
    // the tubes' mouths, standing a little out of the front
    for (const y of [-6, 0, 6]) for (const z of [-3.6, 3.6])
      M.turn([[14.5, 2.6], [16.6, 2.6], { s: 17, r: 2.1, crease: true }], ZONES.TUBE,
        { name: `tube${y}${z}`, sides: 8, at: (s, a, b) => p(s, a + y, b + z), caps: [false, { dome: -1.2, zone: ZONES.TUBE_CAP }] });
    // the saddle under it: a squat drum across the slab's top
    const Fm = frame([centre[0] - 2, centre[1] - 6, top[2] - 1], [0, 1, 0], [0, 0, 1]);
    M.turn([[0, 4.5], [0.8, 5.5], { s: 11, r: 5.5 }, { s: 12, r: 4.5, crease: true }], ZONES.STRUT,
      { name: "saddle", sides: 10, at: at(Fm), caps: [true, true] });
  });

  paintGear(W, S);
  const tris = [];
  for (const [a, b, bone] of parts) for (let i = a; i < b; i++) tris.push(M.tris[i].map((c) => ({ ...c, bone })));
  return { tris, texture: smak.indexed(S.image(), "mech_gear.bmp"), zones: ZONES };
}

// The paint: flat colours with hand-placed edges, panel lines, rivets and wear, in the yellow, grey and red dust of
// the body's picture
function paintGear(W, S) {
  const Y = hex(0xd9a226), YL = hex(0xf0c858), YD = hex(0x8a6414), BLK = hex(0x16130f), ST = hex(0x6a6c6c), STL = hex(0xa8a8a2);
  const GUN = hex(0x2c2e30), GUNL = hex(0x55585a), DUST = hex(0x8a3f22), RED = hex(0xb02a1a);
  const band = (v, h, edge) => v < edge || v > h - edge;
  // the housing: dark gunmetal (it stands out from the yellow arm), a seam along it, rivets, its ends worn to steel,
  // a yellow-and-black warning band at the front only
  S.zone(ZONES.HOUSING, (u, v) => {
    const { w, h } = ZONES.HOUSING, t = v / h;
    let c = t > 0.2 && t < 0.8 ? GUNL : t > 0.12 && t < 0.88 ? GUN : BLK;    // lit faces lighter, the turn's edges darker
    if (Math.abs(t - 0.5) < 0.012) c = BLK;                                     // the seam on top
    if (u > w * 0.5 && u < w * 0.53) c = BLK;                                   // the panel line where the housing narrows
    if ([[20, 0.3], [20, 0.7], [62, 0.3], [62, 0.7], [118, 0.3], [118, 0.7]].some(([x, y]) => Math.hypot(u - x, (t - y) * h) < 1.6)) c = STL;
    if ((u < 6 || u > w - 5) && (t * 37) % 3 < 1.2) c = ST;                      // the ends chipped to steel
    if (t > 0.78 && u % 13 < 4 && u > 30) c = W.mix(c, DUST, 0.45);             // dust caught on the underside
    if (u > w * 0.8 && u < w - 8 && t > 0.3 && t < 0.7) c = ((u + v * 1.0) % 10) < 5 ? BLK : Y;
    return c;
  });
  S.zone(ZONES.HOUSING_CAP, (u, v) => { const d = Math.hypot(u - 22, v - 22); return d > 18 ? GUN : d > 12 ? GUNL : d > 5 ? GUN : BLK; });
  S.zone(ZONES.BARREL, (u, v) => { const t = v / ZONES.BARREL.h; const c = t > 0.35 && t < 0.5 ? GUNL : t > 0.2 && t < 0.65 ? GUN : BLK; return u > ZONES.BARREL.w - 14 ? W.mix(c, BLK, 0.6) : c; });
  S.zone(ZONES.MUZZLE, (u, v) => { const t = v / ZONES.MUZZLE.h; return band(v, ZONES.MUZZLE.h, 3) ? GUN : t > 0.35 && t < 0.6 ? STL : ST; });
  S.zone(ZONES.TUBE, (u, v) => { const t = v / ZONES.TUBE.h; return t > 0.3 && t < 0.55 ? GUNL : GUN; });
  S.zone(ZONES.TUBE_CAP, (u, v) => { const d = Math.hypot(u - 16, v - 16); return d < 5 ? RED : d < 7 ? hex(0x5a1810) : BLK; });
  S.zone(ZONES.STRUT, (u, v) => { const t = v / ZONES.STRUT.h; return t > 0.25 && t < 0.55 ? STL : t > 0.1 && t < 0.8 ? ST : GUN; });
  // the pod: yellow box, a black-and-yellow band round the front, a stencilled number on each side, wear on its corners
  S.zone(ZONES.POD, (u, v) => {
    const { w, h } = ZONES.POD, t = v / h;
    const corner = [0.125, 0.375, 0.625, 0.875].some((k) => Math.abs(t - k) < 0.03);
    let c = corner ? YL : Y;
    if (u < 4 || u > w - 4) c = YD;
    if (u > w * 0.78 && u < w - 5) c = ((u + v) % 12) < 6 ? BLK : Y;           // the warning band
    if (Math.abs(u - w * 0.35) < 0.8) c = BLK;                                   // the panel line
    if (corner && (u * 7 + v * 3) % 23 < 4) c = STL;                             // the corners rubbed to steel
    // "07" in stencil on both flanks (t 0.25 and 0.75): two 3x5 digits, 2 px a cell
    const D = { 0: ["111", "101", "101", "101", "111"], 7: ["111", "001", "010", "010", "010"] };
    for (const mid of [0.25, 0.75]) {
      const gx = Math.floor((u - w * 0.5) / 2.4), gy = Math.floor((v - (mid * h - 6)) / 2.4);
      if (gy >= 0 && gy < 5) {
        const digit = gx >= 0 && gx < 3 ? D[0] : gx >= 4 && gx < 7 ? D[7] : null;
        if (digit && digit[gy][gx >= 4 ? gx - 4 : gx] === "1") c = BLK;
      }
    }
    if (t > 0.45 && t < 0.55 && u < w * 0.6) c = W.mix(c, DUST, 0.4);         // the dust on its underside
    return c;
  });
  S.zone(ZONES.POD_FRONT, (u, v) => (Math.abs(u - 28) > 24 || Math.abs(v - 28) > 24 ? YD : GUN));
  S.zone(ZONES.POD_BACK, (u, v) => {
    const e = Math.max(Math.abs(u - 28), Math.abs(v - 28));
    if (e > 24) return YD;
    if ([[10, 10], [46, 10], [10, 46], [46, 46]].some(([x, y]) => Math.hypot(u - x, v - y) < 2)) return STL;
    return Math.abs(u - 28) < 10 && Math.abs(v - 28) < 6 ? GUN : Y;
  });
}
