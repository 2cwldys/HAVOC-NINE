#!/usr/bin/env node
// goldmine: cover or hide a model of the Model Goldmine (/goldmine/) on the running site, at once and without a deploy.
// Run it and answer its questions: the desktop's Hide-Goldmine-Model (Windows, Run as administrator), or
//
//   sudo node /opt/h9web/bin/goldmine.js                         it asks
//   sudo node /opt/h9web/bin/goldmine.js Maya hide               without questions: hide, none, cover, show
//   sudo node /opt/h9web/bin/goldmine.js list                    what this server has marked
//     --site DIR   the site's folder, when it is not the one of vps/ (C:\havoc9\site, /var/www/havoc9.org)
//
// The marks are in <site>/goldmine/goldmine-marks.json, { "marks": { "<model>": "hide" } }. The page reads them on top of its own
// list; the setup scripts and deliveries leave the file alone, so a mark outlives an update. docs/GOLDMINE.txt is the guide.

import fs from "node:fs";
import path from "node:path";
import readline from "node:readline";
import { fileURLToPath } from "node:url";

export const MARKS_FILE = "goldmine-marks.json";
const WORDS = ["show", "cover", "none", "hide"]; // a word's place is its number in models.json
const SAYS = { show: "shown", cover: "grey, with a \"Show it\" button", none: "grey, with no picture", hide: "hidden from the page" };

export function openGoldmine(site) {
  const dir = path.join(site, "goldmine"), file = path.join(dir, MARKS_FILE);
  const models = JSON.parse(fs.readFileSync(path.join(dir, "models.json"), "utf8")).models;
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
  const state = (m, marks = read()) => (Object.hasOwn(marks, m[0]) ? marks[m[0]] : WORDS[m[5]]);
  return {
    file, read, state,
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
      if (WORDS[m[5]] === "none" && (word === "show" || word === "cover")) throw new Error(`${m[0]} has no picture on the site to show. docs/GOLDMINE.txt, section 4, says how to make one.`);
      const marks = read(), all = models.filter((o) => o === m || (m[3] && o[3] === m[3]));
      for (const o of all) { if (WORDS[o[5]] === word) delete marks[o[0]]; else marks[o[0]] = word; }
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

async function ask(g) {
  const rl = readline.createInterface({ input: process.stdin, output: process.stdout }), lines = rl[Symbol.asyncIterator]();
  const q = async (text) => { process.stdout.write(text); const l = await lines.next(); return l.done ? null : l.value.trim(); };
  console.log("\nMODEL GOLDMINE: hide a model on the site\n\nType the name under the model's picture. \"list\" shows what is marked; Enter alone ends.");
  for (;;) {
    const typed = await q("\nModel: ");
    if (!typed) break;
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
  const at = argv.indexOf("--site");
  let site = at >= 0 ? argv.splice(at, 2)[1] : null;
  const home = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
  site ??= [path.join(home, "..", "site"), "/var/www/havoc9.org"].find((d) => fs.existsSync(path.join(d, "goldmine", "models.json")));
  if (!site || !fs.existsSync(path.join(site, "goldmine", "models.json"))) throw new Error("The site's goldmine folder is not here. Name the site's folder with --site.");
  const g = openGoldmine(site);
  if (!argv.length) return ask(g);
  if (argv.length === 1 && argv[0] === "list") return console.log(list(g));
  const word = argv.pop();
  if (!WORDS.includes(word) || !argv.length) throw new Error("usage: goldmine.js [--site DIR] [list | <model> [<model> ...] hide|none|cover|show]");
  const found = argv.map((n) => { const h = g.find(n).filter((m) => m[0].toLowerCase() === n.trim().toLowerCase()); if (!h.length) throw new Error(`${n}: no such model. Nothing was changed.`); return h[0]; });
  for (const m of found) console.log(`${g.mark(m, word).join(", ")}: now ${SAYS[word]}.`);
}

if (process.argv[1] && fs.realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main(process.argv.slice(2)).catch((e) => {
    console.error(e.code === "EACCES" || e.code === "EPERM" ? "The site's files may only be changed by an administrator. Close this, right-click it and choose Run as administrator (Linux: sudo)." : e.message);
    process.exitCode = 1;
  });
}
