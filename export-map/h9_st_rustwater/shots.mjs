// Pictures of the compiled Rustwater, the same places every time, with the map's own light and sky (SMAK's drawMap).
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
export const PLACES = {
  "1-valley-from-msr": [[B[0] - 1800, B[1] - 5200, 7200], [1800, -2500, 0], 80],
  "2-convoy-ford-tanks": [near("convoy_ford", 1, -700, -500, 140), look("convoy_ford", 4, 80), 75],
  "3-tower-shell": [near("tower_shell", 1, -650, -550, 150), look("tower_shell", 1, 120), 80],
  "4-fallen-mast": [near("fallen_mast", 1, 900, -1000, 420), look("fallen_mast", 1, 20), 70],
  "5-derailed-cars": [near("derailed_cars", 4, 520, 380, 150), look("derailed_cars", 4, 20), 80],
  "6-checkpoint": [onR("spine", 0, 0.62, 0, 120), P.onRoad("spine", 1, 0.2).at.concat(60), 80],
  "7-commander-view": [[0, -13000, 13000], [0, 1500, 0], 75],
};
for (const [name, [from, to, fov]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  const t = Date.now();
  try {
    const img = M.drawMap(bsp, { from, to, fov, width: 1280, height: 720, brightness: 1.6, folders, entities: "game", labels: false, models: { ...MODELS_BY_NAME } });
    writeFileSync(join(dir, `${NAME}-${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}: ${((Date.now() - t) / 1000).toFixed(1)} s, mean ${Math.round(img.facts?.brightness ?? 0)}${img.facts?.missing?.length ? `, missing ${img.facts.missing.join(" ")}` : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
