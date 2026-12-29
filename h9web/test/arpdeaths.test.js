// Permanent death (modules/presence/arpdeaths.js): off unless the setting ck says so, buried with the last save in one step, the
// ship its crew can claim for a time, and the way back for H9's site admins.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { CORE_ROOMY } from "./arp-helpers.js";
import { request, signup, startApp } from "./helpers.js";
import { migrate } from "../lib/db.js";
import { MIGRATIONS } from "../modules/presence/migrations.js";
import { app, call as signed, report, player, pidOf, clientIdFor, listen, A, B, DEV1 } from "./arp-helpers.js";

const NAMES = ["Neo", "Trinity", "Smith"];
const DEVS = [DEV1, "22".repeat(16), "33".repeat(16)];
let seq = 0;

describe("permanent death", () => {
  let t;
  let admin;
  const who = {};
  const call = (route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const here = async () => {
    for (const s of [A, B]) await report(t, s, NAMES.map((n, i) => player(t, n, s, i + 1, DEVS[i])));
  };
  const claim = async (name, server, slot = 1) => {
    const r = await call("arp/claim", server, { id: id(name, server), slot });
    if (r.status === 200) who[name] = { ch: r.json.character, inv: r.json.character.containers.find((k) => k.kind === "inventory"), server };
    return r;
  };
  const save = (name, money, bank, items, more = {}) => {
    const w = who[name];
    return { id: id(name, w.server), slot: w.ch.slot, rev: w.ch.rev, money, bank, containers: [{ id: w.inv.id, rev: w.inv.rev, items }], ...more };
  };
  const commit = async (server, saves, ships = []) => {
    const r = await call("arp/commit", server, { saves, ships });
    if (r.status === 200) for (const sv of r.json.saves) {
      const w = Object.entries(who).find(([n, x]) => id(n, x.server) === sv.id)[1];
      if (sv.error || sv.dead) continue;
      w.ch.rev = sv.rev;
      w.inv.rev = sv.containers.find((k) => k.id === w.inv.id).rev;
    }
    return r;
  };
  const buy = async (name, server, crew, cargo = []) => {
    const n = (await call("arp/ships/numbers", server)).json;
    const deed = "Ship Deed H9-" + String(n.deeds[0]).padStart(4, "0");
    const sh = { id: n.ships[0], rev: 0, kind: "Cargo Ship", name: name + "'s ship", owner: "c" + who[name].ch.id, ownerName: name + " One", deed: n.deeds[0], state: 1, map: "h9_tsrp_hive", bay: 1,
      fuel: 0, due: 0, price: 500000, empty: 0, guns: "", crew, cargo };
    const r = await commit(server, [save(name, 10, 20, { [deed]: 1 })], [sh]);
    assert.equal(r.status, 200, r.text);
    return { ...sh, rev: r.json.ships[0].rev, item: deed };
  };
  const set = (settings) => request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings } });
  const row = (sql, ...a) => t.app.db.prepare(sql).get(...a);

  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    for (const n of NAMES) await signup(t.base, n);
    await here();
    for (const n of NAMES) {
      const r = await call("arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      assert.equal(r.status, 200, r.text);
      assert.equal((await claim(n, A)).status, 200);
    }
  });
  after(async () => {
    await t.close();
  });

  test("off when it is switched off: a death changes nothing", async () => {
    assert.equal((await set({ ck: 0 })).status, 200);
    assert.equal((await claim("Neo", A)).json.ck, 0);
    const r = await commit(A, [save("Neo", 5, 6, { Soda: 1 }, { dead: "c" + who.Neo.ch.id })]);
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].dead, undefined);
    assert.equal((await claim("Neo", A)).json.character.money, 5);
  });

  test("a bank account can be in debt", async () => {
    let r = await commit(A, [save("Smith", 0, -1500, {})]);
    assert.equal(r.json.saves[0].error, undefined, r.text);
    r = await claim("Smith", A);
    assert.equal(r.json.character.bank, -1500);
  });

  test("a site admin switches it on, and every server hears of it", async () => {
    assert.equal((await set({ ck: 2 })).status, 400);
    assert.equal((await set({ ck: 1, ckClaimHours: 0.5 })).status, 400);
    const r = await set({ ck: 1 });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.settings.ckClaimHours, 24);
    assert.equal((await call("arp/renew", A)).json.ck, 1);
    assert.equal((await claim("Neo", A)).json.ck, 1);
  });

  test("a central admin's character does not die for good, until the rights are gone", async () => {
    const smith = who.Smith.ch.id;
    const admins = (method, body) => request(t.base, method, "/api/presence/arp/admins" + (method === "GET" ? "" : "/Smith"), { cookie: admin, body });
    assert.equal((await admins("PUT", { flags: "*" })).status, 200);
    const list = (await admins("GET")).json;
    assert.deepEqual(list.admins.map((a) => [a.username, a.flags, a.addedBy]), [["Smith", "*", "Oracle"]]);
    assert.deepEqual(list.site, ["Oracle"]);
    const told = async () => (await call("arp/renew", A)).json.admins.filter(([, flags]) => flags);
    assert.deepEqual(await told(), [["c" + smith, "*"]]);
    const r = await commit(A, [save("Smith", 0, 7, {}, { dead: "c" + smith })]);
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].dead, undefined);
    assert.equal((await claim("Smith", A)).json.character.bank, 7);
    assert.deepEqual((await call("arp/graves", A, { members: ["c" + smith] })).json.dead, []);
    assert.equal((await admins("DELETE")).status, 200);
    assert.deepEqual((await admins("GET")).json.admins, []);
    assert.deepEqual(await told(), []);
  });

  let sh;
  let neo;
  test("the dead one is gone with the last save; the ship waits for its crew", async () => {
    neo = who.Neo.ch.id;
    sh = await buy("Neo", A, [["c" + who.Trinity.ch.id, "Trinity One", 1]], [[0, 0, "Ship Fuel", 3]]);
    // the name of another character: nobody is buried
    let r = await commit(A, [save("Neo", 0, 20, {}, { dead: "c999" })]);
    assert.equal(r.json.saves[0].error, "conflict");
    r = await commit(A, [save("Neo", 0, 20, { Rope: 2 }, { dead: "c" + neo, release: true }), save("Trinity", 10, 0, { [sh.item]: 1 })]);
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].dead, true);
    assert.equal((await claim("Neo", A)).status, 404);
    // the same commit again, its answer lost: there is no such character any more
    r = await commit(A, [save("Neo", 0, 20, { Rope: 2 }, { dead: "c" + neo, release: true })]);
    assert.equal(r.json.saves[0].error, "not_found");
    assert.deepEqual((await call("arp/graves", B, { members: ["c" + neo, "c" + who.Trinity.ch.id, "c77777"] })).json.dead, ["c" + neo]);
    const list = (await call("arp/ships/list", A, { id: id("Trinity", A), slot: 1 })).json.ships;
    assert.equal(list[0].owner, "c" + neo);
    assert.ok(list[0].claim > 86000 && list[0].claim <= 86400, String(list[0].claim));
    assert.deepEqual((await call("arp/renew", A)).json.claims.map((x) => x[0]), [sh.id]);
    assert.equal((await call("arp/renew", B)).json.claims.length, 0);
  });

  test("crew take it over with a new deed, and that ends the time", async () => {
    const n = (await call("arp/ships/numbers", A)).json;
    const { item, ...v } = sh;
    const r = await commit(A, [save("Trinity", 10, 0, { ["Ship Deed H9-" + String(n.deeds[0]).padStart(4, "0")]: 1, [item]: 1 })], [{ ...v, owner: "c" + who.Trinity.ch.id, ownerName: "Trinity One", deed: n.deeds[0], crew: [] }]);
    assert.equal(r.status, 200, r.text);
    const now = (await call("arp/ships/list", A, { id: id("Trinity", A), slot: 1 })).json.ships;
    assert.equal(now.length, 1);
    assert.equal(now[0].claim, null);
    assert.equal(now[0].owner, "c" + who.Trinity.ch.id);
    assert.deepEqual(now[0].cargo, [[0, 0, "Ship Fuel", 3]]);
    assert.deepEqual((await call("arp/renew", A)).json.claims, []);
  });

  test("crew on another server can have it called there, whatever their rights", async () => {
    sh = await buy("Smith", A, [["c" + who.Trinity.ch.id, "Trinity One", 1]]);
    assert.equal((await commit(A, [save("Trinity", 10, 0, {}, { release: true })])).status, 200);
    assert.equal((await claim("Trinity", B)).status, 200);
    const ask = () => call("arp/ships/claim", B, { id: id("Trinity", B), slot: 1, ship: sh.id, ask: true });
    assert.equal((await ask()).json.asked, false);
    const smith = who.Smith.ch.id;
    assert.equal((await commit(A, [save("Smith", 0, 0, {}, { dead: "c" + smith, release: true })])).json.saves[0].dead, true);
    assert.equal((await ask()).json.asked, true);
  });

  test("nobody claims it: a server that has it is told, one nobody has is removed", async () => {
    t.advance(86500);
    await here();
    assert.deepEqual((await call("arp/renew", A)).json.claims, [[sh.id, 0, sh.owner]]);
    t.p.arp.sweep();
    assert.equal(row("SELECT state FROM arp_ships WHERE id = ?", sh.id).state, 1, "held: people may be aboard");
    t.advance(400);
    t.p.arp.sweep();
    assert.equal(row("SELECT state FROM arp_ships WHERE id = ?", sh.id).state, 9);
    assert.equal(row("SELECT count(*) AS n FROM arp_ship_crew WHERE ship_id = ?", sh.id).n, 0);
    assert.equal(row("SELECT valid FROM arp_ship_deeds WHERE num = ?", sh.deed).valid, 0);
  });

  test("a faction goes to whoever stands highest", async () => {
    await here();
    for (const [n, slot] of [["Neo", 2], ["Smith", 1]]) {
      assert.equal((await call("arp/create", A, { id: id(n, A), slot, name: n + " Two" })).status, 200);
      assert.equal((await claim(n, A, slot)).status, 200);
    }
    const op = async (name, n, o, money = 0) => {
      const r = await commit(A, [save(name, money, 0, {}, { seen: n - 1, op: { n, ...o } })]);
      assert.equal(r.json.saves[0].op && r.json.saves[0].op.ok, true, r.text);
      return r.json.saves[0].op;
    };
    const f = (await op("Neo", 1, { do: "found", name: "Zion", amount: 0 })).faction;
    await op("Neo", 2, { do: "invite", member: "c" + who.Smith.ch.id });
    await op("Smith", 1, { do: "join", faction: f });
    const r = await commit(A, [save("Neo", 0, 0, {}, { seen: 2, dead: "c" + who.Neo.ch.id, release: true })]);
    assert.equal(r.json.saves[0].dead, true, r.text);
    assert.deepEqual({ ...row("SELECT character_id AS c, rank FROM arp_faction_members WHERE faction_id = ?", f) }, { c: who.Smith.ch.id, rank: 0 });
  });

  test("a site admin sees the dead and brings one back with what he had", async () => {
    assert.equal((await request(t.base, "GET", "/api/presence/arp/admin/graves")).status, 401);
    let r = await request(t.base, "GET", "/api/presence/arp/admin/graves?q=neo", { cookie: admin });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.graves.map((g) => g.name), ["Neo Two", "Neo One"]);
    const g = r.json.graves[1];
    assert.equal(g.items, 2);
    const back = () => request(t.base, "POST", "/api/presence/arp/admin/graves/" + g.id + "/restore", { cookie: admin, body: {} });
    r = await back();
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.character, neo);
    assert.equal((await back()).status, 409);
    r = await claim("Neo", A);
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.member, "c" + neo);
    assert.equal(r.json.character.bank, 20);
    assert.deepEqual(who.Neo.inv.items, { Rope: 2 });
    assert.deepEqual((await call("arp/graves", A, { members: ["c" + neo] })).json.dead, []);
  });

  test("a CK takes the dead one off every crew, on every server, and a restore puts him back", async () => {
    await here();
    const member = "c" + neo;
    const held = await buy("Smith", A, [[member, "Neo One", 1]]);
    const free = await buy("Smith", A, [[member, "Neo One", 1], ["c" + who.Trinity.ch.id, "Trinity One", 1]]);
    // let go: no server holds it now
    let r = await commit(A, [], [{ id: free.id, rev: free.rev, release: true }]);
    assert.equal(r.status, 200, r.text);
    assert.equal(row("SELECT lease_server FROM arp_ships WHERE id = ?", free.id).lease_server, null);
    t.app.db.prepare("INSERT INTO arp_owed (member, amount, why, at) VALUES (?, ?, ?, ?)").run(member, 75, "stall sale", 1);
    const crew = (ship) => t.app.db.prepare("SELECT member FROM arp_ship_crew WHERE ship_id = ? ORDER BY member").all(ship).map((w) => w.member);
    // the server's memory of the ship still has him, in the very commit he dies in: he is not written back
    const { item, ...v } = held;
    r = await commit(A, [save("Neo", 0, 0, {}, { dead: member, release: true })], [{ ...v, crew: [[member, "Neo One", 1]] }]);
    assert.equal(r.json.saves[0].dead, true, r.text);
    assert.deepEqual(crew(held.id), []);
    assert.deepEqual(crew(free.id), ["c" + who.Trinity.ch.id]);
    assert.equal(row("SELECT count(*) AS n FROM arp_owed WHERE member = ?", member).n, 0);
    // the server that holds the ship is told, until a commit comes without him
    assert.deepEqual((await call("arp/renew", A)).json.off, [{ ship: held.id, member }]);
    assert.deepEqual((await call("arp/renew", B)).json.off, []);
    r = await commit(A, [], [{ ...v, rev: r.json.ships[0].rev, crew: [] }]);
    assert.equal(r.status, 200, r.text);
    assert.deepEqual((await call("arp/renew", A)).json.off, []);
    // the grave keeps it all; a restore puts him back where no server would write over it, and says where it did not
    r = await request(t.base, "GET", "/api/presence/arp/admin/graves?q=neo", { cookie: admin });
    const g = r.json.graves[0];
    assert.equal(g.character, neo);
    r = await request(t.base, "POST", "/api/presence/arp/admin/graves/" + g.id + "/restore", { cookie: admin, body: {} });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.notCrew, [held.id]);
    assert.deepEqual(crew(held.id), []);
    assert.deepEqual(crew(free.id), [member, "c" + who.Trinity.ch.id].sort());
    assert.equal(row("SELECT amount FROM arp_owed WHERE member = ?", member).amount, 75);
  });

  test("a dead character's name is nobody's, until an admin frees it", async () => {
    assert.equal((await set({ ck: 1 })).status, 200);
    const make = (who, server, slot, name, more = {}) => call("arp/create", server, { id: id(who, server), slot, name, ...more });
    const names = async (q = "") => (await request(t.base, "GET", "/api/presence/arp/admin/dead-names?q=" + q, { cookie: admin })).json;
    const post = (what, body, cookie = admin) => request(t.base, "POST", "/api/presence/arp/admin/dead-names/" + what, { cookie, body });
    const die = async (who, slot) => {
      const r = await claim(who, A, slot);
      assert.equal(r.status, 200, r.text);
      const c = await commit(A, [save(who, 0, 0, {}, { dead: "c" + r.json.character.id, release: true })]);
      assert.equal(c.json.saves[0].dead, true, c.text);
    };
    await post("reset", { confirm: "RESET" });
    assert.equal((await make("Smith", A, 3, "John  Doe")).status, 200);
    await die("Smith", 3);
    assert.deepEqual((await names()).names.map((n) => [n.name, n.account]), [["John Doe", "Smith"]]);
    // for whoever asks, in any letter case and with any spaces
    for (const [who, name] of [["Smith", "John  Doe"], ["Trinity", "john doe"], ["Trinity", " JOHN   DOE "]]) {
      const r = await make(who, A, 3, name);
      assert.equal(r.status, 409, r.text);
      assert.equal(r.json.error, "dead_name");
    }
    assert.equal((await make("Trinity", A, 3, "John Do")).status, 200);
    // h9_ck_reusename 1: a dedicated server may; a player's own game may not, an admin's may
    const own = "203.0.113.40:27015";
    listen(t, own, "Neo");
    await report(t, own, [player(t, "Smith", own, 3, DEVS[2])]);
    const no = await make("Smith", own, 3, "John Doe", { reuse: true });
    assert.equal(no.json.error, "dead_name", no.text);
    t.app.db.prepare("UPDATE presence_enrolled SET owner_id = ? WHERE server = ?").run(t.app.accounts.getByUsername("Oracle").id, own);
    const ok = await make("Smith", own, 3, "John Doe", { reuse: true });
    assert.equal(ok.status, 200, ok.text);
    await report(t, own, []);
    await here();
    await die("Smith", 3);
    assert.equal((await make("Smith", A, 3, "John Doe", { reuse: true })).status, 200);
    await die("Smith", 3);
    // brought back: the name is his again and off the list
    let g = (await request(t.base, "GET", "/api/presence/arp/admin/graves?q=john", { cookie: admin })).json.graves[0];
    assert.equal((await request(t.base, "POST", "/api/presence/arp/admin/graves/" + g.id + "/restore", { cookie: admin, body: {} })).status, 200);
    assert.equal((await names("john")).names.length, 0);
    // released, and the whole list
    await die("Smith", 3);
    assert.equal((await post("release", { name: "john doe" }, await signup(t.base, "Cypher"))).status, 403);
    assert.equal((await post("release", { name: "john doe" })).status, 200);
    assert.equal((await post("release", { name: "john doe" })).status, 404);
    assert.equal((await make("Smith", A, 3, "John Doe")).status, 200);
    await die("Smith", 3);
    assert.equal((await post("reset", {})).status, 400);
    assert.equal((await post("reset", { confirm: "RESET" })).json.released, 1);
    assert.equal((await names()).total, 0);
    assert.equal((await make("Smith", A, 3, "John Doe")).status, 200);
  });
});

