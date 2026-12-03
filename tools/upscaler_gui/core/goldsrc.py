"""The game's own texture files, read in Python: WAD3, the BSP's texture lump (v30 and BSP2), a map's .res list and a plain
list of texture names. Each texture comes out as RGBA with the place under the game's materials folder where the engine looks
for its replacement (engine/common/mod_bmodel.c, Mod_SearchForTextureReplacement; cl_tent.c for decals):

    world, this map only    materials/maps/<map>.bsp/<name>     the engine looks here first
    world, every map        materials/common/<name>             then here
    decal (decals.wad)      materials/decals/<name>

A name that starts with '*' (water) is written with '!' in its place, as the pack does (tools/texpack/extract.mjs, safeName).
The tool textures a map never draws (clip, origin, sky ...) are left out.
"""
from __future__ import annotations

import re
import struct
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np

# textures the engine never draws, so there is nothing to replace
NEVER_DRAWN = {"clip", "origin", "hint", "skip", "null", "aaatrigger", "sky", "bevel", "solidhint", "black_hidden", "nodraw"}

# where the game keeps its WADs, searched in this order under the folder that holds the mod
WAD_DIRS = ("{mod}", "{mod}_downloads", "{mod}_addon", "valve", "valve_downloads")


@dataclass
class Texture:
    name: str                   # as the map or the WAD names it
    rgba: np.ndarray
    source: str                 # the file it was read from
    dest: list = field(default_factory=list)   # places under materials/, without the extension


def safe_name(name: str) -> str:
    return "!" + name[1:] if name.startswith("*") else name


def drawn(name: str) -> bool:
    return name.lower() not in NEVER_DRAWN


