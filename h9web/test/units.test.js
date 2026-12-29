import { test } from "node:test";
import assert from "node:assert/strict";
import crypto from "node:crypto";
import fs from "node:fs";
import { PassThrough } from "node:stream";
import os from "node:os";
import path from "node:path";
import { checkUsername, skeleton, isReserved } from "../lib/usernames.js";
import { PasswordHasher, passwordProblem } from "../lib/passwords.js";
import { derivePlayerId, serverClientId, newUid } from "../lib/playerid.js";
import { RateLimiter, TokenBucket, takeAll, ipKey } from "../lib/ratelimit.js";
import { parseMasterQuery, buildMasterReplies, readMasterReply } from "../lib/master.js";
import { parseAddress, validateServers, parseInfoReply } from "../lib/servers.js";
import { openDatabase, migrate } from "../lib/db.js";
import { resolveConfig, loadSecrets } from "../lib/config.js";
import { createDataBox, loadDataKey } from "../lib/datakey.js";
import { serveStatic } from "../lib/static.js";
import { backupDatabase } from "../lib/db.js";
import { Router, HttpError } from "../lib/http.js";

test("usernames: length, characters, case and look-alikes", () => {
  assert.equal(checkUsername("Neo").ok, true);
  assert.equal(checkUsername("Neo").key, "neo");
  assert.equal(checkUsername("ab").ok, false);
  assert.equal(checkUsername("a".repeat(21)).ok, false);
  assert.equal(checkUsername("bad name").ok, false);
  assert.equal(checkUsername("-dash").ok, false);
  assert.equal(checkUsername("dot.").ok, false);
  assert.equal(checkUsername("a__b").ok, false);
  assert.equal(checkUsername("12345").ok, false);
  assert.equal(checkUsername("caf" + String.fromCharCode(0xe9)).ok, false);
  assert.equal(skeleton("N_e0"), skeleton("neo"));
  assert.equal(skeleton("Bi11"), skeleton("bill"));
});

test("usernames: staff and project names are reserved", () => {
  for (const n of ["admin", "Admin", "4dm1n", "SiteAdmin", "x_admin_x", "Moderator", "M0d3rat0r", "MSR", "msr_bot", "H9", "h9_official",
    "Havoc9", "HAVOC_9", "HavocNine", "root", "System", "Staff", "Official_Rep", "mod"]) {
    assert.equal(isReserved(n), true, n + " should be reserved");
    assert.equal(checkUsername(n).ok, false, n + " should be refused");
  }
  for (const n of ["Neo", "Havoc_Kid", "modern", "Trinity", "Cypher99"]) assert.equal(checkUsername(n).ok, true, n + " should be allowed");
});

test("passwords: length rule only, no composition rules", () => {
  assert.equal(passwordProblem("short", "neo"), "Use at least 10 characters.");
  assert.equal(passwordProblem("all lowercase words here", "neo"), null);
  assert.equal(passwordProblem("aaaaaaaaaaaa", "neo") !== null, true);
  assert.equal(passwordProblem("1234567890", "neo") !== null, true);
  assert.equal(passwordProblem("trinity1999", "trinity") !== null, true);
  assert.equal(passwordProblem("x".repeat(257) + "y", "neo") !== null, true);
});

test("passwords: scrypt hash, constant-time verify, rehash on new cost", async () => {
  const pepper = crypto.randomBytes(32);
  const h = new PasswordHasher({ pepper, ln: 10, r: 8, p: 1 });
  const stored = await h.hash("correct horse battery staple");
  assert.match(stored, /^\$scrypt\$ln=10,r=8,p=1,k=2\$[A-Za-z0-9+/=]+\$[A-Za-z0-9+/=]+$/);
  assert.notEqual(stored, await h.hash("correct horse battery staple"), "salted: two hashes differ");
  assert.deepEqual(await h.verify("correct horse battery staple", stored), { ok: true, needsRehash: false });
  assert.equal((await h.verify("correct horse battery stapl", stored)).ok, false);
  // the pepper matters: another pepper never matches
  const other = new PasswordHasher({ pepper: crypto.randomBytes(32), ln: 10, r: 8, p: 1 });
  assert.equal((await other.verify("correct horse battery staple", stored)).ok, false);
  const stronger = new PasswordHasher({ pepper, ln: 11, r: 8, p: 1 });
  assert.deepEqual(await stronger.verify("correct horse battery staple", stored), { ok: true, needsRehash: true });
  assert.equal((await h.verify("x", "garbage")).ok, false);
  assert.equal(PasswordHasher.parse("$scrypt$ln=30,r=8,p=1,k=2$AAAAAAAAAAAAAAAAAAAAAA==$" + "A".repeat(43) + "="), null, "absurd cost refused");
});

