"""The MCP server (stdio): any MCP client finds, reads and changes the game's cvars through these tools. ASCII only."""
from __future__ import annotations

from core import mcp_protocol as P
from core.service import Service

INSTRUCTIONS = (
    "The cvars and console commands of HAVOC 9 (a Xash3D / GoldSrc game mod), read from its own documents and configs. Search first "
    "(search_cvars), then read the entry (get_cvar). Name only cvars these tools returned, with their source file and line; when "
    "nothing is found, say so. To change a value: propose_change shows the change, you show that text to the user, and only after "
    "the user says yes call apply_change with its plan_id. Never call apply_change on your own.")


def tools(service: Service) -> list:
    text = {"type": "string"}
    number = {"type": "integer"}

    def obj(props, required=()):
        return {"type": "object", "properties": props, "required": list(required), "additionalProperties": False}

    def propose_change(a):
        value = a["value"]
        if isinstance(value, (int, float)) and not isinstance(value, bool):
            value = str(value)                       # a client may send 0 rather than "0"
        plan = service.plan_set(str(a["name"]), value, str(a.get("file") or ""), str(a.get("map") or ""))
        return "%s\n\nNothing is written yet. plan_id: %s\nShow this to the user. Call apply_change only after the user says yes." \
            % (plan.text(), plan.id)

    def propose_undo(a):
        plan = service.plan_undo()
        return "%s\n\nNothing is written yet. plan_id: %s\nShow this to the user. Call apply_change only after the user says yes." \
            % (plan.text(), plan.id)

    def apply_change(a):
        if str(a.get("user_answer", "")).strip().lower() != "yes":
            raise ValueError("not written: the user's answer must be yes (ask the user, then pass user_answer \"yes\")")
        return service.apply(str(a["plan_id"]))

    return [
        P.Tool("search_cvars", "Find cvars and console commands by a plain question or words (\"how do I turn off fall damage\"). "
               "Gives short entries with their source file and line, and matching passages of the documents.",
               obj({"question": text, "limit": number, "kind": {"type": "string", "enum": ["", "cvar", "command"]}}, ["question"]),
               lambda a: service.search_text(str(a["question"]), a.get("limit") or 6, str(a.get("kind") or ""))),
        P.Tool("get_cvar", "One cvar's or command's full entry: default, what it does, who may set it, where it is set, sources.",
               obj({"name": text}, ["name"]), lambda a: service.get_text(str(a["name"]))),
        P.Tool("read_doc", "Read a passage of a document or config named in a search result (file and first line).",
               obj({"file": text, "line": number, "count": number}, ["file"]),
               lambda a: service.read_text(str(a["file"]), a.get("line") or 1, a.get("count") or 30)),
        P.Tool("current_value", "What the game folder's config files set a cvar to now, file by file.",
               obj({"name": text}, ["name"]), lambda a: service.current_text(str(a["name"]))),
        P.Tool("propose_change", "Show what setting a cvar would change in the game's configs. Writes nothing. map: put it in that "
               "map's config only. file: a .cfg under ts to use instead of the usual one.",
               obj({"name": text, "value": text, "map": text, "file": text}, ["name", "value"]), propose_change),
        P.Tool("propose_undo", "Show how the newest change made by this tool would be taken back. Writes nothing.",
               obj({}), propose_undo),
        P.Tool("apply_change", "Write a change shown by propose_change or propose_undo. Only after the user said yes to it.",
               obj({"plan_id": text, "user_answer": {"type": "string", "description": "the user's own answer; must be yes"}},
                   ["plan_id", "user_answer"]), apply_change),
        P.Tool("index_status", "Which documents and game folder are read, and what is missing.", obj({}),
               lambda a: service.status_text()),
    ]


def run(game=None, docs=None) -> None:
    service = Service(game, docs)
    service.refresh()
    P.serve(tools(service), {"name": "h9-cvar-agent", "version": "1.0"}, INSTRUCTIONS)
