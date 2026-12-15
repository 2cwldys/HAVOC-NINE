// The central ARP database's settings, set on the central service in a file of their own and read live:
//
//   <dataDir>/modules/presence/arp-settings.json        mode 0600, beside server-keys.json
//   {
//     "note": "...",
//     "slots": 6,
//     "serverMoneyPerHour": 2000000
//   }
//
// Any of ARP_DEFAULTS's keys (arp.js), each a whole number in its range (ARP_RANGES below); a key the file does not
// name comes from moduleSettings.presence.arp, and then from ARP_DEFAULTS. The service reads the file again whenever
// it changes (its size and modification time are looked at on every call, no more than once a second),
// so an edit takes effect without a restart. A file that is not valid (not JSON, an unknown key, a value out of its range,
// renewSeconds more than half of leaseSeconds) changes nothing: the last good settings stay in force and the log
// says arp.settings_rejected with why. Deleting the file goes back to moduleSettings and the defaults.
//
// H9's site admins read and write it on the site (GET/PUT /api/presence/arp/settings) or with tools\central_debug.

import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";

export const ARP_SETTINGS_FILE = "arp-settings.json";
export const SLOT_LIMIT = 8; // arp_characters.slot's CHECK: the most slots there can ever be

export const ARP_RANGES = Object.freeze({
  slots: [1, SLOT_LIMIT],
  leaseSeconds: [30, 86400],
  renewSeconds: [5, 43200],
  moneyMax: [1, Number.MAX_SAFE_INTEGER],
  itemMax: [1, 1000000000],
  itemKinds: [1, 4096],
  dataMax: [256, 49152], // a save's body is at most 64 KB: data has to fit in it with the items
  adventureMax: [1024, 40960], // a part of data
  logDays: [1, 3650],
  serverMoneyPerHour: [0, Number.MAX_SAFE_INTEGER],
  serverItemsPerHour: [0, Number.MAX_SAFE_INTEGER],
  serverLevelsPerHour: [0, Number.MAX_SAFE_INTEGER],
  ownMoneyPerHour: [0, Number.MAX_SAFE_INTEGER],
  ownItemsPerHour: [0, Number.MAX_SAFE_INTEGER],
  ck: [0, 1],
  ckClaimHours: [1, 8760],
  mapList: [0, 1],
  benchOwn: [0, 64],
  benchMap: [0, 64],
  stallOwn: [0, 8],
  stallMap: [0, 64],
  ownLevelsPerHour: [0, Number.MAX_SAFE_INTEGER],
  piecepayCap: [0, 100000], // sent to the servers: arp_h9_piecepay_cap
});

// The file's settings checked: { file: the keys it sets, settings: base with them }. Throws an Error that says why.
export function checkArpSettings(raw, base) {
  if (!raw || typeof raw !== "object" || Array.isArray(raw)) throw new Error("the file must hold one JSON object");
  const file = {};
  for (const [k, v] of Object.entries(raw)) {
    if (k === "note") {
      if (typeof v !== "string") throw new Error("note must be text");
      continue;
    }
    const range = ARP_RANGES[k];
    if (!range) throw new Error("unknown setting " + JSON.stringify(k) + " (known: " + Object.keys(ARP_RANGES).join(", ") + ")");
    if (!Number.isSafeInteger(v) || v < range[0] || v > range[1]) throw new Error(k + " must be a whole number from " + range[0] + " to " + range[1] + ", not " + JSON.stringify(v));
    file[k] = v;
  }
  const settings = { ...base, ...file };
  if (settings.renewSeconds * 2 > settings.leaseSeconds) {
    throw new Error("renewSeconds (" + settings.renewSeconds + ") must be at most half of leaseSeconds (" + settings.leaseSeconds + ")");
  }
  return { file, settings };
}

// Writes the settings the file is to set, mode 0600, through a temporary file and a rename, so a reader never sees
// half a file.
export function writeArpSettings(file, settings) {
  fs.mkdirSync(path.dirname(file), { recursive: true, mode: 0o700 });
  const body = { note: "h9web central ARP settings (modules/presence/arpsettings.js): read live, no restart. Any key left out comes from moduleSettings.presence.arp, then the defaults.", ...settings };
  const tmp = file + "." + crypto.randomBytes(4).toString("hex") + ".tmp";
  const fd = fs.openSync(tmp, "wx", 0o600);
  try {
    fs.writeSync(fd, JSON.stringify(body, null, 2) + "\n");
    fs.fsyncSync(fd);
  } finally {
    fs.closeSync(fd);
  }
  try {
    fs.renameSync(tmp, file);
  } catch (e) {
    fs.rmSync(tmp, { force: true });
    throw e;
  }
  if (process.platform !== "win32") fs.chmodSync(file, 0o600);
}

// The service's view of the file. target is the settings object arp.js reads: a change is copied into it, so every
// reader sees the new values at once.
export class ArpSettingsFile {
  constructor(file, { base, target, log = null, now = Date.now } = {}) {
    this.file = file;
    this.base = Object.freeze({ ...base });
    this.target = target;
    this.log = log;
    this.now = now;
    this.stamp = null;
    this.checkedAt = -Infinity;
    this.fileSettings = {}; // what the file sets, as last loaded
    this.rejected = null; // { why, at } while the file on disk is not the one in force
    Object.assign(this.target, this.base);
  }

  refresh() {
    if (!this.file) return;
    const t = this.now();
    if (t - this.checkedAt < 1000) return;
    this.checkedAt = t;
    let st = null;
    try {
      st = fs.statSync(this.file);
    } catch (e) {
      st = null;
    }
    const stamp = st ? st.size + ":" + st.mtimeMs : "none";
    if (stamp === this.stamp) return;
    this.stamp = stamp;
    if (!st) {
      this.apply({}, "none");
      return;
    }
    try {
      const { file } = checkArpSettings(JSON.parse(fs.readFileSync(this.file, "utf8")), this.base);
      this.apply(file, "file");
      if (process.platform !== "win32" && st.mode & 0o077 && this.log) this.log.warn("arp.settings_mode", { file: this.file, mode: (st.mode & 0o777).toString(8), fix: "chmod 600" });
    } catch (e) {
      // the last good settings stay in force; the file is read again when it changes
      this.rejected = { why: e.message, at: new Date(t).toISOString().replace(/\.\d+Z$/, "Z") };
      if (this.log) this.log.warn("arp.settings_rejected", { file: this.file, why: e.message, kept: JSON.stringify(this.fileSettings) });
    }
  }

  apply(fileSettings, source) {
    this.fileSettings = fileSettings;
    this.rejected = null;
    Object.assign(this.target, this.base, fileSettings);
    if (this.log) this.log.info("arp.settings_loaded", { source, settings: JSON.stringify(fileSettings) });
  }

  // Check and write what the file is to set, and put it in force at once. Throws an Error that says why.
  write(fileSettings) {
    const { file } = checkArpSettings(fileSettings, this.base);
    writeArpSettings(this.file, file);
    this.stamp = null;
    this.touch();
    this.refresh();
    return file;
  }

  // For the site and central_debug: what is in force, where each part comes from, and the ranges.
  view() {
    this.refresh();
    return { file: this.file, fileSettings: { ...this.fileSettings }, base: { ...this.base }, settings: { ...this.target }, rejected: this.rejected, ranges: ARP_RANGES };
  }

  // Forget the timer, so the next refresh() looks at the file again (the tests, a write).
  touch() {
    this.checkedAt = -Infinity;
  }
}
