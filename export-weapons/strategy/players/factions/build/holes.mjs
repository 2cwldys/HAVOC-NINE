// Where one looks through a soldier:   node holes.mjs hel_assault [more ...]
// The game does not draw the back of a face. So from every side, in several poses, what is nearest to the eye is looked for with both sides
// counted; where that is a back, one sees through the part. Printed: each part's share of the figure's own pixels, in thousandths, and its worst view.
import { readFileSync } from "node:fs"; import { join } from "node:path"; import { figure, load, K } from "./look.mjs";
export const POSES = { rest: { seq: null }, aim: { seq: "aim_twohanded", gait: "walk2", gaitFrame: 6 }, side: { seq: "aim_twohanded", gait: "run2", gaitFrame: 3, side: 60 }, crouch: { seq: "crouch_aim_twohanded" }, up: { seq: "aim_twohanded", blend: 1 },
  reload: { seq: "relo_twohanded", frame: 14 }, reload2: { seq: "relo_onehanded", frame: 20 }, dead: { seq: "normal_die1", frame: 45 }, dead2: { seq: "forward_die", frame: 36 } };
/** the nearest triangle for each pixel of a picture w x h, seen from yaw and pitch (from below: negative), tall units high round the middle mid */
export function nearest(tris, { yaw, pitch, w = 260, h = 260, tall = 96, mid = [0, 0, 0] }) {
  const a = (yaw * Math.PI) / 180, p = (pitch * Math.PI) / 180, out = [Math.cos(a) * Math.cos(p), Math.sin(a) * Math.cos(p), Math.sin(p)], rt = [-Math.sin(a), Math.cos(a), 0], up = [out[1] * rt[2] - out[2] * rt[1], out[2] * rt[0] - out[0] * rt[2], out[0] * rt[1] - out[1] * rt[0]], k = h / tall, dot = (u, v) => u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
  const z = new Float32Array(w * h).fill(-1e9), id = new Int32Array(w * h).fill(-1), back = new Uint8Array(w * h);
  tris.forEach((t, n) => {
    const q = t.map((c) => { const d = c.map((v, i) => v - mid[i]); return [w / 2 + dot(d, rt) * k, h / 2 - dot(d, up) * k, dot(d, out)]; }), area = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1]); if (Math.abs(area) < 1e-6) return;
    const X = q.map((c) => c[0]), Y = q.map((c) => c[1]);
    for (let y = Math.max(0, Math.ceil(Math.min(...Y))); y <= Math.min(h - 1, Math.max(...Y)); y++) for (let x = Math.max(0, Math.ceil(Math.min(...X))); x <= Math.min(w - 1, Math.max(...X)); x++) {
      const b = ((x - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (y - q[0][1])) / area, c = ((q[1][0] - q[0][0]) * (y - q[0][1]) - (x - q[0][0]) * (q[1][1] - q[0][1])) / area; if (b < 0 || c < 0 || b + c > 1) continue;
      const d = q[0][2] + b * (q[1][2] - q[0][2]) + c * (q[2][2] - q[0][2]), i = y * w + x, bk = area < 0 ? 1 : 0; if (d > z[i] + (bk ? 0.02 : -0.02)) { z[i] = d; id[i] = n; back[i] = bk; }
    }
  });
  return { id, back, w, h };
}
/** the part of each triangle of a figure (figure() keeps their order), "x inside" for the faces that close it */
export function partNames(name) {
  const J = JSON.parse(readFileSync(join(import.meta.dirname, "../source", `${name.replace(/^((hel|vrd)_[a-z]+).*/, "$1")}.json`), "utf8")), key = (P) => P.map((p) => p.map((v) => Math.round(v * 20)).join()).sort().join(" "), dark = new Set(J.inner), of = new Map();
  for (const p of J.parts) for (const i of [...p.left, ...p.right]) { const k = key(J.tris[i].map(([x, y, z]) => [-y, x, z])); if (dark.has(i)) of.set("i" + k, p.name + " inside"); else of.set(k, p.name); }
  return figure(name, { seq: null }).map((t) => { const k = key(t.c.map((c) => c.p)); return (t.c.every((c) => Math.abs(Math.abs(c.n?.[2] ?? 0) - 1) < 1e-3) ? of.get("i" + k) : undefined) ?? of.get(k) ?? of.get("i" + k) ?? "?"; });
}
if (process.argv[1] === import.meta.filename) for (const name of process.argv.slice(2)) {
  const names = partNames(name), have = new Set(K.sequences(load(name)).map((s) => s.name)), sum = {}; let all = 0;
  for (const [pn, pose] of Object.entries(POSES)) {
    if (pose.seq && !have.has(pose.seq)) { console.log("no", pose.seq); continue; }
    const F = figure(name, pose), tris = F.map((t) => t.c.map((c) => c.p)), zs = tris.flat().map((p) => p[2]), mid = [0, 0, (Math.min(...zs) + Math.max(...zs)) / 2];
    for (const pitch of [-65, -35, -10, 15, 45, 75]) for (let yaw = 0; yaw < 360; yaw += 45) {
      const r = nearest(tris, { yaw, pitch, mid }), here = {}; r.id.forEach((n, i) => { if (n < 0) return; all++; if (r.back[i]) here[names[n]] = (here[names[n]] ?? 0) + 1; });
      for (const [q, n] of Object.entries(here)) { const s = (sum[q] ??= { n: 0, worst: 0 }); s.n += n; if (n > s.worst) { s.worst = n; s.at = `${pn} yaw ${yaw} pitch ${pitch}`; } }
    }
  }
  const L = Object.entries(sum).sort((a, b) => b[1].n - a[1].n); console.log(`${name}: ${((L.reduce((s, x) => s + x[1].n, 0) / all) * 1000).toFixed(2)} of 1000   ` + L.filter((x) => x[1].worst > 3).slice(0, 14).map(([q, s]) => `${q} ${((s.n / all) * 1000).toFixed(2)} (${s.worst} px, ${s.at})`).join("; "));
}
