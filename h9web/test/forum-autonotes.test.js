// The patch notes that come with a delivery: they go on the downloads page when the version is handed out and the switch is on, never over
// what a person wrote, and the Discord bot gets their address only then.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { startApp, request, signup } from "./helpers.js";
import { DEFAULTS } from "../modules/forum/index.js";
import { NOTES_FOLDER, BUILD_FILE, compareBuilds } from "../modules/forum/autonotes.js";
import { parse } from "../modules/forum/markup.js";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOMY = { max: 100000, windowSeconds: 60, blockSeconds: 1, maxBlockSeconds: 1 };
const limits = Object.fromEntries(Object.keys(DEFAULTS.limits).map((k) => [k, ROOMY]));

describe("automatic patch notes", () => {
  let t, dir, adm, mod;
  const notes = (version, body, more = {}) => fs.writeFileSync(path.join(dir, version + ".json"), JSON.stringify({ version, date: "", title: "", body, ...more }));
  const build = (v) => fs.writeFileSync(path.join(dir, ".build"), v + "\n");
  const get = async () => (await request(t.base, "GET", "/api/forum/patchnotes")).json;
  const link = async (v) => (await request(t.base, "GET", "/api/forum/patchnotes/link?version=" + v)).json.url;
  const auto = (enabled, cookie) => request(t.base, "POST", "/api/forum/patchnotes/auto", { cookie, body: { enabled } });
  before(async () => {
    dir = fs.mkdtempSync(path.join(path.resolve(process.env.H9_TEST_TMP || os.homedir()), ".h9notes-"));
    t = await startApp({ modules: ["forum"], limits: { signupPerIp: ROOMY }, moduleSettings: { forum: { limits, patchNotesFolder: dir, patchNotesBuildFile: path.join(dir, ".build") } } }, { modulesDir: path.join(HERE, "..", "modules") });
    mod = await signup(t.base, "Morpheus");
    adm = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Morpheus").id, "moderator");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
  });
  after(async () => {
    await t.close();
    fs.rmSync(dir, { recursive: true, force: true });
  });

  test("off at first: nothing appears and there is no link; only an admin switches", async () => {
    build("1.74");
    notes("1.75", "**New**\n- Strategy mode");
    assert.deepEqual((await get()).page.entries, []);
    assert.equal(await link("1.75"), null);
    assert.equal((await auto(true)).status, 401);
    assert.equal((await auto(true, mod)).status, 403);
    assert.equal((await auto("yes", adm)).status, 400);
    assert.equal((await request(t.base, "GET", "/api/forum/patchnotes", { cookie: mod })).json.canAuto, false);
  });

  test("on: not before the version is handed out, then by itself, with a link", async () => {
    const on = await auto(true, adm);
    assert.equal(on.status, 200);
    assert.equal(on.json.auto, true);
    assert.equal(on.json.canAuto, true);
    assert.deepEqual((await get()).page.entries, [], "1.74 is still what the site hands out");
    assert.equal(await link("1.75"), null);
    build("1.75");
    const e = (await get()).page.entries;
    assert.equal(e.length, 1);
    assert.equal(e[0].version, "1.75");
    assert.match(e[0].date, /^\d{4}-\d\d-\d\d$/);
    assert.equal(await link("1.75"), "https://havoc9.org/patchnotes/#1.75");
    assert.equal(await link("1.76"), null);
    assert.equal(await link("<x>"), null);
    assert.match(t.app.db.prepare("SELECT detail FROM audit_log WHERE action = 'forum.patchnotes.edit' ORDER BY id DESC").get().detail, /1\.75/);
  });

  test("a later delivery of the same version brings its entry up to date", async () => {
    const date = (await get()).page.entries[0].date;
    notes("1.75", "**New**\n- Strategy mode\n- One more thing, fixed");
    const e = (await get()).page.entries;
    assert.equal(e.length, 1);
    assert.match(e[0].body, /One more thing/);
    assert.equal(e[0].date, date);
  });

  test("what a person changed stays, what a person removed does not come back", async () => {
    const page = (await get()).page;
    page.entries[0].body += "\n- In my own words";
    assert.equal((await request(t.base, "PUT", "/api/forum/patchnotes", { cookie: adm, body: page })).status, 200);
    notes("1.75", "**New**\n- Something else entirely");
    assert.match((await get()).page.entries[0].body, /In my own words/);
    page.entries = [{ version: "1.9", date: "", kind: "release", title: "", body: "old" }];
    await request(t.base, "PUT", "/api/forum/patchnotes", { cookie: adm, body: page });
    assert.deepEqual((await get()).page.entries.map((x) => x.version), ["1.9"]);
    assert.equal(await link("1.75"), null);
  });

  test("a new version goes above the older ones; off again: the page stays, the link goes", async () => {
    notes("1.76", "- More");
    build("1.76");
    assert.deepEqual((await get()).page.entries.map((x) => x.version), ["1.76", "1.9"]);
    await auto(false, adm);
    assert.equal((await get()).page.entries.length, 2);
    assert.equal(await link("1.76"), null);
  });

  test("a patch with a letter: its own notes, above its build's, once that letter is handed out", async () => {
    const release = (o) => fs.writeFileSync(path.join(dir, "release.json"), JSON.stringify(o));
    await auto(true, adm);
    notes("1.76a", "- A fix", { title: "First patch" });
    notes("1.76b", "- Another fix");
    const versions = async () => (await get()).page.entries.map((x) => x.version);
    assert.deepEqual(await versions(), ["1.76", "1.9"], "no letter is handed out yet");
    release({ build: "1.75", patch: "a" });
    assert.deepEqual(await versions(), ["1.76", "1.9"], "the letter of another build");
    release({ build: "1.76", patch: "a" });
    assert.deepEqual(await versions(), ["1.76a", "1.76", "1.9"]);
    assert.equal((await get()).page.entries[0].kind, "hotfix");
    assert.equal(await link("1.76a"), "https://havoc9.org/patchnotes/#1.76a");
    assert.equal(await link("1.76b"), null);
    release({ build: "1.76", patch: "b" });
    assert.deepEqual(await versions(), ["1.76b", "1.76a", "1.76", "1.9"]);
    release({ build: "1.76", patch: "<x>" });
    assert.deepEqual(await versions(), ["1.76b", "1.76a", "1.76", "1.9"]);
    // the rest of the tests count without them
    const page = (await get()).page;
    page.entries = page.entries.filter((e) => !/[a-z]$/.test(e.version));
    await request(t.base, "PUT", "/api/forum/patchnotes", { cookie: adm, body: page });
    fs.rmSync(path.join(dir, "release.json"));
  });

  test("a broken file or no build file changes nothing", async () => {
    await auto(true, adm);
    fs.writeFileSync(path.join(dir, "1.77.json"), "{");
    build("1.77");
    assert.equal((await get()).page.entries.length, 2);
    fs.rmSync(path.join(dir, ".build"));
    assert.equal((await get()).page.entries.length, 2);
  });

  test("versions go by number; the shipped notes fit the page", () => {
    assert.equal(compareBuilds("1.75", "1.9"), 1);
    assert.equal(compareBuilds("1.75", "1.75.0"), 0);
    assert.equal(compareBuilds("1.75a", "1.75"), 1);
    assert.equal(compareBuilds("1.75a", "1.75b"), -1);
    assert.equal(compareBuilds("1.76", "1.75c"), 1);
    assert.match(BUILD_FILE.replaceAll("\\", "/"), /\/site\/downloads\/\.build$/);
    for (const n of (fs.existsSync(NOTES_FOLDER) ? fs.readdirSync(NOTES_FOLDER) : []).filter((x) => x.endsWith(".json"))) {
      const f = JSON.parse(fs.readFileSync(path.join(NOTES_FOLDER, n), "utf8"));
      assert.equal(f.version + ".json", n);
      assert.ok(f.body.length > 0 && f.body.length <= 40000, n + " has " + f.body.length + " characters");
      assert.ok(parse(f.body, { maxImages: 0 }).length);
    }
  });
});
