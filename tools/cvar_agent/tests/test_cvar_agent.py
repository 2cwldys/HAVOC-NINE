"""Tests of the cvar helper: python -B -m unittest discover -s tools/cvar_agent/tests -v

Changes are made only in a small game folder built in a temporary directory. Processes started are the tests' own and no window
opens. The search tests read this checkout's documents and are skipped outside one. ASCII only.
"""
from __future__ import annotations

import hashlib
import http.client
import io
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import unittest
import zipfile
from pathlib import Path

sys.dont_write_bytecode = True
TOOL = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOL))

import cvar_agent  # noqa: E402
from core import agent, configs, look, mcp, meaning, runtime, web  # noqa: E402
from core.paths import as_game_root, repo_root  # noqa: E402
from core.service import Service  # noqa: E402

NO_WINDOW = {"creationflags": 0x08000000} if os.name == "nt" else {}

CVARS_MD = """# Cvar index

## Part 1: the engine

| Cvar | Default | What it does | Patch |
|---|---|---|---|
| `h9_nr_bloom` | `1` | h9_newrenderer: a soft glow round bright light and lamps (0 off, 1 normal) | `engine.patch` |

**Set by the engine itself.** These carry state.

| Cvar | Default | What it holds | Patch |
|---|---|---|---|
| `_h9join` | `0` | H9: 1 while the join screen is up (set by the engine) | `engine.patch` |

## Part 3: the plugins

#### ts_matchmode

`src/ts_matchmode.sma`. Config: `ts_matchmode.cfg`. 3 cvars.

| Cvar | Default | What it does |
|---|---|---|
| `tsm_rounds` | `9` | best of: 9 is first to 5 |
| `tsm_alarm_msg` | `BREACH` | the warning line on screen |
| `tsm_secret_password` | (empty) | a password |
"""

SERVER_CFG = "// fall damage by the height fallen; 0 is the stock rule\r\nh9_realfall 1\r\nsv_maxspeed 330 // fast\r\nsv_password \"hunter2\"\r\n"
MATCH_CFG = "// Best-of. 9 means first to 5 rounds wins.\ntsm_rounds 9\ntsm_alarm_msg \"BREACH\"\n"


def make_game(folder: Path) -> Path:
    ts = folder / "ts"
    (ts / "addons" / "amxmodx" / "configs").mkdir(parents=True)
    (ts / "mapconfigs").mkdir()
    (ts / "liblist.gam").write_text("game \"test\"\n")
    (ts / "server.cfg").write_bytes(SERVER_CFG.encode())
    (ts / "addons" / "amxmodx" / "configs" / "ts_matchmode.cfg").write_bytes(MATCH_CFG.encode())
    (ts / "mapconfigs" / "h9_test.cfg").write_bytes(b"tsm_rounds 3\n")
    (ts / "commands.cfg").write_bytes(b'// generated\necho\necho " .stim"\necho "     Use your stimpack once a round."\necho\n')
    return folder


def snapshot(folder: Path) -> dict:
    return {p.relative_to(folder).as_posix(): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Sandbox(unittest.TestCase):
    """A temporary game folder, documents folder and data folder."""

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="cvar_agent_test_"))
        self.addCleanup(shutil.rmtree, str(self.tmp), True)
        self.game = make_game(self.tmp / "game")
        self.docs = self.tmp / "docs_root"
        self.docs.mkdir()
        (self.docs / "CVARS.md").write_text(CVARS_MD)
        old = os.environ.get("CVAR_AGENT_HOME")
        os.environ["CVAR_AGENT_HOME"] = str(self.tmp / "home")
        self.addCleanup(lambda: os.environ.__setitem__("CVAR_AGENT_HOME", old) if old else os.environ.pop("CVAR_AGENT_HOME", None))
        self.service = Service(str(self.game), str(self.docs))
        self.service.refresh()

    def read(self, rel: str) -> bytes:
        return (self.game / "ts" / rel).read_bytes()


