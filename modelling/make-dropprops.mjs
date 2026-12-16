// The world models of dropped items that are more than a backpack (ARP_Core, arp_h9_itemmodels; configs\arp\itemmodels.ini names them), made with SMAK
// after the items' pictures in arpicons\arpicons_art.py, whose colours and measures they use:
//   w_deed.mdl         the Ship Deed: a title on cream paper in a blue folder, a ship on it, a gold seal with a red ribbon
//   w_transponder.mdl  the Smuggler's Transponder: a black box with a lit display, a red lamp, a switch, keys, an aerial and two loose wires
// They lie flat. The origin is on the floor, in the middle: a dropped item's origin comes to rest on the floor itself. The top of the picture is +x.
// One bone, one idle sequence, textures inside.
//
//   node modelling/make-dropprops.mjs [output folder, default H9ApolloRP/base/models/arp] [--look <folder>]     (needs the smak folder beside modelling)
//
// --look also writes <name>_look.png there: each model from two sides.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { buildMdl, indexed, check, render, tile, png, textMask, workshop } from "../smak/src/index.mjs";

const HERE = join(fileURLToPath(import.meta.url), "..");
const args = process.argv.slice(2);
const looks = args.indexOf("--look");
const LOOK = looks < 0 ? "" : args.splice(looks, 2)[1];
if (looks >= 0 && !LOOK) throw new Error("--look needs a folder");
const OUT = args[0] ?? join(HERE, "..", "H9ApolloRP", "base", "models", "arp");
mkdirSync(OUT, { recursive: true });
const { fbm, bell, mix, step, times, rivet } = workshop;

const rgb = (r, g, b) => [r / 255, g / 255, b / 255];
const CREAM = rgb(246, 232, 196);
const GOLD = rgb(216, 172, 54);
const YEL = rgb(246, 210, 74);
const RED = rgb(214, 62, 62);
const BLU = rgb(80, 130, 218);
const DBLU = rgb(46, 78, 152);
const LBLU = rgb(160, 204, 242);
const SILV = rgb(206, 210, 224);
const GRAY = rgb(160, 160, 178);
const DGRAY = rgb(96, 96, 116);
const BLACK = rgb(52, 48, 66);
const PURP = rgb(176, 96, 232);
const INK = rgb(22, 14, 36);

// ---------------------------------------------------------------------------------------------------------------- drawing
const UNIT = 0.62; // the game's units for one of the picture's 32
const inPoly = (x, y, poly) => {
  let odd = false;
  for (let i = 0, j = poly.length - 1; i < poly.length; j = i++)
    if (poly[i][1] > y !== poly[j][1] > y && x < ((poly[j][0] - poly[i][0]) * (y - poly[i][1])) / (poly[j][1] - poly[i][1]) + poly[i][0]) odd = !odd;
  return odd;
};
const toEdge = (x, y, poly) => {
  let best = Infinity;
  for (let i = 0, j = poly.length - 1; i < poly.length; j = i++) {
    const [ax, ay] = poly[j];
    const [dx, dy] = [poly[i][0] - ax, poly[i][1] - ay];
    const t = Math.max(0, Math.min(1, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy || 1)));
    best = Math.min(best, Math.hypot(x - ax - t * dx, y - ay - t * dy));
  }
  return best;
};
/** A filled outline with an edge line `w` wide. */
const poly = (points, fill, w = 0, line = INK) => (x, y) => {
  if (w && toEdge(x, y, points) < w / 2) return line;
  return inPoly(x, y, points) ? fill : null;
};
const rect = (x0, y0, x1, y1, fill, w, line) => poly([[x0, y0], [x1, y0], [x1, y1], [x0, y1]], fill, w, line);
const starAt = (cx, cy, r) =>
  Array.from({ length: 10 }, (_, k) => {
    const a = ((k * 36 - 90) * Math.PI) / 180;
    const f = k % 2 ? r * 0.45 : r;
    return [cx + f * Math.cos(a), cy + f * Math.sin(a)];
  });
