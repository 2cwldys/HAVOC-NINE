// keepout.mjs: places of a map that no generated spot may ever be in, and the check every spot script makes before it writes its file.
//
// h9_tsrp_hive's AFK room (h9_tsrp_hive\afkroom.mjs, ARP_H9Afk) is sealed and has no teleport into it, so nothing that floods a map's floor from its
// spawns and teleports reaches it. This is the check on top of that: if a script ever put a mutant's dark spot, a citizen's roam spot, a siege spot,
// a waypoint, a dumpster, a storage container or a fountain in it (or within MARGIN of it), the script stops before writing, and says which.
//
//   keptOut(map)                          the boxes of that map, [{ name, min, max }] (none for most maps)
//   refuseKeptOut(map, points, what)      throws when one of the points ([x, y, z] each) is in one of them
//   refuseKeptOutText(map, lines, what)   the same for the lines of a file: every three numbers in a row on a line are a point
import { AFK_ROOM } from "./h9_tsrp_hive/afkroom.mjs";

const MARGIN = 64;

const BOXES = {
  h9_tsrp_hive: [
    {
      name: "the AFK room (h9_tsrp_hive\\afkroom.mjs)",
      min: [AFK_ROOM.x0 - MARGIN, AFK_ROOM.y0 - MARGIN, AFK_ROOM.floor - MARGIN],
      max: [AFK_ROOM.x1 + MARGIN, AFK_ROOM.y1 + MARGIN, AFK_ROOM.top + MARGIN],
    },
  ],
};

export const keptOut = (map) => BOXES[String(map ?? "").toLowerCase()] ?? [];

const inside = (box, p) => p.every((v, a) => v >= box.min[a] && v <= box.max[a]);

export function refuseKeptOut(map, points, what) {
  const boxes = keptOut(map);
  if (!boxes.length) return;
  for (const p of points) {
    if (!Array.isArray(p) || p.length < 3 || !p.slice(0, 3).every(Number.isFinite)) continue;
    const box = boxes.find((b) => inside(b, p.slice(0, 3)));
    if (box) throw new Error(`${what}: ${p.slice(0, 3).map(Math.round).join(" ")} is in ${box.name}, where nothing may be put`);
  }
}

export function refuseKeptOutText(map, lines, what) {
  if (!keptOut(map).length) return;
  const points = [];
  for (const line of lines) {
    const text = String(line);
    if (/^\s*(\/\/|;|#)/.test(text)) continue;
    const numbers = (text.match(/-?\d+(?:\.\d+)?/g) ?? []).map(Number);
    for (let i = 0; i + 2 < numbers.length; i++) points.push(numbers.slice(i, i + 3));
  }
  refuseKeptOut(map, points, what);
}
