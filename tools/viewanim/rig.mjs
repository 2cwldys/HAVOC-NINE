// The Specialists' view-model arms, posed from hand targets: the gun is keyed, the right hand is fixed to it, the left
// hand is put where a clip says (on the gun, on the magazine, or in the player's eye space), and each forearm is found
// from a shoulder that stays put. TS's arms have forearms, hands and fingers and no upper arm: the shoulder is fitted to
// the donor's own idle (SMAK's shoulderFor).
//
// ORIGIN AND LICENCE: the way an arm is solved (a two-bone arm on a pole, the hand's twist shared with the forearm, both
// hands from targets) is taken from FreeMSC's assets/src/lib/kin.js and assets/src/view/twoarms.js (the same author's
// game, GPL-3.0), written again for this skeleton. GPL-3.0-or-later (tools/LICENSE-GPLV3.txt). Never in reTS/.
//
// Space: the model's own, which is the eye's: the eye at the origin, x ahead, y left, z up, one game unit each.
// "Rest" is the donor's idle at frame 0. A carrier is a matrix that takes the rest's space to where that thing is now.
import { bones as bonesOf, frameValues, boneMatrices, mul34, inverse34, shoulderFor } from "../../SMAK/src/index.mjs";
import * as A from "../../SMAK/make/animate.mjs";
import { add, sub, mul, dot, cross, len, unit, across } from "./curves.mjs";

const D = Math.PI / 180;
export const pos = (m) => [m[0][3], m[1][3], m[2][3]];
export const col = (m, c) => [m[0][c], m[1][c], m[2][c]];
export const mat = (X, Y, Z, p) => [0, 1, 2].map((r) => [X[r], Y[r], Z[r], p[r]]);
export const at34 = (m, p) => m.map((r) => r[0] * p[0] + r[1] * p[1] + r[2] * p[2] + r[3]);
export const spin34 = (m, v) => m.map((r) => r[0] * v[0] + r[1] * v[1] + r[2] * v[2]);
export const IDENTITY = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0]];
export const move = (v) => [[1, 0, 0, v[0]], [0, 1, 0, v[1]], [0, 0, 1, v[2]]];
export function turnMatrix(q, p = [0, 0, 0]) {
  const X = A.qturn(q, [1, 0, 0]), Y = A.qturn(q, [0, 1, 0]), Z = A.qturn(q, [0, 0, 1]);
  return mat(X, Y, Z, p);
}
/** A turn about a point: pitch (muzzle up), yaw (muzzle left), roll (top to the right), degrees. */
export function turnAbout([pitch, yaw, roll], pivot) {
  const q = A.qmul(A.qabout([0, 0, 1], yaw * D), A.qmul(A.qabout([0, 1, 0], -pitch * D), A.qabout([1, 0, 0], roll * D)));
  const m = turnMatrix(q);
  const p = spin34(m, pivot);
  return mat(col(m, 0), col(m, 1), col(m, 2), sub(pivot, p));
}
/** A turn in a hand's own axes, degrees: x curls it (fingers to the palm), y rolls it, z swings it sideways. */
export const ownTurn = ([x, y, z]) => turnMatrix(A.qofAngles([x * D, y * D, z * D]));
const six = (m) => [m[0][3], m[1][3], m[2][3], ...A.anglesOf(A.qofMatrix(m))];

/** A left hand laid on a place: its own point `palm` at `at`, the palm facing `faces`, the fingers along `fingers`. */
export function lay(at, faces, fingers, palm) {
  const Z = mul(unit(faces), -1);
  const Y = mul(across(fingers, Z), -1);
  const X = cross(Y, Z);
  return mat(X, Y, Z, sub(at, add(add(mul(X, palm[0]), mul(Y, palm[1])), mul(Z, palm[2]))));
}

/** The names of TS's arms, the same in eight of the ten army guns' donors (docs in README.txt). */
export const TS_ARMS = {
  L: { fore: "Bone01", hand: "Bone02", fingers: [["Bone03", "Bone04", "Bone05"], ["Bone07", "Bone08", "Bone09"], ["Bone11", "Bone12", "Bone13"], ["Bone15", "Bone16", "Bone17"], ["Bone19", "Bone20", "Bone21"]] },
  R: { fore: "Bone23", hand: "Bone24", fingers: [["Bone25", "Bone26", "Bone27"], ["Bone29", "Bone30", "Bone31"], ["Bone33", "Bone34", "Bone35"], ["Bone37", "Bone38", "Bone39"], ["Bone41", "Bone42", "Bone43"]] },
};

/**
 * The arms of v_mac10, v_ump and their kind (3ds Max's own bones): an upper arm no triangle hangs from, bones that run down their own x
 * (the right arm's down -x), and a gun that hangs from nothing. `axes` says how a bone lies: `along` to the fingers, `back` out of the
 * back of the hand, in the bone's own space. The clips never see it: a hand is always given and solved the way TS_ARMS' lie
 * (fingers down -y, the palm to -z). A grip's angles are the bones' own: here a finger curls about y.
 */
