#!/usr/bin/env python3
"""Lists every AMX Mod X text call a Strategy map can reach, and what carries it to the player (docs/STRATEGY.txt 15.10c).

    python tools/st_hudtext_check.py [--list] [--root <repo>]

The plugins are those H9XASH's configs/plugins.ini loads, read from H9XASH/ts/addons/amxmodx/scripting. Each text call
(client_print, client_print_color, set_hudmessage / show_hudmessage / ShowSyncHudMsg, the dhud ones, h9vgui_notice*) is one of:
  NOTICE     - Strategy's plugins: inside st_notify's own fallback (ts_strategy note_one), or in the branch a game WITHOUT the
               popups takes (after st_notify_progress / st_notify_has / note_status said no): an H9 game never sees it.
  ROUTED     - a shared plugin's line: on a Strategy map the client's router (client.dll item 241) draws it as a notice (chat and
               centre lines) or an H9 panel (HUD texts).
  OFF        - a plugin that does nothing on a Strategy map (its mode is another), with the reason below.
  REMAINING  - Strategy's own plugins printing raw text to every game: the list to drive to zero.
Text menus (show_menu, menu_display) and MOTD windows (show_motd) are listed apart (MENU): they are windows, not text popups.
Exit 1 while anything is REMAINING (not in the ALLOW list below with its reason).

THE ONE WINDOW (the owner: "duplicate old vgui and the new vgui, so you have to go through the same menus twice"). A menu of Strategy's
own plugins (show_menu, menu_display, h9vgui_show_menu, h9vgui_menu_send; not a clear, show_menu(id, 0, ...)) must be the old menu only
for a game without the Strategy window: its function asks the one decision first (st_menu_has, st_menu_open, has_window or open_window,
before the call), or says in a "// st-window: fallback -- <why>" line inside it why every way in has asked it already. Any other is UNGATED,
and fails the check as REMAINING does.

THE NEW LOOK. An h9vgui menu (h9vgui_show_menu, h9vgui_menu_send) is drawn in Strategy's own look by the H9 game (reTS cl_dll h9_panel_v2.h),
so its mark may also say that the window has no page for it. AMX Mod X's own (show_menu, menu_display) is the old text menu: its mark must
begin "only", the claim that no H9 game with the window ever gets it. Any other is OLDLOOK, and fails the check too.
"""
import os
import re
import sys

STRATEGY = re.compile(r"^(ts_strategy|st_[a-z_]+)$")

# Plugins that do nothing on a Strategy map, and why (each checked against its source when it was added here).
OFF = {
    "ts_assault": "Assault's mode: claims h9_as_ maps only",
    "ts_ctf": "capture the flag: claims ctf maps only",
    "ts_survival": "survival mode: its own maps only",
    "ts_mechwarrior": "the mech mode: its own maps only",
    "H9_RpMode": "the roleplay switch: roleplay maps only",
    "tsrp_roambots": "roleplay bots: roleplay maps only",
}
OFF_PREFIX = (("ARP_", "Apollo RP: roleplay maps only"),)

# Strategy's own raw text calls kept on purpose: "<plugin>:<a piece of the line>" -> reason.
ALLOW = {
    "st_menu:h9vgui_notice_bar(id, \"aim\"": "the health plaque of the AI soldier looked at: the one a player gets too (tsm_hover_plaque), drawn by the H9 game in its own look",
    "st_menu:show_hudmessage(id, \"%s\", text)": "the same plaque for a game without H9's windows (the else of h9vgui_supported)",
}

CALL = re.compile(r"\b(client_print_color|client_print|set_dhudmessage|show_dhudmessage|set_hudmessage|show_hudmessage|ShowSyncHudMsg|"
                  r"h9vgui_notice_bar|h9vgui_notice|show_menu|menu_display|show_motd)\s*\(")
MENU = {"show_menu", "menu_display", "show_motd"}
# set_hudmessage only sets the next one up: the show call is the one counted
SETTERS = {"set_hudmessage", "set_dhudmessage"}
GUARDS = ("st_notify_progress(", "st_notify_has(", "note_status(")
# the one window: a Strategy plugin's menu is the old menu only where the game has no Strategy window
WINDOW_MENU = re.compile(r"\b(show_menu|menu_display|h9vgui_show_menu|h9vgui_menu_send)\s*\(")
WINDOW_CLEAR = re.compile(r"\bshow_menu\s*\(\s*\w+\s*,\s*0\s*,")
WINDOW_GUARDS = ("st_menu_has(", "st_menu_open(", "has_window(", "open_window(")
WINDOW_MARK = "// st-window: fallback --"
OLD_MENU = re.compile(r"\b(show_menu|menu_display)\s*\(")


