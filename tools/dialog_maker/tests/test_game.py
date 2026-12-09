"""The dry run against the game's own code: the same commands on the built files in msscript's harness (node build.mjs harness) must print the same
rows. Skipped without a build/msharness.exe that has --talk. H9_MSSCRIPT names another msscript folder. ASCII only."""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)

from dm import build, names, play, story  # noqa: E402

NAMES = names.Names(script_names=True)
TOP = os.environ.get("H9_MSSCRIPT") or os.path.join(NAMES.root, "msscript")
EXE = os.path.join(TOP, "build", "msharness.exe")
SAMPLE = story.Folder(os.path.join(HERE, "stories")).read("sample")

# every condition and effect there is, and nothing a player should see
WORDS = {
    "story": "words", "title": "Words",
    "npcs": {
        "ann": {
            "name": "Ann O'Dell", "model": "player/prole_fem/prole_fem.mdl", "at": [{"map": "h9_tsrp_hive", "x": 0, "y": 0, "z": 0}],
            "start": [{"when": ["note met", "not quest a done"], "line": "again"}, {"when": ["quest a done"], "line": "after"}, {"line": "first"}],
            "lines": {
                "first": {"say": "It's the first time, isn't it? (Yes; it is.)", "answers": [{"say": "Yes, it's that!", "do": ["note met"], "to": "again"}]},
                "again": {"say": "What do you have?", "answers": [
                    {"say": "Ten credits", "when": ["credits >= 10"], "do": ["take credits 10", "give item health_apple 2"], "to": "again"},
                    {"say": "Ninety credits", "do": ["take credits 90", "give xp smallarms 5"], "refused": "poor", "to": "again"},
                    {"say": "Two apples", "when": ["item health_apple >= 2"], "do": ["take item health_apple 2", "give credits 7"], "to": "again"},
                    {"say": "A skill", "when": ["skill smallarms >= 3", "not skill best >= 9"], "to": "end"},
                    {"say": "The right place", "when": ["map h9_tsrp_*"], "to": "end"},
                    {"say": "A job", "when": ['job "Cadet"', 'not team "Insurrection"', 'not faction "Us"'], "to": "end"},
                    {"say": "Quest", "when": ["quest a can start", "not quest b running"], "do": ["quest a start", "quest b start"], "to": "again"},
                    {"say": "Done with it", "when": ["quest a at one"], "do": ["quest a finish", "quest b fail", "forget note met"], "to": "after"},
                    {"say": "Forget me", "when": ["not quest a running"], "do": ["forget note met"], "to": "first"}]},
                "poor": {"say": "Not enough. " + "A long line has to come out whole, however many words it has in it. " * 4 + "So.", "answers": [{"say": "Back", "to": "again"}]},
                "after": {"say": "That was that.", "answers": [{"say": "B again", "when": ["quest b failed"], "do": ["quest b start"], "to": "after"}, {"say": "Bye", "to": "end"}]}}}},
    "places": {}, "stores": {},
    "quests": {"a": {"title": "A", "repeat": "always", "steps": [{"id": "one", "kind": "kill", "monster": "race:vermin", "count": 5, "text": "Kill vermin"},
                                                                 {"id": "two", "kind": "talk", "npc": "ann", "text": "Talk"}], "reward": ["item arp:Waste_Oil 1", "credits 3"]},
               "b": {"title": "B", "steps": [{"id": "x", "kind": "kill", "monster": "monsters/giant*", "count": 2, "text": "Kill rats"}], "reward": []}}}


LONG = "A long line stands in the event log in several rows, each of them broken at a space and none of them too long for it. " * 3 + "That is all."
FETCH = {
    "story": "fetch", "title": "Fetch",
    "npcs": {"bo": {"name": "Bo", "model": "player/prole_fem/prole_fem.mdl", "at": [{"map": "h9_tsrp_hive", "x": 0, "y": 0, "z": 0}],
                    "start": [{"when": ["quest picks ready"], "line": "picks"}, {"when": ["quest oil ready"], "line": "oil"}, {"line": "ask"}],
                    "lines": {"ask": {"say": LONG, "sound": "stories/fetch/ask.wav", "answers": [{"say": "Both", "when": ["quest picks can start"], "do": ["quest picks start", "quest oil start"], "to": "ask"},
                                                                                              {"say": "Bye", "to": "end"}]},
                              "picks": {"say": "Five tools?", "answers": [{"say": "Here", "do": ["quest picks advance"], "to": "end"}]},
                              "oil": {"say": "Five cans?", "answers": [{"say": "Here", "do": ["quest oil advance"], "to": "end"}]}}}},
    "places": {}, "stores": {},
    "quests": {"picks": {"title": "Picks", "steps": [{"id": "a", "kind": "bring", "npc": "bo", "item": "item_lockpick", "count": 5, "text": "Bring 5 tools"}], "reward": []},
               "oil": {"title": "Oil", "steps": [{"id": "a", "kind": "bring", "npc": "bo", "item": "arp:Waste_Oil", "count": 5, "text": "Bring 5 cans"}], "reward": []}}}


def can_talk():
    if not os.path.isfile(EXE):
        return False
    with open(EXE, "rb") as f:
        return b"--talk" in f.read()


