// Pictures of the compiled asteroid, the same places every time, with the map's own light.
//   node shots.mjs <set> [name ...]        into out/renders/<set>
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { GAME, K, M, NAME, OUT } from "./lib.mjs";
import * as P from "./plan.mjs";
const [set = "latest", ...only] = process.argv.slice(2), dir = join(OUT, "renders", set);
mkdirSync(dir, { recursive: true });
const bsp = M.readBsp(readFileSync(join(OUT, `${NAME}.bsp`)));
const folders = [OUT, join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);
const g = (x, y, up = 64) => [x, y, Math.round(P.ground(x, y)) + up];
const f = (n, x, y, up = 64) => [x, y, Math.round(P.LEVELS[n].floor(x, y)) + up];
export const PLACES = {
  "deck": [[-2700, -6600, 900], [300, -3400, 0]], "deck-ground": [[-200, -3420, 64], [-1400, -5000, 60]], "deck-to-station": [[0, -4600, 64], [0, -2600, 260]],
  "station-hall": [[-400, -3000, 64], [200, -2400, 190]], "station-dome": [[0, -2960, 64], [40, -2500, 520]], "station-gate": [[-540, -2560, 64], [-940, -2640, 80]], "station-dockmaster": [[560, -2560, 64], [960, -2640, 80]],
  "crater-rim": [g(0, -1750, 90), [0, 3000, -300]], "crater-floor": [g(250, 500), [100, 4600, 60]], "crater-east": [g(1500, 2200), [3600, 600, 100]], "crater-back": [g(300, 2600), [0, -2600, 300]], "planet": [g(-900, 1200), [1200, 5000, 1500]],
  "minehead": [g(350, 3650), [0, 4900, 300]], "minehead-hall": [[-430, 4660, P.Z0 + 64], [300, 5400, P.Z0 - 60]], "shaft-down": [[-300, 4790, P.Z0 + 64], [150, 5300, P.Z1 + 200]], "shaft-up": [[300, 4800, P.Z1 + 64], [-200, 5300, P.Z0]],
  "lock": [[-180, 4280, P.Z1 + 64], [300, 4660, P.Z1 + 60]], "l1-hub": [f(0, 0, 4100), [-900, 3700, P.Z1 + 100]], "l1-tunnel": [f(0, -700, 3840), [-2000, 4000, P.Z1 + 60]], "l1-chamber": [f(0, -2450, 4100), [-3000, 4500, P.Z1 + 120]], "l1-arena": [f(0, -650, 2050), [600, 1900, P.Z1 + 160]],
  "decline": [[900, 640, P.Z1 + 20], [2400, 640, P.Z1 - 700]], "l2-rift": [f(1, 3000, -900), [-600, -1200, P.Z2 + 20]], "l2-bridge": [[1250, -640, P.Z2 + 74], [900, -1600, P.Z2 - 60]], "l2-chasm": [f(1, 700, -1100), [-900, -1000, P.Z2 + 100]], "l2-arena": [f(1, -2250, -1000), [-3400, -1200, P.Z2 + 120]],
  "l3-first": [f(2, 768, 1350), [200, 2000, P.Z3 + 120]], "l3-cave": [f(2, -1500, 2100), [-2400, 2700, P.Z3 + 160]], "l3-geode": [f(2, 130, 2250), [40, 2700, P.Z3 + 120]], "l3-arena": [f(2, -1350, 4600), [700, 4900, P.Z3 + 260]], "l3-arena-south": [f(2, 200, 3300), [0, 5800, P.Z3 + 300]], "l3-transporter": [f(2, 100, 4650, 90), [450, 5100, P.Z3 + 40]],
  "lift-head": [g(-384, 420), [-384, 900, -340]], "above": [[-7000, -7000, 2600], [0, 400, -400]], "above-crater": [[2600, -1600, 1500], [-300, 3300, -300]],
};
for (const [name, [from, to]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  try {
    const img = M.drawMap(bsp, { from, to, width: 960, height: 540, brightness: 1.8, folders, entities: "game", labels: false });
    writeFileSync(join(dir, `${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}${img.notes?.length ? "  " + img.notes.join("; ").slice(0, 140) : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
