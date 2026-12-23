// The worn soldiers of the yellow and the green side:   node worn.mjs hel_assault [more ...] [looks=_soot,_smashed] [size=512]
// The same seven as the blue side's, by the same formula (modelling\worn-looks.mjs: looks, layers, broken glass, which plate is gone), in the
// same words: _dust _soot _mud _blooded _stripped _soot_blood (_sootbld where the name would pass 22 letters) _smashed.
// What is each model's own is here: its colours' brightness, which piece is the shoulder plate, where its glass is, and that a side's colour stays.
import { readFileSync } from "node:fs"; import { join } from "node:path"; import { build, save } from "./model.mjs"; import { VARIANTS, makeLooks, layers, lensGlass } from "../../../../../modelling/worn-looks.mjs";
const K = await import("../../../../../SMAK/src/index.mjs"), W = K.workshop, clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v)), lum = (c) => 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
const POSE = { seq: 1, frame: 0 }, REST = { seq: null }, CX = 0.23;
// RepuHeavy's armour lies at about .07, these at about .16 (yellow's charcoal) and .14 (green's cloth): every colour of the formula is lighter by as much
const COLOURS = {
  hel: { BARE: [0.46, 0.45, 0.43], DUST: [0.62, 0.55, 0.42], SOOT: [0.028, 0.026, 0.025], MUD: [0.3, 0.215, 0.125], RUST: [0.27, 0.14, 0.075], DRIED: [0.25, 0.045, 0.035], FRESH: [0.42, 0.055, 0.045] },
  vrd: { BARE: [0.4, 0.385, 0.35], DUST: [0.58, 0.52, 0.4], SOOT: [0.026, 0.024, 0.022], MUD: [0.31, 0.22, 0.125], RUST: [0.25, 0.13, 0.07], DRIED: [0.23, 0.045, 0.035], FRESH: [0.4, 0.055, 0.045] },
}, PALE = [0.33, 0.3, 0.215];      // cloth that is rubbed goes pale, it does not show metal
const METAL = /^(scrap|worn|pot|mask|box|lid|shell|steel|bdec|sign)/;
const isTeam = { hel: (c) => c[0] > 0.3 && c[2] < c[0] * 0.45 && c[1] > c[0] * 0.65, vrd: (c) => c[1] > c[0] * 1.12 && c[1] > c[2] * 1.25 && c[1] > 0.1 };
/** The triangles of the plates that a look takes off. Yellow: the shoulder plate with its lower ring. Green: the one iron plate he has on the left
 *  counts as the first to go, and the iron knee as the second. Who wears no shoulder plate loses the knee's. */
