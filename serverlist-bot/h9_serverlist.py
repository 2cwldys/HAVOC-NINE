"""
h9_serverlist.py -- the H9 server list: the list the Internet tab reads.

The Xash client asks each list it knows about for GET <base>/v1/servers/ts, and reads one
"ip <address>" line back per server. The format is in the engine's
Documentation/protocol/http-server-list.md. This process is that list. It keeps the servers
that answer an A2S query, asks them again every poll_seconds, and takes off any that have
been silent for expire_seconds.

HOW A SERVER GETS ON
    A line in servers.txt, a heartbeat (POST /v1/heartbeat with the shared key), or
    /addserver from Discord. Each one queries the address first, so a server that does not
    answer never gets on, and one in another game folder is refused. A server that answers
    in the GoldSrc format (REHLDS, stock hlds) is listed as a "gs" line; one that answers in
    the Source format (Xash) is listed as "ip" -- the client reads both.
    A heartbeat without the key is held to limits (max_per_address, max_open_servers and
    heartbeats_per_minute in serverlist.ini); the key, servers.txt and Discord are not.

HOW A SERVER GETS OFF
    It stops answering. Nothing has to tell the list that a server has shut down.

WHICH SERVERS NEVER GET ON
    The ones blacklisted.ini names: an address, an address range or a host name. The file is read
    at start and again whenever it changes. Every way of getting on is held to it, the key and
    servers.txt and Discord included, and a server that is on the list when an entry names it is
    taken off at the next poll.

WHAT THIS DOES NOT DO
    It carries no game traffic and it does not touch Steam. The client queries each address
    the list returns for itself.

ONE PROCESS, TWO JOBS
    The HTTP list and the Discord bot share one event loop. With no discord_token (in
    serverlist.cfg, in the H9_DISCORD_TOKEN environment variable or in a systemd credential
    named discord_token) the bot is not started, and the list runs alone.
"""

import asyncio
import base64
import configparser
import hmac
import ipaddress
import json
import os
import re
import socket
import sys
import time
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import quote

try:
    import a2s
    import aiohttp
    from a2s.info import GoldSrcInfo
    from aiohttp import web
except ImportError as exc:                                  # noqa: BLE001
    sys.exit(f"missing dependency: {exc}\n  pip install -r requirements.txt")


HERE = Path(__file__).resolve().parent
# The settings, the secrets, the seed list and the log: beside this script, or in the folder
# H9_SERVERLIST_HOME names (on the VPS the code is in /opt/h9-serverlist and these are in
# /var/lib/h9-serverlist).
DATA_DIR = Path(os.environ.get("H9_SERVERLIST_HOME") or HERE).resolve()
INI = DATA_DIR / "serverlist.ini"
SECRETS = DATA_DIR / "serverlist.cfg"
SEEDS = DATA_DIR / "servers.txt"
LOG = DATA_DIR / "serverlist.log"
BLACKLIST = DATA_DIR / "blacklisted.ini"
# The build the release announcement last named. On disk, not in memory, because the bot's own
# bio_build starts empty on every restart: About Me can be rewritten with the same text as often
# as you like, but an announcement cannot, and a service restart must not post the same release
# to the channel again.
ANNOUNCED = DATA_DIR / "announced_build"
# The announcement whose post is still to get its ClamAV badge, or to have it changed: the message, and
# the commit the build was made from. On disk for the same reason, as a delivery restarts this service.
SCAN = DATA_DIR / "announced_scan.json"

DEFAULT_PORT = 27015                                        # the engine's default for a bare host
GAMEDIR_RE = re.compile(r"^[A-Za-z0-9_-]{1,32}$")
HOST_RE = re.compile(r"^[A-Za-z0-9.-]{1,253}$")
IPV4_RE = re.compile(r"^\d{1,3}(\.\d{1,3}){3}$")
MAX_LISTED = 15                                             # /servers stays under Discord's message size
STATUS_SECONDS = 15                                         # how often the bot's Discord status is looked at
# HAVOC 9. A Discord embed carries exactly one colour, so orange is the stripe: the same rule the
# rest of the theme follows, where orange is the thing that moved. Purple has nowhere else to go
# inside an embed, so it arrives as an image when release_image names one.
H9_ORANGE = 0xFF7A18
NOTES_URL = "https://havoc9.org/api/forum/patchnotes/link"  # where a build's patch notes are (h9web's forum module)
NOTES_LINK = r"https://havoc9\.org/[A-Za-z0-9/#._-]{1,100}"
NOTES_TRIES = 10                                            # looks at a site that does not answer before the build is announced without
SCAN_API = "https://api.github.com/repos/{repo}/actions/workflows/clamav.yml/runs"  # public: read without a key
SCAN_EVERY = 120                                            # seconds between two looks at the scan, in the first hour after the post
SCAN_LATER = 600                                            # and after that (60 questions an hour are free to one address)
SCAN_DAYS = 1                                               # after so many days the post stays as it is
LIST_CHECK_SECONDS = 60                                     # how often public_url is fetched
LIST_CHECK_TIMEOUT = 10                                     # how long that fetch may take, in seconds
HEARTBEAT_FAILS = 10                                        # wrong keys one address may send in HEARTBEAT_WINDOW
HEARTBEAT_WINDOW = 600                                      # seconds; past the limit, 429 until the window ends
HEARTBEAT_RATE_WINDOW = 60                                  # seconds; one address's keyless heartbeats are counted per window
MAX_OPEN_ADDS = 4                                           # keyless heartbeats being queried at once; the rest are refused, not queued
BLACKLISTED = "that server is blacklisted from this list"   # the reason given to a heartbeat or /addserver that blacklisted.ini refuses
REFUSED_LOG_SECONDS = 600                                   # a blacklisted address is written to the log once in this long


def log(message):
    line = f"{time.strftime('%Y-%m-%d %H:%M:%S')} [list] {message}"
    print(line, flush=True)
    try:
        with LOG.open("a", encoding="utf-8") as handle:
            handle.write(line + "\n")
    except OSError:
        pass                                                # a log that cannot be written must not stop the list


def clean(text):
    """A server's own name as one short line: line breaks and runs of spaces go."""
    return " ".join(str(text or "").split())[:64]


def parse_address(text):
    """
    "host" or "host:port" to (host, port), the port defaulting to 27015. Anything else is a
    ValueError, so a typo is refused at the door rather than listed. IPv4 and host names
    only: the list does not take IPv6.
    """
    text = text.strip()
    host, _, port = text.partition(":")
    if not HOST_RE.match(host):
        raise ValueError(f"not a host name or an IPv4 address: {text!r}")
    if port == "":
        return host, DEFAULT_PORT
    if not (port.isdigit() and 0 < int(port) <= 65535):
        raise ValueError(f"bad port in {text!r}")
    return host, int(port)


