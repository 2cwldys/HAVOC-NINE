// The Model Goldmine's new models (docs/GOLDMINE.txt, section 4): those that the archive on GitHub has and this release of the site does not.
// The archive's GitHub Action (tools/goldmine/update.py) lists and draws them on its branch goldmine-store; this looks there every half hour
// and keeps the list and the pictures in <dataDir>/modules/mods/goldmine-new/, so that visitors never ask GitHub for them. The page puts
// them before its own list, and goldmine.js lets the game install them.
//
// new.json: { format: 1, commit, models: [[name, folder, file, picture, bytes, cover, [[path, size, sha256, source?], ...], note]] }
//   cover   3 new, nobody has looked at it: grey until the visitor asks; 2 grey, no picture
//   note    0 can be installed; 1 the game comes with one of that name; 2 it cannot be installed

import fs from "node:fs";
import path from "node:path";
import { pathProblem } from "./rules.js";

const EVERY = 30 * 60 * 1000, FIRST = 60 * 1000;
const MAX_LIST = 4 * 1024 * 1024, MAX_PICTURE = 512 * 1024, MAX_MODELS = 5000;
const PICTURE = /^[0-9a-f]{12}(_s)?\.webp$/;
const text = (s, max) => typeof s === "string" && s.length > 0 && s.length <= max && !/[\u0000-\u001f\u007f]/.test(s);
const whole = (n) => Number.isSafeInteger(n) && n >= 0;

/** The rows of a new.json, or an Error: it comes from another host, so all of it is looked at. */
export function readNew(body) {
  const d = JSON.parse(body);
  if (d?.format !== 1 || !/^[0-9a-f]{40}$/.test(d.commit) || !Array.isArray(d.models) || d.models.length > MAX_MODELS) throw new Error("not a list of new models");
  const names = new Set();
  for (const m of d.models) {
    const [name, folder, file, picture, bytes, cover, files, note] = Array.isArray(m) ? m : [];
    const ok = text(name, 200) && !names.has(name) && text(folder, 200) && /^models\/player\/[^\\]+$/.test(folder) && !folder.split("/").includes("..") && text(file, 200) && !/[\\/]/.test(file)
      && typeof picture === "string" && (picture === "" || PICTURE.test(picture + ".webp")) && whole(bytes) && [2, 3].includes(cover) && [0, 1, 2].includes(note)
      && Array.isArray(files) && files.length > 0 && files.length <= 2
      && files.every((f) => Array.isArray(f) && (note || (!pathProblem(f[0]) && /^models\/player\//.test(f[0]))) && whole(f[1]) && /^[0-9a-f]{64}$/.test(f[2]));
    if (!ok) throw new Error("not a list of new models: " + JSON.stringify(m ?? null).slice(0, 120));
    names.add(name);
  }
  return d;
}

/** get(url, max): the bytes at an address, or null when there is nothing (404). */
export function createNew({ dir, store, get, log, every = EVERY, first = FIRST }) {
  const listFile = path.join(dir, "new.json");
  let list = { commit: "", models: [] }, body = "", busy = null;
  try {
    body = fs.readFileSync(listFile, "utf8");
    list = readNew(body);
  } catch (e) {
    body = "";
    if (e.code !== "ENOENT") log.warn("mods.goldmine_new", { error: e.message });
  }
  const put = (file, data) => {
    fs.writeFileSync(file + ".tmp", data);
    fs.renameSync(file + ".tmp", file);
  };

  // The list counts once all its pictures are here; when one is missing, what was there stays and the next look goes on.
  async function look() {
    const got = await get(store + "new/new.json", MAX_LIST);
    if (!got) return false;
    const now = got.toString("utf8");
    if (now === body) return false;
    const next = readNew(now);
    fs.mkdirSync(dir, { recursive: true });
    const want = new Set(next.models.filter((m) => m[3]).flatMap((m) => [m[3] + ".webp", m[3] + "_s.webp"]));
    const here = new Set(fs.readdirSync(dir));
    for (const name of want) {
      if (here.has(name)) continue;
      const pic = await get(store + "new/pics/" + name, MAX_PICTURE);
      if (!pic || pic.toString("latin1", 0, 4) !== "RIFF" || pic.toString("latin1", 8, 12) !== "WEBP") throw new Error("no picture " + name);
      put(path.join(dir, name), pic);
    }
    put(listFile, now);
    body = now;
    list = next;
    for (const f of fs.readdirSync(dir)) if (PICTURE.test(f) && !want.has(f)) fs.rmSync(path.join(dir, f), { force: true });
    log.info("mods.goldmine_new", { models: next.models.length, commit: next.commit });
    return true;
  }
  const refresh = () => (busy ??= look().catch((e) => { log.warn("mods.goldmine_new", { error: e.message }); return false; }).finally(() => { busy = null; }));

  let timer = every ? setTimeout(function again() { refresh(); timer = setTimeout(again, every); timer.unref(); }, first) : null;
  timer?.unref();
  return {
    refresh,
    list: () => list,
    /** The bytes of a picture, or null. */
    picture(name) {
      if (!PICTURE.test(name)) return null;
      try { return fs.readFileSync(path.join(dir, name)); } catch (e) { return null; }
    },
    stop() { clearTimeout(timer); },
  };
}
