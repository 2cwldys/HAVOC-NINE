#!/usr/bin/env python3
"""central_debug -- look at and live-edit HAVOC 9's central ARP database, and hand a problem to a CLI agent.

The central ARP database lives in h9web (h9web\\modules\\presence\\arp.js; its header comment is the design). This
window reaches it one of two ways, picked at the start:

  LOCAL FILE   an h9web database file (h9web.db) opened directly: a local test site, or on the VPS itself. Before
               every write it copies the database into the backups folder beside it (central_debug-<time>.db), and
               it will not write while the h9web service has the file open unless you say so.
  REMOTE       a running h9web over HTTPS, signed in as an H9 site admin. The password is sent once to sign in and
               never kept; the session cookie lives in memory only and is signed out when the window closes.

Both ways change the database the same way the site's admin routes do: every edit names the rev it read and bumps
it, so a server that holds the character gets 409 conflict on its next save instead of writing its old copy over the
edit, and every change goes into arp_log as "admin_edit" (with who, before and after) and into the audit log.

central_cli.py beside this file has the reading, the map lists and the faction bars on the command line.

"Ask an agent" writes a debug bundle (the records, the log, the lease, the h9web log tail when local) to a folder and
opens a console there running the Claude Code CLI on it. central_debug itself sends nothing anywhere.

Python 3 standard library only. README.txt beside this file is the guide.
"""
from __future__ import annotations

import argparse
import datetime
import getpass
import hashlib
import json
import os
import re
import shutil
import sqlite3
import ssl
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

try:
    import tkinter as tk
    from tkinter import ttk, messagebox, filedialog, simpledialog
except ImportError:  # --check still works without it
    tk = None

HERE = os.path.dirname(os.path.abspath(__file__))
VERSION = "1.3"

# The checks arp.js makes, with its defaults (ARP_DEFAULTS). A service started with other settings may allow more;
# in REMOTE mode the service checks again and has the last word.
LIMITS = {"moneyMax": 10 ** 12, "itemMax": 1000000, "itemKinds": 256, "dataMax": 32768, "adventureMax": 16384,
          "serverMoneyPerHour": 5000000, "serverItemsPerHour": 5000, "serverLevelsPerHour": 500}
ITEM = re.compile(r"^[\x20-\x7e]{1,48}$")
NAME = re.compile(r"^[\x20-\x7e]{1,32}$")
FLAGS = re.compile(r"^(\*|[a-z]{1,26})$")
SERVER = re.compile(r"^\d{1,3}(\.\d{1,3}){3}:\d{1,5}$")
MAP = re.compile(r"^[a-z0-9_][a-z0-9_.+-]{0,63}$")
SUM = re.compile(r"^[0-9a-f]{64}$")
SPACE = "h9_tsrp_space"  # where the ships are that are in open space
MAX_SUMS = 8
SIDES = ("republic", "insurrection")  # the two global factions, as arpbars.js names them: 1 and 2
MAX_REASON = 100  # bytes
ACTIONS = ["", "admin_edit", "save", "claim", "release", "move", "create", "delete", "death", "owed", "deed_refused", "ship_new", "ship_save", "ship_claim",
           "ship_depart", "ship_open", "ship_over", "ship_down", "ship_invite", "ship_uninvite", "ship_refused", "ship_unclaimed", "faction"]

# The central settings (h9web modules/presence/arpsettings.js): arp-settings.json in the service's
# <dataDir>/modules/presence, read live by the service. Its keys, defaults and ranges.
MAX_SAFE = 2 ** 53 - 1
ARP_DEFAULTS = {"slots": 4, "leaseSeconds": 180, "renewSeconds": 60, "moneyMax": 10 ** 12, "itemMax": 1000000, "itemKinds": 256,
                "dataMax": 32768, "adventureMax": 16384, "logDays": 90, "serverMoneyPerHour": 5000000, "serverItemsPerHour": 5000,
                "serverLevelsPerHour": 500, "ownMoneyPerHour": 500000, "ownItemsPerHour": 1000, "ownLevelsPerHour": 100,
                "ck": 0, "ckClaimHours": 24, "mapList": 1, "benchOwn": 1, "benchMap": 48, "stallOwn": 1, "stallMap": 24,
                "piecepayCap": 2500}
ARP_RANGES = {"slots": [1, 8], "leaseSeconds": [30, 86400], "renewSeconds": [5, 43200], "moneyMax": [1, MAX_SAFE],
              "itemMax": [1, 1000000000], "itemKinds": [1, 4096], "dataMax": [256, 49152], "adventureMax": [1024, 40960], "logDays": [1, 3650],
              "serverMoneyPerHour": [0, MAX_SAFE], "serverItemsPerHour": [0, MAX_SAFE], "serverLevelsPerHour": [0, MAX_SAFE],
              "ownMoneyPerHour": [0, MAX_SAFE], "ownItemsPerHour": [0, MAX_SAFE], "ownLevelsPerHour": [0, MAX_SAFE],
              "ck": [0, 1], "ckClaimHours": [1, 8760], "mapList": [0, 1], "benchOwn": [0, 64], "benchMap": [0, 64],
              "stallOwn": [0, 8], "stallMap": [0, 64], "piecepayCap": [0, 100000]}
ARP_HELP = {
    "slots": "characters per account (raising shows more empty slots; lowering keeps every character)",
    "leaseSeconds": "a lease lasts this long from its claim and each renew",
    "renewSeconds": "how often a server renews its leases (at most half of leaseSeconds)",
    "moneyMax": "the most money, and the most bank, a character can have",
    "itemMax": "the most of one item in a container",
    "itemKinds": "the most kinds of item in one container",
    "dataMax": "the most bytes of a character's data (JSON)",
    "adventureMax": "the most characters of the adventure part's file, inside data",
    "logDays": "days arp_log keeps a row",
    "serverMoneyPerHour": "the most money one server's saves may create in an hour (0: no cap)",
    "serverItemsPerHour": "the most items one server's saves may create in an hour (0: no cap)",
    "serverLevelsPerHour": "the most adventure levels one server's players may gain in an hour (0: no cap)",
    "ownMoneyPerHour": "the same for a game that a player runs on his own PC: money",
    "ownItemsPerHour": "the same: items",
    "ownLevelsPerHour": "the same: adventure levels",
    "ck": "permanent death: 1 deletes every character that dies, for any reason, on every central server (The dead)",
    "ckClaimHours": "hours in which the crew can claim a dead owner's ship, before it is removed with what is in it",
    "mapList": "1: the central database is open on the maps of the page Central maps only; 0: on every map",
    "benchOwn": "crafting benches of each kind one account may have on one map",
    "benchMap": "crafting benches on one map in all, the admins' too",
    "stallOwn": "market stalls one character may have, on every map together",
    "stallMap": "market stalls on one map in all",
    "piecepayCap": "the most a character earns by work (Unemployed, Laborer) in a payday's time, on every central server together (0: no limit)",
}


def map_name(text):
    """A map's name as the lists have it, from what was typed: lower case, without folder and .bsp. ApiError when it is none."""
    name = re.split(r"[\\/]", (text or "").strip().lower())[-1]
    name = name[:-4] if name.endswith(".bsp") else name
    if not MAP.match(name) or ".." in name:
        raise ApiError(400, "bad_map", "A map's name, such as h9_tsrp_hive or adv_mars.")
    return name


def map_kind(name):
    """The list a map belongs on by its name (h9web modules/presence/modes.js), or None."""
    if name.startswith("adv_"):
        return "adventure"
    return "roleplay" if re.match(r"(ts)?rp_", name) or "_rp_" in name or "_tsrp_" in name else None


def file_sum(path):
    """The SHA-256 of a file, as a server names that of its map."""
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for part in iter(lambda: f.read(1 << 20), b""):
            h.update(part)
    return h.hexdigest()


def check_arp_settings(raw, base):
    """The checks arpsettings.js makes: (what the file sets, the settings in force). Raises ValueError saying why."""
    if not isinstance(raw, dict):
        raise ValueError("the file must hold one JSON object")
    out = {}
    for k, v in raw.items():
        if k == "note":
            if not isinstance(v, str):
                raise ValueError("note must be text")
            continue
        if k not in ARP_RANGES:
            raise ValueError("unknown setting %s (known: %s)" % (json.dumps(k), ", ".join(ARP_RANGES)))
        lo, hi = ARP_RANGES[k]
        if not isinstance(v, int) or isinstance(v, bool) or v < lo or v > hi:
            raise ValueError("%s must be a whole number from %d to %d, not %s" % (k, lo, hi, json.dumps(v)))
        out[k] = v
    settings = dict(base, **out)
    if settings["renewSeconds"] * 2 > settings["leaseSeconds"]:
        raise ValueError("renewSeconds (%d) must be at most half of leaseSeconds (%d)" % (settings["renewSeconds"], settings["leaseSeconds"]))
    return out, settings


def iso(t):
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(t)) if t is not None else None


def stamp():
    return time.strftime("%Y%m%d-%H%M%S", time.gmtime())


def compact(obj):
    """JSON as JavaScript's JSON.stringify writes it, so a local edit stores what the service would."""
    return json.dumps(obj, separators=(",", ":"), ensure_ascii=False)


def parse_when(text):
    """'15m', '24h', '7d' (that long ago), unix seconds, or a date/time (UTC): unix seconds, or None when empty."""
    text = (text or "").strip()
    if not text:
        return None
    m = re.fullmatch(r"(\d+)\s*([smhd])", text, re.I)
    if m:
        mult = {"s": 1, "m": 60, "h": 3600, "d": 86400}[m.group(2).lower()]
        return int(time.time()) - int(m.group(1)) * mult
    if re.fullmatch(r"\d{9,12}", text):
        return int(text)
    t = text.replace("T", " ").rstrip("Zz").strip()
    for fmt in ("%Y-%m-%d %H:%M:%S", "%Y-%m-%d %H:%M", "%Y-%m-%d"):
        try:
            d = datetime.datetime.strptime(t, fmt).replace(tzinfo=datetime.timezone.utc)
            return int(d.timestamp())
        except ValueError:
            pass
    raise ValueError("A time is 15m, 24h, 7d, unix seconds, or a date such as 2026-12-01 or 2026-12-01 18:30 (UTC).")


def parse_until(text):
    """When a bar ends: '24h' or '7d' from now, or a date/time (UTC): unix seconds; None, for good, when empty."""
    text = (text or "").strip()
    m = re.fullmatch(r"(\d{1,6})\s*([mhd])", text, re.I)
    if m:
        return (int(time.time()) + int(m.group(1)) * {"m": 60, "h": 3600, "d": 86400}[m.group(2).lower()]) // 60 * 60
    try:
        return parse_when(text)
    except ValueError:
        raise ApiError(400, "bad_until", "Until is 12h or 7d from now, or a date such as 2027-01-31 or 2027-01-31 18:30 (UTC); empty is for good.")


def until_text(value):
    """An entry's until as it is read, and as parse_until takes it."""
    return value[:16].replace("T", " ") if value else ""


class ApiError(Exception):
    """What the service (or the local file, answering the same way) refused: HTTP status, error code, message."""

    def __init__(self, status, code, message, body=None):
        super().__init__(message)
        self.status = status
        self.code = code
        self.message = message
        self.body = body or {}

    def __str__(self):
        return "%s (%s %s)" % (self.message, self.status, self.code)


def settings_path():
    base = os.environ.get("APPDATA") or os.path.expanduser("~")
    return os.path.join(base, "central_debug.json")


def load_settings():
    try:
        with open(settings_path(), "r", encoding="utf-8") as f:
            s = json.load(f)
            return s if isinstance(s, dict) else {}
    except (OSError, ValueError):
        return {}


def save_settings(s):
    s = {k: v for k, v in s.items() if k != "password"}  # never kept
    try:
        with open(settings_path(), "w", encoding="utf-8") as f:
            json.dump(s, f, indent=2)
    except OSError:
        pass


def bundles_dir():
    if os.environ.get("CENTRAL_DEBUG_BUNDLES"):
        return os.environ["CENTRAL_DEBUG_BUNDLES"]
    if os.name == "nt" and os.path.isdir("D:\\temp"):
        return "D:\\temp\\central_debug\\bundles"
    base = os.environ.get("LOCALAPPDATA") or os.path.join(os.path.expanduser("~"), ".local", "share")
    return os.path.join(base, "central_debug", "bundles")


# ---- LOCAL FILE --------------------------------------------------------------------------------------------------


