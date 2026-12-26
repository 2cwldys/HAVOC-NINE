// The Model Goldmine in the game's Browse Content (modules/mods/goldmine.js): what an account picks becomes a release that the game accepts,
// and only that account gets it; models the game has, or that were hidden, are never in one.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { startApp, request, signup } from "./helpers.js";
import { ID } from "../modules/mods/goldmine.js";
import { checkManifest, checkMakerSignature, storeAddress } from "../modules/mods/rules.js";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const MODULES = path.join(HERE, "..", "modules");
const ROOMY = { max: 100000, windowSeconds: 60, blockSeconds: 1, maxBlockSeconds: 1 };
const catalog = JSON.parse(fs.readFileSync(path.join(MODULES, "mods", "goldmine.json"), "utf8"));
const page = JSON.parse(fs.readFileSync(path.join(HERE, "..", "..", "havoc9.org", "goldmine", "models.json"), "utf8"));

describe("the list", () => {
  test("it is the page's: the same models, each with a file at its place, no path twice", () => {
    assert.deepEqual(catalog.models.map((m) => m[0]).sort(), page.models.map((m) => m[0]).sort());
    assert.equal(catalog.commit, page.commit);
    assert.equal(new Set(catalog.models.flatMap((m) => m[1]).map((f) => f[0].toLowerCase())).size, catalog.models.length);
    assert.equal(storeAddress(catalog.store).url, catalog.store);
    const at = new Map(page.models.map((m) => [m[0], m]));
    for (const [name, files] of catalog.models) {
      const [to, size, , from = to] = files[0], [, , folder, file] = to.split("/");
      assert.deepEqual([from, size], [at.get(name)[1] + "/" + at.get(name)[2], at.get(name)[4]], name);
      assert.equal(file.toLowerCase(), folder.toLowerCase() + ".mdl"); // the only ones the game's menu lists
    }
  });
});