/** The colour of a place: the last of `layers` that covers it, else `ground`; the mean of nine places in a pixel of `px` pixels a unit. */
const painted = (layers, ground, px) => (x, y) => {
  const sum = [0, 0, 0];
  for (const dy of [-1, 0, 1])
    for (const dx of [-1, 0, 1]) {
      const [sx, sy] = [x + dx / 3 / px, y + dy / 3 / px];
      let c = ground;
      for (const layer of layers) c = layer(sx, sy) ?? c;
      for (let k = 0; k < 3; k++) sum[k] += c[k] / 9;
    }
  return sum;
};

// ---------------------------------------------------------------------------------------------------------------- solids
/** The outline moved inwards; it is convex and runs either way round. */
function inset(outline, by) {
  const n = outline.length;
  const turn = Math.sign(outline.reduce((s, p, i) => s + p[0] * outline[(i + 1) % n][1] - outline[(i + 1) % n][0] * p[1], 0));
  const normal = (f, t) => {
    const l = Math.hypot(t[0] - f[0], t[1] - f[1]) || 1;
    return [(-turn * (t[1] - f[1])) / l, (turn * (t[0] - f[0])) / l];
  };
  return outline.map((p, i) => {
    const m = normal(outline[(i + n - 1) % n], p);
    const k = normal(p, outline[(i + 1) % n]);
    const d = 1 + m[0] * k[0] + m[1] * k[1];
    return [p[0] + ((m[0] + k[0]) / d) * by, p[1] + ((m[1] + k[1]) / d) * by];
  });
}
const cutRect = (x0, y0, x1, y1, c) => [[x0 + c, y0], [x1 - c, y0], [x1, y0 + c], [x1, y1 - c], [x1 - c, y1], [x0 + c, y1], [x0, y1 - c], [x0, y0 + c]];
const round = (cx, cy, r, n) => Array.from({ length: n }, (_, k) => [cx + r * Math.cos(((k + 0.5) / n) * 2 * Math.PI), cy + r * Math.sin(((k + 0.5) / n) * 2 * Math.PI)]);

