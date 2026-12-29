"""The index of cvars and commands, read from CVARS.md, COMMANDS.txt (or commands.cfg), the game's .cfg files and the other documents.

It is kept in memory and built again whenever one of those files changes (their times and sizes are compared before each use).
Every fact kept here carries the file and line it came from. ASCII only.
"""
from __future__ import annotations

import os
import re
from pathlib import Path

from core.paths import Sources

NAME_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]{1,63}$")
CFG_LINE = re.compile(r'^\s*([A-Za-z_][A-Za-z0-9_]*)[ \t]+("[^"]*"|[^\s";/][^\s";]*)[ \t]*(//.*)?$')
# console commands that appear in .cfg files as "word argument": they are not cvars
CFG_COMMANDS = {"exec", "echo", "bind", "unbind", "unbindall", "alias", "wait", "stuffcmds", "mp3", "clearmasters", "addmaster", "setinfo",
                "set", "seta", "sinfo", "map", "changelevel", "userconfigd", "log", "exit", "quit", "say", "say_team", "meta", "amxx",
                "rcbot", "sizeup", "sizedown", "cmd", "toggle", "incrementvar", "impulse", "play", "vid_setmode", "amx_cvar", "kick",
                "ban", "banid", "banip", "removeid", "writeid", "writeip", "listid", "maxplayers", "connect", "precache", "pause", "plugins"}
CLIENT_PREFIXES = ("cl_", "hud_", "con_", "gl_", "r_", "s_", "m_", "joy_", "scr_", "vid_", "snd_", "h9_nr_", "h9_newrenderer",
                   "h9_cursor", "h9_hud", "h9_chat", "h9_customvgui", "h9_r_", "ts_richpresence", "ts_intro")
SECRET_RE = re.compile(r"(passw|_pass$|_pass_|token|secret|rcon|api_?key|_key$|userid|shippw|_pw$)", re.I)
AUTO_MANAGED = ("not by hand", "not one for you to set", "set by the engine", "read them, do not set", "not a setting")


def is_secret(name: str) -> bool:
    return bool(SECRET_RE.search(name))


def read_lines(path: Path) -> list:
    return path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n").split("\n")


class Entry:
    def __init__(self, name: str, kind: str):
        self.name, self.kind = name, kind          # kind: "cvar" or "command"
        self.default = None                        # None: no document gives one
        self.summary = ""
        self.owner = ""                            # which part of the game it belongs to
        self.scope = ""                            # "client", "server" or ""
        self.internal = False                      # set by the game itself: never to be set by hand
        self.plugin_cfg = ""                       # the plugin's config file name, as CVARS.md says
        self.refs = []                             # (label, line, what) where a document names it
        self.sets = []                             # (label, line, value) where a shipped .cfg sets it
        self.details = []                          # (label, line, text) longer explanations

    def who(self) -> str:
        if self.kind == "command":
            return ""
        if self.internal:
            return "the game sets this one itself; it is not a setting"
        if self.scope == "client":
            return "each player, in their own game (console, or the player's own config files)"
        if self.scope == "server":
            return "the server owner or admin (server config files, the server console or rcon)"
        return "not stated in the documents"


