// A top-down overview picture of a Strategy map (h9_st_*), made from the map's plan data, for the M screen and the radar's backdrop.
//   node export-map/st_overview.mjs <map folder> [pixels]      e.g.  node export-map/st_overview.mjs h9_st_rustwater 2048
// Writes <map folder>/overview.png (a square, north up, east right) and <map folder>/overview.json (the exact world-to-image transform).
//
// It needs <map folder>/plan.mjs to export  EDGE (the square's half side, in units), ground(x, y) (the height) and surface(x, y, up)
// (the texture name the ground wears); and, to draw the river and the bases, layout() (river.line/river.half, bases[].rect/team). A plan
// may export OVERVIEW = { colors: { texture: [r, g, b] }, water: [r, g, b] } to colour its own textures; a texture it does not name is grey;
// and OVERVIEW.marks(), the things standing on the map seen from above ([{ pts: [[x, y], ...] (any order: their convex hull is drawn),
// color: [r, g, b], alpha }]), drawn over the ground with a soft shadow to the south-east.
//
// THE TRANSFORM (the same in overview.json): the image covers x and y from -EDGE to +EDGE. Pixel column = (x + EDGE) / (2 EDGE) * pixels,
// pixel row = (EDGE - y) / (2 EDGE) * pixels, both from the image's top-left corner (pixel CENTRES are at +0.5). World (0, 0) is the
// image's middle and +y (north) is the top.
//
// A heavy job (millions of ground() calls): it takes export-map/heavy.mjs's lock.
//   H9_SMAK   a SMAK checkout, when the repository's SMAK submodule is not checked out here. Default <repo>/SMAK.
import { writeFileSync, mkdirSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { heavyLock } from "./heavy.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const folder = process.argv[2];
if (!folder) { console.error("usage: node export-map/st_overview.mjs <map folder, e.g. h9_st_rustwater> [pixels, default 2048]"); process.exit(2); }
const dir = resolve(HERE, folder), W = Number(process.argv[3]) || 2048;
heavyLock(`overview ${folder} ${W}px`);
const P = await import(pathToFileURL(join(dir, "plan.mjs")).href);
const K = await import(pathToFileURL(join(resolve(process.env.H9_SMAK ?? join(HERE, "..", "SMAK")), "src/index.mjs")).href);
const E = P.EDGE, per = (2 * E) / W, SS = 2;                       // SS x SS samples a pixel, so edges are smooth
const L = typeof P.layout === "function" ? P.layout() : {};
const GREY = [128, 124, 118], OV = P.OVERVIEW ?? {};
const COLORS = {
  st_dust: [196, 168, 122], st_ash: [96, 88, 80], st_bed: [172, 140, 104], st_rock: [128, 106, 90], st_slag: [66, 56, 52], st_sludge: [124, 150, 52],
  st_track: [226, 204, 160], st_pad: [168, 172, 176], st_tailings: [214, 204, 172], st_rust: [166, 62, 38], st_channel: [150, 146, 138], ...(OV.colors ?? {}),
};

// ---- the ground at SS x the picture's size, then the picture -----------------------------------------------------------------------------
const N = W * SS, step = (2 * E) / N;
const H = new Float32Array((N + 2) * (N + 2));                      // one sample of border round the grid, for the slopes
const at = (i, j) => (j + 1) * (N + 2) + (i + 1);
for (let j = -1; j <= N; j++) for (let i = -1; i <= N; i++) H[at(i, j)] = P.ground(-E + (i + 0.5) * step, E - (j + 0.5) * step);

// The map's ground is a coarse adaptive grid in steps of 32: shaded as it is, the picture shows its blocks. A few passes of a box blur
// (about 100 units across) make a smooth relief to light; the textures still come from the true ground.
function blur(src, r) {
  const M = N + 2, tmp = new Float32Array(src.length), out = new Float32Array(src.length), w = 2 * r + 1;
  for (let j = 0; j < M; j++) for (let i = 0; i < M; i++) { let s = 0; for (let k = -r; k <= r; k++) s += src[j * M + Math.min(M - 1, Math.max(0, i + k))]; tmp[j * M + i] = s / w; }
  for (let j = 0; j < M; j++) for (let i = 0; i < M; i++) { let s = 0; for (let k = -r; k <= r; k++) s += tmp[Math.min(M - 1, Math.max(0, j + k)) * M + i]; out[j * M + i] = s / w; }
  return out;
}
const R = Math.max(1, Math.round(60 / step));
const Hs = blur(blur(blur(H, R), R), R);
const sun = [-0.55, 0.62, 0.56].map((v, _, a) => v / Math.hypot(...a)), EXAG = 3.0;
const clamp = (v, a = 0, b = 255) => Math.max(a, Math.min(b, v));
const sm = (a, b, v) => { const t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
const acc = new Float32Array(W * W * 3);
let zlo = Infinity, zhi = -Infinity;
for (const v of H) { if (v < zlo) zlo = v; if (v > zhi) zhi = v; }
for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
  const x = -E + (i + 0.5) * step, y = E - (j + 0.5) * step, z = Hs[at(i, j)];
  const dx = (Hs[at(i + 1, j)] - Hs[at(i - 1, j)]) / (2 * step), dy = (Hs[at(i, j - 1)] - Hs[at(i, j + 1)]) / (2 * step);   // dz/dx, dz/dy (rows grow southward)
  const nl = Math.hypot(dx * EXAG, dy * EXAG, 1), n = [(-dx * EXAG) / nl, (-dy * EXAG) / nl, 1 / nl], up = 1 / Math.hypot(dx, dy, 1);
  const tex = P.surface(x, y, 1 / Math.hypot((H[at(i + 1, j)] - H[at(i - 1, j)]) / (2 * step), (H[at(i, j - 1)] - H[at(i, j + 1)]) / (2 * step), 1));
  // the light: the sun from the north-west plus a sky fill, so a shadowed slope still reads
  const lit = 0.42 + 0.72 * Math.max(0, n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]) - 0.12 * (1 - n[2]);
  const h01 = clamp((z - zlo) / Math.max(1, zhi - zlo), 0, 1), tone = 0.86 + 0.3 * h01;   // low ground a little darker, high ground warmer
  const cz = z / 256, near = (Math.abs(cz - Math.round(cz)) * 256) / (step * (Math.hypot(dx, dy) + 0.02));   // a faint contour every 256 units
  const f = lit * tone * (1 - 0.1 * (1 - sm(0, 1, near)));
  const c = COLORS[tex] ?? GREY, o = (((j / SS) | 0) * W + ((i / SS) | 0)) * 3;
  acc[o] += clamp(c[0] * f); acc[o + 1] += clamp(c[1] * f); acc[o + 2] += clamp(c[2] * f);
}
const rgba = new Uint8Array(W * W * 4);
for (let k = 0; k < W * W; k++) {
  for (let m = 0; m < 3; m++) rgba[k * 4 + m] = clamp(Math.round(acc[k * 3 + m] / (SS * SS)));
  rgba[k * 4 + 3] = 255;
}

