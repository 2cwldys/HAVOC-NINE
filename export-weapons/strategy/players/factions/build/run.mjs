// Everything of a figure, or of all of them: shape and texture (Blender, headless), then the model.
//   node run.mjs hel_assault [vrd_assault ...] [samples=32] [pixels=1024]        node run.mjs all
// A small job (4 threads, below normal, small slot): H9_HEAVY_LOCK chooses another lock. It refuses beside a measurement.
import { spawn } from "node:child_process"; import { setPriority, constants } from "node:os"; import { readFileSync } from "node:fs"; import { join } from "node:path";
const HERE = import.meta.dirname; process.env.H9_HEAVY_LOCK ??= join(process.env.TEMP, "SMALL-JOB-2.lock");
const CLASSES = ["assault", "engineer", "marksman", "heavy", "breacher", "medic", "officer", "recon"], opt = Object.fromEntries(process.argv.slice(2).filter((a) => a.includes("=")).map((a) => a.split("="))), args = process.argv.slice(2).filter((a) => !a.includes("="));
const list = args[0] === "all" ? ["hel", "vrd"].flatMap((s) => CLASSES.map((c) => `${s}_${c}`)) : args;
const measuring = () => { try { return /measure/i.test(readFileSync(join(process.env.TEMP, "HEAVY-JOB.lock"), "utf8").split("\n")[0]); } catch { return false; } };
const { heavyLock } = await import("../../../../../export-map/heavy.mjs"); if (measuring()) { console.log("a measurement runs: not started"); process.exit(2); } heavyLock("faction soldiers: " + list.join(" "));
const BLENDER = process.env.BLENDER ?? "C:/Users/sdpay/AppData/Local/Programs/Blender-5.3.1/Blender Foundation/Blender 5.3/blender.exe";
const run = (cmd, a) => new Promise((ok, no) => { if (measuring()) { console.log("a measurement runs: stopped"); process.exit(2); } const p = spawn(cmd, a, { stdio: "inherit", windowsHide: true }); try { setPriority(p.pid, constants.priority.PRIORITY_BELOW_NORMAL); } catch {} p.on("close", (c) => (c ? no(new Error(`${a.join(" ")}: ${c}`)) : ok())); });
for (const n of list) await run(BLENDER, ["--background", "--threads", "4", "--factory-startup", "--python-exit-code", "1", "--python", join(HERE, `${n.slice(0, 3)}.py`), "--", n.slice(4), opt.samples ?? "32", opt.pixels ?? "1024"]);
await run(process.execPath, [join(HERE, "model.mjs"), ...list]);
