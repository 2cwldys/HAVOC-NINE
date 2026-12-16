// Central ships in open space, guests, and boarding from the game's menu (modules/presence/arpspace.js).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, listen, A, B, DEV1 } from "./arp-helpers.js";

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16), Morpheus: "44".repeat(16) };
const HIVE = "h9_tsrp_hive", SPACE = "h9_tsrp_space";
const NEO = "198.51.100.1:27015", TRIN = "198.51.100.2:27015"; // their own PCs
const KIND = { bsp: "maps/ships/cargoship.bsp", class: 2, size: [1968, 1056, 706] };

describe("central ships in open space", () => {
  let t;
  let sh;
  const open = new Set(); // the games the relay carries
  const joins = [];
  let silent = 0; // seconds since the host's game was heard of
  const peers = {
    set() {}, aliasOf: () => null, closeServer: (s) => open.delete(s), carries: (s) => open.has(s), silent: (s) => (open.has(s) ? silent : null),
    openServer(server, account) { open.add(server); return { udp: "relay.test:27248", flow: 7, key: "ab".repeat(32), alias: "240.72.57.1:2000", account }; },
    joinServer(server, account) { joins.push([server, account.name]); return { udp: "relay.test:27248", flow: 9, key: "cd".repeat(32), server: "240.72.57.1:2000" }; },
  };
  const tokens = new Map();
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const on = (server, map, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])), { map });
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1, space: true });
  const release = (name, server) => call(t, "arp/release", server, { id: id(name, server), slot: 1 });
  const as = (name, server, route, more = {}) => call(t, route, server, { id: id(name, server), slot: 1, ship: sh.id, ...more });
  const depart = (name, server, to, riders = [], more = {}) => as(name, server, "arp/ships/depart", { rev: row().rev, to, kind: KIND, fuel: 5, riders, ...more });
  const row = () => t.app.db.prepare("SELECT * FROM arp_ships WHERE id = ?").get(sh.id);
  const who = {};
  const refused = (r, status, error) => {
    assert.equal(r.status, status, r.text);
    assert.equal(r.json.error, error);
  };
  // a game's own call, its answer as lines of words
  const game = async (name, route, body = {}) => {
    const r = await request(t.base, "POST", "/api/presence/arp/my/" + route, { body: JSON.stringify(body), origin: null, headers: { authorization: "Bearer " + (tokens.get(name) || "x".repeat(43)), "content-type": "application/json" } });
    assert.equal(r.status, 200, r.text);
    return r.text.trim().split("\n").map((l) => [...l.matchAll(/"([^"]*)"/g)].map((m) => m[1]));
  };
  const join = async (name, slot = 1) => (await game(name, "join", { ship: sh.id, slot }))[0].slice(2);
  const ships = async (name) => (await game(name, "ships")).filter((l) => l[0] === "ship").map((l) => l.slice(1));

  before(async () => {
    t = await app({}, { peers, byLinkToken: (token) => { const n = [...tokens].find(([, v]) => v === token); return n ? t.app.accounts.getByUsername(n[0]) : null; } });
    for (const n of Object.keys(DEV)) {
      await signup(t.base, n);
      tokens.set(n, n.padEnd(43, "_"));
    }
    listen(t, NEO, "Neo");
    listen(t, TRIN, "Trinity");
    await on(A, HIVE, "Neo", "Trinity", "Smith", "Morpheus");
    await on(B, HIVE);
    for (const n of ["Neo", "Trinity", "Smith"]) {
      assert.equal((await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" })).status, 200);
      who[n] = (await claim(n, A)).json.member;
    }
    for (const s of [A, B]) assert.equal((await call(t, "arp/ships/port", s, { map: HIVE, kinds: [KIND.bsp], bays: [[1, 0, 2800, 1400, 1000]] })).status, 200);
    const num = (await call(t, "arp/ships/numbers", A)).json;
    const r = await call(t, "arp/commit", A, { ships: [{ id: num.ships[0], rev: 0, kind: "Cargo Ship", name: 'The "Neb"', owner: who.Neo, ownerName: "Neo One", deed: num.deeds[0], state: 1, map: HIVE, bay: 1,
      fuel: 50, due: 0, price: 500000, empty: 0, guns: "", crew: [[who.Trinity, "Trinity One", 1]], cargo: [[0, 0, "Ship Fuel", 3]] }] });
    assert.equal(r.status, 200, r.text);
    sh = r.json.ships[0];
  });
  after(async () => {
    await t.close();
  });

  test("the menu's list: everybody's characters and the ships they may board", async () => {
    let r = await game("Neo", "ships");
    assert.deepEqual(r, [["H9SHIPS", "1", "Neo"], ["character", "1", "Neo One", "1"], ["ship", String(sh.id), "1", "Neo One", "owner", "join", "The 'Neb'", "Hive, Bay 1", "50"]]);
    assert.equal((await ships("Trinity"))[0][3], "crew");
    assert.deepEqual(await game("Smith", "ships"), [["H9SHIPS", "1", "Smith"], ["character", "1", "Smith One", "0"]]);
    assert.deepEqual(await game("Morpheus", "ships"), [["H9SHIPS", "1", "Morpheus"]]);
    assert.deepEqual(await game("Nobody", "ships"), [["H9LINK", "1", "no"]]);
    assert.deepEqual(await game("Nobody", "join", { ship: sh.id, slot: 1 }), [["H9LINK", "1", "no"]]);
  });

  test("docked at a server: the game connects there, and the character comes aboard", async () => {
    await release("Trinity", A);
    assert.deepEqual(await join("Trinity"), ["connect", A, "Hive"]);
    assert.equal((await call(t, "arp/characters", A, { id: id("Trinity", A) })).json.aboard, 1);
    assert.deepEqual((await claim("Trinity", A)).json.aboard, { ship: sh.id, place: [0, 0, 0, 0, 0, 0] });
    assert.equal((await claim("Trinity", A)).json.aboard, undefined);
    const r = await join("Smith");
    assert.equal(r[0], "no");
    assert.match(r[1], /Neo One's ship, and you're not crew/);
  });

  test("a guest pass: who gives it, and who has it", async () => {
    refused(await as("Smith", A, "arp/space/invite", { text: "Morpheus" }), 403, "no_right");
    refused(await as("Trinity", A, "arp/space/invite", { text: "Morpheus" }), 403, "no_right");
    refused(await as("Neo", A, "arp/space/invite", { text: "Nobody" }), 404, "not_found");
    refused(await as("Neo", A, "arp/space/invite", { text: "Neo" }), 400, "yourself");
    let r = await as("Neo", A, "arp/space/invite", { text: "morpheus" });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.name, "Morpheus");
    const pass = r.json.member;
    // he plays somewhere: that server tells him, once
    assert.deepEqual((await call(t, "arp/renew", A)).json.invites, [{ member: pass, ship: sh.id, name: 'The "Neb"', by: "Neo One" }]);
    assert.deepEqual((await call(t, "arp/renew", A)).json.invites, []);
    assert.equal((await ships("Morpheus"))[0][3], "guest");
    r = (await call(t, "arp/ships/here", A, {})).json.ships[0];
    assert.equal(r.guests[0][0], pass);
    // a player of this server is told by it
    r = await as("Neo", A, "arp/space/invite", { guest: id("Smith", A) });
    assert.equal(r.json.name, "Smith");
    assert.deepEqual((await call(t, "arp/renew", A)).json.invites, []);
    assert.equal((await join("Smith"))[0], "connect");
    // he comes as the character he plays, or as his only one; with two and none in play he picks it there
    const coming = async () => (await call(t, "arp/characters", A, { id: id("Smith", A) })).json.aboard;
    assert.equal(await coming(), 1);
    await release("Smith", A);
    await join("Smith");
    assert.equal(await coming(), 1);
    assert.equal((await call(t, "arp/create", A, { id: id("Smith", A), slot: 2, name: "Smith Two" })).status, 200);
    await join("Smith");
    assert.equal(await coming(), undefined);
    assert.equal((await claim("Smith", A)).status, 200);
    await join("Smith");
    assert.equal(await coming(), 1);
    t.app.db.prepare("DELETE FROM arp_characters WHERE name = 'Smith Two'").run();
    await as("Neo", A, "arp/space/uninvite", { member: r.json.member });
    assert.equal((await join("Smith"))[0], "no");
  });

  test("passes taken back: one, or all at once, and the server that has the ship hears it at its renew", async () => {
    const passes = async () => (await call(t, "arp/renew", A)).json.passes.find((p) => p[0] === sh.id)[1].map((g) => g[1]).sort();
    assert.equal((await as("Neo", A, "arp/space/invite", { guest: id("Smith", A) })).status, 200);
    assert.deepEqual(await passes(), ["Morpheus", "Smith"]);
    refused(await as("Neo", A, "arp/space/uninvite", { member: "everybody" }), 400, "bad_request");
    refused(await as("Trinity", A, "arp/space/uninvite", { member: "all" }), 403, "no_right");
    let r = await as("Neo", A, "arp/space/uninvite", { member: "all" });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.removed, 2);
    assert.deepEqual(await passes(), []);
    assert.equal((await ships("Morpheus")).length, 0);
    assert.equal((await join("Smith"))[0], "no");
    assert.equal((await as("Neo", A, "arp/space/uninvite", { member: "all" })).json.removed, 0);
    // a server that does not have the ship is not told of its passes
    assert.equal((await call(t, "arp/renew", B)).json.passes.some((p) => p[0] === sh.id), false);
    // Morpheus again, for what follows; his invite is told once
    assert.equal((await as("Neo", A, "arp/space/invite", { text: "Morpheus" })).status, 200);
    r = await as("Neo", A, "arp/space/uninvite", { member: (await call(t, "arp/ships/here", A, {})).json.ships[0].guests[0][0] });
    assert.equal(r.json.removed, 1);
    assert.equal((await as("Neo", A, "arp/space/invite", { text: "Morpheus" })).status, 200);
    assert.equal((await call(t, "arp/renew", A)).json.invites.length, 1);
    assert.deepEqual(await passes(), ["Morpheus"]);
  });

  test("a new owner: the passes of the old one are void", async () => {
    const here = async () => (await call(t, "arp/ships/here", A, {})).json.ships[0];
    const save = async (more) => {
      const r = await call(t, "arp/commit", A, { ships: [{ ...(await here()), ...more }] });
      assert.equal(r.status, 200, r.text);
    };
    const { crew } = await here();
    await save({ fuel: 49 });
    assert.equal((await here()).guests.length, 1);
    assert.equal((await ships("Morpheus")).length, 1);
    await save({ owner: who.Trinity, ownerName: "Trinity One", crew: [] });
    assert.equal((await here()).guests.length, 0);
    assert.equal((await ships("Morpheus")).length, 0);
    assert.equal((await join("Morpheus"))[0], "no");
    await save({ owner: who.Neo, ownerName: "Neo One", crew, fuel: 50 });
    assert.equal((await ships("Morpheus")).length, 0);
    assert.equal((await as("Neo", A, "arp/space/invite", { text: "Morpheus" })).status, 200);
    assert.equal((await call(t, "arp/renew", A)).json.invites.length, 1);
    sh.rev = row().rev;
  });

  test("to open space: the pilot's own game takes the ship, the others wait for it", async () => {
    refused(await depart("Trinity", A, SPACE), 403, "no_right");
    for (const course of [{ kind: 9, to: B, name: "Port" }, { kind: 4, to: "port.example", name: "Port" }, { kind: 4, to: B, name: "" }, "x"])
      refused(await depart("Neo", A, SPACE, [], { course }), 400, "bad_request");
    const course = { kind: 4, to: B, name: "Port\u0001 two" };
    const r = await depart("Neo", A, SPACE, [[who.Neo, 1, 1, 2, 3, 0, 90], [who.Trinity, 1, 4, 5, 6, 0, 0]], { course });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.server, r.json.name, r.json.map], [SPACE, "open space", SPACE]);
    assert.deepEqual((await as("Neo", A, "arp/ships/depart", { rev: sh.rev, to: SPACE, kind: KIND, fuel: 5, riders: [] })).json, r.json);
    assert.deepEqual([row().server, row().map, row().fuel, row().lease_server], [null, SPACE, 45, null]);
    assert.deepEqual(await join("Trinity"), ["wait", "5", "Waiting for Neo's game"]);
    assert.deepEqual(await join("Neo"), ["host", String(sh.id), SPACE]);
    assert.match((await join("Morpheus")).join(), /^wait/);

    // his game is up
    await release("Neo", A);
    await on(NEO, SPACE, "Neo");
    assert.equal((await call(t, "arp/characters", NEO, { id: id("Neo", NEO) })).json.aboard, 1);
    // the course the pilot's own game flies on, beside the ship
    assert.deepEqual((await claim("Neo", NEO)).json.aboard, { ship: sh.id, place: [1, 1, 2, 3, 0, 90], course: { kind: 4, to: B, name: "Port two" } });
    refused(await as("Neo", A, "arp/space/open"), 403, "not_own_game");
    assert.equal((await as("Neo", NEO, "arp/space/open")).status, 200);
    assert.equal((await as("Neo", NEO, "arp/space/open")).status, 200); // the answer was lost
    const h = (await call(t, "arp/ships/here", NEO, {})).json;
    assert.equal(h.ships[0].id, sh.id);
    assert.deepEqual(h.trips[0].riders, [[who.Trinity, 1, 4, 5, 6, 0, 0]]);

    // and reached through the relay
    assert.equal((await join("Trinity"))[0], "wait");
    const k = await as("Neo", NEO, "arp/space/relay");
    assert.deepEqual(k.json, { ok: true, udp: "relay.test:27248", flow: "7", key: "ab".repeat(32) });
    assert.deepEqual(await join("Trinity"), ["relay", "relay.test:27248", "9", "cd".repeat(32), "240.72.57.1:2000", "Neo"]);
    assert.deepEqual(joins.pop(), [NEO, "Trinity"]);
    await release("Trinity", A);
    await on(NEO, SPACE, "Neo", "Trinity", "Smith", "Morpheus");
    assert.deepEqual((await claim("Trinity", NEO)).json.aboard, { ship: sh.id, place: [1, 4, 5, 6, 0, 0], course: { kind: 4, to: B, name: "Port two" } });
    refused(await call(t, "arp/space/relay", NEO, { id: id("Trinity", NEO) }), 403, "not_own_game");
  });

  test("whoever was not let aboard gets no character there", async () => {
    await release("Smith", A);
    refused(await claim("Smith", NEO), 403, "not_invited");
    // a guest without a character makes one there
    assert.equal((await join("Morpheus"))[0], "relay");
    assert.equal((await call(t, "arp/create", NEO, { id: id("Morpheus", NEO), slot: 1, name: "Morpheus One" })).status, 200);
    const r = await claim("Morpheus", NEO);
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.aboard.ship, sh.id);
    // the plugin claims a character a second time: whoever is in play there stays, also when what let him in is used up
    const pass = t.app.db.prepare("SELECT * FROM arp_ship_guests WHERE ship_id = ?").all(sh.id);
    t.app.db.prepare("DELETE FROM arp_ship_guests WHERE ship_id = ?").run(sh.id);
    assert.equal((await claim("Morpheus", NEO)).status, 200);
    await release("Morpheus", NEO);
    refused(await claim("Morpheus", NEO), 403, "not_invited");
    for (const g of pass) t.app.db.prepare(`INSERT INTO arp_ship_guests (${Object.keys(g).join(", ")}) VALUES (${Object.keys(g).map(() => "?").join(", ")})`).run(...Object.values(g));
    assert.equal((await claim("Morpheus", NEO)).status, 200);
    assert.equal((await ships("Trinity"))[0][6], "open space, Neo is aboard");
  });

  test("the host leaves: the next of the crew runs it, a guest cannot", async () => {
    const v = (await call(t, "arp/ships/here", NEO, {})).json.ships[0];
    assert.equal((await call(t, "arp/commit", NEO, { ships: [{ ...v, fuel: 44, release: true }] })).status, 200);
    for (const n of ["Neo", "Trinity", "Morpheus"]) await release(n, NEO);
    open.clear();
    const g = (await ships("Morpheus"))[0];
    assert.deepEqual([g[4], g[6]], ["none", "open space"]);
    assert.deepEqual(await join("Morpheus"), ["no", "Nobody of the crew is aboard The 'Neb' now."]);
    assert.deepEqual(await join("Trinity"), ["host", String(sh.id), SPACE]);
    assert.deepEqual(await join("Neo"), ["wait", "5", "Waiting for Trinity's game"]);
    await on(TRIN, SPACE, "Trinity");
    assert.equal((await claim("Trinity", TRIN)).json.aboard.ship, sh.id);
    await on(NEO, SPACE, "Neo");
    await claim("Neo", NEO);
    refused(await as("Neo", NEO, "arp/space/open"), 409, "elsewhere");
    assert.equal((await as("Trinity", TRIN, "arp/space/open")).status, 200);
    refused(await as("Neo", NEO, "arp/space/open"), 409, "elsewhere");
    assert.deepEqual([row().server, row().fuel], [TRIN, 44]);
    // she may board it, not fly it
    refused(await depart("Trinity", TRIN, B), 403, "no_right");
  });

  test("off the crew, with the ship in his game: it is taken out of it", async () => {
    const was = row();
    const r = await as("Neo", NEO, "arp/ships/crewoff", { member: who.Trinity });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.off, r.json.ended, r.json.ship.held], [true, true, null]);
    assert.deepEqual([row().server, row().lease_server, row().map, row().fuel, row().orbit], [null, null, SPACE, was.fuel, was.orbit]);
    assert.equal(t.app.db.prepare("SELECT count(*) AS n FROM arp_ship_off").get().n, 0);
    // her game has no say over it any more
    refused(await call(t, "arp/commit", TRIN, { ships: [{ id: sh.id, rev: was.rev, kind: was.kind, name: was.name, owner: was.owner, ownerName: was.owner_name, deed: was.deed, state: 1, map: SPACE, bay: 1, fuel: 1,
      due: 0, price: was.price, empty: 0, guns: "" }] }), 409, "ship_not_held");
    refused(await as("Trinity", TRIN, "arp/space/open"), 403, "no_right");
    assert.equal((await join("Trinity"))[0], "no");
    assert.equal((await as("Neo", NEO, "arp/space/open")).status, 200);
    // as it was before, for the tests that follow
    t.app.db.prepare("INSERT INTO arp_ship_crew (ship_id, member, name, rights) VALUES (?, ?, 'Trinity One', 1)").run(sh.id, who.Trinity);
    t.app.db.prepare("UPDATE arp_ships SET server = NULL, lease_server = NULL, lease_until = NULL WHERE id = ?").run(sh.id);
    assert.equal((await as("Trinity", TRIN, "arp/space/open")).status, 200);
    assert.equal(row().server, TRIN);
  });

  test("in orbit: down by the transporter, and up again", async () => {
    const save = async (more) => {
      const v = (await call(t, "arp/ships/here", TRIN, {})).json.ships[0];
      const r = await call(t, "arp/commit", TRIN, { ships: [{ ...v, ...more }] });
      assert.equal(r.status, 200, r.text);
    };
    await as("Trinity", TRIN, "arp/space/relay");
    await release("Neo", NEO);
    assert.equal((await join("Neo"))[0], "relay");
    await on(TRIN, SPACE, "Trinity", "Neo");
    await claim("Neo", TRIN);
    refused(await as("Neo", TRIN, "arp/space/down"), 409, "no_orbit");
    await save({ orbit: "203.0.113.99:27015" }); // no port of that address
    assert.equal(row().orbit, null);
    await save({ orbit: B });
    assert.equal(row().orbit, B);
    assert.equal((await ships("Neo"))[0][6], "in orbit of Port, Trinity is aboard");

    // one of the people aboard
    refused(await as("Trinity", TRIN, "arp/space/down"), 409, "own_game");
    let r = await as("Neo", TRIN, "arp/space/down");
    assert.deepEqual(r.json, { ok: true, server: B, name: "Port" });
    await release("Neo", TRIN);
    await on(B, HIVE, "Neo");
    assert.equal((await call(t, "arp/characters", B, { id: id("Neo", B) })).json.aboard, 1);
    r = (await claim("Neo", B)).json;
    assert.deepEqual(r.aboard, { ship: sh.id, place: [2, 0, 0, 0, 0, 0], name: 'The "Neb"' });
    assert.deepEqual(r.ships[0].orbit, { server: B, name: "Port" });
    assert.equal((await claim("Neo", B)).json.aboard, undefined);

    // whoever runs the game: everybody goes, and the ship waits. She may not fly it, and leaves it where it is
    const down = { rev: row().rev, kind: KIND, fuel: 0, orbit: true, riders: [[who.Trinity, 1, 0, 0, 0, 0, 0]] };
    refused(await as("Trinity", TRIN, "arp/ships/depart", { ...down, to: A }), 403, "no_right");
    r = await as("Trinity", TRIN, "arp/ships/depart", { ...down, to: B });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.server, r.json.name, r.json.riders], [B, "Port", [who.Trinity]]);
    assert.deepEqual((await as("Trinity", TRIN, "arp/ships/depart", { ...down, to: B })).json, r.json); // the answer was lost
    assert.deepEqual([row().server, row().map, row().orbit, row().fuel, row().lease_server], [null, SPACE, B, 44, null]);
    assert.deepEqual((await call(t, "arp/ships/here", B, {})).json.ships.filter((x) => x.id === sh.id), []);
    await release("Trinity", TRIN);
    open.clear();
    await on(B, HIVE, "Neo", "Trinity");
    assert.deepEqual((await claim("Trinity", B)).json.aboard.place, [2, 0, 0, 0, 0, 0]);
    assert.equal((await ships("Trinity"))[0][6], "in orbit of Port");

    // up again: the first of the crew runs it, where it was
    assert.deepEqual(await join("Trinity"), ["host", String(sh.id), SPACE]);
    await release("Trinity", B);
    await on(TRIN, SPACE, "Trinity");
    assert.deepEqual((await claim("Trinity", TRIN)).json.aboard, { ship: sh.id, place: [0, 0, 0, 0, 0, 0] });
    assert.equal((await as("Trinity", TRIN, "arp/space/open")).status, 200);
    assert.equal(row().orbit, B);
    await save({ orbit: "" });
    assert.equal(row().orbit, null);
    await release("Neo", B);
    await on(NEO, SPACE, "Neo");
    await claim("Neo", NEO);
  });

  test("a port to the orbit of another, and down from there to a bay", async () => {
    await release("Neo", NEO);
    await as("Trinity", TRIN, "arp/space/relay");
    await join("Neo");
    await on(TRIN, SPACE, "Trinity", "Neo");
    await claim("Neo", TRIN);
    const go = (server, to, more = {}) => as("Neo", server, "arp/ships/depart", { rev: row().rev, kind: KIND, to, fuel: 0, riders: [[who.Neo, 1, 0, 0, 0, 0, 0]], ...more });
    const next = async (from, to, map) => {
      await release("Neo", from);
      await on(to, map, "Neo");
      const r = (await claim("Neo", to)).json;
      await call(t, "arp/ships/here", to, {});
      return r.aboard.place[0];
    };
    assert.equal((await go(TRIN, A)).status, 200);
    assert.equal(await next(TRIN, A, HIVE), 1);
    assert.equal((await go(A, B, { orbit: true })).status, 200);
    assert.deepEqual([row().server, row().orbit], [null, B]);
    assert.equal(await next(A, B, HIVE), 2);
    assert.equal((await join("Neo"))[0], "host");
    await release("Neo", B);
    await on(NEO, SPACE, "Neo");
    await claim("Neo", NEO);
    assert.equal((await as("Neo", NEO, "arp/space/open")).status, 200);
    const list = (await as("Neo", NEO, "arp/ships/ports", { kind: { ...KIND, class: 4, size: [4000, 2000, 900] } })).json.ports;
    assert.ok(list.length && list.every((p) => p.free === -1));
    assert.equal((await go(NEO, B)).status, 200);
    assert.deepEqual([row().server, row().map, row().orbit, row().bay], [B, HIVE, null, 1]);

    // a transponder, and the police: a port's business, and a player's own game only switches it
    const put = async (server, law, more = {}) => {
      const v = { ...(await call(t, "arp/ships/here", server, {})).json.ships.find((x) => x.id === sh.id), orbit: undefined };
      return call(t, "arp/commit", server, { ships: [{ ...v, law, ...more }] });
    };
    const set = (server, map, law, state = 1) => t.app.db.prepare("UPDATE arp_ships SET server = ?, lease_server = ?, lease_until = 9999999999, map = ?, law = ?, state = ? WHERE id = ?").run(state ? server : null, server, map, law, state, sh.id);
    set(NEO, SPACE, 0);
    assert.equal((await put(NEO, 3)).status, 200);
    assert.equal(row().law, 0);
    set(NEO, SPACE, 1);
    assert.equal((await put(NEO, 2)).status, 200);
    assert.equal(row().law, 3);
    set(B, HIVE, 0);
    assert.equal((await put(B, 2)).status, 200);
    assert.equal(row().law, 0);
    assert.equal((await put(B, 3)).status, 200);
    assert.equal(row().law, 3);
    assert.equal((await put(B, undefined)).status, 200);
    assert.equal(row().law, 3);
    refused(await put(B, 8), 400, "bad_ship");
    assert.equal((await put(B, 4, { state: 0, map: "", bay: 0 })).status, 200);
    assert.equal(row().law, 4);
    refused(await put(B, 4, { state: 1, map: HIVE, bay: 1 }), 409, "impounded");
    assert.equal((await put(B, 0, { state: 1, map: HIVE, bay: 1 })).status, 200);
    assert.deepEqual([row().law, row().state], [0, 1]);

    // back to where the next test begins
    t.app.db.prepare("UPDATE arp_ships SET server = ?, lease_server = ?, lease_until = 9999999999, map = ? WHERE id = ?").run(TRIN, TRIN, SPACE, sh.id);
    t.app.db.prepare("DELETE FROM arp_trips").run();
    await call(t, "arp/ships/here", TRIN, {});
  });

  test("from space to a port, and a ship that is stashed", async () => {
    await as("Trinity", TRIN, "arp/space/relay");
    await release("Neo", NEO);
    assert.equal((await join("Neo"))[0], "relay");
    await on(TRIN, SPACE, "Trinity", "Neo");
    assert.equal((await claim("Neo", TRIN)).json.aboard.ship, sh.id);
    const r = await depart("Neo", TRIN, B, [[who.Neo, 1, 0, 0, 0, 0, 0], [who.Trinity, 1, 0, 0, 0, 0, 0]]);
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([row().server, row().map, row().bay], [B, HIVE, 1]);
    assert.deepEqual(await join("Trinity"), ["connect", B, "Port"]);
    const v = (await call(t, "arp/ships/here", B, {})).json.ships[0];
    assert.equal((await call(t, "arp/commit", B, { ships: [{ ...v, state: 0 }] })).status, 200);
    assert.match((await join("Neo"))[1], /stashed/);
    assert.equal((await ships("Neo"))[0][4], "none");
    refused(await as("Trinity", TRIN, "arp/space/open"), 409, "not_in_space");
  });

  test("the server it flies to is gone: the ship is in orbit of it, and the first of the crew who boards it runs it", async () => {
    const { id: number, ...before } = row();
    const put = (f) => t.app.db.prepare(`UPDATE arp_ships SET ${Object.keys(f).map((k) => k + " = ?").join(", ")} WHERE id = ?`).run(...Object.values(f), number);
    const fly = async () => {
      await on(B, HIVE);
      await on(TRIN, SPACE, "Trinity", "Neo");
      put({ state: 1, server: TRIN, map: SPACE, bay: 1, orbit: null, lease_server: TRIN, lease_until: t.sec() + 180 });
      t.app.db.prepare("UPDATE arp_characters SET lease_server = ?, lease_until = ? WHERE name IN ('Neo One', 'Trinity One')").run(TRIN, t.sec() + 180);
      const r = await depart("Neo", TRIN, B, [[who.Neo, 1, 1, 2, 3, 0, 90], [who.Trinity, 1, 4, 5, 6, 0, 0]]);
      assert.equal(r.status, 200, r.text);
      for (const n of ["Neo", "Trinity"]) await release(n, TRIN);
      open.clear();
    };
    await fly();
    const { fuel, rev } = row();
    t.advance(60);
    assert.deepEqual(await join("Trinity"), ["connect", B, "Port"]); // it may still take it
    t.advance(31);
    const l = (await ships("Trinity"))[0];
    assert.deepEqual([l[4], l[6]], ["join", "in orbit of Port"]);
    assert.equal((await ships("Morpheus"))[0][4], "none");
    assert.match((await join("Morpheus"))[1], /Nobody of the crew is aboard/);
    assert.equal(row().server, B);
    assert.deepEqual(await join("Trinity"), ["host", String(sh.id), SPACE]);
    assert.deepEqual([row().server, row().map, row().orbit, row().fuel, row().rev], [null, SPACE, B, fuel, rev + 1]);
    assert.deepEqual(await join("Neo"), ["wait", "5", "Waiting for Trinity's game"]);
    // the server is back: it does not have the ship
    assert.deepEqual((await call(t, "arp/ships/here", B, {})).json.ships.filter((x) => x.id === sh.id), []);
    await on(TRIN, SPACE, "Trinity");
    assert.deepEqual((await claim("Trinity", TRIN)).json.aboard, { ship: sh.id, place: [1, 4, 5, 6, 0, 0] });
    assert.equal((await as("Trinity", TRIN, "arp/space/open")).status, 200);
    await as("Trinity", TRIN, "arp/space/relay");
    assert.equal((await join("Neo"))[0], "relay");
    await on(TRIN, SPACE, "Trinity", "Neo");
    assert.deepEqual((await claim("Neo", TRIN)).json.aboard, { ship: sh.id, place: [1, 1, 2, 3, 0, 90] });

    // her game crashes: nobody is sent there, and the ship is free with the lease
    silent = 26;
    const w = await join("Neo");
    assert.deepEqual(w.slice(0, 2), ["wait", "5"]);
    assert.match(w[2], /^Trinity's game does not answer\. The ship is free in 1\d\d seconds$/);
    // the relay has forgotten her game: the same, once a renew is overdue
    const had = open.delete(TRIN);
    assert.equal(had, true);
    const left = () => row().lease_until - t.sec();
    t.advance(left() - 95);
    assert.deepEqual(await join("Neo"), ["wait", "5", "Waiting for Trinity's game"]);
    t.advance(1);
    assert.deepEqual(await join("Neo"), ["wait", "5", "Trinity's game does not answer. The ship is free in 94 seconds"]);
    t.advance(95);
    assert.equal((await join("Neo"))[0], "host");
    silent = 0;
    t.app.db.prepare("DELETE FROM arp_trips").run();

    // long after it, and the sweep has run
    await fly();
    t.advance(4000);
    t.p.arp.sweep();
    assert.equal((await ships("Neo"))[0][6], "in orbit of Port");
    assert.equal((await join("Neo"))[0], "host");

    // a server that took it and let it go: it is docked there
    await fly();
    await on(B, HIVE);
    const v = (await call(t, "arp/ships/here", B, {})).json.ships.find((x) => x.id === sh.id);
    assert.equal((await call(t, "arp/commit", B, { ships: [{ ...v, orbit: undefined, release: true }] })).status, 200);
    assert.equal(row().lease_server, null);
    t.advance(100);
    assert.equal((await ships("Neo"))[0][6], "Port, Bay 1");
    t.advance(300);
    t.p.arp.sweep();
    assert.equal(t.app.db.prepare("SELECT count(*) AS n FROM arp_trips WHERE ship_id = ?").get(sh.id).n, 0);
    assert.equal(row().server, B);

    // back to where the next test begins
    put(before);
    assert.equal((await as("Neo", A, "arp/space/invite", { text: "Morpheus" })).status === 200 || (await ships("Morpheus")).length === 1, true);
  });

  test("a pass runs out", async () => {
    assert.equal((await ships("Morpheus")).length, 1);
    t.advance(21601);
    assert.equal((await ships("Morpheus")).length, 0);
  });

  test("a player's own game creates less in an hour than a server", async () => {
    await on(NEO, HIVE, "Neo");
    await call(t, "arp/ships/here", NEO, {});
    const ch = (await claim("Neo", NEO)).json.character;
    const save = (bank) => call(t, "arp/save", NEO, { id: id("Neo", NEO), slot: 1, rev: ch.rev, money: ch.money, bank });
    refused(await save(ch.bank + 500001), 409, "limit");
    assert.equal((await save(ch.bank + 500000)).status, 200);
  });

  test("a dead owner's ship in open space: gone once the game that has it lets go, or is gone itself", async () => {
    const up = () => t.app.db.prepare("UPDATE arp_ships SET state = 1, map = ?, server = NULL, lease_server = NULL, lease_until = NULL, claim_until = ? WHERE id = ?").run(SPACE, t.sec() + 5, sh.id);
    const host = async () => {
      await on(TRIN, SPACE, "Trinity");
      assert.equal((await claim("Trinity", TRIN)).status, 200);
      assert.equal((await as("Trinity", TRIN, "arp/space/open")).status, 200);
      t.advance(10);
      await on(TRIN, SPACE, "Trinity");
      assert.deepEqual((await call(t, "arp/renew", TRIN)).json.claims.map((x) => x.slice(0, 2)), [[sh.id, 0]]);
      t.p.arp.sweep();
      assert.equal(row().state, 1, "people are in it");
    };
    up();
    const crew = t.app.db.prepare("SELECT * FROM arp_ship_crew WHERE ship_id = ?").all(sh.id);
    await host();
    const v = (await call(t, "arp/ships/here", TRIN, {})).json.ships[0];
    assert.equal((await call(t, "arp/commit", TRIN, { ships: [{ ...v, release: true }] })).status, 200);
    t.p.arp.sweep();
    assert.equal(row().state, 9, "let go");

    up();
    for (const c of crew) t.app.db.prepare(`INSERT INTO arp_ship_crew (${Object.keys(c).join(", ")}) VALUES (${Object.keys(c).map(() => "?").join(", ")})`).run(...Object.values(c));
    await host();
    t.advance(t.p.arp.settings.leaseSeconds + 1);
    t.p.arp.sweep();
    assert.equal(row().state, 9, "its game is gone");
  });
});
