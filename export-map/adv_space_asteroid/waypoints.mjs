// RCBot's waypoints for h9_mw_asteroid (build.mjs --mw): a grid laid on the asteroid's own ground.
//
// SMAK's walker (the one before 0.39.0, as ../h9_wasteland/waypoints.mjs uses) lays far too many on ground this open and this
// rough: 8,510 even at a spacing of 1,221, and the bot holds 1,024. The ground here is a known height (plan.mjs, ground), so the
// waypoints are laid from it: a square grid over the surface, a point where the ground is walkable and nothing stands
// (out\h9_mw_asteroid.obstacles.json: the boulders, the light masts and the lamp stakes, written by build.mjs --mw), joined to its
// eight neighbours where the way between is walkable, clear of every obstacle, and the line between the two stays over the ground
// (the bot sees the next one). A waypoint stands 36 over the ground, as a player's origin. Each side's spawns get one in their middle.
// What is not joined to both sides' spawns is left out. The spacing grows until it fits.
//
//   node waypoints.mjs            write out\h9_mw_asteroid.rcw and check it
//   node waypoints.mjs deploy     and copy it to H9XASH\rcbot\waypoints\ts (what the bot reads) and H9XASH\ts\addons\rcbot\waypoints\ts
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT, REPO } from "./lib.mjs";
import * as P from "./plan.mjs";

const NAME = "h9_mw_asteroid";
const MOST = 1000; // RCBot's file holds 1024: a few spare
const EYE = 36; // a waypoint over the ground, as a standing player's origin
const STEEP = 0.7; // the steepest ground walked: rise over run (a floor's normal at 0.82)
const STEP = 32; // the way between two waypoints is looked at every STEP units
const CLEAR = 40; // room kept from an obstacle's reach (a player is 16 from his middle)
const REACH = 6900; // the rim's crags start a little beyond (plan.mjs, land)

const spawnsFile = join(OUT, `tsm_spawns_${NAME}.cfg`), obstaclesFile = join(OUT, `${NAME}.obstacles.json`);
if (!existsSync(spawnsFile) || !existsSync(obstaclesFile)) throw new Error(`no ${spawnsFile} or ${obstaclesFile}: run node build.mjs --mw first`);
const obstacles = JSON.parse(readFileSync(obstaclesFile, "utf8"));
const spawns = [];
for (const w of readFileSync(spawnsFile, "utf8").split(/\r?\n/).map((line) => line.trim().split(/\s+/)))
  if (w[0] === "tsm_spawn") spawns.push({ team: Number(w[1]), x: Number(w[2]), y: Number(w[3]) });

const g = (x, y) => P.ground(x, y);
const slope = (x, y) => Math.hypot(g(x + 24, y) - g(x - 24, y), g(x, y + 24) - g(x, y - 24)) / 48;
const blocked = (x, y) => obstacles.some(([ox, oy, r]) => Math.hypot(x - ox, y - oy) < r + CLEAR);
const inside = (x, y) => Math.max(Math.abs(x), Math.abs(y), (Math.abs(x) + Math.abs(y)) * 0.735) < REACH;
const stands = (x, y) => inside(x, y) && slope(x, y) <= STEEP && !blocked(x, y);

/** Whether a player walks from a to b, and the bot sees b from a: every STEP, walkable, clear, and the line over the ground. */
function joined(a, b) {
  const n = Math.max(1, Math.ceil(Math.hypot(b.x - a.x, b.y - a.y) / STEP));
  for (let k = 1; k < n; k++) {
    const u = k / n, x = a.x + (b.x - a.x) * u, y = a.y + (b.y - a.y) * u;
    if (!stands(x, y)) return false;
    if (a.z + (b.z - a.z) * u < g(x, y) + EYE - 20) return false; // a hump between hides the next one
  }
  return true;
}

