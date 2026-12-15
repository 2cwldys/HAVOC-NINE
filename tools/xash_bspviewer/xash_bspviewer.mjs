// Xash BSP Viewer: SMAK's map viewer (SMAK/cli/viewer) as a program of its own. It opens a compiled map, BSP2 and
// Xash3D's large maps among them, or a map's source (.map), and shows it in 3D in the browser: textured and lit,
// its entities as their models, walked through with the mouse and the keys. The page reloads when the file changes.
//
//   xash_bspviewer.exe [map.bsp | map.map] [--game <folder> ...] [--port 8099] [--no-open]
//   node tools/xash_bspviewer/xash_bspviewer.mjs ...          the same, from the repository
//
// With no map named, a window asks for one (Windows). A map dropped on the exe opens too. The textures and models
// are looked for in the map's own game folder (a map in <mod>/maps: the mod, and valve beside it), in any H9XASH
// over the map's folder or the program's, and in the folders given with --game. build.mjs makes the exe.
import { existsSync, readFileSync, statSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import { spawn, spawnSync } from "node:child_process";
import { createInterface } from "node:readline";
import { readBsp } from "../../SMAK/core/maps/bsp.mjs";
import { mapOwnFolders } from "../../SMAK/core/maps/wad.mjs";
import { readMap } from "../../SMAK/make/maps/source.mjs";
import { serveMapViewer } from "../../SMAK/cli/viewer/map-serve.mjs";

const NAME = "Xash BSP Viewer";
const PORT = 8099;
const isFolder = (path) => { try { return statSync(path).isDirectory(); } catch { return false; } };

/** The command line: the map, --game folders, --port, --no-open. */
function argsOf(list) {
  const out = { file: null, games: [], port: PORT, open: true };
  for (let i = 0; i < list.length; i++) {
    const a = list[i];
    if (a === "--game") out.games.push(list[++i]);
    else if (a === "--port") out.port = Number(list[++i]);
    else if (a === "--no-open") out.open = false;
    else if (a === "--help" || a === "-h") out.help = true;
    else if (a.startsWith("--")) throw new Error(`unknown option ${a}`);
    else out.file = a;
  }
  if (!Number.isInteger(out.port) || out.port < 1 || out.port > 65535) throw new Error("--port: a number from 1 to 65535");
  return out;
}

/** H9XASH's game folders over a folder: the first H9XASH (or a game root with ts and valve) among its parents. */
function gameOver(folder) {
  for (let at = resolve(folder), last = null; at !== last; last = at, at = dirname(at)) {
    for (const root of [join(at, "H9XASH"), at]) if (isFolder(join(root, "ts")) && isFolder(join(root, "valve"))) return [join(root, "ts"), join(root, "valve")];
  }
  return [];
}

/** Where the map's textures and models may be, the mod's own first, as the engine looks. */
function foldersFor(file, games) {
  const own = mapOwnFolders(file);
  const mod = own[1];
  const list = [...games, ...own, ...(mod ? [join(dirname(mod), "valve")] : []), ...gameOver(dirname(file)), ...gameOver(dirname(process.execPath))];
  return [...new Set(list.map((folder) => resolve(folder)))].filter(isFolder);
}

/** Windows' own window to choose a map; null when none is chosen or there is no such window here. */
function askForMap() {
  if (process.platform !== "win32") return null;
  const start = [...gameOver(process.cwd()), ...gameOver(dirname(process.execPath))].map((folder) => join(folder, "maps")).find(isFolder) ?? process.cwd();
  const script = [
    "Add-Type -AssemblyName System.Windows.Forms",
    "$d = New-Object System.Windows.Forms.OpenFileDialog",
    `$d.Title = '${NAME}: open a map'`,
    "$d.Filter = 'Maps (*.bsp;*.map)|*.bsp;*.map|All files (*.*)|*.*'",
    `$d.InitialDirectory = '${start.replace(/'/g, "''")}'`,
    "if ($d.ShowDialog() -eq 'OK') { [Console]::Out.Write($d.FileName) }",
  ].join("; ");
  const run = spawnSync("powershell.exe", ["-NoProfile", "-STA", "-Command", script], { encoding: "utf8", windowsHide: true });
  return run.status === 0 && run.stdout.trim() ? run.stdout.trim() : null;
}

/** The page opened in the person's browser. */
function openPage(url) {
  const [cmd, args] = process.platform === "win32" ? ["cmd.exe", ["/c", "start", "", url]] : process.platform === "darwin" ? ["open", [url]] : ["xdg-open", [url]];
  try { spawn(cmd, args, { detached: true, stdio: "ignore", windowsHide: true }).unref(); } catch { /* the address is printed */ }
}

/** Waits for Enter, so a window opened by a double-click stays to be read. */
const held = () => (process.stdin.isTTY ? new Promise((done) => { const rl = createInterface({ input: process.stdin }); console.log("Press Enter to close."); rl.once("line", () => { rl.close(); done(); }); }) : Promise.resolve());

async function main() {
  process.title = NAME;
  const args = argsOf(process.argv.slice(2)); // node and the script, or the program twice
  if (args.help) {
    console.log(`${NAME}: a compiled map (GoldSrc, Xash3D, BSP2) or a .map in 3D in the browser\n  xash_bspviewer [map.bsp | map.map] [--game <folder> ...] [--port ${PORT}] [--no-open]`);
    return;
  }
  const file = args.file ?? askForMap();
  if (!file) throw new Error("no map chosen: name one, or drop it on the program");
  if (!existsSync(file)) throw new Error(`no such file: ${file}`);
  for (const folder of args.games) if (!isFolder(folder)) throw new Error(`--game: no such folder: ${folder}`);
  const path = resolve(file);
  const source = /\.map$/i.test(path);
  const load = () => (source ? readMap(readFileSync(path, "utf8")) : readBsp(readFileSync(path)));
  const folders = foldersFor(path, args.games);
  console.log(`${NAME}: ${path}`);
  console.log(`  textures and models from: ${folders.length ? folders.join(", ") : "nowhere (they are drawn grey: --game <mod folder>)"}`);
  let port = args.port;
  for (;;) {
    try {
      await serveMapViewer({ load, files: [path], name: basename(path), options: { folders }, port });
      break;
    } catch (error) {
      if (!/is taken/.test(error.message) || port >= args.port + 30) throw error;
      port++;
    }
  }
  const url = `http://127.0.0.1:${port}/`;
  if (args.open) openPage(url);
  console.log(`  open ${url} in a browser if it did not open; close this window to stop`);
}

main().catch(async (error) => {
  console.error(`${NAME}: ${error.message}`);
  await held();
  process.exit(1);
});
