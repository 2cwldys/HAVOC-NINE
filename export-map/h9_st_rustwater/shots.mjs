// Pictures of the compiled Rustwater, the same places every time, with the map's own light and sky (SMAK's drawMap), the haze or a
// sandstorm's dust laid over them by distance (AIR) as the game draws its fog.
//   node shots.mjs [folder] [name ...]      into out/renders unless a folder is given; the names pick some of PLACES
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
const bsp = M.readBsp(readFileSync(join(OUT, `${NAME}.bsp`)));
const folders = [OUT, join(REPO, "export-weapons/strategy/ts"), join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);
const g = (x, y, up = 64) => [x, y, Math.round(P.ground(x, y)) + up];
/** name: [eye, looked at, fov] */
const B = P.BASES[0].at, onR = (id, i, t, side = 0, up = 90) => { const p = P.onRoad(id, i, t, side).at; return g(p[0], p[1], up); };
const piece = (id) => P.SETPIECES.find((q) => q.id === id);
/** The mode's barricades carry no model key: drawn by their targetname (build.mjs st_bar_<kind>); the props by their own model. */
const MODELS_BY_NAME = Object.fromEntries(Object.values(P.BARRICADES).map((b) => [`st_bar_${b.kind}`, `models/h9/strategy/${b.model}.mdl`]));
const near = (id, k, dx, dy, up) => { const it = piece(id).items[k], q = it.at ?? it.from; return g(q[0] + dx, q[1] + dy, up); }, look = (id, k, up = 60) => { const it = piece(id).items[k], q = it.at ?? it.from; return [q[0], q[1], Math.round(P.ground(q[0], q[1])) + up]; };
const L = (id) => P.LANDMARKS.find((q) => q.id === id).parts, zoneAt = (l) => P.ZONES.find((z) => z.letter === l).at;
const lm = { stack: L("furnace9").stacks[0], tower: L("coolers").towers[0], mast: L("relaymast").mast, house: L("pumpworks").house, tipple: L("railhead").tipple, slag: L("slagheaps").house, tank: L("tailings").tank };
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
};
// The air, drawn over the picture by each pixel's distance (drawMap's depth): the haze is the map's ts_fog (plan.mjs HAZE, linear from near to
// far); a storm is a sandstorm at its thickest as a match draws it (h9_weather_calc.h: fog from 200 to ~6,200, the sand's colour) on top
const AIR = { haze: [{ near: P.HAZE.near, far: P.HAZE.far, color: P.HAZE.color.map((v) => v * 255), sky: 0.55 }], storm: [{ near: P.HAZE.near, far: P.HAZE.far, color: P.HAZE.color.map((v) => v * 255), sky: 0.55 }, { near: 200, far: 6200, color: [176, 142, 104], sky: 1 }] };
function airOver(img, air) {
  for (const f of AIR[air] ?? []) for (let i = 0; i < img.width * img.height; i++) {
    const d = img.depth[i], t = d === Infinity || img.shows?.[i] === 2 ? f.sky : Math.min(1, Math.max(0, (d - f.near) / (f.far - f.near)));
    for (let k = 0; k < 3; k++) img.rgba[i * 4 + k] = Math.round(img.rgba[i * 4 + k] * (1 - t) + f.color[k] * t);
  }
  let sum = 0; for (let i = 0; i < img.width * img.height; i++) sum += (img.rgba[i * 4] + img.rgba[i * 4 + 1] + img.rgba[i * 4 + 2]) / 3;
  return sum / (img.width * img.height);
}
for (const [name, [from, to, fov, air]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  const t = Date.now();
  try {
    const img = M.drawMap(bsp, { from, to, fov, width: 1280, height: 720, brightness: 1.6, folders, entities: "game", labels: false, models: { ...MODELS_BY_NAME } });
    const lit = Math.round(img.facts?.brightness ?? 0), seen = air ? Math.round(airOver(img, air)) : lit;
    writeFileSync(join(dir, `${NAME}-${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}: ${((Date.now() - t) / 1000).toFixed(1)} s, mean ${lit}${air ? `, ${seen} through the ${air}` : ""}${img.facts?.missing?.length ? `, missing ${img.facts.missing.join(" ")}` : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
