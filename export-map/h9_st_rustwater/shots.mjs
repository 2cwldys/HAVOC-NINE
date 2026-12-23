// Pictures of the compiled Rustwater, the same places every time, with the map's own light and sky (SMAK's drawMap), the haze or a
// sandstorm's dust laid over them by distance (AIR) as the game draws its fog.
//   node shots.mjs [folder] [name ...]      into out/renders unless a folder is given; the names pick some of PLACES (a name ending in *
//                                           picks every name it begins: storm-*)
//   SHOTS_BSP=<file.bsp> node shots.mjs ...  pictures of another compile of the map (a lighting trial's) than out/'s
//   SHOTS_GAMMA=0.5 node shots.mjs ...      the lightmap as hlrad's -gamma 0.5 would have made it (the compile's is 0.5): to choose one
// Takes ../heavy.mjs's lock: one heavy job at a time.
import { heavyLock } from "../heavy.mjs";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { constants, setPriority } from "node:os";
import { join } from "node:path";
import { GAME, K, M, NAME, OUT, REPO } from "./lib.mjs";
import * as P from "./plan.mjs";
const [dir = join(OUT, "renders"), ...only] = process.argv.slice(2);
mkdirSync(dir, { recursive: true });
heavyLock(`${NAME} renders`);
try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* default priority */ }
const raw = readFileSync(process.env.SHOTS_BSP || join(OUT, `${NAME}.bsp`)), GAMMA = Number(process.env.SHOTS_GAMMA) || 0, COMPILED_GAMMA = 0.5; // build.mjs hlrad -gamma
if (GAMMA) { // hlrad writes 256 x (light / 256) ^ gamma: undo the compile's gamma and give it this one (the clipping and -minlight aside)
  const L = M.readBsp(raw).lumps.lighting;
  for (let i = L.offset; i < L.offset + L.length; i++) raw[i] = Math.min(255, Math.round(256 * Math.pow(raw[i] / 256, GAMMA / COMPILED_GAMMA)));
}
const bsp = M.readBsp(raw);
const folders = [OUT, join(REPO, "export-weapons/strategy/ts"), join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);
const g = (x, y, up = 64) => [x, y, Math.round(P.ground(x, y)) + up];
/** name: [eye, looked at, fov] */
const B = P.BASES[0].at, onR = (id, i, t, side = 0, up = 90) => { const p = P.onRoad(id, i, t, side).at; return g(p[0], p[1], up); };
const piece = (id) => P.SETPIECES.find((q) => q.id === id);
/** The mode's barricades carry no model key: drawn by their targetname (build.mjs st_bar_<kind>); the props by their own model. */
const MODELS_BY_NAME = Object.fromEntries(Object.values(P.BARRICADES).map((b) => [`st_bar_${b.kind}`, `models/h9/strategy/${b.model}.mdl`]));
const near = (id, k, dx, dy, up) => { const it = piece(id).items[k], q = it.at ?? it.from; return g(q[0] + dx, q[1] + dy, up); }, look = (id, k, up = 60) => { const it = piece(id).items[k], q = it.at ?? it.from; return [q[0], q[1], Math.round(P.ground(q[0], q[1])) + up]; };
const L = (id) => P.LANDMARKS.find((q) => q.id === id).parts, zoneAt = (l) => P.ZONES.find((z) => z.letter === l).at;
const lm = { stack: L("furnace9").stacks[0], tower: L("coolers").towers[0], mast: L("relaymast").mast, house: L("pumpworks").house, tipple: L("railhead").tipple, slag: L("slagheaps").house, tank: L("tailings").tank, rail: L("railhead").rail };
/** Beside the Railhead's near track: the middle of its k-th piece, `off` to the line's left, `up` over the ground. */
const onTrack = (k, off, up) => { const [a, b] = L("railhead").tracks[0].pieces[k], m = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2], p = along([a, b], 0.5, off); return g(off ? p[0] : m[0], off ? p[1] : m[1], up); };
const pool = { at: P.POOLS.find((q) => q.id === "pool_s").at, z: P.poolLevel(P.POOLS.find((q) => q.id === "pool_s")) + 64 };
/** A point along a line [a, b] at t, `off` to its left. */
const along = ([a, b], t, off) => { const l = Math.hypot(b[0] - a[0], b[1] - a[1]), u = [(b[0] - a[0]) / l, (b[1] - a[1]) / l]; return [a[0] + (b[0] - a[0]) * t - u[1] * off, a[1] + (b[1] - a[1]) * t + u[0] * off]; };

