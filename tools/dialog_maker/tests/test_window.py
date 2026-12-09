"""The window, driven from inside: fields are filled, buttons pressed and question boxes answered as a person would. It opens a window, so it only
runs when H9_WINDOW_TEST is 1; without a screen, or without tkinter, it is skipped. The patterns of the Pick buttons are tested always. ASCII only."""
import copy
import json
import os
import re
import sys
import tempfile
import unittest
import wave

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)

from dm import check, names, ops, story, words  # noqa: E402

try:
    import tkinter as tk
    from ui import app, edit, pick, stage, tree
except ImportError:
    raise unittest.SkipTest("no tkinter")

NAMES = names.Names()
SAMPLE = story.Folder(os.path.join(HERE, "stories")).read("sample")
HAVE = {"quest": "errand", "step": "lunch", "item": "arp:Two Words", "adventure item": "health_apple", "count": "3", "skill": "best", "class": "medic", "job": "A Job; of two",
        "team": "Red Team", "faction": "F", "map": "adv_*", "mode": "adventure", "note": "met", "store": "lunchbox", "event": "wave"}


class Patterns(unittest.TestCase):
    def test_each_is_a_sentence(self):
        for patterns, parse in ((pick.CONDITIONS, words.condition), (pick.EFFECTS, words.effect), (pick.REWARDS, words.reward), (pick.STOCK, words.stock)):
            for _, p in patterns:
                text = pick.fill(p, HAVE)
                self.assertNotIn("{", text)
                parse(text)
                self.assertEqual(pick.split(pick.join([text, text])), [text, text])

    def test_every_kind_has_one(self):
        kinds = {words.condition(pick.fill(p, HAVE))["is"] for _, p in pick.CONDITIONS}
        self.assertEqual(kinds, {"canstart", "state", "step", "ready", "item", "credits", "level", "skill", "class", "job", "team", "faction", "map", "mode", "note"})
        kinds = {(e["do"], e.get("quest")) for e in (words.effect(pick.fill(p, HAVE)) for _, p in pick.EFFECTS)}
        self.assertEqual(kinds, {("quest", q) for q in ("start", "advance", "finish", "fail")} | {(k, None) for k in (
            "take credits", "take item", "give credits", "give item", "give xp", "note", "forget", "store", "event")})

    def test_why_not(self):
        for _, p in pick.CONDITIONS:
            text = pick.fill(p, HAVE)
            self.assertNotEqual(stage.unmet(text, NAMES), stage.unmet("not " + text, NAMES))

    def test_problems_lead_somewhere(self):
        s = copy.deepcopy(SAMPLE)
        n = s["npcs"]["clerk"]
        n["lines"]["old_hello"] = {"say": "Old.", "answers": [{"say": "Yes.", "to": "gone", "when": ["note never"]}]}
        n["start"][0]["line"] = "gone"
        s["quests"]["errand"]["steps"][1]["thing"] = "gone"
        s["stores"]["lunchbox"]["items"] = []
        s["places"]["marker"]["at"][0]["radius"] = 1
        s["npcs"]["mute"] = {"name": "Mute", "model": "misc/treasure.mdl", "lines": {"a": {"say": "A."}}}
        at = {tree.about(p.where, s, p.text) for p in check.problems(s, NAMES)}
        for path in (("npc", "clerk", "line", "old_hello", 0), ("npc", "clerk", "start", 0), ("quest", "errand", "step", 1), ("store", "lunchbox"),
                     ("place", "marker"), ("npc", "mute", "start")):
            self.assertIn(path, at)
        for path in at:
            self.assertTrue(tree.there(path, s), path)
        s = copy.deepcopy(SAMPLE)
        s["npcs"]["clerk"]["lines"]["old_hello"] = {"say": "Old."}
        self.assertEqual([tree.about(p.where, s, p.text) for p in check.problems(s, NAMES)], [("npc", "clerk", "line", "old_hello")])

    def test_not_shown(self):
        from dm import play
        on, off = stage.shown(SAMPLE, NAMES, play.Character(), "clerk", "hello")
        self.assertEqual((on, off), (["What is the errand?", "Goodbye."], [("I will hunt for you.", "the errand is not done")]))


