// arpstalls.js -- the market stalls that players set down on the maps of HAVOC 9's central roleplay store (arp.js): a stall
// stands on every central server that plays its map, with what is for sale in it. docs\ARP_STALLS.txt is the guide. The plugin
// is ARP_H9Stalls, which speaks through ARP_H9Central.
//
// Everything a player does with a stall goes with his save, as an op does (arpfactions.js), so the items and the money change
// places with the stall in one step. What a player is given by an op is in his save already, and what he gives is out of it:
//   op: { n, do: "stall", act: "put", map, at: [x, y, z, yaw], title, town, amount: 0 }       the Market Stall item is out of the save
//   op: { n, do: "stall", act: "take", stall, admin, amount: 0 }       the stall and all that is in it are in the save (the owner's;
//                                                                      admin true: any stall, for an admin of the game, or its owner)
//   op: { n, do: "stall", act: "name", stall, title, amount: 0 }       its owner names it
//   op: { n, do: "stall", act: "price", stall, cell, price, amount: 0 }   its owner prices what lies on a cell; 0: not for sale
//   op: { n, do: "stall", act: "stock", stall, cell, item, num, price, amount: 0 }   its owner puts num of item on the cell (out of his save)
//   op: { n, do: "stall", act: "unstock", stall, cell, item, num, amount: 0 }       and takes it back (into his save)
//   op: { n, do: "stall", act: "buy", stall, cell, item, num, price, amount, tax, here }   anybody else buys; amount = price * num is out
//                                                                      of his money, the items are in his save. The owner is owed
//                                                                      amount - tax (arp_owed: in his bank when he is loaded next), unless
//                                                                      here: the owner plays on the buyer's server, which pays him itself.
//                                                                      tax goes to the town's treasury of that server (ARP_PropertyTax)
//   op: { n, do: "stall", act: "seize", stall, cell, item, num, amount: 0 }   the police of the game take contraband off it; it is gone
//   answer: { n, ok: true, delta: 0, stall: 12 }   or ok false with error and message: the game undoes what it did. A buy that is refused
//                                                  gives its amount back into the buyer's bank (delta), as every op with a cost does.
//
// For a game server:
//   POST /api/presence/arp/stalls      { map }        -> { stalls: [[num, x, y, z, yaw, "c<owner>", owner's name, title, town, rev, [[cell, item, num, price]]]] }
//   POST /api/presence/arp/stalls/set  { num, map }   -> { stall }   an admin of the game destroys one, with all that is in it
// Who did it is in arp_log, with the server.
//
// How many: stallOwn of one character in all (on every map together), stallMap on a map, none within APART units of another (two
// servers may play the same map at once). A cell holds one kind of item; CELLS cells. A character that is gone takes its stalls and
// what is in them with it (ON DELETE CASCADE). Where a stall may stand (the markets of a map) is the game server's to say.

import { cleanMap, cleanText } from "./modes.js";

const APART = 48, FAR = 65536, CELLS = 24, PRICE = 100000000, TITLE = 32;
const ITEM = /^[\x20-\x7e]{1,48}$/;
const TOWN = /^[a-z0-9_]{0,8}$/;
const DEED = /^Ship Deed /;

