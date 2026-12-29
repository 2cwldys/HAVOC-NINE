"""Install, remove, start, stop and status of the local model: llama.cpp's server and one small model, both at fixed versions whose
SHA256 is written here. Everything goes into this tool's own folder; nothing needs administrator rights.

The model server listens on 127.0.0.1 only, asks for a key made at each start, and is told to stay off the network (--offline).
ASCII only.
"""
from __future__ import annotations

import hashlib
import http.client
import os
import platform
import secrets
import shutil
import signal
import subprocess
import sys
import tarfile
import tempfile
import time
import urllib.request
import zipfile
from pathlib import Path

from core.paths import TOOL, data_dir, home, read_json, write_json

USER_AGENT = "cvar-agent-installer/1.0"
BUILD = "b13368"                                    # llama.cpp release v1.2.0
RUNTIME_BASE = "https://github.com/ggml-org/llama.cpp/releases/download/%s/" % BUILD
RUNTIME_FILES = {
    ("windows", "x64"): ("llama-b13368-bin-win-cpu-x64.zip", 27446602, "6ddc1b22f4d41c191097cb1474e6ccc64d76f006c2b178cb04c61e64cddc103f"),
    ("windows", "arm64"): ("llama-b13368-bin-win-cpu-arm64.zip", 15285060,
                           "657c75770f99e64ad1be8714244af0889e68fa77cb12fc080867e497286c7598"),
    ("linux", "x64"): ("llama-b13368-bin-ubuntu-x64.tar.gz", 24501903, "20bc773e5520fd593df1cd7f51d9845f4b7e565296fbda940db739727358ba83"),
    ("linux", "arm64"): ("llama-b13368-bin-ubuntu-arm64.tar.gz", 19904357,
                         "d8d87879ea308f4f3e6bfcd2ed2b913e39da20d1da890958607be6aa51494580"),
}
MODEL = {
    "name": "nomic-embed-text v1.5 (Q8_0)",
    "file": "nomic-embed-text-v1.5.Q8_0.gguf",
    "url": "https://huggingface.co/nomic-ai/nomic-embed-text-v1.5-GGUF/resolve/0188c9bf409793f810680a5a431e7b899c46104c/"
           "nomic-embed-text-v1.5.Q8_0.gguf",
    "size": 146146432,
    "sha256": "3e24342164b3d94991ba9692fdc0dd08e3fd7362e0aacc396a9a5c54a544c3b7",
}
MODEL_PORT, WEB_PORT = 8177, 8178


def platform_key():
    system = {"win32": "windows", "linux": "linux"}.get(sys.platform)
    machine = {"amd64": "x64", "x86_64": "x64", "arm64": "arm64", "aarch64": "arm64"}.get(platform.machine().lower())
    return (system, machine) if system and machine else None


def mb(n: int) -> str:
    return "%.0f MB" % (n / 1e6) if n < 1e9 else "%.2f GB" % (n / 1e9)


# ------------------------------------------------------------------------------------------------ install / remove
def installed() -> list:
    """The files install made, relative to the tool's folder."""
    got = read_json(home() / "data" / "installed.json", {})
    return list(got.get("files", [])) if isinstance(got, dict) else []


def _record(rels: list) -> None:
    files = installed()
    files += [r for r in rels if r not in files]
    write_json(data_dir() / "installed.json", {"files": files})


def file_sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def fetch(source, dest: Path, size: int, sha256: str, say=print) -> None:
    """Copies `source` (a URL, or a file already downloaded) to dest, keeping it only when size and SHA256 are the pinned ones."""
    dest.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(source, Path):
        stream = open(source, "rb")
    else:
        stream = urllib.request.urlopen(urllib.request.Request(source, headers={"User-Agent": USER_AGENT}), timeout=60)
    fd, tmp = tempfile.mkstemp(dir=str(dest.parent), prefix=".part_", suffix=".tmp")
    try:
        h, got, shown = hashlib.sha256(), 0, 0
        with stream, os.fdopen(fd, "wb") as out:
            while True:
                block = stream.read(1 << 20)
                if not block:
                    break
                got += len(block)
                if got > size:
                    raise ValueError("%s is larger than it should be; not kept" % dest.name)
                h.update(block)
                out.write(block)
                if got * 10 // size > shown:
                    shown = got * 10 // size
                    say("  %s  %d%%" % (dest.name, shown * 10))
        if got != size or h.hexdigest() != sha256:
            raise ValueError("%s does not match its pinned size and SHA256 (got %d bytes, %s); not kept" % (dest.name, got, h.hexdigest()))
        os.replace(tmp, str(dest))
    finally:
        try:
            os.unlink(tmp)
        except OSError:
            pass


