// Xash BSP Viewer: SMAK's map viewer (SMAK/cli/viewer) as a program of its own. It opens a compiled map, BSP2 and
// Xash3D's large maps among them, or a map's source (.map), and shows it in 3D in the browser: textured and lit,
// its entities as their models, walked through with the mouse and the keys. The page reloads when the file changes.
// It opens in the default browser. When that is Edge, Chrome or another Chromium browser, in a window of its own (an app:
// no tabs, no address bar), and closing that window ends the program. Firefox and others open it in a new window or tab,
// and the program runs until its console is closed.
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
import { tmpdir } from "node:os";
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

/**
 * Windows: the default browser's program, from the registry (the http link's choice), or null. Newer Windows 11 keeps that choice in
 * UserChoiceLatest\ProgId and leaves the older UserChoice as it was (often Edge), so UserChoiceLatest is read first.
 */
function defaultBrowser() {
  if (process.platform !== "win32") return null;
  const reg = (key, value) => {
    const run = spawnSync("reg.exe", ["query", key, ...(value ? ["/v", value] : ["/ve"])], { encoding: "utf8", windowsHide: true });
    return run.status === 0 ? (run.stdout.match(/REG_(?:EXPAND_)?SZ\s+(.*)/)?.[1]?.trim() ?? null) : null;
  };
  const http = "HKCU\\Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\http";
  const id = reg(`${http}\\UserChoiceLatest\\ProgId`, "ProgId") ?? reg(`${http}\\UserChoice`, "ProgId");
  const command = id && (reg(`HKCU\\Software\\Classes\\${id}\\shell\\open\\command`) ?? reg(`HKLM\\Software\\Classes\\${id}\\shell\\open\\command`));
  const exe = command?.match(/^"([^"]+)"/)?.[1] ?? command?.split(/\s+/)[0];
  return exe && existsSync(exe) ? exe : null;
}

// Browsers that open a page as an app window (--app), and browsers that take -new-window. Opera (and Opera GX) is Chromium but not
// one of them: with a profile of its own it shows its welcome page (GX Corner) rather than the app window, so the page opens in a new
// window of the user's own Opera (--new-window), as with any other browser.
const CHROMIUM = /^(msedge|chrome|chromium|brave|vivaldi|thorium|yandex)\.exe$/i;
const GECKO = /^(firefox|librewolf|waterfox|floorp|zen)\.exe$/i;
const OPERA = /^opera\.exe$/i;

/**
 * The viewer in the default browser. A Chromium browser opens it as a window of its own: resolves when that window is closed, that is
 * when the page stops asking for /version (it asks every second; `asked()` is the time it last did).
 * The program that was started ending says nothing: Opera's opera.exe is a launcher that starts the browser and ends at once, and a
 * browser already running with that profile takes the window over and ends the one started. Only when it ends and the page has not
 * asked within 20 seconds is the window taken to have failed: the page goes to a tab instead, and the program runs until its console
 * is closed, as with any other browser.
 */
function openWindow(url, asked) {
  const browser = defaultBrowser();
  const name = browser ? basename(browser) : "";
  if (CHROMIUM.test(name)) {
    // a profile of its own, so that the browser runs as a process of its own that ends when this window closes
    const profile = join(tmpdir(), "xash_bspviewer-window", name.replace(/\.exe$/i, ""));
    // kept from slowing down when hidden or behind other windows, so that a page that stops asking is a closed one
    const child = spawn(browser, [`--app=${url}`, `--user-data-dir=${profile}`, "--window-size=1440,900", "--no-first-run", "--no-default-browser-check",
      "--disable-features=Translate", "--disable-background-timer-throttling", "--disable-renderer-backgrounding", "--disable-backgrounding-occluded-windows"], { stdio: "ignore" });
    return new Promise((done) => {
      let exited = 0;
      const stop = () => clearInterval(look);
      const instead = () => { stop(); tab(url); console.log("  close this window to stop"); };
      const look = setInterval(() => {
        if (asked() && Date.now() - asked() > 10000) {
          stop();
          try { child.kill(); } catch {}
          done();
        } else if (!asked() && exited && Date.now() - exited > 20000) instead();
      }, 1000);
      child.once("error", instead);
      child.once("exit", () => { exited = Date.now(); });
    });
  }
  const own = GECKO.test(name) ? ["-new-window", url] : OPERA.test(name) ? ["--new-window", url] : null;
  if (own) {
    try {
      const child = spawn(browser, own, { detached: true, stdio: "ignore" });
      child.once("error", () => tab(url));
      child.unref();
    } catch { tab(url); }
  } else tab(url);
  console.log("  close this window to stop");
  return new Promise(() => {});
}

/** The default browser, a tab. */
function tab(url) {
  const [cmd, args] = process.platform === "win32" ? ["rundll32.exe", ["url.dll,FileProtocolHandler", url]] : process.platform === "darwin" ? ["open", [url]] : ["xdg-open", [url]];
  try { spawn(cmd, args, { detached: true, stdio: "ignore" }).unref(); } catch { /* the address is printed */ }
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
  let port = args.port, server;
  for (;;) {
    try {
      server = await serveMapViewer({ load, files: [path], name: basename(path), options: { folders }, port });
      break;
    } catch (error) {
      if (!/is taken/.test(error.message) || port >= args.port + 30) throw error;
      port++;
    }
  }
  const url = `http://127.0.0.1:${port}/`;
  console.log(`  ${url}  (any browser on this PC can open it too)`);
  if (!args.open) return console.log("  close this window to stop");
  console.log("  opening it in the default browser");
  let asked = 0;
  server?.on?.("request", (request) => { if (request.url.startsWith("/version")) asked = Date.now(); });
  await openWindow(url, () => asked);
  console.log("  the viewer's window is closed");
  process.exit(0);
}

main().catch(async (error) => {
  console.error(`${NAME}: ${error.message}`);
  await held();
  process.exit(1);
});
