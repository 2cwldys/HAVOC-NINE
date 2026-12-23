// The team paint (cl_dll/h9_teampaint.cpp) knows whose a thing is only by what the server sends of it: every field of an entity it reads must be filled
// in by mp.dll's AddToFullPack for things that are no players, and be in delta.lst's entity_state_t.
//
//   node --test tools/strategy/st_paint_sent.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";

const root = new URL("../../", import.meta.url), read = (f) => fs.readFileSync(new URL(f, root), "latin1").replace(/\r\n/g, "\n");
const bare = (t) => t.replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
const paint = bare(read("reTS/cl_dll/h9_teampaint.cpp")), head = bare(read("reTS/dlls/h9_sentside.h"));
const LISTS = ["H9XASH/ts/delta.lst", "reTS/game/ts/delta.lst", "reTS/network/delta.lst", "reTS/release_binaries/ts/delta.lst"].filter((f) => fs.existsSync(new URL(f, root)));

/** AddToFullPack without the block for players only. */
const pack = () => {
  const c = bare(read("reTS/dlls/client.cpp")), from = c.search(/^int AddToFullPack\([^;{]*\)\s*\{/m), body = c.slice(from, c.indexOf("\n}\n", from));
  assert.ok(from >= 0, "AddToFullPack");
  const at = body.indexOf("if (0 != player)\n\t{"), end = body.indexOf("\n\t}\n", at);
  assert.ok(at > 0 && end > at, "its players' block");
  return body.slice(0, at) + body.slice(end);
};
const fields = (list) => {
  const t = read(list), from = t.indexOf("\nentity_state_t "), out = {};
  for (const m of bare(t.slice(from, t.indexOf("\n}", from))).matchAll(/DEFINE_DELTA\(\s*([\w.[\]]+)\s*,\s*([^,]+),\s*(\d+)/g)) out[m[1]] = { signed: /DT_SIGNED/.test(m[2]), bits: Number(m[3]) };
  return out;
};
const side = () => {
  const mark = Number(head.match(/const int MARK = (0x[0-9a-f]+)/i)[1]), folder = head.match(/FOLDER\[\] = "([^"]+)"/)[1];
  assert.match(head, /\(team == 3 \|\| team == 4\) && colormap == 0 && model && 0 == strncmp\(model, FOLDER, sizeof\(FOLDER\) - 1\) \? MARK \| team : colormap/);
  assert.match(head, /return colormap == \(MARK \| 3\) \? 3 : colormap == \(MARK \| 4\) \? 4 : 0;/);
  return { mark, folder };
};

test("every field of an entity the paint reads is sent for things that are no players", () => {
  const used = new Set([...paint.matchAll(/ent->curstate\.(\w+)/g)].map((m) => m[1]));
  assert.ok(used.has("skin") && used.has("colormap"));
  used.delete("team"); // the client's own canopies (h9_parachute_view.cpp) set it; the next test holds that nothing of the server's relies on it
  const body = pack();
  for (const f of used) {
    assert.match(body, new RegExp(`state->${f}\\s*=`), `AddToFullPack fills in ${f}`);
    for (const l of LISTS) assert.ok(fields(l)[f], `${l} sends ${f}`);
  }
});

test("the side of a thing of side 3 or 4 is sent and read back", () => {
  assert.match(pack(), /if \(0 == player\)\s*\{[^}]*state->colormap = h9sentside::ToSend\(ent->v\.team, STRING\(ent->v\.model\), ent->v\.colormap\);/);
  assert.match(paint, /const int sent = h9sentside::Side\(ent->curstate\.colormap\);\s*const Worn w = WornOf\(k->layout, ent->curstate\.skin, sent \? sent : ent->curstate\.team\);/);
  const { mark } = side();
  for (const l of LISTS) {
    const f = fields(l).colormap;
    for (const s of [3, 4]) assert.equal((mark | s) & (2 ** (f.bits - (f.signed ? 1 : 0)) - 1), mark | s, `${l}: side ${s} fits`);
  }
});

test("only Strategy's models carry it", () => {
  const { folder } = side();
  assert.equal(folder, "models/h9/strategy/");
  for (const m of read("src/st_build.sma").matchAll(/"(models\/h9\/strategy\/st_\w+\.mdl)"/g)) assert.ok(m[1].startsWith(folder));
});

test("the plugins say whose a building, a dish and a beacon is, and mp.dll whose a vehicle is", () => {
  assert.match(read("src/st_build.sma"), /set_pev\(ent, pev_team, side\)/);
  assert.match(read("src/st_build.sma"), /set_pev\(g_dish\[s\], pev_team, g_side\[s\]\)/);
  assert.match(read("src/st_zones.sma"), /set_pev\(b, pev_team, g_owner\[z\]\)/);
  assert.match(read("reTS/dlls/h9_vehicle.cpp"), /pev->team = IsSide\(m_iSide\) \? m_iSide : 0;/);
});
