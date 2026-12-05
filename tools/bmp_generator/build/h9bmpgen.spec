# PyInstaller spec for H9 BMP Generator.
#
# onedir, like the other tools: it starts at once and the folder zips as well as a single file would.
# Two programs in one folder from the same script: H9BmpGenerator.exe (the window, no console) and h9bmpgen.exe (the same program
# as a console program, for `h9bmpgen make ...`, --check and --selftest).
#
# Beside the program: h9.ico and h9bg*.jpg (icon, banner art), README.txt, CLI.txt, and model\ when it exists (an optional
# matting model; onnxruntime itself is not bundled).
#
#   python -m PyInstaller build\h9bmpgen.spec --noconfirm

from pathlib import Path

from PyInstaller.utils.hooks import collect_submodules

HERE = Path(SPECPATH).resolve().parent          # tools/bmp_generator
ICON = HERE / "h9.ico"

datas = [(str(HERE / "README.txt"), "."), (str(HERE / "CLI.txt"), ".")]
for art in ("h9.ico", "h9bg.jpg", "h9bg_dark.jpg"):
    if (HERE / art).is_file():
        datas.append((str(HERE / art), "."))
if (HERE / "model").is_dir():
    for f in sorted((HERE / "model").glob("*")):
        if f.is_file():
            datas.append((str(f), "model"))

a = Analysis(
    [str(HERE / "h9bmpgen.py")],
    pathex=[str(HERE)],
    binaries=[],
    datas=datas,
    hiddenimports=["PIL._tkinter_finder", "core.jobs"] + collect_submodules(
        "numpy", filter=lambda n: not any(s in n for s in (".tests", ".testing", "distutils", "f2py", "_pyinstaller", "typing"))),
    hookspath=[],
    excludes=["torch", "torchvision", "matplotlib", "scipy", "pandas", "IPython", "notebook", "pytest", "setuptools", "pip",
              "onnxruntime", "cv2", "sklearn", "numba", "tensorflow", "pkg_resources", "jaraco", "numpy.distutils", "numpy.f2py"],
    noarchive=False,
)
pyz = PYZ(a.pure)
exe = EXE(pyz, a.scripts, [], exclude_binaries=True, name="H9BmpGenerator", debug=False, strip=False, upx=False, console=False,
          icon=str(ICON) if ICON.is_file() else None)
exe_cli = EXE(pyz, a.scripts, [], exclude_binaries=True, name="h9bmpgen", debug=False, strip=False, upx=False, console=True,
              icon=str(ICON) if ICON.is_file() else None)
coll = COLLECT(exe, exe_cli, a.binaries, a.datas, strip=False, upx=False, name="H9BmpGenerator")
