"""The optional helper: a small AI model on this PC that chooses the repair loop's next action. Off unless --agent is given, and never needed.

    status()                 None when it can run, else why not in a few words
    fetch(log, yes)          setup --with-agent / h9modelgen --fetch-agent: says the size, asks, downloads into model/agent (pinned, resumed, size
                             and sha256 checked); refused when the disk would be left with less than 15 GB free
    remove(log)              h9modelgen --remove-agent: deletes what fetch() brought, nothing else
    helper(log)              the helper for one repair, or None with a line why not; close() when done

What it is given: a picture of the model in the fixed poses, one of the worst place, SMAK's test list, what is over the limits, the table of
actions (smaktest.ACTIONS) and what was tried. What it may answer: ONE action of that table with an area and a strength, held to that form by
the runner's grammar and checked once more by smaktest.allowed(); anything else is ignored. No code, no file names, no shell, no network. The
measurements decide whether its step is kept, and it never decides that a model is good. When it is missing, slow or failing the loop's own rules
go on. The runner (llama.cpp's command-line program) is started for one answer and ends with it: no port, no service, the card is free again.
ASCII only.
"""
from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from mg import paths

MANIFEST = Path(__file__).resolve().parent / "agent_files.json"
FOLDER = paths.MODEL / "agent"
SLOW = 180.0           # seconds an answer may take
FAILS = 2              # answers in a row that are of no use: then the rules go on alone
TOLD = 6               # so many of the last tries are told
FLAGS = (getattr(subprocess, "CREATE_NO_WINDOW", 0) | getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0)) if os.name == "nt" else 0


def _manifest() -> dict:
    return json.loads(MANIFEST.read_text(encoding="ascii"))


def _runner(man) -> dict | None:
    return man["runner"].get("windows" if os.name == "nt" else "linux" if sys.platform.startswith("linux") else "")


def _program() -> Path | None:
    name = "llama-mtmd-cli" + (".exe" if os.name == "nt" else "")
    return next((p for p in sorted((FOLDER / "runner").rglob(name)) if p.is_file()), None) if (FOLDER / "runner").is_dir() else None


def status() -> str | None:
    from mg import fetch as FE
    if not FE.present(FOLDER, _manifest()["files"]) or _program() is None:
        return "not installed (setup --with-agent, or h9modelgen --fetch-agent)"
    return None


def fetch(log=print, yes: bool = False) -> bool:
    from mg import fetch as FE
    man = _manifest()
    run = _runner(man)
    if run is None:
        log("the helper's runner is not made for this system: nothing was fetched")
        return False
    if status() is None:
        log("the helper is already there: %s" % FOLDER)
        return True
    want = [f for f in man["files"] + ([run] if _program() is None else []) if not ((FOLDER / f["path"]).is_file() and (FOLDER / f["path"]).stat().st_size == f["size"])]
    have = sum((FOLDER / (f["path"] + ".part")).stat().st_size for f in want if (FOLDER / (f["path"] + ".part")).is_file())
    need = sum(f["size"] for f in want) - have
    near = FOLDER
    while not near.exists():
        near = near.parent
    free = shutil.disk_usage(near).free
    room = need + 3 * run["size"]                       # (and the runner unpacked)
    log("the helper: Qwen3-VL-8B-Instruct, 4 bit (Apache-2.0, huggingface.co/Qwen) and llama.cpp %s (MIT, github.com/ggml-org)" % man["runner"]["release"])
    log("to download: %.2f GB into %s; free on that disk: %.1f GB, after it %.1f GB" % (need / 1e9, FOLDER, free / 1e9, (free - room) / 1e9))
    if free - room < man["keep_free_gb"] * 1e9:
        log("refused: less than %d GB would stay free. Nothing was fetched" % man["keep_free_gb"])
        return False
    if not yes:
        try:
            said = input("  Download it now? [y/N] ")
        except EOFError:
            said = ""
        if said.strip().lower() not in ("y", "yes"):
            log("nothing was fetched")
            return False
    FE.fetch_all(FOLDER, man["files"], log)
    if _program() is None:
        pack = FOLDER / run["path"]
        FE.download(run["url"], pack, run["size"], run["kind"], run["hash"], log)
        _unpack(pack, FOLDER / "runner")
        pack.unlink()
    ok = status() is None
    log("the helper is ready: %s" % FOLDER if ok else "the helper is not complete: run it again")
    return ok


