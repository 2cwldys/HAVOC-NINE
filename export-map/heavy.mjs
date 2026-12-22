// One heavy job at a time on this PC: map compiles (and other long CPU work) take this lock first.
//
//   import { heavyLock } from "../heavy.mjs";
//   heavyLock("adv_space_asteroid compile");     // waits while another heavy job holds it; let go when this process ends
//
// It is the repository's one heavy-job lock, the file the release and Linux builds and rcbot_vis.mjs take as well: H9_HEAVY_LOCK if set,
// else heavy.ini's "file", else D:\temp\HEAVY-JOB.lock where there is a D: drive, else HEAVY-JOB.lock in the temp folder. It names the job, its
// process and since when, one to a line. A lock whose process is gone is taken over; one that names no process (a PowerShell build's) is
// waited for, as the others do.
// heavy.ini beside this file turns it off or makes it stop at once instead of waiting (lock, wait, every). HEAVY_LOCK=off skips it
// for one run, whatever heavy.ini says.
import { openSync, writeSync, closeSync, readFileSync, unlinkSync, existsSync, mkdirSync, readdirSync } from "node:fs";
import { homedir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";


const alive = (pid) => {
  try { process.kill(pid, 0); return true; } catch (e) { return e.code === "EPERM"; }
};
// the lock's text: the job on its first line, "pid N" and "since T" on others (rcbot_vis.mjs writes it so); null when there is none
const holder = (lock) => {
  let text;
  try { text = readFileSync(lock, "latin1"); } catch { return null; }
  const lines = text.split(/\r?\n/), pid = Number(/^pid (\d+)/m.exec(text)?.[1]) || 0;
  return { what: lines[0] || "?", pid, since: /^since (.+)$/m.exec(text)?.[1] ?? "", empty: !text.trim() };
};
const nap = (ms) => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms);

let held = false;

