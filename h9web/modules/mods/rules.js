// What a mod may be: the rules of docs/MODS_BRIDGE.txt (section 7) and of DeltaPatcher's manifest.json (its docs/FORMAT.md), checked at
// every release. The game checks the same again before it installs. Nothing here reaches out to the network (store.js does).

import crypto from "node:crypto";
import { publicKey } from "./signed.js";

export const TYPES = Object.freeze({ map: "Map", model: "Model", sound: "Sound", sprite: "Sprite", texture: "Texture", music: "Music", pack: "Pack" });
export const SHELVES = Object.freeze({ finished: "Finished", progress: "In progress" });
export const MAX_MANIFEST = 2 * 1024 * 1024;
export const MAX_FILES = 20000;

const PICTURES = [".tga", ".png", ".bmp"]; // the game reads no .jpg
const FOLDERS = [
  ["maps/", [".bsp", ".txt"]], ["mapconfigs/", [".cfg"]], ["models/", [".mdl"]], ["sound/", [".wav", ".mp3", ".ogg"]], ["sprites/", [".spr"]],
  ["materials/", PICTURES], ["gfx/env/", PICTURES], ["gfx/h9maps/", PICTURES], ["media/", [".mp3", ".ogg"]],
];
const DEVICE = /^(con|prn|aux|nul|com[1-9\u00b9\u00b2\u00b3]|lpt[1-9\u00b9\u00b2\u00b3]|conin\$|conout\$)$/i;
const WHY = {
  ".dll": "Programs are not allowed.", ".exe": "Programs are not allowed.", ".so": "Programs are not allowed.",
  ".amxx": "Server plugins are not allowed.", ".sma": "Server plugins are not allowed.",
  ".cfg": "Config files go in mapconfigs, named after their map: mapconfigs/<map>.cfg.", ".rc": "Config files are not allowed: the game would run them.",
  ".pak": "Archives are not allowed. Release the files themselves.", ".pk3": "Archives are not allowed. Release the files themselves.",
  ".zip": "Archives are not allowed. Release the files themselves.",
};

/**
 * Whether a game of this version is one the mod says it fits: made for it, or older than it and good up to it. A letter names a patch of a
 * version, 1.75b: the same game mended. A mod made for 1.75b fits every later patch of 1.75, one made for 1.75 all of them; and a game that
 * says 1.75 alone may have any (up to 1.75e none told its letter).
 */
export function fits(game, madeFor, worksTo) {
  if (!madeFor) return false;
  const c = compareVersions(game, madeFor);
  if (c === 0) return !letterOf(game) || letterOf(game) >= letterOf(madeFor);
  return c > 0 && !!worksTo && compareVersions(game, worksTo) <= 0;
}
const letterOf = (v) => (/[a-z]$/.exec(String(v)) || [""])[0];

