# PyInstaller spec for H9 Radar Maker.
#
# Two programs in one folder from the same script, as the other tools: H9RadarMaker.exe (the window, no console; dropping maps on it
# in Explorer opens them) and h9radar.exe (the same program as a console program: `h9radar make <maps>`, --check and --selftest).
# Beside them: h9.ico and h9bg.jpg (icon, banner art), README.txt and CLI.txt.
#
#   .venv\Scripts\python -m PyInstaller build\h9radar.spec --noconfirm      (build.cmd does this, then the selftest)
#
# onedir, not onefile: it starts at once and leaves nothing behind in a temp folder; the folder zips as well for handing on.

from pathlib import Path

HERE = Path(SPECPATH).resolve().parent          # tools/radar_maker
ICON = HERE / "h9.ico"

datas = [(str(HERE / "README.txt"), "."), (str(HERE / "CLI.txt"), ".")]
for art in ("h9.ico", "h9bg.jpg"):
    if (HERE / art).is_file():
        datas.append((str(HERE / art), "."))

a = Analysis(
    [str(HERE / "h9radar.py")],
    pathex=[str(HERE)],
    binaries=[],
    datas=datas,
    hiddenimports=["PIL._tkinter_finder", "ui.app", "ui.script", "ui.banner", "ui.theme", "ui.dropfiles", "core.cli", "core.selftest"],
    hookspath=[],
    excludes=["torch", "torchvision", "matplotlib", "scipy", "pandas", "IPython", "notebook", "pytest", "setuptools", "pip"],
    noarchive=False,
)
pyz = PYZ(a.pure)
exe = EXE(pyz, a.scripts, [], exclude_binaries=True, name="H9RadarMaker", debug=False, strip=False, upx=False, console=False,
          icon=str(ICON) if ICON.is_file() else None)
exe_cli = EXE(pyz, a.scripts, [], exclude_binaries=True, name="h9radar", debug=False, strip=False, upx=False, console=True,
              icon=str(ICON) if ICON.is_file() else None)
coll = COLLECT(exe, exe_cli, a.binaries, a.datas, strip=False, upx=False, name="H9RadarMaker")
