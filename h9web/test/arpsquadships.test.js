// A ship's owner's squad are its guests (modules/presence/arpsquads.js with arpspace.js): they see it in the menu's list and
// come aboard as a guest with a pass does; its crew are on its deed.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { app, call as signed, report, player, pidOf, clientIdFor, A, DEV1 } from "./arp-helpers.js";

let seq = 0;
const call = (t, route, server, fields = {}) => signed(t, route, server, route === "arp/commit" ? { seq: ++seq, ...fields } : fields);
const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16) };
const HIVE = "h9_tsrp_hive";
const KIND = { bsp: "maps/ships/cargoship.bsp" };

describe("a ship's owner's squad are its guests", () => {
  let t;
  let sh;
  const tokens = new Map();
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const on = (server, map, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])), { map });
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
  const sq = (name, route = "", more = {}) => call(t, "arp/squad" + route, A, { id: id(name, A), slot: 1, ...more });
  const who = {};
  const game = async (name, route, body = {}) => {
    const r = await request(t.base, "POST", "/api/presence/arp/my/" + route, { body: JSON.stringify(body), origin: null, headers: { authorization: "Bearer " + tokens.get(name), "content-type": "application/json" } });
    assert.equal(r.status, 200, r.text);
    return r.text.trim().split("\n").map((l) => [...l.matchAll(/"([^"]*)"/g)].map((m) => m[1]));
  };
  const join = async (name) => (await game(name, "join", { ship: sh.id, slot: 1 }))[0].slice(2);
  const ships = async (name) => (await game(name, "ships")).filter((l) => l[0] === "ship").map((l) => l.slice(1));

  before(async () => {
    t = await app({}, { byLinkToken: (token) => { const n = [...tokens].find(([, v]) => v === token); return n ? t.app.accounts.getByUsername(n[0]) : null; } });
    for (const n of Object.keys(DEV)) {
      await signup(t.base, n);
      tokens.set(n, n.padEnd(43, "_"));
    }
    await on(A, HIVE, ...Object.keys(DEV));
    for (const n of Object.keys(DEV)) {
      assert.equal((await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" })).status, 200);
      who[n] = (await claim(n, A)).json.member;
    }
    assert.equal((await call(t, "arp/ships/port", A, { map: HIVE, kinds: [KIND.bsp], bays: [[1, 0, 2800, 1400, 1000]] })).status, 200);
    const num = (await call(t, "arp/ships/numbers", A)).json;
    const r = await call(t, "arp/commit", A, { ships: [{ id: num.ships[0], rev: 0, kind: "Cargo Ship", name: "Nebuchadnezzar", owner: who.Neo, ownerName: "Neo One", deed: num.deeds[0], state: 1,
      map: HIVE, bay: 1, fuel: 50, due: 0, price: 500000, empty: 0, guns: "", crew: [], cargo: [] }] });
    assert.equal(r.status, 200, r.text);
    sh = r.json.ships[0];
  });
  after(async () => {
    await t.close();
  });

  test("not in the squad: not in the list, and refused", async () => {
    assert.deepEqual(await ships("Trinity"), []);
    assert.equal((await join("Trinity"))[0], "no");
  });

  test("in the owner's squad: a guest, in the list and let aboard; out of it again: refused", async () => {
    assert.equal((await sq("Trinity", "/join", { leader: who.Neo })).status, 200);
    const list = await ships("Trinity");
    assert.equal(list.length, 1);
    assert.deepEqual([list[0][0], list[0][1], list[0][3]], [String(sh.id), "0", "guest"]);
    assert.deepEqual(await join("Trinity"), ["connect", A, "Hive"]);
    // another squad member who owns no ship: the same, and the owner is no guest of his own ship
    assert.equal((await sq("Smith", "/join", { leader: who.Neo })).status, 200);
    assert.equal((await ships("Smith"))[0][3], "guest");
    assert.equal((await ships("Neo"))[0][3], "owner");
    // out of the squad: no more
    assert.equal((await sq("Trinity", "/leave")).status, 200);
    assert.deepEqual(await ships("Trinity"), []);
    assert.equal((await join("Trinity"))[0], "no");
  });
});
