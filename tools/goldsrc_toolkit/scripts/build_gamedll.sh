#!/usr/bin/env bash
# Build the Half-Life game DLLs (server + client) that Xash3D-FWGS needs to run a
# map. These are OPEN SOURCE (hlsdk-portable) - no Valve game data involved.
# Output: hl_amd64.so (server) + client_amd64.so (client).
# Prebuilt copies for linux-x86_64 are already in ../bin/ ; rebuild only if needed.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${1:-/tmp/hlsdk_build}"

apt-get install -y -qq git cmake g++ >/dev/null 2>&1 || true
rm -rf "$WORK"; git clone --depth 1 https://github.com/FWGS/hlsdk-portable.git "$WORK"
cd "$WORK"
ulimit -s unlimited 2>/dev/null || true

# IMPORTANT: hlsdk defaults to 32-bit; the FWGS amd64 engine needs 64-bit DLLs.
# Use CMake (make is mtime-incremental -> survives interruption); waf's task DB
# is lost on SIGKILL so chunked/timed builds restart from scratch.
cmake -S . -B cmbuild -DCMAKE_BUILD_TYPE=Release -D64BIT=ON \
      -DBUILD_CLIENT=ON -DBUILD_SERVER=ON
make -C cmbuild -j"$(nproc)"

mkdir -p "$ROOT/bin"
cp cmbuild/dlls/hl_amd64.so       "$ROOT/bin/"
cp cmbuild/cl_dll/client_amd64.so "$ROOT/bin/"
echo "built: $ROOT/bin/hl_amd64.so  +  $ROOT/bin/client_amd64.so"
