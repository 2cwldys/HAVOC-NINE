// The MG Tower's sheet, from the .mdl as the game draws it, with the side's own player model at the gun:   node previews.mjs [out.png]
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { machine, manned, touches, lowest, picture, K } from "../../vehicles/lib/crewpose.mjs";
const HERE = dirname(fileURLToPath(import.meta.url)), mdl = readFileSync(join(HERE, "new", "st_tower.mdl")), rig = JSON.parse(readFileSync(join(HERE, "new", "rig.json"), "utf8"));
if (/measure/i.test((() => { try { return readFileSync(process.env.TEMP + "/HEAVY-JOB.lock", "utf8").split("\n")[0]; } catch { return ""; } })())) { console.log("MEASURE: not started"); process.exit(2); }
const shots = [], L = [], MSR = ["repuheavy", 3], INS = ["ins_proletarian", 6];
const go = (n, who, a = {}, o = {}, stage = 0) => {
  const r = who ? manned(mdl, rig, "gunner", who[0], { skin: who[1] + stage, ...a }) : { veh: machine(mdl, rig, { skin: (o.skin ?? 0) + stage }) };
  shots.push(picture([r.veh, r.man].filter(Boolean), { width: 640, height: 640, yaw: -52, pitch: 10, zoom: 1.0, target: [2, 0, 60], ...o })); L.push(n);
  if (r.man && process.env.CHECK) { console.log(n, r.man.report.sight, r.man.report.hand_l, "soles", lowest(r.man, /piede|foot|punta/i).toFixed(1)); for (const t of touches(r.man, r.veh, { skip: /^$/ })) console.log("    ", t); }
};
const close = { yaw: -90, pitch: 3, zoom: 2.3, target: [2, 0, 94] };
go("MSR, manned", MSR); go("Insurgent, manned", INS); go("neutral, empty", null); go("MSR, from behind", MSR, {}, { yaw: 215, pitch: 18 });
go("ahead", MSR); go("turned 40", MSR, { yaw: -40 }); go("25 down", MSR, { down: 25 }); go("close, side", MSR, {}, close);
go("ahead", INS); go("turned 40", INS, { yaw: -40 }); go("25 down", INS, { down: 25 }); go("close, side", INS, {}, close);
go("45 up, close", MSR, { down: -45 }, close); go("60 down, close", INS, { down: 60 }, close); go("from the front", INS, {}, { yaw: 8, pitch: 4, zoom: 1.35, target: [0, 0, 70] }); go("from above", MSR, {}, { yaw: -60, pitch: 62, zoom: 1.2, target: [2, 0, 66] });
go("damaged", MSR, {}, {}, 1); go("heavily damaged", INS, {}, {}, 2); go("MSR, empty (a dead gunner)", null, {}, { yaw: 215, pitch: 18, skin: 3 }); go("turned to the back", INS, { yaw: 180 });
const s = K.tile(shots, 4, L); writeFileSync(process.argv[2] ?? join(HERE, "previews", "mg_tower_manned.png"), K.png(s.width, s.height, s.rgba)); console.log(s.width, s.height);
