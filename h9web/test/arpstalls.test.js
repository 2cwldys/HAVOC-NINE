// The central market stalls (modules/presence/arpstalls.js): set down, stocked, bought from and packed up in one step with the
// player's save, the same on every server; the seller is owed what a sale brings, the police take contraband off one, an admin of a
// game destroys one, and a stall goes with its character.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, B, C, DEV1 } from "./arp-helpers.js";

const MAP = "h9_tsrp_hive";
const OTHER = "h9_tsrp_newbyzantium";
const DEV2 = "22".repeat(16);
const NAMES = ["Neo", "Trinity"];

describe("the market stalls", () => {
  let t;
  let seq = 0;
  const who = {};
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  // one save with the money and the items as they are after it, and what it asks for
  const act = async (name, op, items, n, money) => {
    const w = who[name];
    if (money !== undefined) w.money = money;
    const body = { id: id(name, A), slot: 1, rev: w.rev, money: w.money, bank: w.bank, seen: w.n, op: { n: n || w.n + 1, amount: 0, ...op } };
    if (items) body.containers = [{ id: w.inv.id, rev: w.inv.rev, items }];
    const r = await signed(t, "arp/commit", A, { seq: ++seq, saves: [body] });
    assert.equal(r.status, 200, r.text);
    const s = r.json.saves[0];
    assert.ok(!s.error, r.text);
    w.rev = s.rev;
    if (items) w.inv.rev = s.containers.find((k) => k.id === w.inv.id).rev;
    w.n = s.op.n;
    w.bank += s.op.delta || 0;
    return s.op;
  };
  const stall = (name, op, items, money) => act(name, { do: "stall", ...op }, items, undefined, money);
  const list = async (server = A, map = MAP) => {
    const r = await signed(t, "arp/stalls", server, { map });
    assert.equal(r.status, 200, r.text);
    return r.json.stalls;
  };
  const set = (fields, server = A) => signed(t, "arp/stalls/set", server, { map: MAP, ...fields });
  const itemsOf = (name) => Object.fromEntries(t.app.db.prepare("SELECT item, num FROM arp_items WHERE container_id = ?").all(who[name].inv.id).map((r) => [r.item, r.num]));
  const owed = () => t.app.db.prepare("SELECT member, amount, why FROM arp_owed ORDER BY id").all().map((o) => ({ ...o }));

  before(async () => {
    t = await app();
    for (const n of NAMES) await signup(t.base, n);
    for (const s of [A, B]) await report(t, s, NAMES.map((n, i) => player(t, n, s, i + 1, [DEV1, DEV2][i])));
    for (const n of NAMES) {
      await signed(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      const r = await signed(t, "arp/claim", A, { id: id(n, A), slot: 1 });
      assert.equal(r.status, 200, r.text);
      const ch = r.json.character;
      who[n] = { key: r.json.member, num: Number(r.json.member.slice(1)), rev: ch.rev, money: ch.money, bank: ch.bank, n: r.json.opN, inv: { ...(ch.containers || r.json.containers).find((k) => k.kind === "inventory") } };
    }
  });
  after(async () => {
    await t.close();
  });

  let mine;
  test("a player's stands on every server, with the item gone in the same step", async () => {
    assert.deepEqual(await list(), []);
    await act("Neo", { do: "wage" }, { "Market Stall": 1, "Rope": 10, "Smuggler": 3 });
    const a = await stall("Neo", { act: "put", map: MAP, at: [100, -200, -306, 90], title: "Rope & Co.", town: "pc" }, { "Rope": 10, "Smuggler": 3 });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.ok(a.stall > 0 && a.delta === 0 && a.faction === undefined);
    mine = a.stall;
    const want = [[mine, 100, -200, -306, 90, who.Neo.key, "Neo One", "Rope & Co.", "pc", 1, []]];
    assert.deepEqual([await list(), await list(B), await list(A, OTHER)], [want, want, []]);
    assert.deepEqual(itemsOf("Neo"), { "Rope": 10, "Smuggler": 3 });
  });

  test("one to a character, on every map together; no place, no map, no kind of act", async () => {
    const no = async (name, op, error) => {
      const a = await stall(name, op);
      assert.deepEqual([a.ok, a.error, a.delta], [false, error, 0], JSON.stringify(a));
      assert.ok(a.message.length > 5 && a.message.length < 150);
    };
    await no("Neo", { act: "put", map: OTHER, at: [0, 0, 0, 0] }, "has_one");
    await no("Trinity", { act: "put", map: MAP, at: [110, -190, -306, 0] }, "too_near");
    for (const at of [null, [1, 2, 3], [1, 2, 3, 360], [1.5, 2, 3, 0], [1e9, 2, 3, 0]]) await no("Trinity", { act: "put", map: MAP, at }, "bad_request");
    await no("Trinity", { act: "put", map: MAP, at: [900, 0, 0, 0], town: "Paradise City" }, "bad_request");
    await no("Trinity", { act: "put", map: "tsrp_mine", at: [1, 2, 3, 0] }, "bad_map");
    await no("Trinity", { act: "burn", stall: mine }, "bad_request");
    await no("Trinity", { act: "name", stall: mine, title: "Mine now" }, "not_yours");
    await no("Trinity", { act: "take", stall: mine }, "not_yours");
    await no("Neo", { act: "take", stall: 9999 }, "gone");
    // only a purchase costs anything: what was taken for another op is given back
    const paid = await stall("Neo", { act: "name", stall: mine, title: "x", amount: 5 });
    assert.deepEqual([paid.ok, paid.error, paid.delta], [false, "bad_request", 5]);
    assert.equal((await list()).length, 1);
  });

  test("its owner stocks it, prices it, names it and takes things back", async () => {
    let a = await stall("Neo", { act: "stock", stall: mine, cell: 0, item: "Rope", num: 6, price: 0 }, { "Rope": 4, "Smuggler": 3 });
    assert.equal(a.ok, true, JSON.stringify(a));
    a = await stall("Neo", { act: "stock", stall: mine, cell: 3, item: "Smuggler", num: 3, price: 900 }, { "Rope": 4 });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.equal((await stall("Neo", { act: "stock", stall: mine, cell: 0, item: "Smuggler", num: 1 })).error, "taken");
    assert.equal((await stall("Neo", { act: "stock", stall: mine, cell: 24, item: "Rope", num: 1 })).error, "bad_request");
    assert.equal((await stall("Neo", { act: "stock", stall: mine, cell: 5, item: "Ship Deed H9-1234", num: 1 })).error, "bad_request");
    assert.equal((await stall("Neo", { act: "price", stall: mine, cell: 0, price: 25 })).ok, true);
    assert.equal((await stall("Neo", { act: "price", stall: mine, cell: 7, price: 25 })).error, "sold_out");
    assert.equal((await stall("Neo", { act: "name", stall: mine, title: "  Ropes\tfor all  " })).ok, true);
    a = await stall("Neo", { act: "unstock", stall: mine, cell: 0, item: "Rope", num: 1 }, { "Rope": 5 });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.equal((await stall("Neo", { act: "unstock", stall: mine, cell: 0, item: "Rope", num: 9 })).error, "sold_out");
    const [s] = await list(B);
    assert.deepEqual([s[7], s[10]], ["Ropes for all", [[0, "Rope", 5, 25], [3, "Smuggler", 3, 900]]]);
    assert.ok(s[9] > 1, "every change counts in its rev");
  });

  test("a purchase: the buyer pays, the seller is owed what is left after the tax", async () => {
    t.app.db.prepare("UPDATE arp_characters SET money = 1000 WHERE id = ?").run(who.Trinity.num);
    who.Trinity.money = 1000;
    const buy = (fields, items, money) => stall("Trinity", { act: "buy", stall: mine, cell: 0, item: "Rope", ...fields }, items, money);
    const a = await buy({ num: 2, price: 25, amount: 50, tax: 5 }, { "Rope": 2 }, 950);
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.deepEqual(owed(), [{ member: who.Neo.key, amount: 45, why: "stall sale" }]);
    assert.deepEqual((await list())[0][10][0], [0, "Rope", 3, 25]);
    // refused: the price, the stock, the sums, his own stall; what it cost is given back into the bank
    const bank = who.Trinity.bank;
    let r = await buy({ num: 1, price: 20, amount: 20, tax: 0 }, { "Rope": 3 }, 930);
    assert.deepEqual([r.ok, r.error, r.delta], [false, "price", 20]);
    assert.equal(who.Trinity.bank, bank + 20);
    r = await buy({ num: 4, price: 25, amount: 100, tax: 0 });
    assert.deepEqual([r.error, r.delta], ["sold_out", 100]);
    r = await buy({ num: 1, price: 25, amount: 30, tax: 0 });
    assert.equal(r.error, "bad_request");
    r = await buy({ num: 1, price: 25, amount: 25, tax: 26 });
    assert.equal(r.error, "bad_request");
    r = await stall("Neo", { act: "buy", stall: mine, cell: 0, item: "Rope", num: 1, price: 25, amount: 25, tax: 0 });
    assert.equal(r.error, "yours");
    // the seller plays on the buyer's server: that server pays him, nothing is owed
    r = await buy({ num: 1, price: 25, amount: 25, tax: 2, here: true }, { "Rope": 3 });
    assert.equal(r.ok, true, JSON.stringify(r));
    assert.equal(owed().length, 1);
    // the last one empties the cell
    r = await buy({ num: 2, price: 25, amount: 50, tax: 0 }, { "Rope": 5 });
    assert.equal(r.ok, true, JSON.stringify(r));
    assert.deepEqual((await list())[0][10], [[3, "Smuggler", 3, 900]]);
    const log = t.app.db.prepare("SELECT detail FROM arp_log WHERE action = 'stall' ORDER BY id DESC LIMIT 1").get();
    assert.match(log.detail, /"buy"/);
  });

  test("the police take contraband off it, and it is gone", async () => {
    assert.equal((await stall("Trinity", { act: "seize", stall: mine, cell: 3, item: "Smuggler", num: 3 })).ok, true);
    assert.deepEqual((await list())[0][10], []);
    assert.equal((await stall("Trinity", { act: "seize", stall: mine, cell: 3, item: "Smuggler", num: 1 })).error, "sold_out");
  });

  test("packed up by its owner, or by an admin of the game; destroyed by one", async () => {
    assert.equal((await stall("Neo", { act: "stock", stall: mine, cell: 1, item: "Rope", num: 5, price: 10 }, {})).ok, true);
    // what was in it is in the save of who packs it up
    const a = await stall("Neo", { act: "take", stall: mine }, { "Rope": 5, "Market Stall": 1 });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.deepEqual(await list(), []);
    assert.equal((await stall("Neo", { act: "take", stall: mine })).error, "gone");
    // an admin's pick-up of somebody else's
    const b = await stall("Neo", { act: "put", map: MAP, at: [500, 500, -306, 0] }, { "Rope": 5 });
    assert.equal(b.ok, true, JSON.stringify(b));
    assert.equal((await stall("Trinity", { act: "take", stall: b.stall })).error, "not_yours");
    assert.equal((await stall("Trinity", { act: "take", stall: b.stall, admin: true }, { "Rope": 5, "Market Stall": 1 })).ok, true);
    assert.deepEqual(await list(), []);
    // destroyed by the server's admin
    const c = await stall("Neo", { act: "put", map: MAP, at: [700, 500, -306, 0] });
    assert.equal(c.ok, true, JSON.stringify(c));
    assert.equal((await set({ num: c.stall, map: OTHER })).status, 404, "that is on another map");
    for (const bad of [{ num: 0 }, { num: "1" }, {}]) assert.equal((await set(bad)).status, 400, JSON.stringify(bad));
    assert.equal((await set({ num: c.stall }, B)).status, 200);
    assert.equal((await set({ num: c.stall })).status, 404);
    assert.deepEqual(await list(), []);
  });

  test("a map holds no more than stallMap", async () => {
    const owner = who.Trinity.num;
    const add = t.app.db.prepare("INSERT INTO arp_stalls (map, x, y, z, yaw, owner_id, at) VALUES (?, ?, 5000, 0, 0, ?, 1)");
    for (let i = 0; i < 24; i++) add.run(MAP, 1000 + i * 100, owner);
    assert.equal((await stall("Neo", { act: "put", map: MAP, at: [-900, -900, 0, 0] })).error, "full");
    t.app.db.prepare("DELETE FROM arp_stalls WHERE y = 5000").run();
  });

  test("it goes with its character, and only an authentic server is answered", async () => {
    const a = await stall("Neo", { act: "put", map: MAP, at: [-900, -900, 0, 0] });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.equal((await stall("Neo", { act: "stock", stall: a.stall, cell: 0, item: "Rope", num: 1, price: 5 })).ok, true);
    assert.equal((await list()).length, 1);
    t.app.db.prepare("DELETE FROM arp_characters WHERE id = ?").run(who.Neo.num);
    assert.deepEqual(await list(), []);
    assert.equal(t.app.db.prepare("SELECT COUNT(*) AS n FROM arp_stall_items").get().n, 0);
    assert.equal((await signed(t, "arp/stalls", C, { map: MAP })).status, 403);
    assert.equal((await set({ num: 1 }, C)).status, 403);
    assert.ok((await request(t.base, "POST", "/api/presence/arp/stalls", { body: { map: MAP } })).status >= 400);
    assert.equal((await signed(t, "arp/stalls", A, {})).status, 400);
  });
});
