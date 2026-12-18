// st_tower.mdl (HAVOC 9 Strategy): the MG Tower, a short defence on a post. A sandbag ring round a steel base, four legs
// braced to a platform, a rail round it, and the gun position on top: a team-coloured housing and shield with the barrel out.
// 64 by 60 with the sandbags, 78 tall. Origin: the floor at the centre. The turret does not turn in the model (no bone
// controllers; st_build sets them for a tower, and they do nothing here). Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, sheetSteel, canvas, stageOf } from "./lib.mjs";

export function tower() {
  const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
  // the sandbag ring round the base, 24 high
  const bags = [block(-30, 30, -30, -24, 0, 24), block(-30, 30, 24, 30, 0, 24), block(-30, -24, -24, 24, 0, 24), block(24, 30, -24, 24, 0, 24)];
  const base = [block(-24, 24, -24, 24, 0, 4)];
  // the legs, the braces, the platform and its rail
  const legs = [-18, 18].flatMap((x) => [-18, 18].map((y) => bar([x, y, 4], [x, y, 50], 4, 4)));
  const braces = [
    bar([-18, -18, 12], [18, -18, 40], 2.5, 2.5), bar([18, -18, 12], [-18, -18, 40], 2.5, 2.5),
    bar([-18, 18, 12], [18, 18, 40], 2.5, 2.5), bar([18, 18, 12], [-18, 18, 40], 2.5, 2.5),
    bar([-18, -18, 12], [-18, 18, 40], 2.5, 2.5), bar([-18, 18, 12], [-18, -18, 40], 2.5, 2.5),
  ];
  const platform = [block(-24, 24, -24, 24, 50, 54)];
  const rails = [];
  for (const k of [-22, 22]) {
    rails.push(bar([-22, k, 58], [22, k, 58], 2, 2), bar([-22, k, 66], [22, k, 66], 2, 2));
    rails.push(bar([k, -22, 58], [k, 22, 58], 2, 2), bar([k, -22, 66], [k, 22, 66], 2, 2));
  }
  for (const x of [-22, 22]) for (const y of [-22, 22]) rails.push(bar([x, y, 54], [x, y, 66], 2, 2));
  // the gun position: a pedestal, the housing and shield (team-coloured), the barrel
  const pedestal = S.cyl(at(0, 0, 54), 9, 0, 6, { n: 10 });
  const housing = [block(-10, 10, -10, 10, 60, 72)];
  const shield = [block(12, 14, -14, 14, 58, 78)];
  const barrel = [bar([6, 0, 66], [34, 0, 68], 3, 3)];
  return {
    name: "st_tower",
    parts: [
      { tex: "st_tower", tris: trisOf([...base, ...legs, ...braces, ...platform, ...rails, pedestal, ...barrel]) },
      { tex: "st_tower_sand", tris: trisOf(bags) },
      { tex: "st_tower_team", tris: trisOf([...housing, ...shield]) },
    ],
    textures: {
      st_tower: tex("st_tower", (axis, a, b, f) => {
        const s = 113;
        return wear(sheetSteel(a, b, s, 0.9, 0.35), a, b, s, stageOf(f));
      }),
      st_tower_sand: tex("st_tower_sand", (axis, a, b, f) => wear(canvas(a, b, 119), a, b, 119, stageOf(f), [0.5, 0.45, 0.33])),
      st_tower_team: tex("st_tower_team", (axis, a, b, f) => panel(a, b, 127, f)),
    },
  };
}
