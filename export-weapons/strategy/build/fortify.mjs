// The Strategy mode's engineer fortifications (HAVOC 9): barricades with THREE skins (0 intact, 1 damaged, 2 wrecked; stage only,
// as barricades.mjs; the same triangles painted worn). Sizes in units, origin the floor at the footprint's centre, front +x:
//   st_razorwire.mdl   128 long (x -64..64), 32 deep, 40 tall: two concertina coils (r 15 and r 9, helices along x) on three X-section
//                      steel pickets (every 48), barbs. Collision 64 x 16 x 40.
//   st_gate.mdl        128 long, 16 thick, posts to 88 (hazard band), two leaves 57 wide, 76 tall (z 4..80) of framed corrugated plate
//                      with a stencil, closed. Collision 64 x 8 x 80.
//   st_gate_open.mdl   the same posts, both leaves swung 90 degrees about their hinges, toward +y.
//   st_platform.mdl    128 x 128 watch platform: four posts braced in X, a plank deck (top z 96), a waist-high plate rim (40 up) with a
//                      40 wide gap at the ladder, a ladder on the -x face (y 0). Collision 64 x 64 x 96.
import { S, block, bar, trisOf, propMdl, writeProp } from "./lib.mjs";
import { tex, wear, hazard, mix, times, RUSTBROWN, fbm, step, painted, stencil, mir, PALE, DARKSTEEL, cladding, GREYGREEN, YELLOW } from "../buildings/lib.mjs";
import { olive, rustOf } from "./paint.mjs";

const SUF3 = ["", "_dmg", "_wreck"];
const t3 = (file, paint, size = 128) => tex(file, paint, 0, SUF3, { size });
const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
const raw = (tris) => tris.map((t) => t.map((c) => ({ p: c.p })));

// ---- razor wire
function razorwire() {
  const pickets = [], wire = [], barbs = [];
  const rotRect = (w, t, ang) => [[-w / 2, -t / 2], [w / 2, -t / 2], [w / 2, t / 2], [-w / 2, t / 2]].map(([x, y]) => [x * Math.cos(ang) - y * Math.sin(ang), x * Math.sin(ang) + y * Math.cos(ang)]);
  for (const x of [-48, 0, 48])
    for (const ang of [Math.PI / 4, -Math.PI / 4]) pickets.push(S.loft(at(x, 0, 0), [{ z: 0, poly: rotRect(11, 1.6, ang) }, { z: 38, poly: rotRect(11, 1.6, ang) }]));
  for (const x of [-48, 0, 48]) pickets.push(block(x - 1.4, x + 1.4, -1.4, 1.4, 38, 40, { bevel: 0.5 }));
  const coil = (r, zc, yc, pitch, wireR) => {
    const per = 7, turns = 124 / pitch, n = Math.round(turns * per), path = [];
    for (let i = 0; i <= n; i++) { const t = (i / per) * 2 * Math.PI; path.push([-62 + (124 * i) / n, yc + r * Math.sin(t), zc + r * Math.cos(t)]); }
    wire.push(...raw(S.sweepTris([[-wireR, 0], [0, -wireR], [wireR, 0], [0, wireR]], path)));
    for (let i = 0; i <= n; i += 2) { // a barb on every second point, pointing out
      const p = path[i], dy = p[1] - yc, dz = p[2] - zc, L = Math.hypot(dy, dz) || 1;
      barbs.push(S.tube([p[0], p[1], p[2]], [p[0] + 1.2, p[1] + (dy / L) * 1.8, p[2] + (dz / L) * 1.8], 0.55, { n: 4, r1: 0.05 }));
    }
  };
  coil(13.2, 15.9, 0, 8, 0.75);
  coil(6.5, 30.5, 0, 8, 0.7);
  return propMdl({
    name: "st_razorwire",
    layout: "packed",
    parts: [{ tex: "st_razor_picket", tris: trisOf(pickets) }, { tex: "st_razor_wire", tris: raw(wire) }, { tex: "st_razor_barb", tris: trisOf(barbs) }],
    textures: {
      st_razor_picket: t3("st_razor_picket", (axis, a, b, f) => {
        let c = olive(a, b, 501, 1, 0.55 + 0.2 * f);
        if (b > 24 && b < 31) c = hazard(a, b, 501, 4, 0.3);
        c = mix(c, rustOf(a, b, 503), step(0.55, 0.8, fbm(a * 0.8, b * 0.8, 505, 3)) * (0.3 + 0.3 * f));
        return wear(c, a, b, 501, f);
      }, 64),
      st_razor_wire: t3("st_razor_wire", (axis, a, b, f) => wear(mix([0.42, 0.43, 0.4], rustOf(a, b, 507), 0.35 + 0.3 * f), a, b, 507, Math.max(0, f - 1)), 64),
      st_razor_barb: t3("st_razor_barb", (axis, a, b, f) => wear(mix([0.62, 0.62, 0.58], rustOf(a, b, 509), 0.25 + 0.4 * f), a, b, 509, 0), 32),
    },
  });
}