function gone(side, parts, strip) {
  const P = (names, s) => parts.filter((p) => names.includes(p.name)).flatMap((p) => p[s]), arm = side === "hel" ? ["pad", "padb"] : ["sp", "sp2"], knee = side === "hel" ? ["kn"] : ["kp"], left = P(arm, "left"), right = P(arm, "right");
  const first = right.length ? right : left.length ? left : P(knee, "right").length ? P(knee, "right") : P(knee, "left"), second = right.length ? left : left.length ? P(knee, "left") : P(knee, "left");
  return new Set(strip.length === 2 ? [...first, ...second] : strip.length ? first : []);
}
/** How far from a blow, on the welding mask's window, where a dark bar would look like an eye: a torn star; small > 1 makes a small hole */
const ragged = (x, y, small) => { const a = Math.atan2(y, x); return Math.hypot(x, y) * small * (1 + 0.28 * Math.sin(a * 5 + small * 3) + 0.16 * Math.sin(a * 11 + 1)); };
/** The broken glass: where a point p (at rest, x his left, -y ahead) lies on a lens or on the visor's band, as the formula's u and v */
function glassPass(glass, partAt, mode) {
  return ({ p, n, rgb, u, v }) => {
    for (const g of glass) {
      if (partAt(u, v) !== g.part) continue;
      if (g.kind === "band") {
        const a = (Math.atan2(p[0] - g.c[0], -(p[1] - g.c[1])) * 180) / Math.PI; if (Math.abs(a) > g.a || p[2] < g.z[0] || p[2] > g.z[1]) continue;
        const x = p[0] - g.c[0], y = (g.z[0] + g.z[1]) / 2 - p[2], h = g.z[1] - g.z[0]; let c = rgb;
        if (mode === "smashed") {        // a slit is too narrow for the formula's eye: the half where the blow fell is dark and broken, the light burns on in the other
          const dead = x > g.eye - 2.6 + 0.35 * Math.sin(y * 5), lit = lum(rgb) > 0.4; if (dead && lit) c = [0.02, 0.021, 0.024];
          return lensGlass(W, "shatter", 0.34 + (x + 2.4) / 6.5, 0.4 + y / 6.5, lensGlass(W, "shatter", 0.68 + (x - g.eye) / 5.2, 0.58 + y / 5.2, c));
        }
        const hits = mode === "shatter" ? [[-1.9, 0.34, 0.4], [2.2, 0.68, 0.58]] : [[1.9, 0.58, 0.44]]; for (const [hx, hu, hv] of hits) { c = lensGlass(W, mode, hu + (x - hx) / 6.5, hv + y / 6.5, c); c = W.mix(c, [0.03, 0.032, 0.036], clamp((mode === "shatter" ? 1.5 : 1.0) - (g.part === "mask" ? ragged(x - hx, y - (hx < 0 ? 0.5 : -0.35), hx < 0 ? 1.5 : 0.75) : Math.abs(x - hx)) * 1.1) * (lum(rgb) > 0.4 ? 0.92 : 0)); }   // the light is out where the blow fell
        return c;
      }
      const side = g.mirror && p[0] < CX ? -1 : 1, q = [CX + side * (p[0] - CX), p[1], p[2]], d = q.map((t, i) => t - g.c[i]), depth = Math.abs(d[0] * g.n[0] + d[1] * g.n[1] + d[2] * g.n[2]); if (depth > 0.7) continue;
      const len = Math.hypot(g.n[0], g.n[1]) || 1, x = (d[0] * -g.n[1] + d[1] * g.n[0]) / len, y = -d[2], X = x / (g.wide ?? g.r), Y = y / g.r; if (g.wide ? Math.abs(X) > 1 || Math.abs(Y) > 1 : Math.hypot(X, Y) > 1.1) continue;
      // both goggles wear the same piece of the picture, so both break alike. The formula's eye, but narrowed and in the shade of the hood: wide open two would stare
      if (mode === "smashed") return W.times(lensGlass(W, mode, 0.375 + X * 0.34, 0.535 + Y * 0.37, rgb), Y < -0.1 ? 0.12 : Y > 0.26 ? 0.2 : 0.6);
      return lensGlass(W, mode, 0.5 + X * 0.5, 0.5 + Y * 0.5, W.mix(rgb, [0.3, 0.33, 0.3], 0.35)); // dark glass: broken, it catches the light
    }
    return undefined;
  };
}
export function worn(name, v, size = 1024) {
  const side = name.slice(0, 3), J = JSON.parse(readFileSync(join(import.meta.dirname, "../source", `${name}.json`), "utf8")), full = name + v.suffix, out = full.length > 22 && v.short ? name + v.short : full; if (out.length > 22) throw new Error(`${out}: a name of more than 22 letters stops the server`);
  const drop = gone(side, J.parts, v.strip); if (v.strip.length && !drop.size) console.log(`${out}: no plate to take off`);
  const { mdl, smooth } = build(name, { out, without: drop }), t = K.readMdl(mdl).textures[0], S = t.width, looks = makeLooks(W, COLOURS[side]), cloth = side === "vrd" ? makeLooks(W, { ...COLOURS.vrd, BARE: PALE, RUST: COLOURS.vrd.MUD }) : looks;
  const grid = new Int16Array(S * S).fill(-1); J.parts.forEach((p, i) => { const [x0, y0, x1, y1] = p.box.map((q) => q * S); for (let y = Math.max(0, Math.floor(y0)); y < Math.min(S, y1 + 1); y++) for (let x = Math.max(0, Math.floor(x0)); x < Math.min(S, x1 + 1); x++) grid[y * S + x] = i; });
  const part = (u, w) => J.parts[grid[Math.min(S - 1, Math.max(0, w | 0)) * S + Math.min(S - 1, Math.max(0, u | 0))]] ?? { name: "", material: "" }, metal = (u, w) => side === "hel" || METAL.test(part(u, w).material), team = isTeam[side];
  // the formula's layers: its `blue` is what nothing may paint over, here the lit glass; its `plate` is the smooth armour, and only on iron
  const own = { blue: ({ rgb }) => lum(rgb) > 0.62 && rgb[2] > rgb[0] * 0.75, plate: side === "hel" ? { fn: ({ rgb }) => (team(rgb) ? 1 : clamp(0.5 + (lum(rgb) - 0.165) * 22)), blur: 2, drop: 220, fill: 220, smooth: 2 } : { ...layers.plate, fn: (q) => q.dist.blue < -1 && metal(q.u, q.v) && lum(q.rgb) > 0.07 } };      // yellow: the plates are lighter than the ribbed suit under them
  const passes = v.look.map((k) => (q) => { const a = (metal(q.u, q.v) ? looks : cloth)[k]({ ...q, busy: (r) => q.busy(r) * 2.2 }); if (!a) return a; return team(q.rgb) ? W.mix(q.rgb, a, k === "soot" ? 0.72 : 0.8) : a; });   // busy: these pictures are calmer than the blue side's, and dirt settles where a picture is busy; the side's colour is thinned by dirt, never covered
  if (v.lens !== "clean" && J.glass?.length) passes.push({ fn: glassPass(J.glass, (u, w) => part(u, w).name, v.lens), pose: REST });
  const painted = K.paint(mdl, passes, { pose: POSE, layers: own, soft: 2 }).mdl; if (size >= S) { save(out, { mdl: painted, smooth }); return out; }
  const { width, height, pixels, palette } = K.textureOf(painted, 0), rgb = new Uint8Array(width * height * 3); for (let i = 0; i < width * height; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = palette[pixels[i] * 3 + k];
  save(out, build(name, { out, without: drop, picture: K.shrink({ width, height, rgb }, S / size) })); return out;       // painted large, then made small: a worn one may have a smaller picture than the clean one
}
if (process.argv[1] === import.meta.filename) {
  process.env.H9_HEAVY_LOCK ??= join(process.env.TEMP, "SMALL-JOB-2.lock"); const measuring = () => { try { return /measure/i.test(readFileSync(join(process.env.TEMP, "HEAVY-JOB.lock"), "utf8").split("\n")[0]); } catch { return false; } };      // a small job, as run.mjs
  const stop = () => { if (measuring()) { console.log("a measurement runs: stopped"); process.exit(2); } }; stop(); (await import("../../../../../export-map/heavy.mjs")).heavyLock("worn faction soldiers"); (await import("node:os")).setPriority(0, 10); stop();
  const only = process.argv.find((a) => a.startsWith("looks="))?.slice(6).split(","), size = +(process.argv.find((a) => a.startsWith("size="))?.slice(5) ?? 1024), names = process.argv.slice(2).filter((a) => !a.includes("="));
  for (const n of names) for (const v of VARIANTS) if (!only || only.includes(v.suffix)) { stop(); const t0 = Date.now(), out = worn(n, v, size); console.log(`  ${out}: ${v.look.join(" + ")}, glass ${v.lens}, ${((Date.now() - t0) / 1000).toFixed(0)} s`); }
}
