#!/usr/bin/env node
/*
release-check.mjs -- the places that state the build and the release, against the sources they come from.

    node tools\release-check.mjs                 check: exit 1 and say what is off
    node tools\release-check.mjs --write         rewrite what is generated: the download page's "Version x" notes, the
                                                 numbers of the container image, the egg, VERSION.txt and the copies of the plugin's source
    node tools\release-check.mjs --ship         what goes out: the version's words must be there too, not only be listed as still to do
    node tools\release-check.mjs --root <dir>    another tree (the git copy); the default is this one

  build    VERSION in ts_matchmode.sma is the build: what the plugin registers (so what the site's list of a server's plugins
           shows for it), what export.bat writes into VERSION.txt (which names the server package) and what the site's download
           page says (havoc9.org/downloads/index.html: <p class="download-note">Version ...</p>). Bump it in the plugin and run
           this with --write; build.bat and export.bat do.
  release  the join gate's release (docs/H9_RELEASE.txt): the first word of xash3d-h9-patches/overlay/ts/h9_release.txt, the one
           file a release is bumped in. The game folder's copy (H9XASH/ts/h9_release.txt) and the plugins' (include/h9_release.inc,
           written by build.bat from that file) must carry the same word, or h9_presence logs PACKAGE MISMATCH and the server holds
           joiners to the plugins' release alone.
  version  the patch with its letter (1.75c), else the build (tools/version.mjs): the site must have patch notes for it, and
           H9XASH/CHANGELOG.txt begin with it. A bump comes before its notes, so these fail only with --ship (pull requests,
           deploy-vps.ps1). The menu, the updater and the download page's letter read h9_patch.txt themselves.
  dlls     mp.dll and client.dll say in their version details which version they were built for (reTS/cmake/version_rc.cmake). One that
           says none, or another than the version, fails with --ship: after a new number or letter both are built again.
  updater  H9XASH-Updater.exe and updater/h9xash-update.exe, which the menu's Update Game button runs, are the same program. Another
           copy in one of them fails with --ship.
  places   every other file the number is written in: the table near the end. A new one belongs there.

The GitHub workflow .github/workflows/preset-hash.yml runs this with --ship, and tools/preset-check.mjs.
*/
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { amxxReleaseOfFile } from "./amxx-release.mjs";
import { dllVersion, version } from "./version.mjs";

const here = path.dirname(fileURLToPath(import.meta.url));
const argv = process.argv.slice(2);
const opt = (n, d) => { const i = argv.indexOf("--" + n); return i >= 0 && argv[i + 1] ? argv[i + 1] : d; };
const write = argv.includes("--write");
const root = path.resolve(opt("root", path.resolve(here, "..")));
const rel = (p) => path.relative(root, p).replace(/\\/g, "/");

const read = (p) => { try { return fs.readFileSync(p, "latin1"); } catch { return null; } };
const canOpen = (p) => { try { fs.closeSync(fs.openSync(p, "r")); return true; } catch { return false; } };
const first = (...candidates) => candidates.map((p) => path.join(root, p)).find((p) => canOpen(p)) || null;

const problems = [];
const notes = [];

// ---- the build
let build = "";
const sma = first("ts_matchmode.sma", "src/ts_matchmode.sma", "H9XASH/ts/addons/amxmodx/scripting/ts_matchmode.sma");
if (!sma) {
  problems.push("ts_matchmode.sma is not in " + root + " (looked in the root, src/ and H9XASH/ts/addons/amxmodx/scripting/)");
} else {
  const m = /^#define\s+VERSION\s+"([^"]+)"/m.exec(read(sma));
  if (!m) problems.push(rel(sma) + ": no #define VERSION \"...\" line");
  else build = m[1];
}

const page = path.join(root, "havoc9.org", "downloads", "index.html");
const noteRe = /(<p class="download-note">Version )([^<]*)(<\/p>)/g;
const html = build ? read(page) : null;
if (build && html !== null) {
  const seen = [...html.matchAll(noteRe)].map((m) => m[2]);
  if (!seen.length) {
    problems.push(rel(page) + ": no <p class=\"download-note\">Version ...</p> note to carry the build");
  } else if (write) {
    const out = html.replace(noteRe, (_all, a, _old, c) => a + build + c);
    if (out !== html) {
      fs.writeFileSync(page, out, "latin1");
      notes.push(rel(page) + ": " + seen.filter((v) => v !== build).length + " of " + seen.length + " notes now say Version " + build);
    }
  } else {
    for (const v of seen) if (v !== build) problems.push(rel(page) + ": a download note says Version " + v + " and the build is " + build);
  }
} else if (build) {
  notes.push("(no " + rel(page) + " in this tree: the download page is not checked)");
}

