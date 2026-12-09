#!/usr/bin/env python3
"""central_cli -- HAVOC 9's central ARP database on the command line, for scripts and CLI agents.

It reaches the database as central_debug does, with the same code: a running site (REMOTE, signed in as an H9 site admin)
or a database file (--local). README.txt beside this file, "THE COMMAND LINE", is the guide.

    py -3 central_cli.py login                        a person signs in, in a console: the password is typed
    py -3 central_cli.py maps                         the two lists, and unlisted maps that are being played
    py -3 central_cli.py maps add adv_mymap --yes     put a map on its list
    py -3 central_cli.py maps remove adv_mymap --yes  take it off
    py -3 central_cli.py bars                         who may not serve the Republic or the Insurrection
    py -3 central_cli.py bars add NAME republic --reason "..." --until 7d --yes
    py -3 central_cli.py bars remove NAME republic --yes
    py -3 central_cli.py servers | characters [text] | character ID | factions [text] | faction ID | ships [text] | ship ID
    py -3 central_cli.py log [--action admin_edit] [--since 24h] | check | admins | settings
    py -3 central_cli.py logout

--json prints JSON. A command that changes something prints what it will change, and changes it only with --yes.
Exit status: 0 done, 1 refused or failed, 2 wrong arguments, 3 nothing changed because --yes was missing, 4 not signed in.

No password is taken from an argument, a variable or a file. login keeps the session it gets, not the password, outside the
repository in %LOCALAPPDATA%\\central_debug\\session.bin, encrypted for this Windows user, for a few hours (--hours).
"""
from __future__ import annotations

import argparse
import getpass
import json
import os
import sqlite3
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import central_debug as c  # noqa: E402

OK, FAILED, NO_YES, NOT_SIGNED_IN = 0, 1, 3, 4
HOURS, MOST_HOURS = 8, 72


class NotSignedIn(Exception):
    pass


# ---- the session that login keeps --------------------------------------------------------------------------------


def session_file():
    base = os.environ.get("LOCALAPPDATA") or os.path.join(os.path.expanduser("~"), ".local", "share")
    return os.path.join(base, "central_debug", "session.bin")


def protect(data, back=False):
    """Encrypted by Windows for this user alone (DPAPI), or back. Elsewhere the file's mode, 0600, is what keeps it."""
    if os.name != "nt":
        return data
    import ctypes
    from ctypes import wintypes

    class Blob(ctypes.Structure):
        _fields_ = [("size", wintypes.DWORD), ("data", ctypes.POINTER(ctypes.c_char))]

    given, out = Blob(len(data), ctypes.cast(ctypes.create_string_buffer(data, len(data)), ctypes.POINTER(ctypes.c_char))), Blob()
    call = ctypes.windll.crypt32.CryptUnprotectData if back else ctypes.windll.crypt32.CryptProtectData
    if not call(ctypes.byref(given), None, None, None, None, 1, ctypes.byref(out)):  # 1: never a window
        raise OSError("Windows could not %s the session." % ("read" if back else "encrypt"))
    try:
        return ctypes.string_at(out.data, out.size)
    finally:
        free = ctypes.windll.kernel32.LocalFree
        free.argtypes = [ctypes.c_void_p]
        free(ctypes.cast(out.data, ctypes.c_void_p))


def session_read():
    try:
        with open(session_file(), "rb") as f:
            s = json.loads(protect(f.read(), back=True).decode("utf-8"))
        return s if all(isinstance(s.get(k), t) for k, t in (("base", str), ("user", str), ("cookie", str), ("until", int))) else None
    except (OSError, ValueError, AttributeError):
        return None


def session_write(s):
    p = session_file()
    os.makedirs(os.path.dirname(p), exist_ok=True)
    data = protect(json.dumps(s).encode("utf-8"))
    tmp = p + ".%d.tmp" % os.getpid()
    with os.fdopen(os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC | getattr(os, "O_BINARY", 0), 0o600), "wb") as f:
        f.write(data)
    os.replace(tmp, p)


def session_drop():
    try:
        os.remove(session_file())
    except FileNotFoundError:
        pass


def resume(s):
    b = c.RemoteBackend(s["base"])
    b.cookie, b.user = s["cookie"], s["user"]
    return b


def sign_out():
    """Ends the kept session on the site and forgets it. True: there was one."""
    s = session_read()
    if s:
        resume(s).close()
    session_drop()
    return bool(s)


