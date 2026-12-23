#!/bin/sh
# setup.sh -- installs what H9 Model Generator needs, into a virtual environment beside this script.
#
# Nothing goes into the system Python and nothing needs root. Run it once, then ./run.sh make ...
#
# Needs Python 3.10 or newer and python3-venv, the H9 BMP Generator in ../bmp_generator, and for the .mdl Node.js and SMAK
# (the repository's SMAK submodule).
#
#   ./setup.sh                    asks whether to install TripoSR too (optional, about 3.0 GB, CPU only)
#   ./setup.sh --with-triposr     installs it without asking
#   ./setup.sh --no-triposr       leaves it out without asking
#
# With TripoSR, torch is the CUDA build (it runs on the graphics card, capped at half of its memory) when an NVIDIA card is
# found (nvidia-smi answers; Linux only, macOS has no CUDA), else the CPU build. H9_TORCH=cpu takes the CPU build anyway.
#
#   ./setup.sh --with-pose        also installs the pose model without asking (--no-pose: leaves it out); it finds the
#                                 person's joints in the pictures for the part outlines (optional, about 28 MB)
#
#   ./setup.sh --with-agent       also fetches the optional AI helper (about 6.2 GB into model/agent): a small vision model that
#                                 chooses the repair loop's next step with --agent. Never asked for and never fetched without this
#                                 word; h9modelgen.py --remove-agent takes it away again
#   ./setup.sh --with-blender     also fetches, without asking, what --shape blender needs (--no-blender: leaves it out):
#                                 a portable Blender 5.3.1 into model/blender (about 410 MB to download; Linux, on a Mac
#                                 install Blender yourself) and MakeHuman's base body into model/base (about 9 MB)
#
# H9_SETUP_TEMP=FOLDER puts pip's temporary files there instead of $TMPDIR.
set -eu
cd "$(dirname "$0")"

if [ -n "${H9_SETUP_TEMP:-}" ]; then
	mkdir -p "$H9_SETUP_TEMP"
	TMPDIR="$H9_SETUP_TEMP"
	export TMPDIR
fi

TSR=""
POSE=""
BLEND=""
AGENT=""
for A in "$@"; do
	case "$A" in
		--with-triposr) TSR=yes ;;
		--no-triposr) TSR=no ;;
		--with-pose) POSE=yes ;;
		--no-pose) POSE=no ;;
		--with-agent) AGENT=yes ;;
		--with-blender) BLEND=yes ;;
		--no-blender) BLEND=no ;;
	esac
done

PY=python3
command -v "$PY" >/dev/null 2>&1 || {
	echo "No python3 found. Install Python 3.10 or newer."
	exit 1
}

echo "--- making the virtual environment in .venv"
"$PY" -m venv .venv || {
	echo
	echo "  venv failed. On Debian or Ubuntu: sudo apt install python3-venv"
	exit 1
}
VPY="$PWD/.venv/bin/python"

echo "--- pip"
"$VPY" -m pip install --quiet --upgrade pip

echo "--- numpy and Pillow"
"$VPY" -m pip install --quiet -r requirements.txt

TORCH_KIND=cpu
TORCH_SIZE="about 3.0 GB on disk"
if [ "${H9_TORCH:-}" != cpu ] && command -v nvidia-smi >/dev/null 2>&1 && nvidia-smi >/dev/null 2>&1; then
	TORCH_KIND=cu124
	TORCH_SIZE="about 6.5 GB on disk (an NVIDIA card was found: the CUDA build of torch and its NVIDIA libraries)"
fi

if [ -z "$TSR" ]; then
	echo
	echo "  TripoSR (optional) makes a 3D guess of the body from the front picture; the carving then cuts it to"
	echo "  every view's outline. It runs at low priority, on the graphics card when one is found (at most half of its memory)."
	echo "  It needs $TORCH_SIZE: torch and a few small packages into .venv, and"
	echo "  TripoSR's code, weights and configs into model/triposr (1.7 GB). MIT licence; the packages' licences"
	echo "  are listed in the repository's THIRD_PARTY_LICENSES/H9_MODEL_GENERATOR_TRIPOSR.txt."
	echo "  Without it the tool carves the body from the outlines alone."
	echo
	printf "  Install TripoSR now? [y/N] "
	ANS=""
	read -r ANS || ANS=""
	case "$ANS" in
		y|Y|yes|YES|Yes) TSR=yes ;;
		*) TSR=no ;;
	esac
