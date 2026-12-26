#!/usr/bin/env python3
"""test_check.py -- the check of new models (check.py) and what update.py does with one that fails.

    python tools/goldmine/test_check.py

The models are made here, a small one with a bone, an animation and a triangle, so nothing has to be downloaded. ClamAV is a stand-in.
"""
import json, os, stat, struct, subprocess, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import check

BONE, SEQ, PART, SHAPE, MESH = 244, 356, 532, 608, 720
TEXTURE = 740


def model(**to):
    """The bytes of a good model. to: header fields and places to write other numbers at, as at_<offset>=<int>."""
    b = bytearray(TEXTURE + 80)
    def put(at, form, *v): struct.pack_into("<" + form, b, at, *v)
    def more(data):
        while len(b) % 4: b.append(0)
        at = len(b); b.extend(data); return at
    skin = more(struct.pack("<h", 0)); pixels = more(bytes(4 * 4 + 768)); info = more(bytes(3)); points = more(struct.pack("<9f", *range(9))); norms = more(struct.pack("<9f", *range(9)))
    tris = more(struct.pack("<h12hh", 3, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 0)); anim = more(struct.pack("<6H", 12, 0, 0, 0, 0, 0) + bytes([1, 5]) + struct.pack("<h", 7) + bytes(4))
    group = more(bytes(104))
    put(0, "4si64s", b"IDST", 10, b"test.mdl"); put(136, "26i", 0, 1, BONE, 0, 0, 0, 0, 1, SEQ, 1, group, 1, TEXTURE, pixels, 1, 1, skin, 1, PART, 0, 0, 0, 0, 0, 0, 0)
    put(BONE, "32s8i", b"root", -1, 0, *[-1] * 6)
    put(SEQ, "32sf10i", b"idle", 30.0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0); put(SEQ + 120, "2i", 1, anim)
    put(PART, "64s3i", b"body", 1, 1, SHAPE)
    put(SHAPE, "64sif10i", b"shape", 0, 1.0, 1, MESH, 3, info, points, 3, info, norms, 0, 0); put(MESH, "5i", 1, tris, 0, 3, 0)
    put(TEXTURE, "64s4i", b"skin.bmp", 0, 4, 4, pixels)
    put(72, "i", len(b))
    for k, v in to.items():
        put(int(k[3:]), "i", v)
    return bytes(b)


class Structure(unittest.TestCase):
    def test_a_good_model_passes(self):
        self.assertEqual(check.problem(model()), "")

    def test_other_files_are_refused(self):
        for data, why in ((b"", "too short"), (b"MZ" + bytes(500), "not a model"), (b"IDSQ" + model()[4:], "not a model"), (model()[:-1], "its length is")):
            self.assertIn(why, check.problem(data))

    def test_numbers_that_lead_out_of_the_file(self):
        far = 0x7FFFFFF0
        for at, why in ((140, "bones"), (164, "animations"), (172, "sequence groups"), (180, "textures"), (204, "body parts"), (SHAPE + 72, "meshes"), (SHAPE + 80, "points")):
            for n in (far, -1):
                self.assertIn(why, check.problem(model(**{"at_%d" % at: n})), (at, n))
        for at in (144, 168, 184, 200, 208, PART + 72, SHAPE + 76, SHAPE + 84, SHAPE + 88, MESH + 4, TEXTURE + 76, SEQ + 124):
            for n in (far, -8, 0):
                self.assertTrue(check.problem(model(**{"at_%d" % at: n})), (at, n))

    def test_things_that_do_not_exist(self):
        b = bytearray(model()); struct.pack_into("<i", b, BONE + 32, 0)
        self.assertIn("does not come before", check.problem(bytes(b)))
        self.assertIn("skin 9", check.problem(model(**{"at_%d" % (MESH + 8): 9})))
        tris = struct.unpack_from("<i", model(), MESH + 4)[0]
        b = bytearray(model()); struct.pack_into("<h", b, tris + 2, 3)
        self.assertIn("corner that does not exist", check.problem(bytes(b)))
        self.assertIn("is empty", check.problem(model(**{"at_%d" % (PART + 68): 0})))      # the game divides by it

    def test_an_animation_that_never_ends(self):
        anim = struct.unpack_from("<i", model(), SEQ + 124)[0]
        b = bytearray(model()); b[anim + 12:anim + 14] = bytes(2)
        self.assertIn("a run of no frames", check.problem(bytes(b)))

    def test_textures_in_another_file(self):
        none = model(at_180=0)
        self.assertIn("missing", check.problem(none))
        self.assertEqual(check.problem(none, model()), "")
        self.assertTrue(check.problem(none, model()[:300]))


