// msscript's own sounds, synthesized here (no recording, nothing taken from another game): the shield's cues on an
// adventure map, which H9's client plays to the shielded player alone (reTS/cl_dll/ms/shieldbar.cpp):
//   shield_hit1..3.wav   a dry electric crackle as the shield takes a blow (one picked at random, at most 4 a second)
//   shield_recharge.wav  a short rising hum as it starts to come back
//   shield_full.wav      a soft click as it is full again
// and the critical hit's cue, which the plugin plays to the attacker alone (src/plugin/equip.cpp, MSEquip_CritLanded):
//   crit.wav             a short bright double ping, the second a fifth above the first
// Written as TS's own sounds are: mono unsigned 8-bit PCM at 22050 Hz (the 8 bits are part of the grit). The levels
// are set by the loudest 50 ms (RMS), well under TS's gunfire (about -1 dB) and its reloads (about -10 dB).
//
//   node msscript/sounds/make_sounds.mjs [--pictures <folder>]
//
// --pictures also draws each file's waveform over its spectrogram (PNG), to look at. tools/package.mjs copies the
// WAVs into sound/msscript/. The same seed gives the same files. GPLv3, as the rest of msscript.
import { writeFileSync, mkdirSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { deflateSync } from "node:zlib";

const HERE = dirname(fileURLToPath(import.meta.url));
const RATE = 22050;

// A small seeded random (mulberry32), so that a run makes the same files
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

// RBJ biquads, run over a whole buffer (the coefficients may change per sample through a function of the index)
function biquad(kind, freqAt, q) {
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  return (x, i) => {
    const f = typeof freqAt === "function" ? freqAt(i) : freqAt;
    const w = (2 * Math.PI * Math.min(f, RATE * 0.45)) / RATE, c = Math.cos(w), al = Math.sin(w) / (2 * q);
    let b0, b1, b2;
    if (kind === "lp") { b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; }
    else if (kind === "hp") { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; }
    else { b0 = al; b1 = 0; b2 = -al; } // band pass, 0 dB peak
    const a0 = 1 + al, a1 = -2 * c, a2 = 1 - al;
    const y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
    x2 = x1; x1 = x; y2 = y1; y1 = y;
    return y;
  };
}

// Sample and hold down to a lower rate, and fewer levels: the lo-fi part
function crush(s, holdEvery, levels) {
  let held = 0;
  for (let i = 0; i < s.length; i++) {
    if (i % holdEvery === 0) held = s[i];
    s[i] = levels ? Math.round(held * levels) / levels : held;
  }
  return s;
}

// Loudest 50 ms RMS
function rms50(s) {
  const w = Math.min(1102, s.length);
  let acc = 0, best = 0;
  for (let i = 0; i < s.length; i++) {
    acc += s[i] * s[i];
    if (i >= w) acc -= s[i - w] * s[i - w];
    if (acc > best) best = acc;
  }
  return Math.sqrt(best / w);
}

// Scaled so that the loudest 50 ms sits at Db, the peak held under PeakDb; short fades at both ends (no click from
// the cut, the file starting and ending on silence)
function level(s, db, peakDb) {
  const fadeIn = 22, fadeOut = Math.min(220, s.length >> 2);
  for (let i = 0; i < fadeIn; i++) s[i] *= i / fadeIn;
  for (let i = 0; i < fadeOut; i++) s[s.length - 1 - i] *= i / fadeOut;
  let g = Math.pow(10, db / 20) / Math.max(1e-9, rms50(s));
  let peak = 0;
  for (const v of s) peak = Math.max(peak, Math.abs(v));
  g = Math.min(g, Math.pow(10, peakDb / 20) / Math.max(1e-9, peak));
  for (let i = 0; i < s.length; i++) s[i] *= g;
  return s;
}

function wav8(s) {
  const b = Buffer.alloc(44 + s.length);
  b.write("RIFF", 0, "latin1");
  b.writeUInt32LE(36 + s.length, 4);
  b.write("WAVEfmt ", 8, "latin1");
  b.writeUInt32LE(16, 16);
  b.writeUInt16LE(1, 20); // PCM
  b.writeUInt16LE(1, 22); // mono
  b.writeUInt32LE(RATE, 24);
  b.writeUInt32LE(RATE, 28);
  b.writeUInt16LE(1, 32);
  b.writeUInt16LE(8, 34);
  b.write("data", 36, "latin1");
  b.writeUInt32LE(s.length, 40);
  for (let i = 0; i < s.length; i++) b[44 + i] = Math.max(0, Math.min(255, Math.round(128 + s[i] * 127)));
  return b;
}

//
// The sounds
//
// A crackle: a handful of tiny zaps of band-passed noise, thick at the start and thinning out, over a faint mains buzz
// that dies with them; crushed to 11 kHz steps. About 0.11 s
function crackle(seed) {
  const r = rng(seed), n = Math.round(RATE * (0.1 + r() * 0.025)), s = new Float32Array(n);
  const zaps = 11 + Math.floor(r() * 5);
  for (let z = 0; z < zaps; z++) {
    const at = Math.floor(Math.pow(r(), 1.7) * n * 0.8); // most of them early
    const len = Math.floor(RATE * (0.0012 + r() * 0.005));
    const amp = (1 - at / n) * (0.5 + r() * 0.5);
    const bp = biquad("bp", 2200 + r() * 3200, 1.2 + r() * 2), hp = biquad("hp", 900, 0.7);
    for (let i = 0; i < len && at + i < n; i++) {
      const env = Math.exp((-4 * i) / len) * (i < 8 ? i / 8 : 1);
      const x = (r() * 2 - 1) * env * amp;
      s[at + i] += hp(bp(x, i) * 1.6 + x * 0.35, i);
    }
  }
  // the buzz under it: a square-ish 120 Hz with its odd harmonics, decaying fast
  const buzzF = 110 + r() * 25;
  for (let i = 0; i < n; i++) {
    const t = i / RATE, ph = (t * buzzF) % 1;
    s[i] += (ph < 0.5 ? 1 : -1) * 0.035 * Math.exp(-t * 45);
  }
  const lp = biquad("lp", 6500, 0.7);
  for (let i = 0; i < n; i++) s[i] = lp(s[i], i);
  crush(s, 2, 0);
  return level(s, -19, -5);
}

// The recharge's hum: two slightly detuned saws sweeping up from 85 to 240 Hz (an exponential rise), through a low
// pass that opens with them, a little noise in it, crushed; 0.5 s, in quick, held, out over the last 0.15 s
function hum() {
  const r = rng(77), n = Math.round(RATE * 0.5), s = new Float32Array(n);
  let p1 = 0, p2 = 0;
  const lp = biquad("lp", (i) => 500 + 2600 * Math.pow(i / n, 1.3), 2.2);
  const hp = biquad("hp", 70, 0.7);
  for (let i = 0; i < n; i++) {
    const t = i / n;
    const f = 85 * Math.pow(240 / 85, Math.pow(t, 0.8));
    p1 = (p1 + f / RATE) % 1;
    p2 = (p2 + (f * 2.013) / RATE) % 1;
    const saw = (2 * p1 - 1) + 0.45 * (2 * p2 - 1);
    const grit = (r() * 2 - 1) * 0.12 * (0.4 + t);
    const env = Math.min(1, i / (RATE * 0.05)) * (t > 0.7 ? Math.max(0, (1 - t) / 0.3) : 1) * (0.75 + 0.25 * t);
    s[i] = hp(lp((saw + grit) * env, i), i);
  }
  crush(s, 2, 48);
  return level(s, -21, -11);
}

// The full click (soft, so left at the full rate): a 2 ms tick of noise (the relay's contact) and a tiny ping at 2.4 kHz that dies in 25 ms, a second,
// smaller tick 18 ms later (the contact settling); 0.07 s
function click() {
  const r = rng(5), n = Math.round(RATE * 0.07), s = new Float32Array(n);
  const tick = (at, amp) => {
    const hp = biquad("hp", 1800, 0.8);
    for (let i = 0; i < 50 && at + i < n; i++) s[at + i] += hp((r() * 2 - 1) * amp * Math.exp(-i / 10), i);
  };
  tick(0, 1);
  tick(Math.round(RATE * 0.018), 0.35);
  for (let i = 0; i < n; i++) {
    const t = i / RATE;
    s[i] += Math.sin(2 * Math.PI * 2400 * t) * 0.35 * Math.exp(-t / 0.008) + Math.sin(2 * Math.PI * 1150 * t) * 0.18 * Math.exp(-t / 0.014);
  }
  // not crushed: the held steps would mirror the ping up near 9 kHz, too sharp for a soft click
  return level(s, -22, -8);
}

// The crit's ping: a tick of noise (the impact), then two metallic pings (a struck plate: partials at 1, 2.76 and 5.4
// times the base, the upper ones dying faster), the second 45 ms later and a fifth higher, so it reads as a rise over
// the gunfire; lightly crushed. About 0.2 s, quiet: a cue, not a shot
function critPing() {
  const r = rng(91), n = Math.round(RATE * 0.2), s = new Float32Array(n);
  const hp = biquad("hp", 2500, 0.7);
  for (let i = 0; i < 70; i++) s[i] += hp((r() * 2 - 1) * Math.exp(-i / 14), i) * 0.8;
  const ping = (at, f, amp) => {
    for (let i = at; i < n; i++) {
      const t = (i - at) / RATE;
      s[i] += amp * (Math.sin(2 * Math.PI * f * t) * Math.exp(-t / 0.05) + 0.45 * Math.sin(2 * Math.PI * f * 2.76 * t) * Math.exp(-t / 0.022) +
        0.2 * Math.sin(2 * Math.PI * f * 5.4 * t) * Math.exp(-t / 0.01));
    }
  };
  ping(0, 1320, 0.6);
  ping(Math.round(RATE * 0.045), 1980, 0.7);
  const lp = biquad("lp", 8000, 0.7);
  for (let i = 0; i < n; i++) s[i] = lp(s[i], i);
  crush(s, 1, 64);
  return level(s, -20, -8);
}

//
// Pictures: the waveform over its spectrogram
//
function png(w, h, rgb) {
  const crcT = new Int32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c; });
  const crc = (buf) => { let c = -1; for (const x of buf) c = crcT[(c ^ x) & 0xff] ^ (c >>> 8); return (c ^ -1) >>> 0; };
  const chunk = (type, data) => {
    const t = Buffer.concat([Buffer.from(type, "latin1"), data]), out = Buffer.alloc(t.length + 8);
    out.writeUInt32BE(data.length, 0); t.copy(out, 4); out.writeUInt32BE(crc(t), t.length + 4);
    return out;
  };
  const raw = Buffer.alloc(h * (w * 3 + 1));
  for (let y = 0; y < h; y++) { raw[y * (w * 3 + 1)] = 0; rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3); }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 2;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]);
}

