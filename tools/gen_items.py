#!/usr/bin/env python3
"""gen_items.py -- the catalogue of Apollo RP's items as H9 runs them, rebuilt from the sources: docs\\ARP_ITEMS.txt is written by it.

    python gen_items.py                         prints a summary (the plugin order, the counts, what no NPC sells, the oddities it found)
    python gen_items.py --doc FILE              writes the catalogue as docs\\ARP_ITEMS.txt (ASCII, CRLF)
    python gen_items.py --json FILE             writes the data (both numberings, the guns, every role's NPCs and stock) as JSON
    python gen_items.py --facts                 checks the facts the "what it does" lines rest on against the plugin sources (exit 1 when one no longer holds)
    python gen_items.py --root D:\\Downloads\\TSM   another checkout of the repository

Read only: it reads the sources, it runs no game and writes only the file you name. Sources (all under --root):
    H9XASH\\ts\\addons\\amxmodx\\configs\\plugins.ini                      the order the server loads the ARP plugins in (build.bat's ARP_TARGETS must agree)
    H9ApolloRP\\base\\addons\\amxmodx\\scripting\\ARP_*.sma, include\\*.inc  the ARP_RegisterItems of the plugins plugins.ini lists (ARP_HungerMod, ARP_Items, ARP_JailMod, ARP_TalkArea, ARP_TS,
                                                                           ARP_H9Ships, ARP_Inventory with ApolloRP_H9Gear.inc, ARP_Siege, ARP_Uniforms, ARP_H9Trash, ARP_H9Shielding,
                                                                           ARP_H9Turrets, ARP_H9Cloak, ARP_H9Mech, ARP_H9Lockpick, ARP_H9Craft, ARP_H9Stalls, ARP_H9Mining,
                                                                           ARP_H9Carry): the calls, the
                                                                           tables the loops read, the switches that guard them; the gun tables of ARP_TS
    H9ApolloRP\\base\\addons\\amxmodx\\configs\\arp\\arp.cfg               the switches (arp_h9_water, arp_h9_ships ...) and the numbers the lines of the catalogue quote; a cvar it does not set has its plugin's default
    H9ApolloRP\\base\\addons\\amxmodx\\configs\\arp\\uniforms.ini          ARP_Uniforms' items: one a section
    H9ApolloRP\\base\\addons\\amxmodx\\configs\\arp\\crafting*.ini         ARP_H9Craft's items: crafting.ini's [benches], the [items] of crafting.ini and of each bench's crafting_<word>.ini
    H9ApolloRP\\base\\addons\\amxmodx\\configs\\arp\\crystals.ini          what ARP_H9Mining's crystals say they fetch and whether they are contraband
    H9ApolloRP\\base\\addons\\amxmodx\\scripting\\ARP_NPCs.sma              how npcs.ini is read (the order of its keywords, the name -> item rule)
    H9ApolloRP\\base\\addons\\amxmodx\\configs\\arp\\maps\\<map>\\npcs.ini      the shops of h9_tsrp_hive and h9_tsrp_newbyzantium
    H9XASH\\ts\\addons\\amxmodx\\scripting\\include\\tsconst.inc              the names of TS's weapon numbers
    H9ApolloRP\\base\\addons\\amxmodx\\scripting\\include\\ApolloRP_TS.inc   the number of TS weapons
    src\\build.bat                                                          ARP_TARGETS: the plugins it appends to plugins.ini that plugins.ini does not list yet

The item numbers are the ARP core's item ids: the order ARP_RegisterItem is called in, from 1. The core calls the forward ARP_RegisterItems in its precache and
AMX Mod X runs a forward in the order the plugins are loaded, so the number is the plugin order (plugins.ini) and, inside a plugin, the order of its calls.
Then THE LATE STEP: a plugin with a function late_items() (ARP_H9Craft: the benches of [benches] marked ", late" and their files' [items]; ARP_H9Mining: the ores)
calls it from the forward ARP_RegisterLateItems, which the core runs right after ARP_RegisterItems, so those items take the numbers after every item of the forward,
again in plugin order.
ARP_Items and ARP_JailMod register Tape, Rope and Cuffs only while arp_h9_restraints is 1 (read from arp.cfg), so the catalogue has two numberings: R1 (the shipped
setting) and R0.
"""
import argparse
import hashlib
import json
import os
import re
import sys
import textwrap

