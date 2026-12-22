// Puts a player model into a seat of a Strategy vehicle or building, for pictures and for measuring; the game's own code does the same
// from the same numbers (crew_points in source/rig.json). Nothing here runs in the game.
//
//   const { veh, man } = manned(mdlBytes, rig, "door_l", "repuheavy", { skin, yaw, down });   // a gunner at his gun, the gun aimed
//   const veh = machine(mdlBytes, rig, { skin }), man = player("repuheavy", seat, veh, { hands });  // anybody else
//   picture([veh, man], { yaw, pitch, zoom, target });    touches(man, veh)     // where the man goes through the machine
//
// HOW A MAN IS POSED (x his front, y his left, z up, all from the hip, before the seat's bone turns):
//   the pelvis      on the seat's hip, facing the seat's way; it goes with the seat's bone and nothing else
//   the legs        two-bone reach from the hip joints to the feet, flat on the floor, knees forward and a little out
//   the spine       leans `lean` degrees forward, spread over the four spine bones (0.3, 0.6, 0.85, 1); the shoulders go with the topmost
//   the head        looks along the gun (its pitch), else level or as the seat says
//   the arms        two-bone reach to the grips, elbows out and low; the hands point along the gun. Bones under a hand go with the hand
//   a gunner        his lean grows with the gun's pitch down: lean + leanDown x degrees down
import { K } from "./vehicle.mjs";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
const HERE = dirname(fileURLToPath(import.meta.url));
export const PLAYERS = join(HERE, "../../../../H9XASH/ts/models/player");
const RAD = Math.PI / 180;
export const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]], mul = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
export const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], len = (a) => Math.hypot(...a), unit = (a) => mul(a, 1 / (len(a) || 1));
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
// 3 x 3 turns
const I3 = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];
export const at3 = (m, v) => m.map((r) => dot(r, v));
const mm = (a, b) => a.map((r) => [0, 1, 2].map((k) => r[0] * b[0][k] + r[1] * b[1][k] + r[2] * b[2][k]));
const transpose = (m) => [0, 1, 2].map((k) => [m[0][k], m[1][k], m[2][k]]);
export const about = (axis, deg) => {
  const k = typeof axis === "string" ? { x: [1, 0, 0], y: [0, 1, 0], z: [0, 0, 1] }[axis] : axis, c = Math.cos(deg * RAD), s = Math.sin(deg * RAD), t = 1 - c, [x, y, z] = k;
  return [[t * x * x + c, t * x * y - s * z, t * x * z + s * y], [t * x * y + s * z, t * y * y + c, t * y * z - s * x], [t * x * z - s * y, t * y * z + s * x, t * z * z + c]];
};
const toward = (from, to) => {
  const f = unit(from), t = unit(to), ax = cross(f, t), s = len(ax);
  return s < 1e-6 ? I3 : about(mul(ax, 1 / s), Math.atan2(s, dot(f, t)) / RAD);
};

/** A model's triangles, each texture with its own pixels, so that several models are drawn in one picture. */
export function own(src, o) {
  const info = K.readMdl(src), r = K.posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = K.textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], x.flags & 64 && x.pixels[k] === 255 ? 0 : 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return r;
}

/** The vehicle or building with bones turned about their own places: aim { bone: [axis, degrees] }. of(bone, p) moves a point given at rest. */
export function machine(mdl, rig, { skin = 0, aim = {}, body = 0 } = {}) {
  const T = new Map(), byName = new Map(rig.bones.map((b) => [b.name, b]));
  const of = (name) => {
    if (T.has(name)) return T.get(name);
    const b = byName.get(name), up = b?.parent ? of(b.parent) : { m: I3, d: [0, 0, 0] };
    let r = up;
    if (aim[name]) { const m = about(...aim[name]); r = { m: mm(up.m, m), d: add(at3(up.m, sub(b.at, at3(m, b.at))), up.d) }; }
    T.set(name, r);
    return r;
  };
  const names = K.bones(mdl).map((b) => b.name), { tris } = own(mdl, { seq: 0, skin, body });
  const go = (name, p) => { const t = of(name); return add(at3(t.m, p), t.d); };
  return { of: go, dir: (name, v) => at3(of(name).m, v), rig, tris: tris.map((t) => ({ ...t, c: t.c.map((c) => ({ ...c, p: go(names[c.bone], c.p), n: c.n && at3(of(names[c.bone]).m, c.n), bone: names[c.bone] })) })) };
}

