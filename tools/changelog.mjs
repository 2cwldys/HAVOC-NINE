// changelog.mjs -- writes the CHANGELOG.txt that ships with the client, from git: one section per build, each change with its date and commit.
//
//   node tools/changelog.mjs                         write H9XASH\CHANGELOG.txt
//   node tools/changelog.mjs --out <file>            write somewhere else (stage-h9xash.ps1 writes into the folder it stages)
//   node tools/changelog.mjs --builds <n>            how many released builds to go back (default 15)
//   node tools/changelog.mjs --check                 exit 1 when the file on disk is not what git says now
//
// A build's section holds the commits after the commit that made the build before it, up to the one that made it: a build is made by a commit that
// changes H9XASH\ts\h9_release.txt (docs\H9_RELEASE.txt), whose first word is the build. Commits after the last build commit are "not yet released", and
// carry the number the working tree's h9_release.txt names when that differs (a release being staged before its commit). Merge commits and the commits of
// the files the game and the build rewrite are left out. Only the subject lines, dates and short hashes are written: no authors, no bodies.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const REPO = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const RELEASE = "H9XASH/ts/h9_release.txt";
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
  const unreleased = commits(top ? top.hash + "..HEAD" : "HEAD");
  if (unreleased.length || (top && working && working !== top.build)) {
    const title = top && working && working !== top.build ? "Build " + working : "Not yet released" + (top ? " (after build " + top.build + ")" : "");
    lines.push(...section(title, unreleased));
  }
  for (let i = 0; i < rel.length && i < BUILDS; i++) {
    const r = rel[i];
    const range = i + 1 < rel.length ? rel[i + 1].hash + ".." + r.hash : r.hash + "~1.." + r.hash;
    lines.push(...section("Build " + r.build + " (" + r.date + ")", commits(range)));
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
