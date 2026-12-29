// The central ARP database (modules/presence/arp.js): one roleplay store for every server havoc9.org authenticates.
// A character goes from one server to another with everything it had; the lease keeps it on one server at a time.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { request, signup } from "./helpers.js";
import { DEV1, A, B, C, pidOf, clientIdFor, app, call, report, player } from "./arp-helpers.js";

describe("the central ARP database", () => {
  let t;
  let admin;
  const idOn = (name, server) => clientIdFor(pidOf(t, name), server);
  const neoA = () => idOn("Neo", A);
  const neoB = () => idOn("Neo", B);
  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    await signup(t.base, "Neo");
    await signup(t.base, "Smith");
    // Neo is in game, proven, on A and later on B; Smith is on A with a game that proves nothing
    await report(t, A, [player(t, "Neo", A, 1, DEV1), player(t, "Smith", A, 2)]);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
  });
  after(async () => {
    await t.close();
  });

  test("a new character, claimed, saved, and loaded again on another server with everything it had", async () => {
    let r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.characters, []);
    r = await call(t, "arp/create", A, { id: neoA(), slot: 1, name: "Thomas Anderson" });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/claim", A, { id: neoA(), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const ch = r.json.character;
    assert.deepEqual(ch.containers.map((k) => k.kind), ["inventory", "bank"]);
    const [inv, bank] = ch.containers;
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 500, bank: 2000, data: { job: "hacker" },
      containers: [{ id: inv.id, rev: inv.rev, items: { Cola: 3, Lockpick: 1 } }] });
    assert.equal(r.status, 200, r.text);
    // B cannot load him while A holds him
    r = await call(t, "arp/claim", B, { id: neoB(), slot: 1 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "elsewhere");
    assert.equal(r.json.name, "Hive");
    // A lets him go with a last save; B loads exactly that
    const rev = (await call(t, "arp/characters", A, { id: neoA() })).json.characters[0].rev;
    r = await call(t, "arp/release", A, { id: neoA(), slot: 1, save: { rev, money: 450, bank: 2000, containers: [{ id: inv.id, rev: inv.rev + 1, items: { Cola: 2, Lockpick: 1 } }] } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/claim", B, { id: neoB(), slot: 1 });
    assert.equal(r.status, 200, r.text);
    const there = r.json.character;
    assert.equal(there.money, 450);
    assert.equal(there.bank, 2000);
    assert.deepEqual(there.data, { gender: "male", starter: 1, job: "hacker" });
    assert.deepEqual(there.containers.find((k) => k.kind === "inventory").items, { Cola: 2, Lockpick: 1 });
    assert.deepEqual(there.containers.find((k) => k.id === bank.id).items, {});
    // A's late save is refused: it no longer holds him
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: there.rev, money: 999999, bank: 0 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "not_leased");
  });

  test("a save from an old read changes nothing", async () => {
    const ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    let r = await call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 460, bank: ch.bank });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 1, bank: 1 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "conflict");
    assert.equal(r.json.character.money, 460);
  });

  test("a move between two containers is whole or nothing", async () => {
    const ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    const inv = ch.containers.find((k) => k.kind === "inventory");
    const bank = ch.containers.find((k) => k.kind === "bank");
    let r = await call(t, "arp/move", B, { id: neoB(), from: inv.id, to: bank.id, item: "Cola", num: 5 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "not_enough");
    r = await call(t, "arp/move", B, { id: neoB(), from: inv.id, to: bank.id, item: "Cola", num: 2, fromRev: inv.rev, toRev: bank.rev });
    assert.equal(r.status, 200, r.text);
    const after = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    assert.deepEqual(after.containers.find((k) => k.kind === "inventory").items, { Lockpick: 1 });
    assert.deepEqual(after.containers.find((k) => k.kind === "bank").items, { Cola: 2 });
    // A, which holds nobody, may not touch those containers
    r = await call(t, "arp/move", A, { id: neoA(), from: bank.id, to: inv.id, item: "Cola", num: 1 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "not_leased");
  });

  test("a server that stops renewing loses its leases; one that renews keeps them", async () => {
    t.advance(120);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
    let r = await call(t, "arp/renew", B, {});
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.renewed, 1);
    t.advance(120);
    await report(t, A, [player(t, "Neo", A, 1, DEV1), player(t, "Smith", A, 2)]);
    r = await call(t, "arp/claim", A, { id: neoA(), slot: 1 });
    assert.equal(r.status, 409, "B renewed 120 s ago: its lease still runs");
    t.advance(200);
    await report(t, A, [player(t, "Neo", A, 1, DEV1), player(t, "Smith", A, 2)]);
    r = await call(t, "arp/claim", A, { id: neoA(), slot: 1 });
    assert.equal(r.status, 200, "B went quiet: its lease ran out");
  });

  test("checked, never believed: bad money, bad items, other people's containers", async () => {
    const ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    const inv = ch.containers.find((k) => k.kind === "inventory");
    let r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: -5, bank: 0 });
    assert.equal(r.json.error, "bad_money");
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 1.5, bank: 0 });
    assert.equal(r.json.error, "bad_money");
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 1, bank: 0, containers: [{ id: inv.id, rev: inv.rev, items: { Cola: 0 } }] });
    assert.equal(r.json.error, "bad_count");
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 1, bank: 0, containers: [{ id: 999, rev: 1, items: {} }] });
    assert.equal(r.json.error, "not_yours");
  });

  test("a game that proves nothing, and a server havoc9.org does not authenticate, are refused", async () => {
    let r = await call(t, "arp/characters", A, { id: idOn("Smith", A) });
    assert.equal(r.status, 403);
    assert.equal(r.json.error, "unverified");
    r = await call(t, "arp/characters", C, { id: idOn("Neo", C) });
    assert.equal(r.status, 403);
    assert.equal(r.json.error, "not_authenticated");
  });

  test("a roleplay map is no way round the official plugin list: off it, the server keeps its own characters", async () => {
    const good = { k: "amxx", f: "ARP_Core.amxx", v: "1", h: "ab".repeat(32) };
    const there = [player(t, "Neo", A, 1, DEV1), player(t, "Smith", A, 2)];
    const chain = async () => (await request(t.base, "GET", "/api/presence/servers/auth")).text.split("\n").find((l) => l.startsWith(A));
    let r = await request(t.base, "POST", "/api/presence/admin/preset/import", { cookie: admin, body: { entries: [{ kind: "amxx", file: good.f, sha256: good.h }] } });
    assert.equal(r.status, 200, r.text);
    await report(t, A, there, { plugins: [good] });
    r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.status, 200, r.text);
    for (const plugins of [[{ ...good, h: "cd".repeat(32) }], [good, { k: "amxx", f: "free_money.amxx", v: "1", h: "ef".repeat(32) }]]) {
      await report(t, A, there, { plugins });
      r = await call(t, "arp/characters", A, { id: neoA() });
      assert.equal(r.status, 403);
      assert.equal(r.json.error, "not_authenticated");
      assert.equal(await chain(), A + " rp", "the browser's chain stays as it was");
    }
    await report(t, A, there, { plugins: [good] });
    r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.status, 200, "and back");
    t.app.db.prepare("DELETE FROM presence_preset").run();
    t.p.preset?.reload?.();
  });

  test("central admins: H9's site admins name them, and every server asks", async () => {
    let r = await call(t, "arp/admin", A, { id: neoA() });
    assert.equal(r.json.flags, "");
    r = await request(t.base, "PUT", "/api/presence/arp/admins/Neo", { cookie: admin, body: { flags: "abcd" } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/admin", A, { id: neoA() });
    assert.equal(r.json.flags, "abcd");
    r = await request(t.base, "GET", "/api/presence/arp/admins", { cookie: admin });
    assert.deepEqual(r.json.admins.map((a) => [a.username, a.flags]), [["Neo", "abcd"]]);
    const neoCookie = await (async () => (await request(t.base, "POST", "/api/login", { body: { username: "Neo", password: "correct horse battery staple" } })).cookie)();
    r = await request(t.base, "PUT", "/api/presence/arp/admins/Smith", { cookie: neoCookie, body: { flags: "*" } });
    assert.ok(neoCookie, "Neo is signed in, so the refusal is about his role");
    assert.equal(r.status, 403, "only a site admin names central admins");
    r = await request(t.base, "GET", "/api/presence/arp/log?account=Neo", { cookie: admin });
    assert.ok(r.json.log.some((e) => e.action === "release"));
    assert.ok(r.json.log.some((e) => e.action === "move"));
  });
});