class Index(Sandbox):
    def test_entries_and_sources(self):
        ix = self.service.index
        self.assertEqual(ix.entries["tsm_rounds"].default, "9")
        self.assertEqual(ix.entries["h9_nr_bloom"].scope, "client")
        self.assertEqual(ix.entries["h9_realfall"].scope, "server")
        self.assertEqual(ix.entries[".stim"].kind, "command")
        self.assertIn(("game:ts/server.cfg", 2, "1"), ix.entries["h9_realfall"].sets)
        self.assertIn("first to 5 rounds", self.service.get_text("tsm_rounds"))
        self.assertIn("CVARS.md:", self.service.get_text("tsm_rounds"))
        self.assertTrue(any("docs folder not found" in m for m in ix.missing))

    def test_rebuilt_when_a_file_changes(self):
        self.assertIsNone(self.service.find("tsm_new_one"))
        cfg = self.game / "ts" / "server.cfg"
        cfg.write_bytes(cfg.read_bytes() + b"tsm_new_one 5\r\n")
        self.assertIsNotNone(self.service.find("tsm_new_one"))

    def test_game_folder_without_documents(self):
        bare = Service(str(self.game), str(self.tmp))          # a folder with no CVARS.md and no docs
        bare.refresh()
        self.assertIn(".stim", bare.index.entries)
        self.assertIn("h9_realfall", bare.index.entries)
        self.assertIn("CVARS.md not found", bare.status_text())
        self.assertIn("game:ts/commands.cfg:3", bare.get_text(".stim"))

    def test_a_table_row_of_the_command_list_is_a_cvar(self):
        cmds = self.game / "ts" / "commands.cfg"
        cmds.write_bytes(cmds.read_bytes() + b'echo " arp_advert                60        The interval between adverts"\necho\n')
        bare = Service(str(self.game), str(self.tmp))
        bare.refresh()
        self.assertEqual((bare.index.entries["arp_advert"].kind, bare.index.entries["arp_advert"].default), ("cvar", "60"))
        self.assertIn('arp_advert "30"', bare.plan_set("arp_advert", "30").text())

    def test_game_folder_must_be_one(self):
        self.assertIsNone(as_game_root(self.tmp))
        self.assertEqual(as_game_root(self.game / "ts"), self.game.resolve())
        with self.assertRaises(ValueError):
            Service(str(self.tmp))

    def test_secrets_are_hidden(self):
        self.assertNotIn("hunter2", self.service.current_text("sv_password"))
        self.assertNotIn("hunter2", self.service.get_text("sv_password"))
        self.assertNotIn("hunter2", self.service.read_text("game:ts/server.cfg", 1, 20))

    def test_read_doc_only_reads_indexed_files(self):
        (self.tmp / "secret.txt").write_text("nothing to see")
        for name in ("../secret.txt", str(self.tmp / "secret.txt"), "game:ts/../../secret.txt", "game:ts/liblist.gam"):
            self.assertIn("No such document", self.service.read_text(name))


