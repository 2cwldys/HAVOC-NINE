// A character that is in play on a server (modules/presence/arp.js, notTwice): nobody there loads it, or another of its account, a second
// time, or deletes one, before the server has let it go; and what a server does with its own players goes on as before.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { signup, openRelay, frame, udpEcho, until } from "./helpers.js";
import { A, B, app, call as signed, report, player as joinedNow, pidOf, clientIdFor } from "./arp-helpers.js";

const HIVE = "h9_tsrp_hive";
const NAMES = ["Neo", "Trinity", "Morpheus", "Niobe", "Tank", "Dozer", "Switch", "Apoc", "Ghost", "Mouse", "Cypher"];
const DEV = Object.fromEntries(NAMES.map((n, i) => [n, String(i + 1).padStart(2, "0").repeat(16)]));
const MAP1 = { onMap: HIVE, mapAt: 1000 };
const MAP2 = { onMap: HIVE, mapAt: 5000 };

let t;
let seq = 0;
// a player keeps the time of joining for as long as the stay lasts (h9_presence, joined)
const joinedAt = new Map();
const player = (t, name, server, slot, device) => {
  const p = joinedNow(t, name, server, slot, device);
  const k = name + server + slot;
  if (!joinedAt.has(k)) joinedAt.set(k, p.joined);
  return { ...p, joined: joinedAt.get(k) };
};
const acc = (name) => t.app.accounts.getByUsername(name).id;
const id = (name, server = A) => clientIdFor(pidOf(t, name), server);
const call = (route, name, more = {}, map = MAP1, server = A) => signed(t, "arp/" + route, server, { id: id(name, server), ...map, ...more });
const commit = (name, ch, more = {}, map = MAP1, ships = []) =>
  signed(t, "arp/commit", A, { seq: ++seq, ...map, saves: [{ id: id(name), slot: ch.slot, rev: ch.rev, money: ch.money, bank: ch.bank, ...more }], ships });
const row = (name, slot = 1) => t.app.db.prepare("SELECT * FROM arp_characters WHERE account_id = ? AND slot = ?").get(acc(name), slot);
const logged = (name) => t.app.db.prepare("SELECT server, action, detail FROM arp_log WHERE account_id = ? AND action = 'refused' ORDER BY id").all(acc(name)).map((r) => ({ ...r, detail: JSON.parse(r.detail) }));

// time on a server, with its reports
async function minutes(n) {
  for (let i = 0; i < n; i++) {
    t.advance(59);
    for (const s of [A, B]) await report(t, s, NAMES.map((x, k) => player(t, x, s, k + 1, DEV[x])));
    t.advance(-1);
  }
}
const five = async (name) => (await minutes(5), save(name)); // arp_save_interval is 300

async function ok(p) {
  const r = await p;
  assert.equal(r.status, 200, r.text);
  return r.json;
}
// what ARP_H9Central does to load one: claim, ask ARP for it, claim, read it, and ask for the admin letters
async function load(name, slot = 1, map = MAP1) {
  await ok(call("claim", name, { slot }, map));
  const c = (await ok(call("claim", name, { slot }, map))).character;
  await ok(call("admin", name, {}, map));
  return c;
}
const save = async (name, slot = 1, map = MAP1, more = {}) => {
  const r = await ok(commit(name, row(name, slot), more, map));
  assert.equal(r.saves[0].error, undefined, JSON.stringify(r));
  return r.saves[0];
};