const loaded = new Map();
function model(name) {
  if (loaded.has(name)) return loaded.get(name);
  const b = readFileSync(join(PLAYERS, name, `${name}.mdl`)), seqs = K.sequences(b), bones = K.bones(b);
  const { tris, pose } = own(b, { seq: Math.max(0, seqs.findIndex((s) => s.name === "standard_idle")) });
  const o = pose.map((m) => (m[0].length ? [m[0][3], m[1][3], m[2][3]] : [m[3], m[7], m[11]]));
  const low = bones.map((x) => x.name.toLowerCase()), at = (...r) => low.findIndex((n) => r.some((q) => n.endsWith(q)));
  const j = {
    pelvis: at("bacino", "pelvis"), spine: [at("dorso", "spine"), at("dorso1", "spine1"), at("dorso2", "spine2"), at("dorso3", "spine3")], neck: at("collo", "neck"), head: at("testa", "head"),
    clav: { l: at("sx clavicola", "l clavicle"), r: at("dx clavicola", "r clavicle") },
    arm: { l: [at("sx braccio superiore", "l upperarm"), at("sx avambraccio", "l forearm"), at("sx mano", "l hand")], r: [at("dx braccio superiore", "r upperarm"), at("dx avambraccio", "r forearm"), at("dx mano", "r hand")] },
    leg: { l: [at("sx coscia", "l thigh"), at("sx polpaccio", "l calf"), at("sx piede", "l foot")], r: [at("dx coscia", "r thigh"), at("dx polpaccio", "r calf"), at("dx piede", "r foot")] },
  };
  const m = { bones, tris, o, j };
  loaded.set(name, m);
  return m;
}
const EYE = [4.5, 0, 4.5]; // the eyes from the head's bone, looking level

/**
 * A player on a seat { bone, pose, hip, face, foot, lean, leanDown, look, feet, splay } of the machine `veh`.
 * o.gun (manned() makes it), or o.hands { left, right }: each a point from the hip { at, dir, pole }, or "knee". o.lean, o.twist, o.head [yaw, pitch
 * down], o.feet { l, r: [forward, left, up, turned] from the seat's foot } take the place of the seat's own.
 */