class Scanner(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory(); self.addCleanup(t.cleanup); self.dir = t.name
        self.good, self.bad = os.path.join(self.dir, "a b.mdl"), os.path.join(self.dir, "bad.mdl")
        for p in (self.good, self.bad):
            with open(p, "wb") as f: f.write(b"x")

    def scanner(self, body):
        """A program that answers as clamscan does: files with "bad" in their name are found."""
        code = "import sys\nfiles = open([x for x in sys.argv if x.startswith('--file-list=')][0][12:], encoding='utf-8').read().splitlines()\n" + body
        real = check.subprocess.run
        self.addCleanup(setattr, check.subprocess, "run", real)
        check.subprocess.run = lambda args, **k: real([sys.executable, "-c", code] + args[1:], **k)

    def test_found_and_not_found(self):
        self.scanner("hit = [f for f in files if 'bad' in f]\nfor f in hit: print(f + ': Test.Name FOUND')\nsys.exit(1 if hit else 0)")
        self.assertEqual(check.infected([self.good, self.bad]), {self.bad: "Test.Name"})
        self.assertEqual(check.infected([self.good]), {})

    def test_a_scan_that_failed_stops_everything(self):
        self.scanner("print('no database', file=sys.stderr); sys.exit(2)")
        with self.assertRaisesRegex(SystemExit, "no database"): check.infected([self.good])

    def test_an_answer_that_is_not_understood_stops_everything(self):
        self.scanner("print('something else'); sys.exit(1)")
        with self.assertRaisesRegex(SystemExit, "not understood"): check.infected([self.good])


class Update(unittest.TestCase):
    """update.py on an archive with a good model and a broken one, both with a picture already on the branch, so that nothing is drawn."""

    def test_a_model_that_fails_is_left_out(self):
        with tempfile.TemporaryDirectory() as d:
            git = lambda *a, feed=None: subprocess.run(["git", "-C", d, "-c", "user.name=t", "-c", "user.email=t@example.com", "-c", "core.autocrlf=false", *a], input=feed, capture_output=True, check=True).stdout.decode().strip()
            git("init", "-q", "-b", "main")
            for name, data in (("Zz Good Test", model()), ("Zz Bad Test", model(at_140=5000))):
                os.makedirs(os.path.join(d, "models", "player", name))
                with open(os.path.join(d, "models", "player", name, name + ".mdl"), "wb") as f: f.write(data)
            git("add", "."); git("commit", "-q", "-m", "models")
            pics = ""
            for line in git("ls-tree", "-r", "HEAD").splitlines():
                blob = git("hash-object", "-w", "--stdin", feed=b"picture")
                pics += "".join("100644 blob %s\t%s\n" % (blob, line.split()[2][:12] + end) for end in ("_s.webp", ".webp"))
            tree = git("mktree", feed=("040000 tree %s\tpics\n" % git("mktree", feed=pics.encode())).encode())
            git("update-ref", "refs/heads/goldmine-store", git("commit-tree", git("mktree", feed=("040000 tree %s\tnew\n" % tree).encode()), "-m", "x"))
            r = subprocess.run([sys.executable, os.path.join(HERE, "update.py"), "--repo", d], capture_output=True, text=True, env={**os.environ, "GITHUB_ACTIONS": "true"})
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn("::warning::models/player/Zz Bad Test/Zz Bad Test.mdl is left out: bones", r.stdout)
            rows = json.loads(git("show", "goldmine-store:new/new.json"))["models"]
            self.assertEqual([m[0] for m in rows], ["Zz Good Test"])
            self.assertEqual(git("ls-tree", "--name-only", "goldmine-store:blobs").splitlines(), [rows[0][6][0][2]])


if __name__ == "__main__":
    unittest.main(verbosity=1)
