"""The map files the radar maker reads: compiled maps (GoldSrc version 30 and Xash3D's BSP2), .map sources (Valve 220 and the
standard format), WAD3 texture files, and the player hull of a compiled map.

A surface, whichever file it came from, is a dict:
    pts    (k, 3) float64, the polygon's corners in world units
    n, d   its plane (n . p = d), n facing out of the solid
    tex    the texture's name, lower case
    s, t   texture vectors: a point p is at texel (p . s[:3] + s[3], p . t[:3] + t[3])
    light  None, or the lightmap: {ofs, w, h, s0, t0, step, samples}
    kind   "solid" or "water"
"""
from __future__ import annotations

import os
import re
from pathlib import Path

import numpy as np

BSP2_VERSION = 0x32505342      # the letters BSP2 read as one little-endian number (Xash3D FWGS QBSP2_VERSION)
XASH_EXTRA = 0x48534158        # "XASH": Xash's extra header after the fifteen lumps of a version 30 map
L_ENT, L_PLANES, L_TEX, L_VERTS, L_TEXINFO, L_FACES, L_LIGHT, L_CLIP, L_EDGES, L_SURFEDGES, L_MODELS = 0, 1, 2, 3, 6, 7, 8, 9, 12, 13, 14

# Textures that never show: the compilers' tools, sky, triggers.
SKIP_TEX = re.compile(r"^(sky|clip|clipbevel|clipbevelbrush|origin|null|nodraw|aaatrigger|trigger|hint|skip|bevel|bevelbrush|solidhint|"
                      r"splitface|noclip|enemyclip|playerclip|monsterclip|black_hidden|contentempty|contentwater|translucent_hidden)$")
# Brush entities that are never seen from above (volumes, zones, ladders); every other brush entity is drawn.
HIDDEN_CLASS = re.compile(r"^(trigger_|func_ladder$|func_buyzone$|func_bomb_target$|func_hostage_rescue$|func_escapezone$|"
                          r"func_vip_safetyzone$|func_friction$|func_monsterclip$|func_clip|func_nobuild|func_mortar_field$|"
                          r"game_zone_player$|env_bubbles$|func_ts_|func_tank|info_|light|ambient_|func_weaponcheck$|func_traincontrols$)")


def tex_key(name) -> str:
    return re.sub(r"^.*[\\/]", "", str(name).lower())


def skip_texture(name) -> bool:
    return bool(SKIP_TEX.match(tex_key(name))) or bool(re.match(r"^(tools/|common/)", str(name), re.I))


def water_texture(name) -> bool:
    k = tex_key(name)
    return k[:1] in ("!", "*") and "lava" not in k and "slime" not in k


def entity_shown(ent: dict) -> bool:
    """Whether a brush entity shows from above: not a volume, not invisible (its render mode and amount: the engine's default
    amount is 0, unseen in modes 1 to 3)."""
    cls = str(ent.get("classname", "")).lower()
    if cls == "worldspawn":
        return True
    if HIDDEN_CLASS.match(cls):
        return False
    mode, amt = _num(ent.get("rendermode", 0)), _num(ent.get("renderamt", 0))
    if mode == 5:
        return False            # additive: light beams, glows
    if mode in (1, 2, 3) and amt < 100:
        return False            # see-through glass and the invisible
    return True


def liquid_entity(ent: dict) -> bool:
    """func_water, or a func_illusionary whose skin makes it a liquid (-3 water, -4 slime, -5 lava)."""
    cls = str(ent.get("classname", "")).lower()
    return cls == "func_water" or (cls == "func_illusionary" and _num(ent.get("skin", 0)) in (-3, -4, -5))


def _num(v, default=0.0):
    try:
        return float(v)
    except (TypeError, ValueError):
        return default


def vec3(s):
    v = str(s or "").split()
    try:
        return [float(v[0]), float(v[1]), float(v[2])]
    except (IndexError, ValueError):
        return [0.0, 0.0, 0.0]


def parse_entities(text: str) -> list:
    """The entities of a BSP's entity text: [{key: value}] in order (a key's first value wins)."""
    out, cur, key = [], None, None
    for m in re.finditer(r'\{|\}|"([^"]*)"', text):
        tok = m.group(0)
        if tok == "{":
            cur, key = {}, None
        elif tok == "}":
            if cur is not None:
                out.append(cur)
            cur = None
        elif cur is not None:
            if key is None:
                key = m.group(1)
            else:
                cur.setdefault(key, m.group(1))
                key = None
    return out


