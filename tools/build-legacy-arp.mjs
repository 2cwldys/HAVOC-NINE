#!/usr/bin/env node
/*
build-legacy-arp.mjs -- Legacy Roleplay's plugins: stock Apollo RP, built from the pristine upstream (docs\LEGACY_ROLEPLAY.txt).

    node tools/build-legacy-arp.mjs              build and install (H9XASH\ts\addons\amxmodx\plugins\legacy\, configs\arp-legacy\)
    node tools/build-legacy-arp.mjs --check      only copy upstream and apply the patches: says whether they still apply
    node tools/build-legacy-arp.mjs --no-install build, but leave H9XASH alone (the work folder is kept and named)
    node tools/build-legacy-arp.mjs --keep       keep the work folder afterwards (it is removed otherwise)
    node tools/build-legacy-arp.mjs --patches a,b  apply only these of H9ApolloRP\legacy\*.patch, in this order ("none": none)

What it does, in order:
  1. Takes the one heavy-job lock (export-map\heavy.mjs). The submodule ApolloRP is never edited: everything Legacy Roleplay
     changes is a patch in H9ApolloRP\legacy\.
  2. Copies base\addons\amxmodx (scripting and configs) of the pinned upstream commit, read from the submodule's git objects (so
     neither its checkout's line endings nor a stray edit in it count), into a new private work folder under the user's own temp
     folder (heavy.mjs userDir; made with mkdtemp, so it is new and only this user's).
  3. Applies H9ApolloRP\legacy\legacy-fixes.patch, legacy-paths.patch and legacy-vgui.patch with git apply, and stops with an error
     when one does not apply (FIXES.txt beside them says what each holds).
  4. Compiles the set upstream's plugins-arp.ini lists for The Specialists (TS_SET below) with H9XASH's own amxxpc. The compiler is
     copied into the work folder beside the patched includes, so it reads upstream's ApolloRP*.inc and never H9's (H9XASH's other
     includes -- amxmodx, sqlx, tsx, h9_vgui ... -- are copied in beside them). Any compile error stops the build.
  5. Installs the .amxx files into H9XASH\ts\addons\amxmodx\plugins\legacy\ (a plugin whose program did not change keeps its old
     file: tools\amxx_same.py), and the stock configs into H9XASH\ts\addons\amxmodx\configs\arp-legacy\: arp.ini (its own SQLite
     database, arp_legacy), arp.cfg, plugins.ini (the list H9_RpMode puts in configs\plugins-arp.ini) and an empty maps\ folder.
     An existing arp.cfg, plugins.ini or maps\ content is an owner's own and is kept; --force-configs writes the stock ones over them.

It never commits. Exit 0: built (or, with --check, every patch applies); 1: something failed (the lines above say what).
*/
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { heavyLock, userDir } from "../export-map/heavy.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const PIN = "067c9d04d416e4a7d7eedce2d644ebaa8e09b52d";
const UPSTREAM = path.join(ROOT, "ApolloRP");
const LEGACY = path.join(ROOT, "H9ApolloRP", "legacy");
const AMX = path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx");
const COMPILER = path.join(AMX, "scripting");
const PATCHES = ["legacy-fixes.patch", "legacy-paths.patch", "legacy-vgui.patch"];
// upstream's base list (base\addons\amxmodx\configs\plugins-arp.ini), core first, with its The Specialists addon switched on
export const TS_SET = ["ARP_Core", "ARP_Commands", "ARP_Config", "ARP_HUD", "ARP_HungerMod", "ARP_Items", "ARP_JailMod", "ARP_NPCs",
  "ARP_RobMod", "ARP_TalkArea", "ARP_Zones", "ARP_TS"];
// includes that are Apollo RP's own: they come from upstream (patched), never from H9XASH's scripting\include
const ARP_INCLUDE = /^(ApolloRP.*|arrayx_travtrie|celltravtrie)\.inc$/i;

const argv = process.argv.slice(2);
const has = (f) => argv.includes(f);
const opt = (n) => { const i = argv.indexOf("--" + n); return i >= 0 ? argv[i + 1] : undefined; };
const checkOnly = has("--check"), install = !has("--no-install") && !checkOnly, keep = has("--keep") || has("--no-install");
const forceConfigs = has("--force-configs");
const patches = opt("patches") === undefined ? PATCHES : opt("patches") === "none" ? [] : opt("patches").split(",").map((p) => p.trim()).filter(Boolean);

function fail(msg) {
  console.error("build-legacy-arp: " + msg);
  process.exit(1);
}

function git(args, cwd, extraEnv = {}) {
  return spawnSync("git", ["-c", "core.autocrlf=false", "-c", "core.safecrlf=false", ...args], {
    cwd, encoding: "utf8", env: { ...process.env, ...extraEnv },
  });
}

