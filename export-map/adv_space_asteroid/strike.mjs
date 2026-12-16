// THE ASTEROID'S FIGHTS, for build.mjs: msscript's strike entities (msscript/src/plugin/strike.cpp and death.cpp say every key), and the places
// file of the crystals and the Spice that ARP_H9Mining reads (configs/arp/maps/adv_space_asteroid/crystals.ini).
//
//   the surface       Skeleton, Ant, Beak and Hunter Mutants, placed (info_ms_monster: each comes when a player is near)
//   level 1           toxic and acid kinds; boss Cyclopus in arena a1
//   level 2           acid and alpha kinds, Brute and Huge Mutants, the Crystal kinds; boss Insane Cancer in arena a2
//   level 3           alpha kinds, Ravagers, the Crystal kinds; the final boss Tube Queen in arena a3, the end chest, and behind her the
//                     Spice vault (off the last room with air, p6)
// In the mine the monsters come in groups (info_ms_spawn, when a player comes within reach, where nobody sees them), so the adventure's
// difficulty adds to them for each player; made for a squad of 3 or 4. The rooms with air before each level (plan.mjs LOCKS) are
// checkpoints. A boss's arena shuts its gates while it lives, and the way on (the door to the next room with air) opens at its death;
// its death also powers the lift of that room (a trigger_relay to a multisource, the lift's buttons' master).
// The tough monsters carry crystals of their level now and then (the key carry), the bosses Spice; each boss's chest gives every player
// in the fight crystals (the key items): Pyrope from every boss, Voidstone from the last.
import * as P from "./plan.mjs";

const Z = { surface: null, l1: P.Z1, l2: P.Z2, l3: P.Z3 };
/** The bosses on this map: more health than their scripts' (the key health; their scripts stay as they are for other maps). */
export const BOSSES = [
  { arena: "a1", name: "boss_1", title: "Cyclopus", health: 11000, height: 320, won: "won_1", lift: 1, out: "a1_out",
    carry: "spice 1-2 35%", chest: { at: [0, 1520], items: "crystal_pyrope 1, crystal_verdite 2-3", rolls: 1 } },
  { arena: "a2", name: "boss_2", title: "Insane Cancer", health: 9000, height: 360, won: "won_2", lift: 2, out: "a2_out",
    carry: "spice 1-2 35%", chest: { at: [-2816, -620], items: "crystal_pyrope 1-2, crystal_aurite 2", rolls: 1 } },
  { arena: "a3", name: "boss_3", title: "Tube Queen", health: 14000, height: 600, won: "won_3", lift: 3, out: "a3_out", final: 1,
    carry: "spice 4-6, crystal_voidstone 1 50%", chest: { at: [640, 5260], items: "crystal_voidstone 1-2, crystal_pyrope 2", rolls: 2 } },
];
/** The doorways the exits close: the way from each boss's arena into the next room with air (build.mjs's exits table). */
export const OUT_DOORS = { a1_out: [-80, 1136, P.Z1, 80, 1152, P.Z1 + 144], a2_out: [-2896, 256, P.Z2, -2736, 272, P.Z2 + 144], a3_out: [1840, 6272, P.Z3, 2000, 6288, P.Z3 + 144] };
/** The Spice vault: off the east side of p6, the room behind the Tube Queen (only open once she is dead). */
export const VAULT = { inside: [2208, 6320, P.Z3, 2720, 6624, P.Z3 + 224], door: [2168, 6400, P.Z3, 2216, 6528, P.Z3 + 144] };
/** The Spice nodes in it, for ARP_H9Mining: two rows along its long walls. */
export const SPICE = [[2300, 6400, 30], [2460, 6380, 75], [2620, 6400, 120], [2300, 6544, 210], [2460, 6564, 255], [2620, 6544, 300]].map(([x, y, yaw]) => ({ at: [x, y, P.Z3], yaw }));