// ---- gate: posts and leaves. A leaf is built in its own frame (u from the hinge along the leaf, v across it, z up) and mapped to the
// world either closed (u along x toward the middle) or swung (u along +y).
const POSTX = 59, HINGE = 57.5, LW = 56.7, LZ0 = 4, LZ1 = 80, LT = 3;
function gateModel(open) {
  const posts = [], frame = [], plate = [], hinge = [];
  for (const s of [-1, 1]) {
    const x0 = s > 0 ? POSTX : -64, x1 = s > 0 ? 64 : -POSTX;
    posts.push(block(x0, x1, -8, 8, 0, 86, { bevel: 1 }), block(x0 - 0, x1, -8, 8, 86, 88, { bevel: 0.6 }));
    posts.push(block(s > 0 ? 58.5 : -64, s > 0 ? 64 : -58.5, -8, 8, 0, 3));
  }
  const map = (s, u, v, z) => (open ? [s * HINGE + (s > 0 ? v : -v), u, z] : [s * (HINGE - u), v, z]); // swung: toward +y
  const B = (s, u0, u1, v0, v1, z0, z1, o = {}) => {
    const p = [map(s, u0, v0, z0), map(s, u1, v1, z1)];
    const lo = [0, 1, 2].map((k) => Math.min(p[0][k], p[1][k])), hi = [0, 1, 2].map((k) => Math.max(p[0][k], p[1][k]));
    return block(lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], o);
  };
  for (const s of [-1, 1]) {
    // frame: bottom and top rails, two stiles
    frame.push(B(s, 0, LW, -LT / 2, LT / 2, LZ0, LZ0 + 5, { bevel: 0.4 }), B(s, 0, LW, -LT / 2, LT / 2, LZ1 - 6, LZ1, { bevel: 0.4 }), B(s, 0, 5, -LT / 2, LT / 2, LZ0, LZ1, { bevel: 0.4 }), B(s, LW - 5, LW, -LT / 2, LT / 2, LZ0, LZ1, { bevel: 0.4 }));
    // the plate with ribs every 7 (a corrugation), a brace, a latch bar and box
    plate.push(B(s, 5, LW - 5, -0.7, 0.7, LZ0 + 5, LZ1 - 6));
    for (let u = 8; u < LW - 6; u += 7) plate.push(B(s, u, u + 3, -1.4, 1.4, LZ0 + 5, LZ1 - 6));
    const d0 = map(s, 5, 0, LZ0 + 5), d1 = map(s, LW - 5, 0, LZ1 - 6);
    frame.push(bar([d0[0], d0[1] + 0, d0[2]], [d1[0], d1[1], d1[2]], 3, 3.4));
    frame.push(B(s, LW - 12, LW - 4, -2.4, 2.4, 38, 46, { bevel: 0.5 }));
    for (const z of [14, 42, 70]) { const p = map(s, 0, 0, z); hinge.push(S.cyl(at(...[s * HINGE + (open ? 0 : 0.6 * s), 0, z - 5]), 1.8, 0, 10, { n: 8 })); void p; }
  }
  return propMdl({
    name: open ? "st_gate_open" : "st_gate",
    layout: "packed",
    parts: [{ tex: "st_gate_post", tris: trisOf([...posts, ...hinge]) }, { tex: "st_gate_frame", tris: trisOf(frame) }, { tex: "st_gate_plate", tris: trisOf(plate) }],
    textures: {
      st_gate_post: t3("st_gate_post", (axis, a, b, f) => {
        let c = painted(a, b, 511, [0.3, 0.32, 0.26], 0.4);
        if (b > 62 && b < 82 && axis !== "z") c = hazard(a, b, 511, 7, 0.3);
        return wear(mix(c, rustOf(a, b, 513), step(0.6, 0.8, fbm(a * 0.7, b * 0.7, 515, 3)) * (0.2 + 0.3 * f)), a, b, 511, f);
      }),
      st_gate_frame: t3("st_gate_frame", (axis, a, b, f) => {
        let c = olive(a, b, 517, 1, 0.5 + 0.2 * f);
        if (b < 9 || b > 74) c = mix(c, hazard(a, b, 517, 6, 0.3), 0.0);
        return wear(mix(c, rustOf(a, b, 519), step(0.6, 0.8, fbm(a * 0.7, b * 0.7, 521, 3)) * (0.2 + 0.3 * f)), a, b, 517, f);
      }),
      st_gate_plate: t3("st_gate_plate", (axis, a, b, f, sign) => {
        const s = 523, m = mir(axis, sign);
        const u = open ? (axis === "x" ? a : 0) : axis === "y" ? HINGE - Math.abs(a) : 0; // along the leaf from the hinge, on its faces
        let c = cladding(open ? a : a, b, s, [0.32, 0.36, 0.24], { rib: 7, sheet: 60, girts: [42], foot: 4, rust: 0.6 });
        c = mix(c, rustOf(a, b, s + 2), step(0.55, 0.8, fbm(a * 0.4, b * 0.4, s + 3, 3)) * (0.25 + 0.3 * f));
        const near = (open ? axis === "x" : axis === "y");
        if (near && stencil(u, b, "GATE", 28, 46, 7, 1)) c = times(PALE, 0.85);
        if (near && b > 62 && b < 70) c = hazard(u, b, s, 6, 0.3);
        void m;
        return wear(c, a, b, s, f);
      }),
    },
  });
}