/** name: [eye, looked at, fov, air] (air: "haze" the map's own ts_fog, "storm" a sandstorm's at its thickest in a match, none: clear) */
export const PLACES = {
  "1-valley-from-msr": [[B[0] - 1800, B[1] - 5200, 7200], [1800, -2500, 0], 80, "haze"],
  "2-convoy-ford-tanks": [near("convoy_ford", 1, -700, -500, 140), look("convoy_ford", 4, 80), 75, "haze"],
  "3-tower-shell": [near("tower_shell", 1, -650, -550, 150), look("tower_shell", 1, 120), 80, "haze"],
  "4-fallen-mast": [near("fallen_mast", 1, 900, -1000, 420), look("fallen_mast", 1, 20), 70, "haze"],
  "5-derailed-cars": [near("derailed_cars", 4, 520, 380, 150), look("derailed_cars", 4, 20), 80, "haze"],
  "6-checkpoint": [onR("spine", 0, 0.62, 0, 120), P.onRoad("spine", 1, 0.2).at.concat(60), 80, "haze"],
  "7-commander-view": [[0, -13000, 13000], [0, 1500, 0], 75, "haze"],
  "8-furnace-nine": [g(-2600, -2300, 380), [-200, 0, Math.round(P.ground(0, 0)) + 520], 80, "haze"],
  "9-cooling-towers": [g(lm.tower[0] + 2300, lm.tower[1] - 1500, 260), [lm.tower[0] - 500, lm.tower[1] - 700, Math.round(P.ground(lm.tower[0], lm.tower[1])) + 560], 80, "haze"],
  "10-relay-mast": [g(lm.mast[0] - 1900, lm.mast[1] - 1300, 220), [lm.mast[0] + 150, lm.mast[1] - 100, Math.round(P.ground(lm.mast[0], lm.mast[1])) + 420], 80, "haze"],
  "11-pumpworks": [g(lm.house[0] + 1500, lm.house[1] - 1700, 260), [lm.house[0] + 500, lm.house[1] - 500, Math.round(P.ground(lm.house[0], lm.house[1])) + 160], 85, "haze"],
  "12-railhead": [g(lm.tipple[0] - 1500, lm.tipple[1] - 1300, 260), [lm.tipple[0] + 300, lm.tipple[1], Math.round(P.ground(lm.tipple[0], lm.tipple[1])) + 320], 85, "haze"],
  "13-slag-heaps": [g(lm.slag[0] - 900, lm.slag[1] - 1700, 300), [lm.slag[0] + 600, lm.slag[1] - 400, Math.round(P.ground(lm.slag[0], lm.slag[1])) + 300], 85, "haze"],
  "14-tailings": [g(lm.tank[0] + 900, lm.tank[1] - 1500, 320), [lm.tank[0], lm.tank[1], Math.round(P.ground(lm.tank[0], lm.tank[1])) + 60], 80, "haze"],
  "15-firebase-halcyon": [[B[0] + 2600, B[1] + 2600, 1500], [B[0] - 300, B[1] - 400, 576], 85, "haze"],
  "16-channel-wreck": [(() => { const x = piece("channel_wreck").items[0].at[0] + 1100; return [x, Math.round(P.riverY(x)), P.RIVER.floor + 72]; })(), look("channel_wreck", 0, 40), 85, "haze"],
  "17-haul-ambush": [near("haul_ambush", 0, 500, -900, 160), look("haul_ambush", 1, 40), 80, "haze"],
  "18-furnace-in-storm": [g(-2600, -2300, 380), [-200, 0, Math.round(P.ground(0, 0)) + 520], 80, "storm"],
  "19-valley-in-storm": [onR("spine", 1, 0.5, 0, 100), [0, 0, 100], 80, "storm"],
  // the fixes' pass (2026-12-19): the Railhead's beds on their ballast shoulders, from the yard and low by the line
  "24-railhead-beds": [onTrack(12, -700, 110), onTrack(12, 0, 10), 80, "haze"],
  "25-railhead-low": [onTrack(10, -330, 60), onTrack(13, 120, 10), 85, "haze"],
  // the bases of sides 3 and 4 and the hills (2026-12-22): the whole map from straight above, each new base from the air, and from
  // Firebase Halcyon towards Emberline Post with the Halcyon Spur between them (clear air, then the map's own haze)
  "30-from-above": [[0, -600, 52000], [0, 0, 0], 90],
  "31-ashgate-post": [[P.BASES[2].at[0] + 3300, P.BASES[2].at[1] - 3000, 2500], [P.BASES[2].at[0] + 100, P.BASES[2].at[1] + 100, 560], 80, "haze"],
  "32-emberline-post": [[P.BASES[3].at[0] - 3300, P.BASES[3].at[1] + 3000, 2500], [P.BASES[3].at[0] - 100, P.BASES[3].at[1] - 100, 560], 80, "haze"],
  "33-halcyon-to-emberline": [[B[0] + 1500, B[1] + 700, 900], [P.BASES[3].at[0], P.BASES[3].at[1], 700], 55],
  "34-halcyon-to-emberline-haze": [[B[0] + 1500, B[1] + 700, 900], [P.BASES[3].at[0], P.BASES[3].at[1], 700], 55, "haze"],
  // the pool by the Halcyon Spine, on the ridge's slope: its bank from below, and over it to the ridge
  "35-pool-from-below": [g(pool.at[0] - 2300, pool.at[1] - 1500, 130), [pool.at[0], pool.at[1], pool.z], 60, "haze"],
  "36-pool-from-above": [[pool.at[0] - 1500, pool.at[1] - 2300, pool.z + 1200], [pool.at[0], pool.at[1], pool.z - 60], 65, "haze"],
  // a sandstorm rolling in over h9_weather_stormramp seconds (25), as Strategy's match draws it: 0, a quarter, half, three quarters, all
  ...Object.fromEntries([0, 0.25, 0.5, 0.75, 1].map((s, k) => [`storm-${k}`, [g(-2600, -2300, 380), [-200, 0, Math.round(P.ground(0, 0)) + 520], 80, `storm:${s}`]])),
};
// The air, drawn over the picture by each pixel's distance (drawMap's depth): the haze is the map's ts_fog (plan.mjs HAZE, linear from near to
// far); a storm is a sandstorm at its thickest as a match draws it (h9_weather_calc.h: fog from 200 to ~6,200, the sand's colour) on top
// (h9_weather_calc.h WeatherFog with F_STORMY: from 200, all of it at 200 + 1,800 at the storm's height); "storm:s" a storm s of the way in,
// its fog's amount and its sand rising together over the ramp
const HAZE_AIR = { near: P.HAZE.near, far: P.HAZE.far, color: P.HAZE.color.map((v) => v * 255), sky: 0.55 };
const stormAt = (s) => { const fog = 0.15 + 0.85 * s, span = 6000 / fog + (1800 - 6000 / fog) * s; return { near: 200, far: 200 + span, color: [176, 142, 104], sky: Math.min(1, 0.4 + s) }; };
const AIR = { haze: [HAZE_AIR], storm: [HAZE_AIR, stormAt(1)] };
const airOf = (air) => (air?.startsWith("storm:") ? [HAZE_AIR, stormAt(Number(air.slice(6)))] : AIR[air] ?? []);
function airOver(img, air) {
  for (const f of airOf(air)) for (let i = 0; i < img.width * img.height; i++) {
    const d = img.depth[i], t = d === Infinity || img.shows?.[i] === 2 ? f.sky : Math.min(1, Math.max(0, (d - f.near) / (f.far - f.near)));
    for (let k = 0; k < 3; k++) img.rgba[i * 4 + k] = Math.round(img.rgba[i * 4 + k] * (1 - t) + f.color[k] * t);
  }
  let sum = 0; for (let i = 0; i < img.width * img.height; i++) sum += (img.rgba[i * 4] + img.rgba[i * 4 + 1] + img.rgba[i * 4 + 2]) / 3;
  return sum / (img.width * img.height);
}
for (const [name, [from, to, fov, air]] of Object.entries(PLACES)) {
  if (only.length && !only.some((o) => o === name || (o.endsWith("*") && name.startsWith(o.slice(0, -1))))) continue;
  const t = Date.now();
  try {
    const img = M.drawMap(bsp, { from, to, fov, width: 1280, height: 720, brightness: 1.6, folders, entities: "game", labels: false, models: { ...MODELS_BY_NAME } });
    const lit = Math.round(img.facts?.brightness ?? 0), seen = air ? Math.round(airOver(img, air)) : lit;
    writeFileSync(join(dir, `${NAME}-${name}${GAMMA ? `-g${GAMMA}` : ""}.png`), K.png(img.width, img.height, img.rgba));
    const sight = air?.startsWith("storm:") ? `, sight ${Math.round(stormAt(Number(air.slice(6))).near + 0.85 * (stormAt(Number(air.slice(6))).far - 200))}` : "";
    console.log(`  ${name}: ${((Date.now() - t) / 1000).toFixed(1)} s, mean ${lit}${air ? `, ${seen} through the ${air}${sight}` : ""}${img.facts?.missing?.length ? `, missing ${img.facts.missing.join(" ")}` : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
