// Faults of the central store and their repair, its tables, and a character as it was (modules/presence/arpcheck.js; tools\central_debug).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call, report, player, pidOf, clientIdFor, A, DEV1 } from "./arp-helpers.js";

const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16) };
const NAMES = Object.keys(DEV);

describe("site admins check and repair the central store", () => {
  let t;
  let admin;
  let member;
  const num = {};
  const id = (name) => clientIdFor(pidOf(t, name), A);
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
  const sql = (text, ...a) => t.app.db.prepare(text).run(...a);
  const row = (text, ...a) => t.app.db.prepare(text).get(...a);
  const found = async (kind) => (await ok("GET", "check")).problems.filter((p) => p.kind === kind);
  const lastLog = () => JSON.parse(row("SELECT detail FROM arp_log WHERE action = 'admin_edit' ORDER BY id DESC LIMIT 1").detail);
  // breaks something, sees that it is found once, repairs it, and sees that it is gone
  const mends = async (kind, key) => {
    const p = await found(kind);
    assert.deepEqual(p.map((x) => x.key), [String(key)], kind + ": " + JSON.stringify(p));
    assert.ok(p[0].fix, kind);
    await ok("POST", "check/fix", { kind, key: p[0].key });
    assert.equal(lastLog().by, "Boss");
    assert.equal(lastLog().fault, kind);
    assert.deepEqual(await found(kind), [], kind + " is still there");
    await no(404, "not_there", "POST", "check/fix", { kind, key: p[0].key });
    return p[0];
  };
  const load = async (name) => {
    const r = await call(t, "arp/claim", A, { id: id(name), slot: 1 });
    assert.equal(r.status, 200, r.text);
    return r.json.character;
  };
  const save = async (name, money, bank, items) => {
    const ch = await load(name);
    const k = ch.containers.find((x) => x.kind === "inventory");
    const r = await call(t, "arp/save", A, { id: id(name), slot: 1, rev: ch.rev, money, bank, containers: [{ id: k.id, rev: k.rev, items }] });
    assert.equal(r.status, 200, r.text);
  };
  const release = (name) => call(t, "arp/release", A, { id: id(name), slot: 1 });
  const ship = async (name, owner) => (await ok("POST", "ships", { kind: "Cargo Ship", name, owner, price: 500000, fuel: 10 })).ship;

  before(async () => {
    t = await app();
    for (const n of [...NAMES, "Boss"]) await signup(t.base, n);
    sql("UPDATE accounts SET role = 'admin' WHERE username = 'Boss'");
    const login = async (username) => (await request(t.base, "POST", "/api/login", { body: { username, password: "correct horse battery staple" } })).cookie;
    admin = await login("Boss");
    member = await login("Neo");
    await report(t, A, NAMES.map((n, i) => player(t, n, A, i + 1, DEV[n])));
    for (const n of NAMES) {
      assert.equal((await call(t, "arp/create", A, { id: id(n), slot: 1, name: n + " One" })).status, 200);
      num[n] = row("SELECT id FROM arp_characters WHERE name = ?", n + " One").id;
    }
  });
  after(async () => {
    await t.close();
  });

  test("only for site admins", async () => {
    for (const [method, path] of [["GET", "check"], ["POST", "check/fix"], ["GET", "tables"], ["GET", "tables/arp_owed"], ["DELETE", "tables/arp_owed/1"], ["POST", "owed"], ["DELETE", "flow/" + A],
      ["GET", "gains"], ["GET", "characters/1/past?log=1"], ["POST", "characters/1/past"], ["POST", "log/1/back"]])
      for (const cookie of [member, null]) {
        const r = await ask(method, path, {}, cookie);
        assert.ok([401, 403].includes(r.status), method + " " + path + " " + r.status);
      }
  });

  test("a sound store has no faults", async () => {
    const s = await ship("Nebuchadnezzar", "c" + num.Neo);
    await ok("POST", "factions", { name: "Red Pill", leader: num.Trinity, bank: 900 });
    const r = await ok("GET", "check");
    assert.deepEqual(r.problems, []);
    assert.equal(r.looked.characters, 3);
    assert.equal(r.looked.ships, 1);
    assert.equal(r.looked.factions, 1);
    assert.ok(r.looked.checks.length > 15);
    assert.equal(s.fuel, 10);
  });

  test("characters", async () => {
    sql("UPDATE arp_characters SET data = '{oops' WHERE id = ?", num.Neo);
    await mends("character data", num.Neo);
    assert.equal(lastLog().data, "{oops");
    assert.equal((await load("Neo")).name, "Neo One");

    sql("DELETE FROM arp_containers WHERE character_id = ? AND kind = 'bank'", num.Neo);
    await mends("character containers", num.Neo + " bank");
    assert.ok((await load("Neo")).containers.some((k) => k.kind === "bank"));

    await save("Neo", 100, 0, { "Soda Can": 3 });
    const extra = Number(sql("INSERT INTO arp_containers (kind, character_id, created_at) VALUES ('inventory', ?, 1)", num.Neo).lastInsertRowid);
    sql("INSERT INTO arp_items (container_id, item, num) VALUES (?, 'Soda Can', 2), (?, 'Bread', 1)", extra, extra);
    await mends("character containers twice", num.Neo + " inventory");
    assert.deepEqual((await load("Neo")).containers.filter((k) => k.kind === "inventory").map((k) => k.items), [{ Bread: 1, "Soda Can": 5 }]);

    const inv = row("SELECT id FROM arp_containers WHERE character_id = ? AND kind = 'inventory'", num.Neo).id;
    const r = sql("INSERT INTO arp_items (container_id, item, num) VALUES (?, ?, 1)", inv, "x".repeat(60));
    await mends("item", r.lastInsertRowid);

    sql("UPDATE arp_characters SET lease_server = ?, lease_until = ? WHERE id = ?", A, t.sec() - 3 * 86400, num.Smith);
    await mends("old hold", num.Smith);
    assert.equal(row("SELECT lease_server FROM arp_characters WHERE id = ?", num.Smith).lease_server, null);
    await release("Neo");
  });

  test("ships", async () => {
    const s = row("SELECT * FROM arp_ships WHERE name = 'Nebuchadnezzar'").id;
    sql("UPDATE arp_ships SET owner_name = 'Mr. Anderson' WHERE id = ?", s);
    await mends("ship's owner renamed", s);

    sql("INSERT INTO arp_ship_crew (ship_id, member, name, rights) VALUES (?, 'c9999', 'Cypher', 1)", s);
    // while a server has the ship, it is not changed
    sql("UPDATE arp_ships SET lease_server = ?, lease_until = ? WHERE id = ?", A, t.sec() + 100, s);
    await no(409, "held", "POST", "check/fix", { kind: "crew that is gone", key: s + " c9999" });
    assert.ok(row("SELECT 1 FROM arp_ship_crew WHERE member = 'c9999'"));
    sql("UPDATE arp_ships SET lease_server = NULL, lease_until = NULL WHERE id = ?", s);
    await mends("crew that is gone", s + " c9999");

    const o = (await ship("Logos", "c" + num.Trinity)).id;
    sql("UPDATE arp_ships SET state = 1, server = ?, map = 'h9_tsrp_hive', bay = 1 WHERE id IN (?, ?)", A, s, o);
    await mends("two ships in a bay", o);
    assert.deepEqual({ ...row("SELECT state, server, bay FROM arp_ships WHERE id = ?", o) }, { state: 0, server: null, bay: 0 });
    sql("UPDATE arp_ships SET server = NULL WHERE id = ?", s);
    await mends("ship at no port", s);

    // a deed that is there twice: both are void, and the owner has the new one
    const deed = "Ship Deed H9-" + String(row("SELECT deed FROM arp_ships WHERE id = ?", s).deed).padStart(4, "0");
    sql("INSERT INTO arp_items (container_id, item, num) SELECT id, ?, 1 FROM arp_containers WHERE character_id IN (?, ?) AND kind = 'inventory'", deed, num.Smith, num.Trinity);
    await mends("deed", s);
    assert.equal(lastLog().given, "Neo One");
    assert.notEqual(lastLog().after, deed);

    sql("UPDATE arp_ships SET owner = 'c9999', owner_name = 'Ghost' WHERE id = ?", o);
    const p = await mends("ship without its owner", o);
    assert.match(p.fix, /24 hours/);
    assert.equal(row("SELECT claim_until FROM arp_ships WHERE id = ?", o).claim_until, t.sec() + 24 * 3600);
  });

  test("factions", async () => {
    const f = row("SELECT id FROM arp_factions WHERE name = 'Red Pill'").id;
    sql("INSERT INTO arp_faction_members (character_id, faction_id, rank, joined_at) VALUES (?, ?, 0, ?)", num.Smith, f, t.sec() + 50);
    await mends("faction's leader", f);
    assert.deepEqual([row("SELECT rank FROM arp_faction_members WHERE character_id = ?", num.Trinity).rank, row("SELECT rank FROM arp_faction_members WHERE character_id = ?", num.Smith).rank], [0, 1]);
    sql("UPDATE arp_faction_members SET rank = 9 WHERE character_id = ?", num.Smith);
    await mends("member's rank", num.Smith);
    assert.equal(row("SELECT rank FROM arp_faction_members WHERE character_id = ?", num.Smith).rank, 2);
    // nobody leads it: who stands highest does
    sql("UPDATE arp_faction_members SET rank = 1 WHERE character_id = ?", num.Trinity);
    await mends("faction's leader", f);
    assert.equal(row("SELECT rank FROM arp_faction_members WHERE character_id = ?", num.Trinity).rank, 0);
    sql("DELETE FROM arp_faction_ranks WHERE faction_id = ? AND pos = 1", f);
    await mends("faction's ranks", f);
    assert.deepEqual(t.app.db.prepare("SELECT pos, name FROM arp_faction_ranks WHERE faction_id = ? ORDER BY pos").all(f).map((r) => [r.pos, r.name]), [[0, "Leader"], [1, "Member"]]);
    assert.equal(row("SELECT rank FROM arp_faction_members WHERE character_id = ?", num.Smith).rank, 1);
    assert.deepEqual((await ok("GET", "check")).problems, []);
  });

  test("rows without what they belong to, and money for nobody", async () => {
    t.app.db.exec("PRAGMA foreign_keys = OFF");
    const r = sql("INSERT INTO arp_ship_cargo (ship_id, box, cell, item, num) VALUES (777, 0, 0, 'Scrap', 1)");
    t.app.db.exec("PRAGMA foreign_keys = ON");
    await mends("row without its owner", "arp_ship_cargo " + r.lastInsertRowid);
    const o = sql("INSERT INTO arp_owed (member, amount, why, at) VALUES ('c9999', 50, 'a test', 1)");
    await mends("owed to nobody", o.lastInsertRowid);
    await no(400, "bad_request", "POST", "check/fix", { kind: "nothing", key: "1" });
    await no(409, "no_fix", "POST", "check/fix", { kind: "server", key: A });
  });

  test("the tables", async () => {
    const list = (await ok("GET", "tables")).tables;
    assert.ok(list.every((x) => x.name.startsWith("arp_")));
    assert.equal(list.find((x) => x.name === "arp_characters").rows, 3);
    const r = await ok("GET", "tables/arp_characters?column=name&value=" + encodeURIComponent("*One"));
    assert.equal(r.rows.length, 3);
    assert.equal((await ok("GET", "tables/arp_characters?column=name&value=One")).rows.length, 0);
    assert.equal(r.rows[0].length, r.columns.length + 1);
    await no(404, "not_found", "GET", "tables/accounts");
    await no(404, "not_found", "GET", "tables/" + encodeURIComponent("arp_owed; DROP TABLE arp_owed"));
    await no(400, "bad_request", "GET", "tables/arp_owed?column=" + encodeURIComponent("1=1 OR id") + "&value=1");
    await no(409, "not_loose", "DELETE", "tables/arp_characters/" + num.Neo);

    await no(404, "not_found", "POST", "owed", { member: "c9999", amount: 5, why: "x" });
    await ok("POST", "owed", { member: "c" + num.Neo, amount: 500, why: "a refund" });
    const o = (await ok("GET", "tables/arp_owed")).rows;
    assert.equal(o.length, 1);
    await ok("DELETE", "tables/arp_owed/" + o[0][0]);
    assert.equal((await ok("GET", "tables/arp_owed")).rows.length, 0);
    await ok("POST", "owed", { member: "c" + num.Neo, amount: 500, why: "a refund" });
    const before = row("SELECT bank FROM arp_characters WHERE id = ?", num.Neo).bank;
    assert.equal((await load("Neo")).bank, before + 500);
    await release("Neo");
  });

  test("a character as it was, and who gained the most", async () => {
    await save("Smith", 100, 1000, { Gun: 1, "Soda Can": 4 });
    await save("Smith", 50, 1000, { Gun: 1, "Soda Can": 2, Bread: 1 });
    const at = row("SELECT max(id) AS id FROM arp_log WHERE character_id = ? AND action = 'save'", num.Smith).id; // before this: 100, Gun, 4 cans
    await release("Smith");
    await ok("POST", "owed", { member: "c" + num.Smith, amount: 70, why: "a gift" });
    await save("Smith", 900000, 1070, { Bread: 1 });
    await release("Smith");

    const g = (await ok("GET", "gains?hours=1"));
    assert.equal(g.gains[0].character, num.Smith);
    assert.equal(g.gains[0].most, 899950);
    assert.equal(g.whole, true);

    const p = await ok("GET", "characters/" + num.Smith + "/past?log=" + at);
    assert.deepEqual([p.then.money, p.then.bank], [100, 1000]);
    const inv = p.then.containers.find((k) => k.kind === "inventory");
    assert.deepEqual(inv.items, { Gun: 1, "Soda Can": 4 });
    assert.deepEqual(inv.diff, { Bread: -1, Gun: 1, "Soda Can": 4 });
    await no(409, "conflict", "POST", "characters/" + num.Smith + "/past", { log: at, rev: p.rev - 1 });
    await no(404, "not_found", "GET", "characters/" + num.Neo + "/past?log=" + at);
    const last = row("SELECT max(id) AS id FROM arp_log WHERE character_id = ?", num.Smith).id;
    await ok("POST", "characters/" + num.Smith + "/past", { log: at, rev: p.rev });
    let ch = await load("Smith");
    assert.deepEqual([ch.money, ch.bank, ch.containers.find((k) => k.kind === "inventory").items], [100, 1000, { Gun: 1, "Soda Can": 4 }]);
    await release("Smith");
    // and that is itself something to go back behind
    const undo = row("SELECT min(id) AS id FROM arp_log WHERE character_id = ? AND id > ?", num.Smith, last).id;
    await ok("POST", "characters/" + num.Smith + "/past", { log: undo, rev: row("SELECT rev FROM arp_characters WHERE id = ?", num.Smith).rev });
    ch = await load("Smith");
    assert.deepEqual([ch.money, ch.bank, ch.containers.find((k) => k.kind === "inventory").items], [900000, 1070, { Bread: 1 }]);
  });

  test("a server that holds the character gets what was put back", async () => {
    const ch = await load("Smith");
    const at = row("SELECT min(id) AS id FROM arp_log WHERE character_id = ? AND action = 'save'", num.Smith).id;
    await ok("POST", "characters/" + num.Smith + "/past", { log: at, rev: ch.rev });
    const r = await call(t, "arp/save", A, { id: id("Smith"), slot: 1, rev: ch.rev, money: 1, bank: 1, containers: [] });
    assert.equal(r.json.error, "conflict", r.text);
    await release("Smith");
  });

  test("a deleted character comes back", async () => {
    await save("Smith", 11, 22, { Gun: 1 });
    sql("DELETE FROM arp_faction_members WHERE character_id = ?", num.Smith);
    assert.equal((await call(t, "arp/delete", A, { id: id("Smith"), slot: 1, name: "Smith One" })).status, 200);
    const l = row("SELECT id FROM arp_log WHERE action = 'delete' ORDER BY id DESC LIMIT 1").id;
    const r = await ok("POST", "log/" + l + "/back");
    assert.deepEqual([r.character, r.slot], [num.Smith, 1]);
    const ch = await load("Smith");
    assert.deepEqual([ch.money, ch.bank, ch.containers.find((k) => k.kind === "inventory").items], [11, 22, { Gun: 1 }]);
    await no(409, "there", "POST", "log/" + l + "/back");
    await no(404, "not_found", "POST", "log/" + (l - 1) + "/back");
    await release("Smith");
    // the same after an admin's deletion
    await ok("DELETE", "characters/" + num.Smith, { name: "Smith One" });
    await ok("POST", "log/" + row("SELECT max(id) AS id FROM arp_log WHERE action = 'admin_edit'").id + "/back");
    assert.equal((await load("Smith")).money, 11);
    await release("Smith");
  });

  test("a server's last hour", async () => {
    assert.ok(row("SELECT count(*) AS n FROM arp_flow WHERE server = ?", A).n > 0);
    assert.ok((await ok("DELETE", "flow/" + A)).rows > 0);
    assert.equal(row("SELECT count(*) AS n FROM arp_flow WHERE server = ?", A).n, 0);
  });
});
