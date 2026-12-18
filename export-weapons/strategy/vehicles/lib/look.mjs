// The pictures every vehicle's previews.mjs draws with SMAK: what the game will draw (shape, paint, bones and poses; not its light).
//
//   const L = look(K, outFolder)
//   L.save(name, img)                         writes a PNG and prints its full path
//   L.damageGrid(mdl, view)                   every colour at every damage, and burnt: the skin numbers by the formula
//   L.merged([[mdl, { seq, move, ground }]])  several models' triangles as they stand, as one model (a player beside the vehicle)
//   L.markers(mdl, points, size)              the model with a small bright block at each point (fx points, attachments)
import { join } from "node:path";
import { writeFileSync, mkdirSync } from "node:fs";
import { COLOURS, skinOf } from "./vehicle.mjs";

export function look(K, DIR) {
  const { render, tile, png, posed, textureOf, buildMdl, indexed } = K;
  mkdirSync(DIR, { recursive: true });
  const save = (name, img) => {
    const path = join(DIR, name);
    writeFileSync(path, png(img.width, img.height, img.rgba));
    console.log(path);
    return path;
  };
  const DAMAGE = ["whole", "damaged", "heavily damaged"];
  /** Every colour at every damage (rows: neutral, MSR, Insurrection; columns: 0, 1, 2), and burnt, each labelled with its skin. */
  const damageGrid = (mdl, view = { yaw: 35, pitch: 16 }, size = [560, 400]) => {
    const shots = [], names = [];
    COLOURS.forEach((colour, c) =>
      DAMAGE.forEach((d, damage) => {
        const skin = skinOf({ colour: c, damage });
        shots.push(render(mdl, { ...view, skin, seq: 0, width: size[0], height: size[1], zoom: 1.2 }));
        names.push(`skin ${skin}: ${colour} ${d}`);
      }),
    );
    const burnt = skinOf({ burnt: true });
    shots.push(render(mdl, { ...view, skin: burnt, seq: 0, width: size[0], height: size[1], zoom: 1.2 }));
    names.push(`skin ${burnt}: burnt out`);
    return tile(shots, 3, names);
  };
  /** Models' triangles as they stand in a pose, as one model: [[mdl, { seq, move: [x, y], ground: true }]]. */
  const merged = (list) => {
    const meshes = [];
    for (const [mdl, o = {}] of list) {
      const { tris } = posed(mdl, { seq: o.seq ?? 0, skin: o.skin ?? 0 });
      const low = o.ground ? Math.min(...tris.flatMap((t) => t.c.map((c) => c.p[2]))) : 0;
      const move = o.move ?? [0, 0];
      const byTex = new Map();
      for (const t of tris) {
        if (!byTex.has(t.tex.name)) byTex.set(t.tex.name, { texture: textureOf(mdl, t.tex.name), tris: [] });
        // posed() gives the corners in the file's order, the other way round from what buildMdl takes: turned back
        byTex.get(t.tex.name).tris.push(t.c.map((c) => ({ p: [c.p[0] + move[0], c.p[1] + move[1], c.p[2] - low], uv: [c.u / t.tex.width, c.v / t.tex.height] })).reverse());
      }
      meshes.push(...byTex.values());
    }
    return buildMdl({ name: "merged.mdl", bodyparts: [{ name: "all", models: [{ name: "all", meshes }] }], quiet: true });
  };
  /** The model in its first pose with a small block at each point ([x, y, z] in the model at rest), drawn in bright magenta. */
  const markers = (mdl, points, size = 3) => {
    const base = merged([[mdl, {}]]);
    const img = { width: 16, height: 16, rgb: new Uint8Array(16 * 16 * 3).map((_, i) => [255, 40, 220][i % 3]) };
    const tex = indexed(img, "marker.bmp");
    const tris = [];
    const cube = ([x, y, z]) => {
      const v = (i) => [x + (i & 1 ? size : -size), y + (i & 2 ? size : -size), z + (i & 4 ? size : -size)];
      const faces = [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]];
      for (const f of faces) {
        const c = f.map((i) => ({ p: v(i), uv: [0.5, 0.5] }));
        tris.push([c[0], c[1], c[2]], [c[0], c[2], c[3]]);
      }
    };
    points.forEach(cube);
    const { tris: bt } = posed(base, { seq: 0 });
    const byTex = new Map();
    for (const t of bt) {
      if (!byTex.has(t.tex.name)) byTex.set(t.tex.name, { texture: textureOf(base, t.tex.name), tris: [] });
      byTex.get(t.tex.name).tris.push(t.c.map((c) => ({ p: c.p, uv: [c.u / t.tex.width, c.v / t.tex.height] })).reverse());
    }
    return buildMdl({ name: "markers.mdl", bodyparts: [{ name: "all", models: [{ name: "all", meshes: [...byTex.values(), { texture: tex, tris }] }] }], quiet: true });
  };
  return { save, damageGrid, merged, markers, render, tile };
}