describe("a character in play", () => {
  before(async () => {
    t = await app();
    for (const n of NAMES) await signup(t.base, n);
    for (const s of [A, B]) await report(t, s, NAMES.map((n, i) => player(t, n, s, i + 1, DEV[n])));
    for (const n of NAMES) for (const slot of [1, 2]) await ok(call("create", n, { slot, name: n + " " + slot }));
  });
  after(() => t.close());

  test("is not loaded a second time, and no other of its account; and it is not deleted", async () => {
    await load("Neo");
    const was = row("Neo");
    const got = {};
    for (const [what, route, more] of [["the same", "claim", { slot: 1 }], ["another", "claim", { slot: 2 }], ["delete", "delete", { slot: 1, name: "Neo 1" }]]) {
      const r = await call(route, "Neo", more);
      got[what] = [r.status, r.json.error];
    }
    const no = [409, "in_play_here"];
    assert.deepEqual(got, { "the same": no, another: no, delete: no });
    assert.deepEqual(row("Neo"), was, "the one in play is untouched, its lease too");
    assert.ok(row("Neo", 2));
    // and the player plays on
    await save("Neo", 1, MAP1, { money: 5 });
    assert.equal(row("Neo").money, 5);
  });

  test("its player deletes another of theirs meanwhile; somebody else who says that account does not", async () => {
    const others = NAMES.filter((n) => n !== "Trinity").map((x) => player(t, x, A, NAMES.indexOf(x) + 1, DEV[x]));
    await load("Trinity");
    const was = row("Trinity");
    // a second line proves the account while the first is still in game
    t.advance(1);
    await report(t, A, [...others, { ...player(t, "Trinity", A, NAMES.indexOf("Trinity") + 1), proof: undefined }, player(t, "Trinity", A, 20, DEV.Trinity)]);
    const r = await call("delete", "Trinity", { slot: 2, name: "Trinity 2" });
    assert.deepEqual([r.status, r.json.error], [409, "in_play_here"]);
    t.advance(1);
    await report(t, A, NAMES.map((n, i) => player(t, n, A, i + 1, DEV[n])));
    await ok(call("delete", "Trinity", { slot: 2, name: "Trinity 2" }));
    assert.equal(row("Trinity", 2), undefined);
    assert.deepEqual(row("Trinity"), was, "the one in play is untouched, its lease too");
    await save("Trinity", 1, MAP1, { release: true, clean: true });
    t.app.db.prepare("DELETE FROM arp_log WHERE account_id = ?").run(acc("Trinity"));
    await ok(call("create", "Trinity", { slot: 2, name: "Trinity 2" }));
    t.advance(601);
    await report(t, A, NAMES.map((n, i) => player(t, n, A, i + 1, DEV[n])));
  });

  test("it stays so while the server saves it, and staff read of it once in ten minutes for a call", async () => {
    await load("Trinity");
    for (let i = 0; i < 9; i++) {
      await minutes(1);
      if (i === 4) await save("Trinity");
      assert.equal((await call("claim", "Trinity", { slot: 1 })).status, 409);
    }
    assert.deepEqual(logged("Trinity"), [{ server: A, action: "refused", detail: { call: "claim", why: "in play here already" } }]);
    for (let i = 0; i < 4; i++) await five("Trinity");
    assert.equal((await call("claim", "Trinity", { slot: 1 })).status, 409);
    assert.equal(logged("Trinity").length, 2);
  });

  test("a claim whose answer never came is made again", async () => {
    await ok(call("claim", "Morpheus", { slot: 1 }));
    await ok(call("claim", "Morpheus", { slot: 1 }));
    await ok(call("claim", "Morpheus", { slot: 1 }));
    assert.deepEqual(logged("Morpheus"), []);
  });

  test("another character is taken: the one in play is saved and let go first", async () => {
    await load("Niobe");
    await save("Niobe", 1, MAP1, { release: true, clean: true, money: 3 });
    await load("Niobe", 2);
    // back at the character screen one is deleted
    await save("Niobe", 2, MAP1, { release: true, clean: true });
    await ok(call("delete", "Niobe", { slot: 2, name: "Niobe 2" }));
    assert.deepEqual(logged("Niobe"), []);
  });

  test("the map changes: it is loaded again at once, let go or not", async () => {
    await load("Tank");
    await save("Tank");
    await load("Tank", 1, MAP2);
    // a last save of the map before that comes late says nothing of this map
    await load("Dozer");
    await save("Dozer");
    await save("Dozer", 1, MAP2);
    await load("Dozer", 1, MAP2);
    assert.deepEqual([...logged("Tank"), ...logged("Dozer")], []);
  });

  test("staff change it: the server loads it again", async () => {
    await load("Switch");
    const old = row("Switch");
    t.app.db.prepare("UPDATE arp_characters SET rev = rev + 1, lease_rev = rev + 1, money = 99 WHERE id = ?").run(old.id);
    const r = await ok(commit("Switch", { ...old, rev: old.rev - 1 }));
    assert.equal(r.saves[0].error, "conflict", JSON.stringify(r));
    assert.equal((await load("Switch")).money, 99);
    assert.deepEqual(logged("Switch"), []);
  });

  test("a ship in the commit is another server's: whoever was in the commit is loaded again", async () => {
    await load("Apoc");
    const r = await commit("Apoc", row("Apoc"), {}, MAP1, [{ id: 987654, rev: 1 }]);
    assert.notEqual(r.status, 200, r.text);
    assert.equal(r.json.ship, 987654, r.text);
    await load("Apoc");
    assert.deepEqual(logged("Apoc"), []);
  });

  test("the player leaves: another server loads it, and this one again when he is back", async () => {
    await load("Ghost");
    await save("Ghost", 1, MAP1, { release: true, clean: true });
    await ok(call("claim", "Ghost", { slot: 1 }, MAP1, B));
    await ok(signed(t, "arp/release", B, { id: id("Ghost", B), slot: 1, clean: true, ...MAP1 }));
    await load("Ghost");
    assert.deepEqual(logged("Ghost"), []);
  });

  test("a server that has saved it no more for eleven minutes has it no more", async () => {
    await load("Mouse");
    await minutes(10);
    assert.equal((await call("claim", "Mouse", { slot: 1 })).status, 409);
    await minutes(2);
    await load("Mouse");
  });

  test("the player has left and the last save was not taken: it is loaded again once the server names that stay no more", async () => {
    const others = NAMES.filter((n) => n !== "Tank").map((x) => player(t, x, A, NAMES.indexOf(x) + 1, DEV[x]));
    await load("Tank");
    t.advance(1);
    const back = player(t, "Tank", A, 20, DEV.Tank);
    const old = { ...player(t, "Tank", A, NAMES.indexOf("Tank") + 1), proof: undefined };
    await report(t, A, [...others, old, back]); // the line that broke is still in its slot
    assert.equal((await call("claim", "Tank", { slot: 1 })).status, 409);
    t.advance(1);
    await report(t, A, [...others, player(t, "Tank", A, 20, DEV.Tank)]);
    await load("Tank");
    assert.equal((await call("claim", "Tank", { slot: 2 })).status, 409, "and it is in play again");
    t.advance(1);
    await report(t, A, NAMES.map((n, i) => player(t, n, A, i + 1, DEV[n])));
  });

  test("h9web was started again: a save says that it is in play, not in a map's first minutes", async () => {
    // a character this h9web has never seen claimed, as after a restart
    t.app.db.prepare("UPDATE arp_characters SET lease_server = ?, lease_until = ?, lease_rev = rev WHERE id = ?").run(A, t.sec() + 600, row("Cypher").id);
    const young = { onMap: HIVE, mapAt: t.sec() - 60 };
    await save("Cypher", 1, young);
    await ok(call("claim", "Cypher", { slot: 1 }, young));
    await save("Cypher", 1, young, { release: true, clean: true });
    t.app.db.prepare("UPDATE arp_characters SET lease_server = ?, lease_until = ?, lease_rev = rev WHERE id = ?").run(A, t.sec() + 600, row("Cypher").id);
    await save("Cypher");
    assert.equal((await call("claim", "Cypher", { slot: 1 })).status, 409);
    await save("Cypher", 1, MAP1, { release: true, clean: true });
    await load("Cypher");
  });
});

