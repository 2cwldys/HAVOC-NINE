// The central factions (modules/presence/arpfactions.js): one set of books for every server, each change done in one step
// with the save of the player who makes it, and money that an answer lost on the way neither loses nor doubles.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, B, DEV1 } from "./arp-helpers.js";

describe("the list of all central factions", () => {
  let t;
  before(async () => {
    t = await app();
    await signup(t.base, "Neo");
    await report(t, A, [player(t, "Neo", A, 1, DEV1)]);
  });
  after(async () => {
    await t.close();
  });
  const list = (from) => signed(t, "arp/factions", A, from === undefined ? {} : { from });

  test("none, one with its leader, and nothing of its bank, ranks or members", async () => {
    let r = await list();
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.all, r.json.next, r.json.factions], [0, 0, []]);
    r = await signed(t, "arp/create", A, { id: clientIdFor(pidOf(t, "Neo"), A), slot: 1, name: "Neo One" });
    assert.equal(r.status, 200, r.text);
    const db = t.app.db;
    const num = Number(db.prepare("INSERT INTO arp_factions (name, bank, hidden, created_at, updated_at) VALUES ('Zion', 5000, 1, 1, 1)").run().lastInsertRowid);
    db.prepare("INSERT INTO arp_faction_members (character_id, faction_id, rank, joined_at) SELECT id, ?, 0, 1 FROM arp_characters").run(num);
    r = await list(0);
    assert.deepEqual([r.json.all, r.json.next, r.json.factions], [1, 0, [[num, "Zion", 1, "Neo One"]]], "also when it is hidden on plaques");
    assert.ok(!r.text.includes("5000"));
  });

  test("page after page, the largest first, and not more than 256", async () => {
    const add = t.app.db.prepare("INSERT INTO arp_factions (name, gone, created_at, updated_at) VALUES (?, ?, 1, 1)");
    const fill = (from, to) => {
      t.app.db.exec("BEGIN");
      for (let i = from; i < to; i++) add.run("Faction " + i, 0);
      t.app.db.exec("COMMIT");
    };
    fill(0, 99);
    add.run("Over", 1);
    const all = async () => {
      const seen = [];
      let from = 0;
      let pages = 0;
      do {
        const r = await list(from);
        assert.equal(r.status, 200, r.text);
        assert.ok(r.json.factions.length <= 64 && r.text.length < 8192);
        seen.push(...r.json.factions);
        from = r.json.next;
        pages++;
      } while (from);
      return { seen, pages };
    };
    let { seen, pages } = await all();
    assert.deepEqual([seen.length, pages, seen[0][1], new Set(seen.map((f) => f[0])).size], [100, 2, "Zion", 100]);
    assert.ok(!seen.some((f) => f[1] === "Over"), "one that has ended is not in it");
    fill(99, 300);
    ({ seen, pages } = await all());
    assert.deepEqual([seen.length, pages], [256, 4]);
    assert.equal((await list(0)).json.all, 301);
  });

  test("only a server that is authentic, and only a place in the list", async () => {
    for (const from of [-1, 256, 1.5, "1", null]) assert.equal((await list(from)).status, 400, String(from));
    assert.equal((await request(t.base, "POST", "/api/presence/arp/factions", { body: { from: 0 } })).status >= 400, true);
    assert.equal((await signed(t, "arp/factions", B, { from: 0 })).status, 403, "B has not reported");
  });
});

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
const DEV2 = "22".repeat(16);
const DEV3 = "33".repeat(16);
const NAMES = ["Neo", "Trinity", "Smith"];

