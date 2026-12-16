// THE DERELICT'S FIGHTS, for build.mjs: msscript's strike entities (msscript/src/plugin/strike.cpp says every key).
// Lighter than the asteroid on purpose (the owner, 2026-12-15: a squad should get round it decently): the hive's plain mutants only, no
// toxic, acid or alpha kinds, small groups, and one boss with less health than any of the asteroid's.
//
//   the hangar          a few placed mutants along its walls, never on a pad (info_ms_monster: each comes when a player is near)
//   deck 1              the cargo hold and the crew quarters: a group each, out of a closet off the room, out of sight
//   deck 2              engineering and the corridor to the bridge: a group each, the same way
//   the bridge          the boss, a Huge Mutant that was the captain; its doorway shuts while it lives, the cabin behind it opens at
//                       its death and holds the chest
//   checkpoints         the shelter (where a beam-down arrives) and the med bay, both with air
import * as P from "./plan.mjs";

const M = (k) => `monsters/${k}`;
/** The one boss. Huge Mutant's own health is 1,100-1,400; the asteroid's bosses have 9,000-14,000. */
export const BOSS = { name: "boss_captain", title: "The Captain", monster: "huge_mutant", health: 4000, chest: { items: "", rolls: 1 } };
/** Placed in the hangar: [x, y, monster], all by the walls, clear of the pads (plan.mjs BAYS). */
const HANGAR = [[-1380, -1250, "ant_mutant"], [-1300, -1240, "ant_mutant"], [1380, 1240, "beak_mutant"], [1100, -1290, "skeleton_mutant"], [-1380, 1240, "ant_mutant"]];
/** The groups: a closet of plan.mjs CLOSETS each, [closet, monster, count, the room it watches]. */
const GROUPS = [
  ["cargo", "ant_mutant", 3, P.CARGO], ["cargo", "crawler_mutant", 1, P.CARGO],
  ["quarters", "skeleton_mutant", 2, P.QUARTERS],
  ["engine", "hunter_mutant", 2, P.ENGINE], ["engine", "stealth_mutant", 1, P.ENGINE],
  ["corridor", "beak_mutant", 2, P.CORRIDOR],
];
const mid = (b) => [Math.round((b[0] + b[3]) / 2), Math.round((b[1] + b[4]) / 2), b[2]];
const yawTo = (from, to) => Math.round((Math.atan2(to[1] - from[1], to[0] - from[0]) * 180) / Math.PI + 360) % 360;

/**
 * The entities. b: the build's helpers { S, B, ent, t, textures: { door, hazard } }.
 * Returns the counts, for the build's line.
 */
export function strikeEntities(b) {
  const { S, B, ent, t, textures: T } = b;
  const counts = { placed: 0, groups: 0, monsters: 0 };
  // a door leaf that slides up into the wall over its doorway
  const leaf = (box6, keys) => ent(S.brushEntity("func_door", [B(box6, { sides: t(T.door, (box6[5] - box6[2]) / 128), top: T.hazard, bottom: T.hazard })],
    { angles: [-90, 0, 0], speed: 200, lip: 8, movesnd: 2, stopsnd: 1, dmg: 0, wait: -1, ...keys }));

  // ---- the hangar
  for (const [x, y, kind] of HANGAR) {
    ent(S.pointEntity("info_ms_monster", [x, y, P.FLOOR + 16], { monster: M(kind), angles: [0, yawTo([x, y], [0, 1300]), 0] }));
    counts.placed++; counts.monsters++;
  }
  // ---- the groups: they come as a player comes within reach of the room, from its closet, where nobody sees them come
  GROUPS.forEach(([closet, kind, count, room], i) => {
    const at = mid(P.CLOSETS[closet]), [x0, y0, , x1, y1] = room, reach = Math.round(Math.max(x1 - x0, y1 - y0) * 0.7);
    ent(S.pointEntity("info_ms_spawn", [at[0], at[1] + (i % 2 ? 24 : -24), at[2] + 16], {
      targetname: `g${i + 1}_${closet}`, monster: M(kind), count, when: "enter", radius: reach, height: 200, hidden: 1, spread: 40,
      angles: [0, yawTo(at, mid(room)), 0],
    }));
    counts.groups++; counts.monsters += count;
  });
  // ---- the checkpoints: the shelter and the med bay, the rooms with air
  for (const [name, q] of [["cp_shelter", P.SHELTER], ["cp_medbay", P.MEDBAY]]) {
    const c = mid(q);
    ent(S.pointEntity("info_ms_checkpoint", [c[0], c[1], c[2] + 40], { targetname: name, radius: Math.round(Math.max(q[3] - q[0], q[4] - q[1]) / 2), angles: [0, 90, 0] }));
  }
  // ---- the boss on the bridge: its doorway (open until it fights) and the cabin's door (shut until it is dead)
  const w = P.WAYS.corridorBridge, c = P.WAYS.bridgeCabin;
  leaf([w[0], 6302, w[2] + 4, w[3], 6314, w[5]], { targetname: "bridge_gate", spawnflags: 33 }); // starts open; the toggle flag (strike.cpp)
  leaf([c[0], 7102, c[2] + 4, c[3], 7114, c[5]], { targetname: "cabin_door", spawnflags: 32 });
  // The fight starts when a player comes within `reach` of the boss (flat), and the gate shuts behind them: that must happen inside the
  // bridge, well past the doorway, or the gate shuts in their face (the owner found it so, 2026-12-15: a radius of 640 from the bridge's
  // middle reached 174 back into the corridor). The boss stands in front of the captain's chair, and the fight begins 80 past the doorway.
  // Once it runs, a player stays in it within reach + 192 with a clear line (strike.cpp ST_FIGHT_REACH): all the bridge but its far corners.
  const bz = P.BRIDGE[2], at = [0, 6820, bz], inside = w[4] + 16 + 64, reach = at[1] - inside;
  if (reach < 300) throw new Error(`the boss's reach (${reach}) is too small for the bridge`);
  ent(S.pointEntity("info_ms_boss", [at[0], at[1], at[2] + 16], {
    targetname: BOSS.name, monster: M(BOSS.monster), name: BOSS.title, health: BOSS.health, radius: reach, height: 240,
    doors: "bridge_gate", exits: "cabin_door", final: 1, angles: [0, 270, 0],
  }));
  counts.monsters++;
  const cab = P.CABIN, chest = [0, cab[4] - 60, cab[2]];
  ent(S.pointEntity("info_ms_strike_chest", [chest[0], chest[1], chest[2] + 2], { boss: BOSS.name, rolls: BOSS.chest.rolls, ...(BOSS.chest.items ? { items: BOSS.chest.items } : {}), angles: [0, 270, 0] }));
  return counts;
}
