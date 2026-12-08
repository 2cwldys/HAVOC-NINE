"""py -3 -m unittest discover -s tests      (from the dialog_maker folder). ASCII only."""
import copy
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest
import wave

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)

from dm import build, check, fit, names, ops, play, story  # noqa: E402

NAMES = names.Names()
SAMPLE = story.Folder(os.path.join(HERE, "stories")).read("sample")
SOURCES = os.environ.get("H9_MSSCRIPT") or os.path.join(NAMES.root, "msscript")


def source(*path):
    p = os.path.join(SOURCES, *path)
    if not os.path.isfile(p):
        raise unittest.SkipTest("no " + p)
    with open(p, "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


def read(path):
    with open(path) as f:
        return f.read()


class Story(unittest.TestCase):
    def test_round_trip(self):
        self.assertEqual(story.text(story.parse(story.text(SAMPLE))), story.text(SAMPLE))

    def test_form(self):
        for bad in ('{"story": "a", "story": "b", "title": "x"}', '{"story": "A b", "title": "x"}', '{"story": "a", "title": "x", "npc": {}}', "[]", "{",
                    '{"story": "a\\n", "title": "x"}', '{"story": "a", "title": "x", "quests": {"q": {"title": "t", "repeat": true}}}'):
            with self.assertRaises(story.StoryError, msg=bad):
                story.parse(bad)


class Check(unittest.TestCase):
    def wrong(self, change, text, level="error"):
        s = copy.deepcopy(SAMPLE)
        change(s)
        found = check.problems(story.form(s), NAMES)
        self.assertTrue(any(text in str(p) and p.level == level for p in found), "%r is not in:\n%s" % (text, "\n".join(map(str, found))))

    def lines(self, s):
        return s["npcs"]["clerk"]["lines"]

    def test_sample_is_sound(self):
        self.assertEqual([str(p) for p in check.problems(SAMPLE, NAMES)], [])

    def test_nobody_gets_there(self):
        self.wrong(lambda s: self.lines(s).update(lost={"say": "Hello.", "answers": []}), "line lost: nobody can get to it")
        self.wrong(lambda s: s["npcs"]["clerk"]["start"].insert(0, {"line": "hello"}), "what stands after it never comes")
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][0].update(when=["quest errand running"]), "can never be given")

    def test_leads_nowhere(self):
        self.wrong(lambda s: self.lines(s)["errand"]["answers"][1].pop("to"), "leads nowhere")
        self.wrong(lambda s: self.lines(s)["errand"]["answers"][1].update(to="gone"), "there is no such line")

    def test_quest_without_end(self):
        self.wrong(lambda s: self.lines(s)["errand_ready"]["answers"].pop(0) and self.lines(s).pop("thanks"), "quest errand: cannot be finished: step lunch")
        self.wrong(lambda s: self.lines(s)["hunt_ready"]["answers"][0].update(do=[]), "quest hunt: cannot be finished: step back")
        self.wrong(lambda s: s["places"]["marker"].update(at=[]), "quest errand: cannot be finished: step walk")
        self.wrong(lambda s: s["quests"].update(idle={"title": "Idle", "steps": [{"id": "a", "kind": "kill", "monster": "any", "text": "Kill"}]}), "quest idle: nothing starts it")

    def test_left_behind(self):
        """A note made once closes the only way on for who comes too late."""
        def change(s):
            self.lines(s)["hunt_ready"]["answers"][0]["when"] = ["not note late"]
            self.lines(s)["hunt_ready"]["answers"].append({"say": "Keep it.", "do": ["note late"], "to": "end"})
        self.wrong(change, "can be left at step back with no way on")

    def test_unknown_names(self):
        self.wrong(lambda s: s["quests"]["errand"]["steps"][2].update(item="health_aple"), "there is no item")
        self.wrong(lambda s: s["quests"]["hunt"]["steps"][0].update(monster="monsters/unicorn"), "there is no monster")
        self.wrong(lambda s: s["npcs"]["clerk"]["at"][0].update(map="no_such_map"), "there is no map")
        self.wrong(lambda s: s["npcs"]["clerk"].update(model="player/nobody/nobody.mdl"), "there is no model")
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][0].update(when=['job "Lord Of All"']), "there is no job")
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][0].update(when=['team "Martians"']), "there is no team")
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][0].update(when=['faction "Ours"']), "cannot be checked", "warning")
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][0].update(when=["item arp:Moon_Rock"]), "has no item")

    def test_text(self):
        hello = lambda s, t: self.lines(s)["hello"].update(say=t)
        self.wrong(lambda s: hello(s, "Caf" + chr(0xE9)), "U+00E9")
        self.wrong(lambda s: hello(s, 'He said "no"'), 'no " in a text')
        self.wrong(lambda s: hello(s, "a\nb"), "U+000A")
        self.wrong(lambda s: hello(s, "see http://x"), "no // in a text")
        self.wrong(lambda s: hello(s, "$get(x)"), "read this text as a command")
        self.wrong(lambda s: hello(s, "word " * 100 + "end"), "480 at most")
        self.wrong(lambda s: hello(s, "WWWWWWWWW " * 45 + "end"), "does not fit the window")
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][2].update(say="W" * 60), "wider than the window")

    def test_nothing_slips_into_a_script(self):
        """Every text that goes into a script as it stands is refused when it is more than a name."""
        more = "x\n}\n{ game_spawn\n\tservercmd quit"
        for change in (lambda s: s["npcs"]["clerk"].update(idle=more), lambda s: s["npcs"]["clerk"].update(model=more + ".mdl"), lambda s: s["npcs"]["clerk"].update(name=more),
                       lambda s: s["npcs"]["clerk"].update(voice=more), lambda s: s["npcs"]["clerk"].update(include=[more]), lambda s: s["npcs"]["clerk"]["at"][0].update(map=more),
                       lambda s: s["stores"]["lunchbox"].update(items=["'%s' 1" % more]), lambda s: s["quests"]["errand"]["steps"][2].update(item=more),
                       lambda s: s["quests"]["hunt"]["steps"][0].update(monster=more + "*"), lambda s: s["quests"]["errand"].update(reward=["item '%s' 1" % more]),
                       lambda s: self.lines(s)["hello"]["answers"][0].update(when=["map '%s*'" % more]), lambda s: self.lines(s)["hello"]["answers"][0].update(when=["class '%s'" % more]),
                       lambda s: self.lines(s)["hello"]["answers"][0].update(do=["note '%s'" % more]), lambda s: self.lines(s)["hello"]["answers"][0].update(do=["run event '%s'" % more]),
                       lambda s: s["npcs"]["clerk"]["at"][0].update(x=float("nan")), lambda s: s.update(title=more)):
            for there in (NAMES, names.Names(root=os.path.join(HERE, "tests", "nothing"))):
                s = copy.deepcopy(SAMPLE)
                change(s)
                self.assertTrue(check.errors(check.problems(s, there)))

    def test_free_gift(self):
        self.wrong(lambda s: self.lines(s)["hello"]["answers"][2].update(do=["give credits 5"]), "gives something each time", "warning")