async def probe(target, timeout):
    """
    The A2S answer for an address as a dict, or None for no answer or a timeout. "kind" is
    "gs" for a GoldSrc-format reply (stock hlds, REHLDS) and "ip" for a Source-format one
    (Xash) -- the same two kinds of line the client itself already reads (see section 1 of
    NETWORKING.txt).

    "mode" and "ping" were both already sitting unused on the a2s answer, not something
    that needed a new query or a plugin-side change:
      - info.game is the GoldSrc/Source "game description" field -- in this mod, exactly
        what ts_matchmode.sma's fw_gamedesc (FM_GetGameDescription) answers every server
        query with, switching between "Match Mode", "Siege ..." and a claimed mode's own
        name ("Capture the Uplink", "Wave Survival", "Mech Warrior") on its own a second
        at a time (see refresh_gamedesc() in ts_matchmode.sma). Every server already sends
        this on every query a browser or this bot makes; nothing here reads it back.
      - info.ping is the library's own measured round-trip time for THIS query, in
        seconds (time.monotonic() before/after the request, a2s_sync.py) -- the bot's own
        distance to the server, not a website visitor's, same limitation any server
        browser has. Converted to milliseconds for display.
    """
    try:
        info = await asyncio.to_thread(a2s.info, target, timeout)
    except Exception:                                       # noqa: BLE001
        return None
    return {
        "kind": "gs" if isinstance(info, GoldSrcInfo) else "ip",
        "name": clean(info.server_name),
        "map": clean(info.map_name),
        "folder": clean(info.folder),
        "mode": clean(info.game),
        "players": info.player_count,
        "max": info.max_players,
        "bots": info.bot_count,
        "ping": round(info.ping * 1000, 1),
    }


def plural(count, word):
    return f"{count} {word}" + ("" if count == 1 else "s")


def status_for(served, answering, silent, list_ok):
    """
    The bot's Discord status as (status, text). "dnd" (red) only while the list itself cannot be reached at public_url;
    "online" (green) while a server on the list answers; "idle" (yellow) when nothing is on it. A server that does not
    answer is not on the list, so there is nothing to call unreachable. While the bot itself is down, Discord shows it
    offline (grey) on its own.
    """
    if not list_ok:
        return "dnd", "server list unreachable"
    if answering:
        return "online", "tracking " + plural(max(served, answering), "server")
    return "idle", "no servers to track"


async def notes_link(build):
    """
    (whether the site answered, the address of this build's patch notes or None). None while an admin has the automatic notes switched off,
    while there are none, and from a site that does not know the question: the announcement is then the one without a link.
    """
    try:
        timeout = aiohttp.ClientTimeout(total=LIST_CHECK_TIMEOUT)
        async with aiohttp.ClientSession(timeout=timeout) as session:
            async with session.get(NOTES_URL, params={"version": build}) as response:
                if response.status == 404:
                    return True, None
                if response.status != 200:
                    return False, None
                url = (await response.json()).get("url")
                return True, url if isinstance(url, str) and re.fullmatch(NOTES_LINK, url) else None
    except Exception:                                       # noqa: BLE001
        return False, None


async def list_reachable(settings):
    """Whether the list answers at public_url, the address players are given for it."""
    url = f"{settings.public_url.rstrip('/')}/v1/servers/{settings.gamedir}"
    try:
        timeout = aiohttp.ClientTimeout(total=LIST_CHECK_TIMEOUT)
        async with aiohttp.ClientSession(timeout=timeout) as session:
            async with session.get(url) as response:
                return response.status == 200
    except Exception:                                       # noqa: BLE001
        return False


def new_entry(host, port, source, open_=False):
    return {
        "host": host,
        "port": port,
        "address": f"{host}:{port}",
        "source": source,
        "open": open_,                                       # listed by a heartbeat without the key
        "added": time.time(),
        "seen": 0.0,
        "kind": "ip",                                        # overwritten by the first answer
        "name": "",
        "map": "",
        "folder": "",
        "mode": "",
        "players": 0,
        "max": 0,
        "bots": 0,
        "ping": 0.0,
    }


def secret_from_service(variable, credential):
    """
    A secret the service manager hands in instead of serverlist.cfg: the environment variable
    when it holds something, else the systemd credential of that name (LoadCredential= puts it
    in $CREDENTIALS_DIRECTORY). Empty when neither does.
    """
    value = os.environ.get(variable, "").strip()
    if value:
        return value
    folder = os.environ.get("CREDENTIALS_DIRECTORY", "")
    if folder and re.fullmatch(r"[A-Za-z0-9_.-]+", credential):
        try:
            return (Path(folder) / credential).read_text(encoding="utf-8").strip()
        except OSError:
            return ""
    return ""


class Settings:
    """serverlist.ini for the settings, serverlist.cfg for the two secrets (the Discord token may also come from the service)."""

    def __init__(self):
        ini = configparser.ConfigParser(interpolation=None)
        ini.read(INI, encoding="utf-8")
        secrets = configparser.ConfigParser(interpolation=None)
        secrets.read(SECRETS, encoding="utf-8")
        self.host = ini.get("http", "host", fallback="127.0.0.1").strip()
        self.port = ini.getint("http", "port", fallback=8081)
        self.public_url = ini.get("http", "public_url", fallback="https://havoc9.org/serverlist").strip()
        self.open_heartbeats = ini.getboolean("http", "open_heartbeats", fallback=True)
        # Which header names the visitor when a request reaches the list from this machine: x-real-ip (nginx sets it in every
        # location), cf-connecting-ip (a Cloudflare Tunnel's cloudflared), or none (the connection's own address).
        self.proxy_header = ini.get("http", "proxy_header", fallback="x-real-ip").strip().lower()
        self.gamedir = ini.get("list", "gamedir", fallback="ts").strip()
        self.poll_seconds = ini.getfloat("list", "poll_seconds", fallback=30.0)
        self.expire_seconds = ini.getfloat("list", "expire_seconds", fallback=300.0)
        self.probe_timeout = ini.getfloat("list", "probe_timeout", fallback=2.0)
        # what a heartbeat without the key may do (the key, servers.txt and Discord are not held to these)
        self.max_per_address = ini.getint("list", "max_per_address", fallback=8)
        self.max_open_servers = ini.getint("list", "max_open_servers", fallback=100)
        self.heartbeats_per_minute = ini.getint("http", "heartbeats_per_minute", fallback=60)
        self.guild_id = ini.get("discord", "guild_id", fallback="").strip()
        self.role_id = ini.get("discord", "role_id", fallback="").strip()
        self.build_file = ini.get("discord", "build_file", fallback="").strip()
        self.release_channel = ini.get("discord", "release_channel", fallback="").strip()
        self.release_image = ini.get("discord", "release_image", fallback="").strip()
        self.release_role = ini.get("discord", "release_role", fallback="").strip()
        self.scan_repo = ini.get("discord", "scan_repo", fallback="2cwldys/HAVOC-NINE").strip()
        if self.scan_repo and not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", self.scan_repo):
            sys.exit(f"scan_repo {self.scan_repo!r} in serverlist.ini is not owner/name")
        self.heartbeat_key = secrets.get("secrets", "heartbeat_key", fallback="").strip()
        self.discord_token = (secret_from_service("H9_DISCORD_TOKEN", "discord_token")
                              or secrets.get("secrets", "discord_token", fallback="").strip())
        if not GAMEDIR_RE.match(self.gamedir):
            sys.exit(f"gamedir {self.gamedir!r} in serverlist.ini is not a game folder name")
        if self.proxy_header not in ("x-real-ip", "cf-connecting-ip", "none"):
            sys.exit(f"proxy_header {self.proxy_header!r} in serverlist.ini must be x-real-ip, cf-connecting-ip or none")
        for name, value in (("max_per_address", self.max_per_address), ("max_open_servers", self.max_open_servers),
                            ("heartbeats_per_minute", self.heartbeats_per_minute)):
            if value < 1:
                sys.exit(f"{name} {value} in serverlist.ini must be 1 or more")
        if self.guild_id and not self.guild_id.isdigit():
            sys.exit(f"guild_id {self.guild_id!r} in serverlist.ini is not a number")
        if self.public_url and not self.public_url.startswith(("http://", "https://")):
            sys.exit(f"public_url {self.public_url!r} in serverlist.ini does not start with http:// or https://")


