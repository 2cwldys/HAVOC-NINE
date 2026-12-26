#!/usr/bin/env python3
"""catalog.py -- the models a game can install from the Model Goldmine (docs/GOLDMINE.txt, section 5): h9web/modules/mods/goldmine.json.

    python tools/goldmine/catalog.py --repo <checkout of ts-model-goldmine>
    python tools/goldmine/catalog.py --repo <the same checkout> --store-branch goldmine-store

The first writes the list: every model on the page (havoc9.org/goldmine/models.json) with its files, their sizes and SHA-256. A model whose name the game's own models have too gets a
1 at its end: it is not installed, or it would take the place of the game's own. The game's menu only lists models/player/<name>/<name>.mdl, so
a file with another name than its folder is installed into a folder of its own name, and its path in the archive stands after its SHA-256.
The second makes a branch in the checkout that has the same files under blobs/<sha256>, which is how the game asks for them. It holds no new
file contents: git has them already, so pushing it sends a few hundred KB. Pushing is left to you.
"""
import argparse, hashlib, json, os, subprocess

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, "..", "..")
OUT = os.path.join(ROOT, "h9web", "modules", "mods", "goldmine.json")
STORE = "https://raw.githubusercontent.com/The-Specialists-Archive/ts-model-goldmine/goldmine-store/"
ap = argparse.ArgumentParser(); ap.add_argument("--repo", required=True); ap.add_argument("--store-branch"); a = ap.parse_args()


def git(*args, feed=None):
    # bytes, not text: on Windows text would give every line, and so every name in a tree, a carriage return
    return subprocess.run(["git", "-C", a.repo, *args], input=None if feed is None else feed.encode(), capture_output=True, check=True).stdout.decode().strip()


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


with open(os.path.join(ROOT, "havoc9.org", "goldmine", "models.json"), encoding="utf-8") as f:
    page = json.load(f)
if git("rev-parse", "HEAD") != page["commit"]:
    raise SystemExit("the checkout is not at the commit the page was made from: " + page["commit"])

if a.store_branch:
    with open(OUT, encoding="utf-8") as f:
        want = {p: sha for m in json.load(f)["models"] if len(m) == 2 for p, _, sha, *source in m[1] for p in (source or [p])}
    ids = {}
    for line in git("-c", "core.quotepath=off", "ls-tree", "-r", "HEAD", "models/player").splitlines():
        head, path = line.split("\t", 1)
        ids[path] = head.split()[2]
    blobs = git("mktree", feed="".join("100644 blob %s\t%s\n" % x for x in sorted({(ids[p], s) for p, s in want.items()}, key=lambda x: x[1])))
    note = git("hash-object", "-w", "--stdin", feed="The files of models/player of the main branch, named by their SHA-256.\nHAVOC NINE's Browse Content downloads models from here. Made by its tools/goldmine/catalog.py; do not edit.\n")
    top = git("mktree", feed="100644 blob %s\tREADME.txt\n040000 tree %s\tblobs\n" % (note, blobs))
    commit = git("commit-tree", top, "-m", "The models by their SHA-256, for HAVOC NINE's Browse Content")
    git("update-ref", "refs/heads/" + a.store_branch, commit)
    print("%s: %d files, commit %s" % (a.store_branch, len(set(want.values())), commit))
    raise SystemExit

ships = subprocess.run(["git", "-C", ROOT, "ls-files", "H9XASH/ts/models/player", "H9XASH/valve/models/player"], capture_output=True, check=True).stdout.decode()
ships, rows = {p.split("/")[4].lower() for p in ships.splitlines() if p.count("/") > 4}, []
if not ships:
    raise SystemExit("the game's own models were not found")
stems = [m[2][:-4].lower() for m in page["models"]]
for name, folder, file, *_ in page["models"]:
    files = [file]
    # <name>t.mdl holds the textures of <name>.mdl
    files += [f for f in os.listdir(os.path.join(a.repo, folder)) if f.lower() == file[:-4].lower() + "t.mdl"]
    was, to = folder.split("/")[2], file[:-4]
    if was.lower() != to.lower() and stems.count(to.lower()) > 1:
        to = was + "_" + to
    found = []
    for f in files:
        source = folder + "/" + f
        path = source if was.lower() == to.lower() else "models/player/%s/%s%s" % (to, to, f[len(file) - 4:])
        found.append([path, os.path.getsize(os.path.join(a.repo, source)), digest(os.path.join(a.repo, source))] + [source] * (path != source))
    rows.append([name, found] + [1] * (found[0][0].split("/")[2].lower() in ships))
rows.sort(key=lambda r: r[0].lower())
with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write('{"store":%s,"commit":"%s","models":[\n' % (json.dumps(STORE), page["commit"]))
    f.write(",\n".join(json.dumps(r, ensure_ascii=False, separators=(",", ":")) for r in rows) + "\n]}\n")
print("%d models, %d of them the game has already, %d files, %.0f MB" % (len(rows), sum(len(r) == 3 for r in rows), sum(len(r[1]) for r in rows), sum(s for s in {x[2]: x[1] for r in rows for x in r[1]}.values()) / 1e6))
