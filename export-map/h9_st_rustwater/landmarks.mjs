// Rustwater's landmarks, as brushes: what each zone's ruin LOOKS like (plan.mjs says where it is and how big). Nothing here needs SMAK:
// every part is a list of corners (a convex solid: build.mjs makes it a brush with S.solid) and its texture, so the AI's nets (nets.mjs),
// the checks (check.mjs) and the pictures (zones.mjs) read the same footprints as the compile.
//   design()       { parts: [{ pts, tex, what }], lights: [{ at, color, brightness, style, spot }], footprints: [{ poly, what }] } (made once)
//   blockedAt(x, y, margin, { over })   whether a body standing at (x, y) is inside a ruin's footprint (margin: more room round it;
//                  over: a part a body walks over, the rail beds, is no footprint for a walk that crosses it)
// A part is in the way (a footprint) where its corners come within 64 of the ground: its corners there, seen from above. Parts that
// stand higher (a gantry's bridge, the conveyor, the cooling towers' shells over their legs) are walked under.
// The textures are the map's own (textures.mjs): concrete, firebrick, plate, sheet, iron, hazard paint, the furnace's glow and the lamps.
import * as P from "./plan.mjs";

const G = (x, y) => P.ground(x, y);
/** The lowest and highest ground round a point (r out, 16 ways). */
const lowAt = (x, y, r = 0) => { let z = G(x, y); for (let k = 0; k < 16; k++) z = Math.min(z, G(x + r * Math.cos((k * Math.PI) / 8), y + r * Math.sin((k * Math.PI) / 8))); return z; };
const highAt = (x, y, r = 0) => { let z = G(x, y); for (let k = 0; k < 16; k++) z = Math.max(z, G(x + r * Math.cos((k * Math.PI) / 8), y + r * Math.sin((k * Math.PI) / 8))); return z; };
const rad = (d) => (d * Math.PI) / 180;
const sub = (a, b) => a.map((v, k) => v - b[k]), add = (a, b) => a.map((v, k) => v + b[k]), mul = (a, s) => a.map((v) => v * s);
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit = (a) => { const l = Math.hypot(...a) || 1; return a.map((v) => v / l); };
const lerp = (a, b, t) => a + (b - a) * t;
const mirror = ([x, y]) => [-x, -y];

/** The textures and their scales (units a texel). */
const SCALE = { st_conc: 2, st_brick: 1, st_steel: 1, st_corr: 1, st_iron: 1, st_hazard: 1, st_glow: 1, st_lamp: 0.5, st_lampred: 0.5, st_sleeper: 0.5, st_pad: 2, st_ballast: 1 };
const T = (name, more = {}) => ({ name, scale: SCALE[name] ?? 1, align: "auto", ...more });
const CONC = T("st_conc"), BRICK = T("st_brick"), STEEL = T("st_steel"), CORR = T("st_corr"), IRON = T("st_iron"), HAZARD = T("st_hazard"), GLOW = T("st_glow"), LAMP = T("st_lamp"), LAMPRED = T("st_lampred");
/** Texture lights (info_texlights): the faces that wear these shine. */
export const TEXLIGHTS = { st_glow: [255, 130, 48, 900], st_lamp: [255, 226, 180, 1400], st_lampred: [255, 50, 36, 700] };