// ---- overlays on the finished picture: the walls' dimming, the river's banks, the bases' plateaus ------------------------------------------
const toPx = (x, y) => [((x + E) / (2 * E)) * W, ((E - y) / (2 * E)) * W];
const put = (px, py, col, a) => {
  const ix = Math.floor(px), iy = Math.floor(py);
  if (ix < 0 || iy < 0 || ix >= W || iy >= W) return;
  const o = (iy * W + ix) * 4;
  for (let m = 0; m < 3; m++) rgba[o + m] = Math.round(rgba[o + m] * (1 - a) + col[m] * a);
};
if (P.CLIP) {                                                       // outside the playable square: a soft dark vignette
  for (let py = 0; py < W; py++) for (let px = 0; px < W; px++) {
    const x = -E + (px + 0.5) * per, y = E - (py + 0.5) * per, d = Math.max(Math.abs(x), Math.abs(y)) - P.CLIP;
    if (d > 0) { const a = 0.5 * sm(0, E - P.CLIP, d) + 0.15, o = (py * W + px) * 4; for (let m = 0; m < 3; m++) rgba[o + m] = Math.round(rgba[o + m] * (1 - a)); }
  }
}
function thick(pts, w, col, a) {                                    // a polyline, soft-edged, w pixels across
  const r = Math.ceil(w) + 1;
  for (let s = 0; s + 1 < pts.length; s++) {
    const [ax, ay] = toPx(...pts[s]), [bx, by] = toPx(...pts[s + 1]), len = Math.max(1, Math.hypot(bx - ax, by - ay));
    for (let t = 0; t <= len; t += 0.5) {
      const cx = ax + ((bx - ax) * t) / len, cy = ay + ((by - ay) * t) / len;
      for (let oy = -r; oy <= r; oy++) for (let ox = -r; ox <= r; ox++) {
        const px = Math.floor(cx) + ox, py = Math.floor(cy) + oy, d = Math.hypot(px + 0.5 - cx, py + 0.5 - cy);
        if (d <= w + 0.5) put(px, py, col, a * sm(w + 0.5, w - 0.5, d) * 0.35);   // 0.35: overlapping samples build up to about a
      }
    }
  }
}
if (L.river?.line) {                                                // the channel's two banks in light concrete, the bed's red thread between
  const half = L.river.half, line = L.river.line, end = L.channel?.end ?? E;
  const off = (s) => line.map(([x, y], k) => {
    const [x2, y2] = line[Math.min(k + 1, line.length - 1)], [x1, y1] = line[Math.max(k - 1, 0)], l = Math.hypot(x2 - x1, y2 - y1) || 1;
    return [x - ((y2 - y1) / l) * s, y + ((x2 - x1) / l) * s];
  });
  const lim = (pts) => pts.filter(([x]) => Math.abs(x) <= end);
  thick(lim(off(half + 30)), 1.2, [236, 230, 218], 1);
  thick(lim(off(-half - 30)), 1.2, [236, 230, 218], 1);
  thick(lim(line), Math.max(1.5, 110 / per), OV.water ?? [160, 44, 28], 0.7);
}
if (typeof OV.marks === "function") {                              // the ruins and whatever else stands: a shadow, then the shape
  const hull = (pts) => { const q = [...pts].sort((a, b) => a[0] - b[0] || a[1] - b[1]), cr = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]), lo = [], hi = []; for (const p of q) { while (lo.length > 1 && cr(lo[lo.length - 2], lo[lo.length - 1], p) <= 0) lo.pop(); lo.push(p); } for (const p of q.reverse()) { while (hi.length > 1 && cr(hi[hi.length - 2], hi[hi.length - 1], p) <= 0) hi.pop(); hi.push(p); } return [...lo.slice(0, -1), ...hi.slice(0, -1)]; };
  const fillPoly = (poly, col, a, dx = 0, dy = 0) => {
    const pts = poly.map(([x, y]) => { const [px, py] = toPx(x, y); return [px + dx, py + dy]; }), xs = pts.map((p) => p[0]), ys = pts.map((p) => p[1]);
    const x0 = Math.floor(Math.min(...xs)), x1 = Math.ceil(Math.max(...xs)), y0 = Math.floor(Math.min(...ys)), y1 = Math.ceil(Math.max(...ys));
    for (let py = y0; py <= y1; py++) for (let px = x0; px <= x1; px++) {
      let cover = 0;                                                  // 3 x 3 samples a pixel: thin parts still show, edges are soft
      for (let sy = 0; sy < 3; sy++) for (let sx = 0; sx < 3; sx++) {
        const qx = px + (sx + 0.5) / 3, qy = py + (sy + 0.5) / 3;
        let inside = true;
        for (let k = 0; k < pts.length && inside; k++) { const [ax, ay] = pts[k], [bx, by] = pts[(k + 1) % pts.length]; if ((bx - ax) * (qy - ay) - (by - ay) * (qx - ax) > 0) inside = false; }
        if (inside) cover++;
      }
      if (cover) put(px, py, col, (a * cover) / 9);
    }
  };
  const marks = OV.marks().map((m) => ({ ...m, poly: hull(m.pts) })).filter((m) => m.poly.length >= 3);
  for (const m of marks) fillPoly(m.poly, [20, 16, 14], m.alpha * 0.35, 1.2, 1.2);
  for (const m of marks) fillPoly(m.poly, m.color, m.alpha);
}
for (const b of L.bases ?? []) if (b.rect) {                        // the plateaus' outline in the side's colour
  const col = b.team === 1 ? [70, 130, 255] : b.team === 2 ? [255, 80, 70] : [190, 190, 180], [x0, y0, x1, y1] = b.rect;
  thick([[x0, y0], [x1, y0], [x1, y1], [x0, y1], [x0, y0]], 1.8, col, 1);
}

// ---- out ---------------------------------------------------------------------------------------------------------------------------------
mkdirSync(dir, { recursive: true });
writeFileSync(join(dir, "overview.png"), K.png(W, W, rgba));
const info = {
  map: P.NAME ?? folder, image: "overview.png", pixels: W, edge: E, unitsPerPixel: per, worldMin: [-E, -E], worldMax: [E, E],
  pixelOf: "col = (x + edge) / (2 edge) * pixels; row = (edge - y) / (2 edge) * pixels (from the top-left corner; north, +y, is up; pixel centres at +0.5)",
  clip: P.CLIP ?? null, heightRange: [Math.round(zlo), Math.round(zhi)],
};
writeFileSync(join(dir, "overview.json"), JSON.stringify(info, null, 1) + "\n");
console.log(`${folder}/overview.png (${W} px, ${per} units a pixel) and overview.json`);
