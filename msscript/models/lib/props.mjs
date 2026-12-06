// The ground models: the three melee items lying flat, a light plate carrier, a stim injector, a field medkit, a trauma
// kit, a ration bar, a canteen and an energy drink can. Each is one small file (one bone, one picture) painted with the
// same pixel pass as the weapons, in TS's matte black, olive and tan. A ground model has its lowest point on z = 0 (the
// pickup's origin is on the floor). None is TS's, H9's or Classic's.
import { smak, workshop, ramp, hex, calm, glyph, fbm, step, mix, times, bell, clamp, fract, seeded, pixelPass } from "./common.mjs";
import { baton, machete, combatKnife, POLY, GUNMETAL, BARE, OLIVE, TAN } from "./weapons.mjs";

const { indexed } = smak;
const mdlOf = (name, tris, texture) =>
  smak.buildMdl({ name, bones: [{ name: "root", parent: -1 }], bodyparts: [{ name: "body", models: [{ name: "item", meshes: [{ tris: tris.map((t) => t.map((c) => ({ ...c, bone: "root" }))), texture }] }] }], sequences: [{ name: "idle", fps: 10, loops: true, frames: [[[0, 0, 0, 0, 0, 0]]] }] });
const tex = (image, name, k = 1, seed = 1, levels = 20) => indexed(pixelPass(image, { k, seed, levels, speck: 0, dither: 0 }), name);
const bmp = (name) => name.replace(/\.mdl$/, ".bmp");

/** A blade lying flat on the floor: centred on x and y, its lowest point on z = 0. */
function lying(piece, name, k, turn = 0) {
  const pts = piece.tris.flat().map((c) => c.p);
  const lo = [0, 1, 2].map((a) => Math.min(...pts.map((p) => p[a]))), hi = [0, 1, 2].map((a) => Math.max(...pts.map((p) => p[a])));
  const cx = (lo[0] + hi[0]) / 2, cy = (lo[1] + hi[1]) / 2, c = Math.cos(turn), s = Math.sin(turn);
  const tris = piece.tris.map((t) => t.map((q) => { const x = q.p[0] - cx, y = q.p[1] - cy; return { ...q, p: [x * c - y * s, x * s + y * c, q.p[2] - lo[2]] }; }));
  return mdlOf(name, tris, tex(piece.image, bmp(name), k, 7));
}
export const groundBaton = () => lying(baton(), "w_baton.mdl", 2, 0.5);
export const groundMachete = () => lying(machete(), "w_machete.mdl", 4, 0.5);
export const groundKnife = () => lying(combatKnife(), "w_combatknife.mdl", 4, 0.5);

