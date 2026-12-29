#!/usr/bin/env python3
"""weapon_tables_check.py -- does every table and bound that goes by weapon id or by caliber know them all?

    python tools\\weapon_tables_check.py [--root D:\\Downloads\\TSM] [--verbose]

Reads only. Takes TSW_COUNT and TS_NUM_CALIBERS from reTS\\dlls\\ts_weapon_info.h and checks, against them:
  tables     every table indexed by weapon id or by caliber that the registry below knows (the game library and its
             client, the TSX module, ts_matchmode, Apollo RP's TS plugins, msscript's equip.cpp): its entries counted from its initializer
             must be as many as the ids or calibers it stands for;
  constants  the weapon and caliber counts other projects keep for themselves (TSX's TSWEAPON_COUNT,
             TSWEAPON_KUNGFU_STATS, TSMAX_WEAPONS; tsconst.inc's TSMAX_WEAPONS in both copies; ApolloRP_TS.inc's
             TS_MAX_WEAPONS; ARP_NPCs' MAX_WEAPONS; ts_matchmode's TSM_LR_ tables; msscript's TSW_COUNT in
             equip.cpp and AMMO_TSW_MAX in ammo.cpp);
  picks      RCBot's weapon pick for a TS bot (rcbot-patch\\src\\bot_weapons.h s_H9TSBotPick): 36 places, none the briefcase
             (TSW_FLAG), 38 or past TSW_COUNT, and no UTIL_makeTSweapon call that makes an id of a learned value without it;
  bounds    a loop or a test written with a literal count near a caliber or a weapon id: "cal < 16", "[16]" beside
             ammo, "w <= 40" ... in every source file scanned, where the literal stops short of TS_NUM_CALIBERS or
             TSW_COUNT. A line that is right as it is gets an entry in ALLOW with its reason.
Exit 1 when anything fails. docs\\ADDING_A_WEAPON.txt says when to run it: after every new weapon id or caliber.
ASCII only, no third-party module.
"""
import argparse
import glob
import os
import re
import sys