describe("what central factions are to each other", () => {
  let t;
  let admin;
  const fac = {}; // by leader
  const who = {};
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const act = async (name, op) => {
    const w = who[name];
    const r = await call(t, "arp/commit", A, { saves: [{ id: id(name, A), slot: 1, rev: w.rev, money: w.money, bank: w.bank, seen: w.n, op: { n: w.n + 1, ...op } }] });
    assert.equal(r.status, 200, r.text);
    const s = r.json.saves[0];
    assert.ok(!s.error, r.text);
    w.rev = s.rev;
    w.n++;
    for (const f of r.json.factions || []) for (const k of Object.keys(fac)) if (fac[k].id === f.id) fac[k] = f;
    return { ...s.op, sent: (r.json.factions || []).map((f) => f.id).sort() };
  };
  const rel = (name, to, what, was) => act(name, { do: "relation", with: to, act: what, was });
  const both = () => [fac.Neo.relations.filter((r) => r[0] === fac.Trinity.id), fac.Trinity.relations.filter((r) => r[0] === fac.Neo.id)].map((x) => (x.length ? x[0].slice(1) : [0, 0]));
  const byAdmin = (body) => request(t.base, "POST", "/api/presence/arp/admin/relations", { cookie: admin, body });

  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    for (const n of NAMES) await signup(t.base, n);
    for (const s of [A, B]) await report(t, s, NAMES.map((n, i) => player(t, n, s, i + 1, [DEV1, DEV2, DEV3][i])));
    for (const n of NAMES) {
      await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      const r = await call(t, "arp/claim", A, { id: id(n, A), slot: 1 });
      assert.equal(r.status, 200, r.text);
      who[n] = { key: r.json.member, rev: r.json.character.rev, money: r.json.character.money, bank: r.json.character.bank, n: r.json.opN };
    }
    for (const [n, name] of [["Neo", "Zion"], ["Trinity", "Nebula"]]) {
      fac[n] = { id: 0 };
      const a = await act(n, { do: "found", name, amount: 0 });
      assert.equal(a.ok, true, JSON.stringify(a));
      const r = await call(t, "arp/renew", A, { factions: [[a.faction, 0]] });
      fac[n] = r.json.factions[0];
    }
    await act("Neo", { do: "invite", member: who.Smith.key });
    assert.equal((await act("Smith", { do: "join", faction: fac.Neo.id })).ok, true);
  });
  after(async () => {
    await t.close();
  });

  test("neutral at first, and only the leader decides", async () => {
    assert.deepEqual(both(), [[0, 0], [0, 0]]);
    for (const what of ["war", "friends"]) assert.equal((await rel("Smith", fac.Trinity.id, what, 0)).error, "no_right");
    assert.deepEqual(fac.Neo.relations, []);
  });

  test("war begins at once and is heard by other servers; peace needs both", async () => {
    const was = [[fac.Neo.id, fac.Neo.rev], [fac.Trinity.id, fac.Trinity.rev]];
    let a = await rel("Neo", fac.Trinity.id, "war", 0);
    assert.deepEqual([a.ok, a.delta, a.sent], [true, 0, [fac.Neo.id, fac.Trinity.id].sort()]);
    assert.deepEqual(both(), [[2, 0], [2, 0]]);
    const r = await call(t, "arp/renew", B, { factions: was });
    assert.deepEqual(r.json.factions.map((f) => f.relations), [[[fac.Trinity.id, 2, 0]], [[fac.Neo.id, 2, 0]]]);

    assert.equal((await rel("Trinity", fac.Neo.id, "friends", 2)).error, "changed", "not out of a war");
    assert.equal((await rel("Trinity", fac.Neo.id, "peace", 0)).error, "changed", "its server has an older relation");
    assert.equal((await rel("Trinity", fac.Neo.id, "accept", 2)).error, "changed", "nobody has asked");
    assert.equal((await rel("Neo", fac.Trinity.id, "peace", 2)).ok, true);
    assert.deepEqual(both(), [[2, 2], [2, 1]], "still at war");
    assert.equal((await rel("Neo", fac.Trinity.id, "peace", 2)).error, "asked");
    assert.equal((await rel("Neo", fac.Trinity.id, "accept", 2)).error, "changed", "not one's own question");
    assert.equal((await rel("Trinity", fac.Neo.id, "refuse", 2)).ok, true);
    assert.deepEqual(both(), [[2, 0], [2, 0]]);
    await rel("Neo", fac.Trinity.id, "peace", 2);
    assert.equal((await rel("Trinity", fac.Neo.id, "accept", 2)).ok, true);
    assert.deepEqual(both(), [[0, 0], [0, 0]]);
    assert.equal(t.app.db.prepare("SELECT COUNT(*) AS n FROM arp_faction_relations").get().n, 0);
  });

  test("friends need both, either ends it, and there is no war between friends", async () => {
    await rel("Neo", fac.Trinity.id, "friends", 0);
    assert.deepEqual(both(), [[0, 2], [0, 1]]);
    assert.equal((await rel("Trinity", fac.Neo.id, "friends", 0)).ok, true, "to ask back is a yes");
    assert.deepEqual(both(), [[1, 0], [1, 0]]);
    assert.equal((await rel("Neo", fac.Trinity.id, "war", 1)).error, "friends");
    assert.equal((await rel("Trinity", fac.Neo.id, "end", 1)).ok, true);
    assert.deepEqual(both(), [[0, 0], [0, 0]]);
    await rel("Neo", fac.Trinity.id, "friends", 0);
    assert.equal((await rel("Trinity", fac.Neo.id, "war", 0)).ok, true, "a war in place of an answer");
    assert.deepEqual(both(), [[2, 0], [2, 0]]);
    await rel("Neo", fac.Trinity.id, "peace", 2);
    await rel("Trinity", fac.Neo.id, "accept", 2);
  });

  test("the Republic and the Insurgency: the site admins answer for them", async () => {
    assert.equal((await rel("Neo", 1, "friends", 0)).ok, true);
    assert.equal((await rel("Neo", 2, "war", 0)).ok, true);
    assert.deepEqual(fac.Neo.relations, [[1, 0, 2], [2, 2, 0]]);
    const get = await request(t.base, "GET", "/api/presence/arp/admin/relations", { cookie: admin });
    assert.deepEqual(get.json.relations, [[1, fac.Neo.id, "Zion", 0, 1], [2, fac.Neo.id, "Zion", 2, 0]]);
    const rev = fac.Neo.rev;
    let r = await byAdmin({ side: 1, with: fac.Neo.id, act: "accept", was: 0 });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual([r.json.faction.relations, r.json.faction.rev > rev], [[[1, 1, 0], [2, 2, 0]], true]);
    for (const [body, error] of [[{ side: 1, with: 2, act: "friends", was: 0 }, "always"], [{ side: 3, with: fac.Neo.id, act: "war", was: 0 }, "bad_request"], [{ side: 1, with: 1, act: "war", was: 0 }, "no_side"],
      [{ side: 1, with: 999, act: "war", was: 0 }, "no_side"], [{ side: 1, with: fac.Neo.id, act: "war", was: 0 }, "changed"], [{ side: 1, with: fac.Neo.id, act: "toString", was: 1 }, "bad_request"]]) {
      r = await byAdmin(body);
      assert.deepEqual([r.status, r.json.error], [400, error], JSON.stringify(body));
    }
    const neo = await request(t.base, "POST", "/api/presence/arp/admin/relations", { body: { side: 1, with: fac.Neo.id, act: "end", was: 1 } });
    assert.ok(neo.status === 401 || neo.status === 403, "nobody else");
  });

  test("what is no side, no act or no relation changes nothing, and the save goes through", async () => {
    const rows = () => JSON.stringify(t.app.db.prepare("SELECT * FROM arp_faction_relations ORDER BY a, b").all());
    const had = rows();
    for (const to of [fac.Neo.id, 0, -1, 3, 999999, 1.5, "1", null, undefined, [2]]) assert.equal((await rel("Neo", to, "war", 0)).ok, false, String(to));
    for (const what of [undefined, "", "constructor", 5]) assert.equal((await rel("Neo", fac.Trinity.id, what, 0)).error, "bad_request");
    for (const was of [undefined, "0", 3, null]) assert.equal((await rel("Neo", fac.Trinity.id, "war", was)).error, "changed");
    assert.equal(rows(), had);
  });

  test("a faction that ends leaves no relation behind", async () => {
    await rel("Neo", fac.Trinity.id, "war", 0);
    const known = [[fac.Neo.id, fac.Neo.rev]];
    assert.equal((await act("Trinity", { do: "end", name: "Nebula" })).ok, true);
    const r = await call(t, "arp/renew", B, { factions: known });
    assert.deepEqual(r.json.factions[0].relations, [[1, 1, 0], [2, 2, 0]], "its enemy hears it");
    assert.equal((await rel("Neo", fac.Trinity.id, "war", 0)).error, "no_side");
  });
});