function lay(spacing) {
  const points = [], at = new Map();
  const half = Math.floor(REACH / spacing);
  for (let i = -half; i <= half; i++) for (let j = -half; j <= half; j++) {
    const x = i * spacing, y = j * spacing;
    if (!stands(x, y)) continue;
    at.set(`${i},${j}`, points.length);
    points.push({ x, y, z: g(x, y) + EYE, paths: [] });
  }
  const link = (a, b) => { if (!points[a].paths.includes(b)) points[a].paths.push(b); if (!points[b].paths.includes(a)) points[b].paths.push(a); };
  for (const [key, a] of at) {
    const [i, j] = key.split(",").map(Number);
    for (const [di, dj] of [[1, 0], [0, 1], [1, 1], [1, -1]]) {
      const b = at.get(`${i + di},${j + dj}`);
      if (b !== undefined && joined(points[a], points[b])) link(a, b);
    }
  }
  // each side's spawns: a waypoint in their middle, joined to the grid's nearest that it walks to
  const sides = [1, 2].map((team) => {
    const mine = spawns.filter((s) => s.team === team), x = mine.reduce((s, p) => s + p.x, 0) / mine.length, y = mine.reduce((s, p) => s + p.y, 0) / mine.length;
    const n = points.length;
    points.push({ x, y, z: g(x, y) + EYE, paths: [] });
    const near = points.slice(0, n).map((p, k) => ({ k, d: Math.hypot(p.x - x, p.y - y) })).filter((q) => q.d < spacing * 1.6).sort((p, q) => p.d - q.d);
    for (const q of near) if (joined(points[n], points[q.k])) link(n, q.k);
    return n;
  });
  // keep what both sides reach
  const reach = (from) => { const seen = new Set([from]), todo = [from]; while (todo.length) for (const p of points[todo.pop()].paths) if (!seen.has(p)) { seen.add(p); todo.push(p); } return seen; };
  const one = reach(sides[0]);
  if (!one.has(sides[1])) return { spacing, points, sides, kept: null };
  const keep = [...one].sort((a, b) => a - b), index = new Map(keep.map((k, n) => [k, n]));
  const kept = keep.map((k) => ({ flags: 0, origin: [Math.round(points[k].x), Math.round(points[k].y), Math.round(points[k].z)], paths: points[k].paths.filter((p) => index.has(p)).map((p) => index.get(p)) }));
  return { spacing, points, sides: sides.map((s) => index.get(s)), kept, left: points.length - keep.length };
}

let made;
for (let spacing = 384; spacing <= 1024; spacing += 32) {
  made = lay(spacing);
  if (!made.kept) { console.log(`  spacing ${spacing}: the two sides are not joined`); continue; }
  if (made.kept.length <= MOST) break;
  console.log(`  spacing ${spacing}: ${made.kept.length} waypoints, over ${MOST}`);
}
if (!made?.kept || made.kept.length > MOST) { console.log("  PROBLEM no spacing up to 1024 gives a joined graph that fits"); process.exit(1); }
const waypoints = made.kept;

const problems = [];
const lonely = waypoints.filter((w) => !w.paths.length).length;
if (lonely) problems.push(`${lonely} waypoint(s) with no path out`);
const most = Math.max(...waypoints.map((w) => w.paths.length));
for (const s of spawns) {
  const d = Math.min(...waypoints.map((w) => Math.hypot(w.origin[0] - s.x, w.origin[1] - s.y)));
  if (d > made.spacing) problems.push(`side ${s.team}'s spawn at ${s.x} ${s.y}: the nearest waypoint is ${Math.round(d)} away`);
}
if (problems.length) { for (const p of problems) console.log(`  PROBLEM ${p}`); process.exit(1); }

const bytes = K.maps.writeRcw(waypoints, { mapName: NAME });
const back = K.maps.readRcw(bytes);
if (back.waypoints.length !== waypoints.length) throw new Error(`the .rcw read back holds ${back.waypoints.length} waypoints, not ${waypoints.length}`);
const file = join(OUT, `${NAME}.rcw`);
writeFileSync(file, bytes);
const paths = waypoints.reduce((s, w) => s + w.paths.length, 0);
console.log(`  ${waypoints.length} waypoints, ${paths} paths (at most ${most} from one), a spacing of ${made.spacing}; both sides joined; ${made.left} on ground cut off from them left out: ${file}`);

if (process.argv.includes("deploy")) {
  for (const dir of [join(REPO, "H9XASH", "rcbot", "waypoints", "ts"), join(REPO, "H9XASH", "ts", "addons", "rcbot", "waypoints", "ts")]) {
    mkdirSync(dir, { recursive: true });
    copyFileSync(file, join(dir, `${NAME}.rcw`));
    console.log(`  deployed to ${dir}`);
  }
}
