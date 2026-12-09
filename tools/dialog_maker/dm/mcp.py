"""The maker as an MCP server over stdio: the functions of ops.py as tools. It writes to the story folder and the game folder it was started
with, and nowhere else; no tool takes a path. ASCII only."""
from __future__ import annotations

from dm import VERSION, ops
from dm import mcp_protocol as M

INSTRUCTIONS = ("Makes stories for HAVOC 9's adventure and roleplay maps: NPCs, branching dialogue, quests and missions. Call guide first. Then new_story, "
                "set_quest, set_place, set_npc, set_line, check, play, build. Call install only when the person asks for it to go into the game.")


def tools(desk: ops.Desk) -> list:
    out = []
    for name, words, has, need in ops.TABLE:
        schema = {"type": "object", "properties": has, "required": need, "additionalProperties": False}
        out.append(M.Tool(name, words, schema, lambda args, name=name: ops.run(desk, name, args)))
    return out


def serve(desk: ops.Desk) -> None:
    M.serve(tools(desk), {"name": "h9-dialog-maker", "version": VERSION}, INSTRUCTIONS)