export const MAX_ARMS = {
  L: {
    fore: "Left Arm", hand: "Bone03", axes: { along: [1, 0, 0], back: [0, 0, 1] },
    fingers: [["Bone04", "Bone05", "Bone06"], ["Bone08", "Bone09", "Bone10"], ["Bone12", "Bone13", "Bone14"], ["Bone16", "Bone17", "Bone18"], ["Bone20", "Bone21", "Bone22"]],
  },
  R: {
    fore: "right arm", hand: "Bone26", axes: { along: [-1, 0, 0], back: [0, 0, -1] }, pull: 1,
    fingers: [["Bone27", "Bone28", "Bone29"], ["Bone31", "Bone32", "Bone33"], ["Bone35", "Bone36", "Bone37"], ["Bone43", "Bone44", "Bone45"], ["Bone39", "Bone40", "Bone41"]],
  },
};
/** From a bone's own axes to the ones the clips use, as a matrix on its right. */
const lying = ({ along, back } = { along: [0, -1, 0], back: [0, 0, 1] }) => {
  const Y = mul(along, -1);
  return mat(cross(Y, back), Y, back, [0, 0, 0]);
};

/**
 * The rig of a view model: its rest (idle frame 0 of the donor), the arms with their shoulders, the gun bone and what
 * hangs from it. `gun`: the gun's bone's name. `names`: TS_ARMS or MAX_ARMS. `shoulders`: { L: [x,y,z] } to put one by hand.
 * `leftFrom`: another view model's { mdl, gun } whose idle gives the left arm's shoulder, elbow and natural wrist (a pistol's
 * donor lets its left arm hang).
 */
export function rigOf(mdl, { gun, names = TS_ARMS, shoulders = {}, seq = 0, leftFrom = null }) {
  const list = bonesOf(mdl);
  const no = (n) => {
    const i = list.findIndex((b) => b.name === n);
    if (i < 0) throw new Error(`no bone ${n}`);
    return i;
  };
  const values = frameValues(mdl, seq, 0);
  const world = boneMatrices(list, values);
  const arms = {};
  for (const s of ["L", "R"]) {
    const fore = no(names[s].fore), hand = no(names[s].hand);
    const lies = lying(names[s].axes), stands = inverse34(lies);
    const restFore = mul34(world[fore], lies), restHand = mul34(world[hand], lies);
    const elbow = pos(world[fore]), wrist = pos(world[hand]);
    const foreLen = len(sub(wrist, elbow));
    const fit = shoulderFor({ elbow, fore: foreLen, side: s });
    const shoulder = shoulders[s] ?? fit.shoulder;
    const pole = sub(elbow, mul(add(shoulder, wrist), 0.5));
    arms[s] = {
      fore, hand, foreLen, upper: len(sub(elbow, shoulder)), shoulder, pole,
      fingers: names[s].fingers.map((f) => f.map(no)),
      own: values[hand].slice(0, 3), offset: spin34(stands, values[hand].slice(0, 3)), stands, pull: names[s].pull ?? 0,
      restFore, restHand, restElbow: elbow,
      inFore: mul34(inverse34(restFore), restHand),
    };
  }
  if (leftFrom) {
    const L = rigOf(leftFrom.mdl, { gun: leftFrom.gun, names, shoulders }).arms.L;
    arms.L = { ...L, fore: arms.L.fore, hand: arms.L.hand, fingers: arms.L.fingers };
  }
  return { list, no, values, world, arms, gun: no(gun), root: 0 };
}

/** The arm's frame: along the forearm, the hinge across it. */
const armBasis = (shoulder, elbow, wrist, pole) => {
  const Y = unit(sub(elbow, wrist)); // the bones run down their own -y
  const span = unit(sub(wrist, shoulder));
  const hinge = unit(cross(span, across(pole, span)));
  const X = across(hinge, Y);
  return mat(X, Y, cross(X, Y), [0, 0, 0]);
};

/** How much of a hand's roll about the forearm the forearm takes (it has no twist bone). */
const TWIST_SHARE = 0.55;

/**
 * One arm to a hand's world matrix. Returns the forearm's world matrix and what a judge wants: the wrist's bend (degrees
 * from straight), the twist between forearm and hand beyond the rest's, how far the hand is out of the arm's reach.
 */
