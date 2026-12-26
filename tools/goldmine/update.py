#!/usr/bin/env python3
"""update.py -- models that are new in the archive, made ready for the site and the game (docs/GOLDMINE.txt, section 4).

    python tools/goldmine/update.py --repo <checkout of ts-model-goldmine> [--smak <folder>] [--jobs 4] [--clamscan <program>]

The archive's GitHub Action runs it after each push that changes models (archive-workflow.yml), and pushes what it makes: the branch
goldmine-store of that checkout, with

  blobs/<sha256>    every file the game can install, under its SHA-256
  new/new.json      the models that this repository does not have yet, or has with another file
  new/pics/         their pictures

h9web looks at new/new.json by itself (modules/mods/goldminenew.js), so a new model is on the page and can be installed without a deploy. Nobody
has looked at it then: its picture is grey, "New", until the visitor asks to see it, or the owner says on the server what it should be.
What is hidden or has no picture here (covered.json) stays so, also under another name.

Each new model is checked before anything is made of it: check.py follows it to its ends, and with --clamscan ClamAV looks at its files. One that
fails is left out: no picture, not on the list, its files not on the branch. When ClamAV cannot do its work this stops and changes nothing.

The branch is made new each time, from what is in git already. Files it had stay in it, so a player's picks go on working when the archive drops
a model. Needs git, Node.js, Pillow and the SMAK submodule.
"""
import argparse, collections, json, os, shutil, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
from check import check, infected
from common import HERE, ROOT, allowed, digest, files_of, install_as, shipped, webp

BRANCH = "goldmine-store"
ap = argparse.ArgumentParser()
ap.add_argument("--repo", required=True); ap.add_argument("--smak", default=os.path.join(ROOT, "SMAK")); ap.add_argument("--jobs", type=int, default=4); ap.add_argument("--clamscan")
a = ap.parse_args()


def git(*args, feed=None):
    # bytes, not text: on Windows text would give every line, and so every name in a tree, a carriage return
    return subprocess.run(["git", "-C", a.repo, *args], input=feed if feed is None or isinstance(feed, bytes) else feed.encode(), capture_output=True, check=True).stdout.decode().strip()


def tree(rev, folder):
    """{name: blob} of a folder of a revision; {} when there is none."""
    out = subprocess.run(["git", "-C", a.repo, "-c", "core.quotepath=off", "ls-tree", "-r", rev, folder + "/"], capture_output=True)
    return {line.split("\t", 1)[1][len(folder) + 1:]: line.split()[2] for line in out.stdout.decode().splitlines()} if out.returncode == 0 else {}


