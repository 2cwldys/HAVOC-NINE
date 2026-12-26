// The Model Goldmine in the game's Browse Content (modules/mods/goldmine.js): what an account picks becomes a release that the game accepts,
// and only that account gets it; models the game has, or that were hidden, are never in one.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { startApp, request, signup } from "./helpers.js";
import { ID } from "../modules/mods/goldmine.js";
import { hiddenNames } from "../modules/mods/goldminemarks.js";
import { createNew, readNew } from "../modules/mods/goldminenew.js";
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

  test("a name in goldmine-hidden.txt is hidden too, whatever its capitals", async () => {
    const list = path.join(dir, "goldmine-hidden.txt"), r = await pick(tank, { from: 0, add: free.slice(5, 7) });
    fs.writeFileSync(list, "\ufeff# not " + free[6] + "\r\n\r\n  " + free[5].toUpperCase() + "  \r\n");
    assert.deepEqual((await state(tank, r.json.version)).have, [free[6]]);
    assert.equal((await pick(tank, { from: 0, add: [free[5]] })).status, 400);
    const got = await request(t.base, "GET", "/api/mods/goldmine/goldmine-hidden.txt", {});
    assert.equal(got.status, 200);
    assert.match(got.text, /# not /);
    fs.rmSync(list);
    assert.equal((await pick(tank, { from: 0, add: [free[5]] })).status, 200);
  });

  test("an admin's buttons: hidden and NSFW are two things, and only admins have them", async () => {
    const list = path.join(dir, "goldmine-hidden.txt"), row = (n, pic, cover = 0) => [n, "models/player/" + n, n + ".mdl", pic, 1, cover];
    const mark = (who, body) => request(t.base, "POST", "/api/mods/goldmine/mark", { body, cookie: who.cookie });
    fs.writeFileSync(path.join(dir, "models.json"), JSON.stringify({ models: [row(free[7], "aa"), row(free[8], "aa"), row(free[9], "bb", 1), row(free[10], "", 2)] }));
    fs.writeFileSync(list, "# mine\r\n" + free[9]);
    let r = await mark(tank, { name: free[7], nsfw: true });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.models, [{ name: free[7], hidden: false, cover: 1 }, { name: free[8], hidden: false, cover: 1 }]); // the same file twice
    r = await mark(tank, { name: free[7], hidden: true });
    assert.deepEqual(r.json.models.map((m) => [m.hidden, m.cover]), [[true, 1], [true, 1]]);
    assert.equal(fs.readFileSync(list, "utf8"), "# mine\r\n" + [free[9], free[7], free[8]].join("\n") + "\n");
    assert.equal((await pick(tank, { from: 0, add: [free[7]] })).status, 400);
    r = await mark(tank, { name: free[7], hidden: false });
    assert.deepEqual(r.json.models.map((m) => [m.hidden, m.cover]), [[false, 1], [false, 1]]);
    await mark(tank, { name: free[7], nsfw: false });
    assert.deepEqual(JSON.parse(fs.readFileSync(marks, "utf8")).marks, {});
    // hidden by the desktop's script: NSFW leaves it hidden, and showing it shows it
    fs.writeFileSync(marks, JSON.stringify({ marks: { [free[7]]: "hide", [free[8]]: "hide" } }));
    r = await mark(tank, { name: free[7], nsfw: true });
    assert.deepEqual(r.json.models.map((m) => [m.hidden, m.cover]), [[true, 1], [true, 1]]);
    fs.writeFileSync(marks, JSON.stringify({ marks: { [free[7]]: "hide" } }));
    r = await mark(tank, { name: free[7], hidden: false });
    assert.deepEqual(r.json.models[0], { name: free[7], hidden: false, cover: 0 });
    assert.equal(fs.readFileSync(list, "utf8"), "# mine\r\n" + free[9] + "\n");
    assert.equal((await mark(tank, { name: free[10], nsfw: false })).status, 409); // no picture to show
    for (const body of [{}, { name: free[7] }, { name: 5, hidden: true }, { name: free[7], hidden: "yes" }, { name: free[7], hidden: true, nsfw: true }]) assert.equal((await mark(tank, body)).status, 400, JSON.stringify(body));
    assert.equal((await mark(tank, { name: "../nobody", hidden: true })).status, 404);
    const who = t.app.accounts.getByUsername("Trinity").id;
    t.app.accounts.setRole(who, "moderator");
    const before = fs.readFileSync(list, "utf8");
    assert.equal((await mark(trinity, { name: free[7], hidden: true })).status, 403);
    assert.equal((await mark({}, { name: free[7], hidden: true })).status, 401);
    assert.equal(fs.readFileSync(list, "utf8"), before);
    t.app.accounts.setRole(who, "admin");
    for (const f of [list, marks, path.join(dir, "models.json")]) fs.rmSync(f);
  });

  test("the list this site begins with is that of the models the game has", () => {
    const names = hiddenNames(fs.readFileSync(path.join(HERE, "..", "..", "havoc9.org", "goldmine", "goldmine-hidden.txt"), "utf8"));
    assert.deepEqual(own.filter((n) => !names.includes(n.toLowerCase())), []);
    assert.deepEqual(names.filter((n) => !catalog.models.some((m) => m[0].toLowerCase() === n)), []);
  });

  test("the gallery's lists are to be had where Cloudflare asks nothing, and nothing else of the site is", async () => {
    const get = (p) => request(t.base, "GET", "/api/mods/goldmine/" + p, {});
    assert.equal((await get("models.json")).status, 404);
    fs.writeFileSync(path.join(dir, "models.json"), '{"models":[]}');
    fs.writeFileSync(marks, '{"marks":{}}');
    assert.deepEqual((await get("models.json")).json, { models: [] });
    assert.deepEqual((await get("goldmine-marks.json")).json, { marks: {} });
    for (const p of ["index.html", "..%2fconfig.json", "goldmine.css"]) assert.equal((await get(p)).status, 404, p);
    fs.rmSync(marks);
  });

  test("without an account, or without a yes to the terms, there is nothing", async () => {
    assert.equal((await request(t.base, "POST", "/api/mods/goldmine", { body: { add: [free[0]] } })).status, 503); // closed: only admins are answered
    t.app.db.exec("DELETE FROM account_terms");
    assert.equal((await pick(tank, { from: 0, add: [free[0]] })).json.error, "terms");
  });
});