def sign_in(args):
    """A person types the password here; it goes to the site once, as in central_debug's window."""
    if not (sys.stdin.isatty() and sys.stderr.isatty()):
        raise NotSignedIn("Not signed in, and nobody is at this console to type a password. A site admin runs this in a console window: py -3 \"%s\" login" % os.path.abspath(__file__))
    known = c.load_settings()
    b = c.RemoteBackend(args.remote or known.get("url") or "https://havoc9.org")
    user = args.user or known.get("user") or ""
    if not user:
        sys.stderr.write("Site admin's username for %s: " % b.base)
        sys.stderr.flush()
        user = sys.stdin.readline().strip()
    b.login(user, getpass.getpass("Password of %s for %s: " % (user, b.base), stream=sys.stderr))
    return b


def connect(args):
    """(the backend, whether its session is this call's own and ends with it)"""
    if args.local:
        return c.LocalBackend(args.local), True
    s = session_read()
    if s and s["until"] <= time.time():
        sign_out()
        s = None
    if s and (not args.remote or c.RemoteBackend(args.remote).base == s["base"]) and (not args.user or args.user.lower() == s["user"].lower()):
        return resume(s), False
    return sign_in(args), True


# ---- output ------------------------------------------------------------------------------------------------------


def table(rows, columns):
    """Lines of columns: (title, function of a row)."""
    cells = [[t for t, _ in columns]] + [["" if f(r) is None else str(f(r)) for _, f in columns] for r in rows]
    wide = [max(len(x[i]) for x in cells) for i in range(len(columns))]
    return "\n".join("  ".join(v.ljust(w) for v, w in zip(x, wide)).rstrip() for x in cells)


def held(r):
    h = r.get("lease") or r.get("held")
    return (h.get("name") or h.get("server")) if h and h.get("live", True) else ""


def maps_text(got):
    out = []
    if not got["on"]:
        out.append("THE LISTS ARE OFF (mapList 0): the central database is open on every map.\n")
    on = ("servers in the last hour", lambda m: ", ".join(s.get("name") or s["server"] for s in m["servers"]))
    for key, title in (("roleplay", "Roleplay maps"), ("adventure", "Adventure maps")):
        out.append("%s: %d" % (title, len(got[key])))
        if got[key]:
            out.append(table(got[key], [("  map", lambda m: "  " + m["map"]), ("only this file", lambda m: " ".join(x[:12] for x in m["sums"]) or "any"),
                                        ("added by", lambda m: m["by"]), ("when", lambda m: m["at"]), on, ("note", lambda m: m["note"])]))
        out.append("")
    if got["others"]:
        out.append("On neither list, and played in the last hour:")
        out.append(table(got["others"], [("  map", lambda m: "  " + m["map"]), ("kind", lambda m: m["kind"]), on]))
    return "\n".join(out).rstrip()


def until(value):
    return c.until_text(value) or "for good"


SHIPS = [("number", lambda r: r["id"]), ("name", lambda r: r["name"]), ("kind", lambda r: r["kind"]), ("owner", lambda r: r.get("ownerName")), ("where", lambda r: c.ship_place(r)),
         ("held by", held), ("fuel", lambda r: r["fuel"]), ("updated", lambda r: r.get("updated"))]


