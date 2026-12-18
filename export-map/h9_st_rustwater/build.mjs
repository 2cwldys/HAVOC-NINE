// h9_st_rustwater, built with SMAK: Rustwater's ground (plan.mjs has the plan). TERRAIN STAGE: the ground, the sky round it, the walls
// nobody passes, a block-out of the tall landmarks (their size and place, not their look) and the first spawns. No lights but the sun;
// the mode's info_st_base, info_st_node and info_st_zone from the plan; the rest is README.txt, "LEFT FOR THE PRODUCTION BUILD".
//   node textures.mjs && node sky.mjs          once, or after a change to them (out/h9rustwater.wad, out/gfx/env)
//   node build.mjs [--bare] [--compile [--draft]]
//        out/h9_st_rustwater.map, then the .bsp (BSP2, Xash only: docs/XASH_MAPPING_LIMITATIONS.txt), and out/counts.json: the
//        brushes before the compile and every limit after it. --bare leaves the block-out out (the ground alone).
// The compile takes ../heavy.mjs's lock (one heavy job at a time) and runs below normal priority.
import { heavyLock } from "../heavy.mjs";
import { existsSync, mkdirSync, writeFileSync } from "node:fs";
import { constants, setPriority } from "node:os";
import { join } from "node:path";
import { M, NAME, OUT, S, SKY, VHLT, WADS } from "./lib.mjs";
import * as P from "./plan.mjs";
import { SUN } from "./sky.mjs";
const { box, prism, cylinder, solid, pointEntity, brushEntity, sunLight } = S;
mkdirSync(OUT, { recursive: true });
const flags = process.argv.slice(2), BARE = flags.includes("--bare");
for (const w of WADS) if (!existsSync(w)) throw new Error(`no ${w}: run node textures.mjs first (or set H9_GAME / H9_VHLT)`);

const t = (name, scale = 1) => ({ name, scale });
const GROUND_SCALE = 4; // one repeat of a 256 picture in 1,024 units; a luxel is then 64 units of ground, which keeps the light small
const RUST = t("metal_rusty5eee", 2), CRETE = t("crete32b", 2), STEEL = t("metal6a", 1), DARK = t("metal2", 1), CONC = t("concrete2", 2);
const world = [], ground = [], blockout = [], channel = [], ents = [];

// ---- the ground ------------------------------------------------------------------------------------------------------------------------
// The adaptive grid's cells (plan.mjs GRID, kit.mjs adaptive): each is two triangles, one brush each, from ZLO up to the ground (as
// ../adv_space_asteroid's field), or one box where its four corners are level. Cells of 1,024 on open ground, 512 and 256 where the shape
// needs them; a fine cell's corner on a coarse cell's edge lies on that edge, so nothing cracks where they meet.
const stats = { cells: 0, level: 0, triangles: 0, sizes: {}, textures: {} };
{
  const E = P.EDGE, V = P.ground.vertex;
  const wear = (name, up) => ({ name, scale: GROUND_SCALE, align: up > 0.7 ? "world" : "auto" });
  const count = (name) => { stats.textures[name] = (stats.textures[name] ?? 0) + 1; };
  const faces = [[0, 1, 2], [3, 4, 5], [0, 1, 3], [1, 2, 4], [2, 0, 5]];
  for (const L of P.ground.leaves) {
    stats.cells++; stats.sizes[L.s] = (stats.sizes[L.s] ?? 0) + 1;
    const c = [[L.x, L.y], [L.x + L.s, L.y], [L.x + L.s, L.y + L.s], [L.x, L.y + L.s]].map(([x, y]) => [x, y, V(x, y)]);
    const edge = L.x <= -E || L.y <= -E || L.x + L.s >= E || L.y + L.s >= E;
    if (c.every((q) => q[2] === c[0][2])) {
      const name = P.surface(L.x + L.s / 2, L.y + L.s / 2, 1);
      ground.push(box([L.x, L.y, P.ZLO], [L.x + L.s, L.y + L.s, c[0][2]], { top: wear(name, 1), bottom: "NULL", sides: edge ? wear(P.TEX.rock, 0) : "NULL" }));
      stats.level++; count(name);
      continue;
    }
    const tris = P.ground.odd(L) ? [[c[0], c[1], c[2]], [c[0], c[2], c[3]]] : [[c[0], c[1], c[3]], [c[1], c[2], c[3]]];
    for (const tri of tris) {
      const [a, b, d] = tri, u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], v = [d[0] - a[0], d[1] - a[1], d[2] - a[2]];
      const nrm = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]], up = Math.abs(nrm[2]) / Math.hypot(...nrm);
      const name = P.surface((a[0] + b[0] + d[0]) / 3, (a[1] + b[1] + d[1]) / 3, up);
      const worn = (nn) => (nn[2] > 1e-6 ? wear(name, nn[2]) : Math.abs(nn[2]) < 1e-6 && edge ? wear(P.TEX.rock, 0) : { name: "NULL", scale: 1 });
      ground.push(solid([...tri.map(([x, y]) => [x, y, P.ZLO]), ...tri], worn, { faces }));
      stats.triangles++; count(name);
    }
  }
  // the box round it all: the sky over and round, the bottom sealed under the ground; and the walls nobody passes, just inside the rim's crest
  const E1 = E + 16, top = P.SKY_TOP, low = P.ZLO;
  world.push(box([-E1, -E1, low - 16], [E1, E1, low], "NULL"));
  for (const b of [[-E1, -E1, top, E1, E1, top + 16], [-E1, -E1, low, -E, E1, top], [E, -E1, low, E1, E1, top], [-E, -E1, low, E, -E, top], [-E, E, low, E, E1, top]]) world.push(box(b.slice(0, 3), b.slice(3), "sky"));
  const W = P.CLIP;
  for (const b of [[-W - 16, -W - 16, low, -W, W + 16, top], [W, -W - 16, low, W + 16, W + 16, top], [-W, -W - 16, low, W, -W, top], [-W, W, low, W, W + 16, top]]) world.push(box(b.slice(0, 3), b.slice(3), "clip"));
}

