// Pictures of the compiled safe asteroid, the same places every time, with the map's own light.
//   node shots.mjs <folder> [name ...]        into <folder> (out/renders/latest when none is given)
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { isAbsolute, join } from "node:path";
import { GAME, K, M, NAME, OUT } from "./lib.mjs";
import * as P from "./plan.mjs";
const [set = "latest", ...only] = process.argv.slice(2), dir = isAbsolute(set) ? set : join(OUT, "renders", set);
mkdirSync(dir, { recursive: true });
const bsp = M.readBsp(readFileSync(join(OUT, `${NAME}.bsp`)));
const folders = [OUT, join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);
const f = (x, y, up = 64) => [x, y, Math.round(P.floor(x, y)) + up];
export const PLACES = {
  "hangar": [[0, -2100, 260], [0, -4400, 200]], "hangar-bays": [[-100, -3232, 120], [-2600, -2600, 500]], "hangar-roof": [[0, -3232, 80], [-1500, -2700, 1300]],
  "hangar-gate": [[300, -4450, 300], [2600, -3800, 1000]], "link": [[0, -1650, 64], [0, -2600, 100]],
  "concourse": [[0, -1550, 64], [0, -200, 120]], "concourse-north": [[0, -250, 64], [0, -1500, 100]],
  "gate-room": [[-660, -1360, 64], [-1150, -1360, 80]], "dock-master": [[660, -1360, 64], [1160, -1360, 70]], "med-bay": [[-660, -592, 64], [-1200, -592, 60]],
  "security": [[660, -592, 64], [1200, -592, 60]], "canteen": [[0, -60, 64], [0, 480, 80]], "window": [[0, 420, 120], [0, 1800, -200]],
  "storage": [[300, -1700, 64], [1200, -1900, 60]], "barracks": [[-300, -1700, 64], [-1200, -1880, 60]],
  "gallery1": [f(-2000, -1000), [-2900, -1150, 40]], "gallery1-catwalk": [f(-2150, -1080, 90), [-3000, -1120, 0]], "gallery2": [f(2200, -960), [3200, -1300, 40]],
  "gallery2-north": [f(2900, 900), [2300, 1500, 60]], "gallery3": [f(-2100, 380), [-2700, 650, 40]], "gallery3-far": [f(-2650, 700), [-3400, 1550, 60]],
};
for (const [name, [from, to]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  try {
    const img = M.drawMap(bsp, { from, to, width: 960, height: 540, brightness: 1.8, folders, entities: "game", labels: false });
    writeFileSync(join(dir, `${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}${img.notes?.length ? "  " + img.notes.join("; ").slice(0, 140) : ""}`);
  } catch (e) { console.log(`  ${name}: FAILED ${e.message}`); }
}