describe("migration 49: the names of the graves there are", () => {
  test("the latest grave of a name keeps it, and one whose character is back does not", async () => {
    const t = await startApp({ limits: CORE_ROOMY });
    try {
      const db = t.app.db;
      migrate(db, "presence", MIGRATIONS.filter((x) => x.version <= 48), {});
      await signup(t.base, "olda");
      const id = t.app.accounts.getByUsername("olda").id;
      const bury = db.prepare("INSERT INTO arp_graves (character_id, account_id, name, server, at, kept, restored_at) VALUES (?, ?, ?, NULL, ?, '{}', ?)");
      bury.run(1, id, "Max Payne", 10, null);
      bury.run(2, id, "MAX  payne", 20, null);
      bury.run(3, id, "Mona Sax", 30, 40);
      migrate(db, "presence", MIGRATIONS, {});
      assert.deepEqual(db.prepare("SELECT key, name, grave_id, at FROM arp_dead_names").all().map((r) => ({ ...r })), [{ key: "max payne", name: "MAX  payne", grave_id: 2, at: 20 }]);
      db.prepare("DELETE FROM accounts WHERE id = ?").run(id);
      assert.equal(db.prepare("SELECT account_id FROM arp_dead_names").get().account_id, null);
    } finally {
      await t.close();
    }
  });
});
