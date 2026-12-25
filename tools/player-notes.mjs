#!/usr/bin/env node
/*
player-notes.mjs -- the patch notes of a version in words for players, written from its commits (docs\RELEASE_NOTES.txt, section 3).

    node tools/player-notes.mjs                    the commits not covered yet, for the version being worked on
    node tools/player-notes.mjs --version 1.75     that version
    node tools/player-notes.mjs --version 1.75a    a patch of it with a letter (tools/patch-letter.mjs; the one H9XASH/ts/h9_patch.txt names
                                                   is taken by itself)
    node tools/player-notes.mjs --check            only say which commits are not covered yet (exit 1 when there are any)
    node tools/player-notes.mjs --write            only write the notes file again, after the lines were edited by hand
    node tools/player-notes.mjs --batches 1        at most this many batches in this run
    node tools/player-notes.mjs --model sonnet     the model that writes

The commits of a version are those since the version before it was first released (the commit that put its number into
src/include/h9_release.inc) that no other version's notes cover: what 1.75 already told is not told again in 1.75a or 1.76. They go in batches to the Claude program of this PC, which gets the text of the commits and no tools. Each
commit must come back either under a line of the notes or as "internal" (nothing a player notices), so none is lost unseen.

    tools/player-notes/<version>.json             the lines, and which commits each stands for. Lines may be edited here by hand
    h9web/modules/forum/notes/<version>.json      what the site shows, made from it; goes to the server with the site's code
    README.md                                     its Latest update, when it is the version of this tree (tools/readme-update.mjs)

A commit is known by its subject and its author's date, so a rebase does not make it new. "Release-Note: skip" in a commit marks it
internal; "Release-Note: <text>" is given to the writer as what to say.
*/
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import crypto from "node:crypto";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { readme, version as current } from "./readme-update.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const VERSION_FILE = "src/include/h9_release.inc";
const VERSION_RE = /^\d{1,3}(\.\d{1,3}){1,2}$/;
const PATCH_RE = /^\d{1,3}(\.\d{1,3}){1,2}[a-z]?$/; // 1.75, or 1.75a
const LETTER_FILE = "H9XASH/ts/h9_patch.txt";
const baseOf = (v) => v.replace(/[a-z]$/, "");
export const SECTIONS = ["New", "Strategy", "Roleplay and Adventure", "Weapons and combat", "Bots", "Maps", "Menus and screen", "Graphics and sound", "Fixes", "Servers and hosting", "Website"];
const MAX_BODY = 40000, MAX_LINE = 240;
const BATCH_COMMITS = 70, BATCH_CHARS = 60000, COMMIT_CHARS = 700;

const argv = process.argv.slice(2);
const flag = (n) => argv.includes("--" + n);
const opt = (n, d) => { const i = argv.indexOf("--" + n); return i >= 0 && argv[i + 1] ? argv[i + 1] : d; };
const say = (s) => console.log(s);

function git(args) {
  const r = spawnSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 512 * 1024 * 1024, windowsHide: true });
  if (r.status !== 0) throw new Error("git " + args[0] + ": " + (r.stderr || "").trim());
  return r.stdout;
}
const compare = (a, b) => {
  const x = a.split(".").map(Number), y = b.split(".").map(Number);
  for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0);
  return 0;
};

/** The first commit that carried each version, oldest first: [{ version, sha }]. */
function releases() {
  const out = [];
  for (const sha of git(["log", "--reverse", "--first-parent", "--format=%H", "--", VERSION_FILE]).split("\n").filter(Boolean)) {
    const r = spawnSync("git", ["show", sha + ":" + VERSION_FILE], { cwd: ROOT, encoding: "utf8", windowsHide: true });
    const v = (/H9_RELEASE\s+"([^"]+)"/.exec(r.stdout || "") || [])[1];
    if (v && VERSION_RE.test(v) && !out.some((x) => x.version === v)) out.push({ version: v, sha });
  }
  return out;
}

export const idOf = (subject, date) => crypto.createHash("sha256").update(subject + "\0" + date).digest("hex").slice(0, 10);

