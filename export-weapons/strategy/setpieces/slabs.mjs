// The concrete slabs (HAVOC 9's Rustwater set pieces): a fallen wall or floor slab, 256 by 128 by 24, with the rebar sticking out of
// its broken edge. Two shapes, both lying flat on the ground:
//   st_slab_a.mdl  a slab with its far end broken: the slab is 232 long and the rebar runs out 24 past the break (7 bars, the outer
//                  two bent up at their ends)
//   st_slab_b.mdl  an L-shaped slab: a corner broke off, leaving the notch, and the rebar runs out of both broken edges
// Two skins: 0 intact (soot and the grey aggregate), 1 damaged (cracks, chips to the aggregate, scorch, a hole).
import { block, bar, trisOf, propMdl, grounded } from "./lib.mjs";
import { concreteOf, ironRust } from "./paint.mjs";

const SKINS = ["", "_dmg"];
const cast = (solids) => trisOf(solids);

function slabA() {
  const concreteParts = [block(-128, 104, -64, 64, 0, 24, { bevel: 1.5 })];
  const rebar = [];
  for (let k = 0; k < 7; k++) {
    const y = -54 + 18 * k;
    rebar.push(bar([100, y, 12], [124, y, 12], 2.4, 2.4));
    rebar.push(bar([122, y, 12], [128, y, 20], 2.4, 2.4, { bevel: 0.3 })); // the bent tip: a hook up
  }
  return grounded([
    { tex: "st_slab_a", tris: cast(concreteParts) },
    { tex: "st_slab_a_rebar", tris: cast(rebar) },
  ]);
}

function slabB() {
  const concreteParts = [block(-128, 128, -64, -8, 0, 24, { bevel: 1.5 }), block(-128, -24, -8, 64, 0, 24, { bevel: 1.5 })];
  const rebar = [];
  for (const y of [16, 32, 48]) { // out of the broken face at x = -24
    rebar.push(bar([-26, y, 12], [-4, y, 12], 2.4, 2.4));
    rebar.push(bar([-6, y, 12], [0, y, 20], 2.4, 2.4, { bevel: 0.3 }));
  }
  for (const x of [24, 56, 88, 112]) { // out of the broken face at y = -8
    rebar.push(bar([x, -10, 12], [x, 2, 12], 2.4, 2.4));
    rebar.push(bar([x, 0, 12], [x, 6, 20], 2.4, 2.4, { bevel: 0.3 }));
  }
  return grounded([
    { tex: "st_slab_b", tris: cast(concreteParts) },
    { tex: "st_slab_b_rebar", tris: cast(rebar) },
  ]);
}

const make = (name, parts) =>
  propMdl({
    name,
    parts,
    textures: {
      [name]: { file: name, suffixes: SKINS, paint: (axis, a, b, level) => concreteOf(a, b, 41, level) },
      [`${name}_rebar`]: { file: `${name}_rebar`, suffixes: SKINS, paint: (axis, a, b, level) => ironRust(a, b, 43, level, 0.7) },
    },
  });

export function slabs() {
  return [
    { prop: make("st_slab_a", slabA()), file: "st_slab_a.mdl" },
    { prop: make("st_slab_b", slabB()), file: "st_slab_b.mdl" },
  ];
}