let made = null;
/** Everything, made once. */
export function design() {
  if (made) return made;
  const parts = [], lights = [];
  let what = "";
  let walk = false; // parts a body steps onto and over (the rail beds), not in its way
  let noclip = false; // parts nothing collides with (the rails: build.mjs puts them in a func_detail of zhlt_noclip)
  const put = (pts, tex) => { parts.push({ pts: pts.map((p) => [...p]), tex, what, walk, noclip }); }; // corners as worked out (not rounded: a thin strut's faces stay flat)
  const light = (at, color, brightness, more = {}) => lights.push({ at: at.map(Math.round), color, brightness, what, ...more });

  // ---- the shapes ----------------------------------------------------------------------------------------------------------------------
  const ring = ([x, y], r, n, z, turn = 0) => Array.from({ length: n }, (_, k) => [x + r * Math.cos(rad(turn) + (2 * Math.PI * k) / n), y + r * Math.sin(rad(turn) + (2 * Math.PI * k) / n), z]);
  const boxA = (x0, y0, z0, x1, y1, z1, tex) => put([[x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0], [x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], tex);
  /** A box turned `yaw` about c: len along, wid across, z0..z1; `at` [along, across] moves it in its own frame. */
  const obox = (c, yaw, len, wid, z0, z1, tex, at = [0, 0]) => {
    const u = [Math.cos(rad(yaw)), Math.sin(rad(yaw))], v = [-u[1], u[0]], o = [c[0] + u[0] * at[0] + v[0] * at[1], c[1] + u[1] * at[0] + v[1] * at[1]];
    const q = [[1, 1], [-1, 1], [-1, -1], [1, -1]].map(([i, j]) => [o[0] + (u[0] * len * i) / 2 + (v[0] * wid * j) / 2, o[1] + (u[1] * len * i) / 2 + (v[1] * wid * j) / 2]);
    put([...q.map(([x, y]) => [x, y, z0]), ...q.map(([x, y]) => [x, y, z1])], tex);
  };
  /** A point in a frame turned `yaw` about c. */
  const local = (c, yaw, a, b) => { const u = [Math.cos(rad(yaw)), Math.sin(rad(yaw))]; return [c[0] + u[0] * a - u[1] * b, c[1] + u[1] * a + u[0] * b]; };
  const frustum = (c, r0, r1, z0, z1, tex, n = 16, turn = 0) => put([...ring(c, r0, n, z0, turn), ...ring(c, r1, n, z1, turn)], tex);
  /** A square-section beam from a to b (3D), w across, h deep. */
  const strut = (a, b, w, tex, h = w) => {
    const d = unit(sub(b, a)), up = Math.abs(d[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1], s1 = mul(unit(cross(d, up)), w / 2), s2 = mul(unit(cross(d, s1)), h / 2);
    put([a, b].flatMap((p) => [add(add(p, s1), s2), add(sub(p, s1), s2), sub(sub(p, s1), s2), sub(add(p, s1), s2)]), tex);
  };
  /** A round pipe from a to b (3D), radius r, n sides. */
  const tube = (a, b, r, tex, n = 8) => {
    const d = unit(sub(b, a)), up = Math.abs(d[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1], s1 = unit(cross(d, up)), s2 = unit(cross(d, s1));
    const rim = (p) => Array.from({ length: n }, (_, k) => add(p, add(mul(s1, r * Math.cos((2 * Math.PI * k) / n)), mul(s2, r * Math.sin((2 * Math.PI * k) / n)))));
    put([...rim(a), ...rim(b)], tex);
  };
  /** One piece k of n of a round shell (a hollow frustum): thick at its foot r0 (z0) and its top r1 (z1). */
  const shellPiece = (c, k, n, r0, r1, z0, z1, thick, tex, turn = 0, z1b = z1) => {
    const a0 = rad(turn) + (2 * Math.PI * k) / n, a1 = rad(turn) + (2 * Math.PI * (k + 1)) / n;
    const p = (r, a, z) => [c[0] + r * Math.cos(a), c[1] + r * Math.sin(a), z];
    put([p(r0, a0, z0), p(r0, a1, z0), p(r0 - thick, a1, z0), p(r0 - thick, a0, z0), p(r1, a0, z1), p(r1, a1, z1b), p(r1 - thick, a1, z1b), p(r1 - thick, a0, z1)], tex);
  };
  /** A wall from a to b (plan), thick, z0..z1, with gaps [from, to] along it (units from a) cut out between gz0 and gz1. */
  const wall = (a, b, thick, z0, z1, tex, gaps = []) => {
    const l = Math.hypot(b[0] - a[0], b[1] - a[1]), yaw = (Math.atan2(b[1] - a[1], b[0] - a[0]) * 180) / Math.PI, mid = (s, e) => local(a, yaw, (s + e) / 2, 0);
    let at = 0;
    for (const g of [...gaps].sort((p, q) => p[0] - q[0])) {
      const [s, e, gz0 = z0, gz1 = z1] = g;
      if (s > at) obox(mid(at, s), yaw, s - at, thick, z0, z1, tex);
      if (gz0 > z0) obox(mid(s, e), yaw, e - s, thick, z0, gz0, tex);
      if (gz1 < z1) obox(mid(s, e), yaw, e - s, thick, gz1, z1, tex);
      at = e;
    }
    if (at < l) obox(mid(at, l), yaw, l - at, thick, z0, z1, tex);
  };
  /** A lattice tower: four legs (square, `base` across at the foot, `top` at the head), braced in `panels`. */
  const lattice = (c, yaw, base, top, z0, z1, panels, tex, w = 14) => {
    const corner = (i, f) => { const s = lerp(base, top, f) / 2, [x, y] = local(c, yaw, [1, -1, -1, 1][i] * s, [1, 1, -1, -1][i] * s); return [x, y, lerp(z0, z1, f)]; };
    for (let i = 0; i < 4; i++) strut(corner(i, 0), corner(i, 1), w, tex);
    for (let p = 1; p <= panels; p++) for (let i = 0; i < 4; i++) {
      const f0 = (p - 1) / panels, f1 = p / panels, j = (i + 1) % 4;
      strut(corner(i, f1), corner(j, f1), w * 0.7, tex);
      strut(p % 2 ? corner(i, f0) : corner(j, f0), p % 2 ? corner(j, f1) : corner(i, f1), w * 0.6, tex);
    }
  };
  /** A truss from a to b (3D, level or not): two chords `deep` apart up and down, `wide` apart across, posts and diagonals every `bay`. */
  const truss = (a, b, deep, wide, bay, tex, w = 12) => {
    const l = Math.hypot(b[0] - a[0], b[1] - a[1]), n = Math.max(1, Math.round(l / bay)), d = unit([b[0] - a[0], b[1] - a[1], 0]), s = [-d[1] * (wide / 2), d[0] * (wide / 2), 0], up = [0, 0, deep];
    const at = (f) => [lerp(a[0], b[0], f), lerp(a[1], b[1], f), lerp(a[2], b[2], f)];
    for (const side of [s, mul(s, -1)]) {
      strut(add(a, side), add(b, side), w, tex); strut(add(add(a, side), up), add(add(b, side), up), w, tex);
      for (let k = 0; k <= n; k++) {
        const p = add(at(k / n), side);
        strut(p, add(p, up), w * 0.7, tex);
        if (k < n) { const q = add(at((k + 1) / n), side); strut(k % 2 ? p : add(p, up), k % 2 ? add(q, up) : q, w * 0.6, tex); }
      }
    }
    for (let k = 0; k <= n; k += 2) { const p = at(k / n); strut(add(add(p, s), up), add(sub(p, s), up), w * 0.6, tex); }
  };

  // ---- Furnace Nine (E): the two stacks, the blast halls with their furnaces' last glow, the ladle gantries over the ford ---------------
  const F = P.LANDMARKS.find((l) => l.id === "furnace9").parts;
  for (let h = 0; h < 2; h++) {
    what = "furnace9";
    const turn = h ? 180 : 0, [sx, sy] = F.stacks[h], zs = lowAt(sx, sy, 230) - 24;
    // a stack: an octagonal plinth, the shaft in three tapering lifts with iron bands, its top broken (the crown lies at fallen_stack)
    frustum([sx, sy], 236, 222, zs, zs + 150, CONC, 8, 22.5);
    boxA(sx - 60, sy - 236, zs + 20, sx + 60, sy - 200, zs + 132, T("st_steel")); // the flue's iron door
    const lifts = [[156, 0, 136, 520], [136, 520, 120, 1000], [120, 1000, 108, 1320]];
    for (const [r0, z0, r1, z1] of lifts) { frustum([sx, sy], r0, r1, zs + 150 + z0, zs + 150 + z1, BRICK, 16); frustum([sx, sy], r1 + 12, r1 + 12, zs + 150 + z1 - 12, zs + 150 + z1 + 12, IRON, 16); }
    for (let k = 0; k < 16; k++) { const top = 1350 + [180, 150, 90, 30, 0, 0, 40, 110, 200, 260, 230, 170, 120, 60, 20, 90][(k + h * 5) % 16]; shellPiece([sx, sy], k, 16, 108, 100, zs + 1470, zs + 150 + top, 22, BRICK); }
    light([sx, sy, zs + 1620], [255, 120, 60], 260, { style: 6 }); // embers in the stack's broken head

    // a blast hall: brick to the sills, concrete over, tall window bays, doors on the west and south, the north-east corner blown out
    const [hx, hy] = F.halls[h], hw = 230, zh = lowAt(hx, hy, 320) - 16, top = zh + 470, sill = zh + 170, head = zh + 380, wt = 32;
    const mx = (x, y) => (h ? [2 * hx - (x - hx) * 1, 2 * hy - (y - hy) * 1] : [x, y]); // the far hall is the same turned half round about its own middle
    const W = (a, b, gaps, z1 = top) => { const p = mx(...a), q = mx(...b); wall(p, q, wt, zh, z1, BRICK, gaps); };
    const bays = (l) => Array.from({ length: Math.floor((l - 80) / 110) }, (_, k) => [60 + k * 110, 60 + k * 110 + 56, sill, head]);
    W([hx - hw, hy - hw], [hx + hw, hy - hw], [...bays(2 * hw).filter((g) => g[0] < 150 || g[0] > 300), [190, 290, zh, zh + 220]]);       // south: a door
    W([hx - hw, hy + hw], [hx - hw, hy - hw], [...bays(2 * hw).filter((g) => g[0] < 150 || g[0] > 300), [190, 290, zh, zh + 220]]);       // west: a door
    W([hx + hw, hy - hw], [hx + hw, hy + hw - 150], bays(2 * hw - 150));                                                                    // east, broken short of the corner
    W([hx + hw - 170, hy + hw], [hx - hw, hy + hw], bays(2 * hw - 170).map((g) => [g[0], g[1], sill, head]));                               // north, broken short of the corner
    { const p = mx(hx + hw, hy + hw - 150), q = mx(hx + hw - 170, hy + hw); obox(p, 0, 40, 40, zh, zh + 120, BRICK); obox(q, 0, 40, 40, zh, zh + 90, BRICK); } // the stumps at the blown corner
    for (const f of [0.25, 0.5, 0.75]) { const a = mx(hx - hw, lerp(hy - hw, hy + hw, f)), b = mx(hx + hw - (f > 0.6 ? 170 : 0), lerp(hy - hw, hy + hw, f)); const drop = f === 0.75 ? -260 : 0; strut([a[0], a[1], top + 8], [b[0], b[1], top + 8 + drop], 20, IRON, 28); } // roof trusses, one fallen in
    // inside: the furnace's stump, its tap hole and the trough of slag still glowing; a lamp of embers over it
    const fc = mx(hx - 40, hy - 40);
    frustum(fc, 112, 96, zh, zh + 300, BRICK, 12); frustum(fc, 120, 120, zh + 120, zh + 150, IRON, 12); frustum(fc, 100, 60, zh + 300, zh + 360, STEEL, 12);
    { const tr = mx(hx + 90, hy + 60), dir = h ? 225 : 45; obox(tr, dir, 200, 72, zh, highAt(...tr, 130) + 14, { top: GLOW, sides: CONC, bottom: CONC }, [-30, 0]); }
    light([...mx(hx + 60, hy + 30), zh + 90], [255, 120, 40], 420, { style: 3 });
    light([...fc, zh + 380], [255, 140, 70], 220);
    // the ladle gantry over the ford beside the Foundry Road: a lattice tower on each bank, a truss across, the ladle hung from its trolley
    const [g0, g1] = F.gantry.map((p) => (h ? mirror(p) : p)), gx = g0[0], z0 = lowAt(gx, g0[1], 60) - 16, z1 = lowAt(gx, g1[1], 60) - 16, zt = Math.max(z0, z1) + 600;
    for (const [y, z] of [[g0[1], z0], [g1[1], z1]]) { lattice([gx, y], 0, 112, 80, z, zt, 5, IRON); boxA(gx - 64, y - 64, zt, gx + 64, y + 64, zt + 16, STEEL); boxA(gx - 20, y - 20, zt + 16, gx + 20, y + 20, zt + 40, LAMP); light([gx, y, zt - 20], [255, 214, 160], 300, { style: 10 }); }
    truss([gx, g0[1], zt + 16], [gx, g1[1], zt + 16], 96, 96, 140, IRON);
    const ty = lerp(g0[1], g1[1], 0.42); boxA(gx - 70, ty - 60, zt - 20, gx + 70, ty + 60, zt + 20, HAZARD);
    strut([gx - 30, ty, zt - 20], [gx - 30, ty, zt - 220], 6, IRON); strut([gx + 30, ty, zt - 20], [gx + 30, ty, zt - 220], 6, IRON);
    frustum([gx, ty], 64, 96, zt - 330, zt - 210, STEEL, 12); // the ladle, its last pour still in it
    boxA(gx - 56, ty - 56, zt - 216, gx + 56, ty + 56, zt - 210, GLOW);
    light([gx, ty, zt - 180], [255, 130, 50], 260, { style: 3 });
  }

  // ---- Cooling Towers (C): two hyperbolic shells on their raking legs, the nearer burst open on its south side ----------------------------
  what = "coolers";
  const C = P.LANDMARKS.find((l) => l.id === "coolers").parts.towers;
  C.forEach(([x, y, R], ti) => {
    const n = 20, H = Math.round(R * 3), legs = 104, zb = highAt(x, y, R) + legs, burst = ti === 0;
    const rAt = (f) => R * (1 - 0.38 * Math.sin((Math.PI / 2) * Math.min(1, f / 0.78))) + (f > 0.78 ? R * 0.08 * ((f - 0.78) / 0.22) ** 1.5 : 0);
    const lifts = [0, 0.2, 0.42, 0.62, 0.8, 1];
    for (let k = 0; k < n; k++) {
      const a = (2 * Math.PI * (k + 0.5)) / n, inBreach = burst && a > rad(198) && a < rad(305); // the breach, where the shell's pieces lie
      const ragged = burst ? [0.62, 0.8, 1, 0.92, 0.7, 0.85, 1, 0.95, 0.88, 1, 0.97, 0.9, 1, 0.94, 0.8, 0.66, 0.5, 0.42, 0.55, 0.6][k] : 1;
      for (let L = 0; L + 1 < lifts.length; L++) {
        let f0 = lifts[L], f1 = Math.min(lifts[L + 1], ragged);
        if (inBreach && f1 > 0.2) f1 = Math.min(f1, [0.2, 0.34, 0.2, 0.12, 0.2][k % 5]);
        if (f1 <= f0 + 0.01) break;
        const jag = burst && f1 < lifts[L + 1] ? (k % 2 ? 0.04 : -0.03) : 0;
        shellPiece([x, y], k, n, rAt(f0), rAt(f1), zb + f0 * H, zb + f1 * H, 26, CONC, 0, zb + (f1 + jag) * H);
      }
      // the raking legs, two to each piece of shell, crossing
      const p = (f, r) => [x + r * Math.cos(f), y + r * Math.sin(f)];
      for (const s of [-1, 1]) { const [ax, ay] = p(a - (s * Math.PI) / n, R - 13), [bx, by] = p(a + (s * Math.PI) / (2 * n), R - 13); strut([ax, ay, G(ax, ay) - 16], [bx, by, zb + 8], 18, CONC); }
    }
    for (let k = 0; k < n; k++) if (!(burst && (2 * Math.PI * (k + 0.5)) / n > rad(214) && (2 * Math.PI * (k + 0.5)) / n < rad(290))) shellPiece([x, y], k, n, R + 8, R + 8, zb - 12, zb + 4, 40, CONC); // the ring beam the shell stands on
    light([x, y, zb + H * 0.3], [255, 180, 120], 160);
  });

  // ---- Relay Mast (G): a triangular lattice mast broken at 780, its guys, a blockhouse with an aviation lamp still blinking ----------------
  what = "relaymast";
  { const R = P.LANDMARKS.find((l) => l.id === "relaymast").parts, [mx, my] = R.mast, z0 = lowAt(mx, my, 140) - 16, Hm = 780;
    const leg = (i, f) => { const r = lerp(128, 70, f), a = rad(90 + i * 120 + 20); return [mx + r * Math.cos(a), my + r * Math.sin(a), z0 + 40 + f * Hm]; };
    for (let i = 0; i < 3; i++) { const [x, y] = leg(i, 0); boxA(x - 30, y - 30, lowAt(x, y, 30) - 24, x + 30, y + 30, z0 + 40, CONC); }
    const panels = 8;
    for (let i = 0; i < 3; i++) strut(leg(i, 0), leg(i, i === 1 ? 0.88 : 1), 14, IRON);
    for (let p = 1; p <= panels; p++) for (let i = 0; i < 3; i++) {
      const f0 = (p - 1) / panels, f1 = p / panels, j = (i + 1) % 3;
      if (p === panels && i !== 0) continue; // the head is torn: one face's last bay is left
      strut(leg(i, f1), leg(j, f1), 9, IRON); strut(p % 2 ? leg(i, f0) : leg(j, f0), p % 2 ? leg(j, f1) : leg(i, f1), 8, IRON);
    }
    // the torn head: a leg bent over towards where the top fell
    strut(leg(0, 1), [mx - 120, my + 120, z0 + 40 + Hm + 90], 12, IRON); strut(leg(2, 1), [mx - 60, my + 150, z0 + 40 + Hm + 40], 12, IRON);
    // a platform two thirds up, its dish fallen to hang by one corner
    const zp = z0 + 40 + Hm * 0.55; put([...[0, 1, 2].map((i) => { const q = leg(i, 0.55); return [mx + (q[0] - mx) * 1.5, my + (q[1] - my) * 1.5, zp - 8]; }), ...[0, 1, 2].map((i) => { const q = leg(i, 0.55); return [mx + (q[0] - mx) * 1.5, my + (q[1] - my) * 1.5, zp]; })], STEEL);
    { const dc = [mx + 120, my - 40, zp - 70]; const rim = Array.from({ length: 10 }, (_, k) => { const a = (2 * Math.PI * k) / 10; return [dc[0] + 20 * Math.cos(a), dc[1] + 70 * Math.sin(a) * 0.9, dc[2] + 70 * Math.sin(a) * 0.4 + 70 * Math.cos(a) * 0.1]; }); put([...rim, [dc[0] + 40, dc[1], dc[2]]], STEEL); }
    // the guys: three cables from 520 up to their anchors, one snapped and lying slack
    for (let i = 0; i < 3; i++) {
      const a = rad([165, 285, 45][i]), ax = mx + 760 * Math.cos(a), ay = my + 760 * Math.sin(a), az = lowAt(ax, ay, 48) - 16;
      boxA(ax - 44, ay - 44, az, ax + 44, ay + 44, az + 64, CONC);
      const top = leg([1, 2, 0][i], 0.66);
      if (i === 1) strut([ax, ay, az + 60], [lerp(ax, mx, 0.45), lerp(ay, my, 0.45), G(lerp(ax, mx, 0.45), lerp(ay, my, 0.45)) + 4], 4, IRON);
      else strut([ax, ay, az + 60], top, 4, IRON);
    }
    // the blockhouse: concrete, slit windows, a steel door, its west wall blown out (the slabs of fallen_mast), a lamp over the door
    const [bx, by] = R.blockhouse, zb = lowAt(bx, by, 220) - 16, bw = 180, bd = 130, bh = 170, yaw = R.blockhouseYaw;
    const c = (a, b) => local([bx, by], yaw, a, b);
    wall(c(-bw, -bd), c(bw, -bd), 40, zb, zb + bh, CONC, [[60, 140, zb + 100, zb + 124], [220, 300, zb + 100, zb + 124]]);
    wall(c(bw, -bd), c(bw, bd), 40, zb, zb + bh, CONC, [[90, 170, zb, zb + 112]]);
    wall(c(bw, bd), c(-bw, bd), 40, zb, zb + bh, CONC, [[60, 140, zb + 100, zb + 124], [220, 300, zb + 100, zb + 124]]);
    wall(c(-bw, bd), c(-bw, -bd), 40, zb, zb + 70, CONC); // the west wall, blown down to its footing
    obox(c(40, 0), yaw, 2 * bw - 80 + 40, 2 * bd + 40, zb + bh, zb + bh + 24, CONC); // the roof, its west end fallen in
    strut([...c(-bw + 30, -bd), zb + bh + 12], [...c(-bw - 40, -bd + 40), zb + 20], 40, CONC, 24);
    obox(c(bw + 30, 0), yaw, 12, 80, zb + 120, zb + 150, HAZARD);
    { const q = c(bw + 24, 0); boxA(q[0] - 10, q[1] - 10, zb + 156, q[0] + 10, q[1] + 10, zb + 168, LAMP); light([q[0], q[1], zb + 140], [255, 200, 140], 220, { style: 10 }); }
    { const q = leg(0, 0.55); boxA(q[0] - 10, q[1] - 10, zp + 4, q[0] + 10, q[1] + 10, zp + 22, LAMPRED); light([q[0], q[1], zp + 40], [255, 40, 30], 260, { style: 4 }); }
  }

  // ---- Pumpworks (D): the pump house (brick, a gable roof half gone), its two tanks (one torn open), the pipe bridge between ------------
  what = "pumpworks";
  { const D = P.LANDMARKS.find((l) => l.id === "pumpworks").parts, [hx, hy] = D.house, yaw = D.houseYaw, hl = 200, hd = 140, zh = lowAt(hx, hy, 250) - 16, eave = zh + 300, ridge = eave + 110;
    const c = (a, b) => local([hx, hy], yaw, a, b), wt = 32;
    const windows = (l) => Array.from({ length: Math.floor(l / 100) - 1 }, (_, k) => [70 + k * 100, 70 + k * 100 + 44, zh + 120, zh + 250]);
    wall(c(-hl, -hd), c(hl, -hd), wt, zh, eave, BRICK, [...windows(2 * hl).filter((g) => g[0] < 160 || g[0] > 260), [170, 250, zh, zh + 200]]);
    wall(c(hl, hd), c(-hl, hd), wt, zh, eave, BRICK, windows(2 * hl));
    for (const s of [-1, 1]) { // the gable ends: a wall to the eaves, then the gable in two halves (a brush is convex)
      const a = c(s * hl, -hd), b = c(s * hl, hd);
      wall(a, b, wt, zh, eave, BRICK, s > 0 ? [[100, 180, zh, zh + 200]] : [[60, 100, zh + 120, zh + 250], [180, 220, zh + 120, zh + 250]]);
      for (const half of [-1, 1]) { const q0 = c(s * hl - wt / 2, half * hd), q1 = c(s * hl + wt / 2, half * hd), r0 = c(s * hl - wt / 2, 0), r1 = c(s * hl + wt / 2, 0); put([[...q0, eave], [...q1, eave], [...r1, eave], [...r0, eave], [...r0, ridge], [...r1, ridge]], BRICK); }
    }
    // the roof: corrugated sheet on its trusses, the north slope gone but for its purlins
    for (let k = 0; k <= 4; k++) { const a = -hl + (2 * hl * k) / 4; strut([...c(a, -hd), eave], [...c(a, 0), ridge], 10, IRON); strut([...c(a, hd), eave], [...c(a, 0), ridge], 10, IRON); strut([...c(a, -hd), eave], [...c(a, hd), eave], 8, IRON); }
    put([[...c(-hl - 16, -hd - 24), eave - 8], [...c(hl + 16, -hd - 24), eave - 8], [...c(hl + 16, 0), ridge], [...c(-hl - 16, 0), ridge], [...c(-hl - 16, -hd - 24), eave], [...c(hl + 16, -hd - 24), eave], [...c(hl + 16, 0), ridge + 8], [...c(-hl - 16, 0), ridge + 8]], CORR);
    for (const f of [0.3, 0.7]) strut([...c(-hl, lerp(hd, 0, f)), lerp(eave, ridge, f) + 6], [...c(hl, lerp(hd, 0, f)), lerp(eave, ridge, f) + 6], 10, IRON);
    // the pumps inside: two casings on their plinths, the risers out through the north wall
    for (const s of [-1, 1]) { const q = c(s * 90, 30); boxA(q[0] - 60, q[1] - 60, zh, q[0] + 60, q[1] + 60, zh + 40, CONC); frustum(q, 50, 50, zh + 40, zh + 150, STEEL, 10); frustum(q, 30, 20, zh + 150, zh + 200, IRON, 8); tube([...q, zh + 110], [...c(s * 90, hd + 80), zh + 110], 22, IRON); }
    light([...c(0, 0), zh + 220], [255, 190, 130], 200);
    { const q = c(210, -hd - 30); strut([...c(210, -hd), zh + 222], [...q, zh + 222], 6, IRON); boxA(q[0] - 10, q[1] - 10, zh + 214, q[0] + 10, q[1] + 10, zh + 228, LAMP); light([q[0], q[1], zh + 200], [255, 210, 160], 240, { style: 10 }); }
    // the tanks: riveted plate, banded, a cone roof; the second torn open, its roof fallen in
    D.tanks.forEach(([tx, ty, tr], k) => {
      const zt = lowAt(tx, ty, tr) - 16, ht = 300 + (k ? 0 : 40), n = 18;
      frustum([tx, ty], tr + 24, tr + 24, zt, zt + 24, CONC, n);
      if (k === 0) {
        frustum([tx, ty], tr, tr, zt + 24, zt + ht, STEEL, n); frustum([tx, ty], tr + 2, 40, zt + ht, zt + ht + 70, STEEL, n);
        for (const f of [0.33, 0.66]) frustum([tx, ty], tr + 8, tr + 8, zt + ht * f, zt + ht * f + 14, IRON, n);
        for (const s of [-1, 1]) strut([tx + (tr + 14) * Math.cos(rad(200)) + s * 16 * Math.sin(rad(200)), ty + (tr + 14) * Math.sin(rad(200)) - s * 16 * Math.cos(rad(200)), zt + 24], [tx + (tr + 14) * Math.cos(rad(200)) + s * 16 * Math.sin(rad(200)), ty + (tr + 14) * Math.sin(rad(200)) - s * 16 * Math.cos(rad(200)), zt + ht + 20], 4, IRON);
        boxA(tx - 30, ty - 30, zt + ht + 70, tx + 30, ty + 30, zt + ht + 84, HAZARD);
      } else {
        const tops = [1, 0.96, 0.9, 0.7, 0.42, 0.2, 0.12, 0.3, 0.65, 0.88, 1, 1, 0.97, 1, 0.94, 1, 1, 0.98];
        for (let s = 0; s < n; s++) shellPiece([tx, ty], s, n, tr, tr, zt + 24, zt + 24 + (ht - 24) * tops[s], 14, STEEL, 0, zt + 24 + (ht - 24) * tops[(s + 1) % n]);
        strut([tx - tr * 0.6, ty + tr * 0.5, zt + ht - 20], [tx + tr * 0.4, ty - tr * 0.2, zt + 30], 30, STEEL, 8); // a roof plate fallen in
      }
    });
    // the pipe bridge from the house to the tanks, on T-frames (walked and driven under: 230 clear)
    for (const pipes of D.pipeRuns) for (let k = 0; k + 1 < pipes.length; k++) {
      const [a, b] = [pipes[k], pipes[k + 1]], za = G(...a) + 240, zbp = G(...b) + 240;
      tube([...a, za], [...b, zbp], 22, IRON); tube([a[0], a[1], za + 50], [b[0], b[1], zbp + 50], 14, STEEL);
    }
    for (const q of D.pipeFrames) { const z = G(...q); strut([...q, lowAt(...q, 16) - 16], [...q, z + 214], 16, IRON); strut([q[0] - 40, q[1] - 40, z + 216], [q[0] + 40, q[1] + 40, z + 216], 10, IRON); }
  }

  // ---- Railhead (F): two tracks through the yard, the loading tipple over them, the signal tower, a dead locomotive on the siding ---------
  what = "railhead";
  { const RH = P.LANDMARKS.find((l) => l.id === "railhead").parts;
    walk = true;
    // The ballast formation under the tracks, in lengths of 64 so it hugs the ground: its top flat (the sleepers), and a shoulder
    // each side sloping down at SHOULDER (rise over run, about 29 degrees) into the ground, so a body (a bot too) walks up onto it and
    // over it anywhere, and so does a wheel, where the ground dips under the line as much as where it does not. Each joint between two
    // lengths has one height, the highest ground under either of them (so no ground pokes through and no step is left at a joint), and
    // a run of lengths ends in a ramp down the line. A length whose ground rises more than 64 along it is left out (the shelling cut the
    // line there: no track over a crater's lip). The rails are noclip (build.mjs: their own func_detail with zhlt_noclip): eight units
    // high, a foot steps through them, and their thin hulls were the ~500 "ambiguous leafnode" warnings of the art pass's compile.
    const SHOULDER = 0.55, HALF = 64;
    const along = (a, b) => { const l = Math.hypot(b[0] - a[0], b[1] - a[1]); return { l, u: [(b[0] - a[0]) / l, (b[1] - a[1]) / l] }; };
    const groundOver = (a, b, half, f) => { const { l, u } = along(a, b); let z = f === Math.max ? -1e9 : 1e9; for (let t = 0; t <= l + 0.01; t += 16) for (let off = -half; off <= half; off += 16) z = f(z, G(a[0] + u[0] * t - u[1] * off, a[1] + u[1] * t + u[0] * off)); return z; };
    const span = ([a, b]) => groundOver(a, b, 72, Math.max) - groundOver(a, b, 72, Math.min);
    const quarters = ([a, b]) => [0, 1, 2, 3].map((k) => [[lerp(a[0], b[0], k / 4), lerp(a[1], b[1], k / 4)], [lerp(a[0], b[0], (k + 1) / 4), lerp(a[1], b[1], (k + 1) / 4)]]);
    const ballast = (n) => (n[2] > 0.97 ? T("st_sleeper", { rotation: -RH.yaw, align: "world" }) : T("st_ballast"));
    // One formation under both tracks where both run (no shoulder buried in the other's bed), one under a track alone where it runs alone.
    const [from] = RH.rail, U = [Math.cos(rad(RH.yaw)), Math.sin(rad(RH.yaw))], N = [-U[1], U[0]];
    const sOf = (p) => (p[0] - from[0]) * U[0] + (p[1] - from[1]) * U[1];
    const onLine = (s, off) => [from[0] + U[0] * s + N[0] * off, from[1] + U[1] * s + N[1] * off];
    const lengths = new Map(); // a length's start along the line (in 64s) -> the offsets of the tracks on it
    for (const tr of RH.tracks) for (const q of tr.pieces.flatMap(quarters)) {
      if (span(q) > 64) continue;
      const k = Math.round(sOf(q[0]) / 64);
      lengths.set(k, [...(lengths.get(k) ?? []), tr.off].sort((x, y) => x - y));
    }
    const keys = [...lengths.keys()].sort((x, y) => x - y), runs = [];
    for (const k of keys) { const last = runs.at(-1); if (last && last.at(-1) === k - 1 && String(lengths.get(k - 1)) === String(lengths.get(k))) last.push(k); else runs.push([k]); }
    // each length's highest ground under both tracks' width, and a joint's height the higher of its two lengths': the same for a
    // formation under one track and one under two where they meet, so the top runs on without a step
    const offAll = RH.tracks.map((t) => t.off).sort((x, y) => x - y), cAll = (offAll[0] + offAll.at(-1)) / 2, halfAll = (offAll.at(-1) - offAll[0]) / 2 + HALF;
    const topOf = new Map(keys.map((k) => [k, groundOver(onLine(k * 64, cAll), onLine((k + 1) * 64, cAll), halfAll + 8, Math.max)]));
    const joint = (k) => Math.max(topOf.get(k - 1) ?? -1e9, topOf.get(k) ?? -1e9) + 6; // the joint at the start of length k
    const halfOf = (k) => { const o = lengths.get(k); return o ? (o.at(-1) - o[0]) / 2 + HALF : 0; };
    for (const run of runs) {
      const offs = lengths.get(run[0]), c = (offs[0] + offs.at(-1)) / 2, half = (offs.at(-1) - offs[0]) / 2 + HALF;
      const seg = (k) => [onLine(k * 64, c), onLine((k + 1) * 64, c)];
      const z = [...run.map(joint), joint(run.at(-1) + 1)]; // a joint's height
      const at = (p, off, h) => [p[0] + N[0] * off, p[1] + N[1] * off, h];
      run.forEach((k, i) => {
        const [a, b] = seg(k), za = z[i], zb = z[i + 1], reach = (Math.max(za, zb) - Math.min(groundOver(a, b, half, Math.min), za, zb) + 40) / SHOULDER;
        const lo = Math.min(groundOver(a, b, half + reach, Math.min), za, zb) - 24, wa = half + (za - lo) / SHOULDER, wb = half + (zb - lo) / SHOULDER;
        put([at(a, half, za), at(b, half, zb), at(b, -half, zb), at(a, -half, za), at(a, wa, lo), at(b, wb, lo), at(b, -wb, lo), at(a, -wa, lo)], ballast);
        noclip = true; // the rails, on the bed's own plane: in no hull
        for (const o of offs) for (const r of [-30, 30]) { const off = o - c + r; put([at(a, off + 3, za), at(b, off + 3, zb), at(b, off - 3, zb), at(a, off - 3, za), at(a, off + 3, za + 8), at(b, off + 3, zb + 8), at(b, off - 3, zb + 8), at(a, off - 3, za + 8)], IRON); }
        noclip = false;
      });
      // the ramps at a run's two ends, down the line from the top's end to the ground: where the line ends, and where a narrower
      // formation carries on (the wider one's end would stand as a wall beside it); none where a wider one does
      for (const [k, zt, dir] of [[run[0], z[0], -1], [run.at(-1) + 1, z.at(-1), 1]]) {
        if (halfOf(dir < 0 ? k - 1 : k) >= half) continue;
        const p = onLine(k * 64, c), lo = Math.min(lowAt(p[0], p[1], 200), zt) - 24, r = (zt - lo) / SHOULDER, w = half + r, far = [p[0] + U[0] * dir * r, p[1] + U[1] * dir * r];
        put([at(p, half, zt), at(p, -half, zt), at(p, w, lo), at(p, -w, lo), at(far, half, lo), at(far, -half, lo)], ballast);
      }
    }
    walk = false;
    // the tipple: a hopper on four legs over both tracks, its head house up top (the yard's mark from across the valley)
    { const [tx, ty] = RH.tipple, yaw = RH.yaw, z0 = lowAt(tx, ty, 200) - 16, w = 150;
      const c = (a, b) => local([tx, ty], yaw, a, b);
      for (const [i, j] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { const q = c(i * w, j * 200); strut([...q, z0], [...q, z0 + 460], 24, IRON); }
      for (const z of [z0 + 220, z0 + 460]) for (const [p, q] of [[[-1, -1], [1, -1]], [[1, -1], [1, 1]], [[1, 1], [-1, 1]], [[-1, 1], [-1, -1]]]) strut([...c(p[0] * w, p[1] * 200), z], [...c(q[0] * w, q[1] * 200), z], 14, IRON);
      for (const j of [-1, 1]) strut([...c(-w, j * 200), z0 + 20], [...c(w, j * 200), z0 + 220], 10, IRON);
      put([...[[-110, -90], [110, -90], [110, 90], [-110, 90]].map(([a, b]) => [...c(a, b), z0 + 470]), ...[[-40, -30], [40, -30], [40, 30], [-40, 30]].map(([a, b]) => [...c(a, b), z0 + 300])], STEEL); // the hopper
      obox(c(0, 0), yaw, 2 * w + 40, 440, z0 + 470, z0 + 490, STEEL);
      obox(c(0, 0), yaw, 220, 260, z0 + 490, z0 + 640, CORR); obox(c(0, 0), yaw, 240, 280, z0 + 640, z0 + 656, STEEL);
      obox(c(0, 130), yaw, 60, 6, z0 + 590, z0 + 610, LAMP); light([...c(0, 160), z0 + 560], [255, 214, 160], 260);
      { const [ex, ey] = RH.chuteTo, ez = G(ex, ey); truss([...c(0, Math.sign(local([0, 0], -yaw, ex - tx, ey - ty)[1]) * 230), z0 + 560], [ex, ey, ez + 120], 50, 60, 120, IRON, 10); for (const s of [-1, 1]) strut([ex + s * 40, ey, lowAt(ex, ey, 50) - 16], [ex + s * 40, ey, ez + 120], 14, IRON); frustum([ex, ey], 150, 40, lowAt(ex, ey, 150) - 8, ez + 70, T("st_cinder", { scale: 2 }), 10); } // the belt down to the ore pile // the belt up to it, from the ore pile
    }
    // the signal tower: a lattice to its box, the lamp red
    { const [sx, sy] = RH.tower, z0 = lowAt(sx, sy, 70) - 16;
      lattice([sx, sy], RH.yaw, 100, 80, z0, z0 + 420, 4, IRON);
      obox([sx, sy], RH.yaw, 180, 160, z0 + 420, z0 + 436, STEEL);
      const c = (a, b) => local([sx, sy], RH.yaw, a, b);
      for (const [p, q] of [[[-80, -70], [80, -70]], [[80, -70], [80, 70]], [[80, 70], [-80, 70]], [[-80, 70], [-80, -70]]]) wall(c(...p), c(...q), 10, z0 + 436, z0 + 536, CORR, [[30, Math.hypot(q[0] - p[0], q[1] - p[1]) - 30, z0 + 476, z0 + 520]]);
      obox([sx, sy], RH.yaw, 200, 180, z0 + 536, z0 + 552, STEEL);
      const q = c(88, 0); boxA(q[0] - 12, q[1] - 12, z0 + 552, q[0] + 12, q[1] + 12, z0 + 576, LAMPRED); light([q[0], q[1], z0 + 600], [255, 50, 36], 200, { style: 9 });
    }
    // the locomotive: off its bogies on the siding, its cab and hood, its stack
    { const [lx, ly] = RH.loco, yaw = RH.yaw + 6, z0 = lowAt(lx, ly, 260) - 4, c = (a, b) => local([lx, ly], yaw, a, b);
      for (const a of [-170, 170]) obox(c(a, -10), yaw, 120, 110, z0 - 10, z0 + 40, IRON);
      put([...[[-260, -64], [260, -64], [260, 64], [-260, 64]].map(([a, b]) => [...c(a, b), z0 + 40 + (b < 0 ? 0 : 14)]), ...[[-260, -64], [260, -64], [260, 64], [-260, 64]].map(([a, b]) => [...c(a, b), z0 + 64 + (b < 0 ? 0 : 14)])], IRON);
      obox(c(-60, 0), yaw, 360, 96, z0 + 64, z0 + 170, STEEL); obox(c(190, 0), yaw, 130, 124, z0 + 64, z0 + 220, STEEL); obox(c(190, 0), yaw, 150, 136, z0 + 220, z0 + 236, IRON);
      obox(c(-160, 0), yaw, 30, 30, z0 + 170, z0 + 216, IRON); obox(c(-250, 0), yaw, 24, 110, z0 + 70, z0 + 130, HAZARD);
      light([...c(-120, 90), z0 + 60], [255, 120, 50], 180, { style: 6 });
    }
  }

  // ---- The Slag Heaps (B): the crusher house, the conveyor gallery up over the heaps on its trestles, a slag ladle car tipped at the foot --
  what = "slagheaps";
  { const S = P.LANDMARKS.find((l) => l.id === "slagheaps").parts, [a, b] = S.conveyor, [hx, hy] = S.house;
    // the crusher house at the gallery's foot
    const zh = lowAt(hx, hy, 200) - 16, yaw = S.yaw, c = (p, q) => local([hx, hy], yaw, p, q);
    wall(c(-150, -130), c(150, -130), 24, zh, zh + 360, CORR, [[110, 190, zh, zh + 200]]);
    wall(c(150, -130), c(150, 130), 24, zh, zh + 360, CORR);
    wall(c(150, 130), c(-150, 130), 24, zh, zh + 360, CORR, [[60, 120, zh + 240, zh + 300], [180, 240, zh + 240, zh + 300]]);
    wall(c(-150, 130), c(-150, -130), 24, zh, zh + 360, CORR, [[80, 180, zh, zh + 180]]);
    obox(c(0, 0), yaw, 320, 280, zh + 360, zh + 376, STEEL);
    obox(c(0, 0), yaw, 120, 120, zh + 376, zh + 470, CORR); obox(c(0, 0), yaw, 130, 130, zh + 470, zh + 480, STEEL);
    frustum(c(-30, -20), 60, 40, zh, zh + 150, STEEL, 10);
    light([...c(0, -150), zh + 210], [255, 200, 140], 220, { style: 10 });
    // the gallery: from the house's roof up to 520 over the far heap, on trestles wherever the ways leave room
    const za = zh + 380, zt = Math.max(highAt(b[0], b[1], 120) + 420, za + 150);
    const at = (f) => [lerp(a[0], b[0], f), lerp(a[1], b[1], f), lerp(za, zt, f)];
    truss(at(0), at(1), 90, 80, 160, IRON, 12);
    const gyaw = (Math.atan2(b[1] - a[1], b[0] - a[0]) * 180) / Math.PI, l = Math.hypot(b[0] - a[0], b[1] - a[1]);
    for (let k = 0; k < 6; k++) { const f0 = k / 6, f1 = (k + 1) / 6, p = at(f0), q = at(f1); if (k === 4) continue; put([[p[0], p[1], p[2] + 90], [q[0], q[1], q[2] + 90], ...[[p, -44], [q, -44], [q, 44], [p, 44]].map(([r, s]) => [r[0] - Math.sin(rad(gyaw)) * s, r[1] + Math.cos(rad(gyaw)) * s, r[2] + 96]), [p[0], p[1], p[2] + 130], [q[0], q[1], q[2] + 130]], CORR); } // its roof, one bay torn off
    for (const f of S.trestles) { const [x, y, z] = at(f), zg = lowAt(x, y, 40) - 16; for (const s of [-1, 1]) { const ox = -Math.sin(rad(gyaw)) * 70 * s, oy = Math.cos(rad(gyaw)) * 70 * s; strut([x + ox * 1.8, y + oy * 1.8, zg], [x + ox * 0.6, y + oy * 0.6, z], 18, IRON); } strut([x - Math.sin(rad(gyaw)) * 100, y + Math.cos(rad(gyaw)) * 100, lerp(zg, z, 0.5)], [x + Math.sin(rad(gyaw)) * 100, y - Math.cos(rad(gyaw)) * 100, lerp(zg, z, 0.5)], 10, IRON); }
    { const [x, y, z] = at(1); frustum([x, y], 70, 30, z - 120, z, STEEL, 8); boxA(x - 90, y - 90, z, x + 90, y + 90, z + 110, CORR); } // the head chute over the heap
    void l;
    // the ladle car: a bowl on its frame, tipped on a short spur, its last slag still glowing where it spilled
    const [lx, ly] = S.ladle, zl = lowAt(lx, ly, 160) - 8, ly2 = S.ladleYaw;
    const cl = (p, q) => local([lx, ly], ly2, p, q);
    obox(cl(0, 0), ly2, 300, 130, zl, zl + 50, IRON);
    for (const s of [-1, 1]) obox(cl(s * 110, 0), ly2, 70, 150, zl - 8, zl + 30, IRON);
    const tilt = (p, q, z) => { const t = rad(38), pp = p, qq = q * Math.cos(t) - (z - zl - 60) * Math.sin(t), zz = zl + 60 + q * Math.sin(t) + (z - zl - 60) * Math.cos(t); return [...cl(pp, qq), zz]; };
    put([...Array.from({ length: 12 }, (_, k) => tilt(90 * Math.cos((2 * Math.PI * k) / 12), 90 * Math.sin((2 * Math.PI * k) / 12), zl + 210)), ...Array.from({ length: 12 }, (_, k) => tilt(55 * Math.cos((2 * Math.PI * k) / 12), 55 * Math.sin((2 * Math.PI * k) / 12), zl + 60))], STEEL);
    obox(cl(0, 170), ly2, 140, 120, zl - 16, zl + 6, GLOW); light([...cl(0, 170), zl + 60], [255, 120, 40], 300, { style: 3 });
  }

  // ---- The Tailings (H): the settling tank (a thickener: its ring wall, the rake bridge to the middle pier), the pipeline in on trestles --
  what = "tailings";
  { const H = P.LANDMARKS.find((l) => l.id === "tailings").parts, [tx, ty, tr] = H.tank, n = 24, zt = lowAt(tx, ty, tr) - 16, hw = highAt(tx, ty, tr) - zt + 110;
    for (let k = 0; k < n; k++) { if (k === 7) continue; shellPiece([tx, ty], k, n, tr, tr, zt, zt + hw, 28, CONC); } // a gap: the drain's slot
    for (let k = 0; k < n; k++) if (k !== 7) shellPiece([tx, ty], k, n, tr + 14, tr + 14, zt + hw - 2, zt + hw + 10, 50, CONC); // the launder round its rim
    frustum([tx, ty], 44, 44, zt, zt + hw + 60, CONC, 10);
    boxA(tx - 56, ty - 56, zt + hw + 60, tx + 56, ty + 56, zt + hw + 140, CORR);
    const yaw = H.bridgeYaw, rim = local([tx, ty], yaw, tr + 20, 0);
    truss([...local([tx, ty], yaw, 40, 0), zt + hw + 60], [...rim, zt + hw + 60], 60, 70, 130, IRON, 10);
    strut([...local([tx, ty], yaw + 180, 40, 0), zt + hw + 30], [...local([tx, ty], yaw + 160, tr * 0.8, 0), zt + 30], 12, IRON); // the rake arm, sunk in the silt
    light([tx, ty, zt + hw + 170], [255, 200, 150], 200);
    // the pipeline: from the tank's rim out over the mounds, on short trestles
    const pts = H.pipeline;
    for (let k = 0; k + 1 < pts.length; k++) { const [a, b] = [pts[k], pts[k + 1]]; tube([...a, G(...a) + 90], [...b, G(...b) + 90], 20, STEEL); }
    for (const q of pts.slice(1, -1)) { const z = G(...q); strut([q[0], q[1], lowAt(...q, 30) - 16], [q[0], q[1], z + 70], 14, IRON); }
  }

  // ---- the bases: the plateau's low wall of blocks, gate posts at each ramp's head, a floodlight mast at each corner -------------------------
  for (const b of P.BASES) {
    what = `base_${b.team}`;
    const [x0, y0, x1, y1] = b.rect, z = b.z, gap = (q) => [q.at[0][0], q.at[0][1], q.half + 96];
    const ramps = P.ROADS.filter((q) => q.kind === "ramp" && Math.hypot(q.at[0][0] - b.at[0], q.at[0][1] - b.at[1]) < 3000).map(gap);
    const inset = 56, wallH = 64;
    // The ground's grid cuts the plateau's edge off, by 40 units and more: a wall whose foot is the plateau's height hangs over the bank there, and
    // bots crawled in under it and never came out (5650 20149, a third of all the bots' stuck time). Each block goes down into the lowest ground under it.
    const foot = (at, r) => Math.min(z, lowAt(...at, r), lowAt(...at, r / 2)) - 24;
    const edges = [[[x0 + inset, y0 + inset], [x1 - inset, y0 + inset]], [[x1 - inset, y0 + inset], [x1 - inset, y1 - inset]], [[x1 - inset, y1 - inset], [x0 + inset, y1 - inset]], [[x0 + inset, y1 - inset], [x0 + inset, y0 + inset]]];
    for (const [a, c] of edges) {
      const l = Math.hypot(c[0] - a[0], c[1] - a[1]), n = Math.round(l / 192);
      for (let k = 0; k < n; k++) {
        const f0 = (k + 0.06) / n, f1 = (k + 0.94) / n, p = [lerp(a[0], c[0], f0), lerp(a[1], c[1], f0)], q = [lerp(a[0], c[0], f1), lerp(a[1], c[1], f1)], m = [(p[0] + q[0]) / 2, (p[1] + q[1]) / 2];
        if (ramps.some(([rx, ry, rh]) => Math.hypot(m[0] - rx, m[1] - ry) < rh + 100)) continue;
        const yaw = (Math.atan2(c[1] - a[1], c[0] - a[0]) * 180) / Math.PI;
        obox(m, yaw, Math.hypot(q[0] - p[0], q[1] - p[1]), 40, foot(m, Math.hypot(q[0] - p[0], q[1] - p[1]) / 2 + 24), z + wallH, { top: CONC, sides: CONC, bottom: CONC });
        if (k % 3 === 1) obox(m, yaw, 60, 44, z + wallH - 24, z + wallH - 8, HAZARD);
      }
    }
    for (const [rx, ry, rh] of ramps) { // gate posts either side of the ramp's head, each with a lamp
      const along = Math.abs(rx - x0) < 1 || Math.abs(rx - x1) < 1 ? [0, 1] : [1, 0];
      for (const s of [-1, 1]) {
        const px = rx + along[0] * s * (rh - 24) + (Math.abs(rx - x0) < 1 ? inset : Math.abs(rx - x1) < 1 ? -inset : 0), py = ry + along[1] * s * (rh - 24) + (Math.abs(ry - y0) < 1 ? inset : Math.abs(ry - y1) < 1 ? -inset : 0);
        boxA(px - 48, py - 48, foot([px, py], 72), px + 48, py + 48, z + 150, CONC); boxA(px - 50, py - 50, z + 110, px + 50, py + 50, z + 134, HAZARD); boxA(px - 14, py - 14, z + 150, px + 14, py + 14, z + 170, LAMP);
        light([px, py, z + 200], [255, 220, 170], 300);
      }
    }
    for (const [cx, cy, sx, sy] of [[x0, y0, 1, 1], [x1, y0, -1, 1], [x1, y1, -1, -1], [x0, y1, 1, -1]]) { // floodlight masts, aimed in over the yard
      const px = cx + sx * 140, py = cy + sy * 140;
      boxA(px - 40, py - 40, foot([px, py], 60), px + 40, py + 40, z + 24, CONC); strut([px, py, z + 24], [px, py, z + 440], 16, IRON);
      obox([px, py], (Math.atan2(-sy, -sx) * 180) / Math.PI + 180, 24, 90, z + 430, z + 470, STEEL); obox([px + sx * 14, py + sy * 14], (Math.atan2(-sy, -sx) * 180) / Math.PI + 180, 8, 80, z + 434, z + 466, LAMP);
      light([px + sx * 40, py + sy * 40, z + 420], [255, 236, 200], 900, { spot: { at: [px + sx * 1300, py + sy * 1100, z], cone: 50, inner: 30 } });
    }
  }

  // ---- the rail bridges: a through truss over each deck (build.mjs lays the deck, its rails and piers), its portals 380 over the road ----
  for (const c of P.CROSSINGS.filter((q) => q.kind === "bridge")) {
    what = c.id;
    const [x, y] = c.at, reach = P.RIVER.half + 360, za = G(x, y - reach), zb = G(x, y + reach);
    truss([x, y - reach + 40, za + 4], [x, y + reach - 40, zb + 4], 380, 680, 160, IRON, 16);
    for (const s of [-1, 1]) { boxA(x - 360, y + s * (reach - 40) - 30, (s < 0 ? za : zb) + 360, x + 360, y + s * (reach - 40) + 30, (s < 0 ? za : zb) + 400, HAZARD); }
  }

  // ---- the footprints: what of each part comes within 64 of the ground, from above ---------------------------------------------------
  const footprints = [];
  for (const p of parts) {
    const low = p.pts.filter(([x, y, z]) => z < G(x, y) + 64 && (!p.walk || z > G(x, y) - 8)); // a rail bed's: its top (its shoulders' feet are underground)
    if (!low.length) continue;
    const poly = hull2(low.map(([x, y]) => [x, y]));
    footprints.push({ poly: poly.length >= 3 && area(poly) > 64 ? poly : null, at: centroid(low), r: poly.length >= 3 && area(poly) > 64 ? 0 : 12, what: p.what, walk: p.walk });
  }
  made = { parts, lights, footprints };
  return made;
}

/** The convex hull of plan points (anticlockwise). */
function hull2(pts) {
  const s = [...pts].sort((a, b) => a[0] - b[0] || a[1] - b[1]), x = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
  const lo = [], hi = [];
  for (const p of s) { while (lo.length >= 2 && x(lo[lo.length - 2], lo[lo.length - 1], p) <= 0) lo.pop(); lo.push(p); }
  for (const p of s.reverse()) { while (hi.length >= 2 && x(hi[hi.length - 2], hi[hi.length - 1], p) <= 0) hi.pop(); hi.push(p); }
  return [...lo.slice(0, -1), ...hi.slice(0, -1)];
}
const area = (poly) => Math.abs(poly.reduce((s, p, k) => { const q = poly[(k + 1) % poly.length]; return s + p[0] * q[1] - q[0] * p[1]; }, 0)) / 2;
const centroid = (pts) => [pts.reduce((s, p) => s + p[0], 0) / pts.length, pts.reduce((s, p) => s + p[1], 0) / pts.length];
/** How far (x, y) is outside a convex polygon (anticlockwise): the most it is past any edge; 0 or less inside. */
export function outside(poly, x, y) {
  let worst = -1e9;
  for (let k = 0; k < poly.length; k++) {
    const [ax, ay] = poly[k], [bx, by] = poly[(k + 1) % poly.length], dx = bx - ax, dy = by - ay, l = Math.hypot(dx, dy) || 1;
    worst = Math.max(worst, ((x - ax) * dy - (y - ay) * dx) / l);
  }
  return worst;
}
let buckets = null;
/** Whether (x, y) lies within `margin` of a ruin's footprint. */
export function blockedAt(x, y, margin = 16, { over = false } = {}) {
  if (!buckets) {
    buckets = new Map();
    for (const f of design().footprints) {
      const pts = f.poly ?? [f.at];
      const xs = pts.map((p) => p[0]), ys = pts.map((p) => p[1]);
      for (let i = Math.floor((Math.min(...xs) - 256) / 1024); i <= Math.floor((Math.max(...xs) + 256) / 1024); i++) for (let j = Math.floor((Math.min(...ys) - 256) / 1024); j <= Math.floor((Math.max(...ys) + 256) / 1024); j++) { const k = `${i},${j}`; if (!buckets.has(k)) buckets.set(k, []); buckets.get(k).push(f); }
    }
  }
  for (const f of buckets.get(`${Math.floor(x / 1024)},${Math.floor(y / 1024)}`) ?? []) {
    if (over && f.walk) continue; // a rail bed a body walks over
    if (f.poly ? outside(f.poly, x, y) < margin : Math.hypot(x - f.at[0], y - f.at[1]) < f.r + margin) return true;
  }
  return false;
}