def _unpack(pack: Path, to: Path):
    """The runner's archive into a folder of its own; no entry may lead out of it."""
    import tarfile
    import zipfile
    tmp = to.with_name("runner.new")
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    root = tmp.resolve()
    if pack.suffix == ".zip":
        with zipfile.ZipFile(pack) as z:
            for n in z.namelist():
                if not (root / n).resolve().is_relative_to(root):
                    raise RuntimeError("the runner's archive holds a path out of its folder: %s" % n)
            z.extractall(root)
    else:
        with tarfile.open(pack) as t:
            t.extractall(root, filter="data")
    shutil.rmtree(to, ignore_errors=True)
    os.replace(tmp, to)


def remove(log=print) -> bool:
    man = _manifest()
    if not FOLDER.is_dir():
        log("the helper is not there: nothing to remove")
        return True
    names = [f["path"] for f in man["files"]] + [r["path"] for k, r in man["runner"].items() if isinstance(r, dict)]
    for n in [x for n in names for x in (n, n + ".part")]:
        if (FOLDER / n).is_file():
            (FOLDER / n).unlink()
    for d in ("runner", "runner.new"):
        shutil.rmtree(FOLDER / d, ignore_errors=True)
    if not any(FOLDER.iterdir()):
        FOLDER.rmdir()
        log("the helper is removed: %s" % FOLDER)
    else:
        log("the helper is removed; other files in %s were left alone" % FOLDER)
    return True


def helper(log=print):
    why = status()
    if why:
        log("helper: %s; the built-in rules choose" % why)
        return None
    return Helper(log)


NOTES = """You help to repair a playermodel for GoldSrc (one bone a point, about 2000 triangles). You see it in fixed poses: standing, from behind, walking,
running, aiming up, aiming down, crouching. The second picture, when there is one, is its worst place. left and right are the character's own.
Choose the ONE action most likely to mend the worst fault. A program carries it out, measures, and undoes it when it did not help.
What the actions are for:
- ring: long torn triangles where a joint bends (shoulder, elbow, wrist, hip, knee, ankle). A larger strength sets the rings farther apart.
- seams: points beside a joint follow the wrong bone (a piece of the chest goes with the arm).
- smooth: a crumpled or creased surface. Few rounds first; many rounds flatten the shape.
- spikes: single points stand far out.
- one: a small part should be stiff and is torn between bones (a hand, a foot, a head).
- limb: a limb does not move with its bones. part: an arm is joined to the body. holes: open edges. budget: too many triangles.
Do not repeat an action on the same area that was undone, unless its strength is quite different."""


