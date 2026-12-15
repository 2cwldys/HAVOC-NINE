// The central ships (modules/presence/arpships.js): one ship on every server, saved in one step with the characters that
// take part, held by one server at a time, and deeds that no server can invent.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, B, DEV1 } from "./arp-helpers.js";

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);

const DEV2 = "22".repeat(16);
const DEV3 = "33".repeat(16);

describe("central ships", () => {
  let t;
  let admin;
  const who = {}; // name -> { A, B } ids, slot 1
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const here = async () => {
    await report(t, A, ["Neo", "Trinity", "Smith"].map((n, i) => player(t, n, A, i + 1, [DEV1, DEV2, DEV3][i])));
    await report(t, B, ["Neo", "Trinity", "Smith"].map((n, i) => player(t, n, B, i + 1, [DEV1, DEV2, DEV3][i])));
  };
  const claim = async (name, server) => {
    const r = await call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const ch = r.json.character;
    who[name] = { ch, inv: ch.containers.find((k) => k.kind === "inventory"), server };
    return r.json;
  };
  // the fields of a character's save, with what is to change
  const save = (name, money, items, more = {}) => {
    const w = who[name];
    return { id: id(name, w.server), slot: 1, rev: w.ch.rev, money, bank: w.ch.bank, containers: [{ id: w.inv.id, rev: w.inv.rev, items }], ...more };
  };
  const took = (r) => {
    for (const sv of r.json.saves) {
      const w = Object.values(who).find((x) => x.ch.slot === sv.slot && id(x.name || Object.keys(who).find((n) => who[n] === x), x.server) === sv.id);
      w.ch.rev = sv.rev;
      w.inv.rev = sv.containers.find((k) => k.id === w.inv.id).rev;
    }
  };
  const ship = (v, more = {}) => ({
    id: v.id, rev: v.rev, kind: v.kind, name: v.name, owner: v.owner, ownerName: v.ownerName, deed: v.deed, state: v.state, map: v.map, bay: v.bay, fuel: v.fuel,
    due: v.due, price: v.price, empty: v.empty, guns: v.guns, crew: v.crew, cargo: v.cargo, ...more,
  });
  let sh; // the ship as it was last answered or written
  let num;

  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    for (const n of ["Neo", "Trinity", "Smith"]) await signup(t.base, n);
    await here();
    for (const n of ["Neo", "Trinity", "Smith"]) {
      const r = await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      assert.equal(r.status, 200, r.text);
      await claim(n, A);
    }
    const r = await call(t, "arp/commit", A, { saves: [save("Neo", 700000, { "Ship Fuel": 4 }), save("Trinity", 100, {})] });
    assert.equal(r.status, 200, r.text);
    took(r);
  });
  after(async () => {
    await t.close();
  });

  test("numbers: a few for each server, the same ones until they are used", async () => {
    const a = (await call(t, "arp/ships/numbers", A)).json;
    assert.equal(a.ships.length, 8);
    assert.deepEqual((await call(t, "arp/ships/numbers", A)).json, a);
    const b = (await call(t, "arp/ships/numbers", B)).json;
    assert.ok(!b.ships.some((n) => a.ships.includes(n)) && !b.deeds.some((n) => a.deeds.includes(n)));
    num = { a, b };
  });

  test("bought: the money, the ship and its deed in one step", async () => {
    const deed = "Ship Deed H9-" + String(num.a.deeds[0]).padStart(4, "0");
    const fresh = { id: num.a.ships[0], rev: 0, kind: "Cargo Ship", name: "Nebuchadnezzar", owner: "c" + who.Neo.ch.id, ownerName: "Neo One", deed: num.a.deeds[0], state: 1, map: "h9_tsrp_hive", bay: 1,
      fuel: 0, due: 0, price: 500000, empty: 0, guns: "", crew: [], cargo: [] };
    // B cannot use A's numbers
    let r = await call(t, "arp/commit", B, { ships: [fresh] });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "ship_not_held");
    r = await call(t, "arp/commit", A, { ships: [{ ...fresh, deed: num.b.deeds[0] }] });
    assert.equal(r.json.error, "bad_deed");
    r = await call(t, "arp/commit", A, { saves: [save("Neo", 200000, { "Ship Fuel": 4, [deed]: 1 })], ships: [fresh] });
    assert.equal(r.status, 200, r.text);
    took(r);
    r = await call(t, "arp/ships/list", A, { id: id("Neo", A), slot: 1 });
    assert.equal(r.json.ships.length, 1);
    sh = r.json.ships[0];
    assert.equal(sh.server, A);
    assert.equal(sh.held.server, A);
    assert.equal(sh.rev, 2);
    // the number is used: another takes its place
    const again = (await call(t, "arp/ships/numbers", A)).json;
    assert.ok(!again.ships.includes(fresh.id) && again.ships.length === 8 && !again.deeds.includes(fresh.deed));
    num.a = again;
    num.deed = deed;
  });

  test("into the hold: player and ship together, or neither", async () => {
    const deed = { [num.deed]: 1 };
    // the ship's part names a rev that is not there: the player's is not written either
    let r = await call(t, "arp/commit", A, { saves: [save("Neo", 200000, { "Ship Fuel": 1, ...deed })], ships: [ship(sh, { rev: 999, cargo: [[0, 0, "Ship Fuel", 3]] })] });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "ship_not_held");
    assert.equal(r.json.ship, sh.id);
    let now = (await call(t, "arp/claim", A, { id: id("Neo", A), slot: 1 })).json;
    assert.equal(now.character.containers[0].items["Ship Fuel"], 4);
    assert.equal(now.ships.length, 1);
    // a character that cannot be written says so in its place, and the others are written
    r = await call(t, "arp/commit", A, { saves: [{ ...save("Neo", 5, {}), rev: 999 }, save("Trinity", 100, { Soda: 1 })] });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].error, "conflict");
    r.json.saves.shift();
    took(r);
    r = await call(t, "arp/commit", A, { saves: [save("Trinity", 100, {})] });
    took(r);
    r = await call(t, "arp/commit", A, { saves: [save("Neo", 200000, { "Ship Fuel": 1, ...deed })], ships: [ship(sh, { cargo: [[0, 0, "Ship Fuel", 3]] })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    sh = { ...sh, rev: r.json.ships[0].rev, cargo: [[0, 0, "Ship Fuel", 3]] };
  });

  test("a bench set down aboard: it leaves the player and joins the ship in one step, and goes wherever the ship goes", async () => {
    let r = await call(t, "arp/commit", A, { saves: [save("Trinity", 100, { "Crafting Bench": 1 })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    const bench = [1, "craft", "c" + who.Trinity.ch.id, "Trinity One", 120, -64, 8, 90];
    for (const bad of [[0, ...bench.slice(1)], [1, "Craft!", ...bench.slice(2)], [1, "craft", "Trinity", ...bench.slice(3)], [...bench.slice(0, 7), 360], [...bench.slice(0, 4), 70000, -64, 8, 90]]) {
      r = await call(t, "arp/commit", A, { saves: [save("Trinity", 100, {})], ships: [ship(sh, { benches: [bad] })] });
      assert.equal(r.status, 400, JSON.stringify(bad));
    }
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { benches: [bench, bench] })] });
    assert.equal(r.status, 400);
    r = await call(t, "arp/commit", A, { saves: [save("Trinity", 100, {})], ships: [ship(sh, { benches: [bench] })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    sh.rev = r.json.ships[0].rev;
    let v = (await call(t, "arp/ships/here", A)).json.ships[0];
    assert.deepEqual(v.benches, [bench]);
    assert.equal((await claim("Trinity", A)).character.containers.find((k) => k.kind === "inventory").items["Crafting Bench"], undefined);
    // a commit without benches (an older plugin) leaves them; the ship's other server sees them with the ship
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { fuel: v.fuel })] });
    assert.equal(r.status, 200, r.text);
    sh.rev = r.json.ships[0].rev;
    assert.deepEqual((await call(t, "arp/ships/list", A, { id: id("Neo", A), slot: 1 })).json.ships[0].benches, [bench]);
    // turned where it stands, then packed up: the item is back and the bench gone, together
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { benches: [[...bench.slice(0, 7), 180]] })] });
    assert.equal(r.status, 200, r.text);
    sh.rev = r.json.ships[0].rev;
    r = await call(t, "arp/commit", A, { saves: [save("Trinity", 100, { "Crafting Bench": 1 })], ships: [ship(sh, { benches: [] })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    sh.rev = r.json.ships[0].rev;
    v = (await call(t, "arp/ships/here", A)).json.ships[0];
    assert.deepEqual(v.benches, []);
    assert.equal(t.app.db.prepare("SELECT benches FROM arp_ships WHERE id = ?").get(sh.id).benches, null);
    const logged = t.app.db.prepare("SELECT detail FROM arp_log WHERE action = 'ship_save' ORDER BY id").all().map((l) => JSON.parse(l.detail)).filter((d) => d.benches !== undefined);
    assert.deepEqual(logged.map((d) => d.benches), ["1:craft:c" + who.Trinity.ch.id, "1:craft:c" + who.Trinity.ch.id, ""]);
    // one more aboard, for the scuttling below
    r = await call(t, "arp/commit", A, { saves: [save("Trinity", 100, {})], ships: [ship(sh, { benches: [bench] })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    sh.rev = r.json.ships[0].rev;
  });

  test("commits need not wait for each other's answers; one that was overtaken changes nothing", async () => {
    const old = ship(sh); // the rev of before all of them
    const at = seq;
    seq += 4;
    let r = await call(t, "arp/commit", A, { seq: at + 1, ships: [{ ...old, fuel: 10, note: "Neo loaded fuel" }] });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/commit", A, { seq: at + 2, ships: [{ ...old, fuel: 20 }] });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/commit", A, { seq: at + 4, ships: [{ ...old, fuel: 40 }] });
    assert.equal(r.status, 200, r.text);
    // the overtaken one: its ship is left out, and the player in it is written all the same
    r = await call(t, "arp/commit", A, { seq: at + 3, saves: [save("Trinity", 101, {})], ships: [{ ...old, fuel: 30 }] });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.ships[0].skipped, true);
    assert.equal(r.json.saves[0].skipped, undefined);
    took(r);
    sh = (await call(t, "arp/ships/here", A)).json.ships[0];
    assert.equal(sh.fuel, 40);
    // the same for a character: three saves in a row from one read, then an admin's edit ends that
    const was = save("Neo", 1, { "Ship Fuel": 1, [num.deed]: 1 });
    for (const money of [199990, 199995, 200000]) {
      r = await call(t, "arp/commit", A, { saves: [{ ...was, money }] });
      assert.equal(r.status, 200, r.text);
    }
    r = await request(t.base, "PUT", "/api/presence/arp/admin/characters/" + who.Neo.ch.id, { cookie: admin, body: { rev: r.json.saves[0].rev, bank: 7 } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/commit", A, { saves: [{ ...was, money: 5 }] });
    assert.equal(r.json.saves[0].error, "conflict");
    const got = await claim("Neo", A);
    assert.equal(got.character.bank, 7);
    assert.equal(got.character.money, 200000);
    // what was read before the claim is out of date
    r = await call(t, "arp/commit", A, { saves: [{ ...was, money: 6 }] });
    assert.equal(r.json.saves[0].error, "conflict");
    assert.equal(got.member, "c" + who.Neo.ch.id);
    assert.match(got.account, /^a\d+$/);
    assert.equal((await signed(t, "arp/commit", A, { saves: [was] })).status, 400);
    // a last save that lets her go, and one from before it that comes after it
    const tr = save("Trinity", 150, {});
    const late = ++seq;
    r = await call(t, "arp/commit", A, { saves: [{ ...tr, money: 160, release: true }] });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/commit", A, { seq: late, saves: [tr] });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].skipped, true);
    assert.equal((await claim("Trinity", A)).character.money, 160);
  });

  test("what only changes hands is not created: a commit counts its parts together", async () => {
    const flow = () => t.app.db.prepare("SELECT COALESCE(SUM(items), 0) AS n FROM arp_flow WHERE server = ?").get(A).n;
    const was = flow();
    let r = await call(t, "arp/commit", A, { saves: [save("Neo", 200000, { "Ship Fuel": 4, [num.deed]: 1 })], ships: [ship(sh, { cargo: [] })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    sh = { ...sh, rev: r.json.ships[0].rev, cargo: [] };
    assert.equal(flow(), was);
  });

  test("crew see the ship, on the server it is on and on others; strangers do not", async () => {
    let r = await call(t, "arp/ships/find", A, { id: id("Neo", A), text: "trinity" });
    assert.equal(r.status, 200, r.text);
    const member = r.json.member;
    assert.equal((await call(t, "arp/ships/find", A, { id: id("Neo", A), text: "nobody" })).status, 404);
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { crew: [[member, "Trinity", 9]] })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev, crew: [[member, "Trinity", 9]] };
    r = await call(t, "arp/release", A, { id: id("Trinity", A), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const got = await claim("Trinity", B);
    assert.equal(got.ships.length, 1);
    assert.equal(got.ships[0].serverName, "Hive");
    assert.equal((await call(t, "arp/ships/list", A, { id: id("Smith", A), slot: 1 })).json.ships.length, 0);
    r = await call(t, "arp/ships/claim", A, { id: id("Smith", A), slot: 1, ship: sh.id });
    assert.equal(r.status, 404);
  });

  test("a ship another server has is asked for, and comes once that one lets it go", async () => {
    let r = await call(t, "arp/ships/claim", B, { id: id("Trinity", B), slot: 1, ship: sh.id, ask: true });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "elsewhere");
    // B has no say over it meanwhile
    r = await call(t, "arp/commit", B, { ships: [ship(sh, { fuel: 99 })] });
    assert.equal(r.json.error, "ship_not_held");
    r = await call(t, "arp/renew", A);
    assert.equal(r.json.ships, 1);
    assert.deepEqual(r.json.wanted, [{ ship: sh.id, by: B, name: "Port", who: t.app.db.prepare("SELECT c.name FROM arp_characters c JOIN accounts a ON a.id = c.account_id WHERE a.username = 'Trinity' AND c.slot = 1").get().name }]);
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { state: 0, map: "", bay: 0, release: true })] });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual((await call(t, "arp/renew", A)).json.wanted, []);
    r = await call(t, "arp/ships/claim", B, { id: id("Trinity", B), slot: 1, ship: sh.id });
    assert.equal(r.status, 200, r.text);
    sh = r.json.ship;
    assert.equal(sh.state, 0);
    assert.equal(sh.server, null);
    assert.equal(sh.fuel, 40);
    r = await call(t, "arp/commit", B, { ships: [ship(sh, { state: 1, map: "h9_tsrp_spaceport", bay: 2 })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev, state: 1, map: "h9_tsrp_spaceport", bay: 2 };
    // A's late commit changes nothing
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { fuel: 1000 })] });
    assert.equal(r.json.error, "ship_not_held");
  });

  test("who may not stash a ship cannot have it called away, and stashed only means stashed", async () => {
    // Neo owns it and is in play on A, the ship is docked at B
    let r = await call(t, "arp/ships/claim", A, { id: id("Neo", A), slot: 1, ship: sh.id, ask: "stashed" });
    assert.equal(r.status, 409);
    assert.equal(r.json.asked, false, "it is docked");
    assert.deepEqual((await call(t, "arp/renew", B)).json.wanted, []);
    const member = sh.crew[0][0];
    r = await call(t, "arp/commit", B, { ships: [ship(sh, { crew: [[member, "Trinity", 1]] })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev };
    await call(t, "arp/release", B, { id: id("Trinity", B), slot: 1 });
    await claim("Trinity", A);
    r = await call(t, "arp/ships/claim", A, { id: id("Trinity", A), slot: 1, ship: sh.id, ask: true });
    assert.equal(r.json.error, "elsewhere");
    assert.equal(r.json.asked, false, "she may only come aboard");
    assert.deepEqual((await call(t, "arp/renew", B)).json.wanted, []);
  });

  test("off the crew, while another server has the ship", async () => {
    // the ship is docked at B, its owner Neo is in play on A, and so is Trinity of its crew
    const member = sh.crew[0][0];
    const off = (name, server, more = {}) => call(t, "arp/ships/crewoff", server, { id: id(name, server), slot: 1, ship: sh.id, member, ...more });
    const crew = () => t.app.db.prepare("SELECT member, rights FROM arp_ship_crew WHERE ship_id = ?").all(sh.id).map((w) => ({ ...w }));
    const rows = () => t.app.db.prepare("SELECT count(*) AS n FROM arp_ship_off").get().n;
    const old = [[member, "Trinity", 1]];
    assert.equal((await off("Trinity", A)).json.error, "no_right");
    assert.equal((await off("Smith", A)).json.error, "no_right");
    assert.equal((await off("Neo", A, { member: "x1" })).status, 400);
    assert.equal((await off("Neo", A, { ship: 99999 })).status, 404);
    assert.deepEqual((await call(t, "arp/renew", B)).json.off, []);
    let r = await off("Neo", A);
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.off, r.json.ended, r.json.ship.crew], [true, false, []]);
    assert.equal(r.json.ship.held.server, B, "the ship stays where it is");
    assert.equal((await call(t, "arp/ships/list", A, { id: id("Trinity", A), slot: 1 })).json.ships.length, 0);
    assert.equal((await off("Neo", A)).json.off, false, "he is off already");

    // B still has her in its list: its commit is written without her, and everything else in it counts
    assert.deepEqual((await call(t, "arp/renew", B)).json.off, [{ ship: sh.id, member }]);
    assert.deepEqual((await call(t, "arp/renew", A)).json.off, []);
    r = await call(t, "arp/commit", B, { ships: [ship(sh, { crew: old, fuel: 43 })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev };
    assert.deepEqual(crew(), []);
    assert.equal(t.app.db.prepare("SELECT fuel FROM arp_ships WHERE id = ?").get(sh.id).fuel, 43);
    // a commit without her: B knows, and can take her in again
    r = await call(t, "arp/commit", B, { ships: [ship(sh, { crew: [] })] });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual((await call(t, "arp/renew", B)).json.off, []);
    r = await call(t, "arp/commit", B, { ships: [ship({ ...sh, rev: r.json.ships[0].rev }, { crew: old })] });
    sh = { ...sh, rev: r.json.ships[0].rev };
    assert.deepEqual(crew(), [{ member, rights: 1 }]);

    // a map's start on B reads the crew as it is
    assert.equal((await off("Neo", A)).json.off, true);
    assert.equal(rows(), 1);
    r = await call(t, "arp/ships/here", B, { start: true });
    const is = r.json.ships.find((x) => x.id === sh.id);
    assert.deepEqual(is.crew, []);
    assert.equal(rows(), 0);
    r = await call(t, "arp/commit", B, { ships: [ship({ ...sh, rev: is.rev }, { crew: old })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev };
    assert.deepEqual(crew(), [{ member, rights: 1 }]);

    // and what B was to be told ends when the ship goes to another server
    await off("Neo", A);
    assert.equal(rows(), 1);
    r = await call(t, "arp/commit", B, { ships: [ship(sh, { crew: old, state: 0, map: "", bay: 0, release: true })] });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(crew(), []);
    assert.equal(rows(), 0);
    // the server that has it uses its own list
    r = await call(t, "arp/ships/claim", A, { id: id("Neo", A), slot: 1, ship: sh.id });
    assert.equal(r.status, 200, r.text);
    assert.equal((await off("Neo", A)).json.error, "is_here");
    r = await call(t, "arp/commit", A, { ships: [ship(r.json.ship, { crew: old, release: true })] });
    assert.equal(r.status, 200, r.text);
    await call(t, "arp/release", A, { id: id("Trinity", A), slot: 1 });
    await claim("Trinity", B);
    r = await call(t, "arp/ships/claim", B, { id: id("Trinity", B), slot: 1, ship: sh.id });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/commit", B, { ships: [ship(r.json.ship, { state: 1, map: sh.map, bay: sh.bay })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev };
    await call(t, "arp/release", B, { id: id("Trinity", B), slot: 1 });
    await claim("Trinity", A);
  });

  test("the list in the middle of a map leaves a commit on its way valid; a map's start does not", async () => {
    const before = sh.rev;
    let r = await call(t, "arp/commit", B, { ships: [ship(sh, { fuel: 44 })] });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/ships/here", B, {});
    assert.equal(r.json.ships.find((x) => x.id === sh.id).kept, true);
    r = await call(t, "arp/commit", B, { ships: [ship({ ...sh, rev: before }, { fuel: 45 })] });
    assert.equal(r.status, 200, r.text);
    await call(t, "arp/ships/here", B, { start: true });
    r = await call(t, "arp/commit", B, { ships: [ship({ ...sh, rev: before }, { fuel: 46 })] });
    assert.equal(r.json.error, "ship_not_held");
    r = await call(t, "arp/ships/here", B, { start: true });
    const is = r.json.ships.find((x) => x.id === sh.id);
    assert.equal(is.fuel, 45);
    sh = { ...sh, rev: is.rev, fuel: 45 };
  });

  test("a hold that ran out still writes while nobody else has taken the thing", async () => {
    t.advance(4000); // havoc9.org was away for an hour
    await here();
    let r = await call(t, "arp/commit", B, { ships: [ship(sh, { fuel: 41 })] });
    assert.equal(r.status, 200, r.text);
    sh = { ...sh, rev: r.json.ships[0].rev, fuel: 41 };
    r = await call(t, "arp/commit", A, { saves: [save("Trinity", 77, {})] });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].error, undefined, r.text);
    took(r);
    assert.equal((await call(t, "arp/renew", B)).json.ships, 1);
    // taken by another server: what the first one has is out of date
    t.advance(4000);
    await here();
    await claim("Trinity", B);
    who.Trinity.server = A;
    r = await call(t, "arp/commit", A, { saves: [save("Trinity", 99, {})] });
    assert.equal(r.json.saves[0].error, "not_leased");
    who.Trinity.server = B;
    assert.equal((await claim("Trinity", B)).character.money, 77);
    await call(t, "arp/release", B, { id: id("Trinity", B), slot: 1 });
    await claim("Trinity", A);
    assert.equal((await call(t, "arp/renew", B)).json.ships, 1);
  });

  test("a server that stops loses the ship to whoever recalls it; one that comes back in time has it again", async () => {
    t.advance(400); // B's hold runs out
    await here();
    let r = await call(t, "arp/ships/here", B);
    assert.deepEqual(r.json.ships.map((x) => x.id), [sh.id]);
    t.advance(400);
    await here();
    await claim("Neo", A);
    r = await call(t, "arp/ships/claim", A, { id: id("Neo", A), slot: 1, ship: sh.id });
    assert.equal(r.status, 200, r.text);
    sh = r.json.ship;
    assert.equal(sh.state, 1);
    assert.equal(sh.server, B);
    // recalled: it still stands at B until then, and B does not get it back
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { state: 2, due: t.sec() + 180 })] });
    assert.equal(r.status, 200, r.text);
    sh = (await call(t, "arp/ships/list", A, { id: id("Neo", A), slot: 1 })).json.ships[0];
    assert.equal(sh.server, B);
    assert.deepEqual((await call(t, "arp/ships/here", B)).json.ships, []);
  });

  test("a commit whose answer was lost is sent again: a new ship, and one that was let go", async () => {
    const n = (await call(t, "arp/ships/numbers", B)).json;
    const fresh = { id: n.ships[0], rev: 0, kind: "Cargo Ship", name: "Twice", owner: "", ownerName: "", deed: n.deeds[0], state: 0, map: "", bay: 0, fuel: 0, due: 0, price: 1, empty: 0, guns: "", crew: [], cargo: [] };
    let r = await call(t, "arp/commit", B, { ships: [fresh] });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/commit", B, { ships: [{ ...fresh, name: "Twice Over" }] });
    assert.equal(r.status, 200, r.text);
    const go = { ...fresh, rev: r.json.ships[0].rev, name: "Twice Over", release: true };
    r = await call(t, "arp/commit", B, { ships: [go] });
    assert.equal(r.status, 200, r.text);
    for (const again of [go, { id: go.id, release: true }]) {
      r = await call(t, "arp/commit", B, { ships: [again] });
      assert.equal(r.status, 200, r.text);
      assert.equal(r.json.ships[0].skipped, true);
    }
    r = await call(t, "arp/commit", B, { ships: [{ ...go, release: undefined }] });
    assert.equal(r.json.error, "ship_not_held");
  });

  test("a deed cannot be invented, copied or kept once it is void", async () => {
    await claim("Smith", B);
    // B never had the deed in its game since Neo took it to A
    let r = await call(t, "arp/commit", B, { saves: [save("Smith", 5, { [num.deed]: 1, Rope: 2 })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    let got = await claim("Smith", B);
    assert.deepEqual(got.character.containers[0].items, { Rope: 2 });
    assert.equal(got.ships.length, 0);
    // on A, where it is, it changes hands: whoever has it has a say over the ship
    await call(t, "arp/release", B, { id: id("Smith", B), slot: 1 });
    await claim("Smith", A);
    r = await call(t, "arp/commit", A, { saves: [save("Neo", 200000, { "Ship Fuel": 4 }), save("Smith", 5, { [num.deed]: 1, Rope: 2 })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    assert.equal((await call(t, "arp/ships/list", A, { id: id("Smith", A), slot: 1 })).json.ships.length, 1);
    r = await call(t, "arp/commit", A, { saves: [save("Smith", 5, { [num.deed]: 7, Rope: 2 })] });
    took(r);
    got = await claim("Smith", A);
    assert.equal(got.character.containers[0].items[num.deed], 1);
    // the owner has a new one made: the old one is void and goes with the next save
    const fresh = "Ship Deed H9-" + String(num.a.deeds[0]).padStart(4, "0");
    r = await call(t, "arp/commit", A, { saves: [save("Neo", 195000, { "Ship Fuel": 4, [fresh]: 1 })], ships: [ship(sh, { deed: num.a.deeds[0] })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    sh = { ...sh, rev: r.json.ships[0].rev, deed: num.a.deeds[0] };
    assert.equal((await call(t, "arp/ships/list", A, { id: id("Smith", A), slot: 1 })).json.ships.length, 0);
    r = await call(t, "arp/commit", A, { saves: [save("Smith", 5, { [num.deed]: 1, Rope: 2 })] });
    assert.equal(r.status, 200, r.text);
    took(r);
    got = await claim("Smith", A);
    assert.deepEqual(got.character.containers[0].items, { Rope: 2 });
    num.deed = fresh;
  });

  test("a character that owns a ship is not deleted", async () => {
    const r = await call(t, "arp/delete", A, { id: id("Neo", A), slot: 1, name: "Neo One" });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "has_ships");
  });

  test("checked, never believed", async () => {
    for (const bad of [{ fuel: -1 }, { state: 8 }, { owner: "c0" }, { owner: "root" }, { name: "" }, { name: "a\nb" }, { crew: [["x", "y", 1]] }, { cargo: [[0, 0, "Soda", 0]] }, { cargo: [[0, 0, "Söda", 1]] }, { bay: 1.5 }]) {
      const r = await call(t, "arp/commit", A, { ships: [ship(sh, bad)] });
      assert.equal(r.status, 400, JSON.stringify(bad) + " " + r.text);
    }
    let r = await call(t, "arp/commit", A, { ships: [ship(sh), ship(sh)] });
    assert.equal(r.status, 400);
    r = await call(t, "arp/commit", A, {});
    assert.equal(r.status, 400);
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { cargo: [[0, 0, "Gold Bar", 900000]] })] });
    assert.equal(r.json.error, "limit");
  });

  test("site admins see the ships and can end a hold; members cannot", async () => {
    let r = await request(t.base, "GET", "/api/presence/arp/admin/ships?q=nebu", { cookie: admin });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.ships.map((x) => x.id), [sh.id]);
    r = await request(t.base, "GET", "/api/presence/arp/admin/ships/" + sh.id, { cookie: admin });
    assert.deepEqual(r.json.ship.deeds.map((d) => d.valid), [false, true]);
    assert.equal(r.json.ship.held.server, A);
    const member = (await request(t.base, "POST", "/api/login", { body: { username: "Neo", password: "correct horse battery staple" } })).cookie;
    for (const cookie of [member, undefined]) {
      assert.ok([401, 403].includes((await request(t.base, "GET", "/api/presence/arp/admin/ships/" + sh.id, { cookie })).status));
      assert.ok([401, 403].includes((await request(t.base, "POST", "/api/presence/arp/admin/ships/" + sh.id + "/release", { cookie, body: {} })).status));
    }
    r = await request(t.base, "POST", "/api/presence/arp/admin/ships/" + sh.id + "/release", { cookie: admin, body: {} });
    assert.equal(r.json.released, true, r.text);
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { fuel: 77 })] });
    assert.equal(r.json.error, "ship_not_held");
    r = await call(t, "arp/ships/claim", A, { id: id("Neo", A), slot: 1, ship: sh.id });
    assert.equal(r.status, 200, r.text);
  });

  test("scuttled: cargo, crew and deed are gone, and so is the number", async () => {
    let r = await call(t, "arp/commit", A, { ships: [ship(sh, { state: 0, credit: 5 })] });
    assert.equal(r.status, 400);
    const bank = (await claim("Neo", A)).character.bank;
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { state: 9, credit: 50000 })] });
    assert.equal(r.status, 200, r.text);
    assert.equal((await claim("Neo", A)).character.bank, bank + 50000);
    assert.equal((await claim("Neo", A)).character.bank, bank + 50000);
    assert.equal((await call(t, "arp/ships/list", A, { id: id("Neo", A), slot: 1 })).json.ships.length, 0);
    r = await call(t, "arp/commit", A, { ships: [ship(sh, { state: 0 })] });
    assert.equal(r.status, 404);
    assert.equal(t.app.db.prepare("SELECT count(*) AS n FROM arp_ship_crew").get().n, 0);
    assert.equal(t.app.db.prepare("SELECT benches FROM arp_ships WHERE id = ?").get(sh.id).benches, null);
  });
});
