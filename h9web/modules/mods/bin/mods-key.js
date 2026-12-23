#!/usr/bin/env node
// The keys of the mods page, for the reviewer's own PC (docs/MODS_SITE.txt). The approval key never goes to the web server and never into
// git: it is made here, kept behind a passphrase, and used here only.
//
//   node mods-key.js new-approval <approval.pem>                      makes the approval key; prints its public half for config.json and the game
//   node mods-key.js new-list <approval.pem> <folder> <serial>        makes the web server's key for the list of taken-down mods, and the text
//                                                                     that names it. serial: 1 at first, one more each time it is replaced
//   node mods-key.js review <approval.pem> <sheet.json> <folder>      a mod's first release, or one with a new key or name: fetches every file
//                                                                     from its author's host into the folder, looks at each one's real type, and
//                                                                     after a typed "yes" prints the line for the admin panel
//
// The passphrase is asked for; when standard input is not a terminal it is its first line, and the "yes" its second.
// Beside the approval key lies <approval.pem>.approved.txt, every text signed so far: a mod that suddenly comes with another key is said so
// from this PC's own memory, whatever the web server says.

import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import readline from "node:readline";
import { pathToFileURL } from "node:url";
import { publicOf, authorText, listKeyText, sign } from "../signed.js";
import { checkManifest, checkMakerSignature, headProblem, storeAddress } from "../rules.js";
import { createStore } from "../store.js";

export class Stop extends Error {}

const newKey = () => crypto.generateKeyPairSync("ed25519").privateKey;
const put = (file, text) => fs.writeFileSync(file, text, { flag: "wx", mode: 0o600 }); // never over an older key

export function newApproval(file, passphrase) {
  if (passphrase.length < 12) throw new Stop("The passphrase needs at least 12 characters.");
  const key = newKey();
  put(file, key.export({ format: "pem", type: "pkcs8", cipher: "aes-256-cbc", passphrase }));
  return publicOf(key);
}
export function openApproval(file, passphrase) {
  try {
    return crypto.createPrivateKey({ key: fs.readFileSync(file), passphrase });
  } catch (e) {
    throw new Stop(e.code === "ENOENT" ? "There is no key at " + file : "The key does not open: a wrong passphrase, or not a key.");
  }
}
export function newList(approval, folder, serial, now = Math.floor(Date.now() / 1000)) {
  if (!Number.isSafeInteger(serial) || serial < 1) throw new Stop("serial must be 1 or more.");
  const key = newKey();
  put(path.join(folder, "list-key.pem"), key.export({ format: "pem", type: "pkcs8" }));
  put(path.join(folder, "list-key.txt"), sign(listKeyText({ serial, issued: now, key: publicOf(key) }), approval));
  return publicOf(key);
}

/** Checks the sheet and fetches its files. { text, title, files, bytes, before }: before is what this PC signed for the mod last, or null. */
export async function review(sheet, folder, { store = createStore({ timeoutMs: 600000 }), approved = "" } = {}) {
  if (!sheet || sheet.h9mods !== 1 || !Number.isSafeInteger(sheet.mod) || sheet.mod < 1) throw new Stop("This is not a review sheet of the mods page.");
  const at = storeAddress(sheet.store);
  if (at.error || at.url !== sheet.store) throw new Stop("The sheet's address is not a valid one.");
  const m = checkManifest(sheet.manifest), s = checkMakerSignature(sheet.signature, sheet.manifest);
  if (s.error) throw new Stop(s.error);
  if (m.problems.length) throw new Stop(m.problems.map((p) => (p.path ? p.path + ": " : "") + p.message).join("\n"));
  const serial = Number(/^serial (\d+)$/m.exec(String(sheet.text))?.[1]);
  const text = authorText({ mod: sheet.mod, serial, name: m.name, key: s.key });
  if (!Number.isSafeInteger(serial) || serial < 1 || sheet.text !== text) throw new Stop("What the sheet asks to sign does not fit its own manifest and signature. Do not sign it.");
  if (fs.existsSync(folder) && fs.readdirSync(folder).length) throw new Stop("The folder " + folder + " is not empty.");
  for (const f of m.list) {
    const body = await store.file(sheet.store, f);
    const why = headProblem(f.path, body.subarray(0, 64));
    if (why) throw new Stop(f.path + ": " + why);
    const to = path.join(folder, ...f.path.split("/"));
    fs.mkdirSync(path.dirname(to), { recursive: true });
    fs.writeFileSync(to, body, { flag: "wx" });
  }
  const before = approved.split("H9MODS-AUTHOR 1\n").filter((t) => t.startsWith("mod " + sheet.mod + "\n")).pop() || null;
  return { text, title: String(sheet.title || ""), files: m.files, bytes: m.bytes, before };
}