def read(b, args):
    """What a reading command answers: (the data, its text)."""
    do, what = args.command, getattr(args, "what", None)
    if do == "servers":
        d = b.servers()
        caps = d["caps"]
        return d, "Most an hour: money %s, items %s\n" % (caps.get("money"), caps.get("items")) + table(d["servers"], [
            ("server", lambda r: r["server"]), ("name", lambda r: r.get("name")), ("money made", lambda r: r.get("money")), ("items made", lambda r: r.get("items")),
            ("blocked", lambda r: "yes" if r.get("blocked") else ""), ("reason", lambda r: r.get("reason"))])
    if do == "characters":
        d = b.search(what or "")
        return d, table(d, [("id", lambda r: r["id"]), ("account", lambda r: r["account"]), ("slot", lambda r: r["slot"]), ("name", lambda r: r["name"]), ("money", lambda r: r["money"]),
                            ("bank", lambda r: r["bank"]), ("in play on", held), ("updated", lambda r: r.get("updated"))])
    if do == "character":
        d = b.character(what)
        return d, c.character_text(d["character"]) + "\nlog, newest first:\n" + c.log_lines(d["log"]).rstrip()
    if do == "factions":
        d = b.factions(what or "")
        return d, table(d, [("id", lambda r: r["id"]), ("name", lambda r: r["name"]), ("leader", lambda r: r.get("leader")), ("members", lambda r: r.get("members")), ("bank", lambda r: r.get("bank")),
                            ("ended", lambda r: "yes" if r.get("gone") else "")])
    if do == "ships":
        d = b.ships(what or "")
        return d, table(d, SHIPS)
    if do in ("faction", "ship"):
        d = b.faction(what) if do == "faction" else b.ship(what)
    elif do == "log":
        d = b.log(account=args.account, action=args.action, character=args.character, since=c.parse_when(args.since), until=c.parse_when(args.until), limit=args.limit)
        return d, c.log_lines(d).rstrip()
    elif do == "check":
        d = b.check()
    elif do == "admins":
        d = b.admins()
        return d, table(d, [("account", lambda r: r["username"]), ("flags", lambda r: r["flags"]), ("added by", lambda r: r.get("addedBy")), ("when", lambda r: r.get("added"))])
    elif do == "settings":
        d = b.arp_settings()
        return d, "\n".join("%-20s %-18s %s" % (k, v, "(in the file)" if k in d["fileSettings"] else "") for k, v in d["settings"].items()).replace(" \n", "\n").rstrip()
    elif do == "bars":
        d = b.bars()
        return d, table(d, [("account", lambda r: r["username"]), ("barred from", lambda r: r["side"]), ("until (UTC)", lambda r: until(r["until"]) + ("" if r["on"] else " (over)")),
                            ("reason", lambda r: r["reason"]), ("by", lambda r: r["by"]), ("when", lambda r: r["at"])]) if d else "Nobody is barred."
    else:
        d = b.maps()
        return d, maps_text(d)
    return d, json.dumps(d, indent=2)


# ---- changes -----------------------------------------------------------------------------------------------------


def files(sums):
    return "only the file " + ", ".join(sums) if sums else "any file of that name"


def write(b, args, say, change):
    """change() once --yes is there and the database can be written: (exit status, what the change answers)"""
    if not args.yes:
        say("Nothing has been changed. The same command with --yes does it.")
        return NO_YES, {"changed": False, "needs": "--yes"}
    if not b.prepare_write(lambda title, _text: print(title + ": not written. Use the site, not its file.", file=sys.stderr)):
        return FAILED, {"changed": False}
    r = change()
    say("Done.")
    return OK, dict({"changed": True}, **r)


def bars_change(b, args, say):
    name = args.name.strip()
    sides = c.SIDES if args.side == "both" else (args.side,)
    now = {x["side"]: x for x in b.bars() if x["username"].lower() == name.lower()}
    if args.do == "remove":
        there = [s for s in sides if s in now]
        if not there:
            raise c.ApiError(404, "not_found", "%s isn't barred from that side." % name)
        for s in there:
            say("REMOVE the bar of %s from the %s (%s, until: %s)." % (now[s]["username"], s, now[s]["reason"], until(now[s]["until"])))

        def remove():
            for s in there:
                b.remove_bar(name, s)
            return {}
        return write(b, args, say, remove)
    plan = []
    for s in sides:
        old = now.get(s)
        reason = " ".join(args.reason.split()) if args.reason is not None else old["reason"] if old else ""
        if not reason:
            raise c.ApiError(400, "bad_reason", "A new bar needs --reason \"...\". The player is told it.")
        end = c.parse_until(args.until) if args.until is not None else None if args.for_good or not old else c.parse_when(old["until"])
        if old and (old["reason"], old["until"]) == (reason, c.iso(end)):
            say("%s is barred from the %s already (%s, until: %s)." % (old["username"], s, reason, until(old["until"])))
            continue
        if old:
            say("CHANGE the bar of %s from the %s:" % (old["username"], s))
            say("  reason: %s  ->  %s" % (old["reason"], reason))
            say("  until:  %s  ->  %s" % (until(old["until"]), until(c.iso(end))))
        else:
            say("BAR %s from the %s, with all characters, on every central server. Reason: %s. Until: %s. A member leaves the faction." % (name, s, reason, until(c.iso(end))))
        plan.append((s, reason, end))
    if not plan:
        return OK, {"changed": False, "entries": [now[s] for s in sides]}
    return write(b, args, say, lambda: {"entries": [b.set_bar(name, *p)["entry"] for p in plan]})


