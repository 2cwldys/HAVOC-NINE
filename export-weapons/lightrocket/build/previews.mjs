// The light rocket launcher's pictures from the built models: previews\sheet.png, and its weapon bar icon.   node previews.mjs [--models <folder>]
import { readFileSync, writeFileSync } from "node:fs"; import { fileURLToPath } from "node:url"; import { join } from "node:path";
import { K, A, rig } from "../../satchel/build/lib.mjs"; import { own, playerOf } from "../../satchel/build/hands3.mjs"; import { stand, AIM } from "./pose.mjs"; import { icon } from "../../satchel/build/icon.mjs"; import { at } from "./hold.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url)), a = process.argv.slice(2), dir = a.includes("--models") ? a[a.indexOf("--models") + 1] : here("../ts/models/h9");
const [v, p, w] = ["v", "p", "w"].map((k) => readFileSync(join(dir, `${k}_lightrocket.mdl`))), BG = [104, 100, 96], W = 960, H = 540, SIDE = ["neutral", "blue", "red"];
const rows = [], row = (list) => rows.push(K.tile(list.map((x) => x[1]), list.length, list.map((x) => x[0])));
const eye = (seq, frame, skin = 0, m = v) => K.render(m, { view: "first", screen: "16:9", fov: 90, width: W, height: H, seq, frame, skin });
row([0, 1, 2].map((s) => [`in the hands: ${SIDE[s]}`, eye(0, 0, s)]));
row([["shoot: the kick", eye(2, 4)], ["reload 1: the empty tube swung away", eye(4, 13)], ["reload 2: thrown", eye(4, 16)]]);
row([["reload 3: a full one, pushed together", eye(4, 52)], ["reload 4: pulled open", eye(4, 67)], ["reload 5: the sight unfolds", eye(4, 74)]]);
const arms = own(v, { pose: A.matricesOf(rig, at({})) }).tris, bare = arms.filter((t) => !K.HANDS.test(t.tex?.name ?? ""));
row([["the tube", K.render(null, { view: "orbit", yaw: 95, pitch: 8, tris: bare, width: W, height: H * 1.1, zoom: 1.75, background: BG })], ["from behind", K.render(null, { view: "orbit", yaw: 145, pitch: 22, tris: bare, width: W, height: H * 1.1, zoom: 1.75, background: BG })], ["from ahead", K.render(null, { view: "orbit", yaw: 35, pitch: 14, tris: bare, width: W, height: H * 1.1, zoom: 1.75, background: BG })]]);
for (const [pl, skin] of [["RepuHeavy", 1], ["ins_proletarian_red", 2]]) { const tris = stand(playerOf(pl), p, { ...AIM, skin }); row([[40, "from the front"], [90, "from the left"], [320, "from the right"]].map(([yaw, n]) => [`${pl === "RepuHeavy" ? "Republic" : "Insurgent"}: ${n}`, K.render(null, { view: "orbit", yaw, pitch: 8, tris, width: W, height: 900, zoom: 1.35, target: [6, 0, 6], background: BG })])); }
const heavy = readFileSync(here("../../../H9XASH/ts/models/h9/v_mechrocket.mdl"));
row([["on the floor", K.render(null, { view: "orbit", yaw: 120, pitch: 30, tris: own(w, { seq: 0, frame: 0, skin: 1 }).tris, width: W, height: H, zoom: 1.4, background: BG })], ["for comparison: the Heavy's four-rocket launcher", eye(0, 0, 0, heavy)], ["and the light one", eye(0, 0, 0)]]);
row([["weapon bar icon (4 times its size)", icon(own(p, { seq: 0, frame: 0 }).tris.map((t) => ({ ...t, c: t.c.map((c) => ({ ...c, p: [-c.p[0], c.p[1], c.p[2]] })) })), { view: "orbit", yaw: 90, pitch: 0 }, here("../ts/sprites/weapons/lightrocket.spr"), here("../previews/hud_lightrocket.png"))]]);
const wide = Math.max(...rows.map((r) => r.width)), high = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(wide * high * 4).fill(30); let y = 0;
for (const r of rows) { for (let j = 0; j < r.height; j++) rgba.set(r.rgba.subarray(j * r.width * 4, (j + 1) * r.width * 4), ((y + j) * wide) * 4); y += r.height; }
for (let i = 3; i < rgba.length; i += 4) rgba[i] = 255;
writeFileSync(here("../previews/sheet.png"), K.png(wide, high, rgba));
