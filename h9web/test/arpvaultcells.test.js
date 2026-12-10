// A container keeps the cell of each stack (arp.js, the field cells; ARP_H9Vault's bank storage with arp_h9_vault_cells 1): a save
// sets them, a claim on another server gives them back, and they never change a count or a rev.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { signup } from "./helpers.js";
import { DEV1, A, B, app, call, report, player, pidOf, clientIdFor } from "./arp-helpers.js";

describe("the cells of a bank storage", () => {
  let t;
  let ch;
  let bank;
  let inv;
  const id = (server) => clientIdFor(pidOf(t, "Neo"), server);
  const row = () => t.app.db.prepare("SELECT * FROM arp_containers WHERE id = ?").get(bank.id);
  const cells = () => (row().cells === null ? null : JSON.parse(row().cells));
  const save = (server, items, more = {}) => call(t, "arp/save", server, { id: id(server), slot: 1, rev: ch.rev, money: 0, bank: 0,
    containers: [{ id: bank.id, rev: bank.rev, items, ...more }] });
  const saved = async (server, items, more) => {
    const r = await save(server, items, more);
    assert.equal(r.status, 200, r.text);
    ch.rev = r.json.rev;
    bank.rev = r.json.containers.find((k) => k.id === bank.id).rev;
    return r;
  };

  before(async () => {
    t = await app();
    await signup(t.base, "Neo");
    await report(t, A, [player(t, "Neo", A, 1, DEV1)]);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
    assert.equal((await call(t, "arp/create", A, { id: id(A), slot: 1, name: "Thomas Anderson" })).status, 200);
    const r = await call(t, "arp/claim", A, { id: id(A), slot: 1 });
    assert.equal(r.status, 200, r.text);
    ch = r.json.character;
    inv = ch.containers.find((k) => k.kind === "inventory");
    bank = ch.containers.find((k) => k.kind === "bank");
  });
  after(async () => {
    await t.close();
  });

  test("a new container has no cells, and its view shows none", () => {
    assert.equal(row().cells, null);
    assert.equal(Object.hasOwn(bank, "cells"), false);
    assert.equal(Object.hasOwn(inv, "cells"), false);
  });

  test("a save keeps the cells, by cell", async () => {
    const was = bank.rev;
    await saved(A, { Cola: 30, Lockpick: 2 }, { cells: [[9, "Cola", 10], [5, "Lockpick", 2], [0, "Cola", 20]] });
    assert.equal(bank.rev, was + 1);
    assert.deepEqual(cells(), [[0, "Cola", 20], [5, "Lockpick", 2], [9, "Cola", 10]]);
  });

  test("a move alone changes the cells and no container rev", async () => {
    const was = bank.rev;
    await saved(A, { Cola: 30, Lockpick: 2 }, { cells: [[0, "Cola", 20], [31, "Lockpick", 2], [9, "Cola", 10]] });
    assert.equal(bank.rev, was);
    assert.deepEqual(cells(), [[0, "Cola", 20], [9, "Cola", 10], [31, "Lockpick", 2]]);
    const items = t.app.db.prepare("SELECT item, num FROM arp_items WHERE container_id = ? ORDER BY item").all(bank.id).map((r) => [r.item, r.num]);
    assert.deepEqual(items, [["Cola", 30], ["Lockpick", 2]]);
  });

  test("a save without cells leaves them; the cells of an item that is gone go with it", async () => {
    await saved(A, { Cola: 30, Lockpick: 2 });
    assert.deepEqual(cells(), [[0, "Cola", 20], [9, "Cola", 10], [31, "Lockpick", 2]]);
    await saved(A, { Cola: 30 }, { cells: [[0, "Cola", 20], [9, "Cola", 10], [31, "Lockpick", 2]] });
    assert.deepEqual(cells(), [[0, "Cola", 20], [9, "Cola", 10]]);
  });

  test("cells that are not cells are refused, and nothing is written", async () => {
    const before = row();
    for (const bad of [[[0, "Cola", 20], [0, "Cola", 10]], [[256, "Cola", 1]], [[-1, "Cola", 1]], [[1, "Cola"]], [[1, "Cola", 0]], [[1, "", 1]], { 0: "Cola" }, "0:Cola:20"]) {
      const r = await save(A, { Cola: 30 }, { cells: bad });
      assert.equal(r.status, 400, JSON.stringify(bad) + " " + r.text);
    }
    assert.deepEqual(row(), before);
  });

  test("another server gets the cells with the container, after a release", async () => {
    let r = await call(t, "arp/release", A, { id: id(A), slot: 1, save: { rev: ch.rev, money: 0, bank: 0,
      containers: [{ id: bank.id, rev: bank.rev, items: { Cola: 30 }, cells: [[3, "Cola", 30]] }] } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/claim", B, { id: id(B), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const there = r.json.character.containers.find((k) => k.kind === "bank");
    assert.deepEqual(there.items, { Cola: 30 });
    assert.deepEqual(there.cells, [[3, "Cola", 30]]);
    assert.equal(Object.hasOwn(r.json.character.containers.find((k) => k.kind === "inventory"), "cells"), false);
    ch = r.json.character;
    bank = there;
  });

  test("null takes the cells out", async () => {
    await saved(B, { Cola: 30 }, { cells: null });
    assert.equal(row().cells, null);
    const r = await call(t, "arp/claim", B, { id: id(B), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.equal(Object.hasOwn(r.json.character.containers.find((k) => k.kind === "bank"), "cells"), false);
  });
});
