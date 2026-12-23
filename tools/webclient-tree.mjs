#!/usr/bin/env node
/*
webclient-tree.mjs -- lays out the patched engine tree the web client is built from, in a folder of its own.

    node tools\webclient-tree.mjs --out <dir> [--fwgs <xash3d-fwgs>] [--bat <xash.bat>]

xash3d-fwgs in the checkout stays at its recorded commits, with no patch in it (xash3d-h9-patches\pristine.ps1), so a plain copy of it
is FWGS's engine and not H9's. This makes <dir> from those commits, the engine's and each of its submodules', and applies the chain to
it: the patches xash.bat names, in xash.bat's order, with xash.bat's own two steps (git apply, then git apply --3way).
xash3d-fwgs is only read. <dir> is made anew each time; build-webclient.ps1 then mirrors it over its build copy.
A patch that does not apply stops it with exit code 1 and the patch's name.
*/
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const opt = (n, d) => { const i = process.argv.indexOf("--" + n); return i > 0 && process.argv[i + 1] ? process.argv[i + 1] : d; };
const FWGS = path.resolve(opt("fwgs", path.join(ROOT, "xash3d-fwgs")));
const BAT = path.resolve(opt("bat", path.join(ROOT, "xash3d-h9-patches", "xash.bat")));
const TOP = path.dirname(path.dirname(BAT));
const MARK = ".h9-webclient-tree";

const fail = (why) => { console.error("webclient-tree: " + why); process.exit(1); };
if (!opt("out")) fail("give the folder: --out <dir>");
const OUT = path.resolve(opt("out"));

function git(dir, args) {
  const r = spawnSync("git", ["-C", dir, "-c", "core.autocrlf=false", "-c", "core.longpaths=true", ...args], { encoding: "utf8", maxBuffer: 1 << 28 });
  if (r.error) fail("git: " + r.error.message);
  return r;
}
const must = (dir, args) => { const r = git(dir, args); if (r.status !== 0) fail(`git ${args.join(" ")} in ${dir}: ${r.stderr.trim()}`); return r.stdout; };

if (!fs.existsSync(path.join(FWGS, ".git"))) fail("no git tree at " + FWGS + " (git submodule update --init --recursive)");
if (fs.existsSync(OUT)) {
  if (!fs.existsSync(path.join(OUT, MARK)) && fs.readdirSync(OUT).length) fail(OUT + " holds something this did not make; give another folder");
  fs.rmSync(OUT, { recursive: true, force: true });
}

// a commit's files, and those of the submodules it records, each as a small repository of its own that borrows the original's objects
let repos = 0;
function layOut(from, commit, to) {
  fs.mkdirSync(path.dirname(to), { recursive: true });
  must(path.dirname(to), ["clone", "--quiet", "--shared", "--no-checkout", from, to]);
  must(to, ["config", "core.autocrlf", "false"]);
  must(to, ["checkout", "--quiet", "--detach", commit]);
  repos++;
  for (const line of must(to, ["ls-files", "-s"]).split("\n")) {
    const m = /^160000 ([0-9a-f]{40}) 0\t(.+)$/.exec(line);
    if (!m) continue;
    if (!fs.existsSync(path.join(from, m[2], ".git"))) { console.log("  not checked out, left empty: " + m[2]); continue; }
    fs.rmSync(path.join(to, m[2]), { recursive: true, force: true });
    layOut(path.join(from, m[2]), m[1], path.join(to, m[2]));
  }
}
const head = must(FWGS, ["rev-parse", "HEAD"]).trim();
layOut(FWGS, head, OUT);
fs.writeFileSync(path.join(OUT, MARK), "Made by tools/webclient-tree.mjs from xash3d-fwgs " + head + " and xash.bat's patches. Made anew on each run.\n");

const calls = [...fs.readFileSync(BAT, "latin1").matchAll(/^\s*call :patch\s+"([^"]+)"\s+"([^"]+\.patch)"/gim)].map((m) => ({
  repo: path.resolve(m[1].replace(/%FWGS%/gi, OUT)),
  file: path.resolve(m[2].replace(/%XASH%/gi, path.join(TOP, "xash3d-h9-patches")).replace(/%WEB%/gi, path.join(TOP, "webassembly-patch"))),
}));
if (!calls.length) fail("no patches in " + BAT);
for (const { repo, file } of calls) {
  if (!repo.startsWith(OUT)) fail("a patch for a folder outside the engine: " + repo);
  if (!fs.existsSync(file)) fail("no " + file);
  if (git(repo, ["apply", file]).status === 0) continue;
  const r = git(repo, ["apply", "--3way", file]);
  if (r.status !== 0) fail(path.basename(file) + " does not apply: " + r.stderr.trim().split("\n").slice(-3).join(" | "));
  console.log("  3-way    " + path.basename(file));
}
console.log(`  engine ${head.slice(0, 10)} and its submodules (${repos} repositories), ${calls.length} patches applied: ${OUT}`);