function picture(s8) {
  const s = Float32Array.from(s8, (v) => (v - 128) / 127);
  const W = 900, WH = 200, SH = 256, H = WH + SH, img = Buffer.alloc(W * H * 3, 0);
  const put = (x, y, c) => { if (x >= 0 && x < W && y >= 0 && y < H) { const o = (y * W + x) * 3; img[o] = c[0]; img[o + 1] = c[1]; img[o + 2] = c[2]; } };
  // the waveform: min and max a column, grid lines at 0, -6 and -20 dB
  for (const db of [0, -6, -20]) for (let x = 0; x < W; x += 3) { const a = Math.pow(10, db / 20); put(x, Math.round(WH / 2 - a * (WH / 2 - 2)), [60, 60, 60]); put(x, Math.round(WH / 2 + a * (WH / 2 - 2)), [60, 60, 60]); }
  for (let x = 0; x < W; x++) {
    const a = Math.floor((x * s.length) / W), b = Math.max(a + 1, Math.floor(((x + 1) * s.length) / W));
    let lo = 1, hi = -1;
    for (let i = a; i < b && i < s.length; i++) { lo = Math.min(lo, s[i]); hi = Math.max(hi, s[i]); }
    for (let y = Math.round(WH / 2 - hi * (WH / 2 - 2)); y <= Math.round(WH / 2 - lo * (WH / 2 - 2)); y++) put(x, y, [120, 200, 255]);
  }
  // the spectrogram: 512-point frames, magnitude in dB from -90 to 0, 0 to 11 kHz bottom to top
  const N = 512;
  for (let x = 0; x < W; x++) {
    const c = Math.floor((x * s.length) / W) - N / 2, re = new Float64Array(N), im = new Float64Array(N);
    for (let i = 0; i < N; i++) { const j = c + i; re[i] = j >= 0 && j < s.length ? s[j] * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / N)) : 0; }
    fft(re, im);
    for (let y = 0; y < SH; y++) {
      const k = Math.floor(((SH - 1 - y) * (N / 2)) / SH);
      const m = Math.sqrt(re[k] * re[k] + im[k] * im[k]) / (N / 4);
      const v = Math.max(0, Math.min(1, (20 * Math.log10(m + 1e-12) + 90) / 90));
      put(x, WH + y, [Math.round(255 * Math.min(1, v * 1.6)), Math.round(255 * Math.max(0, v * 1.6 - 0.6)), Math.round(255 * Math.max(0, Math.min(1, 1.5 - Math.abs(v * 3 - 1.2))))]);
    }
  }
  return png(W, H, img);
}

