// The AI's ways over Rustwater, laid from the plan (its ground, ways, channel and set pieces), not walked from the .bsp: the map is too big for
// ../darkspots.mjs's walk at 16 units (and the ground is a known height).
//   node nets.mjs [deploy]
//     out/h9_st_rustwater_mutants.txt   msscript's net (lurkers.cpp): on a Strategy map up to 16,384 points, found through a 384 grid, so a
//                                       point within 384 of every place a soldier stands or goes: a lattice of NET_STEP (512: the farthest
//                                       place from a point is 362) over all the ground a body stands on, each point joined to its eight
//                                       neighbours where the walk between is good. Along the ways that is a point every 512 (4,000 at most
//                                       is asked). The mutants' places ("spot") are the hidden ground of it: the channel's bed, the craters,
//                                       round the nests and the pools; none in a zone or its margin (plan.mjs ZONE_MARGIN), none by a way:
//                                       on a Strategy map the roaming mutants spawn only at these.
//     out/h9_st_rustwater.rcw           RCBot's waypoints, 4,096 at most: along every way's middle (every WAY_STEP), the channel's bed,
//                                       a lattice in every zone and on every plateau, each set piece's, forward spot's and landing place's
//                                       side, joined where a player walks and the bot sees; what every side's spawns reach is kept.
//   deploy: the net to H9XASH/ts/addons/msscript/mutants/h9_st_rustwater.txt, the waypoints to H9XASH/rcbot/waypoints/ts and
//   H9XASH/ts/addons/rcbot/waypoints/ts.
// A body stands where the ground is no steeper than STEEP, outside the toxic pools, the channel's walls, the set pieces' footprints and the
// ruins' (landmarks.mjs); a walk between two places is good where it stands all the way, and crosses the channel's walls only where they are open (the
// fords and gullies) or over a bridge's deck.
import { Buffer } from "node:buffer";
import { constants, setPriority } from "node:os";
import { heavyLock } from "../heavy.mjs";
import { copyFileSync, mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { K, NAME, OUT, REPO } from "./lib.mjs";
import * as P from "./plan.mjs";
import { blockedAt } from "./landmarks.mjs";
mkdirSync(OUT, { recursive: true });
heavyLock(`${NAME} nets`); // one heavy job at a time (../heavy.mjs), below normal priority
try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* the default */ }

const EYE = 36, STEEP = 0.7, STEP = 32, NET_STEP = 512, NET_MOST = 16384, LINKS_MOST = 8, WAY_STEP = 384, BOT_MOST = 4000, SPOT_APART = 700;
const g = (x, y) => P.ground(x, y);
const slope = (x, y) => Math.hypot(g(x + 24, y) - g(x - 24, y), g(x, y + 24) - g(x, y - 24)) / 48;

// what is in the way, bucketed in 1,024 squares: [x, y, reach]
const things = [];
for (const p of P.SETPIECES) for (const it of p.items) {
  if (it.from) { const n = Math.ceil(Math.hypot(it.to[0] - it.from[0], it.to[1] - it.from[1]) / 96); for (let k = 0; k <= n; k++) things.push([it.from[0] + ((it.to[0] - it.from[0]) * k) / n, it.from[1] + ((it.to[1] - it.from[1]) * k) / n, it.w / 2 + 16]); continue; }
  const size = P.PROPS[it.kind] ?? P.BARRICADES[it.kind] ?? { len: 300, wid: 150 };
  things.push([it.at[0], it.at[1], Math.max(size.len, size.wid) / 2 + 16]);
}
for (const L of P.LANDMARKS) for (const v of Object.values(L.parts)) for (const q of Array.isArray(v[0]) ? v : [v]) if (Array.isArray(q) && typeof q[0] === "number" && q.length === 3) things.push([q[0], q[1], q[2] + 24]);
const bucket = new Map(), key = (x, y) => `${Math.floor(x / 1024)},${Math.floor(y / 1024)}`;
for (const t of things) for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) { const k = key(t[0] + dx * 1024, t[1] + dy * 1024); if (!bucket.has(k)) bucket.set(k, []); bucket.get(k).push(t); }
// and the ruins' footprints (landmarks.mjs: every part that stands on the ground, as it is built)
// (over: a walk crossing a rail bed, which a body steps onto by its shoulders; no point stands on one)
const blocked = (x, y, over = false) => (bucket.get(key(x, y)) ?? []).some(([tx, ty, r]) => Math.hypot(x - tx, y - ty) < r + 16) || blockedAt(x, y, 20, { over });

