// What the tank's scripts share: the folders, SMAK (the kit), rig.json and the bones it gives.
import { readFileSync, existsSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
export const TANK = join(HERE, "..");
export const ROOT = join(TANK, "../../../..");
export const SRC = join(TANK, "source");
export const WORK = join(TANK, "work");
export const OUT = join(TANK, "../../ts/models/h9/strategy");
// SMAK: the SMAK_DIR variable, else the repository's SMAK submodule (empty until `git submodule update --init SMAK`), else the
// standalone checkout at C:\GITStorage\smak
const SMAK_DIR = [process.env.SMAK_DIR, join(ROOT, "SMAK"), "C:/GITStorage/smak"].find((p) => p && existsSync(join(p, "src/index.mjs")));
if (!SMAK_DIR) throw new Error("SMAK not found: set SMAK_DIR, or initialise the SMAK submodule");
export const K = await import(pathToFileURL(join(SMAK_DIR, "src/index.mjs")).href);

export const rig = JSON.parse(readFileSync(join(SRC, "rig.json"), "utf8"));
export const boneIndex = (name) => rig.bones.findIndex((b) => b.name === name);
export const worldOf = (name) => rig.bones[boneIndex(name)].at;
export const minus = (a, b) => a.map((v, k) => v - b[k]);
// the bones: each one's place from its parent, unturned at rest
export const BONES = rig.bones.map((b) => ({
  name: b.name,
  parent: b.parent === null ? -1 : boneIndex(b.parent),
  pos: b.parent === null ? b.at : minus(b.at, worldOf(b.parent)),
  rot: [0, 0, 0],
}));
export const BONE = Object.fromEntries(BONES.map((b, i) => [b.name, i]));