describe("one character on roleplay and adventure maps", () => {
  let t;
  let inv;
  const neoA = () => clientIdFor(pidOf(t, "Neo"), A);
  const neoB = () => clientIdFor(pidOf(t, "Neo"), B);
  const FILE = Buffer.from("a character file").toString("base64");
  const adv = (level, gold, more = {}) => ({ save: FILE, level, gold, title: "Commoner", map: "adv_test", worn: "armor/vest", held: "guns/glock18,guns/m4", ...more });
  before(async () => {
    t = await app({ arp: { serverLevelsPerHour: 10, serverMoneyPerHour: 1000, adventureMax: 1024 } });
    await signup(t.base, "Neo");
    await report(t, A, [player(t, "Neo", A, 1, DEV1)]);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
  });
  after(async () => {
    await t.close();
  });

  test("the gender is the character's for good", async () => {
    let r = await call(t, "arp/create", A, { id: neoA(), slot: 1, name: "Trin", gender: "robot" });
    assert.equal(r.json.error, "bad_gender");
    r = await call(t, "arp/create", A, { id: neoA(), slot: 1, name: "Trin", gender: "female" });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.character.gender, "female");
    assert.equal(r.json.character.adventure, null);
    const ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    inv = ch.containers.find((k) => k.kind === "inventory");
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 0, bank: 0, data: { gender: "male", adventure: { level: 999 }, job: "Guard", guns: "x", uniform: "MSR" } });
    assert.equal(r.status, 200, r.text);
    const now = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    // starter: the character has its first items (a flashlight) to come, until the plugin that gave them says so
    assert.deepEqual(now.data, { gender: "female", starter: 1, job: "Guard", guns: "x", uniform: "MSR" });
  });

  test("data a save leaves out stays, null takes it out", async () => {
    const ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    const r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 0, bank: 0, data: { hunger: 5, uniform: null, starter: null } });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual((await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character.data, { gender: "female", job: "Guard", guns: "x", hunger: 5 });
  });

  test("items the server does not know stay as they are, whatever it says of them", async () => {
    let ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    let r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 0, bank: 0, containers: [{ id: inv.id, rev: inv.rev, items: { Soda: 2, "Ship Deed": 1 } }] });
    assert.equal(r.status, 200, r.text);
    ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    inv = ch.containers.find((k) => k.kind === "inventory");
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 0, bank: 0, containers: [{ id: inv.id, rev: inv.rev, items: { Rope: 1, "Ship Deed": 5 }, keep: ["Ship Deed", "Never Had"] }] });
    assert.equal(r.status, 200, r.text);
    ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    inv = ch.containers.find((k) => k.kind === "inventory");
    assert.deepEqual(inv.items, { Rope: 1, "Ship Deed": 1 });
  });

  test("a last save sent before the answer to the one before it came is taken, and no other old one", async () => {
    let ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    const box = (c) => c.containers.find((k) => k.kind === "inventory");
    const body = (c, items, more) => ({ rev: c.rev, money: 0, bank: 0, containers: [{ id: box(c).id, rev: box(c).rev, items }], ...more });
    let r = await call(t, "arp/save", A, { id: neoA(), slot: 1, ...body(ch, { Rope: 2, "Ship Deed": 1 }) });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, ...body(ch, { Rope: 9 }) });
    assert.equal(r.json.error, "conflict");
    r = await call(t, "arp/release", A, { id: neoA(), slot: 1, save: body(ch, { Rope: 1, "Ship Deed": 1 }, { pending: true }) });
    assert.equal(r.status, 200, r.text);
    const later = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    assert.deepEqual(box(later).items, { Rope: 1, "Ship Deed": 1 });
    // two saves old, or after another claim: no
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, ...body(ch, { Rope: 9 }, { pending: true }) });
    assert.equal(r.json.error, "conflict");
  });

  test("the adventure goes along: its file with a claim, its summary in the list", async () => {
    let ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    let r = await call(t, "arp/release", A, { id: neoA(), slot: 1, save: { rev: ch.rev, money: 0, bank: 0, adventure: adv(4, 120) } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/characters", B, { id: neoB() });
    assert.deepEqual(r.json.characters[0].adventure, { level: 4, gold: 120, title: "Commoner", map: "adv_test", worn: "armor/vest", held: "guns/glock18,guns/m4", look: "" });
    ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    assert.equal(ch.data.adventure.save, FILE);
    // a server without the adventure says nothing of it
    r = await call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 0, bank: 0, data: { job: "Guard" } });
    assert.equal(r.status, 200, r.text);
    assert.equal((await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character.data.adventure.level, 4);
  });

  test("the model the character wore goes to the list, for its figure on the character screen", async () => {
    let ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    let r = await call(t, "arp/release", B, { id: neoB(), slot: 1, save: { rev: ch.rev, money: 0, bank: 0, adventure: adv(4, 120, { look: "RepuTenguW" }) } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.json.characters[0].adventure.look, "RepuTenguW");
    // custom clothing: any installed model's name
    ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    r = await call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 0, bank: 0, adventure: adv(4, 120, { look: "XCCPSoldier-wartorn" }) });
    assert.equal(r.status, 200, r.text);
    assert.equal((await call(t, "arp/characters", A, { id: neoA() })).json.characters[0].adventure.look, "XCCPSoldier-wartorn");
    // what is no model's name is not kept, and the save is not lost for it; longer than a model's name is refused as any text
    ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    r = await call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 0, bank: 0, adventure: adv(4, 120, { look: "../../evil" }) });
    assert.equal(r.status, 200, r.text);
    assert.equal((await call(t, "arp/characters", A, { id: neoA() })).json.characters[0].adventure.look, "");
    ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    r = await call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 0, bank: 0, adventure: adv(4, 120, { look: "x".repeat(32) }) });
    assert.equal(r.json.error, "bad_adventure");
  });

  test("an adventure that is not one is refused, and levels and gold count against the caps", async () => {
    const ch = (await call(t, "arp/claim", B, { id: neoB(), slot: 1 })).json.character;
    const save = (a) => call(t, "arp/save", B, { id: neoB(), slot: 1, rev: ch.rev, money: 0, bank: 0, adventure: a });
    assert.equal((await save(adv(4, 120, { save: "not base64!" }))).json.error, "bad_adventure");
    assert.equal((await save(adv(4, 120, { save: "A".repeat(2048) }))).json.error, "too_large");
    assert.equal((await save(adv(-1, 120))).json.error, "bad_adventure");
    assert.equal((await save(adv(4, 1.5))).json.error, "bad_adventure");
    assert.equal((await save(adv(4, 120, { title: "x".repeat(41) }))).json.error, "bad_adventure");
    assert.equal((await save(adv(15, 120))).json.error, "limit");
    assert.equal((await save(adv(4, 5000))).json.error, "limit");
    assert.equal((await save(adv(14, 1000))).status, 200);
  });
});

