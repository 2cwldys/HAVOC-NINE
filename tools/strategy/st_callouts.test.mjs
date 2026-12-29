// The side's voice on the radio (src/include/st_callouts.inc): its rules as they are written, and that the plugin, client.dll and the files agree.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src/include/st_callouts.inc"), sma = read("src/st_callouts.sma"), cpp = read("reTS/cl_dll/h9_callouts.cpp");
const def = Object.fromEntries([...inc.matchAll(/#define (ST_CO_\w+)\s+(\d+)/g)].map((m) => [m[1], +m[2]]));
const RADIO = "H9XASH/ts/sound/h9/strategy/radio", OVER = "xash3d-h9-patches/overlay/ts/sound/h9/strategy/radio";
const voices = [1, 2];
const lines = [...cpp.matchAll(/^\t\{"(\w*)", (\d), (true|false)\},/gm)].map((m) => ({ name: m[1], n: +m[2], letters: m[3] === "true" }));
const letters = +/LETTERS = (\d+)/.exec(cpp)[1];

// a switch of the include as a function of the event
function rule(name) {
  const body = new RegExp(`stock ${name}\\(event\\)\\n\\{([\\s\\S]*?)\\n\\}`).exec(inc)[1];
  const cases = {};
  for (const m of body.matchAll(/case ([\w, ]+): \{ return (\d+); \}/g)) for (const e of m[1].split(", ")) cases[def[e]] = +m[2];
  const rest = +/\n\treturn (\d+);/.exec(body)[1];
  return (e) => cases[e] ?? rest;
}
const gap = rule("St_CoGap"), keep = rule("St_CoKeep"), length = rule("St_CoLength");

const seconds = (file) => {
  const b = fs.readFileSync(path.join(ROOT, file));
  assert.equal(b.toString("latin1", 0, 4), "RIFF", file);
  assert.deepEqual([b.readUInt16LE(20), b.readUInt16LE(22), b.readUInt32LE(24), b.readUInt16LE(34)], [1, 1, 11025, 8], file); // PCM, mono
  return b.readUInt32LE(40) / 11025;
};
const files = (e, v) => {
  const l = lines[e], out = [];
  for (let i = 1; i <= l.n; i++) out.push(`${v}_${l.name}${i}.wav`);
  if (l.letters) for (let i = 0; i < letters; i++) out.push(`${v}_${l.name}_${String.fromCharCode(97 + i)}.wav`);
  return out;
};

test("client.dll knows the message and names every event as the plugin does", () => {
  assert.equal(def.ST_CO_OP, +/OP_CALLOUT = (\d+)/.exec(cpp)[1]);
  assert.equal(lines.length, def.ST_CO_EVENTS + 1);
  for (const [k, v] of Object.entries(def)) if (!/_OP$|_EVENTS$/.test(k)) assert.equal(lines[v].name, k.slice(6).toLowerCase());
  assert.match(sma, /write_byte\(ST_CO_OP\);\s+write_byte\(St_CoVoice\(side\)\);\s+write_byte\(e\);\s+write_byte\(g_letter\[id\]\[e\]\);\s+message_end/);
});

test("every line is there, in both trees, and none is longer than the radio is his", () => {
  const all = new Set(["SOURCES.txt"]);
  for (const v of voices)
    for (let e = 1; e <= def.ST_CO_EVENTS; e++)
      for (const f of files(e, v)) {
        all.add(f);
        assert.ok(seconds(`${RADIO}/${f}`) < length(e) / 10, `${f} is longer than ${length(e) / 10} s`);
        assert.ok(fs.readFileSync(path.join(ROOT, RADIO, f)).equals(fs.readFileSync(path.join(ROOT, OVER, f))), f);
      }
  assert.deepEqual(fs.readdirSync(path.join(ROOT, RADIO)).filter((f) => !all.has(f)), []);
});

test("a voice for each side, two that fight have different ones", () => {
  assert.match(inc, /return 2 - \(side & 1\);/);
  assert.deepEqual([1, 2, 3, 4].map((s) => 2 - (s & 1)), [1, 2, 1, 2]);
});

test("a hundred things at once: one line at a time, the important first, none twice in its gap, none stale", () => {
  const until = {}, said = {}, heard = [];
  let free = 0;
  for (let t = 1; t < 600; t += 0.3) {
    for (let e = 1; e <= def.ST_CO_EVENTS; e++) if (!(said[e] && t < said[e] + gap(e))) until[e] = t + keep(e);
    if (t < free) continue;
    for (let e = 1; e <= def.ST_CO_EVENTS; e++)
      if (until[e] >= t) {
        heard.push([t, e]);
        said[e] = t, until[e] = 0, free = t + length(e) / 10;
        break;
      }
  }
  assert.deepEqual(heard.slice(0, 3).map((h) => h[1]), [def.ST_CO_VICTORY, def.ST_CO_DEFEAT, def.ST_CO_EDGE]);
  for (let i = 1; i < heard.length; i++) assert.ok(heard[i][0] - heard[i - 1][0] >= 3.5);
  for (let e = 1; e <= def.ST_CO_EVENTS; e++) {
    const at = heard.filter((h) => h[1] === e).map((h) => h[0]);
    for (let i = 1; i < at.length; i++) assert.ok(at[i] - at[i - 1] >= gap(e) - 1e-6);
  }
  assert.equal(heard.filter((h) => h[1] === def.ST_CO_LOW).length, 1);
});

test("low is a fifth, and nothing is low that never was much", () => {
  assert.match(inc, /return start > 0 && now \* 5 <= start && start >= 5;/);
});

test("the plugin has room for every player slot, is loaded, and no other op has its number", () => {
  assert.ok(+/#define CO_SLOTS\s+(\d+)/.exec(sma)[1] >= 129);
  assert.match(read("H9XASH/ts/addons/amxmodx/configs/plugins.ini"), /^st_callouts\.amxx$/m);
  const ops = [];
  for (const [dir, re] of [["src/include", /^(st|ts)_.*\.inc$/], ["src", /^(st|ts)_.*\.sma$/]])
    for (const f of fs.readdirSync(path.join(ROOT, dir)).filter((f) => re.test(f)))
      for (const m of read(`${dir}/${f}`).matchAll(/#define \w*OP(_\w+)?\s+19\b/g)) ops.push(f);
  assert.deepEqual(ops, ["st_callouts.inc"]);
});

test("the two voices are as loud as each other", () => {
  const mean = { 1: [], 2: [] };
  for (const f of fs.readdirSync(path.join(ROOT, RADIO)).filter((f) => f.endsWith(".wav"))) {
    const pcm = fs.readFileSync(path.join(ROOT, RADIO, f)).subarray(44), n = 4410, blocks = [];
    for (let i = 0; i + n <= pcm.length; i += n / 4) {
      let sum = 0;
      for (let k = Math.floor(i); k < i + n; k++) sum += ((pcm[k] - 128) / 127) ** 2;
      blocks.push(sum / n);
    }
    const all = blocks.reduce((a, b) => a + b) / blocks.length, loud = blocks.filter((b) => b > all / 10);
    mean[f[0]].push(10 * Math.log10(loud.reduce((a, b) => a + b) / loud.length));
  }
  const [a, b] = voices.map((v) => mean[v].reduce((x, y) => x + y) / mean[v].length);
  assert.ok(Math.abs(a - b) < 1, `${a} and ${b} dB`);
  for (const v of voices) assert.ok(Math.max(...mean[v]) - Math.min(...mean[v]) < 3, `voice ${v}`);
});
