// A life-support suit with a hard-shell helmet, for the two plain adventure looks.
//
//     node make-spacesuit.mjs            all four: proletarian_h_space, proletarian_space,
//                                        proletarian_fem_space and proletarian_bf_space
//     node make-spacesuit.mjs male       one of them (male, male2, female, bfemale)
//
// An original design in the mood of a sealed work suit: a bulky slate pressure suit, a graphite
// shell with a clear visor, a harness with light grey buckles, a breathing unit on the chest with a
// hose up to the mouth, and a life-support pack with two tanks. The donor's own hands are kept, in
// black. It takes no one's likeness, name or lettering.
//
// The donor's jacket and trousers are removed, and the new suit is built on the donor's own skeleton:
// the torso and each limb are new pieces hung on the donor's bones, so the animations, hit boxes and
// attachments are the donor's. The head, neck and face stay the donor's. Output goes to OUT, never
// to the repo; installing is a separate step.
import { writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { K, W, load, texturesLast, checked, POSE, lineup, clamp } from "./lib.mjs";

const OUT = "D:/temp/spacesuit/out";

const SUITS = {
  male: {
    donor: "proletarian_healthy",
    name: "proletarian_h_space",
    headOf: (c) => c.bone === "Testa",
    dropTex: ["suit.bmp"],
    rebuildDonor: true, neckSeal: true, shoulderFill: true,
    helmet: { oTh: 12, p: [3, 5, 2], rimEdge: [4, 2] }, collarN: 22, hoseSides: 8, ballSides: 8,
  },
  male2: {
    donor: "proletarian",
    name: "proletarian_space",
    headOf: (c) => c.bone === "Testa",
    dropTex: ["suit.bmp"],
    rebuildDonor: true, neckSeal: true, shoulderFill: true,
    helmet: { oTh: 12, p: [3, 5, 2], rimEdge: [4, 2] }, collarN: 22, hoseSides: 8, ballSides: 8,
  },
  female: {
    donor: "prole_fem",
    name: "proletarian_fem_space",
    headOf: (c) => (c.tex === "face.bmp" || c.tex === "hair.bmp") && c.p[2] > 20,
    dropTex: ["fem_cloth.bmp", "legs.bmp"],
    collarN: 20,
    helmet: { wTh: 5, oTh: 9, p: [2, 4, 2], rimEdge: [3, 1], rimSides: 5, podSides: 8 }, bootSides: 8, tubeSides: 8, loftSides: 10, capSides: 8, rebuildDonor: true,
    simpleHose: true,
  },
  bfemale: {
    donor: "prole_bfem",
    name: "proletarian_bf_space",
    headOf: (c) => (c.tex === "face.bmp" || c.tex === "hair.bmp") && c.p[2] > 20,
    dropTex: ["fem_cloth.bmp", "legs.bmp"],
    collarN: 20,
    helmet: { wTh: 5, oTh: 9, p: [2, 4, 2], rimEdge: [3, 1], rimSides: 5, podSides: 8 }, bootSides: 8, tubeSides: 8, loftSides: 10, capSides: 8, rebuildDonor: true,
    simpleHose: true,
  },
};

// Pictures. Each class is one flat colour, so the suit reads by its shape, not by a painted cloth.
const SHAPE_CLASSES = {
  suit:  { size: 512, colour: [0.13, 0.135, 0.15], smooth: 89 },
  black: { size: 64, colour: [0.03, 0.03, 0.035], smooth: 89 },
  trim:  { size: 64, colour: [0.16, 0.16, 0.17], smooth: 89 },
  hose:  { size: 256, colour: [0.14, 0.14, 0.15], smooth: 89 },
  visor: { size: 64, colour: [0.02, 0.02, 0.025], smooth: 70 },
  gear:  { size: 512, colour: [0.09, 0.09, 0.10], smooth: 50 },
};
const FLAGS = { visor_sp: 38 };       // visor: chrome, fullbright, additive
const picName = (cls) => `${cls}_sp.bmp`;

// The donor's bones that the new pieces hang on. A corner carries its bone as a part number.
const BONES_PART = [
  "Bip01 Testa", "Bip01 Dorso1", "Bip01 Dorso2", "Bip01 Dorso3", "Bip01 Bacino",
  "Bip01 SX Coscia", "Bip01 SX Polpaccio", "Bip01 SX Piede",
  "Bip01 DX Coscia", "Bip01 DX Polpaccio", "Bip01 DX Piede",
  "Bip01 SX Braccio superiore", "Bip01 SX Avambraccio", "Bip01 SX Mano",
  "Bip01 DX Braccio superiore", "Bip01 DX Avambraccio", "Bip01 DX Mano",
];
const partOf = (bone) => {
  const i = BONES_PART.indexOf(bone);
  if (i < 0) throw new Error(`no part for bone "${bone}"`);
  return i + 1;
};

const LUM = (c) => 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];
const pctile = (arr, q) => [...arr].sort((a, b) => a - b)[Math.floor(arr.length * q)];
const r1 = (v) => (Math.round(v * 10) / 10).toFixed(1);

// ---- the donor, measured -------------------------------------------------------------------------
function measure(src) {
  const md = K.readMdl(src);
  const P = K.poseAt(src, POSE.seq, POSE.frame);
  const bones = K.bones(src).map((b) => b.name);
  const corners = [];
  for (const bp of md.bodyparts) for (const mo of bp.models) for (const me of mo.meshes) {
    const tex = md.textures[me.skinref]?.name ?? "?";
    for (const t of K.readMesh(src, mo, me)) {
      for (const c of t) corners.push({ bone: bones[c.bone].replace("Bip01 ", ""), p: K.apply34(P[c.bone], c.p), tex });
    }
  }
  return { md, P, bones, corners };
}

const origin = (P, bones, name) => K.apply34(P[bones.indexOf(name)], [0, 0, 0]);
const onBone = (corners, name) => corners.filter((c) => c.bone === name.replace("Bip01 ", "")).map((c) => c.p);

// The bulk of the donor's own limb around the segment a..b: its 80th-percentile distance from the
// axis, plus a margin for the suit over it. Falls back when the bone has no corners of its own.
function radiusAlong(pts, a, b, fallback) {
  const ab = [0, 1, 2].map((k) => b[k] - a[k]);
  const L2 = ab[0] ** 2 + ab[1] ** 2 + ab[2] ** 2;
  const d = pts.map((p) => {
    const t = clamp(([0, 1, 2].reduce((s, k) => s + (p[k] - a[k]) * ab[k], 0)) / L2);
    return Math.hypot(...[0, 1, 2].map((k) => p[k] - (a[k] + ab[k] * t)));
  });
  return d.length ? pctile(d, 0.8) + 0.4 : fallback;
}

// The layout the helmet, collar and pack are placed by.
function layout(cfg, corners) {
  const head = corners.filter(cfg.headOf).map((c) => c.p);
  const lo = [0, 1, 2].map((k) => Math.min(...head.map((p) => p[k])));
  const hi = [0, 1, 2].map((k) => Math.max(...head.map((p) => p[k])));
  const zCut = lo[2] - 0.4;
  // the shell holds the head and the donor's own neck (its neck bone, above the collar), so the back of the
  // neck stays inside; its centre is the middle of both, front to back, so it grows as little as it can
  const neck = corners.filter((c) => c.bone === "Collo" && !cfg.dropTex.includes(c.tex) && c.p[2] > zCut).map((c) => c.p);
  const both = [...head, ...neck];
  const C = [0, 1, 2].map((k) => (k === 2
    ? (lo[k] + hi[k]) / 2
    : (Math.min(...both.map((p) => p[k])) + Math.max(...both.map((p) => p[k]))) / 2));
  const R = Math.max(...both.map((p) => Math.hypot(p[0] - C[0], p[1] - C[1], p[2] - C[2]))) + 0.6;
  const rr = Math.sqrt(R * R - (C[2] - zCut) ** 2);

  const body = corners.map((c) => c.p);
  const back = pctile(body.filter((p) => p[2] > 9 && p[2] < 26 && Math.abs(p[1]) < 6).map((p) => p[0]), 0.2);
  const front = Math.max(...body.filter((p) => p[2] > 14 && p[2] < 20 && Math.abs(p[1]) < 3.5).map((p) => p[0]));
  return { C, R, zCut, rr, back, front, head: { lo, hi }, neckN: neck.length };
}