class Setting(Sandbox):
    def set(self, name, value, **more):
        plan = self.service.plan_set(name, value, **more)
        return plan, self.service.apply(plan.id)

    def test_preview_writes_nothing(self):
        before = snapshot(self.tmp)
        plan = self.service.plan_set("h9_realfall", "0")
        self.assertIn("+ h9_realfall 0", plan.text())
        self.assertIn('h9_realfall "0"', plan.text())
        self.assertEqual(before, {k: v for k, v in snapshot(self.tmp).items() if k in before})

    def test_apply_keeps_the_rest_and_undo_restores_bytes(self):
        before = self.read("server.cfg")
        self.set("h9_realfall", "0")
        self.assertEqual(self.read("server.cfg"), before.replace(b"h9_realfall 1", b"h9_realfall 0"))
        self.assertTrue(list((self.tmp / "home" / "data" / "backups").iterdir()))
        undo = self.service.plan_undo()
        self.service.apply(undo.id)
        self.assertEqual(self.read("server.cfg"), before)
        with self.assertRaises(configs.Refused):
            self.service.plan_undo()

    def test_plugin_cvar_goes_to_its_config_and_warns_about_maps(self):
        plan, _ = self.set("tsm_rounds", "7")
        self.assertEqual(self.read("addons/amxmodx/configs/ts_matchmode.cfg"), MATCH_CFG.replace("tsm_rounds 9", "tsm_rounds 7").encode())
        self.assertIn("mapconfigs/h9_test.cfg", plan.text())
        self.assertEqual(self.read("mapconfigs/h9_test.cfg"), b"tsm_rounds 3\n")

    def test_value_with_spaces_is_quoted(self):
        self.set("tsm_alarm_msg", "UNDER ATTACK // now")
        self.assertIn(b'tsm_alarm_msg "UNDER ATTACK // now"\n', self.read("addons/amxmodx/configs/ts_matchmode.cfg"))

    def test_client_cvar_goes_to_the_players_own_file_and_undo_removes_it(self):
        own = self.game / "ts" / "userconfig.d" / "cvar_agent.cfg"
        self.set("h9_nr_bloom", "0")
        self.assertIn(b'h9_nr_bloom "0"', own.read_bytes())
        self.assertIn("userconfig.d/cvar_agent.cfg:1", self.service.current_text("h9_nr_bloom"))
        self.service.apply(self.service.plan_undo().id)
        self.assertFalse(own.exists())

    def test_map_config(self):
        self.set("tsm_rounds", "5", map_name="h9_other")
        self.assertIn(b'tsm_rounds "5"', self.read("mapconfigs/h9_other.cfg"))

    def test_undo_after_the_file_was_edited_takes_back_only_the_line(self):
        self.set("h9_realfall", "0")
        cfg = self.game / "ts" / "server.cfg"
        cfg.write_bytes(cfg.read_bytes() + b"mp_timelimit 5\r\n")
        plan = self.service.plan_undo()
        self.service.apply(plan.id)
        self.assertEqual(cfg.read_bytes(), SERVER_CFG.encode() + b"mp_timelimit 5\r\n")

    def test_changed_after_preview_is_not_overwritten(self):
        plan = self.service.plan_set("h9_realfall", "0")
        cfg = self.game / "ts" / "server.cfg"
        cfg.write_bytes(b"h9_realfall 1\r\n// someone else\r\n")
        with self.assertRaises(configs.Refused):
            self.service.apply(plan.id)
        self.assertEqual(cfg.read_bytes(), b"h9_realfall 1\r\n// someone else\r\n")

    def test_a_plan_is_used_once(self):
        plan = self.service.plan_set("h9_realfall", "0")
        self.service.apply(plan.id)
        with self.assertRaises(configs.Refused):
            self.service.apply(plan.id)

    def test_injection_is_refused_and_nothing_changes(self):
        before = snapshot(self.game)
        bad = ['1"; quit', "1; quit", "1\nquit", "1\r\nrcon_password x", 'a"b', "a\\", "$rcon_password", "a\x00b", "a\tb",
               "x" * 300, "caf\xe9"]
        for value in bad:
            with self.assertRaises(configs.Refused, msg=repr(value)):
                self.service.plan_set("tsm_alarm_msg", value)
        for name in ("h9_realfall; quit", "h9_realfall\nquit", 'x"', "no_such_cvar", ".stim", "_h9join", "sv_password",
                     "tsm_secret_password"):
            with self.assertRaises(configs.Refused, msg=repr(name)):
                self.service.plan_set(name, "1")
        self.assertEqual(before, snapshot(self.game))

    def test_path_escape_is_refused(self):
        before = snapshot(self.tmp)
        bad = ["../x.cfg", "ts/../../x.cfg", "addons/../../x.cfg", "mapconfigs/../../../x.cfg", "..\\..\\x.cfg", "/etc/x.cfg",
               "C:/x.cfg", "C:\\x.cfg", "server.cfg:stream", "x.txt", "liblist.gam", "commands.cfg", "config.cfg",
               "config.stock.cfg", "userid_resolved.cfg", "CON.cfg", "nul.cfg", "maps/x.cfg", "server.cfg/x.cfg", ""]
        for rel in bad:
            if rel:
                with self.assertRaises(configs.Refused, msg=rel):
                    self.service.plan_set("h9_realfall", "0", file=rel)
        for name in ("../x", "a/b", "a b", "x" * 80):
            with self.assertRaises(configs.Refused, msg=name):
                self.service.plan_set("h9_realfall", "0", map_name=name)
        self.assertEqual(before, snapshot(self.tmp))

    def test_a_linked_folder_is_refused(self):
        outside = self.tmp / "outside"
        outside.mkdir()
        link = self.game / "ts" / "userconfig.d"
        try:
            if os.name == "nt":
                import _winapi
                _winapi.CreateJunction(str(outside), str(link))
            else:
                os.symlink(str(outside), str(link))
        except OSError as e:
            self.skipTest("no links here: %s" % e)
        self.addCleanup(lambda: os.rmdir(str(link)) if os.name == "nt" else os.unlink(str(link)))
        with self.assertRaises(configs.Refused):
            self.service.plan_set("h9_nr_bloom", "0")
        self.assertEqual(list(outside.iterdir()), [])


class Chat(Sandbox):
    def ask(self, question):
        return agent.Agent(self.service).ask(question)

    def test_without_a_model(self):
        reply = self.ask("how many rounds wins a match")
        self.assertIn("tsm_rounds", reply.text)
        self.assertIn("by its words only", reply.text)
        self.assertIn("found nothing", self.ask("how do I bake a chocolate cake").text)

    def test_typed_orders(self):
        for order in ("set h9_realfall to 0", "set h9_realfall 0", "h9_realfall 0", "change h9_realfall=0", "please set h9_realfall to \"0\""):
            plan = self.ask(order).plan
            self.assertEqual((plan.name, plan.value), ("h9_realfall", "0"), order)
        self.assertIn("Not done", self.ask("set h9_realfall 0; quit").text)
        self.assertIsNone(self.ask("set h9_realfall 0; quit").plan)
        self.assertIn("No cvar or command", self.ask("set h9_nope 1").text)
        self.assertIsNone(self.ask("change tsm_rounds so matches are shorter").plan)
        self.assertIsNone(self.ask("tsm_rounds does what").plan)
        self.assertEqual(self.read("server.cfg"), SERVER_CFG.encode())

    def test_an_inline_comment_stays_with_its_line(self):
        self.assertEqual(self.service.index.entries["sv_maxspeed"].summary.rstrip("."), "fast")


