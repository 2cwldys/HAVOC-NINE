// A clip: keys for the gun, the magazine, the left hand, the fingers and the moving parts, played to frames for SMAK's
// replaceSequence. GPL-3.0-or-later; see rig.mjs for the origin of the method.
//
// The left hand's and the magazine's keys each say what they ride on ("gun", "mag" or "eye"), and all keys are taken to
// the eye's space at the frame being made before they are eased: a hand between two keys on the magazine is still on it
// while it moves, and a hand let go eases off it with no pop.
import { mul34, inverse34 } from "../../SMAK/src/index.mjs";
import * as A from "../../SMAK/make/animate.mjs";
import { clampedKeys, keyedAt, keyedTurnAt, add, sub } from "./curves.mjs";
import { frameOf, fingersOf, mixFingers, turnAbout, turnMatrix, ownTurn, move, at34, pos } from "./rig.mjs";

/** Carried keys [[frame, matrix from that frame's carriers]] at f: the place of `centre` and the turn eased apart. */
function carried(keys, f, centre) {
  if (keys.length === 1) return keys[0][1];
  const at = keyedAt(keys.map(([k, m]) => [k, at34(m, centre)]), f);
  const q = keyedTurnAt(keys.map(([k, m]) => [k, A.qofMatrix(m)]), f);
  const m = turnMatrix(q);
  return [0, 1, 2].map((r) => [m[r][0], m[r][1], m[r][2], at[r] - (m[r][0] * centre[0] + m[r][1] * centre[1] + m[r][2] * centre[2])]);
}

/**
 * gunDef: { pivot: the point the gun turns about, mag: { bone, centre, axis (unit, up into the well) }, bolt: { bone, axis },
 *   trigger: { bone, pivot }, parts: { name: { bone, pivot, on } } any other moving part (a hammer, a cover, a pump, a belt's rounds),
 *   each a carrier too: a hold may ride on it by its name, holds: { name: { on, m (the hand's matrix at rest) } }, grips: { name: fingers } }
 * clip: { name, frames, fps, loops, stance: [x,y,z] or its keys (the whole view moved: gun, hands and the "eye" carrier),
 *   base: keys as the gun's, added to them (how the gun sits when nothing happens), sway(f): the same, a function,
 *   gun: [[f, [x,y,z, pitch,yaw,roll]]], rings: [{ f: curves.ring(...), by: [x,y,z,pitch,yaw,roll] }],
 *   mag: [[f, { on, slide, by: [x,y,z], turn: [pitch,yaw,roll] }]],
 *   right: as left, with holds of the right hand ("grip" is its own place on the gun), rightFingers: [[f, grip]] (no key: the donor's),
 *   left: [[f, { hold, by: [x,y,z], turn: [x,y,z] own degrees }]], fingers: [[f, grip]], trigger: [[f, 0..1]], bolt: [[f, units]],
 *   parts: { name: [[f, { on, by: [x,y,z], turn: [pitch,yaw,roll] }]] } (about the part's pivot, riding on "gun" if nothing is said) }
 */