describe("a browser player's slot", () => {
  const web = (name, slot, joined) => ({ id: id(name), slot, name, joined, time: 5 });
  const proven = async (players) => (await report(t, A, players)).json.proven;
  before(async () => {
    t = await app();
    for (const n of ["Neo", "Trinity"]) await signup(t.base, n);
  });
  after(() => t.close());

  test("is not one whose player was in game before the browser began to play", async () => {
    const early = t.sec() - 300;
    await report(t, A, [web("Trinity", 6, early)]);
    t.app.events.emit("relay-game-start", { accountId: acc("Trinity"), server: A });
    assert.deepEqual(await proven([web("Trinity", 6, early)]), []);
    assert.equal((await call("characters", "Trinity")).status, 403);
    assert.equal((await call("create", "Trinity", { slot: 1, name: "Not hers" })).status, 403);
    // the browser is in: the plugin leaves an id out that two say, and lists it when one is left
    t.advance(20);
    assert.deepEqual(await proven([web("Trinity", 9, t.sec() - 5)]), [9]);
    await ok(call("characters", "Trinity"));
    t.app.events.emit("relay-game-end", { accountId: acc("Trinity"), server: A });
  });

  test("stays the browser's when only its line is opened again", async () => {
    t.app.events.emit("relay-game-start", { accountId: acc("Neo"), server: A });
    t.advance(15);
    const joined = t.sec();
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [4]);
    t.advance(400);
    t.app.events.emit("relay-game-end", { accountId: acc("Neo"), server: A });
    t.app.events.emit("relay-game-start", { accountId: acc("Neo"), server: A });
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [4]);
    // the map changes: the game server says a new time
    t.advance(60);
    assert.deepEqual(await proven([web("Neo", 4, t.sec() - 2)]), [4]);
    t.app.events.emit("relay-game-end", { accountId: acc("Neo"), server: A });
  });

  test("stays the browser's when h9web is started again, and nobody else's then", async () => {
    const line = (name, on = true) => t.app.events.emit("relay-game-" + (on ? "start" : "end"), { accountId: acc(name), server: A });
    line("Neo");
    t.advance(15);
    const joined = t.sec();
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [4]);
    await ok(call("characters", "Neo"));
    t.advance(300);
    await report(t, A, [web("Neo", 4, joined)]);
    t.again();
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [], "no line yet");
    t.advance(20);
    line("Neo");
    assert.deepEqual(await proven([web("Neo", 7, joined)]), [], "another slot, as early");
    assert.equal((await call("characters", "Neo")).status, 403);
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [4]);
    await ok(call("characters", "Neo"));
    // the browser leaves, and somebody takes its slot between the last report and the start
    t.again();
    const late = t.sec() + 5;
    t.advance(30);
    line("Neo");
    assert.deepEqual(await proven([web("Neo", 4, late)]), []);
    assert.equal((await call("characters", "Neo")).status, 403);
    line("Neo", false);
  });

  test("is the browser's when h9web is started again before a report named it", async () => {
    await report(t, A, []);
    t.app.events.emit("relay-game-start", { accountId: acc("Trinity"), server: A });
    const joined = t.sec() + 2;
    t.advance(4);
    t.again();
    t.advance(25);
    t.app.events.emit("relay-game-start", { accountId: acc("Trinity"), server: A });
    assert.deepEqual(await proven([web("Trinity", 3, joined)]), [3]);
    // long after the start it is a line as any other
    await report(t, A, []);
    t.again();
    t.advance(400);
    const early = t.sec() - 200;
    t.app.events.emit("relay-game-start", { accountId: acc("Trinity"), server: A });
    assert.deepEqual(await proven([web("Trinity", 3, early)]), []);
  });
});