def maps_change(b, args, say):
    name = c.map_name(args.map)
    got = b.maps()
    now = next((m for m in got["roleplay"] + got["adventure"] if m["map"] == name), None)
    if args.do == "remove":
        if not now:
            raise c.ApiError(404, "not_found", name + " is on neither list.")
        here = ", ".join(s.get("name") or s["server"] for s in now["servers"])
        say("REMOVE %s from the %s list: no central character can be loaded there any more. Servers on it in the last hour: %s." % (name, now["kind"], here or "none"))
        if here:
            say("Whoever plays there now is still saved, and goes on with a local character a few minutes later.")
        if name == c.SPACE:
            say("SHIPS IN OPEN SPACE ARE ON THIS MAP: nobody can board them while it is off the list.")
    else:
        if not c.map_kind(name):
            raise c.ApiError(400, "bad_map", "%s is no roleplay map (rp_ or tsrp_ in the name) and no adventure map (adv_ at its start): Apollo RP does not play there." % name)
        sums = None
        if args.file or args.sum or args.any_file:
            sums = [c.file_sum(p) for p in args.file] + [x.lower() for x in args.sum]
            if not args.any_file and args.keep_sums and now:
                sums = list(now["sums"]) + sums
            sums = list(dict.fromkeys(sums))
        if now:
            after = {"sums": now["sums"] if sums is None else sums, "note": now["note"] if args.note is None else args.note.strip() or None}
            if after == {"sums": now["sums"], "note": now["note"]}:
                say("%s is on the %s list already, with %s." % (name, now["kind"], files(now["sums"])))
                return OK, {"changed": False, "entry": now}
            say("CHANGE %s on the %s list:" % (name, now["kind"]))
            say("  file: %s  ->  %s" % (files(now["sums"]), files(after["sums"])))
            say("  note: %s  ->  %s" % (now["note"] or "none", after["note"] or "none"))
        else:
            say("ADD %s to the %s list: central characters can be used there, with %s." % (name, c.map_kind(name), files(sums)))

    def change():
        r = b.remove_map(name) if args.do == "remove" else b.set_map(name, sums, args.note)
        return {k: v for k, v in r.items() if k in ("added", "entry")}
    return write(b, args, say, change)


# ---- the command line --------------------------------------------------------------------------------------------


def arguments():
    every = argparse.ArgumentParser(add_help=False)
    every.add_argument("--json", action="store_true", default=argparse.SUPPRESS, help="print JSON")
    every.add_argument("--local", metavar="FILE", default=argparse.SUPPRESS, help="an h9web database file in place of the site")
    every.add_argument("--remote", metavar="URL", default=argparse.SUPPRESS, help="the site (the one last used, else https://havoc9.org)")
    every.add_argument("--user", metavar="NAME", default=argparse.SUPPRESS, help="the site admin's username; the password is typed")
    ap = argparse.ArgumentParser(prog="central_cli", description="HAVOC 9's central ARP database on the command line (README.txt).", parents=[every],
                                 epilog="Exit status: 0 done, 1 refused or failed, 2 wrong arguments, 3 nothing changed because --yes was missing, 4 not signed in.")
    sub = ap.add_subparsers(dest="command", required=True, metavar="COMMAND")
    add = lambda name, text: sub.add_parser(name, help=text, description=text, parents=[every])  # noqa: E731
    p = add("login", "a person signs in as a site admin; the session is kept for the commands after it")
    p.add_argument("--hours", type=int, default=HOURS, help="how long, 1 to %d (%d)" % (MOST_HOURS, HOURS))
    add("logout", "end the kept session, on the site too")
    add("whoami", "who is signed in, and for how long")
    p = add("maps", "the maps on which the central database is open: list, add, remove")
    p.set_defaults(do=None)
    s2 = p.add_subparsers(dest="do", metavar="add|remove")
    m = s2.add_parser("add", help="put a map on its list, or change its entry", parents=[every])
    m.add_argument("map", help="its name: adv_... or one with rp_ or tsrp_ in it")
    m.add_argument("--file", action="append", default=[], metavar="BSP", help="let in only this file of the map (its SHA-256); more than once for several")
    m.add_argument("--sum", action="append", default=[], metavar="SHA256", help="the same, by the checksum")
    m.add_argument("--keep-sums", action="store_true", help="beside the checksums there are, as while an update of the map goes out")
    m.add_argument("--any-file", action="store_true", help="no checksum any more")
    m.add_argument("--note", help="a short text for the list")
    r = s2.add_parser("remove", help="take a map off its list", parents=[every])
    r.add_argument("map")
    for x in (m, r):
        x.add_argument("--yes", action="store_true", help="do it; without this it is only said")
    p = add("bars", "accounts barred from the Republic or the Insurrection: list, add, remove")
    p.set_defaults(do=None)
    s2 = p.add_subparsers(dest="do", metavar="add|remove")
    m = s2.add_parser("add", help="bar an account, or change its bar", parents=[every])
    r = s2.add_parser("remove", help="remove a bar", parents=[every])
    for x in (m, r):
        x.add_argument("name", help="the havoc9.org account; \"characters TEXT\" finds it by a character's name")
        x.add_argument("side", choices=c.SIDES + ("both",))
        x.add_argument("--yes", action="store_true", help="do it; without this it is only said")
    m.add_argument("--reason", help="a short text, which the player is told; a new bar needs one")
    end = m.add_mutually_exclusive_group()
    end.add_argument("--until", metavar="WHEN", help="12h or 7d from now, or a date (UTC); a new bar without it is for good")
    end.add_argument("--for-good", action="store_true", help="no end any more")
    add("servers", "each server's last hour against the caps, and the blocked ones")
    for name, text in (("characters", "characters by account or name"), ("factions", "factions players made"), ("ships", "ships by name, kind or owner")):
        add(name, text).add_argument("what", nargs="?", metavar="TEXT")
    for name, text in (("character", "one character: money, items, lease, its log"), ("faction", "one faction"), ("ship", "one ship, with crew and cargo")):
        add(name, text).add_argument("what", type=int, metavar="ID")
    p = add("log", "the central log, newest first")
    for k in ("account", "action"):
        p.add_argument("--" + k)
    p.add_argument("--character", type=int, metavar="ID")
    p.add_argument("--since", metavar="WHEN", help="15m, 24h, 7d, or a date (UTC)")
    p.add_argument("--until", metavar="WHEN")
    p.add_argument("--limit", type=int, default=200)
    add("check", "the faults Check and repair finds (the site only); nothing is repaired")
    add("admins", "the central admins")
    add("settings", "the central settings in force")
    args = ap.parse_args()
    for k, v in (("json", False), ("local", None), ("remote", None), ("user", None)):
        setattr(args, k, getattr(args, k, v))
    if args.command == "login" and not 1 <= args.hours <= MOST_HOURS:
        ap.error("--hours: 1 to %d" % MOST_HOURS)
    if getattr(args, "any_file", False) and (args.file or args.sum or args.keep_sums):
        ap.error("--any-file goes with no checksum")
    return args


