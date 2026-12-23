// Checks of the plan alone (no compile, no SMAK): that the ways are drivable, that the river is crossed only where the plan says, that the
// spawns, nodes and zones stand where they should, and that the map is the same for both sides.
//   node check.mjs        prints what it finds; exits 1 on a fault
import * as P from "./plan.mjs";
import { design, outside } from "./landmarks.mjs";
const faults = [], notes = [];
const deg = (rise, run) => (Math.atan2(Math.abs(rise), run) * 180) / Math.PI;
/** The steepest a vehicle meets along (and across) a way, over 256 units of run. */
const TANK = 24; // degrees: what a tracked vehicle is planned to climb (M3 sets the real number); a player walks up to 45.5
const WALK = 45.5;
const bridged = (x, y) => P.CROSSINGS.some((c) => c.kind === "bridge" && Math.abs(x - c.at[0]) < 400 && Math.abs(y - c.at[1]) < P.RIVER.half + 420);
for (const q of P.ROADS) {
  let along = 0, across = 0, length = 0;
  for (let i = 0; i + 1 < q.at.length; i++) {
    const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], l = Math.hypot(bx - ax, by - ay), ux = (bx - ax) / l, uy = (by - ay) / l;
    length += l;
    for (let s = 128; s + 128 < l; s += 64) {
      const x = ax + ux * s, y = ay + uy * s;
      if (bridged(x, y)) continue; // a bridge's deck carries the way over the bed
      along = Math.max(along, deg(P.ground(x + ux * 128, y + uy * 128) - P.ground(x - ux * 128, y - uy * 128), 256));
      const w = q.half - 48; across = Math.max(across, deg(P.ground(x - uy * w, y + ux * w) - P.ground(x + uy * w, y - ux * w), 2 * w));
    }
  }
  (along > TANK || across > TANK ? faults : notes).push(`way ${q.id}: ${Math.round(length)} long, ${2 * q.half} wide, steepest ${along.toFixed(1)} deg along, ${across.toFixed(1)} across`);
}
// the river's banks: where a tank, a soldier or nobody gets out of the bed (each bank looked at on its own), x from rim to rim
{
  const runs = [], step = 64;
  let last = null;
  for (let x = -P.RIM.from; x <= P.RIM.from; x += step) {
    const y0 = P.riverY(x), dy = (P.riverY(x + 1) - P.riverY(x - 1)) / 2, l = Math.hypot(1, dy), nx = -dy / l, ny = 1 / l;
    let worst = 0;
    for (const side of [-1, 1]) {
      let bank = 0;
      const rb = P.riverBank(x);
      for (let d = rb.half - 64; d < rb.half + rb.bank + 64; d += 64) { // the banks alone, not what lies beyond them
        const a = P.ground(x + side * nx * d, y0 + side * ny * d), b = P.ground(x + side * nx * (d + 128), y0 + side * ny * (d + 128));
        bank = Math.max(bank, deg(b - a, 128));
      }
      worst = Math.max(worst, bank);
    }
    const kind = worst <= TANK ? "tank" : worst <= WALK ? "foot" : "none";
    if (!last || last.kind !== kind) runs.push((last = { kind, from: x, to: x })); else last.to = x;
  }
  const crossable = runs.filter((r) => r.kind !== "none");
  notes.push(`river: ${crossable.map((r) => `${r.kind} ${r.from}..${r.to}`).join(", ")} (the rest: no way out but the crossings)`);
  for (const c of P.CROSSINGS) {
    const r = runs.find((q) => c.x >= q.from - 64 && c.x <= q.to + 64 && q.kind !== "none");
    const want = c.kind === "ford" ? "tank" : c.kind === "gully" ? "foot" : "none";
    const got = runs.find((q) => c.x >= q.from && c.x <= q.to)?.kind;
    if (c.kind !== "bridge" && (!r || (want === "tank" && got !== "tank"))) faults.push(`crossing ${c.id} (${c.kind}) at x ${c.x}: the banks there are "${got}"`);
  }
  // a soldier scrambles out of the bed in places (the grid is 256: a bank cannot be made sheer everywhere); a vehicle only at a ford or a bridge
  // the channel's walls close every stretch but the crossings: a way out of the bed that no wall closes and no crossing explains is a fault
  for (const r of crossable) {
    const open = []; for (let x = r.from; x <= r.to; x += 64) if (!P.walledAt(x)) open.push(x);
    if (open.length && !P.CROSSINGS.some((c) => c.kind !== "bridge" && open.every((x) => Math.abs(x - c.x) <= c.wide))) faults.push(`river: a way out (${r.kind}) at x ${open[0]}..${open.at(-1)} that no wall closes`);
  }
  const walls = P.channelWalls(), short = walls.filter((w) => w.side && !w.deck).filter((w) => w.z1 - Math.max(...w.corners.map(([x, y]) => P.ground(x, y))) < 64);
  (short.length ? faults : notes).push(`channel: ${walls.length} wall pieces (${walls.filter((w) => !w.side).length} headwalls); ${short.length ? `${short.length} stand under 64 over the ground at their foot` : "every piece out of a deck's shadow stands 64 or more over the bank"}; walled from x ${-P.CHANNEL.end} to ${P.CHANNEL.end} but at the fords and gullies`);
  for (const c of P.CROSSINGS.filter((q) => q.kind === "gully")) if (P.walledAt(c.x)) faults.push(`gully ${c.id} is walled`);
}
// the spawns stand on level ground, the nodes on their pads, the zones out of pools and river
for (const team of [1, 2, 3, 4]) {
  const bad = P.spawnSpots(team).filter((s) => P.ground(s.at[0], s.at[1]) !== s.at[2]);
  if (bad.length) faults.push(`team ${team}: ${bad.length} spawns not on the plateau's level`); else notes.push(`team ${team}: 64 spawns on the plateau at z ${P.BASES[team - 1].z}`);
}
for (const n of P.NODES) {
  const z = P.ground(...n.at), off = [0, 1, 2, 3].map((k) => P.ground(n.at[0] + n.r * 0.9 * Math.cos(k * 1.57), n.at[1] + n.r * 0.9 * Math.sin(k * 1.57)) - z);
  if (off.some((v) => Math.abs(v) > 32)) faults.push(`${n.id}: its pad is not level (${off.map(Math.round).join(", ")})`);
  if (P.riverDist(...n.at) < P.riverBank(n.at[0]).half + n.r + 80) faults.push(`${n.id}: its pad reaches the river's bed`);
  const zn = P.ZONES.find((q) => q.letter === n.zone);
  if (!zn || Math.hypot(n.at[0] - zn.at[0], n.at[1] - zn.at[1]) > zn.r - 64) faults.push(`${n.id}: not inside its zone ${n.zone}`);
  else if (Math.abs(P.ground(...n.at) - P.ground(...zn.at)) > P.zoneHeight(zn) - 32) faults.push(`${n.id}: outside its zone's height window`);
  if (P.ROADS.some((q) => { let d = 1e9; for (let i = 0; i + 1 < q.at.length; i++) { const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], dx = bx - ax, dy = by - ay, t = Math.max(0, Math.min(1, ((n.at[0] - ax) * dx + (n.at[1] - ay) * dy) / (dx * dx + dy * dy))); d = Math.min(d, Math.hypot(n.at[0] - ax - t * dx, n.at[1] - ay - t * dy)); } return d < q.half + n.r * 0.5; })) faults.push(`${n.id}: its pad blocks a way`);
}
for (const z of P.ZONES) for (const p of P.POOLS) if (Math.hypot(z.at[0] - p.at[0], z.at[1] - p.at[1]) < z.r + p.r) faults.push(`zone ${z.id} overlaps pool ${p.id}`);
// the design's rules (docs/STRATEGY.txt 20): counts, the bases' distance, the links both ways and fair, a node in every base zone
{
  const field = P.ZONES.filter((z) => !z.base), bases = P.ZONES.filter((z) => z.base);
  const two = (q) => (q.base ?? 0) < 3 && (q.home ?? 0) < 3, zones2 = P.ZONES.filter(two), nodes2 = P.NODES.filter(two); // what a match of two sides has
  if (zones2.length < 6 || zones2.length > 10 || bases.length !== P.BASES.length || P.BASES.some((b) => bases.filter((z) => z.base === b.team && z.start === b.team).length !== 1)) faults.push(`zones: ${zones2.length} with two sides (${bases.length} base zones in all): 6 to 10 with one base zone a side`);
  if (nodes2.length < 8 || nodes2.length > 12) faults.push(`nodes: ${nodes2.length} with two sides, 8 to 12`);
  if (P.ZONES.length > 32 || P.NODES.length > 32) faults.push(`${P.ZONES.length} zones and ${P.NODES.length} nodes: the match mode holds 32 of each`);
  for (const n of P.NODES) if (!n.home && P.ZONES.find((z) => z.letter === n.zone)?.base) faults.push(`${n.id}: a field node in a base zone`);
  for (const b of bases) if (!P.NODES.some((n) => n.home === b.base && n.zone === b.letter)) faults.push(`base zone ${b.letter} has no home node`);
  const apart = Math.hypot(P.BASES[0].hq[0] - P.BASES[1].hq[0], P.BASES[0].hq[1] - P.BASES[1].hq[1]);
  (apart < 12000 ? faults : notes).push(`bases ${Math.round(apart)} apart (12,000 at least)`);
  // every two of the four: 28,000 at least (the owner, 2026-12-22: spaced out enough), over any base weapon's or mast's reach (10,000 at most)
  for (const a of P.BASES) for (const b of P.BASES) if (a.team < b.team) { const d = Math.hypot(a.at[0] - b.at[0], a.at[1] - b.at[1]); (d < 28000 ? faults : notes).push(`${a.name} to ${b.name}: ${Math.round(d)} (28,000 at least)`); }
  for (const b of P.BASES) for (const z of field) { const d = Math.hypot(b.at[0] - z.at[0], b.at[1] - z.at[1]); if (d < 4000 + z.r) faults.push(`${b.name}: a build truck at home (4,000) reaches into zone ${z.letter}`); }
  for (const b of P.BASES) { const w = b.rect[2] - b.rect[0], h = b.rect[3] - b.rect[1]; (Math.max(w, h) < 3000 ? faults : notes).push(`${b.name}: plateau ${w} x ${h}`); }
  const rich = [1, 2].map((s) => nodes2.filter((n) => (n.home ? n.home === s : (s === 1 ? n.n <= nodes2.length / 2 : n.n > nodes2.length / 2))).reduce((t, n) => t + n.richness, 0));
  (rich[0] !== rich[1] ? faults : notes).push(`richness by halves: ${rich.join(" / ")}`);
  // three ways from base to base through the links
  // (of a match of two sides: the third and fourth bases' zones are out of it, and no way may lead over them)
  const routes = []; const walk = (at, seen) => { if (at === "I") { routes.push(seen.join("")); return; } for (const l of P.ZONES.find((z) => z.letter === at).links) if (!seen.includes(l) && zones2.some((z) => z.letter === l)) walk(l, [...seen, l]); };
  walk("A", ["A"]);
  // three clear routes: one down each lane (west through C, the middle through E, east through G), none longer than four steps
  const lanes = ["C", "E", "G"].map((via) => routes.filter((r) => r.includes(via)).sort((a, b) => a.length - b.length)[0]);
  (lanes.some((r) => !r || r.length > 5) ? faults : notes).push(`links: ${P.LINKS.map((l) => l.join("-")).join(" ")}; ${routes.length} routes from base to base; the lanes: west ${lanes[0]}, middle ${lanes[1]}, east ${lanes[2]}`);
  for (const f of ["C", "G"]) { const z = P.ZONES.find((q) => q.letter === f); if (!z.links.some((l) => !P.ZONES.find((q) => q.letter === l).base)) faults.push(`flank ${f} links to no field zone`); }
  for (const z of field) notes.push(`zone ${z.letter} ${z.name}: r ${z.r}, height ${P.zoneHeight(z)}, links ${z.links.join(",")}, nodes ${P.NODES.filter((n) => n.zone === z.letter).map((n) => n.n).join(",") || "none"}`);
}
// the set pieces: debris leaves every way a lane a tank gets through (260 clear), and keeps off the nodes' pads and out of the channel's bed
{
  const size = (kind) => P.PROPS[kind] ?? P.BARRICADES[kind];
  let worst = 1e9, where = "";
  for (const q of P.ROADS) for (let i = 0; i + 1 < q.at.length; i++) {
    const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], l = Math.hypot(bx - ax, by - ay), ux = (bx - ax) / l, uy = (by - ay) / l;
    const on = [];
    for (const p of P.SETPIECES) for (const it of p.items) if (it.at && size(it.kind)) {
      const rx = it.at[0] - ax, ry = it.at[1] - ay, along = rx * ux + ry * uy, side = -rx * uy + ry * ux, sz = size(it.kind);
      if (along < 0 || along > l || Math.abs(side) > q.half + 100) continue;
      const turned = Math.abs(Math.sin(((it.yaw ?? 0) * Math.PI) / 180 - Math.atan2(uy, ux))), w = sz.wid * (1 - turned) + sz.len * turned;
      on.push({ along, a: side - w / 2, b: side + w / 2, id: p.id });
    }
    for (const o of on) {
      const near = on.filter((m) => Math.abs(m.along - o.along) < 220).sort((m, n) => m.a - n.a);
      let edge = -q.half, gap = 0;
      for (const m of near) { gap = Math.max(gap, m.a - edge); edge = Math.max(edge, m.b); }
      gap = Math.max(gap, q.half - edge);
      if (gap < worst) { worst = gap; where = `${q.id} by ${o.id}`; }
    }
  }
  (worst < 260 ? faults : notes).push(`set pieces: ${P.SETPIECES.length} (${P.SETPIECES.reduce((n, p) => n + p.items.length, 0)} items); the narrowest lane they leave on a way is ${Math.round(worst)} (${where})`);
  const bars = P.SETPIECES.flatMap((p) => p.items).filter((it) => P.BARRICADES[it.kind]).length, props = P.SETPIECES.flatMap((p) => p.items).filter((it) => P.PROPS[it.kind]).length;
  (bars > P.MAP_BARRICADES_MOST ? faults : notes).push(`set pieces: ${props} props, ${bars} barricades (st_build stands ${P.MAP_BARRICADES_MOST} of a map's at most)`);
  for (const p of P.SETPIECES) for (const it of p.items) {
    const at = it.at ?? it.from;
    if (P.NODES.some((n) => Math.hypot(at[0] - n.at[0], at[1] - n.at[1]) < n.r + 48)) faults.push(`set piece ${p.id}: a ${it.kind} on a node's pad`);
    if (P.riverDist(at[0], at[1]) < P.riverBank(at[0]).half && !it.bed) faults.push(`set piece ${p.id}: a ${it.kind} in the channel's bed`);
    if (it.bed) { // a wreck in the bed on purpose: the bed's way past it stays open (the bed is a sunken way along the map)
      const sz = size(it.kind), a = ((it.yaw ?? 0) * Math.PI) / 180, k = (P.riverY(at[0] + 1) - P.riverY(at[0] - 1)) / 2, turned = Math.abs(Math.sin(a - Math.atan(k)));
      const w = sz.wid * (1 - turned) + sz.len * turned, off = P.riverDist(at[0], at[1]), room = P.riverBank(at[0]).half - P.CHANNEL.inset + off - w / 2; // the wider side, between the hull and the far wall
      (room < 260 ? faults : notes).push(`set piece ${p.id}: a ${it.kind} in the bed on purpose; ${Math.round(room)} of the bed's width open past it`);
    }
  }
}
// the ruins (landmarks.mjs): nothing of them on a way, a node's pad, the bed, a landing square, a forward spot, a base's yard, truck,
// barracks or helipad; the ways that pass under them keep 200 of headroom
{
  const D = design(), toWay = (x, y) => Math.min(...P.ROADS.map((q) => { let d = 1e9; for (let i = 0; i + 1 < q.at.length; i++) { const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], dx = bx - ax, dy = by - ay, t = Math.max(0, Math.min(1, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy))); d = Math.min(d, Math.hypot(x - ax - t * dx, y - ay - t * dy)); } return d - q.half; }));
  const where = new Map(), fault = (what, why) => { const k = `${what}: ${why}`; where.set(k, (where.get(k) ?? 0) + 1); };
  for (const f of D.footprints) {
    const pts = f.poly ?? [f.at];
    for (const [x, y] of pts) {
      if (toWay(x, y) < 24 && !f.what.startsWith("bridge")) fault(f.what, "a footprint on a way"); // a bridge's truss stands on its deck's rails
      if (P.NODES.some((n) => Math.hypot(x - n.at[0], y - n.at[1]) < n.r + 24)) fault(f.what, "a footprint on a node's pad");
      if (Math.abs(x) < P.CHANNEL.end && P.riverDist(x, y) < P.riverBank(x).half - 24) fault(f.what, "a footprint in the channel's bed");
      if (P.FORWARD.some((q) => Math.hypot(x - q.at[0], y - q.at[1]) < 420)) fault(f.what, "a footprint on a forward spot");
      for (const b of P.BASES) { if (Math.abs(x - b.yard[0]) < 600 && Math.abs(y - b.yard[1]) < 600) fault(f.what, "a footprint on a spawn yard"); for (const q of [b.hq, b.barracks, b.helipad]) if (Math.hypot(x - q[0], y - q[1]) < 400) fault(f.what, "a footprint on a base's truck, barracks or helipad"); }
    }
  }
  let low = 1e9, lowAt = "";
  for (const p of D.parts) for (const [x, y, z] of p.pts) {
    if (P.landings().some((l) => Math.abs(x - l.at[0]) < 300 && Math.abs(y - l.at[1]) < 300)) fault(p.what, "a part over a landing square");
    if (!p.walk && !p.what.startsWith("bridge") && toWay(x, y) < 0) { const over = z - P.ground(x, y); if (over < low) { low = over; lowAt = p.what; } }
  }
  for (const p of D.parts) { // a long part (a pipe, a gallery) over a way: along its length too
    if (p.walk || p.what.startsWith("bridge")) continue;
    const xs = p.pts.map((q) => q[0]), ys = p.pts.map((q) => q[1]);
    if (Math.max(Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys)) < 400) continue;
    for (let i = 0; i < p.pts.length; i++) for (let j = i + 1; j < p.pts.length; j++) for (const t of [0.2, 0.4, 0.6, 0.8]) {
      const [x, y, z] = p.pts[i].map((v, k) => v + (p.pts[j][k] - v) * t);
      if (toWay(x, y) < 0) { const over = z - P.ground(x, y); if (over < low) { low = over; lowAt = p.what; } }
    }
  }
  for (const [k, n] of where) faults.push(`ruins: ${k} (${n} corners)`);
  (low < 200 ? faults : notes).push(`ruins: ${D.parts.length} parts, ${D.footprints.length} on the ground, ${D.lights.length} lights; the lowest part over a way stands ${Math.round(low)} up (${lowAt})`);
}
// getting there: forward spawns by a way, landing places level and in their zone, helipads on the plateau clear of the yard, truck and barracks
{
  const toWay = (x, y) => Math.min(...P.ROADS.map((q) => { let d = 1e9; for (let i = 0; i + 1 < q.at.length; i++) { const [ax, ay] = q.at[i], [bx, by] = q.at[i + 1], dx = bx - ax, dy = by - ay, t = Math.max(0, Math.min(1, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy))); d = Math.min(d, Math.hypot(x - ax - t * dx, y - ay - t * dy)); } return d - q.half; }));
  for (const f of P.FORWARD) { const d = toWay(...f.at); if (d > 900) faults.push(`forward spot ${f.id}: ${Math.round(d)} off a way (a vehicle drives up to it)`); }
  notes.push(`forward spots: ${P.FORWARD.length} (${P.FORWARD.map((f) => f.id).join(", ")}), each by a way`);
  for (const l of P.landings()) { const z = P.ZONES.find((q) => q.letter === l.zone); if (!l.at || l.rise > 64 || Math.hypot(l.at[0] - z.at[0], l.at[1] - z.at[1]) > z.r) faults.push(`landing ${l.id}: not a level 512 square in its zone`); }
  notes.push(`landing places: ${P.landings().map((l) => `${l.id} (rise ${l.rise})`).join(", ")}`);
  for (const b of P.BASES) {
    const [x, y] = b.helipad, inside = x - 256 > b.rect[0] && x + 256 < b.rect[2] && y - 256 > b.rect[1] && y + 256 < b.rect[3];
    const clear = [b.hq, b.yard, b.barracks, ...P.NODES.filter((n) => n.home === b.team).map((n) => n.at)].every((q) => Math.hypot(q[0] - x, q[1] - y) > 640);
    (inside && clear ? notes : faults).push(`${b.name}: helipad at ${x} ${y}${inside && clear ? "" : " is off the plateau or on its yard, truck, barracks or node"}`);
  }
}
// the same for both sides: every height turned half round
{
  let worst = 0;
  for (let x = -24000; x <= 24000; x += 777) for (let y = -24000; y <= 24000; y += 777) worst = Math.max(worst, Math.abs(P.ground(x, y) - P.ground(-x, -y)));
  (worst > 32 ? faults : notes).push(`symmetry: the ground and its half-turn differ by ${worst} at most`);
  const dist = (a, b) => Math.round(Math.hypot(a[0] - b[0], a[1] - b[1]));
  for (const b of P.BASES) notes.push(`${b.name}: zones at ${P.ZONES.map((z) => dist(b.hq, z.at)).join(", ")}; nodes at ${P.NODES.map((n) => dist(b.hq, n.at)).join(", ")}`);
}
for (const n of notes) console.log(`  ${n}`);
for (const f of faults) console.log(`  FAULT ${f}`);
console.log(faults.length ? `${faults.length} faults` : "no faults");
process.exit(faults.length ? 1 : 0);