/** Solids drawn in the picture's measure about its middle: (picture x, picture y, height in units). */
function maker(mesh, middle) {
  const at = (x, y, z) => [(middle[1] - y) * UNIT, (middle[0] - x) * UNIT, z];
  /**
   * An outline that stands up: `rings` [[height, inset], ...] from the foot, its top closed. `top(x, y)` is the texture pixel of a place of the
   * top, `side` the zone of the wall: once round from left to right, the foot at the bottom; without one the wall is drawn as the top is.
   */
  const slab = (outline, rings, top, side, height = () => 0) => {
    const n = outline.length;
    const mid = outline.reduce((s, p) => [s[0] + p[0] / n, s[1] + p[1] / n], [0, 0]);
    const inside = at(...mid, (rings[0][0] + rings.at(-1)[0]) / 2 - 0.01);
    const lines = rings.map(([, by]) => (by ? inset(outline, by) : outline));
    const [low, high] = [rings[0][0], rings.at(-1)[0]];
    const V = (r, i, s) => {
      const p = lines[r][i % n];
      const z = rings[r][0] + (r ? height(...outline[i % n]) : 0);
      const pixel = side && s !== null ? [side.x + 1 + s * (side.w - 2), side.y + 1 + (1 - (rings[r][0] - low) / (high - low)) * (side.h - 2)] : top(...p);
      return mesh.V(at(...p, z), pixel);
    };
    for (let r = 0; r + 1 < rings.length; r++)
      for (let i = 0; i < n; i++) mesh.quad(V(r, i, i / n), V(r, i + 1, (i + 1) / n), V(r + 1, i + 1, (i + 1) / n), V(r + 1, i, i / n), inside);
    const last = rings.length - 1;
    for (let i = 1; i + 1 < n; i++) mesh.tri(V(last, 0, null), V(last, i, null), V(last, i + 1, null), at(...mid, low - 10));
  };
  /** A flat piece that is seen from both sides: corners [picture x, picture y, height]. */
  const leaf = (corners, pixel) => {
    const V = (p) => mesh.V(at(...p), pixel(p[0], p[1]));
    for (const z of [-100, 100])
      for (let i = 1; i + 1 < corners.length; i++) mesh.tri(V(corners[0]), V(corners[i]), V(corners[i + 1]), at(corners[0][0], corners[0][1], z));
  };
  /** A rod along a line of places [picture x, picture y, height], `sides` round, its ends closed. */
  const rod = (line, radius, zone, sides = 5) => {
    const pts = line.map((p) => at(...p));
    const rings = pts.map((p, i) => {
      const [a, b] = [pts[Math.max(0, i - 1)], pts[Math.min(pts.length - 1, i + 1)]];
      const d = b.map((v, k) => v - a[k]);
      const l = Math.hypot(...d);
      const [x, y, z] = d.map((v) => v / l);
      const flat = Math.hypot(x, y) || 1;
      const side = [-y / flat, x / flat, 0];
      const up = [-side[1] * z, side[0] * z, side[1] * x - side[0] * y];
      const r = Array.isArray(radius) ? radius[i] : radius;
      const high = Math.sign(up[2]) || 1;
      return Array.from({ length: sides }, (_, k) => {
        const t = (k / sides) * 2 * Math.PI;
        return p.map((v, c) => v + r * (Math.cos(t) * side[c] + Math.sin(t) * up[c] * high));
      });
    });
    const uv = (i, k) => [zone.x + 1 + (i / (pts.length - 1)) * (zone.w - 2), zone.y + 1 + (k / sides) * (zone.h - 2)];
    const V = (i, k) => mesh.V(rings[i][k % sides], uv(i, k));
    for (let i = 0; i + 1 < pts.length; i++) {
      const inside = pts[i].map((v, c) => (v + pts[i + 1][c]) / 2);
      for (let k = 0; k < sides; k++) mesh.quad(V(i, k), V(i + 1, k), V(i + 1, k + 1), V(i, k + 1), inside);
    }
    for (const [i, to] of [[0, 1], [pts.length - 1, pts.length - 2]]) for (let k = 1; k + 1 < sides; k++) mesh.tri(V(i, 0), V(i, k), V(i, k + 1), pts[to]);
  };
  return { at, slab, leaf, rod };
}
/** A zone that shows the rectangle of the picture from (x0, y0), `px` pixels a unit. */
const window = (zone, x0, y0, px) => ({ px, pixel: (x, y) => [zone.x + (x - x0) * px, zone.y + (y - y0) * px], place: (u, v) => [x0 + (u + 0.5) / px, y0 + (v + 0.5) / px] });

const PLAIN = "plain";
const LIT = "lit"; // drawn at full light in the dark