function commits(from, to) {
  return git(["log", "--reverse", "--no-merges", "--format=%s%x1f%aI%x1f%b%x1e", from + ".." + to]).split("\x1e").map((x) => x.trim()).filter(Boolean).map((x) => {
    const [subject, date, body = ""] = x.split("\x1f");
    const said = [...body.matchAll(/^Release-Note:\s*(.+)$/gim)].map((m) => m[1].trim());
    const text = body.split("\n").filter((l) => !/^(Co-Authored-By|Signed-off-by|Release-Note|Patch-Notes):/i.test(l.trim())).join(" ").replace(/\s+/g, " ").trim();
    return { id: idOf(subject, date), subject, text: text.slice(0, COMMIT_CHARS), said: said.filter((s) => s !== "skip"), skip: said.includes("skip") };
  });
}

/** The Claude program: on the PATH, or the newest that came with the editor's extension. */
function claude() {
  const names = process.platform === "win32" ? ["claude.exe"] : ["claude"];
  for (const d of (process.env.PATH || "").split(path.delimiter)) for (const n of names) if (d && fs.existsSync(path.join(d, n))) return path.join(d, n);
  const ext = path.join(os.homedir(), ".vscode", "extensions");
  const number = (n) => (/claude-code-([\d.]+)/.exec(n) || [])[1] || "0";
  const found = (fs.existsSync(ext) ? fs.readdirSync(ext) : []).filter((n) => n.startsWith("anthropic.claude-code-")).sort((a, b) => compare(number(b), number(a)))
    .map((n) => path.join(ext, n, "resources", "native-binary", names[0])).find((p) => fs.existsSync(p));
  if (!found) throw new Error("the Claude program was not found (on the PATH, or with the editor's extension)");
  return found;
}

const RULES = `You write the patch notes of HAVOC 9, a multiplayer shooter (a modern remake of The Specialists, with Strategy, Roleplay, Adventure, Mech Warrior and classic deathmatch modes), for ordinary players.
You get the notes so far and the next commits of the developers, oldest first. Answer with what the notes need.

Every commit id goes in exactly one place:
- "add": a new line that stands for one or more commits;
- "extend": an existing line (its id) that already says it, or that you reword so that it does ("text" is the whole new line, or empty to keep it);
- "internal": nothing a player, or someone who runs a server, would notice (documents, tests, build tools, hashes, refactors, installed builds of a change told elsewhere, art in progress).

How to write:
- One plain sentence a line, at most 200 characters. Say what is different for the player, not how it was done. No file names, function names, item numbers, engine terms, people's names or commit words.
- Everything is since the last release. A fix or a refinement of something that is itself new in these notes is not a line of its own: put it under that thing's line with "extend". "Fixes" is only for faults players had in the released version.
- Gather commits about the same thing in one line, but do not swallow a separate change a player would notice.
- Only say what the commits say. No praise, no promises, no guesses. If a thing is off unless a server switches it on, say so ("Servers can now ..."). If a commit says a feature is not switched on or not in the game yet, it is internal.
- Never describe a security weakness, a way to cheat or crash a server, a server's address or path, or a password. Such a fix is internal.
- Do not use the characters * _ \` [ ] < > \\ in the text.
Sections: ${SECTIONS.join("; ")}. "New" is only for the few biggest additions. Strategy mode is wholly new: its features go under "Strategy", and none of its repairs is a fix.`;

const SCHEMA = {
  type: "object", additionalProperties: false, required: ["add", "extend", "internal"], properties: {
    add: { type: "array", items: { type: "object", additionalProperties: false, required: ["section", "text", "commits"], properties: { section: { type: "string", enum: SECTIONS }, text: { type: "string" }, commits: { type: "array", items: { type: "string" } } } } },
    extend: { type: "array", items: { type: "object", additionalProperties: false, required: ["line", "text", "commits"], properties: { line: { type: "integer" }, text: { type: "string" }, commits: { type: "array", items: { type: "string" } } } } },
    internal: { type: "array", items: { type: "string" } },
  },
};