def safe_name(member: str) -> list:
    """The parts of an archive member's path; refuses one that could leave the folder."""
    name = member.rstrip("/")
    parts = name.split("/")
    if not name or name.startswith("/") or "\\" in name or ":" in name or any(p in ("", ".", "..") for p in parts):
        raise ValueError("the archive holds a path that is not allowed: %r" % member)
    return parts


def extract(archive: Path, into: Path) -> list:
    """Unpacks into `into` (made new); no links are made. Returns the files, relative to `into`."""
    members = {}                                    # path -> ("file", opener) or ("link", target path)
    if archive.name.endswith(".zip"):
        pack = zipfile.ZipFile(archive)
        for info in pack.infolist():
            if not info.is_dir():
                members["/".join(safe_name(info.filename))] = ("file", lambda i=info: pack.open(i))
    else:
        pack = tarfile.open(archive, "r:gz")
        for m in pack.getmembers():
            if m.isdir():
                continue
            parts = safe_name(m.name)
            if m.isfile():
                members["/".join(parts)] = ("file", lambda i=m: pack.extractfile(i))
            elif m.issym() and "/" not in m.linkname and m.linkname not in ("", ".", ".."):
                members["/".join(parts)] = ("link", "/".join(parts[:-1] + [m.linkname]))
            else:
                raise ValueError("the archive holds something that is not a plain file: %s" % m.name)
    with pack:
        tops = {p.split("/")[0] for p in members if "/" in p}
        strip = len(tops) == 1 and all("/" in p for p in members)
        made = []
        into.mkdir(parents=True)
        for path, (kind, what) in sorted(members.items()):
            for _ in range(8):                      # a link to a link: the file at the end of it is copied under the link's name
                if kind != "link":
                    break
                if what not in members:
                    raise ValueError("the archive holds a link that leads nowhere: %s" % path)
                kind, what = members[what]
            if kind != "file":
                raise ValueError("the archive's links go round in a circle: %s" % path)
            rel = path.split("/", 1)[1] if strip else path
            target = into.joinpath(*rel.split("/"))
            target.parent.mkdir(parents=True, exist_ok=True)
            with what() as src, open(target, "xb") as out:
                shutil.copyfileobj(src, out)
            if os.name != "nt":
                os.chmod(target, 0o755)
            made.append(rel)
    return made


def runtime_dir() -> Path:
    return home() / "runtime" / ("llama-" + BUILD)


def server_exe() -> Path:
    return runtime_dir() / ("llama-server.exe" if os.name == "nt" else "llama-server")


def model_path() -> Path:
    return home() / "models" / MODEL["file"]


