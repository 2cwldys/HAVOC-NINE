// What Rustwater's scripts share: SMAK, the folders, the compilers, the textures.
//   H9_SMAK   SMAK's folder, when the repository's SMAK submodule is not checked out here (a second worktree): any SMAK
//             checkout at the submodule's commit. Default <repo>/SMAK.
//   H9_VHLT   the folder of our own compilers (sdhlt built: sdHLCSG_x64.exe ... and sdhlt.wad); default ../compilers-xash. They
//             take Xash3D's limits and write BSP2 (docs/XASH_MAPPING_LIMITATIONS.txt).
//   H9_GAME   the game folder whose ts/ and valve/ hold the stock textures; default <repo>/H9XASH.
import { dirname, join, resolve } from "node:path";
import { existsSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
export const HERE = dirname(fileURLToPath(import.meta.url));
export const REPO = resolve(HERE, "../..");
export const OUT = join(HERE, "out");
export const NAME = "h9_st_rustwater";
export const SKY = "h9rust";
export const GAME = resolve(process.env.H9_GAME ?? join(REPO, "H9XASH"));
export const SMAK = resolve(process.env.H9_SMAK ?? join(REPO, "SMAK"));
if (!existsSync(join(SMAK, "src/index.mjs"))) {
  console.error(`SMAK is not at ${SMAK}: check out the SMAK submodule, or set H9_SMAK to a SMAK checkout.`);
  process.exit(1);
}
export const K = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
export const M = K.maps;
export const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
export const VHLT = resolve(process.env.H9_VHLT ?? join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/Win64"));
const tool = existsSync(join(VHLT, "sdhlt.wad")) ? join(VHLT, "sdhlt.wad") : join(REPO, "export-map/compilers-xash/sdhlt-v1.3.1-xash/tools/sdhlt.wad");
/** The map's own textures (textures.mjs writes it; it is built, not kept in git). */
export const OWN_WAD = join(OUT, "h9rustwater.wad");
/** The wads a compile reads: the map's own and the compiler's tools (sky, clip, NULL). No other game's textures are worn. */
export const WADS = [OWN_WAD, tool];