class ByMeaning(Sandbox):
    """The search with the stand-in's numbers in place of a model's."""

    LONG_ONE = "hello there, my cousins came over yesterday evening and whenever one of them steps from the roof he is gone, it annoys us"

    def setUp(self):
        super().setUp()
        import fake_runtime
        self.sent = []
        outer = self

        class Fake:
            def embed(self, texts):
                outer.sent += texts
                return meaning.Embedder.embed(self, texts)

            def _request(self, method, path, body):
                return {"data": [{"index": i, "embedding": fake_runtime.vector(t)} for i, t in enumerate(body["input"])]}
        self.model = Fake()
        self.service.meaning.embedder_of = lambda: self.model

    def names(self, question, limit=6, kind=""):
        return [e.name for _, _, e in self.service.search_hits(question, limit, kind)]

    def test_finds_what_is_said_in_other_words(self):
        self.assertTrue(self.service.meaning.prepare(lambda _: None))
        self.assertIn("h9_realfall", self.names(self.LONG_ONE)[:2])
        self.assertTrue(self.service.by_meaning)
        self.assertNotIn("by its words only", agent.Agent(self.service).ask(self.LONG_ONE).text)
        self.assertTrue(all(self.service.find(n).kind == "command" for n in self.names(self.LONG_ONE, kind="command")))

    def test_nothing_is_still_nothing(self):
        self.service.meaning.prepare(lambda _: None)
        self.model._request = lambda method, path, body: {"data": [{"index": 0, "embedding": [0.0, 0.0, 0.0, 0.0, 0.0, -1.0]}]}
        self.assertEqual(self.names("how do I bake a chocolate cake"), [])

    def test_a_name_typed_out_stays_first(self):
        self.service.meaning.prepare(lambda _: None)
        self.assertEqual(self.names("tsm_rounds or falling from a roof")[0], "tsm_rounds")

    def test_a_description_is_read_once_and_again_when_it_changes(self):
        self.service.meaning.prepare(lambda _: None)
        self.assertGreater(len(self.sent), 3)
        del self.sent[:]
        again = Service(str(self.game), str(self.docs), lambda: self.model)
        again.refresh()
        again.meaning.prepare(lambda _: None)
        self.assertEqual(self.sent, [])
        path = self.docs / "CVARS.md"
        path.write_text(path.read_text() + "\n| `h9_brandnew` | `1` | shared | game.cpp | A brand new roof |\n")
        os.utime(path, (time.time() + 5, time.time() + 5))
        again.search_hits("roof")
        self.assertEqual([t for t in self.sent if t.startswith("search_document") and "brandnew" not in t], [])

    def test_a_damaged_file_or_a_server_that_fails_leaves_the_word_search(self):
        self.service.meaning.prepare(lambda _: None)
        path = self.service.meaning.path()
        path.write_bytes(path.read_bytes()[:-3])
        fresh = Service(str(self.game), str(self.docs), lambda: self.model)
        self.assertEqual(fresh.search_hits("fall damage")[0][2].name, "h9_realfall")
        self.assertFalse(fresh.by_meaning)

        def broken(texts):
            raise OSError("gone")
        self.model.embed = broken
        self.assertEqual(self.names("fall damage")[0], "h9_realfall")
        self.assertFalse(self.service.by_meaning)


class Mcp(Sandbox):
    def talk(self, calls):
        lines = [{"jsonrpc": "2.0", "id": 0, "method": "initialize", "params": {"protocolVersion": "2025-06-18"}},
                 {"jsonrpc": "2.0", "method": "notifications/initialized"}] + calls
        data = "".join(json.dumps(x) + "\n" for x in lines).encode()
        env = dict(os.environ, CVAR_AGENT_HOME=str(self.tmp / "home"))
        run = subprocess.run([sys.executable, "-B", str(TOOL / "cvar_agent.py"), "mcp", "--game", str(self.game), "--docs",
                              str(self.docs)], input=data, capture_output=True, timeout=60, env=env, **NO_WINDOW)
        self.assertEqual(run.returncode, 0, run.stderr)
        return {m["id"]: m for m in (json.loads(x) for x in run.stdout.decode().splitlines())}

    def call(self, mid, tool, **args):
        return {"jsonrpc": "2.0", "id": mid, "method": "tools/call", "params": {"name": tool, "arguments": args}}

    def test_list_search_get(self):
        got = self.talk([{"jsonrpc": "2.0", "id": 1, "method": "tools/list"},
                         self.call(2, "search_cvars", question="fall damage"), self.call(3, "get_cvar", name="tsm_rounds"),
                         self.call(4, "current_value", name="h9_realfall"), self.call(5, "index_status"),
                         self.call(6, "get_cvar"), self.call(7, "no_tool"), {"jsonrpc": "2.0", "id": 8, "method": "bogus"}])
        names = [t["name"] for t in got[1]["result"]["tools"]]
        self.assertEqual(names, ["search_cvars", "get_cvar", "read_doc", "current_value", "propose_change", "propose_undo",
                                 "apply_change", "index_status"])
        self.assertIn("h9_realfall", got[2]["result"]["content"][0]["text"])
        self.assertIn("default: \"9\"", got[3]["result"]["content"][0]["text"])
        self.assertIn("server.cfg:2", got[4]["result"]["content"][0]["text"])
        self.assertTrue(got[6]["result"]["isError"])
        self.assertIn("error", got[7])
        self.assertIn("error", got[8])

    def test_change_needs_the_plan_and_the_yes(self):
        server = mcp.tools(self.service)
        tool = {t.name: t.call for t in server}
        shown = tool["propose_change"]({"name": "h9_realfall", "value": "0"})
        plan_id = shown.split("plan_id: ")[1].split()[0]
        for answer in ("", "no", "maybe"):
            with self.assertRaises(ValueError):
                tool["apply_change"]({"plan_id": plan_id, "user_answer": answer})
        self.assertEqual(self.read("server.cfg"), SERVER_CFG.encode())
        tool["apply_change"]({"plan_id": plan_id, "user_answer": "yes"})
        self.assertIn(b"h9_realfall 0", self.read("server.cfg"))
        with self.assertRaises(ValueError):
            tool["apply_change"]({"plan_id": "made up", "user_answer": "yes"})
        over_wire = self.talk([self.call(1, "apply_change", plan_id=plan_id, user_answer="yes")])
        self.assertTrue(over_wire[1]["result"]["isError"])