// ---- the channel: the river's concrete walls and its headwalls (plan.mjs channelWalls) -----------------------------------------------------
const WALL = t(P.TEX.channel, 1);
for (const w of P.channelWalls()) channel.push(solid([...w.corners.map(([x, y]) => [x, y, w.z0]), ...w.corners.map(([x, y]) => [x, y, w.z1])], WALL));

// ---- the block-out: the tall things, to judge the size and the sight lines by (production replaces them) ----------------------------
const G = (x, y) => Math.round(P.ground(x, y));
const low = (pts, r = 0) => Math.min(...pts.flatMap(([x, y]) => [G(x, y), G(x + r, y), G(x - r, y), G(x, y + r), G(x, y - r)]));
/** A beam lying from a to b (plan), w wide, from z0 to z1. */
function beam(a, b, w, z0, z1, tex) {
  const dx = b[0] - a[0], dy = b[1] - a[1], l = Math.hypot(dx, dy), nx = (-dy / l) * (w / 2), ny = (dx / l) * (w / 2);
  const ring = [[a[0] + nx, a[1] + ny], [b[0] + nx, b[1] + ny], [b[0] - nx, b[1] - ny], [a[0] - nx, a[1] - ny]].map((p) => p.map(Math.round));
  return solid([...ring.map(([x, y]) => [x, y, z0]), ...ring.map(([x, y]) => [x, y, z1])], tex);
}
/** A frustum: a ring of `sides` at r0 on z0 and r1 on z1. */
const frustum = ([x, y], r0, r1, z0, z1, tex, sides = 12) => {
  const ring = (r, z) => Array.from({ length: sides }, (_, k) => [x + r * Math.cos((2 * Math.PI * k) / sides), y + r * Math.sin((2 * Math.PI * k) / sides), z]);
  // the side faces from three corners each (two below, one above): corners off by a rounding still share their planes, and the brush closes
  const lo = ring(r0, z0), hi = ring(r1, z1), threes = lo.map((p, k) => [p, lo[(k + 1) % sides], hi[k]]);
  return S.solidOfPlanes([...threes, [lo[0], lo[2], lo[1]], [hi[0], hi[1], hi[2]]], [x, y, (z0 + z1) / 2], tex);
};
const col = (at, r, h, tex, sides = 12) => { const z = low([at], r); return cylinder("z", at, r, z - 24, z + h, tex, { sides, snap: 1 }); };
if (!BARE) {
  for (const L of P.LANDMARKS) {
    const p = L.parts;
    if (L.kind === "foundry") {
      for (const [x, y] of p.stacks) blockout.push(col([x, y], 140, 1500, CRETE, 16), frustum([x, y], 200, 160, low([[x, y]], 230) - 24, low([[x, y]], 230) + 220, RUST, 16));
      for (const [cx, cy, r] of p.halls) { // roofless blast halls: four walls with gaps, on the ground's lowest corner
        const h = Math.round(r * 0.7), x0 = cx - h, x1 = cx + h, y0 = cy - h, y1 = cy + h, z0 = low([[x0, y0], [x1, y0], [x0, y1], [x1, y1]]) - 24, z1 = z0 + 520, w = 32;
        blockout.push(box([x0, y0, z0], [cx - 96, y0 + w, z1], CRETE), box([cx + 96, y0, z0], [x1, y0 + w, z1 - 140], CRETE), box([x0, y1 - w, z0], [x1, y1, z1], CRETE),
          box([x0, y0 + w, z0], [x0 + w, y1 - w, z1 - 60], CRETE), box([x1 - w, y0 + w, z0], [x1, cy - 96, z1], CRETE), box([x1 - w, cy + 96, z0], [x1, y1 - w, z1], CRETE));
      }
      // the gantry over the middle ford: a tower on each bank, a girder across the bed 420 up
      const [a, b] = p.gantry;
      for (const q of [a, b]) blockout.push(box([q[0] - 48 + 420, q[1] - 48, low([[q[0] + 420, q[1]]], 48) - 24], [q[0] + 48 + 420, q[1] + 48, 520], STEEL));
      blockout.push(beam([a[0] + 420, a[1]], [b[0] + 420, b[1]], 64, 420, 470, STEEL));
    } else if (L.kind === "cooling towers") {
      for (const [x, y, r] of p.towers) { const z = low([[x, y]], r); blockout.push(frustum([x, y], r, r * 0.72, z - 24, z + 560, CONC, 16), frustum([x, y], r * 0.72, r * 0.8, z + 560, z + 900, CONC, 16)); }
    } else if (L.kind === "relay mast") {
      const [mx, my] = p.mast, z = low([[mx, my]], 120);
      blockout.push(frustum([mx, my], 110, 30, z - 24, z + 1300, STEEL, 4), box([mx - 160, my - 140, z - 24], [mx + 160, my + 140, z + 160], CRETE));
    } else if (L.kind === "pump house") {
      for (const [x, y, r] of p.tanks) blockout.push(col([x, y], r, 260, RUST, 16));
      const [hx, hy, hr] = p.house, h = Math.round(hr * 0.7), z = low([[hx, hy]], hr);
      blockout.push(box([hx - h, hy - h * 0.7, z - 24], [hx + h, hy + h * 0.7, z + 300], CRETE));
    } else if (L.kind === "rail yard") {
      const [tx, ty] = p.tower, z = low([[tx, ty]], 60); blockout.push(box([tx - 60, ty - 60, z - 24], [tx + 60, ty + 60, z + 520], STEEL));
      // the yard's ore cars are the derailed_cars set piece (plan.mjs SETPIECES), not blocks here
    } else if (L.kind === "slag heaps") { // an ore conveyor on legs, high enough over the ways to drive under
      const [a, b] = p.conveyor, top = Math.max(...[0, 0.25, 0.5, 0.75, 1].map((f) => G(a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f))) + 300;
      blockout.push(beam(a, b, 80, top, top + 40, RUST));
      for (const f of [0.08, 0.5, 0.92]) { const q = [a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f]; blockout.push(box([q[0] - 16, q[1] - 16, low([q], 16) - 24], [q[0] + 16, q[1] + 16, top], STEEL)); }
    } else if (L.kind === "tailings") {
      const [x, y, r] = p.tank, z = low([[x, y]], r); blockout.push(cylinder("z", [x, y], r, z - 24, z + 140, CONC, { sides: 16, snap: 1 }));
    }
  }
  // the rail bridges: a deck at the banks' height across the bed, on three piers
  for (const c of P.CROSSINGS.filter((q) => q.kind === "bridge")) {
    const [x, y] = c.at, reach = P.RIVER.half + 360, y0 = y - reach, y1 = y + reach, za = G(x, y0), zb = G(x, y1);
    blockout.push(prism("x", [[y0, za - 32], [y1, zb - 32], [y1, zb], [y0, za]], x - 352, x + 352, CRETE));
    for (const s of [-1, 1]) blockout.push(prism("x", [[y0, za], [y1, zb], [y1, zb + P.CHANNEL.parapet], [y0, za + P.CHANNEL.parapet]], s < 0 ? x - 352 : x + 328, s < 0 ? x - 328 : x + 352, RUST)); // rails as high as the channel's parapet: nobody jumps off into the bed
    for (const f of [-0.5, 0, 0.5]) { const py = y + f * P.RIVER.half * 1.4, top = Math.round(za + ((zb - za) * (py - y0)) / (y1 - y0)) - 32; blockout.push(box([x - 300, py - 40, P.RIVER.floor - 64], [x + 300, py + 40, top], CRETE)); }
  }
}

