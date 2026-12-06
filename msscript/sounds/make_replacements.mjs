// Our own files in the place of Half-Life's: the sounds and the sprite that Master Sword Classic's scripts name from
// Half-Life's valve folder and that HAVOC 9's own valve folder (H9XASH/valve, REPLACEMENTS.md) has no file for. Each
// is made here from scratch (synthesized: no recording, no sample of Half-Life's or anyone's), with the same name, so
// the scripts play it unchanged; tools/package.mjs copies them into the game's ts/ folder and never copies a file of
// Half-Life's own. Only each original's length, sample rate and whether it loops were read, as numbers (as H9's own
// replacements were made).
//
//   node msscript/sounds/make_replacements.mjs        -> msscript/sounds/replacements/{sound,sprites}/...
//
// Written as the originals are: mono unsigned 8-bit PCM at the original's rate; a looping sound carries a cue point at
// its start, as the engine needs for a loop. The same seed gives the same files. GPLv3, as the rest of msscript.
import { writeFileSync, mkdirSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { paths } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "replacements");

// A small seeded random (mulberry32)
function rng(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
// RBJ biquad over one sample at a time; the frequency may change per sample
function biquad(rate, kind, q = 0.7) {
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  return (x, f) => {
    const w = (2 * Math.PI * Math.min(Math.max(f, 10), rate * 0.45)) / rate, c = Math.cos(w), al = Math.sin(w) / (2 * q);
    let b0, b1, b2;
    if (kind === "lp") { b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; }
    else if (kind === "hp") { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; }
    else { b0 = al; b1 = 0; b2 = -al; }
    const a0 = 1 + al, a1 = -2 * c, a2 = 1 - al;
    const y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
    x2 = x1; x1 = x; y2 = y1; y1 = y;
    return y;
  };
}
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
// attack-decay envelope: rises in `a` seconds, falls with time constant `d`
const ad = (t, a, d) => (t < a ? t / a : Math.exp(-(t - a) / d));
// fades the ends (5 ms) so that nothing clicks, unless the sound loops
const ends = (s, rate, loop) => { if (loop) return s; const n = Math.round(rate * 0.005); for (let i = 0; i < n && i < s.length; i++) { s[i] *= i / n; s[s.length - 1 - i] *= i / n; } return s; };
const normalize = (s, peak) => { let m = 1e-9; for (const v of s) m = Math.max(m, Math.abs(v)); for (let i = 0; i < s.length; i++) s[i] *= peak / m; return s; };

// One sound: `fn(t, i, ctx)` per sample, ctx holds the rate, a seeded random and filters made once
function make(rate, secs, seed, setup) {
  const n = Math.round(rate * secs), s = new Float32Array(n), r = rng(seed);
  const ctx = { rate, r, lp: (q) => biquad(rate, "lp", q), hp: (q) => biquad(rate, "hp", q), bp: (q) => biquad(rate, "bp", q) };
  const fn = setup(ctx, secs);
  for (let i = 0; i < n; i++) s[i] = fn(i / rate, i);
  s.rate = rate;
  return s;
}

function wav(samples, rate, loop) {
  const n = samples.length, cue = loop ? 4 + 24 : 0;
  const size = 4 + (8 + 16) + (8 + n + (n & 1)) + (loop ? 8 + cue : 0);
  const b = Buffer.alloc(8 + size);
  let p = 0;
  const w4 = (s) => { b.write(s, p, "latin1"); p += 4; };
  const u32 = (v) => { b.writeUInt32LE(v, p); p += 4; };
  const u16 = (v) => { b.writeUInt16LE(v, p); p += 2; };
  w4("RIFF"); u32(size); w4("WAVE");
  w4("fmt "); u32(16); u16(1); u16(1); u32(rate); u32(rate); u16(1); u16(8);
  w4("data"); u32(n);
  for (let i = 0; i < n; i++) b[p++] = clamp(Math.round(128 + samples[i] * 127), 0, 255);
  if (n & 1) b[p++] = 128;
  if (loop) { w4("cue "); u32(cue); u32(1); u32(1); u32(0); w4("data"); u32(0); u32(0); u32(0); }
  return b;
}

// ---- the recipes, by what each sound is for in Classic's scripts
const thud = (seed, secs, f0) => make(11025, secs, seed, ({ r, lp }) => { const l = lp(0.9); return (t) => {
  const body = Math.sin(2 * Math.PI * (f0 * (1 - 0.35 * Math.min(1, t / secs))) * t) * ad(t, 0.004, 0.09);
  const grit = l(r() * 2 - 1, 900 - 600 * Math.min(1, t * 4)) * ad(t, 0.002, 0.05) * 1.6;
  const settle = t > 0.12 ? l(r() * 2 - 1, 500) * 0.35 * ad(t - 0.12, 0.01, 0.06) : 0;
  return body + grit + settle; }; });
const step = (seed, secs) => make(11025, secs, seed, ({ r, lp, bp }) => { const l = lp(0.8), b = bp(1.2); return (t) =>
  l(r() * 2 - 1, 1800) * ad(t, 0.002, 0.025) + Math.sin(2 * Math.PI * 120 * t) * ad(t, 0.003, 0.03) * 0.8 + b(r() * 2 - 1, 3200) * ad(t, 0.001, 0.01); });
const swish = (seed, secs, rate = 11025) => make(rate, secs, seed, ({ r, bp }) => { const b = bp(2.5); return (t) => {
  const x = t / secs; return b(r() * 2 - 1, 700 + 2600 * Math.sin(Math.PI * x)) * Math.sin(Math.PI * clamp(x * 1.2, 0, 1)) ** 2 * 3; }; });
const strike = (seed, secs) => make(22050, secs, seed, ({ r, bp, lp }) => { const b = bp(2.5), l = lp(0.9), c = bp(1.5); return (t) => {
  const sw = t < 0.18 ? b(r() * 2 - 1, 900 + 3000 * Math.sin(Math.PI * t / 0.18)) * Math.sin(Math.PI * t / 0.18) ** 2 * 2.5 : 0;
  const hit = t > 0.15 ? (Math.sin(2 * Math.PI * 95 * (t - 0.15)) * ad(t - 0.15, 0.003, 0.08) + l(r() * 2 - 1, 1400) * ad(t - 0.15, 0.002, 0.05) * 1.5
    + c(r() * 2 - 1, 2200) * ad(t - 0.15, 0.001, 0.03) * 2) : 0;
  return sw + hit; }; });
const hitbody = (seed, secs) => make(22050, secs, seed, ({ r, lp, bp }) => { const l = lp(0.9), b = bp(1.8); return (t) =>
  Math.sin(2 * Math.PI * (110 - 40 * t / secs) * t) * ad(t, 0.002, 0.06) + l(r() * 2 - 1, 1200) * ad(t, 0.001, 0.04) * 1.4 + b(r() * 2 - 1, 1600) * ad(t, 0.001, 0.015) * 2; });
const growl = (seed, secs, f0) => make(11025, secs, seed, ({ r, bp }) => { const f1 = bp(5), f2 = bp(6), f3 = bp(4); let ph = 0; return (t) => {
  const x = t / secs, f = f0 * (1.15 - 0.4 * x) * (1 + 0.04 * Math.sin(2 * Math.PI * 7 * t) + 0.03 * (r() - 0.5));
  ph += f / 11025; const saw = 2 * (ph % 1) - 1 + (r() - 0.5) * 0.5;
  const env = Math.sin(Math.PI * clamp(x * 1.1, 0, 1)) ** 0.7;
  return (f1(saw, 550 - 150 * x) * 2 + f2(saw, 1100 - 200 * x) * 1.4 + f3(saw, 2400) * 0.6) * env; }; });
const drone = (seed, secs, base) => make(11025, secs, seed, ({ r, lp, bp }) => { const l = lp(0.7), b = bp(3); return (t) => {
  const x = t / secs, env = Math.sin(Math.PI * x) ** 0.6;
  const tones = Math.sin(2 * Math.PI * base * t) + 0.7 * Math.sin(2 * Math.PI * base * 1.498 * t + Math.sin(t * 0.7)) + 0.4 * Math.sin(2 * Math.PI * base * 2.01 * t);
  const air = b(r() * 2 - 1, 300 + 250 * Math.sin(2 * Math.PI * t / secs * 1.5)) * 1.2 + l(r() * 2 - 1, 180) * 0.6;
  return (tones * (0.6 + 0.4 * Math.sin(2 * Math.PI * 0.3 * t)) + air) * env; }; });
const motor = (seed, secs, from, to) => make(11025, secs, seed, ({ r, bp }) => { const b = bp(4); let ph = 0; return (t) => {
  const x = t / secs, f = from + (to - from) * (to > from ? x ** 0.7 : 1 - (1 - x) ** 0.7); ph += f / 11025;
  const env = to > from ? Math.min(1, x * 6) : (1 - x) ** 1.2;
  return (Math.sin(2 * Math.PI * ph) * 0.8 + Math.sin(4 * Math.PI * ph) * 0.3 + b(r() * 2 - 1, f * 2) * 0.8) * env; }; });

const S = {
  "sound/common/bodydrop1.wav": () => thud(11, 0.83, 85),
  "sound/common/bodydrop2.wav": () => thud(12, 0.47, 95),
  "sound/common/bodydrop3.wav": () => thud(13, 0.82, 78),
  "sound/common/bodydrop4.wav": () => thud(14, 0.43, 100),
  "sound/common/npc_step1.wav": () => step(21, 0.27),
  "sound/common/npc_step2.wav": () => step(22, 0.22),
  "sound/common/npc_step3.wav": () => step(23, 0.2),
  "sound/common/npc_step4.wav": () => step(24, 0.26),
  "sound/zombie/claw_miss1.wav": () => swish(31, 0.27),
  "sound/zombie/claw_miss2.wav": () => swish(32, 0.31),
  "sound/zombie/claw_strike1.wav": () => strike(33, 0.82),
  "sound/zombie/claw_strike2.wav": () => strike(34, 0.96),
  "sound/zombie/zo_pain1.wav": () => growl(35, 1.16, 105),
  "sound/zombie/zo_pain2.wav": () => growl(36, 0.76, 125),
  "sound/weapons/cbar_hitbod1.wav": () => hitbody(41, 0.31),
  "sound/weapons/cbar_hitbod2.wav": () => hitbody(42, 0.24),
  "sound/weapons/cbar_hitbod3.wav": () => hitbody(43, 0.35),
  "sound/ambience/the_horror1.wav": () => drone(51, 7.29, 55),
  "sound/ambience/the_horror2.wav": () => drone(52, 3.97, 62),
  "sound/ambience/the_horror3.wav": () => drone(53, 9.35, 48),
  "sound/ambience/the_horror4.wav": () => drone(54, 6.13, 58),
  "sound/turret/tu_spinup.wav": () => motor(61, 1.54, 140, 900),
  "sound/turret/tu_spindown.wav": () => motor(62, 1.18, 900, 140),
  // a turret's burst: shots at 14 a second over the spinning motor
  "sound/turret/tu_fire1.wav": () => make(11025, 1.35, 63, ({ r, lp, bp }) => { const l = lp(0.8), b = bp(2); return (t) => {
    const k = t % (1 / 14), x = t / 1.35;
    return (l(r() * 2 - 1, 2500) * ad(k, 0.001, 0.018) * 1.8 + Math.sin(2 * Math.PI * 150 * k) * ad(k, 0.001, 0.02)) * (1 - x) ** 0.5 + b(r() * 2 - 1, 1800) * 0.15; }; }),
  // the alien drone passing by: a whoosh that rises and falls, its tone bent as it passes
  "sound/ambience/alienflyby1.wav": () => make(11025, 7.4, 71, ({ r, bp }) => { const b = bp(3); let ph = 0; return (t) => {
    const x = t / 7.4, near = Math.exp(-((x - 0.45) ** 2) / 0.04), f = 220 * (1 + 0.25 * Math.tanh((0.45 - x) * 8)); ph += f / 11025;
    return (b(r() * 2 - 1, 400 + 1600 * near) * 1.5 + Math.sin(2 * Math.PI * ph) * 0.6 + Math.sin(2 * Math.PI * ph * 1.5) * 0.3) * near; }; }),
  // an alarm siren, rising and falling twice so that it loops seamlessly
  "sound/ambience/siren.wav": () => make(11025, 5.65, 72, () => { let ph = 0; return (t) => {
    const f = 620 + 320 * Math.sin(2 * Math.PI * t / (5.65 / 2) - Math.PI / 2); ph += f / 11025;
    const v = 2 * (ph % 1) - 1; return 0.7 * Math.sign(v) * Math.abs(v) ** 0.5 + 0.3 * Math.sin(2 * Math.PI * ph); }; }),
  // a short warning tone, two beeps, looping
  "sound/ambience/warn2.wav": () => make(11025, 0.95, 73, () => (t) => (t % 0.475 < 0.3 ? Math.sign(Math.sin(2 * Math.PI * 880 * t)) * 0.6 + Math.sin(2 * Math.PI * 1320 * t) * 0.3 : 0)),
  // a burst of steam: bright hiss, quick in, slow out
  "sound/ambience/steamburst1.wav": () => make(22050, 1.21, 74, ({ r, hp, bp }) => { const h = hp(0.7), b = bp(1); return (t) =>
    (h(r() * 2 - 1, 2500) * 1.2 + b(r() * 2 - 1, 5500) * 0.8) * ad(t, 0.02, 0.35); }),
  // an acid spit: a wet burst with a gurgle
  "sound/bullchicken/bc_acid2.wav": () => make(22050, 0.78, 75, ({ r, bp, lp }) => { const b = bp(3), l = lp(0.8); return (t) =>
    (b(r() * 2 - 1, 1400 - 900 * t) * 2 * (0.6 + 0.4 * Math.sin(2 * Math.PI * 28 * t)) + l(r() * 2 - 1, 500) * 0.8) * ad(t, 0.01, 0.2); }),
  // an energy beam starting: a rising zap with crackle
  "sound/debris/beamstart8.wav": () => make(22050, 1.26, 76, ({ r, hp }) => { const h = hp(0.8); let ph = 0; return (t) => {
    const x = t / 1.26, f = 180 + 1400 * x ** 0.6; ph += f / 22050;
    return ((2 * (ph % 1) - 1) * 0.6 + h(r() * 2 - 1, 3000) * (r() < 0.08 ? 1.5 : 0.3)) * Math.min(1, x * 10) * (1 - x) ** 0.8; }; }),
  // a heavy door sliding: a rumbling slide and a clunk at its end
  "sound/doors/aliendoor1.wav": () => make(11025, 1.74, 77, ({ r, lp, bp }) => { const l = lp(0.8), b = bp(2), c = lp(0.9); return (t) => {
    const slide = t < 1.45 ? (l(r() * 2 - 1, 380) * 1.6 + b(r() * 2 - 1, 900) * 0.6 * (1 + 0.5 * Math.sin(2 * Math.PI * 9 * t))) * Math.min(1, t * 8) : 0;
    const clunk = t > 1.42 ? (Math.sin(2 * Math.PI * 70 * (t - 1.42)) * 1.5 + c(r() * 2 - 1, 800)) * ad(t - 1.42, 0.003, 0.08) : 0;
    return slide + clunk; }; }),
  // a heavy shell landing: a sharp crack, a deep boom and a long rumble of debris
  "sound/weapons/mortarhit.wav": () => make(11025, 3.65, 78, ({ r, lp }) => { const l = lp(0.8), m = lp(0.7); return (t) =>
    l(r() * 2 - 1, 3000 * Math.exp(-t * 3) + 200) * ad(t, 0.002, 0.5) * 1.5 + Math.sin(2 * Math.PI * (55 - 15 * Math.min(t, 1)) * t) * ad(t, 0.005, 0.4)
    + m(r() * 2 - 1, 300) * ad(t, 0.05, 1.2) * 0.8; }),
  // a rocket in flight: a steady roar with flutter, looping
  "sound/weapons/rocket1.wav": () => make(22050, 2.49, 79, ({ r, lp, bp }) => { const l = lp(0.7), b = bp(1.5); return (t) =>
    (l(r() * 2 - 1, 900) * 1.5 + b(r() * 2 - 1, 2200) * 0.5) * (1 + 0.25 * Math.sin(2 * Math.PI * 23 * t)); }),
};
const LOOPS = new Set(["sound/ambience/siren.wav", "sound/ambience/warn2.wav", "sound/weapons/rocket1.wav"]);

let count = 0;
for (const [rel, fn] of Object.entries(S)) {
  const s = fn(), rate = s.rate;
  normalize(ends(s, rate, LOOPS.has(rel)), 0.85);
  mkdirSync(dirname(join(OUT, rel)), { recursive: true });
  writeFileSync(join(OUT, rel), wav(s, rate, LOOPS.has(rel)));
  count++;
}

// sprites/xflare1.spr: a flare, 20 frames of 64 by 64, drawn facing the view (parallel) and added to the scene (additive):
// a soft round glow and four rays that turn a little each frame
const { writeSpr } = await import(pathToFileURL(join(paths.SMAK_DIR, "make/sprite/spr.mjs")).href);
const palette = new Uint8Array(768);
for (let i = 0; i < 256; i++) { palette[i * 3] = i; palette[i * 3 + 1] = Math.round(i * 0.92); palette[i * 3 + 2] = Math.round(i * 0.78); }
const frames = [];
for (let f = 0; f < 20; f++) {
  const px = new Uint8Array(64 * 64), turn = (f / 20) * (Math.PI / 2), pulse = 0.85 + 0.15 * Math.sin((2 * Math.PI * f) / 20);
  for (let y = 0; y < 64; y++) for (let x = 0; x < 64; x++) {
    const dx = (x - 31.5) / 32, dy = (y - 31.5) / 32, d = Math.hypot(dx, dy), a = Math.atan2(dy, dx) - turn;
    const glow = Math.exp(-d * d * 9) + 0.35 * Math.exp(-d * d * 2.5);
    const rays = Math.max(0, Math.cos(2 * a)) ** 24 * Math.max(0, 1 - d) ** 1.5 * 0.9;
    px[y * 64 + x] = clamp(Math.round(255 * pulse * Math.min(1, glow + rays) * Math.max(0, 1 - d ** 4)), 0, 255);
  }
  frames.push({ width: 64, height: 64, pixels: px });
}
mkdirSync(join(OUT, "sprites"), { recursive: true });
writeFileSync(join(OUT, "sprites/xflare1.spr"), writeSpr({ type: 2, format: 1, palette, frames }));
console.log(`${count} sounds and 1 sprite into ${OUT}`);
