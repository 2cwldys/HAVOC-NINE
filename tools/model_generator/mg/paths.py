"""Where the other pieces are: the H9 BMP Generator (its core is imported, read only), SMAK (run with Node to write the .mdl),
Node itself, and the default skeleton (The Specialists' own models\\player.mdl).

    bmpgen()              puts tools\\bmp_generator on sys.path so `from core import ...` reads its modules; returns its folder
    smak()                SMAK's folder (the one holding src\\index.mjs)
    node()                the node program
    default_skeleton(game)  the .mdl whose skeleton and animations a made model gets when no donor is given

Lookup orders (the first that exists wins):
    bmp generator   H9BMPGEN_DIR, tools\\bmp_generator beside this tool
    SMAK            H9SMAK, smak inside the built program, <repository>\\SMAK (the submodule), tools\\SMAK, smak beside the
                    repository
    node            H9NODE, node on PATH
    skeleton        <game>\\models\\player.mdl (game: the --game folder, the ts folder), <repository>\\H9XASH\\ts\\models\\player.mdl,
                    tools\\playermodel_gui\\model\\gordon.mdl
ASCII only.
"""
from __future__ import annotations

import os
import shutil
import sys
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
FROZEN = bool(getattr(sys, "frozen", False))
TOOLS = HERE.parent
REPO = TOOLS.parent
# the folder of what setup fetches (Blender, MakeHuman's base body ...): beside h9modelgen.exe in the built program, so one
# folder holds it whether the dependency installer or build copied it there; in the tool's own folder otherwise
MODEL = (Path(sys.executable).resolve().parent / "model") if FROZEN else (HERE / "model")


def _first(cands, test):
    for c in cands:
        if c and test(Path(c)):
            return Path(c)
    return None


def bmpgen() -> Path:
    """The BMP generator's folder, put on sys.path (its package is `core`; this tool's own is `mg`, so they never clash)."""
    if FROZEN:
        return HERE                      # the built program carries the BMP generator's core inside it
    root = _first([os.environ.get("H9BMPGEN_DIR"), TOOLS / "bmp_generator"], lambda p: (p / "core" / "sheet.py").is_file())
    if root is None:
        raise RuntimeError("the H9 BMP Generator was not found (tools\\bmp_generator beside this tool, or set H9BMPGEN_DIR)")
    if str(root) not in sys.path:
        sys.path.insert(0, str(root))
    return root


def topo():
    """The playermodel maker's core/topo.py (closing loops of open edges). Loaded by its file: that tool's package is called `core` like the BMP
    generator's. None when it is not there."""
    import importlib.util
    if "h9_pm_topo" in sys.modules:
        return sys.modules["h9_pm_topo"]
    p = _first([HERE / "playermodel_gui" / "core" / "topo.py", TOOLS / "playermodel_gui" / "core" / "topo.py"], lambda p: p.is_file())
    if p is None:
        return None
    spec = importlib.util.spec_from_file_location("h9_pm_topo", p)
    m = importlib.util.module_from_spec(spec)
    sys.modules["h9_pm_topo"] = m
    spec.loader.exec_module(m)
    return m


def smak() -> Path | None:
    return _first([os.environ.get("H9SMAK"), HERE / "smak", REPO / "SMAK", TOOLS / "SMAK", REPO.parent / "smak"],
                  lambda p: (p / "src" / "index.mjs").is_file())


def node() -> str | None:
    env = os.environ.get("H9NODE")
    if env and Path(env).is_file():
        return env
    return shutil.which("node")


def _real_mdl(p: Path) -> bool:
    """A studio model file, not a Git LFS pointer left by a checkout without LFS."""
    try:
        with open(p, "rb") as f:
            return f.read(4) == b"IDST"
    except OSError:
        return False


def default_skeleton(game: str | None = None) -> Path | None:
    cands = []
    if game:
        g = Path(game)
        cands += [g / "models" / "player.mdl", g / "ts" / "models" / "player.mdl"]
    cands += [REPO / "H9XASH" / "ts" / "models" / "player.mdl", TOOLS / "playermodel_gui" / "model" / "gordon.mdl"]
    return _first(cands, lambda p: p.is_file() and _real_mdl(p))


def gentle(threads: int = 4) -> None:
    """This process at below-normal priority and at most `threads` CPU threads (numpy's BLAS and torch), so the PC stays usable
    while it works."""
    for v in ("OMP_NUM_THREADS", "MKL_NUM_THREADS", "OPENBLAS_NUM_THREADS", "NUMEXPR_NUM_THREADS"):
        os.environ.setdefault(v, str(threads))
    try:
        if os.name == "nt":
            import ctypes
            from ctypes import wintypes
            k = ctypes.WinDLL("kernel32", use_last_error=True)
            k.GetCurrentProcess.restype = wintypes.HANDLE
            k.SetPriorityClass.argtypes = [wintypes.HANDLE, wintypes.DWORD]
            k.SetPriorityClass.restype = wintypes.BOOL
            k.SetPriorityClass(k.GetCurrentProcess(), 0x00004000)       # BELOW_NORMAL_PRIORITY_CLASS
        else:
            os.nice(5)
    except Exception:  # noqa: BLE001
        pass
    if "torch" in sys.modules:
        try:
            sys.modules["torch"].set_num_threads(threads)
        except Exception:  # noqa: BLE001
            pass



def priority() -> str:
    """This process's priority class, in words (Windows), or its nice value."""
    if os.name != "nt":
        return "nice %d" % os.nice(0)
    import ctypes
    from ctypes import wintypes
    k = ctypes.WinDLL("kernel32")
    k.GetCurrentProcess.restype = wintypes.HANDLE
    k.GetPriorityClass.argtypes = [wintypes.HANDLE]
    k.GetPriorityClass.restype = wintypes.DWORD
    c = k.GetPriorityClass(k.GetCurrentProcess())
    return {0x40: "idle", 0x4000: "below normal", 0x20: "normal", 0x8000: "above normal", 0x80: "high"}.get(c, hex(c))
