// shipsize.mjs -- a ship is never larger than the largest ship there may be (docs\SPACEDOCK_MEASUREMENTS.txt, "The ships").
//
//   node shipsize.mjs [<ship.bsp> ...]        without a name: every ship in H9XASH\ts\maps\ships
//
// Says each ship's length (x), width (y) and height (z), and ends with 1 when one is over the limit, cannot be read, or there was none to look at.
// A script that builds a ship calls checkShip(readBsp(bytes)) after the compile and stops when it says `fits: false`.
//
// Measured is the hull with every brush model that can be seen or walked into, as it stands when the ship lands (doors and ramps shut). Trigger volumes and the
// like are left out: they touch nothing.
import { existsSync, readdirSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));

/** The largest ship: length, width, height. The owner's limit, changed only on his word. Pads, hangars and the starport are built for it. */
export const SHIP_MAX = [2400, 1056, 706];

const NOT_THERE = /^(trigger_|func_ladder|func_buyzone|func_bomb|env_|info_)/; // volumes without a body

/** A ship's size against the limit. `bsp` as SMAK's readBsp gives it. */
export function checkShip(bsp) {
  const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
  const add = (model, at) => {
    for (let k = 0; k < 3; k++) {
      // the compiler makes a model's box one unit larger on each side than its faces
      min[k] = Math.min(min[k], model.mins[k] + at[k]);
      max[k] = Math.max(max[k], model.maxs[k] + at[k]);
    }
  };
  add(bsp.models[0], [0, 0, 0]);
  for (const entity of bsp.entities) {
    const e = Object.fromEntries(entity);
    const n = /^\*(\d+)$/.exec(e.model ?? "");
    if (!n || !bsp.models[n[1]] || NOT_THERE.test(e.classname ?? "")) continue;
    const at = (e.origin ?? "0 0 0").split(/\s+/).map(Number);
    add(bsp.models[n[1]], at.length === 3 && at.every(Number.isFinite) ? at : [0, 0, 0]);
  }
  const size = max.map((v, k) => Math.round(v - min[k]));
  const over = size.map((v, k) => Math.max(0, v - SHIP_MAX[k]));
  return { size, over, fits: size.every((v) => Number.isFinite(v) && v > 0) && over.every((v) => v === 0) };
}

/** One line about a ship, for a build's log. */
export function shipLine(name, r) {
  const words = ["long", "wide", "high"];
  const big = r.over.map((v, k) => (v ? `${v} too ${words[k]}` : "")).filter(Boolean).join(", ");
  return `${r.fits ? "PASS" : "FAIL"}: ${name} is ${r.size.join(" x ")}, the largest ship is ${SHIP_MAX.join(" x ")}${big ? ": " + big : ""}`;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const kit = [process.env.SMAK, join(HERE, "..", "smak")].find((d) => d && existsSync(join(d, "core", "maps", "bsp.mjs")));
  if (!kit) {
    console.error("FAIL: SMAK was not found beside this folder (set SMAK to its folder)");
    process.exit(1);
  }
  const { readBsp } = await import(pathToFileURL(join(kit, "core", "maps", "bsp.mjs")).href);
  const ships = join(HERE, "..", "H9XASH", "ts", "maps", "ships");
  let files = process.argv.slice(2);
  if (!files.length && existsSync(ships)) files = readdirSync(ships).filter((f) => f.endsWith(".bsp")).map((f) => join(ships, f));
  let bad = files.length ? 0 : 1;
  if (bad) console.error("FAIL: no ship to look at");
  for (const f of files) {
    try {
      const r = checkShip(readBsp(readFileSync(f)));
      console.log(shipLine(f, r));
      if (!r.fits) bad = 1;
    } catch (e) {
      console.error(`FAIL: ${f} cannot be read: ${e.message}`);
      bad = 1;
    }
  }
  process.exit(bad);
}
