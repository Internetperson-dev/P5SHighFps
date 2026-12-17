#!/usr/bin/env bash
# Builds the in-process plugin as P5SHighFps.asi (and a standalone dinput8.dll for games without an ASI loader).
#
# The patch bytes are generated from game.exe by tools/PatchGen, which runs the same C# patch code as the Windows
# build. You need a copy of Persona 5 Strikers (Steam v1.03) to run it.
#
# Usage:
#   ./build-proxy.sh /path/to/steamapps/common/P5S/game.exe
#   P5S_GAME=/path/to/game.exe ./build-proxy.sh
#
# Requires the .NET 10 SDK and x86_64-w64-mingw32-gcc (mingw-w64).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
game="${1:-${P5S_GAME:-}}"
cc="${CC:-x86_64-w64-mingw32-gcc}"

if [[ -z "$game" ]]; then
    echo "usage: $0 /path/to/game.exe    (or set P5S_GAME)" >&2
    exit 1
fi
if [[ ! -f "$game" ]]; then
    echo "game.exe not found: $game" >&2
    exit 1
fi
command -v dotnet >/dev/null || { echo "dotnet (SDK 10) is required" >&2; exit 1; }
command -v "$cc" >/dev/null || { echo "$cc (mingw-w64) is required" >&2; exit 1; }

echo "==> generating patch_data.h from $game"
dotnet run --project "$root/tools/PatchGen/PatchGen.csproj" -c Release -- \
    "$game" "$root/src/P5SHighFps.Proxy/patch_data.h"

out="$root/release/P5SHighFps"
mkdir -p "$out"

echo "==> compiling P5SHighFps.asi"
asi="$out/P5SHighFps.asi"
"$cc" -shared -O2 -Wall -Wextra -static-libgcc \
    -o "$asi" "$root/src/P5SHighFps.Proxy/dinput8.c" -lkernel32

# Same PE, for games that have no ASI loader at all.
cp "$asi" "$out/dinput8.dll"
cp "$root/src/P5SHighFps.Proxy/P5SHighFps.ini.example" "$out/P5SHighFps.ini.example"

echo
echo "Built: $asi"
echo "Install (recommended): copy P5SHighFps.asi into <game>/scripts/ (Ultimate ASI Loader loads it)."
echo "Alternative (no ASI loader): copy dinput8.dll next to game.exe; do not overwrite an existing loader."
echo "Controls: F8 = 120 FPS, F9 = 240 FPS (same key again = off). See $out/P5SHighFps.ini.example."