class Game(unittest.TestCase):
    """What is fixed here and in the game's code."""

    def test_race(self):
        self.assertEqual([NAMES.race_of("monsters/" + m) for m in ("giantrat", "skeleton", "crawler_mutant", "nobody")], ["vermin", "undead", "demon", ""])

    def test_skills(self):
        rows = re.findall(r'"[A-Za-z ]+", "([a-z]+)", STATPROP_TOTAL', source("src", "core", "stats.cpp"))
        self.assertEqual(sorted(set(rows) - {"archery"}), sorted(names.SKILLS))  # TS has no bows

    def test_window(self):
        code = source("src", "plugin", "dialog.cpp")
        table = re.search(r"s_Wide\[[^\]]*\] = \{([^}]*)\}", code)
        self.assertIsNotNone(table)
        self.assertEqual([int(n) for n in re.findall(r"\d+", table.group(1))], fit.WIDE)

    def test_windows_numbers(self):
        code = source("src", "plugin", "dialog.cpp")
        for name, value in (("TALK_IN", fit.IN), ("TALK_ROW", fit.ROW), ("TALK_ANSWER", fit.ANSWER)):
            m = re.search(r"#define %s\s+\(?([\d.]+)" % name, code)
            self.assertIsNotNone(m, name)
            self.assertEqual(float(m.group(1)), float(value), name)


