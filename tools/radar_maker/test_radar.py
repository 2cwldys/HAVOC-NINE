"""The radar maker without a game: small maps made here (version 30 and BSP2, and a .map), read, drawn and checked against the client's
transform, so a change that moves the picture by a pixel or flips it fails here first; and the interiors' floors, storeys and cutaway.

    python test_radar.py          (or .venv\\Scripts\\python test_radar.py)
"""
from __future__ import annotations

import math
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from core import bspfile, describe, levels, overview, raster  # noqa: E402
from core.selftest import bluish, box_brush, make_bsp, pixel, reddish  # noqa: E402

QUIET = lambda *a: None  # noqa: E731


class Compiled(unittest.TestCase):
    def check(self, bsp2):
        buf = make_bsp(bsp2)
        b = bspfile.read_bsp(buf)
        self.assertEqual(b["format"], "BSP2" if bsp2 else "v30")
        self.assertEqual(len(b["faces"]), 4)
        self.assertEqual(b["textures"][1]["name"], "roof")
        self.assertEqual(b["entities"][1]["classname"], "trigger_once")
        with tempfile.TemporaryDirectory() as td:
            f = Path(td) / "t_box.bsp"
            f.write_bytes(buf)
            r = overview.build(f, overview.Options(size=256), QUIET)
            files = overview.save(r, td, QUIET)
            # the square: round the ground's middle (2024, 3024), wide enough for it
            self.assertEqual((r["view"]["cx"], r["view"]["cy"]), (2024, 3024))
            self.assertTrue(1024 <= r["view"]["edge"] < 1300, r["view"]["edge"])
            txt = overview.read_overview_text(files["txt"].read_text("latin1"))
            self.assertEqual(txt, {"edge": r["view"]["edge"], "cx": 2024, "cy": 3024})
            spr = overview.decode_sprite(files["spr"].read_bytes())
            self.assertEqual(spr.shape, (256, 256, 3))
            # the roof's middle is blue, the ground beside it red; the sky (green) and the trigger (magenta) are not drawn
            self.assertTrue(bluish(pixel(spr, *overview.overview_uv(2304, 3456, txt))))
            self.assertTrue(reddish(pixel(spr, *overview.overview_uv(1800, 3456, txt))), "ground west of the roof")
            self.assertTrue(reddish(pixel(spr, *overview.overview_uv(2304, 2400, txt))), "ground south of the roof")
            self.assertTrue(reddish(pixel(spr, *overview.overview_uv(1400, 2400, txt))), "the trigger is not drawn")
            u, v = overview.overview_uv(2304, 3456, txt)       # north up: the roof is in the top-right quarter
            self.assertTrue(u > 0.5 and v < 0.5)
            out = pixel(spr, *overview.overview_uv(2024, 3024 + r["view"]["edge"] - 10, txt))
            self.assertTrue(abs(out[0] - raster.DARK[0]) < 12 and abs(out[2] - raster.DARK[2]) < 12, out)
            self.assertEqual(files["png"].read_bytes()[1:4], b"PNG")

    def test_v30(self):
        self.check(False)

    def test_bsp2(self):
        self.check(True)


