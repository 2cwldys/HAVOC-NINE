"""A map in words and numbers: "h9radar describe <map>". For whoever cannot walk through it, an agent above all (AGENTS.md).

    facts(path, places=[...], log)     everything as plain lists and numbers (what --json writes)
    at(f, x, y, z)                     one spot: its level, what is over and under it, what is near
    text(facts)                        the same to read
"""
from __future__ import annotations

import re
from pathlib import Path

import numpy as np

from core import bspfile, levels, raster

NEAR = 192          # stairs closer than this to one another are one way


def _numbers(s):
    try:
        return [float(t) for t in s.replace(",", " ").replace('"', " ").split()]
    except ValueError:
        return []


def read_places(path) -> dict:
    """The names in a settings file of any plugin: {points: [(name, x, y, z)], boxes: [(name, low corner, high corner)]}. It takes
        [Name]  or  name Some Name  or  name = Some Name   with   origin x y z   in the same block,
        a line with x y z and name "Some Name" in it,
        "Name" { "boundaries1" "x y z"  "boundaries2" "x y z" }   (Apollo RP's zones)."""
    points, boxes = [], []
    head = name = None
    corners = []

    def origin(v):
        n = name or head
        if n and len(v) >= 3:
            points.append((n, *v[:3]))
    waiting = None
    for raw in Path(path).read_text("latin1").splitlines():
        t = raw.strip()
        if not t or t[0] in ";#/":
            continue
        m = re.match(r"^\[(.+)\]$", t)
        if m:
            if waiting:
                origin(waiting)
            waiting, name = None, None
            head = None if m.group(1).upper() == "END" else m.group(1)
            continue
        m = re.match(r'^"?boundaries[12]"?\s+(.+)$', t, re.I)
        if m:
            corners.append(_numbers(m.group(1))[:3])
            if len(corners) == 2 and head and all(len(c) == 3 for c in corners):
                boxes.append((head, [min(a, b) for a, b in zip(*corners)], [max(a, b) for a, b in zip(*corners)]))
            continue
        m = re.match(r'^"([^"]+)"$', t)
        if m:
            head, corners = m.group(1), []
            continue
        m = re.match(r'^\S+\s+(-?[\d.]+)\s+(-?[\d.]+)\s+(-?[\d.]+)\b.*\bname\s+"([^"]+)"', t, re.I)
        if m:
            points.append((m.group(4), float(m.group(1)), float(m.group(2)), float(m.group(3))))
            continue
        m = re.match(r'^"?name"?\s*=?\s*"?(.+?)"?$', t, re.I)
        if m:
            name = m.group(1)
            continue
        m = re.match(r'^"?origin"?\s*=?\s*(.+)$', t, re.I)
        if m:
            if waiting:
                origin(waiting)
            waiting = _numbers(m.group(1))
    if waiting:
        origin(waiting)
    return {"points": points, "boxes": boxes}


def settings_for(path):
    """The settings files that name places of a map in <mod>\\maps: Apollo RP's folder of the map."""
    p = Path(path).resolve()
    d = p.parent.parent / "addons" / "amxmodx" / "configs" / "arp" / "maps" / p.stem
    return sorted(d.glob("*.ini")) if d.is_dir() else []