def run(args):
    say = (lambda text: print(text, file=sys.stderr)) if args.json else print

    def give(data, text=None):
        if args.json:
            print(json.dumps(data, indent=2))
        elif text:
            print(text)
        return OK

    if args.command == "login":
        b = sign_in(args)
        sign_out()
        s = {"base": b.base, "user": b.user, "cookie": b.cookie, "until": int(time.time()) + args.hours * 3600}
        session_write(s)
        return give({"site": b.base, "user": b.user, "until": c.iso(s["until"])}, "Signed in to %s as %s for %d hours. \"logout\" ends it." % (b.base, b.user, args.hours))
    if args.command == "logout":
        was = sign_out()
        return give({"ok": True, "was": was}, "Signed out." if was else "Nobody was signed in.")
    if args.command == "whoami":
        s = session_read()
        if not s or s["until"] <= time.time():
            raise NotSignedIn("Not signed in.")
        return give({"site": s["base"], "user": s["user"], "until": c.iso(s["until"])}, "%s on %s, until %s" % (s["user"], s["base"], c.iso(s["until"])))

    b, own = connect(args)
    try:
        if args.command in ("maps", "bars") and args.do:
            status, data = (maps_change if args.command == "maps" else bars_change)(b, args, say)
            if args.json:
                print(json.dumps(data, indent=2))
            return status
        return give(*read(b, args))
    except c.ApiError as e:
        if e.status == 401 and not own:
            session_drop()
            raise NotSignedIn("The session has ended on the site. A site admin signs in again with \"login\".")
        raise
    finally:
        if own:
            b.close()


def main():
    args = arguments()
    try:
        return run(args)
    except NotSignedIn as e:
        status, code, text = NOT_SIGNED_IN, "not_signed_in", str(e)
    except c.ApiError as e:
        status, code, text = FAILED, e.code, e.message
    except (OSError, ValueError, sqlite3.Error) as e:
        status, code, text = FAILED, "failed", str(e)
    if args.json:
        print(json.dumps({"ok": False, "error": code, "message": text}, indent=2))
    print("central_cli: " + text, file=sys.stderr)
    return status


if __name__ == "__main__":
    sys.exit(main())