describe("models that are new in the archive", () => {
  const webp = Buffer.from("RIFF1234WEBPVP8 "), sha = (c) => c.repeat(64), pic = (c) => c.repeat(12), COMMIT = "a".repeat(40), STORE = "https://x.example/s/";
  const row = (name, c, { cover = 3, note = 0, to = name, picture = pic(c) } = {}) => [name, "models/player/" + name, name + ".mdl", picture, 1000, cover, [["models/player/" + to + "/" + to + ".mdl", 1000, sha(c)]], note];
  const list = (...models) => JSON.stringify({ format: 1, commit: COMMIT, models });
  const quiet = { info() {}, warn(...a) { quiet.said.push(a); }, error() {}, said: [] };
  const first = catalog.models.find((m) => !m[2]), taken = catalog.models.filter((m) => !m[2])[1];
  let dir;
  before(() => { dir = fs.mkdtempSync(path.join(HERE, "..", ".goldmine-new-")); });
  after(() => fs.rmSync(dir, { recursive: true, force: true }));

  test("the list and its pictures are fetched once, count together, and go when they are not named any more", async () => {
    const host = new Map(), asked = [], at = path.join(dir, "a");
    const make = () => createNew({ dir: at, store: STORE, every: 0, log: quiet, get: async (url) => { asked.push(url.slice(STORE.length)); return host.get(url.slice(STORE.length)) ?? null; } });
    let n = make();
    assert.equal(await n.refresh(), false); // the branch is not there
    host.set("new/new.json", Buffer.from(list(row("Zion", "b"))));
    host.set("new/pics/" + pic("b") + ".webp", webp);
    assert.equal(await n.refresh(), false); // a picture is missing
    assert.equal(n.list().models.length, 0);
    host.set("new/pics/" + pic("b") + "_s.webp", webp);
    assert.equal(await n.refresh(), true);
    assert.deepEqual(n.picture(pic("b") + ".webp"), webp);
    asked.length = 0;
    assert.equal(await n.refresh(), false);
    assert.deepEqual(asked, ["new/new.json"]);
    n = make(); // a restart
    assert.equal(n.list().models[0][0], "Zion");
    host.set("new/new.json", Buffer.from("{}"));
    assert.equal(await n.refresh(), false); // nonsense changes nothing
    assert.equal(n.list().models.length, 1);
    host.set("new/new.json", Buffer.from(list()));
    assert.equal(await n.refresh(), true);
    assert.equal(n.picture(pic("b") + ".webp"), null);
    for (const name of ["../new.json", "new.json", "x.webp"]) assert.equal(n.picture(name), null, name);
  });

  test("what is not such a list is refused", () => {
    readNew(list(row("Zion", "b"), row("Bad#Name", "c", { note: 2 })));
    const evil = (f) => { const m = row("Zion", "b"); f(m); return list(m); };
    for (const l of ["[]", "null", list(row("A", "b"), row("A", "c")), list(row("Bad#Name", "c")), evil((m) => { m[1] = "models/player/../../x"; }), evil((m) => { m[2] = "a/b.mdl"; }), evil((m) => { m[3] = "../x"; }),
      evil((m) => { m[5] = 0; }), evil((m) => { m[6] = []; }), evil((m) => { m[6][0][0] = "dlls/mp.dll"; }), evil((m) => { m[6][0][0] = "maps/a.bsp"; }), evil((m) => { m[6][0][2] = "x"; })]) assert.throws(() => readNew(l), undefined, l.slice(0, 200));
  });

  test("the page gets them without an account, and the game can install them", async () => {
    const data = path.join(dir, "data"), at = path.join(data, "modules", "mods", "goldmine-new");
    fs.mkdirSync(at, { recursive: true });
    const same = [first[0], "models/player/x", "x.mdl", pic("d"), first[1][0][1], 3, first[1].map((f) => f.slice(0, 3)), 0];
    fs.writeFileSync(path.join(at, "new.json"), list(row("Zion", "b"), row("Bad#Name", "c", { note: 2 }), same, row("Thief", "e", { to: taken[0] })));
    fs.writeFileSync(path.join(at, pic("b") + ".webp"), webp);
    const t = await startApp({ dataDir: data, modules: ["mods"], moduleSettings: { mods: { goldmineNew: false } } }, { modulesDir: MODULES });
    try {
      const news = (await request(t.base, "GET", "/api/mods/goldmine/new", {})).json;
      assert.deepEqual([news.commit, news.models.map((m) => m[0])], [COMMIT, ["Zion", "Bad#Name", "Thief"]]); // one that the site has already is not new
      assert.equal(news.models[0].length, 6);
      assert.equal((await request(t.base, "GET", "/api/mods/goldmine/pics/" + pic("b") + ".webp", {})).status, 200);
      assert.equal((await request(t.base, "GET", "/api/mods/goldmine/pics/new.json", {})).status, 404);
      const cookie = await signup(t.base, "Tank");
      t.app.accounts.setRole(t.app.accounts.getByUsername("Tank").id, "admin");
      const s = (await request(t.base, "GET", "/api/mods/goldmine", { cookie })).json;
      assert.deepEqual(s.no, ["Bad#Name", "Thief"]); // the second would take another model's place
      const r = await request(t.base, "POST", "/api/mods/goldmine", { body: { add: ["Zion"] }, cookie });
      assert.equal(r.status, 200, r.text);
      assert.equal((await request(t.base, "POST", "/api/mods/goldmine", { body: { add: ["Thief"] }, cookie })).status, 400);
    } finally { await t.close(); }
  });
});
