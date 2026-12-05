# PyInstaller spec for H9 Playermodel Maker.
#
# onedir, like the upscaler: it starts at once and the folder zips as well as a single file would.
#
# What goes beside the program:
#   model\        the donor (gordon.mdl) and its readme
#   bin\          studiomdl.exe, the second way of building the model (run by core/export_smd.py)
#   licenses\     the license texts of everything bundled; THIRD_PARTY_LICENSES.txt says which is which
#   h9.ico, h9bg*.jpg   the window icon and the banner art
#
#   python -m PyInstaller build\h9playermodel.spec --noconfirm
#
# Only numpy and Pillow are bundled. Everything else large is excluded so a build venv that grew extras still gives a small folder.

import shutil
import sys
import tempfile
from importlib import metadata
from pathlib import Path

from PyInstaller.utils.hooks import collect_submodules

HERE = Path(SPECPATH).resolve().parent          # tools/playermodel_gui
ICON = HERE / "h9.ico"
LIC = Path(tempfile.mkdtemp(prefix="h9pm-licenses-"))      # generated per build, never kept in the repository


def dist_license_files(name):
    """The license files an installed distribution ships in its own metadata."""
    out = []
    try:
        d = metadata.distribution(name)
    except metadata.PackageNotFoundError:
        return out
    for f in d.files or []:
        low = f.name.lower()
        if low.startswith(("license", "licence", "copying", "notice")) and "dist-info" in str(f).lower():
            p = Path(d.locate_file(f))
            if p.is_file():
                out.append(p)
    return out


# the installed versions, and the license each package declares, written next to the texts so the shipped list cannot drift from the build
lines = ["Bundled in this build (read from the build environment):"]
for pkg in ("numpy", "pillow", "pyinstaller"):
    try:
        m = metadata.metadata(pkg)
        lines.append("  %-12s %-10s license: %s" % (m["Name"], metadata.version(pkg), (m.get("License-Expression") or m.get("License") or "see its license file").split("\n")[0][:80]))
    except metadata.PackageNotFoundError:
        lines.append("  %-12s not installed" % pkg)
lines.append("  Python       %s    license: PSF License Version 2" % sys.version.split()[0])
(LIC / "VERSIONS.txt").write_text("\n".join(lines) + "\n", encoding="ascii", errors="replace")
for pkg, tag in (("numpy", "numpy"), ("pillow", "Pillow"), ("pyinstaller", "PyInstaller")):
    for i, p in enumerate(dist_license_files(pkg)):
        shutil.copyfile(p, LIC / ("%s-%s%s" % (tag, p.stem if i else "LICENSE", p.suffix or ".txt")))
py_lic = Path(sys.base_prefix) / "LICENSE.txt"
if py_lic.is_file():
    shutil.copyfile(py_lic, LIC / "Python-PSF-LICENSE.txt")

datas = [(str(HERE / "model"), "model"), (str(HERE / "THIRD_PARTY_LICENSES.txt"), "."), (str(HERE / "README.txt"), "."), (str(HERE / "CLI.txt"), ".")]
for f in sorted((HERE / "licenses").glob("*")):
    datas.append((str(f), "licenses"))
for f in sorted(LIC.glob("*")):
    datas.append((str(f), "licenses"))
if ICON.is_file():
    datas.append((str(ICON), "."))
for art in ("h9bg.jpg", "h9bg_dark.jpg"):
    if (HERE / art).is_file():
        datas.append((str(HERE / art), "."))
binaries = []
for exe in (HERE / "bin").glob("studiomdl*"):
    if exe.suffix.lower() in (".exe", ""):
        binaries.append((str(exe), "bin"))
for note in (HERE / "bin").glob("*.patch"):
    datas.append((str(note), "bin"))

def analysis(script):
    return Analysis(
        [str(HERE / script)],
        pathex=[str(HERE)],
        binaries=binaries,
        datas=datas,
        # numpy imports parts of its core lazily; PyInstaller's own hook for a new numpy can miss them, so take every submodule
        hiddenimports=["PIL._tkinter_finder"] + collect_submodules(
            "numpy", filter=lambda n: not any(s in n for s in (".tests", ".testing", "distutils", "f2py", "_pyinstaller", "typing"))),
        hookspath=[],
        excludes=["torch", "torchvision", "matplotlib", "scipy", "pandas", "IPython", "notebook", "pytest", "setuptools", "pip",
                  "onnxruntime", "cv2", "sklearn", "numba", "tensorflow", "pkg_resources", "jaraco", "numpy.distutils", "numpy.f2py"],
        noarchive=False,
    )


# two programs in one folder, sharing every library: the window (no console) and h9pm, the command line (a console program)
a = analysis("h9playermodel.py")
c = analysis("h9pm.py")
MERGE((a, "h9playermodel", "H9PlayermodelMaker"), (c, "h9pm", "h9pm"))

exe = EXE(PYZ(a.pure), a.scripts, [], exclude_binaries=True, name="H9PlayermodelMaker", debug=False, strip=False, upx=False,
          console=False, icon=str(ICON) if ICON.is_file() else None)
exe_cli = EXE(PYZ(c.pure), c.scripts, [], exclude_binaries=True, name="h9pm", debug=False, strip=False, upx=False,
              console=True, icon=str(ICON) if ICON.is_file() else None)

coll = COLLECT(exe, exe_cli, a.binaries, c.binaries, a.datas, c.datas, strip=False, upx=False, name="H9PlayermodelMaker")
