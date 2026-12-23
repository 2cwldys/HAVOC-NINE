// The lattice girder (HAVOC 9's Rustwater set pieces): a steel truss beam, the fallen top of a relay mast. Two side frames of angle
// iron (top and bottom chords, a vertical every 32, diagonals zig-zagging between them) and plan ties across.
//   st_girder.mdl          straight: 384 long, 24 wide, 48 deep
//   st_girder_twisted.mdl  the same truss with its far end turned: a quarter turn (90 degrees) from one end to the other
// Two skins: 0 intact (grey iron, a rust bloom or two), 1 damaged (rust, chips to the bare iron, a hole).
import { bar, propMdl, trisOf, grounded, rollX } from "./lib.mjs";
import { ironRust } from "./paint.mjs";

const HALF = 192, PANEL = 32, Y = 12, LOW = 3, HIGH = 45, MEMBER = 4;
const TWIST = Math.PI / 2;

/** The truss's members as [p0, p1, w, d]: each chord, vertical, diagonal and tie, before any turn. */
function members() {
  const m = [];
  for (const s of [-1, 1]) {
    const y = s * Y;
    m.push([[-HALF, y, HIGH], [HALF, y, HIGH], MEMBER, MEMBER]);
    m.push([[-HALF, y, LOW], [HALF, y, LOW], MEMBER, MEMBER]);
    for (let x = -HALF; x <= HALF; x += PANEL) m.push([[x, y, LOW], [x, y, HIGH], MEMBER, MEMBER]);
    for (let k = 0, x = -HALF; x < HALF; k++, x += PANEL) {
      const [a, b] = k % 2 === 0 ? [LOW, HIGH] : [HIGH, LOW];
      m.push([[x, y, a], [x + PANEL, y, b], MEMBER, MEMBER]);
    }
  }
  for (let x = -HALF; x <= HALF; x += 96) m.push([[x, -Y, HIGH], [x, Y, HIGH], 3, 3]);
  m.push([[-HALF, -Y, LOW], [-HALF, Y, LOW], 3, 3], [[HALF, -Y, LOW], [HALF, Y, LOW], 3, 3]);
  return m;
}

/** The truss as one prop part: every member a bar, the whole turned about its own axis by `twist` (0 or TWIST). */
function truss(twist) {
  const at = (p) => (twist ? rollX((twist * p[0]) / (2 * HALF), 0, 24)(p) : p); // -TWIST/2 at the near end, +TWIST/2 at the far end
  return members().flatMap(([p0, p1, w, d]) => trisOf([bar(at(p0), at(p1), w, d, { bevel: 0.4 })]));
}

const make = (name, twist) => {
  const parts = grounded([{ tex: name, tris: truss(twist) }]);
  return propMdl({
    name,
    parts,
    textures: {
      [name]: {
        file: name,
        suffixes: ["", "_dmg"],
        paint: (axis, a, b, level) => ironRust(a, b, 17, level, 0.45),
      },
    },
  });
};

export function girders() {
  return [
    { prop: make("st_girder", 0), file: "st_girder.mdl" },
    { prop: make("st_girder_twisted", TWIST), file: "st_girder_twisted.mdl" },
  ];
}