describe("guards against a server that lies", () => {
  let t;
  let admin;
  const neoA = () => clientIdFor(pidOf(t, "Neo"), A);
  const neoB = () => clientIdFor(pidOf(t, "Neo"), B);
  const trinityA = () => clientIdFor(pidOf(t, "Trinity"), A);
  before(async () => {
    t = await app({ arp: { serverMoneyPerHour: 1000, serverItemsPerHour: 10 } });
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    await signup(t.base, "Neo");
    await signup(t.base, "Trinity");
    await report(t, A, [player(t, "Neo", A, 1, DEV1), player(t, "Trinity", A, 2, "33".repeat(16))]);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
    for (const id of [neoA(), trinityA()]) {
      assert.equal((await call(t, "arp/create", A, { id, slot: 1, name: "X" })).status, 200);
    }
  });
  after(async () => {
    await t.close();
  });

  test("a server's saves may not create more money or items in an hour than the cap, and money that only changes hands is not counted", async () => {
    const neo = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    const tri = (await call(t, "arp/claim", A, { id: trinityA(), slot: 1 })).json.character;
    let r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: neo.rev, money: 900, bank: 0 });
    assert.equal(r.status, 200, r.text);
    // Neo pays Trinity 800: one loses, the other gains, nothing is made
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: neo.rev + 1, money: 100, bank: 0 });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/save", A, { id: trinityA(), slot: 1, rev: tri.rev, money: 800, bank: 0 });
    assert.equal(r.status, 200, r.text);
    // 900 made this hour; another 200 is past the cap of 1000
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: neo.rev + 2, money: 300, bank: 0 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "limit");
    assert.ok(t.app.db.prepare("SELECT count(*) AS n FROM audit_log WHERE action = 'arp.server.over_cap'").get().n >= 1, "flagged for the admins");
    // items too
    const inv = neo.containers.find((k) => k.kind === "inventory");
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: neo.rev + 2, money: 100, bank: 0, containers: [{ id: inv.id, rev: inv.rev, items: { Gold: 11 } }] });
    assert.equal(r.json.error, "limit");
    // an hour on, the server may make money again
    t.advance(3700);
    await report(t, A, [player(t, "Neo", A, 1, DEV1), player(t, "Trinity", A, 2, "33".repeat(16))]);
    await call(t, "arp/claim", A, { id: neoA(), slot: 1 });
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: neo.rev + 2, money: 300, bank: 0 });
    assert.equal(r.status, 200, r.text);
    r = await request(t.base, "GET", "/api/presence/arp/servers", { cookie: admin });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.caps.money, 1000);
  });

  test("a site admin cuts a server off, and lets it back", async () => {
    let r = await request(t.base, "PUT", "/api/presence/arp/servers/" + encodeURIComponent(A), { cookie: admin, body: { blocked: true, reason: "money from nowhere" } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.status, 403);
    assert.equal(r.json.error, "blocked");
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
    r = await call(t, "arp/characters", B, { id: neoB() });
    assert.equal(r.status, 200, "another server is not touched");
    r = await request(t.base, "PUT", "/api/presence/arp/servers/" + encodeURIComponent(A), { cookie: admin, body: { blocked: false } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.status, 200, r.text);
  });
});