def install(yes: bool = False, from_dir: str = "", say=print, ask=input, artifacts=None) -> int:
    """artifacts: (runtime (name, size, sha), model dict) in place of the pinned ones, for tests."""
    key = platform_key()
    runtime = artifacts[0] if artifacts else RUNTIME_FILES.get(key)
    model = artifacts[1] if artifacts else MODEL
    if runtime is None:
        say("No runtime is pinned for this system (Windows and Linux, x64 and arm64, are). The search by words still works without it.")
        return 1
    want = []
    if not server_exe().is_file():
        want.append(("runtime: llama.cpp %s, MIT licence" % BUILD, RUNTIME_BASE + runtime[0], runtime[0], runtime[1], runtime[2]))
    model_dest = home() / "models" / model["file"]
    if not (model_dest.is_file() and model_dest.stat().st_size == model["size"]):
        want.append(("model: %s, Apache 2.0 licence" % model["name"], model["url"], model["file"], model["size"], model["sha256"]))
    if not want:
        say("Already installed. (remove, then install, gets it again.)")
        return 0
    total = sum(w[3] for w in want)
    say("To be downloaded into %s:" % home())
    for what, url, name, size, _ in want:
        say("  %s\n    %s  (%s)" % (what, url, mb(size)))
    say("In all %s; about %s on disk. The model needs about 500 MB of free memory to run." % (mb(total), mb(total + 80_000_000)))
    free = shutil.disk_usage(str(home())).free
    if free < total + 500_000_000:
        say("Not enough free space there (%s free)." % mb(free))
        return 1
    if not yes:
        try:
            answer = ask("Type yes to download: ")
        except EOFError:
            answer = ""
        if answer.strip().lower() != "yes":
            say("Nothing downloaded.")
            return 1
    for what, url, name, size, sha in want:
        source = url
        if from_dir and (Path(from_dir) / name).is_file():
            source = Path(from_dir) / name
            say("using the copy in %s" % from_dir)
        if name == model["file"]:
            fetch(source, model_dest, size, sha, say)
            _record(["models/" + name, "models/meaning.bin"])        # the second is made by start
        else:
            dest = home() / "data" / "downloads" / name
            fetch(source, dest, size, sha, say)
            tmp = home() / "runtime" / (".new-" + secrets.token_hex(4))
            try:
                made = extract(dest, tmp)
                os.rename(str(tmp), str(runtime_dir()))
            finally:
                shutil.rmtree(str(tmp), ignore_errors=True)
                dest.unlink()
            _record(["runtime/llama-%s/%s" % (BUILD, rel) for rel in made])
    say("Installed. Start it with start; stop it with stop.")
    return 0


def remove(say=print) -> int:
    """Stops what runs, then deletes the files install made and the folders that are then empty. Backups and settings stay."""
    stop(say)
    base = home()
    folders = set()
    count = 0
    for rel in installed():
        parts = rel.split("/")
        if parts[0] not in ("runtime", "models") or ".." in parts:
            continue
        path = base.joinpath(*parts)
        try:
            path.unlink()
            count += 1
        except FileNotFoundError:
            pass
        for i in range(1, len(parts)):
            folders.add(base.joinpath(*parts[:i]))
    folders.add(base / "data" / "downloads")
    for folder in sorted(folders, key=lambda p: -len(p.parts)):
        try:
            folder.rmdir()                          # only an empty folder goes
        except OSError:
            pass
    try:
        (base / "data" / "installed.json").unlink()
    except FileNotFoundError:
        pass
    say("Removed %d installed files. Your settings, logs and config backups are still in %s." % (count, base / "data"))
    return 0


# ------------------------------------------------------------------------------------------------ processes
if os.name == "nt":
    import ctypes
    from ctypes import wintypes

    _k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    _k32.OpenProcess.restype = wintypes.HANDLE
    _k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    _k32.CloseHandle.argtypes = [wintypes.HANDLE]
    _k32.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    _k32.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)] * 4
    _k32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    _k32.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]
    _k32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]

    def _describe(handle):
        code = wintypes.DWORD()
        if not _k32.GetExitCodeProcess(handle, ctypes.byref(code)) or code.value != 259:      # 259: still running
            return None
        buf, size = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
        times = [wintypes.FILETIME() for _ in range(4)]
        if not _k32.QueryFullProcessImageNameW(handle, 0, buf, ctypes.byref(size)):
            return None
        if not _k32.GetProcessTimes(handle, *[ctypes.byref(t) for t in times]):
            return None
        return buf.value, (times[0].dwHighDateTime << 32) | times[0].dwLowDateTime

    def identity(pid: int):
        """(program path, start time) of a running process, or None."""
        handle = _k32.OpenProcess(0x1000, False, pid)                   # query only
        if not handle:
            return None
        try:
            return _describe(handle)
        finally:
            _k32.CloseHandle(handle)

    def stop_process(rec: dict) -> str:
        """Ends the recorded process, only when the pid still is that program; checked and ended through one handle."""
        handle = _k32.OpenProcess(0x1000 | 0x0001 | 0x100000, False, int(rec["pid"]))   # query, terminate, wait
        if not handle:
            return "not running"
        try:
            now = _describe(handle)
            if now is None:
                return "not running"
            if os.path.normcase(now[0]) != os.path.normcase(rec["exe"]) or now[1] != rec["created"]:
                return "left alone: its pid now belongs to another program"
            if not _k32.TerminateProcess(handle, 0):
                return "could not be stopped"
            _k32.WaitForSingleObject(handle, 15000)
            return "stopped"
        finally:
            _k32.CloseHandle(handle)