// ---- the shapes ----------------------------------------------------------------------------------
const cell = (i) => ({ x: (i % 8) * 64, y: Math.floor(i / 8) * 64, w: 64, h: 64 });
const FULL64 = { x: 0, y: 0, w: 64, h: 64 };

const add = (a, b) => a.map((v, k) => v + b[k]);
const sub3 = (a, b) => a.map((v, k) => v - b[k]);
const mul = (a, s) => a.map((v) => v * s);
const dot3 = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross3 = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit3 = (a) => mul(a, 1 / (Math.hypot(...a) || 1));

// The helmet: a hard shell round the head with a wide faceplate in the front, the glass set a little in
// and framed by a thick dark rim, and a round pod over each ear. Angles: `th` round the head (0 is straight
// ahead), `ph` down from the crown. The window runs `TH` either side of ahead and from `P0` to `P1` of the
// way down to the collar. Returns the pods, for the paint.
function helmet(sh, L, cfg) {
  const { C, R, zCut } = L;
  const H = {
    TH: 1.08, P0: 0.36, P1: 0.88, wTh: 6, oTh: 14, p: [3, 6, 2],
    rimEdge: [5, 3], rimSides: 6, corner: 0.18, podSides: 10, ...cfg.helmet,
  };
  const phiMax = Math.acos(clamp((zCut - C[2]) / R, -1, 1));
  const at = (th, ph, r) => [C[0] + r * Math.sin(ph) * Math.cos(th), C[1] + r * Math.sin(ph) * Math.sin(th), C[2] + r * Math.cos(ph)];
  const head = partOf("Bip01 Testa");
  const steps = (a, b, n) => Array.from({ length: n }, (_, k) => a + ((b - a) * k) / n);

  // the shell and the glass: one grid, its window cells glass
  const ths = [...steps(-H.TH, H.TH, H.wTh), ...steps(H.TH, 2 * Math.PI - H.TH, H.oTh), 2 * Math.PI - H.TH];
  const phs = [...steps(0, H.P0, H.p[0]), ...steps(H.P0, H.P1, H.p[1]), ...steps(H.P1, 1, H.p[2]), 1].map((f) => f * phiMax);
  const nu = ths.length - 1, nv = phs.length - 1;
  const glassR = R - 0.12;
  for (let i = 0; i < nu; i++) for (let j = 0; j < nv; j++) {
    const glass = i < H.wTh && j >= H.p[0] && j < H.p[0] + H.p[1];
    const M = glass ? sh.visor : sh.gear;
    const rect = glass ? FULL64 : cell(6);
    const uv = (ii, jj) => (glass
      ? [rect.x + (ii / H.wTh) * (rect.w - 1), rect.y + ((jj - H.p[0]) / H.p[1]) * (rect.h - 1)]
      : [rect.x + (ii / nu) * (rect.w - 1), rect.y + (jj / nv) * (rect.h - 1)]);
    const V = (ii, jj) => M.V(at(ths[ii], phs[jj], glass ? glassR : R), uv(ii, jj), head);
    if (j === 0) M.tri(V(i, 0), V(i + 1, 1), V(i, 1), C);
    else M.quad(V(i, j), V(i + 1, j), V(i + 1, j + 1), V(i, j + 1), C);
  }

  // the rim: a rounded rectangle round the window, swept with a flat section (thin outwards, wide across)
  const ph0 = H.P0 * phiMax, ph1 = H.P1 * phiMax, s = Math.sin((ph0 + ph1) / 2);
  const cr = H.corner, cu = cr / s;
  const loop = [];
  const edge = (a, b, n) => { for (let k = 1; k <= n; k++) loop.push([a[0] + ((b[0] - a[0]) * k) / (n + 1), a[1] + ((b[1] - a[1]) * k) / (n + 1)]); };
  const T = H.TH;
  // round the window corner by corner (top right, top left, bottom left, bottom right), each corner's arc
  // running from the end of one edge to the start of the next
  const corners4 = [
    { c: [T - cu, ph0 + cr], from: 0 },                       // top right: from the right side to the top
    { c: [-T + cu, ph0 + cr], from: Math.PI / 2 },             // top left
    { c: [-T + cu, ph1 - cr], from: Math.PI },                 // bottom left
    { c: [T - cu, ph1 - cr], from: (3 * Math.PI) / 2 },        // bottom right
  ];
  corners4.forEach((cn, q) => {
    // in (th, ph) the crown is at small ph, so "up" on the face is -ph: the arc runs th = c + cu cos, ph = c - cr sin
    for (let k = 0; k <= 2; k++) {
      const a = cn.from + (k * Math.PI) / 4;
      loop.push([cn.c[0] + cu * Math.cos(a), cn.c[1] - cr * Math.sin(a)]);
    }
    const next = corners4[(q + 1) % 4];
    const a1 = cn.from + Math.PI / 2, a0 = next.from;
    const end = [cn.c[0] + cu * Math.cos(a1), cn.c[1] - cr * Math.sin(a1)];
    const start = [next.c[0] + cu * Math.cos(a0), next.c[1] - cr * Math.sin(a0)];
    edge(end, start, q % 2 === 0 ? H.rimEdge[0] : H.rimEdge[1]);
  });
  const rimR = R + 0.1, ro = 0.05 * R, rw = 0.08 * R, rs = H.rimSides, N = loop.length;
  const centres = loop.map(([th, ph]) => at(th, ph, rimR));
  const ring = centres.map((c, i) => {
    const out = unit3(sub3(c, C));
    const tan = unit3(sub3(centres[(i + 1) % N], centres[(i + N - 1) % N]));
    const across = unit3(cross3(out, tan));
    return Array.from({ length: rs + 1 }, (_, k) => {
      const a = (k / rs) * 2 * Math.PI;
      return add(c, add(mul(out, ro * Math.cos(a)), mul(across, rw * Math.sin(a))));
    });
  });
  const rt = (i, k) => [FULL64.x + (k / rs) * (FULL64.w - 1), FULL64.y + (i / N) * (FULL64.h - 1)];
  for (let i = 0; i < N; i++) for (let k = 0; k < rs; k++) {
    const j = (i + 1) % N;
    sh.black.quad(
      sh.black.V(ring[i][k], rt(i, k), head), sh.black.V(ring[i][k + 1], rt(i, k + 1), head),
      sh.black.V(ring[j][k + 1], rt(i + 1, k + 1), head), sh.black.V(ring[j][k], rt(i + 1, k), head),
      mul(add(centres[i], centres[j]), 0.5),
    );
  }

  // the lining: the shell seen from inside, dark, everywhere but the window, so the glass shows the inside of
  // the helmet behind the head and not the sky through it
  const lt = [...steps(-H.TH, H.TH, 2), ...steps(H.TH, 2 * Math.PI - H.TH, 8), 2 * Math.PI - H.TH];
  const lp = [...steps(0, H.P0, 1), ...steps(H.P0, H.P1, 2), ...steps(H.P1, 1, 1), 1].map((f) => f * phiMax);
  const lr = R - 0.08;
  for (let i = 0; i + 1 < lt.length; i++) for (let j = 0; j + 1 < lp.length; j++) {
    if (i < 2 && j >= 1 && j < 3) continue;
    const V = (ii, jj) => sh.black.V(at(lt[ii], lp[jj], lr), [32, 32], head);
    // the faces look inwards: the point they face away from is outside the shell
    const mid = at((lt[i] + lt[i + 1]) / 2, (lp[j] + lp[j + 1]) / 2, lr);
    const away = add(C, mul(sub3(mid, C), 3));
    if (j === 0) sh.black.tri(V(i, 0), V(i + 1, 1), V(i, 1), away);
    else sh.black.quad(V(i, j), V(i + 1, j), V(i + 1, j + 1), V(i, j + 1), away);
  }
  // a plate across the bottom, inside the collar, facing down: from below, the neck does not show through
  {
    const n = cfg.collarN ?? 28, z = zCut - 0.2, rp = L.rr;
    const hub = sh.black.V([C[0], C[1], z], [32, 32], head);
    const above = [C[0], C[1], z + 2];
    for (let k = 0; k < n; k++) {
      const q = (kk) => sh.black.V([C[0] + rp * Math.cos((kk / n) * 2 * Math.PI), C[1] + rp * Math.sin((kk / n) * 2 * Math.PI), z], [32, 32], head);
      sh.black.tri(hub, q(k), q(k + 1), above);
    }
  }

  // the ear pods: short drums along the line out from the centre, a bevel and a flat face on the outside
  const pods = [];
  for (const sgn of [-1, 1]) {
    const axis = unit3(sub3(at(sgn * Math.PI / 2, 0.62 * phiMax, R), C));
    const r = 0.32 * R, s0 = R - 0.5, s1 = R + 0.85;
    const prof = [[s0, r], [s1 - 0.25, r], [s1, r * 0.82]];
    const e1 = unit3(cross3(axis, [0, 0, 1])), e2 = cross3(axis, e1);
    const ps = H.podSides, rect = cell(sgn < 0 ? 11 : 12);
    const P = (i, k) => {
      const a = (k / ps) * 2 * Math.PI, [d, rad] = prof[i];
      return add(C, add(mul(axis, d), add(mul(e1, rad * Math.cos(a)), mul(e2, rad * Math.sin(a)))));
    };
    const inside = add(C, mul(axis, (s0 + s1) / 2 - 1.0));
    const pt = (i, k) => [rect.x + (k / ps) * (rect.w - 1), rect.y + (i / prof.length) * (rect.h - 1)];
    for (let i = 0; i < prof.length - 1; i++) for (let k = 0; k < ps; k++) {
      sh.gear.quad(
        sh.gear.V(P(i, k), pt(i, k), head), sh.gear.V(P(i, k + 1), pt(i, k + 1), head),
        sh.gear.V(P(i + 1, k + 1), pt(i + 1, k + 1), head), sh.gear.V(P(i + 1, k), pt(i + 1, k), head),
        inside,
      );
    }
    const hub = sh.gear.V(add(C, mul(axis, s1)), [rect.x + rect.w / 2, rect.y + rect.h / 2], head);
    const last = prof.length - 1;
    for (let k = 0; k < ps; k++) {
      sh.gear.tri(hub, sh.gear.V(P(last, k), pt(last, k), head), sh.gear.V(P(last, k + 1), pt(last, k + 1), head), inside);
    }
    pods.push({ c: C, axis, s0, s1, r });
  }
  return pods;
}

