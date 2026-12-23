// The relay's list of bans on disk (modules/p2p/index.js): a file that cannot be read is kept, and not written over.

import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { banFile } from "../modules/p2p/index.js";

test("bans.json: written and read; an unreadable one is kept beside it", () => {
  const dir = fs.mkdtempSync(path.join(os.homedir(), ".h9web-test-bans-"));
  try {
    const logs = [], b = banFile(dir, { error: (e, f) => logs.push([e, f]) }), file = path.join(dir, "bans.json");
    assert.deepEqual(b.load(), []);
    b.save([[1, 2, 0, "Trinity"]]);
    assert.deepEqual(b.load(), [[1, 2, 0, "Trinity"]]);
    for (const broken of ['[[1,2,0,"Tri', '{"a":1}']) {
      fs.writeFileSync(file, broken);
      assert.deepEqual(b.load(), []);
      b.save([[1, 3, 0, "Smith"]]);
      const copies = fs.readdirSync(dir).filter((n) => n.startsWith("bans.json.unreadable-"));
      assert.ok(copies.some((n) => fs.readFileSync(path.join(dir, n), "utf8") === broken), copies.join(" "));
      assert.deepEqual(b.load(), [[1, 3, 0, "Smith"]]);
    }
    assert.equal(logs.length, 2);
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});