const inBed = (x, y) => Math.abs(x) < P.CHANNEL.end + 200 && P.riverDist(x, y) < P.riverBank(x).half - 48;
const inWall = (x, y) => { if (!P.walledAt(x)) return false; const d = P.riverDist(x, y), h = P.riverBank(x).half; return d > h - 64 && d < h - 48 + P.CHANNEL.thick + 16; };
const inside = (x, y) => Math.abs(x) < P.CLIP - 128 && Math.abs(y) < P.CLIP - 128;
const stands = (x, y, over = false) => inside(x, y) && slope(x, y) <= STEEP && !blocked(x, y, over) && !P.POOLS.some((p) => Math.hypot(x - p.at[0], y - p.at[1]) < p.r) && !inWall(x, y);
const onDeck = (x) => P.DECKS.some((q) => x > q.x0 + 32 && x < q.x1 - 32);

/** Whether a body walks from a to b (and sees b from a, `see`). */
function joined(a, b, see = false) {
  const n = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / STEP)), bedA = inBed(a[0], a[1]), bedB = inBed(b[0], b[1]);
  let bed = bedA;
  for (let k = 1; k <= n; k++) {
    const u = k / n, x = a[0] + (b[0] - a[0]) * u, y = a[1] + (b[1] - a[1]) * u, here = inBed(x, y);
    if (here && !bedA && !bedB && onDeck(x)) continue; // over a bridge's deck, from bank to bank
    if (k < n && !stands(x, y, true)) return false;
    if (here !== bed) { if (P.walledAt(x)) return false; bed = here; }
    if (see && k < n && a[2] + (b[2] - a[2]) * u < g(x, y) + EYE - 20) return false;
  }
  return true;
}

/** The bridges' decks: points along the way over each (its ends on the banks), at the deck's height, each joined to the next. */
function deckPoints() {
  return P.DECKS.map((q) => {
    const [x, y] = q.at, za = g(x, y - q.reach), zb = g(x, y + q.reach);
    return [-1, -0.5, 0, 0.5, 1].map((f) => [x, Math.round(y + f * q.reach), Math.round(za + ((zb - za) * (f + 1)) / 2) + EYE]);
  });
}
/** Points along a deck into a list ({ at, links }), joined end to end and at each end to the nearest points that walk to it. */
function addDecks(list, reach) {
  for (const deck of deckPoints()) {
    const ids = deck.map((at) => { list.push({ at, links: [], deck: true }); return list.length - 1; });
    for (let k = 0; k + 1 < ids.length; k++) { list[ids[k]].links.push(ids[k + 1]); list[ids[k + 1]].links.push(ids[k]); }
    for (const end of [ids[0], ids[ids.length - 1]]) {
      const near = list.map((p, q) => [q, Math.hypot(p.at[0] - list[end].at[0], p.at[1] - list[end].at[1])]).filter(([q, d]) => !ids.includes(q) && d < reach && !list[q].deck).sort((a, b) => a[1] - b[1]);
      for (const [q] of near.slice(0, 4)) if (list[q].links.length < LINKS_MOST && joined(list[end].at, list[q].at)) { list[end].links.push(q); list[q].links.push(end); }
    }
  }
}