// ---- the monsters ------------------------------------------------------------------------------------------------------------------
const M = (k) => `monsters/${k}`;
// crystals the tough ones of a level carry now and then: the level's colours
const CARRY = { surface: "crystal_quartz 1 20%", l1: "crystal_azurite 1 20%, crystal_verdite 1 10%", l2: "crystal_verdite 1 20%, crystal_aurite 1 10%", l3: "crystal_aurite 1 20%, crystal_pyrope 1 8%" };
// [x, y, monster, count, carry?] groups; surface ones are single placed monsters
const SURFACE = [
  [600, 700, "ant_mutant"], [700, 760, "ant_mutant"], [-1300, 2200, "skeleton_mutant", 1, 1], [-1150, 2300, "beak_mutant"], [1500, 2600, "hunter_mutant", 1, 1],
  [1620, 2700, "ant_mutant"], [-600, 3500, "skeleton_mutant", 1, 1], [-480, 3580, "skeleton_mutant"], [2500, 1200, "beak_mutant"], [2600, 1300, "beak_mutant"],
  [-2600, 1700, "ant_mutant"], [-2500, 1800, "ant_mutant"], [-2400, 1650, "hunter_mutant", 1, 1], [2200, 4300, "skeleton_mutant", 1, 1], [-2300, 4300, "beak_mutant"],
  [3600, -100, "hunter_mutant", 1, 1], [-3700, 500, "skeleton_mutant", 1, 1], [0, 2500, "ant_mutant"], [120, 2560, "ant_mutant"], [1200, -100, "beak_mutant"],
  [-1800, 5600, "hunter_mutant", 1, 1], [1500, 5800, "skeleton_mutant", 1, 1],
  [3000, 2600, "lobber_mutant", 1, 1], [-3200, 2800, "lobber_mutant", 1, 1], // they throw rock across the open ground
];
const MINE = {
  l1: [
    [0, 3800, "ant_mutant_toxic", 3], [140, 3700, "beak_mutant_acid", 1, 1],
    [-2750, 4350, "skeleton_mutant_toxic", 2, 1], [-2650, 4250, "ant_mutant_acid", 2],
    [-2600, 2250, "hunter_mutant_toxic", 2, 1], [-2500, 2350, "crawler_mutant_toxic", 1, 1],
    [2650, 4500, "skeleton_mutant_acid", 2, 1], [2550, 4400, "soldier_ant_mutant_toxic", 1, 1],
    [2550, 2300, "ravenous_mutant_acid", 1, 1], [2450, 2400, "beak_mutant_toxic", 2],
    [-1350, 5180, "demonwing_mutant_toxic", 2], [1400, 5270, "demonwing_mutant_acid", 2], [-1250, 3030, "tube_mutant_acid", 2, 1],
    [-1500, 3880, "crawler_mutant_toxic", 1, 1], [1400, 4060, "crawler_mutant_toxic", 1, 1], [-3080, 3300, "ant_mutant_toxic", 2], [3120, 3400, "ant_mutant_acid", 2],
  ],
  l2: [
    [3000, -1100, "skeleton_mutant_acid", 2, 1], [2900, -900, "hunter_mutant_acid", 1, 1],
    [2600, -560, "brute_mutant_toxic", 1, 1], [2200, -1660, "brute_mutant", 1, 1], [1700, -560, "beak_mutant_alpha", 2, 1],
    [1200, -540, "huge_mutant_acid", 1, 1], [200, -1660, "skeleton_mutant_crystal", 2], [-300, -1660, "crawler_mutant_crystal", 2],
    [-600, -540, "brute_mutant_crystal", 1], [700, -1660, "soldier_ant_mutant_acid", 2],
    [1250, 10, "huge_mutant", 1, 1], [-450, 0, "crawler_mutant_crystal", 2], [560, -2230, "skeleton_mutant_alpha", 1, 1], [620, -2150, "soldier_ant_mutant_acid", 2],
    [2400, -300, "lobber_mutant", 1, 1], [-1000, -1100, "lobber_mutant_crystal", 1],
  ],
  l3: [
    [768, 1650, "ant_mutant_alpha", 3], [860, 1560, "skeleton_mutant_crystal", 1],
    [-1800, 2250, "ravager_mutant_acid", 1, 1], [-1700, 2350, "crawler_mutant_crystal", 2],
    [-2900, 3450, "ravager_mutant_alpha", 1, 1], [-2800, 3550, "hunter_mutant_alpha", 2, 1],
    [2350, 2250, "brute_mutant_crystal", 1], [2250, 2350, "beak_mutant_alpha", 2, 1],
    [2950, 3500, "ravager_mutant_acid", 1, 1], [2850, 3600, "skeleton_mutant_crystal", 2],
    [60, 2450, "huge_mutant_alpha", 1, 1], [-2000, 4600, "skeleton_mutant_alpha", 2, 1], [2000, 4600, "soldier_ant_mutant_alpha", 2, 1],
    [-2650, 3250, "lobber_mutant_crystal", 1], [2700, 3250, "lobber_mutant_crystal", 1],
  ],
};

