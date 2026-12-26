#!/usr/bin/env node
// goldmine: cover or hide a model of the Model Goldmine (/goldmine/) on the running site, at once and without a deploy.
// Run it and answer its questions: the desktop's Hide-Goldmine-Model (Windows, Run as administrator), or
//
//   sudo node /opt/h9web/bin/goldmine.js                         it asks
//   sudo node /opt/h9web/bin/goldmine.js Maya hide               without questions: hide, none, cover, show
//   sudo node /opt/h9web/bin/goldmine.js list                    what this server has marked
//   sudo node /opt/h9web/bin/goldmine.js new                     models that came by themselves and that nobody has looked at yet
//     --data DIR   h9web's data folder, when it is not that of vps/ (C:\havoc9\data\h9web, /var/lib/h9web): the new models are listed there
//     --site DIR   the site's folder, when it is not the one of vps/ (C:\havoc9\site, /var/www/havoc9.org)
//
// The marks are in <site>/goldmine/goldmine-marks.json, { "marks": { "<model>": "hide" } }. The page reads them on top of its own
// list; the setup scripts and deliveries leave the file alone, so a mark outlives an update. docs/GOLDMINE.txt is the guide.
// goldmine-hidden.txt beside it is a list kept by hand, one name a line: those are hidden whatever their mark.

import fs from "node:fs";
import path from "node:path";
import readline from "node:readline";
import { fileURLToPath } from "node:url";
import { hiddenNames } from "../modules/mods/goldmine.js";

export const MARKS_FILE = "goldmine-marks.json", HIDDEN_FILE = "goldmine-hidden.txt";
const WORDS = ["show", "cover", "none", "hide"]; // a word's place is its number in models.json
const SAYS = { show: "shown", cover: "grey, with a \"Show it\" button", none: "grey, with no picture", hide: "hidden from the page", new: "new, not checked yet: grey, with a \"Show it\" button" };
const stock = (m) => (m[5] === 3 ? "new" : WORDS[m[5]]); // what a model is without a mark

export function openGoldmine(site, data = null) {
  const dir = path.join(site, "goldmine"), file = path.join(dir, MARKS_FILE);
  let models = JSON.parse(fs.readFileSync(path.join(dir, "models.json"), "utf8")).models;
  // those that h9web found in the archive since (modules/mods/goldminenew.js) stand before, or in place of, the site's own
  if (data) {
    let more = [];
    try { more = JSON.parse(fs.readFileSync(path.join(data, "modules", "mods", "goldmine-new", "new.json"), "utf8")).models; } catch (e) { if (e.code !== "ENOENT") throw e; }
    more = more.filter((m) => !models.some((o) => o[0] === m[0] && o[3] === m[3]));
    models = more.concat(models.filter((o) => !more.some((m) => m[0] === o[0])));
  }
  // read again before every change, so a second window's marks are not lost; a broken file stops it instead of being replaced
  function read() {
    let text;
    try { text = fs.readFileSync(file, "utf8"); } catch (e) { if (e.code === "ENOENT") return {}; throw e; }
    const marks = JSON.parse(text).marks;
    if (!marks || typeof marks !== "object" || Array.isArray(marks)) throw new Error(`${file} is not a list of marks`);
    return marks;
  }
  function write(marks) {
    const sorted = Object.fromEntries(Object.entries(marks).sort((a, b) => (a[0].toLowerCase() < b[0].toLowerCase() ? -1 : 1)));
    fs.writeFileSync(file + ".new", JSON.stringify({ marks: sorted }, null, 1) + "\n");
    fs.renameSync(file + ".new", file);
  }
  function listed() {
    try { return new Set(hiddenNames(fs.readFileSync(path.join(dir, HIDDEN_FILE), "utf8"))); } catch (e) { if (e.code === "ENOENT") return new Set(); throw e; }
  }
  const state = (m, marks = read()) => (listed().has(m[0].toLowerCase()) ? "hide" : Object.hasOwn(marks, m[0]) ? marks[m[0]] : stock(m));
  return {
    file, read, state,
    unchecked: () => { const marks = read(); return models.filter((m) => state(m, marks) === "new"); },
    // the models a typed name means: the one with that name, else every one that has the words in it
    find(typed) {
      const t = typed.trim().toLowerCase();
      if (!t) return [];
      const exact = models.filter((m) => m[0].toLowerCase() === t);
      if (exact.length) return exact;
      const words = t.split(/[\s_-]+/).filter(Boolean);
      return words.length ? models.filter((m) => words.every((w) => m[0].toLowerCase().includes(w))) : [];
    },
    // marks a model and the others that are the same file; returns their names
    mark(m, word) {
      if (!WORDS.includes(word)) throw new Error(`${word}: not one of ${WORDS.join(", ")}`);
      if (word !== "hide" && listed().has(m[0].toLowerCase())) throw new Error(`${m[0]} is in ${HIDDEN_FILE}. Take its line out of that file to show it.`);
      if (stock(m) === "none" && (word === "show" || word === "cover")) throw new Error(`${m[0]} has no picture on the site to show. docs/GOLDMINE.txt, section 6, says how to make one.`);
      const marks = read(), all = models.filter((o) => o === m || (m[3] && o[3] === m[3]));
      for (const o of all) { if (stock(o) === word) delete marks[o[0]]; else marks[o[0]] = word; }
      write(marks);
      return all.map((o) => o[0]);
    },
  };
}

