// A central ship flies from one server to another with the people aboard (modules/presence/arptravel.js).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, B, C, DEV1 } from "./arp-helpers.js";

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16) };
const MAP = "h9_tsrp_hive";
const KIND = { bsp: "maps/ships/cargoship.bsp", class: 2, size: [1968, 1056, 706] };
const BAY = [2800, 1400, 1000];

describe("central ships that travel", () => {
  let t;
  let sh;
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const on = (server, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])));
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
  const release = (name, server) => call(t, "arp/release", server, { id: id(name, server), slot: 1 });
  const ports = (name = "Neo", server = A, more = {}) => call(t, "arp/ships/ports", server, { id: id(name, server), slot: 1, ship: sh.id, kind: KIND, ...more });
  const depart = (more = {}, name = "Neo", server = A) => call(t, "arp/ships/depart", server, { id: id(name, server), slot: 1, ship: sh.id, rev: sh.rev, to: B, kind: KIND, fuel: 20, riders: [], ...more });
  const port = (server, more = {}) => call(t, "arp/ships/port", server, { map: MAP, kinds: [KIND.bsp], bays: [[1, 0, ...BAY], [2, 3, ...BAY]], ...more });
  const who = {};
  const refused = (r, status, error) => {
    assert.equal(r.status, status, r.text);
    assert.equal(r.json.error, error);
  };
  const row = () => t.app.db.prepare("SELECT * FROM arp_ships WHERE id = ?").get(sh.id);

  before(async () => {
    t = await app();
    for (const n of Object.keys(DEV)) await signup(t.base, n);
    await on(A, "Neo", "Trinity", "Smith");
    await on(B);
    for (const n of Object.keys(DEV)) {
      const r = await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      assert.equal(r.status, 200, r.text);
      who[n] = (await claim(n, A)).json.member;
    }
    const num = (await call(t, "arp/ships/numbers", A)).json;
    const r = await call(t, "arp/commit", A, { ships: [{ id: num.ships[0], rev: 0, kind: "Cargo Ship", name: "Nebuchadnezzar", owner: who.Neo, ownerName: "Neo One", deed: num.deeds[0], state: 1, map: MAP, bay: 1,
      fuel: 50, due: 0, price: 500000, empty: 0, guns: "", crew: [[who.Trinity, "Trinity One", 1]], cargo: [[0, 0, "Ship Fuel", 3]] }] });
    assert.equal(r.status, 200, r.text);
    sh = r.json.ships[0];
  });
  after(async () => {
    await t.close();
  });

  test("a port: named by its server, with its map, and only while that is true", async () => {
    assert.deepEqual((await ports()).json.ports, []);
    assert.equal((await port(B)).status, 200);
    let r = await ports();
    assert.equal(r.json.ports.length, 1);
    assert.equal(r.json.ports[0].server, B);
    assert.equal(r.json.ports[0].name, "Port");
    assert.equal(r.json.ports[0].free, 2);
    await port(B, { map: "h9_tsrp_other" });
    assert.deepEqual((await ports()).json.ports, []);
    await port(B, { closed: true });
    assert.deepEqual((await ports()).json.ports, []);
    // its ships and its bays: none for this one, so it can only wait in orbit there
    for (const no of [{ kinds: ["maps/ships/shuttle.bsp"] }, { bays: [[1, 1, ...BAY], [2, 0, 1000, 1000, 1000]] }, { bays: [] }]) {
      await port(B, no);
      assert.equal((await ports()).json.ports[0].free, -1);
      refused(await depart(), 409, "no_bay");
    }
    refused(await port(B, { bays: [[0, 1, 1, 1, 1]] }), 400, "bad_request");
    refused(await port(B, { kinds: ["../x"] }), 400, "bad_request");
    refused(await port(C), 403, "not_authenticated");
    await port(B);
  });

  test("only who may fly it, with the ship as it is now, and fuel", async () => {
    refused(await ports("Trinity"), 403, "no_right");
    refused(await depart({}, "Trinity"), 403, "no_right");
    refused(await depart({}, "Smith"), 403, "no_right");
    refused(await depart({ rev: sh.rev - 1 }), 409, "conflict");
    refused(await depart({ fuel: 51 }), 409, "no_fuel");
    refused(await depart({ to: A }), 409, "port_closed");
    refused(await depart({ to: "203.0.113.99:27015" }), 409, "port_closed");
    refused(await depart({ riders: [["c1", 1, 0, 0, "x", 0, 0]] }), 400, "bad_request");
    assert.equal(row().server, A);
    assert.equal(row().fuel, 50);
  });

  test("the departure: ship, fuel, bay and people in one step", async () => {
    const r = await depart({ riders: [[who.Neo, 1, 254.5, 168, 1, 0, 90], [who.Trinity, 1, -586, 168, 0, 5, -90], ["c999999", 1, 0, 0, 0, 0, 0]] });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.server, r.json.name, r.json.map, r.json.bay, r.json.riders], [B, "Port", MAP, 1, [who.Neo, who.Trinity]]);
    const s = row();
    assert.deepEqual([s.server, s.map, s.bay, s.fuel, s.state, s.lease_server], [B, MAP, 1, 30, 1, null]);
    // the answer was lost: asked again it is the same one, and nothing is written twice
    assert.deepEqual((await depart()).json, r.json);
    refused(await depart({ to: "203.0.113.99:27015" }), 409, "ship_not_held");
    assert.deepEqual([row().rev, row().fuel], [s.rev, 30]);
    // the first server has it no more: neither a commit nor a second departure
    refused(await call(t, "arp/commit", A, { ships: [{ id: sh.id, rev: s.rev, kind: "Cargo Ship", name: "X", owner: who.Neo, ownerName: "", deed: s.deed, state: 1, map: MAP, bay: 1, fuel: 99, due: 0, price: 1, empty: 0 }] }), 409, "ship_not_held");
    refused(await depart({ rev: s.rev }), 409, "ship_not_held");
    assert.equal(row().fuel, 30);
  });

  test("nobody gets the ship from under the people who are on their way with it", async () => {
    const before = row();
    assert.equal(before.lease_server, null);
    for (const ask of [true, "stashed", undefined]) {
      const r = await call(t, "arp/ships/claim", A, { id: id("Neo", A), slot: 1, ship: sh.id, ask });
      refused(r, 409, "flying");
      assert.equal(r.json.asked, false);
    }
    assert.deepEqual(row(), before);
  });

  test("the arrival: the renew names the ship, and here gives it and who is coming", async () => {
    assert.deepEqual((await call(t, "arp/renew", A)).json.arrivals, []);
    assert.deepEqual((await call(t, "arp/renew", B)).json.arrivals, [sh.id]);
    const r = await call(t, "arp/ships/here", B, {});
    assert.equal(r.json.ships.length, 1);
    assert.equal(r.json.ships[0].cargo.length, 1);
    assert.equal(r.json.trips.length, 1);
    assert.deepEqual(r.json.trips[0].riders, [[who.Neo, 1, 254.5, 168, 1, 0, 90], [who.Trinity, 1, -586, 168, 0, 5, -90]]);
    assert.deepEqual((await call(t, "arp/renew", B)).json.arrivals, []);
  });

  test("the people: no choice of character, and their place once", async () => {
    await on(B, "Neo", "Trinity", "Smith");
    let r = await call(t, "arp/characters", B, { id: id("Neo", B) });
    assert.equal(r.json.aboard, 1);
    r = await call(t, "arp/characters", B, { id: id("Smith", B) });
    assert.equal(r.json.aboard, undefined);
    refused(await claim("Neo", B), 409, "elsewhere"); // the first server has not let him go yet
    await release("Neo", A);
    r = await claim("Neo", B);
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.aboard, { ship: sh.id, place: [1, 254.5, 168, 1, 0, 90] });
    assert.equal((await claim("Neo", B)).json.aboard, undefined);
    // Trinity goes on playing on the first server: she is not on her way any more
    await on(A, "Neo", "Trinity", "Smith");
    assert.equal((await claim("Trinity", A)).json.aboard, undefined);
    assert.equal((await call(t, "arp/characters", B, { id: id("Trinity", B) })).json.aboard, undefined);
    assert.deepEqual((await call(t, "arp/ships/here", B, {})).json.trips, []);
  });

  test("a full port, and a server without room", async () => {
    await port(A, { bays: [[1, 0, ...BAY]] });
    sh.rev = row().rev;
    const num = (await call(t, "arp/ships/numbers", A)).json;
    const other = { id: num.ships[0], rev: 0, kind: "Cargo Ship", name: "Other", owner: who.Smith, ownerName: "Smith One", deed: num.deeds[0], state: 1, map: MAP, bay: 1, fuel: 0, due: 0, price: 1, empty: 0, guns: "", crew: [], cargo: [] };
    let r = await call(t, "arp/commit", A, { ships: [other] });
    assert.equal(r.status, 200, r.text);
    r = await ports("Neo", B);
    assert.equal(r.json.ports[0].free, 0);
    refused(await depart({ to: A }, "Neo", B), 409, "port_full");
    r = await call(t, "arp/commit", A, { ships: [{ ...other, rev: r.json.rev || 2, state: 0 }] });
    assert.equal(r.status, 200, r.text);
    t.app.db.prepare("UPDATE presence_servers SET humans = 12, max = 12 WHERE server = ?").run(A);
    refused(await depart({ to: A, riders: [[who.Neo, 1, 0, 0, 0, 0, 0]] }, "Neo", B), 409, "server_full");
    assert.equal(row().server, B);
    t.app.db.prepare("UPDATE presence_servers SET humans = 3, max = 12 WHERE server = ?").run(A);
    assert.equal((await depart({ to: A, riders: [[who.Neo, 1, 0, 0, 0, 0, 0]] }, "Neo", B)).status, 200);
  });

  test("nobody comes: after five minutes the trip is over, and the ship is docked there", async () => {
    t.advance(301);
    await on(A, "Neo", "Trinity", "Smith");
    await on(B, "Neo");
    assert.deepEqual((await call(t, "arp/renew", A)).json.arrivals, []);
    assert.equal((await call(t, "arp/characters", A, { id: id("Neo", A) })).json.aboard, undefined);
    const r = await call(t, "arp/ships/here", A, { start: true });
    assert.ok(r.json.ships.some((x) => x.id === sh.id && x.bay === 1));
    assert.deepEqual(r.json.trips, []);
  });

  test("the servers that are open, for the way back from an adventure", async () => {
    await on(B);
    assert.equal((await port(B)).status, 200);
    const r = await call(t, "arp/servers", A, { id: id("Neo", A), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.ok(r.json.servers.some((x) => x.server === B && x.name === "Port" && x.map === MAP));
    assert.ok(!r.json.servers.some((x) => x.server === A));
  });

  test("the adventure servers that are open, for Join random: never a test map, never a full one", async () => {
    const adv = (more = {}) => call(t, "arp/adventures", A, { id: id("Neo", A), slot: 1, ...more });
    await report(t, B, [], { map: "adv_mars", mode: "Adventure", max: 8 });
    let r = await adv();
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.servers.length, 1, r.text);
    assert.equal(r.json.servers[0].server, B);
    assert.equal(r.json.servers[0].map, "adv_mars");
    assert.equal(r.json.servers[0].own, 0);
    // no room for nine
    assert.deepEqual((await adv({ room: 9 })).json.servers, []);
    await report(t, B, [], { map: "adv_mars_test", mode: "Adventure" });
    assert.deepEqual((await adv()).json.servers, []);
    await report(t, B, [], { map: "h9_tsrp_hive", mode: "Roleplay" });
    assert.deepEqual((await adv()).json.servers, []);
    // a server that stopped reporting is gone
    await report(t, B, [], { map: "adv_mars", mode: "Adventure" });
    assert.equal((await adv()).json.servers.length, 1);
    t.advance(400);
    await on(A, "Neo");
    assert.deepEqual((await adv()).json.servers, []);
  });
});
