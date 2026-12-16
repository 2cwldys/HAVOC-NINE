// Where msscript's tools find what is not in this folder: one place for every default, so that no tool carries a
// machine's own paths. Each value comes from, in order: the environment variable of the same name, then
// msscript/paths.local.json (git-ignored: a machine's own folders, e.g. {"HL_DIR": "D:/Steam/steamapps/common/Half-Life"}),
// then the default below, which is relative to this repository where it can be.
//   import { paths, scriptDirs } from "<msscript>/paths.mjs"
//   node msscript/paths.mjs [NAME]        prints every value (or one: for a shell script)
//
//   SMAK_DIR       SMAK, the model and map tool (the repository's SMAK submodule: git submodule update --init SMAK)
//   SMAK_FORGE     a SMAK checkout with packs/forge (the map forge), for the strike maps; SMAK_DIR when it has the pack
//   HL_DIR         Half-Life, with Master Sword Classic installed as its msc folder (Classic's models, sprites, sounds)
//   MSC_MODELS     Classic's models (default HL_DIR/msc/models)
//   H9_GAME        a HAVOC 9 game folder with ts and valve (default the repository's H9XASH)
//   TS_MODELS      TS's own models, read by the item models' builds (default H9_GAME/ts/models)
//   VHLT_DIR       the map compilers (hlcsg, hlbsp, hlvis, hlrad), for the map builds; no default
//   H9_HEAVY_LOCK  the heavy-job lock file (the repository's tools use the same variable and default)
//   MSSCRIPT_SCRIPT_DIRS  more script folders, searched before msscript's own (separated by the system's path
//                  delimiter, ";" on Windows), e.g. a working copy of a script being changed
//   PREVIEWS       where the model builds draw their previews (default msscript/build/previews, git-ignored)
import { existsSync, readFileSync } from "node:fs";
import { join, resolve, dirname, delimiter } from "node:path";
import { fileURLToPath } from "node:url";
import { lockFile as heavyLockFile } from "../export-map/heavy.mjs";

export const ROOT = dirname(fileURLToPath(import.meta.url));
const local = existsSync(join(ROOT, "paths.local.json")) ? JSON.parse(readFileSync(join(ROOT, "paths.local.json"), "utf8")) : {};
const pick = (name, dflt) => process.env[name] || local[name] || dflt;

const SMAK_DIR = resolve(pick("SMAK_DIR", join(ROOT, "../SMAK")));
const HL_DIR = resolve(pick("HL_DIR", "C:/Program Files (x86)/Steam/steamapps/common/Half-Life"));
const H9_GAME = resolve(pick("H9_GAME", join(ROOT, "../H9XASH")));
export const paths = {
  ROOT,
  SMAK_DIR,
  SMAK_FORGE: resolve(pick("SMAK_FORGE", existsSync(join(SMAK_DIR, "packs/forge")) ? SMAK_DIR : join(ROOT, "../../smak-wt/forge"))),
  HL_DIR,
  MSC_MODELS: resolve(pick("MSC_MODELS", join(HL_DIR, "msc/models"))),
  H9_GAME,
  TS_MODELS: resolve(pick("TS_MODELS", join(H9_GAME, "ts/models"))),
  VHLT_DIR: pick("VHLT_DIR", ""),
  H9_HEAVY_LOCK: pick("H9_HEAVY_LOCK", heavyLockFile()), // export-map/heavy.mjs: the one heavy-job lock
  PREVIEWS: resolve(pick("PREVIEWS", join(ROOT, "build/previews"))),
};
// SMAK's map compile reads VHLT_DIR from the environment
if (paths.VHLT_DIR && !process.env.VHLT_DIR) process.env.VHLT_DIR = paths.VHLT_DIR;

// The scripts, searched in this order: a folder named in MSSCRIPT_SCRIPT_DIRS; msscript/scripts (ours: H9's monsters,
// items, player and chests, and Classic's scripts we changed); msscript/scripts-classic (Classic's own scripts that ours
// include, unchanged: see its README.txt)
export const scriptDirs = [
  ...pick("MSSCRIPT_SCRIPT_DIRS", "").split(delimiter).filter(Boolean).map((d) => resolve(d)),
  join(ROOT, "scripts"),
  join(ROOT, "scripts-classic"),
];

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const name = process.argv[2];
  if (name) console.log(name === "scriptDirs" ? scriptDirs.join(delimiter) : paths[name] ?? "");
  else { for (const [k, v] of Object.entries(paths)) console.log(`${k}=${v}`); console.log(`scriptDirs=${scriptDirs.join(delimiter)}`); }
}