class LocalBackend:
    kind = "local"

    def __init__(self, path):
        self.path = os.path.abspath(path)
        if not os.path.isfile(self.path):
            raise ApiError(0, "no_file", "No such file: " + self.path)
        self.db = None
        self._open()
        tables = {r[0] for r in self.db.execute("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if "arp_characters" not in tables:
            self.db.close()
            raise ApiError(0, "no_arp", "That file has no central ARP tables (arp_characters): is it an h9web database "
                                        "with the presence module, migration 16 or later?")
        self.has_audit = "audit_log" in tables
        self.actor = ("(central_debug " + getpass.getuser() + ")")[:64]
        self.log_file = None  # an h9web log file chosen by hand

    def _open(self):
        self.db = sqlite3.connect(self.path, timeout=5, isolation_level=None)
        self.db.row_factory = sqlite3.Row
        self.db.execute("PRAGMA foreign_keys = ON")
        self.db.execute("PRAGMA busy_timeout = 5000")

    def describe(self):
        return "LOCAL FILE " + self.path

    def close(self):
        try:
            self.db.close()
        except sqlite3.Error:
            pass

    # -- the write guard: is the service on it, and the copy before a write --

    def service_running(self):
        """True while another process (the h9web service) has the database open. The same test h9web's own restore
        makes: an exclusive lock, which a running service's open connection does not let anyone take."""
        self.db.close()
        try:
            c = sqlite3.connect(self.path, timeout=0, isolation_level=None)
            try:
                c.execute("PRAGMA locking_mode = EXCLUSIVE")
                c.execute("BEGIN EXCLUSIVE")
                c.execute("COMMIT")
                return False
            except sqlite3.OperationalError as e:
                if re.search(r"locked|busy", str(e), re.I):
                    return True
                raise
            finally:
                c.close()
        finally:
            self._open()

    def backup(self):
        folder = os.path.join(os.path.dirname(self.path), "backups")
        os.makedirs(folder, exist_ok=True)
        base = os.path.join(folder, "central_debug-" + stamp())
        target = base + ".db"
        n = 1
        while os.path.exists(target):
            n += 1
            target = "%s-%d.db" % (base, n)
        dst = sqlite3.connect(target)
        try:
            self.db.backup(dst)
        finally:
            dst.close()
        return target

    def prepare_write(self, ask):
        """Before a change: the service check (ask(title, text) -> bool when it runs) and the copy. None: cancelled."""
        if self.service_running():
            if not ask("h9web is running on this file",
                       "Another process (the h9web service) has this database open.\n\n"
                       "Writing beside a running service is safe for SQLite, but the service does not know about the "
                       "change until it reads the rows again, and a copy taken now is the safest way back.\n\n"
                       "The REMOTE way (signed in as a site admin) is the normal way to edit a live site.\n\n"
                       "Write to the file anyway?"):
                return None
        return self.backup()

    # -- reading --

    def server_name(self, key):
        if not key:
            return None
        try:
            r = self.db.execute("SELECT name FROM presence_servers WHERE server = ?", (key,)).fetchone()
            if r and r["name"]:
                return r["name"]
        except sqlite3.Error:
            pass
        return key

    def _lease(self, ch, t):
        if not ch["lease_server"]:
            return None
        return {"server": ch["lease_server"], "name": self.server_name(ch["lease_server"]),
                "seconds": ch["lease_until"] - t, "live": ch["lease_until"] >= t}

    def _items(self, cid):
        return {r["item"]: r["num"] for r in self.db.execute("SELECT item, num FROM arp_items WHERE container_id = ? ORDER BY item", (cid,))}

    def _container(self, k):
        return {"id": k["id"], "kind": k["kind"], "label": k["label"], "rev": k["rev"], "items": self._items(k["id"])}

    def _username(self, account_id):
        r = self.db.execute("SELECT username FROM accounts WHERE id = ?", (account_id,)).fetchone()
        return r["username"] if r else None

    def _row(self, cid):
        r = self.db.execute("SELECT * FROM arp_characters WHERE id = ?", (cid,)).fetchone()
        if not r:
            raise ApiError(404, "not_found", "No such character.")
        return r

    def _view(self, ch, t):
        lease = self._lease(ch, t)
        v = {"id": ch["id"], "slot": ch["slot"], "name": ch["name"], "money": ch["money"], "bank": ch["bank"], "rev": ch["rev"],
             "where": lease if lease and lease["live"] else None,
             "last": {"server": ch["last_server"], "name": self.server_name(ch["last_server"])} if ch["last_server"] else None,
             "updated": iso(ch["updated_at"]), "created": iso(ch["created_at"]),
             "account": self._username(ch["account_id"]), "lease": lease}
        try:
            v["data"] = json.loads(ch["data"])
        except ValueError:
            v["data"] = ch["data"]
            v["dataBad"] = True
        v["containers"] = [self._container(k) for k in self.db.execute("SELECT * FROM arp_containers WHERE character_id = ? ORDER BY id", (ch["id"],))]
        return v

    def search(self, text):
        t = int(time.time())
        text = (text or "").strip()[:64]
        if text:
            like = "%" + re.sub(r"([\\%_])", r"\\\1", text) + "%"
            rows = self.db.execute("""SELECT c.*, a.username FROM arp_characters c JOIN accounts a ON a.id = c.account_id
                WHERE a.username LIKE ? ESCAPE '\\' OR c.name LIKE ? ESCAPE '\\' ORDER BY a.username, c.slot LIMIT 200""", (like, like)).fetchall()
        else:
            rows = self.db.execute("""SELECT c.*, a.username FROM arp_characters c JOIN accounts a ON a.id = c.account_id
                ORDER BY c.updated_at DESC LIMIT 200""").fetchall()
        return [{"id": r["id"], "account": r["username"], "slot": r["slot"], "name": r["name"], "money": r["money"],
                 "bank": r["bank"], "rev": r["rev"], "lease": self._lease(r, t), "updated": iso(r["updated_at"])} for r in rows]

    def character(self, cid):
        t = int(time.time())
        return {"character": self._view(self._row(cid), t), "log": self.log(character=cid, limit=100)}

    def log(self, account=None, action=None, character=None, since=None, until=None, limit=200):
        where, args = [], []
        if account:
            a = self.db.execute("SELECT id FROM accounts WHERE username_key = ?", (account.strip().lower(),)).fetchone()
            if not a:
                raise ApiError(404, "not_found", "No such account.")
            where.append("l.account_id = ?")
            args.append(a["id"])
        for col, val in (("l.action = ?", action), ("l.character_id = ?", character), ("l.at >= ?", since), ("l.at <= ?", until)):
            if val not in (None, ""):
                where.append(col)
                args.append(val)
        sql = ("SELECT l.id, a.username, l.character_id, l.server, l.action, l.detail, l.at FROM arp_log l "
               "LEFT JOIN accounts a ON a.id = l.account_id" + (" WHERE " + " AND ".join(where) if where else "") +
               " ORDER BY l.id DESC LIMIT ?")
        out = []
        for r in self.db.execute(sql, args + [int(limit)]):
            d = r["detail"]
            if d:
                try:
                    d = json.loads(d)
                except ValueError:
                    pass
            out.append({"id": r["id"], "username": r["username"], "character_id": r["character_id"], "server": r["server"],
                        "action": r["action"], "detail": d, "at": iso(r["at"])})
        return out

    def admins(self):
        rows = self.db.execute("""SELECT a.username, x.flags, x.added_at, b.username AS added_by FROM arp_admins x
            JOIN accounts a ON a.id = x.account_id LEFT JOIN accounts b ON b.id = x.added_by ORDER BY a.username""")
        return [{"username": r["username"], "flags": r["flags"], "addedBy": r["added_by"], "added": iso(r["added_at"])} for r in rows]

    def servers(self):
        t = int(time.time())
        rows = {}
        for r in self.db.execute("SELECT server, SUM(money) AS money, SUM(items) AS items FROM arp_flow WHERE at >= ? GROUP BY server", (t - 3600,)):
            rows[r["server"]] = {"server": r["server"], "money": r["money"], "items": r["items"], "blocked": False}
        for r in self.db.execute("SELECT s.*, a.username AS by_name FROM arp_servers s LEFT JOIN accounts a ON a.id = s.by_id"):
            e = rows.get(r["server"]) or {"server": r["server"], "money": 0, "items": 0}
            e.update({"blocked": r["blocked"] == 1, "reason": r["reason"], "by": r["by_name"], "at": iso(r["at"])})
            rows[r["server"]] = e
        for e in rows.values():
            e["name"] = self.server_name(e["server"])
        return {"caps": {"money": LIMITS["serverMoneyPerHour"], "items": LIMITS["serverItemsPerHour"], "note": "from arp-settings.json beside the database, else the defaults (config.json is not read here)"},
                "servers": list(rows.values())}

    # -- writing: the same checks and records as arp.js's admin routes --

    def _tx(self, fn):
        self.db.execute("BEGIN IMMEDIATE")
        try:
            out = fn()
            self.db.execute("COMMIT")
            return out
        except BaseException:
            self.db.execute("ROLLBACK")
            raise

    def _record(self, ch, what, before, after, extra=None, audit=True):
        t = int(time.time())
        extra = extra or {}
        detail = dict({"by": self.actor, "what": what}, **extra)
        detail.update({"before": before, "after": after})
        self.db.execute("INSERT INTO arp_log (account_id, character_id, server, action, detail, at) VALUES (?, ?, NULL, 'admin_edit', ?, ?)",
                        (ch["account_id"] if ch else None, ch["id"] if ch else None, compact(detail), t))
        if audit and self.has_audit:
            owner = self._username(ch["account_id"]) if ch else None
            kept = dict(extra)
            kept.update({"before": before, "after": after})
            self.db.execute("""INSERT INTO audit_log (at, actor_id, actor_name, action, target_id, target_name, subject, detail)
                VALUES (?, NULL, ?, ?, ?, ?, ?, ?)""", (t, self.actor, "arp.character." + what, ch["account_id"] if ch else None,
                                                        owner, ("central ARP character %d (%s)" % (ch["id"], ch["name"]))[:200] if ch else None,
                                                        compact(kept)[:1000]))

    def _audit(self, action, target_id, target_name, detail):
        if self.has_audit:
            self.db.execute("""INSERT INTO audit_log (at, actor_id, actor_name, action, target_id, target_name, subject, detail)
                VALUES (?, NULL, ?, ?, ?, ?, 'central ARP', ?)""", (int(time.time()), self.actor, action, target_id, target_name, detail))

    def edit_character(self, cid, rev, money=None, bank=None, data=None, name=None):
        def go():
            ch = self._row(cid)
            t = int(time.time())
            m = ch["money"] if money is None else money
            b = ch["bank"] if bank is None else bank
            for v, least in ((m, 0), (b, -LIMITS["moneyMax"])):
                if not isinstance(v, int) or isinstance(v, bool) or v < least or v > LIMITS["moneyMax"]:
                    raise ApiError(400, "bad_money", "money: a whole number from 0 to %d; bank: the same, or a debt as large." % LIMITS["moneyMax"])
            d = ch["data"]
            if data is not None:
                if not isinstance(data, dict):
                    raise ApiError(400, "bad_data", "data: a JSON object.")
                d = compact(data)
                if len(d.encode("utf-8")) > LIMITS["dataMax"]:
                    raise ApiError(413, "too_large", "data: at most %d bytes." % LIMITS["dataMax"])
            if rev != ch["rev"]:
                raise ApiError(409, "conflict", "Changed since you read it (a save, or another admin): read it again.", {"character": self._view(ch, t)})
            before, after = {}, {}
            if m != ch["money"]:
                before["money"], after["money"] = ch["money"], m
            if b != ch["bank"]:
                before["bank"], after["bank"] = ch["bank"], b
            if d != ch["data"]:
                before["data"], after["data"] = ch["data"], d
            new_name = ch["name"] if name is None else name
            if not NAME.match(new_name) or new_name.strip() != new_name:
                raise ApiError(400, "bad_name", "A name is 1 to 32 printable ASCII characters.")
            if new_name != ch["name"]:
                before["name"], after["name"] = ch["name"], new_name
            if not after:
                return {"changed": False, "character": self._view(ch, t)}
            self.db.execute("UPDATE arp_characters SET money = ?, bank = ?, data = ?, name = ?, rev = rev + 1, lease_rev = rev + 1, updated_at = ? WHERE id = ? AND rev = ?",
                            (m, b, d, new_name, t, ch["id"], ch["rev"]))
            lease = self._lease(ch, t)
            live = lease["server"] if lease and lease["live"] else None
            self._record(ch, "edit", before, after, {"rev": ch["rev"], "live": live})
            return {"changed": True, "live": live, "character": self._view(self._row(cid), t)}
        return self._tx(go)

    def set_item(self, container_id, rev, item, num):
        def go():
            k = self.db.execute("SELECT * FROM arp_containers WHERE id = ?", (container_id,)).fetchone()
            if not k:
                raise ApiError(404, "no_container", "No such container.")
            if not ITEM.match(item or ""):
                raise ApiError(400, "bad_item", "An item name is 1 to 48 printable ASCII characters.")
            if not isinstance(num, int) or num < 0 or num > LIMITS["itemMax"]:
                raise ApiError(400, "bad_count", "num: 0 (take it out) to %d." % LIMITS["itemMax"])
            t = int(time.time())
            if rev != k["rev"]:
                raise ApiError(409, "conflict", "Changed since you read it: read it again.", {"container": self._container(k)})
            r = self.db.execute("SELECT num FROM arp_items WHERE container_id = ? AND item = ?", (k["id"], item)).fetchone()
            have = r["num"] if r else 0
            if have == num:
                return {"changed": False, "container": self._container(k)}
            if not have and self.db.execute("SELECT count(*) AS n FROM arp_items WHERE container_id = ?", (k["id"],)).fetchone()["n"] >= LIMITS["itemKinds"]:
                raise ApiError(413, "too_many_kinds", "That container holds %d kinds already." % LIMITS["itemKinds"])
            if num == 0:
                self.db.execute("DELETE FROM arp_items WHERE container_id = ? AND item = ?", (k["id"], item))
            else:
                self.db.execute("""INSERT INTO arp_items (container_id, item, num) VALUES (?, ?, ?)
                    ON CONFLICT (container_id, item) DO UPDATE SET num = excluded.num""", (k["id"], item, num))
            self.db.execute("UPDATE arp_containers SET rev = rev + 1 WHERE id = ? AND rev = ?", (k["id"], k["rev"]))
            ch = self._row(k["character_id"]) if k["character_id"] is not None else None
            if ch:
                self.db.execute("UPDATE arp_characters SET rev = rev + 1, lease_rev = rev + 1, updated_at = ? WHERE id = ?", (t, ch["id"]))
            lease = self._lease(ch, t) if ch else None
            live = lease["server"] if lease and lease["live"] else None
            self._record(ch, "items", {item: have}, {item: num}, {"container": k["id"], "kind": k["kind"], "live": live})
            k2 = self.db.execute("SELECT * FROM arp_containers WHERE id = ?", (k["id"],)).fetchone()
            return {"changed": True, "live": live, "container": self._container(k2), "rev": self._row(ch["id"])["rev"] if ch else None}
        return self._tx(go)

    def release(self, cid):
        def go():
            ch = self._row(cid)
            t = int(time.time())
            if not ch["lease_server"]:
                return {"released": False, "character": self._view(ch, t)}
            self.db.execute("UPDATE arp_characters SET lease_server = NULL, lease_until = NULL WHERE id = ?", (ch["id"],))
            self._record(ch, "release", {"server": ch["lease_server"], "seconds": ch["lease_until"] - t, "live": ch["lease_until"] >= t}, None)
            return {"released": True, "character": self._view(self._row(cid), t)}
        return self._tx(go)

    def delete(self, cid, name):
        def go():
            ch = self._row(cid)
            t = int(time.time())
            if (name or "") != ch["name"]:
                raise ApiError(400, "confirm", "Type the character's name to delete it.")
            lease = self._lease(ch, t)
            if lease and lease["live"]:
                raise ApiError(409, "in_play", "That character is in play on %s: force release it first." % lease["name"],
                               {"server": lease["server"], "seconds": lease["seconds"]})
            was = self._view(ch, t)
            self._record(ch, "delete", {"slot": ch["slot"], "name": ch["name"], "money": ch["money"], "bank": ch["bank"], "data": ch["data"],
                                        "containers": [{"id": k["id"], "kind": k["kind"], "items": k["items"]} for k in was["containers"]]}, None)
            self.db.execute("DELETE FROM arp_characters WHERE id = ?", (ch["id"],))
            return {}
        return self._tx(go)

    # -- factions and ships: to look at. They are changed through REMOTE, where the service does it --

    def _only_remote(self, *_a):
        raise ApiError(0, "remote_only", "This goes through REMOTE only, signed in to the site: the running service does it.")

    rename_faction = edit_faction = end_faction = new_faction = set_member = remove_member = relations = relate = _only_remote
    edit_ship = call_ship = release_ship = new_deed = end_ship = new_ship = _only_remote
    check = fix = gains = past = go_back = bring_back = owe = clear_hour = remove_row = _only_remote

    # -- the tables, to look at --

    def _names(self):
        return [x[0] for x in self.db.execute("SELECT name FROM sqlite_master WHERE type = 'table' AND name LIKE 'arp\\_%' ESCAPE '\\' ORDER BY name")]

    def _columns(self, table):
        return [x[1] for x in self.db.execute("PRAGMA table_info(%s)" % table)]

    def tables(self):
        return [{"name": n, "rows": self.db.execute("SELECT count(*) FROM " + n).fetchone()[0], "columns": self._columns(n), "loose": False} for n in self._names()]

    def table(self, name, column, value, offset):
        if name not in self._names():
            raise ApiError(404, "not_found", "No such table.")
        cols = self._columns(name)
        where, args = "", []
        if column:
            if column not in cols:
                raise ApiError(400, "bad_request", "No such column.")
            where, args = " WHERE CAST(%s AS TEXT) LIKE ? ESCAPE '\\'" % column, [re.sub(r"([\\%_])", r"\\\1", value).replace("*", "%")]
        rows = [list(x) for x in self.db.execute("SELECT rowid, * FROM " + name + where + " ORDER BY rowid DESC LIMIT 201 OFFSET ?", args + [offset]).fetchall()]
        return {"table": name, "columns": cols, "loose": False, "more": len(rows) > 200, "rows": rows[:200]}

    def _like(self, text):
        return "%" + re.sub(r"([\\%_])", r"\\\1", (text or "").strip()[:64]) + "%"

    def factions(self, text):
        out = []
        for f in self.db.execute("SELECT * FROM arp_factions WHERE name LIKE ? ESCAPE '\\' ORDER BY gone, updated_at DESC LIMIT 200", (self._like(text),)).fetchall():
            m = self._members(f["id"])
            out.append({"id": f["id"], "name": f["name"], "gone": f["gone"] == 1, "bank": f["bank"], "members": len(m), "leader": m[0][1] if m else None})
        return out

    def _members(self, fid):
        return [["c%d" % m["character_id"], m["name"], m["rank"], m["hidden"]] for m in self.db.execute("""SELECT m.*, c.name FROM arp_faction_members m
            JOIN arp_characters c ON c.id = m.character_id WHERE m.faction_id = ? ORDER BY m.rank, c.name""", (fid,))]

    def faction(self, fid):
        f = self.db.execute("SELECT * FROM arp_factions WHERE id = ?", (fid,)).fetchone()
        if not f:
            raise ApiError(404, "not_found", "No such faction.")
        if f["gone"]:
            return {"id": f["id"], "name": f["name"], "gone": True}
        return {"id": f["id"], "rev": f["rev"], "name": f["name"], "bank": f["bank"], "hidden": f["hidden"], "members": self._members(fid), "created": iso(f["created_at"]), "updated": iso(f["updated_at"]),
                "ranks": [[r["name"], r["rights"], r["pay"]] for r in self.db.execute("SELECT * FROM arp_faction_ranks WHERE faction_id = ? ORDER BY pos", (fid,))]}

    def _ship(self, sh):
        lease = self._lease(sh, int(time.time()))
        return {"id": sh["id"], "rev": sh["rev"], "kind": sh["kind"], "name": sh["name"], "owner": sh["owner"], "ownerName": sh["owner_name"], "state": sh["state"], "server": sh["server"],
                "serverName": self.server_name(sh["server"]), "map": sh["map"], "bay": sh["bay"], "fuel": sh["fuel"], "price": sh["price"], "law": sh["law"], "updated": iso(sh["updated_at"]),
                "orbit": {"server": sh["orbit"], "name": self.server_name(sh["orbit"])} if sh["orbit"] else None, "held": lease if lease and lease["live"] else None}

    def ships(self, text):
        like = self._like(text)
        return [self._ship(sh) for sh in self.db.execute("""SELECT * FROM arp_ships WHERE state <> 8 AND (name LIKE ? ESCAPE '\\' OR kind LIKE ? ESCAPE '\\' OR owner_name LIKE ? ESCAPE '\\')
            ORDER BY updated_at DESC LIMIT 200""", (like, like, like)).fetchall()]

    def ship(self, number):
        sh = self.db.execute("SELECT * FROM arp_ships WHERE id = ? AND state <> 8", (number,)).fetchone()
        if not sh:
            raise ApiError(404, "not_found", "No such ship.")
        v = self._ship(sh)
        v["crew"] = [[w["member"], w["name"], w["rights"]] for w in self.db.execute("SELECT * FROM arp_ship_crew WHERE ship_id = ? ORDER BY name, member", (number,))]
        v["cargo"] = [[k["box"], k["cell"], k["item"], k["num"]] for k in self.db.execute("SELECT * FROM arp_ship_cargo WHERE ship_id = ? ORDER BY box, cell", (number,))]
        v["deeds"] = [{"name": "Ship Deed H9-%04d" % d["num"], "valid": d["valid"] == 1} for d in self.db.execute("SELECT * FROM arp_ship_deeds WHERE ship_id = ? ORDER BY num", (number,))]
        return v

    # -- permanent death (h9web modules/presence/arpdeaths.js) --

    def graves(self, text):
        like = "%" + re.sub(r"([\\%_])", r"\\\1", (text or "").strip()[:64]) + "%"
        out = []
        for g in self.db.execute("""SELECT g.*, a.username FROM arp_graves g JOIN accounts a ON a.id = g.account_id
                WHERE a.username LIKE ? ESCAPE '\\' OR g.name LIKE ? ESCAPE '\\' ORDER BY g.id DESC LIMIT 200""", (like, like)).fetchall():
            kept = json.loads(g["kept"])
            out.append({"id": g["id"], "character": g["character_id"], "name": g["name"], "account": g["username"], "server": g["server"],
                        "serverName": self.server_name(g["server"]) if g["server"] else None, "at": iso(g["at"]),
                        "restored": iso(g["restored_at"]) if g["restored_at"] else None, "slot": kept["slot"], "money": kept["money"],
                        "bank": kept["bank"], "items": sum(sum(k["items"].values()) for k in kept["containers"])})
        return out

    def restore(self, grave):
        def go():
            t = int(time.time())
            g = self.db.execute("SELECT * FROM arp_graves WHERE id = ?", (grave,)).fetchone()
            if not g:
                raise ApiError(404, "not_found", "No such grave.")
            if g["restored_at"]:
                raise ApiError(409, "restored", "That character is back already.")
            kept = json.loads(g["kept"])
            used = {r["slot"] for r in self.db.execute("SELECT slot FROM arp_characters WHERE account_id = ?", (g["account_id"],))}
            slot = next((n for n in [kept["slot"]] + list(range(1, ARP_RANGES["slots"][1] + 1)) if n not in used), None)
            if not slot:
                raise ApiError(409, "no_slot", "The account has a character in every slot.")
            cid = g["character_id"]
            self.db.execute("""INSERT INTO arp_characters (id, account_id, slot, name, money, bank, data, last_server, created_at, updated_at)
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)""", (cid, g["account_id"], slot, g["name"], kept["money"], kept["bank"], kept["data"], g["server"], kept["created"], t))
            for k in kept["containers"]:
                box = self.db.execute("INSERT INTO arp_containers (kind, character_id, label, created_at) VALUES (?, ?, ?, ?)", (k["kind"], cid, k["label"], t)).lastrowid
                self.db.executemany("INSERT INTO arp_items (container_id, item, num) VALUES (?, ?, ?)", [(box, i, n) for i, n in k["items"].items()])
            self.db.execute("UPDATE arp_ships SET claim_until = NULL WHERE state < 8 AND owner = ?", ("c%d" % cid,))
            self.db.execute("UPDATE arp_graves SET restored_at = ? WHERE id = ?", (t, g["id"]))
            self._record(self._row(cid), "restore", None, {"slot": slot, "name": g["name"]})
            return {"character": cid, "slot": slot}
        return self._tx(go)

    def set_admin(self, username, flags):
        flags = (flags or "").lower()
        if not FLAGS.match(flags):
            raise ApiError(400, "bad_flags", "flags: ARP's access letters (a to z), or * for all.")

        def go():
            a = self.db.execute("SELECT id, username FROM accounts WHERE username_key = ?", (username.strip().lower(),)).fetchone()
            if not a:
                raise ApiError(404, "not_found", "No such account.")
            self.db.execute("""INSERT INTO arp_admins (account_id, flags, added_by, added_at) VALUES (?, ?, NULL, ?)
                ON CONFLICT (account_id) DO UPDATE SET flags = excluded.flags, added_by = excluded.added_by, added_at = excluded.added_at""",
                            (a["id"], flags, int(time.time())))
            self._audit("arp.admin.set", a["id"], a["username"], flags)
            return {}
        return self._tx(go)

    def remove_admin(self, username):
        def go():
            a = self.db.execute("SELECT id, username FROM accounts WHERE username_key = ?", (username.strip().lower(),)).fetchone()
            if not a:
                raise ApiError(404, "not_found", "No such account.")
            self.db.execute("DELETE FROM arp_admins WHERE account_id = ?", (a["id"],))
            self._audit("arp.admin.remove", a["id"], a["username"], None)
            return {}
        return self._tx(go)

    def set_server(self, server, blocked, reason):
        if not SERVER.match(server or ""):
            raise ApiError(400, "bad_request", "server: its ip:port.")
        reason = (reason or "").strip()[:200] or None

        def go():
            self.db.execute("""INSERT INTO arp_servers (server, blocked, reason, by_id, at) VALUES (?, ?, ?, NULL, ?)
                ON CONFLICT (server) DO UPDATE SET blocked = excluded.blocked, reason = excluded.reason, by_id = excluded.by_id, at = excluded.at""",
                            (server, 1 if blocked else 0, reason, int(time.time())))
            self._audit("arp.server.block" if blocked else "arp.server.unblock", None, server, reason)
            return {}
        return self._tx(go)

    # -- the maps on which the central database is open (h9web modules/presence/arpmaps.js) --

    def _map(self, name):
        return self.db.execute("SELECT m.*, a.username FROM arp_maps m LEFT JOIN accounts a ON a.id = m.by_id WHERE m.map = ?", (name,)).fetchone()

    def _need_maps(self):
        if "arp_maps" not in self._names():
            raise ApiError(0, "no_maps", "This database has no map lists yet (arp_maps): the site makes them when it starts with migration 30.")

    @staticmethod
    def _map_view(m):
        return {"map": m["map"], "kind": map_kind(m["map"]), "sums": m["sums"].split(), "note": m["note"], "by": m["username"], "at": iso(m["at"])}

    def maps(self):
        self._need_maps()
        seen = {}
        for r in self.db.execute("SELECT server, map FROM presence_servers WHERE last_report >= ? AND map IS NOT NULL ORDER BY server", (int(time.time()) - 3600,)).fetchall():
            if map_kind(r["map"]):
                seen.setdefault(r["map"], []).append({"server": r["server"], "name": self.server_name(r["server"])})
        rows = [dict(self._map_view(m), servers=seen.get(m["map"], [])) for m in
                self.db.execute("SELECT m.*, a.username FROM arp_maps m LEFT JOIN accounts a ON a.id = m.by_id ORDER BY m.map").fetchall()]
        listed = {r["map"] for r in rows}
        return {"on": self.arp_settings()["settings"]["mapList"] != 0, "roleplay": [r for r in rows if r["kind"] == "roleplay"], "adventure": [r for r in rows if r["kind"] == "adventure"],
                "others": [{"map": m, "kind": map_kind(m), "servers": seen[m]} for m in sorted(seen) if m not in listed]}

    def _map_note(self, what, name, before, after):
        self._record(None, "map " + what, before, after, {"map": name}, audit=False)
        self._audit("arp.map." + what, None, name, compact({"before": before, "after": after}))

    def set_map(self, name, sums=None, note=None):
        self._need_maps()
        name = map_name(name)
        if not map_kind(name):
            raise ApiError(400, "bad_map", "Apollo RP plays on roleplay maps (rp_ or tsrp_ in the name) and adventure maps (adv_ at its start) only.")
        if sums is not None and (len(sums) > MAX_SUMS or not all(SUM.match(x.lower()) for x in sums)):
            raise ApiError(400, "bad_sums", "At most %d SHA-256 of the map's file, 64 hex characters each." % MAX_SUMS)

        def go():
            m = self._map(name)
            before = {"sums": m["sums"].split(), "note": m["note"]} if m else None
            after = {"sums": list(dict.fromkeys(x.lower() for x in sums)) if sums is not None else before["sums"] if m else [],
                     "note": (" ".join(note.split())[:120] or None) if note is not None else before["note"] if m else None}
            if before != after:
                self.db.execute("""INSERT INTO arp_maps (map, sums, note, by_id, at) VALUES (?, ?, ?, NULL, ?)
                    ON CONFLICT (map) DO UPDATE SET sums = excluded.sums, note = excluded.note, by_id = excluded.by_id, at = excluded.at""",
                                (name, " ".join(after["sums"]), after["note"], int(time.time())))
                self._map_note("change" if m else "add", name, before, after)
            return {"changed": before != after, "added": not m, "entry": self._map_view(self._map(name))}
        return self._tx(go)

    def remove_map(self, name):
        self._need_maps()
        name = map_name(name)

        def go():
            m = self._map(name)
            if not m:
                raise ApiError(404, "not_found", name + " is on neither list.")
            self.db.execute("DELETE FROM arp_maps WHERE map = ?", (name,))
            self._map_note("remove", name, {"sums": m["sums"].split(), "note": m["note"]}, None)
            return {}
        return self._tx(go)

    # -- accounts barred from the Republic or the Insurrection (h9web modules/presence/arpbars.js) --

    BARS = "SELECT x.*, a.username, b.username AS by_name FROM arp_bars x JOIN accounts a ON a.id = x.account_id LEFT JOIN accounts b ON b.id = x.by_id "

    def _bar(self, username, side):
        """(the account, the side's number, its row or None)"""
        if "arp_bars" not in self._names():
            raise ApiError(0, "no_bars", "This database has no faction bars yet (arp_bars): the site makes them when it starts with migration 31.")
        a = self.db.execute("SELECT id, username FROM accounts WHERE username_key = ?", ((username or "").strip().lower(),)).fetchone()
        if not a:
            raise ApiError(404, "not_found", "No such account.")
        if side not in SIDES:
            raise ApiError(400, "bad_side", "side: republic or insurrection.")
        n = SIDES.index(side) + 1
        return a, n, self.db.execute(self.BARS + "WHERE x.account_id = ? AND x.side = ?", (a["id"], n)).fetchone()

    @staticmethod
    def _bar_view(r):
        return {"username": r["username"], "side": SIDES[r["side"] - 1], "reason": r["reason"], "until": iso(r["until"]), "on": r["until"] is None or r["until"] > time.time(),
                "by": r["by_name"], "at": iso(r["at"])}

    def _bar_note(self, what, a, side, before, after):
        self.db.execute("INSERT INTO arp_log (account_id, character_id, server, action, detail, at) VALUES (?, NULL, NULL, 'admin_edit', ?, ?)",
                        (a["id"], compact({"by": self.actor, "what": "bar " + what, "username": a["username"], "side": side, "before": before, "after": after}), int(time.time())))
        self._audit("arp.bar." + what, a["id"], a["username"], compact({"side": side, "before": before, "after": after}))

    def bars(self):
        if "arp_bars" not in self._names():
            return []
        return [self._bar_view(r) for r in self.db.execute(self.BARS + "ORDER BY a.username_key, x.side").fetchall()]

    def set_bar(self, username, side, reason, until):
        reason = " ".join((reason or "").split())
        if not reason or len(reason.encode("utf-8")) > MAX_REASON:
            raise ApiError(400, "bad_reason", "A bar needs a reason of at most %d characters. The player is told it." % MAX_REASON)

        def go():
            a, n, r = self._bar(username, side)
            before = {"reason": r["reason"], "until": iso(r["until"])} if r else None
            after = {"reason": reason, "until": iso(until)}
            if before != after:
                if until is not None and until <= time.time():
                    raise ApiError(400, "bad_until", "until: that time is over.")
                self.db.execute("""INSERT INTO arp_bars (account_id, side, reason, until, by_id, at) VALUES (?, ?, ?, ?, NULL, ?)
                    ON CONFLICT (account_id, side) DO UPDATE SET reason = excluded.reason, until = excluded.until, by_id = excluded.by_id, at = excluded.at""",
                                (a["id"], n, reason, until, int(time.time())))
                self._bar_note("change" if r else "add", a, side, before, after)
            return {"changed": before != after, "added": not r, "entry": self._bar_view(self._bar(username, side)[2])}
        return self._tx(go)

    def remove_bar(self, username, side):
        def go():
            a, n, r = self._bar(username, side)
            if not r:
                raise ApiError(404, "not_found", a["username"] + " isn't barred from that side.")
            self.db.execute("DELETE FROM arp_bars WHERE account_id = ? AND side = ?", (a["id"], n))
            self._bar_note("remove", a, side, {"reason": r["reason"], "until": iso(r["until"])}, None)
            return {}
        return self._tx(go)

    # -- the central settings file (read live by the service) --

    def settings_file(self):
        return os.path.join(os.path.dirname(self.path), "modules", "presence", "arp-settings.json")

    def arp_settings(self):
        p = self.settings_file()
        base = dict(ARP_DEFAULTS)
        file, rejected = {}, None
        if os.path.isfile(p):
            try:
                with open(p, "r", encoding="utf-8") as f:
                    file, _ = check_arp_settings(json.load(f), base)
            except (ValueError, OSError) as e:
                rejected = {"why": str(e)}
        return {"file": p, "fileSettings": file, "base": base, "settings": dict(base, **file), "rejected": rejected, "ranges": ARP_RANGES,
                "note": "Fallback: the defaults. A moduleSettings.presence.arp in the service's config.json is not read here; "
                        "while the file is not valid the service keeps the last good settings it had."}

    def set_arp_settings(self, file_settings):
        try:
            file, _ = check_arp_settings(file_settings, ARP_DEFAULTS)
        except ValueError as e:
            raise ApiError(400, "bad_settings", str(e) + ".")
        p = self.settings_file()
        os.makedirs(os.path.dirname(p), exist_ok=True)
        if os.path.isfile(p):
            folder = os.path.join(os.path.dirname(self.path), "backups")
            os.makedirs(folder, exist_ok=True)
            shutil.copy2(p, os.path.join(folder, "arp-settings-" + stamp() + ".json"))
        body = {"note": "h9web central ARP settings (modules/presence/arpsettings.js): read live, no restart. Any key left out "
                        "comes from moduleSettings.presence.arp, then the defaults. Written by central_debug."}
        body.update(file)
        tmp = p + ".%d.tmp" % os.getpid()
        with open(tmp, "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(body, indent=2) + "\n")
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp, p)
        if os.name != "nt":
            os.chmod(p, 0o600)
        return self.arp_settings()

    # -- the h9web log, for a bundle --

    def log_files(self):
        """The newest h9web log files near the database: the one chosen by hand, else a logs folder up to three levels
        above the data folder (the Windows VPS: C:\\havoc9\\logs, WinSW's *h9web*.log)."""
        if self.log_file:
            return [self.log_file]
        found = []
        d = os.path.dirname(self.path)
        for _ in range(4):
            for cand in (d, os.path.join(d, "logs")):
                try:
                    for n in os.listdir(cand):
                        p = os.path.join(cand, n)
                        if n.lower().endswith(".log") and "h9web" in n.lower() and "backup" not in n.lower() and os.path.isfile(p):
                            found.append(p)
                except OSError:
                    pass
            d = os.path.dirname(d)
        found = sorted(set(found), key=lambda p: os.path.getmtime(p), reverse=True)
        return found[:2]

    def log_tail(self, lines=300):
        out = []
        files = self.log_files()
        for p in files:
            try:
                with open(p, "r", encoding="utf-8", errors="replace") as f:
                    tail = f.readlines()[-lines:]
                out.append("==== %s (last %d lines)\n%s" % (p, len(tail), "".join(tail)))
            except OSError as e:
                out.append("==== %s: could not read it: %s\n" % (p, e))
        if not files and shutil.which("journalctl"):
            try:
                r = subprocess.run(["journalctl", "-u", "h9web", "-n", str(lines), "--no-pager"], capture_output=True, text=True, timeout=15)
                out.append("==== journalctl -u h9web -n %d\n%s%s" % (lines, r.stdout, r.stderr))
            except (OSError, subprocess.SubprocessError) as e:
                out.append("==== journalctl failed: %s\n" % e)
        if not out:
            out.append("No h9web log file was found near %s. h9web logs to its console (a local site's window), to "
                       "journalctl -u h9web (Linux) or to C:\\havoc9\\logs (the Windows VPS). File > h9web log file... "
                       "names one by hand.\n" % self.path)
        return "\n".join(out)


# ---- REMOTE ------------------------------------------------------------------------------------------------------


def tls_context():
    """The usual certificate checks, with the roots of Windows that have not expired: an expired copy of a root that is
    still in its store makes OpenSSL refuse a site whose certificate is good."""
    if not hasattr(ssl, "enum_certificates"):
        return ssl.create_default_context()
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    now = time.time()
    for der, encoding, trust in ssl.enum_certificates("ROOT"):
        if encoding != "x509_asn" or not (trust is True or ssl.Purpose.SERVER_AUTH.oid in trust):
            continue
        one = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        try:
            one.load_verify_locations(cadata=der)
            if all(ssl.cert_time_to_seconds(c["notAfter"]) > now for c in one.get_ca_certs()):
                ctx.load_verify_locations(cadata=der)
        except (ssl.SSLError, ValueError):
            continue
    return ctx


class RemoteBackend:
    kind = "remote"

    def __init__(self, base):
        base = (base or "").strip().rstrip("/")
        if not re.match(r"^https?://", base, re.I):
            base = "https://" + base
        u = urllib.parse.urlsplit(base)
        if u.scheme.lower() == "http" and u.hostname not in ("127.0.0.1", "localhost", "::1"):
            raise ApiError(0, "insecure", "Plain http is only for a test site on this machine (127.0.0.1): use https://.")
        self.base = base
        self.origin = u.scheme.lower() + "://" + u.netloc.lower()
        self.cookie = None  # in memory only
        self.user = None
        self.tls = tls_context() if u.scheme.lower() == "https" else None

    def describe(self):
        return "REMOTE %s as %s" % (self.base, self.user or "?")

    def _req(self, method, path, body=None, ok_statuses=(200, 201)):
        headers = {"Accept": "application/json", "Origin": self.origin, "User-Agent": "central_debug/" + VERSION}
        data = None
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json"
        if self.cookie:
            headers["Cookie"] = self.cookie
        req = urllib.request.Request(self.base + path, data=data, headers=headers, method=method)
        try:
            with urllib.request.urlopen(req, timeout=20, context=self.tls) as resp:
                self._take_cookie(resp.headers)
                text = resp.read().decode("utf-8", "replace")
                status = resp.status
        except urllib.error.HTTPError as e:
            text = e.read().decode("utf-8", "replace")
            try:
                j = json.loads(text)
            except ValueError:
                j = {}
            raise ApiError(e.code, j.get("error", "http_%d" % e.code), j.get("message", text[:200] or e.reason), j)
        except urllib.error.URLError as e:
            raise ApiError(0, "network", "Could not reach %s: %s" % (self.base, e.reason))
        except OSError as e:
            raise ApiError(0, "network", "Could not reach %s: %s" % (self.base, e))
        try:
            j = json.loads(text) if text else {}
        except ValueError:
            raise ApiError(status, "not_json", "The answer was not JSON: is %s an h9web site?" % self.base)
        return j

    def _take_cookie(self, headers):
        for h in headers.get_all("Set-Cookie") or []:
            pair = h.split(";", 1)[0].strip()
            name, _, value = pair.partition("=")
            if "h9_session" in name:
                self.cookie = pair if value else None

    def login(self, username, password):
        self._req("POST", "/api/login", {"username": username, "password": password})
        if not self.cookie:
            raise ApiError(0, "no_cookie", "Signed in, but no session cookie came back.")
        me = self._req("GET", "/api/me")
        user = me.get("user") or {}
        self.user = user.get("username") or username
        if user.get("role") != "admin":
            self.close()
            raise ApiError(403, "not_admin", "%s is not an H9 site admin: the central ARP admin routes need one." % self.user)

    def close(self):
        if self.cookie:
            try:
                self._req("POST", "/api/logout", {})
            except ApiError:
                pass
        self.cookie = None

    def prepare_write(self, ask):
        return "remote"

    def search(self, text):
        return self._req("GET", "/api/presence/arp/admin/characters?q=" + urllib.parse.quote(text or ""))["characters"]

    def character(self, cid):
        j = self._req("GET", "/api/presence/arp/admin/characters/%d" % cid)
        return {"character": j["character"], "log": j.get("log", [])}

    def log(self, account=None, action=None, character=None, since=None, until=None, limit=200):
        q = {"limit": str(limit)}
        for k, v in (("account", account), ("action", action), ("character", character), ("since", since), ("until", until)):
            if v not in (None, ""):
                q[k] = str(v)
        return self._req("GET", "/api/presence/arp/log?" + urllib.parse.urlencode(q))["log"]

    def admins(self):
        return self._req("GET", "/api/presence/arp/admins")["admins"]

    def servers(self):
        j = self._req("GET", "/api/presence/arp/servers")
        return {"caps": j.get("caps", {}), "servers": j.get("servers", [])}

    def edit_character(self, cid, rev, money=None, bank=None, data=None, name=None):
        body = {"rev": rev}
        if money is not None:
            body["money"] = money
        if bank is not None:
            body["bank"] = bank
        if data is not None:
            body["data"] = data
        if name is not None:
            body["name"] = name
        return self._req("PUT", "/api/presence/arp/admin/characters/%d" % cid, body)

    def set_item(self, container_id, rev, item, num):
        return self._req("PUT", "/api/presence/arp/admin/containers/%d/items" % container_id, {"rev": rev, "item": item, "num": num})

    def release(self, cid):
        return self._req("POST", "/api/presence/arp/admin/characters/%d/release" % cid, {})

    def delete(self, cid, name):
        return self._req("DELETE", "/api/presence/arp/admin/characters/%d" % cid, {"name": name})

    def _arp(self, method, path, body=None):
        return self._req(method, "/api/presence/arp/admin/" + path, body)

    def factions(self, text):
        return self._arp("GET", "factions?q=" + urllib.parse.quote(text or ""))["factions"]

    def faction(self, fid):
        return self._arp("GET", "factions/%d" % fid)["faction"]

    def new_faction(self, name, leader):
        return self._arp("POST", "factions", {"name": name, "leader": leader})

    def rename_faction(self, fid, name):
        return self._arp("POST", "factions/%d/rename" % fid, {"name": name})

    def edit_faction(self, fid, rev, change):
        return self._arp("PUT", "factions/%d" % fid, dict(change, rev=rev))

    def relations(self):
        return self._arp("GET", "relations")["relations"]

    def relate(self, side, fid, act, was):
        return self._arp("POST", "relations", {"side": side, "with": fid, "act": act, "was": was})

    def end_faction(self, fid, name):
        return self._arp("POST", "factions/%d/end" % fid, {"name": name})

    def set_member(self, fid, character, rank):
        return self._arp("PUT", "factions/%d/members/%d" % (fid, character), {"rank": rank})

    def remove_member(self, fid, character):
        return self._arp("DELETE", "factions/%d/members/%d" % (fid, character), {})

    def ships(self, text):
        return self._arp("GET", "ships?q=" + urllib.parse.quote(text or ""))["ships"]

    def ship(self, number):
        return self._arp("GET", "ships/%d" % number)["ship"]

    def new_ship(self, ship):
        return self._arp("POST", "ships", ship)

    def edit_ship(self, number, rev, change):
        return self._arp("PUT", "ships/%d" % number, dict(change, rev=rev))

    def call_ship(self, number):
        return self._arp("POST", "ships/%d/call" % number, {})

    def release_ship(self, number):
        return self._arp("POST", "ships/%d/release" % number, {})

    def new_deed(self, number):
        return self._arp("POST", "ships/%d/deed" % number, {})

    def end_ship(self, number, name):
        return self._arp("POST", "ships/%d/end" % number, {"name": name})

    # faults, the tables, a character as it was (h9web modules/presence/arpcheck.js)

    def check(self):
        return self._arp("GET", "check")

    def fix(self, kind, key):
        return self._arp("POST", "check/fix", {"kind": kind, "key": key})

    def gains(self, hours):
        return self._arp("GET", "gains?hours=%d" % hours)

    def past(self, cid, log):
        return self._arp("GET", "characters/%d/past?log=%d" % (cid, log))

    def go_back(self, cid, log, rev):
        return self._arp("POST", "characters/%d/past" % cid, {"log": log, "rev": rev})

    def bring_back(self, log):
        return self._arp("POST", "log/%d/back" % log, {})

    def owe(self, member, amount, why):
        return self._arp("POST", "owed", {"member": member, "amount": amount, "why": why})

    def clear_hour(self, server):
        return self._arp("DELETE", "flow/" + urllib.parse.quote(server, safe=""), {})

    def tables(self):
        return self._arp("GET", "tables")["tables"]

    def table(self, name, column, value, offset):
        return self._arp("GET", "tables/%s?%s" % (name, urllib.parse.urlencode({"column": column, "value": value, "offset": offset})))

    def remove_row(self, name, row):
        return self._arp("DELETE", "tables/%s/%d" % (name, row), {})

    def graves(self, text):
        return self._req("GET", "/api/presence/arp/admin/graves?q=" + urllib.parse.quote(text or ""))["graves"]

    def restore(self, grave):
        return self._req("POST", "/api/presence/arp/admin/graves/%d/restore" % grave, {})

    def set_admin(self, username, flags):
        return self._req("PUT", "/api/presence/arp/admins/" + urllib.parse.quote(username.strip(), safe=""), {"flags": flags})

    def remove_admin(self, username):
        return self._req("DELETE", "/api/presence/arp/admins/" + urllib.parse.quote(username.strip(), safe=""))

    def set_server(self, server, blocked, reason):
        body = {"blocked": bool(blocked)}
        if reason:
            body["reason"] = reason
        return self._req("PUT", "/api/presence/arp/servers/" + urllib.parse.quote(server.strip(), safe=""), body)

    def maps(self):
        return self._req("GET", "/api/presence/arp/maps")

    def set_map(self, name, sums=None, note=None):
        body = {}
        if sums is not None:
            body["sums"] = sums
        if note is not None:
            body["note"] = note
        return self._req("PUT", "/api/presence/arp/maps/" + map_name(name), body)

    def remove_map(self, name):
        name = map_name(name)
        return self._req("DELETE", "/api/presence/arp/maps/" + name, {"map": name})

    def bars(self):
        return self._req("GET", "/api/presence/arp/bars")["bars"]

    def set_bar(self, username, side, reason, until):
        return self._req("PUT", "/api/presence/arp/bars/%s/%s" % (urllib.parse.quote(username.strip(), safe=""), side), {"reason": reason, "until": iso(until)})

    def remove_bar(self, username, side):
        return self._req("DELETE", "/api/presence/arp/bars/%s/%s" % (urllib.parse.quote(username.strip(), safe=""), side), {"username": username.strip()})

    def arp_settings(self):
        return self._req("GET", "/api/presence/arp/settings")

    def set_arp_settings(self, file_settings):
        return self._req("PUT", "/api/presence/arp/settings", {"settings": file_settings})

    def log_tail(self, lines=300):
        return "REMOTE connection: the h9web log is on the server (journalctl -u h9web, or C:\\havoc9\\logs on the Windows VPS); it is not in this bundle.\n"


# ---- the debug bundle and the agent ------------------------------------------------------------------------------


def lease_text(lease):
    if not lease:
        return "No server holds this character."
    if lease["live"]:
        return "HELD by %s (%s): %d s left on the lease." % (lease.get("name") or lease["server"], lease["server"], lease["seconds"])
    return "Lease ran out %d s ago (%s, %s): no server holds him." % (-lease["seconds"], lease.get("name") or lease["server"], lease["server"])


def character_text(ch):
    lines = ["%s  (account %s, slot %s, character id %s)" % (ch["name"], ch.get("account"), ch["slot"], ch["id"]),
             "rev %s   money %s   bank %s   updated %s   created %s" % (ch["rev"], ch["money"], ch["bank"], ch.get("updated"), ch.get("created")),
             "lease: " + lease_text(ch.get("lease")),
             "last server: %s" % ((ch["last"]["name"] + " (" + ch["last"]["server"] + ")") if ch.get("last") else "none")]
    if ch.get("dataBad"):
        lines.append("data IS NOT VALID JSON (stored text below)")
    lines.append("data:")
    lines.append(json.dumps(ch.get("data"), indent=2) if not ch.get("dataBad") else str(ch.get("data")))
    for k in ch.get("containers", []):
        lines.append("container %s  %s %s  rev %s  (%d kinds)" % (k["id"], k["kind"], k.get("label") or "", k["rev"], len(k["items"])))
        for name, num in sorted(k["items"].items()):
            lines.append("    %-48s %d" % (name, num))
    return "\n".join(lines) + "\n"


def log_lines(rows):
    out = []
    for r in rows:
        d = r.get("detail")
        out.append("%s  #%s  %-10s  account=%s  character=%s  server=%s  %s" % (
            r.get("at"), r.get("id"), r.get("action"), r.get("username"), r.get("character_id"), r.get("server"),
            json.dumps(d, separators=(",", ":")) if d is not None else ""))
    return "\n".join(out) + "\n"


AGENT_PROMPT = ("Read README.txt in this folder first: it is a debug bundle from central_debug, the tool for HAVOC 9's "
                "central ARP database in h9web. Help me find out what went wrong with the records it holds and what to do about it. "
                "Read the h9web code it names when it helps. Do not change any database, file or server: tell me what you find "
                "and what you would change, and I will decide.")


def write_bundle(backend, ch_id, note):
    """Write the bundle; answers its folder. Every part that fails to load says so in its file instead."""
    folder = os.path.join(bundles_dir(), "bundle-" + stamp() + ("-character%d" % ch_id if ch_id else ""))
    os.makedirs(folder, exist_ok=True)

    def put(name, text):
        with open(os.path.join(folder, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)

    def attempt(fn):
        try:
            return fn(), None
        except (ApiError, sqlite3.Error, OSError, ValueError) as e:
            return None, str(e)

    files = []
    if ch_id:
        got, err = attempt(lambda: backend.character(ch_id))
        if got:
            put("character.json", json.dumps(got, indent=2))
            put("character.txt", character_text(got["character"]) + "\nthe character's recent arp_log:\n" + log_lines(got["log"]))
        else:
            put("character.txt", "Could not read character %d: %s\n" % (ch_id, err))
        files += ["character.json  the character as the admin routes show it, and its last 100 arp_log rows",
                  "character.txt   the same, readable, with the lease state"]
    rows, err = attempt(lambda: backend.log(limit=300))
    put("log.json", json.dumps(rows if rows is not None else {"error": err}, indent=2))
    put("log.txt", log_lines(rows) if rows is not None else "Could not read the log: %s\n" % err)
    files += ["log.json, log.txt  the newest 300 rows of arp_log (every save, move, claim, release, admin_edit)"]
    srv, err = attempt(backend.servers)
    put("servers.json", json.dumps(srv if srv is not None else {"error": err}, indent=2))
    adm, err = attempt(backend.admins)
    put("admins.json", json.dumps(adm if adm is not None else {"error": err}, indent=2))
    st, err = attempt(backend.arp_settings)
    put("settings.json", json.dumps(st if st is not None else {"error": err}, indent=2))
    files += ["settings.json   the central settings in force (slots, lease times, caps) and what arp-settings.json sets"]
    files += ["servers.json    each server's last hour of created money and items, and which are blocked",
              "admins.json     the central admins and their flags"]
    tail, err = attempt(backend.log_tail)
    put("h9web-log-tail.txt", tail if tail is not None else "Could not read the h9web log: %s\n" % err)
    files += ["h9web-log-tail.txt  the end of the h9web service's log (local file only)"]
    code = os.path.normpath(os.path.join(HERE, "..", "..", "h9web", "modules", "presence", "arp.js"))
    readme = [
        "CENTRAL_DEBUG BUNDLE",
        "====================",
        "Made %s by central_debug %s on %s, connected as: %s" % (iso(int(time.time())), VERSION, os.environ.get("COMPUTERNAME", "this machine"), backend.describe()),
        "Nothing in this folder was sent anywhere by central_debug. It holds no password and no session cookie.",
        "",
        "WHAT THE ADMIN SAYS IS WRONG",
        "----------------------------",
        note.strip() if note and note.strip() else "(nothing typed: look at the records for anything that does not add up)",
        "",
        "FILES",
        "-----",
    ] + ["  " + f for f in files] + [
        "",
        "HOW THE CENTRAL ARP DATABASE WORKS (h9web modules/presence/arp.js; its header comment is the whole design)",
        "-------------------------------------------------------------------------------------------------------",
        "  * One store for every HAVOC 9 roleplay server. Tables: arp_characters (money, bank, data JSON, rev, lease_server,",
        "    lease_until, last_server), arp_containers (inventory, bank, stash, hold, crate; each with its own rev), arp_items",
        "    (container, item, num), arp_admins, arp_log, arp_servers (blocks), arp_flow (money and items each server's saves",
        "    created, for the hourly caps).",
        "  * The lease: one server holds a character at a time (claim, renew every renewSeconds, release; it runs out after",
        "    leaseSeconds, 180 by default, without renewals). Another server's claim gets 409 elsewhere while it is live.",
        "  * The rev: a save names the rev it read; another rev is 409 conflict and writes nothing. An admin edit bumps the",
        "    rev, so the holding server's next save is refused rather than writing its old copy over the edit.",
        "  * arp_log actions: create, delete, claim, save (money before/after, items changed), release, move, admin_edit",
        "    (by, what, before, after). Money is checked as whole numbers from 0 to 1e12; items as 1 to 48 printable ASCII",
        "    characters, counts 1 to 1000000, at most 256 kinds a container; data at most 16384 bytes.",
        "  * The game side is the AMX Mod X plugin ARP_H9Central (H9ApolloRP\\base\\addons\\amxmodx\\scripting\\ARP_H9Central.sma).",
        "",
        "THE CODE",
        "--------",
        "  " + (code if os.path.isfile(code) else "h9web\\modules\\presence\\arp.js in the TSM checkout (not found beside this tool)"),
        "  tests: h9web\\test\\arp.test.js; the guide: docs\\ARP_CENTRAL.txt",
        "",
        "The prompt the agent was started with is in PROMPT.txt; run-agent.cmd (Windows) or run-agent.sh starts it again.",
    ]
    put("README.txt", "\n".join(readme) + "\n")
    put("PROMPT.txt", AGENT_PROMPT + "\n")
    safe = re.sub(r"[^A-Za-z0-9 .,:;()/_'-]", " ", AGENT_PROMPT)
    with open(os.path.join(folder, "run-agent.cmd"), "w", encoding="ascii", newline="\r\n") as f:
        f.write('@echo off\nREM run-agent.cmd -- the Claude Code CLI on this central_debug bundle.\ncd /d "%~dp0"\nclaude "' + safe + '"\n')
    with open(os.path.join(folder, "run-agent.sh"), "w", encoding="ascii", newline="\n") as f:
        f.write("#!/bin/sh\n# run-agent.sh -- the Claude Code CLI on this central_debug bundle.\ncd \"$(dirname \"$0\")\"\nexec claude \"" + safe + "\"\n")
    return folder


def open_folder(folder):
    try:
        if os.name == "nt":
            os.startfile(folder)  # noqa: the folder only
        elif sys.platform == "darwin":
            subprocess.Popen(["open", folder])
        else:
            subprocess.Popen(["xdg-open", folder])
    except OSError:
        pass


def start_agent(folder):
    """Open a new console in the bundle running claude. Answers None when started, else why not."""
    if not shutil.which("claude"):
        return "The Claude Code CLI (claude) is not on PATH. The bundle is written; the folder is opened instead."
    if os.name == "nt":
        subprocess.Popen(["cmd.exe", "/k", "run-agent.cmd"], cwd=folder, creationflags=subprocess.CREATE_NEW_CONSOLE)
        return None
    for term in (["x-terminal-emulator", "-e"], ["gnome-terminal", "--"], ["xterm", "-e"]):
        if shutil.which(term[0]):
            subprocess.Popen(term + ["sh", os.path.join(folder, "run-agent.sh")], cwd=folder)
            return None
    return "No terminal program was found to start claude in. Run run-agent.sh in the bundle folder."


# ---- the window --------------------------------------------------------------------------------------------------

BG = "#15071B"
SURFACE = "#1E0E26"
RAISED = "#2B1636"
LINE = "#3A2048"
TEXT = "#F2E8F7"
MUTED = "#9A86A8"
ACCENT = "#FF5314"
ACCENT2 = "#C96BFF"
GOOD = "#5CFFA8"
WARN = "#FFC857"
BAD = "#FF5C7A"
MONO = ("Consolas", 10)
UI = ("Segoe UI", 10)
UI_BOLD = ("Segoe UI Semibold", 10)
TITLE = ("Segoe UI Semibold", 14)
CHECK = {"bg": BG, "fg": TEXT, "selectcolor": SURFACE, "activebackground": BG, "activeforeground": TEXT, "font": UI, "bd": 0, "highlightthickness": 0}


def apply_theme(root):
    style = ttk.Style(root)
    style.theme_use("clam")  # the native Windows theme ignores most colours
    root.configure(bg=BG)
    style.configure(".", background=BG, foreground=TEXT, fieldbackground=SURFACE, bordercolor=LINE,
                    lightcolor=LINE, darkcolor=LINE, font=UI)
    style.configure("TLabel", background=BG, foreground=TEXT)
    style.configure("Muted.TLabel", foreground=MUTED)
    style.configure("Title.TLabel", font=TITLE)
    style.configure("Head.TLabel", foreground=ACCENT, font=UI_BOLD)
    style.configure("Good.TLabel", foreground=GOOD)
    style.configure("Bad.TLabel", foreground=BAD, font=UI_BOLD)
    style.configure("TButton", background=RAISED, foreground=TEXT, padding=(10, 4), focuscolor=ACCENT2)
    style.map("TButton", background=[("active", LINE), ("disabled", SURFACE)], foreground=[("disabled", MUTED)])
    style.configure("Accent.TButton", background=ACCENT, foreground="#1A0E03", font=UI_BOLD)
    style.map("Accent.TButton", background=[("active", "#FF7A3C"), ("disabled", "#A8380E")])
    style.configure("Danger.TButton", background="#5A1022", foreground=TEXT)
    style.map("Danger.TButton", background=[("active", "#7A1830")])
    style.configure("TEntry", fieldbackground=SURFACE, foreground=TEXT, insertcolor=ACCENT, padding=3)
    style.configure("TCombobox", fieldbackground=SURFACE, background=RAISED, foreground=TEXT, arrowcolor=ACCENT)
    style.map("TCombobox", fieldbackground=[("readonly", SURFACE)], foreground=[("readonly", TEXT)])
    root.option_add("*TCombobox*Listbox.background", SURFACE)
    root.option_add("*TCombobox*Listbox.foreground", TEXT)
    root.option_add("*TCombobox*Listbox.selectBackground", ACCENT)
    style.configure("TRadiobutton", background=BG, foreground=TEXT)
    style.map("TRadiobutton", background=[("active", BG)], indicatorcolor=[("selected", ACCENT)])
    style.configure("Treeview", background=SURFACE, fieldbackground=SURFACE, foreground=TEXT, rowheight=22, font=UI)
    style.map("Treeview", background=[("selected", ACCENT2)], foreground=[("selected", "#15071B")])
    style.configure("Treeview.Heading", background=RAISED, foreground=MUTED, font=UI_BOLD, relief="flat")
    style.map("Treeview.Heading", background=[("active", LINE)])
    style.configure("TLabelframe", background=BG, bordercolor=LINE)
    style.configure("TLabelframe.Label", background=BG, foreground=ACCENT, font=UI_BOLD)


def text_widget(parent, height, mono=True):
    return tk.Text(parent, height=height, bg=SURFACE, fg=TEXT, insertbackground=ACCENT, font=MONO if mono else UI,
                   bd=0, highlightthickness=1, highlightbackground=LINE, highlightcolor=ACCENT2, wrap="none", undo=True)


def tree(parent, columns, widths, height, show="headings"):
    frame = ttk.Frame(parent)
    t = ttk.Treeview(frame, columns=[c for c, _ in columns], show=show, height=height, selectmode="browse")
    for (c, title), w in zip(columns, widths):
        t.heading(c, text=title, anchor="w")
        t.column(c, width=w, anchor="w", stretch=True)
    sb = ttk.Scrollbar(frame, orient="vertical", command=t.yview)
    t.configure(yscrollcommand=sb.set)
    sb.pack(side="right", fill="y")  # first: it keeps its width when the list gets less room
    t.pack(side="left", fill="both", expand=True)
    t.tag_configure("live", foreground=BAD)
    t.tag_configure("pending", foreground=ACCENT)
    t.tag_configure("warn", foreground=WARN)
    t.tag_configure("muted", foreground=MUTED)
    return frame, t


def show_text(parent, title, text):
    w = tk.Toplevel(parent)
    w.title(title)
    w.configure(bg=BG)
    w.geometry("760x520")
    t = text_widget(w, 20)
    t.insert("1.0", text)
    t.configure(state="disabled", wrap="word")
    t.pack(fill="both", expand=True, padx=8, pady=8)
    ttk.Button(w, text="Close", command=w.destroy).pack(pady=(0, 8))


def choose(parent, title, text, buttons):
    """A question with named buttons; answers the button pressed, or None when the window is closed."""
    w = tk.Toplevel(parent)
    w.title(title)
    w.configure(bg=BG)
    w.transient(parent)
    w.resizable(False, False)
    ttk.Label(w, text=text, wraplength=520, justify="left").pack(padx=16, pady=14)
    out = {"v": None}
    row = ttk.Frame(w)
    row.pack(padx=16, pady=(0, 14), anchor="e")
    for i, b in enumerate(buttons):
        def pick(b=b):
            out["v"] = b
            w.destroy()
        ttk.Button(row, text=b, command=pick, style="Accent.TButton" if i == 0 else "TButton").pack(side="left", padx=4)
    w.grab_set()
    parent.wait_window(w)
    return out["v"]


class ConnectDialog:
    """LOCAL FILE or REMOTE. Answers a connected backend, or None."""

    def __init__(self, root, settings, args):
        self.root = root
        self.settings = settings
        self.result = None
        w = self.w = tk.Toplevel(root)
        w.title("central_debug: connect")
        w.configure(bg=BG)
        w.transient(root)
        w.resizable(False, False)
        self.mode = tk.StringVar(value="remote" if (args.remote or settings.get("mode") == "remote") and not args.local else "local")
        self.path = tk.StringVar(value=args.local or settings.get("path", ""))
        self.url = tk.StringVar(value=args.remote or settings.get("url", "https://havoc9.org"))
        self.user = tk.StringVar(value=args.user or settings.get("user", ""))
        self.password = tk.StringVar()
        pad = {"padx": 12, "pady": 4}
        ttk.Label(w, text="Central ARP database", style="Title.TLabel").grid(row=0, column=0, columnspan=3, sticky="w", padx=12, pady=(12, 6))
        ttk.Radiobutton(w, text="LOCAL FILE: an h9web database file (h9web.db) on this machine", variable=self.mode, value="local").grid(row=1, column=0, columnspan=3, sticky="w", **pad)
        ttk.Entry(w, textvariable=self.path, width=60).grid(row=2, column=0, columnspan=2, sticky="we", padx=(32, 4), pady=4)
        ttk.Button(w, text="Browse...", command=self.browse).grid(row=2, column=2, sticky="w", padx=(0, 12))
        ttk.Label(w, text="A copy goes into its backups folder before every write.", style="Muted.TLabel").grid(row=3, column=0, columnspan=3, sticky="w", padx=32)
        ttk.Radiobutton(w, text="REMOTE: a running h9web, signed in as an H9 site admin", variable=self.mode, value="remote").grid(row=4, column=0, columnspan=3, sticky="w", padx=12, pady=(14, 4))
        for i, (label, var, show) in enumerate((("Site", self.url, None), ("Username", self.user, None), ("Password", self.password, "*"))):
            ttk.Label(w, text=label).grid(row=5 + i, column=0, sticky="e", padx=(32, 4), pady=3)
            e = ttk.Entry(w, textvariable=var, width=44, show=show or "")
            e.grid(row=5 + i, column=1, columnspan=2, sticky="w", padx=(0, 12), pady=3)
            if label == "Password":
                e.bind("<Return>", lambda _e: self.connect())
                self.pw_entry = e
        ttk.Label(w, text="The password is sent once to sign in and never kept.", style="Muted.TLabel").grid(row=8, column=0, columnspan=3, sticky="w", padx=32)
        self.msg = ttk.Label(w, text="", style="Bad.TLabel", wraplength=520)
        self.msg.grid(row=9, column=0, columnspan=3, sticky="w", padx=12, pady=6)
        row = ttk.Frame(w)
        row.grid(row=10, column=0, columnspan=3, sticky="e", padx=12, pady=(0, 12))
        ttk.Button(row, text="Connect", style="Accent.TButton", command=self.connect).pack(side="left", padx=4)
        ttk.Button(row, text="Cancel", command=w.destroy).pack(side="left", padx=4)
        w.bind("<Escape>", lambda _e: w.destroy())
        w.grab_set()
        if self.mode.get() == "remote" and self.user.get():
            self.pw_entry.focus_set()

    def browse(self):
        p = filedialog.askopenfilename(parent=self.w, title="An h9web database", filetypes=[("SQLite database", "*.db"), ("All files", "*.*")])
        if p:
            self.path.set(os.path.normpath(p))
            self.mode.set("local")

    def connect(self):
        self.msg.configure(text="")
        self.w.configure(cursor="watch")
        self.w.update_idletasks()
        try:
            if self.mode.get() == "local":
                b = LocalBackend(self.path.get().strip())
                self.settings.update({"mode": "local", "path": b.path})
            else:
                b = RemoteBackend(self.url.get())
                if not self.user.get().strip() or not self.password.get():
                    raise ApiError(0, "missing", "Type the username and the password.")
                b.login(self.user.get().strip(), self.password.get())
                self.settings.update({"mode": "remote", "url": b.base, "user": self.user.get().strip()})
            self.password.set("")
            save_settings(self.settings)
            self.result = b
            self.w.destroy()
        except (ApiError, sqlite3.Error, OSError) as e:
            self.msg.configure(text=str(e))
        finally:
            if self.w.winfo_exists():
                self.w.configure(cursor="")


class CharactersView(ttk.Frame):
    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.ch = None          # the character as last read
        self.orig = {}          # the form as last read, to see what changed
        self.pending = {}       # (container id, item) -> count; 0 takes it out
        self.lease_deadline = None
        self.log_rows = {}

        left = ttk.Frame(self, width=340)
        left.pack(side="left", fill="y", padx=(10, 6), pady=10)
        left.pack_propagate(False)
        ttk.Label(left, text="Account or character name", style="Head.TLabel").pack(anchor="w")
        row = ttk.Frame(left)
        row.pack(fill="x", pady=4)
        self.q = tk.StringVar()
        e = ttk.Entry(row, textvariable=self.q)
        e.pack(side="left", fill="x", expand=True)
        e.bind("<Return>", lambda _e: self.search())
        ttk.Button(row, text="Search", command=self.search).pack(side="left", padx=(4, 0))
        ttk.Label(left, text="Empty: the 200 last changed. Red: a server holds him now.", style="Muted.TLabel", wraplength=320).pack(anchor="w")
        f, self.results = tree(left, [("account", "Account"), ("slot", "Slot"), ("name", "Character"), ("lease", "Held by")], [90, 34, 120, 80], 20)
        f.pack(fill="both", expand=True, pady=(4, 0))
        self.results.bind("<<TreeviewSelect>>", self.picked)

        right = self.right = ttk.Frame(self)
        right.pack(side="left", fill="both", expand=True, padx=(6, 10), pady=10)
        self.title = ttk.Label(right, text="Pick a character on the left.", style="Title.TLabel")
        self.title.pack(anchor="w")
        self.sub = ttk.Label(right, text="", style="Muted.TLabel")
        self.sub.pack(anchor="w")
        self.lease = ttk.Label(right, text="", style="Muted.TLabel", wraplength=900, justify="left")
        self.lease.pack(anchor="w", pady=(4, 6))

        money = ttk.Frame(right)
        money.pack(anchor="w", fill="x")
        self.money = tk.StringVar()
        self.bank = tk.StringVar()
        self.name = tk.StringVar()
        ttk.Label(money, text="Name").pack(side="left")
        ttk.Entry(money, textvariable=self.name, width=24).pack(side="left", padx=(4, 16))
        ttk.Label(money, text="Money").pack(side="left")
        ttk.Entry(money, textvariable=self.money, width=16).pack(side="left", padx=(4, 16))
        ttk.Label(money, text="Bank").pack(side="left")
        ttk.Entry(money, textvariable=self.bank, width=16).pack(side="left", padx=4)
        ttk.Label(money, text="whole numbers, 0 to %d" % LIMITS["moneyMax"], style="Muted.TLabel").pack(side="left", padx=10)

        drow = ttk.Frame(right)
        drow.pack(anchor="w", fill="x", pady=(8, 2))
        ttk.Label(drow, text="Data (a JSON object: job, hunger, access ...)", style="Head.TLabel").pack(side="left")
        self.data_ok = ttk.Label(drow, text="")
        self.data_ok.pack(side="left", padx=10)
        self.data = text_widget(right, 7)
        self.data.pack(fill="x")
        self.data.bind("<<Modified>>", self.data_changed)

        ttk.Label(right, text="Containers and items (changes wait for Save)", style="Head.TLabel").pack(anchor="w", pady=(8, 2))
        irow = ttk.Frame(right)
        irow.pack(fill="both", expand=True)
        f, self.items = tree(irow, [("count", "Count"), ("state", "")], [90, 120], 8, show="tree headings")
        self.items.heading("#0", text="Container / item", anchor="w")
        self.items.column("#0", width=300)
        f.pack(side="left", fill="both", expand=True)
        self.items.bind("<<TreeviewSelect>>", self.item_picked)
        ed = ttk.Frame(irow)
        ed.pack(side="left", fill="y", padx=(10, 0))
        self.item_name = tk.StringVar()
        self.item_num = tk.StringVar()
        ttk.Label(ed, text="Item").pack(anchor="w")
        ttk.Entry(ed, textvariable=self.item_name, width=28).pack(anchor="w")
        ttk.Label(ed, text="Count").pack(anchor="w", pady=(6, 0))
        ttk.Entry(ed, textvariable=self.item_num, width=12).pack(anchor="w")
        ttk.Button(ed, text="Set count", command=self.set_count).pack(anchor="w", fill="x", pady=(8, 2))
        ttk.Button(ed, text="Remove item", command=self.remove_item).pack(anchor="w", fill="x", pady=2)
        ttk.Button(ed, text="Undo item changes", command=self.undo_items).pack(anchor="w", fill="x", pady=2)
        ttk.Label(ed, text="Pick a container (or an item in it)\nfirst. Set count adds an item\nthat is not there.", style="Muted.TLabel").pack(anchor="w", pady=(6, 0))

        ttk.Label(right, text="This character's recent log (double-click a line for all of it)", style="Head.TLabel").pack(anchor="w", pady=(8, 2))
        f, self.log = tree(right, [("at", "When (UTC)"), ("action", "Action"), ("server", "Server"), ("detail", "Detail")], [150, 80, 140, 600], 6)
        f.pack(fill="both", expand=True)
        self.log.bind("<Double-1>", self.log_detail)

        bar = ttk.Frame(right)
        bar.pack(fill="x", pady=(10, 0))
        self.btn_save = ttk.Button(bar, text="Save", style="Accent.TButton", command=self.save)
        self.btn_save.pack(side="left")
        ttk.Button(bar, text="Reload", command=self.reload).pack(side="left", padx=6)
        ttk.Button(bar, text="Force release", command=self.force_release).pack(side="left", padx=6)
        ttk.Button(bar, text="Pay...", command=self.pay).pack(side="left", padx=6)
        ttk.Button(bar, text="As it was before the picked log line...", command=self.go_back).pack(side="left", padx=6)
        ttk.Button(bar, text="Delete...", style="Danger.TButton", command=self.delete).pack(side="left", padx=6)
        ttk.Button(bar, text="Ask an agent", command=lambda: self.app.ask_agent(self.ch["id"] if self.ch else None)).pack(side="right")
        self.tick()

    # -- money that is paid, and the way back --

    def pay(self):
        if not self.ch:
            return self.app.status("Pick a character first.")
        amount = simpledialog.askinteger("Pay", "How much for %s? It comes into the bank account when the character is loaded next. A game that runs now is not disturbed." % self.ch["name"],
                                         parent=self, minvalue=1, maxvalue=LIMITS["moneyMax"])
        why = simpledialog.askstring("Pay", "What for? (It is in the log.)", parent=self) if amount else None
        if not why or not why.strip():
            return
        try:
            self.app.backend.owe("c%d" % self.ch["id"], amount, why.strip())
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Pay", e)
        self.app.status("%d are owed to %s." % (amount, self.ch["name"]))

    def go_back(self):
        sel = self.log.selection()
        row = self.log_rows.get(sel[0]) if self.ch and sel else None
        if not row:
            return self.app.status("Pick a line of this character's log first: the character gets what it had before that line.")
        if self.dirty():
            return self.app.status("Save or drop the changes first.")
        try:
            got = self.app.backend.past(self.ch["id"], row["id"])
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("As it was", e)
        then, now = got["then"], got["now"]
        lines = ["%s, before the line \"%s\" of %s:" % (self.ch["name"], row["action"], then["at"]), "",
                 "Money: %s -> %s" % (now["money"], then["money"]), "Bank: %s -> %s" % (now["bank"], then["bank"])]
        for k in then["containers"]:
            if k["diff"]:
                lines.append("%s: %s" % (k["kind"].capitalize(), ", ".join("%+d %s" % (n, item) for item, n in sorted(k["diff"].items()))))
        lines += ["", "%d lines of the log are taken back. Deeds, data, adventure and faction stay as they are." % then["rows"],
                  "What was given to somebody else since then stays there as well, and would exist twice."]
        if then["others"]:
            lines.append("Not taken back: " + ", ".join("%d x %s" % (n, a) for a, n in sorted(then["others"].items())) + ".")
        if choose(self.app.root, "As it was", "\n".join(lines), ["Put it back", "Cancel"]) != "Put it back":
            return
        try:
            self.app.backend.go_back(self.ch["id"], row["id"], got["rev"])
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("As it was", e)
        self.load(self.ch["id"])
        self.app.status("Put back. That is a line of the log too, and can be undone the same way.")

    # -- search and load --

    def search(self):
        try:
            rows = self.app.backend.search(self.q.get())
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Search", e)
        self.results.delete(*self.results.get_children())
        for r in rows:
            lease = r.get("lease")
            held = (lease.get("name") or lease["server"]) if lease and lease["live"] else ""
            self.results.insert("", "end", iid=str(r["id"]), values=(r["account"], r["slot"], r["name"], held), tags=("live",) if held else ())
        self.app.status("%d character%s." % (len(rows), "" if len(rows) == 1 else "s"))

    def picked(self, _e=None):
        sel = self.results.selection()
        if not sel:
            return
        cid = int(sel[0])
        if self.ch and cid == self.ch["id"]:
            return
        if self.dirty() and not messagebox.askyesno("Unsaved changes", "%s has changes that are not saved. Drop them?" % self.ch["name"], parent=self):
            self.results.selection_set(str(self.ch["id"]))
            return
        self.load(cid)

    def load(self, cid):
        try:
            got = self.app.backend.character(cid)
        except (ApiError, sqlite3.Error) as e:
            if isinstance(e, ApiError) and e.status == 404:
                self.clear()
            return self.app.error("Read the character", e)
        self.show(got["character"], got["log"])

    def reload(self):
        if self.ch:
            if self.dirty() and not messagebox.askyesno("Reload", "Drop the changes that are not saved?", parent=self):
                return
            self.load(self.ch["id"])

    def clear(self):
        self.ch = None
        self.pending = {}
        self.title.configure(text="Pick a character on the left.")
        self.sub.configure(text="")
        self.lease.configure(text="", style="Muted.TLabel")
        self.lease_deadline = None
        self.name.set("")
        self.money.set("")
        self.bank.set("")
        self.set_data_text("")
        self.items.delete(*self.items.get_children())
        self.log.delete(*self.log.get_children())

    def show(self, ch, log):
        self.ch = ch
        self.pending = {}
        self.title.configure(text=ch["name"])
        self.sub.configure(text="account %s   slot %s   character id %s   rev %s   updated %s   last server %s" % (
            ch.get("account"), ch["slot"], ch["id"], ch["rev"], ch.get("updated"),
            (ch["last"]["name"] + " (" + ch["last"]["server"] + ")") if ch.get("last") else "none"))
        lease = ch.get("lease")
        self.lease_deadline = time.monotonic() + lease["seconds"] if lease else None
        self.show_lease()
        self.name.set(ch["name"])
        self.money.set(str(ch["money"]))
        self.bank.set(str(ch["bank"]))
        text = str(ch["data"]) if ch.get("dataBad") else json.dumps(ch["data"], indent=2)
        self.set_data_text(text)
        self.orig = {"name": ch["name"], "money": str(ch["money"]), "bank": str(ch["bank"]), "data": self.data_text()}
        self.fill_items()
        self.log.delete(*self.log.get_children())
        self.log_rows = {}
        for r in log:
            d = r.get("detail")
            iid = self.log.insert("", "end", values=(r.get("at"), r.get("action"), r.get("server") or "", json.dumps(d, separators=(",", ":")) if d is not None else ""),
                                  tags=("pending",) if r.get("action") == "admin_edit" else ())
            self.log_rows[iid] = r
        if str(ch["id"]) in self.results.get_children():
            lease_live = lease and lease["live"]
            self.results.item(str(ch["id"]), values=(ch.get("account"), ch["slot"], ch["name"], (lease.get("name") or lease["server"]) if lease_live else ""),
                              tags=("live",) if lease_live else ())
        self.app.status("Read %s (rev %s)." % (ch["name"], ch["rev"]))

    def show_lease(self):
        if not self.ch:
            return
        lease = self.ch.get("lease")
        if not lease:
            self.lease.configure(text="Not held by any server: an edit is picked up at his next claim.", style="Good.TLabel")
            return
        left = int(round(self.lease_deadline - time.monotonic()))
        who = "%s (%s)" % (lease.get("name") or lease["server"], lease["server"])
        if left >= 0:
            self.lease.configure(style="Bad.TLabel", text=(
                "HELD by %s: %d s left on the lease (it renews while he plays). That server's next save after an edit is "
                "refused, and it loads the character again as it is here: what he did since its last save is lost. "
                "Best while he is offline." % (who, left)))
        else:
            self.lease.configure(style="Muted.TLabel", text="The lease of %s ran out %d s ago: no server holds him." % (who, -left))

    def tick(self):
        if self.ch and self.ch.get("lease"):
            self.show_lease()
        self.after(1000, self.tick)

    # -- the form --

    def data_text(self):
        return self.data.get("1.0", "end-1c")

    def set_data_text(self, text):
        self.data.delete("1.0", "end")
        self.data.insert("1.0", text)
        self.data.edit_reset()
        self.data.edit_modified(True)

    def data_changed(self, _e=None):
        if not self.data.edit_modified():
            return
        self.data.edit_modified(False)
        if not self.ch:
            self.data_ok.configure(text="")
            return
        ok, why = self.check_data()
        self.data_ok.configure(text=why, style="Good.TLabel" if ok else "Bad.TLabel")

    def check_data(self):
        text = self.data_text()
        try:
            obj = json.loads(text)
        except ValueError as e:
            return False, "not JSON: %s" % e
        if not isinstance(obj, dict):
            return False, "not a JSON object ({ ... })"
        n = len(compact(obj).encode("utf-8"))
        if n > LIMITS["dataMax"]:
            return False, "%d bytes: at most %d" % (n, LIMITS["dataMax"])
        return True, "valid JSON object, %d bytes" % n

    def dirty(self):
        if not self.ch:
            return False
        return bool(self.pending) or self.name.get().strip() != self.orig["name"] or self.money.get().strip() != self.orig["money"] or self.bank.get().strip() != self.orig["bank"] or self.data_text() != self.orig["data"]

    def fill_items(self):
        open_ = {iid for iid in self.items.get_children() if self.items.item(iid, "open")}
        self.items.delete(*self.items.get_children())
        for k in self.ch["containers"]:
            kid = "k%d" % k["id"]
            items = dict(k["items"])
            changes = {item: n for (cid, item), n in self.pending.items() if cid == k["id"]}
            label = "%s %s  (container %d, rev %d)" % (k["kind"], k.get("label") or "", k["id"], k["rev"])
            self.items.insert("", "end", iid=kid, text=label, values=("%d kinds" % len(items), "%d changed" % len(changes) if changes else ""),
                              open=(kid in open_ or not open_), tags=("pending",) if changes else ())
            for name in sorted(set(items) | set(changes)):
                have = items.get(name, 0)
                want = changes.get(name, have)
                state = ""
                if name in changes:
                    state = "remove" if want == 0 else ("new" if not have else "was %d" % have)
                self.items.insert(kid, "end", iid="i%d|%s" % (k["id"], name), text=name, values=(want, state), tags=("pending",) if state else ())

    def item_target(self):
        sel = self.items.selection()
        if not sel:
            return None, None
        iid = sel[0]
        if iid.startswith("k"):
            return int(iid[1:]), None
        cid, _, name = iid[1:].partition("|")
        return int(cid), name

    def item_picked(self, _e=None):
        cid, name = self.item_target()
        if name is not None:
            self.item_name.set(name)
            self.item_num.set(self.items.set(self.items.selection()[0], "count"))

    def set_count(self):
        if not self.ch:
            return
        cid, _ = self.item_target()
        if cid is None:
            return messagebox.showinfo("Set count", "Pick a container (or an item in it) first.", parent=self)
        name = self.item_name.get()
        if not ITEM.match(name):
            return messagebox.showerror("Set count", "An item name is 1 to 48 printable ASCII characters.", parent=self)
        try:
            num = int(self.item_num.get().strip())
        except ValueError:
            return messagebox.showerror("Set count", "The count is a whole number (0 takes the item out).", parent=self)
        if num < 0 or num > LIMITS["itemMax"]:
            return messagebox.showerror("Set count", "A count is 0 to %d." % LIMITS["itemMax"], parent=self)
        self.stage(cid, name, num)

    def remove_item(self):
        cid, name = self.item_target()
        if name is None:
            return messagebox.showinfo("Remove item", "Pick an item first.", parent=self)
        self.stage(cid, name, 0)

    def stage(self, cid, name, num):
        k = next(k for k in self.ch["containers"] if k["id"] == cid)
        if k["items"].get(name, 0) == num:
            self.pending.pop((cid, name), None)
        else:
            self.pending[(cid, name)] = num
        self.fill_items()
        iid = "i%d|%s" % (cid, name)
        if self.items.exists(iid):
            self.items.selection_set(iid)
            self.items.see(iid)
        self.app.status("%d item change%s waiting for Save." % (len(self.pending), "" if len(self.pending) == 1 else "s"))

    def undo_items(self):
        self.pending = {}
        if self.ch:
            self.fill_items()

    def log_detail(self, _e=None):
        sel = self.log.selection()
        if sel and sel[0] in self.log_rows:
            show_text(self, "arp_log #%s" % self.log_rows[sel[0]].get("id"), json.dumps(self.log_rows[sel[0]], indent=2))

    # -- the actions --

    def live(self):
        lease = self.ch.get("lease") if self.ch else None
        return bool(lease and self.lease_deadline and self.lease_deadline - time.monotonic() >= 0)

    def save(self):
        ch = self.ch
        if not ch:
            return
        fields = {}
        if self.name.get().strip() != self.orig["name"]:
            fields["name"] = self.name.get().strip()
            if not NAME.match(fields["name"]):
                return messagebox.showerror("Save", "A name is 1 to 32 printable ASCII characters.", parent=self)
        for key, var in (("money", self.money), ("bank", self.bank)):
            raw = var.get().strip()
            if raw != self.orig[key]:
                if not re.fullmatch(r"-?\d{1,16}" if key == "bank" else r"\d{1,16}", raw) or abs(int(raw)) > LIMITS["moneyMax"]:
                    return messagebox.showerror("Save", "%s: a whole number up to %d%s." % (key, LIMITS["moneyMax"], ", or a debt with a minus" if key == "bank" else ""), parent=self)
                fields[key] = int(raw)
        if self.data_text() != self.orig["data"]:
            ok, why = self.check_data()
            if not ok:
                return messagebox.showerror("Save", "Data: " + why, parent=self)
            fields["data"] = json.loads(self.data_text())
        if not fields and not self.pending:
            return self.app.status("Nothing to save.")
        if self.live():
            lease = ch["lease"]
            pick = choose(self, "A server holds %s" % ch["name"], (
                "%s holds %s now.\n\nAfter this edit that server loads the character again as it is here. What he did in "
                "game since its last save is lost.\n\nForce release ends the hold as well: for a server that is gone or "
                "stuck." % (lease.get("name") or lease["server"], ch["name"])),
                ["Save anyway", "Force release, then save", "Cancel"])
            if pick in (None, "Cancel"):
                return
            if pick == "Force release, then save" and not self.do_release(ask=False):
                return
        if not self.app.backend.prepare_write(self.app.ask):
            return self.app.status("Not saved.")
        done = []
        try:
            if fields:
                r = self.app.backend.edit_character(ch["id"], ch["rev"], **fields)
                done.append("/".join(fields) if r.get("changed") else "nothing in " + "/".join(fields))
            revs = {k["id"]: k["rev"] for k in ch["containers"]}
            for (cid, item), num in sorted(self.pending.items()):
                r = self.app.backend.set_item(cid, revs[cid], item, num)
                revs[cid] = r["container"]["rev"]
                done.append("%s=%d" % (item, num))
        except (ApiError, sqlite3.Error) as e:
            msg = str(e)
            if done:
                msg += "\n\nAlready saved before this: " + ", ".join(done)
            if isinstance(e, ApiError) and e.code == "conflict":
                msg += "\n\nSomething saved this character since you read it. Reload, and make the change again."
            messagebox.showerror("Save", msg, parent=self)
            return
        self.pending = {}
        self.app.status("Saved %s: %s." % (ch["name"], ", ".join(done)))
        self.load(ch["id"])

    def do_release(self, ask=True):
        ch = self.ch
        if ask:
            lease = ch.get("lease")
            if not lease:
                messagebox.showinfo("Force release", "No server holds %s." % ch["name"], parent=self)
                return False
            text = ("End the lease %s holds on %s?\n\nThat server can no longer save him (its saves get 409 not_leased), "
                    "so his play since its last save is lost unless he rejoins. Another server can load him at once." % (
                        lease.get("name") or lease["server"], ch["name"])) if self.live() else (
                "The lease of %s ran out already. Clear it anyway?" % (lease.get("name") or lease["server"]))
            if not messagebox.askyesno("Force release", text, parent=self):
                return False
        if not self.app.backend.prepare_write(self.app.ask):
            return False
        try:
            r = self.app.backend.release(ch["id"])
        except (ApiError, sqlite3.Error) as e:
            self.app.error("Force release", e)
            return False
        self.ch["lease"] = None
        self.lease_deadline = None
        self.app.status("Released %s." % ch["name"] if r.get("released") else "No lease to release.")
        return True

    def force_release(self):
        if self.ch and self.do_release():
            self.load(self.ch["id"])

    def delete(self):
        ch = self.ch
        if not ch:
            return
        if self.live():
            return messagebox.showerror("Delete", "A server holds %s now. Force release first." % ch["name"], parent=self)
        name = simpledialog.askstring("Delete %s" % ch["name"], "This deletes the character, its inventory and its bank. arp_log "
                                      "keeps what he had.\n\nType the name exactly to delete it:\n%s" % ch["name"], parent=self)
        if name is None:
            return
        if name != ch["name"]:
            return messagebox.showerror("Delete", "That is not the name: nothing was deleted.", parent=self)
        if not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            self.app.backend.delete(ch["id"], name)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Delete", e)
        self.app.status("Deleted %s." % ch["name"])
        self.clear()
        self.search()


class AdminsView(ttk.Frame):
    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        ttk.Label(self, text="Central admins", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        ttk.Label(self, text="ARP admin rights on every central server. Flags: ARP's access letters a to z, or * for all. "
                             "H9's site admins always have * and are not listed here.", style="Muted.TLabel").pack(anchor="w", padx=10)
        f, self.t = tree(self, [("username", "Account"), ("flags", "Flags"), ("by", "Added by"), ("added", "Added (UTC)")], [200, 120, 160, 180], 18)
        f.pack(fill="both", expand=True, padx=10, pady=8)
        self.t.bind("<<TreeviewSelect>>", self.picked)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=(0, 10))
        self.user = tk.StringVar()
        self.flags = tk.StringVar()
        ttk.Label(row, text="Account").pack(side="left")
        ttk.Entry(row, textvariable=self.user, width=24).pack(side="left", padx=(4, 12))
        ttk.Label(row, text="Flags").pack(side="left")
        ttk.Entry(row, textvariable=self.flags, width=16).pack(side="left", padx=(4, 12))
        ttk.Button(row, text="Add / set flags", style="Accent.TButton", command=self.set).pack(side="left")
        ttk.Button(row, text="Remove", style="Danger.TButton", command=self.remove).pack(side="left", padx=6)
        ttk.Button(row, text="Refresh", command=self.refresh).pack(side="right")

    def refresh(self):
        try:
            rows = self.app.backend.admins()
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Central admins", e)
        self.t.delete(*self.t.get_children())
        for r in rows:
            self.t.insert("", "end", values=(r["username"], r["flags"], r.get("addedBy") or "", r.get("added") or ""))
        self.app.status("%d central admin%s." % (len(rows), "" if len(rows) == 1 else "s"))

    def picked(self, _e=None):
        sel = self.t.selection()
        if sel:
            v = self.t.item(sel[0], "values")
            self.user.set(v[0])
            self.flags.set(v[1])

    def set(self):
        user, flags = self.user.get().strip(), self.flags.get().strip().lower()
        if not user or not FLAGS.match(flags):
            return messagebox.showerror("Central admins", "An account, and flags: letters a to z, or *.", parent=self)
        if not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            self.app.backend.set_admin(user, flags)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Central admins", e)
        self.refresh()
        self.app.status("%s has %s." % (user, flags))

    def remove(self):
        user = self.user.get().strip()
        if not user or not messagebox.askyesno("Central admins", "Take %s's central ARP admin rights away?" % user, parent=self):
            return
        if not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            self.app.backend.remove_admin(user)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Central admins", e)
        self.refresh()
        self.app.status("%s removed." % user)


class ServersView(ttk.Frame):
    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        ttk.Label(self, text="Servers", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        self.caps = ttk.Label(self, text="", style="Muted.TLabel")
        self.caps.pack(anchor="w", padx=10)
        f, self.t = tree(self, [("server", "Server"), ("name", "Name"), ("money", "Money made, last hour"), ("items", "Items made, last hour"),
                                ("blocked", "Blocked"), ("reason", "Reason"), ("by", "By"), ("at", "When (UTC)")],
                         [150, 140, 150, 140, 70, 220, 100, 150], 18)
        f.pack(fill="both", expand=True, padx=10, pady=8)
        self.t.bind("<<TreeviewSelect>>", self.picked)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=(0, 10))
        self.server = tk.StringVar()
        self.reason = tk.StringVar()
        ttk.Label(row, text="Server (ip:port)").pack(side="left")
        ttk.Entry(row, textvariable=self.server, width=22).pack(side="left", padx=(4, 12))
        ttk.Label(row, text="Reason").pack(side="left")
        ttk.Entry(row, textvariable=self.reason, width=40).pack(side="left", padx=(4, 12))
        ttk.Button(row, text="Block", style="Danger.TButton", command=lambda: self.set(True)).pack(side="left")
        ttk.Button(row, text="Unblock", command=lambda: self.set(False)).pack(side="left", padx=6)
        ttk.Button(row, text="Clear its last hour...", command=self.clear_hour).pack(side="left", padx=6)
        ttk.Button(row, text="Refresh", command=self.refresh).pack(side="right")
        self.money_cap = 0
        self.items_cap = 0

    def refresh(self):
        try:
            got = self.app.backend.servers()
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Servers", e)
        caps = got.get("caps", {})
        self.money_cap, self.items_cap = caps.get("money") or 0, caps.get("items") or 0
        self.caps.configure(text="A server's saves may create at most %s money and %s items an hour (0: no cap)%s. Orange: past 80%% of a cap. "
                                 "Red: blocked (its calls answer 403 blocked)." % (self.money_cap, self.items_cap, "; " + caps["note"] if caps.get("note") else ""))
        self.t.delete(*self.t.get_children())
        for r in sorted(got.get("servers", []), key=lambda r: r["server"]):
            tag = ()
            if r.get("blocked"):
                tag = ("live",)
            elif (self.money_cap and r.get("money", 0) > 0.8 * self.money_cap) or (self.items_cap and r.get("items", 0) > 0.8 * self.items_cap):
                tag = ("warn",)
            self.t.insert("", "end", values=(r["server"], r.get("name") or "", r.get("money", 0), r.get("items", 0), "yes" if r.get("blocked") else "",
                                             r.get("reason") or "", r.get("by") or "", r.get("at") or ""), tags=tag)
        self.app.status("%d server%s." % (len(got.get("servers", [])), "" if len(got.get("servers", [])) == 1 else "s"))

    def picked(self, _e=None):
        sel = self.t.selection()
        if sel:
            v = self.t.item(sel[0], "values")
            self.server.set(v[0])
            self.reason.set(v[5])

    def clear_hour(self):
        server = self.server.get().strip()
        if not SERVER.match(server):
            return self.app.status("Pick a server first.")
        if not messagebox.askyesno("Clear its last hour", "Count what %s made in the last hour as nothing? Saves that were refused for a cap are taken again." % server, parent=self):
            return
        try:
            self.app.backend.clear_hour(server)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Servers", e)
        self.refresh()

    def set(self, blocked):
        server = self.server.get().strip()
        if not SERVER.match(server):
            return messagebox.showerror("Servers", "A server is its ip:port, such as 203.0.113.10:27015.", parent=self)
        if blocked and not messagebox.askyesno("Block", "Cut %s off from the central ARP database? Its players' calls answer 403 blocked until it is unblocked." % server, parent=self):
            return
        if not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            self.app.backend.set_server(server, blocked, self.reason.get().strip())
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Servers", e)
        self.refresh()
        self.app.status("%s %s." % (server, "blocked" if blocked else "unblocked"))


class MapsView(ttk.Frame):
    """The maps on which the central database is open."""

    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.rows = {}
        ttk.Label(self, text="Central maps", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        self.about = ttk.Label(self, text="", style="Muted.TLabel", wraplength=1280, justify="left")
        self.about.pack(anchor="w", padx=10)
        self.t = {}
        for key, title, height in (("roleplay", "Roleplay maps", 8), ("adventure", "Adventure maps", 8), ("others", "On neither list, and played in the last hour", 4)):
            ttk.Label(self, text=title, style="Head.TLabel").pack(anchor="w", padx=10, pady=(8, 2))
            f, t = tree(self, [("map", "Map"), ("servers", "Servers on it in the last hour"), ("sums", "Only this file (SHA-256)"), ("note", "Note"), ("by", "Added by"), ("at", "When (UTC)")],
                        [220, 300, 200, 260, 120, 150], height)
            f.pack(fill="both", expand=True, padx=10)
            t.bind("<<TreeviewSelect>>", lambda _e, k=key: self.picked(k))
            self.t[key] = t
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=10)
        self.name = tk.StringVar()
        self.sums = tk.StringVar()
        self.note = tk.StringVar()
        for label, var, width in (("Map", self.name, 28), ("Checksum, or empty", self.sums, 36), ("Note", self.note, 30)):
            ttk.Label(row, text=label).pack(side="left")
            ttk.Entry(row, textvariable=var, width=width).pack(side="left", padx=(4, 8))
        ttk.Button(row, text="From a file...", command=self.from_file).pack(side="left")
        ttk.Button(row, text="Add / change", style="Accent.TButton", command=self.set).pack(side="left", padx=6)
        ttk.Button(row, text="Remove...", style="Danger.TButton", command=self.remove).pack(side="left")
        ttk.Button(row, text="Refresh", command=self.refresh).pack(side="right")

    def refresh(self):
        try:
            got = self.app.backend.maps()
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Central maps", e)
        self.about.configure(text=("Central characters, ships and factions can be used on these maps only. On any other a server plays on its own database; it stays authenticated. "
                                   "A change counts at once. A map's name says which list it is on.") if got["on"] else
                             "THE LISTS ARE OFF (mapList 0 on the page Central settings): the central database is open on every map.")
        self.rows = {}
        for key, t in self.t.items():
            t.delete(*t.get_children())
            for m in got[key]:
                self.rows[m["map"]] = m if key != "others" else None
                t.insert("", "end", iid=m["map"], tags=("warn",) if key == "others" else (),
                         values=(m["map"], ", ".join(s.get("name") or s["server"] for s in m["servers"]), " ".join(x[:12] for x in m.get("sums", [])), m.get("note") or "", m.get("by") or "", m.get("at") or ""))
        self.app.status("%d roleplay and %d adventure maps." % (len(got["roleplay"]), len(got["adventure"])))

    def picked(self, key):
        sel = self.t[key].selection()
        if not sel:
            return
        for k, t in self.t.items():
            if k != key and t.selection():
                t.selection_set(())
        m = self.rows.get(sel[0]) or {}
        self.name.set(sel[0])
        self.sums.set(" ".join(m.get("sums", [])))
        self.note.set(m.get("note") or "")

    def from_file(self):
        p = filedialog.askopenfilename(parent=self, title="The map's file, as the servers have it", filetypes=[("Map", "*.bsp"), ("All files", "*.*")])
        if not p:
            return
        try:
            self.name.set(map_name(p))
            self.sums.set(file_sum(p))
        except (ApiError, OSError) as e:
            self.app.error("Central maps", e)

    def set(self):
        try:
            name = map_name(self.name.get())
            sums = self.sums.get().replace(",", " ").split()
            if sums and not messagebox.askyesno("Central maps", "With a checksum only that file of %s is let in. A server with any other version of the map plays on its own database. Go on?" % name, parent=self):
                return
            if not self.app.backend.prepare_write(self.app.ask):
                return
            r = self.app.backend.set_map(name, sums, self.note.get())
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Central maps", e)
        self.refresh()
        self.app.status("%s: %s." % (name, "put on the %s list" % r["entry"]["kind"] if r["added"] else "changed" if r["changed"] else "nothing to change"))

    def remove(self):
        try:
            name = map_name(self.name.get())
        except ApiError as e:
            return self.app.error("Central maps", e)
        got = simpledialog.askstring("Take a map off the list", "No central character can be loaded on %s any more. Whoever plays there now is still saved, and goes on with a local "
                                     "character a few minutes later.%s\n\nType the map's name to go on:" % (name, "\n\nSHIPS IN OPEN SPACE ARE ON THIS MAP: nobody can board them while it is off the list." if name == SPACE else ""), parent=self)
        if got is None:
            return
        if got.strip().lower() != name:
            return messagebox.showerror("Central maps", "That is not its name. Nothing has changed.", parent=self)
        if not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            self.app.backend.remove_map(name)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Central maps", e)
        self.refresh()
        self.app.status("%s is off the list." % name)


class BarsView(ttk.Frame):
    """Accounts that may not serve the Republic or the Insurrection."""

    BOTH = "both"

    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.rows = {}
        ttk.Label(self, text="Faction bars", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        ttk.Label(self, text="These accounts may not serve the Republic or the Insurrection, with any of their characters, on any central server. A member who is barred leaves the faction, and "
                             "is told the reason. A change counts within a minute. Grey: its time is over.", style="Muted.TLabel", wraplength=1280, justify="left").pack(anchor="w", padx=10)
        f, self.t = tree(self, [("username", "Account"), ("side", "Barred from"), ("until", "Until (UTC)"), ("reason", "Reason"), ("by", "By"), ("at", "When (UTC)")],
                         [200, 120, 150, 460, 140, 170], 18)
        self.t.tag_configure("over", foreground=MUTED)
        f.pack(fill="both", expand=True, padx=10, pady=8)
        self.t.bind("<<TreeviewSelect>>", self.picked)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=(0, 10))
        self.user = tk.StringVar()
        self.side = tk.StringVar(value=SIDES[0])
        self.reason = tk.StringVar()
        self.until = tk.StringVar()
        ttk.Label(row, text="Account").pack(side="left")
        ttk.Entry(row, textvariable=self.user, width=20).pack(side="left", padx=4)
        ttk.Button(row, text="Find...", command=self.find).pack(side="left", padx=(0, 10))
        ttk.Combobox(row, textvariable=self.side, values=SIDES + (self.BOTH,), state="readonly", width=12).pack(side="left", padx=(0, 10))
        for label, var, width in (("Reason", self.reason, 40), ("Until (7d, a date; empty: for good)", self.until, 17)):
            ttk.Label(row, text=label).pack(side="left")
            ttk.Entry(row, textvariable=var, width=width).pack(side="left", padx=(4, 10))
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=(0, 10))
        ttk.Button(row, text="Bar / change", style="Accent.TButton", command=self.set).pack(side="left")
        ttk.Button(row, text="Remove...", style="Danger.TButton", command=self.remove).pack(side="left", padx=6)
        ttk.Button(row, text="Refresh", command=self.refresh).pack(side="right")

    def refresh(self):
        try:
            got = self.app.backend.bars()
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Faction bars", e)
        self.t.delete(*self.t.get_children())
        self.rows = {self.t.insert("", "end", tags=() if b["on"] else ("over",), values=(b["username"], b["side"], until_text(b["until"]) or "for good", b["reason"], b.get("by") or "", b["at"])): b
                     for b in got}
        self.app.status("%d faction bar%s in force." % (sum(b["on"] for b in got), "" if sum(b["on"] for b in got) == 1 else "s"))

    def picked(self, _e=None):
        sel = self.t.selection()
        if sel:
            b = self.rows[sel[0]]
            for var, value in ((self.user, b["username"]), (self.side, b["side"]), (self.reason, b["reason"]), (self.until, until_text(b["until"]))):
                var.set(value)

    def find(self):
        r = pick_character(self, "Whose account? Search by account or character")
        if r:
            self.user.set(r["account"])

    def sides(self):
        return SIDES if self.side.get() == self.BOTH else (self.side.get(),)

    def set(self):
        user = self.user.get().strip()
        if not user:
            return self.app.status("Type an account, or find one.")
        try:
            until = parse_until(self.until.get())
            if not self.app.backend.prepare_write(self.app.ask):
                return
            done = [self.app.backend.set_bar(user, side, self.reason.get(), until) for side in self.sides()]
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Faction bars", e)
        self.refresh()
        self.app.status("%s: %s." % (done[0]["entry"]["username"], ", ".join(r["entry"]["side"] + (" barred" if r["added"] else " changed" if r["changed"] else " as it was") for r in done)))

    def remove(self):
        user = self.user.get().strip()
        there = [b for b in self.rows.values() if b["username"].lower() == user.lower() and b["side"] in self.sides()]
        if not there:
            return self.app.status("Pick a bar first.")
        name = there[0]["username"]
        got = simpledialog.askstring("Remove a bar", "%s may serve again: %s. The rank he had does not come back by itself.\n\nType the account's name to go on:" % (
            name, ", ".join(b["side"] for b in there)), parent=self)
        if got is None:
            return
        if got.strip().lower() != name.lower():
            return messagebox.showerror("Faction bars", "That is not its name. Nothing has changed.", parent=self)
        if not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            for b in there:
                self.app.backend.remove_bar(name, b["side"])
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Faction bars", e)
        self.refresh()
        self.app.status("%s: removed." % name)


class LogView(ttk.Frame):
    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.rows = {}
        ttk.Label(self, text="The central ARP log", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        ttk.Label(self, text="Times: 15m, 24h, 7d (that long ago), a date such as 2026-12-01 or 2026-12-01 18:30 (UTC), or unix seconds. "
                             "Double-click a line for all of it.", style="Muted.TLabel").pack(anchor="w", padx=10)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=6)
        self.account, self.action, self.character = tk.StringVar(), tk.StringVar(), tk.StringVar()
        self.since, self.until, self.limit = tk.StringVar(value="24h"), tk.StringVar(), tk.StringVar(value="200")
        for label, var, w in (("Account", self.account, 16), ("Action", self.action, 0), ("Character id", self.character, 8),
                              ("Since", self.since, 16), ("Until", self.until, 16), ("Rows", self.limit, 6)):
            ttk.Label(row, text=label).pack(side="left", padx=(0, 4))
            if w:
                e = ttk.Entry(row, textvariable=var, width=w)
            else:
                e = ttk.Combobox(row, textvariable=var, values=ACTIONS, width=12)
            e.pack(side="left", padx=(0, 10))
            e.bind("<Return>", lambda _e: self.refresh())
        ttk.Button(row, text="Show", style="Accent.TButton", command=self.refresh).pack(side="left")
        f, self.t = tree(self, [("id", "#"), ("at", "When (UTC)"), ("account", "Account"), ("character", "Char"), ("server", "Server"),
                                ("action", "Action"), ("detail", "Detail")], [60, 150, 110, 50, 150, 90, 700], 24)
        f.pack(fill="both", expand=True, padx=10, pady=(0, 8))
        self.t.bind("<Double-1>", self.detail)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=(0, 10))
        ttk.Button(row, text="Open the character", command=self.open_character).pack(side="left")
        ttk.Button(row, text="Bring the deleted character back...", command=self.bring_back).pack(side="left", padx=6)
        ttk.Button(row, text="Save these lines as a file...", command=self.export).pack(side="left", padx=6)

    def line(self):
        sel = self.t.selection()
        return self.rows.get(sel[0]) if sel else None

    def open_character(self):
        r = self.line()
        if not r or not r.get("character_id"):
            return self.app.status("Pick a line that is about a character.")
        self.app.open({"character": r["character_id"]})

    def bring_back(self):
        r = self.line()
        d = (r or {}).get("detail") or {}
        if not r or not (r["action"] == "delete" or (r["action"] == "admin_edit" and d.get("what") == "delete")):
            return self.app.status("Pick the line of a deletion first (action delete, or admin_edit for an admin's).")
        name = d.get("name") or (d.get("before") or {}).get("name")
        if not messagebox.askyesno("Bring back", "Bring %s back, with the money and items it had when it was deleted?" % name, parent=self):
            return
        try:
            got = self.app.backend.bring_back(r["id"])
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Bring back", e)
        self.refresh()
        self.app.status("%s is back, in slot %s." % (got["name"], got["slot"]))

    def export(self):
        if not self.rows:
            return self.app.status("No lines.")
        p = filedialog.asksaveasfilename(parent=self, title="Save the log lines", defaultextension=".json", filetypes=[("JSON", "*.json")], initialfile="arp_log-%s.json" % stamp())
        if not p:
            return
        try:
            with open(p, "w", encoding="utf-8") as f:
                json.dump(list(self.rows.values()), f, indent=1)
        except OSError as e:
            return self.app.error("Save the log lines", e)
        self.app.status("%d lines in %s" % (len(self.rows), p))

    def refresh(self):
        try:
            since, until = parse_when(self.since.get()), parse_when(self.until.get())
            ch = self.character.get().strip()
            ch = int(ch) if ch else None
            limit = int(self.limit.get().strip() or "200")
            if limit < 1 or limit > 1000:
                raise ValueError("Rows: 1 to 1000.")
        except ValueError as e:
            return messagebox.showerror("Log", str(e), parent=self)
        try:
            rows = self.app.backend.log(account=self.account.get().strip() or None, action=self.action.get().strip() or None,
                                        character=ch, since=since, until=until, limit=limit)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Log", e)
        self.t.delete(*self.t.get_children())
        self.rows = {}
        for r in rows:
            d = r.get("detail")
            iid = self.t.insert("", "end", values=(r.get("id"), r.get("at"), r.get("username") or "", r.get("character_id") or "", r.get("server") or "",
                                                   r.get("action"), json.dumps(d, separators=(",", ":")) if d is not None else ""),
                                tags=("pending",) if r.get("action") == "admin_edit" else ())
            self.rows[iid] = r
        self.app.status("%d log row%s." % (len(rows), "" if len(rows) == 1 else "s"))

    def detail(self, _e=None):
        sel = self.t.selection()
        if sel and sel[0] in self.rows:
            show_text(self, "arp_log #%s" % self.rows[sel[0]].get("id"), json.dumps(self.rows[sel[0]], indent=2))


class SettingsView(ttk.Frame):
    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.got = None
        ttk.Label(self, text="Central settings", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        ttk.Label(self, text="arp-settings.json on the central service, read live: a change is in force within a second, no restart. "
                             "An empty box is not set in the file: the fallback (the service's config, then the default) is used.",
                  style="Muted.TLabel", wraplength=1200, justify="left").pack(anchor="w", padx=10)
        self.where = ttk.Label(self, text="", style="Muted.TLabel")
        self.where.pack(anchor="w", padx=10, pady=(2, 0))
        self.bad = ttk.Label(self, text="", style="Bad.TLabel", wraplength=1200, justify="left")
        self.bad.pack(anchor="w", padx=10)
        grid = ttk.Frame(self)
        grid.pack(anchor="w", padx=10, pady=8)
        for c, h in enumerate(("Setting", "In force", "In the file", "Fallback", "Range", "")):
            ttk.Label(grid, text=h, style="Head.TLabel").grid(row=0, column=c, sticky="w", padx=6, pady=(0, 4))
        self.vars, self.force, self.base = {}, {}, {}
        for r, k in enumerate(ARP_RANGES, start=1):
            ttk.Label(grid, text=k).grid(row=r, column=0, sticky="w", padx=6, pady=2)
            self.force[k] = ttk.Label(grid, text="", style="Good.TLabel")
            self.force[k].grid(row=r, column=1, sticky="w", padx=6)
            self.vars[k] = tk.StringVar()
            ttk.Entry(grid, textvariable=self.vars[k], width=18).grid(row=r, column=2, sticky="w", padx=6)
            self.base[k] = ttk.Label(grid, text="", style="Muted.TLabel")
            self.base[k].grid(row=r, column=3, sticky="w", padx=6)
            lo, hi = ARP_RANGES[k]
            ttk.Label(grid, text="%d to %s" % (lo, "any" if hi == MAX_SAFE else hi), style="Muted.TLabel").grid(row=r, column=4, sticky="w", padx=6)
            ttk.Label(grid, text=ARP_HELP[k], style="Muted.TLabel").grid(row=r, column=5, sticky="w", padx=6)
        row = ttk.Frame(self)
        row.pack(anchor="w", padx=10, pady=8)
        ttk.Button(row, text="Save", style="Accent.TButton", command=self.save).pack(side="left")
        ttk.Button(row, text="Reload", command=self.refresh).pack(side="left", padx=6)
        ttk.Button(row, text="Clear the boxes (all fallbacks)", command=lambda: [v.set("") for v in self.vars.values()]).pack(side="left", padx=6)

    def refresh(self):
        try:
            got = self.app.backend.arp_settings()
        except (ApiError, OSError) as e:
            return self.app.error("Central settings", e)
        self.got = got
        file, base, now = got.get("fileSettings") or {}, got.get("base") or {}, got.get("settings") or {}
        for k in ARP_RANGES:
            self.vars[k].set(str(file[k]) if k in file else "")
            self.force[k].configure(text=str(now.get(k, "")), style="Head.TLabel" if k in file else "Good.TLabel")
            self.base[k].configure(text=str(base.get(k, "")))
        self.where.configure(text="File: %s%s" % (got.get("file") or "?", ("   (" + got["note"] + ")") if got.get("note") else ""))
        rej = got.get("rejected")
        self.bad.configure(text=("THE FILE ON DISK IS NOT IN FORCE: %s. The service keeps its last good settings until the file is "
                                 "put right." % rej["why"]) if rej else "")
        self.app.apply_limits(now)
        self.app.status("Central settings read.")

    def save(self):
        file = {}
        for k in ARP_RANGES:
            raw = self.vars[k].get().strip()
            if raw:
                if not re.fullmatch(r"\d{1,16}", raw):
                    return messagebox.showerror("Central settings", "%s: a whole number, or empty for the fallback." % k, parent=self)
                file[k] = int(raw)
        try:
            check_arp_settings(file, dict(ARP_DEFAULTS, **((self.got or {}).get("base") or {})))
        except ValueError as e:
            return messagebox.showerror("Central settings", str(e), parent=self)
        was = (self.got or {}).get("fileSettings") or {}
        if file == was:
            return self.app.status("Nothing to save.")
        changes = "\n".join("  %s: %s -> %s" % (k, was.get(k, "(fallback)"), file.get(k, "(fallback)"))
                             for k in ARP_RANGES if was.get(k) != file.get(k))
        if not messagebox.askyesno("Central settings", "Put these in force on the central service now?\n\n" + changes, parent=self):
            return
        try:
            self.app.backend.set_arp_settings(file)
        except (ApiError, OSError) as e:
            return self.app.error("Central settings", e)
        self.refresh()
        self.app.status("Central settings saved: in force now.")


class DeadView(ttk.Frame):
    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.on = None
        ttk.Label(self, text="The dead", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        ttk.Label(self, text="Permanent death: while it is on, a character that dies on any central server, for any reason, is deleted and the player goes to the "
                             "character screen. The crew can claim the ship for a time (ckClaimHours, Central settings). Bring back gives the character as it was "
                             "buried, with the ships nobody has claimed; what others took from the body stays theirs, and homes are not given back.",
                  style="Muted.TLabel", wraplength=1200, justify="left").pack(anchor="w", padx=10)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=8)
        self.state = ttk.Label(row, text="", style="Head.TLabel")
        self.state.pack(side="left")
        self.button = ttk.Button(row, text="", style="Danger.TButton", command=self.switch)
        self.button.pack(side="left", padx=12)
        self.text = tk.StringVar()
        ttk.Button(row, text="Refresh", command=self.refresh).pack(side="right")
        e = ttk.Entry(row, textvariable=self.text, width=24)
        e.pack(side="right", padx=6)
        e.bind("<Return>", lambda _e: self.refresh())
        ttk.Label(row, text="Account or name").pack(side="right")
        f, self.t = tree(self, [("id", "Grave"), ("name", "Character"), ("account", "Account"), ("at", "Died (UTC)"), ("server", "Server"), ("money", "Wallet"), ("bank", "Bank"),
                                ("items", "Items"), ("restored", "Brought back")], [60, 180, 150, 160, 200, 90, 90, 60, 160], 18)
        f.pack(fill="both", expand=True, padx=10, pady=(0, 8))
        ttk.Button(self, text="Bring back...", style="Accent.TButton", command=self.restore).pack(anchor="w", padx=10, pady=(0, 10))

    def refresh(self):
        try:
            self.on = (self.app.backend.arp_settings().get("settings") or {}).get("ck")
            rows = self.app.backend.graves(self.text.get())
        except (ApiError, OSError, sqlite3.Error) as e:
            return self.app.error("The dead", e)
        self.state.configure(text="Permanent death is %s" % ("ON" if self.on else "OFF"), style="Bad.TLabel" if self.on else "Good.TLabel")
        self.button.configure(text="Turn it off" if self.on else "Turn it on...")
        self.t.delete(*self.t.get_children())
        for g in rows:
            self.t.insert("", "end", values=(g["id"], g["name"], g["account"], g["at"], g.get("serverName") or "", g["money"], g["bank"], g["items"], g.get("restored") or ""))
        self.app.status("%d dead character%s." % (len(rows), "" if len(rows) == 1 else "s"))

    def switch(self):
        if not self.on and not messagebox.askyesno("Permanent death", "Turn permanent death on, on every central server, now? From then on every character that dies is deleted.", parent=self):
            return
        try:
            file = dict(self.app.backend.arp_settings().get("fileSettings") or {})
            file["ck"] = 0 if self.on else 1
            self.app.backend.set_arp_settings(file)
        except (ApiError, OSError) as e:
            return self.app.error("The dead", e)
        self.refresh()

    def restore(self):
        sel = self.t.selection()
        if not sel:
            return self.app.status("Pick a character first.")
        v = self.t.item(sel[0], "values")
        if not messagebox.askyesno("Bring back", "Bring %s (%s) back to life?" % (v[1], v[2]), parent=self) or not self.app.backend.prepare_write(self.app.ask):
            return
        try:
            r = self.app.backend.restore(int(v[0]))
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("The dead", e)
        self.refresh()
        self.app.status("%s is back, in slot %s." % (v[1], r["slot"]))


FACTION_RIGHTS = [(1, "Invite"), (2, "Promote and dismiss"), (4, "Take money out"), (8, "Use the ships"), (16, "Rooms in a town")]
SHIP_RIGHTS = [(1, "Board"), (2, "Cargo"), (4, "Fuel"), (8, "Stash and recall"), (16, "Fly"), (32, "Scuttle"), (64, "Crew")]
SHIP_STATES = {0: "stashed", 1: "docked", 2: "being recalled", 9: "removed"}


def rights_text(value, names):
    return ", ".join(n for bit, n in names if value & bit) or "none"


def whole_number(text, most):
    """The number typed, or None when it is not a whole number from 0 to most."""
    text = text.strip()
    return int(text) if re.fullmatch(r"\d{1,16}", text) and int(text) <= most else None


def ship_place(sh):
    """Where a ship is, in a few words."""
    if sh.get("orbit"):
        return "in orbit of " + (sh["orbit"].get("name") or sh["orbit"]["server"])
    if sh["state"] == 1 and sh.get("map") == "h9_tsrp_space":
        return "in open space"
    where = SHIP_STATES.get(sh["state"], "state %s" % sh["state"])
    if sh["state"] in (1, 2) and sh.get("server"):
        where += " at %s, bay %s" % (sh.get("serverName") or sh["server"], sh.get("bay"))
    return where


class Picker:
    """Finds one row: search(text) gives dicts, columns says which keys are shown. result is the dict, or None."""

    def __init__(self, parent, title, search, columns):
        self.search_fn, self.columns, self.rows, self.result = search, columns, {}, None
        w = self.w = tk.Toplevel(parent)
        w.title(title)
        w.configure(bg=BG)
        w.transient(parent.winfo_toplevel())
        row = ttk.Frame(w)
        row.pack(fill="x", padx=10, pady=(10, 4))
        self.q = tk.StringVar()
        e = ttk.Entry(row, textvariable=self.q, width=36)
        e.pack(side="left", fill="x", expand=True)
        e.bind("<Return>", lambda _e: self.fill())
        ttk.Button(row, text="Search", command=self.fill).pack(side="left", padx=(4, 0))
        f, self.t = tree(w, columns, [180] * len(columns), 14)
        f.pack(fill="both", expand=True, padx=10)
        self.t.bind("<Double-1>", lambda _e: self.take())
        row = ttk.Frame(w)
        row.pack(anchor="e", padx=10, pady=10)
        ttk.Button(row, text="Take this one", style="Accent.TButton", command=self.take).pack(side="left", padx=4)
        ttk.Button(row, text="Cancel", command=w.destroy).pack(side="left")
        e.focus_set()
        self.fill()

    def fill(self):
        try:
            rows = self.search_fn(self.q.get())
        except (ApiError, sqlite3.Error) as e:
            return messagebox.showerror("Search", str(e), parent=self.w)
        self.t.delete(*self.t.get_children())
        self.rows = {self.t.insert("", "end", values=[r.get(k, "") for k, _ in self.columns]): r for r in rows}

    def take(self):
        sel = self.t.selection()
        if sel:
            self.result = self.rows[sel[0]]
            self.w.destroy()

    @classmethod
    def ask(cls, parent, title, search, columns):
        p = cls(parent, title, search, columns)
        p.w.grab_set()
        parent.wait_window(p.w)
        return p.result


def pick_character(view, title):
    return Picker.ask(view, title, view.app.backend.search, [("account", "Account"), ("name", "Character")])


def pick_faction(view, title):
    return Picker.ask(view, title, lambda q: [f for f in view.app.backend.factions(q) if not f["gone"]], [("name", "Faction"), ("leader", "Leader")])


class BooksView(ttk.Frame):
    """A page with a search on the left and one faction or ship on the right. Changes wait until Save."""
    heading = columns = widths = None

    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.cur = None    # as last read
        left = ttk.Frame(self, width=430)
        left.pack(side="left", fill="y", padx=(10, 6), pady=10)
        left.pack_propagate(False)
        ttk.Label(left, text=self.heading, style="Title.TLabel").pack(anchor="w")
        row = ttk.Frame(left)
        row.pack(fill="x", pady=4)
        self.q = tk.StringVar()
        e = ttk.Entry(row, textvariable=self.q)
        e.pack(side="left", fill="x", expand=True)
        e.bind("<Return>", lambda _e: self.refresh())
        ttk.Button(row, text="Search", command=self.refresh).pack(side="left", padx=(4, 0))
        f, self.list = tree(left, self.columns, self.widths, 20)
        f.pack(fill="both", expand=True)
        self.list.bind("<<TreeviewSelect>>", self.picked)
        self.right = ttk.Frame(self)
        self.right.pack(side="left", fill="both", expand=True, padx=(6, 10), pady=10)
        self.title = ttk.Label(self.right, text="Pick one on the left.", style="Title.TLabel")
        self.title.pack(anchor="w")
        self.sub = ttk.Label(self.right, text="", style="Muted.TLabel", wraplength=880, justify="left")
        self.sub.pack(anchor="w", pady=(0, 6))
        self.build()
        if app.backend.kind == "local":
            ttk.Label(self.right, text="LOCAL FILE: to look at only. Connect with REMOTE to change it.", style="Bad.TLabel").pack(anchor="w", pady=(6, 0))

    def refresh(self):
        if self.cur and self.dirty() and not messagebox.askyesno("Unsaved changes", "Drop the changes to %s?" % self.cur["name"], parent=self):
            return
        try:
            rows = self.find(self.q.get())
        except (ApiError, sqlite3.Error) as e:
            return self.app.error(self.heading, e)
        keep = self.cur["id"] if self.cur else None
        self.cur = None
        self.list.delete(*self.list.get_children())
        for r in rows:
            values, tag = self.line(r)
            self.list.insert("", "end", iid=str(r["id"]), values=values, tags=(tag,) if tag else ())
        self.app.status("%d found." % len(rows))
        if keep is not None and self.list.exists(str(keep)):
            self.list.selection_set(str(keep))
        else:
            self.clear()

    def picked(self, _e=None):
        sel = self.list.selection()
        if not sel or (self.cur and str(self.cur["id"]) == sel[0]):
            return
        if self.cur and self.dirty() and not messagebox.askyesno("Unsaved changes", "Drop the changes to %s?" % self.cur["name"], parent=self):
            self.list.selection_set(str(self.cur["id"]))
            return
        self.load(int(sel[0]))

    def load(self, number):
        try:
            self.cur = self.read(number)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error(self.heading, e)
        self.show()

    def reload(self):
        if self.cur and (not self.dirty() or messagebox.askyesno("Reload", "Drop the changes that are not saved?", parent=self)):
            self.load(self.cur["id"])

    def do(self, what, fn):
        """One change at the site: what it answered, or None after the reason was shown."""
        try:
            r = fn()
        except (ApiError, sqlite3.Error) as e:
            self.app.error(what, e)
            return None
        return r

    def after_change(self, number, text):
        """The list and the record are read again after a change."""
        self.cur = None
        self.refresh()
        if self.list.exists(str(number)):
            self.list.selection_set(str(number))
            if not self.cur:
                self.load(number)
        self.app.status(text)

    def typed(self, what, name):
        """Asks for the name before something is removed for good."""
        got = simpledialog.askstring(what, "This cannot be undone. Type the name to go on:\n\n%s" % name, parent=self)
        if got is None:
            return False
        if got != name:
            messagebox.showerror(what, "That is not its name. Nothing has changed.", parent=self)
            return False
        return True


class FactionsView(BooksView):
    heading = "Factions"
    columns = [("name", "Faction"), ("members", "Members"), ("bank", "Bank"), ("leader", "Leader")]
    widths = [140, 60, 90, 120]

    def build(self):
        r = self.right
        ttk.Label(r, text="Middle Sea Republic and Insurgency are part of the game and not in this list.", style="Muted.TLabel").pack(anchor="w")
        row = ttk.Frame(r)
        row.pack(fill="x", pady=(6, 0))
        self.name, self.bank, self.hidden = tk.StringVar(), tk.StringVar(), tk.IntVar()
        ttk.Label(row, text="Name").pack(side="left")
        ttk.Entry(row, textvariable=self.name, width=28).pack(side="left", padx=(4, 16))
        ttk.Label(row, text="Bank").pack(side="left")
        ttk.Entry(row, textvariable=self.bank, width=14).pack(side="left", padx=(4, 16))
        tk.Checkbutton(row, text="Hidden on its members' plaques", variable=self.hidden, **CHECK).pack(side="left")

        ttk.Label(r, text="Ranks, the highest first (changes wait for Save)", style="Head.TLabel").pack(anchor="w", pady=(10, 2))
        box = ttk.Frame(r)
        box.pack(fill="x")
        f, self.ranks = tree(box, [("name", "Rank"), ("pay", "Pay"), ("rights", "May")], [130, 70, 420], 6)
        self.ranks.bind("<<TreeviewSelect>>", self.rank_picked)
        ed = ttk.Frame(box)
        ed.pack(side="right", padx=(10, 0))  # before the list, which takes the room that is left
        f.pack(side="left", fill="both", expand=True)
        self.rname, self.rpay = tk.StringVar(), tk.StringVar()
        line = ttk.Frame(ed)
        line.pack(anchor="w")
        ttk.Label(line, text="Rank").pack(side="left")
        ttk.Entry(line, textvariable=self.rname, width=18).pack(side="left", padx=(4, 8))
        ttk.Label(line, text="Pay").pack(side="left")
        ttk.Entry(line, textvariable=self.rpay, width=8).pack(side="left", padx=4)
        self.rbits = []
        for bit, label in FACTION_RIGHTS:
            v = tk.IntVar()
            tk.Checkbutton(ed, text=label, variable=v, **CHECK).pack(anchor="w")
            self.rbits.append((bit, v))
        line = ttk.Frame(ed)
        line.pack(anchor="w", pady=4)
        for text, fn in (("Change rank", self.rank_set), ("Add rank", self.rank_add), ("Remove rank", self.rank_del)):
            ttk.Button(line, text=text, command=fn).pack(side="left", padx=(0, 4))

        ttk.Label(r, text="Members (changes are made at once)", style="Head.TLabel").pack(anchor="w", pady=(10, 2))
        f, self.members = tree(r, [("name", "Character"), ("rank", "Rank"), ("plaque", "Plaque"), ("id", "Number")], [240, 160, 100, 80], 9)
        f.pack(fill="both", expand=True)
        line = ttk.Frame(r)
        line.pack(fill="x", pady=4)
        ttk.Label(line, text="Rank").pack(side="left")
        self.to = ttk.Combobox(line, state="readonly", width=20)
        self.to.pack(side="left", padx=(4, 8))
        ttk.Button(line, text="Give this rank", command=self.member_rank).pack(side="left", padx=2)
        ttk.Button(line, text="Add a character...", command=self.member_add).pack(side="left", padx=2)
        ttk.Button(line, text="Remove from faction", command=self.member_del).pack(side="left", padx=2)

        bar = ttk.Frame(r)
        bar.pack(fill="x", pady=(8, 0))
        ttk.Button(bar, text="Save", style="Accent.TButton", command=self.save).pack(side="left")
        ttk.Button(bar, text="Reload", command=self.reload).pack(side="left", padx=6)
        ttk.Button(bar, text="End faction...", style="Danger.TButton", command=self.end).pack(side="left", padx=6)
        ttk.Button(bar, text="Republic and Insurgency...", command=self.relate).pack(side="left", padx=6)
        ttk.Button(bar, text="New faction...", command=self.new).pack(side="right")
        self.clear()

    def find(self, text):
        return self.app.backend.factions(text)

    def line(self, f):
        return (f["name"], f["members"], f["bank"], "ended" if f["gone"] else f.get("leader") or ""), "muted" if f["gone"] else None

    def read(self, number):
        return self.app.backend.faction(number)

    def clear(self):
        self.cur, self.new_ranks = None, []
        self.title.configure(text="Pick a faction on the left.")
        self.sub.configure(text="")
        for v in (self.name, self.bank, self.rname, self.rpay):
            v.set("")
        self.hidden.set(0)
        self.ranks.delete(*self.ranks.get_children())
        self.members.delete(*self.members.get_children())
        self.to.configure(values=[])

    def show(self):
        f = self.cur
        if f.get("gone"):
            name = f.get("name") or ""
            self.clear()
            self.title.configure(text=name)
            self.sub.configure(text="This faction has ended.")
            return
        self.title.configure(text=f["name"])
        self.sub.configure(text="faction %s   rev %s   made %s   changed %s" % (f["id"], f["rev"], f.get("created"), f.get("updated")))
        self.name.set(f["name"])
        self.bank.set(str(f["bank"]))
        self.hidden.set(f["hidden"])
        self.new_ranks = self.old_ranks()
        self.fill_ranks()
        self.members.delete(*self.members.get_children())
        names = [r[0] for r in f["ranks"]]
        for key, name, rank, hidden in f["members"]:
            self.members.insert("", "end", iid=key, values=(name, names[rank] if rank < len(names) else rank, "hidden" if hidden else "", key[1:]), tags=("pending",) if rank == 0 else ())
        self.to.configure(values=names)
        self.to.set(names[-1])

    def old_ranks(self):
        return [[i, r[0], r[1], r[2]] for i, r in enumerate(self.cur["ranks"])]

    def fill_ranks(self, pick=None):
        self.ranks.delete(*self.ranks.get_children())
        old = self.old_ranks()
        for i, r in enumerate(self.new_ranks):
            same = r[0] is not None and r == old[r[0]]
            self.ranks.insert("", "end", iid=str(i), values=(r[1], r[3], "everything" if i == 0 else rights_text(r[2], FACTION_RIGHTS)), tags=() if same else ("pending",))
        if pick is not None:
            self.ranks.selection_set(str(pick))

    def dirty(self):
        f = self.cur
        return bool(f and not f.get("gone") and (self.name.get() != f["name"] or self.bank.get().strip() != str(f["bank"]) or self.hidden.get() != f["hidden"] or self.new_ranks != self.old_ranks()))

    def rank_picked(self, _e=None):
        sel = self.ranks.selection()
        if sel:
            _was, name, rights, pay = self.new_ranks[int(sel[0])]
            self.rname.set(name)
            self.rpay.set(str(pay))
            for bit, v in self.rbits:
                v.set(1 if int(sel[0]) == 0 or rights & bit else 0)

    def rank_form(self):
        pay = whole_number(self.rpay.get() or "0", 30000)
        if not self.rname.get().strip() or pay is None:
            messagebox.showerror("Rank", "A rank has a name of 2 to 20 characters and a pay from 0 to 30000.", parent=self)
            return None
        return [self.rname.get().strip(), sum(bit for bit, v in self.rbits if v.get()), pay]

    def rank_set(self):
        sel, r = self.ranks.selection(), None
        if self.cur and sel:
            r = self.rank_form()
        if r:
            i = int(sel[0])
            self.new_ranks[i] = [self.new_ranks[i][0], r[0], 31 if i == 0 else r[1], r[2]]
            self.fill_ranks(i)

    def rank_add(self):
        if not self.cur or self.cur.get("gone"):
            return
        if len(self.new_ranks) >= 6:
            return messagebox.showerror("Rank", "A faction has at most 6 ranks.", parent=self)
        r = self.rank_form()
        if r:
            self.new_ranks.append([None] + r)
            self.fill_ranks(len(self.new_ranks) - 1)

    def rank_del(self):
        sel = self.ranks.selection()
        if not self.cur or not sel:
            return
        if sel[0] == "0" or len(self.new_ranks) <= 2:
            return messagebox.showerror("Rank", "The leader's rank stays, and a faction has at least two ranks.", parent=self)
        del self.new_ranks[int(sel[0])]
        self.fill_ranks()

    def save(self):
        f = self.cur
        if not f or f.get("gone") or not self.dirty():
            return self.app.status("Nothing to save.")
        bank = whole_number(self.bank.get(), 2000000000)
        if bank is None:
            return messagebox.showerror("Save", "Bank: a whole number from 0 to 2000000000.", parent=self)
        rev, name = f["rev"], self.name.get().strip()
        if name != f["name"]:
            r = self.do("Save", lambda: self.app.backend.rename_faction(f["id"], name))
            if not r:
                return
            rev = r["faction"]["rev"]
        change = {}
        if bank != f["bank"]:
            change["bank"] = bank
        if self.hidden.get() != f["hidden"]:
            change["hidden"] = self.hidden.get()
        if self.new_ranks != self.old_ranks():
            change["ranks"] = self.new_ranks
        if change and not self.do("Save", lambda: self.app.backend.edit_faction(f["id"], rev, change)):
            if name != f["name"]:
                self.after_change(f["id"], "Only the new name is saved.")
            return
        self.after_change(f["id"], "Saved %s." % name)

    def member_picked(self):
        sel = self.members.selection()
        if not self.cur or not sel:
            self.app.status("Pick a member first.")
            return None
        return sel[0][1:], self.members.item(sel[0], "values")[0]

    def clean(self):
        """A member is changed at once, so nothing else may be waiting."""
        if not self.cur or self.cur.get("gone"):
            return False
        if self.dirty():
            messagebox.showinfo("Members", "Save or reload the other changes first.", parent=self)
            return False
        return True

    def member_rank(self):
        m = self.member_picked()
        if not m or not self.clean():
            return
        rank = self.to.current()
        if rank == 0 and not messagebox.askyesno("Leader", "Make %s the leader? Who leads it now gets the second rank." % m[1], parent=self):
            return
        if self.do("Member", lambda: self.app.backend.set_member(self.cur["id"], int(m[0]), rank)):
            self.after_change(self.cur["id"], "%s is %s." % (m[1], self.to.get()))

    def member_add(self):
        if not self.clean():
            return
        ch, rank = pick_character(self, "Who comes into %s?" % self.cur["name"]), self.to.current()
        if ch and rank == 0 and not messagebox.askyesno("Leader", "Make %s the leader? Who leads it now gets the second rank." % ch["name"], parent=self):
            return
        if ch and self.do("Member", lambda: self.app.backend.set_member(self.cur["id"], ch["id"], rank)):
            self.after_change(self.cur["id"], "%s is in." % ch["name"])

    def member_del(self):
        m = self.member_picked()
        if m and self.clean() and messagebox.askyesno("Member", "Remove %s from %s?" % (m[1], self.cur["name"]), parent=self) \
                and self.do("Member", lambda: self.app.backend.remove_member(self.cur["id"], int(m[0]))):
            self.after_change(self.cur["id"], "%s is out." % m[1])

    def new(self):
        name = simpledialog.askstring("New faction", "Its name (3 to 24 characters):", parent=self)
        ch = name and pick_character(self, "Who leads %s?" % name)
        r = ch and self.do("New faction", lambda: self.app.backend.new_faction(name.strip(), ch["id"]))
        if r:
            self.after_change(r["faction"]["id"], "%s is made, %s leads it." % (name, ch["name"]))

    def end(self):
        f = self.cur
        if f and not f.get("gone") and self.clean() and self.typed("End faction", f["name"]) and self.do("End faction", lambda: self.app.backend.end_faction(f["id"], f["name"])):
            self.after_change(f["id"], "%s has ended; its bank goes to its leader when that character is loaded next." % f["name"])

    def relate(self):
        f = self.cur
        if f and not f.get("gone") and self.clean():
            RelationsBox(self, f)


def relation_acts(state, ask):
    """What the Republic or the Insurgency can do, and how things stand: state 0 neutral, 1 friends, 2 at war; ask 1 the faction asks, 2 the side has asked."""
    word = ("neutral", "friends", "at war")[state]
    if ask == 1:
        what = "peace" if state == 2 else "friendship"
        acts = [("Agree", "accept"), ("Refuse", "refuse")]
        return "%s; the faction asks for %s" % (word, what), acts + ([("Declare war", "war")] if state == 0 else [])
    if ask == 2:
        return "%s; waits for the faction's answer" % word, [("Declare war", "war")] if state == 0 else []
    return word, {0: [("Declare war", "war"), ("Offer friendship", "friends")], 1: [("End the friendship", "end")], 2: [("Offer peace", "peace")]}[state]


class RelationsBox(tk.Toplevel):
    """What the Middle Sea Republic and the Insurgency are to one faction. A button is carried out at once."""

    def __init__(self, view, faction):
        super().__init__(view)
        self.view, self.faction = view, faction
        self.title("Relations of " + faction["name"])
        self.transient(view.winfo_toplevel())
        self.body = ttk.Frame(self, padding=12)
        self.body.pack(fill="both", expand=True)
        self.fill()

    def fill(self):
        for w in self.body.winfo_children():
            w.destroy()
        rows = self.view.do("Relations", self.view.app.backend.relations)
        if rows is None:
            return self.destroy()
        have = {r[0]: (r[3], r[4]) for r in rows if r[1] == self.faction["id"]}
        for side, name in ((1, "Middle Sea Republic"), (2, "Insurgency")):
            state, ask = have.get(side, (0, 0))
            text, acts = relation_acts(state, ask)
            ttk.Label(self.body, text=name).grid(row=side, column=0, sticky="w", padx=4, pady=4)
            ttk.Label(self.body, text=text).grid(row=side, column=1, sticky="w", padx=12)
            for i, (label, act) in enumerate(acts):
                ttk.Button(self.body, text=label, command=lambda s=side, n=name, l=label, a=act, w=state: self.act(s, n, l, a, w)).grid(row=side, column=2 + i, padx=2)

    def act(self, side, name, label, act, was):
        if act == "war" and not messagebox.askyesno("War", "The %s declares war on %s?" % (name, self.faction["name"]), parent=self):
            return
        if self.view.do("Relations", lambda: self.view.app.backend.relate(side, self.faction["id"], act, was)):
            self.view.app.status("%s, %s: %s." % (name, self.faction["name"], label.lower()))
        self.fill()


class ShipsView(BooksView):
    heading = "Ships"
    columns = [("name", "Ship"), ("owner", "Owner"), ("where", "Where")]
    widths = [130, 110, 180]

    def build(self):
        r = self.right
        self.held = ttk.Label(r, text="", wraplength=880, justify="left")
        self.held.pack(anchor="w")
        row = ttk.Frame(r)
        row.pack(fill="x", pady=(6, 0))
        self.name, self.fuel, self.price = tk.StringVar(), tk.StringVar(), tk.StringVar()
        for label, var, width in (("Name", self.name, 28), ("Fuel", self.fuel, 8), ("Price", self.price, 12)):
            ttk.Label(row, text=label).pack(side="left")
            ttk.Entry(row, textvariable=var, width=width).pack(side="left", padx=(4, 14))
        row = ttk.Frame(r)
        row.pack(fill="x", pady=(6, 0))
        self.owner = ttk.Label(row, text="Owner: nobody")
        self.owner.pack(side="left")
        ttk.Button(row, text="Change owner...", command=self.owner_pick).pack(side="left", padx=(10, 2))
        ttk.Button(row, text="Nobody", command=lambda: self.owner_set("", "")).pack(side="left", padx=(2, 14))
        self.law = []
        for bit, label in ((1, "Transponder installed"), (2, "Transponder on"), (4, "Impounded")):
            v = tk.IntVar()
            tk.Checkbutton(row, text=label, variable=v, **CHECK).pack(side="left")
            self.law.append((bit, v))

        ttk.Label(r, text="Crew (changes wait for Save)", style="Head.TLabel").pack(anchor="w", pady=(10, 2))
        box = ttk.Frame(r)
        box.pack(fill="x")
        f, self.crew = tree(box, [("name", "Who"), ("kind", ""), ("rights", "May")], [160, 80, 380], 6)
        self.crew.bind("<<TreeviewSelect>>", self.crew_picked)
        ed = ttk.Frame(box)
        ed.pack(side="right", padx=(10, 0))  # before the list, which takes the room that is left
        f.pack(side="left", fill="both", expand=True)
        grid = ttk.Frame(ed)
        grid.pack(anchor="w")
        self.cbits = []
        for i, (bit, label) in enumerate(SHIP_RIGHTS):
            v = tk.IntVar(value=1 if bit == 1 else 0)
            tk.Checkbutton(grid, text=label, variable=v, **CHECK).grid(row=i % 4, column=i // 4, sticky="w")
            self.cbits.append((bit, v))
        line = ttk.Frame(ed)
        line.pack(anchor="w", pady=4)
        for text, fn in (("Set rights", self.crew_set), ("Add character...", self.crew_add), ("Add faction...", self.crew_faction), ("Remove", self.crew_del)):
            ttk.Button(line, text=text, command=fn).pack(side="left", padx=(0, 4))

        ttk.Label(r, text="Cargo (changes wait for Save). Box 0 is the hold, 1 and up are the crates.", style="Head.TLabel").pack(anchor="w", pady=(10, 2))
        f, self.cargo = tree(r, [("box", "Box"), ("cell", "Cell"), ("item", "Item"), ("num", "Count")], [60, 60, 360, 80], 8)
        f.pack(fill="both", expand=True)
        self.cargo.bind("<<TreeviewSelect>>", self.cargo_picked)
        line = ttk.Frame(r)
        line.pack(fill="x", pady=4)
        self.cform = {}
        for key, label, width in (("box", "Box", 4), ("cell", "Cell", 5), ("item", "Item", 28), ("num", "Count", 8)):
            self.cform[key] = tk.StringVar()
            ttk.Label(line, text=label).pack(side="left")
            ttk.Entry(line, textvariable=self.cform[key], width=width).pack(side="left", padx=(4, 10))
        ttk.Button(line, text="Put into this cell", command=self.cargo_set).pack(side="left", padx=2)
        ttk.Button(line, text="Empty this cell", command=self.cargo_del).pack(side="left", padx=2)

        bar = ttk.Frame(r)
        bar.pack(fill="x", pady=(8, 0))
        for text, fn, style in (("Save", self.save, "Accent.TButton"), ("Reload", self.reload, "TButton"), ("Call it in", self.call_in, "TButton"), ("End the hold...", self.release, "TButton"),
                                ("Stash it...", self.stash, "TButton"), ("New deed...", self.deed, "TButton"), ("Remove ship...", self.end, "Danger.TButton")):
            ttk.Button(bar, text=text, command=fn, style=style).pack(side="left", padx=(0, 6))
        ttk.Button(bar, text="New ship...", command=self.new).pack(side="right")
        self.clear()

    def find(self, text):
        return self.app.backend.ships(text)

    def line(self, sh):
        return (sh["name"], sh["ownerName"] or "nobody", ship_place(sh)), "muted" if sh["state"] == 9 else "live" if sh.get("held") else None

    def read(self, number):
        return self.app.backend.ship(number)

    def clear(self):
        self.cur, self.new_crew, self.new_cargo, self.new_owner = None, [], {}, ""
        self.title.configure(text="Pick a ship on the left.")
        self.sub.configure(text="")
        self.held.configure(text="")
        self.owner.configure(text="Owner: nobody")
        for v in (self.name, self.fuel, self.price, *self.cform.values()):
            v.set("")
        for _bit, v in self.law:
            v.set(0)
        self.crew.delete(*self.crew.get_children())
        self.cargo.delete(*self.cargo.get_children())

    def show(self):
        sh = self.cur
        self.title.configure(text=sh["name"])
        self.sub.configure(text="%s   ship %s   rev %s   %s   deeds: %s   changed %s" % (
            sh["kind"], sh["id"], sh["rev"], ship_place(sh), ", ".join(d["name"][10:] + ("" if d["valid"] else " (void)") for d in sh.get("deeds", [])) or "none", sh.get("updated")))
        held = sh.get("held")
        if sh["state"] == 9:
            self.held.configure(text="This ship is gone.", style="Muted.TLabel")
        elif held:
            self.held.configure(style="Bad.TLabel", text="%s has it now, so it cannot be changed. Call it in: that server stashes it once nobody is aboard and lets it go, which takes a few minutes. "
                                                         "End the hold only when that server is gone or stuck: what it has not saved is lost." % (held.get("name") or held["server"]))
        else:
            self.held.configure(text="No server has it: it can be changed.", style="Good.TLabel")
        self.name.set(sh["name"])
        self.fuel.set(str(sh["fuel"]))
        self.price.set(str(sh["price"]))
        for bit, v in self.law:
            v.set(1 if sh["law"] & bit else 0)
        self.owner_set(sh["owner"], sh["ownerName"])
        self.new_crew = [list(w) for w in sh["crew"]]
        self.new_cargo = {(k[0], k[1]): (k[2], k[3]) for k in sh["cargo"]}
        self.fill_crew()
        self.fill_cargo()

    def owner_set(self, key, name):
        self.new_owner = key
        self.owner.configure(text="Owner: " + (name or key or "nobody"))

    def owner_pick(self):
        ch = self.cur and pick_character(self, "Who owns %s?" % self.cur["name"])
        if ch:
            self.owner_set("c%d" % ch["id"], ch["name"])

    def law_value(self):
        v = sum(bit for bit, x in self.law if x.get())
        return v if v & 1 else v & ~2

    def fill_crew(self):
        self.crew.delete(*self.crew.get_children())
        old = [list(w) for w in self.cur["crew"]]
        for w in self.new_crew:
            kind = "faction" if w[0].startswith("fac:") else "account" if w[0][0] == "a" else "character"
            self.crew.insert("", "end", iid=w[0], values=(w[1], kind, rights_text(w[2], SHIP_RIGHTS)), tags=() if w in old else ("pending",))

    def crew_bits(self):
        return sum(bit for bit, v in self.cbits if v.get())

    def crew_picked(self, _e=None):
        sel = self.crew.selection()
        for w in self.new_crew:
            if sel and w[0] == sel[0]:
                for bit, v in self.cbits:
                    v.set(1 if w[2] & bit else 0)

    def crew_set(self):
        sel = self.crew.selection()
        for w in self.new_crew:
            if sel and w[0] == sel[0]:
                w[2] = self.crew_bits()
        if sel:
            self.fill_crew()
            self.crew.selection_set(sel[0])

    def crew_put(self, key, name):
        self.new_crew = [w for w in self.new_crew if w[0] != key] + [[key, name, self.crew_bits()]]
        self.fill_crew()

    def crew_add(self):
        ch = self.cur and pick_character(self, "Who joins the crew of %s?" % self.cur["name"])
        if ch:
            self.crew_put("c%d" % ch["id"], ch["name"])

    def crew_faction(self):
        f = self.cur and pick_faction(self, "Which faction joins the crew of %s?" % self.cur["name"])
        if f:
            self.crew_put("fac:%d" % f["id"], f["name"])

    def crew_del(self):
        sel = self.crew.selection()
        if sel:
            self.new_crew = [w for w in self.new_crew if w[0] != sel[0]]
            self.fill_crew()

    def fill_cargo(self):
        self.cargo.delete(*self.cargo.get_children())
        old = {(k[0], k[1]): (k[2], k[3]) for k in self.cur["cargo"]}
        for (box, cell), (item, num) in sorted(self.new_cargo.items()):
            self.cargo.insert("", "end", values=(box, cell, item, num), tags=() if old.get((box, cell)) == (item, num) else ("pending",))

    def cargo_picked(self, _e=None):
        sel = self.cargo.selection()
        if sel:
            for key, value in zip(("box", "cell", "item", "num"), self.cargo.item(sel[0], "values")):
                self.cform[key].set(value)

    def cargo_cell(self):
        box, cell = whole_number(self.cform["box"].get(), 99), whole_number(self.cform["cell"].get(), 9999)
        if not self.cur:
            return None
        if box is None or cell is None:
            messagebox.showerror("Cargo", "Box: 0 for the hold, 1 and up for the crates. Cell: 0 and up.", parent=self)
            return None
        return box, cell

    def cargo_set(self):
        at = self.cargo_cell()
        if at is None:
            return
        item, num = self.cform["item"].get().strip(), whole_number(self.cform["num"].get(), LIMITS["itemMax"])
        if not ITEM.match(item) or not num:
            return messagebox.showerror("Cargo", "An item's name, and a count from 1 to %d." % LIMITS["itemMax"], parent=self)
        self.new_cargo[at] = (item, num)
        self.fill_cargo()

    def cargo_del(self):
        at = self.cargo_cell()
        if at is not None and self.new_cargo.pop(at, None):
            self.fill_cargo()

    def change(self):
        """What differs from the ship as it was read; None when a number is wrong."""
        sh, out = self.cur, {}
        fuel, price = whole_number(self.fuel.get(), 1000000), whole_number(self.price.get(), LIMITS["moneyMax"])
        if fuel is None or price is None:
            return None
        for key, value in (("name", self.name.get().strip()), ("fuel", fuel), ("price", price), ("law", self.law_value()), ("owner", self.new_owner)):
            if value != sh[key]:
                out[key] = value
        if sorted(self.new_crew) != sorted(list(w) for w in sh["crew"]):
            out["crew"] = [[w[0], w[2]] for w in self.new_crew]
        cargo = [[box, cell, item, num] for (box, cell), (item, num) in sorted(self.new_cargo.items())]
        if cargo != sorted(list(k) for k in sh["cargo"]):
            out["cargo"] = cargo
        return out

    def dirty(self):
        return bool(self.cur and self.cur["state"] != 9 and self.change() != {})

    def free(self, clean=True):
        """Whether the ship can be changed; says why not."""
        if not self.cur or self.cur["state"] == 9:
            return False
        if clean and self.dirty():
            messagebox.showinfo("Ships", "Save or reload the other changes first.", parent=self)
            return False
        if self.cur.get("held"):
            messagebox.showinfo("Ships", "%s has it now. Call it in first, then press Reload until no server has it." % (self.cur["held"].get("name") or self.cur["held"]["server"]), parent=self)
            return False
        return True

    def save(self):
        if not self.dirty():
            return self.app.status("Nothing to save.")
        change, sh = self.change(), self.cur
        if change is None:
            return messagebox.showerror("Save", "Fuel and price are whole numbers.", parent=self)
        if self.free(clean=False) and self.do("Save", lambda: self.app.backend.edit_ship(sh["id"], sh["rev"], change)):
            self.after_change(sh["id"], "Saved %s.%s" % (sh["name"], " The old deed still counts: New deed makes it void." if "owner" in change else ""))

    def call_in(self):
        sh = self.cur
        r = sh and self.do("Call it in", lambda: self.app.backend.call_ship(sh["id"]))
        if r:
            self.after_change(sh["id"], "%s is called in: press Reload in a few minutes." % sh["name"] if r["called"] else "No server has it.")

    def release(self):
        sh = self.cur
        if not sh or not sh.get("held"):
            return self.app.status("No server has it.")
        if messagebox.askyesno("End the hold", "Take %s away from %s? What that server has not saved is lost: cargo, fuel and crew are as you see them here." % (
                sh["name"], sh["held"].get("name") or sh["held"]["server"]), icon="warning", default="no", parent=self) and self.do("End the hold", lambda: self.app.backend.release_ship(sh["id"])):
            self.after_change(sh["id"], "No server has %s now." % sh["name"])

    def stash(self):
        sh = self.cur
        if self.free() and messagebox.askyesno("Stash it", "Stash %s? Its owner brings it out again at any spacedock." % sh["name"], parent=self) \
                and self.do("Stash it", lambda: self.app.backend.edit_ship(sh["id"], sh["rev"], {"stash": True})):
            self.after_change(sh["id"], "%s is stashed." % sh["name"])

    def deed(self):
        sh = self.cur
        if not self.free() or not messagebox.askyesno("New deed", "Make every deed of %s void and write a new one for its owner (%s)?" % (sh["name"], sh["ownerName"] or "nobody"), parent=self):
            return
        r = self.do("New deed", lambda: self.app.backend.new_deed(sh["id"]))
        if r:
            self.after_change(sh["id"], "%s: %s." % (r["deed"], "in the inventory of " + r["given"] if r["given"] else "nobody has it; give it on the Characters page"))

    def end(self):
        sh = self.cur
        if self.free() and self.typed("Remove ship", sh["name"]) and self.do("Remove ship", lambda: self.app.backend.end_ship(sh["id"], sh["name"])):
            self.after_change(sh["id"], "%s is gone, with its cargo." % sh["name"])

    def new(self):
        kind = simpledialog.askstring("New ship", "Its kind, as configs\\arp\\ships.ini names it:", initialvalue="Cargo Ship", parent=self)
        name = kind and simpledialog.askstring("New ship", "Its name (up to 32 characters):", parent=self)
        ch = name and pick_character(self, "Who owns %s?" % name)
        r = ch and self.do("New ship", lambda: self.app.backend.new_ship({"kind": kind.strip(), "name": name.strip(), "owner": "c%d" % ch["id"]}))
        if r:
            self.after_change(r["ship"]["id"], "%s is stashed, its deed is in the inventory of %s. Set its fuel and price here." % (name, ch["name"]))


EDITS = ("characters", "factions", "ships")  # the pages whose changes wait for Save


class CheckView(ttk.Frame):
    """What is wrong in the central database, and the repair of each fault."""

    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.found = {}
        ttk.Label(self, text="Check and repair", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        self.sum = ttk.Label(self, text="", style="Muted.TLabel", wraplength=1200, justify="left")
        self.sum.pack(anchor="w", padx=10)
        f, self.t = tree(self, [("level", ""), ("kind", "Kind"), ("what", "What is wrong"), ("fix", "Repair")], [60, 170, 640, 400], 22)
        f.pack(fill="both", expand=True, padx=10, pady=8)
        self.t.bind("<<TreeviewSelect>>", self.picked)
        self.t.bind("<Double-1>", lambda _e: self.open())
        self.more = ttk.Label(self, text="", wraplength=1200, justify="left")
        self.more.pack(anchor="w", padx=10, pady=(0, 8))
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=(0, 10))
        ttk.Button(row, text="Repair this...", style="Accent.TButton", command=self.fix).pack(side="left")
        ttk.Button(row, text="Repair all of this kind...", command=lambda: self.fix(True)).pack(side="left", padx=6)
        ttk.Button(row, text="Open what it is about", command=self.open).pack(side="left", padx=6)
        ttk.Button(row, text="Check again", command=self.refresh).pack(side="right")

    def refresh(self):
        self.t.delete(*self.t.get_children())
        self.found = {}
        self.more.configure(text="")
        try:
            got = self.app.backend.check()
        except (ApiError, sqlite3.Error) as e:
            self.sum.configure(text=str(e))
            return self.app.status(str(e))
        for p in got["problems"]:
            iid = self.t.insert("", "end", values=(p["level"], p["kind"], p["what"], p["fix"] or "by hand"), tags=("live",) if p["level"] == "fault" else ())
            self.found[iid] = p
        n = got["looked"]
        faults = sum(p["level"] == "fault" for p in got["problems"])
        self.sum.configure(text="%d faults and %d notices at %s, after %d checks of %d characters (%d credits, %d items), %d ships and %d factions." % (
            faults, len(got["problems"]) - faults, got["at"], len(n["checks"]), n["characters"], n["money"], n["items"], n["ships"], n["factions"]))
        self.app.status("Nothing is wrong." if not got["problems"] else "%d found." % len(got["problems"]))

    def one(self):
        sel = self.t.selection()
        return self.found.get(sel[0]) if sel else None

    def picked(self, _e=None):
        p = self.one()
        self.more.configure(text="%s\nRepair: %s" % (p["what"], p["fix"] or "none by itself.") if p else "")

    def open(self):
        p = self.one()
        if p and not self.app.open(p["see"]):
            self.app.status("That is about no character, ship, faction or server.")

    def fix(self, every=False):
        p = self.one()
        if not p:
            return self.app.status("Pick a line first.")
        if not p["fix"]:
            return self.app.status("There is no repair for that by itself.")
        them = [x for x in self.found.values() if x["kind"] == p["kind"] and (every or x is p)]
        what = p["what"] if len(them) == 1 else 'All %d of the kind "%s".' % (len(them), p["kind"])
        if not messagebox.askyesno("Repair", "%s\n\n%s" % (what, p["fix"]), parent=self):
            return
        done, why = 0, []
        for x in them:
            try:
                self.app.backend.fix(x["kind"], x["key"])
                done += 1
            except (ApiError, sqlite3.Error) as e:
                why.append(str(e))
        self.refresh()
        self.app.status("%d repaired." % done)
        if why:
            messagebox.showwarning("Repair", "%d repaired, %d not:\n\n%s" % (done, len(why), "\n".join(why[:10])), parent=self)


class GainsView(ttk.Frame):
    """Who gained the most lately, after the log: where a cheat or a fault that makes money shows."""

    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        ttk.Label(self, text="Who gained the most", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        self.sum = ttk.Label(self, text="", style="Muted.TLabel", wraplength=1200, justify="left")
        self.sum.pack(anchor="w", padx=10)
        row = ttk.Frame(self)
        row.pack(fill="x", padx=10, pady=6)
        self.hours = tk.StringVar(value="24")
        ttk.Label(row, text="The last hours").pack(side="left", padx=(0, 4))
        e = ttk.Entry(row, textvariable=self.hours, width=6)
        e.pack(side="left", padx=(0, 10))
        e.bind("<Return>", lambda _e: self.refresh())
        ttk.Button(row, text="Show", style="Accent.TButton", command=self.refresh).pack(side="left")
        f, self.t = tree(self, [("account", "Account"), ("name", "Character"), ("money", "Money gained"), ("most", "Most in one save"), ("items", "Items gained"), ("top", "Most of"), ("saves", "Saves"), ("servers", "Servers")],
                         [120, 150, 110, 120, 90, 380, 60, 260], 24)
        f.pack(fill="both", expand=True, padx=10, pady=(0, 10))
        self.t.bind("<Double-1>", lambda _e: self.t.selection() and self.app.open({"character": int(self.t.selection()[0])}))

    def refresh(self):
        try:
            hours = int(self.hours.get())
            if not 1 <= hours <= 24 * 366:
                raise ValueError
        except ValueError:
            return self.app.status("The last hours: a whole number from 1.")
        self.t.delete(*self.t.get_children())
        try:
            got = self.app.backend.gains(hours)
        except (ApiError, sqlite3.Error) as e:
            self.sum.configure(text=str(e))
            return self.app.status(str(e))
        for g in got["gains"]:
            self.t.insert("", "end", iid=str(g["character"]), values=(g["account"] or "", g["name"] or "(gone, character %d)" % g["character"], g["money"], g["most"], g["items"],
                                                                      ", ".join("%d %s" % (n, item) for item, n in g["top"]), g["saves"], ", ".join(g["servers"])))
        self.sum.configure(text="Wallet and bank together, and the items, after %d lines of the log%s. Money that another player gave counts as well. Double-click opens the character." % (
            got["read"], "" if got["whole"] else ": only the newest, there are more"))
        self.app.status("%d characters." % len(got["gains"]))


class TablesView(ttk.Frame):
    """Every table of the central database as it is stored."""

    def __init__(self, app):
        super().__init__(app.body)
        self.app = app
        self.list, self.got, self.offset = {}, None, 0
        ttk.Label(self, text="All tables", style="Title.TLabel").pack(anchor="w", padx=10, pady=(10, 0))
        ttk.Label(self, text="Everything as it is stored, to look at. Rows of money owed, guests, boarding, trips, ports and invites can be removed here; all else is changed on its own page. "
                             "A filter is the whole value, or has * for any text: *soda*.", style="Muted.TLabel", wraplength=1200, justify="left").pack(anchor="w", padx=10)
        both = ttk.Frame(self)
        both.pack(fill="both", expand=True, padx=10, pady=8)
        f, self.names = tree(both, [("name", "Table"), ("rows", "Rows")], [170, 60], 24)
        f.pack(side="left", fill="y")
        self.names.bind("<<TreeviewSelect>>", self.table_picked)
        right = ttk.Frame(both)
        right.pack(side="left", fill="both", expand=True, padx=(10, 0))
        row = ttk.Frame(right)
        row.pack(fill="x", pady=(0, 6))
        self.column, self.value = tk.StringVar(), tk.StringVar()
        self.box = ttk.Combobox(row, textvariable=self.column, width=18, state="readonly")
        self.box.pack(side="left")
        e = ttk.Entry(row, textvariable=self.value, width=30)
        e.pack(side="left", padx=6)
        e.bind("<Return>", lambda _e: self.page(0))
        ttk.Button(row, text="Filter", style="Accent.TButton", command=lambda: self.page(0)).pack(side="left")
        ttk.Button(row, text="Newer", command=lambda: self.page(max(0, self.offset - 200))).pack(side="left", padx=(20, 4))
        ttk.Button(row, text="Older", command=lambda: self.got and self.got["more"] and self.page(self.offset + 200)).pack(side="left")
        self.cut = ttk.Button(row, text="Remove the row...", style="Danger.TButton", command=self.remove)
        self.cut.pack(side="right")
        self.holder = ttk.Frame(right)
        self.holder.pack(fill="both", expand=True)
        self.t = None

    def refresh(self):
        try:
            self.list = {x["name"]: x for x in self.app.backend.tables()}
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("All tables", e)
        keep = self.got["table"] if self.got else None
        self.names.delete(*self.names.get_children())
        for n, x in self.list.items():
            self.names.insert("", "end", iid=n, values=(n[4:], x["rows"]))
        if keep in self.list:
            self.names.selection_set(keep)

    def table_picked(self, _e=None):
        sel = self.names.selection()
        if not sel:
            return
        if not self.got or self.got["table"] != sel[0]:
            self.box.configure(values=[""] + self.list[sel[0]]["columns"])
            self.column.set("")
            self.value.set("")
            self.offset = 0
        self.page(self.offset)

    def page(self, offset):
        sel = self.names.selection()
        if not sel:
            return self.app.status("Pick a table first.")
        try:
            self.got = self.app.backend.table(sel[0], self.column.get(), self.value.get(), offset)
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("All tables", e)
        self.offset = offset
        for w in self.holder.winfo_children():
            w.destroy()
        cols = self.got["columns"]
        f, self.t = tree(self.holder, [("c%d" % i, c) for i, c in enumerate(cols)], [max(60, 900 // max(1, len(cols)))] * len(cols), 24)
        f.pack(fill="both", expand=True)
        for r in self.got["rows"]:
            self.t.insert("", "end", iid=str(r[0]), values=["" if v is None else v for v in r[1:]])
        self.t.bind("<Double-1>", self.detail)
        self.cut.state(["!disabled" if self.got["loose"] else "disabled"])
        n = len(self.got["rows"])
        self.app.status("Rows %d to %d%s." % (offset + 1, offset + n, ", and there are older ones" if self.got["more"] else "") if n else "No rows.")

    def row(self):
        sel = self.t.selection() if self.t else ()
        return next((r for r in self.got["rows"] if str(r[0]) == sel[0]), None) if sel else None

    def detail(self, _e=None):
        r = self.row()
        if r:
            show_text(self, "%s, row %s" % (self.got["table"], r[0]), "\n".join("%s: %s" % (c, v) for c, v in zip(self.got["columns"], r[1:])))

    def remove(self):
        r = self.row()
        if not r or not self.got["loose"]:
            return self.app.status("Pick a row first.")
        text = "\n".join("%s: %s" % (c, str(v)[:120]) for c, v in zip(self.got["columns"], r[1:]))
        if not messagebox.askyesno("Remove the row", "Remove this row of %s?\n\n%s" % (self.got["table"], text), icon="warning", default="no", parent=self):
            return
        try:
            self.app.backend.remove_row(self.got["table"], r[0])
        except (ApiError, sqlite3.Error) as e:
            return self.app.error("Remove the row", e)
        self.refresh()


PAGES = (("check", "Check and repair", CheckView), ("characters", "Characters", CharactersView), ("factions", "Factions", FactionsView), ("ships", "Ships", ShipsView), ("servers", "Servers", ServersView), ("maps", "Central maps", MapsView),
         ("bars", "Faction bars", BarsView),
         ("gains", "Who gained", GainsView), ("log", "Log", LogView), ("dead", "The dead", DeadView), ("admins", "Central admins", AdminsView), ("tables", "All tables", TablesView),
         ("settings", "Central settings", SettingsView))


class App:
    def __init__(self, root, args):
        self.root = root
        self.args = args
        self.settings = load_settings()
        self.backend = None
        self.views = {}
        self.current = None
        root.title("central_debug")
        root.geometry("1360x900")
        root.minsize(1100, 720)
        apply_theme(root)
        menu = tk.Menu(root)
        filem = tk.Menu(menu, tearoff=0)
        filem.add_command(label="Connect...", command=self.connect)
        filem.add_command(label="Ask an agent...", command=lambda: self.ask_agent(self.selected_character()))
        filem.add_command(label="Open the bundles folder", command=self.open_bundles)
        filem.add_command(label="h9web log file...", command=self.choose_log)
        filem.add_separator()
        filem.add_command(label="Exit", command=self.quit)
        menu.add_cascade(label="File", menu=filem)
        viewm = tk.Menu(menu, tearoff=0)
        for key, label, _view in PAGES:
            viewm.add_command(label=label, command=lambda k=key: self.show(k))
        menu.add_cascade(label="View", menu=viewm)
        root.configure(menu=menu)
        tabs = tk.Frame(root, bg=SURFACE)
        tabs.pack(fill="x")
        self.tabs = {}
        for key, label, _view in PAGES:
            b = self.tabs[key] = tk.Label(tabs, text=label, bg=SURFACE, fg=MUTED, font=UI, padx=10, pady=6, cursor="hand2")
            b.pack(side="left")
            b.bind("<Button-1>", lambda _e, k=key: self.show(k))
        self.body = ttk.Frame(root)
        self.body.pack(fill="both", expand=True)
        bar = tk.Frame(root, bg=SURFACE)
        bar.pack(fill="x", side="bottom")
        self.conn_label = tk.Label(bar, text="not connected", bg=SURFACE, fg=ACCENT2, font=UI, anchor="w")
        self.conn_label.pack(side="left", padx=8, pady=3)
        self.status_label = tk.Label(bar, text="", bg=SURFACE, fg=MUTED, font=UI, anchor="e")
        self.status_label.pack(side="right", padx=8, pady=3)
        root.protocol("WM_DELETE_WINDOW", self.quit)
        root.bind("<F5>", lambda _e: self.refresh_current())
        root.bind("<Control-s>", lambda _e: self.views[self.current].save() if self.current in EDITS else None)
        root.after(50, self.connect)

    def unsaved(self):
        return any(self.views[k].dirty() for k in EDITS if k in self.views)

    def status(self, text):
        self.status_label.configure(text=text)

    def error(self, title, e):
        self.status(str(e))
        messagebox.showerror(title, str(e), parent=self.root)

    def ask(self, title, text):
        return messagebox.askyesno(title, text, icon="warning", default="no", parent=self.root)

    def connect(self):
        if self.backend and self.unsaved():
            if not messagebox.askyesno("Connect", "Drop the changes that are not saved?", parent=self.root):
                return
        d = ConnectDialog(self.root, self.settings, self.args)
        self.root.wait_window(d.w)
        if not d.result:
            if not self.backend:
                self.status("Not connected: File > Connect.")
            return
        if self.backend:
            self.backend.close()
        self.backend = d.result
        self.conn_label.configure(text=self.backend.describe(), fg=WARN if self.backend.kind == "local" else ACCENT2)
        for v in self.views.values():
            v.destroy()
        try:
            self.apply_limits(self.backend.arp_settings().get("settings") or {})
        except (ApiError, OSError) as e:
            self.status("Central settings not read (the defaults are used for the checks here): %s" % e)
        self.views = {key: view(self) for key, _label, view in PAGES}
        self.current = None
        self.show("characters")
        self.views["characters"].search()

    def apply_limits(self, settings):
        """The window's own checks follow the settings in force on the service."""
        for k in LIMITS:
            if isinstance(settings.get(k), int):
                LIMITS[k] = settings[k]

    def show(self, key):
        if not self.backend:
            return self.status("Not connected: File > Connect.")
        if self.current:
            self.views[self.current].pack_forget()
        self.current = key
        for k, b in self.tabs.items():
            b.configure(fg=ACCENT if k == key else MUTED)
        self.views[key].pack(fill="both", expand=True)
        if key != "characters":
            self.views[key].refresh()

    def open(self, see):
        """The page of a ship, a faction, a character or a server; False when it is none of them."""
        for key, page in (("ship", "ships"), ("faction", "factions"), ("character", "characters"), ("server", "servers")):
            if not see.get(key):
                continue
            v = self.views[page]
            if page in EDITS and v.dirty() and not messagebox.askyesno("Unsaved changes", "Drop the changes on the page %s that are not saved?" % page, parent=self.root):
                return True
            self.show(page)
            if page == "servers":
                v.server.set(see[key])
            else:
                v.load(see[key])
            return True
        return False

    def refresh_current(self):
        if not self.current:
            return
        if self.current in EDITS:
            self.views[self.current].reload()
        else:
            self.views[self.current].refresh()

    def selected_character(self):
        v = self.views.get("characters")
        return v.ch["id"] if v and v.ch else None

    def ask_agent(self, ch_id):
        if not self.backend:
            return self.status("Not connected: File > Connect.")
        note = simpledialog.askstring("Ask an agent", "What is wrong? A sentence or two for the agent (it may stay empty).\n\n"
                                      "A bundle of the records%s, the log and the lease goes into a folder, and a console opens "
                                      "there with the Claude Code CLI. central_debug sends nothing anywhere." % (
                                          " of character %d" % ch_id if ch_id else ""), parent=self.root)
        if note is None:
            return
        try:
            folder = write_bundle(self.backend, ch_id, note)
        except OSError as e:
            return self.error("Ask an agent", e)
        why = start_agent(folder)
        if why:
            messagebox.showinfo("Ask an agent", why + "\n\n" + folder, parent=self.root)
            open_folder(folder)
        self.status("Bundle: " + folder)

    def open_bundles(self):
        d = bundles_dir()
        os.makedirs(d, exist_ok=True)
        open_folder(d)

    def choose_log(self):
        if not self.backend or self.backend.kind != "local":
            return messagebox.showinfo("h9web log file", "Only for a LOCAL FILE connection: a remote site's log stays on the server.", parent=self.root)
        p = filedialog.askopenfilename(parent=self.root, title="The h9web log file", filetypes=[("Log", "*.log *.txt"), ("All files", "*.*")])
        if p:
            self.backend.log_file = os.path.normpath(p)
            self.status("h9web log: " + self.backend.log_file)

    def quit(self):
        if self.unsaved():
            if not messagebox.askyesno("Exit", "Drop the changes that are not saved?", parent=self.root):
                return
        if self.backend:
            self.backend.close()  # REMOTE: signs the session out
        self.root.destroy()


def check():
    print("central_debug %s" % VERSION)
    print("  python    %s" % sys.version.split()[0])
    print("  tkinter   %s" % ("yes, Tk %s" % tk.TkVersion if tk else "MISSING: the window cannot open"))
    print("  sqlite    %s" % sqlite3.sqlite_version)
    print("  claude    %s" % (shutil.which("claude") or "not on PATH: Ask an agent writes the bundle and opens the folder"))
    print("  settings  %s (the last file, site and username; never a password)" % settings_path())
    print("  bundles   %s" % bundles_dir())
    return 0 if tk else 1


def main():
    ap = argparse.ArgumentParser(description="Look at and live-edit HAVOC 9's central ARP database (README.txt).")
    ap.add_argument("--local", metavar="FILE", help="start with this h9web database file picked")
    ap.add_argument("--remote", metavar="URL", help="start with this h9web site picked (https://havoc9.org)")
    ap.add_argument("--user", metavar="NAME", help="the site admin's username, for --remote (the password is typed in the window)")
    ap.add_argument("--check", action="store_true", help="say what was found (Python, Tk, claude on PATH) and exit")
    args = ap.parse_args()
    if args.check:
        return check()
    if not tk:
        print("tkinter is missing: install Python 3 from python.org (it has Tk), or run --check.", file=sys.stderr)
        return 1
    root = tk.Tk()
    App(root, args)
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
