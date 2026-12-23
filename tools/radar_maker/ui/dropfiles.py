"""Files dropped from Explorer onto the window (Windows only; elsewhere nothing happens and the Add button stays the way in).

tk has no drag and drop of its own. The window is told to accept files (DragAcceptFiles) and its window procedure is wrapped so that
WM_DROPFILES hands the paths to a callback; every other message goes on to tk's own procedure. Only ctypes, nothing to install.
"""
from __future__ import annotations

import sys


def accept_files(widget, callback) -> bool:
    """Call callback(list of paths) on the tk main loop whenever files are dropped on widget's top-level window. False if it cannot."""
    if sys.platform != "win32":
        return False
    try:
        import ctypes
        from ctypes import wintypes
        user32, shell32 = ctypes.windll.user32, ctypes.windll.shell32
        LRESULT = ctypes.c_ssize_t
        WNDPROC = ctypes.WINFUNCTYPE(LRESULT, wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM)
        user32.GetParent.restype = wintypes.HWND
        user32.GetParent.argtypes = [wintypes.HWND]
        user32.SetWindowLongPtrW.restype = ctypes.c_void_p
        user32.SetWindowLongPtrW.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_void_p]
        user32.CallWindowProcW.restype = LRESULT
        user32.CallWindowProcW.argtypes = [ctypes.c_void_p, wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
        shell32.DragQueryFileW.restype = wintypes.UINT
        shell32.DragQueryFileW.argtypes = [ctypes.c_void_p, wintypes.UINT, ctypes.c_wchar_p, wintypes.UINT]
        shell32.DragFinish.argtypes = [ctypes.c_void_p]
        shell32.DragAcceptFiles.argtypes = [wintypes.HWND, wintypes.BOOL]
        widget.update_idletasks()
        hwnd = user32.GetParent(widget.winfo_id()) or widget.winfo_id()
        WM_DROPFILES, GWLP_WNDPROC = 0x0233, -4
        old = [None]

        def proc(h, msg, wp, lp):
            if msg == WM_DROPFILES:
                files = []
                n = shell32.DragQueryFileW(wp, 0xFFFFFFFF, None, 0)
                for i in range(n):
                    size = shell32.DragQueryFileW(wp, i, None, 0) + 1
                    buf = ctypes.create_unicode_buffer(size)
                    shell32.DragQueryFileW(wp, i, buf, size)
                    files.append(buf.value)
                shell32.DragFinish(wp)
                widget.after(0, callback, files)
                return 0
            return user32.CallWindowProcW(old[0], h, msg, wp, lp)
        cb = WNDPROC(proc)
        widget._h9_drop_proc = cb                    # kept alive as long as the window
        shell32.DragAcceptFiles(hwnd, True)
        old[0] = user32.SetWindowLongPtrW(hwnd, GWLP_WNDPROC, ctypes.cast(cb, ctypes.c_void_p))
        return bool(old[0])
    except Exception:
        return False                                 # no drop target: Add maps still works