// 1. the pinned upstream: its files are read from the commit itself (git objects), so the submodule's checkout -- its line
//    endings, or an edit someone made in it by mistake -- never reaches the build
const pinned = git(["cat-file", "-e", PIN + "^{commit}"], UPSTREAM);
if (pinned.status !== 0) fail("ApolloRP does not have the pinned commit " + PIN + ": git submodule update --init ApolloRP");
const head = git(["rev-parse", "HEAD"], UPSTREAM);
if (head.stdout.trim() !== PIN) console.log("  note: the submodule ApolloRP is checked out at " + head.stdout.trim() + "; the build reads the pinned " + PIN.slice(0, 8));
const dirty = spawnSync("git", ["status", "--porcelain"], { cwd: UPSTREAM, encoding: "utf8" });
if (dirty.stdout && dirty.stdout.trim()) console.log("  note: ApolloRP has local edits; it is never edited, and the build does not read them:\n" + dirty.stdout);
for (const p of patches) if (!fs.existsSync(path.join(LEGACY, p))) fail("no such patch: " + path.join(LEGACY, p));

heavyLock("build-legacy-arp.mjs (Legacy Roleplay's plugins)");

// 2. a new private work folder (mkdtemp: a fresh name, made here, never an existing folder)
const base = path.join(userDir(), "h9-legacy-arp");
fs.mkdirSync(base, { recursive: true, mode: 0o700 });
const work = fs.mkdtempSync(path.join(base, "build-"));
const tree = path.join(work, "up");
const amxWork = path.join(tree, "base", "addons", "amxmodx");
{
  // every file of base\addons\amxmodx\scripting and \configs at the pinned commit, byte for byte, in one git cat-file --batch
  const list = git(["ls-tree", "-r", "-z", PIN, "--", "base/addons/amxmodx/scripting", "base/addons/amxmodx/configs"], UPSTREAM);
  if (list.status !== 0) fail("git ls-tree failed: " + list.stderr);
  const blobs = list.stdout.split("\0").filter(Boolean).map((l) => /^\d+ (\w+) ([0-9a-f]+)\t(.+)$/.exec(l)).filter((m) => m && m[1] === "blob");
  const cat = spawnSync("git", ["cat-file", "--batch"], { cwd: UPSTREAM, input: blobs.map((m) => m[2]).join("\n") + "\n", maxBuffer: 1 << 28 });
  if (cat.status !== 0) fail("git cat-file failed: " + cat.stderr);
  let at = 0;
  for (const m of blobs) {
    const nl = cat.stdout.indexOf(10, at);
    const [sha, type, size] = cat.stdout.subarray(at, nl).toString("latin1").split(" ");
    if (sha !== m[2] || type !== "blob") fail("git cat-file answered " + sha + " " + type + " for " + m[3]);
    const data = cat.stdout.subarray(nl + 1, nl + 1 + Number(size));
    at = nl + 1 + Number(size) + 1;
    const to = path.join(tree, ...m[3].split("/"));
    fs.mkdirSync(path.dirname(to), { recursive: true });
    fs.writeFileSync(to, data, { flag: "wx" });
  }
  console.log("  upstream " + PIN.slice(0, 8) + ": " + blobs.length + " files of base\\addons\\amxmodx copied");
}
let ok = false;
process.on("exit", () => {
  if (!keep && ok) fs.rmSync(work, { recursive: true, force: true });
  else console.log("  work folder kept: " + work);
});

// 3. the patches; git apply outside any repository (the ceiling keeps git from finding one above the work folder)
for (const p of patches) {
  const r = git(["apply", "--whitespace=nowarn", "--verbose", path.join(LEGACY, p)], tree, { GIT_CEILING_DIRECTORIES: work });
  if (r.status !== 0) fail(p + " does not apply to upstream " + PIN.slice(0, 8) + ":\n" + (r.stderr || r.stdout));
  const files = (r.stderr || "").split(/\r?\n/).filter((l) => /^Applied patch /.test(l)).length;
  console.log("  applied " + p + " (" + files + " file" + (files === 1 ? "" : "s") + ")");
}
if (checkOnly) {
  ok = true;
  console.log("build-legacy-arp: every patch applies to upstream " + PIN.slice(0, 8));
  process.exit(0);
}