describe("live edits by H9's site admins", () => {
  let t;
  let admin;
  let member;
  let id;
  const neoA = () => clientIdFor(pidOf(t, "Neo"), A);
  const neoB = () => clientIdFor(pidOf(t, "Neo"), B);
  const adminLog = (what) => t.app.db.prepare("SELECT * FROM arp_log WHERE action = 'admin_edit' ORDER BY id DESC").all()
    .map((r) => ({ ...r, detail: JSON.parse(r.detail) })).filter((r) => r.detail.what === what);
  const audited = (action) => t.app.db.prepare("SELECT count(*) AS n FROM audit_log WHERE action = ?").get(action).n;
  const get = (p) => request(t.base, "GET", p, { cookie: admin });
  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    member = await signup(t.base, "Morpheus");
    await signup(t.base, "Neo");
    await report(t, A, [player(t, "Neo", A, 1, DEV1)]);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
    assert.equal((await call(t, "arp/create", A, { id: neoA(), slot: 1, name: "Thomas Anderson" })).status, 200);
    const ch = (await call(t, "arp/claim", A, { id: neoA(), slot: 1 })).json.character;
    const inv = ch.containers.find((k) => k.kind === "inventory");
    const r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 100, bank: 50, data: { job: "hacker" },
      containers: [{ id: inv.id, rev: inv.rev, items: { Cola: 2 } }] });
    assert.equal(r.status, 200, r.text);
    id = ch.id;
  });
  after(async () => {
    await t.close();
  });

  test("every admin route refuses a member, a visitor, and a request from another site", async () => {
    const routes = [
      ["GET", "/api/presence/arp/admin/characters?q=neo"],
      ["GET", "/api/presence/arp/admin/characters/" + id],
      ["PUT", "/api/presence/arp/admin/characters/" + id, { rev: 1, money: 1 }],
      ["PUT", "/api/presence/arp/admin/containers/1/items", { rev: 1, item: "Cola", num: 99 }],
      ["POST", "/api/presence/arp/admin/characters/" + id + "/release", {}],
      ["DELETE", "/api/presence/arp/admin/characters/" + id, { name: "Thomas Anderson" }],
    ];
    for (const [method, p, body] of routes) {
      let r = await request(t.base, method, p, { cookie: member, body });
      assert.equal(r.status, 403, method + " " + p + " as a member");
      r = await request(t.base, method, p, { body });
      assert.equal(r.status, 401, method + " " + p + " signed out");
    }
    const r = await request(t.base, "PUT", "/api/presence/arp/admin/characters/" + id, { cookie: admin, origin: "https://evil.test", body: { rev: 1, money: 1 } });
    assert.equal(r.status, 403);
    assert.equal(r.json.error, "csrf");
    const ch = (await get("/api/presence/arp/admin/characters/" + id)).json.character;
    assert.equal(ch.money, 100, "nothing was changed");
    assert.equal(t.app.db.prepare("SELECT count(*) AS n FROM arp_log WHERE action = 'admin_edit'").get().n, 0);
  });

  test("search by account or by character name; a character with its containers, its lease and its log", async () => {
    let r = await get("/api/presence/arp/admin/characters?q=neo");
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.characters.map((c) => [c.account, c.name]), [["Neo", "Thomas Anderson"]]);
    assert.equal(r.json.characters[0].lease.server, A);
    assert.equal(r.json.characters[0].lease.live, true);
    r = await get("/api/presence/arp/admin/characters?q=anders");
    assert.equal(r.json.characters.length, 1);
    r = await get("/api/presence/arp/admin/characters?q=" + encodeURIComponent("%"));
    assert.equal(r.json.characters.length, 0, "% is a letter, not a wildcard");
    r = await get("/api/presence/arp/admin/characters/" + id);
    assert.equal(r.status, 200, r.text);
    const ch = r.json.character;
    assert.equal(ch.account, "Neo");
    assert.deepEqual(ch.data, { gender: "male", starter: 1, job: "hacker" });
    assert.deepEqual(ch.containers.find((k) => k.kind === "inventory").items, { Cola: 2 });
    assert.equal(ch.lease.name, "Hive");
    assert.ok(ch.lease.seconds > 0);
    assert.deepEqual(r.json.log.map((e) => e.action).sort(), ["claim", "create", "save"]);
    r = await get("/api/presence/arp/admin/characters/999");
    assert.equal(r.status, 404);
  });

  test("an edit while a server holds him bumps the rev: that server's next save is refused and the edit stands", async () => {
    const before = (await get("/api/presence/arp/admin/characters/" + id)).json.character;
    const p = "/api/presence/arp/admin/characters/" + id;
    let r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: before.rev - 1, money: 5000 } });
    assert.equal(r.status, 409, "an old read changes nothing");
    assert.equal(r.json.error, "conflict");
    for (const bad of [{ money: -1 }, { money: 1.5 }, { data: [1] }, { data: { pad: "x".repeat(40000) } }]) {
      r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: before.rev, ...bad } });
      assert.ok(r.status === 400 || r.status === 413, JSON.stringify(bad).slice(0, 40) + " " + r.status);
    }
    r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: before.rev, money: 5000, data: { job: "the one" } } });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.live, A);
    assert.equal(r.json.character.rev, before.rev + 1);
    // A saves what it had loaded, with the rev it read: refused, and the edit stays
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: before.rev, money: 100, bank: 50 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "conflict");
    assert.equal(r.json.character.money, 5000);
    // A loads him again and has the edit
    r = await call(t, "arp/claim", A, { id: neoA(), slot: 1 });
    assert.equal(r.json.character.money, 5000);
    assert.deepEqual(r.json.character.data, { job: "the one" });
    const e = adminLog("edit")[0];
    assert.equal(e.detail.by, "Oracle");
    assert.deepEqual([e.detail.before.money, e.detail.after.money], [100, 5000]);
    assert.equal(e.detail.live, A);
    assert.equal(audited("arp.character.edit"), 1);
  });

  test("an item set and cleared bumps the container and the character; a live save from the old read is refused", async () => {
    const ch = (await get("/api/presence/arp/admin/characters/" + id)).json.character;
    const inv = ch.containers.find((k) => k.kind === "inventory");
    const p = "/api/presence/arp/admin/containers/" + inv.id + "/items";
    let r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: inv.rev, item: "Bad\u00e9", num: 1 } });
    assert.equal(r.json.error, "bad_item");
    r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: inv.rev - 1, item: "Lockpick", num: 1 } });
    assert.equal(r.status, 409);
    r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: inv.rev, item: "Lockpick", num: 3 } });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.live, A);
    assert.equal(r.json.rev, ch.rev + 1);
    assert.deepEqual(r.json.container.items, { Cola: 2, Lockpick: 3 });
    r = await request(t.base, "PUT", p, { cookie: admin, body: { rev: r.json.container.rev, item: "Cola", num: 0 } });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.container.items, { Lockpick: 3 });
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: ch.money, bank: ch.bank, containers: [{ id: inv.id, rev: inv.rev, items: { Cola: 2 } }] });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "conflict");
    const log = adminLog("items");
    assert.equal(log.length, 2);
    assert.deepEqual([log[0].detail.before, log[0].detail.after], [{ Cola: 2 }, { Cola: 0 }]);
    assert.equal(audited("arp.character.items"), 2);
  });

  test("force release ends a live lease: the holder can no longer save, and another server can load him", async () => {
    let r = await call(t, "arp/claim", B, { id: neoB(), slot: 1 });
    assert.equal(r.status, 409, "A still holds him");
    r = await request(t.base, "POST", "/api/presence/arp/admin/characters/" + id + "/release", { cookie: admin, body: {} });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.released, true);
    assert.equal(r.json.character.lease, null);
    const ch = r.json.character;
    r = await call(t, "arp/save", A, { id: neoA(), slot: 1, rev: ch.rev, money: 1, bank: 1 });
    assert.equal(r.status, 409);
    assert.equal(r.json.error, "not_leased");
    r = await call(t, "arp/claim", B, { id: neoB(), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.character.money, 5000);
    const e = adminLog("release")[0];
    assert.equal(e.detail.before.server, A);
    assert.equal(e.detail.before.live, true);
    assert.equal(audited("arp.character.release"), 1);
  });

  test("delete: the name typed, never while a server holds him, and the log keeps what he had", async () => {
    const p = "/api/presence/arp/admin/characters/" + id;
    let r = await request(t.base, "DELETE", p, { cookie: admin, body: { name: "thomas anderson" } });
    assert.equal(r.status, 400);
    assert.equal(r.json.error, "confirm");
    r = await request(t.base, "DELETE", p, { cookie: admin, body: { name: "Thomas Anderson" } });
    assert.equal(r.status, 409, "B holds him");
    assert.equal(r.json.error, "in_play");
    assert.equal(r.json.server, B);
    assert.equal((await request(t.base, "POST", p + "/release", { cookie: admin, body: {} })).status, 200);
    r = await request(t.base, "DELETE", p, { cookie: admin, body: { name: "Thomas Anderson" } });
    assert.equal(r.status, 200, r.text);
    assert.equal((await get(p)).status, 404);
    const e = adminLog("delete")[0];
    assert.equal(e.detail.before.money, 5000);
    assert.deepEqual(e.detail.before.containers.find((k) => k.kind === "inventory").items, { Lockpick: 3 });
    assert.equal(e.detail.after, null);
    assert.equal(audited("arp.character.delete"), 1);
  });

  test("the log filters by account, action, character and time", async () => {
    let r = await get("/api/presence/arp/log?account=Neo&action=admin_edit");
    assert.equal(r.status, 200, r.text);
    assert.ok(r.json.log.length >= 5);
    assert.ok(r.json.log.every((e) => e.action === "admin_edit" && e.username === "Neo"));
    r = await get("/api/presence/arp/log?character=" + id + "&limit=2");
    assert.equal(r.json.log.length, 2);
    r = await get("/api/presence/arp/log?since=" + (t.sec() + 60));
    assert.deepEqual(r.json.log, []);
    r = await get("/api/presence/arp/log?until=2000-01-01T00:00:00Z");
    assert.deepEqual(r.json.log, []);
    r = await get("/api/presence/arp/log?since=yesterday");
    assert.equal(r.status, 400);
    r = await get("/api/presence/arp/log");
    assert.ok(r.json.log.length > 5, "no filter: everything, as before");
  });
});

