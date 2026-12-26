// bin/goldmine.js: marks of the Model Goldmine on a running site. The page (havoc9.org/goldmine/goldmine.js) reads the file it writes.

import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { openGoldmine, MARKS_FILE } from "../bin/goldmine.js";

const BIN = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "bin", "goldmine.js");
const row = (name, pic, cover = 0) => [name, "models/player/" + name, name + ".mdl", pic, 1000, cover];

function site(t) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "h9web-goldmine-"));
  t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
  fs.mkdirSync(path.join(dir, "goldmine"));
  fs.writeFileSync(path.join(dir, "goldmine", "models.json"), JSON.stringify({ models: [
    row("Maya", "aa", 1), row("Neo", "bb"), row("NeoReloaded", "cc"), row("css urban", "dd"), row("cssurban", "dd"), row("Aniki", "ee", 2)] }));
  return dir;
}
const marks = (dir) => JSON.parse(fs.readFileSync(path.join(dir, "goldmine", MARKS_FILE), "utf8")).marks;
const run = (dir, args, input = "") => spawnSync(process.execPath, [BIN, "--site", dir, ...args], { input, encoding: "utf8", windowsHide: true });

test("goldmine: typing a name and Enter hides it", (t) => {
  const dir = site(t), r = run(dir, [], "neo\n\n\n");
  assert.equal(r.status, 0, r.stderr);
  assert.match(r.stdout, /Neo: now hidden from the page/);
  assert.deepEqual(marks(dir), { Neo: "hide" });
});

test("goldmine: part of a name asks which one; a wrong number changes nothing", (t) => {
  const dir = site(t);
  assert.match(run(dir, [], "ne\n9\n\n").stdout, /not one of the numbers/);
  assert.equal(fs.existsSync(path.join(dir, "goldmine", MARKS_FILE)), false);
  run(dir, [], "ne\n2\n3\n\n");
  assert.deepEqual(marks(dir), { NeoReloaded: "cover" });
  run(dir, [], "ne\nall\n2\n\n");
  assert.deepEqual(marks(dir), { Neo: "none", NeoReloaded: "none" });
});

test("goldmine: the same file under two names is marked under both, and a mark comes off again", (t) => {
  const g = openGoldmine(site(t)), [m] = g.find("CSS Urban");
  assert.deepEqual(g.mark(m, "hide"), ["css urban", "cssurban"]);
  assert.deepEqual(g.read(), { "css urban": "hide", cssurban: "hide" });
  g.mark(m, "show");
  assert.deepEqual(g.read(), {});
});

test("goldmine: a model the site covers can be shown; one without a picture cannot", (t) => {
  const g = openGoldmine(site(t));
  g.mark(g.find("maya")[0], "show");
  assert.deepEqual(g.read(), { Maya: "show" });
  assert.throws(() => g.mark(g.find("aniki")[0], "show"), /no picture/);
  g.mark(g.find("aniki")[0], "hide");
  assert.deepEqual(g.read(), { Aniki: "hide", Maya: "show" });
});

test("goldmine: with arguments, an unknown name changes nothing", (t) => {
  const dir = site(t);
  assert.equal(run(dir, ["Neo", "Nobody", "hide"]).status, 1);
  assert.equal(fs.existsSync(path.join(dir, "goldmine", MARKS_FILE)), false);
  assert.equal(run(dir, ["Neo", "Maya", "hide"]).status, 0);
  assert.deepEqual(marks(dir), { Maya: "hide", Neo: "hide" });
  assert.match(run(dir, ["list"]).stdout, /Neo: hidden from the page/);
});

test("goldmine: a name in goldmine-hidden.txt is hidden, and showing it says where it stands", (t) => {
  const dir = site(t);
  fs.writeFileSync(path.join(dir, "goldmine", "goldmine-hidden.txt"), "# the game has it\nneo\n");
  assert.match(run(dir, [], "neo\n4\n\n").stdout, /Neo is hidden from the page[^]*Neo is in goldmine-hidden\.txt/);
  assert.equal(fs.existsSync(path.join(dir, "goldmine", MARKS_FILE)), false);
  assert.equal(run(dir, ["Maya", "show"]).status, 0);
});

test("goldmine: a broken marks file is reported and kept", (t) => {
  const dir = site(t), file = path.join(dir, "goldmine", MARKS_FILE);
  fs.writeFileSync(file, "{ half");
  assert.equal(run(dir, ["Neo", "hide"]).status, 1);
  assert.equal(fs.readFileSync(file, "utf8"), "{ half");
});

test("goldmine: new models from the archive are listed, shown and hidden like the others", (t) => {
  const dir = site(t), at = path.join(dir, "data", "modules", "mods", "goldmine-new");
  fs.mkdirSync(at, { recursive: true });
  fs.writeFileSync(path.join(at, "new.json"), JSON.stringify({ models: [row("Seraph", "f1", 3), row("Neo", "f2", 3), row("NeoReloaded", "cc", 3)] }));
  const go = (...args) => run(dir, ["--data", path.join(dir, "data"), ...args]);
  assert.match(go("new").stdout, /^  Seraph\n  Neo\nLook/); // NeoReloaded is the file the site has already
  assert.equal(go("Seraph", "show").status, 0);
  assert.equal(go("Neo", "hide").status, 0);
  assert.deepEqual(marks(dir), { Neo: "hide", Seraph: "show" });
  assert.match(go("new").stdout, /No new models are waiting/);
});
