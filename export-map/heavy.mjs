// One heavy job at a time on this PC: map compiles (and other long CPU work) take this lock first.
//
//   import { heavyLock } from "../heavy.mjs";
//   heavyLock("adv_space_asteroid compile");     // waits while another heavy job holds it; let go when this process ends
//
// The lock is a file in the temp folder that names the process holding it. A lock whose process is gone is taken over.
// HEAVY_LOCK=off skips it (for a job you mean to run beside another).
import { openSync, writeSync, closeSync, readFileSync, unlinkSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

export const LOCK = join(tmpdir(), "havoc-nine-heavy.lock");

const alive = (pid) => {
  try { process.kill(pid, 0); return true; } catch (e) { return e.code === "EPERM"; }
};
const holder = () => {
  try { return JSON.parse(readFileSync(LOCK, "utf8")); } catch { return null; }
};
const nap = (ms) => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms);

let held = false;

export function heavyLock(what, { wait = true, every = 5000 } = {}) {
  if (held || process.env.HEAVY_LOCK === "off") return;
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