/** The nearest spot to (x, y) where a monster stands in a level's cave: off the walls, room over it, not steep, not in an arena. */
function caveSpot(L, x, y, { wall = 80, head = 150, reach = 480 } = {}) {
  const arenas = P.ARENAS.filter((a) => a.at[2] === L.z);
  for (let r = 0; r <= reach; r += 24)
    for (let a = 0; a < 360; a += r ? 15 : 360) {
      const px = Math.round(x + r * Math.cos((a * Math.PI) / 180)), py = Math.round(y + r * Math.sin((a * Math.PI) / 180)), c = L.look(px, py);
      if (c.inside < wall || c.g - c.f < head || L.skip.some((s) => px > s[0] - 60 && px < s[2] + 60 && py > s[1] - 60 && py < s[3] + 60)) continue;
      if (arenas.some((q) => Math.hypot(px - q.at[0], py - q.at[1]) < q.r + 120)) continue;
      const slope = Math.hypot(L.floor(px + 24, py) - L.floor(px - 24, py), L.floor(px, py + 24) - L.floor(px, py - 24)) / 48;
      if (slope > 0.5) continue;
      return [px, py, Math.round(c.f)];
    }
  return null;
}
/** The same on the surface: open ground that is not steep, clear of the boulders and props (obstacles: [x, y, size]). */
function groundSpot(x, y, obstacles = [], reach = 800) {
  for (let r = 0; r <= reach; r += 32)
    for (let a = 0; a < 360; a += r ? 20 : 360) {
      const px = Math.round(x + r * Math.cos((a * Math.PI) / 180)), py = Math.round(y + r * Math.sin((a * Math.PI) / 180));
      if (obstacles.some((o) => Math.hypot(px - o[0], py - o[1]) < o[2] + 64)) continue;
      const slope = Math.hypot(P.ground(px + 40, py) - P.ground(px - 40, py), P.ground(px, py + 40) - P.ground(px, py - 40)) / 80;
      if (slope < 0.35) return [px, py, Math.round(P.ground(px, py))];
    }
  return null;
}
const yawTo = (from, to) => Math.round((Math.atan2(to[1] - from[1], to[0] - from[0]) * 180) / Math.PI + 360) % 360;

/**
 * The entities. b: the build's helpers { S, B, box, ent, prop, lamp, ceilingLamp, t, textures: { door, hazard, dark, screen } }.
 * Returns what the build wants to know: { counts, lifts } (lifts: the multisource names, for the lifts' buttons).
 */
