// H9's one-flag userinfo keys packed in _h9f (docs/H9_USERINFO_FLAGS.txt): the list is the same in every copy, the packing the client
// makes reads back field for field through the readers' parsing, and no server-side reader of a packed key goes around the shared
// stock (it would read nothing from a game that packs).  node --test tools/strategy/h9_uinfo.test.mjs
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1");
const INC = [
  "src/include/h9_uinfo.inc",
  "AMXMODX/plugins/include/h9_uinfo.inc",
  "H9XASH/ts/addons/amxmodx/scripting/include/h9_uinfo.inc",
  "H9ApolloRP/base/addons/amxmodx/scripting/include/h9_uinfo.inc",
];
const listOf = (text, start) => {
  const i = text.indexOf(start);
  assert.ok(i >= 0, `no ${start}`);
  const body = text.slice(i, text.indexOf("}", i));
  return [...body.matchAll(/"([^"]+)"/g)].map((m) => m[1]);
};
const RETS = listOf(read("reTS/dlls/h9_uinfo.h"), "H9UINFO_KEYS[] = {");
const MS = listOf(read("msscript/src/plugin/h9_uinfo.h"), "H9UINFO_KEYS[] = {");
const AMXX = listOf(read(INC[0]), "H9_UINFO_KEYS[][] = {");

test("the list is the same in reTS, msscript and the AMX Mod X include", () => {
  assert.ok(RETS.length >= 23);
  assert.deepEqual(MS, RETS);
  assert.deepEqual(AMXX, RETS);
  assert.equal(new Set(RETS).size, RETS.length, "a key twice");
  for (const p of INC.slice(1)) assert.equal(read(p), read(INC[0]), `${p} is not the same as ${INC[0]}`);
});

test("the list's first keys keep their places (append-only)", () => {
  const v1 = ["_h9corpse", "_h9gore", "_h9qt", "_h9race", "_h9hive", "_h9wx", "_h9st", "_h9stn", "_h9sttab", "_h9rage", "_h9tts", "_h9arphud",
    "_h9chatbubble", "_h9bank", "_h9rank", "_msabil", "_mschar", "_msimp", "_msboss", "_msshield", "_mslog", "_msobj", "_msslots"];
  assert.deepEqual(RETS.slice(0, v1.length), v1);
});

test("no key the engine reads, and none a plugin we may not change reads, is packed", () => {
  for (const k of ["h9_clientid", "_h9idv", "_h9lnk", "_h9idl", "_h9rel", "_h9travel", "_h9vgui", "_h9arpvgui", "_msinv", "team", "name", "model"])
    assert.ok(!RETS.includes(k), k);
});

// the client's packing (cl_dll/h9_uinfo.cpp Pack) and the readers' field (H9UInfo_Field, h9_uinfo_get), as written there
const pack = (values) => {
  const out = RETS.map((k) => (values[k] ?? "").replace(/[^0-9A-Za-z]/g, "").slice(0, 15)).join(",");
  return out.replace(/,+$/, "");
};
const field = (packed, idx) => {
  let p = 0;
  for (let i = 0; i < idx; i++) { const c = packed.indexOf(",", p); if (c < 0) return ""; p = c + 1; }
  const e = packed.indexOf(",", p);
  return packed.slice(p, e < 0 ? undefined : e);
};

test("what the client packs reads back key for key", () => {
  const cases = [
    {},
    { _h9corpse: "1", _h9gore: "1", _h9qt: "1", _h9race: "0", _h9chatbubble: "1s", _h9sttab: "2", _h9rank: "", _msslots: "3", _msobj: "1" },
    Object.fromEntries(RETS.map((k, i) => [k, String(i % 10)])),
    { _msslots: "4" },
    { _h9corpse: "1" },
  ];
  for (const c of cases) {
    const packed = pack(c);
    assert.ok(packed.length <= 120, packed);
    assert.ok(!/\\|"|\.\./.test(packed), packed);
    RETS.forEach((k, i) => assert.equal(field(packed, i), c[k] ?? "", `${k} in ${JSON.stringify(packed)}`));
    assert.equal(field(packed, RETS.length + 3), "", "a key the game does not know reads empty");
  }
});

test("the client makes every packed key a plain cvar, and h9_uinfo.cpp puts it in the userinfo", () => {
  const dir = path.join(ROOT, "reTS/cl_dll");
  const files = [];
  const walk = (d) => { for (const e of fs.readdirSync(d, { withFileTypes: true })) { const p = path.join(d, e.name); if (e.isDirectory()) { if (e.name !== "tests") walk(p); } else if (/\.(cpp|h)$/.test(e.name)) files.push(p); } };
  walk(dir);
  const all = files.map((f) => fs.readFileSync(f, "latin1")).join("\n");
  const userinfoCvar = [...all.matchAll(/CVAR_CREATE\(\s*(?:\(char\*\))?"(_[a-z0-9]+)"[^;]*FCVAR_USERINFO/g)].map((m) => m[1]);
  for (const k of RETS) assert.ok(!userinfoCvar.includes(k), `${k} is still an FCVAR_USERINFO cvar: it would be in the userinfo twice`);
  assert.match(read("reTS/cl_dll/h9_uinfo.cpp"), /PlayerInfo_SetValueForKey/);
  assert.match(read("reTS/cl_dll/hud.cpp"), /H9UInfo_Init\(\)/);
  assert.match(read("reTS/cl_dll/cdll_int.cpp"), /H9UInfo_Frame\(\)/);
  assert.match(read("reTS/dlls/player.cpp"), /H9UInfo_Announce\(edict\(\)\)/);
});

test("every server-side reader of a packed key goes through the shared stock", () => {
  const keys = RETS.join("|");
  const direct = new RegExp(`(get_user_info|pfnInfoKeyValue|INFOKEY_VALUE)\\s*\\([^;\\n]*"(${keys})"`, "g");
  const dirs = ["src", "AMXMODX/plugins", "H9XASH/ts/addons/amxmodx/scripting", "H9ApolloRP/base/addons/amxmodx/scripting", "msscript/src", "reTS/dlls"];
  const bad = [];
  for (const d of dirs) {
    const walk = (p) => {
      for (const e of fs.readdirSync(p, { withFileTypes: true })) {
        const q = path.join(p, e.name);
        if (e.isDirectory()) walk(q);
        else if (/\.(sma|inc|cpp|h)$/.test(e.name) && !/h9_uinfo\.(h|inc)$/.test(e.name)) {
          for (const m of fs.readFileSync(q, "latin1").matchAll(direct)) bad.push(`${path.relative(ROOT, q)}: ${m[0]}`);
        }
      }
    };
    walk(path.join(ROOT, d));
  }
  assert.deepEqual(bad, []);
});