class Blacklist:
    """
    blacklisted.ini: the servers the list will not list. One entry to a line; ; or # starts a comment.

        203.0.113.7           every server at that address, on any port
        203.0.113.7:27016     that one server
        203.0.113.0/24        every address in a range (IPv4)
        fake.example.com      every server that host name stands for (host:port for just one of them)

    The file is read when the list starts and again whenever it changes, so an edit takes hold
    within poll_seconds, with no restart. A missing file blacklists nothing.
    """

    UNREAD = object()

    def __init__(self, path):
        self.path = path
        self.hosts = set()                                  # host names and IPv4 addresses, lower case: any port
        self.servers = set()                                # (host, port)
        self.nets = []                                      # IPv4 ranges
        self.stamp = self.UNREAD                            # the file as it was last read: (time, size), or None for no file
        self.refresh()

    def __len__(self):
        return len(self.hosts) + len(self.servers) + len(self.nets)

    @staticmethod
    def entry(text):
        """One line as ("host", name), ("server", (name, port)) or ("net", network). ValueError when it is none of them."""
        if "/" in text:
            net = ipaddress.ip_network(text, strict=False)
            if net.version != 4:
                raise ValueError("IPv4 ranges only")
            return "net", net
        host, _, port = text.partition(":")
        if not HOST_RE.match(host):
            raise ValueError("not a host name, an address or a range")
        host = host.lower()
        if IPV4_RE.match(host):
            host = str(ipaddress.IPv4Address(host))         # a ValueError for a malformed address
        if port == "":
            return "host", host
        if not (port.isdigit() and 0 < int(port) <= 65535):
            raise ValueError("bad port")
        return "server", (host, int(port))

    def refresh(self):
        """Reads the file again when it has changed. True when what it blacklists may be different now."""
        try:
            status = self.path.stat()
            stamp = (status.st_mtime_ns, status.st_size)
        except OSError:
            stamp = None
        if stamp == self.stamp:
            return False
        lines = []
        if stamp is not None:
            try:
                lines = self.path.read_text(encoding="utf-8").splitlines()
            except (OSError, UnicodeDecodeError) as exc:
                log(f"blacklisted.ini: not read, the entries from before stay: {exc}")
                return False
        first = self.stamp is self.UNREAD
        self.stamp = stamp
        hosts, servers, nets = set(), set(), []
        for number, line in enumerate(lines, 1):
            text = re.split(r"[;#]", line, maxsplit=1)[0].strip()
            if not text:
                continue
            try:
                kind, value = self.entry(text)
            except ValueError as exc:
                log(f"blacklisted.ini line {number}: skipped {text!r}: {exc}")
                continue
            if kind == "host":
                hosts.add(value)
            elif kind == "server":
                servers.add(value)
            else:
                nets.append(value)
        self.hosts, self.servers, self.nets = hosts, servers, nets
        if stamp is not None:
            log("blacklisted.ini: 1 entry" if len(self) == 1 else f"blacklisted.ini: {len(self)} entries")
        elif not first:
            log("blacklisted.ini is gone: nothing is blacklisted")
        return True

    def has_addresses(self):
        """Whether any entry is an address or a range, which a host name could stand for."""
        return bool(self.nets) or any(IPV4_RE.match(host) for host in self.hosts) \
            or any(IPV4_RE.match(host) for host, _ in self.servers)

    def match(self, host, port, addresses=()):
        """
        The entry that blacklists host:port, as that entry is written, or None. addresses are the
        IPv4 addresses the host name stands for, tried as well as the name itself.
        """
        for name in (host.lower(), *addresses):
            if (name, port) in self.servers:
                return f"{name}:{port}"
            if name in self.hosts:
                return name
            if self.nets:
                try:
                    address = ipaddress.IPv4Address(name)
                except ValueError:
                    continue
                for net in self.nets:
                    if address in net:
                        return str(net)
        return None