class MapSource(unittest.TestCase):
    CUBE = {
        "valve": """( 0 0 64 ) ( 0 64 64 ) ( 64 0 64 ) ground [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 0 0 0 ) ( 64 0 0 ) ( 0 64 0 ) ground [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 0 0 0 ) ( 0 0 64 ) ( 64 0 0 ) ground [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 64 0 ) ( 64 64 0 ) ( 0 64 64 ) ground [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 0 0 ) ( 0 64 0 ) ( 0 0 64 ) ground [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 0 0 ) ( 64 0 64 ) ( 64 64 0 ) ground [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1""",
        "standard": """( 0 0 64 ) ( 0 64 64 ) ( 64 0 64 ) ground 0 0 0 1 1
( 0 0 0 ) ( 64 0 0 ) ( 0 64 0 ) ground 0 0 0 1 1
( 0 0 0 ) ( 0 0 64 ) ( 64 0 0 ) ground 0 0 0 1 1
( 0 64 0 ) ( 64 64 0 ) ( 0 64 64 ) ground 0 0 0 1 1
( 0 0 0 ) ( 0 64 0 ) ( 0 0 64 ) ground 0 0 0 1 1
( 64 0 0 ) ( 64 0 64 ) ( 64 64 0 ) ground 0 0 0 1 1""",
    }

    def test_brushes(self):
        for fmt, cube in self.CUBE.items():
            ents, odd = bspfile.parse_map('// a test\n{\n"classname" "worldspawn"\n{\n%s\n}\n}\n{\n"classname" "trigger_multiple"\n{\n%s\n}\n}\n' % (cube, cube))
            self.assertEqual(len(ents), 2)
            self.assertEqual(len(ents[0]["brushes"][0]), 6)
            self.assertEqual(ents[0]["brushes"][0][0]["valve"], fmt == "valve")
            polys = bspfile.brush_polygons(ents[0]["brushes"][0])
            self.assertEqual(len(polys), 6)
            top = [p for p in polys if p[1][0][2] > 0.99]
            self.assertEqual(len(top), 1, "a face looks up")
            pts = top[0][2]
            self.assertEqual(len(pts), 4)
            self.assertTrue(np.allclose(pts[:, 2], 64))
            self.assertTrue((pts[:, :2] > -1e-6).all() and (pts[:, :2] < 64 + 1e-6).all())
            s, t = bspfile.map_tex_vecs(ents[0]["brushes"][0][0], top[0][1][0])
            self.assertTrue(np.allclose(s[:3], [1, 0, 0]))
            self.assertFalse(bspfile.entity_shown(ents[1]["keys"]))
        n, d = bspfile.plane_from_points([0, 0, 64], [0, 64, 64], [64, 0, 64])
        self.assertTrue(np.allclose(n, [0, 0, 1]) and d == 64)

    def test_drawn(self):
        with tempfile.TemporaryDirectory() as td:
            f = Path(td) / "t_cube.map"
            f.write_text('{\n"classname" "worldspawn"\n%s\n%s\n%s\n}\n' % (box_brush(-1024, -1024, -16, 1024, 1024, 0, "grass01"),
                         box_brush(-1024, -1024, 0, 1024, 1024, 16, "!waterblue"), box_brush(-1024, -1024, 400, 1024, 1024, 416, "sky")))
            r = overview.build(f, overview.Options(size=256, style="tactical"), QUIET)
            self.assertEqual((r["view"]["cx"], r["view"]["cy"]), (0, 0))
            self.assertNotIn("centre", overview.overview_text("m", "m.map", r["view"]))   # round the origin: no centre line, as before
            self.assertTrue(bluish(pixel(np.asarray(r["image"]), 0.5, 0.5)), "water over the grass")


class Bounds(unittest.TestCase):
    def test_far_parts(self):
        sq = lambda x0, y0, x1, y1: {"pts": np.array([[x0, y0, 0], [x1, y0, 0], [x1, y1, 0], [x0, y1, 0]], float), "n": np.array([0, 0, 1.0])}
        surf = [sq(-2000, -2000, 2000, 2000), sq(-1000, -1000, 0, 0), sq(14000, 14000, 14100, 14100), sq(500, 500, 900, 900)]
        a = raster.play_bounds(surf)
        self.assertEqual(len(a["dropped"]), 1)
        self.assertTrue(abs(a["cx"]) <= 96 and abs(a["cy"]) <= 96)
        self.assertTrue(2000 <= a["edge"] < 2500)
        b = raster.play_bounds(surf, keep_all=True)
        self.assertEqual(len(b["dropped"]), 0)
        self.assertTrue(b["edge"] > 8000)


