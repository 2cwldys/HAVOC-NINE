// Players tagged to a leader follow him into his own game (modules/presence/arpfollow.js).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call, report, player, pidOf, clientIdFor, listen, A, DEV1 } from "./arp-helpers.js";

const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16), Morpheus: "44".repeat(16) };
const HIVE = "h9_tsrp_hive", ADV = "adv_mars";
const NEO = "198.51.100.1:27015"; // his own PC

describe("tagged players follow their leader into his own game", () => {
  let t;
  const open = new Set(); // the games the relay carries
  const joins = [];
  let silent = 0;
  const peers = {
    set() {}, aliasOf: () => null, closeServer: (s) => open.delete(s), carries: (s) => open.has(s), silent: (s) => (open.has(s) ? silent : null),
    openServer(server, account) { open.add(server); return { udp: "relay.test:27248", flow: 7, key: "ab".repeat(32), alias: "240.72.57.1:2000", account }; },
    joinServer(server, account) { joins.push([server, account.name]); return { udp: "relay.test:27248", flow: 9, key: "cd".repeat(32), server: "240.72.57.1:2000" }; },
  };
  const tokens = new Map();
  const who = {};
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const on = (server, map, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])), { map });
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
  const release = (name, server) => call(t, "arp/release", server, { id: id(name, server), slot: 1 });
  const follow = (followers, more = {}) => call(t, "arp/follow", A, { id: id("Neo", A), slot: 1, followers, ...more });
  // a follower's own game asks, its answer as words
  const ask = async (name) => {
    const r = await request(t.base, "POST", "/api/presence/arp/my/follow", { body: "{}", origin: null, headers: { authorization: "Bearer " + (tokens.get(name) || "x".repeat(43)), "content-type": "application/json" } });
    assert.equal(r.status, 200, r.text);
    return [...r.text.trim().matchAll(/"([^"]*)"/g)].map((m) => m[1]);
  };
  const refused = (r, status, error) => {
    assert.equal(r.status, status, r.text);
    assert.equal(r.json.error, error);
  };

  before(async () => {
    t = await app({}, { peers, byLinkToken: (token) => { const n = [...tokens].find(([, v]) => v === token); return n ? t.app.accounts.getByUsername(n[0]) : null; } });
    for (const n of Object.keys(DEV)) {
      await signup(t.base, n);
      tokens.set(n, n.padEnd(43, "_"));
    }
    listen(t, NEO, "Neo");
    await on(A, HIVE, "Neo", "Trinity", "Smith", "Morpheus");
    for (const n of Object.keys(DEV)) {
      assert.equal((await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" })).status, 200);
      who[n] = (await claim(n, A)).json.member;
    }
  });
  after(async () => {
    await t.close();
  });

  test("the server he leaves says who follows: players it has in play, of other accounts", async () => {
    for (const bad of [[], "c1", ["1"], ["c0"], [who.Trinity, who.Smith, who.Morpheus, "c4", "c5", "c6", "c7", "c8"]]) refused(await follow(bad), 400, "bad_request");
    await release("Morpheus", A);
    // himself, a character nobody has, and one this server does not hold are left out
    const r = await follow([who.Trinity, who.Smith, who.Smith, who.Neo, "c999999", who.Morpheus]);
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json, { ok: true, followers: 2, leader: "a" + t.app.accounts.getByUsername("Neo").id });
  });

  test("they wait while his game is not up, and nobody else is let in", async () => {
    assert.deepEqual(await ask("Trinity"), ["H9JOIN", "1", "wait", "5", "Waiting for Neo's game"]);
    assert.deepEqual(await ask("Morpheus"), ["H9JOIN", "1", "no", "Your leader's game is not open to you now."]);
    assert.deepEqual(await ask("Neo"), ["H9JOIN", "1", "no", "Your leader's game is not open to you now."]);
    assert.deepEqual(await ask("Nobody"), ["H9LINK", "1", "no"]);
  });

  test("his own game: it is told to keep the relay open, and they come in through it as the characters they played", async () => {
    await release("Neo", A);
    // a server that does not hold the leader's character says nothing about who follows him
    refused(await follow([who.Trinity]), 409, "not_leased");
    await on(NEO, ADV, "Neo");
    const c = await claim("Neo", NEO);
    assert.equal(c.status, 200, c.text);
    assert.ok(c.json.follow > 290 && c.json.follow <= 300, String(c.json.follow));
    assert.ok((await call(t, "arp/renew", NEO)).json.follows > 290);
    assert.equal((await call(t, "arp/renew", A)).json.follows, undefined);
    // up, and the relay not open yet
    assert.deepEqual(await ask("Trinity"), ["H9JOIN", "1", "wait", "5", "Waiting for Neo's game to let you in"]);
    assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), slot: 1 })).status, 200);
    silent = 60;
    assert.deepEqual(await ask("Trinity"), ["H9JOIN", "1", "wait", "5", "Neo's game does not answer"]);
    silent = 0;
    assert.deepEqual(await ask("Trinity"), ["H9JOIN", "1", "relay", "relay.test:27248", "9", "cd".repeat(32), "240.72.57.1:2000", "Neo"]);
    assert.deepEqual(joins.pop(), [NEO, "Trinity"]);
    // a password he set for his game himself, a short one too: she gets it with the way in
    assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), slot: 1, password: "abc12" })).status, 200);
    assert.equal((await ask("Trinity")).at(-1), "abc12");
    assert.deepEqual(joins.pop(), [NEO, "Trinity"]);
    // in his game she comes as the character she played
    await release("Trinity", A);
    await on(NEO, ADV, "Neo", "Trinity");
    assert.equal((await call(t, "arp/characters", NEO, { id: id("Trinity", NEO) })).json.aboard, 1);
    assert.equal((await claim("Trinity", NEO)).status, 200);
    // her follow is over; Smith is still expected
    assert.deepEqual((await ask("Trinity"))[2], "no");
    assert.ok((await call(t, "arp/renew", NEO)).json.follows > 0);
  });

  test("a follow lasts five minutes", async () => {
    t.advance(301);
    assert.deepEqual((await ask("Smith"))[2], "no");
    assert.equal((await call(t, "arp/renew", NEO)).json.follows, undefined);
    assert.equal((await claim("Neo", NEO)).json.follow, undefined);
  });
});