class ServerList:
    """The servers on the list, by "host:port"."""

    def __init__(self, settings, blacklist=None):
        self.settings = settings
        self.entries = {}
        self.first_poll = asyncio.Event()                   # set once every seed has been asked
        self.adding = 0                                     # keyless heartbeats whose query is out
        self.blacklist = Blacklist(BLACKLIST) if blacklist is None else blacklist
        self.refused = {}                                   # "host:port" -> when a blacklisted attempt was last written to the log

    async def addresses_of(self, host):
        """
        The IPv4 addresses a host stands for, so that a name cannot get round an address on the
        blacklist. An address stands for itself. A name that does not resolve stands for nothing.
        """
        try:
            return [str(ipaddress.IPv4Address(host))]
        except ValueError:
            pass
        try:
            found = await asyncio.get_running_loop().getaddrinfo(host, None, family=socket.AF_INET, type=socket.SOCK_DGRAM)
        except OSError:
            return []
        return sorted({info[4][0] for info in found})

    async def blacklisted(self, host, port):
        """The blacklisted.ini entry that names host:port, or None."""
        self.blacklist.refresh()
        if not len(self.blacklist):
            return None
        found = self.blacklist.match(host, port)
        if found or not self.blacklist.has_addresses():
            return found
        return self.blacklist.match(host, port, await self.addresses_of(host))

    def note_blacklisted(self, host, port, entry, source):
        """Writes a refusal to the log once in REFUSED_LOG_SECONDS for each address, so that a server that keeps sending heartbeats does not fill it."""
        now = time.monotonic()
        key = f"{host}:{port}"
        if len(self.refused) > 1000:
            self.refused.clear()
        if now - self.refused.get(key, -REFUSED_LOG_SECONDS) >= REFUSED_LOG_SECONDS:
            self.refused[key] = now
            log(f"refused {key} from {source}: blacklisted ({entry})")

    async def drop_blacklisted(self):
        """Takes off the servers the blacklist names now: the file may have changed since they got on."""
        self.blacklist.refresh()
        if not len(self.blacklist):
            return
        for key, entry in list(self.entries.items()):
            found = await self.blacklisted(entry["host"], entry["port"])
            if found:
                log(f"dropped {key}: blacklisted ({found})")
                self.entries.pop(key, None)

    def live(self, gamedir):
        """
        The servers in this game folder that answered their last query. A server that does not answer is not on the list, at
        once: it stays queried (a seed or a keyed one), or goes with its next heartbeat, and is back the moment it answers.
        """
        return [entry for entry in self.entries.values()
                if entry["folder"] == gamedir and entry["seen"] and entry.get("answering")]

    def standing(self, gamedir):
        """
        (served, answering, silent) for the Discord status: the servers the list serves now, which are the ones that answered
        their last query, and no silent ones: a server that does not answer is not on the list.
        """
        answering = len(self.live(gamedir))
        return answering, answering, 0

    def refusal(self, host, port, open_):
        """
        Why a heartbeat without the key may not put a new server at host:port on the list, or None.
        At most max_per_address of them from one address and max_open_servers in all. A server that
        is on the list already is refreshed whatever these say, and the key, servers.txt and Discord
        (open_ false) are not held to them.
        """
        if not open_ or f"{host}:{port}" in self.entries:
            return None
        opened = [entry for entry in self.entries.values() if entry["open"]]
        if sum(1 for entry in opened if entry["host"] == host) >= self.settings.max_per_address:
            return f"{host} has {self.settings.max_per_address} servers on the list; more need the heartbeat key"
        if len(opened) >= self.settings.max_open_servers:
            return "the list takes no more servers from heartbeats without the key"
        return None

    async def add(self, target, source, open_=False):
        """
        Query an address and list it when it answers from this game folder. open_ is true for a
        heartbeat without the key, which refusal() and MAX_OPEN_ADDS hold to limits. Returns
        (entry, None), or (None, reason) when it is refused.
        """
        host, port = target
        found = await self.blacklisted(host, port)
        if found:
            self.note_blacklisted(host, port, found, source)
            return None, BLACKLISTED
        reason = self.refusal(host, port, open_)
        if reason:
            return None, reason
        if open_:
            if self.adding >= MAX_OPEN_ADDS:
                return None, "the list is busy with other heartbeats; try again shortly"
            self.adding += 1
        try:
            info = await probe(target, self.settings.probe_timeout)
        finally:
            if open_:
                self.adding -= 1
        if info is None:
            return None, "no answer from that address"
        if info["folder"] != self.settings.gamedir:
            return None, f"it runs the {info['folder']!r} game folder, not {self.settings.gamedir!r}"
        address = f"{host}:{port}"
        if address not in self.entries:
            same = await self.same_server(host, port)
            if same:
                address = same
                host = self.entries[same]["host"]
        if address not in self.entries:
            reason = self.refusal(host, port, open_)         # the list changed while the query was out
            if reason:
                return None, reason
        entry = self.entries.get(address) or new_entry(host, port, source, open_)
        entry.update(info)
        entry["seen"] = time.time()
        entry["answering"] = True
        self.entries[address] = entry
        log(f"listed {address} ({entry['name']}, {entry['map']}) from {source}")
        return entry, None

    async def same_server(self, host, port):
        """
        The key of an entry that names this IPv4 address and port by a host name (servers.txt's
        havoc9.org:27015, say), so that a heartbeat from that server refreshes it instead of
        listing the server twice. None when there is none.
        """
        if not IPV4_RE.match(host):
            return None
        loop = asyncio.get_running_loop()
        for key, entry in list(self.entries.items()):
            if entry["port"] != port or IPV4_RE.match(entry["host"]):
                continue
            try:
                found = await loop.getaddrinfo(entry["host"], port, family=socket.AF_INET, type=socket.SOCK_DGRAM)
            except OSError:
                continue
            if any(info[4][0] == host for info in found):
                return key
        return None

    def remove(self, target):
        host, port = target
        return self.entries.pop(f"{host}:{port}", None) is not None

    def load_seeds(self, path):
        """
        servers.txt: one host:port per line, # for comments. They are queried on the first poll
        and listed once they answer.
        """
        if not path.exists():
            return 0
        count = 0
        for line in path.read_text(encoding="utf-8").splitlines():
            text = line.split("#", 1)[0].strip()
            if not text:
                continue
            try:
                host, port = parse_address(text)
            except ValueError as exc:
                log(f"servers.txt: skipped {text!r}: {exc}")
                continue
            found = self.blacklist.match(host, port)
            if found:
                log(f"servers.txt: skipped {text!r}: blacklisted ({found})")
                continue
            self.entries.setdefault(f"{host}:{port}", new_entry(host, port, "servers.txt"))
            count += 1
        return count

    async def poll(self):
        """Take off the servers the blacklist names, query every other listed server again, then take off the ones that have gone quiet."""
        await self.drop_blacklisted()
        keys = list(self.entries)
        targets = [(self.entries[key]["host"], self.entries[key]["port"]) for key in keys]
        infos = await asyncio.gather(*(probe(target, self.settings.probe_timeout) for target in targets))
        now = time.time()
        for key, info in zip(keys, infos):
            entry = self.entries.get(key)
            if entry is None:
                continue
            if info is not None:
                entry.update(info)
                entry["seen"] = now
                entry["answering"] = True
            else:
                if entry.get("answering"):
                    log(f"off the list: {key} does not answer")
                entry["answering"] = False
        for key, entry in list(self.entries.items()):
            if now - (entry["seen"] or entry["added"]) > self.settings.expire_seconds:
                log(f"dropped {key}: no answer for {self.settings.expire_seconds:g} s")
                del self.entries[key]
        self.first_poll.set()


def make_app(state, settings):
    app = web.Application()
    app["state"] = state
    app["settings"] = settings
    app["fails"] = {}                                       # address -> [wrong keys, when the window started]
    app["rates"] = {}                                       # address -> [heartbeats without the key, when the window started]
    # the .json list first: "{gamedir}" would otherwise take "ts.json" as a gamedir of its own and answer 404
    app.router.add_get("/v1/servers/{gamedir}.json", handle_list_json)
    app.router.add_get("/v1/servers/{gamedir}", handle_list)
    app.router.add_post("/v1/heartbeat", handle_heartbeat)
    return app


async def handle_list(request):
    """
    The engine's own list format: one "ip"/"gs" line per server, the # lines above each
    one ignored by the client (Documentation/protocol/http-server-list.md) but handed to a
    human reading this in a browser. mode and ping ride along in the comment for exactly
    that -- a plain-text line has no columns, so a page wanting them as actual fields
    (a table, not connect-address cards) wants handle_list_json below instead.
    """
    gamedir = request.match_info["gamedir"]
    if not GAMEDIR_RE.match(gamedir):
        raise web.HTTPNotFound()
    lines = [f"# H9 server list for {gamedir}, as of {time.strftime('%Y-%m-%d %H:%M:%S')}", ""]
    for entry in request.app["state"].live(gamedir):
        lines.append(f"# {entry['name']} | {entry['map']} | {entry['mode']} | "
                      f"{entry['players']}/{entry['max']} | {entry['ping']:g} ms")
        lines.append(f"{entry['kind']} {entry['address']}")
    return web.Response(text="\n".join(lines) + "\n", content_type="text/plain", charset="utf-8")


