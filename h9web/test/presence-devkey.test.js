// The developer keys (modules/presence/index.js loadDevKeys, devProven): a server whose signed report proves one is judged to
// run the official preset (preset.js compliance).
import { test } from "node:test";
import assert from "node:assert/strict";
import crypto from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { loadDevKeys, devProven } from "../modules/presence/index.js";

const KEY = "a".repeat(64);
const OTHER = "b".repeat(64);
const proof = (key, server, ts) => crypto.createHmac("sha256", key).update("dev|" + server + "|" + ts).digest("hex");

test("dev keys: no file is no keys; comments, blank and bad lines are skipped", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "devkeys-"));
  try {
    assert.deepEqual(loadDevKeys(dir), []);
    const warned = [];
    fs.writeFileSync(path.join(dir, "dev-keys"), "# the owner's PC\n" + KEY + "\n\nnot a key\n" + OTHER + "  # second\n");
    assert.deepEqual(loadDevKeys(dir, { warn: (e) => warned.push(e) }), [KEY, OTHER]);
    assert.equal(warned.length, 1);
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("dev keys: a report proves a key for its own server and ts only", () => {
  const server = "1.2.3.4:27015", ts = 1700000000;
  assert.equal(devProven([KEY], server, { ts, dev: proof(KEY, server, ts) }), true);
  assert.equal(devProven([OTHER, KEY], server, { ts, dev: proof(KEY, server, ts).toUpperCase() }), true);
  assert.equal(devProven([KEY], server, { ts: ts + 1, dev: proof(KEY, server, ts) }), false);
  assert.equal(devProven([KEY], "1.2.3.4:27016", { ts, dev: proof(KEY, server, ts) }), false);
  assert.equal(devProven([OTHER], server, { ts, dev: proof(KEY, server, ts) }), false);
  assert.equal(devProven([], server, { ts, dev: proof(KEY, server, ts) }), false);
  assert.equal(devProven([KEY], server, { ts }), false);
  assert.equal(devProven([KEY], server, { ts, dev: "zz" }), false);
  assert.equal(devProven([KEY], server, { ts: "1700000000", dev: proof(KEY, server, ts) }), false);
});