# ---- miptex and WAD ------------------------------------------------------------------------------------------------------------------
def read_miptex(buf: bytes, at: int, end: int | None = None) -> dict:
    """A miptex_t (in a BSP's texture lump or a WAD3 lump): {name, w, h, mips: [4 x (h, w) uint8] | None, pal: (256, 3) | None}."""
    end = len(buf) if end is None else end
    name = buf[at:at + 16].split(b"\0", 1)[0].decode("latin1")
    w, h = int.from_bytes(buf[at + 16:at + 20], "little"), int.from_bytes(buf[at + 20:at + 24], "little")
    offs = [int.from_bytes(buf[at + 24 + k * 4:at + 28 + k * 4], "little") for k in range(4)]
    out = {"name": name, "w": w, "h": h, "mips": None, "pal": None}
    if not offs[0] or not w or not h or w > 8192 or h > 8192:
        return out
    mips = []
    for k in range(4):
        mw, mh, o = max(1, w >> k), max(1, h >> k), at + offs[k]
        if o + mw * mh > end:
            return out
        mips.append(np.frombuffer(buf, np.uint8, mw * mh, o).reshape(mh, mw))
    p = at + offs[3] + max(1, w >> 3) * max(1, h >> 3)
    if p + 2 + 768 > end:
        return out
    out["mips"], out["pal"] = mips, np.frombuffer(buf, np.uint8, 768, p + 2).reshape(256, 3)
    return out


