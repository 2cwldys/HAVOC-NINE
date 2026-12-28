// Builds msscript with clang-cl and lld-link (or Visual Studio's link) for 32-bit Windows (the MSVC ABI, as Metamod and H9's own plugins).
//   node build.mjs harness         build/msharness.exe: the interpreter with no game, for the language tests
//   node build.mjs plugin          build/msscript_mm.dll: the Metamod plugin
//   node build.mjs check <file>    compile one source file only, every error listed
//   --clean                        rebuild everything
// Needs LLVM (clang-cl; LLVM_BIN overrides), Visual Studio's x86 C++ libraries and the Windows SDK. Without lld-link.exe in LLVM's folder Visual Studio's
// link.exe links. LLVM is looked for in LLVM_BIN, C:\Program Files\LLVM\bin, D:\temp\llvm\*\bin and %LOCALAPPDATA%\h9-llvm\*\bin; when none has
// clang-cl.exe, ..\tools\get-llvm.ps1 fetches the pinned release once (about 270 MB) and the build goes on with it.
import { readdirSync, existsSync, mkdirSync, statSync, rmSync, writeFileSync } from "node:fs";
import { join, resolve, dirname, basename } from "node:path";
import { spawn, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import os from "node:os";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "build");
// LLVM: the first folder that has clang-cl.exe; none: tools/get-llvm.ps1 fetches it, then it is looked for again
const llvmCandidates = () => {
  const list = [];
  if (process.env.LLVM_BIN) list.push(process.env.LLVM_BIN);
  list.push("C:/Program Files/LLVM/bin");
  for (const root of ["D:/temp/llvm", join(process.env.LOCALAPPDATA ?? "", "h9-llvm")]) {
    if (!existsSync(root)) continue;
    for (const v of readdirSync(root).sort((a, b) => b.localeCompare(a, undefined, { numeric: true }))) list.push(join(root, v, "bin"));
  }
  return list;
};
const findLlvm = () => llvmCandidates().find((d) => existsSync(join(d, "clang-cl.exe")));
let LLVM = findLlvm();
if (!LLVM && process.argv[2] && process.argv[2] !== "--help") {
  const script = join(HERE, "..", "tools", "get-llvm.ps1");
  console.log("LLVM (clang-cl) is not on this machine: " + script + " fetches it");
  const shell = ["pwsh", "powershell"].find((s) => spawnSync(s, ["-NoProfile", "-Command", "exit 0"]).status === 0);
  const r = shell ? spawnSync(shell, ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script], { stdio: "inherit" }) : { status: 1 };
  LLVM = r.status === 0 ? findLlvm() : undefined;
  if (!LLVM) { console.log("No LLVM: run tools\\get-llvm.ps1 by hand, or set LLVM_BIN to a folder with clang-cl.exe"); process.exit(1); }
}
const newest = (dir) => readdirSync(dir).sort((a, b) => b.localeCompare(a, undefined, { numeric: true }))[0];

// Visual Studio's C++ runtime and the Windows SDK, newest found
const vsRoots = ["C:/Program Files/Microsoft Visual Studio", "C:/Program Files (x86)/Microsoft Visual Studio"];
let MSVC = process.env.MSVC_DIR;
for (const r of vsRoots) {
  if (MSVC || !existsSync(r)) continue;
  for (const ver of readdirSync(r)) for (const ed of existsSync(join(r, ver)) ? readdirSync(join(r, ver)) : []) {
    const t = join(r, ver, ed, "VC/Tools/MSVC");
    if (!MSVC && existsSync(t)) { const v = join(t, newest(t)); if (existsSync(join(v, "lib/x86"))) MSVC = v; }
  }
}
const KITS = "C:/Program Files (x86)/Windows Kits/10";
const SDKV = newest(join(KITS, "Lib"));
if (!MSVC) throw new Error("no Visual Studio C++ tools with x86 libraries found (set MSVC_DIR)");

const sysInc = [join(MSVC, "include"), ...["ucrt", "um", "shared"].map((d) => join(KITS, "Include", SDKV, d))];
const libDirs = [join(MSVC, "lib/x86"), ...["ucrt", "um"].map((d) => join(KITS, "Lib", SDKV, d, "x86"))];

const inc = ["src/compat", "src/monsters", "src/compat/Stats", "src/core", "src/host", "include/sdk", "include/metamod"].map((d) => join(HERE, d));
const defs = ["VALVE_DLL", "MSSCRIPT", "_CRT_SECURE_NO_WARNINGS", "_WIN32", "WIN32", "NDEBUG", "NOMINMAX_OFF"];
const flags = ["--target=i686-pc-windows-msvc", "/c", "/nologo", "/O2", "/Oy-", "/Zi", "/EHsc", "/MT", "/GR", "/std:c++14",
  "/Zc:forScope-", "-fms-compatibility", "-fms-extensions", "-fdelayed-template-parsing", "-Wno-everything",
  "-ferror-limit=0", "-Werror=dangling", "-Werror=return-stack-address", "-Werror=dangling-gsl",
  ...sysInc.flatMap((d) => ["/imsvc", d]), ...inc.map((d) => "/I" + d), ...defs.map((d) => "/D" + d),
  "/FIprelude.h"];