# ---- miptex: the same picture format inside a WAD and inside a BSP -----------------------------------------------------
def _miptex_rgba(data: bytes, base: int, decal: bool) -> tuple[str, np.ndarray] | None:
    name = data[base:base + 16].split(b"\0")[0].decode("latin-1")
    w, h = struct.unpack_from("<II", data, base + 16)
    offs = struct.unpack_from("<4I", data, base + 24)
    if offs[0] == 0 or w == 0 or h == 0 or w > 8192 or h > 8192:
        return None   # an external texture: the BSP names it, a WAD holds it
    n = w * h
    pix = np.frombuffer(data, dtype=np.uint8, count=n, offset=base + offs[0])
    pal_at = base + offs[3] + (w // 8) * (h // 8) + 2
    if pal_at + 768 > len(data):
        return None
    pal = np.frombuffer(data, dtype=np.uint8, count=768, offset=pal_at).reshape(256, 3)
    # the engine's choice (img_wad.c): a decal whose last colour is not pure blue is a gradient, its index the opacity in
    # that colour; any other '{' texture is a cutout, its last index see-through (the colour under it kept, as the pack keeps it)
    if decal and name.startswith("{") and tuple(pal[255]) != (0, 0, 255):
        rgb = np.broadcast_to(pal[255], (n, 3))
        a = pix
    else:
        rgb = pal[pix]
        a = np.full(n, 255, dtype=np.uint8)
        if name.startswith("{"):
            a = np.where(pix == 255, 0, 255).astype(np.uint8)
    rgba = np.concatenate([np.asarray(rgb, dtype=np.uint8).reshape(n, 3), a.reshape(n, 1)], axis=1).reshape(h, w, 4)
    return name, np.ascontiguousarray(rgba)


# ---- WAD3 --------------------------------------------------------------------------------------------------------------
def read_wad(path) -> dict:
    """{lowercase name: (name, RGBA)} of every picture a WAD3 holds."""
    path = Path(path)
    data = path.read_bytes()
    if data[:4] not in (b"WAD3", b"WAD2"):
        raise ValueError("%s is not a WAD" % path.name)
    count, table = struct.unpack_from("<ii", data, 4)
    decal = path.name.lower() == "decals.wad"
    out = {}
    for i in range(count):
        e = table + 32 * i
        pos, disk, size, typ, comp = struct.unpack_from("<iiibb", data, e)
        if typ != 0x43 or comp:
            continue
        got = _miptex_rgba(data, pos, decal)
        if got:
            out[got[0].lower()] = got
    return out


# ---- BSP ---------------------------------------------------------------------------------------------------------------
def _bsp_lumps(data: bytes):
    magic = data[:4]
    if magic in (b"BSP2", b"2PSB"):
        return [struct.unpack_from("<ii", data, 4 + 8 * i) for i in range(15)]
    version = struct.unpack_from("<i", data, 0)[0]
    if version != 30:
        raise ValueError("BSP version %d is not GoldSrc's (30) or BSP2" % version)
    return [struct.unpack_from("<ii", data, 4 + 8 * i) for i in range(15)]


def read_bsp(path):
    """(the map's own textures {lowercase name: (name, RGBA)}, the names it takes from WADs, the WADs its worldspawn lists)."""
    path = Path(path)
    data = path.read_bytes()
    lumps = _bsp_lumps(data)
    ent_off, ent_len = lumps[0]
    entities = data[ent_off:ent_off + ent_len].decode("latin-1", "replace")
    m = re.search(r'"wad"\s*"([^"]*)"', entities)
    wads = [Path(p.replace("\\", "/")).name for p in m.group(1).split(";") if p.strip()] if m else []
    tex_off, tex_len = lumps[2]
    own, external = {}, []
    if tex_len >= 4:
        count = struct.unpack_from("<i", data, tex_off)[0]
        for i in range(count):
            rel = struct.unpack_from("<i", data, tex_off + 4 + 4 * i)[0]
            if rel < 0:
                continue
            base = tex_off + rel
            name = data[base:base + 16].split(b"\0")[0].decode("latin-1")
            if not name or not drawn(name):
                continue
            got = _miptex_rgba(data, base, False)
            if got:
                own[got[0].lower()] = got
            elif name.lower() not in (n.lower() for n in external):
                external.append(name)
    return own, external, wads


# ---- the game folder ---------------------------------------------------------------------------------------------------
def game_folder_of(path) -> Path | None:
    """The mod folder (ts) a map or a list belongs to: the folder above maps/, or the nearest folder with a liblist.gam."""
    p = Path(path).resolve()
    for d in [p.parent] + list(p.parents):
        if (d / "liblist.gam").exists() or (d / "gameinfo.txt").exists():
            return d
        if d.name.lower() == "maps":
            return d.parent
    return None


def wad_search_dirs(mod: Path) -> list:
    root = mod.parent
    dirs = []
    for pattern in WAD_DIRS:
        d = root / pattern.format(mod=mod.name)
        if d.is_dir() and d not in dirs:
            dirs.append(d)
    return dirs


def find_wad(mod: Path, name: str) -> Path | None:
    for d in wad_search_dirs(mod):
        hit = [p for p in d.iterdir() if p.is_file() and p.name.lower() == name.lower()]
        if hit:
            return hit[0]
    return None


def all_wads(mod: Path) -> list:
    out, seen = [], set()
    for d in wad_search_dirs(mod):
        for p in sorted(d.glob("*.wad")) + sorted(d.glob("*.WAD")):
            if p.name.lower() not in seen:
                seen.add(p.name.lower())
                out.append(p)
    return out


# ---- what a file brings in ---------------------------------------------------------------------------------------------
class Loader:
    """Turns BSPs, WADs, .res files and texture lists into Textures with their places under materials/. WADs are read once."""

    def __init__(self, mod: Path | None, per_map: bool = True):
        self.mod = mod
        self.per_map = per_map          # a map's textures go under materials/maps/<map>.bsp (True) or materials/common (False)
        self._wads = {}
        self.notes = []

    def _wad(self, path: Path) -> dict:
        key = str(path).lower()
        if key not in self._wads:
            try:
                self._wads[key] = read_wad(path)
            except Exception as e:
                self.notes.append("%s: %s" % (path.name, e))
                self._wads[key] = {}
        return self._wads[key]

    def from_bsp(self, path) -> list:
        path = Path(path)
        own, external, wads = read_bsp(path)
        mod = self.mod or game_folder_of(path)
        folder = ("maps/%s" % path.name) if self.per_map else "common"
        out = []
        for low, (name, rgba) in own.items():
            out.append(Texture(name, rgba, path.name, ["%s/%s" % (folder, safe_name(name))]))
        missing = []
        for name in external:
            got = None
            for w in wads + ([p.name for p in all_wads(mod)] if mod else []):
                wp = find_wad(mod, w) if mod else None
                if wp is None:
                    continue
                got = self._wad(wp).get(name.lower())
                if got:
                    out.append(Texture(got[0], got[1], wp.name, ["%s/%s" % (folder, safe_name(got[0]))]))
                    break
            if not got:
                missing.append(name)
        if missing:
            self.notes.append("%s: %d texture(s) in no WAD found: %s" % (path.name, len(missing), ", ".join(missing[:8])
                                                                        + (" ..." if len(missing) > 8 else "")))
        return out

    def from_wad(self, path) -> list:
        path = Path(path)
        decal = path.name.lower() == "decals.wad"
        out = []
        for low, (name, rgba) in self._wad(path).items():
            if not drawn(name):
                continue
            where = "decals" if decal else "common"
            out.append(Texture(name, rgba, path.name, ["%s/%s" % (where, safe_name(name))]))
        return out

    def from_res(self, path) -> list:
        """A map's .res: the map beside it when there is one (its own textures), else the WADs it lists, whole."""
        path = Path(path)
        bsp = path.with_suffix(".bsp")
        if bsp.exists():
            return self.from_bsp(bsp)
        mod = self.mod or game_folder_of(path)
        out = []
        for line in path.read_text("latin-1", "replace").splitlines():
            line = line.split("//")[0].strip().strip('"')
            if line.lower().endswith(".wad"):
                wp = find_wad(mod, Path(line.replace("\\", "/")).name) if mod else None
                if wp:
                    out += self.from_wad(wp)
                else:
                    self.notes.append("%s: %s not found" % (path.name, line))
        return out

    def from_list(self, path) -> list:
        """A plain list of texture names, one a line (a .txt): each is looked for in the game's WADs and goes to materials/common."""
        path = Path(path)
        mod = self.mod or game_folder_of(path)
        if mod is None:
            self.notes.append("%s: no game folder to find the WADs in; set it first" % path.name)
            return []
        names = []
        for line in path.read_text("latin-1", "replace").splitlines():
            n = line.split("//")[0].strip().strip('"')
            if n and drawn(n) and n.lower() not in (x.lower() for x in names):
                names.append(n)
        out, missing = [], []
        wads = all_wads(mod)
        for n in names:
            got = None
            for wp in wads:
                got = self._wad(wp).get(n.lower())
                if got:
                    where = "decals" if wp.name.lower() == "decals.wad" else "common"
                    out.append(Texture(got[0], got[1], wp.name, ["%s/%s" % (where, safe_name(got[0]))]))
                    break
            if not got:
                missing.append(n)
        if missing:
            self.notes.append("%s: %d name(s) in no WAD: %s" % (path.name, len(missing), ", ".join(missing[:8])
                                                                + (" ..." if len(missing) > 8 else "")))
        return out

    def load(self, path) -> list:
        ext = Path(path).suffix.lower()
        if ext == ".bsp":
            return self.from_bsp(path)
        if ext == ".wad":
            return self.from_wad(path)
        if ext == ".res":
            return self.from_res(path)
        return self.from_list(path)
