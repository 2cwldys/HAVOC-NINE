// changelog.mjs -- writes the CHANGELOG.txt that ships with the client, from git: one section per build, each change with its date and commit.
//
//   node tools/changelog.mjs                         write H9XASH\CHANGELOG.txt
//   node tools/changelog.mjs --out <file>            write somewhere else (stage-h9xash.ps1 writes into the folder it stages)
//   node tools/changelog.mjs --builds <n>            how many released builds to go back (default 15)
//   node tools/changelog.mjs --check                 exit 1 when the file on disk is not what git says now
//
// A build's section holds the commits after the commit that made the build before it, up to the one that made it: a build is made by a commit that
// changes H9XASH\ts\h9_release.txt (docs\H9_RELEASE.txt), whose first word is the build. The newest build's section goes on to HEAD: a shadow patch
// ships under the same number and is part of that release. Only when the working tree's h9_release.txt already names another number (a release being
// staged before its commit) do the commits after the last build commit get a section of their own, under that number. A patch with a letter
// (1.75a, tools\patch-letter.mjs) has a section of its own above its build's: a commit that changes H9XASH\ts\h9_patch.txt makes it, as
// h9_release.txt makes a build, and the newest patch's section goes on to HEAD. When the letter before it went out again after its own commit, the
// new letter's "after <commit>" says with which one: up to there the changes stay under the letter they were handed out with. Merge commits and the commits of
// the files the game and the build rewrite are left out. Only the subject lines, dates and short hashes are written: no authors, no bodies.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const REPO = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const RELEASE = "H9XASH/ts/h9_release.txt";
const LETTER = "H9XASH/ts/h9_patch.txt";
const SKIP = [/^Game- and build-written files/i];

const args = process.argv.slice(2);
const value = (n, d) => {
  const i = args.indexOf(n);
  return i >= 0 && args[i + 1] ? args[i + 1] : d;
};
const OUT = path.resolve(value("--out", path.join(REPO, "H9XASH", "CHANGELOG.txt")));
const BUILDS = Math.max(1, Number(value("--builds", "15")) || 15);

function git(...a) {
  const r = spawnSync("git", a, { cwd: REPO, encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
  if (r.status !== 0) throw new Error("git " + a.join(" ") + ": " + (r.stderr || r.error?.message || r.status));
  return r.stdout;
}

const firstWord = (text) => (text.trim().split(/\s+/)[0] || "").trim();

// the build commits, newest first: {hash, date, build}
function releases() {
  const log = git("log", "--format=%H%x09%ad", "--date=short", "-n", String(BUILDS + 1), "--", RELEASE).trim();
  if (!log) return [];
  return log.split("\n").map((line) => {
    const [hash, date] = line.split("\t");
    let build = "";
    try {
      build = firstWord(git("show", hash + ":" + RELEASE));
    } catch {
      build = "?";
    }
    return { hash, date, build };
  });
}

function commits(range) {
  const log = git("log", "--no-merges", "--format=%h%x09%ad%x09%s", "--date=short", range).trim();
  if (!log) return [];
  return log
    .split("\n")
    .map((line) => {
      const [hash, date, ...rest] = line.split("\t");
      return { hash, date, subject: rest.join(" ") };
    })
    .filter((c) => !SKIP.some((re) => re.test(c.subject)));
}

// plain ASCII for the game folder: the subjects are shown by any editor
const ascii = (s) => s.replace(/[‘’]/g, "'").replace(/[“”]/g, '"').replace(/[–—]/g, "-").replace(/[^\x20-\x7e]/g, "?");

function section(title, list) {
  const out = ["", title, "-".repeat(title.length)];
  if (!list.length) out.push("  (no changes)");
  for (const c of list) out.push("  " + c.date + "  " + c.hash + "  " + ascii(c.subject));
  return out;
}

// the patches with a letter of a build, newest first: {hash, date, version, after}. end: where the build's history ends
function letters(r, end) {
  const out = [];
  const take = (text, hash, date) => {
    const [version = "", word, after] = text.trim().split(/\s+/);
    if (!version.startsWith(r.build) || !/^[a-z]$/.test(version.slice(r.build.length)) || out.some((x) => x.version === version)) return;
    out.push({ hash, date, version, after: word === "after" && /^[0-9a-f]{7,40}$/.test(after || "") ? after : "" });
  };
  if (end === "HEAD") {
    // the patch being made: its letter is written and not committed yet
    try {
      take(fs.readFileSync(path.join(REPO, LETTER), "utf8"), "HEAD", new Date().toISOString().slice(0, 10));
    } catch { /* none */ }
  }
  const log = git("log", "--format=%H%x09%ad", "--date=short", r.hash + ".." + end, "--", LETTER).trim();
  for (const line of log ? log.split("\n") : []) {
    const [hash, date] = line.split("\t");
    try {
      const text = git("show", hash + ":" + LETTER);
      // the written one is this commit's: it has the commit's place and date
      if (out.length === 1 && out[0].hash === "HEAD" && out[0].version === firstWord(text)) out.length = 0;
      take(text, hash, date);
    } catch { /* taken away again */ }
  }
  // a letter that starts "after" a commit older than another letter takes its place: that one was never handed out
  for (let i = 0; i < out.length; i++) {
    if (!out[i].after) continue;
    const since = new Set(git("log", "--format=%H", out[i].after + ".." + end).trim().split("\n"));
    for (let j = out.length - 1; j > i; j--) if (since.has(out[j].hash)) out.splice(j, 1);
  }
  return out;
}

function build() {
  const rel = releases();
  const lines = [
    "HAVOC 9 -- changes by build",
    "",
    "Newest first. Each line is one change: its date, its commit and what it did. Written from the project's git history by tools\\changelog.mjs.",
  ];
  let working = "";
  try {
    working = firstWord(fs.readFileSync(path.join(REPO, RELEASE), "utf8"));
  } catch {
    working = "";
  }
  const top = rel[0];
  // the next build is being staged: its commits stand under its own number; else they are the newest build's shadow patches
  const staging = !top || (working && working !== top.build);
  const made = rel.map((r, i) => letters(r, i ? rel[i - 1].hash : staging ? "HEAD~0" : "HEAD"));
  if (staging) lines.push(...section(working ? "Build " + working : "Changes", commits(top ? (made[0][0] || top).hash + "..HEAD" : "HEAD")));
  for (let i = 0; i < rel.length && i < BUILDS; i++) {
    const r = rel[i];
    const patches = made[i];
    patches.forEach((p, n) => {
      const from = p.after || (n + 1 < patches.length ? patches[n + 1].hash : r.hash);
      const to = n === 0 ? (i === 0 && !staging ? "HEAD" : p.hash) : patches[n - 1].after || p.hash;
      lines.push(...section("Build " + p.version + " (" + p.date + ")", commits(from + ".." + to)));
    });
    const end = patches.length ? patches.at(-1).after || r.hash : i === 0 && !staging ? "HEAD" : r.hash;
    const start = i + 1 < rel.length ? (made[i + 1][0] || rel[i + 1]).hash : r.hash + "~1";
    lines.push(...section("Build " + r.build + " (" + r.date + ")", commits(start + ".." + end)));
  }
  return lines.join("\r\n") + "\r\n";
}

const text = build();
if (args.includes("--check")) {
  let now = "";
  try {
    now = fs.readFileSync(OUT, "utf8");
  } catch {
    now = "";
  }
  process.exit(now === text ? 0 : 1);
}
fs.mkdirSync(path.dirname(OUT), { recursive: true });
fs.writeFileSync(OUT, text);
console.log("changelog: " + OUT + " (" + text.split("\r\n").length + " lines)");
