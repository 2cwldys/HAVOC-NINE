#!/usr/bin/env node
/*
render.mjs -- the first half of the Model Goldmine's pictures (docs/GOLDMINE.txt): draws every player model of a checkout of
https://github.com/The-Specialists-Archive/ts-model-goldmine from all round, one PNG a model, with SMAK's software renderer.

    node tools/goldmine/render.mjs --repo <checkout> --work <folder> [--angles 16] [--size 192x288] [--jobs 4] [--only a,b] [--smak <folder>]

  <folder>/<sha>.png     the pictures of one model file, side by side in rows of four, turning by 360/angles degrees
  <folder>/models.json   every model: its folder, its file, the file's git name (sha) and size, and why it could not be drawn

Two folders with the same file have one picture. A model on the list of covered ones (covered.json) that says "none" or "hide" is not drawn at all.
A picture that is there already is not drawn again. Files that take longer than 30 seconds are left out.
encode.py makes the site's pictures of them.
*/
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { Worker, isMainThread, parentPort, workerData } from "node:worker_threads";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url)), ROOT = path.resolve(HERE, "..", "..");
const BACK = [22, 11, 28]; // encode.py makes it goldmine.css's #26152f: no see-through picture needed

if (!isMainThread) {
  const K = await import(pathToFileURL(path.join(workerData.smak, "src", "index.mjs")).href);
  const { W, H, N } = workerData;
  parentPort.on("message", ({ file, out }) => {
    try {
      let mdl = fs.readFileSync(file);
      const tex = file.replace(/\.mdl$/i, "t.mdl");
      if (fs.existsSync(tex)) mdl = K.withTextures(mdl, fs.readFileSync(tex));
      const names = K.sequences(mdl).map((s) => s.name);
      const seq = ["standard_idle", "look_idle", "idle_onehanded", "idle"].find((n) => names.includes(n)) ?? names.find((n) => /idle/i.test(n)) ?? names[0];
      const opts = { seq, frame: 0, width: W, height: H, pitch: 4, background: BACK };
      const at = [];
      for (const t of K.posed(mdl, opts).tris) for (const p of t.c) at.push(p.p);
      let within;
      if (at.length) {
        const z = at.map((p) => p[2]).sort((a, b) => a - b), lo = z[0], hi = z[z.length - 1];
        const mx = at.reduce((s, p) => s + p[0], 0) / at.length, my = at.reduce((s, p) => s + p[1], 0) / at.length;
        const r = at.reduce((m, p) => Math.max(m, Math.hypot(p[0] - mx, p[1] - my)), 0), side = Math.min(W, H) / 2;
        within = { mid: [mx, my, (lo + hi) / 2], far: Math.max((0.92 * side * (hi - lo)) / (0.93 * H), r * 0.95) };
      }
      const cols = Math.min(4, N), sheet = Buffer.alloc(W * cols * H * Math.ceil(N / cols) * 4);
      let drawn = 0;
      for (let i = 0; i < N; i++) {
        const img = K.render(mdl, { ...opts, yaw: 20 + (360 / N) * i, within });
        for (let y = 0; y < H; y++) sheet.set(img.rgba.subarray(y * W * 4, (y + 1) * W * 4), ((Math.floor(i / cols) * H + y) * W * cols + (i % cols) * W) * 4);
        if (!i) for (let k = 0; k < img.rgba.length; k += 4) if (img.rgba[k] !== BACK[0] || img.rgba[k + 1] !== BACK[1]) drawn++;
      }
      if (drawn < 200) throw new Error("nothing to see");
      fs.writeFileSync(out, K.png(W * cols, H * Math.ceil(N / cols), sheet));
      parentPort.postMessage({ seq });
    } catch (e) { parentPort.postMessage({ error: String(e.message).split("\n")[0].slice(0, 160) }); }
  });
} else {
  const arg = (k, d) => { const i = process.argv.indexOf("--" + k); return i > 0 ? process.argv[i + 1] : d; };
  const repo = arg("repo"), work = arg("work");
  if (!repo || !work) { console.error("usage: render.mjs --repo <checkout> --work <folder>"); process.exit(1); }
  const [W, H] = arg("size", "192x288").split("x").map(Number), N = Number(arg("angles", 16)), jobs = Number(arg("jobs", 4));
  const smak = path.resolve(arg("smak", path.join(ROOT, "SMAK"))), only = (arg("only", "") || "").split(",").filter(Boolean);
  fs.mkdirSync(work, { recursive: true });
  const covered = JSON.parse(fs.readFileSync(path.join(HERE, "covered.json"), "utf8"));
  const none = new Set(Object.entries(covered.models).filter(([, v]) => v !== "cover").map(([k]) => k.toLowerCase()));

  const base = path.join(repo, "models", "player"), list = [];
  const walk = (dir) => {
    const files = fs.readdirSync(dir, { withFileTypes: true });
    for (const f of files) {
      if (f.isDirectory()) walk(path.join(dir, f.name));
      else if (/\.mdl$/i.test(f.name)) {
        // <name>t.mdl beside <name>.mdl holds its textures
        if (/t\.mdl$/i.test(f.name) && files.some((o) => o.name.toLowerCase() === f.name.toLowerCase().replace(/t\.mdl$/, ".mdl"))) continue;
        const file = path.join(dir, f.name), b = fs.readFileSync(file);
        list.push({ dir: path.relative(repo, dir).replaceAll("\\", "/"), file: f.name, bytes: b.length,
          sha: crypto.createHash("sha1").update("blob " + b.length + "\0").update(b).digest("hex").slice(0, 12) });
      }
    }
  };
  walk(base);
  list.sort((a, b) => a.dir.localeCompare(b.dir, "en", { sensitivity: "base" }) || a.file.localeCompare(b.file));
  const todo = [], seen = new Set();
  for (const m of list) {
    if (only.length && !only.includes(path.basename(m.dir))) continue;
    if (none.has(path.basename(m.dir).toLowerCase()) || seen.has(m.sha)) continue;
    seen.add(m.sha);
    const out = path.join(work, m.sha + ".png");
    if (!fs.existsSync(out)) todo.push({ m, file: path.join(repo, m.dir, m.file), out });
  }
  console.log(`${list.length} models, ${seen.size} different, ${todo.length} to draw`);
  const errors = new Map(); let next = 0, done = 0;
  await Promise.all(Array.from({ length: jobs }, async () => {
    let w = null;
    while (next < todo.length) {
      const job = todo[next++];
      w ??= new Worker(fileURLToPath(import.meta.url), { workerData: { smak, W, H, N } });
      const got = await new Promise((yes) => {
        const bad = (e) => end({ error: String(e.message).slice(0, 160), dead: true });
        const end = (r) => { clearTimeout(t); w.off("message", end); w.off("error", bad); yes(r); };
        const t = setTimeout(() => { w.terminate(); end({ error: "took too long", dead: true }); }, 30000);
        w.on("message", end); w.on("error", bad);
        w.postMessage({ file: job.file, out: job.out });
      });
      if (got.dead) w = null;
      if (got.error) errors.set(job.m.sha, got.error);
      if (++done % 200 === 0) console.log(`  ${done} of ${todo.length}`);
    }
    await w?.terminate();
  }));
  for (const m of list) if (errors.has(m.sha)) m.error = errors.get(m.sha);
  fs.writeFileSync(path.join(work, "models.json"), JSON.stringify(list, null, 1));
  console.log(`drawn ${todo.length - errors.size}, not drawn ${errors.size}`);
  for (const m of list) if (m.error) console.log(`  ${m.dir}: ${m.error}`);
}
