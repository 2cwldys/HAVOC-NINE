// The tank's track when it is shot off, in the band's own picture (st_tank_track.bmp, 512 x 64: its rows from the top the tread, the inner face
// with the guide horns, the sides; one run along it is the whole band, rig.track_perimeter), so the body's atlas stays as it is:
//   remnants(K, rig, side, bone)   what is left on a side: a run of links caught over the sprocket and hanging behind it, a short one over the
//                                  idler, the sprocket's bare teeth
//   piece(K, rig)                  a length of track on the ground, one end folded back over it
// Triangles of corners { p, uv, bone }. Units and places: ../blender/tank_build.py.
const SPROCKET = [-128, 21, 14.5], IDLER = [130, 23, 12.5], T = 3.5, IN = 51, OUT = 77;
const ROWS = { tread: [0, 40 / 64], inner: [40 / 64, 56 / 64], side: [56 / 64, 63 / 64] };
const rad = (d) => (d * Math.PI) / 180;

/** A band through rings: each { in: [2 corners, inner face], out: [2 corners, tread] }, `s` the length so far; closed at both ends. */
function band(rings, perimeter, bone, u0 = 0) {
  const tris = [], quad = (a, b, c, d) => tris.push([a, b, c], [a, c, d]);
  const len = [0];
  for (let i = 1; i < rings.length; i++) len.push(len[i - 1] + Math.hypot(...rings[i].out[0].map((v, k) => (v + rings[i].in[0][k] - rings[i - 1].out[0][k] - rings[i - 1].in[0][k]) / 2)));
  for (let i = 0; i + 1 < rings.length; i++) {
    const A = rings[i], B = rings[i + 1], ua = u0 + len[i] / perimeter, ub = u0 + len[i + 1] / perimeter, c = (p, u, v) => ({ p, uv: [u, v], bone });
    const [t0, t1] = ROWS.tread, [n0, n1] = ROWS.inner, [e0, e1] = ROWS.side;
    quad(c(A.out[0], ua, t0), c(A.out[1], ua, t1), c(B.out[1], ub, t1), c(B.out[0], ub, t0));
    quad(c(A.in[0], ua, n0), c(B.in[0], ub, n0), c(B.in[1], ub, n1), c(A.in[1], ua, n1));
    quad(c(A.out[0], ua, e0), c(B.out[0], ub, e0), c(B.in[0], ub, e1), c(A.in[0], ua, e1));
    quad(c(A.out[1], ua, e0), c(A.in[1], ua, e1), c(B.in[1], ub, e1), c(B.out[1], ub, e0));
  }
  for (const [R, first] of [[rings[0], true], [rings.at(-1), false]]) {
    const c = (p, u, v) => ({ p, uv: [u, v], bone }), q = [c(R.out[0], 0.1, 0.9), c(R.in[0], 0.1, 0.97), c(R.in[1], 0.14, 0.97), c(R.out[1], 0.14, 0.9)];
    first ? quad(...q) : quad(...q.reverse());
  }
  return tris;
}
const flip = (tris) => tris.map(([a, b, c]) => [a, c, b]);