@unittest.skipUnless(os.environ.get("H9_WINDOW_TEST") == "1", "H9_WINDOW_TEST is not 1")
class Window(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.stories = os.path.join(self.tmp.name, "stories")
        self.desk = ops.Desk(self.stories, None, names.Names())
        self.desk.folder.write(copy.deepcopy(SAMPLE))
        self.turns, self.fault = 0, None
        self.root = tk.Tk()
        self.a = app.App(self.root, self.desk)
        self.turn()

    def tearDown(self):
        broke = getattr(self.a, "last_error", None)
        try:
            self.root.destroy()
        except tk.TclError:
            pass
        self.tmp.cleanup()
        if self.fault:
            raise self.fault
        self.assertIsNone(broke, broke)

    def turn(self):
        for _ in range(5):
            self.root.update()

    def checked(self):
        self.a.check()
        return [(level, text) for level, text, _ in self.a.lines]

    def boxes(self, *answers):
        """Each answers one question box, in their order, as soon as it is there."""
        self.turns += 1
        left, turn = list(answers), self.turns
        self.seen = []

        def look():
            if turn != self.turns:
                return
            self.root.after(20, look)  # an answer may open another box, so this goes on meanwhile
            box = self.a.box
            if box is None or box in self.seen:
                return
            self.seen.append(box)
            try:
                if not left:
                    raise AssertionError("a box nobody asked for")
                left.pop(0)(box)
            except BaseException as e:
                self.fault = e
                for b in reversed(self.seen):
                    b.destroy()
        self.root.after(20, look)
        return left

    @staticmethod
    def press(box, text):
        for w in box.winfo_children():
            if w.winfo_class() == "TButton" and w.cget("text") == text:
                return w.invoke()
        raise AssertionError("no button " + text)

    def file(self):
        return self.desk.folder.read("sample")

    def test_opens_as_drawn(self):
        a = self.a
        self.assertEqual(a.at, ("npc", "clerk", "line", "hello"))
        self.assertEqual(a.which_story.get(), "Sample Mission  (sample)")
        self.assertEqual(len(a.editor.cards), 3)
        self.assertEqual(a.sum.cget("text"), "0 errors, 0 warnings.")
        self.assertFalse(a.dirty())
        self.assertFalse(a.build_button.instate(["disabled"]))

    def test_every_part_opens(self):
        for path in [()] + [r.path for r in tree.rows(self.a.s, NAMES, lambda p: True)] + [("npc", "clerk")]:
            self.a.select(path)
            self.turn()
            self.assertFalse(self.a.dirty(), path)
            self.assertEqual(self.a.status.__self__.foot.cget("fg"), app.T.MUTED, path)

    def test_edit_a_line_and_save(self):
        e = self.a.editor
        e.say.insert("end", " Please.")
        self.turn()
        e.fields["sound"].put("stories/sample/hello.wav")
        e.fields["say 3"].put("Bye.")
        e.fields["when 3"].put('not job "Cook; second"; credits >= 5')
        e.fields["to 1"].put("errand_on")
        e.fields["refused 1"].put("errand")
        self.assertTrue(self.a.dirty())
        self.assertNotIn("Bye.", story.text(self.file()))
        self.assertTrue(self.a.save())
        line = self.file()["npcs"]["clerk"]["lines"]["hello"]
        self.assertTrue(line["say"].endswith("later. Please."))
        self.assertEqual(line["sound"], "stories/sample/hello.wav")
        self.assertEqual(line["answers"][2], {"say": "Bye.", "when": ['not job "Cook; second"', "credits >= 5"], "to": "end"})
        self.assertEqual((line["answers"][0]["to"], line["answers"][0]["refused"]), ("errand_on", "errand"))
        e.fields["refused 1"].put("this line")
        e.fields["when 3"].put("")
        e.fields["sound"].put("")
        self.assertTrue(self.a.save())
        line = self.file()["npcs"]["clerk"]["lines"]["hello"]
        self.assertEqual(line["answers"][2], {"say": "Bye.", "to": "end"})
        self.assertNotIn("refused", line["answers"][0])
        self.assertNotIn("sound", line)

    def test_same_check_as_the_desk(self):
        self.a.editor.fields["when 1"].put("quest nothing done")
        self.a.editor.fields["to 2"].put("end")
        found = self.checked()
        self.a.save()
        said = self.desk.check("sample").splitlines()
        self.assertEqual(sorted(level for level, _ in found), sorted(r.split(":")[0] for r in said[:-1]))
        for level, text in found:
            self.assertTrue(any(r.endswith(text.split(": ", 1)[1]) for r in said), text)
        self.assertTrue(self.a.build_button.instate(["disabled"]))
        self.assertTrue(self.a.install_button.instate(["disabled"]))
        i = next(i for i, (_, text) in enumerate(found) if "nothing" in text)
        self.a.select(())
        self.a._check_click(i, 0)
        self.assertEqual(self.a.at, ("npc", "clerk", "line", "hello", 0))

    def test_mouse_and_keys(self):
        a, c = self.a, self.a.tree.canvas
        at = lambda path: next(i for i, r in enumerate(a.rows) if r.path == path) * 24 + 5 + 12
        n = len(a.rows)
        c.event_generate("<Button-1>", x=30 - 16, y=at(("npc", "clerk")))
        self.turn()
        self.assertLess(len(a.rows), n)
        c.event_generate("<Button-1>", x=100, y=at(("quest", "errand")))
        c.event_generate("<Button-1>", x=100, y=at(("quest", "errand", "step", 1)))
        self.turn()
        self.assertEqual(a.at, ("quest", "errand", "step", 1))
        a.select(("npc", "clerk", "line", "hello"))
        f = a.editor.fields["do 1"]
        self.assertEqual((f.entry.get(), f.value()), ("nothing", ""))
        f.entry.focus_force()
        self.turn()
        self.assertEqual(f.entry.get(), "")
        for k in ("n", "o", "t", "e", "space", "x"):
            f.entry.event_generate("<Key-%s>" % k)
        self.turn()
        self.assertEqual(a.s["npcs"]["clerk"]["lines"]["hello"]["answers"][0]["do"], ["note x"])
        f.entry.event_generate("<Control-s>")
        self.turn()
        self.assertFalse(a.dirty())
        a.editor.say.focus_force()
        self.turn()
        a.editor.say.event_generate("<Return>")
        self.turn()
        self.assertFalse(a.dirty())

    def test_numbers(self):
        self.a.select(("place", "marker"))
        f = self.a.editor.fields["x 1"]
        f.put("12a")
        self.assertIn("a number is needed", self.checked()[0][1])
        self.assertFalse(self.a.save())
        self.assertTrue(self.a.build_button.instate(["disabled"]))
        f.put("-12.5")
        self.assertTrue(self.a.save())
        self.assertEqual(self.file()["places"]["marker"]["at"][0]["x"], -12.5)
        self.a.select(("store", "lunchbox"))
        self.a.editor.fields["wait"].put("0")
        self.assertIn("seconds, 1 or more", self.checked()[0][1])
        self.assertEqual(self.a.s["stores"]["lunchbox"]["wait"], 600)

    def test_answers_move_and_go(self):
        self.a.editor.cards[2].up.command()
        self.assertEqual([x["say"] for x in self.a.s["npcs"]["clerk"]["lines"]["hello"]["answers"]], ["What is the errand?", "Goodbye.", "I will hunt for you."])
        self.a.editor.cards[0].up.command()
        self.a.editor.cards[1].gone.command()
        self.a.editor.add.invoke()
        self.assertEqual([x["say"] for x in self.a.s["npcs"]["clerk"]["lines"]["hello"]["answers"]], ["What is the errand?", "I will hunt for you.", ""])
        self.assertEqual(self.a.at, ("npc", "clerk", "line", "hello", 2))

    def test_pick_writes_a_sentence(self):
        def condition(box):
            box.choose([p for _, p in pick.CONDITIONS].index("quest {quest} at {step}"))
            box.add()
            self.assertIn("is empty", box.said.cget("text"))
            box.sense.put("it is not so")
            box.fields["quest"].put("errand")
            box.fields["step"].pick.invoke()
            self.press(box, "Done")
        left = self.boxes(condition, lambda box: (self.assertEqual(box.rows, ["walk", "crate", "lunch"]), box.find.put("cra"), self.press(box, "Choose")))
        self.a.editor.fields["when 3"].pick.invoke()
        self.assertEqual(left, [])
        self.assertEqual(self.a.s["npcs"]["clerk"]["lines"]["hello"]["answers"][2]["when"], ["not quest errand at crate"])

    def test_sound_is_picked_from_beside_the_story(self):
        p = os.path.join(self.stories, "sound", "stories", "sample", "hello.wav")
        os.makedirs(os.path.dirname(p))
        with wave.open(p, "wb") as w:
            w.setnchannels(1), w.setsampwidth(2), w.setframerate(22050), w.writeframes(b"\0\0" * 100)
        self.boxes(lambda box: (self.assertEqual(box.rows[0], "stories/sample/hello.wav"), self.press(box, "Choose")))
        self.a.editor.fields["sound"].pick.invoke()
        self.assertEqual(self.a.s["npcs"]["clerk"]["lines"]["hello"]["sound"], "stories/sample/hello.wav")
        self.assertEqual(self.checked(), [])

    def test_a_story_from_nothing(self):
        """Made in the window only, checked, played to its end, and installed."""
        a = self.a

        def fill(yes, **have):
            def go(box):
                for k, v in have.items():
                    box.fields[k].put(v)
                self.press(box, yes)
            return go
        self.boxes(lambda box: (fill("Begin", story="sample")(box), self.assertIn("already", box.said.cget("text")), fill("Begin", story="w_test", title="Window Test")(box)))
        a.new_button.invoke()
        self.assertEqual(a.s["story"], "w_test")
        self.boxes(fill("Add", id="man", name="Test Man"))
        a.adders["+ NPC"].invoke()
        a.editor.fields["model"].put("player/prole_fem/prole_fem.mdl")
        self.boxes(lambda box: (box.find.put("adv_test"), self.press(box, "Choose")))
        a.editor.add.invoke()
        self.boxes(fill("Add", id="hello", say="Kill one for me."))
        a.adders["+ Line"].invoke()
        self.assertTrue(any("(start)" in t for _, t in self.checked()))
        self.boxes(fill("Add", id="hunt", title="Test Hunt"))
        a.adders["+ Quest"].invoke()
        self.boxes(fill("OK", id="kill", kind=edit.KINDS["kill"], text="Kill one"))
        a.editor.add.invoke()
        a.editor.fields["who 1"].put("any")
        self.boxes(fill("OK", id="back", kind=edit.KINDS["talk"], text="Go back"))
        a.editor.add.invoke()
        a.editor.fields["who 2"].put("man")
        a.editor.fields["reward"].put("credits 7")
        a.select(("npc", "man", "start"))
        for _ in range(2):
            a.editor.add.invoke()
        self.assertEqual(a.s["npcs"]["man"]["start"], [{"line": "hello"}, {"line": "hello"}])
        a.editor.cards[0].gone.command()
        a.select(("npc", "man", "line", "hello"))
        for say, when, do in (("Yes.", "quest hunt can start", "quest hunt start"), ("It is dead.", "quest hunt ready", "quest hunt advance"), ("Bye.", "", "")):
            a.editor.add.invoke()
            k = len(a.editor.cards)
            a.editor.fields["say %d" % k].put(say)
            a.editor.fields["when %d" % k].put(when)
            a.editor.fields["do %d" % k].put(do)
        self.assertEqual(self.checked(), [])
        st = a.stage
        st.reset()
        self.assertEqual(st.have["map"], "adv_test")
        st.buttons["Talk to"].invoke()
        st.do("answer 1", "1")
        self.boxes(fill("Kill", monster="monsters/zombie") if "monsters/zombie" in (NAMES.monsters() or {}) else fill("Kill", monster=next(iter(NAMES.monsters()))))
        st.buttons["Kill"].invoke()
        st.buttons["Talk to"].invoke()
        st.do("answer 1", "1")
        log = st.log.get("1.0", "end")
        for row in ("> use Test Man", "Kill one for me.", "1. Yes.", "New quest: Kill one", "Next: Go back", "1. It is dead.", "Done: Test Hunt (7 credits)"):
            self.assertIn(row, log)
        self.assertEqual(st.play.c.credits, 7)
        game = os.path.join(self.tmp.name, "game")
        os.makedirs(os.path.join(game, "ts", "msscript"))
        a.folder = lambda: game
        self.boxes(lambda box: self.press(box, "OK"))
        a.install_button.invoke()
        top = os.path.join(game, "ts", "msscript")
        with open(os.path.join(top, "stories.txt")) as f:
            self.assertIn("w_test", f.read())
        made = os.path.join(top, "scripts", "stories", "w_test", "man.script")
        with open(made) as f:
            first = f.read()
        self.assertEqual(self.desk.check("w_test"), "0 errors, 0 warnings")
        with open(made, "a") as f:
            f.write("// by hand\n")
        self.boxes(lambda box: self.press(box, "Cancel"))
        a.install_button.invoke()
        with open(made) as f:
            self.assertIn("by hand", f.read())
        self.boxes(lambda box: self.press(box, "Write over"), lambda box: self.press(box, "OK"))
        a.install_button.invoke()
        with open(made) as f:
            self.assertEqual(f.read(), first)

    def test_build(self):
        self.boxes(lambda box: self.press(box, "OK"))
        self.a.build_button.invoke()
        self.assertTrue(os.path.isfile(os.path.join(self.stories, "built", "sample", "stories", "sample.txt")))

    def test_play_keeps_to_a_sound_story(self):
        a, st = self.a, self.a.stage
        st.buttons["Talk to"].invoke()
        shown = st.log.tag_ranges("answer")
        self.assertEqual([st.log.get(*shown[:2]), st.log.get(*shown[2:])], ["1. What is the errand?", "2. Goodbye."])
        x, y, w, h = st.log.bbox(shown[0])
        self.root.update()
        st.log.event_generate("<Motion>", x=x + 2, y=y + 5)
        st.log.event_generate("<Button-1>", x=x + 2, y=y + 5)
        self.turn()
        self.assertIn("\n> 1\nWalk to the sample marker", st.log.get("1.0", "end"))
        a.editor.fields["to 1"].put("errand_on")
        self.assertIn("Again", st.hint.cget("text"))
        a.editor.fields["when 1"].put("nonsense")
        self.checked()
        st.buttons["Again"].invoke()
        st.buttons["Talk to"].invoke()
        self.assertIsNone(st.play)
        self.assertIn("has errors", st.log.get("1.0", "end"))

    def test_character(self):
        def go(box):
            box.fields["credits"].put("x")
            self.press(box, "Begin again with it")
            self.assertIn("number", box.said.cget("text"))
            box.fields["credits"].put("40")
            box.fields["items"].put("health_apple 2; arp:Cookie 1")
            self.press(box, "Begin again with it")
        self.boxes(go)
        self.a.stage.who.invoke()
        self.assertEqual(self.a.stage.have["items"], {"health_apple": 2, "arp:Cookie": 1})
        self.assertTrue(self.a.stage.who.cget("text").startswith("40 credits, 3 items, adv_test"))

    def test_delete(self):
        self.a.select(("npc", "clerk", "line", "thanks"))
        self.boxes(lambda box: self.press(box, "Cancel"))
        self.a.adders["Delete"].invoke()
        self.assertFalse(self.a.dirty())
        for path in (("npc", "clerk", "line", "hello", 1), ("npc", "clerk", "start", 1), ("quest", "hunt", "step", 1), ("place", "marker", "spot", 0), ("store", "lunchbox", "item", 0),
                     ("npc", "clerk", "line", "thanks"), ("quest", "hunt"), ("npc", "clerk")):
            self.a.select(path)
            self.boxes(lambda box: self.press(box, "Delete"))
            self.a.adders["Delete"].invoke()
        self.assertEqual((list(self.a.s["npcs"]), list(self.a.s["quests"]), len(self.a.s["places"]["marker"]["at"])), (["crate"], ["errand"], 1))

    def test_written_by_another_program(self):
        s = self.file()
        s["npcs"]["clerk"]["lines"]["hello"]["say"] = "Written by an AI."
        self.desk.write_story(s)
        self.a.look_again()
        self.assertEqual(self.a.editor.say.get("1.0", "end-1c"), "Written by an AI.")
        self.a.editor.fields["say 3"].put("Mine.")
        s["title"] = "Another"
        self.desk.write_story(s)
        self.a.look_again()
        self.assertEqual(self.a.s["npcs"]["clerk"]["lines"]["hello"]["answers"][2]["say"], "Mine.")
        self.boxes(lambda box: self.press(box, "Cancel"))
        self.assertFalse(self.a.save())
        self.assertEqual(self.file()["title"], "Another")
        self.boxes(lambda box: self.press(box, "Write over it"))
        self.assertTrue(self.a.save())
        self.assertEqual(self.file()["title"], "Sample Mission")

    def test_not_saved_is_asked(self):
        self.desk.new_story("other", "Other")
        self.a.list_stories()
        self.a.editor.fields["say 3"].put("Mine.")
        self.boxes(lambda box: self.press(box, "Cancel"))
        self.a.which_story.put("Other  (other)")
        self.assertEqual((self.a.s["story"], self.a.which_story.get()), ("sample", "Sample Mission  (sample)"))
        self.boxes(lambda box: self.press(box, "Do not save"))
        self.a.which_story.put("Other  (other)")
        self.assertEqual((self.a.s["story"], self.a.at), ("other", ()))
        self.assertNotIn("Mine.", story.text(self.file()))

    def test_no_story_yet(self):
        os.remove(os.path.join(self.stories, "sample.json"))
        self.root.destroy()
        self.root = tk.Tk()
        a = self.a = app.App(self.root, ops.Desk(self.stories, None, NAMES))
        self.turn()
        self.assertFalse(a.save())
        self.assertEqual(os.listdir(self.stories), [])
        self.assertTrue(re.search("New begins", a.foot.cget("text")))
        self.assertIsInstance(json.loads(story.text(a.s)), dict)


if __name__ == "__main__":
    unittest.main()