function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const a = (-2 * Math.PI) / len;
    for (let i = 0; i < n; i += len)
      for (let k = 0; k < len / 2; k++) {
        const wr = Math.cos(a * k), wi = Math.sin(a * k), xr = re[i + k + len / 2], xi = im[i + k + len / 2];
        const tr = xr * wr - xi * wi, ti = xr * wi + xi * wr;
        re[i + k + len / 2] = re[i + k] - tr; im[i + k + len / 2] = im[i + k] - ti;
        re[i + k] += tr; im[i + k] += ti;
      }
  }
}

const sounds = {
  "shield_hit1.wav": crackle(11),
  "shield_hit2.wav": crackle(23),
  "shield_hit3.wav": crackle(47),
  "shield_recharge.wav": hum(),
  "shield_full.wav": click(),
  "crit.wav": critPing(),
};
const pi = process.argv.indexOf("--pictures");
const pictures = pi > 0 ? process.argv[pi + 1] : null;
if (pictures) mkdirSync(pictures, { recursive: true });
for (const [name, s] of Object.entries(sounds)) {
  const b = wav8(s);
  writeFileSync(join(HERE, name), b);
  if (pictures) writeFileSync(join(pictures, name.replace(/\.wav$/, ".png")), picture(b.subarray(44)));
  console.log(`${name}: ${(s.length / RATE).toFixed(3)} s`);
}