fi

if [ "$TSR" = yes ]; then
	echo "--- TripoSR: torch ($TORCH_KIND build) from PyTorch's index"
	"$VPY" -m pip install --no-cache-dir "torch==2.5.1+$TORCH_KIND" --index-url "https://download.pytorch.org/whl/$TORCH_KIND"
	echo "--- TripoSR: its other packages"
	"$VPY" -m pip install --no-cache-dir -r requirements-triposr.txt
	echo "--- TripoSR: its code, weights and configs into model/triposr (resumes if stopped)"
	"$VPY" h9modelgen.py --fetch-triposr
fi

if [ -z "$POSE" ]; then
	echo
	echo "  The pose model (optional) finds the person's joints in each picture (shoulders, elbows, wrists, hands, hips,"
	echo "  knees, ankles), so the arms and hands are outlined where the picture has them. About 28 MB: Google's LiteRT"
	echo "  runtime (ai-edge-litert, installed alone with flatbuffers) and the BlazePose model file into model/pose."
	echo "  Apache-2.0, all of it; it runs on the processor and sends nothing anywhere. Without it the outlines come from"
	echo "  the fitted skeleton and the picture's colours."
	echo
	printf "  Install the pose model now? [y/N] "
	ANS=""
	read -r ANS || ANS=""
	case "$ANS" in
		y|Y|yes|YES|Yes) POSE=yes ;;
		*) POSE=no ;;
	esac
fi
if [ "$POSE" = yes ]; then
	echo "--- pose model: the LiteRT runtime alone, and flatbuffers"
	"$VPY" -m pip install --no-cache-dir --no-deps ai-edge-litert==2.4.1 flatbuffers==25.12.19
	echo "--- pose model: the BlazePose model file into model/pose"
	"$VPY" h9modelgen.py --fetch-pose
fi

if [ -z "$BLEND" ]; then
	echo
	echo "  Blender (recommended): every make also writes NAME.blend, the model with its skeleton, for fixing by hand in Blender"
	echo "  (or through the Blender MCP), and --shape blender builds the body in it. It runs in the background. It needs a"
	echo "  portable Blender 5.3.1 in model/blender (about 410 MB to download; GPL, a program of its own; a Blender you have"
	echo "  installed is used instead when there is one) and MakeHuman's base body in model/base (about 9 MB, CC0, for --shape"
	echo "  blender). Without them the model is still made: no NAME.blend. The built program (build.sh) takes the same model/"
	echo "  folder along."
	echo
	printf "  Fetch them now? [Y/n] "
	ANS=""
	read -r ANS || ANS=""
	case "$ANS" in
		n|N|no|NO|No) BLEND=no ;;
		*) BLEND=yes ;;
	esac
fi
if [ "$BLEND" = yes ]; then
	echo "--- Blender body: MakeHuman's base body into model/base"
	"$VPY" h9modelgen.py --fetch-base
	if [ "$(uname -s)" = Linux ]; then
		echo "--- Blender body: a portable Blender into model/blender (resumes if stopped)"
		"$VPY" h9modelgen.py --fetch-blender
	else
		echo "  (no portable Blender for this system: install Blender 4.2 or newer and give --blender or BLENDER_PATH)"
	fi
fi

if [ "$AGENT" = yes ]; then
	echo "--- the AI helper into model/agent (says the size and asks; resumes if stopped)"
	"$VPY" h9modelgen.py --fetch-agent || echo "  The helper was not fetched; everything else works without it."
fi

echo
echo "--- what it ended up with"
"$VPY" h9modelgen.py --check
echo
echo "  Done. ./run.sh make PICTURE --out FOLDER makes a model; CLI.txt is the manual."