// ---- the set pieces: the last battle's wreckage, each placed with a purpose (plan.mjs SETPIECES) ----------------------------------------
// The props (plan.mjs PROPS: the tank wreck, pipes, girders, slabs, ore cars, the tower shell and the stack crown) stand as static models:
// env_sprite (not solid, not shot), each with a clip box of its size over it (world brushes of clip, which cut no visible leaves). env_sprite
// copies a yaw with no roll into the roll (a sprite's habit), so a prop with no roll is given 0.01. The barricades (plan.mjs BARRICADES)
// are the mode's st_barricade (st_build.sma stands them again each match, destructible, nobody's). The APC and the truck have no model yet,
// and the stack's fallen shaft none: brushes.
const setpiece = [], clips = [];
const HULK = t("metal2", 1), BURNT = t("metal_rusty5ccc", 1); // burnt hulls, rust where the paint went
/** A box turned to `yaw` about (cx, cy): `len` along it, `wid` across, from z0 to z1; `along` moves it forward; `lean` shifts its top sideways. */
function obox([cx, cy], yaw, len, wid, z0, z1, tex, { along = 0, lean = 0 } = {}) {
  const a = (yaw * Math.PI) / 180, ux = Math.cos(a), uy = Math.sin(a), ox = cx + ux * along, oy = cy + uy * along;
  const ring = [[1, 1], [-1, 1], [-1, -1], [1, -1]].map(([i, j]) => [ox + (ux * len * i) / 2 - (uy * wid * j) / 2, oy + (uy * len * i) / 2 + (ux * wid * j) / 2]);
  // from its planes, each through three corners (two at the foot, one at the top), so that rounding no corner leaves a face open
  const lo = ring.map(([x, y]) => [x, y, z0]), hi = ring.map(([x, y]) => [x - uy * lean, y + ux * lean, z1]);
  const threes = lo.map((p, k) => [p, lo[(k + 1) % 4], hi[k]]);
  return S.solidOfPlanes([...threes, [lo[0], lo[2], lo[1]], [hi[0], hi[1], hi[2]]], [ox - (uy * lean) / 2, oy + (ux * lean) / 2, (z0 + z1) / 2], tex);
}
const footZ = (at, r) => low([at], r) - 8;
const stats2 = { props: 0, barricades: 0, clips: 0 };
for (const p of P.SETPIECES) for (const it of p.items) {
  const prop = P.PROPS[it.kind], bar = P.BARRICADES[it.kind];
  if (prop) {
    const z = Math.round(P.ground(it.at[0], it.at[1])), roll = it.roll ?? 0, r = (roll * Math.PI) / 180;
    ents.push(pointEntity("env_sprite", [it.at[0], it.at[1], z], { model: `models/h9/strategy/${prop.model}.mdl`, angles: [it.pitch ?? 0, Math.round(it.yaw), roll || 0.01], framerate: 0, rendermode: 0, renderamt: 255 }));
    const wid = prop.wid * Math.abs(Math.cos(r)) + prop.h * Math.abs(Math.sin(r)), h = prop.wid * Math.abs(Math.sin(r)) + prop.h * Math.abs(Math.cos(r));
    clips.push(obox(it.at, it.yaw, Math.max(prop.len, 32), Math.max(wid, 24), footZ(it.at, prop.len / 2), z + Math.max(Math.round(h), 32), "clip"));
    stats2.props++; stats2.clips++;
    continue;
  }
  if (bar) {
    ents.push(pointEntity("st_barricade", [it.at[0], it.at[1], Math.round(P.ground(it.at[0], it.at[1]))], { kind: bar.kind, team: 0, angles: [0, Math.round(it.yaw), 0], targetname: `st_bar_${bar.kind}` }));
    stats2.barricades++;
    continue;
  }
  if (it.kind === "apc") {
    const z = footZ(it.at, 160);
    setpiece.push((it.roll ?? 0) > 45 ? obox(it.at, it.yaw, 300, 100, z, z + 150, HULK) : obox(it.at, it.yaw, 300, 150, z, z + 100, HULK));
  } else if (it.kind === "truck") {
    const z = footZ(it.at, 160);
    setpiece.push(obox(it.at, it.yaw, 112, 120, z, z + 120, BURNT, { along: 130 }), obox(it.at, it.yaw, 250, 120, z + 24, z + 72, HULK, { along: -60 }));
  } else if (it.kind === "beam") {
    const mid = [(it.from[0] + it.to[0]) / 2, (it.from[1] + it.to[1]) / 2], yaw = (Math.atan2(it.to[1] - it.from[1], it.to[0] - it.from[0]) * 180) / Math.PI, len = Math.hypot(it.to[0] - it.from[0], it.to[1] - it.from[1]);
    const z = low([it.from, mid, it.to], it.w / 2) - 16;
    setpiece.push(obox(mid, yaw, len, it.w, z, z + (it.h ?? it.w), CRETE));
  } else throw new Error(`set piece ${p.id}: no way to make a ${it.kind}`);
}
world.push(...clips);
// the nodes: the resource node prop on every pad (export-weapons/strategy st_node.mdl; the refinery stands over it)
for (const nd of P.NODES) ents.push(pointEntity("env_sprite", [nd.at[0], nd.at[1], Math.round(P.ground(nd.at[0], nd.at[1]))], { model: "models/h9/strategy/st_node.mdl", angles: [0, 0, 0.01], framerate: 0, rendermode: 0, renderamt: 255 }));