// ---- msscript's net ----------------------------------------------------------------------------------------------------------------------
const net = [], at = new Map();
const half = Math.floor((P.CLIP - 128) / NET_STEP);
for (let i = -half; i <= half; i++) for (let j = -half; j <= half; j++) {
  const x = i * NET_STEP, y = j * NET_STEP;
  if (!stands(x, y)) continue;
  at.set(`${i},${j}`, net.length);
  net.push({ at: [x, y, Math.round(g(x, y)) + EYE], links: [] });
}
for (const [k, a] of at) {
  const [i, j] = k.split(",").map(Number);
  for (const [di, dj] of [[1, 0], [0, 1], [1, 1], [1, -1]]) {
    const b = at.get(`${i + di},${j + dj}`);
    if (b !== undefined && net[a].links.length < LINKS_MOST && net[b].links.length < LINKS_MOST && joined(net[a].at, net[b].at)) { net[a].links.push(b); net[b].links.push(a); }
  }
}
addDecks(net, 760);
// fill: a place on a way, in a zone or by a node farther than 384 from every point (a point fell on a wreck or a wall) gets one of its own
const probes = [];
for (const q of P.ROADS) for (let i = 0; i + 1 < q.at.length; i++) for (let t = 0; t <= 1; t += 0.02) probes.push([Math.round(q.at[i][0] + (q.at[i + 1][0] - q.at[i][0]) * t), Math.round(q.at[i][1] + (q.at[i + 1][1] - q.at[i][1]) * t)]);
for (const z of P.ZONES) for (let d = 0; d <= z.r; d += 192) for (let a = 0; a < 6.28; a += 0.3) probes.push([Math.round(z.at[0] + d * Math.cos(a)), Math.round(z.at[1] + d * Math.sin(a))]);
for (const z of P.ZONES) for (let d = 0; d <= z.r; d += 256) for (let a = 0; a < 6.28; a += 0.5) probes.push([Math.round(z.at[0] + d * Math.cos(a)), Math.round(z.at[1] + d * Math.sin(a))]); // the check's own places below
for (const n of P.NODES) for (let a = 0; a < 6.28; a += 0.8) probes.push([Math.round(n.at[0] + 500 * Math.cos(a)), Math.round(n.at[1] + 500 * Math.sin(a))]);
let filled = 0;
for (const [x, y] of probes) {
  if (!stands(x, y) || (inBed(x, y) && onDeck(x)) || net.some((p) => Math.abs(p.at[0] - x) < 384 && Math.abs(p.at[1] - y) < 384 && Math.hypot(p.at[0] - x, p.at[1] - y) <= 360)) continue;
  const k = net.length, me = { at: [x, y, Math.round(g(x, y)) + EYE], links: [] };
  net.push(me); filled++;
  for (const [q, p] of net.entries()) if (q !== k && Math.hypot(p.at[0] - x, p.at[1] - y) < 760 && me.links.length < LINKS_MOST && p.links.length < LINKS_MOST && joined(me.at, p.at)) { me.links.push(q); p.links.push(k); }
}
// keep what the bases reach
const reachFrom = (list, start) => { const seen = new Set([start]), todo = [start]; while (todo.length) for (const q of list[todo.pop()].links) if (!seen.has(q)) { seen.add(q); todo.push(q); } return seen; };
const nearest = (list, [x, y]) => list.reduce((best, p, k) => { const d = Math.hypot(p.at[0] - x, p.at[1] - y); return d < best.d ? { k, d } : best; }, { k: -1, d: 1e9 }).k;
const netKeep = reachFrom(net, nearest(net, P.BASES[0].hq));
for (const b of P.BASES) if (!netKeep.has(nearest(net, b.hq))) throw new Error(`the net does not join base ${b.team} to base 1`);
// the mutants' places: hidden ground, apart, out of the base zones
const hidden = (x, y) => inBed(x, y) || P.CRATERS.some(([cx, cy, r]) => Math.hypot(x - cx, y - cy) < r * 0.9) || P.NESTS.some((q) => Math.hypot(x - q.at[0], y - q.at[1]) < 2200) || P.POOLS.some((q) => Math.hypot(x - q.at[0], y - q.at[1]) < q.r + 1200);
const spots = [];
for (const k of netKeep) {
  const [x, y] = net[k].at;
  // none in a zone or within its margin (the roaming mutants spawn only at these on a Strategy map: the mode engineer, fb4742c4), none by a way
  if (!hidden(x, y) || P.ZONES.some((z) => Math.hypot(x - z.at[0], y - z.at[1]) < z.r + (z.base ? P.ZONE_MARGIN.base : P.ZONE_MARGIN.field))) continue;
  if (P.ROADS.some((q) => { let d = 1e9; for (let i = 0; i + 1 < q.at.length; i++) { const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], dx = bx - ax, dy = by - ay, t = Math.max(0, Math.min(1, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy))); d = Math.min(d, Math.hypot(x - ax - t * dx, y - ay - t * dy)); } return d < q.half + 500; })) continue;
  if (spots.some((s) => Math.hypot(net[s].at[0] - x, net[s].at[1] - y) < SPOT_APART)) continue;
  spots.push(k);
}
const order = [...spots, ...[...netKeep].filter((k) => !spots.includes(k)).sort((a, b) => a - b)], number = new Map(order.map((k, n) => [k, n + 1]));
if (order.length > NET_MOST) throw new Error(`${order.length} points: a Strategy map's net holds ${NET_MOST}`);
const netLines = [
  `// ${NAME}: the places where a mutant may turn up (msscript_mutants; docs\\COMMANDS.txt), and the ways from them: a Strategy map's net`,
  `// (lurkers.cpp, A STRATEGY MAP'S NET: up to ${NET_MOST} points). Written by export-map\\h9_st_rustwater\\nets.mjs from the map's plan: do not edit.`,
  "// spot <x> <y> <z> [big]   (a standing player's origin; big: room for the widest mutants)",
  "// way <x> <y> <z>          a point on the way; the points, spots too, are numbered from 1 in the order they stand here",
  "// link <a> <b>             a straight walk between two points, both ways",
  ...spots.map((k) => `spot ${net[k].at.join(" ")} big`),
  ...order.slice(spots.length).map((k) => `way ${net[k].at.join(" ")}`),
  ...order.flatMap((k) => net[k].links.filter((b) => netKeep.has(b) && number.get(b) > number.get(k)).map((b) => `link ${number.get(k)} ${number.get(b)}`)),
];
const netFile = join(OUT, `${NAME}_mutants.txt`);
writeFileSync(netFile, netLines.join("\r\n") + "\r\n");
// how near every place is to a point: the ways, the zones, the nodes, the bases
const kept = [...netKeep].map((k) => net[k].at), probe = [];
for (const q of P.ROADS) for (let i = 0; i + 1 < q.at.length; i++) for (let t = 0; t <= 1; t += 0.05) probe.push([q.at[i][0] + (q.at[i + 1][0] - q.at[i][0]) * t, q.at[i][1] + (q.at[i + 1][1] - q.at[i][1]) * t]);
for (const z of P.ZONES) for (let d = 0; d <= z.r; d += 256) for (let a = 0; a < 6.28; a += 0.5) probe.push([z.at[0] + d * Math.cos(a), z.at[1] + d * Math.sin(a)]);
for (const n of P.NODES) probe.push(n.at);
const gridNear = new Map(); for (const p of kept) { const k = key(p[0], p[1]); if (!gridNear.has(k)) gridNear.set(k, []); gridNear.get(k).push(p); }
const nearestNet = ([x, y]) => { let d = 1e9; for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) for (const p of gridNear.get(key(x + dx * 1024, y + dy * 1024)) ?? []) d = Math.min(d, Math.hypot(p[0] - x, p[1] - y)); return d; };
const standing = probe.filter((p) => stands(p[0], p[1]) && !(inBed(p[0], p[1]) && onDeck(p[0]))), far = standing.map(nearestNet), worst = Math.max(...far), over = far.filter((d) => d > 384).length;
for (const [k, d] of far.entries()) if (d > 384) console.log(`  far from the net: ${standing[k].map(Math.round).join(" ")} (${Math.round(d)}): ${inBed(...standing[k]) ? "in the bed" : "on the bank"}`);
console.log(`net: ${order.length} points of ${NET_MOST} (${spots.length} spots, ${filled} filled in), ${netLines.filter((l) => l.startsWith("link")).length} links, ${net.length - netKeep.size} cut off and left out; the farthest of ${far.length} places on the ways, zones and nodes from a point: ${Math.round(worst)} (${over} over 384) -> ${netFile}`);

