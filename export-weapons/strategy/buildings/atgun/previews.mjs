// The Anti-Tank Gun's sheet, from the .mdl as the game draws it, with each side's own player model at the gun:   node previews.mjs [out.png]
// (the third and the fourth side's models are looked for in H9XASH/ts/models/player, as crewpose.mjs reads every player.)
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { machine, manned, touches, lowest, picture, own, K } from "../../vehicles/lib/crewpose.mjs";
const HERE = dirname(fileURLToPath(import.meta.url)), GAME = join(HERE, "../../../../H9XASH/ts/models/h9/strategy");
const mdl = readFileSync(join(HERE, "st_atgun.mdl")), rig = JSON.parse(readFileSync(join(HERE, "rig.json"), "utf8"));
const BLUE = ["repuheavy", 3], RED = ["ins_proletarian_red", 6], YELLOW = ["hel_assault", 9], GREEN = ["vrd_assault", 12];
const rows = [], W = 800, H = 640, T = [14, 0, 34];
const at = (who, a = {}, stage = 0) => { const r = manned(mdl, rig, "gunner", who[0], { skin: who[1] + stage, ...a }); return [r.veh, r.man]; };
const gun = (skin) => machine(mdl, rig, { skin });
const other = (file, d, skin, yaw = 0) => { const c = Math.cos((yaw * Math.PI) / 180), s = Math.sin((yaw * Math.PI) / 180); const { tris } = own(readFileSync(join(GAME, file)), { seq: 0, skin }); return tris.map((t) => ({ ...t, c: t.c.map((q) => ({ ...q, p: [q.p[0] * c - q.p[1] * s + d[0], q.p[0] * s + q.p[1] * c + d[1], q.p[2] + d[2]], n: q.n && [q.n[0] * c - q.n[1] * s, q.n[0] * s + q.n[1] * c, q.n[2]] })) })); };
const row = (shots) => { const n = shots.length, w = Math.round((3 * W + 2 * 3 - (n - 1) * 3) / n); rows.push(K.tile(shots.map(([, th, o]) => picture(th, { width: w, height: H, yaw: -48, pitch: 12, zoom: 1.15, target: T, ...o })), n, shots.map(([t]) => t))); };
row([["front, a little to the side", at(BLUE), { yaw: 24, pitch: 8, zoom: 1.5 }], ["side", at(BLUE), { yaw: -90, pitch: 4, target: [32, 0, 34], zoom: 1.45 }], ["back, the soldier at the gun", at(BLUE), { yaw: 205, pitch: 16, target: [0, 0, 34], zoom: 1.35 }]]);
row([["beside the MG Tower and a tank", [...at(BLUE), other("st_tower.mdl", [0, 150, 0], 3), other("st_tank.mdl", [-60, -250, 0], 3)], { yaw: 30, pitch: 10, zoom: 1.75, target: [0, -70, 40] }], ["the same from the side", [...at(BLUE), other("st_tower.mdl", [-170, 0, 0], 3), other("st_tank.mdl", [310, 0, 0], 3)], { yaw: -90, pitch: 3, zoom: 1.75, target: [165, 0, 44] }]]);
for (const [a, b] of [[BLUE, "blue"], [RED, "red"], [YELLOW, "yellow"], [GREEN, "green"]].reduce((r, x, i) => (i % 2 ? r.at(-1).push(x) : r.push([x]), r), [])) row([a, b].flatMap(([who, n]) => [[`side ${n}`, at(who, { yaw: -12 }), { yaw: 32, pitch: 9, zoom: 1.35, target: [36, 0, 34] }], [`${n}, from behind`, at(who), { yaw: 222, pitch: 17, target: [22, 4, 38], zoom: 1.25 }]]));
row([["at the gun, close", at(BLUE), { yaw: 90, pitch: 3, zoom: 2.2, target: [-10, 0, 42] }], ["15 down", at(RED, { down: 15 }), { yaw: 90, pitch: 3, zoom: 2.0, target: [-6, 0, 40] }], ["20 up", at(GREEN, { down: -20 }), { yaw: 90, pitch: 3, zoom: 2.0, target: [-6, 0, 40] }], ["from above", at(YELLOW, { yaw: 30 }), { yaw: -60, pitch: 60, zoom: 1.2, target: [14, 6, 30] }]]);
row([["neutral, nobody at it", [gun(0)], { yaw: 32, pitch: 9, zoom: 1.35, target: [36, 0, 34] }], ["damaged", at(BLUE, {}, 1), { yaw: 32, pitch: 9, zoom: 1.35, target: [36, 0, 34] }], ["heavily damaged", at(RED, {}, 2), { yaw: 32, pitch: 9, zoom: 1.35, target: [36, 0, 34] }], ["front", at(YELLOW), { yaw: 0, pitch: 4, zoom: 1.35, target: [0, 0, 36] }]]);
if (process.env.CHECK) for (const [n, who] of [["blue", BLUE], ["red", RED], ["yellow", YELLOW], ["green", GREEN]]) for (const down of [0, 20, -25]) {
  const [veh, man] = at(who, { down });
  console.log(n, down, man.report.sight, "| left", man.report.hand_left, man.report.hand_l, "| right", man.report.hand_r, "| soles", lowest(man, /piede|foot|punta|toe/i).toFixed(1), "| lowest of all", Math.min(...man.tris.flatMap((t) => t.c.map((c) => c.p[2]))).toFixed(1), man.report.foot_l ?? "", man.report.foot_r ?? "");
  for (const t of touches(man, veh)) console.log("     ", t);
}
const w = Math.min(...rows.map((r) => r.width)), total = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(w * total * 4).fill(40);
let y = 0;
for (const r of rows) { for (let j = 0; j < r.height; j++) rgba.set(r.rgba.subarray(j * r.width * 4, j * r.width * 4 + Math.min(w, r.width) * 4), (y + j) * w * 4); y += r.height; }
writeFileSync(process.argv[2] ?? join(HERE, "previews", "sheet.png"), K.png(w, total, rgba)); console.log(w, total);
