"""Where things are: the game folder, the documents and this tool's own data.

Nothing here writes outside the tool's own data folder. ASCII only.
"""
from __future__ import annotations

import json
import os
import tempfile
from pathlib import Path

TOOL = Path(__file__).resolve().parent.parent


def home() -> Path:
    """The folder that holds runtime/, models/ and data/: the tool's own folder (CVAR_AGENT_HOME moves it, for tests)."""
    env = os.environ.get("CVAR_AGENT_HOME")
    return Path(env).resolve() if env else TOOL


def data_dir() -> Path:
    d = home() / "data"
    d.mkdir(parents=True, exist_ok=True)
    return d


def write_atomic(path: Path, data: bytes) -> None:
    """Writes a whole file beside itself and renames it over, so a reader never sees half a file."""
    fd, tmp = tempfile.mkstemp(dir=str(path.parent), prefix=".ca_", suffix=".tmp")
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
        os.replace(tmp, str(path))
    except BaseException:
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise


def read_json(path: Path, default):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return default


def write_json(path: Path, value) -> None:
    write_atomic(path, (json.dumps(value, indent=1) + "\n").encode("utf-8"))


def settings() -> dict:
    got = read_json(home() / "data" / "settings.json", {})
    return got if isinstance(got, dict) else {}


def save_setting(key: str, value) -> None:
    s = settings()
    s[key] = value
    write_json(data_dir() / "settings.json", s)


def as_game_root(folder) -> Path | None:
    """The game folder (the one that holds ts\\) for `folder`, which may be that folder or its ts folder; None if neither."""
    p = Path(folder).expanduser().resolve()
    if (p / "ts" / "liblist.gam").is_file():
        return p
    if p.name.lower() == "ts" and (p / "liblist.gam").is_file():
        return p.parent
    return None


def repo_root() -> Path | None:
    """The source checkout this tool sits in (tools/cvar_agent), if it does."""
    r = TOOL.parent.parent
    if (r / "CVARS.md").is_file() or (r / "docs" / "COMMANDS.txt").is_file():
        return r
    return None


class Sources:
    """Where to read from and where a change may go. game: folder with ts\\ (or None). docs: folder with CVARS.md / docs (or None)."""

    def __init__(self, game: Path | None, docs: Path | None, game_from: str):
        self.game, self.docs, self.game_from = game, docs, game_from


def find_sources(game=None, docs=None) -> Sources:
    """game / docs: given by the user. Else H9_GAME_DIR / H9_DOCS_DIR, the saved setting, the checkout, or the folders above this tool."""
    found, how = None, "not found"
    for value, label in ((game, "--game"), (os.environ.get("H9_GAME_DIR"), "H9_GAME_DIR"), (settings().get("game"), "saved setting")):
        if value:
            found = as_game_root(value)
            if found is None:
                raise ValueError("%s: %s is not a game folder (no ts\\liblist.gam in it)" % (label, value))
            how = label
            break
    repo = repo_root()
    if found is None and repo is not None:
        found = as_game_root(repo / "H9XASH")
        how = "the checkout's H9XASH" if found else how
    if found is None:
        for up in [TOOL] + list(TOOL.parents):
            found = as_game_root(up)
            if found:
                how = "the folder this tool is in"
                break

    doc_root = None
    given = docs or os.environ.get("H9_DOCS_DIR") or settings().get("docs")
    if given:
        doc_root = Path(given).expanduser().resolve()
        if not doc_root.is_dir():
            raise ValueError("documents folder %s does not exist" % given)
    else:
        for cand in (repo, found):
            if cand is not None and ((cand / "CVARS.md").is_file() or (cand / "docs" / "COMMANDS.txt").is_file()):
                doc_root = cand
                break
    return Sources(found, doc_root, how)
