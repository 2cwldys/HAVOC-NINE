// What the safe asteroid's scripts share: SMAK, the folders, the compilers, the wads. The rock shapes (kit.mjs) are the dangerous asteroid's.
//   H9_VHLT   the folder of our own compilers (the sdhlt submodule built); default ../compilers-xash. BSP2 with Xash3D's limits.
import { dirname, join, resolve } from "node:path";
import { existsSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
export const HERE = dirname(fileURLToPath(import.meta.url));
export const REPO = resolve(HERE, "../..");
export const OUT = join(HERE, "out");
export const NAME = "adv_space_safeasteroid";
export const SKY = "h9safe";
export const GAME = resolve(process.env.H9_GAME ?? join(REPO, "H9XASH"));
export const K = await import(pathToFileURL(join(REPO, "SMAK/src/index.mjs")).href);
export const M = K.maps;
export const S = await import(pathToFileURL(join(REPO, "SMAK/make/maps/source.mjs")).href);
export const VHLT = resolve(process.env.H9_VHLT ?? join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/Win64"));
const tool = existsSync(join(VHLT, "sdhlt.wad")) ? join(VHLT, "sdhlt.wad") : join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/sdhlt.wad");
// its own (signs, the forcefield), the dangerous asteroid's (rock, crystals, bay numbers 3 and 4), the hive's port (pads, glass, numbers 1 and 2)
export const WADS = [join(HERE, "h9safeast.wad"), join(REPO, "export-map/adv_space_asteroid/h9asteroid.wad"), join(REPO, "export-map/h9_tsrp_hive/wads/h9port.wad"),
  join(REPO, "export-map/h9_tsrp_hive/wads/paradise_missing.wad"), join(GAME, "ts/specialists.wad"), join(GAME, "valve/halflife.wad"), tool];