async def handle_list_json(request):
    """
    The same live list as handle_list, as actual fields instead of a comment a page would
    otherwise have to parse. One object per server:
        address   "host:port" -- what a client actually connects to
        kind      "gs" (GoldSrc: stock hlds, REHLDS) or "ip" (Source-format: Xash)
        name      the server's own hostname
        map       the loaded map's bare name (e.g. "h9_te_neuropolis") -- also the
                  thumbnail key Discord Rich Presence already uses for this same map
                  (cl_presence.c sends it straight as large_image), so a page can reuse
                  that convention: look up an image named after this value, fall back to
                  a generic one for any map that doesn't have one yet
        mode      "Match Mode", or "Siege" / "Siege n/m" while an objective round is live,
                  or a claimed mode's name while it runs ("Capture the Uplink", "Wave
                  Survival", "Mech Warrior") -- ts_matchmode.sma's own fw_gamedesc, not
                  derived or guessed here
        players   current player count, bots included
        max       the server's player slots
        bots      of "players", how many are bots
        ping_ms   this bot's own measured round-trip to the server, milliseconds -- a
                  rough distance indicator, not a given website visitor's actual ping
    """
    gamedir = request.match_info["gamedir"]
    if not GAMEDIR_RE.match(gamedir):
        raise web.HTTPNotFound()
    servers = [
        {
            "address": entry["address"],
            "kind": entry["kind"],
            "name": entry["name"],
            "map": entry["map"],
            "mode": entry["mode"],
            "players": entry["players"],
            "max": entry["max"],
            "bots": entry["bots"],
            "ping_ms": entry["ping"],
        }
        for entry in request.app["state"].live(gamedir)
    ]
    body = {
        "gamedir": gamedir,
        "generated": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "servers": servers,
    }
    return web.json_response(body)


def heartbeat_blocked(fails, address, now):
    """Whether an address has sent HEARTBEAT_FAILS wrong keys in the current window."""
    entry = fails.get(address)
    if entry and now - entry[1] > HEARTBEAT_WINDOW:
        del fails[address]
        entry = None
    return bool(entry) and entry[0] >= HEARTBEAT_FAILS


def heartbeat_failed(fails, address, now):
    """Counts one wrong key; returns the count in this window. The table stays small."""
    if len(fails) > 10000:
        for key in [k for k, v in fails.items() if now - v[1] > HEARTBEAT_WINDOW]:
            del fails[key]
    if len(fails) > 10000:
        fails.clear()
    entry = fails.setdefault(address, [0, now])
    entry[0] += 1
    return entry[0]


def heartbeat_rate_exceeded(rates, address, now, limit):
    """Counts one heartbeat without the key; true once the address has sent more than limit in the current window."""
    if len(rates) > 10000:
        for key in [k for k, v in rates.items() if now - v[1] > HEARTBEAT_RATE_WINDOW]:
            del rates[key]
    if len(rates) > 10000:
        rates.clear()
    entry = rates.get(address)
    if entry is None or now - entry[1] > HEARTBEAT_RATE_WINDOW:
        entry = rates[address] = [0, now]
    entry[0] += 1
    return entry[0] > limit


def client_address(request, header="x-real-ip"):
    """
    The address a request came from. Behind nginx (havoc9.org/deploy/nginx-setup.sh) every
    request reaches the list from this machine, and nginx names the real one in X-Real-IP; behind
    a Cloudflare Tunnel cloudflared does, and the one header to believe is CF-Connecting-IP (it
    forwards a visitor's own X-Real-IP untouched). The named header is believed only from this
    machine, and only when it holds exactly one valid address; header "none" believes none.
    """
    remote = request.remote or ""
    if header != "none" and remote in ("127.0.0.1", "::1", "::ffff:127.0.0.1"):
        real = request.headers.get(header, "").strip()
        try:
            return str(ipaddress.ip_address(real)) if real else remote
        except ValueError:
            return remote
    return remote


async def handle_heartbeat(request):
    """
    POST /v1/heartbeat. With the key ({"key": ..., "address": "host:port"}): any address. Without
    one ({"port": 27015}, as h9_heartbeat.ps1 sends it): the server it comes from, by the address
    it comes from and the port it names, unless open_heartbeats = 0 in serverlist.ini. Either
    way the server is listed only once it answers a query from this game folder. Without the key a
    heartbeat is also held to heartbeats_per_minute for its address (429 past it), and may list
    only max_per_address servers from its address and max_open_servers in all (422 past them). An
    address that blacklisted.ini names is refused with 403, with or without the key.
    """
    settings = request.app["settings"]
    fails = request.app["fails"]
    now = time.monotonic()
    sender = client_address(request, settings.proxy_header)
    if heartbeat_blocked(fails, sender, now):
        return web.json_response({"ok": False, "error": "too many wrong keys from this address; wait"},
                                 status=429, headers={"Retry-After": str(HEARTBEAT_WINDOW)})
    try:
        body = await request.json()
    except ValueError:
        return web.json_response({"ok": False, "error": "the body is not JSON"}, status=400)
    if not isinstance(body, dict):
        return web.json_response({"ok": False, "error": "the body is not an object"}, status=400)
    given = str(body.get("key", "")).encode("utf-8")
    wanted = settings.heartbeat_key.encode("utf-8")
    keyed = bool(given) and bool(wanted) and hmac.compare_digest(given, wanted)
    if (given and not keyed) or (not given and not settings.open_heartbeats):
        count = heartbeat_failed(fails, sender, now)
        if count == 1 or count == HEARTBEAT_FAILS:
            log(f"heartbeat from {sender} refused: wrong or missing key"
                + (f" ({count} in {HEARTBEAT_WINDOW} s: refused for the rest of that time)" if count == HEARTBEAT_FAILS else ""))
        return web.json_response({"ok": False, "error": "wrong or missing key"}, status=401)
    if keyed:
        try:
            target = parse_address(str(body.get("address", "")))
        except ValueError as exc:
            return web.json_response({"ok": False, "error": str(exc)}, status=400)
    else:
        if not IPV4_RE.match(sender):
            return web.json_response({"ok": False, "error": "a heartbeat without the key comes over IPv4"}, status=400)
        try:
            if body.get("address"):
                host, port = parse_address(str(body["address"]))
                if host != sender:
                    return web.json_response({"ok": False, "error": "a heartbeat without the key lists only the address it comes from"}, status=403)
            else:
                port = int(body.get("port", DEFAULT_PORT))
                if not 0 < port <= 65535:
                    raise ValueError(f"bad port {port}")
        except (TypeError, ValueError) as exc:
            return web.json_response({"ok": False, "error": str(exc)}, status=400)
        target = (sender, port)
    if not keyed and heartbeat_rate_exceeded(request.app["rates"], sender, now, settings.heartbeats_per_minute):
        count = request.app["rates"][sender][0]
        if count == settings.heartbeats_per_minute + 1:
            log(f"heartbeat from {sender} refused: more than {settings.heartbeats_per_minute} in {HEARTBEAT_RATE_WINDOW} s")
        return web.json_response({"ok": False, "error": "too many heartbeats from this address; wait"},
                                 status=429, headers={"Retry-After": str(HEARTBEAT_RATE_WINDOW)})
    if body.get("closing") is True:
        # the server says it is shutting down: off the list at once (the next query would find it gone, and so would a crash)
        gone = request.app["state"].remove(target)
        if gone:
            log(f"off the list: {target[0]}:{target[1]} said it is closing")
        return web.json_response({"ok": True, "closed": bool(gone)})
    entry, reason = await request.app["state"].add(target, f"heartbeat from {sender}", open_=not keyed)
    if entry is None:
        return web.json_response({"ok": False, "error": reason}, status=403 if reason == BLACKLISTED else 422)
    return web.json_response({"ok": True, "address": entry["address"], "name": entry["name"]})


