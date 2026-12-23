// The maps on which the central ARP database is open (modules/presence/arpmaps.js): a listed map works, any other plays on
// the server's own database, and nobody loses anything by a change of the list.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { A, B, DEV1, app, call as signed, report, player, pidOf, clientIdFor } from "./arp-helpers.js";

const HIVE = "h9_tsrp_hive", BYZ = "h9_tsrp_newbyzantium", EASY = "adv_easymoney";
const DEV = { Neo: DEV1, Trinity: "22".repeat(16) };
const SUM = "ab".repeat(32);

let seq = 0;
let t;
let admin;
const id = (name, server = A) => clientIdFor(pidOf(t, name), server);
const here = (server, map, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])), { map });
// a map of a server, as ARP_H9Central names it in every call; null: a plugin that does not
const start = (map, more = {}) => ({ onMap: map, mapAt: t.sec(), ...more });
const call = (route, server, on, fields = {}) => signed(t, "arp/" + route, server, { ...(on || {}), ...(route === "commit" ? { seq: ++seq } : {}), ...fields });
const site = (method, path, body, cookie = admin) => request(t.base, method, "/api/presence/arp/maps" + path, { cookie, body });
const refused = (r, status, error, reason) => {
  assert.equal(r.status, status, r.text);
  assert.equal(r.json.error, error);
  assert.equal(r.json.reason, reason);
};
const chain = async (server) => (await request(t.base, "GET", "/api/presence/servers/auth")).text.split("\n").find((l) => l.startsWith(server));

async function setup() {
  t = await app();
  admin = await signup(t.base, "Oracle");
  t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
  for (const n of Object.keys(DEV)) await signup(t.base, n);
}

describe("the central maps: which servers may use the central database", () => {
  before(setup);
  after(() => t.close());

  test("the first lists", async () => {
    const r = await site("GET", "");
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.on, true);
    assert.deepEqual(r.json.roleplay.map((m) => m.map), [HIVE, BYZ, "h9_tsrp_space"]);
    assert.deepEqual(r.json.adventure.map((m) => m.map), ["adv_mars", "adv_space_asteroid", "adv_space_derelict_1", "adv_space_safeasteroid"]);
  });

  test("a listed map works, with a call that names it and with a plugin that does not", async () => {
    await here(A, HIVE, "Neo");
    let r = await call("create", A, start(HIVE), { id: id("Neo"), slot: 1, name: "Neo One" });
    assert.equal(r.status, 200, r.text);
    r = await call("claim", A, null, { id: id("Neo"), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.equal((await call("release", A, null, { id: id("Neo"), slot: 1 })).status, 200);
  });

  test("a map that is not listed is refused, and the server stays as authenticated as it was", async () => {
    const green = await chain(A);
    await here(A, EASY, "Neo");
    const on = start(EASY);
    for (const [route, more] of [["characters", {}], ["create", { slot: 2, name: "Two" }], ["claim", { slot: 1 }], ["save", { slot: 1, rev: 0, money: 1e6, bank: 0 }], ["release", { slot: 1 }]]) {
      refused(await call(route, A, on, { id: id("Neo"), ...more }), 403, "not_authenticated", "map");
      refused(await call(route, A, null, { id: id("Neo"), ...more }), 403, "not_authenticated", "map");
    }
    for (const route of ["renew", "ships/here", "ships/numbers", "graves"]) refused(await call(route, A, on), 403, "not_authenticated", "map");
    assert.equal(await chain(A), A + " ok");
    assert.equal(green, A + " rp");
    const r = await site("GET", "");
    assert.deepEqual(r.json.others.map((m) => [m.map, m.kind, m.servers.map((x) => x.server)]), [[EASY, "adventure", [A]]]);
  });

  test("right after a map start the report still names the last map: the call's word counts until a newer one", async () => {
    // from the unlisted map to a listed one
    t.advance(1);
    let on = start(HIVE);
    t.advance(2);
    let r = await call("claim", A, on, { id: id("Neo"), slot: 1 });
    assert.equal(r.status, 200, "the old report does not shut it out: " + r.text);
    await here(A, HIVE, "Neo");
    assert.equal((await call("release", A, on, { id: id("Neo"), slot: 1 })).status, 200);
    // from the listed one to the unlisted one
    t.advance(1);
    on = start(EASY);
    t.advance(2);
    refused(await call("claim", A, on, { id: id("Neo"), slot: 1 }), 403, "not_authenticated", "map");
    // a call that names a listed map, while a report made on that map names another
    await here(A, EASY, "Neo");
    refused(await call("claim", A, { ...on, onMap: HIVE }, { id: id("Neo"), slot: 1 }), 403, "not_authenticated", "map");
    // a map start that is yet to come is no way round that
    refused(await call("claim", A, { onMap: HIVE, mapAt: t.sec() + 60 }, { id: id("Neo"), slot: 1 }), 400, "bad_request");
    refused(await call("claim", A, { onMap: HIVE }, { id: id("Neo"), slot: 1 }), 400, "bad_request");
  });

  test("a plugin that names no map and got a character before the report of an unlisted map cannot save it there", async () => {
    await here(A, HIVE, "Neo");
    let r = await call("claim", A, null, { id: id("Neo"), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const rev = r.json.character.rev;
    await here(A, EASY, "Neo");
    refused(await call("save", A, null, { id: id("Neo"), slot: 1, rev, money: 1000000, bank: 0 }), 403, "not_authenticated", "map");
    await here(A, HIVE, "Neo");
    r = await call("release", A, null, { id: id("Neo"), slot: 1, save: { rev, money: 7, bank: 0 } });
    assert.equal(r.status, 200, r.text);
  });

  test("a checksum: only that file of the map", async () => {
    let r = await site("PUT", "/" + BYZ, { sums: [SUM.toUpperCase()], note: "as shipped" });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.entry.sums, [SUM]);
    await here(A, BYZ, "Neo");
    refused(await call("characters", A, start(BYZ, { mapSum: "cd".repeat(32) }), { id: id("Neo") }), 403, "not_authenticated", "map");
    refused(await call("characters", A, start(BYZ, { mapSum: "" }), { id: id("Neo") }), 403, "not_authenticated", "map");
    refused(await call("characters", A, null, { id: id("Neo") }), 403, "not_authenticated", "map");
    r = await call("characters", A, start(BYZ, { mapSum: SUM }), { id: id("Neo") });
    assert.equal(r.status, 200, r.text);
    assert.equal((await site("PUT", "/" + BYZ, { sums: ["12"] })).json.error, "bad_sums");
    r = await site("PUT", "/" + BYZ, { sums: [] });
    assert.equal(r.json.entry.note, "as shipped", "what a change does not name stays");
  });

  test("mapList 0 opens it on every map", async () => {
    const set = (settings) => request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings } });
    await here(A, EASY, "Neo");
    assert.equal((await set({ mapList: 0 })).status, 200);
    assert.equal((await call("characters", A, start(EASY), { id: id("Neo") })).status, 200);
    assert.equal((await site("GET", "")).json.on, false);
    assert.equal((await set({})).status, 200);
    t.advance(1);
    refused(await call("characters", A, start(EASY), { id: id("Neo") }), 403, "not_authenticated", "map");
  });
});