else:
    def identity(pid: int):
        try:
            with open("/proc/%d/stat" % pid, "rb") as f:
                fields = f.read().rsplit(b")", 1)[1].split()
            if fields[0] == b"Z":
                return None
            return os.readlink("/proc/%d/exe" % pid), int(fields[19])
        except (OSError, IndexError, ValueError):
            return None

    def stop_process(rec: dict) -> str:
        pid = int(rec["pid"])
        fd = None
        try:
            if hasattr(os, "pidfd_open"):
                fd = os.pidfd_open(pid)                 # holds this very process: a reused pid cannot be hit
        except OSError:
            return "not running"
        try:
            now = identity(pid)
            if now is None:
                return "not running"
            if now[0] != rec["exe"] or now[1] != rec["created"]:
                return "left alone: its pid now belongs to another program"
            for sig in (signal.SIGTERM, signal.SIGKILL):
                if fd is not None:
                    signal.pidfd_send_signal(fd, sig)
                else:
                    os.kill(pid, sig)
                for _ in range(100):
                    if identity(pid) is None:
                        return "stopped"
                    time.sleep(0.1)
            return "could not be stopped"
        except ProcessLookupError:
            return "stopped"
        finally:
            if fd is not None:
                os.close(fd)


def running() -> dict:
    got = read_json(home() / "data" / "server.json", {})
    return got if isinstance(got, dict) else {}


def is_ours(rec) -> bool:
    if not rec:
        return False
    now = identity(int(rec["pid"]))
    return bool(now) and os.path.normcase(now[0]) == os.path.normcase(rec["exe"]) and now[1] == rec["created"]


def spawn(cmd: list, log: Path, env=None, cwd=None):
    """A background process with no window, its output in a log file."""
    options = {}
    if os.name == "nt":
        options["creationflags"] = 0x08000000 | 0x00000200          # CREATE_NO_WINDOW, CREATE_NEW_PROCESS_GROUP
    else:
        options["start_new_session"] = True
    before = _k32.SetErrorMode(0x0001 | 0x0002) if os.name == "nt" else 0    # a missing DLL gives no dialog box, only an exit
    try:
        with open(log, "wb") as out:
            return subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, env=env,
                                    cwd=str(cwd) if cwd else None, close_fds=True, **options)
    finally:
        if os.name == "nt":
            _k32.SetErrorMode(before)


def healthy(port: int) -> bool:
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=2)
    try:
        conn.request("GET", "/health")
        return conn.getresponse().status == 200
    except (OSError, http.client.HTTPException):
        return False
    finally:
        conn.close()


def _start_one(name: str, cmd: list, port: int, extra: dict, say, env=None, cwd=None, wait: float = 180.0) -> bool:
    log = data_dir() / "logs"
    log.mkdir(exist_ok=True)
    log = log / (name + ".log")
    if healthy(port):
        say("%s: port %d is in use by something else; not started (--port / --web-port choose another)" % (name, port))
        return False
    proc = spawn(cmd, log, env, cwd)
    ident = None
    for _ in range(50):
        ident = identity(proc.pid)
        if ident or proc.poll() is not None:
            break
        time.sleep(0.05)
    if ident is None:
        say("%s ended at once; see %s" % (name, log))
        return False
    rec = dict(extra, pid=proc.pid, exe=ident[0], created=ident[1], port=port)
    state = running()
    state[name] = rec
    write_json(data_dir() / "server.json", state)
    end = time.monotonic() + wait
    while time.monotonic() < end:
        if proc.poll() is not None:
            break
        if healthy(port):
            return True
        time.sleep(0.25)
    say("%s did not come up; see %s" % (name, log))
    stop_process(rec)
    state.pop(name, None)
    write_json(data_dir() / "server.json", state)
    return False


