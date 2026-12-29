// The mods page (modules/mods): who may see what, sending in, the first check with its key, releases that go out by themselves, hiding and
// taking down, the signed list, the game's calls, and the reviewer's tool. The author's web host is a small server on this PC; every key is
// made here.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import crypto from "node:crypto";
import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import vm from "node:vm";
import zlib from "node:zlib";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { startApp, request, signup } from "./helpers.js";
import { outside } from "../modules/mods/index.js";
import { TERMS_VERSION } from "../lib/terms.js";
import { createStore, isPublic } from "../modules/mods/store.js";
import { createNew } from "../modules/mods/goldminenew.js";
import { checkManifest, checkMakerSignature, headProblem, pathProblem, storeAddress, fits, compareVersions, gameVersion, sha256 } from "../modules/mods/rules.js";
import { publicOf, publicKey, sign, verify, listKeyText, readListKey } from "../modules/mods/signed.js";
import { openKeys } from "../modules/mods/keys.js";
import { newApproval, openApproval, newList, review } from "../modules/mods/bin/mods-key.js";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const MODULES = path.join(HERE, "..", "modules");
const ROOMY = { max: 100000, windowSeconds: 60, blockSeconds: 1, maxBlockSeconds: 1 };
const PASS = "correct horse battery staple";
const newKey = () => crypto.generateKeyPairSync("ed25519").privateKey;

// ---- an author with DeltaPatcher and a web host ----