class Page(Sandbox):
    def setUp(self):
        super().setUp()
        self.server = web.make_server(0, self.service, agent.Agent(self.service))
        self.port = self.server.server_address[1]
        thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)

    def request(self, method, path, body=None, headers=None, host=None):
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=20)
        try:
            conn.putrequest(method, path, skip_host=True)
            conn.putheader("Host", host or "127.0.0.1:%d" % self.port)
            data = b"" if body is None else json.dumps(body).encode()
            for k, v in (headers or {}).items():
                conn.putheader(k, v)
            conn.putheader("Content-Length", str(len(data)))
            conn.endheaders(data)
            resp = conn.getresponse()
            return resp.status, resp.read().decode()
        finally:
            conn.close()

    def test_only_its_own_page_may_order(self):
        status, page = self.request("GET", "/")
        self.assertEqual(status, 200)
        self.assertIn(self.server.token, page)
        good = {"X-Cvar-Token": self.server.token}
        self.assertEqual(self.request("GET", "/", host="evil.example:%d" % self.port)[0], 403)
        self.assertEqual(self.request("POST", "/api/undo", {})[0], 403)
        self.assertEqual(self.request("POST", "/api/undo", {}, {"X-Cvar-Token": "wrong"})[0], 403)
        self.assertEqual(self.request("POST", "/api/undo", {}, dict(good, Origin="http://evil.example"))[0], 403)
        self.assertEqual(self.request("POST", "/api/undo", {}, good, host="evil.example")[0], 403)

    def test_ask_then_yes_writes(self):
        good = {"X-Cvar-Token": self.server.token}
        shown = json.loads(self.request("POST", "/api/ask", {"question": "set h9_realfall 0"}, good)[1])
        self.assertTrue(shown["plan_id"])
        self.request("POST", "/api/apply", {"plan_id": shown["plan_id"], "answer": "no"}, good)
        self.assertEqual(self.read("server.cfg"), SERVER_CFG.encode())
        done = json.loads(self.request("POST", "/api/apply", {"plan_id": shown["plan_id"], "answer": "yes"}, good)[1])
        self.assertIn("Written", done["text"])
        self.assertIn(b"h9_realfall 0", self.read("server.cfg"))


def make_zip(path: Path, files: dict) -> Path:
    with zipfile.ZipFile(path, "w") as z:
        for name, data in files.items():
            z.writestr(name, data)
    return path


def pin(path: Path) -> tuple:
    data = path.read_bytes()
    return path.name, len(data), hashlib.sha256(data).hexdigest()