def register_commands(tree, state, settings):
    import discord
    from discord import app_commands

    def shown(text):
        """A server's own text as it goes into a Discord message: no markdown, no mentions."""
        return discord.utils.escape_markdown(discord.utils.escape_mentions(str(text or "")))

    def may_change_list(interaction):
        user = interaction.user
        if not hasattr(user, "roles"):                      # a DM: there is no server role to check
            return False
        if settings.role_id:
            return any(str(role.id) == settings.role_id for role in user.roles)
        return user.guild_permissions.manage_guild

    @tree.command(name="servers", description="The servers on the H9 list right now")
    async def servers(interaction):
        entries = state.live(settings.gamedir)[:MAX_LISTED]
        if not entries:
            text = "No server on the list answers right now."
        else:
            text = "\n".join(f"**{shown(e['name'])}** | {shown(e['map'])} | {e['players']}/{e['max']} | `{e['address']}`"
                             for e in entries)
        await interaction.response.send_message(text)

    @tree.command(name="addserver", description="Add a server to the list. It must answer a query.")
    @app_commands.describe(address="host:port, for example 192.0.2.10:27015")
    async def addserver(interaction, address: str):
        if not may_change_list(interaction):
            await interaction.response.send_message(
                "Changing the list needs the list role, or Manage Server.", ephemeral=True)
            return
        try:
            target = parse_address(address)
        except ValueError as exc:
            await interaction.response.send_message(str(exc), ephemeral=True)
            return
        await interaction.response.defer(ephemeral=True)
        entry, reason = await state.add(target, f"Discord {interaction.user}")
        if entry is None:
            await interaction.followup.send(f"Not added: {reason}.", ephemeral=True)
        else:
            tag = " (GoldSrc)" if entry["kind"] == "gs" else ""
            await interaction.followup.send(f"Listed {entry['address']} ({shown(entry['name'])}){tag}.", ephemeral=True)

    @tree.command(name="removeserver", description="Take a server off the list")
    @app_commands.describe(address="host:port, as /servers shows it")
    async def removeserver(interaction, address: str):
        if not may_change_list(interaction):
            await interaction.response.send_message(
                "Changing the list needs the list role, or Manage Server.", ephemeral=True)
            return
        try:
            target = parse_address(address)
        except ValueError as exc:
            await interaction.response.send_message(str(exc), ephemeral=True)
            return
        shown = f"{target[0]}:{target[1]}"
        text = f"Removed {shown}." if state.remove(target) else f"{shown} is not on the list."
        await interaction.response.send_message(text, ephemeral=True)


