"""Heavy jobs in a separate process, so the window never waits on them.

A worker THREAD shares the interpreter lock with the window: whenever it runs Python code or a long numpy call, the window's
event loop waits, and the window stutters. A separate process has its own interpreter, so the window keeps drawing and
answering the mouse whatever the job does.

    start("core.jobs", "make", (src, donor, opt, tp), on_message)

runs core.jobs.make(src, donor, opt, tp, log=...) in a new process. on_message is called from a helper thread (never the
window's) with ("log", text), then one of ("done", result) or ("error", message, traceback). Arguments and the result are
pickled, so they must be plain data (the donor model, options, a Stage and numpy arrays all are).
"""
from __future__ import annotations

import importlib
import multiprocessing as mp
import threading
import traceback


def _child(conn, module, name, args):
    try:
        fn = getattr(importlib.import_module(module), name)

        def log(text):
            conn.send(("log", str(text)))

        conn.send(("done", fn(*args, log=log)))
    except BaseException as e:  # noqa: BLE001
        try:
            conn.send(("error", str(e) or e.__class__.__name__, traceback.format_exc()))
        except Exception:  # noqa: BLE001
            pass
    finally:
        conn.close()


def start(module, name, args, on_message):
    """Starts the process and the thread that relays its messages. Returns the process."""
    ctx = mp.get_context("spawn")
    parent, child = ctx.Pipe(duplex=False)
    proc = ctx.Process(target=_child, args=(child, module, name, args), daemon=True)
    proc.start()
    child.close()

    def relay():
        try:
            while True:
                try:
                    m = parent.recv()
                except (EOFError, OSError):
                    on_message(("error", "the worker process ended without an answer (out of memory?)", ""))
                    break
                on_message(m)
                if m[0] in ("done", "error"):
                    break
        finally:
            parent.close()
            proc.join(5)

    threading.Thread(target=relay, daemon=True).start()
    return proc
