# PyInstaller spec for H9 Model Generator.
#
# onedir, like the other tools: it starts at once and the folder zips as well as a single file would. One console program,
# h9modelgen.exe (make, mcp, --check, --selftest), in the folder H9ModelGenerator.
#
# Inside: this tool's mg package (with smak_build.mjs), the H9 BMP Generator's core (imported from tools\bmp_generator), numpy
# and Pillow, SMAK's code (MIT, from the repository's SMAK submodule: it writes the .mdl, run with Node.js, which is not
# bundled), README.txt and CLI.txt. Blender and the base body are not frozen in: they live in model\ beside h9modelgen.exe,
# put there by build.cmd (from setup's model\) or by h9modelgen.exe --fetch-blender / --fetch-base.
#
#   python -m PyInstaller build\h9modelgen.spec --noconfirm

from pathlib import Path

from PyInstaller.utils.hooks import collect_submodules

HERE = Path(SPECPATH).resolve().parent          # tools/model_generator
TOOLS = HERE.parent
REPO = TOOLS.parent
BMP = TOOLS / "bmp_generator"
SMAK = REPO / "SMAK"
ICON = BMP / "h9.ico"

datas = [(str(HERE / "README.txt"), "."), (str(HERE / "CLI.txt"), "."),
         (str(HERE / "mg" / "smak_build.mjs"), "mg"), (str(HERE / "mg" / "smak_retexture.mjs"), "mg"), (str(HERE / "mg" / "smak_look.mjs"), "mg"),
         (str(HERE / "mg" / "smak_test.mjs"), "mg"), (str(HERE / "mg" / "agent_files.json"), "mg"),
         (str(HERE / "mg" / "triposr_files.json"), "mg"),
         (str(HERE / "mg" / "pose_files.json"), "mg"),
         # --shape blender: what setup --with-blender fetches, and the script Blender runs (a file Blender reads, not a module)
         (str(HERE / "mg" / "base_files.json"), "mg"), (str(HERE / "mg" / "blender_files.json"), "mg"),
         *[(str(HERE / "mg" / "bl" / f), str(Path("mg") / "bl")) for f in ("finish.py", "mend.py", "touch.py")]]
# the playermodel maker's loop closing (mg/paths.py topo())
datas.append((str(HERE.parent / "playermodel_gui" / "core" / "topo.py"), str(Path("playermodel_gui") / "core")))
for d in ("src", "core", "make", "check", "cli", "kits", "profiles", "bin"):
    for f in sorted((SMAK / d).rglob("*")):
        if f.is_file() and f.suffix in (".mjs", ".js", ".json") and "node_modules" not in f.parts:
            datas.append((str(f), str(Path("smak") / f.parent.relative_to(SMAK))))
for f in ("package.json", "LICENSE"):
    if (SMAK / f).is_file():
        datas.append((str(SMAK / f), "smak"))

a = Analysis(
    [str(HERE / "h9modelgen.py")],
    pathex=[str(HERE), str(BMP)],
    binaries=[],
    datas=datas,
    hiddenimports=collect_submodules("mg") + collect_submodules("core") + collect_submodules(
        "numpy", filter=lambda n: not any(s in n for s in (".tests", ".testing", "distutils", "f2py", "_pyinstaller", "typing"))),
    hookspath=[],
    excludes=["torch", "torchvision", "matplotlib", "scipy", "pandas", "IPython",
              "notebook", "pytest", "pip", "onnxruntime", "cv2", "sklearn", "numba", "tensorflow", "core.jobs", "ui",
              # TripoSR is a .venv install only (setup --with-triposr): the standalone build carves
              "einops", "omegaconf", "yaml", "antlr4", "sympy", "networkx", "jinja2", "fsspec", "tsr",
              # the pose model (setup --with-pose) is a .venv install only too
              "ai_edge_litert", "flatbuffers"],
    noarchive=False,
)
pyz = PYZ(a.pure)
exe = EXE(pyz, a.scripts, [], exclude_binaries=True, name="h9modelgen", debug=False, strip=False, upx=False, console=True,
          icon=str(ICON) if ICON.is_file() else None)
coll = COLLECT(exe, a.binaries, a.datas, strip=False, upx=False, name="H9ModelGenerator")