// ---- platform
function platform() {
  const steel = [], wood = [], rim = [];
  for (const [x, y] of [[-56, -56], [56, -56], [-56, 56], [56, 56]]) { steel.push(block(x - 4, x + 4, y - 4, y + 4, 0, 136, { bevel: 0.8 }), block(x - 7, x + 7, y - 7, y + 7, 0, 2, { bevel: 0.4 })); }
  const br = (p0, p1) => bar(p0, p1, 2.6, 2.6);
  for (const s of [-1, 1]) {
    steel.push(br([s * 56, -52, 8], [s * 56, 52, 80]), br([s * 56, 52, 8], [s * 56, -52, 80]), br([-52, s * 56, 8], [52, s * 56, 80]), br([52, s * 56, 8], [-52, s * 56, 80])); // X braces
    steel.push(block(s * 56 - 1.5, s * 56 + 1.5, -52, 52, 46, 49), block(-52, 52, s * 56 - 1.5, s * 56 + 1.5, 46, 49)); // mid rails
  }
  steel.push(block(-64, 64, -64, -58, 86, 92, { bevel: 0.6 }), block(-64, 64, 58, 64, 86, 92, { bevel: 0.6 }), block(-64, -58, -58, 58, 86, 92, { bevel: 0.6 }), block(58, 64, -58, 58, 86, 92, { bevel: 0.6 }));
  for (let x = -40; x <= 40; x += 20) steel.push(block(x - 2, x + 2, -58, 58, 82, 86));
  for (let i = 0; i < 8; i++) wood.push(block(-58 + i * 14.5 + 0.3, -58 + (i + 1) * 14.5 - 0.3, -58, 58, 92, 96, { bevel: 0.5 }));
  // the rim: plates 3 thick at the edge, 40 tall (z 96..136); the -x side has a gap at y -20..20
  const R0 = 60.5, R1 = 63.5;
  rim.push(block(-58, 58, R0, R1, 96, 136), block(-58, 58, -R1, -R0, 96, 136), block(R0, R1, -58, 58, 96, 136), block(-R1, -R0, -58, -20, 96, 136), block(-R1, -R0, 20, 58, 96, 136));
  const top = [block(-62, 62, 60, 64, 133, 136, { bevel: 0.5 }), block(-62, 62, -64, -60, 133, 136, { bevel: 0.5 }), block(60, 64, -62, 62, 133, 136, { bevel: 0.5 }), block(-64, -60, -62, -20, 133, 136, { bevel: 0.5 }), block(-64, -60, 20, 62, 133, 136, { bevel: 0.5 })];
  // the ladder: two rails at x -62, y +-9, from the ground to 112 (grab rails above the deck), rungs every 8, stand-offs
  const ladder = [bar([-62, -9, 0], [-62, -9, 112], 1.6, 1.6), bar([-62, 9, 0], [-62, 9, 112], 1.6, 1.6)];
  for (let z = 8; z <= 94; z += 8) ladder.push(bar([-62, -9, z], [-62, 9, z], 1.2, 1.2));
  for (const z of [30, 62, 90]) ladder.push(bar([-62, -9, z], [-58, -9, z], 1.2, 1.2), bar([-62, 9, z], [-58, 9, z], 1.2, 1.2));
  return propMdl({
    name: "st_platform",
    layout: "packed",
    parts: [{ tex: "st_plat_steel", tris: trisOf([...steel, ...ladder]) }, { tex: "st_plat_wood", tris: trisOf(wood) }, { tex: "st_plat_plate", tris: trisOf([...rim, ...top]) }],
    textures: {
      st_plat_steel: t3("st_plat_steel", (axis, a, b, f) => {
        let c = painted(a, b, 531, [0.3, 0.32, 0.26], 0.45);
        if (b > 104 && b < 120 && axis !== "z") c = hazard(a, b, 531, 7, 0.3);
        return wear(mix(c, rustOf(a, b, 533), step(0.6, 0.8, fbm(a * 0.5, b * 0.5, 535, 3)) * (0.25 + 0.3 * f)), a, b, 531, f);
      }, 256),
      st_plat_wood: t3("st_plat_wood", (axis, a, b, f) => {
        const g = axis === "z" ? fbm(a * 0.08, b * 2.4, 537, 3) : fbm(a * 0.3, b * 2.4, 537, 3);
        let c = times([0.4, 0.3, 0.2], 0.8 + 0.4 * g);
        c = mix(c, [0.2, 0.16, 0.12], 0.5 * step(0.6, 0.8, fbm(a * 0.05, b * 0.05, 539, 3)));
        if (f > 0) c = mix(c, [0.08, 0.07, 0.06], 0.3 * f * step(0.5, 0.8, fbm(a * 0.15, b * 0.15, 541, 3)));
        return wear(c, a, b, 537, Math.min(2, f));
      }, 128),
      st_plat_plate: t3("st_plat_plate", (axis, a, b, f, sign) => {
        const s = 543;
        let c = cladding(a, b, s, [0.33, 0.37, 0.26], { rib: 8, sheet: 58, girts: [], foot: 96, rust: 0.5 });
        c = mix(c, rustOf(a, b, s + 2), step(0.55, 0.8, fbm(a * 0.4, b * 0.4, s + 3, 3)) * (0.2 + 0.3 * f));
        if (axis === "y" && b > 132) c = hazard(a, b, s, 6, 0.3);
        if (axis === "y" && sign > 0 && stencil(a, b, "WATCH", 0, 115, 8, mir(axis, sign))) c = times(PALE, 0.85);
        if (axis === "y" && sign > 0 && b < 100) c = hazard(a, b, s, 8, 0.3);
        return wear(c, a, b, s, f);
      }, 256),
    },
  });
}
void YELLOW; void DARKSTEEL; void GREYGREEN; void RUSTBROWN;

/** The fortifications, built: [{ prop, file }]. */
export function fortifications() {
  return [{ prop: razorwire(), file: "st_razorwire.mdl" }, { prop: gateModel(false), file: "st_gate.mdl" }, { prop: gateModel(true), file: "st_gate_open.mdl" }, { prop: platform(), file: "st_platform.mdl" }];
}

if (process.argv[1] && process.argv[1].endsWith("fortify.mjs")) for (const { prop, file } of fortifications()) writeProp(prop, file);
