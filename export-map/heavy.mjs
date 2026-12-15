// One heavy job at a time on this PC: map compiles (and other long CPU work) take this lock first.
//
//   import { heavyLock } from "../heavy.mjs";
//   heavyLock("adv_space_asteroid compile");     // waits while another heavy job holds it; let go when this process ends
//
// The lock is a file in the temp folder that names the process holding it. A lock whose process is gone is taken over.
// heavy.ini beside this file turns it off or makes it stop at once instead of waiting (lock, wait, every). HEAVY_LOCK=off skips it
// for one run, whatever heavy.ini says.
import { openSync, writeSync, closeSync, readFileSync, unlinkSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

export const LOCK = join(tmpdir(), "havoc-nine-heavy.lock");

const alive = (pid) => {
  try { process.kill(pid, 0); return true; } catch (e) { return e.code === "EPERM"; }
};
const holder = () => {
  try { return JSON.parse(readFileSync(LOCK, "utf8")); } catch { return null; }
};
const nap = (ms) => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms);

let held = false;

/** heavy.ini: { lock, wait, every }; a missing file or key keeps its default. */
export function heavySettings(file = join(dirname(fileURLToPath(import.meta.url)), "heavy.ini")) {
  const out = { lock: true, wait: true, every: 5 };
  let text = "";
  try { text = readFileSync(file, "utf8"); } catch { return out; }
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.replace(/[;#].*$/, "").trim(), m = /^(\w+)\s*=\s*(.+)$/.exec(line);
    if (!m) continue;
    const key = m[1].toLowerCase(), value = m[2].trim().toLowerCase(), yes = !/^(off|0|no|false)$/.test(value);
    if (key === "lock" || key === "wait") out[key] = yes;
    else if (key === "every" && Number(value) > 0) out.every = Number(value);
  }
  return out;
}

export function heavyLock(what, options = {}) {
  const ini = heavySettings(), wait = options.wait ?? ini.wait, every = options.every ?? ini.every * 1000;
  if (held || process.env.HEAVY_LOCK === "off" || !ini.lock) return;
  let told = false, blank = 0;
  for (;;) {
    try {
      const fd = openSync(LOCK, "wx");
      writeSync(fd, JSON.stringify({ pid: process.pid, what, since: new Date().toISOString() }));
      closeSync(fd);
      held = true;
      process.on("exit", () => {
        if (holder()?.pid === process.pid) try { unlinkSync(LOCK); } catch {}
      });
      for (const sig of ["SIGINT", "SIGTERM", "SIGBREAK"]) process.once(sig, () => process.exit(130));
      return;
    } catch (e) {
      if (e.code !== "EEXIST") throw e;
    }
    const h = holder();
    if (!h && ++blank < 10) { nap(200); continue; }  // being written just now: look again
    if (!h || !alive(h.pid)) {                       // left behind by a job that is gone, or never filled in
      try { unlinkSync(LOCK); } catch {}
      blank = 0;
      continue;
    }
    if (!wait) throw new Error(`heavy job running: ${h.what} (pid ${h.pid}, since ${h.since})`);
    if (!told) { console.log(`  waiting for the heavy job before this one: ${h.what} (pid ${h.pid}, since ${h.since})`); told = true; }
    nap(every);
  }
}