class Index:
    def __init__(self, sources: Sources):
        self.sources = sources
        self.signature = None
        self.entries: dict = {}
        self.passages: list = []                   # (label, first line, text) of the plain documents
        self.files: dict = {}                      # label -> Path: everything read_doc may open
        self.missing: list = []
        self.version = 0

    # ----------------------------------------------------------------- the files
    def _collect(self) -> dict:
        s = self.sources
        files: dict = {}
        if s.docs is not None:
            if (s.docs / "CVARS.md").is_file():
                files["CVARS.md"] = s.docs / "CVARS.md"
            docdir = s.docs / "docs"
            if docdir.is_dir():
                for p in sorted(docdir.iterdir()):
                    if p.suffix.lower() in (".txt", ".md") and p.is_file():
                        files["docs/" + p.name] = p
            overlay = s.docs / "xash3d-h9-patches" / "overlay" / "ts" / "commands.cfg"
            if overlay.is_file():
                files["overlay/ts/commands.cfg"] = overlay
        if s.game is not None:
            ts = s.game / "ts"
            for folder, rel, deep in ((ts, "", False), (ts / "mapconfigs", "mapconfigs/", False),
                                      (ts / "addons" / "amxmodx" / "configs", "addons/amxmodx/configs/", True)):
                if not folder.is_dir():
                    continue
                for base, dirs, names in os.walk(str(folder)):
                    dirs.sort()
                    if not deep:
                        dirs[:] = []
                    for name in sorted(names):
                        low = name.lower()
                        if not low.endswith(".cfg") or low.endswith("_resolved.cfg") or low == "config.cfg":
                            continue
                        # the engine runs ts\server.cfg and its like; the copies among the plugin configs are not run
                        if deep and low in ("server.cfg", "listenserver.cfg", "game.cfg") and "game:ts/" + low in files:
                            continue
                        p = Path(base) / name
                        files["game:ts/" + rel + p.relative_to(folder).as_posix()] = p
        return files

    def _signature(self, files: dict) -> tuple:
        sig = []
        for label, path in files.items():
            try:
                st = path.stat()
            except OSError:
                continue
            sig.append((label, st.st_mtime_ns, st.st_size))
        return tuple(sig)

    def refresh(self) -> bool:
        """Builds the index again when a source file was added, removed or changed. True when it did."""
        files = self._collect()
        sig = self._signature(files)
        if sig == self.signature:
            return False
        self._build(files)
        self.signature = sig
        self.version += 1
        return True

    # ----------------------------------------------------------------- building
    def _build(self, files: dict) -> None:
        self.files, self.entries, self.passages, self.missing = files, {}, [], []
        texts = {}
        for label, path in files.items():
            try:
                texts[label] = read_lines(path)
            except OSError as e:
                self.missing.append("%s could not be read: %s" % (label, e.strerror))

        if "CVARS.md" in texts:
            self._cvars_md(texts["CVARS.md"])
        else:
            self.missing.append("CVARS.md not found: cvars that only it lists (most engine and client ones) are not known here")

        commands_label = next((lb for lb in ("docs/COMMANDS.txt", "game:ts/commands.cfg", "overlay/ts/commands.cfg") if lb in texts), None)
        if commands_label is None:
            self.missing.append("docs/COMMANDS.txt and ts/commands.cfg not found: no command list")
        elif commands_label.endswith(".cfg"):
            self._commands(commands_label, unecho(texts[commands_label]))
        else:
            self._commands(commands_label, texts[commands_label])

        if self.sources.game is None:
            self.missing.append("no game folder: nothing can be shown from or written to a config (give --game DIR)")
        for label in sorted((lb for lb in texts if lb.startswith("game:ts/") and lb != "game:ts/commands.cfg"), key=_cfg_order):
            self._config(label, texts[label])

        docs = [lb for lb in texts if lb.startswith("docs/")]
        if not docs:
            self.missing.append("docs folder not found: only cvar entries and config comments can be searched, no long documents")
        for label in docs:
            self._passages(label, texts[label])
        if commands_label and commands_label.endswith(".cfg"):
            self._passages(commands_label, unecho(texts[commands_label]))
        for e in self.entries.values():
            self._finish(e)

    def _entry(self, name: str, kind: str) -> Entry:
        e = self.entries.get(name)
        if e is None:
            e = self.entries[name] = Entry(name, kind)
        elif kind == "cvar":
            e.kind = "cvar"
        return e

    def _cvars_md(self, lines: list) -> None:
        part, section, cfg, columns, engine_set = "", "", "", [], False
        for n, line in enumerate(lines, 1):
            if line.startswith("## "):
                part, section, cfg, engine_set = line[3:].strip(), "", "", False
            elif line.startswith("#### ") or line.startswith("### "):
                section, cfg = line.lstrip("# ").strip(), ""
            elif line.startswith("**Set by the engine itself"):
                engine_set = True
            elif line.startswith("`") and "Config: `" in line:
                cfg = line.split("Config: `", 1)[1].split("`", 1)[0]
            elif line.startswith("| Cvar "):
                columns = [c.strip() for c in line.strip().strip("|").split("|")]
            elif line.startswith("| `"):
                cells = [c.strip() for c in line.strip().strip("|").split("|")]
                if len(cells) < 3:
                    continue
                name = cells[0].strip("`")
                if not NAME_RE.match(name):
                    continue
                e = self._entry(name, "cvar")
                e.default = "" if cells[1] == "(empty)" else unhtml(cells[1].strip("`"))
                e.summary = unhtml(cells[2])
                e.refs.append(("CVARS.md", n, "index row"))
                e.plugin_cfg = cfg or e.plugin_cfg
                extra = cells[3].strip("`") if len(cells) > 3 else ""
                if part.startswith("Part 1"):
                    e.owner = "engine (%s)" % extra if extra else "engine"
                    if engine_set:
                        e.internal = True
                elif part.startswith("Part 2"):
                    e.owner = "module, " + (extra or "game libraries")
                    e.scope = "client" if "client" in extra else "server" if "server" in extra else e.scope
                elif part.startswith("Part 3"):
                    e.owner = "plugin " + section if section else "plugins"
                    e.scope = "client" if name.startswith("cl_") else "server"
                else:
                    e.owner, e.scope = "msscript (the adventure)", "server"

    def _commands(self, label: str, lines: list) -> None:
        """COMMANDS.txt: the CVAR REFERENCE rows (name, default, what) and the command entries (name, then indented text)."""
        head = re.compile(r"^ {0,3}((?:[./])?[a-z][A-Za-z0-9_]*)(?=\s|$)(.*)$")
        row = re.compile(r'^ ([a-z_][A-Za-z0-9_]*)\s+("[^"]*"|\(empty\)|\S+)\s{2,}(\S.*)$')
        value = r"""("[^"]*"|''|\(empty\)|<-?\d[\d.|\- ]*>|-?\d+(?:\.\d+)?(?:\|-?\d+(?:\.\d+)?)*(?: \d+)*|[A-Za-z0-9_\-]+/[\w./\-]+)"""
        table = re.compile(r"^ {0,3}([a-z][A-Za-z0-9]*_[A-Za-z0-9_]*)\s+" + value + r"(?:\s{2,}(\S.*))?$")
        # a command among the cvars: "name <what> [what]  (command) text", or a name with nothing but its text, two spaces off
        order = re.compile(r"^ ([+.]?[a-z][A-Za-z0-9]*_[A-Za-z0-9_]*)((?:\s+(?:<[^>]*>|\[[^\]]*\]))*)(?:\s+\(((?:server )?command)\)\s*|\s{2,}(?=[a-z]))(.*)$")
        in_ref, i, total = False, 0, len(lines)
        while i < total:
            line = lines[i]
            if line.startswith(" CVAR REFERENCE") and i + 1 < total and lines[i + 1].startswith("===="):
                in_ref = True
            elif line.startswith("INTERNAL VALUES"):
                in_ref = False
            elif in_ref:
                m = order.match(line)
                if m and (m.group(3) or not row.match(line)) and (m.group(3) or m.group(1) not in self.entries):
                    j, words = i + 1, [m.group(4)]
                    while j < total and lines[j].startswith(" " * 20) and lines[j].strip():
                        words.append(lines[j].strip())
                        j += 1
                    e = self._entry(m.group(1), "command")
                    text = " ".join(w for w in [m.group(2).strip() + (":" if m.group(2) else "")] + words if w)
                    e.details.append((label, i + 1, text))
                    e.refs.append((label, i + 1, "command reference"))
                    if not e.scope and m.group(3) == "server command":
                        e.scope = "server"
                    if not e.summary:
                        e.summary = first_sentence(text)
                    i = j
                    continue
                m = row.match(line)
                if m and ("_" in m.group(1) or m.group(1) in self.entries):
                    j, words = i + 1, [m.group(3)]
                    while j < total and lines[j].startswith(" " * 20) and lines[j].strip():
                        words.append(lines[j].strip())
                        j += 1
                    e = self._entry(m.group(1), "cvar")
                    if e.default is None:
                        e.default = "" if m.group(2) == "(empty)" else m.group(2).strip('"')
                    text = " ".join(words)
                    e.details.append((label, i + 1, text))
                    e.refs.append((label, i + 1, "cvar reference"))
                    if not e.summary:
                        e.summary = first_sentence(text)
                    i = j
                    continue
            if not in_ref:
                value_row = table.match(line)                      # "name  default  what it does": a cvar's row in a table
                if value_row and (value_row.group(3) or i + 1 < total and lines[i + 1].startswith(" " * 20)):
                    e = self._entry(value_row.group(1), "cvar")
                    j, words = i + 1, [value_row.group(3) or ""]
                    while j < total and lines[j].startswith(" " * 20) and lines[j].strip():
                        words.append(lines[j].strip())
                        j += 1
                    given = value_row.group(2)
                    if e.default is None and "|" not in given and not given.startswith("<"):   # choices or a range, no default
                        e.default = "" if given in ("''", '""', "(empty)") else given.strip('"')
                    e.details.append((label, i + 1, " ".join(words)))
                    e.refs.append((label, i + 1, "cvar table"))
                    if not e.summary:
                        e.summary = first_sentence(" ".join(words))
                    i = j
                    continue
                m = head.match(line)
                is_head = bool(m) and (m.group(1)[0] in "./" or "_" in m.group(1))
                if is_head and i + 1 < total:
                    indent = len(line) - len(line.lstrip(" "))
                    j, body = i + 1, []
                    # a run of command lines that share one description
                    while j < total and head.match(lines[j]) and (lines[j].lstrip()[:1] in "./" or "_" in lines[j].split()[0]) \
                            and len(lines[j]) - len(lines[j].lstrip(" ")) == indent:
                        j += 1
                    while j < total and len(body) < 40:
                        t = lines[j]
                        if t.startswith("===="):
                            break
                        if t.strip() and len(t) - len(t.lstrip(" ")) < indent + 3:
                            break
                        body.append(t.strip())
                        j += 1
                    rest = m.group(2).strip()
                    text = " ".join(x for x in body if x)
                    if rest.startswith("(cvar"):
                        e = self._entry(m.group(1), "cvar")
                        value = re.search(r"default ([^;,)]+)", rest)
                        if value and e.default is None:
                            e.default = "" if value.group(1) == "empty" else value.group(1)
                        if "client library" in rest or "client's" in rest:
                            e.scope = e.scope or "client"
                        elif "server library" in rest:
                            e.scope = e.scope or "server"
                        text = (rest + " " + text).strip()
                    elif text or rest:
                        e = self._entry(m.group(1), "command") if m.group(1) not in self.entries else self.entries[m.group(1)]
                        text = (rest + " " + text).strip() if rest else text
                    else:
                        i += 1
                        continue
                    e.refs.append((label, i + 1, "command reference"))
                    e.details.append((label, i + 1, text))
                    if not e.summary:
                        e.summary = first_sentence(text)
                    # "arp_bring <player>, arp_goto <player>": the others of the line are commands too, with the same text
                    for other in re.findall(r"(?:/|,)\s+([a-z][A-Za-z0-9]*_[A-Za-z0-9_]+)(?=\s|,|$)", line.split("  (", 1)[0]):
                        if other not in self.entries and text and not rest.startswith("(cvar"):
                            also = self._entry(other, "command")
                            also.refs.append((label, i + 1, "command reference"))
                            also.details.append((label, i + 1, text))
                            also.summary = first_sentence(text)
            i += 1

    def _config(self, label: str, lines: list) -> None:
        client = label.split("/")[-1].lower() in ("config.stock.cfg", "userconfig.cfg", "autoexec.cfg") or "userconfig.d/" in label
        block, start, used = [], 0, False
        for n, line in enumerate(lines, 1):
            stripped = line.strip()
            if stripped.startswith("//"):
                if used:
                    block, used = [], False
                if not block:
                    start = n
                block.append(stripped.lstrip("/").strip())
                continue
            if not stripped:
                block, used = [], False
                continue
            m = CFG_LINE.match(line)
            if not m or m.group(1).lower() in CFG_COMMANDS:
                block, used = [], False
                continue
            name, value = m.group(1), m.group(2).strip('"')
            e = self.entries.get(name)
            if e is None:
                e = self._entry(name, "cvar")
                e.owner = "set in the game's configs"
            elif e.kind != "cvar":
                if name.startswith((".", "/")):
                    continue
                e.kind = "cvar"                        # a shipped config gives it a value: it is a cvar
            e.sets.append((label, n, value))
            if not e.scope:
                e.scope = "client" if client else "server"
            inline = m.group(3).lstrip("/").strip() if m.group(3) else ""
            above = [] if used and inline else [x for x in block if x and not set(x) <= set("-=* ")]
            comment = " ".join(above + ([inline] if inline else []))
            if comment and (not used or inline) and len(e.details) < 6:
                e.details.append((label, start if above else n, comment[:900]))
                if not e.summary:
                    e.summary = first_sentence(re.sub(r"^.*?-{3,}\s*", "", comment) or comment)
            used = True

    def _passages(self, label: str, lines: list) -> None:
        chunk, first = [], 0
        for n, line in enumerate(lines + [""], 1):
            if line.strip():
                if not chunk:
                    first = n
                chunk.append(line.strip())
            if chunk and (not line.strip() and len(chunk) >= 4 or len(chunk) >= 25 or n > len(lines)):
                self.passages.append((label, first, " ".join(chunk)))
                chunk = []

    def _finish(self, e: Entry) -> None:
        if not e.scope and e.kind == "cvar":
            e.scope = "client" if e.name.startswith(CLIENT_PREFIXES) else "server"
        low = e.summary.lower()
        if e.name.startswith("_") or any(w in low for w in AUTO_MANAGED):
            e.internal = True


def _cfg_order(label: str) -> tuple:
    """Plugin configs first, so their fuller comments are the ones kept."""
    return (0 if "addons/amxmodx/configs/" in label else 1, label)


def unecho(lines: list) -> list:
    """commands.cfg back to the text it was made from, line for line (so line numbers are commands.cfg's own)."""
    out = []
    for line in lines:
        m = re.match(r'^echo(?:\s+"(.*)")?\s*$', line)
        out.append((m.group(1) or "") if m else "")
    return out


def unhtml(text: str) -> str:
    return text.replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&")


def first_sentence(text: str, limit: int = 220) -> str:
    text = " ".join(text.split())
    m = re.search(r"(?<=[a-z0-9\)\"'])\.\s", text)
    if m and m.start() < limit:
        return text[:m.start() + 1]
    return text if len(text) <= limit else text[:limit].rsplit(" ", 1)[0] + " ..."
