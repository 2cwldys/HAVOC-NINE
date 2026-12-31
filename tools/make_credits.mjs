// Writes the website's Credits page from creds_attribution.txt, so that the page has all of it: the rows between the two marks in
// havoc9.org/credits/index.html, and the copy of the text beside it. Run it after a change to creds_attribution.txt:
//   node tools/make_credits.mjs            writes both
//   node tools/make_credits.mjs --check    changes nothing; says so and ends with 1 when the page is behind (h9web/test/credits.test.js)
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), ".."), page = path.join(root, "havoc9.org/credits/index.html"), copy = path.join(root, "havoc9.org/credits/creds_attribution.txt");
const read = (f) => fs.readFileSync(f, "utf8").replace(/\r\n/g, "\n");
const html = (s) => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
const links = (s) => html(s).replace(/(?:https?:\/\/)?((?:github\.com|freesound\.org|sketchfab\.com|skfb\.ly|pouet\.net|creativecommons\.org|radiofreezion\.net|opengameart\.org)(?:\/[^\s,;)]*)?)/g, (_, a) => `<a href="https://${a}" target="_blank" rel="noopener">${a}</a>`);

/** The text's sections: [{ title, entries: [{ role, who, facts: [[key, text]] }] }]. */
export function parse(text) {
  const parts = text.split(/\n-{80}\n (\d+)\. (.+)\n-{80}\n/), out = [];
  for (let i = 1; i < parts.length; i += 3) {
    const s = { title: parts[i + 1].trim(), entries: [] };
    let e = null, last = "";
    for (const line of parts[i + 2].split(/\n={80}/)[0].split("\n")) {
      const t = line.trim(), deep = line.length - line.trimStart().length;
      if (!t) { last = ""; continue; }
      if (deep === 2) {
        if (last === "role") e.role += " " + t;
        else s.entries.push((e = { role: t, who: "", facts: [] }));
        last = "role";
      } else if (!e) throw new Error("creds_attribution.txt, " + s.title + ": \"" + t + "\" belongs to nothing");
      else if (deep === 6 && /^[A-Z][a-z]+ {2,}\S/.test(t)) { const m = /^(\w+) +(.*)$/.exec(t); e.facts.push([m[1], m[2]]); last = "fact"; }
      else if (deep >= 16 && e.facts.length) e.facts.at(-1)[1] += " " + t;
      else { e.who += (e.who ? " " : "") + t; last = "who"; }
    }
    if (!s.entries.length || s.entries.some((x) => !x.who)) throw new Error("creds_attribution.txt, " + s.title + ": an entry without a name");
    out.push(s);
  }
  if (!out.length) throw new Error("creds_attribution.txt has no sections");
  return out;
}

const name = (t) => t[0] + t.slice(1).toLowerCase().replace(/\bmaster sword\b/g, "Master Sword").replace(/\bhavoc 9\b/g, "HAVOC 9");
export function rows(sections) {
  return sections.map((s) => `      <h2 class="credits-part">${html(name(s.title))}</h2>\n      <div class="credits-list">\n` + s.entries.map((e) =>
    `        <div class="credit-row">\n          <span class="credit-role">${html(e.role)}</span>\n          <span class="credit-who">${links(e.who)}` +
    (e.facts.length ? `\n            <span class="credit-more">${e.facts.map(([k, v]) => `<span>${html(k)}: ${links(v)}</span>`).join("")}</span>` : "") + "</span>\n        </div>\n").join("") + "      </div>\n").join("");
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const text = read(path.join(root, "creds_attribution.txt")), was = read(page), marks = /(<!-- credits: made by tools\/make_credits\.mjs -->\n)[\s\S]*?(      <!-- \/credits -->)/;
  if (!marks.test(was)) throw new Error("havoc9.org/credits/index.html has lost its two marks");
  const now = was.replace(marks, (_, a, b) => a + rows(parse(text)) + b), good = now === was && fs.existsSync(copy) && read(copy) === text;
  if (process.argv.includes("--check")) { console.log(good ? "The Credits page is up to date." : "The Credits page is behind: run node tools/make_credits.mjs"); process.exit(good ? 0 : 1); }
  fs.writeFileSync(page, now.replace(/\n/g, "\r\n"));
  fs.writeFileSync(copy, text);
  console.log("Credits: " + parse(text).reduce((n, s) => n + s.entries.length, 0) + " entries.");
}