export function play(rig, gunDef, clip) {
  const gunKeys = clampedKeys(clip.gun ?? [[0, [0, 0, 0, 0, 0, 0]]]);
  const stance = clip.stance ? clampedKeys(Array.isArray(clip.stance[0]) ? clip.stance : [[0, clip.stance]]) : () => [0, 0, 0];
  const base = clampedKeys(clip.base ?? [[0, [0, 0, 0, 0, 0, 0]]]);
  const boltKeys = clampedKeys(clip.bolt ?? [[0, 0]]);
  const trigKeys = clampedKeys(clip.trigger ?? [[0, 0]]);
  const grips = {};
  const gripOf = (n) => (grips[n] ??= fingersOf(rig, "L", gunDef.grips[n]));
  const rightGrip = (n) => fingersOf(rig, "R", n ? gunDef.grips[n] : null);
  const fingerKeys = clip.fingers ?? [[0, "guard"]];
  const { mag, holds } = gunDef;
  const frames = [], facts = [];
  for (let f = 0; f < clip.frames; f++) {
    const g = gunKeys(f);
    for (const r of clip.rings ?? []) { const k = r.f(f); r.by.forEach((v, i) => (g[i] += v * k)); }
    base(f).forEach((v, i) => (g[i] += v));
    if (clip.sway) clip.sway(f).forEach((v, i) => (g[i] += v));
    const s = stance(f);
    const gun = mul34(move(add(s, g.slice(0, 3))), turnAbout(g.slice(3), gunDef.pivot));
    const carriers = { gun, eye: move(s) };
    let magNow = gun;
    if (mag) {
      const key = (k) => mul34(carriers[k.on ?? "gun"], mul34(move(add((mag.axis).map((v) => -v * (k.slide ?? 0)), k.by ?? [0, 0, 0])), turnAbout(k.turn ?? [0, 0, 0], mag.centre)));
      magNow = carried((clip.mag ?? [[0, {}]]).map(([kf, k]) => [kf, key(k)]), f, mag.centre);
      carriers.mag = magNow;
    }
    for (const [name, p] of Object.entries(gunDef.parts ?? {})) {
      const key = (k) => mul34(carriers[k.on ?? p.on ?? "gun"], mul34(move(k.by ?? [0, 0, 0]), turnAbout(k.turn ?? [0, 0, 0], p.pivot)));
      carriers[name] = carried((clip.parts?.[name] ?? [[0, {}]]).map(([kf, k]) => [kf, key(k)]), f, p.pivot);
    }
    const handKey = (k) => {
      const h = k.hold === "grip" ? { on: "gun", m: rig.arms.R.restHand } : holds[k.hold];
      return mul34(mul34(carriers[h.on], move(k.by ?? [0, 0, 0])), mul34(h.m, ownTurn(k.turn ?? [0, 0, 0])));
    };
    // the hand's palm, not its wrist, is what is eased: a hand turns about what it holds
    const left = carried((clip.left ?? [[0, { hold: "guard" }]]).map(([kf, k]) => [kf, handKey(k)]), f, [0, -2.6, -0.4]);
    const rightHand = clip.right ? carried(clip.right.map(([kf, k]) => [kf, handKey(k)]), f, [0, -2.6, -0.4]) : null;
    const gripAt = (keys, of) => {
      let i = 0;
      while (i < keys.length - 1 && keys[i + 1][0] <= f) i++;
      const [f0, g0] = keys[i], next = keys[i + 1];
      if (!next) return of(g0);
      const u = Math.max(0, (f - f0) / (next[0] - f0));
      return mixFingers(of(g0), of(next[1]), u * u * (3 - 2 * u));
    };
    const fingers = gripAt(fingerKeys, gripOf);
    const right = gripAt(clip.rightFingers ?? [[0, null]], rightGrip);
    const pull = trigKeys(f);
    if (pull) {
      const [, a, b] = rig.arms.R.fingers[1];
      right[a] = right[a].slice(); right[b] = right[b].slice();
      const x = rig.arms.R.pull; // the axis a finger curls about
      right[a][x] += pull * 0.3; right[b][x] += pull * 0.25;
    }
    const parts = {};
    if (mag) parts[mag.bone] = mul34(inverse34(gun), magNow);
    for (const [name, p] of Object.entries(gunDef.parts ?? {})) parts[p.bone] = mul34(inverse34(gun), carriers[name]);
    if (gunDef.bolt) parts[gunDef.bolt.bone] = move(gunDef.bolt.axis.map((v) => v * boltKeys(f)));
    if (gunDef.trigger) parts[gunDef.trigger.bone] = turnAbout([-14 * pull, 0, 0], gunDef.trigger.pivot);
    const made = frameOf(rig, { gun, left, right: rightHand, parts, fingers: { ...right, ...fingers } });
    frames.push(made.values);
    facts.push({ ...made.said, gun, mag: magNow, left });
  }
  return { frames, facts };
}

/** The clip's own measures, as lines: a wrist bent past a wrist's range, a hand the arm cannot reach, the worst jump. */
export function judge(clip, facts, { bend = 62, twist = 100, short = 0.6 } = {}) {
  const out = [];
  const worst = (what, get, limit) => {
    let w = 0, at = 0;
    facts.forEach((x, f) => { const v = Math.abs(get(x)); if (v > w) { w = v; at = f; } });
    out.push(`${w > limit ? "WARN" : "ok  "} ${clip.name}: ${what} ${w.toFixed(1)} at frame ${at} (limit ${limit})`);
  };
  worst("left wrist bend, degrees", (x) => x.L.bend, bend);
  worst("left twist, degrees", (x) => x.L.twist, twist);
  worst("left hand out of reach, units", (x) => x.L.short, short);
  worst("right wrist bend, degrees", (x) => x.R.bend, bend);
  worst("right hand out of reach, units", (x) => x.R.short, 6);
  // the forearm flipped over: a hand's turn taken past half a turn comes out on the other side (give a key between, turned the way it should go)
  let flip = 0, flipAt = 0;
  for (let f = 1; f < facts.length; f++) { const d = Math.abs(facts[f].L.twist - facts[f - 1].L.twist); if (d > flip) { flip = d; flipAt = f; } }
  out.push(`${flip > 60 ? "WARN" : "ok  "} ${clip.name}: left forearm's fastest turn ${flip.toFixed(0)} degrees in one frame, at ${flipAt} (limit 60)`);
  // a pop: a step far longer than the ones on both sides of it
  let pop = 0, popAt = 0;
  for (let f = 2; f < facts.length - 1; f++) {
    const step = (k) => Math.hypot(...sub(pos(facts[k].left), pos(facts[k - 1].left)));
    const over = step(f) - Math.max(step(f - 1), step(f + 1)) * 1.6;
    if (over > pop) { pop = over; popAt = f; }
  }
  out.push(`${pop > 0.7 ? "WARN" : "ok  "} ${clip.name}: left hand's worst lone jump ${pop.toFixed(2)} units at frame ${popAt}`);
  return out;
}