describe("central factions", () => {
  let t;
  let admin;
  let fac;
  const who = {}; // what a game server has in memory of each player
  const id = (name, server) => clientIdFor(pidOf(t, name), server);

  const claim = async (name, server) => {
    const r = await call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const ch = r.json.character;
    who[name] = { key: r.json.member, rev: ch.rev, money: ch.money, bank: ch.bank, server, n: r.json.opN, seen: r.json.opN, faction: r.json.faction || null };
    return r.json;
  };
  const part = (name, more = {}) => ({ id: id(name, who[name].server), slot: 1, rev: who[name].rev, money: who[name].money, bank: who[name].bank, seen: who[name].seen, ...more });
  const took = (r, name) => {
    const a = r.json.saves.find((x) => x.id === id(name, who[name].server));
    assert.ok(a && !a.error, r.text);
    who[name].rev = a.rev;
    if (a.op && a.op.n > who[name].seen) {
      who[name].bank += a.op.delta;
      who[name].seen = a.op.n;
    }
    return a.op;
  };
  // as the plugin does it: what it costs is taken from memory first
  const send = (name, op) => {
    const w = who[name];
    if (["found", "pay", "owe"].includes(op.do)) w.bank -= op.amount;
    return { n: ++w.n, ...op };
  };
  const act = async (name, op) => {
    const r = await call(t, "arp/commit", who[name].server, { saves: [part(name, { op: send(name, op) })] });
    assert.equal(r.status, 200, r.text);
    const a = took(r, name);
    const f = (r.json.factions || []).find((x) => x.id === a.faction);
    if (f) fac = f;
    return a;
  };
  const inDb = (name) => t.app.db.prepare("SELECT c.* FROM arp_characters c WHERE c.id = ?").get(Number(who[name].key.slice(1)));
  const bankIs = (name) => assert.equal(inDb(name).bank, who[name].bank, name + "'s bank account");

  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    for (const n of NAMES) await signup(t.base, n);
    for (const s of [A, B]) await report(t, s, NAMES.map((n, i) => player(t, n, s, i + 1, [DEV1, DEV2, DEV3][i])));
    for (const n of NAMES) {
      const r = await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      assert.equal(r.status, 200, r.text);
      await claim(n, A);
      who[n].bank = 100000;
      took(await call(t, "arp/commit", A, { saves: [part(n)] }), n);
    }
  });
  after(async () => {
    await t.close();
  });

  test("founded: the fee and the faction in one step, and a number no server's own faction has", async () => {
    let a = await act("Neo", { do: "found", name: "insurrection", amount: 50000 });
    assert.equal(a.error, "taken");
    assert.equal(who.Neo.bank, 100000, "a refused one is given back");
    bankIs("Neo");
    a = await act("Neo", { do: "found", name: "Red  Pill", amount: 50000 });
    assert.equal(a.error, "bad_name");
    a = await act("Neo", { do: "found", name: "Red Pill", amount: 50000 });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.equal(who.Neo.bank, 50000);
    bankIs("Neo");
    assert.ok(fac.id > 100000);
    assert.deepEqual(fac.ranks, [["Leader", 31, 0], ["Officer", 11, 0], ["Member", 8, 0]]);
    assert.deepEqual(fac.members, [[who.Neo.key, "Neo One", 0, 0]]);
    a = await act("Trinity", { do: "found", name: "RED PILL", amount: 50000 });
    assert.equal(a.error, "taken");
    a = await act("Neo", { do: "found", name: "Second", amount: 50000 });
    assert.equal(a.error, "in_one");
    assert.equal(who.Neo.bank, 50000);
    bankIs("Neo");
  });

  test("joining needs an invitation, by somebody who may, of somebody on the same server", async () => {
    let a = await act("Trinity", { do: "join", faction: fac.id });
    assert.equal(a.error, "not_invited");
    a = await act("Trinity", { do: "invite", member: who.Smith.key });
    assert.equal(a.error, "no_faction");
    await call(t, "arp/commit", A, { saves: [part("Smith", { release: true })] });
    await claim("Smith", B);
    a = await act("Neo", { do: "invite", member: who.Smith.key });
    assert.equal(a.error, "not_here");
    a = await act("Neo", { do: "invite", member: who.Trinity.key });
    assert.equal(a.ok, true);
    a = await act("Trinity", { do: "join", faction: fac.id });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.deepEqual(fac.members, [[who.Neo.key, "Neo One", 0, 0], [who.Trinity.key, "Trinity One", 2, 0]]);
    a = await act("Trinity", { do: "invite", member: who.Neo.key });
    assert.equal(a.error, "no_right", "the lowest rank may not invite");
  });

  test("the bank: paid in, taken out by who may, and an answer that is lost", async () => {
    let a = await act("Neo", { do: "pay", amount: 30000 });
    assert.equal(a.ok, true);
    assert.equal(fac.bank, 30000);
    assert.equal(who.Neo.bank, 20000);
    bankIs("Neo");
    a = await act("Trinity", { do: "take", amount: 100 });
    assert.equal(a.error, "no_right");
    a = await act("Neo", { do: "take", amount: 30001 });
    assert.equal(a.error, "not_enough");

    // the answer is lost: the server does not know that the money came
    const op = send("Neo", { do: "take", amount: 10000 });
    let r = await call(t, "arp/commit", A, { saves: [part("Neo", { op })] });
    assert.equal(r.json.saves[0].op.delta, 10000);
    // its next save is written without it
    r = await call(t, "arp/commit", A, { saves: [part("Neo", { op: undefined })] });
    who.Neo.rev = r.json.saves[0].rev;
    assert.equal(inDb("Neo").bank, 30000, "the money is still there");
    // and the op is sent again: not done again
    r = await call(t, "arp/commit", A, { saves: [part("Neo", { op })] });
    assert.equal(r.json.factions[0].bank, 20000);
    fac = r.json.factions[0];
    a = took(r, "Neo");
    assert.equal(a.ok, true);
    assert.equal(who.Neo.bank, 30000);
    bankIs("Neo");
    took(await call(t, "arp/commit", A, { saves: [part("Neo")] }), "Neo");
    bankIs("Neo");

    // paid in, the answer lost, and the player gone: the next server has it right
    const op2 = send("Neo", { do: "pay", amount: 5000 });
    await call(t, "arp/commit", A, { saves: [part("Neo", { op: op2 })] });
    r = await call(t, "arp/commit", A, { saves: [part("Neo", { op: op2, release: true })] });
    assert.equal(r.json.saves[0].op.ok, true);
    assert.equal(r.json.factions[0].bank, 25000);
    const c = await claim("Neo", B);
    assert.equal(c.character.bank, 25000);
    assert.equal(c.faction.bank, 25000);
    assert.equal(c.opN, op2.n);
    fac = c.faction;

    // taken out, the server dies: the next claim has the money, and it is not added again
    const op3 = send("Neo", { do: "take", amount: 1000 });
    await call(t, "arp/commit", B, { saves: [part("Neo", { op: op3 })] });
    assert.equal((await claim("Neo", B)).character.bank, 26000);
    took(await call(t, "arp/commit", B, { saves: [part("Neo")] }), "Neo");
    bankIs("Neo");
    await act("Neo", { do: "pay", amount: 1000 });
    assert.equal(fac.bank, 25000);
  });

  test("two servers at once cannot take the same money", async () => {
    let a = await act("Neo", { do: "rank", member: who.Trinity.key, was: 2, to: 1 });
    assert.equal(a.ok, true);
    a = await act("Neo", { do: "right", rank: 1, was: "Officer", rights: 15 });
    assert.equal(a.ok, true);
    const [x, y] = await Promise.all([act("Neo", { do: "take", amount: 20000 }), act("Trinity", { do: "take", amount: 20000 })]);
    assert.deepEqual([x.ok, y.ok].sort(), [false, true]);
    bankIs("Neo");
    bankIs("Trinity");
    const left = t.app.db.prepare("SELECT bank FROM arp_factions WHERE id = ?").get(fac.id).bank;
    assert.equal(left, 5000);
    assert.equal(left + who.Neo.bank + who.Trinity.bank, 25000 + 25000 + 100000);
  });

  test("what it costs does not free a server's cap", async () => {
    const before = t.app.db.prepare("SELECT COALESCE(SUM(money), 0) AS n FROM arp_flow WHERE server = ?").get(B).n;
    await act("Neo", { do: "pay", amount: 5000 });
    await act("Neo", { do: "take", amount: 5000 });
    took(await call(t, "arp/commit", B, { saves: [part("Neo")] }), "Neo");
    assert.equal(t.app.db.prepare("SELECT COALESCE(SUM(money), 0) AS n FROM arp_flow WHERE server = ?").get(B).n, before);
  });

  test("a rank's pay: set by the leader, and paid out of the bank once a payday", async () => {
    const flow = (s) => t.app.db.prepare("SELECT COALESCE(SUM(money), 0) AS n FROM arp_flow WHERE server = ?").get(s).n;
    const bankOf = () => t.app.db.prepare("SELECT bank FROM arp_factions WHERE id = ?").get(fac.id).bank;
    // the last pay so many seconds further back; an hour on the clock would end the servers' reports and the leases
    const earlier = (s) => t.app.db.prepare("UPDATE arp_characters SET wage_at = wage_at - ?").run(s);
    assert.equal(fac.bank, 5000);
    assert.equal((await act("Trinity", { do: "wage" })).error, "no_pay");
    assert.equal((await act("Trinity", { do: "rpay", rank: 1, was: "Officer", pay: 400 })).error, "no_right");
    for (const pay of [30001, -1, 1.5, "400", null, undefined]) assert.equal((await act("Neo", { do: "rpay", rank: 1, was: "Officer", pay })).error, "bad_pay", String(pay));
    assert.equal((await act("Neo", { do: "rpay", rank: 1, was: "Captain", pay: 400 })).error, "changed");
    assert.equal((await act("Neo", { do: "rpay", rank: 9, was: "Officer", pay: 400 })).error, "changed");
    assert.equal((await act("Neo", { do: "rpay", rank: 1, was: "Officer", pay: 400 })).ok, true);
    assert.equal((await act("Neo", { do: "rpay", rank: 0, was: "Leader", pay: 30000 })).ok, true, "the leader's own rank too");
    assert.deepEqual(fac.ranks, [["Leader", 31, 30000], ["Officer", 15, 400], ["Member", 8, 0]]);
    assert.equal((await act("Neo", { do: "right", rank: 2, was: "Member", rights: 8 })).ok, true);
    assert.deepEqual(fac.ranks.map((r) => r[2]), [30000, 400, 0], "another change of the ranks keeps it");

    const flowA = flow(A);
    const was = who.Trinity.bank;
    // what the server says it is does not count, and the same request again does not pay again
    const op = send("Trinity", { do: "wage", amount: 5000, pay: 5000, rank: 0 });
    const r1 = await call(t, "arp/commit", A, { saves: [part("Trinity", { op })] });
    assert.deepEqual(r1.json.saves[0].op, { n: op.n, ok: true, delta: 400, faction: fac.id });
    const r2 = await call(t, "arp/commit", A, { saves: [part("Trinity", { rev: r1.json.saves[0].rev, op })] });
    assert.deepEqual(r2.json.saves[0].op, r1.json.saves[0].op, "the same answer");
    took(r2, "Trinity");
    assert.equal(who.Trinity.bank, was + 400);
    bankIs("Trinity");
    assert.equal(bankOf(), 4600);

    // a new request before the next payday, and by another way
    assert.equal((await act("Trinity", { do: "wage" })).error, "too_soon");
    earlier(3245);
    t.advance(52); // each report below takes a second
    assert.equal((await act("Trinity", { do: "wage" })).error, "too_soon");
    await call(t, "arp/commit", A, { saves: [part("Trinity", { release: true })] });
    for (const s of [A, B]) await report(t, s, NAMES.map((n, i) => player(t, n, s, i + 1, [DEV1, DEV2, DEV3][i])));
    await claim("Trinity", B);
    assert.equal((await act("Trinity", { do: "wage" })).error, "too_soon", "another server pays no sooner");
    assert.equal(bankOf(), 4600);
    bankIs("Trinity");
    t.advance(1);
    assert.equal((await act("Trinity", { do: "wage" })).delta, 400);
    assert.equal(bankOf(), 4200);
    bankIs("Trinity");
    await call(t, "arp/commit", B, { saves: [part("Trinity", { release: true })] });
    await claim("Trinity", A);
    took(await call(t, "arp/commit", A, { saves: [part("Trinity")] }), "Trinity");
    assert.equal(flow(A), flowA, "no money was created");

    // another rank, another pay; the whole pay or nothing
    assert.equal((await act("Neo", { do: "rank", member: who.Trinity.key, was: 1, to: 2 })).ok, true);
    earlier(3245);
    t.advance(60);
    assert.equal((await act("Trinity", { do: "wage" })).error, "no_pay");
    assert.equal((await act("Neo", { do: "rank", member: who.Trinity.key, was: 2, to: 1 })).ok, true);
    assert.equal((await act("Neo", { do: "take", amount: 3801 })).ok, true);
    assert.equal(bankOf(), 399);
    const poor = who.Trinity.bank;
    assert.equal((await act("Trinity", { do: "wage" })).error, "not_enough");
    assert.equal(bankOf(), 399);
    assert.equal(who.Trinity.bank, poor);
    assert.equal((await act("Neo", { do: "pay", amount: 1 })).ok, true);
    assert.equal((await act("Trinity", { do: "wage" })).delta, 400, "a refused one does not use up the payday");
    assert.equal(bankOf(), 0);
    assert.equal((await act("Smith", { do: "wage" })).error, "no_faction");

    // as it was
    assert.equal((await act("Neo", { do: "rpay", rank: 0, was: "Leader", pay: 0 })).ok, true);
    assert.equal((await act("Neo", { do: "rpay", rank: 1, was: "Officer", pay: 0 })).ok, true);
    assert.equal((await act("Neo", { do: "pay", amount: 5000 })).ok, true);
  });

  test("owe: who is not in the game is paid when the character is loaded next, once", async () => {
    const owed = () => t.app.db.prepare("SELECT member, amount, why FROM arp_owed ORDER BY id").all().map((x) => [x.member, x.amount, x.why]);
    const flow = () => t.app.db.prepare("SELECT COALESCE(SUM(money), 0) AS n FROM arp_flow").get().n;
    const rev = () => t.app.db.prepare("SELECT rev FROM arp_factions WHERE id = ?").get(fac.id).rev;
    const made = flow();
    const facRev = rev();
    const server = who.Smith.server;
    took(await call(t, "arp/commit", server, { saves: [part("Smith", { release: true })] }), "Smith");
    const smith = inDb("Smith").bank;
    const neo = who.Neo.bank;

    // the same commit's op twice, the first answer lost
    const op = send("Neo", { do: "owe", to: who.Smith.key, amount: 700 });
    let r = await call(t, "arp/commit", who.Neo.server, { saves: [part("Neo", { op })] });
    assert.deepEqual(r.json.saves[0].op, { n: op.n, ok: true, delta: 0 });
    assert.equal(r.json.factions, undefined, "no faction is in the answer, though he leads one");
    r = await call(t, "arp/commit", who.Neo.server, { saves: [part("Neo", { rev: r.json.saves[0].rev, op })] });
    assert.deepEqual(took(r, "Neo"), { n: op.n, ok: true, delta: 0 });
    assert.deepEqual(owed(), [[who.Smith.key, 700, "property sold"]]);
    assert.equal(who.Neo.bank, neo - 700);
    bankIs("Neo");
    assert.equal(rev(), facRev);
    const log = t.app.db.prepare("SELECT action, detail FROM arp_log WHERE action = 'owe'").all();
    assert.deepEqual(log.map((x) => JSON.parse(x.detail)), [{ to: who.Smith.key, amount: 700 }]);

    // paid out at the next load, and not at the one after it
    assert.equal((await claim("Smith", server)).character.bank, smith + 700);
    assert.deepEqual(owed(), []);
    took(await call(t, "arp/commit", server, { saves: [part("Smith")] }), "Smith");
    bankIs("Smith");
    assert.equal((await claim("Smith", server)).character.bank, smith + 700);

    // a payer without a faction
    assert.deepEqual(await act("Smith", { do: "owe", to: who.Neo.key, amount: 700 }), { n: who.Smith.n, ok: true, delta: 0 });
    assert.deepEqual(owed(), [[who.Neo.key, 700, "property sold"]]);
    const c = await claim("Neo", who.Neo.server);
    assert.equal(c.character.bank, neo);

    // refused: given back
    for (const to of ["", "c", "c0", "c01", "a1", "c1x", " c1", "fac:1", 5, null, undefined, [who.Smith.key], who.Neo.key]) {
      const a = await act("Neo", { do: "owe", to, amount: 50 });
      assert.deepEqual([a.ok, a.error, a.delta, a.faction], [false, "bad_to", 50, undefined], String(to));
      assert.equal(who.Neo.bank, neo);
      bankIs("Neo");
    }
    assert.deepEqual(owed(), []);
    // a character that is no more, and nothing to pay
    assert.equal((await act("Neo", { do: "owe", to: "c999999", amount: 50 })).ok, true);
    assert.equal(who.Neo.bank, neo - 50);
    assert.equal((await act("Neo", { do: "owe", to: who.Smith.key, amount: 0 })).ok, true);
    assert.deepEqual(owed(), []);
    assert.equal(flow(), made, "no money was created, and none that is gone frees the cap");
    assert.equal((await call(t, "arp/commit", who.Neo.server, { saves: [part("Neo", { op: { n: who.Neo.n + 1, do: "owe", to: who.Smith.key, amount: -5 } })] })).status, 400);
  });

  test("renew: the factions that changed since, and nothing else", async () => {
    let r = await call(t, "arp/renew", A, { factions: [[fac.id, fac.rev], [5, 1]] });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.factions, [{ id: 5, gone: true }]);
    const rev = fac.rev;
    await act("Neo", { do: "rnew", name: "Recruit" });
    r = await call(t, "arp/renew", A, { factions: [[fac.id, rev]] });
    assert.equal(r.json.factions[0].ranks.length, 4);
    assert.equal((await call(t, "arp/renew", A, {})).json.factions, undefined);
  });

  test("ranks: by the leader, and not on an out of date list", async () => {
    assert.equal((await act("Trinity", { do: "rname", rank: 1, was: "Officer", name: "Captain" })).error, "no_right");
    assert.equal((await act("Neo", { do: "rname", rank: 1, was: "Officer", name: "Captain" })).ok, true);
    assert.equal((await act("Neo", { do: "rdel", rank: 1, was: "Officer" })).error, "changed");
    assert.equal((await act("Neo", { do: "rdel", rank: 1, was: "Captain" })).ok, true);
    assert.deepEqual(fac.ranks.map((x) => x[0]), ["Leader", "Member", "Recruit"]);
    assert.deepEqual(fac.members.map((m) => m[2]), [0, 1]);
    assert.equal((await act("Neo", { do: "right", rank: 0, was: "Leader", rights: 0 })).error, "changed", "the leader's own rank stays");
    assert.equal((await act("Neo", { do: "rdel", rank: 2, was: "Recruit" })).ok, true);
    assert.equal((await act("Neo", { do: "rdel", rank: 1, was: "Member" })).error, "last");
  });

  test("nobody acts on who stands as high, and the leader cannot leave or be deleted", async () => {
    assert.equal((await act("Neo", { do: "right", rank: 1, was: "Member", rights: 31 })).ok, true);
    assert.equal((await act("Trinity", { do: "dismiss", member: who.Neo.key })).error, "no_right");
    assert.equal((await act("Trinity", { do: "rank", member: who.Trinity.key, was: 1, to: 0 })).error, "no_right");
    assert.equal((await act("Trinity", { do: "leader", member: who.Trinity.key })).error, "no_right");
    assert.equal((await act("Neo", { do: "leave" })).error, "leader");
    const r = await call(t, "arp/delete", B, { id: id("Neo", B), slot: 1, name: "Neo One" });
    assert.equal(r.json.error, "leads_faction");
  });

  test("a ship with the faction in its crew concerns everybody whose rank may use ships", async () => {
    const num = (await call(t, "arp/ships/numbers", B)).json;
    const ship = { id: num.ships[0], rev: 0, kind: "Cargo Ship", name: "Nebuchadnezzar", owner: who.Neo.key, ownerName: "Neo One", deed: num.deeds[0], state: 0, map: "", bay: 0, fuel: 0, due: 0, price: 0, empty: 0, guns: "",
      crew: [["fac:" + fac.id, "Red Pill", 9]], cargo: [], release: true };
    let r = await call(t, "arp/commit", B, { ships: [ship] });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/ships/list", A, { id: id("Trinity", A), slot: 1 });
    assert.deepEqual(r.json.ships.map((x) => x.id), [ship.id]);
    await act("Neo", { do: "right", rank: 1, was: "Member", rights: 0 });
    r = await call(t, "arp/ships/list", A, { id: id("Trinity", A), slot: 1 });
    assert.deepEqual(r.json.ships, []);
    assert.deepEqual((await call(t, "arp/ships/list", B, { id: id("Smith", B), slot: 1 })).json.ships, []);
  });

  test("a server that does not have the player changes nothing", async () => {
    const r = await call(t, "arp/commit", A, { saves: [{ ...part("Neo"), id: id("Neo", A), op: { n: who.Neo.n + 1, do: "take", amount: 1 } }] });
    assert.equal(r.json.saves[0].error, "not_leased");
    assert.equal(r.json.saves[0].op, undefined);
    assert.equal((await call(t, "arp/commit", B, { saves: [part("Neo", { op: { n: who.Neo.n + 1, do: "constructor" } })] })).status, 400);
    assert.equal((await call(t, "arp/commit", B, { saves: [part("Neo", { op: { n: who.Neo.n + 1, do: "pay", amount: -5 } })] })).status, 400);
  });

  test("site admins: the list, a new name, and the end with the bank to its leader", async () => {
    const path = "/api/presence/arp/admin/factions";
    assert.equal((await request(t.base, "GET", path)).status, 401);
    let r = await request(t.base, "GET", path + "?q=red", { cookie: admin });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.factions.map((f) => [f.name, f.members, f.leader]), [["Red Pill", 2, "Neo One"]]);
    r = await request(t.base, "POST", path + "/" + fac.id + "/rename", { cookie: admin, body: { name: "Blue Pill" } });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.faction.name, "Blue Pill");
    r = await request(t.base, "POST", path + "/" + fac.id + "/end", { cookie: admin, body: { name: "Red Pill" } });
    assert.equal(r.status, 400);
    const bank = t.app.db.prepare("SELECT bank FROM arp_factions WHERE id = ?").get(fac.id).bank;
    assert.equal(bank, 5000);
    r = await request(t.base, "POST", path + "/" + fac.id + "/end", { cookie: admin, body: { name: "Blue Pill" } });
    assert.equal(r.status, 200, r.text);
    const was = inDb("Neo").bank;
    const c = await claim("Neo", B);
    assert.equal(c.faction, undefined);
    assert.equal(c.character.bank, was + bank);
    r = await call(t, "arp/renew", A, { factions: [[fac.id, fac.rev]] });
    assert.deepEqual(r.json.factions, [{ id: fac.id, gone: true }]);
  });

  test("ended by its leader, and led on when the leader's character is gone", async () => {
    await claim("Trinity", A);
    let a = await act("Neo", { do: "found", name: "Red Pill", amount: 1000 });
    assert.equal(a.ok, true, "an ended one's name is free");
    await act("Neo", { do: "pay", amount: 2000 });
    const was = who.Neo.bank;
    assert.equal((await act("Neo", { do: "end", name: "red" })).error, "confirm");
    assert.equal((await act("Neo", { do: "end", name: "red pill" })).ok, true);
    assert.equal(who.Neo.bank, was + 2000);
    bankIs("Neo");

    a = await act("Trinity", { do: "found", name: "Zion", amount: 0 });
    const zion = a.faction;
    await call(t, "arp/commit", B, { saves: [part("Neo", { release: true })] });
    await claim("Neo", A);
    await act("Trinity", { do: "invite", member: who.Neo.key });
    assert.equal((await act("Neo", { do: "join", faction: zion })).ok, true);
    await call(t, "arp/commit", A, { saves: [part("Trinity", { release: true })] });
    const r = await request(t.base, "DELETE", "/api/presence/arp/admin/characters/" + who.Trinity.key.slice(1), { cookie: admin, body: { name: "Trinity One" } });
    assert.equal(r.status, 200, r.text);
    const f = (await call(t, "arp/renew", A, { factions: [[zion, 0]] })).json.factions[0];
    assert.deepEqual(f.members, [[who.Neo.key, "Neo One", 0, 0]]);
  });

  test("the plaques: hidden by the leader for all, by a member for the own one, and by nobody at first", async () => {
    await call(t, "arp/commit", B, { saves: [part("Smith", { release: true })] });
    await claim("Smith", A);
    await act("Neo", { do: "pay", amount: 10 });
    const num = fac.id;
    const join = async () => {
      assert.equal((await act("Neo", { do: "invite", member: who.Smith.key })).ok, true);
      const a = await act("Smith", { do: "join", faction: num });
      assert.equal(a.ok, true, JSON.stringify(a));
    };
    const shown = () => [fac.hidden, ...fac.members.map((m) => m[3])];
    await join();
    assert.deepEqual(shown(), [0, 0, 0], "a faction and a membership start as shown");

    // the faction's is the leader's
    assert.equal((await act("Smith", { do: "plaque", hidden: 1 })).error, "no_right");
    for (const hidden of [undefined, 2, -1, "1", true]) assert.equal((await act("Neo", { do: "plaque", hidden })).error, "bad_request");
    assert.deepEqual(shown(), [0, 0, 0]);
    const rev = fac.rev;
    assert.equal((await act("Neo", { do: "plaque", hidden: 1 })).ok, true);
    assert.deepEqual(shown(), [1, 0, 0]);
    let r = await call(t, "arp/renew", B, { factions: [[num, rev]] });
    assert.equal(r.json.factions[0].hidden, 1, "another server hears it");

    // a server whose plugin does not know the setting sends every other change, and it stays
    await act("Neo", { do: "rname", rank: 1, was: "Officer", name: "Captain" });
    await act("Neo", { do: "rank", member: who.Smith.key, was: 2, to: 1 });
    await act("Neo", { do: "rpay", rank: 1, was: "Captain", pay: 5 });
    assert.deepEqual(shown(), [1, 0, 0]);

    // a member's own
    for (const hidden of [undefined, 2]) assert.equal((await act("Smith", { do: "self", hidden })).error, "bad_request");
    assert.equal((await act("Smith", { do: "self", hidden: 1 })).ok, true);
    assert.deepEqual(shown(), [1, 0, 1]);
    assert.equal((await act("Neo", { do: "plaque", hidden: 0 })).ok, true);
    assert.deepEqual(shown(), [0, 0, 1], "the leader's does not change it");
    await act("Neo", { do: "leader", member: who.Smith.key });
    assert.deepEqual(fac.members.map((m) => [m[0], m[2], m[3]]), [[who.Smith.key, 0, 1], [who.Neo.key, 1, 0]], "nor does another rank");
    await act("Smith", { do: "leader", member: who.Neo.key });

    // it goes with the character to the next server
    await call(t, "arp/commit", A, { saves: [part("Smith", { release: true })] });
    r = await claim("Smith", B);
    assert.equal(r.faction.members.find((m) => m[0] === who.Smith.key)[3], 1);
    await call(t, "arp/commit", B, { saves: [part("Smith", { release: true })] });
    await claim("Smith", A);

    // and ends with the membership
    assert.equal((await act("Smith", { do: "leave" })).ok, true);
    assert.equal((await act("Smith", { do: "self", hidden: 1 })).error, "no_faction");
    await join();
    assert.deepEqual(shown(), [0, 0, 0]);
  });

  test("the model: the leader's, a plain name, and every server hears it", async () => {
    await act("Neo", { do: "pay", amount: 10 });
    const num = fac.id, rev = fac.rev;
    assert.equal(fac.model, "", "none at first");
    assert.equal((await act("Smith", { do: "model", model: "prole_fem" })).error, "no_right");
    for (const model of [undefined, null, 1, {}, ["prole_fem"], "a b", "../prole", "a/b", "a\\b", "a.mdl", "a\n", 'a"', "\u00e9", "a".repeat(32)])
      assert.equal((await act("Neo", { do: "model", model })).error, "bad_request", JSON.stringify(model));
    assert.deepEqual([fac.model, fac.rev], ["", rev]);
    assert.equal((await act("Neo", { do: "model", model: "XCCP-sgg_2" })).ok, true);
    assert.equal(fac.model, "XCCP-sgg_2");
    const r = await call(t, "arp/renew", B, { factions: [[num, rev]] });
    assert.equal(r.json.factions[0].model, "XCCP-sgg_2", "another server hears it");
    await act("Neo", { do: "plaque", hidden: 1 });
    await act("Neo", { do: "plaque", hidden: 0 });
    assert.equal(fac.model, "XCCP-sgg_2", "another change leaves it");
    assert.equal((await act("Neo", { do: "model", model: "a".repeat(31) })).ok, true);
    assert.equal((await act("Neo", { do: "model", model: "" })).ok, true);
    assert.equal(fac.model, "", "and none again");
  });
});
