#!/usr/bin/env python3
"""Looks into the files a pull request adds or changes, before they are merged (.github/workflows/clamav.yml).

DeltaPatcher's file check does it (tools/deltapatcher, SECURITY.md there), the same one that looks at a mod on a
player's PC: a program under another name, or a model, a map or a texture file with a number that leads out of the
file, is refused. ClamAV looks at every file as well. Only the changed files are looked at, and only they are fetched
from Git LFS, whose downloads have a monthly limit.

    python tools/pr_files_check.py --base origin/main     what this branch changes; ClamAV looks if this PC has it
    python tools/pr_files_check.py --base HEAD^1 --fetch-clamav     as GitHub runs it: fetches ClamAV, and needs it
    python tools/pr_files_check.py --self-test
"""
import argparse
import hashlib
import os
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "deltapatcher"))
POINTER = b"version https://git-lfs.github.com/spec/v1\n"
# False positive flagging by ClamAV. A file goes in by its SHA-256, after it was compared with its maker's own download;
# by its path only where it is a text of ours.
KNOWN = {
    "e1e31579d044f490681598772244a791bde475f36f3d0823a9840077012a792f": "amxxpc.exe as in AMX Mod X 1.8.2's own download",
    "h9web/test/forum-markup.test.js": "bad links as text, which the test wants taken out",
}


def say(text):
    print("".join(c if c.isprintable() else "?" for c in str(text)), flush=True)


def git(repo, *args, stdin=None):
    p = subprocess.run(["git", "-C", repo, *args], input=stdin, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode:
        raise SystemExit("git %s: %s" % (args[0], p.stderr.decode("utf-8", "replace").strip()[-400:]))
    return p.stdout


def changed(repo, base):
    """[(mode, path)] of what HEAD has new or different from where it left `base`."""
    p = subprocess.run(["git", "-C", repo, "merge-base", base, "HEAD"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    start = p.stdout.decode().strip() if p.returncode == 0 else base    # a shallow copy may not know where
    parts = git(repo, "diff", "--raw", "-z", "--no-renames", "--diff-filter=AMT", start, "HEAD", "--").decode("utf-8", "surrogateescape").split("\0")
    return [(parts[i].split()[1], parts[i + 1]) for i in range(0, len(parts) - 1, 2)]


def whole(repo, rel, tmp):
    """The file itself: where the checkout has only Git LFS's pointer to it, it is fetched into tmp."""
    full = os.path.join(repo, rel)
    if os.path.getsize(full) > 1024:
        return full
    with open(full, "rb") as f:
        pointer = f.read()
    if not pointer.startswith(POINTER):
        return full
    out = os.path.join(tmp, hashlib.sha256(rel.encode("utf-8", "surrogateescape")).hexdigest())
    data = git(repo, "lfs", "smudge", "--", rel, stdin=pointer)
    if data.startswith(POINTER):
        raise SystemExit("Git LFS did not give %s" % rel)
    with open(out, "wb") as f:
        f.write(data)
    return out


def known(rel, full, why):
    """Why a file ClamAV flags is right all the same, or None."""
    if not why.startswith("ClamAV: "):
        return None
    with open(full, "rb") as f:
        return KNOWN.get(rel) or KNOWN.get(hashlib.sha256(f.read()).hexdigest())


def fetch_clamav():
    from deltapatcher import clamav
    for left in (2, 1, 0):
        try:
            return clamav.install(say)
        except clamav.ClamAVError as e:
            say("ClamAV: %s" % e)
            if left:
                time.sleep(30)
    if not clamav.command():
        raise SystemExit("ClamAV could not be fetched, so the files are not looked at. Run this job again later.")
    say("Going on with the signatures that are here")


def look(repo, base, clam):
    """The refused files of `repo` since `base`: [(path, why)]."""
    from deltapatcher import filecheck
    items, bad = [], []
    with tempfile.TemporaryDirectory(prefix="pr-files-") as tmp:
        for mode, rel in changed(repo, base):
            if mode == "160000":
                say("not looked into: the submodule %s, which is another repository" % rel)
            elif not rel.isprintable():
                bad.append((rel, "a file name with a character that cannot be shown"))
            elif mode != "120000":          # a link is a path and no file
                items.append((rel, whole(repo, rel, tmp)))
        say("%d changed files, %.1f MB" % (len(items), sum(os.path.getsize(f) for _r, f in items) / 1e6))
        try:
            found = filecheck.Check(clam).look(items, say)
        except filecheck.CheckError as e:
            raise SystemExit("The files could not be looked at: %s" % e)
        files = dict(items)
        for rel, why in found:
            right = known(rel, files[rel], why)
            if right:
                say("a false positive, let through: %s (%s)" % (rel, right))
            else:
                bad.append((rel, why))
    return sorted(bad)


def self_test():
    with tempfile.TemporaryDirectory(prefix="pr-files-test-") as repo:
        def put(rel, data):
            os.makedirs(os.path.dirname(os.path.join(repo, rel)) or repo, exist_ok=True)
            with open(os.path.join(repo, rel), "wb") as f:
                f.write(data)

        def commit():
            git(repo, "add", "-A")
            git(repo, "-c", "user.name=test", "-c", "user.email=test@localhost", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "test")

        program = b"MZ" + bytes(58) + (64).to_bytes(4, "little") + b"PE\0\0" + bytes(200)
        git(repo, "init", "-q")
        git(repo, "config", "core.autocrlf", "false")
        put("old.bmp", program)             # there before: not this branch's
        put("kept.txt", b"one\n")
        commit()
        base = git(repo, "rev-parse", "HEAD").decode().strip()
        put("kept.txt", b"two\n")
        put("a folder/n\u00e4me with, signs [1].txt", b"text\n")
        put("tool.exe", program)            # a program that says so
        commit()
        assert sorted(r for _m, r in changed(repo, base)) == ["a folder/n\u00e4me with, signs [1].txt", "kept.txt", "tool.exe"]
        assert look(repo, base, "no") == [], look(repo, base, "no")
        put("sprites/new.bmp", program)
        oid = hashlib.sha256(program).hexdigest()      # a model in Git LFS: the checkout has its pointer alone
        put(".git/lfs/objects/%s/%s/%s" % (oid[:2], oid[2:4], oid), program)
        put("models/far.mdl", POINTER + b"oid sha256:%s\nsize %d\n" % (oid.encode(), len(program)))
        commit()
        found = look(repo, base, "no")
        assert [r for r, _w in found] == ["models/far.mdl", "sprites/new.bmp"], found
        new = os.path.join(repo, "sprites/new.bmp")
        assert known("h9web/test/forum-markup.test.js", new, "ClamAV: x") and not known("sprites/new.bmp", new, "ClamAV: x")
        assert not known("h9web/test/forum-markup.test.js", new, "a program, and its name says it is not one")
    say("self-test: all well")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base", help="the commit or branch the changes are compared with")
    ap.add_argument("--fetch-clamav", action="store_true", help="fetch ClamAV and its signatures, and stop without them")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if a.self_test:
        return self_test()
    if not a.base:
        ap.error("--base is needed")
    if a.fetch_clamav:
        fetch_clamav()
    bad = look(ROOT, a.base, "yes" if a.fetch_clamav else "auto")
    for rel, why in bad:
        say("REFUSED %s: %s" % (rel, why))
    if bad:
        raise SystemExit("%d file(s) refused" % len(bad))
    say("nothing found")


if __name__ == "__main__":
    main()
