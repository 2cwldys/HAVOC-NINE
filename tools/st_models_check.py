#!/usr/bin/env python3
"""st_models_check.py -- every model and sprite Strategy names is on disk, and every one a plugin sets is precached (docs\\PITFALLS.txt, 4).

    python tools/st_models_check.py
    python tools/st_models_check.py --self-test

What it reads:
  - the Strategy plugins (AMXMODX/plugins/st_*.sma and their st_*.inc), the reTS game library's vehicles and helicopter
    (reTS/dlls/h9_vehicle*, h9_heli*) and the client's Strategy code (reTS/cl_dll/h9_strategy*, h9_commander*, h9_vehicle*,
    h9_heli*, h9_stfx*, h9_medpack*): every "models/....mdl" and "sprites/....spr" written out in them;
  - every h9_st_*.bsp map in H9XASH/ts/maps: the .mdl and .spr its entities name (st_prop's "model", env_model's, ...).

FAILS (exit 1) when
  1. such a file is in neither H9XASH/ts nor H9XASH/valve, written exactly so (a Linux server tells case apart), or
  2. a plugin sets a model by name (engfunc(EngFunc_SetModel, ent, "x") or entity_set_model, a string or a #define of one) that
     the same plugin never precaches (precache_model / EngFunc_PrecacheModel of that string or #define).
A name in OPTIONAL passes while the file its code takes instead is there.
A path the code puts together (format, snprintf) is not followed: the map's own models are read from its entities instead.
Standard library only.
"""
import os
import re
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
GAME_DIRS = ["H9XASH/ts", "H9XASH/valve"]
SOURCES = [
    ("AMXMODX/plugins", re.compile(r"^st_\w+\.(sma|inc)$")),
    ("AMXMODX/plugins/include", re.compile(r"^st_\w+\.inc$")),
    ("reTS/dlls", re.compile(r"^h9_(vehicle|heli)\w*\.(cpp|h)$")),
    ("reTS/cl_dll", re.compile(r"^h9_(strategy|commander|vehicle|heli|stfx|medpack)\w*\.(cpp|h)$")),
]
MAPS = ("H9XASH/ts/maps", re.compile(r"^h9_st_\w+\.bsp$"))

# A file that may be missing: the source looks for it (file_exists) and takes another until it is there. The name -> what it takes instead.
OPTIONAL = {
    "models/h9/strategy/st_mine.mdl": "models/h9/strategy/st_charge.mdl",  # st_mines.sma plugin_precache, STRATEGY.txt 8.14
}

PATH = re.compile(r"\"((?:models|sprites)/[^\"%\s]+?\.(?:mdl|spr))\"", re.I)
DEFINE = re.compile(r"^\s*#define\s+(\w+)\s+\"([^\"]+)\"", re.M)
SETMODEL = re.compile(r"(?:engfunc\s*\(\s*EngFunc_SetModel\s*,|entity_set_model\s*\()\s*[^,]+,\s*(\"[^\"]+\"|\w+)\s*\)")
PRECACHE = re.compile(r"(?:precache_model\s*\(|engfunc\s*\(\s*EngFunc_PrecacheModel\s*,)\s*(\"[^\"]+\"|\w+)\s*\)")


def strip_comments(s):
    """// and /* */ comments out (line breaks kept); strings left whole."""
    out, i, n = [], 0, len(s)
    while i < n:
        if s.startswith("//", i):
            j = s.find("\n", i)
            i = n if j < 0 else j
        elif s.startswith("/*", i):
            j = s.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * s.count("\n", i, j))
            i = j
        elif s[i] == '"':
            j = i + 1
            while j < n and s[j] != '"' and s[j] != "\n":
                j += 2 if s[j] in "\\^" else 1
            out.append(s[i:j + 1])
            i = j + 1
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


def on_disk(rel, root=ROOT):
    """True when rel is a file under a game folder, every part written exactly as on disk."""
    for g in GAME_DIRS:
        here = os.path.join(root, g)
        ok = True
        for part in rel.split("/"):
            try:
                names = os.listdir(here)
            except OSError:
                ok = False
                break
            if part not in names:
                ok = False
                break
            here = os.path.join(here, part)
        if ok and os.path.isfile(here):
            return True
    return False


def map_models(path):
    """The .mdl and .spr a BSP's entities name, as (classname, key, value); none for a Git LFS pointer (a checkout without LFS)."""
    with open(path, "rb") as f:
        head = f.read(4 + 8)
        if head.startswith(b"version ") or len(head) < 12:
            return []
        off, length = struct.unpack_from("<ii", head, 4)
        f.seek(off)
        text = f.read(length).decode("latin1", "replace")
    out = []
    for block in re.findall(r"\{([^{}]*)\}", text):
        kv = re.findall(r"\"([^\"]*)\"\s+\"([^\"]*)\"", block)
        cls = dict(kv).get("classname", "?")
        for k, v in kv:
            if re.search(r"\.(mdl|spr)$", v, re.I) and not v.startswith("*"):
                out.append((cls, k, v.replace("\\", "/")))
    return out


