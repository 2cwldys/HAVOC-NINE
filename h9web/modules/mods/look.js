// The whole look at a release before a person approves it here: every file is fetched from its author's host once, checked against the
// manifest and its name, and thrown away. After that the files can be had as one ZIP to try them in a game, fetched again as it is sent:
// no file of a mod is ever stored here.

import zlib from "node:zlib";
import { StoreError } from "./store.js";

const ZIP_MAX = 0xffffffff - 64 * 1024 * 1024; // a plain ZIP's sizes are 32 bits

export function createLooks({ store, together = 2 }) {
  const looks = new Map(); // release id -> { state: running, ok, bad; done, files, bytes, total, message, crcs }
  let busy = 0, stopped = false;

  async function run(look, at, files) {
    const line = store().line();
    busy++;
    try {
      for (const f of files) {
        let crc = 0;
        await store().pull(at, f, (chunk) => {
          if (stopped) throw new StoreError("Stopped.");
          crc = zlib.crc32(chunk, crc);
          look.bytes += chunk.length;
        }, line);
        look.crcs.push(crc);
        look.done++;
      }
      look.state = "ok";
    } catch (e) {
      look.state = "bad";
      look.message = e instanceof StoreError ? e.message : "The check broke off (" + (e.code || e.message) + "). Try again.";
    } finally {
      line.destroy();
      busy--;
    }
  }
  return {
    /** What the page shows: null when nobody has looked since the service started. */
    of(id) {
      const l = looks.get(id);
      return l ? { state: l.state, done: l.done, files: l.files, bytes: l.bytes, total: l.total, message: l.message } : null;
    },
    passed: (id) => looks.get(id)?.state === "ok",
    start(id, at, files) {
      const was = looks.get(id);
      if (was && was.state !== "bad") return;
      if (busy >= together) throw new StoreError("Two other releases are being checked right now. Try again when they are done.");
      const look = { state: "running", done: 0, files: files.length, bytes: 0, total: files.reduce((n, f) => n + f.size, 0), message: null, crcs: [] };
      looks.set(id, look);
      run(look, at, files);
    },
    forget: (id) => looks.delete(id),
    stop() { stopped = true; },

    /** Sends the files of a release that passed as one ZIP, everything under folder/. */
    async zip(id, at, files, folder, res) {
      const { crcs, total } = looks.get(id);
      if (files.length > 65000 || total > ZIP_MAX) throw new StoreError("This mod is too large for one ZIP.");
      const names = files.map((f) => Buffer.from(folder + "/" + f.path, "utf8"));
      const entry = (i) => {
        const b = Buffer.alloc(26);
        b.writeUInt16LE(20, 0); // version, flags 0x0800: names are UTF-8, stored, 1980-01-01
        b.writeUInt16LE(0x0800, 2);
        b.writeUInt16LE(0x21, 8);
        b.writeUInt32LE(crcs[i], 10);
        b.writeUInt32LE(files[i].size, 14);
        b.writeUInt32LE(files[i].size, 18);
        b.writeUInt16LE(names[i].length, 22);
        return b;
      };
      const u32 = (n) => { const b = Buffer.alloc(4); b.writeUInt32LE(n); return b; };
      const heads = names.reduce((n, x) => n + 30 + x.length, 0), central = names.reduce((n, x) => n + 46 + x.length, 0);
      res.writeHead(200, { "Content-Type": "application/zip", "Content-Length": heads + total + central + 22, "Content-Disposition": 'attachment; filename="' + folder + '.zip"', "Cache-Control": "no-store" });
      const put = (b) => (res.destroyed ? Promise.reject(new StoreError("Nobody is listening any more.")) : res.write(b) ? undefined : new Promise((done) => {
        const go = () => { res.off("drain", go); res.off("close", go); done(); };
        res.on("drain", go);
        res.on("close", go);
      }));
      const line = store().line();
      try {
        const offsets = [];
        let offset = 0;
        for (let i = 0; i < files.length; i++) {
          offsets.push(offset);
          await put(Buffer.concat([Buffer.from("PK\x03\x04", "latin1"), entry(i), names[i]]));
          await store().pull(at, files[i], put, line);
          offset += 30 + names[i].length + files[i].size;
        }
        for (let i = 0; i < files.length; i++) await put(Buffer.concat([Buffer.from("PK\x01\x02\x14\x00", "latin1"), entry(i), Buffer.alloc(10), u32(offsets[i]), names[i]]));
        const end = Buffer.alloc(22);
        end.write("PK\x05\x06", 0, "latin1");
        end.writeUInt16LE(files.length, 8);
        end.writeUInt16LE(files.length, 10);
        end.writeUInt32LE(central, 12);
        end.writeUInt32LE(offset, 16);
        res.end(end);
      } catch (e) {
        res.destroy(); // the length was promised: a file that is cut short is seen as broken
        if (!(e instanceof StoreError)) throw e;
      } finally {
        line.destroy();
      }
    },
  };
}