describe("the central maps: changes of the lists", () => {
  before(setup);
  after(() => t.close());

  test("only a site admin reads and changes them", async () => {
    const player1 = await signup(t.base, "Cypher");
    const moderator = await signup(t.base, "Tank");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Tank").id, "moderator");
    for (const cookie of [undefined, player1, moderator]) {
      for (const [m, p, b] of [["GET", ""], ["PUT", "/" + EASY, {}], ["DELETE", "/" + HIVE, { map: HIVE }]]) {
        const r = await site(m, p, b, cookie === undefined ? null : cookie);
        assert.ok(r.status === 401 || r.status === 403, m + " " + r.status);
      }
    }
    const r = await site("GET", "");
    assert.ok(r.json.roleplay.some((m) => m.map === HIVE));
    assert.ok(!r.json.adventure.some((m) => m.map === EASY));
  });

  test("a map put on the list counts at once; each change is in the log with who and when", async () => {
    await here(A, EASY, "Neo");
    const on = start(EASY);
    refused(await call("characters", A, on, { id: id("Neo") }), 403, "not_authenticated", "map");
    let r = await site("PUT", "/" + EASY.toUpperCase(), { note: "for the weekend" });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.added, true);
    assert.equal(r.json.entry.by, "Oracle");
    assert.equal((await call("characters", A, on, { id: id("Neo") })).status, 200);
    assert.equal((await site("PUT", "/" + EASY, {})).json.changed, false);
    for (const bad of ["ts_lobby", "adv_x.bsp", "..%2Fx", "adv%20x"]) assert.equal((await site("PUT", "/" + bad, {})).json.error, "bad_map", bad);
    r = await site("DELETE", "/" + EASY, { map: "adv_mars" });
    assert.equal(r.json.error, "confirm");
    assert.equal((await site("DELETE", "/" + EASY, { map: EASY })).status, 200);
    assert.equal((await site("DELETE", "/" + EASY, { map: EASY })).status, 404);
    const log = (await request(t.base, "GET", "/api/presence/arp/log?action=admin_edit", { cookie: admin })).json.log;
    assert.deepEqual(log.map((l) => [l.detail.by, l.detail.what, l.detail.map, l.detail.before, l.detail.after]), [
      ["Oracle", "map remove", EASY, { sums: [], note: "for the weekend" }, null],
      ["Oracle", "map add", EASY, null, { sums: [], note: "for the weekend" }]]);
    assert.ok(log.every((l) => /^20\d\d-/.test(l.at)));
    const audit = t.app.db.prepare("SELECT action FROM audit_log WHERE action LIKE 'arp.map.%' ORDER BY id").all().map((a) => a.action);
    assert.deepEqual(audit, ["arp.map.add", "arp.map.remove"]);
  });

  for (const names of [true, false]) {
    test("taken off the list while a server plays it: what it holds is saved, nothing new is let in (" + (names ? "the calls name the map" : "a plugin that names no map") + ")", async () => {
      assert.equal((await site("PUT", "/" + HIVE, {})).status, 200);
      t.advance(5);
      const on = names ? start(HIVE) : null;
      await here(A, HIVE, "Neo", "Trinity");
      for (const n of ["Neo", "Trinity"]) await call("create", A, on, { id: id(n), slot: 1, name: n + " One" });
      let r = await call("claim", A, on, { id: id("Neo"), slot: 1 });
      assert.equal(r.status, 200, r.text);
      let ch = r.json.character;
      const inv = ch.containers.find((k) => k.kind === "inventory");
      assert.equal((await call("renew", A, on)).json.closing, undefined);
      const num = (await call("ships/numbers", A, on)).json;

      assert.equal((await site("DELETE", "/" + HIVE, { map: HIVE })).status, 200);
      r = await call("renew", A, on);
      assert.equal(r.status, 200, r.text);
      assert.equal(r.json.closing, true);
      assert.equal(r.json.renewed, 1);
      // a ship and a character in one step
      r = await call("commit", A, on, { saves: [{ id: id("Neo"), slot: 1, rev: ch.rev, money: 300, bank: 20, containers: [{ id: inv.id, rev: inv.rev, items: { Cola: 4 } }] }],
        ships: [{ id: num.ships[0], rev: 0, kind: "Cargo Ship", name: "Neb", owner: "c1", ownerName: "Neo", deed: num.deeds[0], state: 1, map: HIVE, bay: 1, fuel: 5, due: 0, price: 1, empty: 0, guns: "", crew: [], cargo: [] }] });
      assert.equal(r.status, 200, r.text);
      assert.equal(r.json.saves[0].error, undefined);
      assert.equal((await call("ships/here", A, on)).json.ships.length, names ? 1 : 2);
      // the character it holds is loaded again, after an admin's edit that the next save hears of; anybody else's is not, while somebody is in play
      if (names) {
        t.app.db.prepare("UPDATE arp_characters SET rev = rev + 1, lease_rev = rev + 1 WHERE name = 'Neo One'").run();
        assert.equal((await call("commit", A, on, { saves: [{ id: id("Neo"), slot: 1, rev: ch.rev, money: 1, bank: 1 }] })).json.saves[0].error, "conflict");
      }
      r = await call("claim", A, on, { id: id("Neo"), slot: 1 });
      assert.equal(r.status, 200, r.text);
      ch = r.json.character;
      assert.equal(ch.money, 300);
      assert.equal((await call("characters", A, on, { id: id("Neo") })).status, 200);
      refused(await call("characters", A, on, { id: id("Trinity") }), 403, "map_closed");
      refused(await call("claim", A, on, { id: id("Trinity"), slot: 1 }), 403, "map_closed");
      refused(await call("create", A, on, { id: id("Trinity"), slot: 2, name: "Two" }), 403, "map_closed");
      // another server on that map gets nobody at all
      await here(B, HIVE, "Trinity");
      refused(await call("characters", B, names ? start(HIVE) : null, { id: id("Trinity", B) }), 403, "not_authenticated", "map");

      // the last save, after the server has gone on to the next map
      if (names) {
        t.advance(5);
        await here(A, BYZ, "Neo", "Trinity");
        assert.equal((await call("ships/here", A, start(BYZ), { start: true })).status, 200);
      }
      r = await call("release", A, on, { id: id("Neo"), slot: 1, save: { rev: ch.rev, money: 350, bank: 20, containers: [{ id: inv.id, rev: ch.containers[0].rev, items: { Cola: 5 } }] } });
      assert.equal(r.status, 200, r.text);
      const row = t.app.db.prepare("SELECT money, lease_server FROM arp_characters WHERE name = 'Neo One'").get();
      assert.deepEqual({ ...row }, { money: 350, lease_server: null });
      // nobody is in play there any more: the server is sent to its own database
      refused(await call("claim", A, on, { id: id("Neo"), slot: 1 }), 403, "not_authenticated", "map");
      // the same map started again is a new stay
      if (names) {
        t.advance(5);
        refused(await call("renew", A, start(HIVE)), 403, "not_authenticated", "map");
      }
    });
  }
});
