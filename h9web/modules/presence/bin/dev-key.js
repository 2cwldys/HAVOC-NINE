#!/usr/bin/env node
// A developer key (modules/presence/index.js loadDevKeys, h9_presence.sma THE DEVELOPER KEY): a server that proves it in its
// reports is taken for one that runs the official preset, whatever build it runs, so the central services work on a work in
// progress. Two halves of one secret, and neither may ever be in git or a package:
//
//   node dev-key.js new <the game's addons\amxmodx\data folder> [--force]
//       makes 32 random bytes, writes them as 64 hex to <folder>\h9_presence_dev.key (the game reads it as a map starts; git's
//       *.key rule and the stager's .key rule leave it out), and prints the line for the site
//   node dev-key.js show <the game's addons\amxmodx\data folder>
//       prints that line again
//
// The site's half: the printed line, in modules\presence\dev-keys of h9web's data folder on the site's machine (C:\havoc9\data\h9web
// on a Windows VPS, /var/lib/h9web on Linux; scripts/devkey does it; one key a line, # a
// comment), then h9web restarted. To take a key back, delete its line there and restart.

import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";

const [what, dir, ...rest] = process.argv.slice(2);
const usage = () => {
  console.error("usage: node dev-key.js new|show <addons\\amxmodx\\data folder> [--force]");
  process.exit(2);
};
if (!dir || (what !== "new" && what !== "show")) usage();
const file = path.join(dir, "h9_presence_dev.key");
if (!fs.existsSync(dir) || !fs.statSync(dir).isDirectory()) {
  console.error("no such folder: " + dir);
  process.exit(1);
}

let key;
if (what === "new") {
  key = crypto.randomBytes(32).toString("hex");
  // one step: "wx" creates the file only when it is not there, so nothing can slip in between a check and the write
  try {
    fs.writeFileSync(file, key + "\n", { mode: 0o600, flag: rest.includes("--force") ? "w" : "wx" });
  } catch (e) {
    if (e.code !== "EEXIST") throw e;
    console.error(file + " exists already (--force makes a new one; the old one stops working once the site forgets it)");
    process.exit(1);
  }
  console.log("wrote " + file);
} else {
  key = fs.readFileSync(file, "utf8").trim().toLowerCase();
  if (!/^[0-9a-f]{64}$/.test(key)) {
    console.error(file + " is not 64 hex characters");
    process.exit(1);
  }
}
const stamp = new Date().toISOString().slice(0, 10);
console.log("the line for the file dev-keys on the site's machine (make it if it is not there), then restart h9web:");
console.log("  Windows VPS: C:\\havoc9\\data\\h9web\\modules\\presence\\dev-keys   Linux VPS: /var/lib/h9web/modules/presence/dev-keys");
console.log("  (scripts/devkey does all of it without showing the key: docs/CENTRAL_DEV_KEY.txt)");
console.log(key + "  # " + stamp);
