// Pictures drawn by hand-made shapes, for the items that have no model of their own yet (the implants, until the
// owner's Blender models exist): make_icons.mjs calls drawShape(name, side) for an items.json entry with "shape", and
// reduces the result as it does a rendered model. A picture is a stack of layers; each layer is a signed distance
// (negative inside) and a colour that may change from point to point (lit from the upper left, as the rendered models are).
// Coordinates are 0..1 over the picture, y down. The ground stays black, which the sheet turns into the hole.
// GPLv3, as the rest of msscript.

const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const lit = (c, k) => c.map((v) => clamp(v * k, 0, 255));

// distances
const box = (x, y, cx, cy, hw, hh, r = 0) => {
  const qx = Math.abs(x - cx) - hw + r, qy = Math.abs(y - cy) - hh + r;
  return Math.hypot(Math.max(qx, 0), Math.max(qy, 0)) + Math.min(Math.max(qx, qy), 0) - r;
};
const circle = (x, y, cx, cy, r) => Math.hypot(x - cx, y - cy) - r;
// an almond: two circles whose overlap is the eye's opening (half-width w, half-height h)
const almond = (x, y, cx, cy, w, h) => {
  const R = (w * w + h * h) / (2 * h);
  const d1 = circle(x, y, cx, cy + (R - h), R), d2 = circle(x, y, cx, cy - (R - h), R);
  return Math.max(d1, d2);
};

// paint(layers): the first layer is at the bottom
function render(side, layers) {
  const out = new Float64Array(side * side * 3);
  const aa = 1.6 / side; // the edge's softness, in picture units
  for (let py = 0; py < side; py++) {
    for (let px = 0; px < side; px++) {
      const x = (px + 0.5) / side, y = (py + 0.5) / side;
      let c = [0, 0, 0];
      for (const L of layers) {
        const d = L.d(x, y);
        if (d > aa) continue;
        const cover = clamp(0.5 - d / (2 * aa));
        c = mix(c, L.c(x, y, d), cover);
      }
      out.set(c, (py * side + px) * 3);
    }
  }
  return out;
}
const flat = (c) => () => c;
// a bevelled surface: lighter to the upper left, darker to the lower right, a little more at the edge
const slab = (c, strength = 0.5) => (x, y) => lit(c, 1.15 - (x + y - 0.6) * strength);

// ---- a chip on its board: pins all round, a die with a lit trace, the green the Sandevistan's tint will be
function chip(side) {
  const L = [];
  const gold = [196, 160, 62], board = [24, 70, 52], die = [34, 38, 46], glow = [92, 236, 160];
  // pins: eight a side
  for (let i = 0; i < 8; i++) {
    const p = 0.27 + i * 0.066;
    L.push({ d: (x, y) => box(x, y, p, 0.14, 0.017, 0.045), c: slab(gold, 0.3) });
    L.push({ d: (x, y) => box(x, y, p, 0.86, 0.017, 0.045), c: slab(gold, 0.3) });
    L.push({ d: (x, y) => box(x, y, 0.14, p, 0.045, 0.017), c: slab(gold, 0.3) });
    L.push({ d: (x, y) => box(x, y, 0.86, p, 0.045, 0.017), c: slab(gold, 0.3) });
  }
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.3, 0.3, 0.04), c: flat([8, 22, 16]) });                       // the outline
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.285, 0.285, 0.035), c: slab(board, 0.9) });                  // the board
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.19, 0.19, 0.025), c: flat([10, 14, 18]) });
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.178, 0.178, 0.02), c: slab(die, 0.8) });                     // the die
  // a trace in the die: a stepped line with a node at each end, glowing
  const trace = [[0.38, 0.62], [0.38, 0.5], [0.5, 0.5], [0.5, 0.38], [0.62, 0.38]];
  for (let i = 0; i + 1 < trace.length; i++) {
    const [a, b] = [trace[i], trace[i + 1]];
    L.push({ d: (x, y) => box(x, y, (a[0] + b[0]) / 2, (a[1] + b[1]) / 2, Math.abs(a[0] - b[0]) / 2 + 0.014, Math.abs(a[1] - b[1]) / 2 + 0.014), c: flat(glow) });
  }
  for (const n of [trace[0], trace[trace.length - 1]]) {
    L.push({ d: (x, y) => circle(x, y, n[0], n[1], 0.032), c: flat([20, 50, 36]) });
    L.push({ d: (x, y) => circle(x, y, n[0], n[1], 0.022), c: flat(glow) });
  }
  L.push({ d: (x, y) => circle(x, y, 0.5, 0.5, 0.012), c: flat([220, 255, 235]) });
  return render(side, L);
}

