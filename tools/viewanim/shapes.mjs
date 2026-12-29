// Small shapes every gun's build/anims.mjs uses: a hand laid on a place, a magazine rocked about its lip, a breath, a stance's
// change. GPL-3.0-or-later; the origin of the method is in rig.mjs.
import { mat, turnAbout, at34 } from "./rig.mjs";
import { unit, cross, mul, sub, add, dot } from "./curves.mjs";

/** A left hand laid on a place: `palm` (hand's own point) at `at`, the palm facing `faces`, the fingers along `fingers`. */
export const lay = (at, faces, fingers, palm) => {
  const Z = mul(unit(faces), -1);
  const Y = mul(unit(sub(fingers, mul(Z, dot(fingers, Z)))), -1);
  const X = cross(Y, Z);
  return mat(X, Y, Z, sub(at, add(add(mul(X, palm[0]), mul(Y, palm[1])), mul(Z, palm[2]))));
};

/** A magazine's key turned `degrees` (its foot forward) about its `lip` in place of its `centre`; `more`: the rest of the key. */
export const rocked = (degrees, lip, centre, more = {}) => {
  const turn = [degrees, 0, 0];
  return { ...more, turn, by: add(sub(lip, at34(turnAbout(turn, centre), lip)), more.by ?? [0, 0, 0]) };
};

/** One breath in `frames` frames, for a looping idle's `sway`: the gun's six values, `size` 1 a rifle at the hip. */
export const breath = (size, frames = 90) => (f) => {
  const u = (2 * Math.PI * f) / frames;
  const s = Math.sin(u) - 0.18 * Math.sin(2 * u), late = Math.sin(u - 0.9), side = Math.sin(u + 1.9);
  return [0.03 * late, 0.05 * side, 0.11 * s, 0.32 * late, 0.16 * side, 0.4 * Math.sin(u - 0.5)].map((v) => v * size);
};

/** A direction seen by the eye while the gun is turned [pitch, yaw, roll], as the gun's own space at rest has it (what `lay` wants). */
export const seenAt = (turn, v) => {
  const m = turnAbout(turn, [0, 0, 0]);
  return [0, 1, 2].map((c) => m[0][c] * v[0] + m[1][c] * v[1] + m[2][c] * v[2]);
};