@unittest.skipUnless(can_talk(), "no harness with --talk: " + EXE)
class Same(unittest.TestCase):
    def harness(self, s, commands):
        with tempfile.TemporaryDirectory() as top:
            files = os.path.join(top, "msscript")
            build.write(story.form(s), files)
            with open(os.path.join(files, "stories.txt"), "w") as f:
                f.write(s["story"] + "\n")
            with open(os.path.join(top, "commands.txt"), "w") as f:
                f.write("\n".join(commands) + "\n")
            p = subprocess.run([EXE, "--talk", os.path.join(top, "commands.txt"), files, "--dir", os.path.join(TOP, "scripts"), "--dir", os.path.join(TOP, "scripts-classic")],
                               cwd=top, capture_output=True, timeout=300, creationflags=0x08000000 if os.name == "nt" else 0)
            said = p.stdout.decode("latin-1").replace("\r\n", "\n").splitlines()
        return [r.rstrip() for r in said]

    def same(self, s, commands, keys=False):
        said = self.harness(s, [c.replace("answer ", "key ") if keys else c for c in commands])
        game = [r.rstrip() for r in said if r.startswith("TALK")]
        if keys:
            game = [r.replace("TALK > key ", "TALK > answer ") for r in game]
        mine = [r.rstrip() for r in play.run(s, commands, NAMES) if r.startswith("TALK")]
        self.maxDiff = None
        self.assertEqual(mine, game, "\n".join(said[-15:]))
        return said

    def test_sample(self):
        s = lambda n: "sample/" + n
        self.same(SAMPLE, ["map adv_test", "show", "use " + s("clerk"), "force 9", "answer 1", "stale 1", "answer 1", "answer 1", "show", "use " + s("crate"), "reach " + s("marker"),
                           "use " + s("crate"), "show", "use " + s("clerk"), "answer 1", "use " + s("clerk"), "answer 1", "leave", "give health_apple 2", "use " + s("clerk"), "walk",
                           "back", "use " + s("clerk"), "answer 1", "show", "answer 1", "answer 1", "kill monsters/giantrat 1", "show", "rejoin", "show", "kill monsters/zombie 1", "full",
                           "use " + s("clerk"), "answer 1", "show", "rejoin", "show", "roomy", "show", "use " + s("clerk"), "die", "use " + s("clerk"), "live", "use " + s("clerk"), "answer 1"])

    def test_keys(self):
        """The whole errand with the key command of the window, up to its reward."""
        clerk, crate = "use sample/clerk", "use sample/crate"
        said = self.same(SAMPLE, ["map h9_tsrp_hive", clerk, "answer 1", "answer 1", "answer 1", "reach sample/marker", crate, "give health_apple 2", clerk, "answer 1", "answer 1", "show"], True)
        said = [r.rstrip() for r in said]
        for row in ("TALK state sample.errand done, finished 1", "TALK credits 50", "TALK item health_apple 0"):
            self.assertIn(row, said)

    def test_key_out_of_reach(self):
        """The answer that begins the errand, pressed as the player is gone from there, or dead."""
        for how in ("far 1", "dead 1"):
            said = self.harness(SAMPLE, ["map h9_tsrp_hive", "use sample/clerk", "answer 1", how, "show"])
            at = said.index("TALK > " + how)
            self.assertEqual(said[at + 1:at + 4], ["TALK closed", "TALK > show", "TALK state sample.errand none, finished 0"])

    def test_words(self):
        ann = "use words/ann"
        self.same(WORDS, ["map h9_tsrp_hive", ann, "answer 1", "answer 1", "answer 1", "leave", "credits 25", ann, "answer 1", "show", "answer 2", "leave", "skill smallarms 4", ann, "leave",
                          "arp job Cadet", ann, "leave", "arp team Insurrection", ann, "leave", "map adv_test", ann, "leave", "show"])

    def test_two_quests(self):
        ann = "use words/ann"
        self.same(WORDS, [ann, "answer 1", "answer 2", "show", "kill monsters/giantrat 1", "show", "leave", ann, "answer 2", "show", "answer 1", "show", "kill monsters/giantrat 2", "show"])

    def test_split_stacks(self):
        """3 and 10 of an item, 5 wanted: 8 are left."""
        said = self.same(FETCH, ["use fetch/bo", "answer 1", "leave", "give item_lockpick 13", "split item_lockpick 10", "arp Waste_Oil 13", "show", "use fetch/bo", "answer 1", "show",
                                 "use fetch/bo", "answer 1", "show"])
        self.assertIn("STACKS 3 10", [r.rstrip() for r in said])
        self.assertEqual([r.rstrip() for r in said if r.startswith("TALK item item_lockpick")], ["TALK item item_lockpick %d" % n for n in (13, 8, 8)])
        self.assertIn("TALK state fetch.oil done, finished 1", [r.rstrip() for r in said])

    def test_event_log(self):
        said = [r.rstrip() for r in self.same(FETCH, ["use fetch/bo"])]
        log = [r[4:] for r in said if r.startswith("LOG ")]
        self.assertGreater(len(log), 1)
        self.assertTrue(all(len(r) <= 180 for r in log), log)
        self.assertEqual(" ".join(log), "Bo: " + LONG)
        self.assertIn("TALK   sound stories/fetch/ask.wav", said)


if __name__ == "__main__":
    unittest.main()