export function strikeEntities(b) {
  const { S, B, ent, prop, lamp, t, textures: T } = b;
  const counts = { surface: 0, l1: 0, l2: 0, l3: 0, spawns: 0, placed: 0 };
  const levels = Object.fromEntries(P.LEVELS.map((l) => [l.id, l]));
  // a door leaf that slides up into the wall over its doorway
  const leaf = (box6, keys) => ent(S.brushEntity("func_door", [B(box6, { sides: t(T.door, (box6[5] - box6[2]) / 128), top: T.hazard, bottom: T.hazard })],
    { angles: [-90, 0, 0], speed: 200, lip: 8, movesnd: 2, stopsnd: 1, dmg: 0, wait: -1, ...keys }));

  // ---- the surface: placed monsters
  for (const [x, y, kind, , strong] of SURFACE) {
    const at = groundSpot(x, y, b.obstacles);
    if (!at) continue;
    ent(S.pointEntity("info_ms_monster", [at[0], at[1], at[2] + 16], { monster: M(kind), angles: [0, yawTo(at, [0, -2624]), 0], ...(strong ? { carry: CARRY.surface } : {}) }));
    counts.surface++; counts.placed++;
  }
  // ---- the mine: groups that come as a player comes near, out of sight
  for (const id of ["l1", "l2", "l3"]) {
    const L = levels[id];
    MINE[id].forEach(([x, y, kind, count, strong], i) => {
      const big = /brute|huge|ravager|lobber/.test(kind), at = caveSpot(L, x, y, big ? { wall: 120, head: 190 } : {});
      if (!at) { console.log(`  strike: no spot for ${kind} near ${x} ${y} on ${id}`); return; }
      const crystal = /_crystal$/.test(kind);
      ent(S.pointEntity("info_ms_spawn", [at[0], at[1], at[2] + 16], {
        targetname: `${id}_g${i + 1}`, monster: M(kind), count, when: "enter", radius: 1000, height: 420, hidden: 1, spread: big ? 96 : 56,
        angles: [0, (i * 77) % 360, 0], ...(strong && !crystal ? { carry: CARRY[id] } : {}),
      }));
      counts[id] += count; counts.spawns++;
    });
  }
  // ---- the checkpoints: the rooms with air before each level and after each boss
  for (const q of P.LOCKS) {
    const [x0, y0, z, x1, y1] = q.inside, cx = Math.round((x0 + x1) / 2), cy = Math.round((y0 + y1) / 2);
    ent(S.pointEntity("info_ms_checkpoint", [cx, cy, z + 40], { targetname: `cp_${q.id}`, radius: Math.round(Math.max(x1 - x0, y1 - y0) / 2), angles: [0, 90, 0] }));
  }
  // ---- the bosses, their gates, their way on, their chests, and the power of their lifts
  for (const boss of BOSSES) {
    const A = P.ARENAS.find((a) => a.id === boss.arena), L = P.LEVELS.find((l) => l.z === A.at[2]), floor = Math.round(L.floor(A.at[0], A.at[1]));
    const gates = A.gates.map(([x, y, z], k) => {
      const name = `${A.id}_gate${k + 1}`;
      leaf([x - 8, y - 96, z + 4, x + 8, y + 96, z + 176], { targetname: name, spawnflags: 33 }); // starts open; the toggle flag (strike.cpp)
      return name;
    });
    leaf(OUT_DOORS[boss.out], { targetname: boss.out, spawnflags: 32 }); // shut until the boss is dead
    ent(S.pointEntity("info_ms_boss", [A.at[0], A.at[1], floor + 16], {
      targetname: boss.name, monster: M(A.boss), name: boss.title, health: boss.health, radius: A.r, height: boss.height, doors: gates.join(" "), exits: boss.out,
      target: boss.won, final: boss.final ?? 0, carry: boss.carry, angles: [0, 270, 0],
    }));
    const [cx, cy] = boss.chest.at;
    ent(S.pointEntity("info_ms_strike_chest", [cx, cy, Math.round(L.floor(cx, cy)) + 2], { boss: boss.name, items: boss.chest.items, rolls: boss.chest.rolls, angles: [0, yawTo([cx, cy], A.at), 0] }));
    // the lift's power: the boss's target fires the relay, the relay turns the multisource on, the lift's buttons answer to it
    ent(S.pointEntity("trigger_relay", [A.at[0], A.at[1], floor + 64], { targetname: boss.won, target: `lift_${boss.lift}_power`, triggerstate: 1 }));
    ent(S.pointEntity("multisource", [A.at[0], A.at[1], floor + 80], { targetname: `lift_${boss.lift}_power` }));
  }
  // ---- the Spice vault's lamps and a lamp over each node (in Spice's own rust colour)
  for (const s of SPICE) lamp([s.at[0], s.at[1], s.at[2] + 48], [255, 140, 60], 90);
  return counts;
}