// ---- the release
const overlay = path.join(root, "xash3d-h9-patches", "overlay", "ts", "h9_release.txt");
const word = (text) => (text || "").trim().split(/\s+/)[0] || "";
let release = "";
if (fs.existsSync(overlay)) {
  release = word(read(overlay));
  if (!release) problems.push(rel(overlay) + " is empty");
  const game = path.join(root, "H9XASH", "ts", "h9_release.txt");
  if (release && fs.existsSync(game) && word(read(game)) !== release) {
    problems.push(rel(game) + " says " + word(read(game)) + " and the release is " + release + " (xash.bat's overlay lays the file in)");
  }
  const inc = first("include/h9_release.inc", "src/include/h9_release.inc");
  if (release && inc) {
    const m = /^#define\s+H9_RELEASE\s+"([^"]*)"/m.exec(read(inc));
    if (!m || m[1] !== release) problems.push(rel(inc) + " says " + (m ? m[1] : "nothing") + " and the release is " + release + " (build.bat writes it from the overlay's file)");
  }
} else {
  notes.push("(no " + rel(overlay) + " in this tree: the release is not checked)");
}

// the letter of a patch (1.75a, tools/patch-letter.mjs) may be absent, or left from an older build, which counts as none; half a word may not be there
{
  const p = path.join(root, "H9XASH", "ts", "h9_patch.txt");
  const said = fs.existsSync(p) ? word(read(p)) : "";
  if (said && !/^\d{1,3}(\.\d{1,3}){1,2}[a-z]?$/.test(said)) problems.push(rel(p) + " says " + said + ": a build and one letter, such as 1.75a, or no file (node tools/patch-letter.mjs)");
  else if (said && release && said.startsWith(release) && said !== release) notes.push("patch: " + said);
}

// the compiled plugin carries it too (tools/amxx-release.mjs): a bump that stopped between writing the release files and compiling leaves the old release in
// the binary, and every text file still agrees
if (release) {
  for (const f of ["compiled/h9_presence.amxx", "H9XASH/ts/addons/amxmodx/plugins/h9_presence.amxx"]) {
    const p = path.join(root, f);
    if (!canOpen(p)) continue;
    const carried = amxxReleaseOfFile(p);
    if (carried === null) notes.push("(" + f + " could not be read as an .amxx: the release it carries was not checked)");
    else if (carried !== release) problems.push(f + " carries release " + (carried || "none") + " and the release is " + release + " (a bump stopped before the plugins were compiled: node tools/release-prepare.mjs --bump, or build.bat)");
  }
}

// the join gate's release is written in the build's versioning (docs/H9_RELEASE.txt): they are the same value
if (build && release && release !== build) {
  problems.push("the release (xash3d-h9-patches/overlay/ts/h9_release.txt) says " + release + " and the build is " + build + ": the join gate is the build (node tools/release-prepare.mjs --release makes it so, and every bump does)");
}

// ---- the version in words: the site's patch notes, the changelog
if (release && canOpen(path.join(root, "H9XASH", "CHANGELOG.txt"))) {
  const v = version(root);
  const say = (t) => (argv.includes("--ship") ? problems.push(t) : notes.push("still to do before " + v + " goes out: " + t));
  if (!canOpen(path.join(root, "h9web", "modules", "forum", "notes", v + ".json"))) say("there are no patch notes for " + v + " (node tools/player-notes.mjs)");
  const top = /^Build (\S+)/m.exec(read(path.join(root, "H9XASH", "CHANGELOG.txt")) || "");
  if (top && top[1] !== v) say("H9XASH/CHANGELOG.txt begins with " + top[1] + " and the version is " + v + " (node tools/changelog.mjs)");
}

// ---- the game's own libraries
if (release) {
  for (const f of ["H9XASH/ts/dlls/mp.dll", "H9XASH/ts/cl_dlls/client.dll"]) {
    const p = path.join(root, f);
    if (!canOpen(p)) continue;
    const said = dllVersion(p), v = version(root);
    if (said !== v) (argv.includes("--ship") ? problems : notes).push(f + (said ? " says version " + said + " in its details, and the version is " + v : " does not say its version") + " (build it with reTS/scripts/build-win32-dropin.ps1, RETS_REBUILD=1)");
  }
}