def unprecached_sets(text):
    """The names a plugin sets as a model without precaching them: [(line, name)]."""
    defines = dict(DEFINE.findall(text))
    resolve = lambda tok: tok[1:-1] if tok.startswith('"') else defines.get(tok)
    cached = set()
    for m in PRECACHE.finditer(text):
        v = resolve(m.group(1))
        if v:
            cached.add(v.lower())
    bad = []
    for m in SETMODEL.finditer(text):
        v = resolve(m.group(1))
        if v is None:
            continue  # a variable: where it comes from is not followed
        if v.lower() not in cached:
            bad.append((text.count("\n", 0, m.start()) + 1, v))
    return bad


def source_files(root=ROOT):
    for folder, pat in SOURCES:
        d = os.path.join(root, folder)
        if not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            if pat.match(name):
                yield os.path.join(d, name)


def check(root=ROOT):
    problems, seen = [], {}
    for path in source_files(root):
        with open(path, encoding="latin1") as f:
            text = strip_comments(f.read())
        rel = os.path.relpath(path, root).replace("\\", "/")
        for m in PATH.finditer(text):
            seen.setdefault(m.group(1), f"{rel}:{text.count(chr(10), 0, m.start()) + 1}")
        if path.endswith(".sma"):
            for line, v in unprecached_sets(text):
                problems.append(f"{rel}:{line}: sets the model {v} that this plugin never precaches")
    d = os.path.join(root, MAPS[0])
    if os.path.isdir(d):
        for name in sorted(os.listdir(d)):
            if MAPS[1].match(name):
                for cls, key, v in map_models(os.path.join(d, name)):
                    seen.setdefault(v, f"{MAPS[0]}/{name}: {cls} \"{key}\"")
    for v, where in sorted(seen.items()):
        if not on_disk(v, root) and not (v in OPTIONAL and on_disk(OPTIONAL[v], root)):
            problems.append(f"{where}: {v} is not in {' or '.join(GAME_DIRS)} (written exactly so)")
    return problems, len(seen)


def self_test():
    import tempfile
    with tempfile.TemporaryDirectory() as t:
        os.makedirs(os.path.join(t, "H9XASH/ts/models/h9"))
        os.makedirs(os.path.join(t, "AMXMODX/plugins"))
        os.makedirs(os.path.join(t, "H9XASH/ts/maps"))
        open(os.path.join(t, "H9XASH/ts/models/h9/a.mdl"), "wb").close()
        with open(os.path.join(t, "AMXMODX/plugins/st_x.sma"), "w") as f:
            f.write('#define GOOD "models/h9/a.mdl"\n#define BAD "models/h9/b.mdl"\n'
                    'public plugin_precache() { precache_model(GOOD); }\n'
                    'f(e) { engfunc(EngFunc_SetModel, e, GOOD); engfunc(EngFunc_SetModel, e, BAD);\n'
                    ' entity_set_model(e, "models/h9/A.mdl"); // "models/h9/gone.mdl" in a comment\n}\n')
        ents = b'{\n"classname" "st_prop"\n"model" "models/h9/missing.mdl"\n}\n{\n"classname" "worldspawn"\n}\n'
        with open(os.path.join(t, "H9XASH/ts/maps/h9_st_test.bsp"), "wb") as f:
            f.write(struct.pack("<i", 30) + struct.pack("<ii", 12 + 8 * 14, len(ents)) + b"\0" * (8 * 14) + ents)
        problems, n = check(t)
        text = "\n".join(problems)
        # the engine's precache list is read without regard to case, the disk of a Linux server is not
        expect = ["sets the model models/h9/b.mdl", "models/h9/b.mdl is not in", "models/h9/A.mdl is not in",
                  "models/h9/missing.mdl is not in"]
        ok = all(e in text for e in expect) and "gone.mdl" not in text and "a.mdl is not in" not in text and len(problems) == 4
        print("self-test", "passed" if ok else "FAILED", f"({len(problems)} problems, {n} names)")
        if not ok:
            print(text)
        return 0 if ok else 1


def main():
    if "--self-test" in sys.argv[1:]:
        return self_test()
    problems, n = check()
    for p in problems:
        print(p)
    print(f"st_models_check: {n} model and sprite names, {len(problems)} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
