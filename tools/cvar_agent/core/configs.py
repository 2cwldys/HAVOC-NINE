"""Reading a cvar's value from the game folder's configs, and changing it: a change is first made as a plan (what each file holds
now and what it would hold), written only when the plan is applied, backed up, and undone from the backup.

The only files ever written are .cfg files inside <game>\\ts, in the few folders the game runs configs from. ASCII only.
"""
from __future__ import annotations

import hashlib
import os
import re
import secrets
import time
from pathlib import Path

from core.index import CLIENT_PREFIXES, Entry, Index, is_secret
from core.paths import data_dir, read_json, write_atomic, write_json

FILE_RE = re.compile(r"^[A-Za-z0-9_\-]+(\.[A-Za-z0-9_\-]+)*\.cfg$")
MAP_RE = re.compile(r"^[A-Za-z0-9_\-]{1,63}$")
USER_FILE = "userconfig.d/cvar_agent.cfg"
NEVER = {"commands.cfg", "config.stock.cfg", "config.cfg"}
DEVICES = {"con", "prn", "aux", "nul"} | {"com%d" % i for i in range(1, 10)} | {"lpt%d" % i for i in range(1, 10)}
PER_MAP = re.compile(r"/tsm_(spawns|ctf|assault|uplink)_")
MAX_VALUE = 200


class Refused(ValueError):
    """A change or a read that is not allowed; `why` says it in plain words, written by this program for the user to read."""

    def __init__(self, why: str):
        super().__init__(why)
        self.why = why


def check_value(value) -> str:
    """A value that can only ever be a value: it goes inside quotes on one line, and nothing in it can end the quotes or the command."""
    if not isinstance(value, str):
        raise Refused("the value must be text")
    if len(value) > MAX_VALUE:
        raise Refused("the value is longer than %d characters" % MAX_VALUE)
    for ch in value:
        if not " " <= ch <= "~":
            raise Refused("the value holds a line break, tab or other character that is not plain printable text")
    for ch, word in (('"', "a double quote"), (";", "a semicolon"), ("\\", "a backslash"), ("$", "a dollar sign")):
        if ch in value:
            raise Refused("the value holds %s, which could add further commands; it is not allowed" % word)
    return value


def game_path(game: Path, rel: str) -> Path:
    """<game>/ts/<rel> for a config that may be written; refuses anything that is not one, or that leads out of the folder."""
    rel = rel.replace("\\", "/")
    for head in ("game:", "ts/"):
        if rel.startswith(head):
            rel = rel[len(head):]
    parts = rel.split("/")
    folder, name = "/".join(parts[:-1]), parts[-1]
    allowed = folder in ("", "mapconfigs", "userconfig.d", "addons/amxmodx/configs") or \
        re.match(r"^addons/amxmodx/configs/[A-Za-z0-9_\-]+$", folder)
    if not allowed:
        raise Refused("%s is not in a folder the game runs configs from (ts, ts/mapconfigs, ts/userconfig.d, "
                      "ts/addons/amxmodx/configs)" % rel)
    if not FILE_RE.match(name) or name.split(".")[0].lower() in DEVICES:
        raise Refused("%s is not a plain .cfg file name" % name)
    if name.lower() in NEVER or name.lower().endswith("_resolved.cfg"):
        raise Refused("%s is not to be edited: it is shipped as a reference or rewritten by the game itself" % name)
    path = game.joinpath("ts", *parts)
    want = os.path.join(os.path.realpath(str(game)), "ts", *parts)
    if os.path.normcase(os.path.realpath(str(path))) != os.path.normcase(want):
        raise Refused("%s is reached through a link; only real files inside the game folder are written" % rel)
    return path


def read_bytes(path: Path):
    """The file's bytes, or None when there is no such file."""
    try:
        return path.read_bytes()
    except FileNotFoundError:
        return None


def split_lines(text: str) -> list:
    """Lines with their endings kept, split at newlines only."""
    return [ln for ln in re.split(r"(?<=\n)", text) if ln]


def set_line_re(name: str):
    return re.compile(r'^([ \t]*%s)([ \t]+)("[^"\r\n]*"|[^\s";]+)([^\r\n]*)(\r?\n)?$' % re.escape(name), re.I)


def values_in(data: bytes, name: str) -> list:
    """[(line number, value)] of the lines that set `name`."""
    pattern, out = set_line_re(name), []
    for n, line in enumerate(split_lines(data.decode("latin-1")), 1):
        m = pattern.match(line)
        if m:
            out.append((n, m.group(3).strip('"')))
    return out


