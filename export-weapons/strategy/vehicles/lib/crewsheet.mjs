// node lib/crewsheet.mjs guns|tank <out.png>: both sides' player models at the guns, three aims, a close side view; the buggy with its driver
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { machine, player, manned, atWheel, picture, cut, K } from "./crewpose.mjs";
if (/measure/i.test((() => { try { return readFileSync(process.env.TEMP + "/HEAVY-JOB.lock", "utf8").split("\n")[0]; } catch { return ""; } })())) { console.log("MEASURE: not started"); process.exit(2); }
const D = fileURLToPath(new URL("../", import.meta.url)), [what, out] = process.argv.slice(2);
const W = 600, H = 500, shots = [], L = [], SIDES = [["repuheavy", 1, "MSR"], ["ins_proletarian", 2, "Insurgent"]];
const load = (v) => [readFileSync(`${D}${v}/new/st_${v}.mdl`), JSON.parse(readFileSync(`${D}${v}/source/rig.json`))];
const shot = (n, th, o) => { shots.push(picture(th, { width: W, height: H, ...o })); L.push(n); };
function gunner(v, title, seat, dn, zoom, up) {
  const [mdl, rig] = load(v);
  for (const [who, skin, side] of SIDES) {
    const S = rig.crew_points.seats.find((s) => s.name === seat), c = [S.hip[0] + 14, S.hip[1], S.hip[2] + 4];
    const go = (n, yaw, down, o) => { const r = manned(mdl, rig, seat, who, { skin, yaw, down }); shot(`${title} ${side}: ${n}`, [r.veh, r.man], { target: c, zoom, yaw: -72, pitch: 10, ...o }); };
    go("ahead", 0, 0); go("turned 40", -40, 0); go(`${dn} down`, 0, dn);
    go("close, side", 0, 0, { yaw: -90, pitch: 3, zoom: zoom * 2.1, target: [S.hip[0] + 11, S.hip[1], S.hip[2] + 17] });
    if (v === "buggy") {
      const d = rig.crew_points.seats.find((s) => s.name === "driver"), veh = machine(mdl, rig, { skin });
      shot(`driver ${side}`, [veh, player(who, d, veh, { hands: atWheel(d, rig.crew_points.wheels[0]) })], { target: [d.hip[0] + 8, d.hip[1], d.hip[2] + 12], zoom: 4, yaw: 62, pitch: 14 });
    } else if (up) go(`${up} up`, 0, -up);
    else go("from behind", 0, 0, { yaw: -155, pitch: 16 });
  }
}
if (what === "guns") {
  gunner("buggy", "Buggy", "gunner", 10, 2.4); gunner("truck", "Truck", "gunner", 25, 2.4); gunner("apc", "APC", "gunner", 25, 2.4);
  const [mdl, rig] = load("arty"), S = rig.crew_points.seats.find((s) => s.name === "gunner"), g = rig.crew_points.grips;
  for (const [who, skin, side] of SIDES) {
    const veh = machine(mdl, rig, { skin }), h = {};
    for (const [k, i, s] of [["left", 0, 1], ["right", 1, -1]]) h[k] = { at: [g[i].at[0] - S.hip[0] - 3.6, g[i].at[1] - S.hip[1], g[i].at[2] - S.hip[2] + 1.6], dir: [1, -s * 0.12, -0.12], pole: [-0.25, s * 0.95, 0.12] };
    const man = player(who, S, veh, { hands: h }), c = [S.hip[0], S.hip[1], S.hip[2] + 12];
    shot(`Artillery ${side}: whole`, [veh, man], { target: [S.hip[0] + 20, 0, 85], zoom: 1.0, yaw: -60, pitch: 12 });
    shot("hands on the ring, front", [veh, man], { target: c, zoom: 5.4, yaw: 30, pitch: 14 });
    shot("side", [veh, man], { target: c, zoom: 5.4, yaw: -90, pitch: 5 });
    const half = { tris: cut(veh.tris, (q) => q[1] - 6) };
    shot("house cut open: boots on the floor", [half, man], { target: [S.hip[0] - 4, S.hip[1], 104], zoom: 3.6, yaw: -90, pitch: 3 });
    shot("from behind", [veh, man], { target: c, zoom: 4, yaw: 205, pitch: 16 });
  }
} else {
  gunner("tank", "Tank", "commander", 10, 2.4, 45);
  const [mdl, rig] = load("tank");
  for (const [yaw, n] of [[90, "left"], [180, "back"], [-90, "right"], [135, "back left"], [-135, "back right"]]) { const r = manned(mdl, rig, "commander", yaw === 180 || yaw < 0 ? "ins_proletarian" : "repuheavy", { skin: yaw === 180 || yaw < 0 ? 2 : 1, yaw, down: 0 }); shot(`turned to the ${n}`, [r.veh, r.man], { target: [-54, 25, 100], zoom: 1.7, yaw: -60, pitch: 24 }); }
}
const s = K.tile(shots, 5, L); writeFileSync(out, K.png(s.width, s.height, s.rgba)); console.log(s.width, s.height);