ap = argparse.ArgumentParser()
ap.add_argument("--root", default=os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")))
ap.add_argument("--verbose", action="store_true")
args = ap.parse_args()
R = args.root


def path(rel):
    """A file of the tree. The plugin masters are at the root of the TSM folder and under src\\ (and AMXMODX\\plugins\\) in the
    git copy, so a root file that is not there is looked for in those."""
    p = os.path.join(R, *rel.split("/"))
    if not os.path.exists(p) and "/" not in rel:
        for sub in ("src", "AMXMODX/plugins"):
            q = os.path.join(R, *sub.split("/"), rel)
            if os.path.exists(q):
                return q
    return p


def read(rel):
    with open(path(rel), "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


def strip_comments(text):
    """Comments and string literals out, line numbers kept."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        elif c == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] in "\\^" else 1
            out.append('""')
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


failures = []


def fail(where, what):
    failures.append("%s: %s" % (where, what))


# ---- the counts ------------------------------------------------------------------------------------------------------
info = read("reTS/dlls/ts_weapon_info.h")
m = re.search(r"TSW_COUNT\s*=\s*(\d+)", info)
TSW_COUNT = int(m.group(1))
TS_NUM_CALIBERS = int(re.search(r"#define\s+TS_NUM_CALIBERS\s+(\d+)", info).group(1))
CUSTOM_SLOTS = 5  # TSX's TSMAX_CUSTOMWPNS
print("TSW_COUNT %d, TS_NUM_CALIBERS %d" % (TSW_COUNT, TS_NUM_CALIBERS))


# ---- tables: their initializers counted ----------------------------------------------------------------------------
def initializer(text, name, start=0):
    """The text between the braces of `name ... = {` (the first after `start`), or None."""
    mm = re.search(r"\b%s\b[^;={]*=\s*\{" % re.escape(name), text[start:])
    if not mm:
        return None, -1
    i = start + mm.end()
    depth = 1
    j = i
    while j < len(text) and depth:
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
        j += 1
    return text[i:j - 1], start + mm.start()


def count_entries(body):
    depth, n, cur = 0, 0, ""
    for c in body:
        if c in "{(":
            depth += 1
        elif c in "})":
            depth -= 1
        if c == "," and depth == 0:
            if cur.strip():
                n += 1
            cur = ""
        else:
            cur += c
    if cur.strip():
        n += 1
    return n


# (file, table, expected entries, why); an expected value is computed from the counts above
TABLES = [
    ("reTS/dlls/ts_gun.cpp", "g_iWeaponPriority", TSW_COUNT, "the auto-select order: every id but 38... once, kung fu last"),
    ("reTS/dlls/ts_gun.cpp", "s_drawSeq", TSW_COUNT, "the draw sequence of every id"),
    ("reTS/cl_dll/ev_ts.cpp", "s_fireSound", TSW_COUNT, "the fire sound of every id"),
    ("reTS/cl_dll/ev_ts.cpp", "s_fireSilSound", TSW_COUNT, "the silenced fire sound of every id"),
    ("reTS/cl_dll/ts_weaponbar.cpp", "s_weaponColumn", TSW_COUNT, "the weapon bar's column of every id"),
    ("reTS/cl_dll/ts_weaponbar.cpp", "s_weaponRow", TSW_COUNT, "the weapon bar's row of every id"),
    ("reTS/cl_dll/ts_weaponbar.cpp", "s_spriteName", TSW_COUNT, "the weapon bar's picture of every id"),
    ("reTS/cl_dll/ts_buymenu.cpp", "s_weaponCaliber", TSW_COUNT, "the buy menu's caliber of every id"),
    ("reTS/cl_dll/ts_buymenu.cpp", "s_caliber", TS_NUM_CALIBERS, "the buy menu's ammo of every caliber"),
    ("reTS/dlls/ts_weapon_info.cpp", "mode0", TS_NUM_CALIBERS - 1, "Set_ammo_count: the carry of calibers 1 and on"),
    ("reTS/dlls/ts_weapon_info.cpp", "mode1", TS_NUM_CALIBERS - 1, "Set_ammo_count: the carry of calibers 1 and on"),
    ("reTS/dlls/ts_weapon_info.cpp", "mode2", TS_NUM_CALIBERS - 1, "Set_ammo_count: the carry of calibers 1 and on"),
    ("AMXMODX/modules/ts/tsx/NBase.cpp", "weaponCaliber", TSW_COUNT, "TSX: the caliber of every id"),
    ("AMXMODX/modules/ts/tsx/NBase.cpp", "weaponUnitSlots", TSW_COUNT, "TSX: the unit slots of every id"),
    ("AMXMODX/modules/ts/tsx/Utils.cpp", "weaponData", TSW_COUNT + 1, "TSX: every id, then kung fu's own stats slot"),
    ("ts_matchmode.sma", "TSM_LR_PRICE", TSW_COUNT, "the equipment menu's price of every id"),
    ("ts_matchmode.sma", "TSM_LR_SLOTS", TSW_COUNT, "the equipment menu's slots of every id"),
    ("ts_matchmode.sma", "TSM_LR_SUPPORT", TSW_COUNT, "the equipment menu's attachments of every id"),
    ("ts_matchmode.sma", "TSM_LR_NAME", TSW_COUNT, "the equipment menu's name of every id"),
    ("H9ApolloRP/base/addons/amxmodx/scripting/ARP_TS.sma", "g_GunStats", TSW_COUNT, "ARP: every id's item and attachments"),
    ("H9ApolloRP/base/addons/amxmodx/scripting/ARP_TS.sma", "g_WeaponAmmo", TSW_COUNT, "ARP: every id's ammunition"),
    ("H9ApolloRP/base/addons/amxmodx/scripting/ARP_TS.sma", "g_AmmoTypes", TSW_COUNT, "ARP: every id's ammunition item"),
    ("H9ApolloRP/base/addons/amxmodx/scripting/ARP_TS.sma", "TSWeaponNames", TSW_COUNT, "ARP: every id's item name"),
    ("H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Guns.sma", "g_WorldModel", TSW_COUNT, "ARP: the model every id is thrown as"),
    ("H9ApolloRP/base/addons/amxmodx/scripting/ARP_NPCs.sma", "g_WeaponAmmo", TSW_COUNT, "ARP: the dealer's refill of every id"),
    ("msscript/src/plugin/equip.cpp", "s_Caliber", TSW_COUNT, "msscript: the reserve every id draws from"),
    ("msscript/src/plugin/equip.cpp", "s_GearItem", TSW_COUNT, "msscript: the gear item every id becomes on an adventure"),
    ("msscript/src/plugin/equip.cpp", "s_ViewModel", TSW_COUNT, "msscript: the view model that tells which id is in hand"),
]
for rel, name, want, why in TABLES:
    if not os.path.exists(path(rel)):
        fail(rel, "missing (table %s)" % name)
        continue
    stripped = strip_comments(read(rel))
    body, at = initializer(stripped, name)
    if body is None:
        fail(rel, "table %s not found" % name)
        continue
    got = count_entries(body)
    line = stripped[:at].count("\n") + 1
    if got != want:
        fail("%s:%d" % (rel, line), "%s has %d entries, wants %d (%s)" % (name, got, want, why))
    elif args.verbose:
        print("ok    %s:%d %s %d" % (rel, line, name, got))

# ---- constants other projects keep ---------------------------------------------------------------------------------
def define(rel, name):
    mm = re.search(r"#define\s+%s\s+([^\n/]+)" % re.escape(name), strip_comments(read(rel)))
    return mm.group(1).strip() if mm else None


def expect(rel, name, want, why):
    v = define(rel, name)
    try:
        got = eval(v, {"TSMAX_CUSTOMWPNS": CUSTOM_SLOTS}) if v is not None else None
    except Exception:
        got = v
    if got != want:
        fail(rel, "%s is %s, wants %d (%s)" % (name, v, want, why))
    elif args.verbose:
        print("ok    %s %s = %s" % (rel, name, v))


TSX = "AMXMODX/modules/ts/tsx/"
expect(TSX + "NBase.cpp", "TSWEAPON_COUNT", TSW_COUNT, "the ammo natives' ids")
expect(TSX + "CMisc.h", "TSWEAPON_KUNGFU_STATS", TSW_COUNT, "kung fu's own stats slot, after the game's ids")
expect(TSX + "CMisc.h", "TSMAX_WEAPONS", TSW_COUNT + 1 + CUSTOM_SLOTS, "the ids, kung fu's stats slot, the custom weapon slots")
for inc in ("AMXMODX/plugins/include/tsconst.inc", "H9XASH/ts/addons/amxmodx/scripting/include/tsconst.inc"):
    if os.path.exists(path(inc)):
        expect(inc, "TSMAX_WEAPONS", TSW_COUNT + 1 + CUSTOM_SLOTS, "as TSX's TSMAX_WEAPONS")
expect("H9ApolloRP/base/addons/amxmodx/scripting/include/ApolloRP_TS.inc", "TS_MAX_WEAPONS", TSW_COUNT, "ARP's tables by id")
expect("H9ApolloRP/base/addons/amxmodx/scripting/ARP_NPCs.sma", "MAX_WEAPONS", TSW_COUNT, "the dealer's refill table")
expect("msscript/src/plugin/equip.cpp", "TSW_COUNT", TSW_COUNT, "msscript's own count of the ids")
expect("msscript/src/plugin/ammo.cpp", "AMMO_TSW_MAX", TSW_COUNT, "msscript's ammo economy: the ids it may list")
expect("reTS/dlls/ts_groundammo.h", "TS_AMMO_CALIBERS", TS_NUM_CALIBERS, "the ground ammo's calibers") if not \
    (define("reTS/dlls/ts_groundammo.h", "TS_AMMO_CALIBERS") or "").startswith("TS_NUM_CALIBERS") else None

# tsconst.inc's enum must name every game id after 38
tsconst = strip_comments(read("AMXMODX/plugins/include/tsconst.inc"))
enum_body = re.search(r"enum\s*\{([^}]*)\}", tsconst)
if enum_body:
    names = [x.strip() for x in enum_body.group(1).split(",") if x.strip()]
    first = names[0].split("=")
    base = int(first[1]) if len(first) > 1 else 0
    if base + len(names) != TSW_COUNT:
        fail("AMXMODX/plugins/include/tsconst.inc", "the TSW_ enum ends at %d, wants the last game id %d" % (base + len(names) - 1, TSW_COUNT - 1))
copy = "H9XASH/ts/addons/amxmodx/scripting/include/tsconst.inc"
if os.path.exists(path(copy)) and read(copy) != read("AMXMODX/plugins/include/tsconst.inc"):
    fail(copy, "differs from AMXMODX/plugins/include/tsconst.inc")

# ---- picks: an id made from a number must not reach a weapon nobody is handed --------------------------------------
# RCBot gives each TS bot three weapons from its learned values (0 to 1). Stock RCBot took value x 35 as the id itself, so
# 29, TS's briefcase (TSW_FLAG, which wears the combat knife's models and the briefcase walk), was handed out like a gun: a bot
# held a "knife" that walked as the briefcase, and the one it dropped put the briefcase in a player's hands. The values go
# through the table s_H9TSBotPick (rcbot-patch CHANGE 28): no place may hold the briefcase, 38 or an id past TSW_COUNT, and no
# call of UTIL_makeTSweapon may make an id of a learned value without it.
TSW_FLAG = int(re.search(r"TSW_FLAG\s*=\s*(\d+)", info).group(1))
TSW_UNUSED = int(re.search(r"TSW_UNUSED\s*=\s*(\d+)", info).group(1))
RCB = "rcbot-patch/src/"
if not os.path.exists(path(RCB + "bot_weapons.h")):
    fail(RCB + "bot_weapons.h", "missing (table s_H9TSBotPick)")
else:
    stripped = strip_comments(read(RCB + "bot_weapons.h"))
    body, at = initializer(stripped, "s_H9TSBotPick")
    where = "%sbot_weapons.h:%d" % (RCB, stripped[:at].count("\n") + 1) if body is not None else RCB + "bot_weapons.h"
    if body is None:
        fail(where, "table s_H9TSBotPick not found (the bots' weapon pick)")
    else:
        picks = [x.strip() for x in body.split(",") if x.strip()]
        if len(picks) != 36:
            fail(where, "s_H9TSBotPick has %d places, wants 36 (a learned value x 35, 0 to 35)" % len(picks))
        for k, v in enumerate(picks):
            if not v.isdigit():
                fail(where, "s_H9TSBotPick place %d is '%s', wants a number" % (k, v))
                continue
            w = int(v)
            if w == TSW_FLAG:
                fail(where, "s_H9TSBotPick place %d gives %d, the briefcase (TSW_FLAG): a bot must never be handed it" % (k, w))
            elif w == TSW_UNUSED or w >= TSW_COUNT:
                fail(where, "s_H9TSBotPick place %d gives %d, which is no weapon of the game (TSW_COUNT %d)" % (k, w, TSW_COUNT))
        if args.verbose:
            print("ok    %s s_H9TSBotPick %d places" % (where, len(picks)))
for f in sorted(glob.glob(path(RCB + "*.cpp"))):
    rel = os.path.relpath(f, R).replace("\\", "/")
    text = strip_comments(read(rel))
    for mm in re.finditer(r"UTIL_makeTSweapon\s*\(([^;]*)\)\s*;", text):
        arg = mm.group(1)
        if "H9_TSBotWeapon" not in arg and re.search(r"->\s*get\s*\(|\*\s*\d+", arg):
            fail("%s:%d" % (rel, text[:mm.start()].count("\n") + 1),
                 "UTIL_makeTSweapon makes an id of a number without H9_TSBotWeapon: it reaches %d, the briefcase: %s" % (TSW_FLAG, arg.strip()[:100]))

# ---- bounds written with a literal ---------------------------------------------------------------------------------
# A line that is right as it is: (file suffix, the line's text stripped, why).
ALLOW = [
    ("ARP_NPCs.sma", "new g_WeaponNum[50][3]", "how many weapons each of 50 dealers sells: a place for each NPC, not for each weapon"),
    ("ARP_NPCs.sma", "new Access,Info[16],Name[4],Callback,Row[8],Gear[8]",
     "a menu item's info string of 16 characters, no caliber (the word 'Callback' carries 'cal')"),
]
SOURCES = []
for pat in ("reTS/dlls/*.cpp", "reTS/dlls/*.h", "reTS/cl_dll/*.cpp", "reTS/cl_dll/*.h", "reTS/cl_dll/hl/*.cpp", "reTS/pm_shared/*.cpp",
            "reTS/pm_shared/*.h", "AMXMODX/modules/ts/tsx/*.cpp", "AMXMODX/modules/ts/tsx/*.h", "AMXMODX/plugins/include/ts*.inc",
            "ts_matchmode.sma", "tsrp_roambots.sma", "ts_mechwarrior.sma", "ts_survival.sma", "ts_assault.sma", "ts_uplink.sma", "ts_ctf.sma",
            "H9ApolloRP/base/addons/amxmodx/scripting/ARP_TS.sma", "H9ApolloRP/base/addons/amxmodx/scripting/ARP_NPCs.sma",
            "H9ApolloRP/base/addons/amxmodx/scripting/include/ApolloRP_TS.inc", "msscript/src/plugin/equip.cpp",
            "msscript/src/plugin/ammo.cpp"):
    SOURCES += sorted(glob.glob(path(pat)))
CAL_WORD = re.compile(r"(?i)calib|\bcal\b|\bcal[A-Z_]|ammo|reserve")
WPN_WORD = re.compile(r"(?i)weapon|wpn|\btsw|\bwid\b|\bw\b|\bwt\b|\btype\b|g_cell")
BOUND = re.compile(r"(<=|>=|<|>|\[)\s*(\d+)\s*(\]?)")
for f in SOURCES:
    rel = os.path.relpath(f, R).replace("\\", "/")
    if "/tests/" in rel:
        continue
    text = strip_comments(read(rel))
    raw = read(rel).split("\n")
    for k, line in enumerate(text.split("\n")):
        cal, wpn = CAL_WORD.search(line), WPN_WORD.search(line)
        if not cal and not wpn:
            continue
        for op, num, close in BOUND.findall(line):
            n = int(num)
            if op == "[" and not close:
                continue
            size = n + 1 if op in ("<=", ">") else n
            bad = None
            if cal and size in (TS_NUM_CALIBERS - 2, TS_NUM_CALIBERS - 1) and size not in (TSW_COUNT,):
                bad = "a caliber bound of %d (TS_NUM_CALIBERS is %d)" % (size, TS_NUM_CALIBERS)
            if wpn and size in (TSW_COUNT - 2, TSW_COUNT - 1):
                bad = "a weapon bound of %d (TSW_COUNT is %d)" % (size, TSW_COUNT)
            if not bad:
                continue
            stripped = raw[k].strip()
            if any(rel.endswith(a) and stripped == b for a, b, _ in ALLOW):
                continue
            fail("%s:%d" % (rel, k + 1), "%s: %s" % (bad, stripped[:140]))

if failures:
    print("\n".join("FAIL  " + x for x in failures))
    print("%d finding(s)" % len(failures))
    sys.exit(1)
print("PASS: every table and bound knows %d weapon ids and %d calibers" % (TSW_COUNT, TS_NUM_CALIBERS))