def role(rel: str) -> str:
    name = rel.split("/")[-1].lower()
    if rel.startswith("mapconfigs/"):
        return "that map only; it runs last there and wins"
    if rel.startswith("userconfig.d/"):
        return "the player's own, run at every start after config.cfg and userconfig.cfg"
    if rel.startswith("addons/amxmodx/configs/"):
        return "plugin config, read when a map loads"
    return {"config.cfg": "the player's saved settings; the game rewrites it when it closes",
            "userconfig.cfg": "run at every start, after config.cfg",
            "config.stock.cfg": "a new player's defaults; runs only while there is no config.cfg",
            "server.cfg": "dedicated server, at every map load",
            "listenserver.cfg": "a game hosted from the menu, at every map load",
            "game.cfg": "every map load, before the rules are chosen"}.get(name, "run only if something execs it")


def current_values(index: Index, name: str) -> list:
    """[(ts-relative file, line, value, what that file is)] read fresh from the game folder; secrets are hidden."""
    game = index.sources.game
    if game is None:
        return []
    ts = game / "ts"
    rels = [label[len("game:ts/"):] for label in index.files if label.startswith("game:ts/")]
    rels.append("config.cfg")
    mine = ts / "userconfig.d"
    if mine.is_dir():
        rels += ["userconfig.d/" + p.name for p in sorted(mine.iterdir()) if p.suffix.lower() == ".cfg"]
    out = []
    for rel in rels:
        try:
            data = read_bytes(ts / rel)
        except OSError:
            continue
        if data is None:
            continue
        for line, value in values_in(data, name):
            out.append((rel, line, "(hidden)" if is_secret(name) else value, role(rel)))
    return out


class Change:
    def __init__(self, rel, path, before, after, line_no, old_line, new_line):
        self.rel, self.path, self.before, self.after = rel, path, before, after      # before None: new file; after None: delete it
        self.line_no, self.old_line, self.new_line = line_no, old_line, new_line     # old_line None: the line is added


class Plan:
    def __init__(self, kind, name, value, game, changes, console, notes, record=None):
        self.id = secrets.token_hex(8)
        self.made = time.time()
        self.kind, self.name, self.value, self.game = kind, name, value, game      # kind: "set" or "undo"
        self.changes, self.console, self.notes, self.record = changes, console, notes, record

    def text(self) -> str:
        head = "Change %s to \"%s\"" % (self.name, self.value) if self.kind == "set" else "Undo the change of %s" % self.name
        out = [head, "game folder: %s" % self.game]
        for c in self.changes:
            out.append("  ts/%s%s" % (c.rel, "  (new file)" if c.before is None else "  line %d" % c.line_no if c.line_no else ""))
            if c.old_line is not None:
                out.append("    - " + c.old_line.strip())
            if c.new_line is not None:
                out.append("    + " + c.new_line.strip())
        out += ["note: " + n for n in self.notes]
        if self.console:
            out.append("to use it at once, type in the console: " + self.console)
        return "\n".join(out)


def cvar_for_change(index: Index, name: str) -> Entry:
    e = index.entries.get(name) or next((x for k, x in index.entries.items() if k.lower() == str(name).lower()), None)
    if e is None:
        raise Refused("%s is not a cvar that any document or config of this game knows; nothing changed" % str(name)[:64])
    if e.kind != "cvar":
        unsure = "" if "CVARS.md" in index.files else " (CVARS.md is not here, and without it some cvars look like commands: " \
                                                      "put it in the game folder or give --docs)"
        raise Refused("%s is a command, not a cvar: it is typed, not set in a file%s" % (e.name, unsure))
    if e.internal:
        raise Refused("%s is set by the game itself and is not a setting to change" % e.name)
    if is_secret(e.name):
        raise Refused("%s holds a password, key or id: change it yourself in the file, not through this tool" % e.name)
    return e