const crcTable = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
const crc = (b) => { let c = 0xffffffff; for (const x of b) c = crcTable[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
function png(w, h, shade = 90) {
  const chunk = (type, data) => {
    const body = Buffer.concat([Buffer.from(type), data]), len = Buffer.alloc(4), sum = Buffer.alloc(4);
    len.writeUInt32BE(data.length);
    sum.writeUInt32BE(crc(body));
    return Buffer.concat([len, body, sum]);
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(w, 0);
  head.writeUInt32BE(h, 4);
  head.set([8, 2, 0, 0, 0], 8);
  return Buffer.concat([Buffer.from("\x89PNG\r\n\x1a\n", "latin1"), chunk("IHDR", head), chunk("IDAT", zlib.deflateSync(Buffer.alloc((w * 3 + 1) * h, shade))), chunk("IEND", Buffer.alloc(0))]);
}
const picture = (shade) => ({ large: png(64, 40, shade).toString("base64"), small: png(32, 20, shade).toString("base64") });
const bsp = (seed = 1) => { const b = Buffer.alloc(300, seed); b.writeUInt32LE(30, 0); return b; };
const mdl = (seed = 1) => Buffer.concat([Buffer.from("IDST"), Buffer.alloc(200, seed)]);

let clock = Math.floor(Date.now() / 1000) - 90000;
class Host {
  files = new Map();
  async start() {
    this.server = http.createServer((req, res) => {
      const b = this.files.get(req.url);
      if (!b) return res.writeHead(404).end();
      const range = /^bytes=0-(\d+)$/.exec(req.headers.range || "");
      if (!range) return res.writeHead(200, { "content-length": b.length }).end(b);
      const part = b.subarray(0, Number(range[1]) + 1);
      return res.writeHead(206, { "content-range": "bytes 0-" + (part.length - 1) + "/" + b.length, "content-length": part.length }).end(part);
    });
    await new Promise((done) => this.server.listen(0, "127.0.0.1", done));
    this.port = this.server.address().port;
    return this;
  }
  /** What createStore() is given in place of https.request: everything goes to this server. */
  line = new http.Agent({ keepAlive: true });
  request = (u, o) => http.request({ host: "127.0.0.1", port: this.port, path: u.pathname, method: o.method, headers: o.headers, agent: o.agent ? this.line : false });
  release(folder, files, { key, name = "Night Market", version = "1.0", published = (clock += 60), notes = "First one.", signed = true, tamper } = {}) {
    for (const k of this.files.keys()) if (k.startsWith("/" + folder + "/")) this.files.delete(k);
    const list = Object.entries(files).map(([p, b]) => ({ path: p, sha256: sha256(b), size: b.length }));
    const text = JSON.stringify({ format: 1, name, version, published: new Date(published * 1000).toISOString().replace(".000", ""), project: { notes }, files: list });
    this.files.set("/" + folder + "/manifest.json", Buffer.from(tamper ? tamper(text) : text));
    for (const b of Object.values(files)) this.files.set("/" + folder + "/blobs/" + sha256(b), b);
    const served = this.files.get("/" + folder + "/manifest.json");
    if (signed) this.files.set("/" + folder + "/sigs/" + sha256(served) + ".sig", Buffer.from(JSON.stringify({ format: 1, alg: "ed25519", key: "ed25519:" + publicOf(key).text, manifest_sha256: sha256(text), signature: crypto.sign(null, Buffer.from(text), key).toString("base64") })));
    return "https://mods.example.net/" + folder + "/";
  }
  stop() { this.line.destroy(); return new Promise((done) => { this.server.close(done); this.server.closeAllConnections(); }); }
}

describe("the rules, without a site", () => {
  test("paths: content only, in its own folders, with names Windows and the game can hold", () => {
    for (const p of ["maps/night_market.bsp", "maps/ships/myship.bsp", "maps/deep/er/a.txt", "mapconfigs/sub/a.cfg", "mapconfigs/night_market.cfg", "models/player/bob/bob.mdl", "sound/x/hit 1.wav", "gfx/env/dusk_up.tga", "media/song.mp3", "mytextures.wad"]) assert.equal(pathProblem(p), null, p);
    for (const p of ["", null, "/maps/a.bsp", "maps/../ts.rc", "maps\\a.bsp", "C:/a.bsp", "maps/a.bsp:x", "config.cfg", "maps/a.cfg", "mapconfigs/a.txt", "mapconfigs/sub/a.dll", "maps/ships/a.cfg", "maps/ships/a.dll", "mapconfigs/a.dll", "dlls/mp.dll", "models/a.dll", "maps/mapcycle.txt", "maps/a.bsp.", "maps/con.txt", "maps/%n.bsp",
      "addons/x.txt", "models/ a.mdl", "materials/a.jpg", "sound/a.mdl", "maps/" + "a".repeat(60) + ".bsp", ".deltapatcher/x.wav", "maps/\u00e4.bsp", "maps//a.bsp"]) assert.ok(pathProblem(p), String(p));
  });

  test("a manifest: twice the same name, a file that is a folder, the game's own maps, a missing name", () => {
    const f = (p) => ({ path: p, sha256: "a".repeat(64), size: 1 });
    const m = (files, o = {}) => checkManifest(JSON.stringify({ format: 1, name: "N", version: "1", published: "2026-12-22T10:00:00Z", files, ...o }), { names: new Set(["ts_lobby.bsp", "ships/cargoship.bsp"]), official: new Set(["models/v_ak47.mdl"]) });
    assert.deepEqual(m([f("maps/a.bsp"), f("mapconfigs/a.cfg")]).problems, []);
    assert.match(checkManifest(JSON.stringify({ format: 1, name: "N", version: "1", published: "2026-12-22T10:00:00Z", files: [f("mapconfigs/h9_as_lift.cfg")] }), { names: new Set(["h9_as_lift.cfg"]) }).problems[0].message, /map config of this name/);
    assert.equal(m([f("models/v_AK47.mdl")]).replaces, 1);
    assert.equal(m([f("maps/a.bsp"), f("maps/A.bsp")]).problems.length, 1);
    assert.equal(m([f("maps/TS_Lobby.bsp")]).problems.length, 1);
    assert.equal(m([f("maps/ships/Cargoship.bsp")]).problems.length, 1);
    assert.deepEqual(m([f("maps/ships/myship.bsp"), f("maps/cargoship.bsp")]).problems, []);
    assert.equal(m([f("sound/a.wav"), f("sound/a.wav/b.wav")]).problems.length, 1);
    assert.equal(m([]).problems.length, 1);
    assert.equal(m([f("maps/a.bsp")], { name: 'x"; quit' }).problems.length, 1);
    assert.equal(m([f("maps/a.bsp")], { published: "yesterday" }).problems.length, 1);
    assert.equal(m([{ path: "maps/a.bsp", sha256: "A", size: -1 }]).problems.length, 2);
    for (const t of ["", "[]", "null", "{", '{"format":2,"files":[]}']) assert.equal(checkManifest(t).problems.length, 1);
  });

  test("a file's first bytes against its name", () => {
    assert.equal(headProblem("maps/a.bsp", bsp()), null);
    assert.equal(headProblem("models/a.mdl", mdl()), null);
    assert.equal(headProblem("materials/a.png", png(2, 2)), null);
    assert.equal(headProblem("maps/a.txt", Buffer.from("A map.\r\n")), null);
    assert.match(headProblem("models/a.mdl", Buffer.from("MZ\x90\0")), /program/);
    assert.match(headProblem("sound/a.wav", Buffer.from("PK\x03\x04abc")), /archive/);
    assert.match(headProblem("sound/a.wav", Buffer.from("RIFF1234AVI ")), /not what its name/);
    assert.ok(headProblem("maps/a.txt", Buffer.from([65, 0, 66])));
    assert.ok(headProblem("maps/a.bsp", Buffer.alloc(0)));
  });

  test("addresses, versions and signatures", () => {
    assert.equal(storeAddress("https://mods.example.net/night/manifest.json").url, "https://mods.example.net/night/");
    for (const a of ["http://mods.example.net/", "https://127.0.0.1/", "https://[::1]/", "https://localhost/", "https://a.local/", "https://u:p@mods.example.net/", "https://mods.example.net:8443/", "https://mods.example.net/?x", "x", "", null]) assert.ok(storeAddress(a).error, String(a));
    for (const a of ["10.0.0.1", "127.0.0.1", "169.254.169.254", "192.168.1.1", "::1", "fe80::1", "fd00::1", "::ffff:10.0.0.1", "64:ff9b::a00:1", "0.0.0.0", "100.64.0.1", "x"]) assert.equal(isPublic(a), false, a);
    assert.equal(isPublic("8.8.8.8"), true);
    assert.equal(compareVersions("1.73", "1.9"), 1);
    assert.equal(fits("1.75", "1.74", null), false);
    assert.equal(fits("1.75", "1.74", "1.75"), true);
    // a patch's letter
    assert.equal(compareVersions("1.75b", "1.75"), 0);
    for (const [game, made, to, good] of [["1.75b", "1.75", null, true], ["1.75b", "1.75b", null, true], ["1.75c", "1.75b", null, true], ["1.75a", "1.75b", null, false], ["1.75", "1.75b", null, true],
      ["1.75b", "1.74", "1.75", true], ["1.75b", "1.74c", "1.75a", true], ["1.76", "1.75b", null, false], ["1.76a", "1.75b", "1.76", true], ["1.74z", "1.75", "1.76", false]]) assert.equal(fits(game, made, to), good, [game, made, to].join(" "));
    assert.deepEqual(["1.75b", " 1.75B ", "1.74.2c", "1.75bb", "1.75-", "b"].map(gameVersion), ["1.75b", "1.75b", "1.74.2c", null, null, null]);
    const key = newKey(), other = newKey(), text = '{"a":1}';
    const sig = (o = {}) => JSON.stringify({ format: 1, alg: "ed25519", key: "ed25519:" + publicOf(key).text, manifest_sha256: sha256(text), signature: crypto.sign(null, Buffer.from(text), key).toString("base64"), ...o });
    assert.equal(checkMakerSignature(sig(), text).key.id, publicOf(key).id);
    assert.ok(checkMakerSignature(sig(), text + " ").error);
    assert.ok(checkMakerSignature(sig({ key: "ed25519:" + publicOf(other).text }), text).error);
    assert.ok(checkMakerSignature(sig({ alg: "none" }), text).error);
    assert.ok(checkMakerSignature("x", text).error);
    const lk = listKeyText({ serial: 1, issued: 2, key: publicOf(other) });
    assert.equal(readListKey(sign(lk, key), publicOf(key)).key.id, publicOf(other).id);
    assert.equal(readListKey(sign(lk, other), publicOf(key)), null);
    assert.equal(verify(sign(lk, key) + "x", lk, publicOf(key)), false);
  });

  test("our own files on GitHub are read from the address as it is, a mod's file from its blobs folder", async () => {
    const host = await new Host().start(), dir = fs.mkdtempSync(path.join(HERE, "..", ".ours-"));
    try {
      const store = createStore({ request: host.request }), body = bsp(), url = host.release("a", { "maps/a.bsp": body }, { key: newKey() });
      const list = Buffer.from(JSON.stringify({ format: 1, commit: "a".repeat(40), models: [] }));
      host.files.set("/s/new/new.json", list);
      assert.deepEqual(await store.ours("https://mods.example.net/s/new/new.json", 1000), list);
      assert.equal(await store.ours("https://mods.example.net/s/none", 1000), null);
      await assert.rejects(store.ours("https://mods.example.net/s/new/new.json", 10), /too large/);
      assert.deepEqual(await store.file(url, { path: "maps/a.bsp", sha256: sha256(body), size: body.length }), body);
      const said = [], fresh = createNew({ dir, store: "https://mods.example.net/s/", every: 0, get: (u, max) => store.ours(u, max), log: { info() {}, warn: (...a) => said.push(a) } });
      assert.equal(await fresh.refresh(), true);
      assert.deepEqual(said, []);
      assert.equal(fresh.list().commit, "a".repeat(40));
    } finally {
      await host.stop();
      fs.rmSync(dir, { recursive: true, force: true });
    }
  });

  test("the host is only reached at public addresses, sends no redirects, and sends no more than it may", async () => {
    const host = await new Host().start();
    try {
      const inside = createStore({ request: http.request, lookup: (h, o, done) => done(null, [{ address: "8.8.8.8", family: 4 }, { address: "10.0.0.5", family: 4 }]) });
      await assert.rejects(inside.read("http://mods.example.net/x/"), /public address/);
      const store = createStore({ request: host.request, timeoutMs: 400 });
      await assert.rejects(store.read("https://mods.example.net/none/"), /no manifest\.json/);
      const at = host.release("a", { "maps/a.bsp": bsp() }, { key: newKey(), signed: false });
      await assert.rejects(store.read(at), /not signed/);
      host.server.removeAllListeners("request");
      host.server.on("request", (req, res) => res.writeHead(302, { location: "http://127.0.0.1/" }).end());
      await assert.rejects(store.read(at), /another address/);
      host.server.removeAllListeners("request");
      host.server.on("request", (req, res) => { res.writeHead(200); const b = Buffer.alloc(1 << 20, 32); for (let i = 0; i < 4; i++) res.write(b); });
      await assert.rejects(store.read(at), /too large/);
      host.server.removeAllListeners("request");
      host.server.on("request", () => {});
      await assert.rejects(store.read(at), /in time/);
    } finally { await host.stop(); }
  });
});

describe("the mods page", () => {
  let t, host, dir, approval, tool, author, admin, admin2, player, saved, authorKey;
  const post = (p, body = {}, cookie, o = {}) => request(t.base, "POST", "/api/mods/" + p, { body, cookie, ...o });
  const get = (p, cookie, o = {}) => request(t.base, "GET", "/api/mods/" + p, { cookie, ...o });
  const put = (p, body, cookie) => request(t.base, "PUT", "/api/mods/" + p, { body, cookie });
  const bearer = (p, token, body = {}) => post(p, body, undefined, { origin: null, headers: { authorization: "Bearer " + token } });
  const FORM = { title: "Night Market", summary: "A rainy market street at night.", description: "Six bots fit.", credits: "Me: everything.", type: "map", shelf: "finished", madeFor: "1.74", worksTo: "1.75", owns: true };
  const form = (store, o = {}) => ({ ...FORM, store, pictures: [picture(90)], ...o });

  async function link(cookie) {
    const s = (await request(t.base, "GET", "/api/link/start?v=1&os=windows", { origin: null })).json;
    assert.equal((await request(t.base, "POST", "/api/link/approve", { body: { code: s.userCode }, cookie })).status, 200);
    return (await request(t.base, "GET", "/api/link/poll?code=" + s.deviceCode, { origin: null })).json.token;
  }
  const signFor = async (id, n, key = approval) => {
    const s = (await get("review/" + id + "/" + n, admin)).json.sheet;
    return sign(s.text, key).trimEnd().split("\n").pop();
  };
  const approve = async (id, n) => post("review/" + id + "/" + n, { action: "approve", approval: await signFor(id, n) }, admin);
  // a new mod of this author, approved: its id
  async function listed(folder, title, o = {}) {
    const at = host.release(folder, { ["maps/" + folder + ".bsp"]: bsp(folder.length) }, { key: authorKey, name: title });
    const s = await post("submit", form(at, { title, ...o }), author);
    assert.equal(s.status, 201, s.text);
    assert.equal((await approve(s.json.id, 1)).status, 200);
    return s.json.id;
  }

  before(async () => {
    host = await new Host().start();
    saved = outside.store;
    outside.store = createStore({ request: host.request });
    dir = fs.mkdtempSync(path.join(HERE, "..", ".mods-test-"));
    tool = path.join(dir, "approval.pem");
    newApproval(tool, PASS);
    approval = openApproval(tool, PASS);
    newList(approval, dir, 1);
    fs.writeFileSync(path.join(dir, "game.json"), JSON.stringify({ build: "1.75", files: [{ path: "ts/models/v_ak47.mdl" }, { path: "ts/maps/ts_neobaroque.bsp" }] }));
    t = await startApp({
      modules: ["mods"], limits: { signupPerIp: ROOMY, linkStartPerIp: ROOMY, linkPollPerIp: ROOMY },
      moduleSettings: { mods: { approvalKey: publicOf(approval).text, listKeyFile: path.join(dir, "list-key.pem"), listKeyText: path.join(dir, "list-key.txt"), gameManifest: path.join(dir, "game.json"), limits: { read: ROOMY, submit: ROOMY, look: ROOMY, edit: ROOMY } } },
    }, { modulesDir: MODULES });
    [author, admin, admin2, player] = [await signup(t.base, "Tank"), await signup(t.base, "Oracle"), await signup(t.base, "Seraph"), await signup(t.base, "Trinity")];
    for (const n of ["Oracle", "Seraph"]) t.app.accounts.setRole(t.app.accounts.getByUsername(n).id, "admin");
    // accounts from before the terms were asked for at sign-up
    t.app.db.exec("DELETE FROM account_terms");
    authorKey = newKey();
  });
  after(async () => {
    outside.store = saved;
    await t.close();
    await host.stop();
    fs.rmSync(dir, { recursive: true, force: true });
  });

  test("closed at first: a member gets nothing, an admin gets in, the list of taken-down mods is there", async () => {
    assert.equal((await get("terms", player)).json.open, false);
    for (const p of ["list", "mod/1", "updates?ids=1"]) assert.equal((await get(p, player)).status, 503, p);
    assert.equal((await post("terms", { version: 1 }, player)).status, 503);
    assert.equal((await post("claim", {}, undefined)).status, 400, "a takedown request is taken while the page is closed");
    assert.equal((await post("terms", { version: 1 }, admin)).status, 200);
    assert.equal((await get("list", admin)).status, 200);
    assert.equal((await get("removed")).status, 200);
    assert.equal((await get("mine", author)).status, 200);
    t.app.siteFlags.set("mods", true);
  });

  test("closed: the game linked to an admin's account gets in, nobody else's", async () => {
    t.app.siteFlags.set("mods", false);
    const own = await link(player), boss = await link(admin);
    assert.equal((await bearer("ticket", own)).json.error, "mods_closed");
    assert.equal((await bearer("ticket", "x".repeat(43))).json.error, "mods_closed");
    const { ticket } = (await bearer("ticket", boss)).json;
    const visit = (await post("enter", "ticket=" + ticket, undefined, { origin: null, headers: { "x-h9-game": "1" }, contentType: "application/x-www-form-urlencoded" })).cookie;
    const me = (await get("terms", visit)).json;
    assert.deepEqual([me.open, me.account.early, me.account.admin], [false, true, false], "it looks around, it is not staff");
    assert.equal((await get("list", visit)).status, 200);
    assert.equal((await get("todo", visit)).status, 401);
    t.app.siteFlags.set("mods", true);
  });

  test("no account, no terms: the API refuses everything about mods, not only the page", async () => {
    for (const p of ["list", "mod/1", "picture/1/x/small"]) {
      assert.equal((await get(p)).status, 401, p);
      const r = await get(p, player);
      assert.deepEqual([r.status, r.json.error], [403, "terms"], p);
    }
    for (const p of ["look", "submit", "mod/1/report", "mod/1/release"]) assert.equal((await post(p, {}, player)).json.error, "terms", p);
    assert.equal((await post("terms", { version: 2 }, player)).status, 400);
    for (const c of [player, author, admin2]) assert.equal((await post("terms", { version: 1 }, c)).status, 200);
    assert.equal((await get("terms", player)).json.agreed, true);
    assert.equal((await get("list", player)).status, 200);
    // a new account said yes at sign-up: not asked again here
    const fresh = await signup(t.base, "Dozer");
    assert.equal((await get("terms", fresh)).json.agreed, true);
    assert.equal((await get("list", fresh)).status, 200);
    assert.equal((await post("terms", { version: 1 }, player, { origin: "https://evil.test" })).status, 403);
  });

  test("sending in: what is refused, and why", async () => {
    const at = host.release("bad", { "maps/bad.bsp": bsp(), "cfg/x.cfg": Buffer.from("quit") }, { key: authorKey });
    let r = await post("submit", form(at), author);
    assert.equal(r.json.error, "refused_files");
    assert.match(r.json.problems[0].message, /Config files/);
    host.release("bad", { "maps/bad.bsp": Buffer.from("MZ this is a program") }, { key: authorKey });
    assert.match((await post("submit", form(at), author)).json.problems[0].message, /program/);
    host.release("bad", { "maps/ts_neobaroque.bsp": bsp() }, { key: authorKey });
    assert.match((await post("submit", form(at), author)).json.problems[0].message, /has a map of this name/);
    host.release("bad", { "maps/bad.bsp": bsp() }, { key: authorKey, tamper: (x) => x.replace("bad.bsp", "bat.bsp") });
    assert.match((await post("submit", form(at), author)).json.problems[0].message, /signature does not fit/);
    host.release("bad", { "maps/bad.bsp": bsp() }, { key: authorKey });
    for (const k of host.files.keys()) if (k.startsWith("/bad/blobs/")) host.files.delete(k);
    assert.match((await post("submit", form(at), author)).json.problems[0].message, /not on the host/);
    host.release("bad", { "maps/bad.bsp": bsp() }, { key: authorKey });
    for (const [o, what] of [[{ owns: false }, /belongs to you/], [{ pictures: [] }, /picture/], [{ title: "ab" }, /name/i], [{ credits: "" }, /Who made/], [{ type: "plugin" }, /kind/], [{ madeFor: "new" }, /version/], [{ store: "https://10.0.0.1/" }, /public/], [{ page: "javascript:1" }, /https/],
      [{ pictures: [{ large: Buffer.from("<svg/>").toString("base64"), small: picture(1).small }] }, /./], [{ pictures: [{ large: picture(1).large, small: png(500, 20).toString("base64") }] }, /./]]) {
      r = await post("submit", form(at, o), author);
      assert.equal(r.status, 400, JSON.stringify(o).slice(0, 60));
      assert.match(r.json.message, what);
    }
    assert.equal((await get("mine", author)).json.mods.length, 0);
  });

  test("a first release waits for a person and the approval key; later ones go out by themselves", async () => {
    const at = host.release("night", { "maps/night.bsp": bsp(1), "models/v_ak47.mdl": mdl(1) }, { key: authorKey });
    assert.deepEqual((({ ok, files, replaces, label, notes }) => ({ ok, files, replaces, label, notes }))((await post("look", { store: at }, author)).json), { ok: true, files: 2, replaces: 1, label: "1.0", notes: "First one." });
    const id = (await post("submit", form(at), author)).json.id;
    assert.match((await post("submit", form(at), author)).json.problems[0].message, /another mod here/);
    assert.equal((await get("list", player)).json.total, 0);
    assert.equal((await get("mod/" + id, player)).status, 404);
    assert.equal((await get("mod/" + id, author)).json.releases[0].state, "waiting");
    for (const c of [player, author]) assert.equal((await get("review/" + id + "/1", c)).status, 403);
    const sheet = (await get("review/" + id + "/1", admin)).json;
    assert.equal(sheet.files.filter((f) => f.game).length, 1);
    // signed with another key, or for another mod: refused
    assert.equal((await post("review/" + id + "/1", { action: "approve", approval: await signFor(id, 1, newKey()) }, admin)).json.error, "bad_signature");
    assert.equal((await post("review/" + id + "/1", { action: "approve", approval: sign(sheet.sheet.text.replace("mod " + id, "mod 99"), approval).trimEnd().split("\n").pop() }, admin)).json.error, "bad_signature");
    assert.equal((await approve(id, 1)).status, 200);
    assert.equal((await approve(id, 1)).status, 409);
    let l = (await get("list", player)).json;
    assert.deepEqual([l.total, l.mods[0].title, l.mods[0].by, l.mods[0].installs, l.mods[0].release.version], [1, "Night Market", "Tank", 0, 1]);
    const pic = await get(l.mods[0].picture.slice("/api/mods/".length), player);
    assert.deepEqual([pic.status, pic.headers["content-type"]], [200, "image/png"]);
    assert.equal((await get(l.mods[0].picture.slice("/api/mods/".length))).status, 401);

    // the same release again, an older one, and somebody else sending one in
    assert.match((await post("mod/" + id + "/release", { owns: true }, author)).json.problems[0].message, /not newer/);
    assert.equal((await post("mod/" + id + "/release", { owns: true }, player)).status, 403);
    assert.equal((await post("mod/" + id + "/release", { owns: true }, admin)).status, 403);
    // an update, then a shadow patch with the same version number: out at once
    host.release("night", { "maps/night.bsp": bsp(2), "models/v_ak47.mdl": mdl(1) }, { key: authorKey, version: "1.1", notes: "Fog." });
    let r = await post("mod/" + id + "/release", { owns: true }, author);
    assert.deepEqual([r.status, r.json.version, r.json.state, r.json.label], [201, 2, "out", "1.1"]);
    host.release("night", { "maps/night.bsp": bsp(3), "sound/rain.wav": Buffer.from("RIFF1234WAVEfmt ") }, { key: authorKey, version: "1.1", notes: "" });
    assert.match((await post("mod/" + id + "/release", { owns: true, madeFor: "newest" }, author)).json.message, /Made for/);
    assert.equal((await post("mod/" + id + "/release", { owns: true, notes: "Quietly mended.", madeFor: "1.76", worksTo: "1.80" }, author)).json.version, 3);
    assert.deepEqual([(await get("mod/" + id, player)).json].map((m) => [m.madeFor, m.worksTo]), [["1.76", "1.80"]]);
    assert.deepEqual((await get("updates?ids=" + id + ",999")).json, { [id]: 3 });
    const seen = (await get("staff/releases", admin)).json.items[0];
    assert.deepEqual([seen.release.version, seen.against.version, seen.against.added.first, seen.against.changed.first, seen.against.removed.first], [3, 2, ["sound/rain.wav"], ["maps/night.bsp"], ["models/v_ak47.mdl"]]);
    // the files of a release: against the one before it, and against the one a game has
    const f3 = (await get("mod/" + id + "/files/3", player)).json, f1 = (await get("mod/" + id + "/files/1", player)).json, since = (await get("mod/" + id + "/files/3?since=1", player)).json;
    assert.deepEqual([f1.against, f1.files.map((f) => [f.path, f.size, f.is, f.game])], [null, [["maps/night.bsp", 300, undefined, undefined], ["models/v_ak47.mdl", 204, undefined, true]]]);
    assert.deepEqual([f3.against.label, f3.files.map((f) => [f.path, f.is])], ["1.1", [["maps/night.bsp", "changed"], ["models/v_ak47.mdl", "removed"], ["sound/rain.wav", "added"]]]);
    assert.equal(since.against.version, 1);
    assert.equal((await get("mod/" + id + "/files/9", player)).status, 404);
    // a program under a known key does not go out
    host.release("night", { "maps/night.bsp": Buffer.from("MZ") }, { key: authorKey });
    assert.equal((await post("mod/" + id + "/release", { owns: true }, author)).json.error, "refused_files");
    // a new key waits; players keep what they have
    const other = newKey();
    host.release("night", { "maps/night.bsp": bsp(4) }, { key: other, version: "2.0" });
    r = await post("mod/" + id + "/release", { owns: true }, author);
    assert.deepEqual([r.json.version, r.json.state], [4, "waiting"]);
    assert.deepEqual((await get("updates?ids=" + id)).json, { [id]: 3 });
    const again = (await get("review/" + id + "/4", admin)).json;
    assert.equal(again.newKey, true);
    assert.match(again.sheet.text, /^serial 2$/m);
    assert.equal((await post("review/" + id + "/4", { action: "return", why: "Is this really you?" }, admin)).status, 200);
    assert.equal((await get("mine", author)).json.mods[0].releases[0].reason, "Is this really you?");
    assert.equal((await get("mod/" + id, player)).json.releases.length, 3);
    // blocked: players get the one before it
    assert.equal((await post("review/" + id + "/3", { action: "block", why: "It crashes." }, admin)).status, 200);
    assert.deepEqual((await get("updates?ids=" + id)).json, { [id]: 2 });
  });

  test("the author changes texts and pictures at once; nobody else does", async () => {
    const id = (await get("mine", author)).json.mods[0].id;
    const at = "https://mods.example.net/night/";
    assert.equal((await put("mod/" + id, { ...FORM, store: at, title: "Night Market II" }, player)).status, 403);
    assert.equal((await put("mod/" + id, { ...FORM, store: at, title: "Night Market II", description: "<b>hi</b>" }, author)).status, 200);
    const m = (await get("mod/" + id, player)).json;
    assert.deepEqual([m.title, m.description, m.store], ["Night Market II", "<b>hi</b>", undefined]);
    assert.equal((await put("mod/" + id + "/pictures", { pictures: [picture(10), { hash: m.pictures[0].hash }] }, author)).json.pictures.length, 2);
    assert.equal((await put("mod/" + id + "/pictures", { pictures: [{ hash: "nope" }] }, author)).status, 400);
  });

  test("a linked game: ticket, visit, package, counting", async () => {
    const id = (await get("mine", author)).json.mods[0].id;
    const token = await link(player), own = await link(author), boss = await link(admin);
    assert.equal((await bearer("ticket", "x".repeat(43))).json.error, "not_linked");
    const { ticket, expiresIn } = (await bearer("ticket", token)).json;
    assert.equal(expiresIn, 60);
    const enter = (tk, headers = { "x-h9-game": "1" }) => post("enter", "ticket=" + tk, undefined, { origin: null, headers, contentType: "application/x-www-form-urlencoded" });
    let r = await enter(ticket);
    assert.deepEqual([r.status, r.headers.location], [303, "/mods/"]);
    assert.match(r.setCookie[0], /^__Host-h9_mods=[A-Za-z0-9_-]{43};.*HttpOnly/);
    assert.match(r.setCookie[0], /SameSite=Strict/i);
    assert.match(r.setCookie[0], /Secure/);
    const visit = r.cookie;
    assert.equal((await enter(ticket)).cookie, null, "a ticket is good once");
    assert.equal((await enter((await bearer("ticket", token)).json.ticket, {})).cookie, null, "only the game's own window");
    assert.deepEqual((await get("terms", visit)).json.account, { username: "Trinity", admin: false, game: true, early: false });
    assert.equal((await get("list", visit)).status, 200);
    assert.equal((await request(t.base, "GET", "/api/me", { cookie: visit })).json?.user ?? null, null, "nothing outside the mods page");
    // an admin's game is a member in the window
    const bossVisit = (await enter((await bearer("ticket", boss)).json.ticket)).cookie;
    assert.equal((await get("terms", bossVisit)).json.account.admin, false);
    assert.equal((await get("staff/waiting", bossVisit)).status, 401);
    assert.equal((await post("mod/" + id + "/hide", { why: "no no" }, bossVisit)).status, 403);

    const p = (await bearer("package/" + id + "/2", token)).json;
    assert.equal(sha256(p.manifest), JSON.parse(p.signature).manifest_sha256);
    assert.ok(verify(p.author, p.author.split("sig ")[0], publicOf(approval)));
    assert.equal(Buffer.from(p.preview, "base64").subarray(1, 4).toString(), "PNG");
    assert.equal((await bearer("package/" + id + "/3", token)).status, 404, "blocked");
    assert.equal((await bearer("package/" + id + "/4", token)).status, 404, "returned");
    assert.deepEqual((await bearer("releases", token, { id })).json.releases.map((x) => x.version), [2, 1]);

    const count = async () => (await get("mod/" + id, player)).json.installs;
    for (const b of [{ id, version: 2 }, { id, version: 2 }, { id, version: 1, update: true }]) assert.equal((await bearer("installed", token, b)).status, 200);
    assert.equal((await bearer("installed", own, { id, version: 2 })).status, 200);
    assert.equal(await count(), 1, "one for each account, mod and release; no updates; not the author's own");
    assert.equal((await bearer("installed", boss, { id, version: 2 })).status, 200);
    assert.equal(await count(), 2);
    for (const row of t.app.db.prepare("SELECT * FROM mods_installs").all()) assert.deepEqual(Object.keys(row).sort(), ["at", "mod_id", "n", "who"]);
    // the link ends, and the window with it
    assert.equal((await get("list", visit)).status, 200);
    t.app.events.emit("account-unlink", { id: t.app.accounts.getByUsername("Trinity").id });
    assert.equal((await get("list", visit)).status, 401);
  });

  test("search, filters and order", async () => {
    await listed("quiet", "Quiet Harbour", { type: "sound", worksTo: null, summary: "Waves and gulls." });
    const c = await listed("arcade", "Arcade", { shelf: "progress" });
    const names = async (q) => (await get("list" + q, player)).json.mods.map((m) => m.title);
    assert.deepEqual(await names(""), ["Arcade", "Quiet Harbour", "Night Market II"]);
    assert.deepEqual(await names("?sort=name"), ["Arcade", "Night Market II", "Quiet Harbour"]);
    assert.deepEqual((await names("?sort=popular&in=day"))[0], "Night Market II");
    assert.deepEqual(await names("?q=GULLS"), ["Quiet Harbour"]);
    assert.deepEqual(await names("?q=tank+arcade"), ["Arcade"]);
    assert.deepEqual(await names("?type=sound"), ["Quiet Harbour"]);
    assert.deepEqual(await names("?shelf=progress"), ["Arcade"]);
    assert.deepEqual(await names("?fits=1.75&sort=name"), ["Arcade", "Night Market II"]);
    t.app.db.prepare("UPDATE mods_installs SET at = at - 8 * 86400").run();
    const week = (await get("list?sort=popular&in=week", player)).json.mods, month = (await get("list?sort=popular&in=month", player)).json.mods;
    assert.deepEqual([week[0].title, month[0].title, month[0].lately, month[0].installs], ["Arcade", "Night Market II", 2, 2]);
    assert.ok(c);
  });

  test("hide and take down: by the author, by an admin, and what the author cannot undo", async () => {
    const id = await listed("alley", "Alley");
    const shown = async () => (await get("list?q=alley", player)).json.total;
    const gone = async () => { const x = await get("removed"); return { text: x.text, serial: Number(/H9MODS-REMOVED 1\nserial (\d+)/.exec(x.text)[1]) }; };
    assert.equal((await post("mod/" + id + "/hide", {}, player)).status, 403);
    assert.equal((await post("mod/" + id + "/hide", {}, author)).status, 200);
    assert.equal(await shown(), 0);
    const zero = await gone();
    assert.ok(!zero.text.includes("gone " + id + " "), "hidden: who has it keeps it");
    assert.equal((await post("mod/" + id + "/show", {}, author)).status, 200);
    assert.equal(await shown(), 1);
    // an admin hides it: the author cannot show it
    assert.equal((await post("mod/" + id + "/hide", {}, admin)).status, 400, "a reason is needed");
    assert.equal((await post("mod/" + id + "/hide", { why: "50% off; quit" }, admin)).status, 400, "and one the game can show");
    assert.equal((await post("mod/" + id + "/hide", { why: "a claim is open" }, admin)).status, 200);
    assert.equal((await post("mod/" + id + "/show", {}, author)).json.error, "staff_did");
    assert.equal((await post("mod/" + id + "/takedown", { sure: true }, author)).json.error, "staff_did");
    assert.equal((await post("mod/" + id + "/show", {}, admin2)).status, 200);
    // the author takes it down, asked once
    assert.equal((await post("mod/" + id + "/takedown", {}, author)).json.error, "not_sure");
    assert.equal((await post("mod/" + id + "/takedown", { sure: true }, author)).status, 200);
    const one = await gone();
    assert.match(one.text, new RegExp("^gone " + id + " \\d+ withdrawn by its author$", "m"));
    assert.equal(one.serial, zero.serial + 1);
    assert.equal((await gone()).serial, one.serial, "the same list keeps its number");
    // signed: LISTKEY by the approval key, the list by the list key
    const [keyText, listText] = one.text.split("\n\n");
    const listKey = readListKey(keyText + "\n", publicOf(approval));
    assert.ok(listKey);
    assert.ok(verify(listText, listText.split("sig ")[0], listKey.key));
    assert.equal((await post("mod/" + id + "/show", {}, author)).status, 200, "their own take-down they can undo");
    assert.equal((await gone()).serial, one.serial + 1);
    assert.ok(!(await gone()).text.includes("gone " + id + " "));
    // an admin's take-down: only an admin undoes it
    assert.equal((await post("mod/" + id + "/takedown", { sure: true, why: "stolen work" }, admin)).status, 200);
    for (const what of ["show", "hide"]) assert.equal((await post("mod/" + id + "/" + what, {}, author)).json.error, "staff_did", what);
    assert.equal((await post("mod/" + id + "/release", { owns: true }, author)).status, 409);
    assert.match((await gone()).text, new RegExp("^gone " + id + " \\d+ stolen work$", "m"));
    const h = (await get("mod/" + id, admin)).json.events.map((e) => [e.action, e.who, e.name]);
    assert.deepEqual(h.slice(0, 3), [["takedown", "staff", "Oracle"], ["show", "maker", "Tank"], ["takedown", "maker", "Tank"]]);
  });

  test("an admin approves their own mod too", async () => {
    const at = host.release("boss", { "maps/boss.bsp": bsp(9) }, { key: newKey(), name: "Boss map" });
    const id = (await post("submit", form(at, { title: "Boss map" }), admin)).json.id;
    assert.equal((await approve(id, 1)).status, 200);
  });

  test("reports, takedown requests, and barring an account", async () => {
    const id = (await get("list?q=arcade", player)).json.mods[0].id;
    assert.equal((await post("mod/" + id + "/report", { kind: "broken", text: "It does not load for me." }, player)).status, 201);
    assert.equal((await post("mod/" + id + "/report", { kind: "broken", text: "It does not load for me." }, player)).status, 409);
    assert.equal((await post("mod/" + id + "/report", { kind: "broken", text: "It does not load." }, author)).status, 400);
    assert.equal((await post("claim", { about: "Arcade", mod: id, work: "The cabinets are from my map of 2009.", contact: "me at example" }, undefined)).status, 201);
    // spam: the same again, a filled trap, a third one in a day from one address; an admin deletes one
    const claim = (work, more = {}) => post("claim", { about: "Arcade", mod: id, work, contact: "me at example", ...more }, undefined);
    assert.equal((await claim("The cabinets are from my map of 2009.")).status, 409);
    assert.equal((await claim("Buy these cheap things right now.", { empty: "x" })).status, 400);
    assert.equal((await claim("Buy these cheap things right now.")).status, 201);
    assert.equal((await claim("Buy these other cheap things now.")).status, 429);
    const junk = (await get("staff/claims", admin)).json.items.find((x) => /cheap/.test(x.work));
    assert.equal((await post("claims/" + junk.id + "/delete", {}, player)).status, 403);
    assert.equal((await post("claims/" + junk.id + "/delete", {}, admin)).status, 200);
    assert.equal((await post("claims/" + junk.id + "/delete", {}, admin)).status, 404);
    const s = (await get("staff/reports", admin)).json;
    assert.deepEqual([s.counts.reports, s.counts.claims, s.items[0].by], [1, 1, "Trinity"]);
    assert.equal((await get("staff/claims", player)).status, 403);
    assert.equal((await get("todo", player)).status, 403);
    const todo = (await get("todo", admin)).json;
    assert.deepEqual([todo.reports, todo.claims], [1, 1]);
    assert.equal((await post("reports/" + s.items[0].id + "/close", { outcome: "Told the author." }, admin)).status, 200);
    assert.equal((await post("reports/" + s.items[0].id + "/close", { outcome: "Told the author." }, admin)).status, 404);
    assert.equal((await post("bar", { username: "Tank", barred: true, why: "stolen work" }, admin)).status, 200);
    host.release("arcade", { "maps/arcade.bsp": bsp(7) }, { key: authorKey, name: "Arcade" });
    assert.equal((await post("mod/" + id + "/release", { owns: true }, author)).json.error, "barred");
    assert.equal((await post("bar", { username: "Tank", barred: false }, admin)).status, 200);
    assert.equal((await post("mod/" + id + "/release", { owns: true }, author)).status, 201);
  });

  test("closed again: the author still gets at their own mods; the account deleted: they leave the list", async () => {
    const id = await listed("late", "Late");
    t.app.siteFlags.set("mods", false);
    assert.equal((await get("list", author)).status, 503);
    assert.equal((await post("mod/" + id + "/hide", {}, author)).status, 200);
    assert.equal((await post("mod/" + id + "/show", {}, author)).status, 200);
    t.app.siteFlags.set("mods", true);
    const a = t.app.accounts.getByUsername("Tank");
    t.app.accounts.remove(a.id);
    assert.deepEqual((await get("list", player)).json.mods.map((m) => m.title), ["Boss map"]);
    assert.ok(!(await get("removed")).text.includes("gone " + id + " "));
    assert.equal(t.app.db.prepare("SELECT count(*) AS n FROM mods_items WHERE owner_id = ?").get(a.id).n, 0);
  });

  test("the reviewer's tool: fetches, looks, and signs only what fits", async () => {
    const at = host.release("tool", { "maps/tool.bsp": bsp(5), "sound/a b.wav": Buffer.from("RIFF1234WAVEfmt ") }, { key: newKey(), name: "Tool" });
    const id = (await post("submit", form(at, { title: "Tool" }), player)).json.id;
    const sheet = (await get("review/" + id + "/1", admin)).json.sheet;
    const store = createStore({ request: host.request });
    const r = await review(sheet, path.join(dir, "out"), { store });
    assert.deepEqual([r.text, r.files, r.before], [sheet.text, 2, null]);
    assert.deepEqual(fs.readFileSync(path.join(dir, "out", "sound", "a b.wav")), Buffer.from("RIFF1234WAVEfmt "));
    await assert.rejects(review(sheet, path.join(dir, "out"), { store }), /not empty/);
    await assert.rejects(review({ ...sheet, text: sheet.text.replace("mod " + id, "mod 1") }, path.join(dir, "o2"), { store }), /Do not sign/);
    await assert.rejects(review({ ...sheet, text: sheet.text.replace(/key .*/, "key ed25519:" + publicOf(newKey()).text) }, path.join(dir, "o2"), { store }), /Do not sign/);
    assert.ok((await review(sheet, path.join(dir, "o3"), { store, approved: sign(sheet.text, approval) })).before);
    const wav = JSON.parse(sheet.manifest).files[1].sha256;
    host.files.set("/tool/blobs/" + wav, Buffer.from("RIFF1234WAVEevil"));
    await assert.rejects(review(sheet, path.join(dir, "o4"), { store }), /not the file the manifest names/);
    assert.throws(() => newApproval(tool, PASS), /EEXIST/);
    assert.throws(() => openApproval(tool, "another passphrase"), /does not open/);
    const run = spawnSync(process.execPath, [path.join(MODULES, "mods", "bin", "mods-key.js"), "new-approval", path.join(dir, "n.pem")], { input: PASS + "\n", encoding: "utf8" });
    assert.equal(run.status, 0, run.stderr);
    assert.ok(publicKey(/: ([A-Za-z0-9+/]{43}=)$/m.exec(run.stdout)[1]));
    assert.ok(!fs.readFileSync(path.join(dir, "n.pem"), "utf8").includes("BEGIN PRIVATE KEY"));
  });
});

describe("the page's own scripts", () => {
  const SITE = path.join(HERE, "..", "..", "havoc9.org", "mods");
  // bridge.js in a stand-in for the game's window (or a browser without one)
  function bridge(game) {
    const sent = [], heard = [], window = {};
    window.top = window;
    if (game) window.chrome = { webview: { postMessage: (m) => { sent.push(m); if (m.do === "hello") queueMicrotask(() => heard.forEach((f) => f({ data: game }))); }, addEventListener: (n, f) => heard.push(f) } };
    vm.runInNewContext(fs.readFileSync(path.join(SITE, "bridge.js"), "utf8"), { window, setTimeout, Promise, Map, Number, Array });
    return { api: window.h9mods, sent, tell: (d) => heard.forEach((f) => f({ data: d })) };
  }
  const plain = (x) => JSON.parse(JSON.stringify(x));

  test("the messages to the game are those of docs/MODS_BRIDGE.txt, the terms' version among them", async () => {
    const b = bridge({ h9mods: 1, game: "1.75", mods: [{ id: 17, version: 2, on: true, state: "installed", percent: 0, text: "" }] });
    let changed = 0;
    assert.equal(await b.api.start(() => changed++), true);
    assert.deepEqual([b.api.game, b.api.of(17).version, b.api.of(18), changed], ["1.75", 2, null, 0]);
    b.api.agreed(1);
    b.api.send("install", 17, 42);
    b.api.send("remove", 17);
    assert.deepEqual(plain(b.sent), [{ h9mods: 1, do: "hello" }, { h9mods: 1, do: "terms", version: 1 }, { h9mods: 1, do: "install", id: 17, version: 42 }, { h9mods: 1, do: "remove", id: 17 }]);
    for (const junk of [null, "x", { h9mods: 2 }, { h9mods: 1, game: 5, mods: [] }]) b.tell(junk);
    assert.equal(changed, 0);
    b.tell({ h9mods: 1, game: "1.75", mods: [] });
    assert.deepEqual([changed, b.api.of(17)], [1, null]);
  });

  test("a normal browser: no game, nothing is sent, nothing breaks", async () => {
    const b = bridge(null);
    assert.equal(await b.api.start(() => {}), false);
    b.api.agreed(1);
    assert.deepEqual([b.api.game, b.sent.length], [null, 0]);
  });

  test("the terms: all eight parts, and the version the module asks for; the mods page has no copy of its own", () => {
    const html = fs.readFileSync(path.join(SITE, "..", "terms", "index.html"), "utf8"), terms = html.slice(html.indexOf('id="terms"'), html.indexOf("</article>"));
    assert.doesNotMatch(fs.readFileSync(path.join(SITE, "index.html"), "utf8"), /<article|HAVOC 9 terms of service/);
    assert.deepEqual([...terms.matchAll(/<h3>(\d)\. /g)].map((m) => m[1]), ["1", "2", "3", "4", "5", "6", "7", "8"]);
    assert.ok(terms.includes("(version " + TERMS_VERSION + ")"));
    for (const words of ["cannot authenticate the content of each individual mod package or certify that it is safe", "HAVOC 9 is not liable for any malicious content in it", "at your own risk", "None of the mod files are hosted on our machines", "everything in it belongs to you", "We honor takedown requests", "not affiliated with, endorsed by or sponsored by Valve Corporation or its affiliates"]) assert.ok(terms.includes(words), words);
  });
});

describe("approving on the page, with the key on the server", () => {
  let t, host, saved, author, admin, authorKey, id;
  const post = (p, body = {}, cookie) => request(t.base, "POST", "/api/mods/" + p, { body, cookie });
  const get = (p, cookie) => request(t.base, "GET", "/api/mods/" + p, { cookie });
  const FILES = { "maps/night.bsp": bsp(3), "models/props/cart.mdl": mdl(5), "sound/night/rain.wav": Buffer.concat([Buffer.from("RIFF0000WAVEfmt "), Buffer.alloc(3000000, 6)]) };
  const settled = async (path) => {
    for (let i = 0; i < 200; i++) {
      const c = (await get(path + "/check", admin)).json.check;
      if (c.state !== "running") return c;
      await new Promise((done) => setTimeout(done, 10));
    }
    throw new Error("the check does not end");
  };

  before(async () => {
    host = await new Host().start();
    saved = outside.store;
    outside.store = createStore({ request: host.request });
    t = await startApp({ modules: ["mods"], site: { mods: true }, limits: { signupPerIp: ROOMY }, moduleSettings: { mods: { limits: { read: ROOMY, submit: ROOMY, look: ROOMY, edit: ROOMY } } } }, { modulesDir: MODULES });
    [author, admin] = [await signup(t.base, "Tank"), await signup(t.base, "Oracle")];
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    authorKey = newKey();
    const at = host.release("night", FILES, { key: authorKey });
    const s = await post("submit", { title: "Night Market", summary: "A rainy market street at night.", description: "", credits: "Me: everything.", type: "map", shelf: "finished", madeFor: "1.75", owns: true, store: at, pictures: [picture(90)] }, author);
    assert.equal(s.status, 201, s.text);
    id = s.json.id;
  });
  after(async () => { outside.store = saved; await t.close(); await host.stop(); });

  const ownKey = () => path.join(t.config.dataDir, "modules", "mods", "approval-key.pem");

  test("nothing to set up: the site makes its stamps by itself and shows nobody a key", async () => {
    const w = await get("staff/waiting", admin);
    assert.equal(w.status, 200);
    assert.equal(w.json.keys, undefined);
    assert.doesNotMatch(w.text, /PRIVATE|ed25519/);
    assert.equal((await post("keys", {}, admin)).status, 404);
    assert.match((await get("removed")).text, /^H9MODS-LISTKEY 1/);
  });

  test("a check of every file, the files as one ZIP, then the approval", async () => {
    const path = "review/" + id + "/1", cart = [...host.files.keys()].find((k) => k.endsWith(sha256(FILES["models/props/cart.mdl"]))), whole = host.files.get(cart);
    assert.equal((await post(path + "/check", {}, author)).status, 403);
    assert.equal((await get(path + "/files", author)).status, 403);
    assert.equal((await get(path + "/files", admin)).json.error, "not_checked");
    assert.equal((await post(path, { action: "approve" }, admin)).json.error, "not_checked");
    // same size and start, another end: the first look, at 64 bytes, cannot see it
    host.files.set(cart, Buffer.concat([whole.subarray(0, 100), Buffer.alloc(whole.length - 100, 9)]));
    await post(path + "/check", {}, admin);
    let c = await settled(path);
    assert.equal(c.state, "bad");
    assert.match(c.message, /cart\.mdl: it is not the file the manifest names/);
    assert.equal((await post(path, { action: "approve" }, admin)).json.error, "not_checked");
    host.files.set(cart, whole);
    await post(path + "/check", {}, admin);
    c = await settled(path);
    assert.deepEqual([c.state, c.done, c.bytes], ["ok", 3, 300 + 204 + 3000016]);

    const z = Buffer.from(await (await fetch(t.base + "/api/mods/" + path + "/files", { headers: { cookie: admin } })).arrayBuffer());
    let at = z.readUInt32LE(z.length - 6);
    const got = {};
    for (let i = z.readUInt16LE(z.length - 12); i > 0; i--) {
      assert.equal(z.readUInt32LE(at), 0x02014b50);
      const n = z.readUInt16LE(at + 28), size = z.readUInt32LE(at + 24), from = z.readUInt32LE(at + 42), name = z.toString("utf8", at + 46, at + 46 + n);
      assert.equal(z.readUInt32LE(from), 0x04034b50);
      const start = from + 30 + z.readUInt16LE(from + 26);
      got[name] = z.subarray(start, start + size);
      assert.equal(crc(got[name]), z.readUInt32LE(at + 16));
      at += 46 + n;
    }
    assert.equal(at, z.length - 22);
    assert.deepEqual(got, Object.fromEntries(Object.entries(FILES).map(([p, b]) => ["mod-" + id + "-1/" + p, b])));

    assert.equal((await post(path, { action: "approve" }, author)).status, 403);
    assert.equal((await get("list", author)).json.mods.length, 0);
    assert.equal((await post(path, { action: "approve" }, admin)).status, 200);
    assert.equal((await post(path, { action: "approve" }, admin)).status, 409);
    assert.equal((await get("list", author)).json.mods.length, 1);
    const item = t.app.db.prepare("SELECT * FROM mods_items WHERE id = ?").get(id), pub = publicOf(crypto.createPrivateKey(fs.readFileSync(ownKey())));
    assert.ok(verify(item.author_text, item.author_text.split("sig ")[0], pub));
  });

  test("after that its author's update goes out by itself, and its author takes it down", async () => {
    host.release("night", { ...FILES, "maps/night.bsp": bsp(4) }, { key: authorKey, version: "1.1" });
    assert.deepEqual((await post("mod/" + id + "/release", { owns: true }, author)).json.state, "out");
    assert.equal((await post("mod/" + id + "/takedown", { sure: true }, author)).status, 200);
    assert.match((await get("removed")).text, new RegExp("gone " + id + " "));
  });
});

describe("the site's own stamps", () => {
  test("made when they are missing, kept over a restart, made again when one is lost", () => {
    const dataDir = fs.mkdtempSync(path.join(HERE, "..", ".mods-test-")), log = { info() {}, error(what, o) { throw new Error(what + " " + o.error); } };
    try {
      const open = () => openKeys({ settings: {}, dataDir, log }), a = open(), b = open();
      assert.ok(a.signer && a.list);
      assert.deepEqual([b.approval.id, b.list.id], [a.approval.id, a.list.id]);
      fs.rmSync(path.join(dataDir, "list-key.txt"));
      const n = open();
      assert.ok(n.signer && n.list && n.list.id !== a.list.id);
      assert.ok(readListKey(n.list.signed, n.approval));
    } finally { fs.rmSync(dataDir, { recursive: true, force: true }); }
  });
});