class Install(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="cvar_agent_test_"))
        self.addCleanup(shutil.rmtree, str(self.tmp), True)
        self.home = self.tmp / "home"
        self.home.mkdir()
        self.src = self.tmp / "src"
        self.src.mkdir()
        old = os.environ.get("CVAR_AGENT_HOME")
        os.environ["CVAR_AGENT_HOME"] = str(self.home)
        self.addCleanup(lambda: os.environ.__setitem__("CVAR_AGENT_HOME", old) if old else os.environ.pop("CVAR_AGENT_HOME", None))
        self.said = []
        (self.src / "model.gguf").write_bytes(b"not a model" * 100)
        name, size, sha = pin(self.src / "model.gguf")
        self.model = {"name": "stand-in", "file": name, "url": "https://invalid.invalid/model.gguf", "size": size, "sha256": sha}

    def install(self, archive: Path, runtime_pin=None, **more):
        return runtime.install(yes=True, from_dir=str(self.src), say=self.said.append,
                               artifacts=(runtime_pin or pin(archive), self.model), **more)

    def test_pins_are_whole(self):
        for name, size, sha in runtime.RUNTIME_FILES.values():
            self.assertRegex(sha, r"^[0-9a-f]{64}$")
            self.assertIn(runtime.BUILD, name)
            self.assertGreater(size, 10_000_000)
        self.assertRegex(runtime.MODEL["sha256"], r"^[0-9a-f]{64}$")
        self.assertRegex(runtime.MODEL["url"], r"^https://huggingface\.co/nomic-ai/.+/resolve/[0-9a-f]{40}/")
        self.assertTrue(runtime.RUNTIME_BASE.startswith("https://github.com/ggml-org/llama.cpp/releases/download/"))

    def test_asks_first_and_says_the_size(self):
        archive = make_zip(self.src / "rt.zip", {"llama-server.exe": "x", "llama-server": "x"})
        code = runtime.install(from_dir=str(self.src), say=self.said.append, ask=lambda _: "no", artifacts=(pin(archive), self.model))
        self.assertEqual(code, 1)
        self.assertIn("MB", "\n".join(self.said))
        self.assertFalse((self.home / "runtime").exists() or (self.home / "models").exists())

    def test_install_then_remove_only_what_it_made(self):
        archive = make_zip(self.src / "rt.zip", {"llama-server.exe": "x", "llama-server": "x", "ggml.dll": "y"})
        self.assertEqual(self.install(archive), 0, self.said)
        self.assertTrue(runtime.server_exe().is_file())
        self.assertTrue((self.home / "models" / "model.gguf").is_file())
        mine = self.home / "models" / "my-own.gguf"
        mine.write_bytes(b"the user's")
        (self.home / "data" / "settings.json").write_text("{}")
        self.assertEqual(runtime.remove(self.said.append), 0)
        self.assertTrue(mine.is_file())
        self.assertTrue((self.home / "data" / "settings.json").is_file())
        self.assertFalse((self.home / "runtime").exists())
        self.assertFalse((self.home / "models" / "model.gguf").exists())

    def test_wrong_hash_is_not_kept(self):
        archive = make_zip(self.src / "rt.zip", {"llama-server": "x"})
        name, size, sha = pin(archive)
        with self.assertRaises(ValueError):
            self.install(archive, (name, size, "0" * 64))
        left = [p for p in self.home.rglob("*") if p.is_file()]
        self.assertEqual(left, [])

    def test_archive_that_climbs_out_is_refused(self):
        for member in ("../evil.txt", "a/../../evil.txt", "/abs.txt", "c:/x.txt", "a\\..\\..\\evil.txt"):
            archive = make_zip(self.src / "rt.zip", {member: "x"})
            with self.assertRaises(ValueError, msg=member):
                runtime.extract(archive, self.tmp / "out")
            self.assertFalse((self.tmp / "evil.txt").exists())
            shutil.rmtree(str(self.tmp / "out"), ignore_errors=True)

    def test_tar_links_become_copies(self):
        path = self.src / "rt.tar.gz"
        with tarfile.open(path, "w:gz") as t:
            info = tarfile.TarInfo("top/libx.so.1.0")
            info.size = 4
            t.addfile(info, io.BytesIO(b"code"))
            for name, target in (("top/libx.so.1", "libx.so.1.0"), ("top/libx.so", "libx.so.1")):
                link = tarfile.TarInfo(name)
                link.type, link.linkname = tarfile.SYMTYPE, target
                t.addfile(link)
        made = runtime.extract(path, self.tmp / "out")
        self.assertEqual(sorted(made), ["libx.so", "libx.so.1", "libx.so.1.0"])
        for name in made:
            self.assertFalse((self.tmp / "out" / name).is_symlink())
            self.assertEqual((self.tmp / "out" / name).read_bytes(), b"code")
        bad = self.src / "bad.tar.gz"
        with tarfile.open(bad, "w:gz") as t:
            link = tarfile.TarInfo("top/x")
            link.type, link.linkname = tarfile.SYMTYPE, "../../outside"
            t.addfile(link)
        with self.assertRaises(ValueError):
            runtime.extract(bad, self.tmp / "out2")


