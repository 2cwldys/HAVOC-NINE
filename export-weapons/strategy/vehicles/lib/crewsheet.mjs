// node lib/crewsheet.mjs guns|tank|heli <out.png>: both sides' player models at the guns, three aims, a close side view; the buggy with its driver
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { machine, player, manned, atWheel, atGrips, picture, cut, K } from "./crewpose.mjs";
if (/measure/i.test((() => { try { return readFileSync(process.env.TEMP + "/HEAVY-JOB.lock", "utf8").split("\n")[0]; } catch { return ""; } })())) { console.log("MEASURE: not started"); process.exit(2); }
const D = fileURLToPath(new URL("../", import.meta.url)), [what, out] = process.argv.slice(2);
const W = what === "heli" ? 720 : 600, H = 500, shots = [], L = [], SIDES = [["repuheavy", 1, "MSR"], ["ins_proletarian", 2, "Insurgent"]];
/** A helicopter with every seat filled; both door guns turned the same way out, `down` degrees down. */
function crew(mdl, rig, who, skin, { yaw = 0, down = 0, other = [0, 0] } = {}) {
  const men = [], guns = rig.crew_points.guns, seats = rig.crew_points.seats, aim = {}, o = {};
  for (const g of guns) { const m = g.name.includes("_r") ? [-yaw, down] : [yaw, down]; aim[g.yaw] = ["z", m[0]]; aim[g.pitch] = [g.axis, m[1] * g.sign]; o[g.name] = m; }
  const veh = machine(mdl, rig, { skin, aim });
  let k = 0;
  for (const s of seats) {
    if (s.gun) { const [y, d] = o[s.gun]; const r = manned(mdl, rig, s.name, who, { skin, yaw: y, down: d }); men.push({ name: s.name, seat: s, man: r.man }); continue; }
    if (s.hold) { men.push({ name: s.name, seat: s, man: player(who, s, veh, { hands: atGrips(rig, s, `${s.hold}_collective`, `${s.hold}_stick`), head: [0, 4] }) }); continue; }
    k++; men.push({ name: s.name, seat: s, man: player(who, s, veh, k % 2 ? {} : { hands: { left: "knee", right: "knee" }, head: [s.face ? 0 : 25, 6] }) });
  }
  return { veh, men };
}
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
} else if (what === "heli") {
  for (const [title, m, r] of [["Transport", "heli/new/st_heli.mdl", "heli/new/source/rig.json"], ["Gunship", "gunship/st_gunship.mdl", "gunship/source/rig.json"]]) for (const [who, skin, side] of SIDES) {
    const mdl = readFileSync(D + m), rig = JSON.parse(readFileSync(D + r)), T = `${title} ${side}: `;
    const { veh, men } = crew(mdl, rig, who, skin), ppl = men.map((q) => q.man), seat = (n) => men.find((q) => q.name === n).seat.hip, P = seat("pilot"), B = seat("passenger_l"), G = seat("door_l");
    const part = (f) => [{ tris: cut(veh.tris, f) }, ...ppl], mid = (P[0] + B[0]) / 2;
    shot(`${T}from the side`, [veh, ...ppl], { yaw: 78, pitch: 6, zoom: 2.6, target: [mid + 8, 0, 60] });
    shot(`${T}through the glass`, [veh, ...ppl], { yaw: 14, pitch: 6, zoom: 4.2, target: [P[0], 0, 64] });
    shot(`${T}cut open from above`, part((p) => 74 - p[2]), { yaw: 90, pitch: 88, zoom: 2.5, target: [mid + 8, 0, 50] });
    shot(`${T}cut along the middle`, [{ tris: cut(veh.tris, (p) => 1 - p[1]) }, ...ppl.filter((_, k) => men[k].seat.hip[1] < 0)], { yaw: 90, pitch: 4, zoom: 3.1, target: [mid + 6, 0, 58] });
    for (const [n, yaw, down, y, p, z, up] of [["ahead", 0, 0, 0, 4, 5, 0], ["turned 40", -40, 0, 0, 4, 5, 0], ["45 down", 0, 45, 0, 4, 5, 0], ["ahead, from outside", 0, 0, 62, 16, 5, 0]]) {
      const c = crew(mdl, rig, who, skin, { yaw, down }), g = c.men.find((q) => q.name === "door_l").man;
      shot(`${T}door gun ${n}`, y ? [c.veh, ...c.men.map((q) => q.man)] : [{ tris: cut(c.veh.tris, (q) => G[0] + 30 - q[0]) }, g, c.men.find((q) => q.name === "door_r").man], { yaw: y, pitch: p, zoom: y ? 4.6 : 4.9, target: y ? [G[0], 24, 58] : [G[0], 0, 56] });
    }
  }
} else {
  gunner("tank", "Tank", "commander", 10, 2.4, 45);
  const [mdl, rig] = load("tank");
  for (const [yaw, n] of [[90, "left"], [180, "back"], [-90, "right"], [135, "back left"], [-135, "back right"]]) { const r = manned(mdl, rig, "commander", yaw === 180 || yaw < 0 ? "ins_proletarian" : "repuheavy", { skin: yaw === 180 || yaw < 0 ? 2 : 1, yaw, down: 0 }); shot(`turned to the ${n}`, [r.veh, r.man], { target: [-54, 25, 100], zoom: 1.7, yaw: -60, pitch: 24 }); }
}
const s = K.tile(shots, what === "heli" ? 4 : 5, L); writeFileSync(out, K.png(s.width, s.height, s.rgba)); console.log(s.width, s.height);