def threads() -> int:
    return min(4, max(1, (os.cpu_count() or 2) // 2))


def start(game=None, docs=None, port: int = MODEL_PORT, web_port: int = WEB_PORT, model: bool = True, web: bool = True,
          say=print, runtime_cmd=None) -> int:
    """runtime_cmd: a command in place of llama-server (a stand-in, for tests)."""
    state = running()
    ok = True
    if model:
        if is_ours(state.get("model")):
            say("model server: already running")
        elif runtime_cmd is None and not (server_exe().is_file() and model_path().is_file()):
            say("model server: not installed (run install); the page and chat search by words only")
        else:
            key = secrets.token_urlsafe(24)
            # settings of llama.cpp's own taken from the environment could move it off 127.0.0.1: none are passed on
            env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("LLAMA_", "HF_", "GGML_"))}
            env["LLAMA_API_KEY"] = key
            base = list(runtime_cmd) if runtime_cmd else [str(server_exe())]
            cmd = base + ["--model", str(model_path()), "--host", "127.0.0.1", "--port", str(port), "--embedding", "--pooling", "mean",
                          "--ctx-size", "8192", "--batch-size", "2048", "--ubatch-size", "2048", "--parallel", "4",
                          "--threads", str(threads()), "--no-ui", "--offline"]
            system = Path(os.environ.get("SystemRoot", "C:/Windows")) / "System32"
            if runtime_cmd is None and os.name == "nt" and not all((system / n).is_file() for n in ("msvcp140.dll", "vcruntime140_1.dll")):
                say("model server: install the Microsoft Visual C++ Redistributable 2015-2022 (x64) from microsoft.com first")
            say("model server: starting (loading the model can take a minute)")
            if _start_one("model", cmd, port, {"key": key}, say, env, None if runtime_cmd else runtime_dir()):
                say("model server: running on 127.0.0.1:%d" % port)
            else:
                ok = False
        if is_ours(running().get("model")):
            from core.service import Service        # it imports this file
            service = Service(game, docs)
            service.refresh()
            ok = service.meaning.prepare(say) and ok
    if web:
        state = running()
        if is_ours(state.get("web")):
            say("page: already running at http://127.0.0.1:%d/" % state["web"]["port"])
        else:
            cmd = [sys.executable, "-B", str(TOOL / "cvar_agent.py"), "web", "--port", str(web_port)]
            if game:
                cmd += ["--game", str(game)]
            if docs:
                cmd += ["--docs", str(docs)]
            if _start_one("web", cmd, web_port, {}, say, wait=60):
                say("page: http://127.0.0.1:%d/" % web_port)
            else:
                ok = False
    return 0 if ok else 1


def stop(say=print) -> int:
    state = running()
    if not state:
        say("Nothing was started by this tool.")
        return 0
    left = {}
    for name, rec in state.items():
        result = stop_process(rec)
        say("%s (pid %s): %s" % (name, rec.get("pid"), result))
        if result == "could not be stopped":
            left[name] = rec
    write_json(data_dir() / "server.json", left)
    return 1 if left else 0


def status(say=print) -> int:
    say("runtime: %s" % ("llama.cpp %s installed" % BUILD if server_exe().is_file() else "not installed"))
    say("model:   %s %s" % (MODEL["name"], "installed (%s)" % mb(model_path().stat().st_size) if model_path().is_file()
                            else "not installed"))
    state = running()
    for name, what in (("model", "model server"), ("web", "page")):
        rec = state.get(name)
        if is_ours(rec):
            say("%s: running, pid %d, 127.0.0.1:%d%s" % (what, rec["pid"], rec["port"], "" if healthy(rec["port"]) else " (not answering)"))
        else:
            say("%s: not running" % what)
    return 0