// ---------------------------------------------------------------------------------------------------------------- the deed
function deed() {
  const [W, H] = [256, 256];
  const PAPER = { x: 0, y: 0, w: 168, h: 200 };
  const SEAL = { x: 172, y: 0, w: 80, h: 80 };
  const RIBBON = { x: 172, y: 84, w: 56, h: 64 };
  const EDGE = { x: 172, y: 152, w: 80, h: 8 }; // the sheets' edges
  const RIM = { x: 172, y: 164, w: 80, h: 8 };
  const BACK = { x: 172, y: 176, w: 80, h: 24 }; // the turned corner
  const FOLDER = { x: 0, y: 204, w: 256, h: 52 };
  const canvas = workshop.sheet(W, H, DBLU);
  const mesh = workshop.shape(W, H);
  const { slab, leaf } = maker(mesh, [16, 16.4]);

  const sheet = [[5, 3], [22, 3], [27, 8], [27, 29.5], [5, 29.5]];
  const onPaper = window({ x: PAPER.x + 4, y: PAPER.y + 4 }, 5, 3, 7.25);
  const line = times(CREAM, 0.5);
  const title = textMask("SHIP DEED", 2.6);
  const paper = painted(
    [
      (x, y) => (x > 5.7 && x < 26.3 && y > 3.7 && y < 28.8 && (x < 6 || x > 26 || y < 4 || y > 28.5) ? GOLD : null),
      (x, y) => (title.at((x - 7.2) * 7.25, (y - 5.4) * 7.25) ? times(DBLU, 0.75) : null),
      poly([[8, 13.2], [10.5, 10.2], [19, 9.4], [24, 12.2], [19, 14.6], [10, 14.8]], DBLU, 0.3),
      poly([[10.2, 11.4], [11.2, 10.7], [18.6, 10], [20.4, 10.9]], BLU),
      rect(8.2, 14.2, 13, 16, BLU, 0.3),
      poly([[17.5, 10.6], [21, 11.8], [17.5, 12.8]], LBLU, 0.15),
      ...[[18.2, 24], [19.8, 23], [21.4, 16.4], [23, 15.6], [24.6, 16.2], [26.6, 13]].map(([y, to]) => rect(8.2, y, to, y + 0.5, line)),
    ],
    CREAM,
    7.25,
  );
  canvas.zone(PAPER, (u, v) => {
    const [x, y] = onPaper.place(u - 4, v - 4);
    const c = times(paper(x, y), 0.94 + 0.1 * fbm(u / 18, v / 18, 3));
    // a crease across the middle, and the shade of the seal and of the turned corner
    const shade = 1 - 0.1 * bell(y - 16.9, 0.16) + 0.04 * bell(y - 17.3, 0.2) - 0.32 * bell(Math.max(0, Math.hypot(x - 21, y - 24.4) - 3.5), 0.6);
    return times(c, shade * (1 - 0.25 * bell(Math.max(0, toEdge(x, y, [[22, 3], [27, 8], [22, 8]])), 0.6)));
  }, 0);

  const disc = window(SEAL, 21 - 4, 24.2 - 4, 10);
  const star = painted([poly(starAt(21, 24.2, 2.2), YEL, 0.25, times(GOLD, 0.55))], GOLD, 10);
  canvas.zone(SEAL, (u, v) => {
    const [x, y] = disc.place(u, v);
    const d = Math.hypot(x - 21, y - 24.2);
    const teeth = 0.5 + 0.5 * Math.cos(Math.atan2(y - 24.2, x - 21) * 28);
    let c = star(x, y);
    if (d > 2.95) c = times(GOLD, 0.72 + 0.36 * teeth);
    c = times(c, 1 - 0.4 * bell(d - 2.8, 0.14) + 0.25 * bell(d - 2.55, 0.14));
    return times(c, 1.04 - 0.05 * (y - 24.2) - 0.03 * (x - 21));
  }, 0);
  const tail = window(RIBBON, 18, 25, 8);
  canvas.zone(RIBBON, (u, v) => {
    const [x, y] = tail.place(u, v);
    return times(RED, 0.9 + 0.12 * Math.sin(u * 1.6) * 0.5 - 0.25 * bell(x - 21, 0.3) - 0.35 * bell(y - 27.4, 0.8));
  }, 0);
  canvas.zone(EDGE, (u, v) => times(CREAM, (v % 3 < 1 ? 0.62 : 0.86) + 0.05 * fbm(u / 3, v, 5)), 0);
  canvas.zone(RIM, (u, v) => times(DBLU, 0.62 + 0.2 * bell(v - 1, 2)), 0);
  canvas.zone(BACK, (u, v) => times(CREAM, 0.74 + 0.1 * (u / BACK.w) + 0.06 * fbm(u / 9, v / 9, 8)), 0);

  // the folder shows as a frame round the sheets: its texture runs along the frame
  const cover = [3.7, 1.7, 28.3, 30.9];
  canvas.zone(FOLDER, (u, v) => times(mix(DBLU, BLU, 0.12), 0.72 + 0.28 * fbm(u / 3, v / 3, 21) - 0.12 * fbm(u / 14, v / 14, 4)), 0);
  const leather = (x, y) => [FOLDER.x + 2 + ((x - cover[0]) / (cover[2] - cover[0])) * 250, FOLDER.y + 2 + ((y - cover[1]) / (cover[3] - cover[1])) * 48];
  slab(cutRect(...cover, 1), [[0.02, 0], [0.55, 0], [0.75, 0.35]], leather, RIM);
  // the sheets; the corner at the left foot stands up a little
  const curl = (x, y) => (x < 5.01 && y > 29.4 ? 0.7 : 0);
  slab([[5, 3], [22, 3], [27, 8], [27, 29.5], [9.5, 29.5], [5, 29.5], [5, 24]], [[0.75, 0], [1.2, 0]], onPaper.pixel, EDGE, curl);
  leaf([[22, 3, 1.22], [27, 8, 1.22], [22.3, 7.7, 1.75]], (x, y) => [BACK.x + 2 + ((x - 22) / 5) * 70, BACK.y + 2 + ((y - 3) / 5) * 18]);
  leaf([[19.4, 26, 1.3], [21, 26, 1.3], [20.9, 29.8, 1.32], [19.6, 31.9, 1.1], [18.3, 30.9, 1.1]], tail.pixel);
  leaf([[21, 26, 1.34], [22.6, 26, 1.34], [23.7, 30.9, 1.14], [22.4, 31.9, 1.14], [21.1, 29.8, 1.36]], tail.pixel);
  slab(round(21, 24.2, 3.8, 14), [[1.2, 0], [1.5, 0], [1.68, 0.4]], disc.pixel);
  return { name: "w_deed", meshes: [{ kind: PLAIN, mesh, canvas }] };
}