/** Why this path may not be in a mod, or null. */
export function pathProblem(path) {
  if (typeof path !== "string" || !path) return "It has no name.";
  if (path.length > 63) return "The path is longer than 63 characters.";
  if (!/^[A-Za-z0-9_\-.+()!'&, /]+$/.test(path)) return "The path may hold letters, digits, spaces and _ - . + ( ) ! ' & , only.";
  for (const part of path.split("/")) {
    if (!part || part === "." || part === "..") return "The path has an empty, . or .. part.";
    if (part.startsWith(" ")) return "A part of the path begins with a space.";
    if (/[. ]$/.test(part)) return "A part of the path ends in a dot or a space.";
    if (DEVICE.test(part.split(".")[0].trim())) return "A part of the path is a name Windows keeps for itself.";
    if (/^\.?deltap(atcher|~1)$/i.test(part)) return "A part of the path is a name DeltaPatcher keeps for itself.";
  }
  const low = path.toLowerCase();
  const dot = low.lastIndexOf(".");
  const ext = dot > low.lastIndexOf("/") ? low.slice(dot) : "";
  // a map's own config, run when that map starts in a game its player hosts: whatever is in it
  if (/^mapconfigs\/.+\.cfg$/.test(low)) return null;
  if (WHY[ext]) return WHY[ext];
  if (low === "maps/mapcycle.txt") return "A map cycle can carry server commands, so it is not allowed.";
  if (!low.includes("/")) return ext === ".wad" ? null : "Only .wad files may lie outside a folder.";
  // folders inside these are the maker's own business (maps/ships holds the ships of the sub-BSP system): the kind of file is what counts
  const at = FOLDERS.find(([dir]) => low.startsWith(dir));
  if (!at) return "Mods hold files in maps, mapconfigs, models, sound, sprites, materials, gfx/env, gfx/h9maps and media only.";
  return at[1].includes(ext) ? null : "In " + at[0] + " only " + at[1].join(", ") + " files are allowed.";
}

export const sha256 = (bytes) => crypto.createHash("sha256").update(bytes).digest("hex");

/**
 * A release's manifest.json: { problems, more, files, bytes, replaces, name, version, published (unix seconds), notes, list }. problems is what must be mended
 * (none: it may be submitted), at most 50 of them, more is how many are not named. names: the game's own maps and .wad files (gamenames.txt), official:
 * every path of the game, both in lower case, or empty.
 */
export function checkManifest(text, { names = new Set(), official = new Set() } = {}) {
  const bad = (message) => ({ problems: [{ path: null, message }], more: 0, files: 0, bytes: 0, replaces: 0, name: "", version: "", published: 0, notes: "", list: [] });
  if (typeof text !== "string" || !text.trim()) return bad("There is no manifest.json.");
  if (Buffer.byteLength(text) > MAX_MANIFEST) return bad("The manifest is larger than 2 MB.");
  let m;
  try {
    m = JSON.parse(text);
  } catch (e) {
    return bad("This is not a manifest.json: it is not valid JSON.");
  }
  if (!m || typeof m !== "object" || m.format !== 1 || !Array.isArray(m.files)) return bad("This is not a DeltaPatcher manifest.json (format 1).");
  if (!m.files.length) return bad("The release holds no files.");
  if (m.files.length > MAX_FILES) return bad("The release holds more than " + MAX_FILES + " files.");
  const problems = [];
  let more = 0;
  const problem = (path, message) => (problems.length < 50 ? problems.push({ path: path === null ? null : String(path).slice(0, 120), message }) : more++);
  const seen = new Map(), folders = new Set();
  const list = [];
  let bytes = 0, replaces = 0;
  for (const f of m.files) {
    const path = f && typeof f === "object" ? f.path : null;
    const why = pathProblem(path);
    if (why) {
      problem(path === null || path === undefined ? "(no path)" : path, why);
      continue;
    }
    const low = path.toLowerCase();
    if (typeof f.sha256 !== "string" || !/^[0-9a-f]{64}$/.test(f.sha256)) problem(path, "It has no valid SHA-256.");
    if (!Number.isSafeInteger(f.size) || f.size < 0) problem(path, "It has no valid size.");
    if (seen.has(low)) problem(path, "It is in the release twice (upper and lower case count as the same).");
    seen.set(low, path);
    for (let i = low.indexOf("/"); i > 0; i = low.indexOf("/", i + 1)) folders.add(low.slice(0, i));
    const own = low.replace(/^(maps|mapconfigs)\//, ""); // as gamenames.txt has it: ts_lobby.bsp, ships/cargoship.bsp
    if ((/^(maps|mapconfigs)\//.test(low) || low.endsWith(".wad")) && (names.has(own) || official.has(low))) {
      problem(path, "The game has a " + (low.endsWith(".bsp") ? "map" : low.endsWith(".wad") ? "texture file" : low.endsWith(".cfg") ? "map config" : "map text") + " of this name. Give yours another one, or players could no longer join servers.");
    } else if (official.has(low)) replaces++;
    bytes += Number.isSafeInteger(f.size) ? f.size : 0;
    list.push({ path, sha256: f.sha256, size: f.size });
  }
  for (const [low, path] of seen) if (folders.has(low)) problem(path, "It is a file and a folder of the same name.");
  if (!Number.isSafeInteger(bytes)) problem(null, "The sizes do not add up.");
  const name = isGameText(m.name, 60) ? m.name : "", version = isGameText(m.version, 32) ? m.version : "";
  if (!name) problem(null, "The name set in DeltaPatcher must be 1 to 60 plain letters, digits and signs, without \" % ; ^ \\ and $.");
  if (!version) problem(null, "The version set in DeltaPatcher must be 1 to 32 plain characters, such as 1.2.");
  const when = typeof m.published === "string" && /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(\.\d+)?Z$/.test(m.published) ? Math.floor(Date.parse(m.published) / 1000) : NaN;
  if (!Number.isSafeInteger(when)) problem(null, "The manifest does not say when it was released.");
  const notes = m.project && typeof m.project === "object" && typeof m.project.notes === "string" ? m.project.notes.slice(0, 4000) : "";
  return { problems, more, files: list.length, bytes, replaces, name, version, published: when || 0, notes, list };
}

/** What changed between two releases, by path: { added, changed, removed }, each a list of paths. */
export function compare(before, after) {
  const was = new Map(before.map((f) => [f.path.toLowerCase(), f.sha256]));
  const is = new Map(after.map((f) => [f.path.toLowerCase(), f.sha256]));
  return {
    added: after.filter((f) => !was.has(f.path.toLowerCase())).map((f) => f.path),
    changed: after.filter((f) => was.has(f.path.toLowerCase()) && was.get(f.path.toLowerCase()) !== f.sha256).map((f) => f.path),
    removed: before.filter((f) => !is.has(f.path.toLowerCase())).map((f) => f.path),
  };
}

/** The files of a release beside those of an earlier one (or null), for people: { path, size, is, was }. is: added, changed (was: its size before),
 *  removed, or nothing for a file that stayed the same. What changed comes first. */
export function fileList(before, after) {
  const low = (f) => f.path.toLowerCase(), was = new Map((before || []).map((f) => [low(f), f])), is = new Set(after.map(low));
  const all = after.map((f) => {
    const b = was.get(low(f));
    return { path: f.path, size: f.size, ...(!before || (b && b.sha256 === f.sha256) ? {} : b ? { is: "changed", was: b.size } : { is: "added" }) };
  }).concat((before || []).filter((f) => !is.has(low(f))).map((f) => ({ path: f.path, size: f.size, is: "removed" })));
  return all.sort((a, b) => !a.is - !b.is || (a.path < b.path ? -1 : 1));
}

/**
 * The signature DeltaPatcher laid beside a release (sigs/<hash>.sig): { key } (the author's publisher key, a publicKey) when it is a valid
 * one for exactly this manifest, { error } otherwise. The same check as DeltaPatcher's signing.check_sig.
 */
export function checkMakerSignature(text, manifestText) {
  let s = null;
  try {
    s = JSON.parse(text);
  } catch (e) { /* said below */ }
  const m = s && typeof s === "object" && typeof s.key === "string" ? /^ed25519:([A-Za-z0-9+/]{43}=)$/.exec(s.key) : null;
  const pub = m ? publicKey(m[1]) : null;
  if (!pub || s.format !== 1 || s.alg !== "ed25519" || typeof s.signature !== "string" || !/^[A-Za-z0-9+/]{86}==$/.test(s.signature)) return { error: "The release's signature is not one of DeltaPatcher's." };
  const bytes = Buffer.from(manifestText, "utf8");
  if (s.manifest_sha256 !== sha256(bytes) || !crypto.verify(null, bytes, pub.key, Buffer.from(s.signature, "base64"))) return { error: "The release's signature does not fit its manifest.json. Release it again." };
  return { key: pub };
}

/** What the first bytes of a file say against its name, or null. head: its first 64 bytes, or all of it when it is shorter. */
export function headProblem(path, head) {
  const at = (text, i = 0) => head.length >= i + text.length && head.toString("latin1", i, i + text.length) === text;
  if (!head.length) return "It is empty.";
  if (at("MZ") || at("\x7fELF") || at("#!")) return "It is a program, whatever its name says.";
  if (at("PK\x03\x04") || at("Rar!") || at("7z\xbc\xaf") || at("PACK")) return "It is an archive, whatever its name says.";
  const ok = {
    ".bsp": () => head.length >= 4 && [30, 31].includes(head.readUInt32LE(0)),
    ".mdl": () => at("IDST") || at("IDSQ"),
    ".spr": () => at("IDSP"),
    ".wav": () => at("RIFF") && at("WAVE", 8),
    ".mp3": () => at("ID3") || (head.length >= 2 && head[0] === 0xff && (head[1] & 0xe0) === 0xe0),
    ".ogg": () => at("OggS"),
    ".png": () => at("\x89PNG\r\n\x1a\n"),
    ".bmp": () => at("BM"),
    ".tga": () => head.length >= 18 && head[1] <= 1 && [1, 2, 3, 9, 10, 11].includes(head[2]) && [8, 15, 16, 24, 32].includes(head[16]),
    ".wad": () => at("WAD3") || at("WAD2"),
    ".cfg": () => !head.some((b) => b < 9 || (b > 13 && b < 32)),
    ".txt": () => !head.some((b) => b < 9 || (b > 13 && b < 32)),
  }[path.slice(path.lastIndexOf(".")).toLowerCase()];
  return ok && ok() ? null : "What is in it is not what its name says.";
}

/** The address of a release as the game uses it, or { error }. https, a public name, no user, port, query or fragment. */
export function storeAddress(raw) {
  const error = "Give the address of the folder your release is in, such as https://mods.example.net/night-market/";
  if (typeof raw !== "string" || !raw.trim() || raw.length > 300) return { error };
  let u;
  try {
    u = new URL(raw.trim());
  } catch (e) {
    return { error };
  }
  if (u.protocol !== "https:") return { error: "The address must begin with https://" };
  if (u.username || u.password || u.port || u.search || u.hash) return { error: "Leave out names, passwords, ports, ? and # from the address." };
  if (!/^(?=.{4,253}$)([a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z][a-z0-9-]{0,61}[a-z0-9]$/.test(u.hostname) || /\.(local|localhost|internal|lan|home|arpa|test|invalid|example)$/.test(u.hostname)) {
    return { error: "The address must be a public web host with a name." };
  }
  let path = u.pathname.replace(/\/(manifest\.json)?$/, "") + "/";
  if (/%|\\|\/\//.test(path)) return { error };
  return { url: "https://" + u.hostname + path, host: u.hostname };
}

/** A maker's own page for the mod, or null when none is given, or { error }. */
export function pageAddress(raw) {
  if (raw === undefined || raw === null || raw === "") return { url: null };
  let u = null;
  try {
    if (typeof raw === "string" && raw.length <= 300) u = new URL(raw.trim());
  } catch (e) { /* said below */ }
  if (!u || u.protocol !== "https:" || u.username || u.password) return { error: "The link must begin with https://" };
  return { url: u.href };
}

// A text the game shows or a line of a signed text holds: plain ASCII without " % ; ^ \ $ and control characters.
export const gameText = (s, max) => String(s).normalize("NFKD").replace(/[\u2018\u2019]/g, "'").replace(/[\u2013\u2014]/g, "-").replace(/[^\x20-\x7e]|["%;^\\$]/g, "").replace(/\s+/g, " ").trim().slice(0, max).trim();
export const isGameText = (s, max) => typeof s === "string" && s.length > 0 && s.length <= max && gameText(s, max) === s;

/** A game version, "1.74", "1.74.2" or with the letter of a patch "1.74b", or null. */
export function gameVersion(raw) {
  return typeof raw === "string" && /^\d{1,3}(\.\d{1,3}){1,2}[a-z]?$/i.test(raw.trim()) ? raw.trim().toLowerCase() : null;
}
/** -1, 0 or 1: by number parts, so 1.73 is newer than 1.9. A patch's letter does not count. */
export function compareVersions(a, b) {
  const x = String(a).split(".").map(parseFloat), y = String(b).split(".").map(parseFloat);
  for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) < (y[i] || 0) ? -1 : 1;
  return 0;
}