// The steel collar the bubble seats in: a short ring of square section.
function collar(M, L, cfg, rect) {
  const { C, rr, zCut } = L;
  const prof = [[rr + 0.55, -0.4], [rr + 0.55, 0.5], [rr - 0.15, 0.6], [rr - 0.15, -0.5]];
  const n = cfg.collarN ?? 28;
  const P = (k, e) => {
    const th = (k / n) * 2 * Math.PI, [r, dz] = prof[e % 4];
    return [C[0] + r * Math.cos(th), C[1] + r * Math.sin(th), zCut + dz];
  };
  const T = (k, e) => [rect.x + (k / n) * (rect.w - 1), rect.y + ((e % 4) / 4) * (rect.h - 1)];
  const part = partOf("Bip01 Testa");
  for (let k = 0; k < n; k++) for (let e = 0; e < 4; e++) {
    const thm = ((k + 0.5) / n) * 2 * Math.PI;
    const inside = [C[0] + rr * Math.cos(thm), C[1] + rr * Math.sin(thm), zCut];
    M.quad(
      M.V(P(k, e), T(k, e), part), M.V(P(k + 1, e), T(k + 1, e), part),
      M.V(P(k + 1, e + 1), T(k + 1, e + 1), part), M.V(P(k, e + 1), T(k, e + 1), part),
      inside,
    );
  }
}

// A box, with each of its six faces on its own third of the cell.
function box(M, lo, hi, rect, bone) {
  const C = lo.map((v, k) => (v + hi[k]) / 2);
  const sw = Math.floor(rect.w / 3), sh = Math.floor(rect.h / 2);
  const part = partOf(bone);
  let f = 0;
  for (const ax of [0, 1, 2]) for (const s of [0, 1]) {
    const others = [0, 1, 2].filter((k) => k !== ax);
    const fixed = s ? hi[ax] : lo[ax];
    const r = { x: rect.x + (f % 3) * sw, y: rect.y + (f < 3 ? 0 : sh), w: sw, h: sh };
    f++;
    const corner = (u, v) => {
      const p = [0, 0, 0];
      p[ax] = fixed;
      p[others[0]] = u ? hi[others[0]] : lo[others[0]];
      p[others[1]] = v ? hi[others[1]] : lo[others[1]];
      return M.V(p, [r.x + 1 + u * (r.w - 2), r.y + 1 + v * (r.h - 2)], part);
    };
    M.quad(corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1), C);
  }
}

// An upright cylinder, capped at both ends; `dome` lifts the middle of each cap that far out.
function cylinder(M, x, y, z0, z1, r, rect, bone, sides = tubeSides, dome = 0) {
  const part = partOf(bone);
  const at = (k, z) => {
    const th = (k / sides) * 2 * Math.PI;
    return [x + r * Math.cos(th), y + r * Math.sin(th), z];
  };
  const T = (k, zi) => [rect.x + (k / sides) * (rect.w - 1), rect.y + zi * (rect.h - 1)];
  const mid = [x, y, (z0 + z1) / 2];
  for (let k = 0; k < sides; k++) {
    M.quad(
      M.V(at(k, z0), T(k, 0), part), M.V(at(k + 1, z0), T(k + 1, 0), part),
      M.V(at(k + 1, z1), T(k + 1, 1), part), M.V(at(k, z1), T(k, 1), part),
      mid,
    );
  }
  const hub = [rect.x + rect.w / 2, rect.y + rect.h / 2];
  for (const z of [z0, z1]) for (let k = 0; k < sides; k++) {
    M.tri(M.V([x, y, z + (z === z0 ? -dome : dome)], hub, part), M.V(at(k, z), [rect.x + 1, rect.y + 1], part), M.V(at(k + 1, z), [rect.x + 1, rect.y + 1], part), mid);
  }
}

// A ball, for the inside of a knee or an elbow: when the joint bends and the two tubes part, it fills the gap.
function ball(M, c, r, rect, bone, sides = tubeSides, bands = 4) {
  const part = partOf(bone);
  const V = (i, j) => {
    const ph = (j / bands) * Math.PI, th = (i / sides) * 2 * Math.PI;
    return M.V([c[0] + r * Math.sin(ph) * Math.cos(th), c[1] + r * Math.sin(ph) * Math.sin(th), c[2] + r * Math.cos(ph)],
      [rect.x + (i / sides) * (rect.w - 1), rect.y + (j / bands) * (rect.h - 1)], part);
  };
  for (let i = 0; i < sides; i++) for (let j = 0; j < bands; j++) {
    if (j === 0) M.tri(V(i, 0), V(i + 1, 1), V(i, 1), c);
    else if (j === bands - 1) M.tri(V(i, j), V(i + 1, j), V(i, j + 1), c);
    else M.quad(V(i, j), V(i + 1, j), V(i + 1, j + 1), V(i, j + 1), c);
  }
}

// A loft through stacked ellipses, bottom to top. Each level is { z, x, y, a, b }: centre, half-sizes
// across x (a) and y (b). It is the torso: a body that is wider than it is deep, following the donor.
function loft(M, levels, sides, rect, bone) {
  const part = partOf(bone);
  const pt = (lv, k) => {
    const th = (k / sides) * 2 * Math.PI;
    return [lv.x + lv.a * Math.cos(th), lv.y + lv.b * Math.sin(th), lv.z];
  };
  const tt = (k, li) => [rect.x + (k / sides) * (rect.w - 1), rect.y + (li / (levels.length - 1)) * (rect.h - 1)];
  const mid = [0, 1, 2].map((ax) => levels.reduce((s, lv) => s + [lv.x, lv.y, lv.z][ax], 0) / levels.length);
  for (let li = 0; li < levels.length - 1; li++) for (let k = 0; k < sides; k++) {
    M.quad(
      M.V(pt(levels[li], k), tt(k, li), part), M.V(pt(levels[li], k + 1), tt(k + 1, li), part),
      M.V(pt(levels[li + 1], k + 1), tt(k + 1, li + 1), part), M.V(pt(levels[li + 1], k), tt(k, li + 1), part),
      mid,
    );
  }
  for (const li of [0, levels.length - 1]) {
    const lv = levels[li];
    const hub = M.V([lv.x, lv.y, lv.z], [rect.x + rect.w / 2, rect.y + rect.h / 2], part);
    for (let k = 0; k < sides; k++) {
      M.tri(hub, M.V(pt(lv, k), [rect.x + 1, rect.y + 1], part), M.V(pt(lv, k + 1), [rect.x + 1, rect.y + 1], part), mid);
    }
  }
}