def make_bot(state, settings):
    try:
        import discord
        from discord import app_commands
    except ImportError as exc:
        sys.exit(f"discord_token is set, but discord.py is not installed: {exc}\n"
                 f"  pip install -r requirements.txt")

    def release_embed(build, notes=None, posted=None, scan=None, page=None):
        """
        The release announcement. In here rather than at module level because discord.py is
        imported in this function on purpose: without a token the list runs on its own and the
        library need not be installed at all, so nothing outside this scope may name discord.
        """
        # The title carries the link, so the body says the one thing a reader needs and stops.
        embed = discord.Embed(
            title=f"HAVOC 9  {build}",
            description="A new version is available." + (f"\n[Read the patch notes]({notes})" if notes else "")
            + (f"\n[See the malware scan]({page})" if page else ""),
            colour=H9_ORANGE,
            url="https://havoc9.org/downloads/",
        )

        if settings.release_image:
            # Missing or unreachable: Discord drops the image and the embed still reads
            # correctly, so this is safe to set before the artwork exists.
            embed.set_image(url=settings.release_image)
        if scan:
            # The result of the ClamAV run on GitHub. An embed has one large picture, at its foot; where
            # release_image has that place, the badge goes to the small one beside the text. A picture
            # opens as a picture, so the run's own page is a line of the text (page).
            (embed.set_thumbnail if settings.release_image else embed.set_image)(url=scan_badge(scan))

        # No footer text: the site name added nothing the linked title does not already say.
        # The timestamp stands on its own, where Discord shows it in each reader's own clock.
        embed.timestamp = datetime.fromtimestamp(posted, timezone.utc) if posted else datetime.now(timezone.utc)
        return embed

    class ListBot(discord.Client):
        def __init__(self):
            # no message of the bot pings anyone
            super().__init__(intents=discord.Intents.default(), allowed_mentions=discord.AllowedMentions.none())
            self.tree = app_commands.CommandTree(self)
            self.shown = None                               # the (status, text) Discord shows now
            self.list_ok = True                             # the last public_url check; true when there is none
            self.status_task = None
            self.bio_build = None                           # the build the bot's About Me names now
            self.announced = read_announced()               # the build the last announcement named, or None
            self.notes_tries = 0                            # how often the site did not answer about its patch notes
            self.scan_looked = None                         # when GitHub was last asked about the post's ClamAV run
            register_commands(self.tree, state, settings)

        async def setup_hook(self):
            if settings.guild_id:
                guild = discord.Object(id=int(settings.guild_id))
                self.tree.copy_global_to(guild=guild)
                try:
                    await self.tree.sync(guild=guild)
                except discord.Forbidden:
                    # the bot is not in that server yet (or was invited without applications.commands):
                    # the commands go everywhere the bot is, and the list keeps running
                    log(f"Discord: no access to the server guild_id {settings.guild_id} names (invite the bot there, "
                        f"with the applications.commands scope); the commands are registered globally instead")
                    self.tree.clear_commands(guild=guild)
                    await self.tree.sync()
            else:
                await self.tree.sync()
            self.status_task = asyncio.create_task(self.keep_status())

        async def on_ready(self):
            log(f"Discord: online as {self.user}")
            self.shown = None                               # a new session starts with no status: send it again

        async def keep_status(self):
            """
            Keeps the bot's status in step with the list (status_for): looked at every
            STATUS_SECONDS, sent to Discord only when it changes. The first one waits for the
            first poll, so seeds that have not been asked yet are not shown as unreachable.
            """
            await self.wait_until_ready()
            await state.first_poll.wait()
            checked = None
            while not self.is_closed():
                try:
                    if settings.public_url and (checked is None or time.monotonic() - checked >= LIST_CHECK_SECONDS):
                        self.list_ok = await list_reachable(settings)
                        checked = time.monotonic()
                    wanted = status_for(*state.standing(settings.gamedir), self.list_ok)
                    build = served_build(settings)
                    if build and build != self.bio_build:
                        await self.set_bio(build)                   # About Me only: the status line stays as it was
                    if build:
                        await self.note_build(build)                # and once, in the channel, when it changes
                    await self.note_scan()                          # and that post gets its ClamAV badge when the scan is done
                    if wanted != self.shown:
                        await self.change_presence(status=discord.Status(wanted[0]),
                                                   activity=discord.CustomActivity(name=wanted[1]))
                        self.shown = wanted
                        log(f"Discord: status {wanted[0]}, {wanted[1]!r}")
                except Exception as exc:                    # noqa: BLE001
                    log(f"Discord: status not changed: {exc}")
                await asyncio.sleep(STATUS_SECONDS)

        async def set_bio(self, build):
            """The bot's About Me: the H9XASH build the site hands out. Tried again next time when it fails."""
            try:
                app = await self.application_info()
                await app.edit(description=f"The H9 server list for HAVOC 9: every H9 game server, live. "
                                           f"Serving H9XASH {build}: https://havoc9.org/downloads/")
                self.bio_build = build
                log(f"Discord: About Me now names H9XASH {build}")
            except Exception as exc:                        # noqa: BLE001
                log(f"Discord: About Me not changed: {exc}")

        async def note_build(self, build):
            """
            One embed in release_channel the first time a new build is seen being served.

            It follows the same file the bio does, which is the point: that file is written when
            the site is actually handing the build out, so the announcement cannot run ahead of
            the release. On 2026-11-19 the 1.68 package built, uploaded every file and was then
            refused by the host, and nothing anywhere said so -- the bio simply stayed on 1.66.
            An announcement driven from the sending end would have claimed 1.68 was out.
            """
            if self.announced is None:
                # First run on this host. Learn what is being served now and say nothing: the
                # alternative is announcing a release that happened before any of this existed.
                self.announced = build
                write_announced(build)
                log(f"Discord: release announcements start from H9XASH {build}")
                return

            if already_told(build, self.announced):
                return

            if not settings.release_channel:
                self.announced = build                      # no channel set: follow the build quietly
                write_announced(build)
                return

            answered, notes = await notes_link(build)
            if not (answered and notes) and self.notes_tries < NOTES_TRIES:
                self.notes_tries += 1                       # a delivery restarts the site, and its new notes come with that: ask again at the next look
                return
            self.notes_tries = 0

            try:
                channel = self.get_channel(int(settings.release_channel))
                if channel is None:                         # not in the cache (uncommon): ask for it
                    channel = await self.fetch_channel(int(settings.release_channel))
                # The role ping, if one is configured. The client is built with
                # AllowedMentions.none() so that nothing the bot repeats can ping anybody; this
                # one message carries its own permission, naming only that role.
                content = None
                mentions = discord.AllowedMentions.none()
                if settings.release_role.isdigit():
                    content = "<@&" + settings.release_role + ">"
                    mentions = discord.AllowedMentions(
                        everyone=False, users=False, roles=[discord.Object(id=int(settings.release_role))]
                    )
                posted = int(time.time())
                message = await channel.send(content=content, embed=release_embed(build, notes, posted), allowed_mentions=mentions)
                # Recorded only after the send worked, so a Discord outage retries next tick
                # instead of losing the announcement.
                self.announced = build
                write_announced(build)
                self.scan_looked = None
                write_scan(scan_to_follow(settings, build, notes, posted, channel.id, message.id))
                log(f"Discord: announced H9XASH {build} in {settings.release_channel}"
                    + (f", pinging role {settings.release_role}" if settings.release_role.isdigit() else ""))
            except Exception as exc:                        # noqa: BLE001
                log(f"Discord: release not announced: {exc}")

        async def note_scan(self):
            """
            The ClamAV badge of the last announcement: the same post, edited when GitHub's run for the
            build's commit is done. Until then, and when there is no such run, the post stays as it was
            sent. A failed run is looked at again, since it can be started once more and pass.
            """
            scan = read_scan()
            if not scan or not settings.scan_repo:
                return
            age = time.time() - scan["posted"]
            if age > SCAN_DAYS * 86400:
                write_scan(None)
                return
            now = time.monotonic()
            if self.scan_looked is not None and now - self.scan_looked < (SCAN_EVERY if age < 3600 else SCAN_LATER):
                return
            self.scan_looked = now
            found = await scan_result(settings.scan_repo, scan["commit"])
            if not found or found[0] == scan["shown"]:
                return
            result, page = found
            try:
                channel = self.get_channel(scan["channel"]) or await self.fetch_channel(scan["channel"])
                await channel.get_partial_message(scan["message"]).edit(
                    embed=release_embed(scan["build"], scan["notes"], scan["posted"], result, page))
            except discord.NotFound:
                write_scan(None)                            # the post was deleted
                return
            except Exception as exc:                        # noqa: BLE001
                log(f"Discord: ClamAV badge not shown: {exc}")
                return
            write_scan(None if result == "passed" else dict(scan, shown=result))
            log(f"Discord: the announcement of H9XASH {scan['build']} now says ClamAV {result}")

    return ListBot()


def served_build(settings):
    """
    The H9XASH build the site hands out, from build_file in serverlist.ini (on havoc9.org's host the
    site's file downloads/.build, which a delivery writes), or None: no file, or not a build number.
    A patch's letter comes with it, 1.75b: release.json beside that file has it, for the build it names.
    """
    if not settings.build_file:
        return None
    try:
        with open(settings.build_file, encoding="ascii", errors="replace") as f:
            text = f.readline().strip()
    except OSError:
        return None
    return text + patch_letter(settings.build_file, text) if re.fullmatch(r"[0-9][A-Za-z0-9._-]{0,31}", text) else None


def patch_letter(build_file, build):
    """The letter of the patch this build has had since it came out ("b" of 1.75b), or "" (tools/patch-letter.mjs in the game's repository)."""
    try:
        release = json.loads(Path(build_file).with_name("release.json").read_text(encoding="ascii", errors="replace"))
    except (OSError, ValueError):
        return ""
    if not isinstance(release, dict) or release.get("build") != build:
        return ""                                           # a delivery writes .build first: this letter is the build's before
    letter = release.get("patch")
    return letter if isinstance(letter, str) and re.fullmatch(r"[a-z]", letter) else ""