describe("a browser player follows their leader into the leader's own game", () => {
  let t, open = true, game = { ok: true, pass: "P1", name: "Neo's game" }, wait = 0;
  const minted = [], gone = [], pardoned = [], inWeb = new Set(), mayBack = new Set(), out = new Map();
  const friends = {
    isOpen: () => open, tooMany: () => wait, gameOf: (server) => (server === NEO ? game : { ok: false, error: "away" }),
    mint: (o) => { minted.push(o); return { ticket: "T".repeat(43), seconds: 30 }; },
    gone: (server, flow, how) => { gone.push([server, flow, how.why, how.minutes]); return server === NEO && flow === 0xa1b2c3d4 ? acc("Trinity") : null; }, has: (server, id) => inWeb.has(server + " " + id),
    back: (server, id) => mayBack.has(server + " " + id), barred: (server, id) => out.get(id) || "", pardon: (host, guest) => pardoned.push([host, guest]),
    staff: (a) => a.role !== "user",
  };
  const relayed = [];
  const peers = {
    set() {}, aliasOf: () => null, closeServer() {}, carries: (s) => s === NEO, silent: () => 0,
    openServer(server, account, more) { relayed.push(more); return { udp: "relay.test:27248", flow: 7, key: "ab".repeat(32), alias: "240.72.57.1:2000" }; },
    joinServer() { throw new Error("a browser player gets no relay words"); },
  };
  const who = {}, cookie = {};
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const acc = (name) => t.app.accounts.getByUsername(name).id;
  const on = (server, map, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])), { map });
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
  const release = (name, server) => call(t, "arp/release", server, { id: id(name, server), slot: 1 });
  const ask = async (name, more = {}) => request(t.base, "POST", "/api/presence/arp/my/follow-web", { body: {}, cookie: cookie[name], ...more });
  const says = async (name) => { const r = await ask(name); assert.equal(r.status, 200, r.text); return r.json; };

  before(async () => {
    t = await app({}, { peers, friends });
    for (const n of Object.keys(DEV)) cookie[n] = await signup(t.base, n);
    listen(t, NEO, "Neo");
    await on(A, HIVE, "Neo", "Trinity", "Smith", "Morpheus");
    for (const n of Object.keys(DEV)) {
      assert.equal((await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" })).status, 200);
      who[n] = (await claim(n, A)).json.member;
    }
  });
  after(async () => { await t.close(); });

  test("without a login, or from another site, there is no answer", async () => {
    assert.equal((await ask("Trinity", { cookie: undefined })).status, 401);
    assert.equal((await ask("Trinity", { origin: "https://evil.example" })).status, 403);
    assert.equal((await ask("Trinity", { origin: null })).status, 403);
    assert.equal(minted.length, 0);
  });

  test("who the leader did not name gets no ticket; who is named waits for the leader's game", async () => {
    assert.equal((await says("Trinity")).state, "no");
    assert.equal((await call(t, "arp/follow", A, { id: id("Neo", A), slot: 1, followers: [who.Trinity] })).status, 200);
    assert.deepEqual(await says("Trinity"), { state: "wait", seconds: 5, why: "Waiting for Neo's game" });
    assert.deepEqual(pardoned, [[acc("Neo"), acc("Trinity")]], "named again: a kick before is forgiven, the leader's own and no other");
    t.app.accounts.setRole(acc("Trinity"), "moderator");
    const staff = await says("Trinity");
    t.app.accounts.setRole(acc("Trinity"), "user");
    assert.equal(staff.state, "no");
    assert.match(staff.why, /downloaded game/);
    for (const n of ["Smith", "Morpheus", "Neo"]) assert.equal((await says(n)).state, "no", n);
    assert.equal(minted.length, 0);
  });

  test("the leader's game says whether it takes browser players; one that says nothing takes none", async () => {
    await release("Neo", A);
    await on(NEO, ADV, "Neo");
    assert.equal((await claim("Neo", NEO)).status, 200);
    const relay = (more) => call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), slot: 1, ...more });
    for (const [more, want] of [[{}, false], [{ web: 0 }, false], [{ web: "1" }, false], [{ web: true }, false], [{ web: 1 }, true]]) {
      assert.equal((await relay(more)).status, 200);
      assert.deepEqual(relayed.pop(), { web: want }, JSON.stringify(more));
    }
  });

  test("every reason has its words, and none names an address", async () => {
    const all = [];
    const see = async (state, re) => { const r = await says("Trinity"); all.push(JSON.stringify(r)); assert.equal(r.state, state, JSON.stringify(r)); assert.match(r.why, re); };
    game = { ok: false, error: "no-browsers" };
    await see("no", /takes no browser players/);
    game = { ok: false, error: "full" };
    await see("no", /no room/);
    game = { ok: false, error: "away" };
    await see("wait", /let you in/);
    game = { ok: false, error: "day-cap" };
    await see("no", /no traffic left/);
    out.set(acc("Trinity"), "kicked");
    await see("no", /has removed you/);
    out.set(acc("Trinity"), "banned");
    await see("no", /has banned you/);
    out.clear();
    game = { ok: true, pass: "P1", name: "Neo's game" };
    wait = 9;
    await see("wait", /Too many tries/);
    wait = 0;
    open = false;
    await see("no", /cannot follow/);
    open = true;
    assert.equal(minted.length, 0);
    for (const s of all) assert.doesNotMatch(s, /\d+\.\d+\.\d+\.\d+|relay\.test/);
  });

  test("a leader who flies a ship: no", async () => {
    assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), slot: 1, web: 1, password: "abc12" })).status, 200);
    const r = await says("Trinity");
    assert.equal(r.state, "no");
    assert.doesNotMatch(JSON.stringify(r), /abc12/);
    assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), slot: 1, web: 1 })).status, 200);
  });

  test("the named player gets a ticket for that session, their account and their login", async () => {
    assert.deepEqual(await says("Trinity"), { state: "in", ticket: "T".repeat(43), seconds: 30, name: "Neo" });
    const m = minted.pop();
    assert.equal(m.account.id, acc("Trinity"));
    assert.equal(m.pass, "P1");
    assert.ok(m.tokenHash);
    assert.equal((await says("Smith")).state, "no");
    assert.equal(minted.length, 0);
  });

  test("in the leader's game: the claim says who came by browser, from the relay and not from the player", async () => {
    await release("Trinity", A);
    await on(NEO, ADV, "Neo", "Trinity");
    inWeb.add(NEO + " " + acc("Trinity"));
    assert.equal((await claim("Trinity", NEO)).json.web, 1);
    inWeb.clear();
    assert.equal((await claim("Trinity", NEO)).json.web, undefined);
    assert.equal((await says("Trinity")).state, "no", "arrived: the follow is over");
    assert.equal(minted.length, 0);
  });

  test("lost the line: back on the same follow while the relay says so, as the same character; not after a kick", async () => {
    mayBack.add(NEO + " " + acc("Trinity"));
    assert.equal((await says("Trinity")).state, "in");
    minted.length = 0;
    const kick = (more) => call(t, "arp/web/gone", NEO, { flow: "a1b2c3d4", ...more });
    assert.equal((await kick({})).status, 200);
    assert.equal((await says("Trinity")).state, "in", "left by themselves");
    minted.length = 0;
    assert.equal((await kick({ why: "kick" })).status, 200);
    assert.equal((await says("Trinity")).state, "no");
    assert.deepEqual(gone.splice(0), [[NEO, 0xa1b2c3d4, "left", 0], [NEO, 0xa1b2c3d4, "kick", 0]]);
    mayBack.clear();
  });

  test("the game reports who is out, after they are out: only its own ways end, and only a signed game may say it", async () => {
    await on(NEO, ADV, "Neo"); // Trinity is not in game there any more
    const tell = (server, more) => call(t, "arp/web/gone", server, more);
    const r = await tell(NEO, { flow: "a1b2c3d4", why: "ban", minutes: 30 });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(gone.pop(), [NEO, 0xa1b2c3d4, "ban", 30]);
    assert.equal((await tell(NEO, { flow: "a1b2c3d4" })).status, 200);
    assert.deepEqual(gone.pop(), [NEO, 0xa1b2c3d4, "left", 0]);
    // another server: it can only end the ways into itself
    assert.equal((await tell(A, { flow: "a1b2c3d4", why: "kick" })).status, 200);
    assert.equal(gone.pop()[0], A);
    // the answer is the same for a flow that nobody has
    assert.deepEqual((await tell(NEO, { flow: "a1b2c3d4", why: "ban" })).json, { ok: true });
    assert.deepEqual((await tell(NEO, { flow: "0000ffff", why: "ban" })).json, { ok: true });
    gone.length = 0;
    // no player's id or character: anybody can carry another's id
    for (const no of [{ member: who.Trinity, why: "ban" }, { id: id("Trinity", NEO), why: "kick" }]) assert.equal((await tell(NEO, no)).status, 400);
    for (const bad of [{}, { flow: 5 }, { flow: "x" }, { flow: "A1B2C3D4" }, { flow: "a1b2c3d4", why: "bored" }, { flow: "a1b2c3d4", why: "ban", minutes: -1 }, { flow: "a1b2c3d4", why: "ban", minutes: "5" }]) assert.equal((await tell(NEO, bad)).status, 400, JSON.stringify(bad));
    const unsigned = await request(t.base, "POST", "/api/presence/arp/web/gone", { body: { v: 1, server: NEO, ts: t.sec(), nonce: "ab".repeat(8), flow: "a1b2c3d4" }, origin: null, headers: { "x-h9-server": NEO, "x-h9-signature": "0".repeat(64) } });
    assert.ok(unsigned.status === 401 || unsigned.status === 403, String(unsigned.status));
    assert.equal(gone.length, 0);
  });

  test("the way ends after five minutes", async () => {
    await release("Neo", NEO);
    await on(A, HIVE, "Neo", "Smith");
    await claim("Neo", A);
    assert.equal((await claim("Smith", A)).status, 200);
    assert.equal((await call(t, "arp/follow", A, { id: id("Neo", A), slot: 1, followers: [who.Smith] })).status, 200);
    assert.equal((await says("Smith")).state, "wait");
    t.advance(301);
    assert.equal((await says("Smith")).state, "no");
  });
});
