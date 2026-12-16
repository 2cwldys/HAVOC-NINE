// check-walls (adv_space_safeasteroid; the dangerous asteroid's ../adv_space_asteroid/check-walls.mjs with this map's signs ~sa_*): the signs, panels, buttons and consoles of a built map against its walls. Each must hang on a wall's face: nothing solid
// inside it, solid right behind the whole of its back, and its back on one face (not across a seam between two brushes, nor past a corner).
//
//   node check-walls.mjs [file.map ...] [--json] [--all]
//
// file.map: what build.mjs (or another map's script) wrote; out/adv_space_safeasteroid.map when none is given. It reads the .map back with
// SMAK (readMap, shapeOf, holds), the brushes as the compiler takes them. --all lists the fixtures that are fine as well.
// Exit code 1 when one of them crosses a solid or hangs over nothing.
//
// A fixture is: a func_button's brush (a lift's button, a transporter's console), or a thin brush (16 or less through) with a sign's or a
// screen's picture on an upright face (~as_*, ~h9p_bay*, comp_screens*, pv_reacgen, *sign*, *screen*, *console*, *terminal*, *monitor*, cybermon, cyberpc). What it
// is measured against is every other solid brush: the world, func_detail, func_wall and doors at rest; not clip, sky, triggers or
// func_illusionary.
import { readFileSync } from "node:fs";
import { join, basename } from "node:path";
import { HERE, S } from "./lib.mjs";

const args = process.argv.slice(2), files = args.filter((a) => !a.startsWith("--")), JSON_OUT = args.includes("--json"), ALL = args.includes("--all");
if (!files.length) files.push(join(HERE, "out/adv_space_safeasteroid.map"));

const PICTURE = /^~sa_(?!field)|^~as_(?!quartz|azurite|verdite|aurite|pyrope|voidstone)|^~h9p_bay|comp_screen|pv_reacgen|sign|screen|console|terminal|monitor|cybermon|cyberpc/i;
const NOT_SOLID = /^(clip|sky|null_clip|aaatrigger|trigger|hint|skip|origin|bevel)$/i;
const SOLID_ENTITIES = /^(worldspawn|func_detail|func_wall|func_door|func_button|func_breakable|func_wall_toggle)$/;
const DEEP = 1.5; // what a plate may sink into the solid behind it: its back on the face, give or take
const STEP = 4; // the grid the faces are sampled on

