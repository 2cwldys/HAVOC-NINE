// Boxes the derelict is made of, over SMAK's brushes (make/maps/source.mjs). The same small helpers as adv_space_asteroid/kit.mjs,
// kept here so that a change there never moves this map.
import { S } from "./lib.mjs";
const { box } = S;

// a box is [x0, y0, z0, x1, y1, z1]
export const B = (b, texture) => box([b[0], b[1], b[2]], [b[3], b[4], b[5]], texture);
export const grown = (b, t) => [b[0] - t, b[1] - t, b[2] - t, b[3] + t, b[4] + t, b[5] + t];
const meets = (a, b) => [0, 1, 2].every((k) => a[k] < b[k + 3] && b[k] < a[k + 3]);

/** What is left of a box when others are taken out of it, as few boxes as a greedy join makes. */
export function minus(b, holes) {
  const cut = holes.filter((h) => meets(b, h));
  if (!cut.length) return [b];
  const marks = [0, 1, 2].map((k) => [...new Set([b[k], b[k + 3], ...cut.flatMap((h) => [h[k], h[k + 3]]).filter((v) => v > b[k] && v < b[k + 3])])].sort((p, q) => p - q));
  const [X, Y, Z] = marks, nx = X.length - 1, ny = Y.length - 1, nz = Z.length - 1, full = new Uint8Array(nx * ny * nz), at = (i, j, k) => (i * ny + j) * nz + k;
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) for (let k = 0; k < nz; k++) {
    const p = [(X[i] + X[i + 1]) / 2, (Y[j] + Y[j + 1]) / 2, (Z[k] + Z[k + 1]) / 2];
    full[at(i, j, k)] = cut.some((h) => [0, 1, 2].every((q) => p[q] > h[q] && p[q] < h[q + 3])) ? 0 : 1;
  }
  const out = [];
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) for (let k = 0; k < nz; k++) {
    if (!full[at(i, j, k)]) continue;
    let K = k, J = j, I = i;
    while (K + 1 < nz && full[at(i, j, K + 1)]) K++;
    const row = (jj) => { for (let q = k; q <= K; q++) if (!full[at(i, jj, q)]) return false; return true; };
    while (J + 1 < ny && row(J + 1)) J++;
    const slab = (ii) => { for (let jj = j; jj <= J; jj++) for (let q = k; q <= K; q++) if (!full[at(ii, jj, q)]) return false; return true; };
    while (I + 1 < nx && slab(I + 1)) I++;
    for (let ii = i; ii <= I; ii++) for (let jj = j; jj <= J; jj++) for (let q = k; q <= K; q++) full[at(ii, jj, q)] = 0;
    out.push([X[i], Y[j], Z[k], X[I + 1], Y[J + 1], Z[K + 1]]);
  }
  return out;
}

/**
 * The six walls round an open box, `t` thick, with the boxes of `holes` taken out. tex: { wall, floor, ceiling, roof?, rim? };
 * open: no roof (the hangar's, torn away); floor false: no floor (the caller lays its own).
 */
export function room(inner, holes, tex, { t = 16, open = false, floor = true } = {}) {
  const [x0, y0, z0, x1, y1, z1] = inner, o = grown(inner, t), out = [];
  const put = (b, wears) => { for (const q of minus(b, holes)) out.push(B(q, wears)); };
  const rim = tex.rim ?? tex.wall;
  if (floor) put([o[0], o[1], o[2], o[3], o[4], z0], { top: tex.floor, bottom: tex.under ?? tex.wall, sides: rim });
  if (!open) put([o[0], o[1], z1, o[3], o[4], o[5]], { top: tex.roof ?? tex.wall, bottom: tex.ceiling, sides: rim });
  put([o[0], o[1], z0, x0, o[4], z1], tex.wall); put([x1, o[1], z0, o[3], o[4], z1], tex.wall);
  put([x0, o[1], z0, x1, y0, z1], tex.wall); put([x0, y1, z0, x1, o[4], z1], tex.wall);
  return out;
}