def wad_directory(path) -> dict:
    """A WAD's miptex lumps by lower-case name: {name: (path, pos, size)}."""
    with open(path, "rb") as f:
        head = f.read(12)
        if head[:4] not in (b"WAD3", b"WAD2"):
            return {}
        n, at = int.from_bytes(head[4:8], "little", signed=True), int.from_bytes(head[8:12], "little", signed=True)
        f.seek(at)
        d = f.read(n * 32)
    out = {}
    for i in range(len(d) // 32):
        o = i * 32
        typ, comp = d[o + 12], d[o + 13]
        if comp or typ not in (0x43, 0x40):
            continue
        name = d[o + 16:o + 32].split(b"\0", 1)[0].decode("latin1").lower()
        out[name] = (str(path), int.from_bytes(d[o:o + 4], "little"), int.from_bytes(d[o + 4:o + 8], "little"))
    return out


def load_wad_texture(entry) -> dict:
    path, pos, size = entry
    with open(path, "rb") as f:
        f.seek(pos)
        b = f.read(size)
    return read_miptex(b, 0, len(b))


# ---- BSP ---------------------------------------------------------------------------------------------------------------------------------
FACE30 = np.dtype([("plane", "<u2"), ("side", "<i2"), ("first", "<i4"), ("num", "<i2"), ("texinfo", "<i2"), ("styles", "u1", 4), ("lightofs", "<i4")])
FACE2 = np.dtype([("plane", "<i4"), ("side", "<i4"), ("first", "<i4"), ("num", "<i4"), ("texinfo", "<i4"), ("styles", "u1", 4), ("lightofs", "<i4")])
TEXINFO = np.dtype([("vecs", "<f4", 8), ("miptex", "<i4"), ("flags", "<i2"), ("faceinfo", "<i2")])
MODEL = np.dtype([("mins", "<f4", 3), ("maxs", "<f4", 3), ("origin", "<f4", 3), ("head", "<i4", 4), ("visleafs", "<i4"), ("first", "<i4"), ("num", "<i4")])
CLIP30 = np.dtype([("plane", "<i4"), ("c", "<i2", 2)])
CLIP2 = np.dtype([("plane", "<i4"), ("c", "<i4", 2)])


def read_bsp(buf: bytes) -> dict:
    """A compiled map read: {format, entities, planes (n, 4), verts, edges, surfedges, faces, texinfo, textures, models, clipnodes,
    faceinfo, xash_ext, light}."""
    if len(buf) < 124:
        raise ValueError("too short to be a compiled map")
    version = int.from_bytes(buf[0:4], "little", signed=True)
    bsp2 = version == BSP2_VERSION
    if not bsp2 and version != 30:
        if version == 29:
            raise ValueError("a Quake 1 map (version 29): only GoldSrc (30) and Xash3D's BSP2 are read")
        raise ValueError("not a GoldSrc map (version %s)" % (buf[0:4].decode("latin1") if buf[0:4].isalnum() else version))
    lumps = [(int.from_bytes(buf[4 + i * 8:8 + i * 8], "little", signed=True), int.from_bytes(buf[8 + i * 8:12 + i * 8], "little", signed=True)) for i in range(15)]

    def looks_ent(l):
        return l[1] > 0 and 0 <= l[0] < len(buf) and buf[l[0]] == 0x7B
    if not bsp2 and not looks_ent(lumps[0]) and looks_ent(lumps[1]):
        lumps[0], lumps[1] = lumps[1], lumps[0]          # Blue Shift's swapped lumps
    for i, (o, n) in enumerate(lumps):
        if o < 0 or n < 0 or o + n > len(buf):
            raise ValueError("lump %d runs past the end of the file (cut short?)" % i)

    def arr(i, dtype, cols=None):
        o, n = lumps[i]
        dt = np.dtype(dtype)
        a = np.frombuffer(buf, dt, n // dt.itemsize, o)
        return a.reshape(-1, cols) if cols else a
    o, n = lumps[L_ENT]
    entities = parse_entities(buf[o:o + n].split(b"\0", 1)[0].decode("latin1"))
    planes = np.frombuffer(buf, np.dtype([("n", "<f4", 3), ("d", "<f4"), ("t", "<i4")]), lumps[L_PLANES][1] // 20, lumps[L_PLANES][0])
    planes = np.column_stack([planes["n"], planes["d"]]).astype(np.float64)
    verts = arr(L_VERTS, "<f4", 3).astype(np.float64)
    edges = arr(L_EDGES, "<u4" if bsp2 else "<u2", 2).astype(np.int64)
    surfedges = arr(L_SURFEDGES, "<i4").astype(np.int64)
    faces = arr(L_FACES, FACE2 if bsp2 else FACE30)
    texinfo = arr(L_TEXINFO, TEXINFO)
    models = arr(L_MODELS, MODEL)
    clipnodes = arr(L_CLIP, CLIP2 if bsp2 else CLIP30)
    textures = []
    o, n = lumps[L_TEX]
    if n >= 4:
        cnt = int.from_bytes(buf[o:o + 4], "little", signed=True)
        for i in range(cnt):
            if 4 + i * 4 + 4 > n:
                break
            off = int.from_bytes(buf[o + 4 + i * 4:o + 8 + i * 4], "little", signed=True)
            if off < 0 or off + 40 > n:
                textures.append({"name": "", "mips": None, "pal": None, "w": 0, "h": 0})
                continue
            textures.append(read_miptex(buf, o + off, o + n))
    faceinfo, xash_ext = None, (not bsp2 and len(buf) >= 128 and int.from_bytes(buf[124:128], "little") == XASH_EXTRA)
    if xash_ext and len(buf) >= 124 + 8 + 12 * 8:
        fo, fl = int.from_bytes(buf[140:144], "little", signed=True), int.from_bytes(buf[144:148], "little", signed=True)   # lumps[1]: LUMP_FACEINFO
        if fl > 0 and fo > 0 and fo + fl <= len(buf):
            faceinfo = [int.from_bytes(buf[fo + i * 24 + 16:fo + i * 24 + 18], "little") for i in range(fl // 24)]
    o, n = lumps[L_LIGHT]
    return {"format": "BSP2" if bsp2 else "v30", "entities": entities, "planes": planes, "verts": verts, "edges": edges,
            "surfedges": surfedges, "faces": faces, "texinfo": texinfo, "textures": textures, "models": models, "clipnodes": clipnodes,
            "faceinfo": faceinfo, "xash_ext": xash_ext, "light": np.frombuffer(buf, np.uint8, n, o)}


def player_hull(bsp: dict):
    """What a standing player's hull (hull 1) finds at points: hull(x, y, z) -> array, -2 solid (in a wall, a clip brush, beyond the
    map's edge), -1 empty, -3 water and so on. None when the map's clip tree is not there or not readable."""
    cn, planes, models = bsp["clipnodes"], bsp["planes"], bsp["models"]
    if not len(cn) or not len(models) or bsp["xash_ext"]:
        return None
    head = int(models[0]["head"][1])
    pl, c0, c1 = cn["plane"].astype(np.int64), cn["c"][:, 0].astype(np.int64), cn["c"][:, 1].astype(np.int64)
    n = len(cn)
    if head < 0 or head >= n or pl.min() < 0 or pl.max() >= len(planes) or max(c0.max(), c1.max()) >= n or min(c0.min(), c1.min()) < -15:
        return None
    P = planes[pl]

    def hull(x, y, z):
        x, y, z = (np.asarray(v, np.float64).ravel() for v in (x, y, z))
        node = np.full(x.shape, head, np.int64)
        idx = np.arange(len(x))
        for _ in range(4096):
            if not len(idx):
                break
            nd = node[idx]
            p = P[nd]
            d = p[:, 0] * x[idx] + p[:, 1] * y[idx] + p[:, 2] * z[idx] - p[:, 3]
            nd = np.where(d >= 0, c0[nd], c1[nd])
            node[idx] = nd
            idx = idx[nd >= 0]
        node[node >= 0] = -2
        return node
    return hull


def light_layout(bsp, ext):
    """The lightmap's step (units a light sample) and bytes a sample: a GoldSrc map's are 16 and 3. A BSP2 or Xash map may differ and the
    file does not say, so the candidates are tried against the light lump: the right one's blocks fit it exactly."""
    faces, L = bsp["faces"], len(bsp["light"])
    best = None
    for step, samples in ((16, 3), (16, 1), (8, 3), (32, 3), (4, 3), (64, 3), (8, 1), (32, 1)):
        seen, total, past = set(), 0, 0
        for i, f in enumerate(faces):
            e = ext[i]
            if f["lightofs"] < 0 or e is None:
                continue
            nst = int((f["styles"] != 255).sum())
            if not nst:
                continue
            fs = e["step"] or step
            w = int(np.ceil(e["maxS"] / fs) - np.floor(e["minS"] / fs) + 1)
            h = int(np.ceil(e["maxT"] / fs) - np.floor(e["minT"] / fs) + 1)
            block = w * h * nst * samples
            if f["lightofs"] + block > L:
                past += 1
            if int(f["lightofs"]) not in seen:
                seen.add(int(f["lightofs"]))
                total += block
        score = past * 1e9 + abs(L - total)
        if best is None or score < best["score"]:
            best = {"step": step, "samples": samples, "score": score, "past": past}
    return best


def bsp_surfaces(bsp: dict, log=print) -> dict:
    """The surfaces a compiled map shows from above, and what it wants from WADs."""
    planes, verts, edges, surfedges, texinfo, textures = bsp["planes"], bsp["verts"], bsp["edges"], bsp["surfedges"], bsp["texinfo"], bsp["textures"]
    drawn, hidden = {0: ([0.0, 0.0, 0.0], False)}, 0
    for e in bsp["entities"]:
        m = re.match(r"^\*(\d+)$", e.get("model", ""))
        if not m or int(m.group(1)) == 0 or int(m.group(1)) >= len(bsp["models"]):
            continue
        if not entity_shown(e):
            hidden += 1
            continue
        drawn[int(m.group(1))] = (vec3(e.get("origin")), liquid_entity(e))
    faces = bsp["faces"]
    ext = [None] * len(faces)
    for i, f in enumerate(faces):
        ti = int(f["texinfo"])
        if ti < 0 or ti >= len(texinfo) or f["num"] < 3 or f["first"] < 0 or f["first"] + f["num"] > len(surfedges):
            continue
        se = surfedges[f["first"]:f["first"] + f["num"]]
        vi = np.where(se >= 0, edges[np.abs(se), 0], edges[np.abs(se), 1])
        pts = verts[vi]
        v = texinfo[ti]["vecs"].astype(np.float64)
        s = pts @ v[0:3] + v[3]
        t = pts @ v[4:7] + v[7]
        fi = bsp["faceinfo"]
        step = fi[texinfo[ti]["faceinfo"]] if fi is not None and 0 <= texinfo[ti]["faceinfo"] < len(fi) else 0
        ext[i] = {"pts": pts, "minS": s.min(), "maxS": s.max(), "minT": t.min(), "maxT": t.max(), "step": step}
    lay = light_layout(bsp, ext) if len(bsp["light"]) else None
    if lay and lay["past"]:
        log("  light: %d faces' light does not fit the light lump; those are drawn unlit" % lay["past"])
    surfaces, skipped = [], 0
    for mi, (off, ent_water) in drawn.items():
        mdl = bsp["models"][mi]
        for i in range(int(mdl["first"]), min(int(mdl["first"] + mdl["num"]), len(faces))):
            f, e = faces[i], ext[i]
            if e is None:
                continue
            ti = texinfo[int(f["texinfo"])]
            mt = int(ti["miptex"])
            tex = textures[mt]["name"] if 0 <= mt < len(textures) else ""
            if skip_texture(tex):
                skipped += 1
                continue
            p = planes[int(f["plane"])]
            n, d = p[:3].copy(), float(p[3])
            if f["side"]:
                n, d = -n, -d
            d += float(n @ off)
            pts = e["pts"] + off
            light = None
            if lay and f["lightofs"] >= 0 and f["styles"][0] != 255:
                step = e["step"] or lay["step"]
                s0, t0 = int(np.floor(e["minS"] / step)), int(np.floor(e["minT"] / step))
                w, h = int(np.ceil(e["maxS"] / step)) - s0 + 1, int(np.ceil(e["maxT"] / step)) - t0 + 1
                if f["lightofs"] + w * h * lay["samples"] <= len(bsp["light"]):
                    light = {"ofs": int(f["lightofs"]), "w": w, "h": h, "s0": s0, "t0": t0, "step": step, "samples": lay["samples"]}
            v = ti["vecs"].astype(np.float64)
            s, t = v[0:4].copy(), v[4:8].copy()
            s[3] -= s[:3] @ off            # the model's texinfo, for a point moved by the entity's origin
            t[3] -= t[:3] @ off
            surfaces.append({"pts": pts, "n": n, "d": d, "tex": tex_key(tex), "s": s, "t": t, "light": light,
                             "kind": "water" if ent_water or water_texture(tex) else "solid"})
    log("  %s map: %d faces, %d brush entities drawn%s, %d tool or sky faces left out; %s" % (
        bsp["format"], len(faces), len(drawn) - 1, ", %d hidden (triggers, zones, invisible)" % hidden if hidden else "", skipped,
        ("light %d units a sample%s" % (lay["step"], " (grey)" if lay["samples"] == 1 else "")) if lay else "no baked light"))
    ws = next((e for e in bsp["entities"] if e.get("classname", "").lower() == "worldspawn"), bsp["entities"][0] if bsp["entities"] else {})
    embedded = {tex_key(t["name"]): t for t in textures if t.get("mips")}
    boxes = {}
    for q, e in enumerate(bsp["entities"]):
        m = re.match(r"^\*(\d+)$", e.get("model", ""))
        if m and 0 < int(m.group(1)) < len(bsp["models"]):
            mdl, off = bsp["models"][int(m.group(1))], vec3(e.get("origin"))
            boxes[q] = ([float(a + o) for a, o in zip(mdl["mins"], off)], [float(a + o) for a, o in zip(mdl["maxs"], off)])
    return {"surfaces": surfaces, "embedded": embedded, "wads": ws.get("wad", ""), "light": bsp["light"], "entities": bsp["entities"],
            "hull": player_hull(bsp), "boxes": boxes}


# ---- .map --------------------------------------------------------------------------------------------------------------------------------
def parse_map(text: str) -> list:
    """A .map's entities: [{keys: {}, brushes: [[face]]}], a face {pts: 3 points, tex, valve, U, V | xoff, yoff, rot, sx, sy}."""
    ents, depth, ent, brush, odd = [], 0, None, None, 0
    for raw in text.splitlines():
        t = raw.strip()
        if not t or t.startswith("//"):
            continue
        if t == "{":
            depth += 1
            if depth == 1:
                ent = {"keys": {}, "brushes": []}
                ents.append(ent)
            elif depth == 2 and ent is not None:
                brush = []
                ent["brushes"].append(brush)
            continue
        if t == "}":
            depth = max(0, depth - 1)
            if depth == 1:
                brush = None
            continue
        if depth == 1 and t.startswith('"') and ent is not None:
            m = re.match(r'^"([^"]*)"\s+"([^"]*)"', t)
            if m:
                ent["keys"].setdefault(m.group(1), m.group(2))
            continue
        if depth >= 2 and t.startswith("(") and brush is not None:
            f = _parse_face(t)
            if f:
                brush.append(f)
            else:
                odd += 1
            continue
        if depth >= 2:
            odd += 1          # patches, brushDef: other games' formats
    if depth:
        raise ValueError("the .map's braces do not close (%d open at the end)" % depth)
    return ents, odd


def _parse_face(line):
    m = re.match(r"^\(([^)]*)\)\s*\(([^)]*)\)\s*\(([^)]*)\)\s*(\S+)\s*(.*)$", line)
    if not m:
        return None
    try:
        pts = [[float(v) for v in m.group(k).split()[:3]] for k in (1, 2, 3)]
    except ValueError:
        return None
    if any(len(p) < 3 for p in pts):
        return None
    tex, rest = m.group(4), m.group(5)
    v = re.match(r"^\[([^\]]*)\]\s*\[([^\]]*)\]\s*(.*)$", rest)
    try:
        if v:
            U, V, r = [float(x) for x in v.group(1).split()], [float(x) for x in v.group(2).split()], [float(x) for x in v.group(3).split()]
            r += [0.0, 1.0, 1.0][len(r):]
            return {"pts": pts, "tex": tex, "valve": True, "U": U, "V": V, "rot": r[0], "sx": r[1] or 1.0, "sy": r[2] or 1.0}
        r = [float(x) for x in rest.split()[:5]]
        r += [0.0, 0.0, 0.0, 1.0, 1.0][len(r):]
        return {"pts": pts, "tex": tex, "valve": False, "xoff": r[0], "yoff": r[1], "rot": r[2], "sx": r[3] or 1.0, "sy": r[4] or 1.0}
    except ValueError:
        return None


def plane_from_points(p0, p1, p2):
    """A .map face's plane, its normal facing out of the brush (qbsp's: (p0 - p1) x (p2 - p1)). None for three points in a line."""
    p0, p1, p2 = (np.asarray(p, np.float64) for p in (p0, p1, p2))
    n = np.cross(p0 - p1, p2 - p1)
    l = np.linalg.norm(n)
    if l < 1e-9:
        return None
    n = n / l
    return n, float(n @ p1)


BASE_AXIS = [([0, 0, 1], [1, 0, 0], [0, -1, 0]), ([0, 0, -1], [1, 0, 0], [0, -1, 0]), ([1, 0, 0], [0, 1, 0], [0, 0, -1]),
             ([-1, 0, 0], [0, 1, 0], [0, 0, -1]), ([0, 1, 0], [1, 0, 0], [0, 0, -1]), ([0, -1, 0], [1, 0, 0], [0, 0, -1])]


def map_tex_vecs(face, normal):
    """A .map face's texture vectors as a BSP's texinfo has them."""
    if face["valve"]:
        U, V = face["U"] + [0.0] * 4, face["V"] + [0.0] * 4
        return (np.array([U[0] / face["sx"], U[1] / face["sx"], U[2] / face["sx"], U[3]]),
                np.array([V[0] / face["sy"], V[1] / face["sy"], V[2] / face["sy"], V[3]]))
    best = max(range(6), key=lambda i: float(np.dot(normal, BASE_AXIS[i][0])))
    vecs = [list(BASE_AXIS[best][1]), list(BASE_AXIS[best][2])]
    a = np.radians(face["rot"])
    sn, cs = np.sin(a), np.cos(a)
    sv = 0 if vecs[0][0] else 1 if vecs[0][1] else 2
    tv = 0 if vecs[1][0] else 1 if vecs[1][1] else 2
    for v in vecs:
        ns, nt = cs * v[sv] - sn * v[tv], sn * v[sv] + cs * v[tv]
        v[sv], v[tv] = ns, nt
    return (np.array([vecs[0][0] / face["sx"], vecs[0][1] / face["sx"], vecs[0][2] / face["sx"], face["xoff"]]),
            np.array([vecs[1][0] / face["sy"], vecs[1][1] / face["sy"], vecs[1][2] / face["sy"], face["yoff"]]))


def clip_poly(poly, n, d, eps=0.01):
    """The part of a polygon behind a plane (n . x <= d)."""
    out = []
    m = len(poly)
    for k in range(m):
        A, B = poly[k], poly[(k + 1) % m]
        da, db = A @ n - d, B @ n - d
        if da <= eps:
            out.append(A)
        if (da < -eps and db > eps) or (da > eps and db < -eps):
            out.append(A + (B - A) * (da / (da - db)))
    return out


def brush_polygons(brush):
    """A brush's faces as polygons: each face's plane clipped by every other one. [(face, (n, d), pts (k, 3))]."""
    planes = [plane_from_points(*f["pts"]) for f in brush]
    out, BIG = [], float(1 << 20)
    for i, f in enumerate(brush):
        if planes[i] is None:
            continue
        n, d = planes[i]
        up = np.array([1.0, 0, 0]) if abs(n[2]) > 0.9 else np.array([0, 0, 1.0])
        a = np.cross(up, n)
        a /= np.linalg.norm(a)
        b = np.cross(n, a)
        c = n * d
        poly = [c + (a * u + b * v) * BIG for u, v in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
        for j, q in enumerate(planes):
            if j == i or q is None:
                continue
            if q[0] @ n > 0.99999 and abs(q[1] - d) < 1e-3:
                continue            # the same plane twice
            poly = clip_poly(poly, q[0], q[1])
            if len(poly) < 3:
                break
        if len(poly) >= 3:
            out.append((f, (n, d), np.array(poly)))
    return out


def map_surfaces(ents, odd, log=print) -> dict:
    surfaces, brushes, skipped, hidden = [], 0, 0, 0
    for e in ents:
        if not e["brushes"]:
            continue
        if not entity_shown(e["keys"]):
            hidden += 1
            continue
        ent_water = liquid_entity(e["keys"])
        for br in e["brushes"]:
            if len(br) < 4:
                continue
            brushes += 1
            if all(tex_key(f["tex"]) in ("origin", "clip", "null", "skip") for f in br):
                continue
            for face, (n, d), pts in brush_polygons(br):
                if skip_texture(face["tex"]):
                    skipped += 1
                    continue
                s, t = map_tex_vecs(face, n)
                surfaces.append({"pts": pts, "n": n, "d": d, "tex": tex_key(face["tex"]), "s": s, "t": t, "light": None,
                                 "kind": "water" if ent_water or water_texture(face["tex"]) else "solid"})
    log("  .map: %d entities, %d brushes%s, %d tool or sky faces left out%s" % (
        len(ents), brushes, ", %d brush entities hidden (triggers, zones, invisible)" % hidden if hidden else "", skipped,
        ", %d lines not understood (patches?)" % odd if odd else ""))
    ws = next((e["keys"] for e in ents if e["keys"].get("classname", "").lower() == "worldspawn"), {})
    return {"surfaces": surfaces, "embedded": {}, "wads": ws.get("wad", ""), "light": None, "entities": [e["keys"] for e in ents], "hull": None}


def with_ships(src, path, log=print) -> dict:
    """A map with nothing of its own but sky (h9_tsrp_space): what players walk on is the .bsp its info_h9_subbsp entities place in it."""
    for e in list(src["entities"]):
        if str(e.get("classname", "")).lower() != "info_h9_subbsp" or not e.get("bsp"):
            continue
        f = next((d / e["bsp"] for d in (path.resolve().parent.parent, path.resolve().parent) if (d / e["bsp"]).is_file()), None)
        if f is None:
            log("  its %s was not found (looked beside the maps folder)" % e["bsp"])
            continue
        log("  the map itself is only sky: %s is drawn where it stands" % e["bsp"])
        sub, off = bsp_surfaces(read_bsp(f.read_bytes()), log), vec3(e.get("origin"))
        base = len(src["light"])
        for s in sub["surfaces"]:
            s["pts"] = s["pts"] + off
            s["d"] += float(s["n"] @ off)
            s["s"][3] -= s["s"][:3] @ off
            s["t"][3] -= s["t"][:3] @ off
            if s["light"]:
                s["light"]["ofs"] += base
        n = len(src["entities"])
        for q in sub["entities"]:
            o = str(q.get("origin", "")).split()
            if len(o) == 3 and "model" not in q:
                q["origin"] = "%g %g %g" % tuple(float(a) + b for a, b in zip(o, off))
        hull, was = sub["hull"], src.get("ships")
        moved = (lambda h, o: lambda x, y, z: h(np.asarray(x) - o[0], np.asarray(y) - o[1], np.asarray(z) - o[2]))(hull, off) if hull else None
        both = (lambda a, b: lambda x, y, z: np.maximum(a(x, y, z), b(x, y, z)))(was, moved) if was and moved else moved or was
        src = {"surfaces": src["surfaces"] + sub["surfaces"], "embedded": {**src["embedded"], **sub["embedded"]},
               "wads": ";".join(w for w in (src["wads"], sub["wads"]) if w), "light": np.concatenate([src["light"], sub["light"]]),
               "entities": src["entities"] + sub["entities"], "hull": both, "ships": both,
               "boxes": {**src["boxes"], **{n + q: ([a + o for a, o in zip(lo, off)], [a + o for a, o in zip(hi, off)])
                                            for q, (lo, hi) in sub["boxes"].items()}}}
    return src


def read_map_file(path, log=print) -> dict:
    """Any input: a .bsp or a .map, made into surfaces."""
    p = Path(path)
    ext = p.suffix.lower()
    if ext == ".map":
        ents, odd = parse_map(p.read_text("latin1"))
        return map_surfaces(ents, odd, log)
    if ext == ".bsp":
        src = bsp_surfaces(read_bsp(p.read_bytes()), log)
        return src if any(s["n"][2] > 0.02 for s in src["surfaces"]) else with_ships(src, p, log)
    raise ValueError("%s: give a .bsp or a .map" % p.name)


# ---- textures: WADs, and colours by name --------------------------------------------------------------------------------------------------
def wad_folders(input_path, extra, here: Path):
    """Where WADs are looked for: given folders, beside the map, its mod (a map in <mod>\\maps), valve beside it, the game near this program."""
    d = Path(input_path).resolve().parent
    out = []

    def add(p):
        p = Path(p)
        if p.is_dir() and p.resolve() not in out:
            out.append(p.resolve())
    for e in extra:
        add(e)
    add(d)
    if d.name.lower() == "maps":
        add(d.parent)
        add(d.parent.parent / "valve")
    add(d.parent)
    game = find_game(here)
    if game:
        add(game)
        add(game.parent / "valve")
    return out


def find_game(start: Path):
    """The H9XASH\\ts folder over a path (this program inside the repository, or a game's own tools folder), or None."""
    for p in [Path(start).resolve(), *Path(start).resolve().parents]:
        for cand in (p / "H9XASH" / "ts", p / "ts"):
            if (cand / "maps").is_dir() and ((cand / "liblist.gam").is_file() or (cand / "gfx").is_dir()):
                return cand
    return None


def find_textures(names, wads_key, input_path, extra_wads, here, log=print) -> dict:
    want, found = set(names), {}
    extra_files = [w for w in extra_wads if Path(w).is_file()]
    extra_dirs = [w for w in extra_wads if Path(w).is_dir()]
    folders = wad_folders(input_path, extra_dirs, here)
    listed = [re.sub(r"^.*[\\/]", "", s.strip()).lower() for s in str(wads_key).split(";") if s.strip()]
    files, missing = list(extra_files), []
    for w in listed:
        hit = None
        for f in folders:
            for x in os.listdir(f):
                if x.lower() == w:
                    hit = f / x
                    break
            if hit:
                break
        if hit:
            files.append(hit)
        else:
            missing.append(w)

    def take(path):
        try:
            d = wad_directory(path)
        except OSError:
            return
        for name in list(want):
            if name not in found and name in d:
                try:
                    t = load_wad_texture(d[name])
                    if t["mips"]:
                        found[name] = t
                except (OSError, ValueError):
                    pass          # a bad lump: the colour by name stands in
    for f in files:
        take(f)
    if any(n not in found for n in want):     # a .map's wad key often names another PC's paths: every WAD in those folders
        seen = {Path(f).resolve() for f in files}
        for f in folders:
            for x in os.listdir(f):
                if x.lower().endswith(".wad") and (f / x).resolve() not in seen:
                    take(f / x)
    if missing:
        log("  WADs not found: %s (their textures are coloured by name)" % ", ".join(missing))
    return found


RULES = [
    (r"lava", (196, 84, 24)), (r"slime|toxic|sludge", (104, 140, 44)), (r"water|wave|river|lake|sea|pool", (44, 92, 132)),
    (r"grass|moss|leaf|leaves|bush|hedge|foliage|tree|lawn|turf|green", (84, 118, 58)), (r"sand|desert|dune|beach|dust", (194, 170, 122)),
    (r"dirt|mud|soil|ground|earth|gravel|path", (122, 100, 74)), (r"snow|ice|frost", (222, 228, 236)),
    (r"road|asphalt|tarmac|street|highway|blacktop", (76, 76, 80)), (r"concrete|cement|crete|pave|sidewalk|curb|plaster", (148, 146, 140)),
    (r"brick", (144, 78, 60)), (r"roof|shingle|tile", (128, 72, 58)), (r"wood|plank|crate|board|parquet|bark", (128, 94, 62)),
    (r"rust", (138, 80, 50)), (r"metal|steel|iron|grate|plate|alum|pipe|vent", (116, 120, 126)),
    (r"rock|stone|cliff|cave|rubble|boulder|granite|marble", (118, 110, 102)), (r"carpet|rug", (118, 62, 62)),
    (r"glass|window", (150, 178, 196)), (r"floor|flr", (138, 130, 120)), (r"wall", (140, 134, 126)),
]


def colour_by_name(name):
    """A colour for a texture known by name only."""
    n = re.sub(r"^[{!*~]|^[+-][0-9a-j]", "", tex_key(name))
    for pat, c in RULES:
        if re.search(pat, n):
            return c
    h = 2166136261
    for ch in n:
        h = ((h ^ ord(ch)) * 16777619) & 0xFFFFFFFF
    hue, s, l = (h % 360) / 60.0, 0.18, 0.5
    c = (1 - abs(2 * l - 1)) * s
    x = c * (1 - abs(hue % 2 - 1))
    m = l - c / 2
    r, g, b = [(c, x, 0), (x, c, 0), (0, c, x), (0, x, c), (x, 0, c), (c, 0, x)][min(5, int(hue))]
    return (round((r + m) * 255), round((g + m) * 255), round((b + m) * 255))


def prep_texture(name, t):
    """A texture made ready to sample: {avg, mips: [(h, w, 4) uint8], alpha}."""
    if not t or not t.get("mips"):
        return {"avg": np.array(colour_by_name(name), np.float64), "mips": None, "alpha": False}
    alpha = name.startswith("{")
    pal = np.asarray(t["pal"], np.uint8)
    mips = []
    for idx in t["mips"]:
        rgba = np.empty(idx.shape + (4,), np.uint8)
        rgba[..., :3] = pal[idx]
        rgba[..., 3] = np.where(alpha & (idx == 255), 0, 255)
        mips.append(rgba)
    m2 = mips[2].reshape(-1, 4)
    keep = m2[:, 3] > 0
    avg = m2[keep, :3].mean(axis=0) if keep.any() else np.array(colour_by_name(name), np.float64)
    return {"avg": np.asarray(avg, np.float64), "mips": mips, "alpha": alpha}
