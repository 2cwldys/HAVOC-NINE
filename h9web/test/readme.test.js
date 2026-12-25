// README.md, the site's patch notes and the changelog tell of the version this tree is (tools/release-check.mjs --ship).
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { readme, version } from "../../tools/readme-update.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const check = (root, ...more) => spawnSync(process.execPath, [path.join(ROOT, "tools/release-check.mjs"), "--root", root, ...more], { encoding: "utf8", windowsHide: true });

test("the README tells of this version", () => assert.equal(readme(ROOT), ""));

test("a new version must reach the README, the patch notes and the changelog", (t) => {
  const root = fs.mkdtempSync(path.join(os.homedir(), ".h9readme-"));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  const put = (f, s) => { fs.mkdirSync(path.dirname(path.join(root, f)), { recursive: true }); fs.writeFileSync(path.join(root, f), s); };
  const notes = (v, body) => put("h9web/modules/forum/notes/" + v + ".json", JSON.stringify({ version: v, title: "A title", body }));
  put("ts_matchmode.sma", '#define VERSION "1.75"\n');
  for (const f of ["xash3d-h9-patches/overlay/ts/h9_release.txt", "H9XASH/ts/h9_release.txt"]) put(f, "1.75\n");
  put("include/h9_release.inc", '#define H9_RELEASE "1.75"\n');
  put("H9XASH/CHANGELOG.txt", "HAVOC 9\n\nBuild 1.75 (2026-12-23)\n");
  put("README.md", "before\r\n<!-- latest update: made by tools/readme-update.mjs -->\r\n<!-- /latest update -->\r\nafter\r\n");
  notes("1.75", "**New**\n- One.\n\n**Fixes**\n- Two.\n");
  assert.equal(version(root), "1.75");
  assert.equal(check(root, "--ship").status, 1);                              // the README does not tell of it
  assert.equal(readme(root, true), "");
  assert.equal(check(root, "--ship").status, 0);
  const s = fs.readFileSync(path.join(root, "README.md"), "utf8");
  assert.match(s, /^before\r\n[\s\S]*## Latest update: 1\.75\r\n[\s\S]*- One\.[\s\S]*- Two\.[\s\S]*\r\nafter\r\n$/);
  assert.doesNotMatch(s, /[^\r]\n/);

  put("H9XASH/ts/h9_patch.txt", "1.75a\n");                                    // the next patch: everything is behind
  assert.equal(version(root), "1.75a");
  const r = check(root, "--ship");
  assert.equal(r.status, 1);
  assert.match(r.stderr, /no patch notes for 1\.75a/);
  assert.match(r.stderr, /CHANGELOG\.txt begins with 1\.75 and the version is 1\.75a/);
  const early = check(root);                                                  // a bump comes before its notes: listed, not failed
  assert.equal(early.status, 0, early.stderr);
  assert.match(early.stdout, /still to do before 1\.75a goes out/);
  notes("1.75a", "**Fixes**\n- Three.\n");
  put("H9XASH/CHANGELOG.txt", "HAVOC 9\n\nBuild 1.75a (2026-12-24)\n");
  assert.match(readme(root), /does not tell of 1\.75a/);
  assert.equal(check(root, "--ship", "--write").status, 0);
  assert.equal(check(root, "--ship").status, 0);
  notes("1.75a", "**Fixes**\n- Three.\n- Four.\n");                            // a shadow patch: new lines under the same letter
  assert.equal(check(root, "--ship").status, 1);

  put("H9XASH/ts/h9_patch.txt", "1.74c\n");                                    // left from an older build: counts as none
  assert.equal(version(root), "1.75");
});