class Files(unittest.TestCase):
    def test_text_and_transform(self):
        self.assertEqual([l for l in overview.overview_text("m", "m.bsp", {"cx": 0, "cy": 0, "edge": 27904}).splitlines() if not l.startswith("//")], ["edge 27904"])
        self.assertEqual(overview.read_overview_text("// x\nedge 27904\n"), {"edge": 27904, "cx": 0, "cy": 0})
        self.assertEqual(overview.read_overview_text(overview.overview_text("m", "m.bsp", {"cx": 792, "cy": -1432, "edge": 2102})), {"edge": 2102, "cx": 792, "cy": -1432})
        # the old pipeline's transform (export-map/st_overview.mjs): col = (x + edge) / (2 edge) W, row = (edge - y) / (2 edge) W
        self.assertEqual(overview.overview_uv(-27904, 27904, {"edge": 27904}), (0, 0))
        self.assertEqual(overview.overview_uv(13952, -13952, {"edge": 27904}), (0.75, 0.75))
        self.assertEqual(overview.overview_uv(792 + 2102, 1432 - 2102, {"cx": 792, "cy": 1432, "edge": 2102}), (1, 1))

    def test_sprite(self):
        from PIL import Image
        W = 64
        rgb = np.zeros((W, W, 3), np.uint8)
        p = np.arange(W * W).reshape(W, W)
        rgb[..., 0], rgb[..., 1], rgb[..., 2] = (p * 7) & 255, (p >> 4) & 255, 128
        spr = overview.encode_sprite(Image.fromarray(rgb))
        self.assertEqual(spr[:4], b"IDSP")
        self.assertEqual(len(spr), 40 + 2 + 768 + 20 + W * W)
        back = overview.decode_sprite(spr)
        self.assertLess(np.abs(back.astype(int) - rgb.astype(int)).mean(), 12)

    def test_what_is_drawn(self):
        for t in ("sky", "SKY", "clip", "AAATRIGGER", "null", "origin", "hint", "skip", "nodraw"):
            self.assertTrue(bspfile.skip_texture(t), t)
        for t in ("ground", "{fence", "!water", "+0button"):
            self.assertFalse(bspfile.skip_texture(t), t)
        self.assertTrue(bspfile.water_texture("!water1") and bspfile.water_texture("*04water") and not bspfile.water_texture("!lava"))
        es = bspfile.entity_shown
        self.assertTrue(es({"classname": "func_wall"}) and es({"classname": "func_door"}) and es({"classname": "func_illusionary", "rendermode": "4", "renderamt": "255"}))
        self.assertFalse(es({"classname": "trigger_hurt"}) or es({"classname": "func_ladder"}) or es({"classname": "func_wall", "rendermode": "2", "renderamt": "0"}))
        self.assertFalse(es({"classname": "func_illusionary", "rendermode": "2"}))   # no amount: 0, unseen
        self.assertTrue(bspfile.liquid_entity({"classname": "func_illusionary", "skin": "-3"}))