describe("picking", () => {
  let t, tank, trinity, dir, marks;
  const free = catalog.models.filter((m) => !m[2]).map((m) => m[0]), own = catalog.models.filter((m) => m[2]).map((m) => m[0]);
  const pick = (who, body) => request(t.base, "POST", "/api/mods/goldmine", { body, cookie: who.cookie });
  const state = async (who, from = 0) => (await request(t.base, "GET", "/api/mods/goldmine?from=" + from, { cookie: who.cookie })).json;
  const game = (who, p, body = {}) => request(t.base, "POST", "/api/mods/" + p, { body, origin: null, headers: { authorization: "Bearer " + who.token } });
  const fetchIt = (who, v) => game(who, "package/" + ID + "/" + v);

  before(async () => {
    dir = fs.mkdtempSync(path.join(HERE, "..", ".goldmine-test-"));
    marks = path.join(dir, "goldmine-marks.json");
    t = await startApp({ modules: ["mods"], limits: { signupPerIp: ROOMY, linkStartPerIp: ROOMY, linkPollPerIp: ROOMY }, moduleSettings: { mods: { goldmineMarks: marks, limits: { read: ROOMY, goldmine: ROOMY } } } }, { modulesDir: MODULES });
    const person = async (name) => {
      const cookie = await signup(t.base, name);
      t.app.accounts.setRole(t.app.accounts.getByUsername(name).id, "admin"); // the mods part is closed until an admin opens it
      const v = (await request(t.base, "GET", "/api/mods/terms", { cookie })).json.version;
      assert.equal((await request(t.base, "POST", "/api/mods/terms", { body: { version: v }, cookie })).status, 200);
      const s = (await request(t.base, "GET", "/api/link/start?v=1&os=windows", { origin: null })).json;
      assert.equal((await request(t.base, "POST", "/api/link/approve", { body: { code: s.userCode }, cookie })).status, 200);
      return { cookie, token: (await request(t.base, "GET", "/api/link/poll?code=" + s.deviceCode, { origin: null })).json.token };
    };
    tank = await person("Tank");
    trinity = await person("Trinity");
  });
  after(async () => { await t.close(); fs.rmSync(dir, { recursive: true, force: true }); });

  test("a pick becomes a signed release with just those models", async () => {
    const r = await pick(tank, { from: 0, add: free.slice(0, 2) });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.id, ID);
    const p = (await fetchIt(tank, r.json.version)).json, m = checkManifest(p.manifest);
    assert.deepEqual(m.problems, []);
    assert.equal(m.name, "Model goldmine (2 models)");
    assert.equal(m.published, r.json.version);
    assert.deepEqual(m.list.map((f) => f.path).sort(), catalog.models.filter((x) => free.slice(0, 2).includes(x[0])).flatMap((x) => x[1]).map((f) => f[0]).sort());
    const signer = checkMakerSignature(p.signature, p.manifest);
    assert.ok(p.author.startsWith("H9MODS-AUTHOR 1\nmod " + ID + "\nserial 1\nname " + m.name + "\nkey ed25519:" + signer.key.text + "\nsig "));
    assert.deepEqual((await state(tank, r.json.version)).have, free.slice(0, 2));
  });

  test("more and fewer: each change is a newer release of what the game has", async () => {
    const a = (await pick(tank, { from: 0, add: [free[0], free[1]] })).json.version, b = (await pick(tank, { from: a, add: [free[2]] })).json.version, c = (await pick(tank, { from: b, remove: [free[0]] })).json.version;
    assert.ok(a < b && b < c);
    assert.deepEqual((await state(tank, c)).have, [free[1], free[2]]);
    assert.deepEqual((await state(tank, a)).have, [free[0], free[1]]);
    assert.equal((await pick(tank, { from: c, add: [free[1]] })).json.error, "same");
    assert.equal((await pick(tank, { from: c, remove: [free[1], free[2]] })).json.error, "empty");
    assert.deepEqual((await game(tank, "releases", { id: ID })).json.releases.slice(0, 3).map((x) => x.version), [c, b, a]);
    assert.equal((await game(tank, "installed", { id: ID, version: c, update: true })).status, 200);
    assert.deepEqual((await request(t.base, "GET", "/api/mods/updates?ids=" + ID, { cookie: tank.cookie })).json, {});
  });

  test("everything at once fits what the game reads", async () => {
    const v = (await pick(tank, { from: 0, add: "all" })).json.version, r = await fetchIt(tank, v), m = checkManifest(r.json.manifest);
    assert.deepEqual(m.problems, []);
    assert.equal(m.files, catalog.models.filter((x) => !x[2]).flatMap((x) => x[1]).length);
    assert.ok(Buffer.byteLength(r.text) < 4 * 1024 * 1024);
    assert.equal((await state(tank, v)).bytes, [...new Map(m.list.map((f) => [f.sha256, f.size])).values()].reduce((x, y) => x + y, 0));
  });

  test("another account's release, a model of the game's own, a made-up name, a hidden one", async () => {
    const v = (await pick(tank, { from: 0, add: [free[3], free[4]] })).json.version;
    assert.equal((await fetchIt(trinity, v)).status, 404);
    assert.deepEqual([(await state(trinity, v)).known, (await state(trinity, v)).have], [false, []]);
    for (const name of [own[0], "nobody", "__proto__"]) assert.equal((await pick(tank, { from: 0, add: [name] })).status, 400, name);
    for (const body of [{ from: "x", add: [free[0]] }, { add: "some" }, { add: [5] }, { add: [], remove: "all" }, { from: 2147483647, add: [free[0]] }]) assert.equal((await pick(tank, body)).status, 400, JSON.stringify(body));
    fs.writeFileSync(marks, JSON.stringify({ marks: { [free[3]]: "hide", [free[4]]: "cover" } }));
    assert.deepEqual((await state(tank, v)).have, [free[4]]);
    assert.deepEqual(checkManifest((await fetchIt(tank, v)).json.manifest).name, "Model goldmine (1 model)");
    assert.equal((await pick(tank, { from: 0, add: [free[3]] })).status, 400);
    fs.rmSync(marks);
  });

  test("without an account, or without a yes to the terms, there is nothing", async () => {
    assert.equal((await request(t.base, "POST", "/api/mods/goldmine", { body: { add: [free[0]] } })).status, 503); // closed: only admins are answered
    t.app.db.exec("DELETE FROM account_terms");
    assert.equal((await pick(tank, { from: 0, add: [free[0]] })).json.error, "terms");
  });
});
