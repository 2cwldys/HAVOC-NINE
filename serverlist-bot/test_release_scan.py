"""python -m unittest test_release_scan -- the ClamAV badge in the release announcement."""
import asyncio
import json
import tempfile
import time
import types
import unittest
import urllib.parse
from pathlib import Path
from unittest import mock

import h9_serverlist as bot

try:
    import discord
except ImportError:
    discord = None

REPO = "owner/game"
SHA = "a" * 40
PAGE = "https://github.com/owner/game/actions/runs/1"


def run(number=1, event="push", conclusion="success", status="completed", sha=SHA, repo=REPO):
    return {"id": number, "event": event, "status": status, "conclusion": conclusion, "head_sha": sha, "head_repository": {"full_name": repo}}


class ScanOf(unittest.TestCase):
    def of(self, *runs):
        found = bot.scan_of({"workflow_runs": list(runs)}, REPO, SHA)
        return found and found[0]

    def test_done(self):
        self.assertEqual(self.of(run()), "passed")
        self.assertEqual(self.of(run(event="pull_request")), "passed")
        for bad in ("failure", "timed_out", "startup_failure", None):
            self.assertEqual(self.of(run(conclusion=bad)), "failed", bad)

    def test_nothing_to_say_yet(self):
        self.assertIsNone(self.of())
        self.assertIsNone(bot.scan_of({}, REPO, SHA))
        for status in ("queued", "in_progress"):
            self.assertIsNone(self.of(run(status=status, conclusion=None)), status)
        self.assertIsNone(self.of(run(1), run(2, status="in_progress", conclusion=None)), "started again")

    def test_only_this_commit_in_this_repository(self):
        self.assertIsNone(self.of(run(sha="b" * 40), run(repo="somebody/game"), run(event="workflow_dispatch"), run(conclusion="cancelled")))

    def test_the_newest_counts_and_a_failure_outweighs(self):
        self.assertEqual(self.of(run(2), run(1, conclusion="failure")), "passed")
        self.assertEqual(self.of(run(1), run(2, conclusion="failure")), "failed")
        self.assertEqual(self.of(run(3), run(2, event="pull_request", conclusion="failure")), "failed")


    def test_the_page_is_the_run_that_decides(self):
        def page(*runs):
            return bot.scan_of({"workflow_runs": list(runs)}, REPO, SHA)[1]
        there = "https://github.com/owner/game/actions/runs/"
        self.assertEqual(page(run(5)), there + "5")
        self.assertEqual(page(run(5), run(8, event="pull_request")), there + "8")
        self.assertEqual(page(run(9), run(8, event="pull_request", conclusion="failure")), there + "8")


class Commit(unittest.TestCase):
    def test_the_commit_of_this_build_only(self):
        with tempfile.TemporaryDirectory() as folder:
            build_file = str(Path(folder) / ".build")
            self.assertIsNone(bot.build_commit(build_file, "1.75b"))
            for text, wanted in ((f"1.75b {SHA}\n", SHA), (f"1.75a {SHA}\n", None), (f"1.75 {SHA}\n", None), (SHA, None), ("1.75b main", None), ("", None)):
                (Path(folder) / ".commit").write_text(text, encoding="ascii")
                self.assertEqual(bot.build_commit(build_file, "1.75b"), wanted, text)


class Badge(unittest.TestCase):
    def test_address(self):
        for result, look in (("passed", "ClamAV-passed-brightgreen.png"), ("failed", "ClamAV-failed-red.png")):
            url = urllib.parse.urlsplit(bot.scan_badge(result))
            self.assertEqual((url.scheme, url.netloc, url.path), ("https", "raster.shields.io", "/badge/" + look))
            self.assertLess(len(bot.scan_badge(result)), 2048, "Discord's limit")
            self.assertTrue(urllib.parse.parse_qs(url.query)["logo"][0].startswith("data:image/svg+xml;base64,"))