// ---- an eye: a steel rim, the opening, a blue iris with a ring, a dark pupil and a highlight, a lens line across
function eye(side) {
  const L = [];
  const steel = [150, 158, 170], iris = [48, 140, 210];
  L.push({ d: (x, y) => almond(x, y, 0.5, 0.5, 0.42, 0.24), c: flat([10, 12, 16]) });                       // the outline
  L.push({ d: (x, y) => almond(x, y, 0.5, 0.5, 0.405, 0.225), c: slab(steel, 0.9) });                      // the rim
  L.push({ d: (x, y) => almond(x, y, 0.5, 0.5, 0.36, 0.185), c: (x, y) => lit([226, 230, 232], 1.05 - Math.abs(y - 0.5) * 1.2) }); // the opening
  const ir = (x, y) => circle(x, y, 0.5, 0.5, 0.16);
  // the iris is cut by the lids, so it is kept inside the opening
  const inside = (x, y) => almond(x, y, 0.5, 0.5, 0.36, 0.185);
  L.push({ d: (x, y) => Math.max(ir(x, y), inside(x, y)), c: flat([14, 40, 70]) });
  L.push({ d: (x, y) => Math.max(circle(x, y, 0.5, 0.5, 0.145), inside(x, y)), c: (x, y) => mix(lit(iris, 0.7), lit(iris, 1.35), clamp((0.62 - y) * 2.4)) });
  L.push({ d: (x, y) => Math.max(Math.abs(circle(x, y, 0.5, 0.5, 0.1)) - 0.006, inside(x, y)), c: flat([150, 220, 255]) }); // the ring
  L.push({ d: (x, y) => circle(x, y, 0.5, 0.5, 0.062), c: flat([6, 8, 12]) });                              // the pupil
  L.push({ d: (x, y) => circle(x, y, 0.455, 0.46, 0.028), c: flat([245, 250, 255]) });                      // the highlight
  // two ticks above and below, as a scanner's frame
  for (const [cx, cy, hw, hh] of [[0.5, 0.17, 0.012, 0.045], [0.5, 0.83, 0.012, 0.045]])
    L.push({ d: (x, y) => box(x, y, cx, cy, hw, hh), c: flat([92, 236, 160]) });
  return render(side, L);
}

// ---- a plate: a bevelled steel plate with cut corners, rivets and a curved highlight
function plate(side) {
  const L = [];
  const steel = [128, 136, 148];
  // a rectangle with its corners cut off at 45 degrees
  const cut = (x, y, hw, hh, k) => Math.max(box(x, y, 0.5, 0.5, hw, hh), (Math.abs(x - 0.5) + Math.abs(y - 0.5) - (hw + hh - k)) * Math.SQRT1_2);
  L.push({ d: (x, y) => cut(x, y, 0.38, 0.3, 0.16), c: flat([10, 12, 16]) });
  L.push({ d: (x, y) => cut(x, y, 0.365, 0.285, 0.155), c: slab(steel, 1.1) });
  L.push({ d: (x, y) => cut(x, y, 0.3, 0.22, 0.12), c: flat([44, 50, 60]) });                               // the groove
  L.push({ d: (x, y) => cut(x, y, 0.29, 0.21, 0.115), c: (x, y) => lit(steel, 1.05 - (x + y - 1) * 0.55 - 0.1) }); // the raised field
  // a highlight sweeping across the field
  L.push({ d: (x, y) => Math.max(cut(x, y, 0.29, 0.21, 0.115), Math.abs(y - (0.62 - (x - 0.3) * 0.55)) - 0.03), c: flat([186, 194, 206]) });
  for (const [cx, cy] of [[0.2, 0.31], [0.8, 0.31], [0.2, 0.69], [0.8, 0.69]]) {
    L.push({ d: (x, y) => circle(x, y, cx, cy, 0.03), c: flat([30, 34, 40]) });
    L.push({ d: (x, y) => circle(x, y, cx, cy, 0.022), c: (x, y) => lit([176, 184, 196], 1.2 - ((x - cx) + (y - cy)) * 14) });
  }
  // the green mark of a medical-grade alloy, small, on the lower right
  L.push({ d: (x, y) => box(x, y, 0.66, 0.6, 0.07, 0.012), c: flat([92, 236, 160]) });
  return render(side, L);
}

// ---- a convex polygon (points in order, either way round) and a thick segment, for the nervous system's two
const poly = (x, y, pts) => {
  let area = 0;
  for (let i = 0; i < pts.length; i++) { const a = pts[i], b = pts[(i + 1) % pts.length]; area += a[0] * b[1] - b[0] * a[1]; }
  const sg = area > 0 ? 1 : -1;
  let d = -Infinity;
  for (let i = 0; i < pts.length; i++) {
    const a = pts[i], b = pts[(i + 1) % pts.length];
    const ex = b[0] - a[0], ey = b[1] - a[1], len = Math.hypot(ex, ey);
    d = Math.max(d, (sg * (ex * (y - a[1]) - ey * (x - a[0]))) / len * -1);
  }
  return d;
};
const seg = (x, y, ax, ay, bx, by, r) => {
  const px = x - ax, py = y - ay, bxx = bx - ax, byy = by - ay;
  const t = clamp((px * bxx + py * byy) / (bxx * bxx + byy * byy));
  return Math.hypot(px - bxx * t, py - byy * t) - r;
};