def plugins(root):
    ini = os.path.join(root, "H9XASH", "ts", "addons", "amxmodx", "configs", "plugins.ini")
    out = []
    for line in open(ini, encoding="utf-8", errors="replace"):
        line = line.split(";")[0].strip()
        if line.endswith(".amxx"):
            out.append(line.split()[0][:-5])
    return out


def strip_comments(src):
    """the source with comments and strings' insides blanked, line for line"""
    out, i, n = [], 0, len(src)
    mode = None
    while i < n:
        c = src[i]
        if mode is None:
            if src.startswith("//", i):
                mode = "line"
                out.append("  ")
                i += 2
                continue
            if src.startswith("/*", i):
                mode = "block"
                out.append("  ")
                i += 2
                continue
            out.append(c)
            if c == '"':
                mode = "str"
        elif mode == "line":
            if c == "\n":
                mode = None
                out.append(c)
            else:
                out.append(" ")
        elif mode == "block":
            if src.startswith("*/", i):
                mode = None
                out.append("  ")
                i += 2
                continue
            out.append(c if c == "\n" else " ")
        elif mode == "str":
            if c == "^" and i + 1 < n:
                out.append("  ")
                i += 2
                continue
            if c == '"' or c == "\n":
                out.append(c)
                mode = None
            else:
                out.append(" ")
        i += 1
    return "".join(out)


FUNC = re.compile(r"^(?:public\s+|stock\s+)?(?:[A-Za-z_]+:)?([A-Za-z_][A-Za-z0-9_]*)\s*\([^;]*\)\s*$")


def classify(name, raw):
    code = strip_comments(raw)
    lines = code.split("\n")
    rawlines = raw.split("\n")
    func_at = []  # the function each line is in
    cur = ""
    for l in lines:
        m = FUNC.match(l)
        if m and not l.startswith(("\t", " ")):
            cur = m.group(1)
        func_at.append(cur)
    found = []
    if STRATEGY.match(name):
        marked = {func_at[i]: r.split(WINDOW_MARK, 1)[1].strip() for i, r in enumerate(rawlines) if WINDOW_MARK in r and func_at[i]}
        for ln, l in enumerate(lines):
            if not WINDOW_MENU.search(l) or WINDOW_CLEAR.search(l):
                continue
            fn = func_at[ln]
            asked = False
            for back in range(ln - 1, -1, -1):
                if asked or func_at[back] != fn:
                    break
                asked = any(g in lines[back] for g in WINDOW_GUARDS)
            old = OLD_MENU.search(l) and not asked and fn in marked and not marked[fn].startswith("only")
            found.append(("OLDLOOK" if old else ("WINDOW" if asked or fn in marked else "UNGATED"), ln + 1, rawlines[ln].strip()))
    for ln, l in enumerate(lines):
        for m in CALL.finditer(l):
            fn = m.group(1)
            if fn in SETTERS:
                continue
            text = rawlines[ln].strip()
            if fn in MENU:
                found.append(("MENU", ln + 1, text))
                continue
            if not STRATEGY.match(name):
                off = OFF.get(name) or next((r for p, r in OFF_PREFIX if name.startswith(p)), None)
                found.append(("OFF" if off else "ROUTED", ln + 1, text))
                continue
            # Strategy's own: the notices' own fallback, or a branch after a guard in the same function
            if name == "ts_strategy" and func_at[ln] in ("note_one",):
                found.append(("NOTICE", ln + 1, text))
                continue
            guarded = False
            for back in range(ln - 1, max(-1, ln - 30), -1):
                if func_at[back] != func_at[ln]:
                    break
                if any(g in lines[back] for g in GUARDS):
                    guarded = True
                    break
            if guarded:
                found.append(("NOTICE", ln + 1, text))
                continue
            allowed = next((r for k, r in ALLOW.items() if k.split(":", 1)[0] == name and k.split(":", 1)[1] in text), None)
            found.append(("ALLOWED" if allowed else "REMAINING", ln + 1, text))
    return found