def default_targets(index: Index, e: Entry) -> list:
    """Which configs a change of this cvar goes to, as ts-relative names."""
    if e.scope == "client":
        return [USER_FILE]
    found = []
    for label, _, _ in e.sets:
        rel = label[len("game:ts/"):]
        low = rel.lower()
        if low.startswith("mapconfigs/") or PER_MAP.search("/" + low) or low in NEVER or low == "userconfig.cfg":
            continue
        if low.startswith("addons/amxmodx/configs/"):
            if low.count("/") > 3 and low.split("/")[-1] != e.plugin_cfg.lower():
                continue                        # a sub-folder holds per-map or per-part files
            if e.plugin_cfg and low.split("/")[-1] != e.plugin_cfg.lower():
                continue
        elif low not in ("server.cfg", "listenserver.cfg", "game.cfg"):
            continue
        if rel not in found:
            found.append(rel)
    if found:
        return found
    ts = index.sources.game / "ts"
    if e.plugin_cfg and (ts / "addons" / "amxmodx" / "configs" / e.plugin_cfg).is_file():
        return ["addons/amxmodx/configs/" + e.plugin_cfg]
    found = [n for n in ("server.cfg", "listenserver.cfg") if (ts / n).is_file()]
    return found or ["server.cfg"]


def new_value_line(m, value: str) -> str:
    old = m.group(3)
    bare = not old.startswith('"') and re.match(r"^[A-Za-z0-9_.\-]+$", value)
    return m.group(1) + m.group(2) + (value if bare else '"%s"' % value) + m.group(4)


def edit(data, name: str, value: str):
    """(new bytes, line number, old line, new line): the last line that sets the cvar gets the value; else one is added."""
    text = (data or b"").decode("latin-1")
    lines = split_lines(text)
    pattern = set_line_re(name)
    for i in range(len(lines) - 1, -1, -1):
        m = pattern.match(lines[i])
        if m:
            old = lines[i].rstrip("\r\n")
            new = new_value_line(m, value)
            lines[i] = new + (m.group(5) or "")
            return "".join(lines).encode("latin-1"), i + 1, old, new
    eol = "\r\n" if "\r\n" in text else "\n"
    if lines and not lines[-1].endswith("\n"):
        lines[-1] += eol
    new = '%s "%s" // set by cvar_agent' % (name, value)
    lines.append(new + eol)
    return "".join(lines).encode("latin-1"), len(lines), None, new


def plan_set(index: Index, name: str, value: str, file: str = "", map_name: str = "") -> Plan:
    index.refresh()
    game = index.sources.game
    if game is None:
        raise Refused("no game folder is chosen: give --game <folder of the game, the one that holds ts>")
    e = cvar_for_change(index, name)
    value = check_value(value)
    notes = []
    if map_name:
        if not MAP_RE.match(map_name):
            raise Refused("that is not a map name")
        targets = ["mapconfigs/%s.cfg" % map_name]
    elif file:
        targets = [file]
    else:
        targets = default_targets(index, e)
    changes = []
    for rel in targets:
        path = game_path(game, rel)
        rel = path.relative_to(game / "ts").as_posix()
        before = read_bytes(path)
        if before is not None and len(before) > 1 << 20:
            raise Refused("ts/%s is larger than a config should be; not touched" % rel)
        after, line_no, old, new = edit(before, e.name, value)
        if after == before:
            notes.append("ts/%s already says so" % rel)
            continue
        changes.append(Change(rel, path, before, after, line_no, old, new))
    if not changes:
        raise Refused("nothing to change: %s is already \"%s\" in %s" % (e.name, value, ", ".join("ts/" + t for t in targets)))

    if e.default is not None and re.match(r"^-?\d+(\.\d+)?$", e.default) and not re.match(r"^-?\d+(\.\d+)?$", value):
        notes.append("the default is a number (%s) and \"%s\" is not: check the meaning" % (e.default, value))
    maps = sorted({lb[len("game:ts/"):] for lb, _, _ in e.sets if "/mapconfigs/" in lb or PER_MAP.search(lb)})
    maps = [m for m in maps if m not in [c.rel for c in changes]]
    if maps and e.scope != "client":
        notes.append("these map files set it too and win on their map: " + ", ".join(maps[:6]) + (" ..." if len(maps) > 6 else ""))
    if any(c.rel == USER_FILE for c in changes):
        notes.append("it takes effect at the next start of the game (or at once with the console line); an update leaves this file alone")
    else:
        notes.append("it takes effect at the next map load (or at once with the console line, until the next map)")
        notes.append("an update of the game replaces shipped configs you edited: keep a note of this change")
    if (game.parent / "CVARS.md").is_file():
        notes.append("this game folder is inside the source checkout: a build or export may write it anew")
    console = '%s "%s"' % (e.name, value)
    if e.scope != "client":
        console += '    (from a client: rcon %s)' % console
    return Plan("set", e.name, value, game, changes, console, notes)