function list(g) {
  const marks = Object.entries(g.read());
  if (!marks.length) return "Nothing is marked on this server.";
  return marks.map(([k, v]) => `  ${k}: ${SAYS[v] || v}`).join("\n");
}

function fresh(g) {
  const l = g.unchecked();
  return l.length ? l.map((m) => "  " + m[0]).join("\n") + "\nLook at them on the page: they stand first. Then type a name here: 4 shows it, 1 hides it." : "No new models are waiting.";
}

async function ask(g) {
  const rl = readline.createInterface({ input: process.stdin, output: process.stdout }), lines = rl[Symbol.asyncIterator]();
  const q = async (text) => { process.stdout.write(text); const l = await lines.next(); return l.done ? null : l.value.trim(); };
  console.log("\nMODEL GOLDMINE: hide a model on the site\n\nType the name under the model's picture. \"new\" lists new models nobody has checked, \"list\" what is marked; Enter alone ends.");
  if (g.unchecked().length) console.log(`\n${g.unchecked().length} new, not checked yet:\n${fresh(g)}`);
  for (;;) {
    const typed = await q("\nModel: ");
    if (!typed) break;
    if (typed.toLowerCase() === "new") { console.log(fresh(g)); continue; }
    if (typed.toLowerCase() === "list") { console.log(list(g)); continue; }
    let hits = g.find(typed);
    if (!hits.length) { console.log("No model has that name. Part of the name is enough."); continue; }
    if (hits.length > 1) {
      if (hits.length > 40) { console.log(`${hits.length} models have that in their name. Type more of it.`); continue; }
      hits.forEach((m, i) => console.log(`  ${i + 1}  ${m[0]} (${SAYS[g.state(m)]})`));
      const n = await q("Which number? \"all\" takes every one, Enter none: ");
      if (!n) continue;
      if (n.toLowerCase() !== "all") {
        const m = /^\d+$/.test(n) && hits[Number(n) - 1];
        if (!m) { console.log("That is not one of the numbers. Nothing was changed."); continue; }
        hits = [m];
      }
    } else console.log(`${hits[0][0]} is ${SAYS[g.state(hits[0])]}.`);
    const c = await q("  1  hide it from the page\n  2  grey, with no picture\n  3  grey, with a \"Show it\" button\n  4  show it\nWhat should it be? Enter takes 1: ");
    if (c === null) break;
    const word = { "": "hide", 1: "hide", 2: "none", 3: "cover", 4: "show" }[c];
    if (!word) { console.log("That is not one of the numbers. Nothing was changed."); continue; }
    for (const m of hits) {
      try { console.log(`${g.mark(m, word).join(", ")}: now ${SAYS[word]}.`); }
      catch (e) { if (e.code) throw e; console.log(e.message); }
    }
  }
  rl.close();
}

async function main(argv) {
  const option = (name) => { const at = argv.indexOf(name); return at >= 0 ? argv.splice(at, 2)[1] : null; };
  let site = option("--site"), data = option("--data");
  const home = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
  site ??= [path.join(home, "..", "site"), "/var/www/havoc9.org"].find((d) => fs.existsSync(path.join(d, "goldmine", "models.json")));
  if (!site || !fs.existsSync(path.join(site, "goldmine", "models.json"))) throw new Error("The site's goldmine folder is not here. Name the site's folder with --site.");
  data ??= [path.join(home, "..", "data", "h9web"), "/var/lib/h9web"].find((d) => fs.existsSync(d)) ?? null;
  const g = openGoldmine(site, data);
  if (!argv.length) return ask(g);
  if (argv.length === 1 && argv[0] === "list") return console.log(list(g));
  if (argv.length === 1 && argv[0] === "new") return console.log(fresh(g));
  const word = argv.pop();
  if (!WORDS.includes(word) || !argv.length) throw new Error("usage: goldmine.js [--site DIR] [--data DIR] [list | new | <model> [<model> ...] hide|none|cover|show]");
  const found = argv.map((n) => { const h = g.find(n).filter((m) => m[0].toLowerCase() === n.trim().toLowerCase()); if (!h.length) throw new Error(`${n}: no such model. Nothing was changed.`); return h[0]; });
  for (const m of found) console.log(`${g.mark(m, word).join(", ")}: now ${SAYS[word]}.`);
}

if (process.argv[1] && fs.realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main(process.argv.slice(2)).catch((e) => {
    console.error(e.code === "EACCES" || e.code === "EPERM" ? "The site's files may only be changed by an administrator. Close this, right-click it and choose Run as administrator (Linux: sudo)." : e.message);
    process.exitCode = 1;
  });
}
