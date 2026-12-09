"""H9 Weapon Model Maker: the window.  --check says what was found and exits, --selftest runs the built in test, --licenses prints licenses.

The window program has no console, so in a built copy the text of --check / --selftest goes to h9weaponmodel-selftest.log beside it.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def _log_target():
    if getattr(sys, "frozen", False) and sys.stdout is None:
        p = os.path.join(os.path.dirname(sys.executable), "h9weaponmodel-selftest.log")
        f = open(p, "w", buffering=1)
        sys.stdout = sys.stderr = f
        return f
    return None


def main():
    import multiprocessing
    multiprocessing.freeze_support()   # the built program starts its job processes from its own exe
    args = sys.argv[1:]
    if "--selftest" in args or "--check" in args or "--licenses" in args:
        f = _log_target()
        from core import cli
        if "--selftest" in args:
            rc = cli.main(["selftest"])
        elif "--licenses" in args:
            rc = cli.main(["licenses"])
        else:
            from core import job as J
            from core.donor import bundled_families
            fams = bundled_families(J.model_dir())
            print("H9 Weapon Model Maker")
            print("donor families: %s" % ", ".join(sorted(fams)))
            import numpy, PIL
            print("numpy %s, Pillow %s" % (numpy.__version__, PIL.__version__))
            rc = 0
        if f:
            f.close()
        sys.exit(rc)
    import tkinter as tk
    if "--advanced" in args:
        from ui.app import App
    else:
        from ui.simple import SimpleApp as App
    root = tk.Tk()
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