async function main([what, ...a]) {
  // answers come one by one: from a terminal without showing the passphrase, else from the lines of standard input
  const tty = process.stdin.isTTY;
  const lines = tty ? null : fs.readFileSync(0, "utf8").split(/\r?\n/);
  const ask = (question, hide) => {
    if (!tty) return Promise.resolve(lines.shift() || "");
    return new Promise((done) => {
      const rl = readline.createInterface({ input: process.stdin, output: process.stdout, terminal: true });
      rl.question(question, (answer) => { rl.close(); if (hide) process.stdout.write("\n"); done(answer); });
      if (hide) rl._writeToOutput = () => {};
    });
  };
  const say = (t) => process.stdout.write(t + "\n");
  if (what === "new-approval" && a.length === 1) {
    const first = await ask("A passphrase for the new key: ", true);
    if (tty && (await ask("The same again: ", true)) !== first) throw new Stop("The two are not the same.");
    const pub = newApproval(a[0], first);
    say("Made " + a[0] + ". Keep a copy of it somewhere safe and offline.\napprovalKey (config.json, and built into the game): " + pub.text + "\nits short name: " + pub.id);
  } else if (what === "new-list" && a.length === 3) {
    const key = openApproval(a[0], await ask("Passphrase of the approval key: ", true));
    const pub = newList(key, a[1], Number(a[2]));
    say("Made list-key.pem and list-key.txt in " + a[1] + " (" + pub.id + "). Both go to the web server, then restart h9web.");
  } else if (what === "review" && a.length === 3) {
    const key = openApproval(a[0], await ask("Passphrase of the approval key: ", true));
    const book = a[0] + ".approved.txt";
    const r = await review(JSON.parse(fs.readFileSync(a[1], "utf8")), a[2], { approved: fs.existsSync(book) ? fs.readFileSync(book, "utf8") : "" });
    say("\n" + r.title + ": " + r.files + " files, " + r.bytes + " bytes, all fetched and what they say they are.\nThey are in " + path.resolve(a[2]) + ". Try them in a game before you answer.\n\n" + r.text);
    if (r.before) say("CAREFUL: this PC has signed for this mod before:\n\n" + r.before + "\nA new key or name should be something its author told you about.\n");
    if ((await ask("From now on this author's releases of this mod go out by themselves. Sign? (yes) ", false)).trim() !== "yes") throw new Stop("Not signed.");
    const signed = sign(r.text, key);
    fs.appendFileSync(book, signed);
    say("Paste this line into the admin panel:\n\n" + signed.trimEnd().split("\n").pop());
  } else {
    say("mods-key.js new-approval <approval.pem>\nmods-key.js new-list <approval.pem> <folder> <serial>\nmods-key.js review <approval.pem> <sheet.json> <folder>");
    process.exitCode = 2;
  }
}

if (process.argv[1] && import.meta.url === pathToFileURL(fs.realpathSync(process.argv[1])).href) {
  main(process.argv.slice(2)).catch((e) => {
    process.stderr.write((e instanceof Stop || e.code === "EEXIST" ? e.message : e.stack) + "\n");
    process.exitCode = 1;
  });
}
