// The strategy window shows twelve rows, Close or Back included (st_menu SM_ROWS, the client's ROWS_MAX): a row past that is not
// sent. Every mix of what the Build tab may offer has to fit, on its page or a second one.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";

const menu = fs.readFileSync("src/st_menu.sma", "latin1");
const build = fs.readFileSync("src/st_build.sma", "latin1");
const client = fs.readFileSync("reTS/cl_dll/h9_sttab_model.h", "latin1");

const SM_ROWS = Number(menu.match(/#define SM_ROWS\s+(\d+)/)[1]);
const MOST = SM_ROWS - 1;   // the last place is Back's or Close's
const list = (name) => build.match(new RegExp(`new const ${name}\\[\\] = \\{ (ST_KIND_[^}]*) \\};`))[1].split(",").length;
const tab = build.slice(build.indexOf("public st_menu_build("), build.indexOf("if (tab == ST_TAB_RESEARCH)"));

test("the server and the client agree on the rows of a page", () => {
  assert.equal(SM_ROWS, Number(client.match(/ROWS_MAX = (\d+);/)[1]));
});

test("every mix of helicopters, supplies, guns and the truck fits the Build tab's pages", () => {
  const base = tab.match(/new const base\[\] = \{([^}]*)\}/)[1].split(",").length;
  const defs = tab.match(/new const defs\[\] = \{([^}]*)\}/)[1].split(",").length;
  // the rule the plugin pages by
  assert.match(tab, /new bool:paged = heli_offered\(\) && supply_offered\(\) && truck_row;/);
  assert.match(tab, /if \(heli_offered\(\) && !paged\)/);
  assert.match(tab, /if \(supply_offered\(\) && !paged\)/);
  assert.match(build, /equal\(action, "bmore"\)[\s\S]{0,80}st_menu_page\(id, 2\);/);
  for (const heli of [0, 1]) for (const supply of [0, 1]) for (const truck of [0, 1]) {
    const paged = heli && supply && truck;
    const rows = 1 + base + (paged ? 1 : heli + supply) + 1 + truck;   // the heading, the base, "Defences", the truck
    assert.ok(rows <= MOST, `base page heli ${heli} supply ${supply} truck ${truck}: ${rows}`);
  }
  for (const aa of [0, 1]) for (const gun of [0, 1]) for (const mines of [0, 1]) for (const engineer of [0, 1]) {
    const rows = engineer + defs + aa + gun + mines;   // an Engineer's page has the heading
    assert.ok(rows <= MOST, `defences aa ${aa} gun ${gun} mines ${mines} engineer ${engineer}: ${rows}`);
  }
});

test("a map with more zones than a page lists them on further pages", () => {
  assert.match(menu, /if \(zones > SM_ROWS - 2\)/);
  assert.match(menu, /new each = SM_ROWS - 3;/);
  assert.match(menu, /if \(to < zones\)/);
  assert.match(menu, /equal\(action, "zmore"\)/);
  for (let zones = 1; zones <= 32; zones++) {
    let seen = 0;
    for (let page = 0; seen < zones; page++) {
      const paged = zones > SM_ROWS - 2, each = paged ? SM_ROWS - 3 : zones;
      const here = Math.min(each, zones - seen);
      seen += here;
      assert.ok(1 + here + (seen < zones ? 1 : 0) <= MOST, `${zones} zones, page ${page}`);
    }
  }
});

test("a row that does not fit is said in the log", () => {
  assert.match(menu, /log_amx\("\[STRATEGY\] st_menu: no room for the row/);
});
