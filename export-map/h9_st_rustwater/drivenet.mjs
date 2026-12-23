// Rustwater's DRIVE NET: where Strategy's AI drives a vehicle (reTS dlls\h9_vehicle_ai.h; docs\STRATEGY.txt 8.10.10), laid from the plan
// as nets.mjs lays the soldiers' net, but for a hull: wider room, gentler ground, and the channel entered only where a tank can.
//   node drivenet.mjs [deploy]
//     out/h9_st_rustwater_drive.txt   a lattice of DRIVE_STEP (384) over the ground a hull stands on, each point joined to its eight
//                                     neighbours where a hull drives between; the bridges' decks; what every base's truck reaches is kept.
//                                     The lines of msscript's net ("way <x> <y> <z>", "link <a> <b>", numbered from 1), so the server reads
//                                     either the same way.
//   deploy: to H9XASH/ts/maps/h9_st_rustwater_drive.txt, where the server looks for it (maps/<map>_drive.txt).
// Run it again whenever the plan's ways, set pieces, landmarks, ruins (landmarks.mjs), pools or crossings change: it reads them each run.
// A HULL STANDS where the ground under it and round it (160 out, eight ways) is no steeper than STEEP (0.42: 23 degrees; the bases' ramps
// are 14 to 21), clear of the set pieces' and landmarks' footprints and of the ruins' (landmarks.mjs blockedAt) by ROOM, out of the craters (their
// rim and CRATER_ROOM: a hull noses into a bowl and cannot climb out), of the toxic pools by POOL_ROOM and of the channel's walls.
// A HULL DRIVES from a to b where every 32 units on the line it stands (the room halved: it threads between), the ground never steps more
// than a climb (STEP_RISE + the run's 0.45), and it enters or leaves the channel's bed only at a ford (riverBank's ford over 0.5: banks
// graded for tanks; never a gully's, which a soldier climbs and a tank does not) or over a bridge's deck.
import { constants, setPriority } from "node:os";
import { heavyLock } from "../heavy.mjs";
import { copyFileSync, existsSync, mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { HERE, NAME, OUT, REPO } from "./lib.mjs";
import * as P from "./plan.mjs";
mkdirSync(OUT, { recursive: true });
heavyLock(`${NAME} drive net`); // one heavy job at a time (../heavy.mjs), below normal priority
try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* the default */ }

const DRIVE_STEP = 384, STEEP = 0.42, ROOM = 150, POOL_ROOM = 320, WALL_ROOM = 120, SAMPLE = 32, STEP_RISE = 20, LINKS_MOST = 8, EYE = 36;
const g = (x, y) => P.ground(x, y);
const slope = (x, y) => Math.hypot(g(x + 24, y) - g(x - 24, y), g(x, y + 24) - g(x, y - 24)) / 48;

// what is in the way, bucketed in 1,024 squares: [x, y, reach] (nets.mjs's list)
const things = [];
for (const p of P.SETPIECES) for (const it of p.items) {
  if (it.from) { const n = Math.ceil(Math.hypot(it.to[0] - it.from[0], it.to[1] - it.from[1]) / 96); for (let k = 0; k <= n; k++) things.push([it.from[0] + ((it.to[0] - it.from[0]) * k) / n, it.from[1] + ((it.to[1] - it.from[1]) * k) / n, it.w / 2 + 16]); continue; }
  const size = P.PROPS[it.kind] ?? P.BARRICADES[it.kind] ?? { len: 300, wid: 150 };
  things.push([it.at[0], it.at[1], Math.max(size.len, size.wid) / 2 + 16]);
}
for (const L of P.LANDMARKS) for (const v of Object.values(L.parts)) for (const q of Array.isArray(v[0]) ? v : [v]) if (Array.isArray(q) && typeof q[0] === "number" && q.length === 3) things.push([q[0], q[1], q[2] + 24]);
const bucket = new Map(), key = (x, y) => `${Math.floor(x / 1024)},${Math.floor(y / 1024)}`;
for (const t of things) for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) { const k = key(t[0] + dx * 1024, t[1] + dy * 1024); if (!bucket.has(k)) bucket.set(k, []); bucket.get(k).push(t); }
// and the ruins' own footprints (landmarks.mjs, the art pass: convex parts standing within 64 of the ground; a part a man steps over is none)
const ruins = existsSync(join(HERE, "landmarks.mjs")) ? await import("./landmarks.mjs") : null;
// the craters: a bowl a soldier walks through and a hull noses into and cannot climb out of (its bumper rays meet the rim as a wall:
// the live battle's tanks of 2026-12-18 sat in the Furnace barrage's), so the net keeps a hull out of each, its rim and a margin
const CRATER_ROOM = 96;
const inCrater = (x, y, room) => P.CRATERS.some(([cx, cy, r]) => Math.hypot(x - cx, y - cy) < r + CRATER_ROOM + room * 0.5);
const blocked0 = (x, y, room) => (bucket.get(key(x, y)) ?? []).some(([tx, ty, r]) => Math.hypot(x - tx, y - ty) < r + room) || (ruins ? ruins.blockedAt(x, y, room) : false);
const blocked = (x, y, room) => blocked0(x, y, room) || inCrater(x, y, room);

