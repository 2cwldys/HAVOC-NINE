// The site's patch notes and the changelog tell of the version this tree is (tools/release-check.mjs --ship).
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dllVersion, version } from "../../tools/version.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const check = (root, ...more) => spawnSync(process.execPath, [path.join(ROOT, "tools/release-check.mjs"), "--root", root, ...more], { encoding: "utf8", windowsHide: true });

test("every place tells of this version", () => { const r = check(ROOT, "--ship"); assert.equal(r.status, 0, r.stderr); });

test("a new version must reach the patch notes and the changelog", (t) => {
  const root = fs.mkdtempSync(path.join(os.homedir(), ".h9version-"));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  const put = (f, s) => { fs.mkdirSync(path.dirname(path.join(root, f)), { recursive: true }); fs.writeFileSync(path.join(root, f), s); };
  const notes = (v, body) => put("h9web/modules/forum/notes/" + v + ".json", JSON.stringify({ version: v, title: "A title", body }));
  put("ts_matchmode.sma", '#define VERSION "1.75"\n');
  for (const f of ["xash3d-h9-patches/overlay/ts/h9_release.txt", "H9XASH/ts/h9_release.txt"]) put(f, "1.75\n");
  put("include/h9_release.inc", '#define H9_RELEASE "1.75"\n');
  put("H9XASH/CHANGELOG.txt", "HAVOC 9\n\nBuild 1.75 (2026-12-23)\n");
  notes("1.75", "**New**\n- One.\n\n**Fixes**\n- Two.\n");
  assert.equal(version(root), "1.75");
  assert.equal(check(root, "--ship").status, 0);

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
  assert.equal(check(root, "--ship").status, 0);

  // the game's libraries: one that says no version does not go out, one of an older version does
  const dll = (v) => put("H9XASH/ts/dlls/mp.dll", Buffer.from("FileVersion\0no\0VS_VERSION_INFO\0\0FileVersion\0\0" + v + "\0\0ProductName\0", "utf16le"));
  for (const v of ["0.0.0.0", "unknown", ""]) {
    dll(v);
    assert.equal(dllVersion(path.join(root, "H9XASH/ts/dlls/mp.dll")), "", v);
    assert.match(check(root, "--ship").stderr, /mp\.dll does not say its version/);
    assert.equal(check(root).status, 0);
  }
  dll("1.75");
  assert.equal(check(root, "--ship").status, 0);
  assert.match(check(root, "--ship").stdout, /mp\.dll is the one built for 1\.75, and the version is 1\.75a/);
  dll("1.75a");
  assert.doesNotMatch(check(root, "--ship").stdout, /mp\.dll/);

  put("H9XASH/ts/h9_patch.txt", "1.74c\n");                                    // left from an older build: counts as none
  assert.equal(version(root), "1.75");
});