/** A run of links in the wheels' plane: points [x, z, the direction (degrees) its tread faces], between two y's; `twist` leans the last ones. */
function run(points, side, perimeter, bone, u0) {
  const y0 = side * (IN + 0.4), y1 = side * (OUT - 0.4);
  const rings = points.map(([x, z, face, sway = 0]) => {
    const n = [Math.cos(rad(face)), Math.sin(rad(face))], at = (y, t) => [x + n[0] * t, y + side * sway, z + n[1] * t];
    return { in: [at(y0, 0), at(y1, 0)], out: [at(y0, T), at(y1, T)] };
  });
  return side > 0 ? band(rings, perimeter, bone, u0) : flip(band(rings, perimeter, bone, u0));
}
export function remnants(K, rig, side, bone) {
  const per = rig.track_perimeter, arc = ([cx, cz, r], from, to, step) => { const out = []; for (let a = from; step > 0 ? a <= to : a >= to; a += step) out.push([cx + r * Math.cos(rad(a)), cz + r * Math.sin(rad(a)), a]); return out; };
  // over the sprocket: a broken end sagging before it, round its back, then hanging, its last links turned
  const a = [[-99, 23.5, 62], [-106, 28, 60], [-113.5, 32, 68], ...arc(SPROCKET, 68, 188, 20), [-141.8, 12.5, 176, 0.4], [-140.2, 6.2, 160, 1.2], [-136.6, 1.6, 132, 2.2]];
  // over the idler: a short run, slipped outward
  const b = [[112, 27.5, 118, 1.4], [118.5, 33, 118, 1.2], ...arc(IDLER, 100, -20, -20).map((p) => [...p, 1.0]), [141, 13, -12, 1.6], [138.6, 7.4, -34, 2.4]];
  const tris = [...run(a, side, per, bone, 0.1), ...flip(run(b, side, per, bone, 0.5))];
  // the sprocket's teeth, two rows of ten, in the picture's bright side row
  for (const y of [IN + 7, OUT - 8]) for (let k = 0; k < 10; k++) {
    const m = rad(k * 36 + 9), w = rad(6.5), P = (ang, r, yy) => ({ p: [SPROCKET[0] + r * Math.cos(ang), side * yy, SPROCKET[1] + r * Math.sin(ang)], uv: [0.3 + (r - 13) * 0.004 + (yy - y) * 0.003, 0.945], bone });
    const lo = [P(m - w, 14, y - 1.3), P(m + w, 14, y - 1.3), P(m + w, 14, y + 1.3), P(m - w, 14, y + 1.3)], hi = [P(m - w * 0.4, 17.6, y - 0.9), P(m + w * 0.4, 17.6, y - 0.9), P(m + w * 0.4, 17.6, y + 0.9), P(m - w * 0.4, 17.6, y + 0.9)];
    const t = [[hi[0], hi[1], hi[2]], [hi[0], hi[2], hi[3]]];
    for (let i = 0; i < 4; i++) { const j = (i + 1) % 4; t.push([lo[i], lo[j], hi[j]], [lo[i], hi[j], hi[i]]); }
    tris.push(...(side > 0 ? flip(t) : t));
  }
  void K;
  return tris;
}

/** The loose length: along a bend on the ground, tread down, the far end folded back up and over. Its middle is the origin. */
export function piece(K, rig) {
  const S = K.solids, W = OUT - IN, mid = [];
  for (let k = 0; k <= 9; k++) { const t = k / 9; mid.push({ x: -46 + 74 * t, y: 9 * Math.sin(t * 2.6) - 5, z: 0.15 + 1.5 * Math.max(0, Math.sin(k * 2.1)) * (k > 0 && k < 9 ? 1 : 0), up: 90 }); }
  const e = mid.at(-1), d = S.unit(S.sub([e.x, e.y, 0], [mid.at(-2).x, mid.at(-2).y, 0]));
  // the fold: up round a small bend, then lying back toward the middle on the links below, its end a little raised
  for (const [f, z, up] of [[6, 0.9, 118], [10, 5.2, 158], [10.4, 10.2, 200], [6.4, 13.4, 244], [-1, 13.0, 278], [-8.5, 10.6, 292], [-16, 8.0, 284], [-23, 7.4, 268], [-30, 9.0, 258]]) mid.push({ x: e.x + d[0] * f, y: e.y + d[1] * f, z, up });
  const rings = mid.map((m, i) => {
    const a = mid[Math.max(0, i - 1)], b = mid[Math.min(9, i + 1)], along = i <= 9 ? S.unit([b.x - a.x, b.y - a.y, 0]) : d, sideV = [-along[1], along[0], 0];
    // up: where the inner face looks, in the plane of the bend (90 straight up)
    const n = S.add(S.mul(along, -Math.cos(rad(180 - m.up)) * -1), [0, 0, Math.sin(rad(m.up))]);
    const at = (w, t) => S.add(S.add([m.x, m.y, m.z], S.mul(sideV, w)), S.mul(n, t));
    return { out: [at(-W / 2, 0), at(W / 2, 0)], in: [at(-W / 2, T), at(W / 2, T)] };
  });
  return flip(band(rings, rig.track_perimeter, "root", 0.2)).map((t) => t);
}