export function solveSide(arm, handWorld, { pole = arm.pole, shoulder = arm.shoulder } = {}) {
  const wrist = pos(handWorld);
  const span = sub(wrist, shoulder), far = len(span), n = unit(span);
  const L1 = arm.upper, L2 = arm.foreLen;
  const reach = Math.min(Math.max(far, Math.abs(L1 - L2) + 0.01), (L1 + L2) * 0.9995);
  const a = (L1 * L1 - L2 * L2 + reach * reach) / (2 * reach);
  const h = Math.sqrt(Math.max(0, L1 * L1 - a * a));
  // a hand past the reach drags the shoulder after it rather than stretching a bone
  const from = add(shoulder, mul(n, far - reach));
  const elbow = add(add(from, mul(n, a)), mul(across(pole, n), h));
  const restBasis = armBasis(arm.shoulder, arm.restElbow, pos(arm.restHand), arm.pole);
  const basis = armBasis(from, elbow, wrist, pole);
  const bare = (m) => mat(col(m, 0), col(m, 1), col(m, 2), [0, 0, 0]);
  const carried = mul34(mul34(basis, inverse34(restBasis)), bare(arm.restFore));
  // the hand's turn against the forearm, beyond the rest's: its part about the forearm's length is the twist
  const now = mul34(inverse34(carried), bare(handWorld));
  const extra = A.qofMatrix(mul34(now, inverse34(bare(arm.inFore))));
  let twist = 2 * Math.atan2(extra[2], extra[0]);
  if (twist > Math.PI) twist -= 2 * Math.PI;
  if (twist < -Math.PI) twist += 2 * Math.PI;
  const turned = mul34(carried, turnMatrix(A.qabout([0, 1, 0], twist * TWIST_SHARE)));
  // the wrist lands on the hand exactly: the forearm's root is set back from it by the bone's own offset
  const root = sub(wrist, spin34(turned, arm.offset));
  const fore = mat(col(turned, 0), col(turned, 1), col(turned, 2), root);
  const bend = Math.acos(Math.max(-1, Math.min(1, dot(unit(col(handWorld, 1)), unit(col(fore, 1)))))) / D;
  return { fore, elbow: root, bend, twist: twist / D, short: Math.max(0, far - (L1 + L2) * 0.9995) };
}

/**
 * A frame's values from: gun (the carrier of the gun, from rest), left (the left hand's world matrix), parts { bone name:
 * its matrix from its rest, in the gun's own rest space }, right (the right hand's world matrix when it leaves the grip), fingers { bone number: [rx, ry, rz] radians }.
 */
export function frameOf(rig, { gun, left, right = null, parts = {}, fingers = {}, poles = {}, shoulders = {} }) {
  const { arms } = rig;
  const world = rig.world.slice();
  world[arms.R.hand] = right ?? mul34(gun, arms.R.restHand);
  world[arms.L.hand] = left;
  const said = {};
  for (const s of ["L", "R"]) {
    said[s] = solveSide(arms[s], world[arms[s].hand], { pole: poles[s], shoulder: shoulders[s] });
    world[arms[s].fore] = mul34(said[s].fore, arms[s].stands);
    world[arms[s].hand] = mul34(world[arms[s].hand], arms[s].stands);
  }
  const out = rig.values.map((v) => v.slice());
  const local = (i, w) => {
    const p = rig.list[i].parent;
    const own = six(p < 0 ? w : mul34(inverse34(world[p]), w));
    // the nearest whole turn to the rest's, so frames ease the short way
    for (let k = 3; k < 6; k++) own[k] += 2 * Math.PI * Math.round((rig.values[i][k] - own[k]) / (2 * Math.PI));
    return own;
  };
  for (const s of ["L", "R"]) {
    out[arms[s].fore] = local(arms[s].fore, world[arms[s].fore]);
    out[arms[s].hand] = [...arms[s].own, ...local(arms[s].hand, world[arms[s].hand]).slice(3)];
  }
  // a gun that does not hang from the hand is put in it; one that does is held in place against a hand that is elsewhere
  if (rig.list[rig.gun].parent !== arms.R.hand) out[rig.gun] = local(rig.gun, mul34(gun, rig.world[rig.gun]));
  else if (right) out[rig.gun] = six(mul34(inverse34(world[arms.R.hand]), mul34(gun, rig.world[rig.gun])));
  // where each part is, from its rest in the eye's space, seen from the gun, or from the part it hangs from (a belt's rounds)
  const placed = Object.fromEntries(Object.entries(parts).map(([name, m]) => [rig.no(name), mul34(m, rig.world[rig.no(name)])]));
  for (const [i, w] of Object.entries(placed)) {
    const p = rig.list[i].parent;
    out[i] = six(mul34(inverse34(placed[p] ?? rig.world[p]), w));
  }
  for (const [i, r] of Object.entries(fingers)) out[i] = [...rig.values[i].slice(0, 3), ...r];
  return { values: out, said };
}

/** Finger turns for a grip: { thumb: [[x,y,z],[x,y,z],[x,y,z]], index, middle, ring, little } degrees -> by bone number. */
const ORDER = ["thumb", "index", "middle", "ring", "little"];
export function fingersOf(rig, side, grip) {
  const out = {};
  ORDER.forEach((f, k) => {
    rig.arms[side].fingers[k].forEach((bone, j) => {
      const g = grip?.[f]?.[j];
      out[bone] = g ? g.map((v) => v * D) : rig.values[bone].slice(3);
    });
  });
  return out;
}
/** Two sets of finger turns eased by quaternion. */
export function mixFingers(a, b, t) {
  const out = {};
  for (const k of Object.keys(a)) out[k] = t <= 0 ? a[k] : t >= 1 ? b[k] : A.anglesOf(A.qslerp(A.qofAngles(a[k]), A.qofAngles(b[k]), t));
  return out;
}
