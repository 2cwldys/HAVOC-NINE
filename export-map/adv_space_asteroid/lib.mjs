// What the asteroid's scripts share: SMAK, the folders, the compilers.
//   H9_VHLT   the folder of our own compilers (the sdhlt submodule built: sdHLCSG_x64.exe ... and sdhlt.wad); default
//             ../compilers-xash. They take Xash3D's limits and write BSP2 (docs/XASH_MAPPING_LIMITATIONS.txt).
import { dirname, join, resolve } from "node:path";
import { existsSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
export const HERE = dirname(fileURLToPath(import.meta.url));
export const REPO = resolve(HERE, "../..");
export const OUT = join(HERE, "out");
export const NAME = "adv_space_asteroid";
export const SKY = "h9aster";
export const GAME = resolve(process.env.H9_GAME ?? join(REPO, "H9XASH"));
export const K = await import(pathToFileURL(join(REPO, "SMAK/src/index.mjs")).href);
export const M = K.maps;
export const S = await import(pathToFileURL(join(REPO, "SMAK/make/maps/source.mjs")).href);
export const VHLT = resolve(process.env.H9_VHLT ?? join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/Win64"));
const tool = existsSync(join(VHLT, "sdhlt.wad")) ? join(VHLT, "sdhlt.wad") : join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/sdhlt.wad");
export const WADS = [join(HERE, "h9asteroid.wad"), join(REPO, "export-map/h9_tsrp_hive/wads/h9port.wad"), join(REPO, "export-map/h9_tsrp_hive/wads/paradise_missing.wad"),
  join(GAME, "ts/specialists.wad"), join(GAME, "valve/halflife.wad"), tool];