// 4. compile with H9XASH's amxxpc, copied beside the patched includes
const scripting = path.join(amxWork, "scripting");
const include = path.join(scripting, "include");
for (const f of ["amxxpc.exe", "amxxpc32.dll"]) {
  if (!fs.existsSync(path.join(COMPILER, f))) fail("no " + f + " in " + COMPILER);
  fs.copyFileSync(path.join(COMPILER, f), path.join(scripting, f), fs.constants.COPYFILE_EXCL);
}
for (const f of fs.readdirSync(path.join(COMPILER, "include"))) {
  if (ARP_INCLUDE.test(f) || !/\.inc$/i.test(f)) continue;
  const to = path.join(include, f);
  if (!fs.existsSync(to)) fs.copyFileSync(path.join(COMPILER, "include", f), to, fs.constants.COPYFILE_EXCL);
}
const out = path.join(work, "out");
fs.mkdirSync(out, { mode: 0o700 });
let bad = 0;
for (const name of TS_SET) {
  const amxx = path.join(out, name + ".amxx");
  const r = spawnSync(path.join(scripting, "amxxpc.exe"), [name + ".sma", "-o" + amxx], { cwd: scripting, encoding: "latin1" });
  const text = (r.stdout || "") + (r.stderr || "");
  const errors = text.split(/\r?\n/).filter((l) => /\berror\s+\d+/i.test(l));
  const warnings = text.split(/\r?\n/).filter((l) => /\bwarning\s+\d+/i.test(l));
  if (r.status !== 0 || errors.length || !fs.existsSync(amxx)) {
    bad++;
    console.error("  [FAIL] " + name + ".sma" + (r.error ? ": " + r.error.message : ""));
    for (const l of (errors.length ? errors : text.split(/\r?\n/).filter(Boolean).slice(-15))) console.error("         " + l);
  } else {
    console.log("  [OK]   " + name + ".amxx" + (warnings.length ? " (" + warnings.length + " warning" + (warnings.length === 1 ? "" : "s") + ")" : ""));
    for (const l of warnings) console.log("         " + l.replace(/^.*[\\/]/, ""));
  }
}
if (bad) fail(bad + " plugin(s) did not compile");
if (!install) {
  ok = true;
  console.log("build-legacy-arp: built " + TS_SET.length + " plugins into " + out + " (not installed)");
  process.exit(0);
}

// 5. install: plugins\legacy\ and configs\arp-legacy\
const plugins = path.join(AMX, "plugins", "legacy");
fs.mkdirSync(plugins, { recursive: true });
let kept = 0, wrote = 0;
for (const name of TS_SET) {
  const from = path.join(out, name + ".amxx"), to = path.join(plugins, name + ".amxx");
  if (fs.existsSync(to)) {
    const same = spawnSync("python", [path.join(ROOT, "tools", "amxx_same.py"), to, from], { encoding: "utf8" });
    if (same.status === 0) { kept++; continue; }
  }
  fs.copyFileSync(from, to);
  wrote++;
}
console.log("  plugins\\legacy\\: " + wrote + " written, " + kept + " kept (the same program)");

const cfgFrom = path.join(amxWork, "configs", "arp");
const cfgTo = path.join(AMX, "configs", "arp-legacy");
fs.mkdirSync(path.join(cfgTo, "maps"), { recursive: true });
const put = (name, data, owners) => {
  const to = path.join(cfgTo, name);
  if (owners && fs.existsSync(to) && !forceConfigs) return console.log("  configs\\arp-legacy\\" + name + ": kept (the owner's own; --force-configs writes the stock one)");
  fs.writeFileSync(to, data);
  console.log("  configs\\arp-legacy\\" + name + ": written");
};
put("arp.ini", fs.readFileSync(path.join(cfgFrom, "arp.ini")), true);
put("arp.cfg", fs.readFileSync(path.join(cfgFrom, "arp.cfg")), true);
put("plugins.ini", [
  "; Legacy Roleplay's plugins (docs\\LEGACY_ROLEPLAY.txt). With h9_rp_legacy 1, H9_RpMode copies the lines of this file into",
  "; configs\\plugins-arp.ini, which AMX Mod X loads after plugins.ini, and blocks HAVOC 9's Apollo RP there. A change here takes",
  "; effect on the next map. The plugins are stock Apollo RP (upstream plugins-arp.ini, its The Specialists addon on), built by",
  "; tools\\build-legacy-arp.mjs into plugins\\legacy\\. ARP_BCompat, ARP_CS and ARP_TFC are not built.",
  ";",
  "; Core - provides functions necessary for all others",
  "; Note: must always be first",
  ...TS_SET.map((n) => "legacy/" + n + ".amxx"),
  "",
  "; Your own plugins go in plugins-custom.ini beside this file, which no update ships or replaces (H9_RpMode makes it):",
  "; docs\\LEGACY_ROLEPLAY.txt, section 7.",
  "",
].join("\r\n"), true);
put(path.join("maps", "README.txt"), [
  "One folder per map, named as the map: maps\\<map>\\ holds that map's npcs.ini, jailmod.ini, rob.ini, zones.ini and the map's",
  "own arp.ini, as stock Apollo RP reads them, and <map>.sql, which arp_config's Load Map SQL Data runs. No update ships these",
  "folders. docs\\LEGACY_ROLEPLAY.txt says how to set a map up with the stock commands.",
  "",
].join("\r\n"), true);
ok = true;
console.log("build-legacy-arp: Legacy Roleplay's " + TS_SET.length + " plugins built from upstream " + PIN.slice(0, 8) + " with " + patches.length + " patch(es)");