export function player(name, seat, veh, o = {}) {
  const M = model(name), { j } = M, base = M.o[j.pelvis], F = about("z", seat.face ?? 0), report = {};
  const rest = (i) => sub(M.o[i], base); // a joint's place from the pelvis at rest
  const fix = new Map(); // bone -> { p (from the hip), m }
  const set = (i, p, m) => { if (i >= 0) fix.set(i, { p, m }); };
  const place = (parent, i) => { const f = fix.get(parent); return add(f.p, at3(f.m, sub(rest(i), rest(parent)))); };
  const local = (bone, p) => at3(transpose(F), sub(veh.of2 ? veh.of2(bone, p) : p, seat.hip));
  const down = o.gun?.down ?? 0, lean = o.lean ?? (seat.lean ?? 0) + (seat.leanDown ?? 0) * Math.max(0, down);
  const head = o.head ?? (o.gun ? [0, down] : seat.look ?? [0, 0]), twist = o.twist ?? 0;
  set(j.pelvis, [0, 0, 0], about("y", o.pelvis ?? seat.pelvis ?? 0));
  const S = [0.3, 0.6, 0.85, 1];
  j.spine.forEach((b, k) => set(b, place(k ? j.spine[k - 1] : j.pelvis, b), mm(about("z", twist * S[k]), about("y", lean * S[k]))));
  const top = j.spine[3], R = fix.get(top).m;
  set(j.neck, place(top, j.neck), mm(about("z", twist), about("y", lean + (head[1] - lean) * 0.35)));
  set(j.head, place(j.neck, j.head), mm(about("z", head[0]), about("y", head[1])));
  const reach = ([u, f, h], from, target, pole, hand) => {
    const la = len(sub(M.o[f], M.o[u])), lc = len(sub(M.o[h], M.o[f]));
    let d = sub(target, from);
    const L = Math.min(len(d), la + lc - 0.05); d = unit(d);
    const x = (la * la - lc * lc + L * L) / (2 * L), y = Math.sqrt(Math.max(0, la * la - x * x)), p = unit(sub(pole, mul(d, dot(pole, d))));
    const E = add(from, add(mul(d, x), mul(p, y))), W = add(from, mul(d, L));
    set(u, from, toward(sub(M.o[f], M.o[u]), sub(E, from))); set(f, E, toward(sub(M.o[h], M.o[f]), sub(W, E)));
    set(h, W, hand);
    return { short: len(sub(W, target)), joint: E, end: W, bent: Math.acos(Math.min(1, Math.max(-1, dot(unit(sub(from, E)), unit(sub(W, E)))))) / RAD };
  };
  const foot = at3(transpose(F), sub(seat.foot, seat.hip)), knees = {};
  for (const s of ["l", "r"]) {
    const g = s === "l" ? 1 : -1, off = o.feet?.[s] ?? seat.feet?.[s] ?? [0, g * 4.8, 0], ankle = M.o[j.leg[s][2]][2] + 36;
    const r = reach(j.leg[s], place(j.pelvis, j.leg[s][0]), add(foot, [off[0], off[1], off[2] + ankle]), seat.pose === "sit" ? [0.55, g * (o.splay ?? seat.splay ?? 0.14), 0.85] : [1, g * 0.12, 0], about("z", off[3] ?? g * 6));
    knees[s] = r.joint;
    if (r.short > 0.3) report[`foot_${s}`] = `short by ${r.short.toFixed(1)}`;
  }
  for (const s of ["l", "r"]) {
    const g = s === "l" ? 1 : -1, side = s === "l" ? "left" : "right";
    set(j.clav[s], place(top, j.clav[s]), R);
    const from = place(j.clav[s], j.arm[s][0]);
    let target, dir, pole = at3(R, [-0.3, g * 0.75, -0.65]);
    if (o.gun) {
      const p = local(o.gun[side].bone, o.gun[side].at), T = about("y", down);
      dir = at3(T, [1, -g * 0.15, 0]);
      target = add(p, at3(T, [-3.4, g * 0.9, 0]));
      pole = at3(about("y", lean * 0.5), [-0.35, g * 0.7, -0.62]);
    } else {
      const h = o.hands?.[side] ?? "knee";
      if (h === "knee") { target = add(knees[s], [-5.0, -g * 0.5, 5.2]); dir = [0.85, -g * 0.1, -0.35]; } else { target = h.at; dir = h.dir ?? [1, 0, -0.2]; pole = h.pole ?? pole; }
    }
    const hang = sub(M.o[j.arm[s][2]], M.o[j.arm[s][1]]); // the hand hangs on in the forearm's line at rest
    const r = reach(j.arm[s], from, target, pole, toward(hang, dir));
    report[`hand_${s}`] = `off ${r.short.toFixed(1)}, elbow ${r.bent.toFixed(0)}, ${(target[2] - from[2]).toFixed(1)} from the shoulder's height`;
  }
  // every other bone goes with its nearest parent that was placed (the fingers with the hand)
  const of = (i) => {
    if (fix.has(i)) return fix.get(i);
    const p = M.bones[i].parent, f = p < 0 ? null : of(p), r = f ? { p: add(f.p, at3(f.m, sub(rest(i), rest(p)))), m: f.m } : { p: rest(i), m: I3 };
    fix.set(i, r);
    return r;
  };
  const out = (p) => veh.of(seat.bone, add(at3(F, p), seat.hip)), turnN = (n) => veh.dir(seat.bone, at3(F, n));
  const tris = M.tris.map((t) => ({ ...t, c: t.c.map((c) => { const f = of(c.bone); return { ...c, p: out(add(f.p, at3(f.m, sub(sub(c.p, base), rest(c.bone))))), n: c.n && turnN(at3(f.m, c.n)), bone: M.bones[c.bone].name }; }) }));
  const H = fix.get(j.head), eye = add(H.p, at3(H.m, EYE));
  report.eye = out(eye).map((v) => +v.toFixed(1)).join(",");
  if (o.gun) {
    const b = local(o.gun.bone, o.gun.bore), T = about("y", down), v = sub(eye, b), l = at3(transpose(T), v);
    report.sight = `eyes ${l[2].toFixed(1)} over the barrel's line, ${l[1].toFixed(1)} beside it, ${(-l[0]).toFixed(1)} behind the grips`;
  }
  return { tris, report, eye: out(eye) };
}

/** Everything for one gunner: the machine aimed (yaw + to his left, `down` degrees below level) and the man at the gun. */
export function manned(mdl, rig, seatName, who, { skin = 0, yaw = 0, down = 0, more = {} } = {}) {
  const seat = rig.crew_points.seats.find((s) => s.name === seatName), g = rig.crew_points.guns.find((q) => q.name === seat.gun);
  const pitch = [g.axis ?? "y", down * (g.sign ?? 1)], b = rig.bones.find((q) => q.name === g.pitch), pick = (s) => rig.crew_points.grips.find((q) => q.name === `${g.name}_${s}`);
  const veh = machine(mdl, rig, { skin, aim: { [g.yaw]: ["z", yaw], [g.pitch]: pitch } });
  veh.of2 = (bone, p) => (bone === g.pitch ? add(at3(about(...pitch), sub(p, b.at)), b.at) : p); // the gun pitched, before the seat's bone turns
  const l = pick("left"), r = pick("right"), mid = mul(add(l.at, r.at), 0.5);
  return { veh, seat, gun: g, man: player(who, seat, veh, { gun: { left: l, right: r, bone: g.pitch, bore: [mid[0], mid[1], g.bore ?? mid[2]], down }, ...more }) };
}