class Processes(Sandbox):
    """start, status and stop with the stand-in in place of llama-server."""

    def test_start_answer_stop(self):
        port, web_port, said = free_port(), free_port(), []
        stand_in = [sys.executable, "-B", str(TOOL / "tests" / "fake_runtime.py")]
        os.environ["LLAMA_ARG_HOST"] = "0.0.0.0"
        self.addCleanup(os.environ.pop, "LLAMA_ARG_HOST", None)
        self.addCleanup(runtime.stop, said.append)
        code = runtime.start(str(self.game), str(self.docs), port, web_port, say=said.append, runtime_cmd=stand_in)
        self.assertEqual(code, 0, said)
        state = runtime.running()
        self.assertTrue(runtime.is_ours(state["model"]) and runtime.is_ours(state["web"]))
        log = (self.tmp / "home" / "data" / "logs" / "model.log").read_text()
        for option in ("--host 127.0.0.1", "--offline", "--no-ui", "--embedding"):
            self.assertIn(option, log)
        self.assertTrue((self.tmp / "home" / "models" / "meaning.bin").is_file(), said)
        reply = agent.Agent(self.service).ask("how many rounds wins a match")
        self.assertIn("tsm_rounds", reply.text)
        self.assertNotIn("by its words only", reply.text)
        with self.assertRaises(OSError):                        # the wrong key is refused
            meaning.Embedder(port, "wrong").embed(["x"])
        runtime.status(said.append)
        self.assertIn("running", "\n".join(said))
        runtime.start(str(self.game), str(self.docs), port, web_port, say=said.append, runtime_cmd=stand_in)
        self.assertEqual(runtime.running()["model"]["pid"], state["model"]["pid"])
        self.assertEqual(runtime.stop(said.append), 0)
        for name in ("model", "web"):
            self.assertFalse(runtime.is_ours(state[name]), name)
        self.assertEqual(runtime.running(), {})

    def test_stop_leaves_another_program_alone(self):
        sleeper = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"], **NO_WINDOW)
        self.addCleanup(sleeper.wait)
        self.addCleanup(sleeper.kill)
        time.sleep(0.3)
        exe, created = runtime.identity(sleeper.pid)
        data = self.tmp / "home" / "data"
        data.mkdir(parents=True, exist_ok=True)
        for rec in ({"pid": sleeper.pid, "exe": exe, "created": created - 1, "port": 1},
                    {"pid": sleeper.pid, "exe": exe + "x", "created": created, "port": 1}):
            (data / "server.json").write_text(json.dumps({"model": rec}))
            said = []
            runtime.stop(said.append)
            self.assertIn("left alone", "\n".join(said))
            self.assertIsNone(sleeper.poll())


class Terminal(Sandbox):
    """The colours and frames of core/look.py."""

    CODES = re.compile(r"\x1b\[[\d;]*[A-Za-z]")

    def test_painting_changes_no_word(self):
        for text in (self.service.search_text("fall damage"), self.service.get_text("h9_realfall"), self.service.current_text("h9_realfall"),
                     self.service.plan_set("h9_realfall", "0").text(), self.service.status_text()):
            painted = look.Look(True, 60).paint(text)
            self.assertIn("\x1b[", painted)
            self.assertEqual(self.CODES.sub("", painted).split(), text.split())
            self.assertEqual(look.Look(False, 60).paint(text), text)

    def test_long_descriptions_stay_in_the_window(self):
        text = "h9_x [cvar, server]\n    " + "many short words " * 30 + "\n    source: CVARS.md:1"
        rows = self.CODES.sub("", look.Look(True, 60).paint(text)).split("\n")
        self.assertLessEqual(max(map(len, rows)), 60)
        self.assertTrue(all(r.startswith("    ") for r in rows[1:]))

    def test_report_opens_the_issues_page_and_shows_the_address(self):
        import contextlib
        from unittest import mock
        for opened in (True, False):
            said = io.StringIO()
            with mock.patch("webbrowser.open", return_value=opened) as browser, contextlib.redirect_stdout(said), \
                    mock.patch("builtins.input", side_effect=["report an issue", "quit"]):
                cvar_agent.chat(self.service, look.Look(False))
            browser.assert_called_once_with("https://github.com/2cwldys/HAVOC-NINE/issues")
            self.assertIn("https://github.com/2cwldys/HAVOC-NINE/issues", said.getvalue())

    def test_a_pipe_or_no_color_stays_plain(self):
        class Screen(io.StringIO):
            def isatty(self):
                return True
        self.assertFalse(look.can_colour(io.StringIO()))
        os.environ["NO_COLOR"] = "1"
        self.addCleanup(os.environ.pop, "NO_COLOR", None)
        self.assertFalse(look.can_colour(Screen()))


