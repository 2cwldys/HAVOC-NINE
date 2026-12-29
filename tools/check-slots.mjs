// Compares the carry slots of Apollo RP's plugins (ApolloRP_H9Slots.inc) with the game library's (reTS dlls/ts_weapon_info.cpp): node tools/check-slots.mjs
import fs from "node:fs";

const root = new URL("..", import.meta.url);
const read = (p) => fs.readFileSync(new URL(p, root), "latin1");
const lib = read("reTS/dlls/ts_weapon_info.cpp");
const ids = {};
for (const m of read("reTS/dlls/ts_weapon_info.h").matchAll(/^\s*(TSW_\w+) = (\d+)/gm)) ids[m[1]] = Number(m[2]);

const cost = [];
const base = lib.slice(lib.indexOf("kSlotCost[TSW_COUNT] = {"));
for (const m of base.slice(0, base.indexOf("};")).replace(/\/\*.*?\*\//g, "").slice(24).matchAll(/\d+/g)) cost.push(Number(m[0]));
while (cost.length < 64) cost.push(0);
// the weapons that H9 added: a copy of another one's row, and then a number of their own when they have one
const row = {};
for (const m of lib.matchAll(/s_weapon_info &(\w+) = g_weaponInfo\[(TSW_\w+)\];|^\s*(\w+) = g_weaponInfo\[(TSW_\w+)\];|^\s*(\w+)\.slotCost = (\d+);/gm)) {
  if (m[1]) row[m[1]] = ids[m[2]];
  else if (m[3] && row[m[3]] !== undefined) cost[row[m[3]]] = cost[ids[m[4]]];
  else if (m[5] && row[m[5]] !== undefined) cost[row[m[5]]] = Number(m[6]);
}

const inc = read("H9ApolloRP/base/addons/amxmodx/scripting/include/ApolloRP_H9Slots.inc");
const table = inc.slice(inc.indexOf("H9_SLOT_COST[] ="));
const ours = [...table.slice(16, table.indexOf("}")).matchAll(/\d+/g)].map((m) => Number(m[0]));
const wrong = ours.map((n, i) => (n === cost[i] ? null : `weapon ${i}: ${n} here, ${cost[i]} in the game library`)).filter(Boolean);
if (ours.length < 40 || wrong.length) {
  console.error(wrong.join("\n") || "the table was not found");
  process.exit(1);
}
console.log(`slots: ${ours.length} weapons, all as in the game library`);