class Helper:
    def __init__(self, log=print):
        self.log, self.off, self.bad, self.asked, self.used, self.seconds = log, False, 0, 0, 0, 0.0
        self.dir = tempfile.mkdtemp(prefix="h9modelgen-helper-")

    def close(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def told(self) -> dict:
        return {"asked": self.asked, "answers used": self.used, "seconds": round(self.seconds, 1), "stopped": self.off}

    def _grammar(self, actions, areas) -> str:
        alt = lambda xs: " | ".join('"%s"' % x for x in xs)  # noqa: E731
        return ('root ::= "{\\"action\\": \\"" action "\\", \\"area\\": \\"" area "\\", \\"strength\\": " strength "}"\n'
                'action ::= %s\narea ::= %s\nstrength ::= [0-9] [0-9]? ("." [0-9])?\n' % (alt(actions), alt(areas)))

    def pick(self, w, faults: list, smak: dict | None, tried: list, blender: bool, pictures=()):
        """(action, area, strength) from the table, or None: the rules choose."""
        from mg import smaktest as ST
        from mg import touch as T
        kinds = {f["kind"] for f in faults}
        rows = [r for r in ST.table() if set(r["for"]) & kinds and r["action"] not in ST.ON_FILE and (blender or r["by"] != "Blender")]
        if not rows:
            return None
        span = lambda r: "" if r["strength"] is None else "; strength %g to %g, usually %g" % tuple(r["strength"][k] for k in ("least", "most", "usual"))  # noqa: E731
        text = [NOTES, "", "Over the limits, the worst first:"] + ["- %s: %s" % (f["area"], f["what"]) for f in faults[:8]]
        text += ["", "SMAK's test of the file:"] + ["- %s: %s" % (r["test"], r["said"]) for r in (smak or {}).get("rows", []) if not r["ok"]]
        text += ["", "Tried so far:"] + (["- %s on %s, strength %s: %s (%s)" % (x["action"], x["where"], x["strength"], "kept" if x["kept"] else "undone", x["why"][:120])
                                          for x in tried[-TOLD:]] or ["- nothing yet"])
        text += ["", "The actions:"] + ["- %s: %s%s" % (r["action"], r["does"], span(r)) for r in rows]
        text += ["", 'Answer with one line: {"action": "...", "area": "...", "strength": 1}  (strength 0: the usual one)']
        t0 = time.time()
        self.asked += 1
        try:
            got = self._ask("\n".join(text), self._grammar([r["action"] for r in rows], T.AREAS), [p for p in pictures if p and os.path.isfile(p)])
            action, area, strength = got["action"], got["area"], got["strength"]
            span = ST.ACTIONS.get(action, (0, 0, None))[2]
            strength = None if span is None else span[1] if not strength else strength
            got = ST.allowed(action, area, strength)
        except (RuntimeError, OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as e:
            self.bad += 1
            self.off = self.bad >= FAILS
            self.log("helper: no use (%s): the rules choose%s" % (str(e).splitlines()[0][:160], " from here on" if self.off else ""))
            return None
        finally:
            self.seconds += time.time() - t0
        self.bad = 0
        self.used += 1
        self.log("helper: %s%s%s (%.0f s)" % (got[0], " on the " + got[1] if got[1] else "", "" if got[2] is None else ", strength %g" % got[2], time.time() - t0))
        return got

    def _ask(self, text: str, grammar: str, pictures: list) -> dict:
        exe = _program()
        if exe is None:
            raise RuntimeError("its runner is gone")
        man = _manifest()["files"]
        with open(os.path.join(self.dir, "ask.gbnf"), "w", encoding="ascii") as f:
            f.write(grammar)
        with open(os.path.join(self.dir, "ask.txt"), "w", encoding="ascii", errors="replace") as f:
            f.write(text)
        cmd = [str(exe), "-m", str(FOLDER / man[0]["path"]), "--mmproj", str(FOLDER / man[1]["path"]), "--offline", "-ngl", "99", "-c", "8192", "-n", "80", "-t", "4",
               "--temp", "0", "--seed", "1", "--no-warmup", "--grammar-file", os.path.join(self.dir, "ask.gbnf"), "-f", os.path.join(self.dir, "ask.txt")]
        for p in pictures[:2]:
            cmd += ["--image", p]
        env = {k: v for k, v in os.environ.items() if not k.startswith(("LLAMA_", "HF_", "ANTHROPIC", "OPENAI"))}
        p = subprocess.run(cmd, stdin=subprocess.DEVNULL, capture_output=True, timeout=SLOW, creationflags=FLAGS, env=env, cwd=self.dir)
        out = p.stdout.decode("utf-8", "replace")
        m = re.search(r'\{"action": "[^"]*", "area": "[^"]*", "strength": [0-9.]+\}', out)
        if p.returncode != 0 and not m:
            err = [x for x in p.stderr.decode("utf-8", "replace").splitlines() if "error" in x.lower() or "failed" in x.lower()]
            raise RuntimeError("the runner ended with %d: %s" % (p.returncode, (err or ["no message"])[-1][:200]))
        if not m:
            raise RuntimeError("no action in its answer: %s" % " ".join(out.split())[:100])
        return json.loads(m.group(0))