// ---- the updater: the one a player downloads and the one the game's menu runs
{
  const [a, b] = ["H9XASH/H9XASH-Updater.exe", "H9XASH/updater/h9xash-update.exe"].map((f) => path.join(root, f));
  if (canOpen(a) && canOpen(b) && !fs.readFileSync(a).equals(fs.readFileSync(b)))
    (argv.includes("--ship") ? problems : notes).push("H9XASH/updater/h9xash-update.exe is not the program H9XASH/H9XASH-Updater.exe is (copy the newly built one over both)");
}

// ---- everywhere else a number is written: the copies of the plugin's source, VERSION.txt (which names the packages), and the container
// image and the Pterodactyl egg (docs/DOCKER.txt, 8), which name the version with its letter
if (build) {
  const v = release ? version(root) || build : build;
  const scripting = ["AMXMODX/plugins", "H9XASH/ts/addons/amxmodx/scripting", "src", "ts/addons/amxmodx/scripting"];
  const DEFINE = (name) => new RegExp("^(#define\\s+" + name + "\\s+\")([^\"]*)(\")", "gm");
  const places = [
    ...scripting.map((d) => [d + "/ts_matchmode.sma", DEFINE("VERSION"), build]),
    ...scripting.map((d) => [d + "/include/h9_release.inc", DEFINE("H9_RELEASE"), release || build]),
    ["VERSION.txt", /^(Build:\s+)(\S+)()/gm, build],
    ["dockerfiles/VERSION", /^()(\S+)()/g, v],
    ["dockerfiles/Dockerfile", /^(ARG H9_BUILD=)(\S+)()/gm, v],
    ["dockerfiles/pterodactyl/Dockerfile", /^(ARG H9_BUILD=)(\S+)()/gm, v],
    ["dockerfiles/docker-compose.yml", /(\$\{H9_BUILD:-)([^}]*)(\})/g, v],
    ["dockerfiles/pterodactyl/egg-h9xash.json", /(This egg is generated for H9XASH build )([^"\\\s]+)(\.")/g, v],
  ];
  for (const [name, re, want] of places) {
    const p = path.join(root, name), text = read(p);
    if (text === null) continue;
    const off = [...text.matchAll(re)].map((m) => m[2]);
    if (!off.length) { problems.push(name + ": the line that says the version is gone"); continue; }
    const wrong = off.filter((s) => s !== want);
    if (!wrong.length) continue;
    if (write) {
      fs.writeFileSync(p, text.replace(re, (_all, a, _old, c) => a + want + c), "latin1");
      notes.push(name + ": now says " + want);
      continue;
    }
    const t = name + " says " + wrong[0] + " and it is " + want + " (node tools/release-check.mjs --write)";
    if (want !== build && wrong.every((s) => s.replace(/[a-z]$/, "") === build) && !argv.includes("--ship")) notes.push("still to do before " + v + " goes out: " + t);
    else problems.push(t);
  }
}

for (const n of notes) console.log(n);
if (problems.length) {
  for (const p of problems) console.error("release-check: " + p);
  console.error("\nBuild " + (build || "?") + ", release " + (release || "?") + ". Fix the sources (docs/H9_RELEASE.txt) and run build.bat, or: node tools/release-check.mjs --write");
  if (process.env.GITHUB_ACTIONS) {
    for (const p of problems) console.log("::error::" + p);
    if (process.env.GITHUB_STEP_SUMMARY) {
      try {
        fs.appendFileSync(process.env.GITHUB_STEP_SUMMARY, [
          "### The build and the release do not agree", "", ...problems.map((p) => "- " + p), "",
          "**To fix it:** bump the build in `ts_matchmode.sma` (`#define VERSION`) and the release in `xash3d-h9-patches/overlay/ts/h9_release.txt` (`docs/H9_RELEASE.txt`), then run `build.bat` (it writes `include/h9_release.inc` and the download page's notes), or `node tools/release-check.mjs --write` for the download page alone.", "",
        ].join("\n"));
      } catch { /* the log has it */ }
    }
  }
  process.exit(1);
}
console.log("release-check: build " + build + (release ? ", release " + release : "") + ": the download page, the game folder, the plugins, the container image and the egg agree" + (argv.includes("--ship") ? ", and the patch notes and the changelog tell of it" : ""));
