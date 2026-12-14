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