def load(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return json.load(f)


page = {m[0]: m for m in load("havoc9.org", "goldmine", "models.json")["models"]}
catalog = load("h9web", "modules", "mods", "goldmine.json")["models"]
covered = {k.lower(): v for k, v in load("tools", "goldmine", "covered.json")["models"].items()}

# ---- what is in the archive, named as encode.py names it ----

head = tree("HEAD", "models/player")  # "Neo/Neo.mdl": its blob, whose first 12 letters are the pictures' name
models, folders = [], collections.Counter()
for path, blob in sorted(head.items(), key=lambda x: x[0].lower()):
    low = path.lower()
    if not low.endswith(".mdl") or "/" not in path or (low.endswith("t.mdl") and any(o.lower() == low[:-5] + ".mdl" for o in (path[:-5] + e for e in (".mdl", ".MDL")) if o in head)):
        continue
    folder, file = path.rsplit("/", 1)
    folders[os.path.basename(folder)] += 1
    models.append(("models/player/" + folder, file, blob))
state = {}  # by file, so that a marked one is marked under another name too
for folder, _, blob in models:
    state[blob] = max(state.get(blob, 0), {"none": 2, "hide": 3}.get(covered.get(os.path.basename(folder).lower()), 0))

known, by_path = {}, {}
for name, files, *_ in catalog:
    path, _, sha, *source = files[0]
    known[(source or [path])[0]] = (name, sha)
    by_path.update({f[0].lower(): name for f in files})
new = []
for folder, file, blob in models:
    was = known.get(folder + "/" + file)
    if state[blob] != 3 and not (was and was[1] == digest(os.path.join(a.repo, folder, file))):
        base = os.path.basename(folder)
        new.append((was[0] if was else base if folders[base] == 1 and base not in page else base + " / " + file[:-4], folder, file, blob))
print("%d models in the archive, %d new" % (len(models), len(new)))

# ---- are they safe ----

def paths(m):
    folder = os.path.join(a.repo, m[1])
    return [os.path.join(folder, f) for f in os.listdir(folder) if f.lower() in (m[2].lower(), m[2][:-4].lower() + "t.mdl")]


with ThreadPoolExecutor(a.jobs) as ex:
    wrong = {m[1:3]: why for m, why in zip(new, ex.map(lambda m: check(os.path.join(a.repo, m[1], m[2])), new)) if why}
if a.clamscan:
    found = infected([p for m in new if m[1:3] not in wrong for p in paths(m)], a.clamscan)
    wrong.update({m[1:3]: "ClamAV: " + found[p] for m in new for p in paths(m) if p in found})
for name, folder, file, _ in new:
    if (folder, file) in wrong:
        # GitHub shows a line that begins like this on the run's own page
        print("%s%s/%s is left out: %s" % ("::warning::" if os.environ.get("GITHUB_ACTIONS") else "  ", folder, file, wrong[folder, file]))
new = [m for m in new if m[1:3] not in wrong]

# ---- the pictures: those an earlier run made are taken from the branch ----

ref = next((r for r in ("refs/remotes/origin/" + BRANCH, "refs/heads/" + BRANCH) if subprocess.run(["git", "-C", a.repo, "rev-parse", "-q", "--verify", r], capture_output=True).returncode == 0), None)
had = tree(ref, "new/pics") if ref else {}
pics, tmp = {}, tempfile.mkdtemp(prefix="goldmine-")
try:
    draw = {}
    for name, folder, file, blob in new:
        sha = blob[:12]; both = [sha + ".webp", sha + "_s.webp"]
        if state[blob] == 2:
            continue
        if all(n in had for n in both):
            pics.update({n: had[n] for n in both})
        else:
            draw[sha] = (folder, file)
    if draw:
        for folder, file in draw.values():
            to = os.path.join(tmp, "repo", folder); os.makedirs(to, exist_ok=True)
            for f in os.listdir(os.path.join(a.repo, folder)):
                if f.lower() in (file.lower(), file[:-4].lower() + "t.mdl"):
                    shutil.copyfile(os.path.join(a.repo, folder, f), os.path.join(to, f))
        subprocess.run(["node", os.path.join(HERE, "render.mjs"), "--repo", os.path.join(tmp, "repo"), "--work", os.path.join(tmp, "work"), "--smak", a.smak, "--jobs", str(a.jobs)], check=True)
        out = os.path.join(tmp, "pics"); os.makedirs(out)
        made = [s for s in draw if os.path.exists(os.path.join(tmp, "work", s + ".png"))]
        with ThreadPoolExecutor(a.jobs) as ex:
            list(ex.map(lambda s: webp(os.path.join(tmp, "work", s + ".png"), out, s), made))
        for f in os.listdir(out):
            pics[f] = git("hash-object", "-w", os.path.abspath(os.path.join(out, f)))

    # ---- the list ----

    ships, rows, files = shipped(), [], {}
    for name, folder, file, blob in new:
        to = install_as(folder, file, {p.split("/")[2] for p in by_path} | ships)
        found, note = files_of(a.repo, folder, file, to), 0
        if to.lower() in ships:
            note = 1  # the game comes with a model of that name
        elif not all(allowed(f[0]) and by_path.get(f[0].lower(), name) == name for f in found):
            note = 2  # a name the game does not take, or that another model has: it is shown and cannot be installed
        else:
            by_path.update({f[0].lower(): name for f in found})
            for f in found:
                files[f[2]] = head[(f + [f[0]])[3 if len(f) > 3 else 0][len("models/player/"):]]
        sha = blob[:12]
        rows.append([name, folder, file, sha if sha + ".webp" in pics else "", os.path.getsize(os.path.join(a.repo, folder, file)), 2 if state[blob] == 2 else 3, found, note])
        print("  new: %s%s" % (name, ["", " (the game has one of that name)", " (cannot be installed: its name)"][note]))

    # ---- the branch ----

    blobs, fresh = tree(ref, "blobs") if ref else {}, {r[0] for r in rows}
    for m in catalog:
        if len(m) == 2:
            for path, _, sha, *source in m[1]:
                path = (source or [path])[0]
                if sha not in blobs:
                    if path[len("models/player/"):] not in head or digest(os.path.join(a.repo, path)) != sha:
                        if m[0] not in fresh:
                            print("  no longer in the archive, cannot be installed: " + m[0])
                        continue
                    blobs[sha] = head[path[len("models/player/"):]]
    blobs.update(files)
    listing = json.dumps({"format": 1, "commit": git("rev-parse", "HEAD"), "models": rows}, ensure_ascii=False, separators=(",", ":")) + "\n"
    leaf = lambda d: git("mktree", feed="".join("100644 blob %s\t%s\n" % (b, n) for n, b in sorted(d.items())))
    inner = "100644 blob %s\tnew.json\n" % git("hash-object", "-w", "--stdin", feed=listing) + ("040000 tree %s\tpics\n" % leaf(pics) if pics else "")
    note = "The models of the main branch as HAVOC NINE's site and game read them: blobs/ holds the files under their SHA-256, new/ the models its\nrepository does not have yet. Made by its tools/goldmine/update.py; do not edit.\n"
    top = "100644 blob %s\tREADME.txt\n040000 tree %s\tblobs\n040000 tree %s\tnew\n" % (git("hash-object", "-w", "--stdin", feed=note), leaf(blobs), git("mktree", feed=inner))
    top = git("mktree", feed=top)
    if ref and git("rev-parse", ref + "^{tree}") == top:
        print("nothing has changed"); commit = git("rev-parse", ref)
    else:
        commit = git("-c", "user.name=goldmine", "-c", "user.email=goldmine@users.noreply.github.com", "commit-tree", top, "-m", "The models for HAVOC NINE: %d files, %d new models" % (len(blobs), len(rows)))
    git("update-ref", "refs/heads/" + BRANCH, commit)
    print("%s: %d files, %d new models, %d pictures" % (BRANCH, len(blobs), len(rows), len(pics)))
finally:
    shutil.rmtree(tmp, ignore_errors=True)