// A boot: rings of ellipses in the y-z plane, running heel to toe along the foot's own corners and
// resting on the ground. `pts` are the foot bone's corners.
function boot(M, pts, bone, sides = tubeSides) {
  const part = partOf(bone);
  const mn = [0, 1, 2].map((k) => Math.min(...pts.map((p) => p[k])));
  const mx = [0, 1, 2].map((k) => Math.max(...pts.map((p) => p[k])));
  const bottom = mn[2] - 0.1, top = mx[2] + 1.0;
  const heelX = mn[0] - 0.3, toeX = mx[0] - 0.3;
  const yc = (mn[1] + mx[1]) / 2, halfW = (mx[1] - mn[1]) / 2 + 0.6;
  const stations = [
    { t: 0.0, w: 0.7, h: 0.9 }, { t: 0.2, w: 0.9, h: 1.0 }, { t: 0.5, w: 1.0, h: 0.95 },
    { t: 0.8, w: 0.95, h: 0.7 }, { t: 1.0, w: 0.6, h: 0.45 },
  ];
  const rings = stations.map((s) => {
    const b = ((top - bottom) / 2) * s.h;
    return { x: heelX + s.t * (toeX - heelX), y: yc, z: bottom + b, a: halfW * s.w, b };
  });
  const pt = (lv, k) => {
    const th = (k / sides) * 2 * Math.PI;
    return [lv.x, lv.y + lv.a * Math.cos(th), lv.z + lv.b * Math.sin(th)];
  };
  const tt = (k, li) => [FULL64.x + (k / sides) * (FULL64.w - 1), FULL64.y + (li / (rings.length - 1)) * (FULL64.h - 1)];
  const mid = [(heelX + toeX) / 2, yc, bottom + (top - bottom) / 2];
  for (let li = 0; li < rings.length - 1; li++) for (let k = 0; k < sides; k++) {
    M.quad(
      M.V(pt(rings[li], k), tt(k, li), part), M.V(pt(rings[li], k + 1), tt(k + 1, li), part),
      M.V(pt(rings[li + 1], k + 1), tt(k + 1, li + 1), part), M.V(pt(rings[li + 1], k), tt(k, li + 1), part),
      mid,
    );
  }
  for (const li of [0, rings.length - 1]) {
    const lv = rings[li];
    const hub = M.V([lv.x, lv.y, lv.z], [FULL64.x + FULL64.w / 2, FULL64.y + FULL64.h / 2], part);
    for (let k = 0; k < sides; k++) {
      M.tri(hub, M.V(pt(lv, k), [FULL64.x + 1, FULL64.y + 1], part), M.V(pt(lv, k + 1), [FULL64.x + 1, FULL64.y + 1], part), mid);
    }
  }
}

// A tube along a path of [x, y, z, r] points, every corner on one bone. M.tube takes no part, so the
// corners it makes are given the bone afterwards.
// The number of sides of every tube and loft, set per suit so that each stays inside a submodel's budget.
let tubeSides = 10, loftSides = 14;

function tubeOn(M, path, bone, rect = FULL64, sides = tubeSides) {
  const before = M.tris.length;
  M.tube(path, rect, { sides });
  const part = partOf(bone);
  for (const t of M.tris.slice(before)) for (const c of t) c.part = part;
}

// ---- building one suit ---------------------------------------------------------------------------
function flat(width, height, rgb) {
  const buf = Buffer.alloc(width * height * 3);
  for (let i = 0; i < width * height; i++) for (let k = 0; k < 3; k++) buf[i * 3 + k] = Math.round(rgb[k] * 255);
  return { width, height, rgb: buf };
}

// Cloth that is taken off: all of it for the male, and for the female the cloth and the braid, which
// would come out through the shell. Her skin stays where it is above the collar.
function dropFor(cfg, src, POSEv, L) {
  const pieces = K.pieces(src, POSEv);
  const braid = pieces.list.filter((e) => e.tex === "2.bmp"
    && e.mx[1] - e.mn[1] <= 4.0 && e.mx[2] - e.mn[2] >= 10.0 && e.mx[0] <= 2.5);
  const braidId = braid.length === 1 ? braid[0].id : -1;
  // the donor's hands stay: they are re-emitted black by keepDonor
  const isHandTri = handTest(src, POSEv);
  const mo0 = K.readMdl(src).bodyparts[0].models[0];
  const handTri = new Set();
  mo0.meshes.forEach((me, mi) => K.readMesh(src, mo0, me).forEach((t, ti) => {
    if (isHandTri(t)) handTri.add(`${mi}:${ti}`);
  }));
  return (t) => {
    if (handTri.has(`${t.where.mesh}:${t.tri}`)) return false;
    if (cfg.dropTex.includes(t.tex)) return true;
    // the back of the neck, behind the shell and below its lower edge: it would show between the shell and
    // the collar, and the neck seal covers where it was
    if (cfg.neckSeal && t.mid[2] < L.zCut + 1.5 && t.mid[2] > L.zCut - 5 && t.mid[0] < L.C[0] - 2.5
      && Math.abs(t.mid[1]) < 5) return true;
    if (cfg.dropTex.length > 1 && t.tex === "2.bmp") {
      if (braidId >= 0 && pieces.of(t) === braidId) return true;
      return !(t.mid[2] > 24.5 && Math.abs(t.mid[1]) < 4.5);
    }
    return false;
  };
}

// Whether a donor triangle is part of a hand: every corner on a hand or finger bone, or past the wrist (some
// donors hang the palm from the forearm bone, so the bone alone misses it).
function handTest(src, POSEv) {
  const P = K.poseAt(src, POSEv.seq, POSEv.frame);
  const names = K.bones(src).map((b) => b.name);
  const org = (n) => K.apply34(P[names.indexOf(n)], [0, 0, 0]);
  const wrists = ["SX", "DX"].map((s) => {
    const e = org(`Bip01 ${s} Avambraccio`), w = org(`Bip01 ${s} Mano`);
    const d = w.map((v, k) => v - e[k]), l = Math.hypot(...d);
    return { w, u: d.map((v) => v / l) };
  });
  return (t) => t.every((c) => {
    if (/Mano|Dito/.test(names[c.bone])) return true;
    const p = K.apply34(P[c.bone], c.p);
    return wrists.some(({ w, u }) => Math.hypot(p[0] - w[0], p[1] - w[1], p[2] - w[2]) < 6
      && (p[0] - w[0]) * u[0] + (p[1] - w[1]) * u[1] + (p[2] - w[2]) * u[2] > -0.3);
  });
}