// a brush the compiler would drop (an edge with no face opposite: corners rounded to whole units can do it) is said here, not found as a hole
for (const [name, list] of [["block-out", blockout], ["channel", channel], ["set piece", setpiece]]) for (const [k, b] of list.entries()) { const f = S.csgFaults(b); if (f.open.length || f.outside.length) console.log(`  ${name} brush ${k}: ${f.open.length} open edges, ${f.outside.length} corners outside: fix it`); }

// ---- the entities ------------------------------------------------------------------------------------------------------------------------
ents.push(sunLight([0, 0, P.SKY_TOP - 128], { pitch: SUN.pitch, yaw: SUN.yaw, color: SUN.color, brightness: SUN.brightness, _diffuse_light: SUN.diffuse }));
const spawns = [1, 2].flatMap((team) => P.spawnSpots(team));
ents.push(S.playerStart(spawns[0].at, spawns[0].yaw));
for (const s of spawns) ents.push(S.playerStart(s.at, s.yaw, "info_player_deathmatch"), S.playerStart(s.at, s.yaw, `info_player_team${s.team}`));
// the mode's places (docs/STRATEGY.txt 20.2), from the plan: the plugin reads these, or configs/strategy/<map>.ini over them
const at3 = ([x, y], up = 0) => [x, y, Math.round(P.ground(x, y)) + up];
for (const b of P.BASES) ents.push(pointEntity("info_st_base", at3(b.hq, 16), { team: b.team, angles: [0, b.yaw, 0], barracks: `${b.barracks[0]} ${b.barracks[1]} ${b.z + 16} ${b.barracks[2]}`, targetname: `st_base_${b.team}` }));
for (const n of P.NODES) ents.push(pointEntity("info_st_node", at3(n.at, 8), { targetname: n.id, netname: n.name, richness: n.richness, zone: n.zone, home: n.home }));
for (const z of P.ZONES) ents.push(pointEntity("info_st_zone", at3(z.at, 8), { targetname: `st_zone_${z.letter.toLowerCase()}`, letter: z.letter, name: z.name, radius: z.r, height: P.zoneHeight(z), links: z.links.join(","), base: z.base, start: z.start }));
ents.push(brushEntity("func_detail", ground, {}));
ents.push(brushEntity("func_detail", channel, {}));
if (setpiece.length) ents.push(brushEntity("func_detail", setpiece, {}));
if (blockout.length) ents.push(brushEntity("func_detail", blockout, {}));