/** The hands of a driver on his wheel, at 9 and 3 o'clock: hands for player(). */
export function atWheel(seat, w) {
  const side = [0, 1, 0], out = {};
  for (const [k, g] of [["left", 1], ["right", -1]]) {
    const rim = add(w.at, mul(side, g * w.radius)), dir = unit([0.86, -g * 0.22, 0.2]);
    out[k] = { at: sub(sub(rim, mul(dir, 3.4)), seat.hip), dir, pole: [-0.35, g * 0.6, -0.72] };
  }
  return out;
}
/** Hands on sticks or other round handles named left and right in rig.crew_points.grips (either may be missing: on the knee). */
export function atGrips(rig, seat, left, right) {
  const out = {}, F = about("z", -(seat.face ?? 0));
  for (const [k, g, n] of [["left", 1, left], ["right", -1, right]]) {
    const q = rig.crew_points.grips.find((x) => x.name === n);
    if (!q) { out[k] = "knee"; continue; }
    const dir = unit([0.9, -g * 0.12, -0.25]);
    out[k] = { at: sub(at3(F, sub(q.at, seat.hip)), mul(dir, 3.2)), dir, pole: [-0.4, g * 0.6, -0.7] };
  }
  return out;
}

/** Only what lies where f(p) >= 0; for looking in from above. */
export function cut(tris, f) {
  const out = [], lerp = (a, b, t) => ({ ...a, p: add(a.p, mul(sub(b.p, a.p), t)), u: a.u + (b.u - a.u) * t, v: a.v + (b.v - a.v) * t });
  for (const t of tris) {
    const d = t.c.map((c) => f(c.p)), poly = [];
    for (let i = 0; i < 3; i++) { const k = (i + 1) % 3; if (d[i] >= 0) poly.push(t.c[i]); if (d[i] >= 0 !== d[k] >= 0) poly.push(lerp(t.c[i], t.c[k], d[i] / (d[i] - d[k]))); }
    for (let i = 1; i + 1 < poly.length; i++) out.push({ ...t, c: [poly[0], poly[i], poly[i + 1]] });
  }
  return out;
}

/** Where the man's skin crosses the machine's: "his bone | its bone: how many edges at the middle of them". Hands and forearms are left out. */
export function touches(man, veh, { skip = /mano|avambr|hand|forearm|dito|finger/i } = {}) {
  const box = [[9e9, 9e9, 9e9], [-9e9, -9e9, -9e9]], res = new Map();
  for (const t of man.tris) for (const c of t.c) for (let k = 0; k < 3; k++) { box[0][k] = Math.min(box[0][k], c.p[k]); box[1][k] = Math.max(box[1][k], c.p[k]); }
  const near = veh.tris.filter((t) => [0, 1, 2].every((k) => Math.min(...t.c.map((c) => c.p[k])) <= box[1][k] && Math.max(...t.c.map((c) => c.p[k])) >= box[0][k]))
    .map((t) => { const [a, b, c] = t.c.map((q) => q.p); return { a, e1: sub(b, a), e2: sub(c, a), bone: t.c[0].bone }; });
  for (const t of man.tris) {
    if (skip.test(t.c[0].bone)) continue;
    for (let i = 0; i < 3; i++) {
      const p = t.c[i].p, d = sub(t.c[(i + 1) % 3].p, p);
      for (const q of near) {
        const h = cross(d, q.e2), a = dot(q.e1, h);
        if (Math.abs(a) < 1e-9) continue;
        const s = sub(p, q.a), u = dot(s, h) / a;
        if (u < 0 || u > 1) continue;
        const w = cross(s, q.e1), v = dot(d, w) / a;
        if (v < 0 || u + v > 1) continue;
        const k = dot(q.e2, w) / a;
        if (k < 0 || k > 1) continue;
        const key = `${t.c[i].bone.replace("Bip01 ", "")} | ${q.bone}`, e = res.get(key) ?? { n: 0, at: [0, 0, 0] };
        e.n++; e.at = add(e.at, add(p, mul(d, k))); res.set(key, e);
      }
    }
  }
  return [...res].map(([k, e]) => `${k}: ${e.n} at ${mul(e.at, 1 / e.n).map((v) => v.toFixed(0))}`);
}
/** Everything under a height, looked at by touches() with these: the lowest point of the man's soles, his seat. */
export const lowest = (man, re) => Math.min(...man.tris.flatMap((t) => t.c.filter((c) => re.test(c.bone)).map((c) => c.p[2])));
export const picture = (things, o) => K.render(null, { tris: things.flatMap((t) => t.tris ?? t), view: "orbit", cull: true, background: [104, 112, 122], width: 900, height: 700, ...o });
export { K };