test("passwords: a hash of the older order (k=1, made by build 1.74's code) still opens the account and asks to be redone", async () => {
  const old = "$scrypt$ln=10,r=8,p=1,k=1$OeifPnwW+hJ9T1BBP4b1GQ==$oPWwrMmn4KKb5zjDdun0OdQzY02Iz+K8BGXF1g7luM4=";
  const h = new PasswordHasher({ pepper: Buffer.alloc(32, 9), ln: 10, r: 8, p: 1 });
  assert.deepEqual(await h.verify("correct horse battery staple", old), { ok: true, needsRehash: true });
  assert.equal((await h.verify("correct horse battery stapl", old)).ok, false);
  assert.equal((await new PasswordHasher({ pepper: Buffer.alloc(32, 8), ln: 10, r: 8, p: 1 }).verify("correct horse battery staple", old)).ok, false, "the pepper matters there too");
  const redone = await h.hash("correct horse battery staple");
  assert.match(redone, /,k=2\$/);
  assert.deepEqual(await h.verify("correct horse battery staple", redone), { ok: true, needsRehash: false });
});

test("player id: stable per account, 32 hex, and the engine's h9_clientid", () => {
  const key = Buffer.alloc(32, 7);
  const uid = "00112233445566778899aabbccddeeff";
  const id = derivePlayerId(key, uid);
  assert.match(id, /^[0-9a-f]{32}$/);
  assert.equal(derivePlayerId(key, uid), id);
  assert.notEqual(derivePlayerId(Buffer.alloc(32, 8), uid), id);
  assert.notEqual(derivePlayerId(key, newUid()), id);
  // ID_GetMD5ForAddressEx: MD5(raw id text + 4 IPv4 bytes), lowercase hex
  const expected = crypto.createHash("md5").update(Buffer.concat([Buffer.from(id, "ascii"), Buffer.from([203, 0, 113, 10])])).digest("hex");
  assert.equal(serverClientId(id, Buffer.from([203, 0, 113, 10])), expected);
  assert.notEqual(serverClientId(id, Buffer.from([203, 0, 113, 11])), expected);
});

test("rate limiter: window, block and doubling backoff", () => {
  let now = 0;
  const l = new RateLimiter({ max: 3, windowSeconds: 60, blockSeconds: 10, maxBlockSeconds: 25, now: () => now });
  assert.equal(l.hit("k").ok, true);
  assert.equal(l.hit("k").ok, true);
  assert.equal(l.hit("k").ok, true);
  const b1 = l.hit("k");
  assert.deepEqual(b1, { ok: false, retryAfter: 10 });
  assert.equal(l.check("k").ok, false);
  assert.equal(l.hit("other").ok, true, "keys are separate");
  now += 10001;
  for (let i = 0; i < 3; i++) assert.equal(l.hit("k").ok, true);
  assert.deepEqual(l.hit("k"), { ok: false, retryAfter: 20 }, "second block doubles");
  now += 20001;
  for (let i = 0; i < 3; i++) l.hit("k");
  assert.deepEqual(l.hit("k"), { ok: false, retryAfter: 25 }, "capped at maxBlockSeconds");
});

