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
export const PLACES = {
  "1-valley-from-msr": [[B[0] - 1200, B[1] - 3600, 5200], [1200, -1500, 0], 80],
  "2-convoy-ford": [onR("spine", 2, 0.02, 120, 110), [0, 300, 300], 80],
  "3-channel-to-bridge": [g(-9200, P.riverY(-9200), 72), [-13091, P.riverY(-13091), -120], 80],
  "4-checkpoint-pumpworks": [onR("spine", 0, 0.6, 0, 120), P.onRoad("spine", 1, 0.25).at.concat(60), 80],
  "5-commander-view": [[0, -9500, 9500], [0, 800, 0], 75],
  "6-cinderford-assault": [g(piece("cinderford_assault").at[0] - 1200, piece("cinderford_assault").at[1] - 900, 160), [P.CROSSINGS[1].at[0], P.CROSSINGS[1].at[1], 0], 80],
  "7-cooling-towers-traps": [onR("lane_w", 3, 0.5, 0, 110), [...P.ZONES[2].at, 500], 80],
};
for (const [name, [from, to, fov]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  const t = Date.now();
  try {
    const img = M.drawMap(bsp, { from, to, fov, width: 1280, height: 720, brightness: 1.6, folders, entities: "game", labels: false, models: true });
    writeFileSync(join(dir, `${NAME}-${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}: ${((Date.now() - t) / 1000).toFixed(1)} s, mean ${Math.round(img.facts?.brightness ?? 0)}${img.facts?.missing?.length ? `, missing ${img.facts.missing.join(" ")}` : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
