// The mods page in the game's window (havoc9.org/mods/bridge.js): what it makes of the game's list.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";
import { fileURLToPath } from "node:url";

const FILE = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "..", "havoc9.org", "mods", "bridge.js");

function page(storage = new Map()) {
  const sent = [], ear = [];
  const window = { chrome: { webview: { postMessage: (m) => sent.push(m), addEventListener: (_, f) => ear.push(f) } } };
  window.top = window;
  vm.runInNewContext(fs.readFileSync(FILE, "utf8"), { window, setTimeout: () => 0, sessionStorage: { getItem: (k) => storage.get(k) ?? null, setItem: (k, v) => storage.set(k, v) } });
  window.h9mods.start(() => {});
  return { mods: window.h9mods, sent, storage, say: (...mods) => ear.forEach((f) => f({ data: { h9mods: 1, game: "1.75", mods } })) };
}
const mod = (state, version, more) => ({ id: 9, version, on: false, state, percent: 0, text: "", ...more });

test("mods page: a first install that failed is no mod in the game", () => {
  const p = page();
  p.say();
  p.mods.send("install", 9, 500);
  p.say(mod("busy", 500));
  assert.equal(p.mods.of(9).version, 500);
  p.say(mod("failed", 500));
  assert.equal(p.mods.of(9).version, 0);
  const q = page(p.storage); // the page loaded again, or the other tab of it
  q.say(mod("failed", 500));
  assert.equal(q.mods.of(9).version, 0);
  q.mods.send("install", 9, 501);
  q.say(mod("installed", 501, { on: true }));
  q.say(mod("failed", 501)); // a mod that is there and has gone bad keeps its version
  assert.equal(q.mods.of(9).version, 501);
});

test("mods page: an update that failed leaves the mod as it was", () => {
  const p = page();
  p.say(mod("installed", 500, { on: true }));
  p.mods.send("update", 9, 501);
  p.say(mod("failed", 500, { on: true }));
  assert.equal(p.mods.of(9).version, 500);
});

test("mods page: what did not come can be asked for again", () => {
  const p = page();
  p.say();
  assert.equal(p.mods.again(9, true), false);
  p.mods.send("install", 9, 500);
  p.say(mod("failed", 500));
  p.sent.length = 0;
  assert.equal(p.mods.again(9, true), true);
  assert.equal(p.sent.length, 0, "only asked whether");
  assert.equal(p.mods.again(9), true);
  assert.deepEqual({ ...p.sent[0] }, { h9mods: 1, do: "install", id: 9, version: 500 });
  p.say(mod("installed", 500, { on: true }));
  p.mods.send("update", 9, 501);
  p.say(mod("installed", 500, { on: true }));
  p.say(mod("failed", 500, { on: true }));
  p.sent.length = 0;
  p.mods.again(9);
  assert.deepEqual({ ...p.sent[0] }, { h9mods: 1, do: "update", id: 9, version: 501 });
});

test("mods page: the site is asked three times before it counts as silent", async () => {
  const waits = [], page3 = (answers) => {
    const window = {};
    window.top = window;
    vm.runInNewContext(fs.readFileSync(FILE, "utf8"), { window, setTimeout: (f, ms) => { waits.push(ms); f(); }, fetch: async () => { const a = answers.shift(); if (!a) throw new TypeError("no"); return { status: a }; } });
    return window.h9mods;
  };
  assert.equal((await page3([0, 502, 200]).patient("/x")).status, 200);
  assert.deepEqual(waits, [1000, 3000]);
  await assert.rejects(page3([0, 0, 0, 200]).patient("/x"));
  assert.equal((await page3([500, 500, 500, 200]).patient("/x")).status, 500);
  assert.equal((await page3([503, 200]).patient("/x")).status, 503, "closed is an answer");
  assert.equal((await page3([401, 200]).patient("/x")).status, 401);
});
