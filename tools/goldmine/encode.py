#!/usr/bin/env python3
"""encode.py -- the second half of the Model Goldmine's pictures (docs/GOLDMINE.txt): the site's small WebP files and its list.

    py -3 tools/goldmine/encode.py --work <render.mjs's folder> --repo <the same checkout> [--quality 55]

Writes havoc9.org/goldmine/pics/<picture>.webp (the model from the front), pics/<picture>_s.webp (from all round, four by four) and
models.json. Pictures no model has any more are removed. Needs Pillow.

covered.json, beside this file, names the marked models (cover.mjs changes it):
    "cover"  grey until the visitor asks to see it
    "none"   grey, and no picture is made or published
    "hide"   not on the page at all
"""
import argparse, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "havoc9.org", "goldmine")
REPO = "https://github.com/The-Specialists-Archive/ts-model-goldmine"
SIDE = 4
# lighter than the game shows them: most of them wear black, on a dark page. The ground, (22, 11, 28), becomes goldmine.css's #26152f
LIFT = [round(255 * min(1, v / 255 * 1.35) ** 0.88) for v in range(256)] * 3

ap = argparse.ArgumentParser()
ap.add_argument("--work", required=True); ap.add_argument("--repo", required=True); ap.add_argument("--quality", type=int, default=55)
a = ap.parse_args()

with open(os.path.join(HERE, "covered.json"), encoding="utf-8") as f:
    covered = {k.lower(): v for k, v in json.load(f)["models"].items()}
bad = [k for k, v in covered.items() if v not in ("cover", "none", "hide")]
if bad:
    sys.exit("covered.json: not \"cover\", \"none\" or \"hide\": " + ", ".join(bad))
with open(os.path.join(a.work, "models.json"), encoding="utf-8") as f:
    models = json.load(f)
commit = subprocess.run(["git", "-C", a.repo, "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()

names, rows, want = {}, [], {}
for m in models:
    folder = os.path.basename(m["dir"])
    names[folder] = names.get(folder, 0) + 1
unknown = [k for k in covered if k not in {n.lower() for n in names}]
if unknown:
    print("covered.json names models that are not there: " + ", ".join(unknown))
# a file under a covered name is covered under its other names too, by the strictest mark
state = {}
for m in models:
    c = {"cover": 1, "none": 2, "hide": 3}.get(covered.get(os.path.basename(m["dir"]).lower()), 0)
    state[m["sha"]] = max(state.get(m["sha"], 0), c)
for m in models:
    folder = os.path.basename(m["dir"]); c = state[m["sha"]]
    if c == 3:
        continue
    src = os.path.join(a.work, m["sha"] + ".png")
    have = c < 2 and not m.get("error") and os.path.exists(src)
    if have:
        want[m["sha"]] = src
    rows.append([folder if names[folder] == 1 else folder + " / " + m["file"][:-4], m["dir"], m["file"], m["sha"] if have or c == 2 else "", m["bytes"], c])

pics = os.path.join(OUT, "pics"); os.makedirs(pics, exist_ok=True)
def one(item):
    sha, src = item
    im = Image.open(src).convert("RGB").point(LIFT); w = im.width // SIDE; h = im.height // SIDE
    im.save(os.path.join(pics, sha + "_s.webp"), quality=a.quality, method=6)
    im.crop((0, 0, w, h)).save(os.path.join(pics, sha + ".webp"), quality=70, method=6)
with ThreadPoolExecutor(4) as ex:
    list(ex.map(one, want.items()))
for f in os.listdir(pics):
    if f.removesuffix(".webp").removesuffix("_s") not in want:
        os.remove(os.path.join(pics, f))
rows.sort(key=lambda r: r[0].lower())
with open(os.path.join(OUT, "models.json"), "w", encoding="utf-8", newline="\n") as f:
    f.write('{"repo":%s,"commit":"%s","angles":%d,"models":[\n' % (json.dumps(REPO), commit, SIDE * SIDE))
    f.write(",\n".join(json.dumps(r, ensure_ascii=False, separators=(",", ":")) for r in rows) + "\n]}\n")
size = sum(os.path.getsize(os.path.join(pics, f)) for f in os.listdir(pics))
print("%d models, %d pictures, %.1f MB; %d covered, %d without a picture" % (len(rows), len(want), size / 1e6, sum(r[5] > 0 for r in rows), sum(r[3] not in want for r in rows)))