@unittest.skipUnless(discord, "discord.py is not installed")
class Post(unittest.TestCase):
    """From the announcement to the badge, with Discord and GitHub played by the test."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.dir = Path(folder.name)
        (self.dir / ".commit").write_text(f"1.76 {SHA}\n", encoding="ascii")
        self.settings = types.SimpleNamespace(build_file=str(self.dir / ".build"), release_channel="7", release_role="", release_image="",
                                              scan_repo=REPO, guild_id="", role_id="", gamedir="ts", public_url="")
        self.sent, self.edits, self.gone, self.answers, self.asked = [], [], False, [], []
        for name, value in (("ANNOUNCED", self.dir / "announced_build"), ("SCAN", self.dir / "announced_scan.json"), ("log", lambda text: None),
                            ("notes_link", self.notes), ("scan_result", self.github)):
            patch = mock.patch.object(bot, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    async def notes(self, build):
        return True, "https://havoc9.org/patchnotes/#" + build

    async def github(self, repo, commit):
        self.asked.append((repo, commit))
        answer = self.answers.pop(0)
        return answer and (answer, PAGE)

    def client(self):
        test = self

        class Message:
            async def edit(self, embed):
                if test.gone:
                    raise discord.NotFound(types.SimpleNamespace(status=404, reason="Not Found"), "Unknown Message")
                test.edits.append(embed)

        class Channel:
            id = 7

            async def send(self, content, embed, allowed_mentions):
                test.sent.append(embed)
                return types.SimpleNamespace(id=99)

            def get_partial_message(self, number):
                test.assertEqual(number, 99)
                return Message()

        client = bot.make_bot(types.SimpleNamespace(), self.settings)
        client.announced = "1.75e"
        client.get_channel = lambda number: Channel()
        return client

    def go(self, answers, restart=False):
        self.answers = list(answers)

        async def play():
            client = self.client()
            await client.note_build("1.76")
            for _ in answers:
                if restart:
                    client = self.client()
                client.scan_looked = None
                await client.note_scan()
        asyncio.run(play())

    def test_passed(self):
        self.go([None, "passed"])
        self.assertIsNone(self.sent[0].image.url, "nothing is claimed before the scan is done")
        self.assertEqual(len(self.sent), 1, "no second post")
        self.assertEqual([e.image.url for e in self.edits], [bot.scan_badge("passed")])
        self.assertEqual(self.sent[0].description, "A new version is available.\n[Read the patch notes](https://havoc9.org/patchnotes/#1.76)")
        self.assertEqual(self.edits[0].description, self.sent[0].description + "\n[See the malware scan](" + PAGE + ")")
        for part in ("title", "url", "timestamp", "colour"):
            self.assertEqual(getattr(self.edits[0], part), getattr(self.sent[0], part), part)
        self.assertEqual(self.asked, [(REPO, SHA)] * 2)
        self.assertFalse(bot.SCAN.exists(), "done")

    def test_a_restart_in_between(self):
        self.go([None, "passed"], restart=True)
        self.assertEqual(len(self.edits), 1)

    def test_failed_then_run_again(self):
        self.go(["failed", "failed", None, "passed"])
        self.assertEqual([e.image.url for e in self.edits], [bot.scan_badge("failed"), bot.scan_badge("passed")])

    def test_no_commit_no_badge(self):
        (self.dir / ".commit").unlink()
        self.go([])
        self.assertEqual((len(self.sent), bot.SCAN.exists()), (1, False))

    def test_switched_off(self):
        self.settings.scan_repo = ""
        self.go([])
        self.assertFalse(bot.SCAN.exists())

    def test_the_release_picture_keeps_its_place(self):
        self.settings.release_image = "https://example.com/a.png"
        self.go(["passed"])
        self.assertEqual((self.edits[0].image.url, self.edits[0].thumbnail.url), ("https://example.com/a.png", bot.scan_badge("passed")))

    def test_a_deleted_post_is_forgotten(self):
        self.gone = True
        self.go(["passed"])
        self.assertFalse(bot.SCAN.exists())

    def test_after_a_day_it_stops(self):
        self.go([])
        bot.write_scan(dict(bot.read_scan(), posted=int(time.time()) - 90000))
        asyncio.run(self.client().note_scan())
        self.assertEqual((self.asked, bot.SCAN.exists()), ([], False))

    def test_not_asked_at_every_look(self):
        self.go([])
        self.answers = [None]

        async def play():
            client = self.client()
            for _ in range(5):
                await client.note_scan()
        asyncio.run(play())
        self.assertEqual(len(self.asked), 1)

    def test_a_broken_file_is_no_post(self):
        for text in ("", "{", "[]", "null", json.dumps({"build": "1.76"})):
            bot.SCAN.write_text(text, encoding="ascii")
            self.assertIsNone(bot.read_scan(), text)


if __name__ == "__main__":
    unittest.main()
