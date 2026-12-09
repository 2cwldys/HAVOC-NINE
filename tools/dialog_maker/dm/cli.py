"""The command line: ops.py's functions, with their arguments in the table's order. ASCII only."""
from __future__ import annotations

import json
import os
import re
import sys

from dm import VERSION, ops

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def usage() -> str:
    o = ["h9dialog %s" % VERSION, "", "    h9dialog [--stories FOLDER] [--game FOLDER] COMMAND ...", "",
         "    window [STORY]                   the window (run.cmd, run.sh)",
         "    mcp                              the MCP server, over stdin and stdout", "    talk STORY [CHARACTER]           play, typed command by command"]
    for name, words, has, need in ops.TABLE:
        args = " ".join(("%s" if k in need else "[%s]") % (k.upper() if has[k]["type"] != "boolean" else "--" + k) for k in has)
        o.append("    %-32s %s" % ((name.replace("_", "-") + " " + args).strip(), words.split(". ")[0].split(": ")[0].rstrip(".")))
    o += ["", "VALUE, SOURCE, ANSWERS and CHARACTER are JSON, @FILE for what a file holds, or - for stdin. COMMANDS: the same, or use clerk; answer 1",
          "--stories: the stories folder beside this program when left out. --game: the folder with ts in it, or its ts folder; for install and uninstall."]
    return "\n".join(o)


def value(word: str, kind: str, key: str):
    if kind == "string":
        return word
    if word == "-":
        word = sys.stdin.read()
    elif word.startswith("@"):
        with open(word[1:], "r", encoding="utf-8") as f:
            word = f.read()
    if key == "commands" and not word.lstrip().startswith("["):
        return [c.strip() for c in word.replace(";", "\n").splitlines() if c.strip()]
    try:
        return json.loads(word)
    except json.JSONDecodeError as e:
        raise ValueError("%s: line %d: %s" % (key, e.lineno, e.msg))


def talk(desk: ops.Desk, story: str, character: dict) -> None:
    from dm import play as P
    p = P.Play(desk.sound(story), desk.names, P.Character(**character))
    print("NPCs: %s. Commands: %s. An empty line ends it." % (", ".join(p.s["npcs"]), " ".join(P.COMMANDS)))
    while True:
        try:
            row = input("> ").strip()
        except EOFError:
            return
        if not row:
            return
        for r in p.command("answer " + row if row.isdigit() else row)[1:]:
            print(re.sub(r"^TALK (page )?", "", r))


def main(argv: list) -> int:
    stories, game, rest, over = os.path.join(HERE, "stories"), None, [], False
    argv = list(argv)
    while argv:
        a = argv.pop(0)
        if a in ("--stories", "--game"):
            if not argv:
                print(a + " needs a folder", file=sys.stderr)
                return 2
            if a == "--stories":
                stories = argv.pop(0)
            else:
                game = argv.pop(0)
        elif a == "--over":
            over = True
        elif a == "--version":
            print(VERSION)
            return 0
        else:
            rest.append(a)
    if not rest or rest[0] in ("help", "-h", "--help", "/?"):
        print(usage())
        return 0
    desk = ops.Desk(stories, game)
    name, words = rest[0].replace("-", "_"), rest[1:]
    try:
        if name == "mcp":
            from dm import mcp
            mcp.serve(desk)
            return 0
        if name == "window":
            from ui import app
            app.main(desk, words[0] if words else "")
            return 0
        if name == "talk" and words:
            talk(desk, words[0], value(words[1], "object", "character") if len(words) > 1 else {})
            return 0
        row = next((r for r in ops.TABLE if r[0] == name), None)
        if not row:
            print("there is no command %s. h9dialog help lists them" % rest[0], file=sys.stderr)
            return 2
        keys = [k for k in row[2] if row[2][k]["type"] != "boolean"]
        if len(words) > len(keys):
            raise ValueError("%s takes: %s" % (rest[0], " ".join(k.upper() for k in keys) or "nothing"))
        args = {k: value(w, row[2][k]["type"], k) for k, w in zip(keys, words)}
        if over:
            args["over"] = True
        said = ops.run(desk, name, args)
        print(said)
        return 1 if name == "check" and not said.splitlines()[-1].startswith("0 errors") else 0
    except (ValueError, TypeError, OSError) as e:
        print("h9dialog: %s" % e, file=sys.stderr)
        return 1
