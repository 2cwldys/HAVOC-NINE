// The central crafting benches (modules/presence/arpbenches.js): put up and packed up in one step with the player's save, the same on
// every server, gone with their character, and an admin's for good.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, B, C, DEV1 } from "./arp-helpers.js";

const MAP = "h9_tsrp_hive";
const OTHER = "h9_tsrp_newbyzantium";
const DEV2 = "22".repeat(16);
const NAMES = ["Neo", "Trinity"];

describe("the crafting benches", () => {
  let t;
  let seq = 0;
  const who = {};
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  // one save with the items as they are after it, and what it asks for
  const act = async (name, op, items, n) => {
    const w = who[name];
    const body = { id: id(name, A), slot: 1, rev: w.rev, money: w.money, bank: w.bank, seen: w.n, op: { n: n || w.n + 1, ...op } };
    if (items) body.containers = [{ id: w.inv.id, rev: w.inv.rev, items }];
    const r = await signed(t, "arp/commit", A, { seq: ++seq, saves: [body] });
    assert.equal(r.status, 200, r.text);
    const s = r.json.saves[0];
    assert.ok(!s.error, r.text);
    w.rev = s.rev;
    if (items) w.inv.rev = s.containers.find((k) => k.id === w.inv.id).rev;
    w.n = s.op.n;
    return s.op;
  };
  const put = (name, at, map = MAP) => act(name, { do: "bench", act: "put", map, at });
  const take = (name, bench) => act(name, { do: "bench", act: "take", bench });
  const list = async (server = A, map = MAP) => {
    const r = await signed(t, "arp/benches", server, { map });
    assert.equal(r.status, 200, r.text);
    return r.json.benches;
  };
  const set = (fields, server = A) => signed(t, "arp/benches/set", server, { map: MAP, ...fields });
  const itemsOf = (name) => Object.fromEntries(t.app.db.prepare("SELECT item, num FROM arp_items WHERE container_id = ?").all(who[name].inv.id).map((r) => [r.item, r.num]));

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
    await act("Neo", { do: "wage" }, { "Crafting Bench": 1, "Lighter": 2 });
    assert.deepEqual(itemsOf("Neo"), { "Crafting Bench": 1, "Lighter": 2 });
    const a = await act("Neo", { do: "bench", act: "put", map: MAP, at: [100, -200, 36, 270] }, { "Lighter": 2 });
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.ok(a.bench > 0 && a.delta === 0 && a.faction === undefined);
    mine = a.bench;
    const want = [[mine, 100, -200, 36, 270, "craft", who.Neo.key, "Neo One"]];
    assert.deepEqual([await list(), await list(B), await list(A, OTHER)], [want, want, []]);
    assert.deepEqual(itemsOf("Neo"), { "Lighter": 2 });
    const log = t.app.db.prepare("SELECT detail FROM arp_log WHERE action = 'bench' ORDER BY id DESC LIMIT 1").get();
    assert.match(log.detail, /"put"/);
  });

  test("the same op sent again puts up no second one", async () => {
    const a = await act("Neo", { do: "bench", act: "put", map: MAP, at: [500, 500, 36, 0] }, null, who.Neo.n);
    assert.deepEqual([a.ok, a.bench], [true, mine]);
    assert.equal((await list()).length, 1);
  });

  test("refused: a second one, one in another, no place, a map that is not central", async () => {
    const no = async (name, op, error) => {
      const a = await act(name, { do: "bench", ...op });
      assert.deepEqual([a.ok, a.error, a.delta], [false, error, 0], JSON.stringify(a));
      assert.ok(a.message.length > 5 && a.message.length < 150);
    };
    await no("Neo", { act: "put", map: MAP, at: [900, 0, 36, 0] }, "has_one");
    await no("Trinity", { act: "put", map: MAP, at: [110, -190, 36, 0] }, "too_near");
    for (const kind of ["A b", "", 5, false]) await no("Trinity", { act: "put", map: MAP, at: [900, 0, 36, 0], kind }, "bad_request");
    // one of another kind he may have
    const gun = await act("Neo", { do: "bench", act: "put", kind: "gun", map: MAP, at: [900, 0, 36, 0] });
    assert.equal(gun.ok, true, JSON.stringify(gun));
    assert.equal((await list()).find((b) => b[0] === gun.bench)[5], "gun");
    await no("Neo", { act: "put", kind: "gun", map: MAP, at: [1200, 0, 36, 0] }, "has_one");
    assert.equal((await take("Neo", gun.bench)).ok, true);
    // nor one for each of his characters
    const db = t.app.db, was = db.prepare("SELECT account_id FROM arp_characters WHERE id = ?").get(who.Neo.num).account_id;
    const second = Number(db.prepare("INSERT INTO arp_characters (account_id, slot, name, created_at, updated_at) VALUES (?, 2, 'Neo Two', 1, 1)").run(was).lastInsertRowid);
    db.prepare("UPDATE arp_benches SET owner_id = ? WHERE num = ?").run(second, mine);
    await no("Neo", { act: "put", map: MAP, at: [900, 0, 36, 0] }, "has_one");
    db.prepare("UPDATE arp_benches SET owner_id = ? WHERE num = ?").run(who.Neo.num, mine);
    for (const at of [null, [1, 2, 3], [1, 2, 3, 360], [1.5, 2, 3, 0], ["1", 2, 3, 0], [1e9, 2, 3, 0]]) await no("Trinity", { act: "put", map: MAP, at }, "bad_request");
    await no("Trinity", { act: "put", map: "../x", at: [1, 2, 3, 0] }, "bad_request");
    await no("Trinity", { act: "put", map: "tsrp_mine", at: [1, 2, 3, 0] }, "bad_map");
    await no("Trinity", { act: "burn" }, "bad_request");
    await no("Trinity", { act: "take", bench: mine }, "not_yours");
    await no("Trinity", { act: "take", bench: 9999 }, "gone");
    assert.equal((await list()).length, 1);
  });

  test("on another map he may have one too; packed up it is gone once", async () => {
    const a = await put("Neo", [0, 0, 36, 90], OTHER);
    assert.equal(a.ok, true, JSON.stringify(a));
    assert.equal((await list(B, OTHER)).length, 1);
    // turned where it stands, by its owner alone
    const turn = (name, yaw) => act(name, { do: "bench", act: "turn", bench: a.bench, yaw });
    assert.equal((await turn("Trinity", 180)).error, "not_yours");
    assert.equal((await turn("Neo", 360)).error, "bad_request");
    assert.equal((await turn("Neo", 180)).ok, true);
    assert.equal((await list(B, OTHER))[0][4], 180);
    assert.deepEqual([(await take("Neo", a.bench)).ok, (await take("Neo", a.bench)).error], [true, "gone"]);
    assert.deepEqual(await list(B, OTHER), []);
  });

  let fixed;
  test("an admin's is nobody's, and an admin takes away any", async () => {
    let r = await set({ num: 0, kind: "forge", at: [1000, 1000, 36, 180] });
    assert.equal(r.status, 200, r.text);
    fixed = r.json.bench;
    assert.deepEqual((await list(B)).find((b) => b[0] === fixed), [fixed, 1000, 1000, 36, 180, "forge", "", ""]);
    assert.equal((await take("Trinity", fixed)).error, "not_yours");
    assert.equal((await set({ num: 0, kind: "forge", at: [1000, 1010, 36, 180] })).status, 409);
    for (const bad of [{ num: 0, kind: "A b", at: [5, 5, 5, 0] }, { num: 0, kind: "any" }, { num: -1 }, { num: "1" }, {}]) assert.equal((await set(bad)).status, 400, JSON.stringify(bad));
    assert.equal((await set({ num: fixed, map: OTHER })).status, 404, "that is on another map");
    assert.deepEqual([(await set({ num: fixed, yaw: 270 })).status, (await set({ num: fixed, yaw: -90 })).status], [200, 400]);
    assert.equal((await list()).find((b) => b[0] === fixed)[4], 270);
    r = await set({ num: fixed }, B);
    assert.equal(r.status, 200, r.text);
    assert.equal((await set({ num: fixed })).status, 404);
    const b = await put("Trinity", [700, 0, 36, 0]);
    assert.equal((await set({ num: b.bench })).status, 200);
    assert.equal((await take("Trinity", b.bench)).error, "gone");
  });

  test("a map holds no more than benchMap", async () => {
    const add = t.app.db.prepare("INSERT INTO arp_benches (map, x, y, z, yaw, at) VALUES (?, ?, 5000, 0, 0, 1)");
    const n = (await list()).length;
    for (let i = n; i < 48; i++) add.run(MAP, 1000 + i * 100);
    assert.equal((await put("Trinity", [-900, -900, 36, 0])).error, "full");
    assert.equal((await set({ num: 0, kind: "any", at: [-900, -900, 36, 0] })).status, 409);
    const l = await list();
    assert.equal(l.length, 48);
    t.app.db.prepare("DELETE FROM arp_benches WHERE y = 5000").run();
  });

  test("it goes with its character, and only an authentic server is answered", async () => {
    assert.equal((await list()).length, 1);
    t.app.db.prepare("DELETE FROM arp_characters WHERE id = ?").run(who.Neo.num);
    assert.deepEqual(await list(), []);
    assert.equal((await signed(t, "arp/benches", C, { map: MAP })).status, 403);
    assert.equal((await set({ num: 0, kind: "any", at: [1, 1, 1, 0] }, C)).status, 403);
    assert.ok((await request(t.base, "POST", "/api/presence/arp/benches", { body: { map: MAP } })).status >= 400);
    assert.equal((await signed(t, "arp/benches", A, {})).status, 400);
  });
});
