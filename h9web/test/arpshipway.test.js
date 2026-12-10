// A ship in open space keeps where it waits or is going (arpships.js, the field way), and a ship's own game has a password that
// only those let in through the relay get (arpspace.js, arpfollow.js).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, listen, A, B, DEV1 } from "./arp-helpers.js";

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16) };
const HIVE = "h9_tsrp_hive", SPACE = "h9_tsrp_space";
const NEO = "198.51.100.1:27015"; // his own PC
const ADV = "198.51.100.9:27015"; // an adventure server Join random found
const KIND = { bsp: "maps/ships/cargoship.bsp", class: 2, size: [1968, 1056, 706] };
const PW = "Abcdef0123456789";

describe("a ship in open space: where it waits or goes, and the password of its game", () => {
  let t;
  let sh;
  const open = new Set(); // the games the relay carries
  const peers = {
    set() {}, aliasOf: () => null, closeServer: (s) => open.delete(s), carries: (s) => open.has(s), silent: (s) => (open.has(s) ? 0 : null),
    openServer(server, account) { open.add(server); return { udp: "relay.test:27248", flow: 7, key: "ab".repeat(32), alias: "240.72.57.1:2000", account }; },
    joinServer() { return { udp: "relay.test:27248", flow: 9, key: "cd".repeat(32), server: "240.72.57.1:2000" }; },
  };
  const tokens = new Map();
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const on = (server, map, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])), { map });
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1, space: true });
  const release = (name, server) => call(t, "arp/release", server, { id: id(name, server), slot: 1 });
  const as = (name, server, route, more = {}) => call(t, route, server, { id: id(name, server), slot: 1, ship: sh.id, ...more });
  const row = () => t.app.db.prepare("SELECT * FROM arp_ships WHERE id = ?").get(sh.id);
  const here = async (server) => (await call(t, "arp/ships/here", server, {})).json.ships.find((x) => x.id === sh.id);
  const save = (server, v, more) => call(t, "arp/commit", server, { ships: [{ ...v, ...more }] });
  const who = {};
  const game = async (name, route, body = {}) => {
    const r = await request(t.base, "POST", "/api/presence/arp/my/" + route, { body: JSON.stringify(body), origin: null, headers: { authorization: "Bearer " + tokens.get(name), "content-type": "application/json" } });
    assert.equal(r.status, 200, r.text);
    return r.text.trim().split("\n").map((l) => [...l.matchAll(/"([^"]*)"/g)].map((m) => m[1]));
  };
  const join = async (name) => (await game(name, "join", { ship: sh.id, slot: 1 }))[0].slice(2);

  before(async () => {
    t = await app({}, { peers, byLinkToken: (token) => { const n = [...tokens].find(([, v]) => v === token); return n ? t.app.accounts.getByUsername(n[0]) : null; } });
    for (const n of Object.keys(DEV)) {
      await signup(t.base, n);
      tokens.set(n, n.padEnd(43, "_"));
    }
    listen(t, NEO, "Neo");
    await on(A, HIVE, "Neo", "Trinity", "Smith");
    await on(B, HIVE);
    for (const n of Object.keys(DEV)) {
      assert.equal((await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" })).status, 200);
      who[n] = (await claim(n, A)).json.member;
    }
    for (const s of [A, B]) assert.equal((await call(t, "arp/ships/port", s, { map: HIVE, kinds: [KIND.bsp], bays: [[1, 0, 2800, 1400, 1000]] })).status, 200);
    const num = (await call(t, "arp/ships/numbers", A)).json;
    const r = await call(t, "arp/commit", A, { ships: [{ id: num.ships[0], rev: 0, kind: "Cargo Ship", name: "Neb", owner: who.Neo, ownerName: "Neo One", deed: num.deeds[0], state: 1, map: HIVE, bay: 1,
      fuel: 50, due: 0, price: 500000, empty: 0, guns: "", crew: [[who.Trinity, "Trinity One", 1]], cargo: [] }] });
    assert.equal(r.status, 200, r.text);
    sh = r.json.ships[0];
  });
  after(async () => {
    await t.close();
  });

  test("at a port a ship has no way, and a departure forgets one", async () => {
    // a ship docked at a port waits over nothing: what a server sends is not kept
    const r = await save(A, await here(A), { way: { over: 2, to: ADV, name: "Adventure" } });
    assert.equal(r.status, 200, r.text);
    assert.equal(row().way, null);
    t.app.db.prepare("UPDATE arp_ships SET way = ? WHERE id = ?").run(JSON.stringify({ over: 1, to: "adv_test", name: "x" }), sh.id);
    const d = await as("Neo", A, "arp/ships/depart", { rev: row().rev, to: SPACE, kind: KIND, fuel: 5, riders: [] });
    assert.equal(d.status, 200, d.text);
    assert.deepEqual([row().map, row().way], [SPACE, null]);
  });

  test("in open space: the course it is on and the place it waits over are kept, and come back with the ship", async () => {
    await release("Neo", A);
    assert.deepEqual(await join("Neo"), ["host", String(sh.id), SPACE]);
    await on(NEO, SPACE, "Neo");
    assert.equal((await claim("Neo", NEO)).status, 200);
    assert.equal((await as("Neo", NEO, "arp/space/open")).status, 200);
    let v = await here(NEO);
    assert.equal(v.way, null);

    for (const way of [{ over: 3, to: ADV, name: "x" }, { over: 1, to: "", name: "x" }, { course: 7, until: 1, paid: true, to: B, name: "x" }, { course: 4, until: -1, paid: true, to: B, name: "x" },
      { course: 4, until: 1, paid: 1, to: B, name: "x" }, { over: 1, course: 2, to: "adv_x", name: "x" }, [], "x", { over: 1, to: "adv_" + String.fromCharCode(233), name: "x" }]) {
      const bad = await save(NEO, v, { way });
      assert.equal(bad.status, 400, JSON.stringify(way));
      assert.equal(bad.json.error, "bad_ship");
    }

    const until = Math.floor(Date.now() / 1000) + 25;
    let r = await save(NEO, v, { way: { course: 4, until, paid: true, to: B, name: "Port two" } });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(JSON.parse(row().way), { course: 4, until, paid: true, to: B, name: "Port two" });
    // a commit without it leaves it as it is
    v = await here(NEO);
    const { way: kept, ...rest } = v;
    assert.equal((await save(NEO, rest, { fuel: 44 })).status, 200);
    assert.deepEqual(JSON.parse(row().way), kept);

    // the cruise ends over Join random's server; the host leaves, the ship waits in open space with nobody
    v = await here(NEO);
    r = await save(NEO, v, { way: { over: 2, to: ADV, name: "Adventure" }, release: true });
    assert.equal(r.status, 200, r.text);
    await release("Neo", NEO);
    open.clear();
    assert.deepEqual([row().map, row().lease_server], [SPACE, null]);

    // boarded again from the menu: the game that has the ship hears where it waits
    assert.deepEqual(await join("Neo"), ["host", String(sh.id), SPACE]);
    assert.equal((await claim("Neo", NEO)).status, 200);
    assert.equal((await as("Neo", NEO, "arp/space/open")).status, 200);
    v = await here(NEO);
    assert.deepEqual(v.way, { over: 2, to: ADV, name: "Adventure" });

    // stashed, it waits over nothing
    r = await save(NEO, v, { state: 0, map: "" });
    assert.equal(r.status, 200, r.text);
    assert.equal(row().way, null);
    t.app.db.prepare("UPDATE arp_ships SET state = 1, map = ?, server = ?, bay = 1 WHERE id = ?").run(SPACE, NEO, sh.id);
  });

  test("the password of a ship's game: only those let in through the relay get it", async () => {
    for (const password of ["short", "with space 123456", "x".repeat(33), 12345678])
      assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), password })).status, 400);
    const k = await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), password: PW });
    assert.deepEqual(k.json, { ok: true, udp: "relay.test:27248", flow: "7", key: "ab".repeat(32) });

    // the crew: in through the relay, with the password as the last word
    assert.deepEqual(await join("Trinity"), ["relay", "relay.test:27248", "9", "cd".repeat(32), "240.72.57.1:2000", "Neo", PW]);
    // nobody else
    const no = await join("Smith");
    assert.equal(no[0], "no");
    assert.ok(!no.includes(PW));

    // never written down
    for (const table of ["arp_log", "arp_ships"])
      assert.equal(t.app.db.prepare(`SELECT * FROM ${table}`).all().filter((x) => JSON.stringify(x).includes(PW)).length, 0, table);

    // a relay opened without one: no password
    assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO) })).status, 200);
    assert.deepEqual(await join("Trinity"), ["relay", "relay.test:27248", "9", "cd".repeat(32), "240.72.57.1:2000", "Neo"]);

    // it goes with the relay: while the relay does not carry the game, nobody is let in, and nobody gets it
    assert.equal((await call(t, "arp/space/relay", NEO, { id: id("Neo", NEO), password: PW })).status, 200);
    open.delete(NEO);
    const wait = await join("Trinity");
    assert.equal(wait[0], "wait");
    assert.ok(!wait.includes(PW));
  });
});
