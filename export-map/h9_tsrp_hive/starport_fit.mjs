// addStarport(map): the starport (starport.mjs) goes into the merged hive behind Paradise's blast door upstairs of Uncle Pikky's.
// The door painted on the wall there goes and a real one stands in its place; nothing else of the cities may stand in the new rooms.
import { M } from "../lib.mjs";
import { ANNEX, DECK, DOOR, GALLERY, HALL, starport } from "./starport.mjs";

// Faces of neighbouring brushes that were meant to lie in one plane but miss it by a hair get the very same plane; upright and level faces go to whole units.
// A compiler that cuts the world in another order than before turns such hairs into leaves both empty and solid, and drops the faces there.
const PLACES = [[[-1040, 420, 3120], [-90, 1210, 3680]], [[460, 856, -2550], [920, 980, -2330]]];
const sub = (a, b) => a.map((v, i) => v - b[i]), dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], cross = (u, v) => [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
const unit = (v) => { const l = Math.hypot(...v); return v.map((x) => x / l); };
const normal = (p) => unit(cross(sub(p[1], p[0]), sub(p[2], p[0])));
// a sloping face through whole corners, when they are no more than a tenth from its own
function wholeFace(r) {
  if (r.n.some((v) => Math.abs(v) > 0.99999) || r.q.some((p) => p.some((v) => Math.abs(v - Math.round(v)) > 0.1))) return null;
  const q = []; for (const p of r.q.map((p) => p.map(Math.round))) if (!q.some((o) => o.every((v, i) => v === p[i]))) q.push(p);
  for (let i = 1; i < q.length; i++) for (let j = i + 1; j < q.length; j++) { const c = cross(sub(q[i], q[0]), sub(q[j], q[0])), l = Math.hypot(...c); if (l < 64) continue; const n = c.map((v) => v / l); if (!q.every((p) => Math.abs(dot(n, sub(p, q[0]))) < 1e-6)) return null; return dot(n, r.n) > 0 ? [q[0], q[i], q[j]] : [q[0], q[j], q[i]]; }
  return null;
}
function snap(brushes) {
  let moved = 0, dropped = 0; const done = [];
  for (const [lo, hi] of PLACES) {
    const reps = [], here = [];
    for (const b of brushes) {
      const s = M.shapeOf(b), v = s.faces.flatMap((f) => f.polygon ?? []);
      if (!v.length || ![0, 1, 2].every((a) => Math.min(...v.map((p) => p[a])) < hi[a] && Math.max(...v.map((p) => p[a])) > lo[a])) continue;
      const empty = s.faces.map((f) => !(f.polygon?.length)); here.push(b);
      b.faces.forEach((f, i) => { if (empty[i]) return; const q = s.faces[i].polygon, n = normal(f.points); let area = 0; for (let k = 1; k + 1 < q.length; k++) area += Math.hypot(...cross(sub(q[k], q[0]), sub(q[k + 1], q[0]))); reps.push({ b, f, n, q, area }); });
      const n = b.faces.length; b.faces = b.faces.filter((f, i) => !empty[i]); dropped += n - b.faces.length;
    }
    reps.sort((x, y) => y.area - x.area);
    const planes = [];
    for (const r of reps) {
      const whole = wholeFace(r);
      if (whole) { r.f.points = whole; moved++; continue; }
      const ax = [0, 1, 2].find((a) => Math.abs(r.n[a]) > 0.99999);
      if (ax !== undefined) { const at = r.q.reduce((t, p) => t + p[ax], 0) / r.q.length, to = Math.round(at); if (Math.abs(at - to) < 0.15) { if (r.f.points.some((p) => p[ax] !== to)) moved++; r.f.points = r.f.points.map((p) => p.map((v, a) => (a === ax ? to : v))); } continue; }
      const same = planes.find((p) => Math.abs(dot(p.n, r.n)) > 0.9999 && r.q.every((v) => Math.abs(dot(p.n, sub(v, p.points[0]))) < 0.2));
      if (!same) { planes.push({ n: r.n, points: r.f.points.map((p) => [...p]) }); continue; }
      const turn = dot(same.n, r.n) < 0; r.f.points = (turn ? [same.points[0], same.points[2], same.points[1]] : same.points).map((p) => [...p]); moved++;
    }
    done.push(`${here.length} brushes, ${planes.length} sloping planes`);
    // a face that has become a line is no face
    for (const b of here) { const flat = M.shapeOf(b).faces.map((f) => { const q = f.polygon ?? []; let t = 0; for (let k = 1; k + 1 < q.length; k++) t += Math.hypot(...cross(sub(q[k], q[0]), sub(q[k + 1], q[0]))); return t < 0.5; }); const n = b.faces.length; b.faces = b.faces.filter((f, i) => !flat[i]); dropped += n - b.faces.length; }
    for (const b of here) { const s = M.shapeOf(b); if (b.faces.length < 4 || s.faces.some((f) => !(f.polygon?.length))) console.log("AFTER SNAPPING a face is gone:", b.faces.map((f) => f.texture).join(" "), JSON.stringify(s.faces.map((f) => f.polygon?.length ?? 0))); }
  }
  console.log("snapped:", done.join("; "), "|", moved, "faces moved,", dropped, "empty faces dropped");
}

const boxOf = (b) => { const min = [1e9, 1e9, 1e9], max = [-1e9, -1e9, -1e9]; for (const f of M.shapeOf(b).faces) for (const p of f.polygon ?? []) for (let a = 0; a < 3; a++) { min[a] = Math.min(min[a], p[a]); max[a] = Math.max(max[a], p[a]); } return { min, max }; };
// the painted door goes; it is the one world brush that wears CYBERDOOR in the doorway
const isDoor = (b) => b.faces.some((f) => f.texture.toUpperCase() === "CYBERDOOR") && (({ min, max }) => min[0] > -2680 && max[0] < -2620 && min[1] > 1090 && max[1] < 1300)(boxOf(b));
const rooms = [[[HALL.x0, HALL.y0, HALL.floor], [HALL.x1, HALL.y1, HALL.top]], [[HALL.x0, ANNEX.y0, HALL.floor], [ANNEX.x1, HALL.y0, HALL.top]], [[GALLERY.x0, HALL.y0, DECK], [GALLERY.x1, HALL.y1, GALLERY.spring + 152]], [[DOOR.x0, DOOR.y0, DECK], [DOOR.x1, DOOR.y1, DOOR.top]]];
const meets = (b) => { const q = boxOf(b); return rooms.some(([lo, hi]) => [0, 1, 2].every((a) => q.min[a] < hi[a] - 0.5 && q.max[a] > lo[a] + 0.5)); };

/** Changes the map: one painted door less, the starport's brushes, entities and texture lights more. */
export function addStarport(map) {
  const port = starport();
  const kept = map.brushes.filter((b) => !isDoor(b));
  if (map.brushes.length - kept.length !== 1) throw new Error(`the starport: ${map.brushes.length - kept.length} painted doors found, not 1`);
  snap(kept);
  const inWay = [...kept.filter(meets), ...map.entities.flatMap((e) => (e.brushes ?? []).filter(meets))];
  if (inWay.length) throw new Error(`the starport: ${inWay.length} brushes of the cities stand in its rooms, the first at ${JSON.stringify(boxOf(inWay[0]))} (${inWay[0].faces[0].texture})`);
  Object.assign(map.entities.find((e) => e.classname === "info_texlights"), port.texlights);
  map.brushes = [...kept, ...port.brushes];
  map.entities = [...map.entities, ...port.entities];
  return { brushes: port.brushes.length, entities: port.entities.length, texlights: Object.keys(port.texlights).length };
}