function audit(file) {
  const map = S.readMap(readFileSync(file, "utf8"));
  const all = [];
  const take = (brush, classname, keys) => {
    const shape = S.shapeOf(brush);
    if (shape.faults.length) return;
    all.push({ brush, classname, keys, shape, planes: S.planesOf(brush), textures: brush.faces.map((f) => f.texture) });
  };
  for (const b of map.brushes) take(b, "worldspawn", {});
  for (const e of map.entities) for (const b of e.brushes ?? []) take(b, e.classname, e);
  const solid = all.filter((x) => SOLID_ENTITIES.test(x.classname) && !x.textures.every((t) => NOT_SOLID.test(t)));

  // the fixtures
  const fixtures = [];
  for (const x of all) {
    const size = [0, 1, 2].map((i) => x.shape.max[i] - x.shape.min[i]);
    const upright = x.shape.faces.filter((f) => f.normal && Math.abs(f.normal[2]) < 0.1 && f.area > 1);
    const pictured = upright.filter((f) => PICTURE.test(f.texture));
    const button = x.classname === "func_button";
    if (!button && (!pictured.length || Math.min(size[0], size[1]) > 16)) continue;
    // the way it looks: the pictured face, else (a button with none) the side of its thin axis with nothing in front
    let look = pictured.sort((a, b) => b.area - a.area)[0]?.normal;
    if (!look) {
      const k = size[0] < size[1] ? 0 : 1, n = [0, 0, 0];
      n[k] = 1;
      look = n;
    }
    const k = Math.abs(look[0]) > Math.abs(look[1]) ? 0 : 1, way = Math.sign(look[k]);
    const kind = button ? (x.keys.netname?.endsWith("_console") ? "console" : "button") : /^~|sign/i.test(pictured[0].texture) ? "sign" : "panel";
    const name = button ? x.keys.netname || x.keys.target || "func_button" : pictured[0].texture;
    fixtures.push({ ...x, src: x, kind, name, k, way, size });
  }

  const near = (q, lo, hi, pad = 2) => solid.filter((s) => s !== q && [0, 1, 2].every((i) => s.shape.max[i] > lo[i] - pad && s.shape.min[i] < hi[i] + pad));
  const inside = (s, p) => s.planes.every((pl) => pl && pl.normal[0] * p[0] + pl.normal[1] * p[1] + pl.normal[2] * p[2] - pl.dist < -0.01);
  const label = (s) => `${s.classname}${s.classname === "func_detail" || s.classname === "worldspawn" ? "" : ` ${s.keys.targetname || s.keys.netname || ""}`.trimEnd()} [${s.shape.min.map(Math.round).join(" ")} .. ${s.shape.max.map(Math.round).join(" ")}] ${[...new Set(s.textures)].slice(0, 3).join("/")}`;

  const report = [];
  for (const f of fixtures) {
    const { min, max } = f.shape, k = f.k, j = 1 - k, way = f.way;
    const front = way > 0 ? max[k] : min[k], back = way > 0 ? min[k] : max[k];
    const others = near(f.src, min, max, 34);
    // points over the face, across (j) and up (z)
    const grid = [];
    for (let a = min[j] + 1; a <= max[j] - 1 + 1e-6; a += Math.max(1, Math.min(STEP, (max[j] - min[j] - 2) / 2))) for (let z = min[2] + 1; z <= max[2] - 1 + 1e-6; z += Math.max(1, Math.min(STEP, (max[2] - min[2] - 2) / 2))) grid.push([a, z]);
    const at = (a, z, d) => { const p = [0, 0, 0]; p[j] = a; p[2] = z; p[k] = d; return p; };
    // 1. solids inside it: deeper than DEEP from its back
    const crossed = new Map();
    const depth = Math.abs(front - back);
    for (let t = DEEP; t < depth; t += 2) for (const [a, z] of [...grid, ...[min[j] + 0.25, max[j] - 0.25].flatMap((a2) => [[a2, (min[2] + max[2]) / 2]])]) {
      const p = at(a, z, back + way * t);
      for (const s of others) if (inside(s, p)) crossed.set(s, Math.max(crossed.get(s) ?? 0, t));
    }
    // and in front of it: a solid there means the fixture is behind (or inside) a wall, its picture hidden
    const hidden = new Set();
    for (const [a, z] of grid) { const p = at(a, z, front + way * 1); for (const s of others) if (inside(s, p)) hidden.add(s); }
    // 2. what is behind its back: solid right behind every point? by which brushes (a seam when more than one)
    let bare = 0, gapMost = 0;
    const holders = new Map();
    for (const [a, z] of grid) {
      const p = at(a, z, back - way * 1);
      const hit = others.filter((s) => inside(s, p));
      if (!hit.length) {
        bare++;
        let g = 2;
        while (g <= 32 && !others.some((s) => inside(s, at(a, z, back - way * g)))) g += 2;
        gapMost = Math.max(gapMost, g);
      }
      for (const s of hit) holders.set(s, (holders.get(s) ?? 0) + 1);
    }
    // a seam: the face behind it made of more than one brush, which shows when their faces there differ (another texture, or not
    // on the plane of its back: a brush that runs on into the fixture's room). Brushes of one texture flush on one plane are one face to
    // the compiler and show no seam.
    const wallFaces = [...holders.entries()].filter(([s, n]) => n < grid.length && n > 0);
    const faceOf = (s) => s.shape.faces.find((q) => q.normal && q.normal[k] * way > 0.99 && Math.abs(q.dist - back * way) < DEEP)?.texture ?? "(not flush)";
    const seamTextures = new Set(wallFaces.map(([s]) => faceOf(s)));
    const seam = wallFaces.length > 1 ? wallFaces : null, seen = seam && (seamTextures.size > 1 || seamTextures.has("(not flush)"));
    const free = bare === grid.length && gapMost > 32;
    // what it stands on, when nothing is behind it: solid under the whole of its foot
    const foot = [];
    for (let a = min[j] + 3; a <= max[j] - 3 + 1e-6; a += Math.max(1, Math.min(STEP, (max[j] - min[j] - 6) / 2))) for (let d = min[k] + 3; d <= max[k] - 3 + 1e-6; d += Math.max(1, (max[k] - min[k] - 6) / 2)) foot.push([a, d]); // a lip of 3 round it may overhang
    const under = (a, d) => { const p = [0, 0, 0]; p[j] = a; p[k] = d; p[2] = min[2] - 1; return others.some((s) => inside(s, p)); };
    const stands = foot.every(([a, d]) => under(a, d));
    const problems = [];
    for (const [s, t] of crossed) problems.push(`crosses ${label(s)} (${t.toFixed(1)} deep from its back)`);
    for (const s of hidden) if (!crossed.has(s)) problems.push(`its face is covered by ${label(s)}`);
    if (bare && !free) problems.push(`${Math.round((100 * bare) / grid.length)}% of its back hangs over nothing${bare === grid.length ? ` (a gap of up to ${gapMost >= 32 ? "32+" : gapMost} to the wall)` : " (past a wall's end, a corner or a doorway)"}`);
    if (free && !stands) problems.push("floats: nothing behind it within 32, nor under the whole of its foot");
    if (seen) problems.push(`its back spans a seam that shows (${[...seamTextures].join(" / ")}): ${seam.map(([s]) => label(s)).join(" | ")}`);
    const notes = [];
    if (seam && !seen) notes.push(`its back spans ${seam.length} brushes of one face (${[...seamTextures][0]}): no seam shows`);
    if (free && stands) notes.push("stands free, on what is under it (nothing behind it within 32)");
    report.push({ kind: f.kind, name: f.name, classname: f.classname, box: [...min, ...max].map((v) => Math.round(v * 10) / 10), looks: `${"xy"[k]}${way > 0 ? "+" : "-"}`, problems, notes });
  }
  return { file, fixtures: report };
}

let bad = 0;
const results = files.map(audit);
if (JSON_OUT) console.log(JSON.stringify(results, null, 1));
for (const r of results) {
  const wrong = r.fixtures.filter((f) => f.problems.length), noted = r.fixtures.filter((f) => !f.problems.length && f.notes.length);
  bad += wrong.length;
  if (JSON_OUT) continue;
  console.log(`${basename(r.file)}: ${r.fixtures.length} signs, panels, buttons and consoles; ${wrong.length} wrong, ${noted.length} with a note`);
  for (const f of r.fixtures) {
    if (!ALL && !f.problems.length && !f.notes.length) continue;
    console.log(`  ${f.problems.length ? "WRONG" : f.notes.length ? "note " : "ok   "} ${f.kind} ${f.name} (${f.classname}) [${f.box.join(" ")}] looks ${f.looks}`);
    for (const p of f.problems) console.log(`          - ${p}`);
    for (const n of f.notes) console.log(`          . ${n}`);
  }
}
process.exit(bad ? 1 : 0);
