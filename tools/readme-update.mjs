// readme-update.mjs -- the "Latest update" part of README.md, made from the patch notes of the version this tree is.
//
//   node tools/readme-update.mjs            writes it
//   node tools/readme-update.mjs --check    changes nothing; says so and ends with 1 when it is behind
//
// The version is the patch with its letter (H9XASH/ts/h9_patch.txt), else the build (h9_release.txt); its notes are
// h9web/modules/forum/notes/<version>.json, which tools/player-notes.mjs writes, and that writes this part as well.
// tools/release-check.mjs asks for it: for pull requests (.github/workflows/preset-hash.yml), and before a deploy.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const MARKS = /(<!-- latest update: made by tools\/readme-update\.mjs -->\n)[\s\S]*?(<!-- \/latest update -->)/;
const read = (f) => { try { return fs.readFileSync(f, "utf8").replace(/\r\n/g, "\n"); } catch { return null; } };

/** The version this tree is: 1.75c, or 1.75 without a patch of it. "" when it does not say. */
export function version(root) {
  const word = (f) => (read(path.join(root, "H9XASH", "ts", f)) || "").trim().split(/\s+/)[0];
  const build = word("h9_release.txt"), patch = word("h9_patch.txt");
  return build && patch.startsWith(build) && /^[a-z]?$/.test(patch.slice(build.length)) ? patch : build;
}

export function part(notes) {
  const sections = notes.body.trim().split(/\n\n(?=\*\*)/), top = /^\*\*New\*\*\n/.test(sections[0]) ? sections.shift().replace(/^.*\n/, "") + "\n\n" : "";
  return "## Latest update: " + notes.version + "\n\n" + (notes.title ? "**" + notes.title + "**\n\n" : "") + top
    + (sections.length ? "<details>\n<summary>" + (top ? "Everything else" : "Everything") + " in " + notes.version + "</summary>\n\n" + sections.map((s) => s.replace("\n", "\n\n")).join("\n\n") + "\n\n</details>\n\n" : "")
    + "All patch notes: [havoc9.org/patchnotes](https://havoc9.org/patchnotes/)\n\n";
}

/** What is wrong with the README, "" when nothing is. write: put it right. */
export function readme(root, write = false) {
  const v = version(root), file = path.join(root, "README.md"), was = read(file), notes = read(path.join(root, "h9web", "modules", "forum", "notes", v + ".json"));
  if (was === null) return "there is no README.md";
  if (!MARKS.test(was)) return "README.md has lost the two marks of its Latest update part";
  if (notes === null) return "there are no patch notes for " + v + " (node tools/player-notes.mjs), so README.md cannot tell of it";
  const now = was.replace(MARKS, (_, a, b) => a + part(JSON.parse(notes)) + b);
  if (now === was) return "";
  if (!write) return "README.md does not tell of " + v + " as its patch notes do (node tools/readme-update.mjs)";
  fs.writeFileSync(file, fs.readFileSync(file, "latin1").includes("\r\n") ? now.replace(/\n/g, "\r\n") : now);
  return "";
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), ".."), wrong = readme(root, !process.argv.includes("--check"));
  console.log(wrong || "README.md tells of " + version(root) + ".");
  process.exit(wrong ? 1 : 0);
}