/** The lift's buttons (build.mjs's lifts): one inside the shaft at its head, reached from the platform; one in the room with air at its foot. */
export function liftButtons(b, L, cell) {
  const { S, B, ent, textures: T } = b, [x0, y0, x1, y1] = cell, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  const keys = { target: `lift_${L.n}`, master: `lift_${L.n}_power`, wait: 2, spawnflags: 1, sounds: 9, locked_sound: 2 };
  const button = (box6) => ent(S.brushEntity("func_button", [B(box6, { sides: T.hazard, top: T.dark, bottom: T.dark, ...box6.face })], keys));
  const top = L.top, low = L.low;
  // at the head: on the shaft's far wall from its door
  if (L.topSide === "s") button(Object.assign([cx - 14, y1 - 22, top + 52, cx + 14, y1 - 16, top + 76], { face: { south: T.screen } }));
  else button(Object.assign([x0 + 16, cy - 14, top + 52, x0 + 22, cy + 14, top + 76], { face: { east: T.screen } }));
  // at the foot: on the room's wall beside the doorway into the shaft
  if (L.bottomSide === "e") button(Object.assign([x1 + 16, cy - 112, low + 52, x1 + 22, cy - 84, low + 76], { face: { east: T.screen } }));
  else button(Object.assign([cx + 84, y0 - 22, low + 52, cx + 112, y0 - 16, low + 76], { face: { south: T.screen } }));
}

/** configs/arp/maps/adv_space_asteroid/crystals.ini: the agreed format (ARP_H9Mining reads it; docs/ARP_MINING.txt). The ore's lines come after all the crystals' and
 *  the Spice's, so that those stay where they were in the file. */
export function placesIni({ crystals, spice, ores = [], made }) {
  const n = (k) => crystals.filter((c) => c.kind === k).length, o = (k) => ores.filter((c) => c.kind === k).length;
  return [
    "; crystals.ini of adv_space_asteroid: the places of the crystals and the Spice to mine, for ARP_H9Mining (docs/ARP_MINING.txt).",
    `; Written by ${made}: change that, not this. A rebuild writes it again.`,
    ";   crystal <kind> <x> <y> <z> [yaw]     kind: quartz azurite verdite aurite pyrope voidstone; x y z the floor point it stands on",
    ";   spice <x> <y> <z> [yaw]              a Spice node (only behind the Tube Queen, in the vault off the last room with air)",
    `; ${crystals.length} crystals: ${["quartz", "azurite", "verdite", "aurite", "pyrope", "voidstone"].map((k) => `${k} ${n(k)}`).join(", ")}; ${spice.length} Spice nodes`,
    "",
    ...["surface", "l1", "l2", "l3"].flatMap((zone) => [`; ${{ surface: "the surface", l1: "level 1, the galleries", l2: "level 2, the rift", l3: "level 3, the heart" }[zone]}`,
      ...crystals.filter((c) => c.zone === zone).map((c) => `crystal ${c.kind} ${c.at.join(" ")} ${c.yaw}`), ""]),
    "; the Spice vault, behind the Tube Queen",
    ...spice.map((s) => `spice ${s.at.join(" ")} ${s.yaw}`),
    "",
    ...(ores.length ? [
      ";   ore <kind> <x> <y> <z> [yaw]         kind: iron copper tin silver titanium iridium coal",
      `; ${ores.length} ores: ${["iron", "copper", "tin", "silver", "titanium", "iridium", "coal"].map((k) => `${k} ${o(k)}`).join(", ")}`,
      "",
      ...["surface", "l1", "l2", "l3"].flatMap((zone) => ores.some((c) => c.zone === zone) ? [`; the ore of ${{ surface: "the surface", l1: "level 1", l2: "level 2", l3: "level 3" }[zone]}`,
        ...ores.filter((c) => c.zone === zone).map((c) => `ore ${c.kind} ${c.at.join(" ")} ${c.yaw}`), ""] : []),
    ] : []),
  ].join("\r\n");
}
