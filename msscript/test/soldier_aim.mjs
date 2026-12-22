// Builds and runs soldier_aim.cpp: how well a Strategy soldier shoots at a person (docs/STRATEGY.txt 14.6), and how long one needs to kill.
//   node test/soldier_aim.mjs      (LLVM's clang, or CXX)
import { spawnSync } from "node:child_process";
import { existsSync, mkdirSync, readdirSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url)), OUT = join(HERE, "../build");
const h9 = join(process.env.LOCALAPPDATA ?? "", "h9-llvm");
const bins = [process.env.LLVM_BIN, "C:/Program Files/LLVM/bin", ...(existsSync(h9) ? readdirSync(h9).map((v) => join(h9, v, "bin")) : [])].filter(Boolean);
const cxx = process.env.CXX ?? bins.flatMap((b) => [join(b, "clang++.exe"), join(b, "clang.exe")]).find((f) => existsSync(f)) ?? "clang++";
const exe = join(OUT, process.platform === "win32" ? "soldier_aim.exe" : "soldier_aim");
mkdirSync(OUT, { recursive: true });
const src = join(HERE, "soldier_aim.cpp");
let ok;
if (process.platform !== "win32") ok = spawnSync(cxx, ["-std=c++17", "-O1", src, "-o", exe], { stdio: "inherit" }).status === 0;
else { // Visual Studio's link.exe by its full name, as build.mjs links: Git's own link.exe may come first in the PATH
  const down = (d, ...rest) => !existsSync(d) ? [] : !rest.length ? [d] : rest[0] === "*" ? readdirSync(d).flatMap((n) => down(join(d, n), ...rest.slice(1))) : down(join(d, rest[0]), ...rest.slice(1));
  const vc = ["C:/Program Files", "C:/Program Files (x86)"].flatMap((p) => down(p, "Microsoft Visual Studio", "*", "*", "VC/Tools/MSVC", "*")).filter((d) => existsSync(join(d, "lib/x64"))).pop();
  const kit = down("C:/Program Files (x86)/Windows Kits/10/Lib", "*").filter((d) => existsSync(join(d, "ucrt/x64"))).pop();
  if (!vc || !kit) { console.log("FAIL no Visual Studio C++ tools found"); process.exit(1); }
  const obj = exe.replace(/exe$/, "obj");
  ok = spawnSync(cxx, ["-std=c++17", "-O1", "-c", src, "-o", obj], { stdio: "inherit" }).status === 0 &&
    spawnSync(join(vc, "bin/Hostx64/x64/link.exe"), ["/NOLOGO", obj, "/DEFAULTLIB:libcmt", "/DEFAULTLIB:oldnames",  "/OUT:" + exe, ...[join(vc, "lib/x64"), join(kit, "ucrt/x64"), join(kit, "um/x64")].map((d) => "/LIBPATH:" + d)], { stdio: "inherit" }).status === 0;
}
if (!ok) { console.log("FAIL soldier_aim.cpp was not built"); process.exit(1); }
process.exit(spawnSync(exe, [], { stdio: "inherit" }).status ?? 1);
