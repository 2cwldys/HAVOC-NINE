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

from core import bspfile, overview, raster  # noqa: E402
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


class Selftest(unittest.TestCase):
    def test_selftest(self):
        from core.selftest import run
        self.assertTrue(run(QUIET))


if __name__ == "__main__":
    unittest.main(verbosity=1)