def _spots(L, m, near=NEAR):
    """The middles of the clusters among floor nodes m: [(x, y, z, how many)], the largest first."""
    if not len(m):
        return []
    R = L.R
    p = np.stack([R["x0"] + (L.cell[m] % R["gw"] + 0.5) * R["cell"], R["y0"] + (L.cell[m] // R["gw"] + 0.5) * R["cell"], L.lo[m]], 1)
    key = np.floor(p / near).astype(np.int64)
    keys, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.reshape(-1)
    d = np.abs(keys[:, None, :] - keys[None, :, :]).max(axis=2) if len(keys) < 3000 else np.zeros((0, 0))
    a, b = np.nonzero(d == 1)
    part = levels.components(len(keys), a, b)[inv]
    n = np.bincount(part)
    mid = [np.bincount(part, p[:, k]) / n for k in range(3)]
    return sorted(((round(mid[0][q]), round(mid[1][q]), round(mid[2][q]), int(n[q])) for q in range(len(n))), key=lambda s: -s[3])


def facts(path, places=(), log=lambda *a: None) -> dict:
    path = Path(path)
    src = bspfile.read_map_file(path, log)
    up = [s for s in src["surfaces"] if s["n"][2] > 0.02]
    ws = next((e for e in src["entities"] if str(e.get("classname", "")).lower() == "worldspawn"), {})
    out = {"map": path.stem, "title": ws.get("message", ""), "file": path.name}
    if not up:
        out["note"] = "nothing in this map faces up: there is no floor to describe"
        return out
    area = raster.play_bounds(up)
    out["extent"] = {"x": [round(area["box"][0]), round(area["box"][2])], "y": [round(area["box"][1]), round(area["box"][3])],
                     "z": [round(min(float(s["pts"][:, 2].min()) for s in up)), round(max(float(s["pts"][:, 2].max()) for s in up))]}
    classes = {}
    for e in src["entities"]:
        c = str(e.get("classname", "?"))
        classes[c] = classes.get(c, 0) + 1
    out["entities"] = dict(sorted(classes.items(), key=lambda t: -t[1]))
    L = levels.find(src, area["box"], log)
    if L is None:
        out["note"] = "no levels can be told: a .map has no player hull, or the map has no spawn point players can stand at"
        return out
    out["_L"] = L
    R = L.R
    out["levels"] = []
    for k in range(L.count):
        m = L.level == k
        z, c = L.lo[m], L.cell[m]
        lo, hi = np.quantile(z, [0.05, 0.95])
        gx, gy = R["x0"] + (c % R["gw"] + 0.5) * R["cell"], R["y0"] + (c // R["gw"] + 0.5) * R["cell"]
        out["levels"].append({"level": k, "z": round(L.mean[k]), "z_most": [round(lo), round(hi)], "z_all": [round(z.min()), round(z.max())],
                              "x": [round(gx.min()), round(gx.max())], "y": [round(gy.min()), round(gy.max())],
                              "floor": round(float(m.sum()) * R["cell"] ** 2 / 1e6, 2)})
    # what lies over what
    out["over"] = []
    H = [L.heights(k, L.lo) for k in range(L.count)]
    for a in range(L.count):
        for b in range(L.count):
            both = ~np.isnan(H[a]) & ~np.isnan(H[b]) & (np.nan_to_num(H[a]) > np.nan_to_num(H[b]) + levels.SAME)
            n = int(both.sum())
            if a != b and n * R["cell"] ** 2 > 128 * 128:
                out["over"].append({"level": a, "over": b, "share": round(n / max(1, int((~np.isnan(H[b])).sum())), 3),
                                    "gap": round(float(np.median(H[a][both] - H[b][both])))})
    # the ways between them
    out["ways"] = []
    la, lb = L.level[L.u], L.level[L.v]
    for a in range(L.count):
        for b in range(a + 1, L.count):
            m = ((la == a) & (lb == b)) | ((la == b) & (lb == a))
            for x, y, z, n in _spots(L, np.unique(np.where(la[m] == a, L.u[m], L.v[m]))):
                out["ways"].append({"kind": "walk", "from": a, "to": b, "at": [x, y, z]})
    for w in L.ways:
        ends = []
        for q, b in enumerate(w["boxes"]):
            f = [(b[0] + b[3]) / 2, (b[1] + b[4]) / 2]
            zs = [b[2] + 28, b[5] - 40] if len(w["boxes"]) == 1 else [b[5] - 16]
            for z in zs:
                got = _level_in(L, b, z)
                if got >= 0:
                    ends.append((got, [round(f[0]), round(f[1]), round(z)]))
        lv = sorted({e[0] for e in ends})
        if len(lv) > 1 or (w["kind"] != "ladder" and len(ends) > 1):
            out["ways"].append({"kind": w["kind"], "name": w["name"], "from": ends[0][0], "to": ends[-1][0], "at": ends[0][1], "ends": ends[-1][1]})
    # names
    out["places"], out["zones"] = [], []
    seen = set()

    def place(name, x, y, z, source):
        k = L.at(x, y, z - 36)
        key = (name.lower(), round(x / 64), round(y / 64), round(z / 64))
        if key not in seen:
            seen.add(key)
            out["places"].append({"name": name, "at": [round(x), round(y), round(z)], "level": k, "source": source})
    for e in src["entities"]:
        c = str(e.get("classname", "")).lower()
        o = _numbers(str(e.get("origin", "")))
        text = e.get("message") or e.get("netname") or e.get("targetname")
        if len(o) == 3 and re.match(r"^info_(ms_|h9_dock|teleport_destination|landmark|location)", c):
            place("%s (%s)" % (text, c) if text else c, *o, "map")
    for f in list(places) + settings_for(path):
        got = read_places(f)
        for p in got["points"]:
            place(*p, Path(f).name)
        for n, lo, hi in got["boxes"]:
            x, y = R["x0"] + (L.cell % R["gw"] + 0.5) * R["cell"], R["y0"] + (L.cell // R["gw"] + 0.5) * R["cell"]
            ins = (x >= lo[0]) & (x <= hi[0]) & (y >= lo[1]) & (y <= hi[1]) & (L.lo + 36 >= lo[2]) & (L.lo + 36 <= hi[2])
            cnt = np.bincount(L.level[ins], minlength=L.count)
            out["zones"].append({"name": n, "low": lo, "high": hi, "source": Path(f).name,
                                 "levels": [k for k in range(L.count) if cnt[k] > 0.02 * max(1, cnt.sum())]})
    return out


def _level_in(L, box, z):
    """The level of the floor inside a box nearest to height z, -1 for none."""
    R = L.R
    x, y = R["x0"] + (L.cell % R["gw"] + 0.5) * R["cell"], R["y0"] + (L.cell // R["gw"] + 0.5) * R["cell"]
    m = np.flatnonzero((x > box[0]) & (x < box[3]) & (y > box[1]) & (y < box[4]) & (L.lo >= box[2]) & (L.lo <= box[5]))
    return int(L.level[m[np.argmin(np.abs(L.lo[m] - z))]]) if len(m) else -1


def at(f, x, y, z) -> dict:
    """One spot (z: a player's origin or his feet): its level, every floor over and under it, the nearest names."""
    L = f.get("_L")
    if L is None:
        return {"note": f.get("note", "")}
    R = L.R
    i, j = int((x - R["x0"]) // R["cell"]), int((y - R["y0"]) // R["cell"])
    m = np.flatnonzero(L.cell == j * R["gw"] + i) if 0 <= i < R["gw"] and 0 <= j < R["gh"] else np.zeros(0, int)
    floors = sorted(((round(float(L.lo[q])), int(L.level[q])) for q in m), reverse=True)
    near = sorted(f.get("places", []), key=lambda p: sum((a - b) ** 2 for a, b in zip(p["at"], (x, y, z))))[:5]
    return {"at": [x, y, z], "level": L.at(x, y, z), "floors": [{"z": h, "level": l} for h, l in floors],
            "near": [{**p, "away": round(sum((a - b) ** 2 for a, b in zip(p["at"], (x, y, z))) ** 0.5)} for p in near]}


def text(f, most=12) -> str:
    o = ["%s%s" % (f["map"], ": " + f["title"] if f.get("title") else "")]
    if "extent" in f:
        e = f["extent"]
        o.append("  x %d..%d, y %d..%d, z %d..%d (north is +y; 40 units are about a metre, a player is 72 high)" % (*e["x"], *e["y"], *e["z"]))
    if f.get("note"):
        o.append("  " + f["note"])
    if "levels" not in f:
        return "\n".join(o)
    o.append("\nLEVELS (0 the lowest; heights are the floor's)")
    for v in f["levels"]:
        o.append("  %d  about z %-6d most of it %d..%d, all %d..%d; x %d..%d, y %d..%d; %.2f million square units" % (
            v["level"], v["z"], *v["z_most"], *v["z_all"], *v["x"], *v["y"], v["floor"]))
    o.append("\nWHAT LIES OVER WHAT")
    for v in f["over"]:
        o.append("  level %d over %d%% of level %d, about %d higher" % (v["level"], round(v["share"] * 100), v["over"], v["gap"]))
    if not f["over"]:
        o.append("  nothing: one picture shows it all")
    o.append("\nWAYS BETWEEN THEM")
    pairs = {}
    for w in f["ways"]:
        pairs.setdefault((min(w["from"], w["to"]), max(w["from"], w["to"]), w["kind"]), []).append(w)
    for (a, b, kind), ws in sorted(pairs.items()):
        what = {"walk": "stairs, ramps or steps"}.get(kind, kind + "s")
        o.append("  %d and %d: %s at %s%s" % (a, b, what, "; ".join("%d %d %d" % tuple(w["at"]) + (
            " to %d %d %d" % tuple(w["ends"]) if w.get("ends") else "") for w in ws[:most]), " and %d more" % (len(ws) - most) if len(ws) > most else ""))
    if not pairs:
        o.append("  none found")
    for v in f["zones"]:
        o.append(("\nZONES\n" if v is f["zones"][0] else "") + "  %s: z %g..%g, level%s %s (%s)" % (
            v["name"], v["low"][2], v["high"][2], "" if len(v["levels"]) == 1 else "s", ", ".join(map(str, v["levels"])) or "none", v["source"]))
    if f["places"]:
        o.append("\nPLACES")
        for k in [*range(len(f["levels"])), -1]:
            here = [p for p in f["places"] if p["level"] == k]
            if here:
                o.append("  level %d:" % k if k >= 0 else "  where nobody can stand by this program's reckoning:")
                o += ["    %-34s %d %d %d  (%s)" % (p["name"][:34], *p["at"], p["source"]) for p in here]
    return "\n".join(o)


def main(argv) -> int:
    import argparse
    import json
    ap = argparse.ArgumentParser(prog="h9radar describe", description="A map in words and numbers: its levels, what lies over what, the ways between "
                                 "them, the named places. Nothing is written.")
    ap.add_argument("map", help="a .bsp")
    ap.add_argument("--json", action="store_true", help="as JSON, for a program or an agent")
    ap.add_argument("--at", action="append", default=[], metavar="X,Y,Z", help="one spot (a player's origin): its level, the floors over and under "
                    "it, the nearest names; may be repeated; the rest is left out then")
    ap.add_argument("--places", action="append", default=[], help="a settings file with names and origins (Apollo RP's are found by themselves)")
    argv = [re.sub(r"^(--at)=?$", r"\1", a) for a in argv]
    joined, q = [], 0
    while q < len(argv):                       # --at -1956,630,-1063: a value that starts with a minus
        if argv[q] == "--at" and q + 1 < len(argv):
            joined.append("--at=" + argv[q + 1])
            q += 2
        else:
            joined.append(argv[q])
            q += 1
    a = ap.parse_args(joined)
    spots = [_numbers(s) for s in a.at]
    if any(len(s) != 3 for s in spots):
        print("error: --at is x,y,z")
        return 2
    try:
        f = facts(a.map, a.places)
    except (OSError, ValueError) as e:
        print("%s: %s" % (Path(a.map).name, e))
        return 1
    if spots:
        got = [at(f, *s) for s in spots]
        if a.json:
            print(json.dumps(got, indent=1))
        else:
            for g in got:
                if "at" not in g:
                    print(g["note"])
                    continue
                print("%g %g %g: %s" % (*g["at"], "level %d" % g["level"] if g["level"] >= 0 else "nobody can stand here"))
                for v in g["floors"]:
                    print("  floor at z %-6d level %d%s" % (v["z"], v["level"], ""))
                for p in g["near"]:
                    print("  %5d away: %s at %d %d %d, level %d" % (p["away"], p["name"], *p["at"], p["level"]))
        return 0
    f.pop("_L", None)
    print(json.dumps(f, indent=1) if a.json else text(f))
    return 0
