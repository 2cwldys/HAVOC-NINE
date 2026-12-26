#!/usr/bin/env python3
"""catalog.py -- the models a game can install from the Model Goldmine (docs/GOLDMINE.txt, section 5): h9web/modules/mods/goldmine.json.

    python tools/goldmine/catalog.py --repo <checkout of ts-model-goldmine>

Every model on the page (havoc9.org/goldmine/models.json) with its files, their sizes and SHA-256; run it after encode.py. A model whose name
the game's own models have too gets a 1 at its end: it is not installed, or it would take the place of the game's own. The path in the archive
stands after a file's SHA-256 when it is installed at another one (common.py, install_as).
"""
import argparse, json, os, subprocess
from common import ROOT, STORE, files_of, install_as, shipped

ap = argparse.ArgumentParser(); ap.add_argument("--repo", required=True); a = ap.parse_args()
with open(os.path.join(ROOT, "havoc9.org", "goldmine", "models.json"), encoding="utf-8") as f:
    page = json.load(f)
if subprocess.run(["git", "-C", a.repo, "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip() != page["commit"]:
    raise SystemExit("the checkout is not at the commit the page was made from: " + page["commit"])
ships, stems, rows = shipped(), [m[2][:-4].lower() for m in page["models"]], []
for name, folder, file, *_ in page["models"]:
    to = install_as(folder, file, {s for s in stems if stems.count(s) > 1} if folder.split("/")[2].lower() != file[:-4].lower() else ())
    rows.append([name, files_of(a.repo, folder, file, to)] + [1] * (to.lower() in ships))
rows.sort(key=lambda r: r[0].lower())
with open(os.path.join(ROOT, "h9web", "modules", "mods", "goldmine.json"), "w", encoding="utf-8", newline="\n") as f:
    f.write('{"store":%s,"commit":"%s","models":[\n' % (json.dumps(STORE), page["commit"]))
    f.write(",\n".join(json.dumps(r, ensure_ascii=False, separators=(",", ":")) for r in rows) + "\n]}\n")
print("%d models, %d of them the game has already, %.0f MB" % (len(rows), sum(len(r) == 3 for r in rows), sum({x[2]: x[1] for r in rows for x in r[1]}.values()) / 1e6))
