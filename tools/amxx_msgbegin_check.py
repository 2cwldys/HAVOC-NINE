#!/usr/bin/env python3
"""amxx_msgbegin_check.py -- finds plugin sends that AMX Mod X refuses, or never makes, under Metamod-R (docs\\PITFALLS.txt, 2).

    python tools/amxx_msgbegin_check.py [FILE_OR_FOLDER ...]     (default: the plugin sources H9 builds)
    python tools/amxx_msgbegin_check.py --self-test

Metamod-R records the user messages the game DLL (reTS mp.dll) registers, and nothing else: a message a plugin registers itself
(engfunc(EngFunc_RegUserMsg, ...)) or one a Metamod plugin registers (msscript's MSInv) reaches the engine around it. So:

  1. AMX Mod X's message_begin (and emessage_begin, message_begin_f, emessage_begin_f) refuses any id above 63 that Metamod-R did
     not record: "Plugin called message_begin with an invalid message id (81)", run time error 10, and nothing is sent. A message
     the plugin registered itself must be begun with fakemeta's engfunc(EngFunc_MessageBegin, dest, id, Float:{0.0, 0.0, 0.0}, to);
     write_byte & co. and message_end work after it as usual.
  2. get_user_msgid("Name") answers 0 for a name the game DLL never registers, so whatever it guards never runs. Ask the engine
     instead: engfunc(EngFunc_RegUserMsg, "Name", -1) hands back the number the name already has (and registers it if nobody has).

FAILS (exit 1) on a message_begin-family call whose id is a variable set from EngFunc_RegUserMsg (in the file or an include of its
own folder), or from get_user_msgid of a name reTS\\dlls never registers, or such a get_user_msgid call in place; and on every
get_user_msgid of such a name. The game DLL's names are read from REG_USER_MSG("...") in reTS\\dlls. Standard library only.
"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SOURCES = [  # the plugin sources H9 builds and ships, each with its include folder
    "AMXMODX/plugins",
    "src",
    "H9ApolloRP/base/addons/amxmodx/scripting",
    "H9XASH/ts/addons/amxmodx/scripting",
]
# never built for The Specialists (H9ApolloRP\ORIGIN.txt: ARP_CS, ARP_TFC and ARP_BCompat are not built)
SKIP = {"ARP_CS.sma", "ARP_TFC.sma", "ARP_BCompat.sma"}
# AMX Mod X's own includes: stocks for other games' messages, not H9's
STOCK_INC = {"amxmisc.inc", "cstrike.inc", "dodfun.inc", "dodx.inc", "ns.inc", "tfcx.inc", "esf.inc", "message_stocks.inc"}

BEGIN = re.compile(r"\b(e?message_begin(?:_f)?)\s*\(")
REGISTER = re.compile(r"\b(\w+)\s*=\s*engfunc\s*\(\s*EngFunc_RegUserMsg\s*,\s*\"(\w+)\"")
LOOKUP_SET = re.compile(r"\b(\w+)\s*=\s*get_user_msgid\s*\(\s*\"(\w+)\"\s*\)")
LOOKUP = re.compile(r"get_user_msgid\s*\(\s*\"(\w+)\"\s*\)")
INCLUDE = re.compile(r"#include\s*[<\"]([\w./\\]+?)(?:\.inc)?[>\"]")


def strip_comments(s):
    """Comments and strings' insides out, line breaks kept (so line numbers stay); a string's quotes and a message name stay."""
    out, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if s.startswith("//", i):
            j = s.find("\n", i)
            i = n if j < 0 else j
        elif s.startswith("/*", i):
            j = s.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * s.count("\n", i, j))
            i = j
        elif c == '"':
            j = i + 1
            while j < n and s[j] != '"' and s[j] != "\n":
                j += 2 if s[j] in "\\^" else 1
            out.append(s[i:j + 1])
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def game_messages(root=ROOT):
    names = set()
    for dirpath, _, files in os.walk(os.path.join(root, "reTS", "dlls")):
        for f in files:
            if f.endswith((".cpp", ".h")):
                with open(os.path.join(dirpath, f), encoding="utf-8", errors="replace") as h:
                    names.update(re.findall(r"REG_USER_MSG\s*\(\s*\"(\w+)\"", h.read()))
    return names


def args_of(text, open_paren):
    """The top-level arguments of the call whose ( is at open_paren, and the index after its )."""
    depth, start, args, i = 0, open_paren + 1, [], open_paren
    while i < len(text):
        c = text[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                args.append(text[start:i].strip())
                return args, i + 1
        elif c == "," and depth == 1:
            args.append(text[start:i].strip())
            start = i + 1
        elif c == '"':
            j = text.find('"', i + 1)
            i = j if j > 0 else i
        i += 1
    return args, len(text)


def own_includes(path, text, seen=None):
    """The .inc files of the plugin's own folder (and its include\\) it includes, recursively; AMX Mod X's stock ones left out."""
    seen = set() if seen is None else seen
    folder = os.path.dirname(path)
    for name in INCLUDE.findall(text):
        base = os.path.basename(name.replace("\\", "/")) + ".inc"
        if base in STOCK_INC:
            continue
        for cand in (os.path.join(folder, base), os.path.join(folder, "include", base),
                     os.path.join(os.path.dirname(folder), base)):
            cand = os.path.normpath(cand)
            if os.path.isfile(cand) and cand not in seen:
                seen.add(cand)
                with open(cand, encoding="latin-1") as h:
                    own_includes(cand, strip_comments(h.read()), seen)
                break
    return seen


def check_text(path, text, game, extra_regs=None):
    """Findings for one source: (line, message)."""
    code = strip_comments(text)
    regs = dict(extra_regs or {})
    for m in REGISTER.finditer(code):
        regs[m.group(1)] = m.group(2)
    unknown = {}
    for m in LOOKUP_SET.finditer(code):
        if m.group(2) not in game:
            unknown[m.group(1)] = m.group(2)
    found = []
    line = lambda pos: code.count("\n", 0, pos) + 1
    for m in LOOKUP.finditer(code):
        if m.group(1) not in game:
            found.append((line(m.start()), 'get_user_msgid("%s"): the game DLL never registers it, so this is 0 under Metamod-R; '
                          'use engfunc(EngFunc_RegUserMsg, "%s", -1)' % (m.group(1), m.group(1))))
    for m in BEGIN.finditer(code):
        prev = code[max(0, m.start() - 40):m.start()]
        if re.search(r"\b(native|forward|stock)\s+$", prev) or re.search(r"\bnative\s+\w*:?\s*$", prev):
            continue
        args, _ = args_of(code, m.end() - 1)
        if len(args) < 2:
            continue
        msg = args[1]
        why = None
        if msg in regs:
            why = "%s is %s, which this plugin registers itself" % (msg, regs[msg])
        elif msg in unknown:
            why = "%s is %s, which the game DLL never registers" % (msg, unknown[msg])
        else:
            lm = LOOKUP.search(msg)
            if lm and lm.group(1) not in game:
                why = "%s, which the game DLL never registers" % lm.group(1)
        if why:
            found.append((line(m.start()), "%s(..., %s, ...): %s; AMX Mod X refuses it (\"invalid message id\"): begin it with "
                          "engfunc(EngFunc_MessageBegin, ...)" % (m.group(1), msg, why)))
    return sorted(found)


def check_file(path, game):
    with open(path, encoding="latin-1") as h:
        text = h.read()
    regs = {}
    for inc in own_includes(path, strip_comments(text)):
        with open(inc, encoding="latin-1") as h:
            for m in REGISTER.finditer(strip_comments(h.read())):
                regs[m.group(1)] = m.group(2)
    return check_text(path, text, game, regs)


def targets(args):
    out = []
    for a in args or [os.path.join(ROOT, s) for s in SOURCES]:
        if os.path.isfile(a):
            out.append(a)
            continue
        for f in sorted(os.listdir(a)):  # the folder and its include\ only: not tests, testsuite or other games' folders
            if f.endswith(".sma") and f not in SKIP:
                out.append(os.path.join(a, f))
        inc = os.path.join(a, "include")
        if os.path.isdir(inc):
            out += [os.path.join(inc, f) for f in sorted(os.listdir(inc)) if f.endswith(".inc") and f not in STOCK_INC]
    return out


def self_test():
    game = {"TSFade", "ScreenShake"}
    bad = 0

    def expect(name, src, n):
        nonlocal bad
        got = check_text(name, src, game)
        ok = len(got) == n
        bad += not ok
        print("%-4s %s (%d finding(s), expected %d)" % ("ok" if ok else "FAIL", name, len(got), n))
        for g in got if not ok else []:
            print("       line %d: %s" % g)

    expect("own message with message_begin", 'new g_msg;\npublic plugin_precache() { g_msg = engfunc(EngFunc_RegUserMsg, "H9X", -1); }\n'
           'f(id) { message_begin(MSG_ONE, g_msg, _, id); write_byte(1); message_end(); }', 1)
    expect("own message with EngFunc_MessageBegin", 'new g_msg;\npublic plugin_precache() { g_msg = engfunc(EngFunc_RegUserMsg, "H9X", -1); }\n'
           'f(id) { engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id); write_byte(1); message_end(); }', 0)
    expect("game message with message_begin", 'new g_fade;\npublic plugin_init() { g_fade = get_user_msgid("TSFade"); }\n'
           'f(id) { message_begin(MSG_ONE, g_fade, _, id); message_end(); }', 0)
    expect("a name the game never registers", 'new g_ms;\nf(id) { g_ms = get_user_msgid("MSInv"); }', 1)
    expect("in place, a name the game never registers", 'f(id) { message_begin(MSG_ONE, get_user_msgid("MSInv"), _, id); }', 2)
    expect("emessage_begin of an own message", 'new m;\ng() { m = engfunc(EngFunc_RegUserMsg, "H9Y", 3); }\nf() { emessage_begin(MSG_ALL, m); }', 1)
    expect("temp entities and commented-out code", 'f() { message_begin(MSG_BROADCAST, SVC_TEMPENTITY); }\n'
           '// message_begin(MSG_ONE, g_msg, _, id)\n/* g_msg = engfunc(EngFunc_RegUserMsg, "H9Z", -1) */', 0)
    print("self-test: %s" % ("PASS" if not bad else "%d FAILED" % bad))
    return 1 if bad else 0


def main(argv):
    if "--self-test" in argv:
        return self_test()
    game = game_messages()
    if not game:
        print("no REG_USER_MSG found under reTS\\dlls: cannot tell the game's messages")
        return 1
    total = 0
    files = targets([a for a in argv if not a.startswith("--")])
    for path in files:
        for ln, msg in check_file(path, game):
            total += 1
            print("%s:%d: %s" % (os.path.relpath(path, ROOT), ln, msg))
    print("amxx_msgbegin_check: %d file(s), %d game message name(s), %d finding(s)" % (len(files), len(game), total))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
