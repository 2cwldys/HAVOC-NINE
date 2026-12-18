// Pictures of the compiled Rustwater, the same places every time, with the map's own light and sky (SMAK's drawMap).
//   node shots.mjs [folder] [name ...]      into out/renders unless a folder is given; the names pick some of PLACES
// Takes ../heavy.mjs's lock: one heavy job at a time.
import { heavyLock } from "../heavy.mjs";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { constants, setPriority } from "node:os";
import { join } from "node:path";
import { GAME, K, M, NAME, OUT } from "./lib.mjs";
import * as P from "./plan.mjs";
const [dir = join(OUT, "renders"), ...only] = process.argv.slice(2);
mkdirSync(dir, { recursive: true });
heavyLock(`${NAME} renders`);
try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* default priority */ }
const bsp = M.readBsp(readFileSync(join(OUT, `${NAME}.bsp`)));
const folders = [OUT, join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);
const g = (x, y, up = 64) => [x, y, Math.round(P.ground(x, y)) + up];
/** name: [eye, looked at, fov] */
export const PLACES = {
  "1-valley-from-msr": [[-2600, -10400, 3300], [600, -800, 0], 80],
  "2-furnace-ford": [g(-700, -2300, 90), [0, 200, 420], 85],
  "3-channel-to-bridge": [g(-5000, P.riverY(-5000), 72), [-7200, P.riverY(-7200), -120], 80],
  "8-channel-from-bank": [g(-6700, P.riverY(-6700) - 1100, 420), [-6100, P.riverY(-6100), -300], 80],
  "4-msr-ramp": [[-1536, P.BASES[0].rect[3] - 320, P.BASES[0].z + 72], [-1536, -2600, 0], 85],
  "5-commander-view": [[0, -4300, 6000], [0, 300, 0], 75],
  "6-cooling-towers": [g(-7300, -1500, 90), [-6900, 2600, 450], 80],
  "7-valley-from-ins": [[2600, 10400, 3300], [-600, 800, 0], 80],
};
for (const [name, [from, to, fov]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  const t = Date.now();
  try {
    const img = M.drawMap(bsp, { from, to, fov, width: 1280, height: 720, brightness: 1.6, folders, entities: false, labels: false });
    writeFileSync(join(dir, `${NAME}-${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}: ${((Date.now() - t) / 1000).toFixed(1)} s, mean ${Math.round(img.facts?.brightness ?? 0)}${img.facts?.missing?.length ? `, missing ${img.facts.missing.join(" ")}` : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