class Files(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.top = self.tmp.name
        self.game = os.path.join(self.top, "game")
        os.makedirs(os.path.join(self.game, "ts", "msscript"))
        self.desk = ops.Desk(os.path.join(self.top, "stories"), self.game, NAMES)
        self.desk.write_story(copy.deepcopy(SAMPLE))

    def tearDown(self):
        self.tmp.cleanup()

    def all_files(self):
        return sorted(os.path.relpath(os.path.join(d, f), self.top).replace("\\", "/") for d, _, fs in os.walk(self.top) for f in fs)

    def test_install_and_out_again(self):
        index = os.path.join(self.game, "ts", "msscript", "stories.txt")
        with open(index, "w") as f:
            f.write("//mine\nother\n")
        self.desk.install("sample")
        self.desk.install("sample")
        self.assertEqual(read(index), "//mine\nother\nsample\n")
        self.assertIn("game/ts/msscript/scripts/stories/sample/clerk.script", self.all_files())
        self.desk.uninstall("sample")
        self.assertEqual(read(index), "//mine\nother\n")
        self.assertEqual([f for f in self.all_files() if f.startswith("game/")], ["game/ts/msscript/stories.txt"])

    def test_changed_by_hand(self):
        self.desk.build("sample")
        p = os.path.join(self.top, "stories", "built", "sample", "scripts", "stories", "sample", "clerk.script")
        with open(p, "a") as f:
            f.write("//mine\n")
        with self.assertRaises(build.BuildError):
            self.desk.build("sample")
        self.assertIn("//mine", read(p))
        self.desk.build("sample", over=True)
        self.assertNotIn("//mine", read(p))

    def test_npc_gone(self):
        self.desk.install("sample")
        s = copy.deepcopy(SAMPLE)
        s["npcs"]["extra"] = {"name": "Extra", "thing": True}
        build.install(s, self.game)
        self.assertTrue(any(f.endswith("extra.script") for f in self.all_files()))
        self.desk.install("sample")
        self.assertFalse(any(f.endswith("extra.script") for f in self.all_files()))

    def test_errors_keep_it_out(self):
        s = copy.deepcopy(SAMPLE)
        s["npcs"]["clerk"]["lines"]["lost"] = {"say": "Hello."}
        self.desk.write_story(s)
        before = self.all_files()
        for do in (self.desk.build, self.desk.install):
            with self.assertRaises(story.StoryError):
                do("sample")
        self.assertEqual(self.all_files(), before)

    def test_no_way_out(self):
        before = self.all_files()
        for bad in ("../evil", "..", "a/b", "C:evil", "con/../x", "", "a\n", "a" * 40):
            for call in (lambda: self.desk.new_story(bad, "x"), lambda: self.desk.read_story(bad), lambda: self.desk.build(bad), lambda: self.desk.uninstall(bad),
                         lambda: self.desk.set_npc("sample", bad, {"name": "x"}), lambda: self.desk.write_story({"story": bad, "title": "x"})):
                with self.assertRaises(ValueError, msg=repr(bad)):
                    call()
        self.assertEqual(self.all_files(), before)

    def test_no_way_out_through_a_link(self):
        out = os.path.join(self.top, "elsewhere")
        os.makedirs(out)
        link = os.path.join(self.game, "ts", "msscript", "scripts")
        try:
            if os.name == "nt":
                import _winapi
                _winapi.CreateJunction(out, link)
            else:
                os.symlink(out, link)
        except (OSError, ImportError):
            self.skipTest("no links here")
        with self.assertRaises(build.BuildError):
            self.desk.install("sample")
        self.assertEqual(os.listdir(out), [])
        (os.rmdir if os.name == "nt" else os.unlink)(link)

    def test_no_game_given(self):
        with self.assertRaises(build.BuildError):
            ops.Desk(os.path.join(self.top, "stories"), None, NAMES).install("sample")


class Sound(unittest.TestCase):
    """A line's recorded sound: beside the story, in the game, or not there. The files made here are silence."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.top = self.tmp.name
        self.ts = os.path.join(self.top, "game", "ts")
        os.makedirs(os.path.join(self.ts, "msscript"))
        self.desk = ops.Desk(os.path.join(self.top, "stories"), os.path.join(self.top, "game"), names.Names())
        self.desk.write_story(copy.deepcopy(SAMPLE))
        hello = SAMPLE["npcs"]["clerk"]["lines"]["hello"]
        self.said = self.desk.set_line("sample", "clerk", "hello", hello["say"], hello["answers"], "stories/sample/hello.wav")

    def tearDown(self):
        self.tmp.cleanup()

    def silence(self, *path, channels=1, frames=100):
        p = os.path.join(self.top, *path)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with wave.open(p, "wb") as w:
            w.setnchannels(channels)
            w.setsampwidth(2)
            w.setframerate(22050)
            w.writeframes(bytes(2 * channels * frames))
        return p

    def test_not_there(self):
        self.assertIn("warning: npc clerk, line hello: there is no sound/stories/sample/hello.wav", self.said)
        self.assertIn("spoken live", self.said)
        self.assertIn("0 errors, 1 warnings", self.said)
        self.desk.install("sample")
        self.assertFalse(os.path.exists(os.path.join(self.ts, "sound")))
        made = read(os.path.join(self.ts, "msscript", "scripts", "stories", "sample", "clerk.script"))
        self.assertEqual(made.count("talk.sound"), 1)
        self.assertIn("\ttalk.sound stories/sample/hello.wav\n", made)
        self.assertIn("\nsound clerk stories/sample/hello.wav\n", read(os.path.join(self.ts, "msscript", "stories", "sample.txt")))

    def test_in_the_game(self):
        self.silence("game", "ts", "sound", "stories", "sample", "hello.wav")
        self.assertEqual(self.desk.check("sample"), "0 errors, 0 warnings")

    def test_beside_the_story(self):
        p = self.silence("stories", "sound", "stories", "sample", "hello.wav")
        self.assertEqual(self.desk.check("sample"), "0 errors, 0 warnings")
        self.desk.build("sample")
        self.assertTrue(os.path.isfile(os.path.join(self.top, "stories", "built", "sample", "sound", "stories", "sample", "hello.wav")))
        self.desk.install("sample")
        to = os.path.join(self.ts, "sound", "stories", "sample", "hello.wav")
        size = os.path.getsize(to)
        self.assertEqual(size, os.path.getsize(p))
        self.silence("stories", "sound", "stories", "sample", "hello.wav", frames=200)
        with self.assertRaises(build.BuildError):
            self.desk.install("sample")
        self.assertEqual(os.path.getsize(to), size)
        self.desk.install("sample", over=True)
        self.assertNotEqual(os.path.getsize(to), size)

    def test_form(self):
        self.silence("stories", "sound", "stories", "sample", "hello.wav", channels=2)
        self.assertIn("not mono PCM", self.desk.check("sample"))
        for bad in ("../x.wav", "/x.wav", "C:/x.wav", "a b.wav", "x.mp3", "x.wav\n}", "a" * 60 + ".wav"):
            said = self.desk.set_line("sample", "clerk", "lunch_empty", "Empty.", [{"say": "All right.", "to": "end"}], bad)
            self.assertIn("a sound is a .wav", said, bad)
            with self.assertRaises(story.StoryError):
                self.desk.install("sample")


class Play(unittest.TestCase):
    def test_quest_and_reward(self):
        out = play.run(SAMPLE, ["map adv_test", "use clerk", "answer 1", "answer 1", "reach marker", "use crate", "give health_apple 2", "use clerk", "answer 1", "show"], NAMES)
        self.assertIn("TALK state sample.errand done, finished 1", out)
        self.assertIn("TALK credits 50", out)
        self.assertIn("TALK item health_apple 0", out)

    def test_not_offered(self):
        out = play.run(SAMPLE, ["use clerk", "force 7", "stale 1", "show"], NAMES)
        self.assertEqual(out.count("TALK nothing comes of it"), 2)
        self.assertIn("TALK state sample.errand none, finished 0", out)

    def test_wait(self):
        go = ["use clerk", "answer 1", "kill monsters/zombie 2", "use clerk", "answer 1"]
        p = play.Play(SAMPLE, NAMES)
        p.c.quests["sample.errand"] = r = play.Record()
        r.state, r.times = "done", 1
        for c in go:
            p.command(c)
        self.assertEqual(p.rec("hunt").state, "done")
        self.assertFalse(p.can_start("hunt"))
        p.command("wait 600")
        self.assertTrue(p.can_start("hunt"))


class Server(unittest.TestCase):
    """The MCP server, as a client starts it."""

    def talk(self, args, messages):
        p = subprocess.run([sys.executable, os.path.join(HERE, "h9dialog.py")] + args + ["mcp"], input="".join(json.dumps(dict(m, jsonrpc="2.0")) + "\n" for m in messages).encode(),
                           capture_output=True, timeout=120, creationflags=0x08000000 if os.name == "nt" else 0)
        return {m["id"]: m for m in map(json.loads, p.stdout.decode("ascii").splitlines())}

    def test_tools(self):
        with tempfile.TemporaryDirectory() as top:
            call = lambda i, name, **args: {"id": i, "method": "tools/call", "params": {"name": name, "arguments": args}}
            got = self.talk(["--stories", top], [
                {"id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18"}}, {"method": "notifications/initialized"}, {"id": 2, "method": "tools/list"},
                call(3, "guide"), call(4, "write_story", source=SAMPLE), call(5, "check", story="sample"), call(6, "play", story="sample", commands=["use clerk"]),
                call(7, "build", story="sample"), call(8, "install", story="sample"), call(9, "build", story="sample", out="C:/"), call(10, "read_story", story="../x"),
                call(11, "run", command="dir"), call(12, "list_names", what="maps")])
            self.assertEqual(got[1]["result"]["serverInfo"]["name"], "h9-dialog-maker")
            self.assertEqual([t["name"] for t in got[2]["result"]["tools"]], [r[0] for r in ops.TABLE])
            for i in (3, 4, 5, 6, 7, 12):
                self.assertFalse(got[i]["result"].get("isError"), got[i])
            self.assertTrue(got[5]["result"]["content"][0]["text"].endswith("0 errors, 0 warnings"))
            for i in (8, 9, 10):
                self.assertTrue(got[i]["result"]["isError"], got[i])
            self.assertIn("error", got[11])
            self.assertEqual(sorted(os.listdir(top)), ["built", "sample.json"])


if __name__ == "__main__":
    unittest.main()