// ---------------------------------------------------------------------------------------------------------------- the transponder
function transponder() {
  const [W, H] = [256, 256];
  const PX = 10;
  const FACE = { x: 0, y: 0, w: 232, h: 172 };
  const WALL = { x: 0, y: 176, w: 256, h: 36 };
  const METAL = { x: 0, y: 216, w: 64, h: 16 };
  const WIRE1 = { x: 68, y: 216, w: 64, h: 12 };
  const WIRE2 = { x: 136, y: 216, w: 64, h: 12 };
  const KEY = { x: 204, y: 216, w: 24, h: 24 };
  const DARK = { x: 232, y: 216, w: 24, h: 24 };
  const canvas = workshop.sheet(W, H, BLACK);
  const mesh = workshop.shape(W, H);
  const SCREEN = { x: 0, y: 0, w: 96, h: 64 };
  const LAMP = { x: 100, y: 0, w: 28, h: 28 };
  const glow = workshop.sheet(128, 64, [0, 0, 0]);
  const bright = workshop.shape(128, 64);
  const middle = [15.2, 19.4];
  const { slab, rod } = maker(mesh, middle);
  const lit = maker(bright, middle);

  const CASE = times(DGRAY, 0.5);
  const body = [4, 12.6, 26.4, 29];
  const face = window({ x: FACE.x + 4, y: FACE.y + 4 }, body[0], body[1], PX);
  const front = painted(
    [
      rect(5.4, 13.7, 25, 14.6, times(GRAY, 0.7)),
      // the speaker's slots, beside the keys
      ...[16.9, 18, 19.1].flatMap((x) => [rect(x, 24.9, x + 0.5, 27.3, times(INK, 0.6))]),
      rect(6.1, 16.1, 18.5, 23.9, times(BLACK, 0.55), 0.3, times(GRAY, 0.75)),
      rect(19.5, 22, 24.1, 27, times(BLACK, 0.7), 0.2, times(GRAY, 0.55)),
    ],
    CASE,
    PX,
  );
  canvas.zone(FACE, (u, v) => {
    const [x, y] = face.place(u - 4, v - 4);
    const edge = Math.min(x - body[0], body[2] - x, y - body[1], body[3] - y);
    let c = times(front(x, y), 0.9 + 0.22 * fbm(u / 20, v / 20, 31));
    // the paint is scratched off along the edges
    const worn = fbm(u / 5, v / 5, 44) + 0.45 * bell(edge - 0.5, 0.35);
    c = mix(c, times(SILV, 0.7), 0.7 * step(0.78, 0.92, worn));
    for (const [cx, cy] of [[5.2, 15.7], [25.2, 15.7], [5.2, 27.8], [25.2, 27.8]]) {
      const mark = rivet(x, y, cx, cy, 0.5);
      if (mark?.light) c = times(GRAY, 0.85 * mark.light * (Math.abs(x - cx + (y - cy) * 0.6) < 0.1 ? 0.4 : 1));
      else if (mark?.shadow) c = times(c, 1 - mark.shadow);
    }
    return c;
  }, 0);
  canvas.zone(WALL, (u, v) => {
    const t = v / WALL.h;
    // two halves of a case: a seam, and the paint gone at the upper edge
    let c = times(CASE, 0.84 + 0.2 * fbm(u / 14, v / 6, 12) - 0.3 * t * t);
    c = times(c, 1 - 0.6 * bell(t - 0.5, 0.035) + 0.35 * bell(t - 0.58, 0.03));
    return mix(c, times(SILV, 0.7), 0.65 * step(0.76, 0.9, fbm(u / 5, v / 5, 71) + 0.35 * bell(t - 0.12, 0.1)));
  }, 0);
  canvas.zone(METAL, (u, v) => times(SILV, 0.62 + 0.4 * bell(v - 5, 4) - (u % 21 < 1.5 ? 0.25 : 0)), 0);
  const wire = (colour) => (u, v) => times(u > 54 ? rgb(214, 130, 70) : colour, 0.7 + 0.35 * bell(v - 4, 3.5));
  canvas.zone(WIRE1, wire(RED), 0);
  canvas.zone(WIRE2, wire(YEL), 0);
  canvas.zone(KEY, (u, v) => times(GRAY, 0.98 - 0.45 * bell(Math.min(u, v, 23 - u, 23 - v), 2.2)), 0);
  canvas.zone(DARK, (u, v) => times(BLACK, 0.8 + 0.2 * fbm(u / 4, v / 4, 2)), 0);

  // the display: the bars of the picture, a line that runs over them and the dots of its glass
  const bars = [[8.2, 21.4], [9.2, 20.6], [10.2, 19.2], [11.2, 20], [12.2, 20.8], [13.2, 19.6], [14.2, 18.2], [15.2, 19.3], [16.2, 20.4]];
  const glass = window(SCREEN, 6.6, 16.6, 96 / 11.4);
  // painted a little past its edge: the glass has no seam at its rim
  glow.zone(SCREEN, (u, v) => {
    const [x, yy] = glass.place(u, v);
    const y = 16.6 + (yy - 16.6) * ((6.8 / 64) * (96 / 11.4));
    let c = mix(rgb(24, 12, 40), rgb(50, 22, 84), bell(y - 22, 3));
    for (const [at, top] of bars) if (Math.abs(x - at) < 0.36 && y > top && y < 22.6) c = mix(PURP, rgb(236, 200, 255), bell(y - top, 0.6));
    if (y > 22.75 && y < 22.95 && x > 7.2 && x < 17.4) c = PURP;
    if (y > 17.1 && y < 17.6 && x > 7.2 && x < 7.2 + 4.4 && Math.floor(x * 2.4) % 2) c = times(PURP, 0.9);
    return times(c, v % 3 < 1 ? 0.8 : 1.05);
  }, 2);
  glow.zone(LAMP, (u, v) => mix(rgb(176, 20, 24), rgb(255, 170, 150), bell(Math.hypot(u - 11, v - 10), 6)), 0);

  const TOP = 3.9;
  slab(cutRect(...body, 1.2), [[0.25, 0.4], [0.6, 0], [TOP - 0.45, 0], [TOP, 0.6]], face.pixel, WALL);
  // four rubber feet
  const plain = (zone) => (x, y) => [zone.x + 2 + (Math.abs(x * 7) % (zone.w - 4)), zone.y + 2 + (Math.abs(y * 7) % (zone.h - 4))];
  for (const [x, y] of [[6, 14.6], [22.4, 14.6], [6, 25], [22.4, 25]]) slab([[x, y], [x + 2, y], [x + 2, y + 2], [x, y + 2]], [[0.02, 0], [0.3, 0]], plain(DARK), DARK);
  // the display in its frame
  lit.slab([[6.6, 16.6], [18, 16.6], [18, 23.4], [6.6, 23.4]], [[TOP, 0], [TOP + 0.12, 0]], (x, y) => [SCREEN.x + 0.5 + ((x - 6.6) / 11.4) * 95, SCREEN.y + 0.5 + ((y - 16.6) / 6.8) * 63]);
  // the lamp, a dome in a collar
  slab(round(21.8, 18.8, 2.1, 8), [[TOP, 0], [TOP + 0.3, 0.15]], plain(METAL), METAL);
  lit.slab(round(21.8, 18.8, 1.6, 8), [[TOP + 0.3, 0], [TOP + 0.7, 0.3], [TOP + 0.95, 0.95]], (x, y) => [LAMP.x + 14 + (x - 21.8) * 8, LAMP.y + 14 + (y - 18.8) * 8]);
  // the switch, thrown to one side, and three keys
  rod([[21.8, 25, TOP], [21.8, 23.5, TOP + 1.5]], [0.3, 0.48], METAL, 6);
  const key = (x0, y0, w, h) => (x, y) => [KEY.x + 1 + ((x - x0) / w) * 22, KEY.y + 1 + ((y - y0) / h) * 22];
  for (const x of [7, 10.2, 13.4]) slab([[x, 24.8], [x + 2.5, 24.8], [x + 2.5, 27.3], [x, 27.3]], [[TOP, 0], [TOP + 0.45, 0.25]], key(x, 24.8, 2.5, 2.5));
  // the aerial: a socket on the upper wall, a rod that rises away from the box, a red ball on it
  rod([[10, 13.2, 2.1], [10, 11.2, 2.3]], 0.85, DARK, 8);
  rod([[10, 11.6, 2.25], [10, 6.6, 3.6], [10, 1.6, 5]], [0.42, 0.34, 0.26], METAL, 6);
  const ball = [0.4, 0.96, 1.08, 0.96, 0.4];
  lit.rod(ball.map((_, i) => [10, 1.9 - i * 0.82, 4.92 + i * 0.14]), ball, LAMP, 8);
  // two wires out of the right wall, down to the floor
  slab([[26, 22.6], [27, 22.6], [27, 27.4], [26, 27.4]], [[1.1, 0], [2.9, 0]], plain(DARK), DARK);
  rod([[26.8, 24, 2.3], [28.2, 23.8, 2.2], [29.3, 22.8, 1], [29.9, 21.4, 0.32], [30.1, 19.6, 0.3]], 0.28, WIRE1, 5);
  rod([[26.8, 26.2, 2], [28.4, 26.4, 1.7], [29.6, 26.2, 0.7], [30.8, 25.5, 0.3], [32.2, 25.6, 0.3]], 0.28, WIRE2, 5);
  return { name: "w_transponder", meshes: [{ kind: PLAIN, mesh, canvas }, { kind: LIT, mesh: bright, canvas: glow }] };
}