// ---- Kerenzikov: a dark nerve plate with an amber bolt, the amber its afterimages have
function nerve(side) {
  const L = [];
  const amber = [255, 170, 40], plateC = [40, 44, 54];
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.4, 0.4, 0.06), c: flat([8, 10, 14]) });
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.385, 0.385, 0.05), c: slab(plateC, 0.9) });
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.33, 0.33, 0.035), c: flat([14, 16, 22]) });
  const A = [[0.60, 0.14], [0.68, 0.14], [0.50, 0.56], [0.36, 0.56]], B = [[0.40, 0.46], [0.66, 0.46], [0.40, 0.88]];
  const bolt = (x, y) => Math.min(poly(x, y, A), poly(x, y, B));
  L.push({ d: (x, y) => bolt(x, y) - 0.02, c: flat([150, 80, 10]) });                                      // the glow's edge
  L.push({ d: bolt, c: (x, y) => mix(lit(amber, 1.25), lit(amber, 0.8), clamp((y - 0.14) / 0.74)) });
  for (const [cx, cy] of [[0.2, 0.2], [0.8, 0.8]])                                                          // sparks
    L.push({ d: (x, y) => circle(x, y, cx, cy, 0.02), c: flat([255, 220, 140]) });
  return render(side, L);
}

// ---- the reflex tuner: a steel dial with ticks and a needle swung into the amber zone
function tuner(side) {
  const L = [];
  const steel = [140, 148, 160], amber = [255, 170, 40];
  L.push({ d: (x, y) => circle(x, y, 0.5, 0.5, 0.42), c: flat([8, 10, 14]) });
  L.push({ d: (x, y) => circle(x, y, 0.5, 0.5, 0.405), c: slab(steel, 1.0) });
  L.push({ d: (x, y) => circle(x, y, 0.5, 0.5, 0.34), c: flat([16, 18, 24]) });
  // the zone: an arc on the right, amber
  for (let i = 0; i < 9; i++) {
    const a = (-0.6 + i * 0.15) * Math.PI / 2 - 0.1;
    L.push({ d: (x, y) => circle(x, y, 0.5 + Math.cos(a) * 0.28, 0.5 + Math.sin(a) * 0.28, 0.026), c: flat(i > 4 ? amber : [90, 98, 110]) });
  }
  L.push({ d: (x, y) => seg(x, y, 0.5, 0.5, 0.5 + Math.cos(-0.45) * 0.26, 0.5 + Math.sin(-0.45) * 0.26, 0.016), c: flat([240, 244, 250]) }); // the needle
  L.push({ d: (x, y) => circle(x, y, 0.5, 0.5, 0.05), c: slab(steel, 0.8) });
  return render(side, L);
}

// ---- the Smart Link: a dark plate with a target's lock brackets and a curved line bending in to it, the red a lock has
function link(side) {
  const L = [];
  const red = [255, 80, 70], plateC = [40, 44, 54];
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.4, 0.4, 0.06), c: flat([8, 10, 14]) });
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.385, 0.385, 0.05), c: slab(plateC, 0.9) });
  L.push({ d: (x, y) => box(x, y, 0.5, 0.5, 0.33, 0.33, 0.035), c: flat([14, 16, 22]) });
  // four corner brackets round the target on the upper right
  const cx = 0.64, cy = 0.36, h = 0.15, t = 0.018, a = 0.07;
  for (const [sx, sy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
    const px = cx + sx * h, py = cy + sy * h;
    L.push({ d: (x, y) => box(x, y, px - sx * a / 2, py, a / 2 + t, t), c: flat(red) });
    L.push({ d: (x, y) => box(x, y, px, py - sy * a / 2, t, a / 2 + t), c: flat(red) });
  }
  L.push({ d: (x, y) => circle(x, y, cx, cy, 0.035), c: flat([255, 200, 190]) });
  // the curve: a quadratic from the lower left, bent, ending at the target
  let prev = [0.2, 0.8];
  for (let i = 1; i <= 16; i++) {
    const u = i / 16, px = (1 - u) * (1 - u) * 0.2 + 2 * u * (1 - u) * 0.66 + u * u * (cx - 0.04), py = (1 - u) * (1 - u) * 0.8 + 2 * u * (1 - u) * 0.62 + u * u * (cy + 0.04);
    const A = prev, B = [px, py];
    L.push({ d: (x, y) => seg(x, y, A[0], A[1], B[0], B[1], 0.016), c: flat([92, 236, 160]) });
    prev = B;
  }
  L.push({ d: (x, y) => circle(x, y, 0.2, 0.8, 0.032), c: flat([220, 255, 235]) });
  return render(side, L);
}

const SHAPES = { chip, eye, plate, nerve, tuner, link };
export const shapeNames = Object.keys(SHAPES);
export function drawShape(name, side) {
  if (!SHAPES[name]) throw new Error(`no shape "${name}" (${shapeNames.join(", ")})`);
  return SHAPES[name](side);
}