def already_told(build, announced):
    """Whether this needs no announcement: it was the last one, or it is that patch's own build without the letter."""
    return build == announced or bool(re.fullmatch(re.escape(build) + r"[a-z]", announced))


def read_announced():
    """The build the last release announcement named, or None when there has never been one."""
    try:
        return ANNOUNCED.read_text(encoding="ascii", errors="replace").strip() or None
    except OSError:
        return None


def write_announced(build):
    """Record it, atomically. A failure here is logged and otherwise ignored: the worst it can
    do is let one release be announced twice, which is better than the list going down over it."""
    try:
        tmp = ANNOUNCED.with_suffix(".tmp")
        tmp.write_text(build + "\n", encoding="ascii")
        tmp.replace(ANNOUNCED)
    except OSError as exc:
        log(f"Discord: {ANNOUNCED.name} not written ({exc}); this release may be announced again")



def build_commit(build_file, build):
    """The commit this build was made from, or None: .commit beside the build's file, "1.75b <40 hex digits>", written by the delivery that brought it."""
    try:
        text = Path(build_file).with_name(".commit").read_text(encoding="ascii", errors="replace").split()
    except (OSError, ValueError):
        return None
    return text[1] if len(text) == 2 and text[0] == build and re.fullmatch(r"[0-9a-f]{40}", text[1]) else None


def scan_to_follow(settings, build, notes, posted, channel, message):
    """What note_scan needs to know about a post, or None when the build names no commit: there is no scan to show then."""
    commit = build_commit(settings.build_file, build) if settings.build_file and settings.scan_repo else None
    return commit and {"build": build, "commit": commit, "notes": notes, "posted": posted,
                       "channel": channel, "message": message, "shown": ""}


def read_scan():
    """The post that waits for its ClamAV result, or None. announce-release.py writes this file too, so it is read at every look."""
    try:
        scan = json.loads(SCAN.read_text(encoding="ascii", errors="replace"))
        return {"build": str(scan["build"]), "commit": str(scan["commit"]), "notes": scan["notes"] or None, "posted": int(scan["posted"]),
                "channel": int(scan["channel"]), "message": int(scan["message"]), "shown": str(scan["shown"])}
    except (OSError, ValueError, TypeError, KeyError):
        return None


def write_scan(scan):
    """Record it, or with None forget it. A failure costs the badge and nothing else."""
    try:
        if not scan:
            SCAN.unlink(missing_ok=True)
            return
        tmp = SCAN.with_suffix(".tmp")
        tmp.write_text(json.dumps(scan) + "\n", encoding="ascii")
        tmp.replace(SCAN)
    except OSError as exc:
        log(f"Discord: {SCAN.name} not written ({exc})")


def scan_of(answer, repo, commit):
    """
    ("passed" or "failed", the address of that run's page) or None (still running, or no such run) from GitHub's list of the ClamAV runs of one commit. The newest
    run of each kind counts, the push's and the pull request's, and one that failed outweighs one that passed. A run
    that was called off says nothing.
    """
    newest = {}
    for run in answer.get("workflow_runs", []):
        if (run.get("head_sha") != commit or run.get("event") not in ("push", "pull_request")
                or run.get("conclusion") in ("cancelled", "skipped", "neutral", "stale")
                or ((run.get("head_repository") or {}).get("full_name") or "").lower() != repo.lower()):
            continue
        if run["event"] not in newest or run["id"] > newest[run["event"]]["id"]:
            newest[run["event"]] = run
    if not newest or any(run.get("status") != "completed" for run in newest.values()):
        return None
    failed = [run["id"] for run in newest.values() if run.get("conclusion") != "success"]
    shown = max(failed or [run["id"] for run in newest.values()])
    return "failed" if failed else "passed", f"https://github.com/{repo}/actions/runs/{shown}"


async def scan_result(repo, commit):
    """What scan_of makes of GitHub's answer; None too when GitHub does not answer."""
    try:
        timeout = aiohttp.ClientTimeout(total=LIST_CHECK_TIMEOUT)
        headers = {"Accept": "application/vnd.github+json", "User-Agent": "H9-serverlist"}
        async with aiohttp.ClientSession(timeout=timeout, headers=headers) as session:
            async with session.get(SCAN_API.format(repo=repo), params={"head_sha": commit, "per_page": "30"}) as response:
                if response.status != 200:
                    log(f"ClamAV result: GitHub answered {response.status}")
                    return None
                return scan_of(await response.json(), repo, commit)
    except Exception as exc:                                # noqa: BLE001
        log(f"ClamAV result: no answer from GitHub ({type(exc).__name__})")
        return None


# the bug on the badge: drawn for it, white on the badge's grey
SCAN_BUG = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="2.2" stroke-linecap="round">\
<path d="M8.5 6.5a3.5 3.5 0 0 1 7 0z" fill="#fff"/>\
<path d="M12 9.5c-3.600 0-5.200 2-5.200 5.500s2 6.500 5.200 6.500 5.200-3 5.200-6.500-1.600-5.500-5.200-5.500z" fill="#fff" stroke="none"/>\
<path d="M9 3 7.500 1.500M15 3l1.500-1.500M6.500 11.500 3 9.500M6 15H2M6.500 18.500 3.500 21M17.500 11.500 21 9.500M18 15h4M17.500 18.500l3 2.500"/></svg>"""


def scan_badge(result):
    """The badge's address: a PNG, as Discord shows no SVG, from shields.io."""
    logo = quote("data:image/svg+xml;base64," + base64.b64encode(SCAN_BUG.encode("ascii")).decode("ascii"), safe="")
    look = "passed-brightgreen" if result == "passed" else "failed-red"
    return f"https://raster.shields.io/badge/ClamAV-{look}.png?logo={logo}"


async def poll_forever(state):
    while True:
        await state.poll()
        await asyncio.sleep(state.settings.poll_seconds)


async def main():
    settings = Settings()
    state = ServerList(settings)
    state.load_seeds(SEEDS)
    if not settings.heartbeat_key:
        log("no heartbeat_key in serverlist.cfg: heartbeats are refused until there is one")
    runner = web.AppRunner(make_app(state, settings))
    await runner.setup()
    await web.TCPSite(runner, settings.host, settings.port).start()
    log(f"list on http://{settings.host}:{settings.port}/v1/servers/{settings.gamedir}")
    tasks = [asyncio.create_task(poll_forever(state))]
    if settings.discord_token:
        bot = make_bot(state, settings)
        tasks.append(asyncio.create_task(bot.start(settings.discord_token)))
    else:
        log("Discord is off: no discord_token in serverlist.cfg, H9_DISCORD_TOKEN or a service credential")
    try:
        await asyncio.gather(*tasks)
    finally:
        await runner.cleanup()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        log("stopped")
