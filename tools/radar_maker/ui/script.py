"""The window driven from a file of steps, so a built copy's whole window can be checked without a hand on the mouse (README.txt, Testing):

    set H9RADAR_SCRIPT=steps.txt & H9RadarMaker.exe ts_metro.bsp

One step a line:  wait | make | save | install <game folder> | select <n> | set <size|style|view|floors|level|edge|centre> <value> |
                  show <overview|storey n> | shot <png> | quit
Each waits for the work before it to finish. A shot is the window as it is on the screen.
"""
from __future__ import annotations

from pathlib import Path


class Script:
    def __init__(self, app, path):
        self.app = app
        self.steps = [l.strip() for l in Path(path).read_text().splitlines() if l.strip() and not l.startswith("#")]

    def next(self):
        app = self.app
        if app.busy:
            app.after(200, self.next)
            return
        if not self.steps:
            return
        step = self.steps.pop(0)
        cmd, _, arg = step.partition(" ")
        app.say("[script] " + step)
        delay = 300
        if cmd == "make":
            app.make()
        elif cmd == "save":
            app.save_selected()
        elif cmd == "install":
            app.set_game(Path(arg))
            app.install_selected()
        elif cmd == "select":
            app.tree.selection_set(arg)
        elif cmd == "set":
            name, _, value = arg.partition(" ")
            var = {"size": app.v_size, "style": app.v_style, "view": app.v_view, "level": app.v_level, "edge": app.v_edge,
                   "centre": app.v_centre}.get(name)
            if name == "floors":
                app.v_floors.set(value.lower() in ("1", "yes", "true", "on"))
            elif var is not None:
                var.set(value)
        elif cmd == "show":
            app._refresh_preview_choices()
            app.v_show.set(arg)
            app._show()
        elif cmd == "shot":
            app.update()
            self._shot(arg)
        elif cmd == "quit":
            app.master.destroy()
            return
        elif cmd == "wait":
            delay = 500
        app.after(delay, self.next)

    def _shot(self, path):
        top = self.app.winfo_toplevel()
        top.update()
        img = _print_window(top)
        if img is None:              # not Windows, or it would not: the screen as it is
            from PIL import ImageGrab
            x, y, w, h = top.winfo_rootx(), top.winfo_rooty(), top.winfo_width(), top.winfo_height()
            img = ImageGrab.grab(bbox=(x, y, x + w, y + h), all_screens=True)
        img.save(path)
        self.app.say("[script] screenshot %s" % path)


def _print_window(top):
    """The window as it draws itself (PrintWindow), so a shot works with the window covered or the screen off. None if it cannot."""
    import sys
    if sys.platform != "win32":
        return None
    try:
        import ctypes
        from ctypes import wintypes
        from PIL import Image
        u, g = ctypes.windll.user32, ctypes.windll.gdi32
        for f, res, args in ((u.GetParent, wintypes.HWND, [wintypes.HWND]), (u.GetWindowDC, ctypes.c_void_p, [wintypes.HWND]),
                             (g.CreateCompatibleDC, ctypes.c_void_p, [ctypes.c_void_p]),
                             (g.CreateCompatibleBitmap, ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]),
                             (g.SelectObject, ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_void_p]),
                             (u.PrintWindow, wintypes.BOOL, [wintypes.HWND, ctypes.c_void_p, wintypes.UINT]),
                             (g.GetDIBits, ctypes.c_int, [ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT, wintypes.UINT, ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT]),
                             (g.DeleteObject, wintypes.BOOL, [ctypes.c_void_p]), (g.DeleteDC, wintypes.BOOL, [ctypes.c_void_p]),
                             (u.ReleaseDC, ctypes.c_int, [wintypes.HWND, ctypes.c_void_p])):
            f.restype, f.argtypes = res, args
        hwnd = u.GetParent(top.winfo_id()) or top.winfo_id()
        r = wintypes.RECT()
        u.GetWindowRect(hwnd, ctypes.byref(r))
        w, h = r.right - r.left, r.bottom - r.top
        wdc = u.GetWindowDC(hwnd)
        mem = g.CreateCompatibleDC(wdc)
        bmp = g.CreateCompatibleBitmap(wdc, w, h)
        g.SelectObject(mem, bmp)
        ok = u.PrintWindow(hwnd, mem, 2)            # PW_RENDERFULLCONTENT

        class BIH(ctypes.Structure):
            _fields_ = [("biSize", wintypes.DWORD), ("biWidth", ctypes.c_long), ("biHeight", ctypes.c_long), ("biPlanes", wintypes.WORD),
                        ("biBitCount", wintypes.WORD), ("biCompression", wintypes.DWORD), ("biSizeImage", wintypes.DWORD),
                        ("biXPelsPerMeter", ctypes.c_long), ("biYPelsPerMeter", ctypes.c_long), ("biClrUsed", wintypes.DWORD),
                        ("biClrImportant", wintypes.DWORD)]
        bih = BIH(ctypes.sizeof(BIH), w, -h, 1, 32, 0, 0, 0, 0, 0, 0)
        buf = ctypes.create_string_buffer(w * h * 4)
        got = g.GetDIBits(mem, bmp, 0, h, buf, ctypes.byref(bih), 0)
        g.DeleteObject(bmp)
        g.DeleteDC(mem)
        u.ReleaseDC(hwnd, wdc)
        if not ok or got != h:
            return None
        img = Image.frombuffer("RGB", (w, h), buf.raw, "raw", "BGRX", 0, 1)
        return img if img.getextrema() != ((0, 0), (0, 0), (0, 0)) else None
    except Exception:
        return None
