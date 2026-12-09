"""Downloads for the optional parts: each file resumed from a .part file and checked by size and hash (sha256, or git's blob
hash for a file from a git repository) before it takes its name.
ASCII only.
"""
from __future__ import annotations

import hashlib
import json
import os
import time
import urllib.request
from pathlib import Path


def digest(path: Path, kind: str) -> str:
    if kind == "git":
        data = path.read_bytes()
        return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(1 << 22)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def download(url: str, dst: Path, size: int, kind: str, want, log=print) -> None:
    if dst.is_file() and dst.stat().st_size == size:
        return
    part = dst.with_name(dst.name + ".part")
    part.parent.mkdir(parents=True, exist_ok=True)
    if not part.is_file():
        part.touch()                     # an empty file (an empty __init__.py) has nothing to download
    have = part.stat().st_size
    if have > size:
        part.unlink()
        part.touch()
        have = 0
    if have < size:
        if size > 1e6:
            log("fetching %s (%.2f GB%s)" % (dst.name, size / 1e9, ", resuming at %.2f GB" % (have / 1e9) if have else ""))
        req = urllib.request.Request(url, headers={"User-Agent": "h9modelgen-setup", "Range": "bytes=%d-" % have})
        t0, last = time.time(), 0.0
        with urllib.request.urlopen(req, timeout=60) as r, open(part, "ab") as f:
            if have and r.status != 206:
                raise RuntimeError("the server would not resume the download; delete %s and run again" % part)
            while True:
                b = r.read(1 << 20)
                if not b:
                    break
                f.write(b)
                have += len(b)
                if size > 1e8 and (have / size - last >= 0.05 or have == size):
                    last = have / size
                    log("  %3.0f%%  %.2f of %.2f GB  (%.1f MB/s)" % (100 * have / size, have / 1e9, size / 1e9,
                                                                  have / 1e6 / max(time.time() - t0, 1e-3)))
    if part.stat().st_size != size:
        raise RuntimeError("%s came to %d bytes, not %d: run it again to resume" % (dst.name, part.stat().st_size, size))
    got = digest(part, kind)
    if got != want:
        part.unlink()
        raise RuntimeError("%s did not match its hash (%s, wanted %s): the file was deleted, run it again" % (dst.name, got, want))
    os.replace(part, dst)


def manifest(path: Path) -> list:
    return json.loads(path.read_text(encoding="ascii"))["files"]


def present(root: Path, files: list) -> bool:
    return all((root / f["path"]).is_file() and (root / f["path"]).stat().st_size == f["size"] for f in files)


def fetch_all(root: Path, files: list, log=print) -> bool:
    n = 0
    for f in files:
        dst = root / f["path"]
        if dst.is_file() and dst.stat().st_size == f["size"]:
            continue
        download(f["url"], dst, f["size"], f["kind"], f["hash"], log)
        n += 1
    log("%d file%s fetched and checked; all %d in %s" % (n, "" if n == 1 else "s", len(files), root))
    return present(root, files)
