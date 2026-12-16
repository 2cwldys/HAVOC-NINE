// Pictures of the compiled derelict, the same places every time, with the map's own light.
//   node shots.mjs <set> [--bright] [name ...]     into out/renders/<set>; --bright lifts the light to see the shapes (the game is darker)
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { GAME, K, M, NAME, OUT } from "./lib.mjs";
import * as P from "./plan.mjs";
const args = process.argv.slice(2), bright = args.includes("--bright"), [set = "latest", ...only] = args.filter((a) => a !== "--bright"), dir = join(OUT, "renders", set);
mkdirSync(dir, { recursive: true });
const bsp = M.readBsp(readFileSync(join(OUT, `${NAME}.bsp`)));
const folders = [OUT, join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);
const e = 60, d2 = P.DECK2 + e;
export const PLACES = {
  "hangar-above": [[-2000, -1900, 2300], [0, 0, 0]], "hangar-floor": [[1300, -1200, e], [-800, 900, 120]], "hangar-to-lock": [[0, -600, e], [0, 1360, 80]],
  "shelter": [[-200, 1640, e], [150, 1950, 40]], "spine": [[0, 2260, e], [0, 4700, e]], "cargo": [[-160, 2780, e], [-800, 2500, 60]], "quarters": [[160, 2480, e], [700, 2900, 60]],
  "medbay": [[360, 3500, e], [760, 3400, 40]], "stairs": [[0, 4760, e], [0, 5380, P.DECK2]], "corridor": [[0, 5460, d2], [0, 6280, d2]], "engine": [[-160, 5960, d2], [-600, 5800, P.DECK2 + 150]],
  "bridge": [[0, 6340, d2 + 40], [0, 7000, d2]], "bridge-port": [[300, 6700, d2], [-700, 6700, d2 + 60]], "cabin": [[0, 7140, d2], [0, 7380, P.DECK2 + 20]],
};
for (const [name, [from, to]] of Object.entries(PLACES)) {
  if (only.length && !only.includes(name)) continue;
  try {
    const img = M.drawMap(bsp, { from, to, width: 960, height: 540, brightness: bright ? 4 : 1.8, folders, entities: "game", labels: false });
    writeFileSync(join(dir, `${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${name}${img.notes?.length ? "  " + img.notes.join("; ").slice(0, 140) : ""}`);
  } catch (err) { console.log(`  ${name}: FAILED ${err.message}`); }
}