describe("central settings in arp-settings.json, read live", () => {
  let t;
  let admin;
  let member;
  let file;
  const neoA = () => clientIdFor(pidOf(t, "Neo"), A);
  const slotsNow = async () => (await call(t, "arp/characters", A, { id: neoA() })).json.slots;
  // the file is written behind the service's back, as an operator's editor would; the next call that is at
  // least a second after the last look picks it up
  async function until(fn, ms = 4000) {
    const end = Date.now() + ms;
    for (;;) {
      if (await fn()) return true;
      if (Date.now() > end) return false;
      await new Promise((r) => setTimeout(r, 100));
    }
  }
  const rejections = () => t.logs.filter((l) => l.includes("arp.settings_rejected")).length;
  before(async () => {
    t = await app();
    file = path.join(t.config.dataDir, "modules", "presence", "arp-settings.json");
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    member = await signup(t.base, "Morpheus");
    await signup(t.base, "Neo");
    await report(t, A, [player(t, "Neo", A, 1, DEV1)]);
  });
  after(async () => {
    await t.close();
  });

  test("an edit of the file is in force without a restart: the slots answer changes", async () => {
    assert.equal(await slotsNow(), 4, "no file: the defaults");
    fs.writeFileSync(file, JSON.stringify({ note: "by hand", slots: 6, serverMoneyPerHour: 1234 }));
    assert.ok(await until(async () => (await slotsNow()) === 6), "slots 6 read live");
    const r = await request(t.base, "GET", "/api/presence/arp/settings", { cookie: admin });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.fileSettings, { slots: 6, serverMoneyPerHour: 1234 });
    assert.equal(r.json.settings.serverMoneyPerHour, 1234);
    assert.equal(r.json.settings.leaseSeconds, 180, "what the file leaves out comes from the defaults");
    assert.equal(r.json.base.slots, 4);
    assert.equal(r.json.rejected, null);
  });

  test("a bad file changes nothing: the last good settings stay, and the log says why", async () => {
    for (const bad of ["{ not json", JSON.stringify({ slots: 9 }), JSON.stringify({ slots: 2, leaseSeconds: 60, renewSeconds: 40 }),
      JSON.stringify({ slotz: 2 }), JSON.stringify({ slots: 2.5 }), JSON.stringify([1])]) {
      const before = rejections();
      fs.writeFileSync(file, bad);
      assert.ok(await until(async () => (await slotsNow()) === 6 && rejections() > before), "rejected: " + bad);
      assert.equal(await slotsNow(), 6, "still 6 after " + bad);
    }
    const r = await request(t.base, "GET", "/api/presence/arp/settings", { cookie: admin });
    assert.match(r.json.rejected.why, /must be|unknown|JSON/);
    assert.equal(r.json.settings.slots, 6);
  });

  test("lowering slots keeps the characters above it: listed, claimed, saved; no new one is made there", async () => {
    let r = await request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings: { slots: 6 } } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/create", A, { id: neoA(), slot: 6, name: "Six" });
    assert.equal(r.status, 200, r.text);
    r = await request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings: { slots: 2 } } });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.settings.slots, 2, "in force at once");
    r = await call(t, "arp/characters", A, { id: neoA() });
    assert.equal(r.json.slots, 2);
    assert.deepEqual(r.json.characters.map((c) => [c.slot, c.name]), [[6, "Six"]], "still listed");
    r = await call(t, "arp/claim", A, { id: neoA(), slot: 6 });
    assert.equal(r.status, 200, r.text);
    const ch = r.json.character;
    r = await call(t, "arp/save", A, { id: neoA(), slot: 6, rev: ch.rev, money: 10, bank: 0 });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/create", A, { id: neoA(), slot: 3, name: "Three" });
    assert.equal(r.status, 400, "no new character above the limit");
    r = await call(t, "arp/create", A, { id: neoA(), slot: 2, name: "Two" });
    assert.equal(r.status, 200, r.text);
    r = await request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings: { slots: 8 } } });
    assert.equal(r.status, 200, r.text);
    assert.equal(await slotsNow(), 8, "raising it shows more slots at once");
  });

  test("the settings route: site admins only, checked, audited; deleting the file goes back to the defaults", async () => {
    let r = await request(t.base, "GET", "/api/presence/arp/settings", { cookie: member });
    assert.equal(r.status, 403);
    r = await request(t.base, "PUT", "/api/presence/arp/settings", { cookie: member, body: { settings: { slots: 1 } } });
    assert.equal(r.status, 403);
    r = await request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings: { slots: 0 } } });
    assert.equal(r.status, 400);
    assert.equal(r.json.error, "bad_settings");
    r = await request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings: { renewSeconds: 100 } } });
    assert.equal(r.json.error, "bad_settings", "renewSeconds past half of leaseSeconds");
    assert.equal(await slotsNow(), 8, "a refused PUT changes nothing");
    const audits = t.app.db.prepare("SELECT detail FROM audit_log WHERE action = 'arp.settings.set' ORDER BY id").all();
    assert.equal(audits.length, 3);
    assert.deepEqual(JSON.parse(audits[2].detail), { before: { slots: 2 }, after: { slots: 8 } });
    assert.ok(JSON.parse(fs.readFileSync(file, "utf8")).note, "the file written carries its note");
    fs.rmSync(file);
    assert.ok(await until(async () => (await slotsNow()) === 4), "back to the defaults");
  });
});