const src = (d) => existsSync(join(HERE, d)) ? readdirSync(join(HERE, d)).filter((f) => /\.(cpp|c)$/.test(f)).map((f) => join(HERE, d, f)) : [];
const targets = {
  harness: { files: [...src("src/core"), ...src("src/monsters"), ...src("src/character"), ...src("src/host"), ...src("src/harness")], out: "msharness.exe", link: [] },
  plugin: { files: [...src("src/core"), ...src("src/monsters"), ...src("src/character"), ...src("src/host"), ...src("src/plugin")], out: "msscript_mm.dll", link: ["/DLL"] },
};

const run = (exe, args) => new Promise((ok) => {
  const p = spawn(resolve(LLVM, exe), args, { cwd: HERE }); let text = "";
  p.on("error", (e) => ok({ code: 1, text: String(e) }));
  p.stdout.on("data", (d) => (text += d)); p.stderr.on("data", (d) => (text += d));
  p.on("close", (code) => ok({ code, text }));
});

const [what, arg] = process.argv.slice(2);
if (process.argv.includes("--clean")) rmSync(OUT, { recursive: true, force: true });
mkdirSync(OUT, { recursive: true });

if (what === "pp") { const r = await run("clang-cl.exe", [...flags.filter((f) => f !== "/c"), "/E", resolve(arg)]); process.stdout.write(r.text); process.exit(0); }
if (what === "check") {
  const r = await run("clang-cl.exe", [...flags, "/Zs", resolve(arg)]);
  if (r.code && !/ error: /.test(r.text)) { console.log(r.text.trim() || "clang-cl did not run"); console.log("not checked"); process.exit(1); }
  const errors = r.text.split("\n").filter((l) => / error: /.test(l));
  console.log(r.text.split("\n").filter((l) => / error: /.test(l) || / note: /.test(l)).join("\n"));
  console.log(`${errors.length} errors`);
  process.exit(r.code ? 1 : 0);
}

const t = targets[what];
if (!t) { console.log("usage: node build.mjs harness|plugin|check <file> [--clean]"); process.exit(2); }
const objDir = join(OUT, "obj-" + what); mkdirSync(objDir, { recursive: true });
// A header changed: every object is older than it, so all are rebuilt
const hdrs = inc.flatMap((d) => readdirSync(d).filter((f) => /.h$/i.test(f)).map((f) => statSync(join(d, f)).mtimeMs));
const newestHeader = Math.max(0, ...hdrs);
let next = 0, failed = [];
const objOf = (f) => join(objDir, basename(dirname(f)) + "_" + basename(f) + ".obj");
const one = async () => {
  for (;;) {
    const f = t.files[next++]; if (!f) return;
    const o = objOf(f);
    if (existsSync(o) && statSync(o).mtimeMs > Math.max(statSync(f).mtimeMs, newestHeader)) continue;
    const r = await run("clang-cl.exe", [...flags, "/Fo" + o, f]);
    if (r.code) { failed.push(f); const errs = r.text.split("\n").filter((l) => / error: /.test(l)); console.log(`FAIL ${basename(f)}\n` + (errs.length ? errs.slice(0, 15).join("\n") : r.text.trim())); }
    else process.stdout.write(".");
  }
};
await Promise.all(Array.from({ length: Math.max(2, os.cpus().length - 2) }, one));
console.log("");
if (failed.length) { console.log(`${failed.length} of ${t.files.length} files failed`); process.exit(1); }
const lld = existsSync(join(LLVM, "lld-link.exe"));
const r = await run(lld ? "lld-link.exe" : join(MSVC, "bin/Hostx64/x64/link.exe"), ["/NOLOGO", ...(lld ? ["/ERRORLIMIT:0"] : ["/INCREMENTAL:NO"]), "/MACHINE:X86", "/DEBUG", "/PDBALTPATH:%_PDB%", "/OUT:" + join(OUT, t.out), ...t.link,
  ...libDirs.map((d) => "/LIBPATH:" + d), ...t.files.map(objOf), "libcmt.lib", "libucrt.lib", "libvcruntime.lib", "kernel32.lib", "user32.lib"]);
if (r.code) { console.log(r.text.split("\n").slice(0, 60).join("\n")); process.exit(1); }
console.log(`built ${join("build", t.out)}`);
