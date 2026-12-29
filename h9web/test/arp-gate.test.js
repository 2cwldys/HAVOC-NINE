// No havoc9.org account, no play on a central roleplay map: what of that rule lives in the server plugin (H9ApolloRP, ARP_H9Central.sma) is held here by its source, as the
// website's own half is by arp.test.js (nothing is listed, made or loaded for an id without an account).
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const dir = path.join(root, "H9ApolloRP", "base", "addons", "amxmodx");
const have = fs.existsSync(dir);
const read = (p) => fs.readFileSync(path.join(dir, p), "latin1").replace(/\r\n/g, "\n");
// a function's whole text, from its head to the closing brace at the margin
const body = (src, head) => {
  const at = src.indexOf("\n" + head);
  assert.ok(at >= 0, `the plugin has ${head}`);
  return src.slice(at, src.indexOf("\n}", at));
};

test("ARP_H9Central holds whoever has no character of the central database", { skip: !have }, () => {
  const src = read("scripting/ARP_H9Central.sma");
  assert.match(src, /RegisterHam\(Ham_Spawn, "player", "PlayerSpawned", 1\)/, "a spawn is locked again in the same frame");
  assert.match(body(src, "public PlayerSpawned(id)"), /lock_look\(id\)/);
  const lock = body(src, "lock(id, bool:on)");
  for (const part of ["SOLID_NOT", "DAMAGE_NO", "EF_NODRAW", "hold(id, true)"]) assert.ok(lock.includes(part), `locked: ${part}`);
});

test("every way to a local character asks arp_h9_central_local", { skip: !have }, () => {
  const src = read("scripting/ARP_H9Central.sma");
  assert.match(body(src, "key_give_up()"), /local_ok\(\)/);
  assert.match(body(src, "go_local("), /local_ok\(\)/);
  assert.match(read("configs/arp/arp.cfg"), /^arp_h9_central_local "1"/m, "a game at home may play on its own characters");
  const ps = fs.readFileSync(path.join(root, "vps", "windows", "update-game.ps1"), "utf8");
  assert.match(ps, /\$keepLocal = '0'/, "the official server never does");
});

test("a game linked at the character screen needs no reconnect", { skip: !have }, () => {
  const src = read("scripting/ARP_H9Central.sma");
  assert.match(body(src, "public h9p_account_changed(id, account)"), /list_in\(id/);
});