def backups() -> Path:
    d = data_dir() / "backups"
    d.mkdir(exist_ok=True)
    return d


def sha(data) -> str:
    return "" if data is None else hashlib.sha256(data).hexdigest()


def apply(plan: Plan) -> str:
    """Writes a plan the user said yes to. Nothing is written when a file changed since the plan was shown."""
    if time.time() - plan.made > 900:
        raise Refused("that preview is more than 15 minutes old: ask for the change again")
    for c in plan.changes:
        game_path(plan.game, c.rel)
        if read_bytes(c.path) != c.before:
            raise Refused("ts/%s changed since the change was shown; nothing was written, ask again" % c.rel)
    if plan.kind == "set":
        now = time.time()                     # the folder names sort in the order the changes were made
        stamp = "%s-%06d-%s" % (time.strftime("%Y%m%d-%H%M%S", time.localtime(now)), int(now * 1e6) % 1000000, secrets.token_hex(3))
        folder = backups() / stamp
        folder.mkdir()
        record = {"id": stamp, "game": str(plan.game), "name": plan.name, "value": plan.value, "undone": False, "files": []}
        for i, c in enumerate(plan.changes):
            if c.before is not None:
                (folder / ("%d.orig" % i)).write_bytes(c.before)
            record["files"].append({"rel": c.rel, "existed": c.before is not None, "sha_after": sha(c.after),
                                    "line_old": c.old_line, "line_new": c.new_line, "backup": "%d.orig" % i})
        write_json(folder / "record.json", record)
    written = []
    try:
        for c in plan.changes:
            if c.after is None:
                c.path.unlink()
            else:
                c.path.parent.mkdir(exist_ok=True)
                write_atomic(c.path, c.after)
            written.append(c)
    except OSError as err:
        for c in written:
            if c.before is None:
                c.path.unlink()
            else:
                write_atomic(c.path, c.before)
        raise Refused("could not write (%s); the files are as they were" % (err.strerror or err))
    if plan.kind == "undo":
        folder, record = plan.record
        record["undone"] = True
        write_json(folder / "record.json", record)
    return "Written: %s. %s" % (", ".join("ts/" + c.rel for c in plan.changes),
                                "To take it back: undo." if plan.kind == "set" else "The change is undone.")


def plan_undo(index: Index) -> Plan:
    """The plan that takes back the newest change of this game folder that is not undone yet."""
    game = index.sources.game
    if game is None:
        raise Refused("no game folder is chosen")
    for folder in sorted(backups().iterdir(), reverse=True):
        record = read_json(folder / "record.json", None)
        if not record or record.get("undone") or os.path.normcase(record.get("game", "")) != os.path.normcase(str(game)):
            continue
        changes, notes = [], []
        for f in record["files"]:
            path = game_path(game, f["rel"])
            now = read_bytes(path)
            if now is None:
                raise Refused("ts/%s is gone; the saved copy is %s" % (f["rel"], folder / f["backup"]))
            if sha(now) == f["sha_after"]:
                after = (folder / f["backup"]).read_bytes() if f["existed"] else None
            else:
                lines = split_lines(now.decode("latin-1"))
                hits = [i for i, ln in enumerate(lines) if ln.rstrip("\r\n") == f["line_new"]]
                if len(hits) != 1:
                    raise Refused("ts/%s was edited since and the changed line is no longer there as written; the copy from before "
                                  "is %s" % (f["rel"], folder / f["backup"]))
                i = hits[0]
                eol = lines[i][len(lines[i].rstrip("\r\n")):]
                lines[i:i + 1] = [] if f["line_old"] is None else [f["line_old"] + eol]
                after = "".join(lines).encode("latin-1")
                notes.append("ts/%s was edited since: only the changed line is taken back" % f["rel"])
            changes.append(Change(f["rel"], path, now, after, 0, f["line_new"], f["line_old"]))
        e = index.entries.get(record["name"])
        old = next((f["line_old"] for f in record["files"] if f["line_old"]), None)
        m = set_line_re(record["name"]).match(old) if old else None
        back = m.group(3).strip('"') if m else (e.default if e else None)
        console = '%s "%s"' % (record["name"], back) if back is not None and '"' not in back else ""
        notes.append("a game that ran since may have saved the value in config.cfg: the console line puts it back")
        return Plan("undo", record["name"], record["value"], game, changes, console, notes, record=(folder, record))
    raise Refused("there is no change to undo in this game folder")
