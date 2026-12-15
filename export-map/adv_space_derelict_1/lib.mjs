// What the derelict's scripts share: SMAK, the folders, the compilers (as adv_space_asteroid's lib.mjs).
//   H9_VHLT   the folder of our own compilers (the 2cwldys/sdhlt fork's xash kit: sdHLCSG_x64.exe ... and sdhlt.wad); default
//             ../compilers-xash. They take Xash3D's limits and write BSP2 (docs/XASH_MAPPING_LIMITATIONS.txt).
import { dirname, join, resolve } from "node:path";
import { existsSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
export const HERE = dirname(fileURLToPath(import.meta.url));
export const REPO = resolve(HERE, "../..");
export const OUT = join(HERE, "out");
export const NAME = "adv_space_derelict_1";
/** Its own sky (sky.mjs: a dim red sun, a pale planet below, the wreck's debris): out/gfx/env, installed to H9XASH/ts/gfx/env. */
export const SKY = "h9derelict";
export const GAME = resolve(process.env.H9_GAME ?? join(REPO, "H9XASH"));
export const K = await import(pathToFileURL(join(REPO, "SMAK/src/index.mjs")).href);
export const M = K.maps;
export const S = await import(pathToFileURL(join(REPO, "SMAK/make/maps/source.mjs")).href);
export const VHLT = resolve(process.env.H9_VHLT ?? join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/Win64"));
const tool = existsSync(join(VHLT, "sdhlt.wad")) ? join(VHLT, "sdhlt.wad") : join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/sdhlt.wad");
export const WADS = [join(HERE, "h9derelict.wad"), join(REPO, "export-map/h9_tsrp_hive/wads/h9port.wad"), join(REPO, "export-map/h9_tsrp_hive/wads/paradise_missing.wad"),
  join(GAME, "ts/specialists.wad"), join(GAME, "valve/halflife.wad"), tool];
