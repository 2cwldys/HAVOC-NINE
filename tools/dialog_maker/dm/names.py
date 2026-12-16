"""What a story may name: the items, monsters, maps, jobs and models there are, read from the repository (or from a game folder). Nothing
here is a list of its own, but for the skills, the voices and the modes, which the game's code has fixed (tests/test_dialog.py
compares the skills with that code). ASCII only."""
from __future__ import annotations

import glob
import os
import re
import struct

SKILLS = ["swordsmanship", "martialarts", "smallarms", "axehandling", "bluntarms", "polearms", "sidearms", "primaries", "specials",
          "heavy", "energy"]
SOUND = re.compile(r"^(?=.{1,58}\Z)[A-Za-z0-9_-]+(/[A-Za-z0-9_-]+)*\.wav\Z")  # a line's sound, named as below sound/
VOICES = ["man", "woman", "mech", "bot", "droid", "msr_man", "msr_woman"]
MODES = ["roleplay", "adventure", "survival"]


def plain(name: str) -> str:
    """A name as the game compares it: small letters, everything but letters and digits an underscore."""
    return re.sub(r"[^a-z0-9]", "_", name.lower())


def _read(path: str) -> str:
    with open(path, "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


class Names:
    """root: the repository. A part that is not found there is None: names of that sort are then not checked."""

    def __init__(self, root: str | None = None, game: str | None = None, script_names: bool = False):
        here = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
        self.root = root or here
        self.game = game or os.path.join(self.root, "H9XASH")
        self.script_names = script_names  # the names the item scripts have, as msscript without the game says them
        self.beside = None  # a folder of sounds that build and install copy: the story folder's sound
        self.plays = self.game  # the game whose sounds a story can use: the one it is installed in
        self._made = {}

    def _once(self, key, make):
        if key not in self._made:
            self._made[key] = make()
        return self._made[key]

    def _scripts(self, sub: str) -> dict:
        """name -> file, ours before Classic's."""
        out = {}
        for d in ("scripts-classic", "scripts"):
            for p in glob.glob(os.path.join(glob.escape(os.path.join(self.root, "msscript", d, sub)), "*.script")):
                out[os.path.splitext(os.path.basename(p))[0]] = p
        return out

    def items(self) -> dict | None:
        """item script -> the name players read."""
        def make():
            out, table = {}, os.path.join(self.root, "msscript", "src", "plugin", "itemmodels.cpp")
            ours = {}
            if os.path.isfile(table) and not self.script_names:
                for m in re.finditer(r'^\s*\{"([a-z0-9_]+)",(.*)\},', _read(table), re.M):
                    texts = re.findall(r'"((?:[^"\\]|\\.)*)"', re.sub(r'M\("[^"]*"\)', "", m.group(2)))
                    if len(texts) >= 2 and " " in texts[-1]:
                        ours[m.group(1)] = texts[-2]
            for name, path in self._scripts("items").items():
                if re.search(r"(^|_)(base|proj|debug)(_|$)|_cl$|^ammo_primary$", name):
                    continue
                m = re.search(r"^[ \t]*name[ \t]+(?:an?\||some\||the\|)?([^\r\n]+?)[ \t]*$", _read(path), re.M)
                if m:
                    out[name] = ours.get(name, m.group(1).split("|")[-1])[:32]
            return out or None
        return self._once("items", make)

    def belongings(self) -> dict:
        """The item scripts that are Apollo RP items: script -> that item."""
        def make():
            out = {}
            for name, path in self._scripts("items").items():
                m = re.search(r'^\s*const\s+BELONGING\s+"([^"]+)"', _read(path), re.M)
                if m:
                    out[name] = m.group(1)
            return out
        return self._once("belongings", make)

    def arp_items(self) -> list | None:
        def make():
            out = set()
            for p in glob.glob(os.path.join(glob.escape(os.path.join(self.root, "H9ApolloRP", "base", "addons", "amxmodx", "scripting")), "*.sma")):
                out |= set(re.findall(r'ARP_RegisterItem\("([^"]+)"', _read(p)))
            return sorted(out) or None
        return self._once("arp_items", make)

    def monsters(self) -> dict | None:
        def make():
            out = {}
            for name, path in self._scripts("monsters").items():
                if re.search(r"(^|_)(base|cl|leash|rocket|flinch|shield|debug|externals)(_|$)", name):
                    continue
                script = _read(path)
                m = re.search(r"^[ \t]*name[ \t]+([^\r\n]+?)[ \t]*$", script, re.M)
                shown = m.group(1) if m else ""
                const = re.search(r'^[ \t]*const[ \t]+%s[ \t]+"([^"]+)"' % re.escape(shown), script, re.M)  # a name that stands in a constant
                shown = (const.group(1) if const else shown).split("|")[-1]
                out["monsters/" + name] = shown if shown and not re.match(r"^[A-Z_]+$", shown) else name.replace("_", " ").title()
            return out or None
        return self._once("monsters", make)

    def race_of(self, monster: str) -> str:
        """The race of monsters/NAME: its script's own, else the first that a script it includes has."""
        scripts, seen = self._once("monster_scripts", lambda: self._scripts("monsters")), set()

        def look(name):
            if name in seen or name not in scripts:
                return ""
            seen.add(name)
            text = _read(scripts[name])
            m = re.search(r"^[ \t]*race[ \t]+(\w+)", text, re.M)
            if m:
                return m.group(1).lower()
            return next(filter(None, map(look, re.findall(r"^[ \t]*#include[ \t]+(?:\[\w+\][ \t]+)?monsters/(\w+)", text, re.M))), "")
        return look(monster.split("/")[-1])

    def races(self) -> list | None:
        def make():
            p = os.path.join(self.root, "msscript", "scripts", "races.script")
            if not os.path.isfile(p):
                p = os.path.join(self.root, "msscript", "scripts-classic", "races.script")
            return sorted(set(re.findall(r"reg\.race\.name\s+(\w+)", _read(p)))) if os.path.isfile(p) else None
        return self._once("races", make)

    def maps(self) -> list | None:
        def make():
            found = glob.glob(os.path.join(glob.escape(os.path.join(self.game, "ts", "maps")), "*.bsp"))
            return sorted(os.path.splitext(os.path.basename(p))[0] for p in found) or None
        return self._once("maps", make)

    def jobs(self) -> list | None:
        def make():
            out = set()
            for base in (os.path.join(self.root, "H9ApolloRP", "base"), os.path.join(self.game, "ts")):
                for p in glob.glob(os.path.join(glob.escape(os.path.join(base, "addons", "amxmodx", "configs", "arp", "maps")), "*", "*.sql")):
                    out |= set(re.findall(r"INTO arp_jobs VALUES \('((?:[^']|'')+)'", _read(p)))
            return sorted(out) or None
        return self._once("jobs", make)

    def teams(self) -> list | None:
        def make():
            p = os.path.join(self.root, "H9ApolloRP", "base", "addons", "amxmodx", "scripting", "ARP_Core.sma")
            m = re.search(r"g_H9TeamNames\[[^\]]*\]\[\]\s*=\s*\{([^}]*)\}", _read(p)) if os.path.isfile(p) else None
            return [t for t in re.findall(r'"([^"]*)"', m.group(1)) if t] if m else None
        return self._once("teams", make)

    def classes(self) -> list | None:
        def make():
            p = os.path.join(self.root, "msscript", "src", "character", "classes.cpp")
            return re.findall(r'^\t\{\s*\n\t\t"([a-z]+)",', _read(p), re.M) or None if os.path.isfile(p) else None
        return self._once("classes", make)

    def model(self, name: str) -> str | None:
        """The file of a model named as a script names it (below models/), None when there is none."""
        for folder in ("ts", "valve"):
            p = os.path.join(self.game, folder, "models", *name.split("/"))
            if os.path.isfile(p):
                return p
        return None

    def _sound_folders(self) -> list:
        return ([self.beside] if self.beside else []) + [os.path.join(self.plays, *p, "sound") for p in (("ts",), ("valve",), ())]

    def sounds(self) -> list:
        """The sounds a line can have: those beside the stories first, then the game's."""
        out = {}
        for top in self._sound_folders():
            here = []
            for folder, _, files in os.walk(top):
                here += [os.path.relpath(os.path.join(folder, f), top).replace(os.sep, "/") for f in files]
            out.update((f, None) for f in sorted(here) if SOUND.match(f))
        return list(out)

    def sound(self, name: str) -> str | None:
        """The file of a sound named as below sound/: beside the stories, or in the game. None: there is none."""
        for top in self._sound_folders():
            p = os.path.join(top, *name.split("/"))
            if os.path.isfile(p):
                return p
        return None

    def have_models(self) -> bool:
        return os.path.isdir(os.path.join(self.game, "ts", "models"))

    def sequences(self, name: str) -> list | None:
        """A model's animations; None when the file cannot be read here (a pointer of a checkout without its big files)."""
        p = self.model(name)
        if not p:
            return None
        with open(p, "rb") as f:
            data = f.read()
        if data[:4] != b"IDST" or len(data) < 244:
            return None
        count, at = struct.unpack_from("<ii", data, 164)
        if count < 0 or at < 0 or at + count * 176 > len(data):
            return None
        return [data[at + i * 176:at + i * 176 + 32].split(b"\0")[0].decode("latin-1") for i in range(count)]

    def models(self, text: str = "") -> list:
        top = os.path.join(self.game, "ts", "models", "player")
        out = []
        for p in glob.glob(os.path.join(glob.escape(top), "*", "*.mdl")):
            folder, f = os.path.basename(os.path.dirname(p)), os.path.basename(p)
            if os.path.splitext(f)[0].lower() == folder.lower() and text.lower() in folder.lower():
                out.append("player/%s/%s" % (folder, f))
        return sorted(out, key=str.lower)

    def item_name(self, item: str) -> str:
        if item.lower().startswith("arp:"):
            return item[4:].replace("_", " ")
        return (self.items() or {}).get(item, item)

    def list(self, what: str, text: str = "") -> list:
        """For the list command and tool: what there is, each with the name players read."""
        sorts = {
            "items": lambda: ["%s  (%s)" % kv for kv in sorted((self.items() or {}).items())],
            "arp items": lambda: ["arp:" + i for i in self.arp_items() or []],
            "monsters": lambda: ["%s  (%s)" % kv for kv in sorted((self.monsters() or {}).items())] + ["race:" + r for r in self.races() or []] + ["any"],
            "maps": lambda: self.maps() or [],
            "jobs": lambda: self.jobs() or [],
            "teams": lambda: self.teams() or [],
            "classes": lambda: self.classes() or [],
            "skills": lambda: SKILLS + ["best"],
            "voices": lambda: VOICES,
            "modes": lambda: MODES,
            "models": lambda: self.models(),
            "sounds": self.sounds,
        }
        if what not in sorts:
            raise ValueError("list one of: " + ", ".join(sorts))
        return [row for row in sorts[what]() if text.lower() in row.lower()]