function ask(program, model, prompt) {
  const cwd = fs.mkdtempSync(path.join(os.tmpdir(), "h9notes-"));
  try {
    const r = spawnSync(program, ["-p", "--model", model, "--tools", "", "--safe-mode", "--strict-mcp-config", "--no-session-persistence", "--output-format", "json", "--system-prompt", RULES, "--json-schema", JSON.stringify(SCHEMA)],
      { cwd, input: prompt, encoding: "utf8", windowsHide: true, timeout: 15 * 60000, maxBuffer: 64 * 1024 * 1024 });
    let out = null;
    try { out = JSON.parse(r.stdout); } catch (e) { /* said below */ }
    if (r.status !== 0 || !out || out.is_error) throw new Error("no answer: " + String((out && out.result) || r.stderr || r.stdout || r.error || "").trim().slice(0, 300));
    return out.structured_output || JSON.parse(String(out.result).replace(/^```(json)?|```$/gm, ""));
  } finally {
    fs.rmSync(cwd, { recursive: true, force: true });
  }
}

const badText = (s) => typeof s !== "string" || !s.trim() || s.length > MAX_LINE || /[*_`[\]<>\\\n]/.test(s) || /[A-Za-z]:\/|\b\d{1,3}(\.\d{1,3}){3}\b|https?:/.test(s);

/** Puts an answer into the notes. Returns the ids of the batch it left uncovered; what does not fit the rules is not taken. */
export function take(notes, batch, answer) {
  const open = new Set(batch.map((c) => c.id));
  const cover = (ids, to) => { let n = 0; for (const id of ids || []) if (open.delete(id)) { notes.commits[id] = to; n++; } return n; };
  for (const a of answer.add || []) {
    if (!SECTIONS.includes(a.section) || badText(a.text) || !(a.commits || []).some((id) => open.has(id))) continue;
    const id = notes.lines.reduce((m, l) => Math.max(m, l.id), 0) + 1;
    notes.lines.push({ id, section: a.section, text: a.text.trim() });
    cover(a.commits, id);
  }
  for (const e of answer.extend || []) {
    const line = notes.lines.find((l) => l.id === e.line);
    if (!line || (e.text && badText(e.text)) || !cover(e.commits, line.id)) continue;
    if (e.text && !line.fixed) line.text = e.text.trim(); // "fixed": true on a line keeps the words a person gave it
  }
  cover(answer.internal, 0);
  return open;
}

/** The notes as the site's page takes them. */
export function body(notes) {
  return SECTIONS.map((s) => [s, notes.lines.filter((l) => l.section === s)]).filter(([, l]) => l.length)
    .map(([s, l]) => "**" + s + "**\n" + l.map((x) => "- " + x.text).join("\n")).join("\n\n") + "\n";
}

function main() {
  const known = releases(), last = known.at(-1).version;
  const asked = opt("version", null);
  if (asked && !PATCH_RE.test(asked)) throw new Error("--version: a number such as 1.75, or 1.75a");
  // the version being worked on: the one after the last release, unless notes for a later one were begun
  const next = last.split(".").slice(0, 2).map((x, i) => (i ? Number(x) + 1 : x)).join(".");
  const work = (v) => path.join(ROOT, "tools", "player-notes", v + ".json");
  const released = known.at(-1).sha;
  const more = git(["rev-list", "--count", "--no-merges", released + "..HEAD"]).trim() !== "0";
  let letter = "";
  try { letter = fs.readFileSync(path.join(ROOT, LETTER_FILE), "utf8").trim().split(/\s+/)[0]; } catch (e) { /* no patch with a letter */ }
  const patch = PATCH_RE.test(letter) && letter !== last && baseOf(letter) === last ? letter : "";
  const version = asked || patch || (more && !fs.existsSync(work(last)) ? next : last), base = baseOf(version);
  const before = known.filter((r) => compare(r.version, base) < 0).at(-1);
  if (!before) throw new Error("no release before " + version + " in this history");
  const after = known.find((r) => compare(r.version, base) > 0);
  // what the notes of an older version, or of an earlier letter, cover already
  const told = new Set();
  const folder = path.dirname(work(version));
  for (const n of fs.existsSync(folder) ? fs.readdirSync(folder) : []) {
    const v = n.replace(/\.json$/, "");
    if (!n.endsWith(".json") || !PATCH_RE.test(v) || v === version || compare(baseOf(v), base) > 0 || (baseOf(v) === base && v > version)) continue;
    for (const id of Object.keys(JSON.parse(fs.readFileSync(path.join(folder, n), "utf8")).commits || {})) told.add(id);
  }
  const all = commits(before.sha, after ? after.sha + "^" : "HEAD").filter((c) => !told.has(c.id));

  const file = work(version);
  const notes = fs.existsSync(file) ? JSON.parse(fs.readFileSync(file, "utf8")) : { version, title: "", date: "", lines: [], commits: {} };
  const save = () => {
    fs.mkdirSync(path.dirname(file), { recursive: true });
    fs.writeFileSync(file, JSON.stringify(notes, null, 1) + "\n");
  };
  let todo = all.filter((c) => !Object.hasOwn(notes.commits, c.id));
  say(version + ": " + all.length + " commits since " + (version === base ? before.version : "what " + base + " told") + ", " + todo.length + " not covered yet, " + notes.lines.length + " lines");
  if (flag("check")) {
    for (const c of todo) say("  " + c.id + "  " + c.subject.slice(0, 140));
    process.exitCode = todo.length ? 1 : 0;
    return;
  }

  if (!flag("write")) {
    for (const c of todo) if (c.skip) notes.commits[c.id] = 0;
    todo = todo.filter((c) => !c.skip);
    const program = todo.length ? claude() : null, model = opt("model", "sonnet");
    let left = Number(opt("batches", "1000")), stuck = 0;
    while (todo.length && left-- > 0) {
      const batch = [];
      let size = 0;
      for (const c of todo) {
        size += c.subject.length + c.text.length + 20;
        if (batch.length && (batch.length >= BATCH_COMMITS || size > BATCH_CHARS)) break;
        batch.push(c);
      }
      const prompt = "The notes so far:\n" + (notes.lines.map((l) => l.id + " (" + l.section + ") " + l.text).join("\n") || "(none)")
        + "\n\nThe commits:\n" + batch.map((c) => c.id + " " + c.subject + (c.text ? "\n   " + c.text : "") + c.said.map((s) => "\n   Say: " + s).join("")).join("\n");
      const open = take(notes, batch, ask(program, model, prompt));
      save();
      // what an answer left out is asked again; twice nothing new is an error
      stuck = open.size === batch.length ? stuck + 1 : 0;
      if (stuck === 2) throw new Error("the answers cover none of " + open.size + " commits");
      todo = todo.filter((c) => !Object.hasOwn(notes.commits, c.id));
      say("  " + (batch.length - open.size) + " covered, " + todo.length + " to go, " + notes.lines.length + " lines, " + body(notes).length + " characters");
    }
    save();
  }

  const text = body(notes);
  if (!notes.lines.length) throw new Error("no lines yet");
  if (text.length > MAX_BODY) throw new Error("the notes have " + text.length + " characters, the page takes " + MAX_BODY + ": shorten or join lines in " + path.relative(ROOT, file) + ", then --write");
  const out = path.join(ROOT, "h9web", "modules", "forum", "notes", version + ".json");
  fs.mkdirSync(path.dirname(out), { recursive: true });
  fs.writeFileSync(out, JSON.stringify({ version, date: notes.date, title: notes.title, body: text }, null, 1) + "\n");
  say("written: " + path.relative(ROOT, out) + ", " + notes.lines.length + " lines, " + text.length + " characters" + (todo.length ? "; " + todo.length + " commits still not covered" : ""));
  if (version === current(ROOT)) say(readme(ROOT, true) || "written: README.md, its Latest update");
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    main();
  } catch (e) {
    console.error("player-notes: " + e.message);
    process.exitCode = 2;
  }
}