const inBed = (x, y) => Math.abs(x) < P.CHANNEL.end + 200 && P.riverDist(x, y) < P.riverBank(x).half - 48;
const inWall = (x, y, room) => { if (!P.walledAt(x)) return false; const d = P.riverDist(x, y), h = P.riverBank(x).half; return d > h - 64 - room && d < h - 48 + P.CHANNEL.thick + 16 + room; };
const inside = (x, y) => Math.abs(x) < P.CLIP - 256 && Math.abs(y) < P.CLIP - 256;
const wet = (x, y, room) => P.POOLS.some((p) => Math.hypot(x - p.at[0], y - p.at[1]) < p.r + room);
const onDeck = (x) => P.DECKS.some((q) => x > q.x0 + 48 && x < q.x1 - 48);
const fordAt = (x) => P.riverBank(x).ford > 0.5;

/** A hull stands here: the ground here and 160 round it no steeper than STEEP, clear of things, pools and the channel's walls. */
function stands(x, y, room = ROOM) {
  if (!inside(x, y) || blocked(x, y, room) || wet(x, y, room === ROOM ? POOL_ROOM : POOL_ROOM / 2) || inWall(x, y, room === ROOM ? WALL_ROOM : WALL_ROOM / 2)) return false;
  if (slope(x, y) > STEEP) return false;
  if (room !== ROOM) return true;
  for (let k = 0; k < 8; k++) { const a = (k * Math.PI) / 4; if (slope(x + 160 * Math.cos(a), y + 160 * Math.sin(a)) > STEEP) return false; }
  return true;
}

/** A hull drives from a to b: it stands every SAMPLE (room halved), no step past a climb, into or out of the bed only at a ford or a deck. */
function drives(a, b) {
  const n = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / SAMPLE));
  let bed = inBed(a[0], a[1]), last = g(a[0], a[1]);
  const deckRun = !inBed(a[0], a[1]) && !inBed(b[0], b[1]);
  for (let k = 1; k <= n; k++) {
    const u = k / n, x = a[0] + (b[0] - a[0]) * u, y = a[1] + (b[1] - a[1]) * u, here = inBed(x, y);
    if (here && deckRun && onDeck(x)) continue; // over a bridge's deck, bank to bank
    if (!stands(x, y, ROOM / 2)) return false;
    const z = g(x, y);
    if (Math.abs(z - last) > STEP_RISE + SAMPLE * 0.45) return false;
    last = z;
    if (here !== bed) { if (!fordAt(x)) return false; bed = here; }
  }
  return true;
}

