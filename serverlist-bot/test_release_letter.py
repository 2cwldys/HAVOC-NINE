"""python -m unittest test_release_letter -- the letter of a patch (1.75b) in what the bot names and announces."""
import tempfile
import types
import unittest
from pathlib import Path

import h9_serverlist as bot


class ReleaseLetter(unittest.TestCase):
    def served(self, build, release=None):
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / ".build").write_text(build + "\n", encoding="ascii")
            if release is not None:
                (Path(folder) / "release.json").write_text(release, encoding="ascii")
            return bot.served_build(types.SimpleNamespace(build_file=str(Path(folder) / ".build")))

    def test_the_letter_comes_from_release_json(self):
        self.assertEqual(self.served("1.75", '{"build":"1.75","patch":"b"}\n'), "1.75b")

    def test_no_letter_is_the_plain_build(self):
        for release in (None, "", "{", "[]", '{"build":"1.75"}', '{"build":"1.75","patch":null}', '{"build":"1.75","patch":"bb"}',
                        '{"build":"1.75","patch":"B"}', '{"build":"1.75","patch":7}'):
            self.assertEqual(self.served("1.75", release), "1.75", release)

    def test_another_builds_letter_does_not_count(self):
        self.assertEqual(self.served("1.76", '{"build":"1.75","patch":"b"}'), "1.76")

    def test_what_is_no_build_stays_refused(self):
        self.assertIsNone(self.served("@everyone", '{"build":"@everyone","patch":"b"}'))

    def test_what_is_announced(self):
        self.assertFalse(bot.already_told("1.75b", "1.75"), "the first patch with a letter")
        self.assertFalse(bot.already_told("1.75c", "1.75b"), "the next one")
        self.assertFalse(bot.already_told("1.76", "1.75c"), "a new build")
        self.assertTrue(bot.already_told("1.75b", "1.75b"), "not twice")
        self.assertTrue(bot.already_told("1.75", "1.75b"), "the plain build is not posted again after its patch")


if __name__ == "__main__":
    unittest.main()