// The donor's kept triangles, emitted again into an emptied submodel. A dropped triangle keeps its
// points in the file, so without this the cloth that was taken off would still count against the
// engine's 2048 points and normals. Same bones and posed points as the donor; the picture is the donor's.
function keepDonor(src, POSEv, cfg) {
  const md = K.readMdl(src);
  const P = K.poseAt(src, POSEv.seq, POSEv.frame);
  const mo = md.bodyparts[0].models[0];
  const isHandTri = handTest(src, POSEv);
  // the donor's own faces, posed: the reference for which way round the game's triangles go
  const posedOf = (c) => {
    const M = P[c.bone], o = K.apply34(M, [0, 0, 0]), nn = K.apply34(M, c.n);
    return { p: K.apply34(M, c.p), n: [nn[0] - o[0], nn[1] - o[1], nn[2] - o[2]] };
  };
  // meshOf takes triangles wound counter-clockwise seen from outside (as the shape generators make them) and
  // turns them over when the game's own winding, read off `was`, is the other way. The donor's triangles are
  // already in the game's winding, so they are turned over first by the same rule: meshOf's turn then lands
  // them back exactly as the donor had them.
  const emit = (donorTris, uvOf, tex, smooth) => {
    const was = donorTris.map((t) => t.map(posedOf));
    const facing = (t) => {
      const u = [0, 1, 2].map((k) => t[1].p[k] - t[0].p[k]), v = [0, 1, 2].map((k) => t[2].p[k] - t[0].p[k]);
      const f = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
      return Math.sign(f[0] * t[0].n[0] + f[1] * t[0].n[1] + f[2] * t[0].n[2]);
    };
    const sign = Math.sign(was.reduce((s, t) => s + facing(t), 0)) || 1;
    const order = sign < 0 ? [0, 2, 1] : [0, 1, 2];
    const tris = donorTris.map((t) => order.map((k) => t[k]).map((c) => ({
      p: K.apply34(P[c.bone], c.p), uv: uvOf(c), bone: c.bone, to: K.inverse34(P[c.bone]),
    })));
    return K.meshOf(was, tris, tex, tris[0][0].bone, smooth);
  };

  const hands = [];
  let out = K.clearModel(src, { bodypart: 0, model: 0 });
  mo.meshes.forEach((me, i) => {
    const tex = K.textureOf(src, md.textures[me.skinref].name);
    const all = K.readMesh(src, mo, me);
    const body = all.filter((t) => !isHandTri(t));
    hands.push(...all.filter(isHandTri));
    if (!body.length) return;
    const built = emit(body, (c) => [c.s / tex.width, c.t / tex.height], tex, 89);
    out = K.replaceMesh(out, { bodypart: 0, model: 0, mesh: i }, built, tex);
  });
  // the hands, the same triangles, in the black picture: a flat black at every point
  if (hands.length) {
    const black = K.indexed(flat(64, 64, SHAPE_CLASSES.black.colour), "black_sp.bmp");
    const built = emit(hands, () => [0.5, 0.5], black, 89);
    const at = K.readMdl(out).bodyparts[0].models[0].meshes.length;
    out = K.replaceMesh(K.addMesh(out, { bodypart: 0, model: 0 }), { bodypart: 0, model: 0, mesh: at }, built, black);
  }
  return out;
}