/** heavy.ini: { lock, wait, every }; a missing file or key keeps its default. */
export function heavySettings(file = join(dirname(fileURLToPath(import.meta.url)), "heavy.ini")) {
  const out = { lock: true, wait: true, every: 5, file: "" };
  let text = "";
  try { text = readFileSync(file, "utf8"); } catch { return out; }
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.replace(/[;#].*$/, "").trim(), m = /^(\w+)\s*=\s*(.+)$/.exec(line);
    if (!m) continue;
    const key = m[1].toLowerCase(), value = m[2].trim().toLowerCase(), yes = !/^(off|0|no|false)$/.test(value);
    if (key === "file") out.file = m[2].trim();
    else if (key === "lock" || key === "wait") out[key] = yes;
    else if (key === "every" && Number(value) > 0) out.every = Number(value);
  }
  return out;
}

// The user's own folder for the lock, never a folder other users share: on Windows the user's temp folder (%TEMP%, as
// PowerShell's GetTempPath gives it, so ship.ps1, ship-status.ps1 and build-linux.ps1 take the same file); elsewhere
// $XDG_RUNTIME_DIR, else ~/.cache/havoc9, and not /tmp, where another user could make the file first
export function userDir() {
  if (process.platform === "win32") return process.env.TEMP || process.env.TMP || join(homedir(), "AppData", "Local", "Temp");
  return process.env.XDG_RUNTIME_DIR || join(homedir(), ".cache", "havoc9");
}

/** The lock's file: H9_HEAVY_LOCK, heavy.ini's "file", D:\temp\HEAVY-JOB.lock where there is a D: drive, else the user's temp folder's. */
export function lockFile(ini = heavySettings()) {
  if (process.env.H9_HEAVY_LOCK) return process.env.H9_HEAVY_LOCK;
  if (ini.file) return ini.file;
  return process.platform === "win32" && existsSync("D:\\") ? "D:\\temp\\HEAVY-JOB.lock" : join(userDir(), "HEAVY-JOB.lock");
}

// First come, first served: a waiter puts a ticket in <lock>.queue (its arrival time and pid in the name) and only the
// oldest ticket whose process is alive may take the lock, so a job that has waited longest goes next instead of whoever
// polls first. Tickets of processes that are gone are cleared by the next waiter. Takers that don't know the queue
// (PowerShell builds, rcbot_vis.mjs) still take the free lock as before.
// H9_HEAVY_FIRST=1 for one run puts its ticket before all others: for a short job that everyone agreed goes first. The job that
// holds the lock is never cut short.
const queueDir = (lock) => lock + ".queue";
function ticketsOf(dir) {
  let names = [];
  try { names = readdirSync(dir); } catch { return []; }
  const out = [];
  for (const n of names) {
    const m = /^(\d+)-(\d+)\.ticket$/.exec(n);
    if (!m) continue;
    const pid = Number(m[2]);
    if (!alive(pid)) { try { unlinkSync(join(dir, n)); } catch {} continue; }
    out.push({ name: n, at: Number(m[1]), pid });
  }
  return out.sort((a, b) => a.at - b.at || a.pid - b.pid);
}

export function heavyLock(what, options = {}) {
  const ini = heavySettings(), wait = options.wait ?? ini.wait, every = options.every ?? ini.every * 1000, LOCK = lockFile(ini);
  if (held || process.env.HEAVY_LOCK === "off" || !ini.lock) return;
  mkdirSync(dirname(LOCK), { recursive: true, mode: 0o700 });
  let mine = ""; // the lock's text, stamped when the lock is taken, not when the wait for it began
  let told = false, blank = 0, ticket = "";
  const QUEUE = queueDir(LOCK);
  const dropTicket = () => { if (ticket) { try { unlinkSync(ticket); } catch {} ticket = ""; } };
  const takeTicket = () => {
    if (ticket) return;
    mkdirSync(QUEUE, { recursive: true, mode: 0o700 });
    ticket = join(QUEUE, `${process.env.H9_HEAVY_FIRST === "1" ? 1 : Date.now()}-${process.pid}.ticket`);
    try { closeSync(openSync(ticket, "wx", 0o600)); } catch { ticket = ""; return; }
    process.on("exit", dropTicket);
  };
  // others already waiting: queue behind them instead of jumping in the moment the lock is free
  if (wait && ticketsOf(QUEUE).length) takeTicket();
  for (;;) {
    // wait our turn: only the oldest live ticket tries for the lock
    if (ticket) {
      const q = ticketsOf(QUEUE);
      if (q.length && join(QUEUE, q[0].name) !== ticket) { nap(Math.min(every, 1000)); continue; }
    }
    try {
      const fd = openSync(LOCK, "wx", 0o600); // made new, never an existing file or a link; only this user reads it
      mine = `${what}\r\npid ${process.pid}\r\nsince ${new Date().toISOString()}\r\n`;
      writeSync(fd, mine);
      closeSync(fd);
      held = true;
      dropTicket();
      process.on("exit", () => {
        try { if (readFileSync(LOCK, "latin1") === mine) unlinkSync(LOCK); } catch {}
      });
      for (const sig of ["SIGINT", "SIGTERM", "SIGBREAK"]) process.once(sig, () => process.exit(130));
      return;
    } catch (e) {
      if (e.code !== "EEXIST") throw e;
    }
    const h = holder(LOCK);
    if (!h) continue;                                // gone just now: try again
    if (h.empty && ++blank < 10) { nap(200); continue; }  // being written just now: look again
    if (h.empty || (h.pid && !alive(h.pid))) {       // left behind by a job that is gone, or never filled in
      try { unlinkSync(LOCK); } catch {}
      blank = 0;
      continue;
    }
    const who = `${h.what}${h.pid ? `, pid ${h.pid}` : ""}${h.since ? `, since ${h.since}` : ""}; ${LOCK}`;
    if (!wait) throw new Error(`a heavy job is running: ${who}`);
    takeTicket();
    if (!told) { console.log(`  waiting for the heavy job before this one: ${who}`); told = true; }
    nap(Math.min(every, 1000));
  }
}
