// The marks a server has set on models of the Model Goldmine: one place for the desktop's script (bin/goldmine.js) and for the page's
// admin buttons (POST /api/mods/goldmine/mark). Two files in the site's goldmine folder, which the page reads on top of its own list:
//   goldmine-marks.json   { "marks": { "<model>": "hide" | "none" | "cover" | "show" } }
//   goldmine-hidden.txt   models that are hidden whatever their mark, one name a line, also kept by hand; # begins a note
// Both are written in place and not through a second file: h9web may change these two files and nothing else in the site's folder, and a new
// file would not have that permission (vps/windows/setup.ps1, vps/linux/setup.sh). docs/GOLDMINE.txt is the guide.

import fs from "node:fs";
import path from "node:path";

export const MARKS_FILE = "goldmine-marks.json", HIDDEN_FILE = "goldmine-hidden.txt";
export const WORDS = ["show", "cover", "none", "hide"]; // a word's place is its number in models.json
const lineName = (l) => l.replace(/^\uFEFF/, "").trim().toLowerCase();
const stock = (m) => (m[5] === 3 ? "new" : WORDS[m[5]]); // what a model is without a mark

/** The names in a goldmine-hidden.txt, in lower case. */
export const hiddenNames = (text) => String(text ?? "").split(/\r?\n/).map(lineName).filter((l) => l && !l.startsWith("#"));

/** dir: the site's goldmine folder. more: models that came into the archive since, as rows of models.json. */
export function openMarks(dir, more = []) {
  const file = path.join(dir, MARKS_FILE), list = path.join(dir, HIDDEN_FILE);
  const own = JSON.parse(fs.readFileSync(path.join(dir, "models.json"), "utf8")).models;
  // the new ones stand before, or in place of, the site's own
  more = more.filter((m) => !own.some((o) => o[0] === m[0] && o[3] === m[3]));
  const models = more.concat(own.filter((o) => !more.some((m) => m[0] === o[0])));

  const text = (f) => { try { return fs.readFileSync(f, "utf8"); } catch (e) { if (e.code === "ENOENT") return null; throw e; } };
  // read again before every change, so a second window's marks are not lost; a broken file stops it instead of being replaced
  function read() {
    const t = text(file);
    if (t === null) return {};
    const marks = JSON.parse(t).marks;
    if (!marks || typeof marks !== "object" || Array.isArray(marks)) throw new Error(`${file} is not a list of marks`);
    return marks;
  }
  const write = (marks) => fs.writeFileSync(file, JSON.stringify({ marks: Object.fromEntries(Object.entries(marks).sort((a, b) => (a[0].toLowerCase() < b[0].toLowerCase() ? -1 : 1))) }, null, 1) + "\n");
  const listed = () => new Set(hiddenNames(text(list)));
  const same = (m) => models.filter((o) => o === m || (m[3] && o[3] === m[3])); // the model and the others that are the same file
  const marked = (m, marks) => (Object.hasOwn(marks, m[0]) ? marks[m[0]] : stock(m));
  function set(m, word) {
    if (stock(m) === "none" && (word === "show" || word === "cover")) throw new Error(`${m[0]} has no picture on the site to show. docs/GOLDMINE.txt, section 6, says how to make one.`);
    const marks = read();
    for (const o of same(m)) { if (stock(o) === word) delete marks[o[0]]; else marks[o[0]] = word; }
    write(marks);
    return same(m).map((o) => o[0]);
  }
  function enlist(m) {
    const have = listed(), names = same(m).map((o) => o[0]).filter((n) => !have.has(n.toLowerCase())), t = text(list) ?? "";
    if (names.length) fs.writeFileSync(list, t + (t && !t.endsWith("\n") ? "\n" : "") + names.join("\n") + "\n");
  }

  return {
    file, read, models,
    state: (m, marks = read()) => (listed().has(m[0].toLowerCase()) ? "hide" : marked(m, marks)),
    /** Marks a model and the others that are the same file; returns their names. */
    mark(m, word) {
      if (!WORDS.includes(word)) throw new Error(`${word}: not one of ${WORDS.join(", ")}`);
      if (word !== "hide" && listed().has(m[0].toLowerCase())) throw new Error(`${m[0]} is in ${HIDDEN_FILE}. Take its line out of that file to show it.`);
      return set(m, word);
    },
    /** Hidden or not, by the list: what else the model is marked as stays. */
    hide(m, on) {
      if (on) return enlist(m);
      const names = new Set(same(m).map((o) => o[0].toLowerCase())), t = text(list), marks = read();
      if (t !== null && hiddenNames(t).some((n) => names.has(n))) fs.writeFileSync(list, t.split("\n").filter((l) => !names.has(lineName(l))).join("\n"));
      const was = same(m).filter((o) => marks[o[0]] === "hide");
      if (was.length) { for (const o of was) delete marks[o[0]]; write(marks); }
    },
    /** Grey with "Show it", or shown. A model that is hidden stays hidden. */
    nsfw(m, on) {
      if (marked(m, read()) === "hide") enlist(m);
      set(m, on && stock(m) === "none" ? "none" : on ? "cover" : "show");
    },
    /** What the page needs to know after a change: [{ name, hidden, cover }], cover as in models.json. */
    now(m) {
      const marks = read(), l = listed();
      return same(m).map((o) => { const w = marked(o, marks), base = w === "hide" ? stock(o) : w; return { name: o[0], hidden: w === "hide" || l.has(o[0].toLowerCase()), cover: base === "new" ? 3 : WORDS.indexOf(base) }; });
    },
  };
}