function build(key) {
  const cfg = SUITS[key];
  tubeSides = cfg.tubeSides ?? 10;
  loftSides = cfg.loftSides ?? 14;
  const src0 = load(cfg.donor);
  // measured on the whole donor: the cloth being removed is what gives each bone its extent
  const { P, bones, corners } = measure(src0);
  const L = layout(cfg, corners);
  const { C, R, zCut, rr, back, front } = L;
  const drop = dropFor(cfg, src0, POSE, L);
  const { mdl: src1 } = K.dropTriangles(src0, drop, POSE);
  const src = cfg.rebuildDonor ? keepDonor(src1, POSE, cfg) : src1;
  console.log(`\n${cfg.name} on ${cfg.donor}`);
  console.log(`  head centre (${r1(C[0])}, ${r1(C[1])}, ${r1(C[2])}), shell R ${r1(R)}, collar z ${r1(zCut)} radius ${r1(rr)}, neck points ${L.neckN}`);
  console.log(`  back x ${r1(back)}, chest front x ${r1(front)}`);

  const sh = {};
  for (const cls of Object.keys(SHAPE_CLASSES)) sh[cls] = W.shape(SHAPE_CLASSES[cls].size, SHAPE_CLASSES[cls].size);
  // each cloth piece gets its own 128-pixel square of the cloth picture: the cloth is painted by where each
  // point is, so two pieces sharing a square would have to share one painting
  let suitN = 0;
  const suitCell = () => {
    const i = suitN++, per = SHAPE_CLASSES.suit.size / 128;
    if (i >= per * per) throw new Error("the cloth picture has no square left");
    return { x: (i % per) * 128, y: Math.floor(i / per) * 128, w: 128, h: 128 };
  };

  // ---- the helmet: a hard shell, a framed faceplate and ear pods
  const pods = helmet(sh, L, cfg);
  collar(sh.gear, L, cfg, cell(0));
  // a neck seal: where the donor's neck reaches back past the shell's lower edge, a short dark cowl round it
  // from the top of the back up into the shell, so no skin shows between them
  if (cfg.neckSeal) {
    const np = corners.filter((c) => !cfg.dropTex.includes(c.tex) && c.p[2] > 23.5 && c.p[2] < zCut + 1.5
      && Math.abs(c.p[1]) < 4.5 && c.p[0] < C[0]).map((c) => c.p);
    const backX = Math.min(...np.map((p) => p[0])), frontX = C[0] + 1.0;
    const cx = (backX + frontX) / 2, a = (frontX - backX) / 2 + 0.5;
    const b = Math.max(...np.map((p) => Math.abs(p[1] - C[1]))) + 0.5;
    const z0 = Math.min(...np.map((p) => p[2])) - 0.3, z1 = zCut + 1.2;
    loft(sh.gear, [
      { x: cx, y: C[1], z: z0, a: a + 0.4, b: b + 0.4 },
      { x: cx, y: C[1], z: (z0 + z1) / 2, a, b },
      { x: cx, y: C[1], z: z1, a, b },
    ], loftSides, cell(10), "Bip01 Dorso3");
  }

  // ---- the torso: a loft through the donor's own spine bones
  const bbox = (name) => {
    const pts = onBone(corners, name);
    if (!pts.length) throw new Error(`no corners on ${name}`);
    const mn = [0, 1, 2].map((k) => Math.min(...pts.map((p) => p[k])));
    const mx = [0, 1, 2].map((k) => Math.max(...pts.map((p) => p[k])));
    return { mn, mx };
  };
  const spine = ["Bip01 Bacino", "Bip01 Dorso1", "Bip01 Dorso2", "Bip01 Dorso3"].map((name) => {
    const { mn, mx } = bbox(name);
    return { z: (mn[2] + mx[2]) / 2, x: (mn[0] + mx[0]) / 2, y: (mn[1] + mx[1]) / 2, a: (mx[0] - mn[0]) / 2 + 1.0, b: Math.max(-mn[1], mx[1]) + 1.0 };
  }).sort((p, q) => p.z - q.z);
  const top = bbox("Bip01 Dorso3");
  // the front of each level reaches the chest's front (the bust, for her), so the harness and chest unit
  // sit on the surface; the back of each level stays where the donor's spine puts it
  const levels = [...spine, { ...spine[spine.length - 1], z: top.mx[2] - 1.0 }];
  for (const lv of levels) {
    const gap = front + 0.2 - (lv.x + lv.a);
    if (gap > 0) { lv.a += gap / 2; lv.x += gap / 2; }
  }
  // a donor whose upper-chest bone holds only the middle of the chest gets a top as wide as the shoulders
  // allow (two units in from each shoulder joint), so the top runs straight from the collar out to them
  if (cfg.shoulderFill) {
    const shoY = Math.abs(origin(P, bones, "Bip01 SX Braccio superiore")[1]);
    const shoZ = origin(P, bones, "Bip01 SX Braccio superiore")[2];
    for (const lv of levels) if (lv.z > shoZ - 3) lv.b = Math.max(lv.b, shoY - 2.0);
  }
  // the seat: rings narrowing under the lowest one, so the bottom of the torso is a dome, not a flat lid
  const seat = levels[0];
  levels.unshift(
    { ...seat, z: seat.z - 3.0, a: seat.a * 0.3, b: seat.b * 0.32 },
    { ...seat, z: seat.z - 2.4, a: seat.a * 0.68, b: seat.b * 0.7 },
    { ...seat, z: seat.z - 1.3, a: seat.a * 0.9, b: seat.b * 0.92 },
  );
  loft(sh.suit, levels, loftSides, suitCell(), "Bip01 Dorso2");

  // ---- the legs, arms and boots: a tube on each segment, on the bone that carries it
  for (const side of ["SX", "DX"]) {
    const hip = origin(P, bones, `Bip01 ${side} Coscia`), knee = origin(P, bones, `Bip01 ${side} Polpaccio`);
    const ankle = origin(P, bones, `Bip01 ${side} Piede`);
    const rThigh = radiusAlong(onBone(corners, `Bip01 ${side} Coscia`), hip, knee, 3.4);
    const rShin = radiusAlong(onBone(corners, `Bip01 ${side} Polpaccio`), knee, ankle, 3.0);
    const ext = (a, b, k) => [0, 1, 2].map((i) => a[i] + (b[i] - a[i]) * k);
    tubeOn(sh.suit, [[...ext(hip, knee, -0.08), rThigh], [...ext(hip, knee, 1.08), rThigh]], `Bip01 ${side} Coscia`, suitCell());
    tubeOn(sh.suit, [[...ext(knee, ankle, -0.08), rShin], [...ext(knee, ankle, 1.08), rShin]], `Bip01 ${side} Polpaccio`, suitCell());
    boot(sh.black, onBone(corners, `Bip01 ${side} Piede`), `Bip01 ${side} Piede`, cfg.bootSides ?? tubeSides);
    ball(sh.trim, knee, Math.max(rThigh, rShin) - 0.1, FULL64, `Bip01 ${side} Polpaccio`, cfg.ballSides ?? tubeSides);

    const sho = origin(P, bones, `Bip01 ${side} Braccio superiore`), elb = origin(P, bones, `Bip01 ${side} Avambraccio`);
    const wri = origin(P, bones, `Bip01 ${side} Mano`);
    const rUp = radiusAlong(onBone(corners, `Bip01 ${side} Braccio superiore`), sho, elb, 2.4);
    const rLo = radiusAlong(onBone(corners, `Bip01 ${side} Avambraccio`), elb, wri, 2.1);
    tubeOn(sh.suit, [[...ext(sho, elb, -0.08), rUp], [...ext(sho, elb, 1.08), rUp]], `Bip01 ${side} Braccio superiore`, suitCell());
    // the sleeve ends round the top of the donor's own hand, which sits off the wrist bone's origin: its
    // centre and girth are measured from the hand's points just past the wrist
    const wdir = [0, 1, 2].map((i) => wri[i] - elb[i]);
    const wl = Math.hypot(...wdir), wu = wdir.map((v) => v / wl);
    const along = (p) => (p[0] - wri[0]) * wu[0] + (p[1] - wri[1]) * wu[1] + (p[2] - wri[2]) * wu[2];
    const topOfHand = corners.map((c) => c.p).filter((p) => Math.hypot(p[0] - wri[0], p[1] - wri[1], p[2] - wri[2]) < 5
      && along(p) > -0.3 && along(p) < 1.5);
    const cuffC = topOfHand.length
      ? [0, 1, 2].map((k) => topOfHand.reduce((s, p) => s + p[k], 0) / topOfHand.length)
      : wri;
    const girth = topOfHand.map((p) => {
      const t = along(p), q = [0, 1, 2].map((k) => p[k] - (cuffC[k] + wu[k] * (t - along(cuffC))));
      return Math.hypot(...q);
    });
    const rCuff = Math.max(rLo, (girth.length ? pctile(girth, 0.85) : rLo) + 0.35);
    const cuffEnd = [0, 1, 2].map((k) => cuffC[k] + wu[k] * 0.6);
    tubeOn(sh.suit, [[...ext(elb, wri, -0.08), rLo], [...cuffEnd, rCuff]], `Bip01 ${side} Avambraccio`, suitCell());
    ball(sh.trim, elb, Math.max(rUp, rLo) - 0.1, FULL64, `Bip01 ${side} Avambraccio`, cfg.ballSides ?? tubeSides);
    // a round shoulder over the arm's joint, and a yoke from the top of the back out to it, so the
    // torso's edge and the arm leave no gap at the top of the shoulder
    const sr = rUp + 0.3;
    ball(sh.trim, sho, sr, FULL64, `Bip01 ${side} Braccio superiore`, cfg.capSides ?? loftSides, 4);
    const backX = (top.mn[0] + top.mx[0]) / 2, yokeZ = top.mx[2] - 1.0;
    tubeOn(sh.suit, [[backX, sho[1] * 0.5, yokeZ - 0.5, 2.4], [sho[0], sho[1], sho[2] + 0.4, sr * 0.85]], "Bip01 Dorso3", suitCell());
    console.log(`  ${side} shoulder at (${r1(sho[0])}, ${r1(sho[1])}, ${r1(sho[2])}), cap radius ${r1(sr)}`);
    // a trim band round the cuff
    const b0 = [0, 1, 2].map((k) => cuffC[k] - wu[k] * 0.9), b1 = [0, 1, 2].map((k) => cuffC[k] + wu[k] * 0.7);
    tubeOn(sh.trim, [[...b0, rCuff + 0.3], [...b1, rCuff + 0.3]], `Bip01 ${side} Avambraccio`);
    console.log(`  ${side} cuff at (${r1(cuffC[0])}, ${r1(cuffC[1])}, ${r1(cuffC[2])}) radius ${r1(rCuff)}, from ${topOfHand.length} points`);
  }

  // ---- the harness: a V across the chest, and the buckles where it meets the shoulders
  for (const s of [-1, 1]) {
    tubeOn(sh.black, [
      [front + 0.2, 0, 9.0, 0.32], [front + 0.4, s * 3.1, 16.0, 0.32], [front + 0.4, s * 6.2, 23.0, 0.32],
    ], "Bip01 Dorso2", FULL64, 4);
    if (cfg.lowBuckles !== false) box(sh.gear, [front - 0.1, s > 0 ? 2.6 : -3.8, 14.0], [front + 0.5, s > 0 ? 3.8 : -2.6, 15.4], cell(5), "Bip01 Dorso2");
    box(sh.gear, [front - 0.1, s * 4.8 - 0.9, 21.9], [front + 0.5, s * 4.8 + 0.9, 23.5], cell(5), "Bip01 Dorso3");
  }

  // ---- the breathing unit on the chest, its gauge, and a hose from the mouth down to it
  box(sh.gear, [front - 0.4, -2.6, 8.5], [front + 1.7, 2.6, 12.0], cell(8), "Bip01 Dorso1");
  cylinder(sh.gear, front + 1.7, 0, 9.5, 11.0, 0.9, cell(9), "Bip01 Dorso1", cfg.gaugeSides ?? tubeSides);
  const mouthPhi = Math.acos(clamp((zCut - C[2]) / R, -1, 1)) * 0.95;
  const mouth = [C[0] + R * Math.sin(mouthPhi), C[1], C[2] + R * Math.cos(mouthPhi)];
  // every hose gets its own strip of the hose picture, so its ribs can be painted along it
  const hoses = [];
  const hoseOn = (path, bone) => {
    const i = hoses.length, rows = SHAPE_CLASSES.hose.size / 48;
    if (i >= rows) throw new Error("the hose picture has no strip left");
    hoses.push(path);
    tubeOn(sh.hose, path, bone, { x: 0, y: i * 48, w: SHAPE_CLASSES.hose.size, h: 48 }, cfg.hoseSides ?? tubeSides);
  };
  hoseOn([
    [mouth[0] - 0.2, 0, mouth[2], 0.42], [front + 2.4, 0, 19.5, 0.42], [front + 1.2, 0, 12.4, 0.42],
  ], "Bip01 Dorso2");

  // ---- the life-support pack on the back, two tanks, and the manifold on top
  const tanks = [-1, 1].map((s) => ({ x: back - 5.0, y: s * 3.2, r: 2.4, z0: 7.5, z1: 26.5 }));
  box(sh.gear, [back - 4.6, -4.6, 10.5], [back + 0.6, 4.6, 24.5], cell(1), "Bip01 Dorso2");
  box(sh.gear, [back - 4.2, -1.6, 24.4], [back - 1.2, 1.6, 26.2], cell(2), "Bip01 Dorso3");
  tanks.forEach((t, i) => cylinder(sh.gear, t.x, t.y, t.z0, t.z1, t.r, cell(3 + i), "Bip01 Dorso2", tubeSides, t.r * 0.6));
  // a thick ribbed hose each side from the lower corner of the faceplate, out over the shoulder and down the
  // back into the top of its tank. The piece at the mask rides the head, the rest the upper back; they overlap
  const shT = Math.max(...corners.map((c) => c.p).filter((p) => Math.abs(p[1]) > 4.5 && Math.abs(p[1]) < 7.5 && p[2] < zCut + 2).map((p) => p[2]));
  const hoseZ = Math.max(shT, levels[levels.length - 1].z) + 0.7;
  const phiMaxH = Math.acos(clamp((zCut - C[2]) / R, -1, 1));
  const TH = (cfg.helmet?.TH ?? 1.08) + 0.12, hr = 0.72;
  tanks.forEach((t) => {
    const s = Math.sign(t.y), ph = 0.8 * phiMaxH, rm = R + 0.25;
    const atMask = [C[0] + rm * Math.sin(ph) * Math.cos(TH), C[1] + s * rm * Math.sin(ph) * Math.sin(TH), C[2] + rm * Math.cos(ph)];
    // it hangs in a loop in front of the upper chest, clear of the suit's front, then climbs over the shoulder
    const fx = front + 0.2 + hr + 0.35;
    const loopLow = [fx, s * 4.4, hoseZ - 4.2];
    const p1 = [(atMask[0] + fx) / 2 + 0.3, (atMask[1] + loopLow[1]) / 2, atMask[2] - 1.0];
    hoseOn([[...atMask, hr], [...p1, hr]], "Bip01 Testa");
    hoseOn([
      [...p1, hr], [...loopLow, hr], [C[0] - 0.4, s * 7.0, hoseZ + 0.2, hr],
      ...(cfg.simpleHose ? [] : [[back - 0.6, s * 4.8, hoseZ - 1.4, hr]]), [t.x + 0.6, t.y * 0.9, t.z1 + t.r * 0.5, hr],
    ], "Bip01 Dorso3");
  });

  // ---- one mesh per picture, its corners on their own bones
  const toOf = {};
  for (let p = 1; p <= BONES_PART.length; p++) {
    const bi = bones.indexOf(BONES_PART[p - 1]);
    if (bi < 0) throw new Error(`no bone "${BONES_PART[p - 1]}" on ${cfg.donor}`);
    toOf[p] = { bone: bi, to: K.inverse34(P[bi]) };
  }
  const pictureOf = (cls) => (cls === "gear" ? flat(512, 512, SHAPE_CLASSES.gear.colour)
    : flat(SHAPE_CLASSES[cls].size, SHAPE_CLASSES[cls].size, SHAPE_CLASSES[cls].colour));

  let out = src;
  const order = ["suit", "black", "trim", "hose", "gear", "visor"];
  for (const cls of order) {
    const name = picName(cls);
    const smooth = cls === "gear" && cfg.gearSmooth !== undefined ? cfg.gearSmooth : SHAPE_CLASSES[cls].smooth;
    const tris = sh[cls].tris.map((t) => t.map((c) => ({
      p: c.p, uv: c.uv, bone: toOf[c.part].bone, to: toOf[c.part].to,
    })));
    if (!tris.length) continue;
    const tex = K.indexed(pictureOf(cls), name);
    const where = { bodypart: 0, model: 0 };
    const at = K.readMdl(out).bodyparts[0].models[0].meshes.length;
    const built = K.meshOf(null, tris, tex, toOf[1].bone, smooth);
    out = K.replaceMesh(K.addMesh(out, where), { ...where, mesh: at }, built, tex);
    console.log(`  ${name}: ${tris.length} triangles`);
  }

  const me = K.readMdl(out).bodyparts[0].models[0];
  console.log(`  submodel now ${me.numverts}/2048 vertices, ${me.numnorms}/2048 normals`);
  if (me.numverts > 2048 || me.numnorms > 2048) {
    const texs = K.readMdl(out).textures;
    for (const m of me.meshes) if (m.numtris) console.log(`    ${texs[m.skinref].name}: ${m.numtris} triangles, ${m.numnorms} normals`);
    throw new Error(`${cfg.name} is over a submodel's 2048`);
  }

  // paint: the cloth, the gear picture by its own rule (the pack, collar and buckles), and the visor
  const passes = [
    { fn: suitRule({
      knees: ["SX", "DX"].map((sd) => origin(P, bones, `Bip01 ${sd} Polpaccio`)), elbowZ: origin(P, bones, "Bip01 SX Avambraccio")[2],
      hipZ: origin(P, bones, "Bip01 SX Coscia")[2], shoulderZ: origin(P, bones, "Bip01 SX Braccio superiore")[2], front,
    }), only: [picName("suit")] },
    { fn: gearRule({ C, R, rr, zCut, back, tanks, pods }), only: [picName("gear")] },
    { fn: visorRule(C), only: [picName("visor")] },
    { fn: hoseRule(hoses), only: [picName("hose")] },
  ];
  const painted = K.paint(out, passes, { pose: POSE }).mdl;

  let fin = painted;
  for (const [stem, flags] of Object.entries(FLAGS)) {
    const t = K.textureOf(fin, `${stem}.bmp`);
    fin = K.replaceTexture(fin, `${stem}.bmp`, { ...t, flags });
  }
  fin = texturesLast(K.setModelName(fin, `${cfg.name}.mdl`));

  const dir = join(OUT, cfg.name);
  mkdirSync(dir, { recursive: true });
  writeFileSync(join(dir, `${cfg.name}.mdl`), checked(cfg.name, fin));
  for (const w of K.check(fin, "goldsrc").warnings) {
    if (!/^motion:/.test(w)) console.log(`  warning: ${w}`);
  }
  console.log(`  wrote ${join(dir, `${cfg.name}.mdl`)}`);

  const pics = [
    [`${cfg.name}_4side.png`, lineup([[cfg.name, fin]], { ...POSE, yaws: [0, 90, 180, 270], zoom: 1.6, width: 300, cols: 4 })],
    [`${cfg.name}_head.png`, lineup([[cfg.name, fin]], { ...POSE, yaws: [0, 90, 315], zoom: 3.2, target: C, width: 320, cols: 3 })],
    [`${cfg.name}_run.png`, lineup([[cfg.name, fin]], { ...POSE, seq: 16, frame: 8, yaws: [0, 90], zoom: 1.6, width: 300, cols: 2 })],
    [`${cfg.name}_vs_donor.png`, lineup([["donor", src0], [cfg.name, fin]], { ...POSE, yaws: [0, 90], zoom: 1.6, width: 300, cols: 4 })],
  ];
  for (const [file, img] of pics) {
    writeFileSync(join(dir, file), K.png(img.width, img.height, img.rgba));
    console.log(`  wrote ${join(dir, file)}`);
  }
  return fin;
}