test("token buckets and ipKey", () => {
  let now = 0;
  const a = new TokenBucket(10, 5, () => now);
  const b = new TokenBucket(10, 2, () => now);
  assert.equal(takeAll([[a, 1], [b, 1]]), true);
  assert.equal(takeAll([[a, 1], [b, 1]]), true);
  assert.equal(takeAll([[a, 1], [b, 1]]), false, "b is empty");
  assert.equal(a.tokens, 3, "a kept its tokens when b was short");
  now += 100;
  assert.equal(takeAll([[a, 1], [b, 1]]), true);
  assert.equal(ipKey("203.0.113.9"), "203.0.113.9");
  assert.equal(ipKey("2001:db8:1:2:3:4:5:6"), "2001:db8:1:2::/64");
  assert.equal(ipKey("2001:db8::1"), "2001:db8:0:0::/64");
});

// The query exactly as NET_BuildMasterServerScanRequest makes it.
function engineQuery(info) {
  return Buffer.concat([Buffer.from([0x31, 0xff]), Buffer.from("0.0.0.0:0\0", "latin1"), Buffer.from(info + "\0", "latin1")]);
}

test("master: parses the engine's query, both forms", () => {
  const fwgs = parseMasterQuery(engineQuery("\\gamedir\\ts\\clver\\0.21\\nat\\0\\commit\\abc\\branch\\h9\\os\\emscripten\\arch\\wasm32\\buildnum\\1\\key\\1"));
  assert.equal(fwgs.fwgs, true);
  assert.equal(fwgs.seed, "0.0.0.0:0");
  assert.equal(fwgs.info.get("gamedir"), "ts");
  assert.equal(fwgs.info.get("key"), "1");
  const gs = parseMasterQuery(engineQuery("\\gamedir\\ts"));
  assert.equal(gs.fwgs, false);
  assert.equal(parseMasterQuery(Buffer.from("\xff\xff\xff\xffinfo 49", "latin1")), null);
});

test("master: replies read back the way CL_ServerList reads them", () => {
  const servers = [parseAddress("203.0.113.10:27015"), parseAddress("198.51.100.7:27016")];
  const [fw] = buildMasterReplies(servers, { fwgs: true, key: 1 });
  assert.deepEqual([...fw.subarray(0, 12)], [0xff, 0xff, 0xff, 0xff, 0x66, 0x0a, 0x7f, 1, 0, 0, 0, 0]);
  assert.deepEqual(readMasterReply(fw, { fwgs: true }), ["203.0.113.10:27015", "198.51.100.7:27016"]);
  const [gs] = buildMasterReplies(servers, { fwgs: false });
  assert.deepEqual(readMasterReply(gs, { fwgs: false }), ["203.0.113.10:27015", "198.51.100.7:27016"]);
  const empty = buildMasterReplies([], { fwgs: true });
  assert.equal(empty.length, 1);
  assert.deepEqual(readMasterReply(empty[0], { fwgs: true }), []);
  const many = Array.from({ length: 450 }, (_, i) => parseAddress("10.0." + (i >> 8) + "." + (i & 255) + ":27015"));
  const pages = buildMasterReplies(many, { fwgs: true });
  assert.equal(pages.length, 3);
  assert.ok(pages.every((p) => p.length <= 1400));
  assert.equal(pages.flatMap((p) => readMasterReply(p, { fwgs: true })).length, 450);
});

test("servers.json: validation", () => {
  const master = parseAddress("192.0.2.1:27010");
  const { entries, problems } = validateServers({ servers: [
    { name: "A", address: "203.0.113.10:27015" },
    { name: "B", address: "203.0.113.11:27015", target: "127.0.0.1:27015", listed: false },
    { name: "dup", address: "203.0.113.10:27015" },
    { name: "bad", address: "example.org:27015" },
    { name: "multicast", address: "239.1.1.1:27015" },
    { name: "master", address: "192.0.2.1:27010" },
    { name: "port", address: "203.0.113.12:0" },
  ] }, { master });
  assert.equal(entries.length, 2);
  assert.equal(problems.length, 5);
  assert.equal(entries[1].target.key, "127.0.0.1:27015");
  assert.equal(entries[1].listed, false);
  assert.equal(entries[0].gamedir, "ts");
});