describe("h9web is stopped as a deploy stops it", () => {
  const web = (name, slot, joined) => ({ id: id(name), slot, name, joined, time: 5 });
  const proven = async (players) => (await report(t, A, players)).json.proven;
  const line = (name, on = true) => t.app.events.emit("relay-game-" + (on ? "start" : "end"), { accountId: acc(name), server: A });
  const online = (name) => t.app.db.prepare("SELECT * FROM presence_online WHERE account_id = ? AND server = ?").get(acc(name), A);
  let echo;
  const cookies = {};
  before(async () => {
    echo = await udpEcho();
    t = await app({}, { targets: { [A]: "127.0.0.1:" + echo.address().port } });
    for (const n of ["Neo", "Trinity", "Tank", "Dozer", "Mouse"]) cookies[n] = await signup(t.base, n);
  });
  after(async () => {
    await t.close();
    echo.close();
  });

  // the one who only says the owner's id is in game and listed; the owner's browser begins to play; h9web is started again; the page's
  // line comes back, and then the owner is in
  async function copied(name, reportBetween) {
    const early = t.sec() - 30;
    await report(t, A, [web(name, 6, early)]);
    t.advance(5);
    line(name);
    if (reportBetween) assert.deepEqual(await proven([web(name, 6, early)]), []);
    t.advance(3);
    t.again();
    t.advance(10);
    line(name);
    assert.deepEqual(await proven([web(name, 6, early)]), [], "not the browser");
    assert.equal((await call("characters", name)).status, 403);
    assert.deepEqual(await proven([web(name, 9, t.sec() - 2)]), [9], "the owner");
    await ok(call("characters", name));
    line(name, false);
  }
  test("somebody who said the owner's id before is not the browser then", async () => copied("Tank", false));
  test("nor when a report came between", async () => copied("Dozer", true));

  for (const reportBetween of [false, true]) {
    test("nor when the owner had played there by browser before" + (reportBetween ? ", with a report between" : ""), async () => {
      line("Mouse");
      t.advance(3);
      const first = t.sec();
      assert.deepEqual(await proven([web("Mouse", 4, first)]), [4]);
      t.advance(60);
      await report(t, A, [web("Mouse", 4, first)]);
      line("Mouse", false);
      // the owner is gone, the other one is listed, even in the same slot
      const copy = t.sec();
      await report(t, A, [web("Mouse", 4, copy)]);
      t.advance(60);
      line("Mouse");
      if (reportBetween) assert.deepEqual(await proven([web("Mouse", 4, copy)]), []);
      t.again();
      t.advance(10);
      line("Mouse");
      assert.deepEqual(await proven([web("Mouse", 4, copy)]), []);
      assert.equal((await call("characters", "Mouse")).status, 403);
      assert.deepEqual(await proven([web("Mouse", 9, t.sec() - 2)]), [9]);
      line("Mouse", false);
      await report(t, A, []);
      t.advance(1000);
      await report(t, A, []);
    });
  }

  // the last one: this service's relay is stopped by it
  test("a player in game by browser is still the browser after it, the lines closed by the stop itself", async () => {
    const { ws, joined } = await (async () => {
      const ws = await openRelay(t.port, cookies.Neo);
      ws.send(frame(A, Buffer.from([1, 0, 0, 0, 9, 9])));
      await until(() => online("Neo")?.relay === 1);
      return { ws, joined: t.sec() + 2 };
    })();
    t.advance(4);
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [4]);
    t.advance(300);
    await report(t, A, [web("Neo", 4, joined)]);
    await t.app.relay.stop();
    assert.equal((await ws.closed).code, 1001);
    assert.equal(online("Neo").relay, 1, "nobody has left the game");
    t.again();
    t.advance(20);
    line("Neo");
    assert.deepEqual(await proven([web("Neo", 4, joined)]), [4]);
    await ok(call("characters", "Neo"));
  });
});
