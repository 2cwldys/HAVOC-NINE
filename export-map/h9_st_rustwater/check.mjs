// Checks of the plan alone (no compile, no SMAK): that the ways are drivable, that the river is crossed only where the plan says, that the
// spawns, nodes and zones stand where they should, and that the map is the same for both sides.
//   node check.mjs        prints what it finds; exits 1 on a fault
import * as P from "./plan.mjs";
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
  const walls = P.channelWalls(), short = walls.filter((w) => w.side && !P.DECKS.some((q) => w.corners.every(([x]) => x >= q.x0 - 2 && x <= q.x1 + 2))).filter((w) => w.z1 - Math.max(...w.corners.map(([x, y]) => P.ground(x, y))) < 64);
  (short.length ? faults : notes).push(`channel: ${walls.length} wall pieces (${walls.filter((w) => !w.side).length} headwalls); ${short.length ? `${short.length} stand under 64 over the ground at their foot` : "every piece out of a deck's shadow stands 64 or more over the bank"}; walled from x ${-P.CHANNEL.end} to ${P.CHANNEL.end} but at the fords and gullies`);
  for (const c of P.CROSSINGS.filter((q) => q.kind === "gully")) if (P.walledAt(c.x)) faults.push(`gully ${c.id} is walled`);
}
// the spawns stand on level ground, the nodes on their pads, the zones out of pools and river
for (const team of [1, 2]) {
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
  if (P.ZONES.length < 6 || P.ZONES.length > 10 || bases.length !== 2) faults.push(`zones: ${P.ZONES.length} (${bases.length} base): 6 to 10 with one base zone a side`);
  if (P.NODES.length < 8 || P.NODES.length > 12) faults.push(`nodes: ${P.NODES.length}, 8 to 12`);
  for (const b of bases) if (!P.NODES.some((n) => n.home === b.base && n.zone === b.letter)) faults.push(`base zone ${b.letter} has no home node`);
  const apart = Math.hypot(P.BASES[0].hq[0] - P.BASES[1].hq[0], P.BASES[0].hq[1] - P.BASES[1].hq[1]);
  (apart < 12000 ? faults : notes).push(`bases ${Math.round(apart)} apart (12,000 at least)`);
  for (const b of P.BASES) { const w = b.rect[2] - b.rect[0], h = b.rect[3] - b.rect[1]; (Math.max(w, h) < 3000 ? faults : notes).push(`${b.name}: plateau ${w} x ${h}`); }
  const rich = [1, 2].map((s) => P.NODES.filter((n) => (n.home ? n.home === s : (s === 1 ? n.n <= P.NODES.length / 2 : n.n > P.NODES.length / 2))).reduce((t, n) => t + n.richness, 0));
  (rich[0] !== rich[1] ? faults : notes).push(`richness by halves: ${rich.join(" / ")}`);
  // three ways from base to base through the links
  const routes = []; const walk = (at, seen) => { if (at === "I") { routes.push(seen.join("")); return; } for (const l of P.ZONES.find((z) => z.letter === at).links) if (!seen.includes(l)) walk(l, [...seen, l]); };
  walk("A", ["A"]);
  // three clear routes: one down each lane (west through C, the middle through E, east through G), none longer than four steps
  const lanes = ["C", "E", "G"].map((via) => routes.filter((r) => r.includes(via)).sort((a, b) => a.length - b.length)[0]);
  (lanes.some((r) => !r || r.length > 5) ? faults : notes).push(`links: ${P.LINKS.map((l) => l.join("-")).join(" ")}; ${routes.length} routes from base to base; the lanes: west ${lanes[0]}, middle ${lanes[1]}, east ${lanes[2]}`);
  for (const f of ["C", "G"]) { const z = P.ZONES.find((q) => q.letter === f); if (!z.links.some((l) => !P.ZONES.find((q) => q.letter === l).base)) faults.push(`flank ${f} links to no field zone`); }
  for (const z of field) notes.push(`zone ${z.letter} ${z.name}: r ${z.r}, height ${P.zoneHeight(z)}, links ${z.links.join(",")}, nodes ${P.NODES.filter((n) => n.zone === z.letter).map((n) => n.n).join(",") || "none"}`);
}
// the same for both sides: every height turned half round
{
  let worst = 0;
  for (let x = -9000; x <= 9000; x += 333) for (let y = -9000; y <= 9000; y += 333) worst = Math.max(worst, Math.abs(P.ground(x, y) - P.ground(-x, -y)));
  (worst > 32 ? faults : notes).push(`symmetry: the ground and its half-turn differ by ${worst} at most`);
  const dist = (a, b) => Math.round(Math.hypot(a[0] - b[0], a[1] - b[1]));
  for (const b of P.BASES) notes.push(`${b.name}: zones at ${P.ZONES.map((z) => dist(b.hq, z.at)).join(", ")}; nodes at ${P.NODES.map((n) => dist(b.hq, n.at)).join(", ")}`);
}
for (const n of notes) console.log(`  ${n}`);
for (const f of faults) console.log(`  FAULT ${f}`);
console.log(faults.length ? `${faults.length} faults` : "no faults");
process.exit(faults.length ? 1 : 0);