// ---- the lattice --------------------------------------------------------------------------------------------------------------------------
const net = [], at = new Map();
const half = Math.floor((P.CLIP - 256) / DRIVE_STEP);
for (let i = -half; i <= half; i++) for (let j = -half; j <= half; j++) {
  const x = i * DRIVE_STEP, y = j * DRIVE_STEP;
  if (!stands(x, y)) continue;
  at.set(`${i},${j}`, net.length);
  net.push({ at: [x, y, Math.round(g(x, y)) + EYE], links: [] });
}
for (const [k, a] of at) {
  const [i, j] = k.split(",").map(Number);
  for (const [di, dj] of [[1, 0], [0, 1], [1, 1], [1, -1]]) {
    const b = at.get(`${i + di},${j + dj}`);
    if (b !== undefined && net[a].links.length < LINKS_MOST && net[b].links.length < LINKS_MOST && drives(net[a].at, net[b].at)) { net[a].links.push(b); net[b].links.push(a); }
  }
}
// the bridges' decks: points along each, joined end to end, each end to the nearest bank points a hull reaches
let decks = 0;
for (const q of P.DECKS) {
  const [x, y] = q.at, za = g(x, y - q.reach), zb = g(x, y + q.reach);
  const ids = [-1, -0.5, 0, 0.5, 1].map((f) => { net.push({ at: [x, Math.round(y + f * q.reach), Math.round(za + ((zb - za) * (f + 1)) / 2) + EYE], links: [], deck: true }); return net.length - 1; });
  for (let k = 0; k + 1 < ids.length; k++) { net[ids[k]].links.push(ids[k + 1]); net[ids[k + 1]].links.push(ids[k]); }
  for (const end of [ids[0], ids[ids.length - 1]]) {
    const near = net.map((p, k) => [k, Math.hypot(p.at[0] - net[end].at[0], p.at[1] - net[end].at[1])]).filter(([k, d]) => !ids.includes(k) && d < 800 && !net[k].deck).sort((a, b) => a[1] - b[1]);
    for (const [k] of near.slice(0, 4)) if (net[k].links.length < LINKS_MOST && drives(net[end].at, net[k].at)) { net[end].links.push(k); net[k].links.push(end); decks++; }
  }
}
// keep what the bases' trucks reach (every one must be joined)
const reachFrom = (start) => { const seen = new Set([start]), todo = [start]; while (todo.length) for (const q of net[todo.pop()].links) if (!seen.has(q)) { seen.add(q); todo.push(q); } return seen; };
const nearest = ([x, y]) => net.reduce((best, p, k) => { const d = Math.hypot(p.at[0] - x, p.at[1] - y); return d < best.d && p.links.length ? { k, d } : best; }, { k: -1, d: 1e9 });
const hq = P.BASES.map((b) => nearest(b.hq));
for (const [s, h] of hq.entries()) if (h.d > 600) throw new Error(`base ${s + 1}'s truck is ${Math.round(h.d)} from the drive net`);
const keep = reachFrom(hq[0].k);
for (const [s, h] of hq.entries()) if (!keep.has(h.k)) throw new Error(`the drive net does not join base ${s + 1} to base 1`);
// how much of the map a hull reaches: each zone's middle and each node, the nearest kept point
const far = (pt) => Math.min(...[...keep].map((k) => Math.hypot(net[k].at[0] - pt[0], net[k].at[1] - pt[1])));
const zoneFar = P.ZONES.map((z) => [z.letter, Math.round(far(z.at))]), nodeFar = P.NODES.map((n) => [n.id, Math.round(far(n.at))]);
const order = [...keep].sort((a, b) => a - b), number = new Map(order.map((k, n) => [k, n + 1]));
const lines = [
  `// ${NAME}: Strategy's drive net, where the AI drives a vehicle (reTS dlls\\h9_vehicle_ai.h; docs\\STRATEGY.txt 8.10.10).`,
  `// Written by export-map\\h9_st_rustwater\\drivenet.mjs from the map's plan: do not edit.`,
  "// way <x> <y> <z>   a point (a standing player's origin over the ground); the points are numbered from 1 in the order they stand here",
  "// link <a> <b>      a hull drives straight between two points, both ways",
  ...order.map((k) => `way ${net[k].at.join(" ")}`),
  ...order.flatMap((k) => net[k].links.filter((b) => keep.has(b) && number.get(b) > number.get(k)).map((b) => `link ${number.get(k)} ${number.get(b)}`)),
];
const file = join(OUT, `${NAME}_drive.txt`);
writeFileSync(file, lines.join("\r\n") + "\r\n");
const links = lines.filter((l) => l.startsWith("link")).length;
console.log(`drive net: ${order.length} points, ${links} links (${decks} at the bridges), ${net.length - keep.size} cut off and left out -> ${file}`);
console.log(`  the nearest point to each zone's middle: ${zoneFar.map(([l, d]) => `${l} ${d}`).join(", ")}`);
console.log(`  to each node: ${nodeFar.map(([id, d]) => `${id.replace("st_node_", "")} ${d}`).join(", ")}`);
writeFileSync(join(OUT, `${NAME}_drive.json`), JSON.stringify({ points: order.map((k) => net[k].at), links: order.flatMap((k) => net[k].links.filter((b) => keep.has(b) && number.get(b) > number.get(k)).map((b) => [number.get(k) - 1, number.get(b) - 1])) }));
if (process.argv.includes("deploy")) {
  const dir = join(REPO, "H9XASH", "ts", "maps");
  mkdirSync(dir, { recursive: true });
  copyFileSync(file, join(dir, `${NAME}_drive.txt`));
  console.log(`deployed: ${join(dir, `${NAME}_drive.txt`)}`);
}