class Scripts(unittest.TestCase):
    NAMES = ("run", "install", "remove", "start", "stop", "status", "chat")

    def test_each_has_both_forms_with_right_line_ends(self):
        for name in self.NAMES:
            cmd, sh = (TOOL / (name + ".cmd")).read_bytes(), (TOOL / (name + ".sh")).read_bytes()
            self.assertEqual(cmd.count(b"\n"), cmd.count(b"\r\n"), name)
            self.assertNotIn(b"\r", sh, name)
            self.assertTrue(sh.startswith(b"#!/bin/sh\n"), name)

    def test_they_delete_and_kill_nothing_themselves(self):
        forbidden = re.compile(r"(^|[&|(])\s*@?(del|erase|rmdir|rd|rm|taskkill|kill|pkill|start|powershell|pwsh|curl|wget)\b", re.M)
        for name in self.NAMES:
            for ext in (".cmd", ".sh"):
                lines = (TOOL / (name + ext)).read_text().lower().splitlines()
                code = "\n".join(ln for ln in lines if not ln.lstrip().startswith(("rem ", "#", "echo ")))
                self.assertIsNone(forbidden.search(code), name + ext)

    def test_ascii_sources_and_no_home_paths(self):
        for p in TOOL.rglob("*"):
            if p.is_file() and p.suffix in (".py", ".cmd", ".sh", ".txt", ".md", ".json"):
                if p.relative_to(TOOL).parts[0] in ("data", "runtime", "models"):
                    continue
                data = p.read_bytes()
                self.assertTrue(all(b < 128 for b in data), p.name)
                self.assertNotRegex(data.decode(), r"C:\\Users\\[A-Za-z]|/home/[a-z]+/")

    def run_script(self, name, *args):
        home = tempfile.mkdtemp(prefix="cvar_agent_test_")
        self.addCleanup(shutil.rmtree, home, True)
        env = dict(os.environ, CVAR_AGENT_HOME=home, H9_NOPAUSE="1")
        if os.name == "nt":
            cmd = ["cmd", "/d", "/c", str(TOOL / (name + ".cmd"))] + list(args)
        else:
            cmd = ["sh", str(TOOL / (name + ".sh"))] + list(args)
        return subprocess.run(cmd, capture_output=True, timeout=120, env=env, stdin=subprocess.DEVNULL, **NO_WINDOW)

    def test_stop_status_remove_on_a_clean_folder(self):
        for name, word in (("stop", b"Nothing was started"), ("status", b"not installed"), ("remove", b"Removed 0")):
            got = self.run_script(name)
            self.assertEqual(got.returncode, 0, got.stdout + got.stderr)
            self.assertIn(word, got.stdout)

    def test_install_without_a_yes_downloads_nothing(self):
        got = self.run_script("install")
        self.assertEqual(got.returncode, 1, got.stdout + got.stderr)
        self.assertIn(b"Nothing downloaded", got.stdout)


@unittest.skipIf(repo_root() is None, "the documents of a checkout are not here")
class Questions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.service = Service()
        cls.service.refresh()

    def score(self, name):
        data = json.loads((TOOL / "tests" / name).read_text())
        first, five, missed = 0, 0, []
        for question, expected in data["questions"]:
            names = [e.name for _, _, e in self.service.searcher.search(question, 5)]
            first += bool(names) and names[0] in expected
            five += any(n in expected for n in names)
            if not any(n in expected for n in names):
                missed.append(question)
        total = len(data["questions"])
        print("\n  %s: right first %d/%d, among five %d/%d, missed: %s" % (name, first, total, five, total, missed))
        return data, first, five, total

    def test_development_questions(self):
        data, first, five, total = self.score("questions.json")
        self.assertGreaterEqual(total, 25)
        self.assertGreaterEqual(five, total - 2)          # a floor under what was measured, to catch a step back
        self.assertGreaterEqual(first, total * 2 // 3)
        for question in data["nothing"]:
            self.assertEqual(self.service.searcher.search(question, 3), [], question)

    def test_commands_with_arguments_are_known(self):
        for name in ("h9_weather_set", "h9_weather_map", "h9_weather_info", "arp_goto"):
            self.assertEqual(self.service.index.entries[name].kind, "command", name)
        for question in ("how do I set the weather to something else", "how do I change the weather", "make it rain"):
            self.assertEqual(self.service.searcher.search(question, 5)[0][2].name, "h9_weather_set", question)

    def test_long_messages(self):
        for question, expected in (
                ("hey so me and my friends are playing roleplay tonight and everybody keeps dying when they jump off buildings, it's "
                 "really annoying, is there any way to make it so that falling doesn't hurt you", ["arp_falldamage", "h9_realfall"]),
                ("I'm trying to record a video and the crosshair in the middle of the screen is in the way, can I make it smaller",
                 ["crosshair"]),
                ("I have a pretty old laptop and the game stutters a lot, is there something that limits the fps to a lower number",
                 ["fps_max"]),
                ("the people in roleplay get hungry so fast that I spend the whole evening buying food instead of doing missions, "
                 "I would like hunger to go away", ["arp_hunger_enabled"])):
            names = [e.name for _, _, e in self.service.searcher.search(question, 5)]
            self.assertTrue(set(names) & set(expected), (question, names))

    def test_held_out_questions(self):
        self.score("questions_holdout.json")              # reported, never tuned on: no bar to tune towards

    def test_every_expected_cvar_exists(self):
        for name in ("questions.json", "questions_holdout.json"):
            for _, expected in json.loads((TOOL / "tests" / name).read_text())["questions"]:
                for cvar in expected:
                    self.assertIn(cvar, self.service.index.entries)


if __name__ == "__main__":
    unittest.main()