test("A2S_INFO replies: Xash (Source layout) and challenge", () => {
  const parts = [Buffer.from([0xff, 0xff, 0xff, 0xff, 0x49, 49])];
  for (const t of ["HAVOC 9", "h9_te_neuropolis", "ts", "Siege 2/5"]) parts.push(Buffer.from(t + "\0"));
  parts.push(Buffer.from([0, 0, 7, 16, 3, 0x64, 0x6c, 0, 0]), Buffer.from("0.21\0"));
  assert.deepEqual(parseInfoReply(Buffer.concat(parts)), { kind: "ip", name: "HAVOC 9", map: "h9_te_neuropolis", folder: "ts", mode: "Siege 2/5", players: 7, max: 16, bots: 3 });
  assert.deepEqual([...parseInfoReply(Buffer.from([0xff, 0xff, 0xff, 0xff, 0x41, 1, 2, 3, 4])).challenge], [1, 2, 3, 4]);
  assert.equal(parseInfoReply(Buffer.from("junk")), null);
});

test("migrations: versioned per module, transactional, backup first, no downgrade", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "h9web-mig-"));
  const db = openDatabase(path.join(dir, "t.db"));
  try {
    const backups = path.join(dir, "backups");
    const v1 = [{ version: 1, description: "one", up: (d) => d.exec("CREATE TABLE notes_a (x INTEGER)") }];
    assert.deepEqual(migrate(db, "notes", v1, { backupDir: backups }), [1]);
    assert.deepEqual(migrate(db, "notes", v1, { backupDir: backups }), [], "ran once only");
    assert.equal(fs.existsSync(backups), false, "no backup of a database with no tables");
    const broken = [...v1, { version: 2, up: (d) => { d.exec("CREATE TABLE notes_b (x INTEGER)"); throw new Error("half done"); } }];
    assert.throws(() => migrate(db, "notes", broken, { backupDir: backups }), /half done/);
    assert.equal(db.prepare("SELECT count(*) AS n FROM sqlite_master WHERE name = 'notes_b'").get().n, 0, "rolled back");
    assert.equal(fs.readdirSync(backups).length, 1, "a copy was made before migrating");
    const v2 = [...v1, { version: 2, up: (d) => d.exec("CREATE TABLE notes_b (x INTEGER)") }];
    assert.deepEqual(migrate(db, "notes", v2, { backupDir: backups }), [2]);
    assert.throws(() => migrate(db, "notes", v1, {}), /newer/);
    assert.throws(() => migrate(db, "notes", [{ version: 2, up() {} }], {}), /1, 2, 3/);
  } finally {
    db.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("secrets: made once with 0600, never remade, refused when damaged", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "h9web-sec-"));
  try {
    assert.throws(() => loadSecrets(dir, { create: false }), /does not exist/);
    const a = loadSecrets(dir, { create: true });
    assert.equal(a.playerIdKey.length, 32);
    const b = loadSecrets(dir, { create: true });
    assert.deepEqual(a.playerIdKey, b.playerIdKey, "the same secrets on the next start");
    if (process.platform !== "win32") assert.equal(fs.statSync(path.join(dir, "secrets.json")).mode & 0o777, 0o600);
    fs.writeFileSync(path.join(dir, "secrets.json"), "{\"playerIdKey\":\"short\"}");
    assert.throws(() => loadSecrets(dir, { create: true }), /Restore it/);
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("config: the data folder may not be inside a served folder", () => {
  assert.throws(() => resolveConfig({ dataDir: "/srv/site/data", devStatic: { "/": "/srv/site" } }, "/"), /inside the served folder/);
  assert.throws(() => resolveConfig({ password: { minLength: 8 } }), /below 10/);
  assert.throws(() => resolveConfig({ relay: { maxDatagram: 1000 } }), /1500/);
});

test("data key: sealed values open only with their key and for their purpose; the index is keyed", () => {
  const box = createDataBox(crypto.randomBytes(32));
  const sealed = box.seal("123456789012345678", "discord.user");
  assert.match(sealed, /^h9e1\.[0-9a-f]{8}\.[A-Za-z0-9_-]{16}\.[A-Za-z0-9_-]+$/);
  assert.equal(box.keyIdOf(sealed), box.keyId);
  assert.ok(!sealed.includes("123456789012345678"));
  assert.equal(box.open(sealed, "discord.user"), "123456789012345678");
  assert.notEqual(box.seal("123456789012345678", "discord.user"), sealed, "a fresh nonce every time");
  assert.equal(box.open(box.seal("", "discord.name"), "discord.name"), "", "empty text");
  assert.equal(box.open(box.seal("N\u00e9o \u2603", "discord.name"), "discord.name"), "N\u00e9o \u2603", "any text");
  const code = (fn) => { try { fn(); return "opened"; } catch (e) { return e.code || e.message; } };
  assert.equal(code(() => box.open(sealed, "discord.name")), "damaged", "another purpose");
  const p = sealed.split(".");
  const body = Buffer.from(p[3], "base64url");
  body[0] ^= 1;
  assert.equal(code(() => box.open([p[0], p[1], p[2], body.toString("base64url")].join("."), "discord.user")), "damaged", "a changed byte");
  assert.equal(code(() => box.open([p[0], p[1], Buffer.alloc(12).toString("base64url"), p[3]].join("."), "discord.user")), "damaged", "another nonce");
  const other = createDataBox(crypto.randomBytes(32));
  assert.notEqual(other.keyId, box.keyId);
  assert.equal(code(() => other.open(sealed, "discord.user")), "other_key", "another key");
  assert.equal(code(() => box.open("123456789012345678", "discord.user")), "not_sealed");
  assert.equal(code(() => box.open(null, "discord.user")), "not_sealed");
  assert.throws(() => box.seal("x", "Bad Purpose"), /bad purpose/);
  assert.equal(box.index("42", "discord.user"), box.index("42", "discord.user"), "the index is stable");
  assert.match(box.index("42", "discord.user"), /^[0-9a-f]{64}$/);
  assert.notEqual(box.index("42", "discord.user"), box.index("42", "discord.name"), "per purpose");
  assert.notEqual(box.index("42", "discord.user"), other.index("42", "discord.user"), "per key");
  assert.notEqual(box.index("42", "discord.user"), crypto.createHash("sha256").update("42").digest("hex"));
  assert.throws(() => createDataBox(Buffer.alloc(16)), /32-byte/);
});

test("data key file: made once with mode 0600, never replaced, a damaged one stops the start", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "h9web-datakey-"));
  try {
    const file = path.join(dir, "sub", "data.key");
    assert.throws(() => loadDataKey(file), /does not exist/, "only the service makes it");
    const logs = [];
    const log = { warn: (event, fields) => logs.push(event + " " + JSON.stringify(fields)) };
    const key = loadDataKey(file, { create: true, log });
    assert.equal(key.length, 32);
    assert.ok(logs.some((l) => l.startsWith("datakey.created")), "the log says to back it up");
    if (process.platform !== "win32") {
      assert.equal(fs.statSync(file).mode & 0o777, 0o600);
      assert.equal(fs.statSync(path.dirname(file)).mode & 0o777, 0o700);
    }
    assert.ok(loadDataKey(file, { create: true }).equals(key), "the same key at every start");
    assert.ok(!JSON.stringify(logs).includes(key.toString("base64")), "the key is never logged");
    fs.writeFileSync(file, "not a key\n");
    assert.throws(() => loadDataKey(file, { create: true }), /Restore it from the backup/);
    assert.equal(fs.readFileSync(file, "utf8"), "not a key\n", "a damaged file is never replaced");
    // the configured place, apart from the data folder; never inside a served folder
    const c = resolveConfig({ dataDir: "/var/lib/h9web", dataKeyFile: "/etc/h9web/data.key" }, "/");
    assert.equal(c.dataKeyFile, path.resolve("/etc/h9web/data.key"));
    assert.equal(resolveConfig({ dataDir: "/var/lib/h9web" }, "/").dataKeyFile, path.join(path.resolve("/var/lib/h9web"), "data.key"));
    assert.throws(() => resolveConfig({ dataDir: "/var/lib/h9web", dataKeyFile: "/srv/site/k/data.key", devStatic: { "/": "/srv/site" } }, "/"), /dataKeyFile is inside the served folder/);
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("static (the local site only): no dot files, backups, or paths Windows reads as other files", async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "h9web-static-"));
  try {
    const root = path.join(dir, "site");
    fs.mkdirSync(path.join(root, ".git"), { recursive: true });
    fs.writeFileSync(path.join(root, ".git", "config"), "secret");
    fs.writeFileSync(path.join(root, "index.html"), "<p>hi</p>");
    fs.writeFileSync(path.join(root, "page.zip"), "zip");
    fs.writeFileSync(path.join(root, "notes.txt.bak_x"), "old");
    fs.writeFileSync(path.join(dir, "outside.txt"), "outside");
    const get = (url) => new Promise((resolve) => {
      const res = new PassThrough();
      let status = 0;
      const chunks = [];
      res.writeHead = (s) => { status = s; };
      res.on("data", (c) => chunks.push(c));
      res.on("end", () => resolve({ status, text: Buffer.concat(chunks).toString() }));
      if (!serveStatic({ method: "GET", url }, res, { "/": root })) resolve({ status: 0, text: "" });
    });
    assert.deepEqual(await get("/index.html"), { status: 200, text: "<p>hi</p>" });
    for (const url of ["/.git/config", "/%2egit/config", "/x%5c..%5c.git%5cconfig", "/page.zip", "/page.zip.", "/index.html%20",
      "/index.html%3a%3a%24DATA", "/GIT~1/config", "/..%2foutside.txt", "/notes.txt.bak_x", "/notes.txt.bak_x%20"]) {
      const r = await get(url);
      assert.equal(r.status, 404, url);
      assert.ok(!/secret|outside|zip|old/.test(r.text), url);
    }
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("database files: the database and its backups are for the service's user only (0600)", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "h9web-dbmode-"));
  const old = process.umask(0o022);
  try {
    const db = openDatabase(path.join(dir, "data", "h9web.db"));
    db.exec("CREATE TABLE t (x INTEGER); INSERT INTO t VALUES (1)");
    const copy = backupDatabase(db, path.join(dir, "data", "backups", "copy.db"));
    db.close();
    if (process.platform !== "win32") {
      for (const f of [path.join(dir, "data", "h9web.db"), copy]) assert.equal(fs.statSync(f).mode & 0o777, 0o600, f);
      for (const d of [path.join(dir, "data"), path.join(dir, "data", "backups")]) assert.equal(fs.statSync(d).mode & 0o777, 0o700, d);
    } else {
      assert.ok(fs.existsSync(copy), "Windows has no Unix modes; the copy is made");
    }
  } finally {
    process.umask(old);
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("router: \"not now\" is in the log once a minute, a plain refusal is not", async () => {
  const told = [], router = new Router({ log: { warn: (event, o) => told.push([event, o]), error: () => {} } });
  router.add("GET", "/api/x/busy", () => { throw new HttpError(503, "busy", "Later."); });
  router.add("GET", "/api/x/no", () => { throw new HttpError(403, "no", "No."); });
  const ask = async (url) => {
    const res = { headersSent: false, setHeader() {}, getHeader() {}, writeHead(s) { this.status = s; this.headersSent = true; }, end() {} };
    await router.handle({ method: "GET", url, headers: {}, socket: { remoteAddress: "127.0.0.1" }, on() {}, resume() {} }, res);
    return res.status;
  };
  assert.deepEqual([await ask("/api/x/busy?who=me"), await ask("/api/x/busy"), await ask("/api/x/no")], [503, 503, 403]);
  assert.deepEqual(told, [["http.not_now", { route: "GET /api/x/busy", status: 503, code: "busy" }]]);
});