DEFAULT_ROOT = r"D:\Downloads\TSM"
SCRIPTING = os.path.join("H9ApolloRP", "base", "addons", "amxmodx", "scripting")
MAPDIR = os.path.join("H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp", "maps")
MAPS = ("h9_tsrp_hive", "h9_tsrp_newbyzantium")
MAP_SHORT = {"h9_tsrp_hive": "hive", "h9_tsrp_newbyzantium": "NB"}
PLUGINS_INI = os.path.join("H9XASH", "ts", "addons", "amxmodx", "configs", "plugins.ini")
TSCONST = os.path.join("H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "tsconst.inc")
BUILD_BAT = os.path.join("src", "build.bat")
DESC_LEN = 63          # the core keeps get_string(3, Description, 63)
NAME_LEN = 32          # and get_string(1, Name, 32)
ARP_CFG = os.path.join("H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp", "arp.cfg")
INCLUDES = os.path.join(SCRIPTING, "include")
UNIFORMS_INI = r"H9ApolloRP\base\addons\amxmodx\configs\arp\uniforms.ini"
CONFIGS_ARP = os.path.join("H9ApolloRP", "base", "addons", "amxmodx", "configs", "arp")
CRAFTING_INI = os.path.join(CONFIGS_ARP, "crafting.ini")


class GenError(Exception):
    pass


# ---------------------------------------------------------------------------------------------------------------------------------------------------- reading
def read_text(path):
    with open(path, "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


def md5_of(path):
    with open(path, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


def strip_source(text):
    """Pawn source without its comments (// and /* */) and without `#if 0 ... #endif` blocks; strings and character constants kept; every line break kept."""
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "^" else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        else:
            out.append(c)
            i += 1
    lines = "".join(out).split("\n")
    keep, depth = [], 0
    for ln in lines:
        s = ln.strip()
        if depth:
            if s.startswith("#if"):
                depth += 1
            elif s.startswith("#endif"):
                depth -= 1
            keep.append("")
            continue
        if re.match(r"#if\s+0\b", s):
            depth = 1
            keep.append("")
            continue
        keep.append(ln)
    if depth:
        raise GenError("an unterminated #if 0")
    return "\n".join(keep)


def unescape(lit):
    """A Pawn string literal ("..." with ^ as the escape character) as text."""
    assert lit[0] == '"' and lit[-1] == '"', lit
    body = lit[1:-1]
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c == "^" and i + 1 < len(body):
            d = body[i + 1]
            out.append({"n": "\n", "t": "\t", "^": "^", '"': '"', "'": "'"}.get(d, d))
            i += 2
        else:
            out.append(c)
            i += 1
    s = "".join(out)
    if any(ord(ch) > 127 for ch in s):
        raise GenError("a non-ASCII character in a string: %r" % s)
    return s


def match_close(s, open_idx):
    """index of the bracket that closes the one at open_idx (strings and character constants skipped)"""
    pairs = {"(": ")", "{": "}", "[": "]"}
    stack = [pairs[s[open_idx]]]
    i = open_idx + 1
    while i < len(s):
        c = s[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < len(s) and s[j] != c:
                j += 2 if s[j] == "^" else 1
            i = j + 1
            continue
        if c in pairs:
            stack.append(pairs[c])
        elif c in ")}]":
            if c != stack[-1]:
                raise GenError("unbalanced brackets near %r" % s[max(0, i - 40):i + 10])
            stack.pop()
            if not stack:
                return i
        i += 1
    raise GenError("no closing bracket")


def split_args(s):
    args, depth, cur, i = [], 0, [], 0
    while i < len(s):
        c = s[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < len(s) and s[j] != c:
                j += 2 if s[j] == "^" else 1
            cur.append(s[i:j + 1])
            i = j + 1
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        if c == "," and depth == 0:
            args.append("".join(cur).strip())
            cur = []
        else:
            cur.append(c)
        i += 1
    args.append("".join(cur).strip())
    return args


def func_body(src, header_re):
    m = re.search(header_re, src)
    if not m:
        raise GenError("no function matching %s" % header_re)
    j = src.find("{", m.end())
    if j < 0:
        raise GenError("no body after %s" % header_re)
    return src[j + 1:match_close(src, j)]


def int_table(src, name):
    """the integers of `new name[...] = { ... }` (comments already stripped), in order"""
    m = re.search(r"new\s+" + re.escape(name) + r"\s*\[[^\]]*\]\s*=\s*\{", src)
    if not m:
        raise GenError("no table " + name)
    j = src.find("{", m.start())
    body = src[j + 1:match_close(src, j)]
    return [int(x) for x in re.findall(r"-?\d+", body)]


# ---------------------------------------------------------------------------------------------------------------------------------------------------- sources
class Sources:
    def __init__(self, root):
        self.root = root
        self.raw = {}
        self.code = {}
        self.off = []            # items whose switch is 0 in arp.cfg: they are not registered

    def path(self, rel):
        return os.path.join(self.root, rel)

    def plugin(self, name):
        if name not in self.raw:
            p = self.path(os.path.join(SCRIPTING, name + ".sma"))
            self.raw[name] = read_text(p)
            self.code[name] = strip_source(self.raw[name])
        return self.code[name]

    def include(self, name):
        key = "include:" + name
        if key not in self.code:
            p = self.path(os.path.join(INCLUDES, name + ".inc"))
            self.code[key] = strip_source(read_text(p)) if os.path.exists(p) else ""
        return self.code[key]

    def plugin_all(self, name):
        """the plugin's code and the code of the include files of the scripting folder it uses (one level)"""
        key = "all:" + name
        if key not in self.code:
            src = self.plugin(name)
            self.code[key] = src + "\n" + "\n".join(self.include(n) for n in re.findall(r"(?m)^\s*#include\s*<(\w+)>", src))
        return self.code[key]

    def file(self, rel):
        return read_text(self.path(rel))


def plugin_order(S):
    """the ARP plugins in the order the server loads them: the ones plugins.ini lists, in its order, then the ones of build.bat's ARP_TARGETS that plugins.ini does not list yet
    (build.bat appends a plugin to the end of plugins.ini when it deploys it). The listed plugins must come in the order of ARP_TARGETS. Returns (order, not_listed)."""
    listed = []
    for ln in S.file(PLUGINS_INI).split("\n"):
        s = ln.split(";")[0].strip()
        m = re.match(r"(ARP_\w+)\.amxx$", s)
        if m:
            listed.append(m.group(1))
    bat = S.file(BUILD_BAT)
    m = re.search(r'set "ARP_TARGETS=([^"]*)"', bat)
    if not m:
        raise GenError("no ARP_TARGETS in build.bat")
    targets = m.group(1).split()
    # the game loads plugins.ini in its own order, and that order numbers the items; build.bat only appends what it does not list
    not_listed = [t for t in targets if t not in listed]
    return listed + not_listed, not_listed


# ---------------------------------------------------------------------------------------------------------------------------------------------------- registrations
UNI_MAX = 12
UNI_DEFAULT_DESC = "A uniform. Use it to put it on."
UNI_FACTION = {"msr": "msr", "1": "msr", "middle sea republic": "msr", "republic": "msr", "ins": "ins", "2": "ins", "insurrection": "ins", "insurgent": "ins",
               "pro": "pro", "3": "pro", "proletarians": "pro", "proletarian": "pro"}


def parse_uniforms(S):
    """the uniforms of uniforms.ini as ARP_Uniforms keeps them: a section is kept when it has a name (32 characters, no |), a faction and models and no uniform of that name above it
    (custom clothing needs neither, a space suit no faction but a male and a female line); at most UNI_MAX. Each is a dict: name, description (63 characters), faction msr, ins or pro,
    anyone 0 or 1, custom, space."""
    out = []
    state = dict(cur=None)

    def close():
        c = state["cur"]
        state["cur"] = None
        if c is None:
            return
        if not c["name"] or "|" in c["name"] or (c["custom"] and c["space"]) or (not c["custom"] and not c["space"] and c["faction"] is None) or (not c["custom"] and not c["models"]):
            return
        if c["space"] and not (c["male"] and c["female"]):
            return
        if c["custom"] or c["space"]:
            c["anyone"] = 0
        if any(o["name"].lower() == c["name"].lower() for o in out):
            return
        if not c["description"]:
            c["description"] = UNI_DEFAULT_DESC
        out.append(c)

    for ln in S.file(UNIFORMS_INI).split("\n"):
        s = ln.strip()
        if not s or s[0] in ";#" or s.startswith("//"):
            continue
        if s[0] == "[":
            close()
            pos = s.find("]")
            if pos < 2 or len(out) >= UNI_MAX:
                continue
            state["cur"] = dict(name=s[1:pos].strip()[:32], description="", faction=None, anyone=0, custom=0, space=0, job="", models="", male="", female="")
            continue
        c = state["cur"]
        if c is None:
            continue
        pos = s.find("=")
        if pos < 1:
            continue
        key, value = s[:pos].strip().lower(), s[pos + 1:].strip()
        if key == "description":
            c["description"] = value[:63]
        elif key == "faction":
            c["faction"] = UNI_FACTION.get(value.lower())
        elif key == "anyone":
            c["anyone"] = 1 if str_to_num(value) else 0
        elif key == "custom":
            c["custom"] = 1 if str_to_num(value) else 0
        elif key == "space":
            c["space"] = 1 if str_to_num(value) else 0
        elif key in ("models", "male", "female", "job"):
            c[key] = value
    close()
    return out


def craft_ini_line(raw):
    """ARP_H9Craft's ini_line(): the line trimmed, without its comment (a ; at its start, or one after a space or a tab, outside double quotes)"""
    line = raw[:255].strip()
    quoted = False
    for i, c in enumerate(line):
        if c == '"':
            quoted = not quoted
        elif c == ";" and not quoted and (i == 0 or line[i - 1] in " \t"):
            line = line[:i]
            break
    return line.strip()


def craft_lines(S, rel):
    """the lines of one of ARP_H9Craft's files as ini_line gives them; [] when the file is not there (the plugin logs it and goes on)"""
    p = S.path(rel)
    return [craft_ini_line(ln) for ln in read_text(p).split("\n")] if os.path.exists(p) else []


def craft_kinds(S, late=None):
    """the kinds of bench of crafting.ini's [benches] as ARP_H9Craft's kinds_read keeps them: [(word, item name)]; Crafting Bench (craft) when it keeps none.
    [benches] always comes from configs\\arp\\crafting.ini, never from a map's own copy. late True or False: only the kinds marked ", late" (the late step) or the others."""
    src = S.plugin("ARP_H9Craft")
    most = int(re.search(r"#define\s+KINDS\s+(\d+)", src).group(1))
    m = re.search(r'g_KWord\[0\]\s*=\s*"(\w+)"\s*g_KName\[0\]\s*=\s*"([^"]+)"', src)
    if not m:
        raise GenError("ARP_H9Craft: no Crafting Bench to fall back on in kinds_read")
    kinds, here = [], False
    for line in craft_lines(S, CRAFTING_INI):
        if line.startswith("["):
            here = line.lower() == "[benches]"
            continue
        at = line.find("=")
        if not here or at < 1:
            continue
        word, value = line[:min(39, at)].strip().lower(), line[at + 1:].strip()
        name, _, model = value.partition(",")
        model, _, mark = model.partition(",")
        name, model, mark = name.strip(), model.strip(), mark.strip()
        if (name and model and len(word) < 16 and len(name) < 33 and word != "any" and all(w.lower() != word for w, n, l in kinds) and len(kinds) < most
                and all(c.isalnum() or c == "_" for c in word) and mark.lower() in ("", "late")):
            kinds.append((word, name, bool(mark)))
    kinds = kinds or [(m.group(1), m.group(2), False)]
    return [(w, n) for w, n, l in kinds if late is None or l == late]


def craft_materials(S, prior, late=False):
    """ARP_H9Craft's items_read: the [items] of crafting.ini and then of each kind's crafting_<word>.ini (configs\\arp, never a map's copy), in that order: [(name, about)].
    late: items_read(true), the files of the kinds marked ", late" alone; else crafting.ini and the files of the others.
    A name is the text before the = (32 characters at most), the about the text after it (127); a name an item has already (any case: ARP_ItemByKey) is left out,
    and so is any after the first 64. prior: the names registered before, in lower case."""
    src = S.plugin("ARP_H9Craft")
    body = func_text(src, "items_from")
    for rg in (r'if\(ARP_ItemByKey\(name\) > 0\)', r'else if\(\+\+made <= 64\) ARP_RegisterItem\(name,"_Material",about,0\)', r'here = bool:equali\(line,"\[items\]"\)',
               r'copy\(name,min\(32,at\),line\) copy\(about,charsmax\(about\),line\[at \+ 1\]\)'):
        if not re.search(rg, body):
            raise GenError("ARP_H9Craft's items_from no longer reads [items] the way this generator does: %s" % rg)
    out, seen = [], set(prior)
    for rel in ([] if late else [CRAFTING_INI]) + [os.path.join(CONFIGS_ARP, "crafting_%s.ini" % w) for w, n in craft_kinds(S, late)]:
        here = False
        for line in craft_lines(S, rel):
            if line.startswith("["):
                here = line.lower() == "[items]"
                continue
            at = line.find("=")
            if not here or at < 1:
                continue
            name, about = line[:min(32, at)].strip(), line[at + 1:][:127].strip()
            if not name or "#" in name:
                raise GenError("%s: an [items] line ARP_H9Craft would not register as a plain item: %s" % (rel, line))
            if name.lower() in seen:
                continue
            if len(out) < 64:
                out.append((name, about))
                seen.add(name.lower())
    return out


def cfg_value(S, name, default):
    """what h9_cfg_num(name, default) answers: the last line of arp.cfg for the cvar (the number its second word starts with), else the default"""
    value = default
    for ln in S.file(ARP_CFG).split("\n"):
        s = ln.strip()
        if not s or s[0] in "/;":
            continue
        w = amx_parse(s)
        if w and w[0].lower() == name.lower():
            value = str_to_num(w[1]) if len(w) > 1 else 0
    return value


def cvar_default(S, plugin, name):
    """the value register_cvar gives the cvar in the plugin (text), for a cvar arp.cfg does not set"""
    m = re.search(r'register_cvar\s*\(\s*"' + re.escape(name) + r'"\s*,\s*"([^"]*)"', S.plugin_all(plugin))
    return m.group(1) if m else None


def cvar_text(S, plugin, name):
    """the value of a cvar as the server runs it: the last line of arp.cfg for it, else the plugin's default"""
    value = None
    for ln in S.file(ARP_CFG).split("\n"):
        s = ln.strip()
        if not s or s[0] in "/;":
            continue
        w = amx_parse(s)
        if w and w[0].lower() == name.lower():
            value = w[1] if len(w) > 1 else ""
    return value if value is not None else cvar_default(S, plugin, name)


def find_table(src, name):
    """`new [const] name[..]..[..] = { ... }` of a plugin (comments already stripped): a list of strings, or, when the rows are braces, a list of tuples of strings"""
    m = re.search(r"new\s+(?:const\s+)?" + re.escape(name) + r"\s*(?:\[[^\]]*\]\s*)+=\s*\{", src)
    if not m:
        raise GenError("no table " + name)
    j = src.find("{", m.end() - 1)
    body = src[j + 1:match_close(src, j)]
    lit = r'"(?:[^"^]|\^.)*"'
    if "{" in body:
        return [tuple(unescape(x) for x in re.findall(lit, row.group(1))) for row in re.finditer(r"\{((?:[^{}\"]|" + lit + r")*)\}", body)]
    return [unescape(x) for x in re.findall(lit, body)]


def loop_count(src, body, call_start, var):
    """how many times the `for(new var;var < N;var++)` that holds the call at call_start runs: N is a number, a #define or `sizeof table`"""
    for fm in reversed(list(re.finditer(r"for\s*\(\s*new\s+(\w+)\s*(?:=\s*0\s*)?;\s*(\w+)\s*<\s*([^;]+?)\s*;\s*(\w+)\s*\+\+\s*\)", body[:call_start]))):
        if not (fm.group(1) == fm.group(2) == fm.group(4) == var):
            continue
        between = body[fm.end():call_start]
        if ";" in between or "}" in between:
            continue
        bound = fm.group(3).strip()
        if re.fullmatch(r"\d+", bound):
            return int(bound)
        ms = re.fullmatch(r"sizeof\s+(\w+)", bound)
        if ms:
            return len(find_table(src, ms.group(1)))
        md = re.search(r"#define\s+" + re.escape(bound) + r"\s+(\d+)", src)
        if md:
            return int(md.group(1))
        raise GenError("the bound of the loop over %s is %r: not a number, a #define or sizeof" % (var, bound))
    raise GenError("no `for(new %s;%s < N;%s++)` holds the registration at hand" % (var, var, var))


def define_text(src, arg):
    """an argument that is the name of a `#define NAME "text"` is the text"""
    if re.fullmatch(r"[A-Z][A-Z_0-9]*", arg):
        m = re.search(r'(?m)^\s*#define\s+' + arg + r'\s+(\"(?:[^\"^]|\^.)*\")\s*$', src)
        if m:
            return m.group(1)
    return arg


def registration_body(src):
    """the body of `public ARP_RegisterItems()`: in braces, or one statement with no braces (up to the next declaration at column 0)"""
    m = re.search(r"public\s+ARP_RegisterItems\s*\(\s*\)", src)
    k = m.end()
    while src[k] in " \t\r\n":
        k += 1
    if src[k] == "{":
        return src[k + 1:match_close(src, k)]
    nl = src.find("\n", m.end())
    mm = re.compile(r"(?m)^[^\s{}]").search(src, nl + 1)
    return src[m.end():mm.start() if mm else len(src)]


COND_RETURN = re.compile(r'if\s*\(\s*!\s*h9_cfg_num\s*\(\s*"(\w+)"\s*,\s*(-?\d+)\s*\)\s*\)\s*return\b')
# on an adventure map (TeamAdventure(): arp_h9_adventure_on) ARP_TS registers only with arp_h9_gear or arp_h9_adventure_guns; the two roleplay maps are no adventure map
ADVENTURE_GUARD = re.compile(r'if\s*\(\s*TeamAdventure\(\)\s*&&\s*!\s*h9_cfg_num\s*\(\s*"\w+"\s*,\s*-?\d+\s*\)\s*&&\s*!\s*h9_cfg_num\s*\(\s*"\w+"\s*,\s*-?\d+\s*\)\s*\)\s*return')
COND_IF = re.compile(r'if\s*\(\s*h9_cfg_num\s*\(\s*"(\w+)"\s*,\s*(-?\d+)\s*\)\s*\)')


def parse_registrations(S, plugin, prior=(), late=False):
    """ARP_RegisterItem calls of one plugin's ARP_RegisterItems (in the plugin or in an include it uses), in order. The forms it reads:
    a call with literal arguments; the table registration of ARP_TS (TSWeaponNames, expanded row by row); the loops of ARP_Uniforms (uniforms.ini), ARP_H9Shielding (g_Name[c], g_Desc[c])
    and ARP_H9Trash (g_Junk[i][0], g_Junk[i][1]); ARP_H9Craft's loop over its benches (g_KName[k]: crafting.ini's [benches]) and its items_read() (the [items] of crafting.ini and
    crafting_<word>.ini; prior: the names registered before this plugin, which it leaves out). A call under `if(h9_cfg_num("NAME",D))` or after `if(!h9_cfg_num("NAME",D)) return` exists only while arp.cfg gives NAME a number
    that is not 0 (an item whose condition is off is left out and listed in S.off); arp_h9_restraints is the exception: the catalogue has both numberings, so such an item carries
    cond 'arp_h9_restraints'. Every other condition that holds is in the item's 'conds'. late: the calls of the plugin's late_items() (the late step) in place of the forward's."""
    src = S.plugin_all(plugin)
    if late:
        m = re.search(r"(?m)^late_items\s*\(\s*\)\s*\{", src)
        if not m:
            return []
        k = src.find("{", m.start())
        body = src[k + 1:match_close(src, k)]
    elif not re.search(r"public\s+ARP_RegisterItems\s*\(\s*\)", src):
        return []
    else:
        body = registration_body(src)
    items = []
    cond_spans = []          # (start, end, name, default) in body offsets
    for m in COND_RETURN.finditer(body):
        cond_spans.append((m.end(), len(body), m.group(1), int(m.group(2))))
    for m in COND_IF.finditer(body):
        k = m.end()
        while body[k] in " \t\r\n":
            k += 1
        if body[k] == "{":
            end = match_close(body, k)
        else:
            c = body.find("ARP_RegisterItem(", k)
            if c < 0:
                raise GenError("a condition with no registration after it in %s" % plugin)
            end = match_close(body, body.find("(", c))
        cond_spans.append((m.start(), end, m.group(1), int(m.group(2))))
    if len(re.findall(r"h9_cfg_num", body)) - 2 * len(ADVENTURE_GUARD.findall(body)) != len(cond_spans):
        raise GenError("%s: ARP_RegisterItems reads a switch in a form this generator does not read" % plugin)
    tables = {}
    for m in re.finditer(r"new\s+(\w+)\s*\[[^\]]*\]\s*\[\s*2\s*\]\s*\[\s*\]\s*=\s*\{", body):
        j = body.find("{", m.start())
        tbl = body[j + 1:match_close(body, j)]
        rows = []
        for row in re.finditer(r"\{\s*(\"(?:[^\"^]|\^.)*\")\s*,\s*(\"(?:[^\"^]|\^.)*\")\s*\}", tbl):
            rows.append((unescape(row.group(1)), unescape(row.group(2))))
        tables[m.group(1)] = rows
    def keep(made, conds):
        off = [c for c, d in conds if c != "arp_h9_restraints" and cfg_value(S, c, d) == 0]
        for it in made:
            it["cond"] = "arp_h9_restraints" if any(c == "arp_h9_restraints" for c, d in conds) else None
            it["conds"] = [c for c, d in conds if c != "arp_h9_restraints"]
            if off:
                S.off.append(dict(name=it["name"], plugin=plugin, switch=off[0]))
            else:
                items.append(it)

    call = r"(\w+\s*=\s*)?ARP_RegisterItem\s*\(" + (r"|\b(items_read)\s*\(\s*(true|false)\s*\)" if plugin == "ARP_H9Craft" else "")
    pos = 0
    while True:
        m = re.compile(call).search(body, pos)
        if not m:
            break
        if m.lastindex and m.lastindex >= 2 and m.group(2):
            if (m.group(3) == "true") != late:
                raise GenError("ARP_H9Craft: items_read(%s) in the %s" % (m.group(3), "late step" if late else "forward"))
            # ARP_H9Craft's materials: what its files' [items] name, after everything registered before (the benches too)
            pos = m.end()
            conds = [(c, d) for a, b, c, d in cond_spans if a <= m.start() <= b]
            keep([dict(plugin=plugin, name=n, handler="_Material", description=d, disposable=0, var=None, ts_weapon=None)
                  for n, d in craft_materials(S, [p.lower() for p in prior] + [it["name"].lower() for it in items], late)], conds)
            continue
        op = body.find("(", m.start() + (len(m.group(1)) if m.group(1) else 0))
        cl = match_close(body, op)
        args = [define_text(src, a) for a in split_args(body[op + 1:cl])]
        pos = cl + 1
        var = re.match(r"(\w+)", m.group(1)).group(1) if m.group(1) else None
        conds = [(c, d) for a, b, c, d in cond_spans if a <= m.start() <= b]
        if len(args) not in (3, 4):
            raise GenError("ARP_RegisterItem with %d arguments in %s" % (len(args), plugin))
        disp = 0
        if len(args) == 4:
            if not re.fullmatch(r"\d+", args[3]):
                raise GenError("the remove flag of a registration is not a number: %s" % args[3])
            disp = 1 if int(args[3]) else 0
        made = []
        if args[0].startswith('"'):
            made.append(dict(plugin=plugin, name=unescape(args[0]), handler=unescape(args[1]), description=unescape(args[2]), disposable=disp, var=var, ts_weapon=None))
        elif plugin == "ARP_Uniforms" and args[:3] == ["g_UName[u]", '"_Uniform"', "g_UDesc[u]"]:
            for un in parse_uniforms(S):
                made.append(dict(plugin=plugin, name=un["name"], handler="_Uniform", description=un["description"], disposable=disp, var=None, ts_weapon=None, uniform=un))
        elif plugin == "ARP_H9Craft" and args[:2] == ["g_KName[k]", '"_Bench"'] and args[2].startswith('"'):
            lm = re.search(r"for\s*\(\s*new\s+k\s*;\s*k\s*<\s*g_Kinds\s*;\s*k\+\+\s*\)\s*if\s*\(\s*(!?)\s*g_KLate\[k\]\s*\)\s*g_KItem\[k\]\s*=\s*$", body[:m.start() + len(m.group(1) or "")])
            if not lm or (lm.group(1) == "!") == late:
                raise GenError("ARP_H9Craft no longer registers its benches in the loop over g_Kinds (late or not) this generator reads")
            for word, name in craft_kinds(S, late):
                made.append(dict(plugin=plugin, name=name, handler="_Bench", description=unescape(args[2]), disposable=disp, var=None, ts_weapon=None, bench=word))
        else:
            mt = re.fullmatch(r"(\w+)\[Count\]\[0\]", args[0])
            if mt and args[2] == mt.group(1) + "[Count][1]" and args[1].startswith('"') and mt.group(1) in tables:
                guard = "if(%s[Count][0][0])" % mt.group(1)
                if guard.replace(" ", "") not in re.sub(r"\s+", "", body[max(0, m.start() - 200):m.start()]):
                    raise GenError("the table registration of %s has no guard %s" % (mt.group(1), guard))
                for idx, (n, d) in enumerate(tables[mt.group(1)]):
                    if n:
                        made.append(dict(plugin=plugin, name=n, handler=unescape(args[1]), description=d, disposable=disp, var=var, ts_weapon=idx))
            else:
                # the loop forms:  T[v], "handler", U[v]  (two lists of strings)  or  T[v][0], "handler", T[v][1]  (a list of pairs)
                a0 = re.fullmatch(r"(\w+)\[(\w+)\](?:\[(\d)\])?", args[0])
                a2 = re.fullmatch(r"(\w+)\[(\w+)\](?:\[(\d)\])?", args[2])
                if not (a0 and a2 and a0.group(2) == a2.group(2) and args[1].startswith('"')):
                    raise GenError("an ARP_RegisterItem form this generator does not read: %s" % ", ".join(args))
                n = loop_count(src, body, m.start(), a0.group(2))
                if a0.group(3) is None and a2.group(3) is None:
                    names, descs = find_table(src, a0.group(1)), find_table(src, a2.group(1))
                elif a0.group(1) == a2.group(1) and a0.group(3) == "0" and a2.group(3) == "1":
                    rows = find_table(src, a0.group(1))
                    names, descs = [r[0] for r in rows], [r[1] for r in rows]
                else:
                    raise GenError("an ARP_RegisterItem form this generator does not read: %s" % ", ".join(args))
                if not (len(names) == len(descs) == n):
                    raise GenError("the loop of %s runs %d times over tables of %d names and %d descriptions" % (plugin, n, len(names), len(descs)))
                for nm, ds in zip(names, descs):
                    made.append(dict(plugin=plugin, name=nm, handler=unescape(args[1]), description=ds, disposable=disp, var=var, ts_weapon=None))
        keep(made, conds)
    return items


def collect_items(S, order):
    """every item in registration order, with both numberings"""
    items = []
    for p in order:
        if re.search(r"public\s+ARP_RegisterItems", S.plugin_all(p)):
            items.extend(parse_registrations(S, p, [it["name"] for it in items]))
    # the late step: late_items() of each plugin, from the forward ARP_RegisterLateItems, after ARP_RegisterItems has run for all of them
    for p in order:
        late = parse_registrations(S, p, [it["name"] for it in items], late=True)
        if late and not re.search(r"public\s+ARP_RegisterLateItems\s*\(\s*\)\s*\{?\s*late_items\s*\(\s*\)", S.plugin_all(p)):
            raise GenError("%s has a late_items() that its ARP_RegisterLateItems does not call" % p)
        for it in late:
            it["late"] = True
        items.extend(late)
    seen = {}
    for it in items:
        key = it["name"].lower()
        if key in seen:
            raise GenError("two items named %s (the core refuses the second)" % it["name"])
        seen[key] = True
    n1 = n0 = 0
    for it in items:
        n1 += 1
        it["no"] = n1
        if it["cond"] == "arp_h9_restraints":
            it["no_r0"] = None
        else:
            n0 += 1
            it["no_r0"] = n0
        it["name"] = it["name"][:NAME_LEN]
        it["desc_full"] = it["description"]
        it["description"] = it["description"][:DESC_LEN]
        it["truncated"] = len(it["desc_full"]) > DESC_LEN
        body_src = S.plugin_all(it["plugin"])
        it["handler_defined"] = re.search(r"(?m)^\s*(?:public\s+)?" + re.escape(it["handler"]) + r"\s*\(", body_src) is not None
    return items


def find_ids(items, text, mode):
    """ARP_FindItemId: every item whose name holds the text (case does not matter), the shortest name first, a tie to the lower number. mode 'no' or 'no_r0'."""
    hits = [(len(it["name"]), it[mode], it) for it in items if it[mode] is not None and text.lower() in it["name"].lower()]
    hits.sort(key=lambda t: (t[0], t[1]))
    return [t[2] for t in hits]


def shop_ids(items, text, mode):
    """ARP_NPCs' H9_ShopItem: as find_ids, but only a name that holds the text at the start of a word, no letter or digit before it (so "Rope" is never "Pyrope Crystal")."""
    t = text.lower()
    return [it for it in find_ids(items, text, mode) if re.search(r"(?<![a-z0-9])" + re.escape(t), it["name"].lower())]


# ---------------------------------------------------------------------------------------------------------------------------------------------------- TS tables
def ts_weapon_names(S):
    src = strip_source(S.file(TSCONST))
    m = re.search(r"enum\s*\{(.*?)\}\s*;", src, re.S)
    names = []
    for tok in m.group(1).split(","):
        t = tok.strip()
        if not t:
            continue
        mm = re.match(r"(TSW_\w+)(?:\s*=\s*(\d+))?$", t)
        if not mm:
            raise GenError("tsconst.inc enum token %r" % t)
        if mm.group(2) is not None:
            assert int(mm.group(2)) == len(names)
        names.append(mm.group(1))
    return names


def ts_tables(S, items):
    src = S.plugin("ARP_TS")
    inc = strip_source(S.file(os.path.join(SCRIPTING, "include", "ApolloRP_TS.inc")))
    mx = int(re.search(r"#define\s+TS_MAX_WEAPONS\s+(\d+)", inc).group(1))
    j = src.find("{", re.search(r"new\s+g_GunStats\s*\[", src).start())
    gs = src[j + 1:match_close(src, j)]
    attach = []
    for row in re.finditer(r"\{\s*(\d+)\s*,\s*([A-Z_0-9|\s]+?)\s*\}", gs):
        flags = [f.strip() for f in row.group(2).split("|") if f.strip() != "0"]
        attach.append(flags)
    ammo_cap = int_table(src, "g_WeaponAmmo")
    ammo_type = int_table(src, "g_AmmoTypes")
    for nm, tb in (("g_GunStats", attach), ("g_WeaponAmmo", ammo_cap), ("g_AmmoTypes", ammo_type)):
        if len(tb) != mx:
            raise GenError("%s has %d rows, TS_MAX_WEAPONS is %d" % (nm, len(tb), mx))
    body = func_body(src, r"public\s+_Ammo\s*\(")
    mode_of = {}
    for m in re.finditer(r"ItemId\s*==\s*(g_\w+)\)\s*Mode\s*=\s*(\d+)", body):
        mode_of[m.group(1)] = int(m.group(2))
    kind_item = {}
    for it in items:
        if it["plugin"] == "ARP_TS" and it["handler"] == "_Ammo":
            if it["var"] not in mode_of:
                raise GenError("the ammunition item %s has no Mode in _Ammo" % it["name"])
            kind_item[mode_of[it["var"]]] = it["name"]
    if sorted(kind_item) != list(range(1, len(kind_item) + 1)):
        raise GenError("the ammunition kinds are not 1..N: %s" % sorted(kind_item))
    return dict(max=mx, attach=attach, cap=ammo_cap, type=ammo_type, kind_item=kind_item)


# ---------------------------------------------------------------------------------------------------------------------------------------------------- npcs.ini
def amx_parse(line):
    """AMX Mod X's parse(): the words of a line, a word in double quotes kept together (the quotes dropped)"""
    out, i, n = [], 0, len(line)
    while i < n:
        while i < n and line[i] in " \t\r":
            i += 1
        if i >= n:
            break
        if line[i] == '"':
            j = line.find('"', i + 1)
            j = n if j < 0 else j
            out.append(line[i + 1:j])
            i = j + 1
        else:
            j = i
            while j < n and line[j] not in " \t\r":
                j += 1
            out.append(line[i:j])
            i = j
    return out


def containi(hay, needle):
    return needle.lower() in hay.lower()


def str_to_num(s):
    """AMX Mod X's str_to_num(): the integer a string starts with, 0 when it starts with none"""
    m = re.match(r"\s*([+-]?\d+)", s)
    return int(m.group(1)) if m else 0


def parse_npcs(path, items, mode):
    """npcs.ini as ARP_NPCs reads it: a line is taken by the first of these keywords it holds (anywhere in it, in any case), in this order. mode: 'no' (R1) or 'no_r0' (R0)."""
    npcs, cur = [], None
    problems = []
    where = os.path.basename(os.path.dirname(path))

    def fresh():
        return dict(name="", type="shop", model="", sells=[], gear=[], heal=None, guns={0: [], 1: [], 2: []}, property="", line=0, seen=set())

    cur = fresh()
    for lineno, raw in enumerate(read_text(path).split("\n"), 1):
        buf = raw.rstrip("\r")
        if len(buf) > 126:
            problems.append("%s:%d: a line of %d characters (ARP_NPCs reads 127 at a time and cuts a longer line in two)" % (where, lineno, len(buf)))
        if buf.startswith(";") or len(buf) == 0:
            continue
        if re.match(r"(buy|spot)[ 	]", buf.strip(), re.I):
            continue                                        # ARP_NPCs takes the buy and spot lines (mkt_line, move_line) before every other: they sell nothing
        if containi(buf, "[END]"):
            miss = [k for k in ("name", "type", "model", "origin") if k not in cur["seen"]]
            if miss:
                problems.append("%s:%d: the block lacks %s: ARP_NPCs would keep what the block before it set" % (where, lineno, ", ".join(miss)))
            if len(npcs) >= 50:
                problems.append("%s:%d: more than 50 NPCs (MAX_NPCS)" % (where, lineno))
            npcs.append(cur)
            cur = fresh()
            continue
        if not cur["line"]:
            cur["line"] = lineno
        if containi(buf, "name"):
            w = amx_parse(buf)
            cur["name"] = w[1][:NAME_LEN] if len(w) > 1 else ""
            cur["seen"].add("name")
        elif containi(buf, "type"):
            w = amx_parse(buf)
            cur["seen"].add("type")
            if len(w) > 1 and w[1] in ("shop", "bank", "doctor", "gunshop", "atm", "recruiter"):
                cur["type"] = w[1]
            else:
                problems.append("%s:%d: the type %r is none of the six: ARP_NPCs keeps the type of the block before" % (where, lineno, w[1] if len(w) > 1 else ""))
        elif containi(buf, "model"):
            w = amx_parse(buf)
            cur["model"] = w[1] if len(w) > 1 else ""
            cur["seen"].add("model")
        elif containi(buf, "angle") or containi(buf, "origin"):
            cur["seen"].add("origin" if containi(buf, "origin") else "angle")
        elif containi(buf, "sell"):
            w = amx_parse(buf)
            w2 = amx_parse(w[1]) if len(w) > 1 else []
            text = w2[0].replace("_", " ") if w2 else ""
            price = str_to_num(w2[1]) if len(w2) > 1 else 0
            if text == "0":
                continue                                    # the legacy robbery lines: skipped by the reader
            if w2 and "#" in w2[0]:                         # the adventure's gear is named by its key (ammo_special#0), and a third number is how many one purchase gives
                cur["gear"].append(dict(key=w2[0], price=price, bundle=max(str_to_num(w2[2]), 1) if len(w2) > 2 else 1))
                continue
            if re.fullmatch(r"-?\d+", text):                # a number is an item number
                hit = [it for it in items if it[mode] == int(text)]
            else:
                hit = shop_ids(items, text, mode)
            cur["sells"].append(dict(text=text, price=price, item=hit[0]["name"] if hit else None))
        elif containi(buf, "heal"):
            w = amx_parse(buf)
            cur["heal"] = str_to_num(w[1]) if len(w) > 1 else 0
        elif containi(buf, "addgun"):
            w = amx_parse(buf)
            w2 = amx_parse(w[1]) if len(w) > 1 else []
            text = w2[0].replace("_", " ") if w2 else ""
            price = str_to_num(w2[1]) if len(w2) > 1 else 0
            lic = min(max(str_to_num(w2[2]), 0), 2) if len(w2) > 2 else 0
            hit = shop_ids(items, text, mode)
            if hit:
                cur["guns"][lic].append(dict(text=text, price=price, item=hit[0]["name"]))
            else:
                problems.append("%s:%d: addgun %r names no item (ARP_NPCs logs 'does not exist' and skips it)" % (os.path.basename(os.path.dirname(path)), lineno, text))
        elif containi(buf, "zone"):
            pass
        elif containi(buf, "property"):
            w = amx_parse(buf)
            cur["property"] = w[1].strip() if len(w) > 1 else ""
    if cur["line"]:
        problems.append("%s: the last block has no [END]" % os.path.basename(os.path.dirname(path)))
    return npcs, problems


# ---------------------------------------------------------------------------------------------------------------------------------------------------- roles
# The shop roles of docs\ARP_CONTENT.txt, section 5 ("the same role sells the same list on both maps"), and the NPC names of the two maps that stand for each. A role is
# a stock list: every NPC of a role must hold the same one (the generator says so when one does not), and an NPC with no role here stops the generator.
ROLE_ORDER = ["General Store", "Hive General Store", "Cantina", "Tech Counter", "Black Market", "Hive Black Market", "Scrap Dealer", "Mineral Trader", "Ministry Quartermaster", "Ministry Licensing Clerk",
              "Pharmacy", "Hardware Counter", "Luxury Goods", "Ammunition Counter", "Hive Ammunition Counter", "Medical Officer", "Cloning Officer", "Licensed Arms Dealer", "Hive Licensed Arms Dealer", "Bank Teller", "ATM Droid",
              "MSR Recruiting Office", "Insurrection Recruiting Office"]
ROLE_OF = {
    # h9_tsrp_hive
    "Pawn Prawn Cantina": "Cantina", "Uncle Pikkys Pizzeria": "Cantina", "Green Dragon Cantina": "Cantina", "H&C Coffee Cantina": "Cantina", "Cafe Avalon Cantina": "Cantina",
    # the hive's three general stores also sell Custom Clothing (uniforms.ini), so they are a role of their own: the other maps' general stores do not
    "Snack Archive General Store": "Hive General Store", "Xenon City Gear General Store": "Hive General Store", "K-Line Super Store": "Hive General Store",
    "Amoeba Music Tech Counter": "Tech Counter", "Black Market": "Black Market", "Scrap Dealer": "Scrap Dealer",
    # the hive's spaceport ore buyer: buy lines only (the six crystals at a steady price), so his stock is nothing
    "Mineral Trader": "Mineral Trader",
    "MSR Recruiting Officer": "MSR Recruiting Office", "Insurrection Recruiter": "Insurrection Recruiting Office",
    "XCCP Quartermaster": "Ministry Quartermaster", "XCCP Licensing Clerk": "Ministry Licensing Clerk",
    # the hive's arms dealers, ammunition counters and Black Market also sell the smart guns, so they are roles of their own too
    "Gear Guys Arms Dealer": "Hive Licensed Arms Dealer", "Guns n Stuff Arms Dealer": "Hive Licensed Arms Dealer",
    "Gear Guys Ammunition Counter": "Hive Ammunition Counter", "Guns n Stuff Ammunition Counter": "Hive Ammunition Counter",
    "Romagna Clinic Medical Officer": "Medical Officer", "Midgar Lab Medical Officer": "Medical Officer", "Medical Division Cloning Officer": "Cloning Officer",
    "Paradise Bank Teller": "Bank Teller", "Bank Terminal": "Bank Teller",
    # h9_tsrp_newbyzantium
    "General Store": "General Store", "Uncle Pikkys General Store": "General Store", "Stacks General Store": "General Store",
    "Cantina": "Cantina", "Tech Counter": "Tech Counter",
    "Ministry Quartermaster": "Ministry Quartermaster", "Ministry Licensing Clerk": "Ministry Licensing Clerk",
    "Pharmacy": "Pharmacy", "Foundry Hardware Counter": "Hardware Counter", "Luxury Goods": "Luxury Goods",
    "Ammunition Counter": "Ammunition Counter", "Licensed Arms Dealer": "Licensed Arms Dealer",
    "Infirmary Medical Officer": "Medical Officer", "Medical Officer": "Medical Officer", "Street Medic": "Medical Officer", "Heights Medical Officer": "Medical Officer",
    "Exchange Bank Teller": "Bank Teller", "Bank Teller": "Bank Teller",
    "ATM Droid": "ATM Droid", "ATM Terminal": "ATM Droid",
}
# an NPC name both maps have, whose role differs by map: (map, name) -> role
MAP_ROLE = {("h9_tsrp_hive", "Black Market"): "Hive Black Market"}
GUN_MENU = {0: "Permitted", 1: "Restricted", 2: "Licenses"}
GUN_MENU_NEEDS = {0: "Permitted License", 1: "Restricted License", 2: None}
# what a bank NPC's own menu sells: the prices are in ARP_NPCs (BankHandle, BankMenuHandle; --facts holds them), not in npcs.ini
BANK_MENU = [("ATM Card", 10), ("Debit Card", 100)]


# what a recruiter's menu sells to the members of its faction (ARP_NPCs, RecruiterMenu: the writ, the turret, the green shielding, the side's mech): (item, plugin that has the price,
# the cvar of the price, the role that sells it: None for every recruiter)
RECRUIT_SALE = (("Writ of Cassus Belli", "ARP_Siege", "arp_h9_siege_writ_cost", None), ("Faction Turret", "ARP_H9Turrets", "arp_h9_turret_price", None),
                ("Faction Transporter", "ARP_H9Turrets", "arp_h9_turret_pad_price", None),
                ("Combat Shielding (Green)", "ARP_H9Shielding", "arp_h9_shielding_price", None),
                ("Mech (Republic)", "ARP_H9Mech", "arp_h9_mech_price", "MSR Recruiting Office"), ("Mech (Insurrection)", "ARP_H9Mech", "arp_h9_mech_price", "Insurrection Recruiting Office"))


def recruit_sales(S, items, role):
    names = {it["name"] for it in items}
    out = []
    for name, plugin, cvar, only in RECRUIT_SALE:
        if name in names and only in (None, role):
            out.append((name, str_to_num(cvar_text(S, plugin, cvar) or "0")))
    return out


def dealer_sales(S, items, npc_name):
    """the row ARP_H9Mech adds to the list of a shop whose NPC's name holds arp_h9_mech_dealers (H9Mech_DealerPrice): the Mech of no side, to anybody"""
    dealers = cvar_text(S, "ARP_H9Mech", "arp_h9_mech_dealers") or ""
    if "Mech" not in {it["name"] for it in items} or not dealers or not containi(npc_name, dealers):
        return []
    return [("Mech", max(str_to_num(cvar_text(S, "ARP_H9Mech", "arp_h9_mech_price_bm") or "0"), 0))]


def build_shops(S, items, mode, warnings):
    """roles -> stock, with the NPCs of each map that stand for the role. mode 'no' (R1) or 'no_r0' (R0)."""
    roles = {}
    for mp in MAPS:
        npcs, problems = parse_npcs(S.path(os.path.join(MAPDIR, mp, "npcs.ini")), items, mode)
        warnings.extend(problems)
        for n in npcs:
            if n["name"] not in ROLE_OF and (mp, n["name"]) not in MAP_ROLE:
                raise GenError("the NPC %r of %s has no role in ROLE_OF" % (n["name"], mp))
            if n["model"] and not os.path.exists(S.path(os.path.join("H9XASH", "ts", n["model"].replace("/", os.sep)))):
                warnings.append("%s: the model %s of %r is not in H9XASH\\ts: ARP_NPCs would leave the NPC out" % (mp, n["model"], n["name"]))
            role = MAP_ROLE.get((mp, n["name"])) or ROLE_OF[n["name"]]
            sig = (n["type"], n["heal"], tuple((s["item"] or "BAD ITEM ID: " + s["text"], s["price"]) for s in n["sells"]),
                   tuple(tuple((g["item"], g["price"]) for g in n["guns"][k]) for k in (0, 1, 2)), tuple((g["key"], g["price"], g["bundle"]) for g in n["gear"]),
                   tuple(dealer_sales(S, items, n["name"]) if n["type"] == "shop" else []))
            r = roles.setdefault(role, dict(role=role, sig=sig, type=n["type"], heal=n["heal"], sells=sig[2], guns=sig[3], gear=sig[4], bank=list(BANK_MENU) if n["type"] == "bank" else [],
                                            recruit=recruit_sales(S, items, role) if n["type"] == "recruiter" else [], dealer=list(sig[5]),
                                            npcs={m: [] for m in MAPS}))
            if r["sig"] != sig:
                raise GenError("the NPC %r of %s does not hold the stock of its role %s" % (n["name"], mp, role))
            r["npcs"][mp].append(n["name"])
    for role in roles:
        if role not in ROLE_ORDER:
            raise GenError("role %s is not in ROLE_ORDER" % role)
    return roles


def role_maps(r):
    return [mp for mp in MAPS if r["npcs"][mp]]


def sold_by(roles, item_name):
    """[(role, price, menu or None)] of every role that sells the item (a shop's sell line, or a gun shop's addgun line: menu 0 Permitted, 1 Restricted, 2 Licenses)"""
    out = []
    for role in ROLE_ORDER:
        r = roles.get(role)
        if not r:
            continue
        for it, price in r["sells"]:
            if it == item_name:
                out.append((role, price, None))
        for it, price in r["bank"]:
            if it == item_name:
                out.append((role, price, "bank"))
        for it, price in r["recruit"]:
            if it == item_name:
                out.append((role, price, "recruit"))
        for it, price in r["dealer"]:
            if it == item_name:
                out.append((role, price, "dealer"))
        for k in (0, 1, 2):
            for it, price in r["guns"][k]:
                if it == item_name:
                    out.append((role, price, k))
    return out


# ---------------------------------------------------------------------------------------------------------------------------------------------------- the whole catalogue
def build(root=DEFAULT_ROOT):
    S = Sources(root)
    warnings = []
    order, not_listed = plugin_order(S)
    items = collect_items(S, order)
    by_name = {it["name"]: it for it in items}
    cat = dict(root=root, plugin_order=order, not_listed=not_listed, items=items, warnings=warnings, off=S.off)
    cat["register_order"] = [p for p in order if any(it["plugin"] == p for it in items)]
    cat["counts"] = {p: sum(1 for it in items if it["plugin"] == p) for p in cat["register_order"]}
    cat["total_r1"] = len(items)
    cat["total_r0"] = sum(1 for it in items if it["no_r0"] is not None)
    for it in items:
        if not it["handler_defined"]:
            warnings.append("item #%d %s: its handler %s is not defined in %s.sma (using it does nothing: the core finds no function to run)" % (it["no"], it["name"], it["handler"], it["plugin"]))
    # TS
    tsw = ts_weapon_names(S)
    inc = strip_source(S.file(TSCONST))
    alias = {}
    for m in re.finditer(r"#define\s+(TSW_\w+)\s+(TSW_\w+)", inc):
        alias[m.group(2)] = m.group(1)
    t = ts_tables(S, items)
    cat["ts"] = t
    cat["tsw"] = tsw
    cat["tsw_alias"] = alias
    gun_item = {it["ts_weapon"]: it for it in items if it["ts_weapon"] is not None}
    attach_name = {"SILENCER": "Suppressor", "LASERSIGHT": "Lasersight", "FLASHLIGHT": "Flashlight", "SCOPE": "Scope"}
    for it in items:
        if it["ts_weapon"] is None:
            continue
        w = it["ts_weapon"]
        parts = [p.strip() for p in it["desc_full"].split(";")]
        cls_raw = parts[1] if len(parts) > 1 else ""
        cls = "Non-Restricted" if cls_raw.lower().startswith("non-restric") else cls_raw
        kind = t["type"][w]
        order_att = ["FLASHLIGHT", "LASERSIGHT", "SCOPE", "SILENCER"]
        flags = [a.replace("TSA_", "") for a in t["attach"][w]]
        it["gun"] = dict(weapon=w, tsw=alias.get(tsw[w], tsw[w]), kind=parts[0], cls=cls, cls_raw=cls_raw, calibre=parts[2] if len(parts) > 2 else "",
                         ammo_kind=kind, ammo_item=t["kind_item"].get(kind) if kind else None, cap=t["cap"][w],
                         attach=[attach_name[a] for a in order_att if a in flags])
    for it in items:
        if it["handler"] == "_Ammo":
            kind = [k for k, n in t["kind_item"].items() if n == it["name"]][0]
            fits = []
            for w in range(t["max"]):
                if t["type"][w] == kind:
                    g = gun_item.get(w)
                    fits.append(dict(weapon=w, tsw=alias.get(tsw[w], tsw[w]), item=g["name"] if g else None, cap=t["cap"][w]))
            it["ammo"] = dict(kind=kind, fits=fits)
    cat["ts_no_item"] = [dict(weapon=w, tsw=alias.get(tsw[w], tsw[w])) for w in range(t["max"]) if w not in gun_item]
    # shops, in both numberings
    cat["shops"] = build_shops(S, items, "no", warnings)
    cat["shops_r0"] = build_shops(S, items, "no_r0", [])
    cat["bad_r0"] = sorted({(s[0].split(": ", 1)[1], role) for role, r in cat["shops_r0"].items() for s in r["sells"] if s[0].startswith("BAD ITEM ID")})
    # a sell line whose item is gone with arp_h9_restraints 0 and whose text another name still holds: it sells that one then (Rope -> Pyrope Crystal)
    cat["other_r0"] = sorted({(a[0], b[0], role) for role, r in cat["shops_r0"].items() for a, b in zip(cat["shops"][role]["sells"], r["sells"])
                              if a[0] != b[0] and not b[0].startswith("BAD ITEM ID")})
    for it in items:
        it["sold"] = sold_by(cat["shops"], it["name"])
    cat["not_sold"] = [it["name"] for it in items if not it["sold"]]
    # names that are part of another item's name: arp_createitems refuses them (it counts every item that holds the text)
    amb = {}
    for it in items:
        others = [o["name"] for o in items if o is not it and it["name"].lower() in o["name"].lower()]
        if others:
            amb[it["name"]] = others
    cat["ambiguous"] = amb
    # the gun shops' menus against the licence class in the gun's description
    for role, r in cat["shops"].items():
        for k in (0, 1, 2):
            for name, price in r["guns"][k]:
                it = by_name[name]
                if k in (0, 1) and "gun" in it:
                    want = {0: "Non-Restricted", 1: "Restricted"}[k]
                    if it["gun"]["cls"] != want:
                        warnings.append("%s sells %s in its %s menu but the description says %s" % (role, name, GUN_MENU[k], it["gun"]["cls"]))

    def lead(s):
        m = re.match(r"\s*(\.?\d+(?:\.\d+)?)", s)
        return m.group(1) if m else None
    for it in items:
        g = it.get("gun")
        if g and g["ammo_item"] and g["calibre"] and lead(g["calibre"]) != lead(g["ammo_item"]):
            g["calibre_note"] = "the description says %s, the table gives %s" % (g["calibre"], g["ammo_item"])
    cat["by_name"] = by_name
    cat["S"] = S
    describe(cat, S)
    cat["md5"] = {rel: md5_of(S.path(rel)) for rel in
                  [PLUGINS_INI, BUILD_BAT, TSCONST, ARP_CFG, UNIFORMS_INI, os.path.join(INCLUDES, "ApolloRP_H9Gear.inc")] +
                  ([CRAFTING_INI] + [os.path.join(CONFIGS_ARP, "crafting_%s.ini" % w) for w, n in craft_kinds(S) if os.path.exists(S.path(os.path.join(CONFIGS_ARP, "crafting_%s.ini" % w)))]
                   if "ARP_H9Craft" in cat["register_order"] else []) + ([CRYSTALS_INI] if "ARP_H9Mining" in cat["register_order"] else []) + [os.path.join(SCRIPTING, p + ".sma") for p in cat["register_order"]] +
                  [os.path.join(SCRIPTING, "include", "ApolloRP_TS.inc")] + [os.path.join(MAPDIR, mp, "npcs.ini") for mp in MAPS]}
    return cat


# ---------------------------------------------------------------------------------------------------------------------------------------------------- what using an item does
def func_text(src, name):
    """one function of a plugin (comments already stripped), whitespace collapsed: from its header to the next declaration at column 0, so that a function with no braces is read too"""
    m = re.search(r"(?m)^(?:public\s+|stock\s+)?(?:\w+:)?" + re.escape(name) + r"\s*\(", src)
    if not m:
        raise GenError("no function %s" % name)
    nl = src.find("\n", m.end())
    mm = re.compile(r"(?m)^[^\s{}]").search(src, nl + 1)
    return re.sub(r"\s+", " ", src[m.start():mm.start() if mm else len(src)])


# What the "what it does" lines rest on: (plugin, function, [regular expressions the function's text must hold]). gen_items.py --facts runs them; one that fails says the line needs a second look.
FACTS = [
    ("ARP_HungerMod", "_Food", [r"CurArray\[2\] = 5 Msg = \"drinking\"", r"You are not %s\.", r"ARP_SetUserSpeed\(id,Speed_Mul,0\.5\)", r"set_task\(1\.0,\"Eat\"",
                                r"\(ItemId == g_Water \|\| ARP_GetUserHunger\(id\) < 1\) && !\(get_pcvar_num\(p_ThirstEnabled\) && g_Thirst\[id\] > 0 && \(ItemId == g_Soda \|\| ItemId == g_Milk \|\| ItemId == g_Water\)\)",
                                ]),
    ("ARP_HungerMod", "Eat", [r"Food > 5 && Hunger > 0", r"Food -= 5", r"ARP_SetUserHunger\(id,Hunger - 5\)", r"g_Thirst\[id\] = max\(g_Thirst\[id\] - 35,0\)", r"g_Thirst\[id\] = max\(g_Thirst\[id\] - 30,0\)", r"g_Thirst\[id\] = max\(g_Thirst\[id\] - 40,0\)"]),
    ("ARP_Items", "_License", [r"ItemId == g_Restricted \? \"restricted\" : \"non-restricted\""]),
    ("ARP_Items", "_Smoke", [r"g_Smoking\[id\]\[TIME\] = Time", r"You put a %s in your mouth"]),
    ("ARP_Items", "_Lighter", [r"You do not have any tobacco products in your mouth", r"Health <= 10\.0", r"EV_FL_health,Health - 10\.0", r"set_task\(1\.0,\"SmokeItem\",id\)"]),
    ("ARP_Items", "SmokeItem", [r"g_Smoking\[id\]\[TIME\]--", r"TE_SMOKE"]),
    ("ARP_Items", "_Flashlight", [r"callfunc_begin\(\"H9_FlashlightUse\",\"ARP_TS.amxx\"\)", r"This server cannot hand you a flashlight"]),
    ("ARP_Items", "FlashlightKey", [r"Weapon == 46 \|\| \(Attach & 4\)", r"g_FlashHint\[id\] = true", r"return PLUGIN_CONTINUE"]),
    ("ARP_TS", "H9_FlashlightUse", [r"ItemId != g_GunStats\[46\]\[ITEMID\]", r"_WeaponHandle\(id,ItemId\)"]),
    ("ARP_TS", "GiveWeapon", [r"g_Cell\[id\] == 46 && !cvar_exists\(\"h9_flashlight\"\)", r"Adventure && \(g_Cell\[id\] == 24 \|\| g_Cell\[id\] == 46\)"]),
    ("ARP_Items", "_Spray", [r"client_cmd\(id,\"impulse 201\"\)"]),
    ("ARP_Items", "SprayAttempt", [r"You need a spray can to use your spray", r"ARP_SetUserItemNum\(id,g_Spray,Num - 1\)"]),
    ("ARP_Items", "_Flashbang", [r"get_players\(Players,Playersnum,\"ac\"\)", r"get_distance_f\(tOrigin,pOrigin\) > 600\.0", r"random_float\(-5000\.0,5000\.0\)"]),
    ("ARP_Items", "LockpickHandle", [r"You must be looking at a rotating door", r"get_user_aiming\(id,Index,Body,100\)", r"equali\(Classname,\"func_door_rotating\"\)"]),
    ("ARP_Items", "LockMenuHandle", [r"Key == random_num\(0,3\)", r"random_num\(1,6\) == 1", r"random_num\(1,30\) == 25", r"Your lock pick snapped", r"g_Pick\[id\] & \(1<<3\)"]),
    ("ARP_Items", "_ELockpick", [r"force_use\(id,Index\)", r"get_user_aiming\(id,Index,Body,100\)", r"You must be looking at a rotating door"]),
    ("ARP_Items", "_Tazer", [r"get_user_aiming\(id,Index,Body,200\)", r"Time - g_LastTazer\[id\] < 60\.0", r"ARP_IsCop\(Index\) && \(!h9_town_law\(id\) \|\| ARP_H9_SideOf\(Index\) == ARP_H9_SideOf\(id\)\)", r"random_num\(0,100\) == 50", r"fakedamage\(Index,\"Tazer\",10\.0,DMG_SHOCK",
                         r"ARP_SetUserSpeed\(Index,Speed_Mul,0\.5\)", r"set_task\(5\.0,\"Clear\",Index\)", r"weapon_%d;drop"]),
    ("ARP_Items", "CmdSay", [r"equali\(Args,\"/tazer\",6\)"]),
    ("ARP_Items", "_Heal", [r"get_user_aiming\(id,Index,Body,200\)", r"Health > 99\.0", r"Health < 50\.0", r"Health \+ 15\.0\),100\)", r"ARP_SetUserItemNum\(id,ItemId,ARP_GetUserItemNum\(id,ItemId\) - 1\)"]),
    ("ARP_Items", "_Alcohol", [r"ItemId == g_Beer\) Alcohol = 5 \* ALCOHOL_MULTIPLE", r"ItemId == g_HawkMiller\) Alcohol = 80 \* ALCOHOL_MULTIPLE"]),
    ("ARP_Items", "AlcoholCheck", [r"g_Alcohol\[Player\] -= ALCOHOL_MULTIPLE", r"g_Alcohol\[Player\] / ALCOHOL_MULTIPLE > 100", r"g_Alcohol\[Player\] / ALCOHOL_MULTIPLE > 70"]),
    ("ARP_Items", "_Crack", [r"ARP_SetUserSpeed\(id,Speed_Mul,0\.5\)", r"set_pev\(id,pev_health,Health / 2\)", r"set_task\(12\.0,\"ClearEffects\""]),
    ("ARP_Items", "_Heroin", [r"set_pev\(id,pev_health,75\.0\)", r"ARP_SetUserSpeed\(id,Speed_Mul,2\.0\)", r"set_task\(12\.0,\"ClearEffects\""]),
    ("ARP_Items", "_PCP", [r"Health \+ 100\.0\),0,200\)", r"set_user_godmode\(id,1\)", r"ARP_SetUserSpeed\(id,Speed_Mul,2\.0\)", r"set_task\(12\.0,\"ClearEffects\""]),
    ("ARP_Items", "_Mushroom", [r"Health \+ 50\.0\),0,200\)", r"Count <= 25\.0", r"set_task\(26\.0,\"ClearEffects\"", r"ARP_SetUserSpeed\(id,Speed_Mul,2\.0\)"]),
    ("ARP_Items", "_Cocaine", [r"Health \+ 30\.0\),0,200\)", r"set_task\(7\.0,\"ClearEffects\"", r"ARP_SetUserSpeed\(id,Speed_Mul,0\.5\)"]),
    ("ARP_Items", "_Acid", [r"Health \+ 50\.0\),0,200\)", r"Count <= 180\.0", r"set_task\(181\.0,\"ClearEffects\"", r"ARP_SetUserSpeed\(id,Speed_Mul,2\.0\)"]),
    ("ARP_Items", "_DoorBreaker", [r"!h9_is_law\(id\)", r"You are not a cop", r"get_user_aiming\(id,Index,Body,100\)", r"containi\(Classname,\"door\"\) == -1 && containi\(Classname,\"breakable\"\) == -1",
                                   r"It has a 5 second fuse", r"set_task\(5\.0,\"DoorEffect\"", r"set_task\(10\.0,\"ReturnOrigin\""]),
    ("ARP_Items", "DoorEffect", [r"radius_damage\(Float:Params2,100,80\)", r"set_task\(5\.0,\"ReturnOrigin\""]),
    ("ARP_Items", "_Atm", [r"walk up to an ATM to use it"]),
    ("ARP_Items", "_Debit", [r"Say /withdraw to use this item"]),
    ("ARP_Items", "_Tape", [r"H9_RestraintTarget\(id,100\)", r"ARP_H9Gag\(Index,1\)", r"ARP_SetUserItemNum\(id,ItemId,ARP_GetUserItemNum\(id,ItemId\) - 1\)"]),
    ("ARP_Items", "H9_RemoveTape", [r"ARP_H9Gag\(Index,0\)"]),
    ("ARP_Items", "_Rope", [r"g_RopedBy\[Index\] = id", r"H9_Untie\(id\)", r"H9_RestraintTarget\(id,100\)"]),
    ("ARP_Items", "client_PreThink", [r"Distance > Length \* 4\.0", r"The rope snapped", r"get_pcvar_float\(p_RopeLength\)"]),
    ("ARP_Items", "_AssassinKnife", [r"g_AssassinKnife\[id\] = !g_AssassinKnife\[id\]"]),
    ("ARP_Items", "_Ham_TakeDamage", [r"vector_distance\(vOrigin,Origin\) > 100\.0", r"g_AssassinKnife\[Attacker\] = 0", r"is_in_viewcone\(id,Origin\)", r"SetHamParamFloat\(4,float\(get_user_health\(id\) \+ 1\)\)",
                                      r"Ham_TakeDamage on player is delivered here"]),
    ("ARP_JailMod", "SayCuff", [r"!h9_is_law\(id\)", r"get_user_aiming\(id,Index,Body,200\)", r"ARP_IsCop\(Index\) && \(!h9_town_law\(id\) \|\| ARP_H9_SideOf\(Index\) == ARP_H9_SideOf\(id\)\)", r"You cannot cuff other cops", r"You are not a cop, and you have no Cuffs"]),
    ("ARP_JailMod", "EventCuffed", [r"ARP_SetUserItemNum\(id,g_Cuffs,ARP_GetUserItemNum\(id,g_Cuffs\) - 1\)", r"g_Cuffs && g_CuffItem\[Index\] && !h9_is_law\(id\)\) ARP_SetUserItemNum\(id,g_Cuffs,ARP_GetUserItemNum\(id,g_Cuffs\) \+ 1\)", r"weapon_%d;drop", r"set_rendering\(Index,kRenderFxGlowShell,255,0,0,kRenderNormal,16\)"]),
    ("ARP_JailMod", "_Cuffs", [r"SayCuff\(id,0,\"\"\)"]),
    ("ARP_JailMod", "client_PreThink", [r"g_MaxSpeed\[id\] / 2", r"~IN_ATTACK", r"~IN_USE"]),
    ("ARP_JailMod", "ARP_Salary", [r"\|\| g_MaxSpeed\[id\]\) return PLUGIN_HANDLED"]),
    ("ARP_TalkArea", "_Phone", [r"ARP Phone Menu", r"g_StatusMenuItems\[Count\]"]),
    ("ARP_TalkArea", "StatusHandle", [r"GetPhonePlayers\(Players,Playersnum,id\)", r"There is no one else with a phone", r"ARP Phonebook"]),
    ("ARP_TalkArea", "GetPhonePlayers", [r"!ARP_GetUserItemNum\(id,g_Motorola\) && !ARP_GetUserItemNum\(id,g_Nokia\) && !ARP_GetUserItemNum\(id,g_Sony\)"]),
    ("ARP_TalkArea", "_Subscription", [r"This item cannot be used\. Use a phone, instead"]),
    ("ARP_TalkArea", "_Bug", [r"ARP_ItemDone\(id\)", r"get_user_aiming\(id,Index,Body,100\)", r"g_Bugged\[Index\]\[id\] = 1", r"You are not looking at any people to bug"]),
    ("ARP_TalkArea", "PrintBugMessage", [r"\[BUG\] %s"]),
    ("ARP_TalkArea", "_Scanner", [r"ARP_ItemDone\(id\)", r"get_user_aiming\(id,Index,Body,100\)", r"set_task\(5\.0,\"Scan\""]),
    ("ARP_TalkArea", "Scan", [r"arrayset\(g_Bugged\[Index\],0,sizeof g_Bugged\[\]\)", r"scanned you and found %d bugs, which were removed"]),
    ("ARP_TS", "_Weapon", [r"g_GunStats\[Count\]\[ITEMID\] == ItemId", r"if\(!g_GunStats\[Cell\]\[ATTACHMENTS\]\) \{ GiveWeapon\(id\)", r"arpvgui_show_menu\(id,Keys,Menu,-1,g_AttachMenu"]),
    ("ARP_TS", "GiveWeapon", [r"g_Cell\[id\] >= 39 && \(!\(cvar_exists\(\"h9_customweapons\"\) && get_cvar_num\(\"h9_customweapons\"\)\)", r"ARP_SetUserItemNum\(id,Item,ARP_GetUserItemNum\(id,Item\) \+ 1\)",
                              r"ts_giveweapon\(id,g_Cell\[id\],250,g_Attachments\[id\]\)"]),
    ("ARP_TS", "_Ammo", [r"Mode == g_AmmoTypes\[Wpn\] && ts_setuserammo\(id,Wpn,g_WeaponAmmo\[Wpn\]\)", r"You are not wielding any weapon with this ammo type", r"ARP_SetUserItemNum\(id,ItemId,ARP_GetUserItemNum\(id,ItemId\) \+ 1\)"]),
    ("ARP_NPCs", "BankHandle", [r"1\. Withdraw/Deposit\^n2\. Buy ATM Card \(\$10\)\^n3\. Buy Debit Card \(\$100\)"]),
    ("ARP_NPCs", "BankMenuHandle", [r"ARP_FindItemId\(\"ATM Card\",Results,1\)", r"Cash < 10\)", r"ARP_SetUserWallet\(id,Cash - 10\)", r"ARP_FindItemId\(\"Debit Card\",Results,1\)", r"Cash < 100\)", r"ARP_SetUserWallet\(id,Cash - 100\)"]),
    ("ARP_NPCs", "GunshopMenuHandle2", [r"ARP_FindItemId\(g_ModeNames\[Key\],Results,1\)", r"!ARP_GetUserItemNum\(id,ItemId\)", r"You do not have a %s license", r"case 2 : ItemId = -1"]),
    ("ARP_NPCs", "EdekaMenuHandle", [r"Cost = mkt_price\(g_CurNpc\[id\],g_Selling\[g_CurNpc\[id\]\]\[Item\]\[ITEMID\],g_Selling\[g_CurNpc\[id\]\]\[Item\]\[COST\]\)", r"UserCash < Cost", r"ARP_SetUserWallet\(id,UserCash - Cost - Tax\)"]),
    ("ARP_NPCs", "DoctorHeal", [r"get_user_health\(id\) >= 100", r"Cash < g_Heal\[g_CurNpc\[id\]\]"]),
    ("ARP_Siege", "_Writ", [r"writ_town\(id,why,95\)", r"siege_start\(t,clamp\(get_pcvar_num\(p_WritMinutes\),1,1440\),\"writ\",side\)", r"ARP_TakeUserItem\(id,item,1\)", r"siege_say\(id,why\)"]),
    ("ARP_Siege", "writ_town", [r"The writ has no force on this server now", r"You must be alive to use the writ", r"cuffed or in jail", r"belong to no faction", r"You must stand in the town you want to besiege",
                                r"is under siege already", r"Your own faction holds", r"An ally of your faction holds", r"get_pcvar_num\(p_WritWar\) && g_Holder\[t\] != ARP_H9_TEAM_PROLETARIAN && !at_war\(side,g_Holder\[t\]\)",
                                r"g_WritAt\[t\] \+ max\(get_pcvar_num\(p_WritWait\),0\) \* 60", r"here = siege_holders_in\(t,g_Holder\[t\]\)\) < need"]),
    ("ARP_Siege", "H9Writ_Refused", [r"writ_sold_to\(ARP_H9_SideOf\(id\),0\)", r"sold here only to members of a faction that has no recruiter"]),
    ("ARP_Siege", "H9Writ_Buy", [r"The writ is for members\. Join first", r"cost - cash > max\(bank,0\)", r"ARP_SetUserItemNum\(id,g_Writ,have \+ 1\)"]),
    ("ARP_H9Shielding", "Shield", [r"g_Next\[id\] = g_On\[id\] == item \? 0 : item", r"h9_shielding off", r"raise\(id,kind\)"]),
    ("ARP_H9Shielding", "raise", [r"Combat shielding does not work here", r"colour == BLUE \|\| colour == VIOLET", r"colour == VIOLET && !cvar_exists\(\"h9_shielding_violet\"\) \? BLUE \+ 1", r"rate = floatmax\(get_pcvar_float\(p_Rate\),0\.0\)", r"delay = floatmax\(get_pcvar_float\(p_Delay\),0\.0\)"]),
    ("ARP_H9Shielding", "CmdShield", [r"You have no combat shielding", r"ARP_UserUseItem\(id,item \? item : g_KindItem\[best\]\)"]),
    ("ARP_H9Shielding", "CmdEvent", [r"what == EV_BROKE", r"ARP_SetUserItemNum\(id,item,max\(ARP_GetUserItemNum\(id,item\) - 1,0\)\)"]),
    ("ARP_H9Shielding", "item_for", [r"formatex\(key,32,\"%s%d\",g_Prefix\[colour\],points\)"]),
    ("ARP_H9Shielding", "H9Shield_Buy", [r"Combat shielding is for members\. Join first", r"cost - cash > max\(bank,0\)", r"ARP_SetUserItemNum\(id,item,ARP_GetUserItemNum\(id,item\) \+ 1\)"]),
    ("ARP_H9Turrets", "Turret", [r"side != ARP_H9_TEAM_MSR && side != ARP_H9_TEAM_INSURRECTION", r"Join one first", r"standing >= 1", r"You have a turret in the field already",
                                 r"in_hands\(id,TURRET\)", r"tsm_call\(\"TSM_RpTurretPlace\",id,side\)"]),
    ("ARP_H9Turrets", "Pad", [r"Join one first", r"standing >= 2", r"in_hands\(id,PAD\)", r"tsm_call\(\"TSM_RpPadPlace\",id,side\)"]),
    ("ARP_H9Turrets", "H9Turret_Used", [r"ARP_SetUserItemNum\(id,g_Item\[kind\],max\(ARP_GetUserItemNum\(id,g_Item\[kind\]\) - 1,0\)\)"]),
    ("ARP_H9Turrets", "H9Turret_Ride", [r"restrained\(id\)"]),
    ("ARP_H9Turrets", "EventSave", [r"ARP_SetUserItemNum\(id,g_Item\[kind\],ARP_GetUserItemNum\(id,g_Item\[kind\]\) \+ standing\)"]),
    ("ARP_H9Turrets", "H9Turret_Foe", [r"his != side && \(his == ARP_H9_TEAM_MSR \|\| his == ARP_H9_TEAM_INSURRECTION\)", r"ARP_H9_Relation\(side,his\) == H9_REL_WAR", r"wanted_by\(id,side\) > 0"]),
    ("ARP_H9Turrets", "buy", [r"Faction turrets are for members\. Join first", r"cost - cash > max\(bank,0\)"]),
    ("ARP_H9Cloak", "Cloak", [r"end\(id,\"Your cloak is off\.\"\)", r"The cloaking device does not work here", r"Your cloaking device is recharging", r"You are cloaked\. Dealing or taking damage ends it"]),
    ("ARP_H9Cloak", "look", [r"floatclamp\(get_pcvar_float\(p_Opacity\),1\.0,255\.0\)"]),
    ("ARP_H9Cloak", "Tick", [r"now - g_From\[id\] >= time", r"Your cloak has run out"]),
    ("ARP_H9Cloak", "end", [r"g_Next\[id\] = get_gametime\(\) \+ floatmax\(get_pcvar_float\(p_Wait\),0\.0\)"]),
    ("ARP_H9Cloak", "Hurt", [r"You were hit: your cloak is off", r"You attacked: your cloak is off"]),
    ("ARP_H9Trash", "_Scrap", [r"A scrap dealer buys this"]),
    ("ARP_H9Ships", "_Fuel", [r"A canister of ship fuel\. Pour it into a ship at its fuel port"]),
    ("ARP_H9Ships", "_Transponder", [r"Have the Dock Master of a spaceport install it in a ship that is docked there"]),
    ("ARP_H9Ships", "do_fit", [r"sh\[S_LAW\] \| LAW_FITTED \| LAW_QUIET", r"st_item\(id,g_Trans,have - 1\)", r"has one already"]),
    ("ARP_H9Ships", "tank_takes", [r"get_pcvar_num\(p_FuelUnit\)"]),
    ("ARP_H9Ships", "_Scrap", [r"Metal and parts of a ship that is no more"]),
    ("ARP_Inventory", "GearRepair", [r"msscript_gear_repair %d %d", r"clamp\(get_pcvar_num\(p_GearRepair\),1,15\)", r"text\[0\] != '0'\) ARP_SetUserItemNum\(id,item,ARP_GetUserItemNum\(id,item\) \+ 1\)"]),
    ("ARP_NPCs", "AtmHandle", [r"ARP_FindItemId\(\"ATM Card\",Results,1\)", r"The ATM needs an ATM Card"]),
    ("ARP_NPCs", "CmdSay", [r"ARP_FindItemId\(\"Debit Card\",ItemIds,1\)", r"Mode == 1 && ARP_ValidItemId\(ItemIds\[0\]\) && ARP_GetUserItemNum\(id,ItemIds\[0\]\)"]),
    ("ARP_Items", "_Cloning", [r"you come back as from any death, and the policy is used up"]),
    ("ARP_NPCs", "mkt_price", [r"Item == g_CloneItem && Normal > 0\) return max\(1,get_pcvar_num\(p_ClonePrice\)\)", r"Item == g_PickItem && Normal > 0\) return max\(1,get_cvar_num\(\"arp_h9_elockpick_price\"\)\)"]),
    ("ARP_NPCs", "clone_refused", [r"You already hold a Cloning Insurance policy"]),
    ("ARP_Uniforms", "_OxygenTank", [r"Space suits need no air on this server", r"Your suit's air is not known yet", r"Your suit's air is full", r"clamp\(get_pcvar_num\(p_OxyFill\),1,100\)"]),
    ("ARP_Uniforms", "uni_can_use", [r"g_USpace\[u\] \? !get_pcvar_num\(p_Space\) : !get_pcvar_num\(p_On\)"]),
    ("ARP_H9Cloak", "Scan", [r"Your scanning device is recharging", r"g_ScanNext\[id\] = now \+ floatmax\(get_pcvar_float\(p_ScanWait\),0\.0\)", r"get_distance_f\(at,there\) > radius",
                             r"side && his == side && side != ARP_H9_TEAM_PROLETARIAN"]),
    ("ARP_H9Mech", "MechItem", [r"kind != KIND_FREE && side_of\(id\) != kind", r"You aren't trained in how to use this", r"Your last mech was destroyed", r"ARP_SetUserItemNum\(id,item,max\(ARP_GetUserItemNum\(id,item\) - 1,0\)\)"]),
    ("ARP_H9Mech", "H9Mech_Buy", [r"Mechs are for members\. Join first", r"sell\(id,office,H9Mech_Price\(\)\)"]),
    ("ARP_H9Mech", "H9Mech_DealerPrice", [r"containi\(name,dealers\) != -1 \? max\(get_pcvar_num\(p_PriceBm\),0\)"]),
    ("ARP_H9Lockpick", "_ElectronicLockpick", [r"You are drilling a lock already", r"That door stands open already", r"secs = clamp\(get_pcvar_num\(p_Time\),0,120\)"]),
    ("ARP_H9Craft", "_Bench", [r"A bench stands in a town, or aboard a ship, not out here", r"mine >= get_pcvar_num\(p_Own\)", r"ARP_SetUserItemNum\(id,item,had - 1\)"]),
    ("ARP_H9Craft", "_Material", [r"That is a material\. Use it at a crafting bench\."]),
    ("ARP_H9Stalls", "_Stall", [r"A stall stands in a town's market, not out here", r"A stall can only be set down in a market", r"mine >= get_pcvar_num\(p_Own\)", r"ARP_SetUserItemNum\(id,item,had - 1\)"]),
    ("ARP_H9Mining", "_Ore", [r"a Smelter makes metal of it\. The Mineral Trader of the hive's spaceport buys it, about \$%d each"]),
    ("ARP_H9Mining", "_Coal", [r"a Smelter burns one in every smelt\. The Mineral Trader of the hive's spaceport buys it, about \$%d each"]),
    ("ARP_H9Mining", "_Crystal", [r"the Black Markets of the towns buy it, about \$%d each as the market stands", r"It is smuggled: the police take it and fine you for each"]),
    ("ARP_H9Mining", "_Spice", [r"addict_dose\(id\) spice_on\(id\)"]),
    ("ARP_H9Mining", "spice_on", [r"clamp\(get_pcvar_num\(p_SpiceTime\),5,3600\)", r"clamp\(get_pcvar_num\(p_SpiceHealth\),0,100\)"]),
    ("ARP_H9Mining", "PlayerHurt", [r"g_SpiceUntil\[victim\] > now\) f \*= 1\.0 - float\(clamp\(get_pcvar_num\(p_SpiceResist\),0,90\)\)",
                                    r"attacker <= MAX_PLAYERS && attacker != victim && g_SpiceUntil\[attacker\] > now\) f \*= 1\.0 \+ float\(clamp\(get_pcvar_num\(p_SpiceDamage\),0,100\)\)"]),
    ("ARP_H9Mining", "_Clarity", [r"ARP_SetUserItemNum\(id,item,ARP_GetUserItemNum\(id,item\) \+ 1\)", r"addict_cure\(id\)"]),
    ("ARP_H9Mining", "_Ichor", [r"A Medical Bench makes Clarity Serum of it"]),
    ("ARP_H9Carry", "_Backpack", [r"A backpack\. Nothing here weighs anything", r"You carry a better backpack: only the best one counts", r"While you carry it you can carry %d kg more"]),
    ("ARP_H9Carry", "capacity_of", [r"pack == g_Large \? get_pcvar_num\(p_PackLarge\) : get_pcvar_num\(p_PackSmall\)"]),
    ("ARP_H9Carry", "best_pack", [r"g_Large && ARP_GetUserItemNum\(id,g_Large\) > 0"]),
    ("ARP_Commands", "CmdChangeItems", [r"is_str_num\(Arg\) \? \(ItemId = str_to_num\(Arg\)\) : \(Num = ARP_FindItemId\(Arg,Results,2\)\)", r"Num > 1", r"Found more than one item with that name"]),
]


def check_facts(S):
    """the facts of FACTS against the plugin sources: the list of those that no longer hold"""
    bad = []
    seen = {}
    for plugin, func, regs in FACTS:
        try:
            body = func_text(S.plugin_all(plugin), func)
        except GenError as e:
            bad.append("%s %s: %s" % (plugin, func, e))
            continue
        for rg in regs:
            seen[(plugin, func)] = seen.get((plugin, func), 0) + 1
            if not re.search(rg, body):
                bad.append("%s %s: not found: %s" % (plugin, func, rg))
    bad += check_unread(S)
    return bad, sum(seen.values()) + len(UNREAD)


# names that the doc says nothing reads: no plugin source or include of the masters may name them other than the registration (and the handler's definition) in the plugin that has them
UNREAD = [("Subscription", {"ARP_TalkArea.sma": 3, "ARP_NPCs.sma": 1}), ("Prepaid", {"ARP_TalkArea.sma": 1, "ARP_Inventory.sma": 1})]


def check_unread(S):
    bad = []
    d = S.path(SCRIPTING)
    files = [os.path.join(d, f) for f in sorted(os.listdir(d)) if f.endswith(".sma")] + [os.path.join(d, "include", f) for f in sorted(os.listdir(os.path.join(d, "include"))) if f.endswith(".inc")]
    for word, expect in UNREAD:
        found = {}
        for f in files:
            n = sum(1 for ln in strip_source(read_text(f)).split("\n") if word in ln)
            if n:
                found[os.path.basename(f)] = n
        if found != expect:
            bad.append("something reads or names %r besides the lines of the doc (%s): %s" % (word, expect, found))
    return bad


def thirty(s):
    return s


def food_facts(S, items):
    """item name -> (hunger, thirst, drink) from _Food and Eat"""
    by_var = {it["var"]: it["name"] for it in items if it["var"]}
    body = func_text(S.plugin("ARP_HungerMod"), "_Food")
    eat = func_text(S.plugin("ARP_HungerMod"), "Eat")
    out = {}
    for m in re.finditer(r"ItemId == (g_\w+)\) (?:\{ )?CurArray\[2\] = (\d+)( Msg = \"drinking\")?", body):
        out[by_var[m.group(1)]] = dict(hunger=int(m.group(2)), thirst=0, drink=bool(m.group(3)))
    for m in re.finditer(r"ItemId == (g_\w+)\) Msg = \"drinking\" CurArray\[3\]", body):
        out[by_var[m.group(1)]] = dict(hunger=0, thirst=0, drink=True)         # the water: it heals no hunger
    for m in re.finditer(r"CurArray\[1\] == (g_\w+)\) g_Thirst\[id\] = max\(g_Thirst\[id\] - (\d+),0\)", eat):
        out[by_var[m.group(1)]]["thirst"] = int(m.group(2))
    return out


def alcohol_facts(S, items):
    by_var = {it["var"]: it["name"] for it in items if it["var"]}
    body = func_text(S.plugin("ARP_Items"), "_Alcohol")
    return {by_var[m.group(1)]: int(m.group(2)) for m in re.finditer(r"ItemId == (g_\w+)\) Alcohol = (\d+) \* ALCOHOL_MULTIPLE", body)}


def smoke_facts(S, items):
    by_var = {it["var"]: it["name"] for it in items if it["var"]}
    body = func_text(S.plugin("ARP_Items"), "_Smoke")
    return {by_var[m.group(1)]: int(m.group(2)) for m in re.finditer(r"ItemId == (g_\w+)\) Time = (\d+)", body)}


# the hand-written lines, by item name; the food, alcohol, tobacco, gun and ammunition lines are made from the sources below
DOES = {
    "Restricted License": "Only says \"This is a restricted firearms license.\" A gun shop's Restricted menu opens for a player who has one in /items.",
    "Permitted License": "Only says \"This is a non-restricted firearms license.\" A gun shop's Permitted menu opens for a player who has one in /items.",
    "Lighter": "Lights the tobacco in the user's mouth (use a smoke first): costs 10 health, needs more than 10, and puffs of smoke show for as many seconds as the tobacco lasts.",
    "Zippo Lighter": "The same as the Lighter: the two lighters share one handler.",
    "Flashlight": "Gives TS weapon 46 (H9's reTS), a flashlight held in the hand, used up as a gun's item is (held by its item with arp_h9_guns_held 1). Its right click or the flashlight key (impulse 100) turns its light on and off; its left click swings it (10). On an adventure map it is TS's own, as the grenade. A tool to the law (arp_h9_law_tools). Without ARP_TS, or on a game library without it, the item is given back.",
    "Spray Can": "Sprays the player's logo (impulse 201). Each spray, by this item or by the key, uses up one can (\"You need a spray can to use your spray\"): the handler is not marked disposable, the spray is what takes it.",
    "Flashbang": "Flashes every player (bots excepted) within 600 units who has a clear line to the user: white screen, random view kick. Plays an explosion sound. Used up.",
    "Lockpick": "Lock picking on the rotating door (func_door_rotating) in view, within 100 units: a menu of Up, Down, Left, Right. A right key (1 in 4) adds a prong, a wrong one resets the lock 1 time in 6, and every try snaps the pick 1 time in 30 (one used up); with four prongs the menu offers Open Door. Sliding doors are refused.",
    "Electric Lockpick": "Opens the rotating door (func_door_rotating) in view, within 100 units, at once, and is not used up. Sliding doors are refused.",
    "Tazer": "Stuns the living player in view within 200 units: 10 shock damage, half speed for 5 seconds, his weapons dropped. 60 seconds to recharge; not against police (unless the user is the town's law and the cop is of another faction); 1 use in 101 short-circuits and the Tazer is used up. /tazer does the same.",
    "First Aid Kit": "Heals the player in view within 200 units, or the user, by 15 health up to 100. Refused above 99 health and under 50 (\"too badly wounded, get to a doctor\"). One is used up by the handler.",
    "Crack": "Halves the user's health at once and his speed for 12 seconds; blue screen pulses.",
    "Heroin": "Sets the user's health to 75 at once and doubles his speed for 12 seconds; magenta screen pulses.",
    "PCP": "Adds 100 health at once (200 at most); for 12 seconds god mode, a glow and double speed; green screen pulses.",
    "Mushroom": "Adds 50 health at once (200 at most); for 25 seconds double speed, a blue glow and hallucinations.",
    "Cocaine": "Adds 30 health at once (200 at most); a white glow and half speed for 7 seconds.",
    "Acid": "Adds 50 health at once (200 at most); for 180 seconds double speed and hallucinations.",
    "Steel Axe": "Police only (\"You are not a cop\"; where a faction holds the town the user stands in, its members are police too: arp_h9_town_law): smashes the door or breakable in view within 100 units, which is gone for 10 seconds.",
    "Door C2": "Police only (\"You are not a cop\"; the same town law): plants it on the door or breakable in view within 100 units; after 5 seconds it blows (an explosion that hurts players near it) and the door is gone for 5 seconds. Used up.",
    "ATM Card": "Cannot be used (\"walk up to an ATM to use it\"). An ATM droid opens its menu only for a player who has one in /items.",
    "Debit Card": "Only says \"Say /withdraw to use this item\". With one in /items, /withdraw works anywhere and not only facing a teller.",
    "Chlorofoam": "Nothing at all: ARP_Items names a handler _Chlorofoam and defines none, so the core finds no function to run, tells the player nothing and leaves the item in his hands (not used up).",
    "Tape": "Gags the living player in view within 100 units: he cannot talk in chat or team chat, nor (arp_voice 1) in voice, until /removetape. One roll is used up.",
    "Rope": "Ties the living player in view within 100 units to the user: he is pulled toward the user when further than arp_h9_rope_length (150) units, and the rope snaps at four times that. Used on a tied player it frees him; so does /untie. Not used up.",
    "Assassin Knife": "Equips or puts away the knife (not used up). While it is equipped the next hit on a player within 100 units is an instant kill when the victim is not looking at the attacker, and \"missed an assassination\" when he is; either way it is put away. Works only if Ham_TakeDamage reaches the plugin: the plugin logs \"[ARP] Items: Ham_TakeDamage on player is delivered here\" at the first hit of a map when it does.",
    "Cuffs": "Cuffs the player in view within 200 units: his weapons are dropped, he glows red, moves at half speed, cannot attack or use, and is paid no salary. Used on a cuffed player it frees him. Police and the town's law need no Cuffs: /cuff. A civilian's cuffing uses up one Cuffs, which goes back to whoever frees him (not to police or the town's law). A cop cannot be cuffed, unless the user is the town's law and the cop is of another faction.",
    "Motorola RAZR": "Opens the phone menu: Status (On, Invisible, Off), Ring (Ring, Vibrate, Silent) and Place Call, a phonebook of the other living players who carry one of the three phones; the other answers or ignores. The three phones are the same.",
    "Sony Ericsson": "The same as the Motorola RAZR.",
    "Nokia 6820": "The same as the Motorola RAZR.",
    "Radio": "Opens the radio's menu: on and off, the channel (100.0 to 999.9), the encrypted channel of the user's faction (the Republic's arp_h9_radio_msr, the Insurrection's arp_h9_radio_ins), speak. "
             "/r <words> speaks to everybody on the map who carries one on the same channel (docs\\ARP_RADIO.txt).",
    "Phone Subscription": "Cannot be used (\"Use a phone, instead\"). Nothing in any plugin reads it: calls need no subscription. (ARP_NPCs names Subscription only in the market's list of fixed prices, arp_h9_market_fixed.)",
    "Phone Prepaid Card": "Cannot be used (\"Use a phone, instead\"). Nothing in any plugin reads it: calls need no card. (ARP_Inventory's bot loot, arp_h9_botloot_items, may carry one.)",
    "Bug": "Bugs the living player in view within 100 units: the user then reads what that player says ([BUG] lines in chat) until a Bug Scanner clears it, the bugged player dies, or either of them leaves. Used up even when nobody is in view.",
    "Scrap Metal": "Only says \"A scrap dealer buys this.\" Found in trash cans and dumpsters (ARP_H9Trash, configs\\arp\\trash.ini); the Scrap Dealer buys it.",
    "Waste Oil": "The same as Scrap Metal.",
    "Ship Scrap": "Only says \"Metal and parts of a ship that is no more.\" Made by scuttling a ship (arp_h9_ships_scuttle); the Scrap Dealer buys it.",
    "Smuggler's Transponder": "Only says \"Have the Dock Master of a spaceport install it in a ship that is docked there.\" The Dock Master's port menu fits it (once to a ship, one used up): nobody but the "
                              "ship's crew is then told of its landings and departures. Highly illegal.",
    "Faction Transporter": "Takes the transporter pad in the hands, as the Faction Turret's item does its turret: a click sets it down for the user's faction (the Republic or the Insurrection) and uses the "
                           "item up. Two pads of one player are a pair: whoever of the faction steps on one comes out on the other (nobody who is cuffed or in jail). Two in the field at a time. The use key on one opens its menu: "
                           "pick it up, destroy it; .pickup too. A pad in the field is saved as its item. Not on a ship's deck.",
    "Faction Turret": "Takes the sentry turret in the hands, for the user's faction (the Republic or the Insurrection: \"Join one first\" otherwise): its picture lies ahead, green where it may stand, and a click sets it "
                      "down there and uses the item up; using the item again puts it away. One turret in the field at a time. The use key on "
                      "it opens its menu: pick it up, switch it off or on, destroy it; .pickup packs it up too: a turret in the field is saved as its item when the player is saved. It fires at the faction's enemies and at anyone wanted by the faction. Not on a ship's deck: \"A turret can't stand on a ship.\"",
    "Repair Kit": "Mends the weapon in the user's hands, or what he wears, by arp_h9_gear_repair steps (5, at most 15): msscript does it. A kit that mended nothing is put back; any other is used up.",
    "Bug Scanner": "Scans the player in view within 100 units, or the user, for 5 seconds, then finds and removes every bug on him and tells both. Not used up.",
    "Abyss Ichor": "Only says what it is: very rare, from the asteroid's great beasts (msscript's abyss_ichor), and that a Medical Bench makes Clarity Serum of it (crafting_medical.ini).",
}


def special_does(S, items, by):
    """the lines that carry a number of arp.cfg"""
    def cv(plugin, name):
        v = cvar_text(S, plugin, name)
        return v if v is not None else "?"
    if "Writ of Cassus Belli" in by:
        by["Writ of Cassus Belli"]["does"] = (
            "Used in the town whose zone the user stands in: puts it in siege for the user's faction for arp_h9_siege_writ_minutes (%s) minutes, and the writ is used up. Refused, writ kept, with the reason told: "
            "the user is dead, cuffed or in jail, in no faction (or among the Proletarians) or in no town; the town is in siege already, or his faction or an ally holds it; its holder is not at war with his faction "
            "(arp_h9_siege_writ_war %s); a writ was used on that town less than arp_h9_siege_writ_wait (%s) minutes ago; or fewer than arp_h9_siege_writ_holders (%s) of the holders are in it. "
            "A recruiter sells it to its own members; a salesman's list (the Black Market) sells it only to the members of a faction that has no recruiter."
            % (cv("ARP_Siege", "arp_h9_siege_writ_minutes"), cv("ARP_Siege", "arp_h9_siege_writ_war"), cv("ARP_Siege", "arp_h9_siege_writ_wait"), cv("ARP_Siege", "arp_h9_siege_writ_holders")))
    shield = {"Combat Shielding (Yellow)": "yellow", "Combat Shielding (Green)": "green", "Combat Shielding (Blue)": "blue"}
    for name, colour in shield.items():
        if name in by:
            extra = ""
            if colour == "blue":
                extra = " It comes back while it is on: arp_h9_shielding_recharge (%s) points a second after arp_h9_shielding_delay (%s) seconds without a hit." % (
                    cv("ARP_H9Shielding", "arp_h9_shielding_recharge"), cv("ARP_H9Shielding", "arp_h9_shielding_delay"))
            by[name]["does"] = (
                "Switches the shielding on or off (/shield does it with the strongest the user has). On, it takes damage before armour and health: %s points (arp_h9_shielding_%s) as a full one. "
                "What is left stays in the item (it turns into one that says so, shield:%s#<points>: made on demand, not in this catalogue), and one whose points are gone is used up.%s"
                % (cv("ARP_H9Shielding", "arp_h9_shielding_" + colour), colour, colour, extra))
    if "Cloaking Device" in by:
        by["Cloaking Device"]["does"] = (
            "Switches the cloak on or off (/cloak does it too): the user is a faint shimmer (opacity arp_h9_cloak_opacity, %s of 255) whom the bots, soldiers and citizens, neither look for nor attack. It ends by "
            "itself after arp_h9_cloak_time (%s) seconds, when he deals or takes damage, and with death, cuffs, jail or the loss of the item; it can be switched on again arp_h9_cloak_wait (%s) seconds after it ended. Not used up."
            % (cv("ARP_H9Cloak", "arp_h9_cloak_opacity"), cv("ARP_H9Cloak", "arp_h9_cloak_time"), cv("ARP_H9Cloak", "arp_h9_cloak_wait")))
    if "Combat Shielding (Violet)" in by:
        by["Combat Shielding (Violet)"]["does"] = (
            "As the blue one, and the strongest: %s points (arp_h9_shielding_violet) as a full one, and it comes back while it is on (arp_h9_shielding_recharge, arp_h9_shielding_delay). "
            "What is left stays in the item (shield:violet#<points>). A game library that knows no violet (no cvar h9_shielding_violet) shows it as a blue one. Made at a Crafting Bench of Voidstone."
            % cv("ARP_H9Shielding", "arp_h9_shielding_violet"))
    if "Scanning Device" in by:
        by["Scanning Device"]["does"] = (
            "Shows up every cloaked player within arp_h9_scan_radius (%s) units who is not of the user's side (a Proletarian has none) for arp_h9_scan_time (%s) seconds, for everybody to see, and "
            "tells both. Ready again arp_h9_scan_wait (%s) seconds later. Not used up."
            % (cv("ARP_H9Cloak", "arp_h9_scan_radius"), cv("ARP_H9Cloak", "arp_h9_scan_time"), cv("ARP_H9Cloak", "arp_h9_scan_wait")))
    if "Oxygen Tank" in by:
        by["Oxygen Tank"]["does"] = (
            "Fills the air of the user's space suit by arp_h9_oxygen_fill (%s) percent, up to full, and is used up. Kept, with the reason told, when the suit is full, when its air is not known "
            "yet, or while arp_h9_spacesuit or arp_h9_oxygen is 0 (then suits need no air). A spaceport's Dock Master sells it for arp_h9_oxygen_tank_price (%s) while arp_h9_oxygen is 1."
            % (cv("ARP_Uniforms", "arp_h9_oxygen_fill"), cv("ARP_Uniforms", "arp_h9_oxygen_tank_price")))
    if "Cloning Insurance" in by:
        by["Cloning Insurance"]["does"] = (
            "Only says what it is. When permanent death takes its holder, ARP_H9Central uses one up and he comes back as from any death instead of being buried. A character holds one "
            "policy at most: the shop refuses a second. It costs arp_h9_cloning_price (%s) wherever it is sold, whatever the sell line says." % cv("ARP_NPCs", "arp_h9_cloning_price"))
    if "Electronic Lockpick" in by:
        by["Electronic Lockpick"]["does"] = (
            "Drills the lock of the shut door in view, close by, for arp_h9_elockpick_time (%s) seconds: moving away, being hurt or dying stops it and the item is kept. Then the door opens "
            "(any door of the map: a property's, a faction's, a jail cell's, a siege gate) and the item is used up; the faction that holds the town he stands in, if any, wants him with "
            "arp_h9_elockpick_stars (%s) stars. It costs arp_h9_elockpick_price (%s) wherever it is sold."
            % (cv("ARP_H9Lockpick", "arp_h9_elockpick_time"), cv("ARP_H9Lockpick", "arp_h9_elockpick_stars"), cv("ARP_NPCs", "arp_h9_elockpick_price")))
    refused = " (\"You aren't trained in how to use this.\" to anybody else)"
    for name, who in (("Mech (Republic)", "by a member of the Republic only" + refused), ("Mech (Insurrection)", "by a member of the Insurrection only" + refused), ("Mech", "by anybody")):
        if name in by:
            by[name]["does"] = (
                "Sets a mech down before the user, %s, and makes him its owner; the item is used up. E on the mech opens its menu: "
                "climb in and pilot it, load ammunition, pack it back into the item at full health. A character whose mech was destroyed sets down no other for arp_h9_mech_cooldown (%s) seconds; "
                "the item is kept." % (who, cv("ARP_H9Mech", "arp_h9_mech_cooldown")))
    if "Market Stall" in by:
        by["Market Stall"]["does"] = (
            "Sets a stall down before the user, in a market of the map (configs\\arp\\maps\\<map>\\stalls.ini; not on an adventure map), and the item is used up. Its owner fills it with things at "
            "his prices and anybody buys with E; the money goes into his bank, less arp_h9_stalls_tax (%s) percent to the town's treasury. arp_h9_stalls_own (%s) stall a character. "
            "CTRL+E packs it up. Made at a Crafting Bench." % (cv("ARP_H9Stalls", "arp_h9_stalls_tax"), cv("ARP_H9Stalls", "arp_h9_stalls_own")))
    if "Spice" in by:
        by["Spice"]["does"] = (
            "Takes a dose, used up: for arp_h9_spice_time (%s) seconds health and most health are up arp_h9_spice_health (%s) percent, damage taken down arp_h9_spice_resist (%s) percent and "
            "damage dealt to players up arp_h9_spice_damage (%s) percent, under a red rage haze; another dose renews the time. While arp_h9_spice_addiction is 1 (it is %s) each dose adds "
            "arp_h9_spice_addict_dose (%s) to the character's addiction, which brings craving and withdrawal. Always contraband: a search fines arp_h9_spice_fine (%s) a unit. The Black Markets buy it."
            % (cv("ARP_H9Mining", "arp_h9_spice_time"), cv("ARP_H9Mining", "arp_h9_spice_health"), cv("ARP_H9Mining", "arp_h9_spice_resist"), cv("ARP_H9Mining", "arp_h9_spice_damage"),
               cv("ARP_H9Mining", "arp_h9_spice_addiction"), cv("ARP_H9Mining", "arp_h9_spice_addict_dose"), cv("ARP_H9Mining", "arp_h9_spice_fine")))
    if "Clarity Serum" in by:
        by["Clarity Serum"]["does"] = (
            "Cures an addiction to Spice and its withdrawal, used up. With no addiction to cure (or arp_h9_spice_addiction 0) it says so and is put back. A doctor cures it too, "
            "for arp_h9_spice_cure_price (%s). Made at a Medical Bench of Abyss Ichor." % cv("ARP_H9Mining", "arp_h9_spice_cure_price"))
    for name, cvar in (("Small Backpack", "arp_h9_carry_backpack_small"), ("Large Backpack", "arp_h9_carry_backpack_large")):
        if name in by:
            by[name]["does"] = (
                "Nothing to use: carried, it lets the user carry %s (%s) kg more, the best backpack he carries alone counting (the Large Backpack first). Used, it says so, or that a "
                "better one counts, or with arp_h9_carry 0 that nothing weighs anything. It weighs something itself (configs\\arp\\weights.ini). docs\\ARP_CARRY.txt."
                % (cvar, cv("ARP_H9Carry", cvar)))
    if "Ship Fuel" in by:
        by["Ship Fuel"]["does"] = (
            "Only says \"A canister of ship fuel. Pour it into a ship at its fuel port.\" At the fuel port of a ship in its bay the menu loads canisters into the tank, arp_h9_ships_fuel_unit (%s) fuel each. "
            "A spaceport's fuel counter sells canisters for arp_h9_ships_fuel_price (%s) credits each; no NPC's list has it."
            % (cv("ARP_H9Ships", "arp_h9_ships_fuel_unit"), cv("ARP_H9Ships", "arp_h9_ships_fuel_price")))


CRYSTALS_INI = os.path.join(CONFIGS_ARP, "crystals.ini")


def crystal_kinds(S):
    """crystals.ini's kinds as ARP_H9Mining's _Crystal tells them: word -> price, contraband, fine (a kind that leaves one out would keep the plugin's own: this generator stops)"""
    src = S.plugin("ARP_H9Mining")
    out, cur = {}, None
    for ln in S.file(CRYSTALS_INI).split("\n"):
        s = ln.strip()
        if not s or s[0] in ";/":
            continue
        if s[0] == "[":
            cur = out.setdefault(s.replace("[", "").replace("]", "").strip().lower(), dict(price=None, contraband=None, fine=None))
            continue
        if cur is not None and "=" in s:
            key, value = [x.strip() for x in s.split("=", 1)]
            if key.lower() in ("price", "fine"):
                cur[key.lower()] = max(str_to_num(value), 0)
            elif key.lower() == "contraband":
                cur["contraband"] = 1 if str_to_num(value) else 0
    ores = ("iron", "copper", "tin", "silver", "titanium", "iridium", "coal")
    for w, k in out.items():
        if w in ores:
            # the ore is never contraband and never fined: the plugin does not read those lines for it
            if k["price"] is None:
                raise GenError("crystals.ini: [%s] leaves out its price, and this generator does not read the plugin's own" % w)
            k["contraband"], k["fine"] = 0, 0
            continue
        if w != "spice" and (k["price"] is None or k["contraband"] is None or (k["contraband"] and k["fine"] is None)):
            raise GenError("crystals.ini: [%s] leaves out its price or its fine, and this generator does not read the plugin's own" % w)
    if not re.search(r'g_KContra\[SPICE\] = 1', src):
        raise GenError("ARP_H9Mining: Spice is no longer always contraband")
    if not re.search(r'for\(new k = ORE;k < KINDS;k\+\+\)\s*\{\s*g_KContra\[k\] = 0\s*g_KFine\[k\] = 0', src):
        raise GenError("ARP_H9Mining: the ore is no longer never contraband")
    return out


def describe(cat, S):
    """fills it['does'] and it['note'] of every item"""
    items = cat["items"]
    food = food_facts(S, items)
    alc = alcohol_facts(S, items)
    smoke = smoke_facts(S, items)
    by = {it["name"]: it for it in items}
    for name in food:
        f = food[name]
        verb = "Drinks" if f["drink"] else "Eats"
        if not f["hunger"]:
            by[name]["does"] = ("Drinks it: only while thirst is on (arp_thirst_enabled 1) and above 0, else refused and the item kept; a second later it takes %d off thirst and nothing off hunger, "
                                "moving at half speed meanwhile." % f["thirst"])
            continue
        extra = (" It also takes %d off thirst (arp_thirst_enabled 1)." % f["thirst"]) if f["thirst"] else ""
        refuse = "Refused, item kept, while hunger is 0%s." % (" and thirst is 0" if f["drink"] else "")
        by[name]["does"] = "%s it: takes %d off hunger at 5 a second, moving at half speed meanwhile.%s %s" % (verb, f["hunger"], extra, refuse)
    for name, n in alc.items():
        by[name]["does"] = "Drinks it: adds %d blood alcohol (a HUD line), which falls 1 every 4 seconds. Above 70 the user stumbles about with a yellow glow; above 100 the screen fades to black." % n
    for name, t in smoke.items():
        by[name]["does"] = "Puts it in the mouth for %d seconds of smoke; a Lighter or Zippo Lighter lights it. Used up." % t
    for name, text in DOES.items():
        if name not in by:
            raise GenError("DOES names %s, which is no item" % name)
        by[name]["does"] = text
    for it in items:
        g = it.get("gun")
        if g:
            if g["attach"]:
                first = "Opens the attachment menu (%s), then gives TS weapon %d (%s)." % (", ".join(g["attach"]), g["weapon"], g["tsw"])
            else:
                first = "Gives TS weapon %d (%s) at once: it has no attachment menu." % (g["weapon"], g["tsw"])
            custom = ""
            if g["weapon"] >= 39:
                custom = " With h9_customweapons 0 the gun is not given: the item is put back and the player told."
            it["does"] = first + " Used up." + custom
        a = it.get("ammo")
        if a:
            parts = []
            for f in a["fits"]:
                parts.append("%s %d" % (f["item"] if f["item"] else f["tsw"] + " (no item)", f["cap"]))
            it["does"] = "Refills the gun in hand to its cap when it takes this ammunition: %s. With any other gun in hand the item is kept." % ", ".join(parts)
    crystal = crystal_kinds(S) if any(it["handler"] in ("_Crystal", "_Ore", "_Coal") for it in items) else {}
    for it in items:
        if it["handler"] == "_Bench":
            it["does"] = ("Sets the bench down before the user, where there is room, out of the way and not too near another (not on an adventure map, unless on a ship's deck), and the item is used up. It stays, "
                          "anybody crafts at it with E, and CTRL+E by its owner turns it or packs it up. arp_h9_craft_own (%s) bench of a kind a character on a map. Its recipes: "
                          "configs\\arp\\crafting_%s.ini." % (cvar_text(S, "ARP_H9Craft", "arp_h9_craft_own"), it["bench"]))
        elif it["handler"] == "_Material":
            it["does"] = "Only says \"That is a material. Use it at a crafting bench.\" One of the materials the [items] sections of crafting.ini and the benches' files name: recipes make it and use it."
        elif it["handler"] == "_Crystal":
            k = crystal.get(it["name"].split(" ")[0].lower())
            if k is None:
                raise GenError("crystals.ini has no kind for %s" % it["name"])
            it["does"] = ("Only says what the Black Markets of the towns pay for it, about $%d each as the market stands (crystals.ini)%s. Broken from the asteroid's crystals with the "
                          "Mining Laser; crafting uses it." % (k["price"], ", and that it is smuggled: the police take it and a search fines $%d a unit" % k["fine"] if k["contraband"] else ""))
        elif it["handler"] == "_Ore":
            k = crystal.get(it["name"].split(" ")[0].lower())
            if k is None:
                raise GenError("crystals.ini has no kind for %s" % it["name"])
            it["does"] = ("Only says that a Smelter makes metal of it and that the hive's Mineral Trader buys it, about $%d each (crystals.ini). Broken from the asteroid's ore with the Mining "
                          "Laser; never contraband. A Smelter makes it into %s (crafting_smelter.ini)." % (k["price"], it["desc_full"].split("makes ")[-1].split(" of it")[0]))
        elif it["handler"] == "_Coal":
            k = crystal.get(it["name"].split(" ")[0].lower())
            if k is None:
                raise GenError("crystals.ini has no kind for %s" % it["name"])
            it["does"] = ("Only says that a Smelter burns one in every smelt and that the hive's Mineral Trader buys it, about $%d each (crystals.ini). Broken from the asteroid's ore "
                          "with the Mining Laser; never contraband. The Smelter's fuel: every smelting recipe takes one Coal, or 2 Waste Oil in its \"(oil)\" twin, which takes half as "
                          "long again (crafting_smelter.ini)." % k["price"])
    for it in items:
        if it["handler"] == "_Scrap" and it["plugin"] == "ARP_H9Trash" and "does" not in it:
            it["does"] = "Only says \"A scrap dealer buys this.\" Found in trash cans and dumpsters (ARP_H9Trash, configs\\arp\\trash.ini); the Scrap Dealer buys it."
    special_does(S, items, by)
    for it in items:
        un = it.get("uniform")
        if un and un["space"]:
            it["does"] = ("Puts the space suit on, whatever the wearer's faction: its model follows his look (uniforms.ini's map, male, female and blond lines); used again, takes it off. Worn, it "
                          "keeps him alive on an airless map, on its own air while arp_h9_oxygen is 1 (the Oxygen Tank fills it). It is no disguise. A spaceport's Dock Master sells it for "
                          "arp_h9_spacesuit_price (%s)." % cvar_text(S, "ARP_Uniforms", "arp_h9_spacesuit_price"))
        elif un and un["custom"]:
            it["does"] = "Asks for a model's name (a folder of models\\player) and puts that model on, whatever the wearer's faction; used again, takes it off or asks for another. A model that is not installed, or that is in a faction's list, is refused. It is no disguise."
        elif un:
            who = {"msr": "the Middle Sea Republic", "ins": "the Insurrection", "pro": "the Proletarians"}.get(un["faction"].lower(), un["faction"])
            it["does"] = "Opens a picker of the models of %s, then of the variants of the one picked, and puts it on; used again, takes it off. " % (un["job"] and "its own list (uniforms.ini)" or who)
            it["does"] += "Any faction may wear it while arp_h9_uniforms_disguise is 1." if un["anyone"] else ("The %s only." % un["job"] if un.get("job") else "Its members only.")
    for it in items:
        if "does" not in it:
            raise GenError("no 'what it does' line for %s" % it["name"])
    # the notes
    for it in items:
        notes = []
        if it["cond"] == "arp_h9_restraints":
            notes.append("only while arp_h9_restraints is 1")
        for c in it.get("conds", []):
            notes.append("only while %s is 1" % c)
        if it.get("gun") and it["gun"]["weapon"] >= 39:
            notes.append("the gun is given only while h9_customweapons is 1")
        if not it["handler_defined"]:
            notes.append("no handler: using it does nothing")
        if it.get("uniform"):
            notes.append("worn only while %s is 1" % ("arp_h9_spacesuit" if it["uniform"]["space"] else "arp_h9_uniforms"))
            if it["uniform"]["custom"]:
                notes.append("only while arp_h9_uniforms_custom is 1")
        if it["name"] in ("Phone Subscription", "Phone Prepaid Card"):
            notes.append("no code reads it")
        if it["name"] in ("Steel Axe", "Door C2"):
            notes.append("police only")
        if not it["sold"]:
            notes.append("not sold by any NPC")
        it["note"] = "; ".join(notes)


# ---------------------------------------------------------------------------------------------------------------------------------------------------- the document
MAPNAME = {"h9_tsrp_hive": "hive", "h9_tsrp_newbyzantium": "New Byzantium"}
LINE_MAX = 199


def wrap(text, width):
    return textwrap.wrap(text, width=width, break_long_words=True, break_on_hyphens=False) or [""]


def table(cols, rows, indent=2, sep="  "):
    """a plain text table: cols is [(title, width, 'l' or 'r')], rows are lists of cell texts; a cell is wrapped to its column's width and a row is as high as its tallest cell"""
    def cell(s, w, a):
        return s.rjust(w) if a == "r" else s.ljust(w)
    out = [(" " * indent + sep.join(cell(t, w, a) for t, w, a in cols)).rstrip(), " " * indent + sep.join("-" * w for t, w, a in cols)]
    for row in rows:
        cells = [wrap(c, w) for c, (t, w, a) in zip(row, cols)]
        for i in range(max(len(c) for c in cells)):
            out.append((" " * indent + sep.join(cell(c[i] if i < len(c) else "", w, a) for c, (t, w, a) in zip(cells, cols))).rstrip())
    return out


def para(text, indent=2, width=170):
    return [" " * indent + ln for ln in textwrap.wrap(text, width=width - indent, break_on_hyphens=False)]


def entries(pairs, indent, width=170):
    """'Name price' entries joined by ', ' and wrapped between entries, never inside one"""
    lines, cur = [], ""
    for i, (n, p) in enumerate(pairs):
        e = "%s %s" % (n, p) + ("," if i < len(pairs) - 1 else "")
        if cur and len(indent * " ") + len(cur) + 1 + len(e) > width:
            lines.append(" " * indent + cur)
            cur = e
        else:
            cur = (cur + " " + e) if cur else e
    if cur:
        lines.append(" " * indent + cur)
    return lines


def names_on(npcs):
    """NPC names with a count for a name that stands more than once on the map"""
    order, count = [], {}
    for n in npcs:
        if n not in count:
            order.append(n)
        count[n] = count.get(n, 0) + 1
    return ", ".join(n if count[n] == 1 else "%s (%d)" % (n, count[n]) for n in order)


def role_maps_tag(r):
    maps = role_maps(r)
    if len(maps) == 2:
        return ""
    return " [%s only]" % MAPNAME[maps[0]]


def sold_text(it, cat):
    if not it["sold"]:
        return "not sold by any NPC"
    out = []
    for role, price, menu in it["sold"]:
        r = cat["shops"][role]
        tag = role_maps_tag(r)
        if menu is None:
            out.append("%s %d%s" % (role, price, tag))
        elif menu == "bank":
            out.append("%s %d (the bank menu)%s" % (role, price, tag))
        elif menu == "recruit":
            out.append("%s %d (its menu, to members)%s" % (role, price, tag))
        elif menu == "dealer":
            out.append("%s %d (a row ARP_H9Mech adds to its list)%s" % (role, price, tag))
        else:
            need = GUN_MENU_NEEDS[menu]
            out.append("%s %d (%s menu: %s)%s" % (role, price, GUN_MENU[menu], ("needs a " + need) if need else "no licence needed", tag))
    return "; ".join(out)


PLUGIN_TITLE = {
    "ARP_HungerMod": "food",
    "ARP_Items": "licences, tobacco, lighters, tools, drinks, drugs, door breakers, cards, the tazer, chlorofoam, Tape and Rope, the Assassin Knife, Cloning Insurance",
    "ARP_JailMod": "Cuffs",
    "ARP_TalkArea": "phones, subscriptions, bugs",
    "ARP_TS": "guns and ammunition",
    "ARP_Uniforms": "uniforms, the Oxygen Tank",
    "ARP_Siege": "the Writ of Cassus Belli",
    "ARP_H9Ships": "ship fuel, the smuggler's transponder, ship scrap",
    "ARP_H9Trash": "scrap from the trash cans",
    "ARP_H9Shielding": "combat shielding",
    "ARP_H9Turrets": "the faction turret, the faction transporter",
    "ARP_H9Cloak": "the cloaking device, the scanning device",
    "ARP_Inventory": "the Repair Kit",
    "ARP_H9Mech": "mechs",
    "ARP_H9Lockpick": "the Electronic Lockpick",
    "ARP_H9Craft": "crafting benches and materials, the Smelter and its metals",
    "ARP_H9Stalls": "the market stall",
    "ARP_H9Mining": "crystals, Spice, Clarity Serum, Abyss Ichor, the ore",
    "ARP_H9Carry": "the backpacks",
    "ARP_H9Radio": "the Radio",
}


def runs(numbers):
    """[(first, last)] of the unbroken runs of a list of numbers in order"""
    out = []
    for n in numbers:
        if out and n == out[-1][1] + 1:
            out[-1] = (out[-1][0], n)
        else:
            out.append((n, n))
    return out


def number_ranges(cat):
    """plugin -> the runs of its numbers with arp_h9_restraints 1, and the same with 0 (None when it has no item then): one run, or two for a plugin with a late step"""
    out = {}
    for p in cat["register_order"]:
        a = [it["no"] for it in cat["items"] if it["plugin"] == p]
        b = [it["no_r0"] for it in cat["items"] if it["plugin"] == p and it["no_r0"] is not None]
        out[p] = (runs(a), runs(b) if b else None)
    return out


NUMBER_WORD = {1: "One", 2: "Two", 3: "Three", 4: "Four", 5: "Five", 6: "Six", 7: "Seven", 8: "Eight", 9: "Nine", 10: "Ten", 11: "Eleven", 12: "Twelve", 13: "Thirteen", 14: "Fourteen",
               15: "Fifteen", 16: "Sixteen", 17: "Seventeen", 18: "Eighteen", 19: "Nineteen", 20: "Twenty"}


def span(t):
    """a run (first, last), or a list of runs"""
    if t is None:
        return "none"
    if isinstance(t, list):
        return " and ".join(span(r) for r in t)
    return "%d" % t[0] if t[0] == t[1] else "%d to %d" % t


def section_items(cat, plugin):
    items = [it for it in cat["items"] if it["plugin"] == plugin]
    nw = max(len(it["name"]) for it in cat["items"])
    lines = []
    cols = [("NO", 3, "r"), ("R0", 3, "r"), ("NAME", nw, "l"), ("DISP", 4, "l"), ("CUT", 3, "l"), ("DESCRIPTION", DESC_LEN, "l"), ("NOTE", 50, "l")]
    rows = [[str(it["no"]), str(it["no_r0"]) if it["no_r0"] is not None else "-", it["name"], "Yes" if it["disposable"] else "No", "cut" if it["truncated"] else "", it["description"], it["note"]]
            for it in items]
    lines += table(cols, rows)
    lines.append("")
    cols = [("NO", 3, "r"), ("NAME", nw, "l"), ("WHAT USING IT DOES", 82, "l"), ("SOLD BY", 52, "l")]
    rows = []
    for it in items:
        does = it["does"]
        if it["truncated"]:
            does += " Full description: \"%s\"" % it["desc_full"]
        rows.append([str(it["no"]), it["name"], does, sold_text(it, cat)])
    lines += table(cols, rows)
    return lines


def section_guns(cat):
    guns = [it for it in cat["items"] if it.get("gun")]
    nw = max(len(it["name"]) for it in cat["items"])
    cols = [("NO", 3, "r"), ("NAME", nw, "l"), ("TS WEAPON", 18, "l"), ("CLASS", 14, "l"), ("AMMUNITION ITEM", 20, "l"), ("CAP", 3, "r"), ("ATTACHMENTS", 41, "l")]
    rows = []
    for it in guns:
        g = it["gun"]
        rows.append([str(it["no"]), it["name"], "%d %s" % (g["weapon"], g["tsw"]), g["cls"], g["ammo_item"] or "none", str(g["cap"]) if g["ammo_item"] else "-", ", ".join(g["attach"]) or "none"])
    return table(cols, rows)


def section_shops(cat):
    out = []
    for role in ROLE_ORDER:
        r = cat["shops"].get(role)
        if not r:
            continue
        kind = {"shop": "shop", "bank": "bank", "doctor": "doctor", "gunshop": "gunshop", "atm": "atm", "recruiter": "recruiter"}[r["type"]]
        head = "%s (%s)" % (role, kind)
        out.append("  " + head)
        for mp in MAPS:
            if r["npcs"][mp]:
                out.append("    %s: %s" % (MAPNAME[mp], names_on(r["npcs"][mp])))
        if r["type"] == "doctor" and r["heal"] is not None:
            out.append("    Heal Me $%d (1 health a second until 100; the player cannot move meanwhile), then" % r["heal"])
        if r["type"] == "bank":
            out.append("    Withdraw/Deposit (say /withdraw <amount> or /deposit <amount> facing it, or /withdraw with a Debit Card anywhere), then")
            out.extend(entries(r["bank"], 4))
        if r["type"] == "atm":
            out.append("    needs an ATM Card in /items; withdraws or deposits 10, 20, 50, 100, 250, 500 or 1000")
        if r["type"] == "recruiter":
            out.append("    its menu joins the faction (the job in its hirejob line) or leaves it (arp_h9_recruit)" + ("; to its members it also sells, paid from the wallet and then the bank:" if r["recruit"] else ""))
            out.extend(entries(r["recruit"], 4))
        if r["sells"]:
            out.extend(entries([(n, p) for n, p in r["sells"]], 4))
        if r["gear"]:
            out.append("    Gear of the adventure (items made on demand by ARP_Inventory: not in this catalogue; docs\\ARP_INVENTORY.txt, section 12), its price and in brackets how many one purchase gives:")
            out.extend(entries([(g[0], "%d (%d)" % (g[1], g[2])) for g in r["gear"]], 4))
        if r["type"] == "gunshop":
            out.append("    three menus; a menu opens only for a player who has the licence of its name in /items, and the Licenses menu opens for anyone")
            for k in (0, 1, 2):
                need = GUN_MENU_NEEDS[k]
                out.append("    %s%s:" % (GUN_MENU[k], (" (needs a %s)" % need) if need else " (no licence needed)"))
                out.extend(entries([(n, p) for n, p in r["guns"][k]], 6))
        out.append("")
        if r["dealer"]:
            # below the list and apart from it: the row is no npcs.ini line
            out.append("    ARP_H9Mech adds a row of its own to that list, for anybody (its NPCs' names hold arp_h9_mech_dealers): %s" % ", ".join("%s %d" % e for e in r["dealer"]))
            out.append("")
    return out


NOT_SOLD_WHY = [
    ("the six drugs", ["Crack", "Heroin", "PCP", "Mushroom", "Cocaine", "Acid"]),
    ("the Assassin Knife", ["Assassin Knife"]),
    ("the six guns with the class Prohibited that no gun shop line names", None),
    ("the ammunition of three of those guns (the M60E3 takes 5.56mm NATO Ammo, which is sold)", None),
]


def page_commands(pages):
    names = [("arp_itemlist %d" % k) if k else "arp_itemlist" for k in pages]
    return ", ".join(names[:-1]) + " and " + names[-1] if len(names) > 1 else "".join(names)


def own_guns(items):
    """'39, 40 and 42': the TS weapon numbers of H9's own guns (from 39) that have an item"""
    w = [str(it["gun"]["weapon"]) for it in items if it.get("gun") and it["gun"]["weapon"] >= 39]
    return ", ".join(w[:-1]) + " and " + w[-1] if len(w) > 1 else "".join(w)


def not_sold_groups(cat):
    """[(label, names)] of the items no NPC sells, grouped; what no group takes is in Other"""
    ns = [it for it in cat["items"] if not it["sold"]]
    groups = [("Drugs", [it for it in ns if it["handler"] in ("_Crack", "_Heroin", "_PCP", "_Mushroom", "_Cocaine", "_Acid")]),
              ("Uniforms", [it for it in ns if it.get("uniform")]),
              ("Guns (Prohibited)" if all(it["gun"]["cls"] == "Prohibited" for it in ns if it.get("gun")) else "Guns", [it for it in ns if it.get("gun")]),
              ("Their ammunition", [it for it in ns if it.get("ammo")]),
              ("Scrap", [it for it in ns if it["handler"] == "_Scrap"]),
              ("Ship fuel", [it for it in ns if it["handler"] == "_Fuel"]),
              ("Benches, the stall", [it for it in ns if it["handler"] in ("_Bench", "_Stall")]),
              ("Crafting materials", [it for it in ns if it["handler"] == "_Material"]),
              ("The asteroid", [it for it in ns if it["plugin"] == "ARP_H9Mining"])]
    taken = {it["name"] for g in groups for it in g[1]}
    out = [(label, [it["name"] for it in its]) for label, its in groups if its]
    rest = [it["name"] for it in ns if it["name"] not in taken]
    if rest:
        out.insert(1, ("Other", rest))
    return out


def oddities(cat):
    items = cat["items"]
    out = []
    for it in items:
        if not it["handler_defined"]:
            out.append("%s (%d) is sold%s and has no handler: ARP_Items registers \"%s\" and defines no function of that name, so using it does nothing at all: the core finds no function to run, tells the player "
                       "nothing and leaves the item in his hands."
                       % (it["name"], it["no"], " for $%s" % "/".join(str(p) for r, p, m in it["sold"]) if it["sold"] else "", it["handler"]))
    if cat["other_r0"]:
        out.append("With arp_h9_restraints 0 a sell line can sell another item than it does with 1: ARP takes the shortest name that holds the text, so %s." % "; ".join(
            "\"%s\" sells %s (%s)" % (t, o, ", ".join(sorted(rr for tt, oo, rr in cat["other_r0"] if (tt, oo) == (t, o)))) for t, o in sorted({(t, o) for t, o, rr in cat["other_r0"]})))
    out.append("Phone Subscription (%d) and Phone Prepaid Card (%d) are never read: calls need neither, and a character with one has nothing more than one without."
               % (cat["by_name"]["Phone Subscription"]["no"], cat["by_name"]["Phone Prepaid Card"]["no"]))
    for it in items:
        g = it.get("gun")
        if g and g.get("calibre_note"):
            out.append("%s (%d): the description says %s, but the ammunition it takes is %s." % (it["name"], it["no"], g["calibre"], g["ammo_item"]))
    nokind = [it for it in items if it.get("gun") and it["gun"]["calibre"] and not it["gun"]["ammo_item"]]
    if nokind:
        out.append("%s: no ammunition item refills %s (their ammunition type in ARP_TS is 0)." % (" and ".join("%s (%d)" % (i["name"], i["no"]) for i in nokind), "it" if len(nokind) == 1 else "them"))
    typo = [it for it in items if it.get("gun") and it["gun"]["cls_raw"] != it["gun"]["cls"]]
    if typo:
        out.append("The description of %s spells the class \"Non-Restriced\"; the list prints it so." % " and ".join("%s (%d)" % (i["name"], i["no"]) for i in typo))
    for nm in ("First Aid Kit", "Spray Can", "Tape", "Cuffs", "Lockpick", "Tazer"):
        if nm in cat["by_name"] and cat["by_name"][nm]["disposable"]:
            raise GenError("%s is disposable: the DISP sentence is wrong" % nm)
    out.append("DISP says No for the First Aid Kit, the Spray Can, Tape and Cuffs, which the handler (or, for the Spray Can, the spray key) still takes away, and for the Lockpick (it can snap) and the Tazer "
               "(it can short-circuit): the column is only what the core does after the handler has run.")
    return out


def render_doc(cat):
    items = cat["items"]
    rng = number_ranges(cat)
    r1, r0 = cat["total_r1"], cat["total_r0"]
    L = []
    add = L.append
    add("ARP ITEMS: THE CATALOGUE OF H9'S APOLLO RP")
    add("=" * 42)
    add("")
    L += para("Every item a character can carry on H9's two roleplay maps (h9_tsrp_hive and h9_tsrp_newbyzantium): its number, its name, what the game's own list prints for it, what using it does, and which shop "
              "sells it for how much. There are %d (%d with arp_h9_restraints 0). docs\\ARP_CONTENT.txt, section 5, has the counts and the shops in prose; this file is the catalogue." % (r1, r0))
    L += para("The tables are written by tools\\gen_items.py from the plugins' sources and the two npcs.ini files, and tools\\check_items.py compares them with what the game prints (arp_itemlist) and with "
              "docs\\ARP_CONTENT.txt (section 13 says how to run both). Apollo RP's ARP_BCompat, ARP_CS and ARP_TFC register items for other games; H9 does not run them and they are not here. "
              "The adventure's gear (ammo_special#0 and the like) is made on demand and is no registered item: docs\\ARP_INVENTORY.txt, section 12, lists it.")
    add("")
    add("  CONTENTS")
    toc = ["Listing items in the game, and what the number is", "Giving an item (admins)", "How to read the tables"]
    secno = 4
    plug_secs = {}
    for p in cat["register_order"]:
        n = cat["counts"][p]
        toc.append("%s: %s (%d)" % (p, PLUGIN_TITLE[p], n) if p != "ARP_TS" else "ARP_TS: guns (%d) and ammunition (%d)" % (sum(1 for it in items if it.get("gun")), sum(1 for it in items if it.get("ammo"))))
        plug_secs[p] = secno
        secno += 1
    toc += ["What each shop role sells", "Not sold by any NPC", "Odd things the code does", "Keeping this file true"]
    for i, t in enumerate(toc, 1):
        add("    %d. %s" % (i, t))
    add("")
    add("")

    # 1
    add("1. LISTING ITEMS IN THE GAME, AND WHAT THE NUMBER IS")
    add("-" * 52)
    add("")
    add("  In the game's console (the ~ key) any player can type")
    add("")
    pages = list(range(0, r1, 30))
    for k in pages:
        add("      %s items %d to %s" % (("arp_itemlist" + (" %d" % k if k else "")).ljust(21), k + 1, "the last" if k == pages[-1] else str(k + 30)))
    add("")
    L += para("It is a command of a player's own console: it prints there, and the server's console does not know it (\"Unknown command\"). A page is arp_items_per_page items (30). The number after the command is the "
              "last item of the page before, and every page that is not the last ends with the command for the next one. A number past the last item answers \"No jobs to display at this area.\" "
              "(the core reuses the job list's words). A line reads")
    add("")
    add("      #<number>   <name>   <Yes or No>   <description>")
    add("")
    L += para("Yes is the item's disposable flag. The description is cut to 63 characters, as the core stores it. A player's own items: say /items (an H9 client opens the inventory window).")
    add("")
    last = (", with %s last, where build.bat appends it" % ", ".join(cat["not_listed"])) if cat["not_listed"] else ""
    L += para("THE NUMBER is the item's id. The core counts the calls of ARP_RegisterItem from 1 each time a map loads: ARP_Core runs the forward ARP_RegisterItems once, in its precache, and AMX Mod X calls the "
              "plugins in the order of configs\\plugins.ini, so the number follows the plugin order and, inside a plugin, the order of its calls. The order this file uses is H9's (plugins.ini's%s):" % last)
    add("")
    L += para(", ".join(cat["plugin_order"]), indent=6)
    add("")
    L += para("%s of them register items (ARP_PayScale and the others do not): %s. Moving a plugin in plugins.ini, a new plugin that registers items or a new item in one renumbers what follows. A character's "
              "items are kept by name (the table arp_items holds \"<character key>|<item name>\"), so a renumbering moves nobody's things; but a number typed into arp_createitems, or noted down, then means another item."
              % (NUMBER_WORD.get(len(cat["register_order"]), str(len(cat["register_order"]))), ", ".join("%s %s" % (p, span(rng[p][0])) for p in cat["register_order"])))
    add("")
    late = [it for it in items if it.get("late")]
    if late:
        lp = [p for p in cat["register_order"] if any(it["plugin"] == p for it in late)]
        L += para("THE LATE STEP. Items a plugin gained after the plugins after it had theirs would renumber all of those, so %s register them from the forward ARP_RegisterLateItems (the function "
                  "late_items()), which ARP_Core runs in its precache right after ARP_RegisterItems has run in every plugin, and before ARP_Init, where ARP_NPCs reads what the salesmen of "
                  "npcs.ini trade in: they take the numbers after every item of ARP_RegisterItems, in plugin order: %s. ARP_H9Craft does so for a bench whose [benches] line ends in \", late\" and the [items] of its crafting_<word>.ini."
                  % (" and ".join(lp), "; ".join("%s %s (%s)" % (p, span(runs([it["no"] for it in late if it["plugin"] == p])), ", ".join(it["name"] for it in late if it["plugin"] == p)) for p in lp)))
        add("")
    gone = [it for it in items if it["no_r0"] is None]
    shifted = sorted({it["no"] - it["no_r0"] for it in items if it["no_r0"] is not None})
    first_shift = min(it["no"] for it in items if it["no_r0"] is not None and it["no"] != it["no_r0"])
    firsts = []
    for d in shifted:
        if d:
            f = [it for it in items if it["no_r0"] is not None and it["no"] - it["no_r0"] == d][0]
            firsts.append("from %s (%d) on, %d lower" % (f["name"], f["no"], d))
    L += para("arp_h9_restraints (configs\\arp\\arp.cfg, 1 as shipped) decides whether %s exist; ARP_Items and ARP_JailMod read it from arp.cfg when the items are registered, so a change needs a map change. "
              "With 0 there are %d items: those before %s (%d) keep their numbers, and a later one is lower by the number of those missing before it (%s). Both numbers are in the tables: NO is "
              "the number with the shipped 1, R0 the number with 0."
              % (", ".join("%s (%d)" % (it["name"], it["no"]) for it in gone[:-1]) + " and %s (%d)" % (gone[-1]["name"], gone[-1]["no"]), r0, [it for it in items if it["no"] == first_shift][0]["name"], first_shift,
                 "; ".join(firsts)))
    add("")
    by_switch = {}
    for it in items:
        for c in it.get("conds", []):
            by_switch.setdefault(c, []).append(it["name"])
    if by_switch:
        L += para("Some items are registered only while a switch of arp.cfg is 1 (a change needs a map change). All of these are 1 as shipped, so all are in the tables: %s."
                  % "; ".join("%s: %s" % (c, ", ".join(ns)) for c, ns in by_switch.items()))
        add("")
    if cat["off"]:
        L += para("Items whose switch is 0 in arp.cfg are not registered and not in the tables: %s." % ", ".join("%s (%s)" % (o["name"], o["switch"]) for o in cat["off"]))
        add("")
    L += para("Not in the catalogue: ARP_H9Ships makes one item for every ship, \"Ship Deed H9-<number>\" (and one for the next ship), when it reads the ships' books in ARP_Init, after every item of this file, "
              "so the deeds take the numbers after %d and there are as many as the database has ships. The adventure's gear (a key such as ammo_special#0, made on demand by ARP_Inventory) is not "
              "registered at all; it is listed in docs\\ARP_INVENTORY.txt, section 12." % r1)
    add("")
    add("")

    # 2
    add("2. GIVING AN ITEM (ADMINS)")
    add("-" * 26)
    add("")
    add("  An ARP admin (docs\\ARP_ADMINS.txt, section 8) gives items from the server's console or from his own:")
    add("")
    add("      arp_createitems \"<player>\" \"<item name or part of it>\" <n>")
    add("      arp_createitems \"<player>\" <number> <n>")
    add("")
    amb = cat["ambiguous"]
    L += para("The item is a number from this file or a part of a name, in any case. A part that fits two items is refused (\"Found more than one item with that name.\"): %s. So is any other part that "
              "two names hold, such as \"GLOCK\" or \"Ammo\"; say more of the name, or give the number. arp_removeitems and arp_setitems take the same arguments (docs\\ARP_COMMANDS.txt, 6)."
              % ", ".join("\"%s\" (it is in %s)" % (k, " and ".join("\"%s\"" % o for o in v)) for k, v in amb.items()))
    add("")
    add("")

    # 3
    add("3. HOW TO READ THE TABLES")
    add("-" * 25)
    add("")
    L += para("Each plugin has a list table (what the game prints, with the numbers) and a table of what its items do and where they are sold; the ARP_TS section has a third, of its guns.")
    add("")
    add("    NO            the number with arp_h9_restraints 1, as shipped.  R0: the number with 0; \"-\" for an item that does not exist then.")
    add("    NAME          as the list prints it.")
    add("    DISP          Yes: the core takes one away after the item's handler has run. No: it stays, unless the handler takes one itself (each line says).")
    add("    CUT           \"cut\" where the stored description is longer than the 63 characters the list prints; the whole text is in the next table.")
    add("    DESCRIPTION   as the list prints it, spelling and all.")
    add("    NOTE          what is special about the item.")
    add("    SOLD BY       the shop role and its price in credits. A role is one stock: every NPC of a role, on both maps, sells the same things at the same prices (section %d names the NPCs)." % (4 + len(cat["register_order"])))
    add("                  \"not sold by any NPC\": no shop line, gun shop line or bank menu names the item. An admin gives it (arp_createitems), or players hand it on.")
    add("                  A gun shop's price comes with the licence its menu asks for; a shop (the Black Market too) asks for none.")
    add("")
    add("")

    # plugin sections
    for p in cat["register_order"]:
        n = cat["counts"][p]
        sec = plug_secs[p]
        title = "%d. %s: %s (%d)" % (sec, p, PLUGIN_TITLE[p], n)
        if p == "ARP_TS":
            title = "%d. ARP_TS: guns (%d) and ammunition (%d)" % (sec, sum(1 for it in items if it.get("gun")), sum(1 for it in items if it.get("ammo")))
        add(title)
        add("-" * len(title))
        add("")
        a, b = rng[p]
        L += para((("Number %s" if len(a) == 1 and a[0][0] == a[0][1] else "Numbers %s") % span(a)) + ((" (with arp_h9_restraints 0: %s)." % span(b)) if b else " (with arp_h9_restraints 0 the item does not exist).")
                  + ((" The second run is the late step's (section 1): %s." % ", ".join(it["name"] for it in items if it["plugin"] == p and it.get("late"))) if len(a) > 1 else ""))
        add("")
        L += section_items(cat, p)
        add("")
        if p == "ARP_TS":
            L += para("On an adventure map (arp_h9_adventure_on) ARP_TS registers none of this unless arp_h9_gear or arp_h9_adventure_guns is 1; the two roleplay maps are not adventure maps.")
            add("")
            L += para("The guns: the TS weapon number and name (H9's tsconst.inc; %s are H9's own, of its reTS), the class the description gives, the ammunition item that refills the gun and the cap it refills to "
                      "(g_AmmoTypes and g_WeaponAmmo of ARP_TS), and the attachments the menu offers (g_GunStats)." % own_guns(items))
            add("")
            L += section_guns(cat)
            add("")
            L += para("TS weapons that have no item here: %s." % ", ".join("%d %s" % (w["weapon"], w["tsw"]) for w in cat["ts_no_item"]))
            add("")
        add("")

    # shops
    add("%d. WHAT EACH SHOP ROLE SELLS" % (secno))
    add("-" * len("%d. WHAT EACH SHOP ROLE SELLS" % (secno)))
    add("")
    S = cat["S"]
    if cfg_value(S, "arp_h9_market", 0):
        L += para("These are the normal prices, the npcs.ini lines. With arp_h9_market 1 (as shipped) what a salesman asks, and what he pays where he buys, moves between %s and %s percent of them (it drifts, "
                  "rises with each sale and falls with each purchase), except for an item whose name holds one of: %s."
                  % (cvar_text(S, "ARP_NPCs", "arp_h9_market_min"), cvar_text(S, "ARP_NPCs", "arp_h9_market_max"), cvar_text(S, "ARP_NPCs", "arp_h9_market_fixed").replace(",", ", ")))
        add("")
    L += para("Price in credits, as the npcs.ini lines say (an item by any part of its name: ARP takes the shortest name that holds the text). The same role sells the same list on both maps. Where a name has a "
              "number in brackets, that many NPCs of the map carry the name. With arp_h9_restraints 0 the sell lines for %s name no item and the shop's menu shows "
              "\"BAD ITEM ID: Contact admin\" for each (%s)%s. A salesman's buy lines (what he pays for goods) are not sales and are not listed."
              % (" and ".join(sorted({n for n, rr in cat["bad_r0"]})), "; ".join("%s: %s" % (role, ", ".join(sorted(n for n, rr in cat["bad_r0"] if rr == role))) for role in ROLE_ORDER if any(rr == role for n, rr in cat["bad_r0"])),
                 "".join("; the line for %s sells %s instead, the shortest name left that holds the text (%s)" % (t, o, ", ".join(sorted(rr for tt, oo, rr in cat["other_r0"] if (tt, oo) == (t, o))))
                         for t, o in sorted({(t, o) for t, o, rr in cat["other_r0"]}))))
    add("")
    L += section_shops(cat)
    secno += 1

    # not sold
    t = "%d. NOT SOLD BY ANY NPC" % secno
    add(t)
    add("-" * len(t))
    add("")
    ns = [it for it in items if not it["sold"]]
    L += para("%d items: no shop line, gun shop line or bank menu of either map names them." % len(ns))
    add("")
    for label, names in not_sold_groups(cat):
        # wrapped between names, the rest under the first
        for i, ln in enumerate(textwrap.wrap(", ".join(names), 170 - 24, break_long_words=False, break_on_hyphens=False)):
            add("    %-20s%s" % (label if i == 0 else "", ln))
    add("")
    L += para("The Scrap Dealer buys Scrap Metal, Waste Oil, the six pieces of junk and Ship Scrap (his buy lines; a buy line is not a sale and is not listed in the shop tables); a spaceport's fuel "
              "counter sells Ship Fuel (arp_h9_ships_fuel_price)%s." % ("; the Black Markets buy the six crystals and Spice, and the hive's Mineral Trader the six crystals at a steady 60 percent of the Black Market's "
                                                                       "normal price (his npcs.ini line steady \"1\": arp_h9_market never moves it); a spaceport's Dock Master sells the Space Suit, the Oxygen Tank, the Mining Laser and "
                                                                       "Mining Cells Ammo (arp_h9_spacesuit_price, arp_h9_oxygen_tank_price, arp_h9_ships_laser_price, arp_h9_ships_cells_price); "
                                                                       + ("the hive's Mineral Trader buys the six ores and Coal at the price of crystals.ini (no Black Market buys ore); " if "Iron Ore" in cat["by_name"] else "")
                                                                       + "the benches' recipes make the other benches, the materials, the Market Stall, the violet shielding and Clarity Serum"
                                                                       + (", and the Smelter the metals of the ore" if "Smelter" in cat["by_name"] else "")
                                                                       if "Spice" in cat["by_name"] else ""))
    add("")
    secno += 1
    add("")

    # oddities
    t = "%d. ODD THINGS THE CODE DOES" % secno
    add(t)
    add("-" * len(t))
    add("")
    for o in oddities(cat):
        L += [ln for ln in textwrap.wrap(o, width=168, initial_indent="  - ", subsequent_indent="    ", break_on_hyphens=False)]
    add("")
    add("")
    secno += 1

    # keeping it true
    t = "%d. KEEPING THIS FILE TRUE" % secno
    add(t)
    add("-" * len(t))
    add("")
    L += para("The tables are not typed: tools\\gen_items.py rebuilds them from the plugins' sources (the plugins above and the include files they use, uniforms.ini, crafting.ini and the "
              "benches' crafting_<word>.ini, crystals.ini, arp.cfg for the switches and numbers, ARP_NPCs, the two npcs.ini files, "
              "plugins.ini and build.bat for the order, tsconst.inc and ApolloRP_TS.inc for the TS weapons). After an item, a plugin's order, a shop line or a price changes (an NPC whose name no role knows stops the generator and says which: one line in ROLE_OF of gen_items.py gives it its role):")
    add("")
    add("      python tools\\gen_items.py --doc docs\\ARP_ITEMS.txt         writes this file again")
    add("      python tools\\gen_items.py --facts                           checks the facts the \"what it does\" lines rest on against the plugins (%d patterns); one that fails names the line to read again" % (sum(len(f[2]) for f in FACTS) + len(UNREAD)))
    add("      python tools\\check_items.py                                 this file against the sources, against docs\\ARP_CONTENT.txt (section 5) and against arp_itemlist")
    add("")
    L += para("check_items.py reads a capture of arp_itemlist: run %s in a game's console, save the text (the pages may be pasted one after "
              "the other) and give the file with --itemlist. With the shipped arp_h9_restraints it must show %d items, and with 0, %d; every name, disposable flag and description must be the table's." % (page_commands(pages), r1, r0))
    for i, ln in enumerate(L):
        if len(ln) > LINE_MAX:
            raise GenError("a line of %d characters: %s" % (len(ln), ln[:80]))
        if any(ord(ch) > 127 for ch in ln):
            raise GenError("a non-ASCII character: %r" % ln)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------------------------------------------------------------------------------- output
def summary(cat):
    out = []
    out.append("plugin order: %s" % ", ".join(cat["plugin_order"]))
    if cat["not_listed"]:
        out.append("in build.bat's ARP_TARGETS and not yet in plugins.ini (build.bat appends them): %s" % ", ".join(cat["not_listed"]))
    out.append("items: %d (arp_h9_restraints 1), %d (0): %s" % (cat["total_r1"], cat["total_r0"], ", ".join("%s %d" % (p, n) for p, n in cat["counts"].items())))
    out.append("guns: %d, ammunition kinds: %d, TS weapons with no item: %s" % (sum(1 for it in cat["items"] if it.get("gun")), len(cat["ts"]["kind_item"]), ", ".join("%d %s" % (w["weapon"], w["tsw"]) for w in cat["ts_no_item"])))
    out.append("not sold by any NPC (%d): %s" % (len(cat["not_sold"]), ", ".join(cat["not_sold"])))
    out.append("sell lines that name no item with arp_h9_restraints 0: %s" % ", ".join("%s at %s" % (n, r) for n, r in cat["bad_r0"]))
    out.append("names that are part of another item's name (arp_createitems refuses them): %s" % ", ".join("%s in %s" % (k, "/".join(v)) for k, v in cat["ambiguous"].items()))
    for role in ROLE_ORDER:
        r = cat["shops"].get(role)
        if r:
            out.append("role %-26s %-8s %s" % (role, r["type"], "; ".join("%s: %d NPC(s)" % (MAPNAME[m], len(r["npcs"][m])) for m in MAPS if r["npcs"][m])))
    for w in cat["warnings"]:
        out.append("WARNING: " + w)
    return "\n".join(out)


def to_json(cat):
    items = []
    for it in cat["items"]:
        d = {k: it[k] for k in ("no", "no_r0", "plugin", "name", "handler", "description", "desc_full", "truncated", "disposable", "cond", "does", "note", "handler_defined")}
        d["sold"] = [dict(role=r, price=p, menu=m, npcs={MAP_SHORT[mp]: cat["shops"][r]["npcs"][mp] for mp in MAPS if cat["shops"][r]["npcs"][mp]}) for r, p, m in it["sold"]]
        if it.get("gun"):
            d["gun"] = it["gun"]
        if it.get("ammo"):
            d["ammo"] = it["ammo"]
        items.append(d)
    shops = {}
    for role, r in cat["shops"].items():
        shops[role] = dict(type=r["type"], heal=r["heal"], npcs=r["npcs"], sells=[list(x) for x in r["sells"]], bank=r["bank"], gear=[list(x) for x in r["gear"]], recruit=r["recruit"], guns={GUN_MENU[k]: [list(x) for x in r["guns"][k]] for k in (0, 1, 2)})
    return json.dumps(dict(plugin_order=cat["plugin_order"], total_r1=cat["total_r1"], total_r0=cat["total_r0"], items=items, shops=shops, not_sold=cat["not_sold"], warnings=cat["warnings"],
                           md5=cat["md5"]), indent=1, sort_keys=True)


def write_crlf_ascii(path, text):
    assert all(ord(c) < 128 for c in text)
    with open(path, "wb") as f:
        f.write(text.replace("\r\n", "\n").replace("\n", "\r\n").encode("ascii"))


def main(argv=None):
    ap = argparse.ArgumentParser(description="the catalogue of Apollo RP's items as H9 runs them, rebuilt from the sources")
    ap.add_argument("--root", default=DEFAULT_ROOT, help="the repository (default %s)" % DEFAULT_ROOT)
    ap.add_argument("--doc", metavar="FILE", help="write the catalogue as docs\\ARP_ITEMS.txt (ASCII, CRLF)")
    ap.add_argument("--json", metavar="FILE", help="write the data as JSON")
    ap.add_argument("--facts", action="store_true", help="check the facts the 'what it does' lines rest on against the plugins; exit 1 when one fails")
    a = ap.parse_args(argv)
    try:
        cat = build(a.root)
    except GenError as e:
        print("gen_items: " + str(e))
        return 2
    if a.facts:
        bad, n = check_facts(cat["S"])
        print("%d patterns checked, %d failed" % (n, len(bad)))
        for b in bad:
            print("  FAIL " + b)
        return 1 if bad else 0
    if a.doc:
        write_crlf_ascii(a.doc, render_doc(cat))
        print("wrote " + a.doc)
    if a.json:
        with open(a.json, "w", newline="\n") as f:
            f.write(to_json(cat) + "\n")
        print("wrote " + a.json)
    if not a.doc and not a.json:
        print(summary(cat))
    return 0


if __name__ == "__main__":
    sys.exit(main())
