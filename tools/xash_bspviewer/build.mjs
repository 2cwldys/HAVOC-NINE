// Makes the Xash BSP Viewer one program file: Node's own executable with the viewer and the parts of SMAK it uses
// inside it (Node's single executable applications), so it runs on a PC with neither Node nor the repository.
//
//   node tools/xash_bspviewer/build.mjs [--out <file>]     dist/xash_bspviewer.exe (xash_bspviewer elsewhere), from this Node
//
// Needs Node 25.5 or later (--build-sea). The program is about 100 MB: Node itself. No package is fetched: the modules
// are SMAK's files as they are, kept in the program and loaded from it by a module hook (boot.cjs, written here).
// The exe is made for the system it is built on.
import { mkdirSync, readFileSync, rmSync, writeFileSync, existsSync, statSync } from "node:fs";
import { dirname, join, relative, resolve } from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const REPO = resolve(HERE, "../..");
const ENTRY = join(HERE, "xash_bspviewer.mjs");
const WORK = join(HERE, "build");
const DIST = join(HERE, "dist");
const named = process.argv.indexOf("--out");
const OUT = named > 0 ? resolve(process.argv[named + 1]) : join(DIST, process.platform === "win32" ? "xash_bspviewer.exe" : "xash_bspviewer"); // --out: elsewhere, while the old one runs
const key = (file) => relative(REPO, file).split("\\").join("/");

const [major, minor] = process.versions.node.split(".").map(Number);
if (major < 25 || (major === 25 && minor < 5)) throw new Error(`Node ${process.versions.node}: 25.5 or later is needed (--build-sea)`);

// every module the viewer imports, by their relative imports from the entry
const modules = new Map();
const todo = [ENTRY];
while (todo.length) {
  const file = todo.pop();
  if (modules.has(file)) continue;
  if (!existsSync(file)) throw new Error(`imported and missing: ${key(file)}`);
  const text = readFileSync(file, "utf8");
  modules.set(file, text);
  for (const m of text.matchAll(/(?:^|\n)\s*(?:import|export)\s[^;]*?\sfrom\s+["'](\.{1,2}\/[^"']+)["']|(?:^|\n)\s*import\s+["'](\.{1,2}\/[^"']+)["']/g))
    todo.push(resolve(dirname(file), m[1] ?? m[2]));
  if (/^\s*(?:const|let|var)?[^\n(]*\bawait\s/m.test(text.split("\n").filter((line) => !/^\s/.test(line)).join("\n")))
    throw new Error(`${key(file)} awaits at its top: a module in the program cannot`);
}

// the page the server sends, read from beside map-serve.mjs on disk: in the program it is one of its assets
const SERVE = join(REPO, "SMAK/cli/viewer/map-serve.mjs");
const PAGE = join(REPO, "SMAK/cli/viewer/map.html");
const READ = 'readFileSync(join(HERE, "map.html"))';
const served = modules.get(SERVE);
if (!served || served.split(READ).length !== 2) throw new Error(`SMAK/cli/viewer/map-serve.mjs no longer reads its page as ${READ}: build.mjs must learn the new way`);
modules.set(SERVE, served.replace(READ, `globalThis.__xashBspViewerAsset(${JSON.stringify(key(PAGE))})`));

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });
mkdirSync(dirname(OUT), { recursive: true });
const assets = {};
for (const [file, text] of modules) {
  const copy = join(WORK, "files", key(file));
  mkdirSync(dirname(copy), { recursive: true });
  writeFileSync(copy, text);
  assets[key(file)] = copy;
}
assets[key(PAGE)] = PAGE;

writeFileSync(join(WORK, "boot.cjs"), `// Written by build.mjs. The program's modules are its assets, under a folder that is nowhere on disk.
const sea = require("node:sea");
const { registerHooks, createRequire } = require("node:module");
const { pathToFileURL } = require("node:url");
const path = require("node:path");
const ROOT = path.resolve("/__xash_bspviewer__");
const PREFIX = pathToFileURL(ROOT).href + "/";
globalThis.__xashBspViewerAsset = (name) => Buffer.from(sea.getAsset(name));
registerHooks({
  resolve(specifier, context, next) {
    if (specifier.startsWith(ROOT)) return { url: pathToFileURL(specifier).href, format: "module", shortCircuit: true };
    if (context.parentURL?.startsWith(PREFIX) && /^\\.{1,2}\\//.test(specifier))
      return { url: new URL(specifier, context.parentURL).href, format: "module", shortCircuit: true };
    return next(specifier, context);
  },
  load(url, context, next) {
    if (url.startsWith(PREFIX)) return { format: "module", source: sea.getAsset(decodeURIComponent(url.slice(PREFIX.length)), "utf8"), shortCircuit: true };
    return next(url, context);
  },
});
createRequire(path.join(ROOT, "boot.cjs"))(path.join(ROOT, ${JSON.stringify(key(ENTRY))}));
`);

const config = join(WORK, "sea.json");
writeFileSync(config, JSON.stringify({ main: join(WORK, "boot.cjs"), output: OUT, disableExperimentalSEAWarning: true, useCodeCache: false, useSnapshot: false, assets }, null, 1));
const run = spawnSync(process.execPath, ["--build-sea", config], { stdio: "inherit" });
if (run.status !== 0) throw new Error("node --build-sea failed");
console.log(`${relative(REPO, OUT)}: ${(statSync(OUT).size / 1048576).toFixed(1)} MB, ${modules.size} modules and the page inside`);