// ---- RCBot's waypoints ---------------------------------------------------------------------------------------------------------------------
const pts = [], add = (x, y) => { x = Math.round(x); y = Math.round(y); if (!stands(x, y) || pts.some((p) => Math.abs(p[0] - x) < 150 && Math.abs(p[1] - y) < 150)) return; pts.push([x, y, Math.round(g(x, y)) + EYE]); };
for (const q of P.ROADS) for (let i = 0; i + 1 < q.at.length; i++) { const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], n = Math.max(1, Math.round(Math.hypot(bx - ax, by - ay) / WAY_STEP)); for (let k = 0; k <= n; k++) add(ax + ((bx - ax) * k) / n, ay + ((by - ay) * k) / n); }
for (let x = -P.CHANNEL.end; x <= P.CHANNEL.end; x += 512) add(x, P.riverY(x));
for (const z of P.ZONES.filter((q) => !q.base)) for (let dx = -z.r; dx <= z.r; dx += 448) for (let dy = -z.r; dy <= z.r; dy += 448) if (Math.hypot(dx, dy) <= z.r) add(z.at[0] + dx, z.at[1] + dy);
for (const b of P.BASES) { for (let x = b.rect[0] + 192; x < b.rect[2]; x += 512) for (let y = b.rect[1] + 192; y < b.rect[3]; y += 512) add(x, y); add(...b.hq); add(...b.yard); add(...b.helipad); }
for (const n of P.NODES) for (const [dx, dy] of [[420, 0], [-420, 0], [0, 420], [0, -420]]) add(n.at[0] + dx, n.at[1] + dy);
for (const f of P.FORWARD) add(...f.at);
// a node's own point: the four at 420 leave a node 250 or more from the nearest where the 150 skip took their neighbours, so a point 130 from
// it towards its zone's middle (any near enough is kept as it is), tried round the node till one stands
const NEAR_REQ = 150, TO_NODE = 130;
const force = (x, y) => { x = Math.round(x); y = Math.round(y); if (stands(x, y)) { pts.push([x, y, Math.round(g(x, y)) + EYE]); return true; } return false; };
const nearPt = (x, y) => pts.reduce((d, p) => Math.min(d, Math.hypot(p[0] - x, p[1] - y)), 1e9);
for (const n of P.NODES) {
  if (nearPt(n.at[0], n.at[1]) <= NEAR_REQ) continue;
  const zc = P.ZONES.find((z) => z.letter === n.zone).at, a0 = Math.atan2(zc[1] - n.at[1], zc[0] - n.at[0]);
  for (const da of [0, 0.5, -0.5, 1, -1, 1.6, -1.6, 2.4, -2.4, 3.14]) if (force(n.at[0] + TO_NODE * Math.cos(a0 + da), n.at[1] + TO_NODE * Math.sin(a0 + da))) break;
}
// a forward spot's own point, though another stands within the 150 box
for (const f of P.FORWARD) if (nearPt(f.at[0], f.at[1]) > NEAR_REQ) force(f.at[0], f.at[1]);
for (const l of P.landings()) add(...l.at);
for (const p of P.SETPIECES) for (const it of p.items) { const q = it.at ?? it.from; for (const [dx, dy] of [[260, 0], [-260, 0], [0, 260], [0, -260]]) add(q[0] + dx, q[1] + dy); }
// none in the command truck, which is deployed on its base's point (128 by 352, and a body's 36 beside it): bots walked against it
const inTruck = ([x, y]) => P.BASES.some((b) => Math.abs(x - b.hq[0]) <= 100 && Math.abs(y - b.hq[1]) <= 212);
const wp = pts.filter((p) => !(inBed(p[0], p[1]) && onDeck(p[0])) && !inTruck(p)).map((p) => ({ at: p, links: [] })); // the bed under a deck: the deck's own points stand for it
const wb = new Map(); wp.forEach((w, k) => { const kk = key(w.at[0], w.at[1]); if (!wb.has(kk)) wb.set(kk, []); wb.get(kk).push(k); });
for (const [k, w] of wp.entries()) {
  const near = [];
  for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) for (const q of wb.get(key(w.at[0] + dx * 1024, w.at[1] + dy * 1024)) ?? []) if (q > k) { const d = Math.hypot(wp[q].at[0] - w.at[0], wp[q].at[1] - w.at[1]); if (d < 620) near.push([q, d]); }
  for (const [q] of near.sort((a, b) => a[1] - b[1])) if (w.links.length < LINKS_MOST && wp[q].links.length < LINKS_MOST && joined(w.at, wp[q].at, true)) { w.links.push(q); wp[q].links.push(k); }
}
addDecks(wp, 620);
// what the joins left cut off from the first side's spawn and is wanted (a forward spot: 620 from the nearest point on the ways): a chain of
// points from the nearest point that is joined, one every 400 or less, each walked and seen from the one before
const mainOf = () => reachFrom(wp, nearest(wp, P.BASES[0].yard));
let chained = 0;
for (const f of P.FORWARD) {
  const t = nearest(wp, f.at), main = mainOf();
  if (main.has(t) && Math.hypot(wp[t].at[0] - f.at[0], wp[t].at[1] - f.at[1]) <= NEAR_REQ) continue;
  const heads = [...main].map((k) => [k, Math.hypot(wp[k].at[0] - wp[t].at[0], wp[k].at[1] - wp[t].at[1])]).sort((a, b) => a[1] - b[1]).slice(0, 12);
  let done = false;
  for (const [h, d] of heads) {
    const n = Math.max(1, Math.ceil(d / 400)), chain = [h], first = wp.length;
    for (let k = 1; k < n; k++) {
      const u = k / n, x = Math.round(wp[h].at[0] + (wp[t].at[0] - wp[h].at[0]) * u), y = Math.round(wp[h].at[1] + (wp[t].at[1] - wp[h].at[1]) * u);
      if (!stands(x, y)) { chain.length = 0; break; }
      wp.push({ at: [x, y, Math.round(g(x, y)) + EYE], links: [] }); chain.push(wp.length - 1);
    }
    if (chain.length) chain.push(t);
    const ok = chain.length > 0 && chain.every((c, i) => i === 0 || joined(wp[chain[i - 1]].at, wp[c].at, true));
    if (ok) { for (let i = 1; i < chain.length; i++) { wp[chain[i - 1]].links.push(chain[i]); wp[chain[i]].links.push(chain[i - 1]); } chained += chain.length - 2; done = true; break; }
    wp.length = first;
  }
  if (!done) throw new Error(`no way of joining forward spot ${f.id} to the waypoints`);
}
console.log(`waypoints: ${chained} laid to join the forward spots`);
const botKeep = reachFrom(wp, nearest(wp, P.BASES[0].yard));
for (const b of P.BASES) if (!botKeep.has(nearest(wp, b.yard))) throw new Error(`the waypoints do not join side ${b.team}'s spawns to side 1's`);
const keep = [...botKeep].sort((a, b) => a - b), index = new Map(keep.map((k, n) => [k, n]));
if (keep.length > BOT_MOST) throw new Error(`${keep.length} waypoints: RCBot holds 4,096`);
const waypoints = keep.map((k) => ({ flags: 0, origin: wp[k].at, paths: wp[k].links.filter((q) => index.has(q)).map((q) => index.get(q)) }));
/** The .rcw in the layout of SMAK's writeRcw (make/maps/rcbot.mjs says each part), without its stock cap of 1,024: the patched RCBot holds
 *  4,096 (rcbot-patch CHANGE 6) and takes coordinates to +-32,768 on Xash (CHANGE 26), as ../h9_tsrp_hive/waypoints.mjs writes it. */
