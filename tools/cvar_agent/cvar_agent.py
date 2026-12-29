#!/usr/bin/env python3
"""The HAVOC 9 cvar helper: find, explain and change the game's cvars. README.txt is for people, AGENTS.md for AI agents.

    cvar_agent.py chat                       talk to it in the terminal
    cvar_agent.py search <question>          find cvars and commands
    cvar_agent.py get <name>                 one cvar's full entry
    cvar_agent.py current <name>             what the game's configs set it to
    cvar_agent.py read <file> [line]         a passage of a document
    cvar_agent.py set <name> <value>         show the change, write it after "yes"   [--map NAME] [--file ts/x.cfg]
    cvar_agent.py undo                       take back the last change
    cvar_agent.py mcp                        the MCP server (stdio)
    cvar_agent.py install | remove           the local model (optional)
    cvar_agent.py start | stop | status      the model server and the page on 127.0.0.1
    cvar_agent.py report                     report an issue: opens the GitHub page
    cvar_agent.py use <game folder>          remember which game folder to work on

Python 3.9 or newer, nothing else to install. ASCII only.
"""
from __future__ import annotations

import argparse
import sys
import webbrowser

sys.dont_write_bytecode = True

from core import agent as agent_mod  # noqa: E402
from core import configs, runtime  # noqa: E402
from core.meaning import running_embedder  # noqa: E402
from core.look import Look  # noqa: E402
from core.paths import as_game_root, save_setting  # noqa: E402
from core.service import Service  # noqa: E402


ISSUES = "https://github.com/2cwldys/HAVOC-NINE/issues"


def report(look: Look) -> int:
    """Opens the page in the user's browser. Nothing of the chat goes along; the address is shown for when no browser opens."""
    try:
        opened = webbrowser.open(ISSUES)
    except (OSError, webbrowser.Error):
        opened = False
    look.show("The issues page opens in your browser. \"New issue\" there reports one (a GitHub account is needed)." if opened
              else "No browser could be opened. Report an issue on this page (a GitHub account is needed):")
    look.show("  " + ISSUES)
    return 0


def confirm_and_apply(service: Service, plan, look: Look) -> int:
    look.show(plan.text())
    try:
        answer = look.ask("write it?", "Type yes to write it: ")
    except EOFError:
        answer = ""
    if answer.strip().lower() != "yes":
        service.plans.pop(plan.id, None)
        look.show("Nothing was written.")
        return 1
    look.show(service.apply(plan.id))
    return 0


def chat(service: Service, look: Look) -> int:
    helper = agent_mod.Agent(service)
    look.banner(running_embedder() is not None)
    while True:
        try:
            q = look.ask().strip()
        except (EOFError, KeyboardInterrupt):
            print()
            return 0
        if not q:
            continue
        if q.lower() in ("quit", "exit"):
            return 0
        try:
            if q.lower() in ("report", "report issue", "report an issue"):
                report(look)
                continue
            if q.lower() == "status":
                look.show(service.status_text())
                continue
            reply = helper.ask(q)
            if reply.text:
                look.show(reply.text)
            if reply.plan:
                confirm_and_apply(service, reply.plan, look)
        except configs.Refused as e:
            print("Not done: %s" % e)
        except (OSError, ValueError) as e:
            print("Something went wrong: %s" % e)


def parser() -> argparse.ArgumentParser:
    shared = argparse.ArgumentParser(add_help=False)
    shared.add_argument("--game", default=argparse.SUPPRESS, help="the game folder (the one that holds ts)")
    shared.add_argument("--docs", default=argparse.SUPPRESS, help="the folder with CVARS.md and docs")
    p = argparse.ArgumentParser(prog="cvar_agent", parents=[shared], description="HAVOC 9 cvar helper")
    sub = p.add_subparsers(dest="command", required=True)

    def add(name, what):
        return sub.add_parser(name, parents=[shared], help=what)

    add("search", "find cvars and commands").add_argument("words", nargs="+")
    add("ask", "one question, answered as in the chat").add_argument("words", nargs="+")
    add("get", "one full entry").add_argument("name")
    add("current", "values in the configs").add_argument("name")
    r = add("read", "a passage of a document")
    r.add_argument("file")
    r.add_argument("line", nargs="?", type=int, default=1)
    r.add_argument("count", nargs="?", type=int, default=30)
    s = add("set", "change a cvar, after your yes")
    s.add_argument("name")
    s.add_argument("value")
    s.add_argument("--map", default="")
    s.add_argument("--file", default="")
    for name, what in (("undo", "take back the last change"), ("chat", "terminal chat"), ("mcp", "MCP server on stdio"),
                       ("report", "report an issue: opens the GitHub page"),
                       ("remove", "delete what install made"), ("stop", "stop what start started"), ("status", "what is installed and running")):
        add(name, what)
    w = add("web", "the page, in this window")
    w.add_argument("--port", type=int, default=runtime.WEB_PORT)
    i = add("install", "get the local model (asks first)")
    i.add_argument("--yes", action="store_true", help="do not ask")
    i.add_argument("--from", dest="from_dir", default="", help="a folder that already holds the downloads")
    st = add("start", "model server and page in the background")
    st.add_argument("--port", type=int, default=runtime.MODEL_PORT)
    st.add_argument("--web-port", type=int, default=runtime.WEB_PORT)
    st.add_argument("--no-model", action="store_true")
    st.add_argument("--no-web", action="store_true")
    add("use", "remember a game folder").add_argument("folder")
    return p


def main(argv=None) -> int:
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(errors="replace")
    a = parser().parse_args(argv)
    look = Look()
    game, docs = getattr(a, "game", None), getattr(a, "docs", None)
    try:
        if a.command == "install":
            return runtime.install(a.yes, a.from_dir, say=look.show)
        if a.command == "remove":
            return runtime.remove(look.show)
        if a.command == "stop":
            return runtime.stop(look.show)
        if a.command == "start":
            return runtime.start(game, docs, a.port, a.web_port, not a.no_model, not a.no_web, say=look.show)
        if a.command == "report":
            return report(look)
        if a.command == "use":
            root = as_game_root(a.folder)
            if root is None:
                print("%s is not a game folder: it has no ts\\liblist.gam" % a.folder)
                return 1
            save_setting("game", str(root))
            print("game folder: %s" % root)
            return 0
        if a.command == "mcp":
            from core import mcp
            mcp.run(game, docs)
            return 0
        if a.command == "web":
            from core import web
            web.run(a.port, game, docs)
            return 0
        if a.command == "status":
            runtime.status(look.show)
            look.show(Service(game, docs).status_text())
            return 0
        service = Service(game, docs)
        service.refresh()
        if a.command == "search":
            look.show(service.search_text(" ".join(a.words)))
        elif a.command == "ask":
            reply = agent_mod.Agent(service).ask(" ".join(a.words))
            if reply.text:
                look.show(reply.text)
            if reply.plan:
                return confirm_and_apply(service, reply.plan, look)
        elif a.command == "get":
            look.show(service.get_text(a.name))
        elif a.command == "current":
            look.show(service.current_text(a.name))
        elif a.command == "read":
            look.show(service.read_text(a.file, a.line, a.count))
        elif a.command == "set":
            return confirm_and_apply(service, service.plan_set(a.name, a.value, a.file, a.map), look)
        elif a.command == "undo":
            return confirm_and_apply(service, service.plan_undo(), look)
        elif a.command == "chat":
            return chat(service, look)
        return 0
    except (ValueError, OSError) as e:        # configs.Refused is a ValueError
        print("Not done: %s" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main())