class Interiors(unittest.TestCase):
    """A building on open ground: an upper floor (192) reached by 45-degree stairs, a roof (400) nobody reaches."""

    def setUp(self):
        def quad(x0, y0, x1, y1, z, tex):
            return {"pts": np.array([[x0, y0, z], [x1, y0, z], [x1, y1, z], [x0, y1, z]], float), "n": np.array([0, 0, 1.0]), "d": float(z),
                    "tex": tex, "kind": "solid", "s": np.array([1.0, 0, 0, 0]), "t": np.array([0, -1.0, 0, 0]), "light": None}
        self.surf = [quad(0, 0, 1024, 1024, 0, "ground"), quad(256, 256, 768, 768, 192, "upper"), quad(200, 200, 824, 824, 400, "roof")]
        solids = [(256, 256, 176, 768, 768, 192), (200, 200, 384, 824, 824, 400), (0, 0, -64, 1024, 1024, 0)]
        for k in range(12):
            self.surf.append(quad(768 + k * 16, 400, 784 + k * 16, 600, 176 - k * 16, "step"))
            solids.append((768 + k * 16, 400, -64, 784 + k * 16, 600, 176 - k * 16))
        S = np.array(solids, float)

        def hull(x, y, z):
            x, y, z = (np.asarray(v, float)[:, None] for v in (x, y, z))
            inside = ((x > S[:, 0] - 16) & (x < S[:, 3] + 16) & (y > S[:, 1] - 16) & (y < S[:, 4] + 16) & (z > S[:, 2] - 36) & (z < S[:, 5] + 36)).any(axis=1)
            return np.where(inside, -2, -1)
        self.hull = hull

    def at(self, cut, x, y):
        return cut["cut"][int((y - cut["y0"]) // cut["cell"]) * cut["gw"] + int((x - cut["x0"]) // cut["cell"])]

    def test_storeys_and_cutaway(self):
        R = raster.reach_floors(self.surf, self.hull, [{"classname": "info_player_deathmatch", "origin": "100 100 36"}], [0, 0, 1024, 1024])
        self.assertIsNotNone(R)
        S = raster.Storeys(R)
        self.assertEqual(S.levels, 2)
        self.assertGreater(S.stacked, 100)
        self.assertEqual(self.at(S.cut(-1), 512, 512), 192)        # the cutaway: the upper floor, not the roof
        self.assertEqual(self.at(S.cut(0), 512, 512), 0)           # storey 0: the ground floor under it
        self.assertEqual(self.at(S.cut(-1), 100, 900), 0)          # open ground
        # a roof players walk on (a spawn point up there) gives way to the rooms under it; storey 2 is the roof itself
        S2 = raster.Storeys(raster.reach_floors(self.surf, self.hull, [{"classname": "info_player_deathmatch", "origin": "100 100 36"},
                                                                      {"classname": "info_player_deathmatch", "origin": "512 512 436"}], [0, 0, 1024, 1024]))
        self.assertEqual(S2.levels, 3)
        self.assertEqual(self.at(S2.cut(-1), 512, 512), 192)
        self.assertEqual(self.at(S2.cut(2), 512, 512), 400)
        # drawn: the cutaway shows the upper floor's colour under the roof, storey 0 the ground's, the roofs view the roof's
        tex = {"ground": {"avg": np.array([200, 40, 40.0]), "mips": None, "alpha": False}, "upper": {"avg": np.array([40, 200, 40.0]), "mips": None, "alpha": False},
               "roof": {"avg": np.array([40, 40, 220.0]), "mips": None, "alpha": False}, "step": {"avg": np.array([128, 128, 128.0]), "mips": None, "alpha": False}}
        view = {"cx": 512, "cy": 512, "edge": 600}
        px = lambda cut, x, y: pixel(raster.render(self.surf, tex, None, view, size=64, shadows=False, cut=cut)["rgb"], *overview.overview_uv(x, y, view))
        green = lambda c: c[1] > c[0] * 1.5 and c[1] > c[2] * 1.3
        blue = lambda c: c[2] > c[0] * 1.5 and c[2] > c[1] * 1.5
        self.assertTrue(green(px(S.cut(-1), 512, 512)), "cutaway: the upper floor")
        self.assertTrue(reddish(px(S.cut(0), 512, 512)), "storey 0: the ground floor")
        self.assertTrue(blue(px(None, 512, 512)), "roofs: the roof")
        self.assertTrue(reddish(px(S.cut(-1), 100, 900)), "open ground is the same")


def stacked():
    """A small city over another: a street (0) with a hill at its east end (up to 480, in one piece with it), a cellar (-400) under its
    middle reached by a ramp in the west, a tower room (600) over it reached by a ladder alone, and a far platform (2000) by a teleport."""
    solids, surf = [], []

    def slab(x0, y0, x1, y1, top, tex, thick=16):
        surf.append({"pts": np.array([[x0, y0, top], [x1, y0, top], [x1, y1, top], [x0, y1, top]], float), "n": np.array([0, 0, 1.0]),
                     "d": float(top), "tex": tex, "kind": "solid", "s": np.array([1.0, 0, 0, 0]), "t": np.array([0, -1.0, 0, 0]), "light": None})
        solids.append((x0, y0, top - thick, x1, y1, top))
    slab(256, 0, 2048, 1024, 0, "street")
    for k in range(30):                                                     # the hill: 30 steps of 16, wide as the street
        slab(2048 + k * 32, 0, 2080 + k * 32, 1024, 16 + k * 16, "street")
    slab(512, 256, 1536, 768, -400, "cellar")
    for k in range(25):                                                     # the ramp down, narrow, west of the street
        slab(-544 + k * 32, 0, -512 + k * 32, 128, -k * 16, "ramp")
    slab(-576, 0, -544, 1024, 0, "street")                                  # from the street's west side round to the ramp's top
    slab(-576, 896, 256, 1024, 0, "street")
    slab(256, 0, 288, 512, -400, "ramp")
    slab(256, 384, 544, 512, -400, "ramp")
    slab(768, 256, 1280, 768, 600, "tower")
    slab(4000, 0, 4400, 400, 2000, "far")
    S = np.array(solids, float)

    def hull(x, y, z):
        out = np.full(len(np.asarray(x)), -1)
        for i in range(0, len(out), 20000):
            a, b, c = (np.asarray(v, float)[i:i + 20000, None] for v in (x, y, z))
            ins = ((a > S[:, 0] - 16) & (a < S[:, 3] + 16) & (b > S[:, 1] - 16) & (b < S[:, 4] + 16) & (c > S[:, 2] - 36) & (c < S[:, 5] + 36)).any(axis=1)
            out[i:i + 20000] = np.where(ins, -2, -1)
        return out
    ents = [{"classname": "worldspawn", "message": "Two cities"}, {"classname": "info_player_deathmatch", "origin": "600 900 36"},
            {"classname": "func_ladder", "model": "*1"}, {"classname": "trigger_teleport", "model": "*2", "target": "far"},
            {"classname": "info_teleport_destination", "targetname": "far", "origin": "4200 200 2036"}]
    boxes = {2: ([1290, 400, 0], [1300, 440, 600]), 3: ([1800, 100, 0], [1864, 164, 96])}
    return {"surfaces": surf, "hull": hull, "entities": ents, "boxes": boxes, "embedded": {}, "wads": "", "light": np.zeros(0, np.uint8)}


class Floors(unittest.TestCase):
    """Levels: what lies over what is apart, what one walks over in one piece is not torn (core/levels.py)."""
    BOX = [-576, 0, 4400, 1024]

    @classmethod
    def setUpClass(cls):
        cls.src = stacked()
        cls.L = levels.find(cls.src, cls.BOX, QUIET)

    def test_levels(self):
        L = self.L
        street = L.at(600, 900, 0)
        self.assertEqual(L.at(1000, 100, 0), street)
        self.assertEqual(L.at(2048 + 29 * 32 + 8, 500, 480), street, "the hill belongs to its street")
        cellar, tower, far = L.at(1000, 500, -400), L.at(1000, 500, 600), L.at(4200, 200, 2000)
        self.assertEqual(sorted({cellar, street, tower, far}), [cellar, street, tower, far], "the lowest is 0")
        self.assertEqual(L.count, 4)
        self.assertEqual(L.at(1000, 500, 30), street, "a jump is still the street")
        self.assertEqual(L.at(1000, 500, 300), street, "falling past the tower")
        self.assertEqual(L.at(-100, 500, 0), -1, "nobody stands there")
        key = L.level * L.NC + L.cell
        self.assertEqual(len(np.unique(key)), len(key), "one floor a cell and level")

    def test_unreached_without_the_ladder(self):
        src = {**self.src, "boxes": {}}
        L = levels.find(src, self.BOX, QUIET)
        self.assertNotIn(600, L.lo.round().tolist())
        self.assertIn(600, self.L.lo.round().tolist())

    def test_file(self):
        view = {"cx": 1912, "cy": 512, "edge": 2700}
        buf = levels.encode(self.L, view)
        D = levels.decode(buf)
        self.assertEqual((D["levels"], D["grid"]), (4, levels.GRID))
        for x, y, z in ((600, 900, 0), (1000, 500, -400), (1000, 500, 0), (1000, 500, 600), (4200, 200, 2000), (2900, 500, 416)):
            self.assertEqual(levels.level_at(D, view, x, y, z), self.L.at(x, y, z), (x, y, z))
        self.assertEqual(levels.level_at(D, view, 1912, -2000, 0), -1)
        with self.assertRaises(ValueError):
            levels.decode(buf[:-1])

    def test_pictures(self):
        names = {"street": (200, 40, 40), "cellar": (40, 60, 220), "ramp": (128, 128, 128), "tower": (40, 200, 40), "far": (128, 128, 128)}
        tex = {n: {"avg": np.array(c, float), "mips": None, "alpha": False} for n, c in names.items()}
        view = {"cx": 1912, "cy": 512, "edge": 2700}

        def draw(k):
            cut = self.L.cut(k)
            pic = raster.render(self.src["surfaces"], tex, None, view, size=128, shadows=False, cut=cut)
            return lambda x, y: pixel(overview.level_picture(pic, cut, view), *overview.overview_uv(x, y, view))
        L = self.L
        cellar, street, tower = draw(L.at(1000, 500, -400)), draw(L.at(600, 900, 0)), draw(L.at(1000, 500, 600))
        self.assertTrue(bluish(cellar(1000, 500)), "under the street: the cellar, not the street over it")
        self.assertTrue(reddish(street(1000, 500)), "the street, neither the tower nor the cellar")
        c = tower(1000, 500)
        self.assertTrue(c[1] > c[0] * 1.4 and c[1] > c[2] * 1.4, "the tower's room")
        self.assertLess(tower(1700, 500).sum(), street(1700, 500).sum() * 0.6, "the street beside the tower is dim")
        self.assertLess(np.abs(draw(L.at(4200, 200, 2000))(1700, 500) - raster.DARK).max(), 12, "2000 under it: not seen")


class Words(unittest.TestCase):
    def test_describe(self):
        was = bspfile.read_map_file
        bspfile.read_map_file = lambda path, log=print: stacked()
        try:
            with tempfile.TemporaryDirectory() as td:
                ini = Path(td) / "npcs.ini"
                ini.write_text('type shop\nname Cellar Bar\norigin 1000 500 -364\n[END]\n[Gate]\nname = The Gate\norigin = 600 900 36\n'
                               'post 1000 500 636 90 side neutral name "Tower Guard"\n"Downtown"\n{\n"boundaries1" "-9000 -9000 -100"\n"boundaries2" "9000 9000 500"\n}\n')
                f = describe.facts(Path(td) / "two.bsp", [ini])
        finally:
            bspfile.read_map_file = was
        self.assertEqual((f["title"], len(f["levels"])), ("Two cities", 4))
        at = {p["name"]: p["level"] for p in f["places"]}
        self.assertEqual((at["Cellar Bar"], at["The Gate"], at["Tower Guard"]), (0, 1, 2))
        self.assertEqual(f["zones"][0]["levels"], [1])
        kinds = {(w["kind"], w["from"], w["to"]) for w in f["ways"]}
        self.assertIn(("walk", 0, 1), kinds)
        self.assertIn(("ladder", 1, 2), kinds)
        self.assertIn(("teleport", 1, 3), kinds)
        self.assertTrue(any(v["level"] == 1 and v["over"] == 0 and v["gap"] == 400 for v in f["over"]))
        spot = describe.at(f, 1000, 500, -364)
        self.assertEqual((spot["level"], [v["z"] for v in spot["floors"]], spot["near"][0]["name"]), (0, [600, 0, -400], "Cellar Bar"))
        self.assertIn("LEVELS", describe.text(f))


class Selftest(unittest.TestCase):
    def test_selftest(self):
        from core.selftest import run
        self.assertTrue(run(QUIET))


if __name__ == "__main__":
    unittest.main(verbosity=1)
