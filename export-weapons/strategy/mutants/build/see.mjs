// What one sees of a body from a side: for each pixel the nearest face, seen from its front or its back, and where on it. Used by mutants.mjs and gaps.mjs.
export const VIEWS = [["behind", 180, 10], ["behind, high", 180, 45], ["above", 90, 88], ["left", 90, 10], ["right", 270, 10], ["left behind, high", 140, 30], ["right behind, high", 220, 30], ["front", 0, 10], ["left ahead", 45, 20], ["right ahead", 315, 20]], W = 300, H = 240;
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export function frameOf(T) { const P = T.flat(), mid = [0, 1, 2].map((k) => (Math.min(...P.map((p) => p[k])) + Math.max(...P.map((p) => p[k]))) / 2); return { mid, k: Math.min(W, H) / 2 / Math.max(...P.map((p) => Math.hypot(...p.map((v, k) => v - mid[k])))) }; }
// T: triangles of three places; -> face (its number + 1, 0 nothing), back (1: seen from its back), w (the shares of the second and third corner)
export function see(T, { mid, k }, [, yaw, pitch]) {
  const [y, p] = [yaw, pitch].map((d) => d * Math.PI / 180), toward = [Math.cos(p) * Math.cos(y), Math.cos(p) * Math.sin(y), Math.sin(p)], right = [-Math.sin(y), Math.cos(y), 0], up = [-Math.sin(p) * Math.cos(y), -Math.sin(p) * Math.sin(y), Math.cos(p)];
  const Z = new Float32Array(W * H).fill(-1e9), face = new Int32Array(W * H), back = new Uint8Array(W * H), w = new Float32Array(W * H * 2);
  T.forEach((t, i) => {
    const q = t.map((c) => { const d = c.map((v, n) => v - mid[n]); return [W / 2 + dot(d, right) * k, H / 2 - dot(d, up) * k, dot(d, toward)]; }), area = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1]); if (Math.abs(area) < 1e-6) return;
    const x0 = Math.max(0, Math.floor(Math.min(q[0][0], q[1][0], q[2][0]))), x1 = Math.min(W - 1, Math.ceil(Math.max(q[0][0], q[1][0], q[2][0]))), y0 = Math.max(0, Math.floor(Math.min(q[0][1], q[1][1], q[2][1]))), y1 = Math.min(H - 1, Math.ceil(Math.max(q[0][1], q[1][1], q[2][1])));
    for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) {
      const b = ((x - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (y - q[0][1])) / area, c = ((q[1][0] - q[0][0]) * (y - q[0][1]) - (x - q[0][0]) * (q[1][1] - q[0][1])) / area, a = 1 - b - c; if (a < 0 || b < 0 || c < 0) continue;
      const z = q[0][2] * a + q[1][2] * b + q[2][2] * c + (area > 0 ? .02 : 0), o = y * W + x; if (z <= Z[o]) continue; Z[o] = z; face[o] = i + 1; back[o] = area > 0 ? 0 : 1; w[o * 2] = b; w[o * 2 + 1] = c;
    }
  });
  return { face, back, w };
}
