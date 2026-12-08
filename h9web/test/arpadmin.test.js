// H9's site admins change factions and ships of the central store (modules/presence/arpadmin.js; tools\central_debug).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, DEV1 } from "./arp-helpers.js";

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16) };
const NAMES = Object.keys(DEV);

describe("site admins change central factions and ships", () => {
  let t;
  let admin;
  let member;
  const num = {}; // name -> the character's number
  const id = (name) => clientIdFor(pidOf(t, name), A);
  const claim = async (name) => {
    const r = await call(t, "arp/claim", A, { id: id(name), slot: 1 });
    assert.equal(r.status, 200, r.text);
    return r.json;
  };
  const release = (name) => call(t, "arp/release", A, { id: id(name), slot: 1 });
  const ask = (method, path, body, cookie = admin) => request(t.base, method, "/api/presence/arp/admin/" + path, { cookie, ...(method === "GET" ? {} : { body: body || {} }) });
  const ok = async (method, path, body) => {
    const r = await ask(method, path, body);
    assert.equal(r.status, 200, r.text);
    return r.json;
  };
  const no = async (status, error, method, path, body) => {
    const r = await ask(method, path, body);
    assert.equal(r.status, status, r.text);
    assert.equal(r.json.error, error, r.text);
  };
  const lastLog = () => JSON.parse(t.app.db.prepare("SELECT detail FROM arp_log WHERE action = 'admin_edit' ORDER BY id DESC LIMIT 1").get().detail);

  before(async () => {
    t = await app();
    const login = async (username) => (await request(t.base, "POST", "/api/login", { body: { username, password: "correct horse battery staple" } })).cookie;
    for (const n of [...NAMES, "Boss"]) await signup(t.base, n);
    t.app.db.prepare("UPDATE accounts SET role = 'admin' WHERE username = 'Boss'").run();
    admin = await login("Boss");
    member = await login("Neo");
    await report(t, A, NAMES.map((n, i) => player(t, n, A, i + 1, DEV[n])));
    for (const n of NAMES) {
      assert.equal((await call(t, "arp/create", A, { id: id(n), slot: 1, name: n + " One" })).status, 200);
      num[n] = t.app.db.prepare("SELECT id FROM arp_characters WHERE name = ?").get(n + " One").id;
    }
  });
  after(async () => {
    await t.close();
  });

  test("only for site admins", async () => {
    for (const [method, path] of [["POST", "factions"], ["PUT", "factions/100001"], ["PUT", "factions/100001/members/1"], ["DELETE", "factions/100001/members/1"],
      ["POST", "ships"], ["PUT", "ships/1"], ["POST", "ships/1/call"], ["POST", "ships/1/deed"], ["POST", "ships/1/end"]])
      for (const cookie of [member, null]) {
        const r = await ask(method, path, {}, cookie);
        assert.ok([401, 403].includes(r.status), method + " " + path + " " + r.status);
      }
  });

  test("a faction: made, changed, its people", async () => {
    await claim("Neo");
    let f = (await ok("POST", "factions", { name: "Red Pill", leader: num.Neo, bank: 900 })).faction;
    assert.deepEqual([f.name, f.bank, f.ranks.map((r) => r[0]), f.members], ["Red Pill", 900, ["Leader", "Officer", "Member"], [["c" + num.Neo, "Neo One", 0, 0]]]);
    assert.equal(lastLog().by, "Boss");
    // the server that plays the new leader loads the character again, with the faction
    const ch = t.app.db.prepare("SELECT * FROM arp_characters WHERE id = ?").get(num.Neo);
    const r = await call(t, "arp/commit", A, { saves: [{ id: id("Neo"), slot: 1, rev: ch.rev - 1, money: 0, bank: 0, containers: [] }] });
    assert.equal(r.json.saves[0].error, "conflict", r.text);
    assert.equal((await claim("Neo")).faction.id, f.id);

    await no(400, "taken", "POST", "factions", { name: "red pill", leader: num.Smith });
    await no(400, "taken", "POST", "factions", { name: "Insurgency", leader: num.Smith });
    await no(409, "in_one", "POST", "factions", { name: "Zion", leader: num.Neo });
    await no(404, "no_character", "POST", "factions", { name: "Zion", leader: 999 });

    const path = "factions/" + f.id;
    f = (await ok("PUT", path + "/members/" + num.Trinity, { rank: 2 })).faction;
    f = (await ok("PUT", path + "/members/" + num.Smith, { rank: 1 })).faction;
    assert.deepEqual(f.members.map((m) => [m[1], m[2]]), [["Neo One", 0], ["Smith One", 1], ["Trinity One", 2]]);
    await no(400, "bad_request", "PUT", path + "/members/" + num.Smith, { rank: 3 });
    await no(409, "leader", "PUT", path + "/members/" + num.Neo, { rank: 1 });
    await no(409, "leader", "DELETE", path + "/members/" + num.Neo);

    // the bank, and the officers' rank goes: they are the lowest then
    await no(409, "conflict", "PUT", path, { rev: f.rev - 1, bank: 5 });
    await no(400, "bad_request", "PUT", path, { rev: f.rev, bank: -5 });
    await no(400, "bad_request", "PUT", path, { rev: f.rev, ranks: [[1, "Officer", 1, 0], [0, "Leader", 31, 0]] });
    await no(400, "bad_request", "PUT", path, { rev: f.rev, ranks: [[0, "Leader", 31, 0], [2, "Member", 8, 30001]] });
    f = (await ok("PUT", path, { rev: f.rev, bank: 5000, hidden: 1, ranks: [[0, "Captain", 0, 100], [null, "Cook", 1, 0], [2, "Hand", 8, 50]] })).faction;
    assert.deepEqual([f.bank, f.hidden, f.ranks], [5000, 1, [["Captain", 31, 100], ["Cook", 1, 0], ["Hand", 8, 50]]]);
    assert.deepEqual(f.members.map((m) => [m[1], m[2]]), [["Neo One", 0], ["Smith One", 1], ["Trinity One", 2]]);
    assert.deepEqual((await call(t, "arp/renew", A, { factions: [[f.id, f.rev - 1]] })).json.factions[0].bank, 5000);

    // another leader, and one goes
    f = (await ok("PUT", path + "/members/" + num.Trinity, { rank: 0 })).faction;
    assert.deepEqual(f.members.map((m) => [m[1], m[2]]), [["Trinity One", 0], ["Neo One", 1], ["Smith One", 1]]);
    f = (await ok("DELETE", path + "/members/" + num.Smith)).faction;
    assert.equal(f.members.length, 2);
    await no(404, "no_member", "DELETE", path + "/members/" + num.Smith);
    await ok("POST", path + "/end", { name: "Red Pill" });
    await no(409, "gone", "PUT", path, { rev: f.rev, bank: 5 });
  });

  test("a ship: made with its deed, changed while nobody has it, removed", async () => {
    await release("Neo");
    let r = await ok("POST", "ships", { kind: "Cargo Ship", name: "Nebuchadnezzar", owner: "c" + num.Neo, price: 500000, fuel: 40 });
    const path = "ships/" + r.ship.id;
    assert.deepEqual([r.ship.state, r.ship.ownerName, r.ship.fuel, r.given, r.ship.held], [0, "Neo One", 40, "Neo One", null]);
    const first = r.deed;
    await no(404, "not_found", "POST", "ships", { kind: "Cargo Ship", name: "X", owner: "c999" });

    // the game has it: the deed counts, and the ship can be held
    const c = await claim("Neo");
    assert.deepEqual(c.character.containers.find((k) => k.kind === "inventory").items, { [first]: 1 });
    assert.deepEqual(c.ships.map((x) => x.name), ["Nebuchadnezzar"]);
    assert.equal((await call(t, "arp/ships/claim", A, { id: id("Neo"), slot: 1, ship: r.ship.id })).status, 200);
    let sh = (await ok("GET", path)).ship;
    await no(409, "held", "PUT", path, { rev: sh.rev, fuel: 1 });
    await no(409, "held", "POST", path + "/deed");
    await no(409, "held", "POST", path + "/end", { name: sh.name });

    // called in: the server's next renew says so, and it lets go
    assert.equal((await ok("POST", path + "/call")).called, true);
    assert.equal((await call(t, "arp/renew", A)).json.wanted[0].ship, sh.id);
    assert.equal((await call(t, "arp/commit", A, { ships: [{ id: sh.id, rev: sh.rev, release: true }] })).status, 200);
    assert.equal((await ok("POST", path + "/call")).called, false);

    sh = (await ok("GET", path)).ship;
    await no(409, "conflict", "PUT", path, { rev: sh.rev - 1, fuel: 1 });
    await no(400, "bad_request", "PUT", path, { rev: sh.rev, crew: [["c" + num.Smith, 128]] });
    await no(404, "not_found", "PUT", path, { rev: sh.rev, crew: [["c999", 1]] });
    await no(400, "bad_request", "PUT", path, { rev: sh.rev, cargo: [[0, 0, "Ship Fuel", 0]] });
    await no(400, "bad_request", "PUT", path, { rev: sh.rev, cargo: [[0, 0, "Ship Fuel", 1], [0, 0, "Scrap", 1]] });
    assert.equal((await ok("GET", path)).ship.rev, sh.rev, "nothing of a refused change is written");
    sh = (await ok("PUT", path, { rev: sh.rev, name: "Logos", fuel: 99, law: 2, crew: [["c" + num.Smith, 1]], cargo: [[0, 0, "Ship Fuel", 3], [1, 4, "Scrap", 20]] })).ship;
    assert.deepEqual([sh.name, sh.fuel, sh.law, sh.crew, sh.cargo], ["Logos", 99, 0, [["c" + num.Smith, "Smith One", 1]], [[0, 0, "Ship Fuel", 3], [1, 4, "Scrap", 20]]]);
    assert.deepEqual(lastLog().items, { "Ship Fuel": 3, Scrap: 20 });
    // a save that was on its way from before counts no more
    assert.equal((await call(t, "arp/commit", A, { ships: [{ id: sh.id, rev: sh.rev - 1, release: true }] })).json.error, "ship_not_held");

    // a new owner and a new deed: the old one is void
    sh = (await ok("PUT", path, { rev: sh.rev, owner: "c" + num.Trinity })).ship;
    assert.equal(sh.ownerName, "Trinity One");
    r = await ok("POST", path + "/deed");
    assert.notEqual(r.deed, first);
    assert.equal(r.given, "Trinity One");
    assert.deepEqual((await ok("GET", path)).ship.deeds.map((d) => [d.name, d.valid]), [[first, false], [r.deed, true]]);
    const tr = await claim("Trinity");
    assert.equal(tr.character.containers.find((k) => k.kind === "inventory").items[r.deed], 1);
    assert.equal(tr.ships[0].name, "Logos");

    // docked somewhere whose server is gone: put away
    t.app.db.prepare("UPDATE arp_ships SET state = 1, server = ?, map = 'h9_tsrp_hive', bay = 2 WHERE id = ?").run(A, sh.id);
    sh = (await ok("GET", path)).ship;
    sh = (await ok("PUT", path, { rev: sh.rev, stash: true })).ship;
    assert.deepEqual([sh.state, sh.server, sh.map, sh.bay], [0, null, "", 0]);

    await no(400, "confirm", "POST", path + "/end", { name: "logos" });
    await ok("POST", path + "/end", { name: "Logos" });
    assert.deepEqual(lastLog().cargo.length, 2);
    await no(409, "gone", "PUT", path, { rev: sh.rev + 1, fuel: 1 });
    await release("Trinity");
    assert.deepEqual((await claim("Trinity")).ships, []);
  });

  test("a ship on its way with people aboard is left alone", async () => {
    const { ship } = await ok("POST", "ships", { kind: "Cargo Ship", name: "Osiris" });
    assert.equal(ship.owner, "");
    t.app.db.prepare("INSERT INTO arp_trips (ship_id, from_server, to_server, until) VALUES (?, ?, ?, ?)").run(ship.id, A, A, Math.floor(Date.now() / 1000) + 600);
    await no(409, "flying", "PUT", "ships/" + ship.id, { rev: ship.rev, fuel: 1 });
    await no(409, "flying", "POST", "ships/" + ship.id + "/end", { name: "Osiris" });
  });

  test("a character's name", async () => {
    const path = "characters/" + num.Smith;
    let ch = (await ok("GET", path)).character;
    await no(400, "bad_name", "PUT", path, { rev: ch.rev, name: "" });
    ch = (await ok("PUT", path, { rev: ch.rev, name: "Agent Smith" })).character;
    assert.equal(ch.name, "Agent Smith");
    assert.deepEqual([lastLog().before.name, lastLog().after.name], ["Smith One", "Agent Smith"]);
    assert.equal((await claim("Smith")).character.name, "Agent Smith");
  });
});