// ---- paint for the gear, visor and lamp ----------------------------------------------------------
function gearRule({ C, R, rr, zCut, back, tanks, pods }) {
  return ({ p, n }) => {
    let c = [0.085, 0.09, 0.095];
    const up = n ? 0.8 + 0.35 * clamp(0.5 + 0.5 * n[2]) : 1;
    for (const t of tanks) {
      if (Math.hypot(p[0] - t.x, p[1] - t.y) < t.r + 0.25 && p[2] > t.z0 - t.r && p[2] < t.z1 + t.r) {
        c = [0.14, 0.14, 0.15];
        if (p[2] < t.z0 + 0.9 || p[2] > t.z1 - 0.9) c = [0.16, 0.16, 0.17];
      }
    }
    if (Math.abs(Math.hypot(p[0] - C[0], p[1] - C[1], p[2] - C[2]) - R) < 0.35) {
      // the shell is a cool graphite with a sheen band round it, not a flat black
      const th = Math.atan2(p[1] - C[1], p[0] - C[0]);
      const sheen = Math.pow(Math.abs(Math.sin(th * 2 + p[2] * 0.35)), 10);
      c = W.mix([0.15, 0.16, 0.18], [0.42, 0.45, 0.5], sheen * 0.6);
    }
    // the ear pods: a lighter drum, its face darker with a bright ring and a black centre
    for (const pd of pods) {
      const d = sub3(p, pd.c), s = dot3(d, pd.axis), rad = Math.hypot(...sub3(d, mul(pd.axis, s)));
      if (s > pd.s0 - 0.1 && rad < pd.r + 0.15) {
        c = [0.22, 0.23, 0.25];
        if (s > pd.s1 - 0.3) {
          c = [0.11, 0.115, 0.125];
          if (Math.abs(rad - pd.r * 0.7) < 0.1) c = [0.34, 0.35, 0.37];
          if (rad < pd.r * 0.45) c = [0.05, 0.05, 0.055];
        }
      }
    }
    if (Math.abs(Math.hypot(p[0] - C[0], p[1] - C[1]) - rr) < 0.55 && Math.abs(p[2] - zCut) < 0.6) c = [0.44, 0.45, 0.47];
    if (p[0] > back - 4.2 && p[0] < back - 1.2 && Math.abs(p[1]) < 1.6 && p[2] > 24.4 && p[2] < 26.3) c = [0.44, 0.45, 0.47];
    if (n && n[0] > 0.2 && Math.abs(Math.abs(p[1]) - 3.2) < 0.6 && p[2] > 14 && p[2] < 15.4) c = [0.16, 0.16, 0.17];
    if (Math.abs(((p[2] - 10.5) % 3.4)) < 0.12) c = W.mix(c, [0.03, 0.03, 0.035], 0.6);
    return W.times(c, up);
  };
}