function writeRcw(list, mapName) {
  const data = Buffer.alloc(52 + list.length * 16 + list.reduce((n, w) => n + 2 + w.paths.length * 2, 0));
  data.write("RCBot", 0, "latin1"); data.writeInt32LE(4, 8); data.writeInt32LE(1, 12); data.writeInt32LE(list.length, 16); data.write(mapName, 20, "latin1");
  let o = 52;
  for (const w of list) { data.writeInt32LE(w.flags, o); w.origin.forEach((v, k) => data.writeFloatLE(v, o + 4 + 4 * k)); o += 16; }
  for (const w of list) { data.writeInt16LE(w.paths.length, o); o += 2; for (const q of w.paths) { data.writeInt16LE(q, o); o += 2; } }
  return data;
}
const bytes = writeRcw(waypoints, NAME);
if (K.maps.readRcw(bytes).waypoints.length !== waypoints.length) throw new Error("the .rcw does not read back");
const rcw = join(OUT, `${NAME}.rcw`);
writeFileSync(rcw, bytes);
console.log(`waypoints: ${waypoints.length} of RCBot's 4,096, ${waypoints.reduce((s, w) => s + w.paths.length, 0) / 2} paths, ${wp.length - keep.length} cut off and left out; every side's spawns joined -> ${rcw}`);

if (process.argv.includes("deploy")) {
  const net1 = join(REPO, "H9XASH", "ts", "addons", "msscript", "mutants");
  mkdirSync(net1, { recursive: true });
  copyFileSync(netFile, join(net1, `${NAME}.txt`));
  for (const dir of [join(REPO, "H9XASH", "rcbot", "waypoints", "ts"), join(REPO, "H9XASH", "ts", "addons", "rcbot", "waypoints", "ts")]) { mkdirSync(dir, { recursive: true }); copyFileSync(rcw, join(dir, `${NAME}.rcw`)); }
  console.log("deployed: the net to H9XASH/ts/addons/msscript/mutants, the waypoints to H9XASH/rcbot/waypoints/ts and H9XASH/ts/addons/rcbot/waypoints/ts");
}
