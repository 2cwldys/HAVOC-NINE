#!/usr/bin/env node
/*
patch-letter.mjs -- the letter of a patch: 1.75a, 1.75b ... for what goes out after a release without a new build number (docs\H9_RELEASE.txt).

    node tools/patch-letter.mjs                      say which patch this tree is
    node tools/patch-letter.mjs --next               the next letter: a after the plain build, then b, c ...
    node tools/patch-letter.mjs --set c              this letter
    node tools/patch-letter.mjs --none               no letter: the plain build again
    node tools/patch-letter.mjs --shadow [n]         one more patch under the same letter: its number in H9XASH\ts\h9_shadow.txt, or n
    ... --after <commit>                             the commit the last patch before this one went out with, when that is not the one that
                                                     wrote its letter (or it had none): the changelog keeps what it brought under it

A letter is optional. It is written into H9XASH\ts\h9_patch.txt, which ships with the game: "1.75a", and nothing else decides it. The main
menu's corner shows it, the site's patch notes and CHANGELOG.txt have a part of their own for it. The join gate does not look at it: 1.75 and
1.75b play together, unless the server has h9_require_release 3: that one compares the letter and the number of h9_shadow.txt as well
("1.75b 3": the third patch under the letter b), so every patch under the same letter needs --shadow. A new build needs no tidying up, because the letter of another build counts as none.
*/
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const FILE = path.join(ROOT, "H9XASH", "ts", "h9_patch.txt");
const SHADOW = path.join(ROOT, "H9XASH", "ts", "h9_shadow.txt");
const argv = process.argv.slice(2);
const opt = (n) => { const i = argv.indexOf("--" + n); return i >= 0 ? argv[i + 1] || "" : null; };
const word = (p) => { try { return fs.readFileSync(p, "utf8").trim().split(/\s+/)[0] || ""; } catch (e) { return ""; } };
const die = (s) => { console.error("patch-letter: " + s); process.exit(1); };

const build = word(path.join(ROOT, "H9XASH", "ts", "h9_release.txt"));
if (!/^\d{1,3}(\.\d{1,3}){1,2}$/.test(build)) die("H9XASH/ts/h9_release.txt names no build");
const said = word(FILE), have = said.startsWith(build) && /^[a-z]$/.test(said.slice(build.length)) ? said.slice(build.length) : "";

const words = (p) => { try { return fs.readFileSync(p, "utf8").trim().split(/\s+/); } catch (e) { return []; } };
const count = (() => { const w = words(SHADOW); return w[0] === build + have && /^\d{1,5}$/.test(w[1] || "") ? Number(w[1]) : 0; })();
if (argv.includes("--shadow")) {
  const given = opt("shadow");
  if (given && !/^\d{1,5}$/.test(given)) die("--shadow takes a number, or nothing for the next one");
  const n = given ? Number(given) : count + 1;
  fs.writeFileSync(SHADOW, build + have + " " + n + "\r\n");
  console.log("H9XASH/ts/h9_shadow.txt: " + build + have + " " + n + ". Commit it, then deploy-vps.ps1 -SameLetter");
  process.exit(0);
}

let letter = null;
if (argv.includes("--none")) letter = "";
else if (argv.includes("--next")) letter = have === "z" ? die("z is the last letter: it is time for a new build") : have ? String.fromCharCode(have.charCodeAt(0) + 1) : "a";
else if (opt("set") !== null) letter = /^[a-z]$/.test(opt("set")) ? opt("set") : die("--set takes one letter, a to z");

if (letter !== null) {
  let after = opt("after");
  if (after !== null) {
    const r = spawnSync("git", ["rev-parse", "--verify", "--short=12", "--end-of-options", after + "^{commit}"], { cwd: ROOT, encoding: "utf8", windowsHide: true });
    if (r.status !== 0) die("--after: no such commit");
    after = r.stdout.trim();
  }
  if (letter) fs.writeFileSync(FILE, build + letter + (after ? " after " + after : "") + "\r\n");
  else fs.rmSync(FILE, { force: true });
  console.log("H9XASH/ts/h9_patch.txt: " + (letter ? build + letter : "none"));
  console.log("Next: build mp.dll and client.dll (their details say the version; reTS/scripts/build-win32-dropin.ps1, RETS_REBUILD=1), commit it, node tools/release-check.mjs --write, node tools/player-notes.mjs, node tools/changelog.mjs");
} else console.log(build + have + (count ? ", patch " + count + " under it" : ""));
