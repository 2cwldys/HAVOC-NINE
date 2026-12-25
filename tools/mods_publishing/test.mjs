// node tools/mods_publishing/test.mjs [--copy]
// The publisher's scripts against the site's own rules, and the copy in the game's folder. --copy writes that copy and gamenames.txt again.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { pathProblem } from "../../h9web/modules/mods/rules.js";

const HERE = path.dirname(fileURLToPath(import.meta.url)), ROOT = path.resolve(HERE, "../..");
const GAME = path.join(ROOT, "H9XASH/mods_publishing"), NAMES = path.join(ROOT, "h9web/modules/mods/gamenames.txt");
const SHIPPED = ["README.txt", "gamenames.txt", "publish_a_mod.bat", "publish_a_mod.ps1", "publish_a_mod.sh", "vps_setup.sh"];
const text = (f) => (fs.existsSync(f) ? fs.readFileSync(f, "latin1").replace(/\r\n/g, "\n") : "");
let failed = 0;
const check = (ok, what) => { console.log((ok ? "ok    " : "FAIL  ") + what); if (!ok) failed++; };

if (process.argv.includes("--copy")) {
  fs.copyFileSync(NAMES, path.join(HERE, "gamenames.txt"));
  fs.mkdirSync(GAME, { recursive: true });
  for (const f of SHIPPED) {
    const crlf = /\.(bat|ps1|txt)$/.test(f), t = text(path.join(HERE, f));
    fs.writeFileSync(path.join(GAME, f), crlf ? t.replace(/\n/g, "\r\n") : t, "latin1");
  }
}
check(text(NAMES) === text(path.join(HERE, "gamenames.txt")), "gamenames.txt is the site's");
for (const f of SHIPPED) check(text(path.join(HERE, f)) && text(path.join(HERE, f)) === text(path.join(GAME, f)), "H9XASH/mods_publishing/" + f + " is the same");
for (const f of SHIPPED) check(!/[^\x00-\x7f]/.test(text(path.join(HERE, f))), f + " is plain ASCII");

const game = new Set(text(NAMES).split("\n").filter((l) => l && !l.startsWith("#")));
const ourWad = [...game].find((n) => n.endsWith(".wad")), ourMap = [...game].find((n) => n.endsWith(".bsp")), ourShip = [...game].find((n) => /^ships\/.+\.bsp$/.test(n)), ourCfg = [...game].find((n) => n.endsWith(".cfg"));
const PATHS = ["maps/night_market.bsp", "maps/night_market.txt", "maps/ships/myship.bsp", "maps/deep/er/a.txt", "maps/ships/a.cfg", "maps/" + ourShip, "maps/deep/" + ourMap, "maps/mapcycle.txt", "maps/a.wad", "maps/" + ourMap, "mapconfigs/night_market.cfg", "mapconfigs/deep/a.cfg",
  "mapconfigs/a.txt", "mapconfigs/" + ourCfg, "models/a/stall.mdl", "models/a/STALL2.MDL", "models/a.dll", "models/readme.txt", "sound/a.wav", "sound/a.mp3", "sound/a.ogg", "sound/a.flac", "sprites/a.spr",
  "materials/a.tga", "materials/a.png", "materials/a.jpg", "gfx/env/nightup.tga", "gfx/h9maps/a.bmp", "gfx/other/a.tga", "media/a.mp3", "media/a.wav", "night.wad", ourWad, "notes.txt", "server.cfg",
  "addons/a.amxx", "addons/a.sma", "x.zip", "models/a.pak", "models/a.pk3", "sound/a.so", "sound/a.exe", "models/(new) it's a&b, c!+-_.mdl", "models/a%s.mdl", "models/a#.mdl", "models/a[1].mdl", "models/a=b.mdl",
  "models/deltapatcher/a.mdl", "models/a. b.mdl", "models/noend", "models/ a.mdl", "config.rc", "models/" + "a".repeat(52) + ".mdl", "models/" + "a".repeat(53) + ".mdl"];
const wrong = (p) => {
  const own = p.toLowerCase().replace(/^(maps|mapconfigs)\//, "");
  return !!pathProblem(p) || (game.has(own) && (/^(maps|mapconfigs)\//i.test(p) || own.endsWith(".wad")));
};
const dir = fs.mkdtempSync(path.join(os.homedir(), ".h9modtest-"));
try {
  for (const p of PATHS) {
    const f = path.join(dir, p);
    fs.mkdirSync(path.dirname(f), { recursive: true });
    fs.writeFileSync(f, "x");
  }
  const expected = PATHS.filter(wrong).sort();
  const runs = process.platform === "win32"
    ? [["publish_a_mod.ps1", "powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", path.join(HERE, "publish_a_mod.ps1"), "-CheckOnly", "-Folder", dir]]]
    : [["publish_a_mod.sh", "bash", [path.join(HERE, "publish_a_mod.sh"), "--check", dir]]];
  const bash = "C:/Program Files/Git/bin/bash.exe";
  if (process.platform === "win32" && fs.existsSync(bash)) runs.push(["publish_a_mod.sh", bash, [path.join(HERE, "publish_a_mod.sh").replace(/\\/g, "/"), "--check", dir.replace(/\\/g, "/")]]);
  for (const [name, exe, args] of runs) {
    const r = spawnSync(exe, args, { encoding: "utf8", windowsHide: true });
    const said = r.stdout.split(/\r?\n/).filter((l) => /^ {2}\S/.test(l)).map((l) => l.slice(2)).filter((l) => PATHS.includes(l)).sort();
    const more = expected.filter((p) => !said.includes(p)), less = said.filter((p) => !expected.includes(p));
    check(r.status === 1 && !more.length && !less.length, name + " refuses the same " + expected.length + " of " + PATHS.length + " files as the site" + (more.length ? "; it lets through " + more.join(" | ") : "") + (less.length ? "; it refuses " + less.join(" | ") : ""));
    fs.renameSync(dir, dir + "-all");
    try {
      for (const p of PATHS.filter((q) => !wrong(q))) { fs.mkdirSync(path.dirname(path.join(dir, p)), { recursive: true }); fs.writeFileSync(path.join(dir, p), "x"); }
      const g = spawnSync(exe, args, { encoding: "utf8", windowsHide: true });
      check(g.status === 0, name + " passes a folder with nothing wrong in it");
    } finally {
      fs.rmSync(dir, { recursive: true, force: true });
      fs.renameSync(dir + "-all", dir);
    }
  }
} finally {
  fs.rmSync(dir, { recursive: true, force: true });
}
process.exit(failed ? 1 : 0);