// the mutant nests (docs/STRATEGY.txt 20.2): info_ms_hold, a point and its reach; the mode gives them their meaning (strike.cpp reads
// one as a timed defence only when something fires it, and nothing here does)
for (const q of P.NESTS) ents.push(pointEntity("info_ms_hold", at3(q.at, 8), { targetname: q.id, radius: q.r }));
// the air: the dust haze always (ts_fog, read by client.dll from the map), and sandstorms that come and go (h9_weather, docs/WEATHER.txt 2-3)
ents.push(pointEntity("ts_fog", [0, 0, P.SKY_TOP - 256], { near: P.HAZE.near, far: P.HAZE.far, color: P.HAZE.color.join(" ") }));
const map = { worldspawn: { wad: WADS.join(";"), skyname: SKY, MaxRange: P.MAXRANGE, h9_weather: P.WEATHER, message: `${P.TITLE} -- Strategy (terrain stage)` }, brushes: world, entities: ents };
const file = join(OUT, `${NAME}.map`);
writeFileSync(file, S.writeMap(map));
const brushes = { world: world.length, clips: clips.length, ground: ground.length, channel: channel.length, setpiece: setpiece.length, blockout: blockout.length, total: world.length + ground.length + channel.length + setpiece.length + blockout.length };
console.log(`${NAME}.map: ${brushes.total} brushes (world ${brushes.world}, ground ${brushes.ground}: ${stats.cells} cells (${Object.entries(stats.sizes).map(([k, v]) => `${v} of ${k}`).join(", ")}), ${stats.level} level, ${stats.triangles} triangles; channel ${brushes.channel}; set pieces ${brushes.setpiece}, their props' clip boxes ${brushes.clips} (in world); block-out ${brushes.blockout}), ${ents.length} entities (${stats2.props} props, ${stats2.barricades} barricades)`);
console.log(`  ground by texture: ${Object.entries(stats.textures).map(([k, v]) => `${k} ${v}`).join(", ")}`);
const plan = M.checkPlan(map, { range: 32768 });
for (const e of (plan.errors ?? []).slice(0, 12)) console.log(`  PLAN ERROR ${e}`);
for (const w of (plan.warnings ?? []).slice(0, 8)) console.log(`  plan warn  ${w}`);
const counts = { map: NAME, when: new Date().toISOString(), bare: BARE, brushes, ground: stats, entities: ents.length, limits: null, compile: null };
writeFileSync(join(OUT, "counts.json"), JSON.stringify(counts, null, 1));