// ---------------------------------------------------------------------------------------------------------------- the files
for (const { name, meshes } of [deed(), transponder()]) {
  const mdl = buildMdl({
    name: `${name}.mdl`,
    bodyparts: [
      {
        name: "body",
        models: [
          {
            name,
            meshes: meshes.map(({ kind, mesh, canvas }) => ({
              tris: mesh.tris.map((t) => t.map((p) => ({ ...p }))),
              texture: { ...indexed(canvas.image(), `${name}${kind === LIT ? "_lit" : ""}.bmp`), ...(kind === LIT ? { flags: 4 } : {}) },
            })),
          },
        ],
      },
    ],
    smooth: 34,
  });
  const report = check(mdl, "goldsrc");
  for (const line of [...report.facts, ...report.warnings.map((w) => `WARN ${w}`), ...report.errors.map((e) => `ERROR ${e}`)]) console.log(line);
  if (report.errors.length) process.exit(1);
  writeFileSync(join(OUT, `${name}.mdl`), mdl);
  console.log(`${join(OUT, `${name}.mdl`)} (${mdl.length} bytes, ${meshes.reduce((s, m) => s + m.mesh.tris.length, 0)} triangles)`);
  if (!LOOK) continue;
  mkdirSync(LOOK, { recursive: true });
  const size = { width: 560, height: 440 };
  // the foot of the picture towards the viewer, then from behind on the other side
  const shots = [render(mdl, { ...size, yaw: 205, pitch: 48 }), render(mdl, { ...size, yaw: 40, pitch: 24 })];
  const views = tile(shots, 2, ["FRONT", "BACK"]);
  writeFileSync(join(LOOK, `${name}_look.png`), png(views.width, views.height, views.rgba));
  console.log(join(LOOK, `${name}_look.png`));
}