// The suit's cloth, painted by where each part of it is: charcoal with a blue cast, ribbed bands where it
// bends at the knee and elbow, a darker knee pad, and panel seams down the legs and sleeves.
function suitRule({ knees, elbowZ, hipZ, shoulderZ, front }) {
  // a fine grain on top of the weave: a hash of the point, so it is the same on every pass
  const grain = (p) => {
    const h = Math.sin(p[0] * 127.1 + p[1] * 311.7 + p[2] * 74.7) * 43758.5453;
    return h - Math.floor(h) - 0.5;
  };
  // a cross-hatched weave, 0..1
  const weave = (p) => 0.5 + 0.25 * (Math.sin((p[0] + p[2]) * 14) + Math.sin((p[1] - p[2]) * 14));
  const BASE = [0.2, 0.21, 0.24], PANEL = [0.13, 0.135, 0.16], SEAM = [0.06, 0.065, 0.08];
  const FLAP = [0.25, 0.26, 0.29], STITCH = [0.48, 0.49, 0.52];
  // a dashed line of stitching where `d` (the distance from the line) is small
  const stitch = (d, along) => Math.abs(d) < 0.05 && Math.sin(along * 10) > 0;

  return ({ p, n }) => {
    let c = BASE;
    const ay = Math.abs(p[1]);
    const arm = ay > 7.5 && p[2] > -2;
    const leg = !arm && p[2] < hipZ;
    const torso = !arm && !leg;

    if (torso) {
      // darker side panels, a seam where they meet the front, stitched beside it
      if (ay > 4.2) c = PANEL;
      if (Math.abs(ay - 4.2) < 0.09) c = SEAM;
      if (stitch(ay - 3.92, p[2]) || stitch(ay - 4.48, p[2])) c = STITCH;
      // the pressure layer quilted in bands across the front
      if (ay < 4.2 && p[2] > hipZ + 1.5 && p[2] < shoulderZ - 2.5 && Math.abs(((p[2] - hipZ) % 2.4) - 1.2) > 1.12) c = SEAM;
      // a darker yoke over the shoulders
      if (p[2] > shoulderZ + 0.6) c = PANEL;
      if (Math.abs(p[2] - shoulderZ - 0.6) < 0.08) c = SEAM;
      // the chest pockets: a lighter flap, stitched round its edge
      const cy = ay - 4.6;
      if (p[0] > front - 0.9 && p[2] > 14.6 && p[2] < 19.6 && Math.abs(cy) < 2.1) {
        c = W.mix(c, FLAP, 0.6);
        const edge = Math.min(2.1 - Math.abs(cy), 19.6 - p[2], p[2] - 14.6);
        if (edge < 0.16 && Math.sin((p[1] + p[2]) * 10) > 0) c = STITCH;
        if (Math.abs(p[2] - 18.2) < 0.07) c = SEAM;
      }
    }

    if (arm) {
      // shoulder and elbow pads, the elbow ribbed
      if (p[2] > shoulderZ - 3.0) c = PANEL;
      if (Math.abs(p[2] - shoulderZ + 3.0) < 0.08) c = SEAM;
      if (Math.abs(p[2] - elbowZ) < 2.0) {
        c = PANEL;
        if (Math.sin(p[2] * 8) > 0.7) c = W.mix(c, SEAM, 0.6);
      }
      if (Math.abs(Math.abs(p[2] - elbowZ) - 2.0) < 0.08) c = SEAM;
    }

    if (leg) {
      // a darker panel down the outside of each leg, by place (not by the facing, which steps on a tube)
      if (ay > 6.0) c = PANEL;
      if (Math.abs(ay - 6.0) < 0.08) c = SEAM;
      // a ribbed knee band all the way round each leg, stitched at its edges
      const knee = Math.abs(p[1] - knees[0][1]) < Math.abs(p[1] - knees[1][1]) ? knees[0] : knees[1];
      const dk = Math.abs(p[2] - knee[2]);
      if (dk < 2.2) {
        c = PANEL;
        if (Math.sin(p[2] * 7) > 0.65) c = W.mix(c, SEAM, 0.6);
        if (stitch(dk - 2.05, p[1])) c = STITCH;
      }
      // the cargo pockets down the thighs
      for (const s of [-1, 1]) {
        const py = p[1] - s * 4.6;
        if (p[0] > 2.8 && p[2] > -9.2 && p[2] < -3.6 && Math.abs(py) < 2.2) {
          c = W.mix(c, FLAP, 0.5);
          const edge = Math.min(2.2 - Math.abs(py), p[2] + 9.2, -3.6 - p[2]);
          if (edge < 0.16 && Math.sin((p[1] + p[2]) * 10) > 0) c = STITCH;
          if (Math.abs(p[2] + 4.8) < 0.07) c = SEAM;
        }
      }
    }

    // the cloth itself: weave and grain, then the light, caught on top and falling off underneath
    c = W.times(c, 0.92 + 0.12 * weave(p) + grain(p) * 0.05);
    const up = n ? 0.72 + 0.5 * clamp(0.5 + 0.5 * n[2]) : 1;
    return W.times(c, up);
  };
}

// The hoses: dark rubber, ribbed along their length. A point's place along its hose is read off the nearest
// segment of the nearest hose.
function hoseRule(hoses) {
  return ({ p, n }) => {
    let best = Infinity, along = 0;
    for (const path of hoses) {
      let run = 0;
      for (let i = 0; i + 1 < path.length; i++) {
        const a = path[i].slice(0, 3), b = path[i + 1].slice(0, 3), ab = sub3(b, a), l = Math.hypot(...ab);
        const t = clamp(dot3(sub3(p, a), ab) / (l * l || 1));
        const d = Math.hypot(...sub3(p, add(a, mul(ab, t))));
        if (d < best) { best = d; along = run + t * l; }
        run += l;
      }
    }
    const f = (along * 2.6) % 1;
    let c = [0.22, 0.22, 0.235];
    if (f < 0.32) c = [0.07, 0.07, 0.075];
    else if (f < 0.45) c = [0.36, 0.36, 0.38];
    const up = n ? 0.75 + 0.45 * clamp(0.5 + 0.5 * n[2]) : 1;
    return W.times(c, up);
  };
}

function visorRule(C) {
  return ({ p }) => {
    const th = Math.atan2(p[1] - C[1], p[0] - C[0]);
    const glint = Math.pow(Math.abs(Math.sin(2 * th + p[2] * 0.45)), 60) * 0.55;
    return W.mix([0.012, 0.016, 0.02], [0.8, 0.85, 0.9], glint);
  };
}

const want = process.argv.slice(2);
const keys = want.length ? want : Object.keys(SUITS);
for (const key of keys) {
  if (!SUITS[key]) throw new Error(`no suit "${key}": use male, male2, female or bfemale`);
  try {
    build(key);
  } catch (e) {
    console.log(`  ${SUITS[key].name}: FAILED -- ${e.stack}`);
  }
}
