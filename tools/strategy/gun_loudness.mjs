// How loud and how dark Strategy's ten guns are, against each other and against TS's own (docs/STRATEGY.txt 10.2a).
//
//   node tools/strategy/gun_loudness.mjs            the table: one shot, and two seconds of fire at the gun's own rate
//   node tools/strategy/gun_loudness.mjs <file.wav> [speed]   one file, played at speed (default 1) times its rate
//
// TS plays a fire sound at pitch 400, so a file is measured at four times its rate, as it is heard. In sustained fire each shot cuts the
// last one off (they share the weapon channel), so the burst is built that way.
//
// decode() and loudness() come from the user's own game FreeMSC (assets/src/sound/measure.mjs, GPL-3.0; docs/sounds-plan.md there):
// EBU R128 by ffmpeg, the sound padded with silence so that a short one measures. This file is GPLv3 with them. Needs ffmpeg on the PATH.
import { spawnSync } from "node:child_process";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const FFMPEG = process.env.FFMPEG ?? "ffmpeg";
const SND = join(dirname(fileURLToPath(import.meta.url)), "../../H9XASH/ts/sound");

export function decode(file) {
  const probe = spawnSync(FFMPEG, ["-hide_banner", "-i", file], { encoding: "utf8" }).stderr;
  const rate = Number(/(\d+) Hz/.exec(probe)?.[1] ?? 44100);
  const r = spawnSync(FFMPEG, ["-v", "error", "-i", file, "-ac", "1", "-f", "f32le", "-"], { maxBuffer: 1 << 30 });
  if (r.status !== 0) throw new Error(`ffmpeg can't read ${file}: ${r.stderr}`);
  return { rate, x: new Float32Array(r.stdout.buffer.slice(r.stdout.byteOffset, r.stdout.byteOffset + r.stdout.byteLength)) };
}

export function loudness(x, rate) {
  const pad = Math.round(rate * 0.5);
  const f = new Float32Array(x.length + 2 * pad);
  f.set(x, pad);
  const r = spawnSync(FFMPEG, ["-hide_banner", "-nostats", "-f", "f32le", "-ar", String(rate), "-ac", "1", "-i", "-", "-af", "ebur128=framelog=quiet", "-f", "null", "-"],
    { input: Buffer.from(f.buffer), encoding: "utf8", maxBuffer: 1 << 26 });
  const m = /Integrated loudness:\s*I:\s*(-?[\d.]+|-inf)\s*LUFS/.exec(r.stderr);
  return m && m[1] !== "-inf" ? Number(m[1]) : -70;
}

/** Shares of the energy below 200 Hz, 200 to 2000 and above, and the time to fall 30 dB below the loudest 10 ms. */
export function shape(x, rate) {
  const band = (freq) => { // energy left by a one pole low pass, applied twice
    const a = 1 - Math.exp((-2 * Math.PI * freq) / rate);
    let p = 0, q = 0, e = 0;
    for (const v of x) { p += a * (v - p); q += a * (p - q); e += q * q; }
    return e;
  };
  let all = 0, peak = 0;
  for (const v of x) { all += v * v; peak = Math.max(peak, Math.abs(v)); }
  const n = Math.round(rate * 0.01), rms = [];
  for (let s = 0; s < x.length; s += n) { let e = 0; for (let i = s; i < Math.min(s + n, x.length); i++) e += x[i] * x[i]; rms.push(e / n); }
  const top = Math.max(...rms);
  let last = 0;
  rms.forEach((e, i) => { if (e > top / 1000) last = i; });
  const low = band(200) / all, mid = band(2000) / all;
  return { peak: 20 * Math.log10(peak), low, mid: mid - low, high: 1 - mid, tail: (last + 1) * 0.01 };
}

/** Two seconds of fire: a shot every `gap` seconds, each cutting the last one off. */
export function burst(x, rate, gap) {
  const out = new Float32Array(rate * 2), step = Math.round(gap * rate);
  for (let i = 0; i < out.length; i++) out[i] = x[i % step] ?? 0;
  return out;
}

export function measure(file, speed = 1, gap = 0) {
  const { rate, x } = decode(file);
  const r = Math.round(rate * speed);
  // ffmpeg's meter wants a common rate
  const to = 48000, y = new Float32Array(Math.floor((x.length * to) / r));
  const w = Math.max(1, Math.floor(r / to));
  for (let i = 0; i < y.length; i++) { const at = Math.floor((i * r) / to); let s = 0; for (let k = 0; k < w; k++) s += x[at + k] ?? 0; y[i] = s / w; }
  return { len: x.length / r, shot: loudness(y.subarray(0, Math.round(0.4 * to)), to), // (its tail is not to count against it)
    fire: gap ? loudness(burst(y, to, gap), to) : null, ...shape(y, to) };
}

// [name, file, seconds a shot, seconds between two bangs while the trigger is held]; the first ten are ours
const GUNS = [
  ["Halcyon", "h9/halcyon/fire", 0.085], ["Ripsaw", "h9/ripsaw/fire", 0.1], ["Kestrel", "h9/kestrel/fire", 0.066], ["Jackal", "h9/jackal/fire", 0.095],
  ["Monsoon", "h9/monsoon/fire", 0.092], ["Mauler", "h9/mauler/fire", 0.12], ["Meridian", "h9/meridian/fire", 1.0], ["Vulture", "h9/vulture/fire", 1.4],
  ["Warden", "h9/warden/fire", 0.13], ["Breaker", "h9/breaker/fire", 0.45],
  ["M4A1", "weapons/m4/m4-fire", 0.07], ["AK47", "weapons/ak47/fire", 0.08], ["AUG", "weapons/aug/aug-fire", 0.092], ["MP5K", "weapons/mp5k/mp5k-fire", 0.074],
  ["UMP", "weapons/ump/ump-fire", 0.092], ["M60E3", "weapons/m60/m60-fire", 0.109], ["Barrett", "weapons/barrett/fire", 0.7],
  ["MK23", "weapons/mk23/mk23-fire", 0.1], ["Benelli", "weapons/m3/m3-fire", 0.45],
];

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const f = (v, n = 1) => (v === null ? "-" : v.toFixed(n)).padStart(7);
  console.log("name          shot   burst    peak   <200Hz    mid   >2kHz   tail s   (LUFS, LUFS, dBFS, shares of the energy)");
  const row = (name, m) => console.log(name.padEnd(11), f(m.shot), f(m.fire), f(m.peak), f(m.low, 2), f(m.mid, 2), f(m.high, 2), f(m.tail, 2));
  if (process.argv[2]) row(process.argv[2].split(/[\\/]/).slice(-2).join("/"), measure(process.argv[2], Number(process.argv[3] ?? 1)));
  else for (const [name, file, gap] of GUNS) row(name, measure(join(SND, `${file}.wav`), 4, gap));
}