// ---- shared pieces ----
const finish = (name, M, S, k = 1) => mdlOf(name, M.tris, tex(S.image(), bmp(name), k, 3));
/** A box with its own zone on each face: faces { top, bottom, xn, xp, yn, yp } (zones), corners (x0..z1). */
function box(M, [x0, x1, y0, y1, z0, z1], f) {
  const mid = [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2];
  const q = (pts, z) => z && M.quad(...pts.map((p, i) => M.V(p, [z.x + [0, z.w, z.w, 0][i], z.y + [0, 0, z.h, z.h][i]])), mid);
  q([[x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], f.top);
  q([[x0, y1, z0], [x1, y1, z0], [x1, y0, z0], [x0, y0, z0]], f.bottom ?? f.top);
  q([[x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1]], f.yn);
  q([[x1, y0, z0], [x1, y1, z0], [x1, y1, z1], [x1, y0, z1]], f.xp);
  q([[x1, y1, z0], [x0, y1, z0], [x0, y1, z1], [x1, y1, z1]], f.yp);
  q([[x0, y1, z0], [x0, y0, z0], [x0, y0, z1], [x0, y1, z1]], f.xn);
}
const rivet = (c, u, v, cx, cy) => (Math.hypot(u - cx, v - cy) < 1.5 ? ramp(GUNMETAL, 0.9 - Math.hypot(u - cx, v - cy) * 0.3) : c);
// edges: a lit line one texel in on the top and left, a dark one on the bottom and right; wear only at the corners
const wornEdge = (c, u, v, w, h) => {
  const eu = Math.min(u, w - 1 - u), ev = Math.min(v, h - 1 - v);
  if (eu < 3 && ev < 3 && (eu + ev) % 2 === 0 && eu + ev < 4) return ramp(GUNMETAL, 0.85); // bare metal at the corner
  if (u === 1 || v === 1) return times(c, 1.22);
  if (u === w - 2 || v === h - 2) return times(c, 0.72);
  return c;
};

// ---- the light plate carrier: front panel with three pouches, shoulder straps, a cummerbund, lying flat ----
export function plateCarrier() {
  const S = workshop.sheet(128, 128), M = workshop.shape(128, 128);
  const PANEL = { x: 0, y: 0, w: 64, h: 64 }, POUCH = { x: 66, y: 0, w: 32, h: 32 }, EDGE = { x: 100, y: 0, w: 24, h: 8 }, STRAP = { x: 66, y: 34, w: 40, h: 16 }, FLAP = { x: 0, y: 66, w: 32, h: 32 };
  // the panel: olive nylon with the PALS webbing: rows of tan bars 4 texels apart, hand-placed, worn at the folds
  S.zone(PANEL, (u, v) => {
    let c = ramp(OLIVE, 0.42 + (calm(Math.floor(u / 2), Math.floor(v / 2), 3) - 0.5) * 0.2);
    if (u % 2 === 0 && v % 2 === 0) c = times(c, 0.85); // weave
    const row = v % 8, onBar = (v >= 8 && v < 56) && (row === 1 || row === 2);
    if (onBar && (u + 3) % 10 > 1 && u > 5 && u < 58) c = ramp(TAN, 0.55 + (calm(u, v, 2) - 0.5) * 0.3); // webbing bars
    if (v > 56 || v < 5) c = ramp(OLIVE, 0.25); // the hem
    c = rivet(c, u, v, 4, 4); c = rivet(c, u, v, 59, 4);
    if (Math.abs(u - 32) < 0.6 && v > 8 && v < 50) c = times(c, 0.55); // the centre seam
    if (calm(u * 0.3, v * 0.3, 12) > 0.8) c = times(c, 1.25);
    return c;
  }, 0);
  // a magazine pouch seen from above: tan, with a flap, a buckle and stitched box
  S.zone(POUCH, (u, v) => {
    let c = ramp(TAN, 0.4 + (calm(Math.floor(u / 2), Math.floor(v / 2), 5) - 0.5) * 0.18);
    if (v < 14) c = times(c, 1.12); // the flap
    if (Math.abs(v - 14) < 0.7) c = times(c, 0.45);
    if (Math.abs(u - 16) < 3 && v > 8 && v < 18) c = ramp(GUNMETAL, 0.6 + 0.3 * (v > 12 ? 1 : 0)); // the buckle
    if ((u === 3 || u === 28) && v > 16 && v % 2 === 0) c = ramp(TAN, 0.95); // stitching
    if ((v === 29) && u % 2 === 0 && u > 3 && u < 28) c = ramp(TAN, 0.95);
    return wornEdge(c, u, v, 32, 32);
  }, 0);
  S.zone(EDGE, (u, v) => ramp(OLIVE, 0.3 + (calm(u, v, 6) - 0.5) * 0.15), 0);
  S.zone(STRAP, (u, v) => { let c = ramp(POLY, 0.55 + (calm(Math.floor(u / 2), v, 7) - 0.5) * 0.2); if (v % 4 === 0) c = times(c, 0.8); if (u > 33 && u < 38) c = ramp(GUNMETAL, 0.7); return c; }, 0);
  const T = 1.5;
  // front and back plates: two low panels either side of a neck gap, shoulder straps on top, cummerbund ends
  box(M, [-7, 5, -7.5, 7.5, 0, T], { top: PANEL, xn: EDGE, xp: EDGE, yn: EDGE, yp: EDGE });
  box(M, [-6.6, 4.6, -7.1, 7.1, T, T + 0.35], { top: PANEL, xn: EDGE, xp: EDGE, yn: EDGE, yp: EDGE });
  for (const sgn of [-1, 1]) {
    const y0 = sgn < 0 ? -7.2 : 4.0, y1 = sgn < 0 ? -4.0 : 7.2;
    box(M, [5, 8.6, y0, y1, 0, 0.8], { top: STRAP, xn: EDGE, xp: EDGE, yn: EDGE, yp: EDGE });
  }
  for (const [y0, y1] of [[-6.2, -2.6], [-1.8, 1.8], [2.6, 6.2]]) box(M, [-5.6, -1.2, y0, y1, T + 0.35, T + 1.6], { top: POUCH, xn: EDGE, xp: POUCH, yn: EDGE, yp: EDGE });
  box(M, [-7.6, -7, -7.5, 7.5, 0, 0.9], { top: STRAP, xn: EDGE, xp: EDGE, yn: EDGE, yp: EDGE });
  return mdlOf("w_platecarrier.mdl", M.tris, tex(S.image(), "w_platecarrier.bmp", 1, 5));
}

// ---- a stim injector, lying: a polymer body with a colour band, a window and an orange needle cap ----
export function stimInjector() {
  const W = 128, H = 64, S = workshop.sheet(W, H), M = workshop.shape(W, H), zone = { x: 0, y: 0, w: 128, h: 64 };
  const L = 7.4, R = 0.85;
  M.turn([[0, 0.4], [0.2, 0.8], [1.2, 0.84], [1.3, 0.86], [4.7, 0.86], [4.9, 0.7], [6.0, 0.55], [6.1, 0.45], [7.2, 0.45], [7.4, 0.3]], zone, { name: "body", sides: 10, caps: [true, true], at: (s, a, b) => [s - L / 2, a, b + R] });
  S.zone(zone, (u, v) => {
    const s = u / 128 * 7.4, q = v / 64, light = 0.5 + 0.5 * Math.cos((q - 0.2) * Math.PI * 2);
    let c;
    if (s < 1.25) c = ramp(POLY, 0.3 + 0.5 * light);
    else if (s < 4.8) {
      c = ramp(OLIVE, 0.3 + 0.55 * light);
      if (s > 2.5 && s < 3.15) c = times(hex(0xc9a21a), 0.45 + 0.6 * light); // the dose band: yellow
      if (s > 3.5 && s < 4.5 && q > 0.1 && q < 0.4) c = mix(hex(0x0d1a1c), hex(0x3a8a8a), step(0.1, 0.4, q) * 0.0 + (s - 3.5) / 1.0 * 0.5); // the window: liquid level
      if (s > 1.4 && s < 2.3 && glyph(Math.floor(s * 8), Math.floor(q * 24), 2) > 0.5 && q > 0.55) c = ramp(OLIVE, 0.9); // stencilled mark
    } else if (s < 6.05) c = ramp(GUNMETAL, 0.25 + 0.55 * light);
    else c = times(hex(0xb8571a), 0.45 + 0.6 * light); // the safety cap
    if (s > 0.12 && s < 7.3 && Math.abs(q - 0.19) < 0.03) c = ramp(BARE, 0.35 + 0.3 * calm(u, v, 1)); // worn glint along the top
    if (Math.abs(s - 1.25) < 0.07 || Math.abs(s - 4.8) < 0.07 || Math.abs(s - 6.05) < 0.07) c = times(c, 0.4);
    return c;
  }, 0);
  return finish("w_stim.mdl", M, S);
}

// ---- field medkit and trauma kit: a hard case / a soft bag with a red cross, in two sizes ----
function kitCase(name, { size, body, accent, soft }) {
  const W = 128, H = 128, S = workshop.sheet(W, H), M = workshop.shape(W, H);
  const TOP = { x: 0, y: 0, w: 64, h: 48 }, SIDE = { x: 66, y: 0, w: 56, h: 24 }, END = { x: 66, y: 26, w: 40, h: 24 }, LATCH = { x: 0, y: 52, w: 24, h: 12 };
  const [lx, ly, lz] = size;
  S.zone(TOP, (u, v) => {
    let c = ramp(body, 0.4 + (calm(Math.floor(u / 2), Math.floor(v / 2), 4) - 0.5) * (soft ? 0.3 : 0.14));
    if (soft && (u % 3 === 0 || v % 3 === 0)) c = times(c, 0.9); // the cordura weave
    const cx = 32, cy = 24, onCross = (Math.abs(u - cx) < 4 && Math.abs(v - cy) < 11.5) || (Math.abs(v - cy) < 4 && Math.abs(u - cx) < 11.5);
    const onPatch = Math.abs(u - cx) < 15 && Math.abs(v - cy) < 15;
    if (onPatch) c = mix(c, hex(0xb8b6a4), 1);               // a pale patch
    if (onCross) c = hex(0x8c1a14);                          // the cross, flat red
    if (onPatch && !onCross && (Math.abs(Math.abs(u - cx) - 15) < 0.6 || Math.abs(Math.abs(v - cy) - 15) < 0.6)) c = ramp(BARE, 0.1);
    if (!onPatch && v > 38 && v < 43 && u > 6 && u < 58) c = ramp(accent, 0.7); // the stripe
    if ((u >= 9 && u < 13 && v === 36) || (u >= 47 && u < 50 && v === 7) || (u === 52 && v >= 30 && v < 33)) c = ramp(GUNMETAL, 0.8); // a few scuffs
    c = wornEdge(c, u, v, 64, 48);
    return soft ? c : rivet(rivet(rivet(rivet(c, u, v, 4, 4), u, v, 59, 4), u, v, 4, 43), u, v, 59, 43);
  }, 0);
  S.zone(SIDE, (u, v) => { let c = ramp(body, 0.3 + (calm(Math.floor(u / 2), Math.floor(v / 2), 5) - 0.5) * 0.16); if (Math.abs(v - 12) < 0.7) c = times(c, 0.4); if (u > 26 && u < 30 && v > 9 && v < 19) c = ramp(GUNMETAL, 0.85); return wornEdge(c, u, v, 56, 24); }, 0);
  S.zone(END, (u, v) => { let c = ramp(body, 0.28); if (Math.abs(v - 12) < 0.7) c = times(c, 0.4); return wornEdge(c, u, v, 40, 24); }, 0);
  S.zone(LATCH, () => ramp(GUNMETAL, 0.7), 0);
  const f = { top: TOP, yn: SIDE, yp: SIDE, xn: END, xp: END };
  box(M, [-lx / 2, lx / 2, -ly / 2, ly / 2, 0, lz], f);
  // the lid's step and a pair of latches / a handle
  box(M, [-lx / 2 - 0.1, lx / 2 + 0.1, -ly / 2 - 0.1, ly / 2 + 0.1, lz * 0.46, lz * 0.52], { top: LATCH, yn: LATCH, yp: LATCH, xn: LATCH, xp: LATCH });
  for (const y of [-ly * 0.28, ly * 0.28]) box(M, [-lx / 2 - 0.2, -lx / 2 + 0.3, y - 0.5, y + 0.5, lz * 0.3, lz * 0.62], { top: LATCH, yn: LATCH, yp: LATCH, xn: LATCH, xp: LATCH });
  if (soft) M.tube([[-lx * 0.22, 0, lz, 0.25], [-lx * 0.22, 0, lz + 1.2, 0.25], [lx * 0.22, 0, lz + 1.2, 0.25], [lx * 0.22, 0, lz, 0.25]], LATCH, { name: "handle", sides: 5 });
  return finish(name, M, S);
}
export const medkit = () => kitCase("w_medkit.mdl", { size: [9, 6.4, 3.4], body: OLIVE, accent: TAN, soft: false });
export const traumaKit = () => kitCase("w_traumakit.mdl", { size: [13.5, 8.6, 5.2], body: POLY, accent: [[0, hex(0x3a1008)], [1, hex(0xb8481a)]], soft: true });

// ---- the ration bar, lying: a wrapped bar with crimped ends ----
export function rationBar() {
  const S = workshop.sheet(128, 64), M = workshop.shape(128, 64);
  const TOP = { x: 0, y: 0, w: 72, h: 32 }, CRIMP = { x: 74, y: 0, w: 16, h: 32 }, SIDE = { x: 0, y: 34, w: 72, h: 12 };
  S.zone(TOP, (u, v) => {
    let c = ramp(TAN, 0.42 + (calm(Math.floor(u / 3), Math.floor(v / 3), 2) - 0.5) * 0.16);
    if (v > 8 && v < 24 && u > 6 && u < 66) c = ramp(OLIVE, 0.5 + (calm(u, v, 3) - 0.5) * 0.1); // the printed panel
    if (v > 11 && v < 14 && u > 10 && u < 38) c = ramp(TAN, 0.9); // a title block, as blocks of texels
    for (let r = 0; r < 3; r++) if (v === 17 + r * 2 && u > 10 && u < 56 && glyph(Math.floor(u / 2), r, 5) > 0.2) c = ramp(TAN, 0.8);
    if (u > 52 && u < 62 && v > 10 && v < 14) c = hex(0x8c1a14); // a red stripe
    if (calm(u * 0.18, v * 0.5, 7) > 0.84 && Math.abs(v - 16) < 12) c = times(c, 1.3); // creases of the wrapper catching light
    if (calm(Math.floor(u * 0.5), Math.floor(v * 0.5), 12) > 0.9) c = times(c, 0.7);
    return wornEdge(c, u, v, 72, 32);
  }, 0);
  S.zone(CRIMP, (u, v) => { let c = ramp(TAN, 0.3 + 0.18 * (u % 3 === 0 ? 1 : 0)); if (v % 2 === 0) c = times(c, 0.8); return c; }, 0);
  S.zone(SIDE, (u, v) => ramp(TAN, 0.28 + (calm(u, v, 3) - 0.5) * 0.1), 0);
  box(M, [-3.6, 3.6, -1.6, 1.6, 0, 1.0], { top: TOP, xn: CRIMP, xp: CRIMP, yn: SIDE, yp: SIDE });
  box(M, [-4.6, -3.6, -1.7, 1.7, 0.1, 0.7], { top: CRIMP, xn: CRIMP, xp: CRIMP, yn: CRIMP, yp: CRIMP });
  box(M, [3.6, 4.6, -1.7, 1.7, 0.1, 0.7], { top: CRIMP, xn: CRIMP, xp: CRIMP, yn: CRIMP, yp: CRIMP });
  return mdlOf("w_ration.mdl", M.tris, tex(S.image(), "w_ration.bmp", 1, 4));
}

// ---- the canteen: an olive cloth cover over a flattened bottle, a black cap on a loop ----
export function canteen() {
  const S = workshop.sheet(128, 128), M = workshop.shape(128, 128), zone = { x: 0, y: 0, w: 128, h: 64 };
  M.turn([[0, [1.9, 1.15]], [0.25, [2.25, 1.35]], [1.0, [2.35, 1.4]], [4.4, [2.35, 1.4]], [5.4, [1.7, 1.1]], [6.1, [0.75, 0.75]], [6.6, [0.8, 0.8]], [7.1, [0.78, 0.78]], [7.2, 0]], zone, { name: "body", sides: 12, caps: [true, true], at: (s, a, b) => [a, b, s] });
  S.zone(zone, (u, v) => {
    const s = u / 128 * 7.2, q = v / 64, light = 0.5 + 0.5 * Math.cos((q - 0.25) * Math.PI * 2);
    if (s > 5.8) { let c = ramp(POLY, 0.25 + 0.5 * light); if (Math.abs(fract(q * 12) - 0.5) < 0.1 && s > 6.2) c = times(c, 1.5); return c; }
    let c = ramp(OLIVE, 0.28 + 0.5 * light * 0.9);
    if (v % 8 === 0) c = times(c, 0.85); // the cloth's quilting, a line every eight rows
    if (u % 16 === 0 && s < 5.4) c = times(c, 0.9);
    if (Math.abs(q - 0.5) < 0.012 && s > 0.2 && s < 5.4) c = ramp(TAN, 0.8); // the stitched seam
    if (Math.abs(q - 0.5) < 0.012 && Math.floor(s * 5) % 2) c = times(c, 0.5);
    if (s < 0.9) c = times(c, 0.8);
    if (calm(Math.floor(u * 0.4), Math.floor(v * 0.4), 13) > 0.88) c = ramp(TAN, 0.3); // dust
    return c;
  }, 0);
  const LOOP = { x: 0, y: 70, w: 30, h: 8 };
  M.tube([[0.8, 0, 6.6, 0.12], [1.9, 0, 7.2, 0.12], [1.9, 0, 5.4, 0.12]], LOOP, { name: "strap", sides: 4 });
  S.zone(LOOP, () => ramp(POLY, 0.5), 0);
  return finish("w_canteen.mdl", M, S);
}

// ---- the beer can: bare aluminium rims, a gold body with a red band and a pale label with print ----
export function beerCan() {
  const S = workshop.sheet(128, 64), M = workshop.shape(128, 64), zone = { x: 0, y: 0, w: 128, h: 64 };
  M.turn([[0, 1.0], [0.15, 1.22], [0.5, 1.3], [4.7, 1.3], [5.05, 1.24], [5.2, 1.05], [5.3, 0.9], [5.4, 0]], zone, { name: "body", sides: 12, caps: [true, true], at: (s, a, b) => [a, b, s] });
  const GOLD = [[0, hex(0x2a2108)], [0.45, hex(0x7a5f14)], [0.8, hex(0xb8921f)], [1, hex(0xe0c14a)]];
  const ALU = [[0, hex(0x30363a)], [0.5, hex(0x8a9298)], [1, hex(0xd4d9db)]];
  S.zone(zone, (u, v) => {
    const s = u / 128 * 5.4, q = v / 64, light = 0.5 + 0.5 * Math.cos((q - 0.2) * Math.PI * 2);
    if (s < 0.35 || s > 4.95) return ramp(ALU, 0.25 + 0.6 * light); // the rolled rims and the top
    let c = ramp(GOLD, 0.15 + 0.7 * light);
    if (s > 3.9 && s < 4.35) c = times(hex(0xa0201a), 0.35 + 0.7 * light); // the red band near the top
    if (s > 0.75 && s < 3.7 && q > 0.1 && q < 0.9) { // the label: pale, with a dark title block and small print
      c = ramp([[0, hex(0x3a3626)], [0.5, hex(0x8c8468)], [1, hex(0xd8d0b0)]], 0.2 + 0.7 * light);
      if (s > 1.5 && s < 3.0 && q > 0.32 && q < 0.46) c = ramp(GUNMETAL, 0.1 + 0.3 * light); // BEER, as one dark block
      if (s > 1.2 && s < 3.3 && q > 0.58 && q < 0.7 && glyph(Math.floor(u / 2), Math.floor(v / 2), 3) > 0.4) c = ramp(GUNMETAL, 0.2);
    }
    if (Math.abs(q - 0.19) < 0.02 && s > 0.35 && s < 4.95) c = times(c, 1.3); // a lit line down the side
    return c;
  }, 0);
  return finish("w_beercan.mdl", M, S);
}

// ---- the bypass tool (the lockpick): a handheld device with a screen, a keypad and a probe lead ----
export function bypassTool() {
  const S = workshop.sheet(128, 128), M = workshop.shape(128, 128);
  const TOP = { x: 0, y: 0, w: 64, h: 40 }, SIDE = { x: 66, y: 0, w: 48, h: 12 }, LEAD = { x: 0, y: 44, w: 32, h: 8 };
  S.zone(TOP, (u, v) => {
    let c = ramp(POLY, 0.45 + (calm(Math.floor(u / 2), Math.floor(v / 2), 3) - 0.5) * 0.14);
    if (u > 5 && u < 37 && v > 5 && v < 22) { // the screen: dark teal, a few lines of text as texel runs, a bar
      c = ramp([[0, hex(0x041012)], [1, hex(0x1f6a58)]], 0.25 + (calm(u, v, 2) - 0.5) * 0.06);
      if (v % 4 === 1 && u > 8 && u < 8 + 6 + (v * 7) % 20) c = hex(0x3fb890);
      if (v > 17 && v < 20 && u < 8 + 18) c = hex(0x2a8c70);
    } else if (u > 5 && u < 37 && v > 24 && v < 36) { // the keypad: three rows of keys
      if (((u - 6) % 6 < 4) && ((v - 25) % 4 < 3)) c = ramp(GUNMETAL, 0.6 + (calm(u, v, 4) - 0.5) * 0.3);
    } else if (u > 42 && u < 59 && v > 6 && v < 34) { // the side panel: a port and two status lights
      c = ramp(GUNMETAL, 0.35);
      if (Math.abs(u - 50) < 4 && Math.abs(v - 12) < 2) c = hex(0x050505);
      if (Math.abs(u - 46) < 1.6 && Math.abs(v - 26) < 1.6) c = hex(0xb8481a);
      if (Math.abs(u - 54) < 1.6 && Math.abs(v - 26) < 1.6) c = hex(0x2f9a50);
    }
    c = wornEdge(c, u, v, 64, 40);
    return c;
  }, 0);
  S.zone(SIDE, (u, v) => ramp(POLY, 0.3 + (calm(u, v, 8) - 0.5) * 0.1), 0);
  S.zone(LEAD, (u, v) => ramp(GUNMETAL, 0.3 + 0.3 * Math.cos((v / 8) * 6.28) * 0.5), 0);
  box(M, [-3.4, 3.4, -2.0, 2.0, 0, 1.3], { top: TOP, xn: SIDE, xp: SIDE, yn: SIDE, yp: SIDE });
  box(M, [-3.1, 3.1, -1.7, 1.7, 1.3, 1.5], { top: TOP, xn: SIDE, xp: SIDE, yn: SIDE, yp: SIDE });
  M.tube([[3.4, 0, 0.7, 0.28], [4.6, 0, 0.7, 0.24], [5.8, 0.8, 0.5, 0.2], [6.8, 1.6, 0.35, 0.05]], LEAD, { name: "lead", sides: 5 });
  return mdlOf("w_bypass.mdl", M.tris, tex(S.image(), "w_bypass.bmp", 1, 6));
}

// ---- the thermal cell (the fire aura charge): a squat steel canister with a red heat band, bolts and a valve wheel ----
export function thermalCell() {
  const S = workshop.sheet(128, 128), M = workshop.shape(128, 128), zone = { x: 0, y: 0, w: 128, h: 64 };
  M.turn([[0, 1.5], [0.2, 2.0], [0.5, 2.15], [2.7, 2.15], [3.0, 2.0], [3.2, 1.3], [3.4, 0.7], [3.55, 0.6], [3.55, 0]], zone, { name: "body", sides: 12, caps: [true, true], at: (s, a, b) => [a, b, s] });
  const STEEL = [[0, hex(0x14181b)], [0.45, hex(0x3c4449)], [0.8, hex(0x6d777d)], [1, hex(0xa9b3b8)]];
  S.zone(zone, (u, v) => {
    const s = u / 128 * 3.55, q = v / 64, light = 0.5 + 0.5 * Math.cos((q - 0.2) * Math.PI * 2);
    if (s > 3.15) return ramp(GUNMETAL, 0.3 + 0.5 * light);
    let c = ramp(STEEL, 0.2 + 0.7 * light);
    if (s > 1.0 && s < 2.0) { // the heat band: red, then a bright orange line on each edge
      c = times(hex(0xa8281a), 0.35 + 0.75 * light);
      if (Math.abs(s - 1.0) < 0.07 || Math.abs(s - 2.0) < 0.07) c = times(hex(0xe0801c), 0.5 + 0.6 * light);
      if (q > 0.4 && q < 0.6 && s > 1.2 && s < 1.8) c = ramp(GUNMETAL, 0.12); // a dark warning plate
    }
    if (Math.abs(s - 2.4) < 0.07 && Math.floor(q * 24) % 2 === 0) c = ramp(GUNMETAL, 0.1); // a row of bolts
    if (Math.abs(s - 0.4) < 0.07 && Math.floor(q * 24) % 2 === 0) c = ramp(GUNMETAL, 0.1);
    if (Math.abs(q - 0.19) < 0.02) c = times(c, 1.25);
    return c;
  }, 0);
  const VALVE = { x: 0, y: 70, w: 64, h: 10 };
  // the valve stem and its wheel, a flat ring of tube above the cap
  M.tube([[0, 0, 3.4, 0.32], [0, 0, 4.5, 0.28]], VALVE, { name: "stem", sides: 6 });
  const ring = Array.from({ length: 9 }, (_, i) => [1.15 * Math.cos((i / 8) * 2 * Math.PI), 1.15 * Math.sin((i / 8) * 2 * Math.PI), 4.55, 0.16]);
  M.tube(ring, VALVE, { name: "wheel", sides: 4 });
  S.zone(VALVE, (u, v) => ramp([[0, hex(0x5a1008)], [1, hex(0xc03018)]], 0.4 + 0.4 * Math.cos((v / 10) * 6.28) * 0.5), 0);
  return finish("w_thermalcell.mdl", M, S);
}