export function createArpStalls({ db, router, tx, HttpError, s, now, record, serverCall, listed, owe }) {
  const q = {
    of: db.prepare("SELECT t.*, c.name FROM arp_stalls t JOIN arp_characters c ON c.id = t.owner_id WHERE t.map = ? ORDER BY t.num"),
    get: db.prepare("SELECT * FROM arp_stalls WHERE num = ?"),
    mine: db.prepare("SELECT COUNT(*) AS n FROM arp_stalls WHERE owner_id = ?"),
    add: db.prepare("INSERT INTO arp_stalls (map, x, y, z, yaw, owner_id, title, town, server, at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"),
    del: db.prepare("DELETE FROM arp_stalls WHERE num = ?"),
    bump: db.prepare("UPDATE arp_stalls SET rev = rev + 1 WHERE num = ?"),
    title: db.prepare("UPDATE arp_stalls SET title = ?, rev = rev + 1 WHERE num = ?"),
    items: db.prepare("SELECT cell, item, num, price FROM arp_stall_items WHERE stall = ? ORDER BY cell"),
    cell: db.prepare("SELECT * FROM arp_stall_items WHERE stall = ? AND cell = ?"),
    cellPut: db.prepare("INSERT INTO arp_stall_items (stall, cell, item, num, price) VALUES (?, ?, ?, ?, ?) ON CONFLICT (stall, cell) DO UPDATE SET item = excluded.item, num = excluded.num, price = excluded.price"),
    cellDel: db.prepare("DELETE FROM arp_stall_items WHERE stall = ? AND cell = ?"),
  };

  const yawOk = (v) => Number.isSafeInteger(v) && v >= 0 && v < 360;
  const whereOk = (at) => Array.isArray(at) && at.length === 4 && at.every((v) => Number.isSafeInteger(v) && Math.abs(v) <= FAR) && yawOk(at[3]);
  const count = (v) => Number.isSafeInteger(v) && v >= 1 && v <= s.itemMax;
  const priceOk = (v) => Number.isSafeInteger(v) && v >= 0 && v <= PRICE;
  const cellOk = (v) => Number.isSafeInteger(v) && v >= 0 && v < CELLS;
  const view = (t) => [t.num, t.x, t.y, t.z, t.yaw, "c" + t.owner_id, t.name || "", t.title, t.town, t.rev, q.items.all(t.num).map((i) => [i.cell, i.item, i.num, i.price])];

  // A stall of his, or one he may change as the game's admin
  function stallOf(o, ch, refuse, others) {
    const t = Number.isSafeInteger(o.stall) ? q.get.get(o.stall) : null;
    if (!t) refuse("gone", "That stall is gone.");
    if (!others && t.owner_id !== ch.id) refuse("not_yours", "That is not your stall.");
    return t;
  }

  // What lies on a cell, as the op says it is
  function cellOf(t, o, refuse) {
    if (!cellOk(o.cell) || typeof o.item !== "string" || !ITEM.test(o.item) || !count(o.num)) refuse("bad_request", "cell, item and num.");
    const c = q.cell.get(t.num, o.cell);
    if (!c || c.item !== o.item) refuse("sold_out", "That is not there any more.");
    if (c.num < o.num) refuse("sold_out", "Only " + c.num + " of that are left.");
    return c;
  }

  // takes num off the cell, and empties it when nothing is left
  function less(t, c, num) {
    if (c.num - num > 0) q.cellPut.run(t.num, c.cell, c.item, c.num - num, c.price);
    else q.cellDel.run(t.num, c.cell);
  }

  // The op of a player (arpfactions.js): what it did, for its answer and the log
  function op(ch, o, server, t, refuse) {
    if (o.act !== "buy" && o.amount !== 0) refuse("bad_request", "Only a purchase costs anything.");
    if (o.act === "put") {
      const map = cleanMap(o.map);
      if (!map || !whereOk(o.at)) refuse("bad_request", "That is no place for a stall.");
      if (!listed(map)) refuse("bad_map", "Stalls are not kept on this map.");
      const title = cleanText(o.title ?? "", TITLE), town = o.town ?? "";
      if (typeof town !== "string" || !TOWN.test(town)) refuse("bad_request", "town: up to 8 small letters and digits.");
      if (q.mine.get(ch.id).n >= s.stallOwn) refuse("has_one", "You have a stall already. Pack it up first.");
      const there = q.of.all(map);
      if (there.length >= s.stallMap) refuse("full", "There are enough stalls on this map.");
      if (there.some((b) => Math.hypot(b.x - o.at[0], b.y - o.at[1], b.z - o.at[2]) < APART)) refuse("too_near", "Another stall stands there.");
      const num = Number(q.add.run(map, o.at[0], o.at[1], o.at[2], o.at[3], ch.id, title, town, server, t).lastInsertRowid);
      return { stall: num, log: { do: "put", stall: num, map, at: o.at, title } };
    }
    if (o.act === "take") {
      const st = stallOf(o, ch, refuse, o.admin === true);
      const had = q.items.all(st.num);
      q.del.run(st.num);
      return { stall: st.num, log: { do: "take", stall: st.num, map: st.map, owner: "c" + st.owner_id, ...(st.owner_id !== ch.id ? { admin: true } : {}), items: had.map((i) => [i.item, i.num]) } };
    }
    if (o.act === "name") {
      const st = stallOf(o, ch, refuse);
      const title = cleanText(o.title ?? "", TITLE);
      q.title.run(title, st.num);
      return { stall: st.num, log: { do: "name", stall: st.num, title: [st.title, title] } };
    }
    if (o.act === "price") {
      const st = stallOf(o, ch, refuse);
      if (!cellOk(o.cell) || !priceOk(o.price)) refuse("bad_request", "cell and price.");
      const c = q.cell.get(st.num, o.cell);
      if (!c) refuse("sold_out", "That is not there any more.");
      q.cellPut.run(st.num, c.cell, c.item, c.num, o.price);
      q.bump.run(st.num);
      return { stall: st.num, log: { do: "price", stall: st.num, item: c.item, price: [c.price, o.price] } };
    }
    if (o.act === "stock") {
      const st = stallOf(o, ch, refuse);
      if (!cellOk(o.cell) || typeof o.item !== "string" || !ITEM.test(o.item) || DEED.test(o.item) || !count(o.num) || !priceOk(o.price ?? 0)) refuse("bad_request", "cell, item, num and price.");
      const c = q.cell.get(st.num, o.cell);
      if (c && c.item !== o.item) refuse("taken", "Something else lies there.");
      if ((c ? c.num : 0) + o.num > s.itemMax) refuse("full", "That is too many.");
      q.cellPut.run(st.num, o.cell, o.item, (c ? c.num : 0) + o.num, c ? c.price : o.price ?? 0);
      q.bump.run(st.num);
      return { stall: st.num, log: { do: "stock", stall: st.num, item: o.item, num: o.num } };
    }
    if (o.act === "unstock") {
      const st = stallOf(o, ch, refuse);
      less(st, cellOf(st, o, refuse), o.num);
      q.bump.run(st.num);
      return { stall: st.num, log: { do: "unstock", stall: st.num, item: o.item, num: o.num } };
    }
    if (o.act === "buy") {
      const st = stallOf(o, ch, refuse, true);
      if (st.owner_id === ch.id) refuse("yours", "That is your own stall.");
      if (!priceOk(o.price) || !Number.isSafeInteger(o.tax) || o.tax < 0 || o.tax > o.amount) refuse("bad_request", "price, amount and tax.");
      const c = cellOf(st, o, refuse);
      if (!c.price) refuse("not_for_sale", "That is not for sale.");
      if (c.price !== o.price) refuse("price", "The price has changed: it is $" + c.price + " now.");
      if (o.amount !== o.price * o.num) refuse("bad_request", "amount: price times num.");
      less(st, c, o.num);
      q.bump.run(st.num);
      const due = o.amount - o.tax;
      if (o.here !== true && due > 0) owe("c" + st.owner_id, due, "stall sale", t);
      return { stall: st.num, log: { do: "buy", stall: st.num, owner: "c" + st.owner_id, item: o.item, num: o.num, amount: o.amount, tax: o.tax, ...(o.here === true ? { here: true } : {}) } };
    }
    if (o.act === "seize") {
      const st = stallOf(o, ch, refuse, true);
      less(st, cellOf(st, o, refuse), o.num);
      q.bump.run(st.num);
      return { stall: st.num, log: { do: "seize", stall: st.num, owner: "c" + st.owner_id, item: o.item, num: o.num } };
    }
    return refuse("bad_request", "act: put, take, name, price, stock, unstock, buy or seize.");
  }

  router.post("/api/presence/arp/stalls", async (req, res, rc) => {
    const { body } = await serverCall(req, rc, { write: false, player: false });
    const map = cleanMap(body.map);
    if (!map) throw new HttpError(400, "bad_request", "map: the map's name.");
    rc.json(200, { ok: true, stalls: q.of.all(map).map(view) });
  }, { csrf: false });

  router.post("/api/presence/arp/stalls/set", async (req, res, rc) => {
    const { server, body } = await serverCall(req, rc, { write: true, player: false });
    const map = cleanMap(body.map);
    if (!map || !Number.isSafeInteger(body.num) || body.num < 1) throw new HttpError(400, "bad_request", "num: a stall's number; map: the map's name.");
    tx(() => {
      const st = q.get.get(body.num);
      if (!st || st.map !== map) throw new HttpError(404, "not_found", "No such stall on that map.");
      const had = q.items.all(st.num);
      q.del.run(st.num);
      record(null, { id: st.owner_id }, server, "stall", { do: "destroyed", stall: st.num, map, items: had.map((i) => [i.item, i.num]) });
    });
    rc.json(200, { ok: true, stall: body.num });
  }, { csrf: false });

  return { op };
}
