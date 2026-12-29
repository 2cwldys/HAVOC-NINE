// The side mark on Strategy's soldiers (reTS/cl_dll/h9_sidemark.cpp) knows an AI soldier's side only by what mp.dll sends in his colormap, and that must
// reach nothing that reads a colormap as colours. Where the mark lies: reTS/cl_dll/tests/sidemark_test.cpp.
//
//   node --test tools/strategy/st_sidemark.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";

const root = new URL("../../", import.meta.url), read = (f) => fs.readFileSync(new URL(f, root), "latin1").replace(/\r\n/g, "\n");
const bare = (t) => t.replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
const head = bare(read("reTS/dlls/h9_sentside.h")), pack = bare(read("reTS/dlls/client.cpp")), smr = bare(read("reTS/cl_dll/StudioModelRenderer.cpp"));

test("mp.dll says the side of living AI soldiers, on Strategy maps alone", () => {
  assert.match(pack, /if \(\(ent->v\.flags & FL_MONSTER\) != 0 && ent->v\.deadflag == DEAD_NO && ent->v\.health > 0 && TS_StrategyToolsHere\(\)\)\s*state->colormap = h9sentside::SoldierToSend\(ent->v\.team,/);
});

test("the neutral defenders' post is msscript's", () => {
  const post = read("msscript/src/plugin/guards.cpp").match(/#define GD_SIDE_NEUTRAL (\d+)/)[1];
  assert.match(head, new RegExp(`post == ${post} \\? 5`));
});

test("the mark in a colormap fits delta.lst and is not a building's", () => {
  const man = Number(head.match(/MARK_MAN = (0x[0-9a-f]+)/i)[1]), thing = Number(head.match(/const int MARK = (0x[0-9a-f]+)/i)[1]);
  assert.notEqual(man & ~7, thing & ~7);
  const t = read("H9XASH/ts/delta.lst"), list = t.slice(t.indexOf("\nentity_state_t "));
  assert.ok((man | 7) < 2 ** Number(list.match(/DEFINE_DELTA\( colormap, DT_INTEGER, (\d+)/)[1]));
});

test("whoever draws an entity in its colormap's colours leaves a soldier's side out", () => {
  assert.match(smr, /h9sentside::Colours\(m_pCurrentEntity->curstate\.colormap\)/);
  assert.match(bare(read("reTS/cl_dll/h9_gore.cpp")), /h9sentside::Colours\(ent->curstate\.colormap\)/);
  for (const f of fs.readdirSync(new URL("reTS/cl_dll/", root)).filter((f) => f.endsWith(".cpp")))
    for (const l of bare(read("reTS/cl_dll/" + f)).split("\n")) if (/ent->curstate\.colormap|m_pCurrentEntity->curstate\.colormap/i.test(l) && !/curstate\.colormap\s*=[^=]/.test(l)) assert.match(l, /h9sentside::/, `${f}: ${l.trim()}`);
});

test("the cvar is in the menu and the documents, and the scan's effect is the plugin's", () => {
  for (const f of ["H9XASH/ts/user.scr", "docs/COMMANDS.txt", "docs/STRATEGY.txt"]) assert.ok(read(f).includes("cl_h9_st_sidemark"), f);
  const mark = read("reTS/cl_dll/h9_sidemark.cpp"), xray = read("src/ts_matchmode.sma").match(/#define TSM_RENDERFX_XRAY\s+(\d+)/)[1];
  assert.match(mark, new RegExp(`const int XRAY = ${xray};`));
});