def self_test():
    """the classes on small made-up plugins: a test that fails when the rules break"""
    src = "\n".join([
        "public a(id)",
        "{",
        "\tclient_print(id, print_chat, \"[STRATEGY] raw\");",
        "\t// client_print(id, print_chat, \"a comment\");",
        "\tnew s[] = \"client_print(id) in a string\";",
        "}",
        "b(id)",
        "{",
        "\tif (!st_notify_progress(id, 0, 0, 0, -1, 0.5, \"x\"))",
        "\t{",
        "\t\tset_hudmessage(255, 0, 0, -1.0, 0.5);",
        "\t\tshow_hudmessage(id, \"x\");",
        "\t}",
        "\tshow_menu(id, 1, \"m\");",
        "}",
        "c(id)",
        "{",
        "\tclient_print(id, print_center, \"after a function\");",
        "}",
    ])
    got = [k for k, _, _ in classify("st_test", src) if k not in ("WINDOW", "UNGATED", "OLDLOOK")]
    assert got == ["REMAINING", "NOTICE", "MENU", "REMAINING"], got
    # the one window: a menu with no question first is UNGATED; one after st_menu_open, or in a marked function, or a clear, is not
    win = "\n".join([
        "a(id)", "{", "\tshow_menu(id, 1, \"m\");", "}",
        "b(id)", "{", "\tif (st_menu_live() && st_menu_open(id, 1))", "\t{", "\t\treturn;", "\t}", "\tmenu_display(id, m, 0);", "}",
        "c(id)", "{", "\t// st-window: fallback -- the window has no page for it", "\th9vgui_show_menu(id, 1, t, -1, \"x\", \"y\", \"z\");", "}",
        "d(id)", "{", "\tshow_menu(id, 0, \"^n\", 1);", "}",
    ])
    assert [k for k, _, _ in classify("st_test", win) if k in ("WINDOW", "UNGATED")] == ["UNGATED", "WINDOW", "WINDOW"]
    # a text menu whose mark does not claim that no window game gets it is the old look; one that does is not
    look = "a(id)\n{\n\t// st-window: fallback -- %s\n\tshow_menu(id, 1, \"m\");\n}\n"
    assert [[k for k, _, _ in classify("st_test", look % w) if k in ("WINDOW", "OLDLOOK")] for w in ("the window has no page for it", "only after it refused")] == [
        ["OLDLOOK"], ["WINDOW"]]
    assert not [k for k, _, _ in classify("ts_matchmode", win) if k in ("WINDOW", "UNGATED")]
    assert [k for k, _, _ in classify("ts_matchmode", src)] == ["ROUTED", "ROUTED", "MENU", "ROUTED"]
    assert [k for k, _, _ in classify("ARP_Core", src)] == ["OFF", "OFF", "MENU", "OFF"]
    core = "note_one(id)\n{\n\tclient_print(id, print_chat, \"%s\", d);\n}\n"
    assert [k for k, _, _ in classify("ts_strategy", core)] == ["NOTICE"]
    print("st_hudtext_check: self-test passed")
    return 0


def main():
    if "--self-test" in sys.argv:
        return self_test()
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if "--root" in sys.argv:
        root = sys.argv[sys.argv.index("--root") + 1]
    show = "--list" in sys.argv
    src_dir = os.path.join(root, "H9XASH", "ts", "addons", "amxmodx", "scripting")
    totals = {}
    remaining = []
    missing = []
    for name in plugins(root):
        path = os.path.join(src_dir, name + ".sma")
        if not os.path.exists(path):
            missing.append(name)
            continue
        for kind, ln, text in classify(name, open(path, encoding="utf-8", errors="replace").read()):
            totals[kind] = totals.get(kind, 0) + 1
            if kind in ("REMAINING", "UNGATED", "OLDLOOK"):
                remaining.append("%s %s.sma:%d: %s" % (kind, name, ln, text[:140]))
            elif show:
                print("  %-9s %s.sma:%d: %s" % (kind, name, ln, text[:120]))
    order = ["REMAINING", "UNGATED", "OLDLOOK", "WINDOW", "ALLOWED", "NOTICE", "ROUTED", "OFF", "MENU"]
    print("st_hudtext_check: " + ", ".join("%s %d" % (k, totals.get(k, 0)) for k in order) +
          ("; %d plugin(s) without source here: %s" % (len(missing), " ".join(missing)) if missing else ""))
    for r in remaining:
        print("  " + r)
    return 1 if remaining else 0


if __name__ == "__main__":
    sys.exit(main())
