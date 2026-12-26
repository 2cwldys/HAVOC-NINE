#!/usr/bin/env node
/*
cover.mjs -- marks a model of the Model Goldmine (havoc9.org/goldmine/) as NSFW, or takes the mark off. docs/GOLDMINE.txt is the guide.

    node tools/goldmine/cover.mjs <model> cover    grey until the visitor presses "Show it"
    node tools/goldmine/cover.mjs <model> none     grey, and its pictures are deleted
    node tools/goldmine/cover.mjs <model> hide     off the page, and its pictures are deleted
    node tools/goldmine/cover.mjs <model> show     no cover
    node tools/goldmine/cover.mjs                  what is marked now

<model> is the name under the picture; capitals do not matter; several may be given, the word comes last. Changes covered.json (the marks)
and havoc9.org/goldmine/ (the page's list and pictures), so it does not need the archive. Only a model whose pictures were deleted needs
them drawn again before it can be shown.
*/
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const MARKS = process.env.GOLDMINE_MARKS || path.join(HERE, "covered.json"), SITE = process.env.GOLDMINE_SITE || path.join(HERE, "..", "..", "havoc9.org", "goldmine");
const WORDS = ["cover", "none", "hide", "show"], LIST = path.join(SITE, "models.json");
const args = process.argv.slice(2), word = args.pop();
const marks = JSON.parse(fs.readFileSync(MARKS, "utf8")).models;
const fail = (s) => { console.error(s); process.exit(1); };

if (word === undefined) {
  for (const w of WORDS.slice(0, 3)) console.log(`${w}: ${Object.keys(marks).filter((k) => marks[k] === w).join(", ") || "none"}`);
  process.exit(0);
}
if (!WORDS.includes(word) || !args.length) fail("usage: node tools/goldmine/cover.mjs <model> [<model> ...] cover|none|hide|show");

const data = JSON.parse(fs.readFileSync(LIST, "utf8")), folder = (m) => path.posix.basename(m[1]);
const same = (a, b) => a.toLowerCase() === b.toLowerCase();
const say = [], redraw = [], gone = new Set();
for (const name of args) {
  const hits = data.models.filter((m) => same(folder(m), name) || same(m[0], name)), marked = Object.keys(marks).find((k) => same(k, name));
  if (!hits.length && !marked) fail(`${name}: no such model. Nothing was changed.`);
  // the same file can be there under several names, with one picture between them: they are marked together
  const files = new Set(hits.map((m) => m[3]).filter(Boolean)), drawn = [...files].some((p) => fs.existsSync(path.join(SITE, "pics", p + ".webp")) && !gone.has(p)), all = data.models.filter((m) => hits.includes(m) || files.has(m[3]));
  const names = [...new Set([...all.map(folder), ...(marked ? [marked] : [])])];
  const undrawn = !drawn && (!hits.length || hits.some((m) => m[5] === 2));
  for (const n of names) { for (const k of Object.keys(marks)) if (same(k, n)) delete marks[k]; if (word !== "show") marks[n] = word; }
  if (undrawn && (word === "show" || word === "cover")) { redraw.push(name); continue; }
  for (const m of all) {
    if (word === "none" || word === "hide") { if (m[3]) gone.add(m[3]); }
    m[5] = { show: 0, cover: 1, none: 2, hide: 3 }[word];
  }
  if (!hits.length && word === "none") { redraw.push(name); continue; }
  say.push(`${names.join(", ")}: ${word}`);
}
const order = Object.entries(marks).sort((a, b) => WORDS.indexOf(a[1]) - WORDS.indexOf(b[1]) || (a[0].toLowerCase() < b[0].toLowerCase() ? -1 : 1));
fs.writeFileSync(MARKS, `{\n  "models": {\n${order.map(([k, v]) => `    ${JSON.stringify(k)}: "${v}"`).join(",\n")}\n  }\n}\n`);
const rows = data.models.filter((m) => m[5] !== 3);
fs.writeFileSync(LIST, `{"repo":${JSON.stringify(data.repo)},"commit":"${data.commit}","angles":${data.angles},"models":[\n${rows.map((m) => JSON.stringify(m)).join(",\n")}\n]}\n`);
for (const p of gone) if (/^[0-9a-f]+$/.test(p) && !rows.some((m) => m[3] === p && m[5] < 2)) for (const e of [".webp", "_s.webp"]) fs.rmSync(path.join(SITE, "pics", p + e), { force: true });
for (const s of say) console.log(s);
if (redraw.length) console.log(`Marked, but the page needs the pictures made again first (docs/GOLDMINE.txt, section 4): ${redraw.join(", ")}`);
console.log("The site changes when the pages are deployed.");
