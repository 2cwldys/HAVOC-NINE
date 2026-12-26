"""common.py -- what encode.py, catalog.py and update.py share (docs/GOLDMINE.txt)."""
import hashlib, os, re, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
STORE = "https://raw.githubusercontent.com/The-Specialists-Archive/ts-model-goldmine/goldmine-store/"
SIDE = 4
# lighter than the game shows them: most of them wear black, on a dark page. The ground, (22, 11, 28), becomes goldmine.css's #26152f
LIFT = [round(255 * min(1, v / 255 * 1.35) ** 0.88) for v in range(256)] * 3


def webp(src, pics, sha, quality=55):
    """The site's two pictures of render.mjs's sheet: <sha>.webp, the model from the front, and <sha>_s.webp, from all round."""
    from PIL import Image
    im = Image.open(src).convert("RGB").point(LIFT); w = im.width // SIDE; h = im.height // SIDE
    im.save(os.path.join(pics, sha + "_s.webp"), quality=quality, method=6)
    im.crop((0, 0, w, h)).save(os.path.join(pics, sha + ".webp"), quality=70, method=6)


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def shipped():
    """The folders of the player models that HAVOC 9 comes with, in lower case."""
    out = subprocess.run(["git", "-C", ROOT, "ls-files", "H9XASH/ts/models/player", "H9XASH/valve/models/player"], capture_output=True, check=True).stdout.decode()
    names = {p.split("/")[4].lower() for p in out.splitlines() if p.count("/") > 4}
    if not names:
        raise SystemExit("the game's own models were not found")
    return names


def install_as(folder, file, taken):
    """The folder a model is installed in. The game's menu only lists models/player/<name>/<name>.mdl, so a file with another name than its
    folder gets a folder of its own name, or of both names when `taken` (lower case) has that one."""
    was, to = folder.split("/")[2], file[:-4]
    if was.lower() == to.lower():
        return was
    return was + "_" + to if to.lower() in taken else to


def files_of(repo, folder, file, to):
    """[[path to install at, size, sha256, its path in the archive when that is another one], ...] of a model; <name>t.mdl beside it holds its
    textures."""
    out = []
    for f in [file] + [f for f in os.listdir(os.path.join(repo, folder)) if f.lower() == file[:-4].lower() + "t.mdl"]:
        source, full = folder + "/" + f, os.path.join(repo, folder, f)
        path = source if folder == "models/player/" + to else "models/player/%s/%s%s" % (to, to, f[len(file) - 4:])
        out.append([path, os.path.getsize(full), digest(full)] + [source] * (path != source))
    return out


def allowed(path):
    """Whether the game takes a file of this path: the plain part of h9web/modules/mods/rules.js."""
    return len(path) <= 63 and re.fullmatch(r"[A-Za-z0-9_\-.+()!'&, /]+", path) and not any(p[0] == " " or p[-1] in ". " for p in path.split("/"))