if (flags.includes("--compile")) {
  const draft = flags.includes("--draft"), hour = 3600000;
  heavyLock(`${NAME} compile`); // one heavy job at a time (../heavy.mjs)
  try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* the compilers then run at the default */ } // they inherit it
  const res = M.compileMap(file, {
    wads: WADS, wadinclude: ["h9rustwater"], out: join(OUT, `${NAME}.bsp`), compilers: { folder: VHLT }, engine: "xash", format: "bsp2", threads: 6, fast: draft,
    args: { hlrad: draft ? [] : ["-chop", "128", "-texchop", "64", "-bounce", "2", "-smooth", "80"] }, timeout: { hlcsg: hour, hlbsp: hour, hlvis: 2 * hour, hlrad: 3 * hour }, log: join(OUT, "compile.log"),
  });
  for (const l of res.logs) console.log(`  ${l.tool}: ${l.code} in ${l.seconds.toFixed(0)} s`);
  for (const e of res.errors) console.log(`  ERROR ${e}`);
  for (const w of res.warnings.slice(0, 14)) console.log(`  warn  ${w.slice(0, 300)}`);
  if (res.leak) console.log(`  LEAK from ${JSON.stringify(res.leak.entity)} at ${JSON.stringify(res.leak.at)} near ${JSON.stringify(res.leak.nearest)}`);
  console.log(`  ${Object.entries(res.limits ?? {}).map(([k, v]) => `${k} ${v.used}/${v.most}`).join(", ")}`);
  console.log(res.bsp ? `  ${res.bsp}` : "  NO .bsp");
  writeFileSync(join(OUT, "counts.json"), JSON.stringify({ ...counts, limits: res.limits ?? null, compile: { draft, logs: res.logs.map((l) => ({ tool: l.tool, code: l.code, seconds: Math.round(l.seconds) })), leak: !!res.leak, bsp: res.bsp } }, null, 1));
  process.exit(res.bsp ? 0 : 1);
}
