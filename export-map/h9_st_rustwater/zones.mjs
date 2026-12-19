// Each zone from above, before any compile: the ground as it is worn (plan.mjs surface) and lit, the ways' edges, the channel's walls, the
// nodes' pads (cyan), the landing squares (magenta), the forward spots (yellow), the nests (violet), the set pieces (white), and the ruins
// (landmarks.mjs): the parts standing on the ground in red, what stands over the ground (bridges, galleries, shells on legs) in orange, the
// rail beds in grey. For laying out a ruin round what the game needs clear.
//   node zones.mjs [letters] [--px 6]      out/zones/<letter>.png, 6,144 units across (6 units a pixel unless told)
import { heavyLock } from "../heavy.mjs";
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT } from "./lib.mjs";
import * as P from "./plan.mjs";
import { design } from "./landmarks.mjs";
import { COLOUR } from "./layout.mjs";

const args = process.argv.slice(2), pxAt = args.indexOf("--px"), per = pxAt >= 0 ? Number(args[pxAt + 1]) : 6, letters = args.filter((a, i) => /^[A-I]+$/.test(a) && i !== pxAt + 1).join("");
const SPAN = 6144, W = Math.round(SPAN / per), dir = join(OUT, "zones");
mkdirSync(dir, { recursive: true });
heavyLock("h9_st_rustwater zone plans"); // one heavy job at a time
const D = design();
for (const z of P.ZONES) {
  if (letters && !letters.includes(z.letter)) continue;
  const [cx, cy] = z.at, x0 = cx - SPAN / 2, y1 = cy + SPAN / 2, rgba = new Uint8Array(W * W * 4);
  const toPx = (x, y) => [(x - x0) / per, (y1 - y) / per], toW = (px, py) => [x0 + (px + 0.5) * per, y1 - (py + 0.5) * per];
  const sun = [-0.5, 0.5, 0.72].map((v, _, a) => v / Math.hypot(...a));
  for (let py = 0; py < W; py++) for (let px = 0; px < W; px++) {
    const [x, y] = toW(px, py), h = per, dx = (P.ground(x + h, y) - P.ground(x - h, y)) / (2 * h), dy = (P.ground(x, y + h) - P.ground(x, y - h)) / (2 * h);
    const n = [-dx, -dy, 1].map((v, _, a) => v / Math.hypot(...a)), lit = 0.5 + 0.7 * Math.max(0, n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]);
    const c = COLOUR[P.surface(x, y, n[2])] ?? [255, 0, 255], i = (py * W + px) * 4;
    for (let k = 0; k < 3; k++) rgba[i + k] = Math.max(0, Math.min(255, Math.round(c[k] * lit)));
    rgba[i + 3] = 255;
  }
  const blend = (px, py, col, a) => { if (px < 0 || py < 0 || px >= W || py >= W) return; const i = (py * W + px) * 4; for (let k = 0; k < 3; k++) rgba[i + k] = Math.round(rgba[i + k] * (1 - a) + col[k] * a); };
  const fill = (poly, col, a) => {
    const pts = poly.map(([x, y]) => toPx(x, y)), xs = pts.map((p) => p[0]), ys = pts.map((p) => p[1]);
    for (let py = Math.max(0, Math.floor(Math.min(...ys))); py <= Math.min(W - 1, Math.ceil(Math.max(...ys))); py++) for (let px = Math.max(0, Math.floor(Math.min(...xs))); px <= Math.min(W - 1, Math.ceil(Math.max(...xs))); px++) {
      let inside = true, sign = 0;
      for (let k = 0; k < pts.length && inside; k++) { const [ax, ay] = pts[k], [bx, by] = pts[(k + 1) % pts.length], c = (bx - ax) * (py + 0.5 - ay) - (by - ay) * (px + 0.5 - ax); if (Math.abs(c) < 1e-9) continue; const s = Math.sign(c); if (!sign) sign = s; else if (s !== sign) inside = false; }
      if (inside) blend(px, py, col, a);
    }
  };
  const line = (a, b, col, alpha = 1) => { const [ax, ay] = toPx(...a), [bx, by] = toPx(...b), n = Math.ceil(Math.hypot(bx - ax, by - ay)) + 1; for (let k = 0; k <= n; k++) blend(Math.round(ax + ((bx - ax) * k) / n), Math.round(ay + ((by - ay) * k) / n), col, alpha); };
  const circle = ([x, y], r, col) => { const n = 96; for (let k = 0; k < n; k++) line([x + r * Math.cos((2 * Math.PI * k) / n), y + r * Math.sin((2 * Math.PI * k) / n)], [x + r * Math.cos((2 * Math.PI * (k + 1)) / n), y + r * Math.sin((2 * Math.PI * (k + 1)) / n)], col); };
  const hull = (pts) => { const s = [...pts].sort((a, b) => a[0] - b[0] || a[1] - b[1]), cr = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]), lo = [], hi = []; for (const p of s) { while (lo.length > 1 && cr(lo[lo.length - 2], lo[lo.length - 1], p) <= 0) lo.pop(); lo.push(p); } for (const p of s.reverse()) { while (hi.length > 1 && cr(hi[hi.length - 2], hi[hi.length - 1], p) <= 0) hi.pop(); hi.push(p); } return [...lo.slice(0, -1), ...hi.slice(0, -1)]; };
  // the ways' edges
  for (const q of P.ROADS) for (let i = 0; i + 1 < q.at.length; i++) {
    const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], l = Math.hypot(bx - ax, by - ay), nx = (-(by - ay) / l) * q.half, ny = ((bx - ax) / l) * q.half;
    for (const s of [-1, 1]) line([ax + s * nx, ay + s * ny], [bx + s * nx, by + s * ny], [235, 225, 200], 0.9);
  }
  for (const w of P.channelWalls()) fill(w.corners, [190, 186, 178], 1);
  // the ruins: over the ground in orange, on it in red, the rail beds grey
  for (const p of D.parts) {
    const poly = hull(p.pts.map(([x, y]) => [x, y]));
    if (poly.length < 3) continue;
    const low = p.pts.some(([x, y, zz]) => zz < P.ground(x, y) + 64);
    fill(poly, p.walk ? [120, 120, 116] : low ? [200, 30, 24] : [240, 150, 40], p.walk ? 0.8 : low ? 0.85 : 0.45);
  }
  for (const n of P.NODES) circle(n.at, n.r, [60, 230, 240]);
  for (const l of P.landings()) { const [x, y] = l.at; line([x - 256, y - 256], [x + 256, y - 256], [240, 60, 240]); line([x + 256, y - 256], [x + 256, y + 256], [240, 60, 240]); line([x + 256, y + 256], [x - 256, y + 256], [240, 60, 240]); line([x - 256, y + 256], [x - 256, y - 256], [240, 60, 240]); }
  for (const f of P.FORWARD) circle(f.at, 420, [250, 230, 60]);
  for (const q of P.NESTS) circle(q.at, q.r, [170, 90, 240]);
  for (const sp of P.SETPIECES) for (const it of sp.items) {
    const size = P.PROPS[it.kind] ?? P.BARRICADES[it.kind] ?? { len: 300, wid: 150 }, at = it.at ?? it.from;
    if (it.from) { line(it.from, it.to, [255, 255, 255]); continue; }
    const a = ((it.yaw ?? 0) * Math.PI) / 180, u = [Math.cos(a), Math.sin(a)], v = [-u[1], u[0]];
    fill([[1, 1], [-1, 1], [-1, -1], [1, -1]].map(([i, j]) => [at[0] + (u[0] * size.len * i) / 2 + (v[0] * size.wid * j) / 2, at[1] + (u[1] * size.len * i) / 2 + (v[1] * size.wid * j) / 2]), [255, 255, 255], 0.9);
  }
  circle(z.at, z.r, [255, 255, 255]);
  writeFileSync(join(dir, `${z.letter}.png`), K.png(W, W, rgba));
  console.log(`out/zones/${z.letter}.png  ${z.name}`);
}
